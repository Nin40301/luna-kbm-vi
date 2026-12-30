/* SPDX-License-Identifier: GPL-3.0-or-later
 * GTA VI (PPSA38500 v01.002.001): 1:1 raw mouse aim and live vehicle detection.
 *
 * Reverse engineering, hook site, code cave and in-vehicle flag: soldsawn
 * (https://github.com/soldsawn/ps5-gta6-rawaim). The cave source is in
 * tools/gta6/cave.s. proc_cr3 / phys_rw follow VI-Patch (ZiZc3).
 *
 * What this file writes into the game, and only after checking each spot:
 *   - 13 bytes at the camLookAroundHelper::Update hook site (must be the
 *     original instructions, or our own jump from an earlier run)
 *   - 184 bytes of code cave in .text padding (must be all zero, or our cave)
 *   - 48 bytes of state in .bss (must be all zero, or carry our magic)
 * If any spot holds something else (VI-Patch "No clothing" uses the same
 * padding, for one) raw aim stays off and only the read-only vehicle
 * detection runs. Different game version = nothing is read or written.
 */
#include "kbm_gta6.h"
#include "kbm_exf_backend.h"
#include "kbm_v31.h"
#include "kbm_engine.h"
#ifndef KBM_LAYER_MOTO
#define KBM_LAYER_MOTO 5      /* v22 (engine header is the source of truth) */
#endif
#ifndef KBM_LAYER_PASSENGER
#define KBM_LAYER_PASSENGER 6 /* v22 */
#endif

#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* malloc+memset instead of calloc: only new libc imports in v25 coleta
 * were calloc/qsort and the payload died before main on the console. */
#if defined(__PROSPERO__)
static void *exf_zalloc(size_t n, size_t size) {
    if (size && n > (size_t)-1 / size) return NULL;
    void *p = malloc(n * size);
    if (p) {
        /* volatile: clang would turn malloc+memset back into calloc */
        volatile unsigned char *c = p;
        for (size_t i = 0; i < n * size; i++) c[i] = 0;
    }
    return p;
}
#endif

#define GTA6_MAX_CLASSES 32

typedef struct { uint32_t vt; int layer; } Gta6Class;

static pthread_mutex_t g_lock6 = PTHREAD_MUTEX_INITIALIZER;
static Gta6Class g_classes[GTA6_MAX_CLASSES];
static int g_n_classes = 0, g_classes_dirty = 0;

static int learned_locked(uint32_t vt) {
    for (int i = 0; i < g_n_classes; ++i) if (g_classes[i].vt == vt) return g_classes[i].layer;
    return -1;
}

void gta6_learn_layer(uint32_t vt, int layer) {
    /* Gate2: passenger is a seat, not a vehicle class. Persisting it by
     * class would make the DRIVER of that same car model inherit the
     * passenger layer next time (W/S dead). Never learn it. */
    /* v32: boat is a vehicle class (learnable); swim/parachute/map are
     * contexts, never a vehicle class. */
    if (!vt || layer < KBM_LAYER_FOOT || layer > KBM_LAYER_BOAT ||
        layer == KBM_LAYER_BOTH || layer == KBM_LAYER_PASSENGER ||
        layer == KBM_LAYER_SWIM || layer == KBM_LAYER_PARACHUTE) return;
    pthread_mutex_lock(&g_lock6);
    int i = 0;
    while (i < g_n_classes && g_classes[i].vt != vt) ++i;
    if (i == g_n_classes) {
        if (g_n_classes == GTA6_MAX_CLASSES) i = GTA6_MAX_CLASSES - 1;   /* full: replace the last one */
        else ++g_n_classes;
        g_classes[i].vt = vt;
        g_classes[i].layer = -1;
    }
    if (g_classes[i].layer != layer) { g_classes[i].layer = layer; g_classes_dirty = 1; }
    pthread_mutex_unlock(&g_lock6);
}

static const char *layer_word(int l) {
    return l == KBM_LAYER_BIKE ? "bike" : l == KBM_LAYER_AIR ? "air" :
           l == KBM_LAYER_MOTO ? "moto" : l == KBM_LAYER_PASSENGER ? "passenger" :
           l == KBM_LAYER_BOAT ? "boat" :
           l == KBM_LAYER_FOOT ? "foot" : "car";
}

void gta6_load_learned(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[96];
    pthread_mutex_lock(&g_lock6);
    g_n_classes = 0;
    while (fgets(line, sizeof(line), f) && g_n_classes < GTA6_MAX_CLASSES) {
        unsigned vt = 0; char w[16] = {0};
        if (line[0] == '#' || sscanf(line, "%x %15s", &vt, w) != 2 || !vt) continue;
        int l = !strcmp(w, "bike") ? KBM_LAYER_BIKE : !strcmp(w, "air") ? KBM_LAYER_AIR :
                !strcmp(w, "moto") ? KBM_LAYER_MOTO : !strcmp(w, "passenger") ? KBM_LAYER_PASSENGER :
                !strcmp(w, "boat") || !strcmp(w, "barco") ? KBM_LAYER_BOAT :
                !strcmp(w, "car") ? KBM_LAYER_VEHICLE : !strcmp(w, "foot") ? KBM_LAYER_FOOT : -1;
        if (l < 0 || l == KBM_LAYER_PASSENGER) continue; /* gate2: legacy passenger rows dropped */
        g_classes[g_n_classes].vt = vt;
        g_classes[g_n_classes].layer = l;
        ++g_n_classes;
    }
    g_classes_dirty = 0;
    pthread_mutex_unlock(&g_lock6);
    fclose(f);
}

void gta6_save_learned_if_dirty(const char *path) {
    pthread_mutex_lock(&g_lock6);
    if (!g_classes_dirty) { pthread_mutex_unlock(&g_lock6); return; }
    char tmp[256];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (f) {
        fprintf(f, "# GTA VI vehicle classes (vtable RVA, v01.002.001) -> mode. Learned when you press the\n"
                   "# vehicle-mode key inside a vehicle. Delete this file to forget them.\n");
        for (int i = 0; i < g_n_classes; ++i) {
            if (g_classes[i].layer == KBM_LAYER_PASSENGER) continue;
            fprintf(f, "%08x %s\n", g_classes[i].vt, layer_word(g_classes[i].layer));
        }
        if (fclose(f) == 0 && rename(tmp, path) == 0) g_classes_dirty = 0;
    }
    pthread_mutex_unlock(&g_lock6);
}

const char *gta6_state_name(int st) {
    switch (st) {
    case GTA6_ST_WAITING: return "waiting";
    case GTA6_ST_UNSUPPORTED: return "unsupported";
    case GTA6_ST_BLOCKED: return "blocked";
    case GTA6_ST_DETECT: return "detect";
    case GTA6_ST_ATTACHED: return "attached";
    case GTA6_ST_ACTIVE: return "active";
    default: return "off";
    }
}

#if defined(__PROSPERO__) && !KBM_DIAG_ONLY
/* ======================================================================= PS5 */
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>

extern void ghostpad_status_log(const char *fmt, ...);
#define RLOG(...) ghostpad_status_log("[GTA6] " __VA_ARGS__)

int sceKernelGetAppInfo(pid_t pid, void *info);

#define HOOK_RVA      0x04b97483ull
#define HOOK_LEN      13
#define CAVE_RVA      0x08f6a000ull
#define STATE_RVA     0x0e7c2100ull
#define CAMTIME_RVA   0x0e799610ull
#define CAM_DIR_RVA   0x0adb8a30ull
#define DIR_INVEH     0x0c1cull     /* u8: 1 = the gameplay camera follows a vehicle */
#define DIR_VEHICLE   0x0298ull     /* CVehicle* */
#define RELRO_LO      0x09ecc000ull /* .data.rel.ro: where the vtables live */
#define RELRO_HI      0x0a3f0000ull
#define RAW_MAGIC     0x52415736u   /* 'RAW6' */
#define SENS_SCALE    0.00035       /* radians per count per sensitivity step */
#define VEH_HOLD_NS   2500000000ull /* hold look-around 2.5 s after the mouse moves (GTA V PC follow cam) */

typedef struct {
    uint32_t magic, enabled;          /* enabled: 0 sync only, 1 active, 2 active + hold look-around */
    float total_yaw, total_pitch;     /* producer (us), cumulative radians */
    float last_yaw, last_pitch;       /* consumer (cave) */
    uint32_t frame_hits, reset_req, last_reset, last_time;
    float frame_dyaw, frame_dpitch;
    float zoom_x, zoom_y, zoom_z, zoom_w; /* v24: [rbx+0x30..] telemetry */
} RawAimState;

static const uint8_t ORIG_BYTES[HOOK_LEN] = {
    0xc5, 0xf8, 0x10, 0x43, 0x30, 0xc5, 0xf8, 0x59, 0x03, 0xc5, 0xf8, 0x11, 0x03
};
/* tools/gta6/cave.s assembled at 0x8f6a000 (state 0xe7c2100, camtime 0xe799610, ret 0x4b97490). */
static const uint8_t CAVE_BYTES[194] = {
    0xc5, 0xf8, 0x10, 0x43, 0x30, 0xc5, 0xf8, 0x59, 0x03, 0xc5, 0xf8, 0x11,
    0x03, 0x50, 0x48, 0x8d, 0x05, 0xeb, 0x80, 0x85, 0x05, 0xff, 0x40, 0x18,
    0xc5, 0xf8, 0x10, 0x43, 0x30, 0xc5, 0xf8, 0x11, 0x40, 0x30, 0x81, 0x38,
    0x36, 0x57, 0x41, 0x52, 0x0f, 0x85, 0x8e, 0x00, 0x00, 0x00, 0x83, 0x78,
    0x04, 0x00, 0x74, 0x22, 0x51, 0x8b, 0x48, 0x1c, 0x3b, 0x48, 0x20, 0x74,
    0x2e, 0x89, 0x48, 0x20, 0xc5, 0xfa, 0x7e, 0x40, 0x08, 0xc5, 0xf9, 0xd6,
    0x40, 0x10, 0xc5, 0xf8, 0x57, 0xc0, 0xc5, 0xf9, 0xd6, 0x40, 0x28, 0x59,
    0xeb, 0x66, 0xc5, 0xfa, 0x7e, 0x40, 0x08, 0xc5, 0xf9, 0xd6, 0x40, 0x10,
    0xc5, 0xf8, 0x57, 0xc0, 0xc5, 0xf9, 0xd6, 0x40, 0x28, 0xeb, 0x51, 0x8b,
    0x0d, 0x9f, 0xf5, 0x82, 0x05, 0x3b, 0x48, 0x24, 0x74, 0x1d, 0x89, 0x48,
    0x24, 0xc5, 0xfa, 0x7e, 0x40, 0x08, 0xc5, 0xfa, 0x7e, 0x48, 0x10, 0xc5,
    0xf8, 0x5c, 0xd1, 0xc5, 0xf9, 0xd6, 0x40, 0x10, 0xc5, 0xf9, 0xd6, 0x50,
    0x28, 0xeb, 0x05, 0xc5, 0xfa, 0x7e, 0x50, 0x28, 0xc5, 0xf8, 0x10, 0x03,
    0xc5, 0xf8, 0x58, 0xc2, 0xc5, 0xf8, 0x11, 0x03, 0x83, 0x78, 0x04, 0x02,
    0x74, 0x07, 0xc4, 0xe2, 0x79, 0x17, 0xd2, 0x74, 0x0a, 0xc7, 0x83, 0xc0,
    0x03, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3f, 0x59, 0x58, 0xe9, 0xce, 0xd3,
    0xc2, 0xfb
};

static int g_state = GTA6_ST_OFF;
static pid_t g_pid = -1, g_bad_pid = -1;   /* g_bad_pid: version mismatch, don't retry this process */
static uint64_t g_base, g_dmap, g_cr3, g_state_pa;
static int g_hooked;                       /* our jump + cave are in this process */
static int g_hooks_allowed = 1;
static uint32_t g_enabled_val;
static int g_hook_live, g_in_vehicle = -1;
static uint32_t g_vclass;
static uint64_t g_veh;                     /* CVehicle* while in a vehicle with a known class, else 0 */
static uint64_t g_last_try_ns, g_last_poll_ns, g_last_call_ns, g_last_cave_ns, g_hit_change_ns, g_last_mouse_ns;
static uint32_t g_last_hits, g_reset_seq;
/* v22 read-only telemetry sampled in gta6_poll (frame_hits / g_camtime_ms). */
static uint32_t g_tel_hits, g_tel_camtime, g_tel_cave_last;
static int g_tel_camtime_valid, g_tel_rate_x10;
static float g_tel_zoom_x, g_tel_zoom_y; static int g_tel_zoom_valid;
static uint64_t g_tel_zoom_ns;              /* v27: zoom sample time */
static KbmV27Lock g_zoom_lock;              /* v27 look-lock streak */
static KbmV27Stats g_zoom_stats;            /* v27 CAMERA-ZOOM window */
static KbmV27Decision g_zoom_last;          /* v27 last feed decision */
static int g_zoom_last_valid;
/* float -> milli without UB on NaN/huge: out-of-range sentinel keeps
 * the kbm_v27 range gate as the single place that rejects it. */
static int zoom_milli(float z) {
    if (z != z) return 99999;               /* NaN */
    if (z > 10.0f) return 99999;
    if (z < -10.0f) return -99999;
    return (int)(z * 1000.0f);
}
static uint32_t g_tel_prev_hits;
static uint64_t g_tel_prev_ns;
static uint32_t g_tel_prev_camtime;
static uint64_t g_camtime_change_ns;
static double g_acc_yaw, g_acc_pitch;

static uint64_t mono(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static int title_of(pid_t pid, char out[16]) {
    uint8_t info[0x100];
    memset(info, 0, sizeof(info));
    if (sceKernelGetAppInfo(pid, info)) return -1;
    for (size_t i = 0; i + 9 <= sizeof(info); i++) {
        size_t k;
        for (k = 0; k < 9; k++) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9')) break;
        }
        if (k == 9) { memcpy(out, info + i, 9); out[9] = '\0'; return 0; }
    }
    return -1;
}

static pid_t find_gta(void) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t sz = 0;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !sz) return -1;
    sz += sz / 4;
    uint8_t *buf = malloc(sz);
    if (!buf) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    pid_t found = -1;
    char tid[16];
    for (uint8_t *p = buf; p < buf + sz;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid <= 0 || strncmp(ki->ki_comm, "eboot.bin", 9)) continue;
        if (!title_of(ki->ki_pid, tid) && !strcmp(tid, GTA6_TITLE_ID)) { found = ki->ki_pid; break; }
    }
    free(buf);
    return found;
}

/* v31: read-only collection may see any GTA VI family title
 * (PPSA01547/PPSA29660 included); the hook path above stays
 * PPSA38500-only. More than one family process = ambiguous: refuse
 * instead of guessing. Returns pid and the real title read. */
static pid_t find_gta_family_collect(char tid_out[16]) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t sz = 0;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !sz) return -1;
    sz += sz / 4;
    uint8_t *buf = malloc(sz);
    if (!buf) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    KbmV31Candidate cands[8];
    char tids[8][16];
    size_t nc = 0;
    for (uint8_t *p = buf; p < buf + sz && nc < 8;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid <= 0 || strncmp(ki->ki_comm, "eboot.bin", 9)) continue;
        if (title_of(ki->ki_pid, tids[nc])) continue;
        if (!kbm_v31_is_family_title(tids[nc])) continue;
        cands[nc].pid = (int)ki->ki_pid;
        cands[nc].title_id = tids[nc];
        nc++;
    }
    int pid = kbm_v31_select_candidate(cands, nc, 1);
    if (pid > 0 && tid_out) {
        for (size_t i = 0; i < nc; i++)
            if (cands[i].pid == pid) {
                snprintf(tid_out, 16, "%s", tids[i]);
                break;
            }
    }
    free(buf);
    return (pid_t)pid;
}

static uint64_t proc_cr3(pid_t pid, uint64_t *dmap) {
    intptr_t proc = kernel_get_proc(pid);
    if (!proc || !KERNEL_OFFSET_VMSPACE_VM_PMAP) return 0;
    uint64_t vms = (uint64_t)kernel_getlong(proc + KERNEL_OFFSET_PROC_P_VMSPACE);
    uint64_t d[2];
    if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof(d))) return 0;
    if (dmap) *dmap = d[0] - d[1];
    return d[1];
}

/* Same process, same address space: guards every write against a game that closed
 * (its page tables would be freed and reused). */
static int alive(void) {
    return g_pid > 0 && proc_cr3(g_pid, NULL) == g_cr3;
}

/* CR3/DMAP primitives with explicit context: the v25 scanner worker
 * snapshots identity and must not race g_cr3/g_dmap detach. */
static uint64_t v2p_ctx(uint64_t cr3, uint64_t dmap, uint64_t va, uint64_t *lim) {
    uint64_t e = cr3 & 0x000ffffffffff000ull;
    for (int sh = 39; sh >= 12; sh -= 9) {
        e = (uint64_t)kernel_getlong((intptr_t)(dmap + e + ((va >> sh) & 0x1ff) * 8));
        if (!(e & 1)) return (uint64_t)-1;
        if ((e & 0x80) || sh == 12) {
            e &= (1ull << 52) - (1ull << sh);
            e |= va & ((1ull << sh) - 1);
            if (lim) *lim = (e | ((1ull << sh) - 1)) + 1;
            return e;
        }
        e &= 0x000ffffffffff000ull;
    }
    return (uint64_t)-1;
}

static int phys_rw_ctx(uint64_t cr3, uint64_t dmap, uint64_t va, void *buf, size_t len, int wr) {
    uint8_t *p = buf;
    while (len) {
        uint64_t lim = 0, pa = v2p_ctx(cr3, dmap, va, &lim);
        if (pa == (uint64_t)-1) return -1;
        size_t c = (size_t)(lim - pa);
        if (c > len) c = len;
        int r = wr ? kernel_copyin(p, (intptr_t)(dmap + pa), c) : kernel_copyout((intptr_t)(dmap + pa), p, c);
        if (r) return -1;
        va += c; p += c; len -= c;
    }
    return 0;
}

static uint64_t v2p(uint64_t va, uint64_t *lim) { return v2p_ctx(g_cr3, g_dmap, va, lim); }
static int phys_rw(uint64_t va, void *buf, size_t len, int wr) {
    return phys_rw_ctx(g_cr3, g_dmap, va, buf, len, wr);
}

/* State fields: one cached physical address (64 bytes, one page), one kernel call per access. */
static int state_rw(size_t off, void *buf, size_t len, int wr) {
    if (!g_state_pa) return -1;
    intptr_t a = (intptr_t)(g_dmap + g_state_pa + off);
    return wr ? kernel_copyin(buf, a, len) : kernel_copyout(a, buf, len);
}

static int all_zero(const uint8_t *b, size_t n) {
    for (size_t i = 0; i < n; ++i) if (b[i]) return 0;
    return 1;
}

static void build_jump(uint8_t out[HOOK_LEN]) {
    int32_t rel = (int32_t)((int64_t)CAVE_RVA - ((int64_t)HOOK_RVA + 5));
    out[0] = 0xe9;
    memcpy(out + 1, &rel, 4);
    memset(out + 5, 0x90, HOOK_LEN - 5);
}

static void detach_locked(const char *why) {
    if (g_pid > 0) RLOG("detached (%s)\n", why);
    g_pid = -1; g_base = g_cr3 = g_state_pa = 0;
    g_hooked = 0; g_enabled_val = 0; g_hook_live = 0;
    g_tel_camtime_valid = 0; g_tel_rate_x10 = 0; g_tel_prev_ns = 0; g_tel_zoom_valid = 0;
    g_tel_zoom_ns = 0; kbm_v27_lock_init(&g_zoom_lock); g_zoom_last_valid = 0;
    g_in_vehicle = -1; g_vclass = 0; g_veh = 0; g_last_mouse_ns = 0;
    g_state = GTA6_ST_WAITING;
}

static void set_enabled_locked(uint32_t en) {
    if (!g_hooked || g_enabled_val == en) return;
    if (!en && !alive()) { detach_locked("game closed"); return; }   /* the game may be gone: write nothing */
    if (state_rw(0x04, &en, 4, 1) == 0) g_enabled_val = en;
}

static void bump_reset_locked(void) {
    if (!g_hooked) return;
    ++g_reset_seq;
    state_rw(0x1c, &g_reset_seq, 4, 1);
}

/* Install the hook. Every spot is read and checked first. Returns the new state. */
static int try_hook_locked(void) {
    uint8_t cur[HOOK_LEN], jump[HOOK_LEN], cave[sizeof(CAVE_BYTES)];
    RawAimState st;
    build_jump(jump);
    if (phys_rw(g_base + HOOK_RVA, cur, HOOK_LEN, 0) ||
        phys_rw(g_base + CAVE_RVA, cave, sizeof(cave), 0) ||
        phys_rw(g_base + STATE_RVA, &st, sizeof(st), 0)) return GTA6_ST_BLOCKED;
    int ours = !memcmp(cur, jump, HOOK_LEN);
    int cave_ok = all_zero(cave, sizeof(cave)) || !memcmp(cave, CAVE_BYTES, sizeof(cave));
    int state_ok = all_zero((const uint8_t *)&st, sizeof(st)) || st.magic == RAW_MAGIC;
    if (ours && memcmp(cave, CAVE_BYTES, sizeof(cave))) {
        RLOG("our jump is there but the cave at +0x%llx differs (old v23 cave or another patch): restart the game, never overwrite live code\n",
             (unsigned long long)CAVE_RVA);
        return GTA6_ST_BLOCKED;
    }
    if (!cave_ok || !state_ok) {
        RLOG("raw aim OFF: %s at +0x%llx is used by another patch (VI-Patch \"No clothing\" uses this space). "
             "Vehicle detection still works\n", !cave_ok ? "code space" : "state memory",
             (unsigned long long)(!cave_ok ? CAVE_RVA : STATE_RVA));
        return GTA6_ST_BLOCKED;
    }
    memset(&st, 0, sizeof(st));
    st.magic = RAW_MAGIC;
    st.reset_req = g_reset_seq = 1;
    g_acc_yaw = g_acc_pitch = 0.0;
    uint8_t chk[sizeof(CAVE_BYTES)];
    if (phys_rw(g_base + STATE_RVA, &st, sizeof(st), 1) ||
        phys_rw(g_base + CAVE_RVA, (void *)CAVE_BYTES, sizeof(CAVE_BYTES), 1) ||
        phys_rw(g_base + CAVE_RVA, chk, sizeof(chk), 0) || memcmp(chk, CAVE_BYTES, sizeof(chk))) {
        RLOG("could not write the cave/state: raw aim off\n");
        return GTA6_ST_BLOCKED;
    }
    if (!ours && (phys_rw(g_base + HOOK_RVA, jump, HOOK_LEN, 1) ||
                  phys_rw(g_base + HOOK_RVA, cur, HOOK_LEN, 0) || memcmp(cur, jump, HOOK_LEN))) {
        RLOG("could not write the hook: raw aim off\n");
        return GTA6_ST_BLOCKED;
    }
    uint64_t lim = 0;
    uint64_t pa = v2p(g_base + STATE_RVA, &lim);
    if (pa == (uint64_t)-1 || lim - pa < sizeof(RawAimState)) return GTA6_ST_BLOCKED;
    g_state_pa = pa;
    g_hooked = 1;
    g_enabled_val = 0;
    g_last_hits = 0;
    g_hit_change_ns = 0;
    RLOG("raw aim hook %s (cave +0x%llx, state +0x%llx)\n", ours ? "found from an earlier run" : "installed",
         (unsigned long long)CAVE_RVA, (unsigned long long)STATE_RVA);
    return GTA6_ST_ATTACHED;
}

static void try_attach_locked(void) {
    pid_t pid = find_gta();
    if (pid <= 0) return;
    if (pid == g_bad_pid) { g_state = GTA6_ST_UNSUPPORTED; return; }
    uint32_t h = 0;
    if (kernel_dynlib_handle(pid, "eboot.bin", &h)) return;
    intptr_t b = kernel_dynlib_mapbase_addr(pid, h);
    if (b <= 0) return;
    uint64_t dmap = 0, cr3 = proc_cr3(pid, &dmap);
    if (!cr3) {
        RLOG("no page-table access on this firmware: GTA VI extras off\n");
        g_bad_pid = pid;
        g_state = GTA6_ST_UNSUPPORTED;
        return;
    }
    g_pid = pid; g_base = (uint64_t)b; g_cr3 = cr3; g_dmap = dmap;
    /* Version check, read only: the hook site holds the original bytes or our jump. */
    uint8_t cur[HOOK_LEN], jump[HOOK_LEN];
    build_jump(jump);
    if (phys_rw(g_base + HOOK_RVA, cur, HOOK_LEN, 0) ||
        (memcmp(cur, ORIG_BYTES, HOOK_LEN) && memcmp(cur, jump, HOOK_LEN))) {
        RLOG("pid %d: camera code doesn't match v01.002.001 (other game version, or another mod hooks the "
             "camera): GTA VI extras off, nothing written\n", (int)pid);
        g_bad_pid = pid;
        g_pid = -1;
        g_state = GTA6_ST_UNSUPPORTED;
        return;
    }
    RLOG("GTA VI pid %d base 0x%llx (v01.002.001)\n", (int)pid, (unsigned long long)g_base);
    g_state = g_hooks_allowed ? try_hook_locked() : GTA6_ST_DETECT;
}

static void read_vehicle_locked(void) {
    uint64_t dir = 0, veh = 0, vt = 0;
    uint8_t inveh = 0;
    if (phys_rw(g_base + CAM_DIR_RVA, &dir, 8, 0) || dir < 0x400000ull || (dir & 7) ||
        phys_rw(dir + DIR_INVEH, &inveh, 1, 0)) {
        g_in_vehicle = -1; g_vclass = 0; g_veh = 0;
        return;
    }
    int now_in = inveh ? 1 : 0;
    uint32_t cls = 0;
    if (now_in && !phys_rw(dir + DIR_VEHICLE, &veh, 8, 0) && veh >= 0x400000ull && !(veh & 7) &&
        !phys_rw(veh, &vt, 8, 0) && vt >= g_base + RELRO_LO && vt < g_base + RELRO_HI)
        cls = (uint32_t)(vt - g_base);
    g_veh = cls ? veh : 0;
    if (now_in != g_in_vehicle || cls != g_vclass) {
        int l = cls ? learned_locked(cls) : -1;   /* g_lock6 already held by gta6_poll */
        if (now_in) RLOG("in a vehicle (class %08x%s%s)\n", cls, l >= 0 ? ", learned: " : "", l >= 0 ? layer_word(l) : "");
        else if (g_in_vehicle == 1) RLOG("on foot\n");
    }
    g_in_vehicle = now_in;
    g_vclass = cls;
}

/* ---------------------------------------------------------- v0.27 gear finder */
/* Read only. Record: GearScanHdr then GTA6_SCAN_LEN bytes of the CVehicle; a 4 KB
 * page that can't be read is filled with 0xEE and flagged in page_bad. */
#include <fcntl.h>
typedef struct {
    uint32_t magic;        /* 'GSC1' */
    uint32_t len;          /* bytes after the header */
    uint64_t t_ms;         /* monotonic */
    uint64_t veh;          /* CVehicle address */
    uint32_t cls;          /* vtable RVA */
    uint8_t  r2, l2, lx, wheel_gear;
    uint32_t page_bad;     /* bit i: page i unreadable */
    uint32_t seq;
} GearScanHdr;
static int g_scan_fd = -1;
static uint32_t g_scan_seq, g_scan_bytes;
static uint64_t g_scan_last_ns;
static volatile int g_in_r2, g_in_l2, g_in_lx = 128, g_in_gear;
static uint8_t g_scan_buf[GTA6_SCAN_LEN];

void gta6_note_input(int r2, int l2, int lx, int wheel_gear) { g_in_r2 = r2; g_in_l2 = l2; g_in_lx = lx; g_in_gear = wheel_gear; }

static void scan_stop_locked(const char *why) {
    if (g_scan_fd < 0) return;
    close(g_scan_fd);
    g_scan_fd = -1;
    RLOG("gear finder stopped (%s): %u snapshots, %u KB\n", why, (unsigned)g_scan_seq, (unsigned)(g_scan_bytes / 1024));
}

static void scan_step_locked(uint64_t now) {
    if (g_scan_fd < 0 || !g_veh || g_in_vehicle != 1) return;
    if (now - g_scan_last_ns < 250000000ull) return;
    g_scan_last_ns = now;
    GearScanHdr h;
    memset(&h, 0, sizeof(h));
    h.magic = 0x31435347u; h.len = GTA6_SCAN_LEN; h.t_ms = now / 1000000ull;
    h.veh = g_veh; h.cls = g_vclass;
    h.r2 = (uint8_t)g_in_r2; h.l2 = (uint8_t)g_in_l2; h.lx = (uint8_t)g_in_lx; h.wheel_gear = (uint8_t)g_in_gear;
    h.seq = g_scan_seq;
    for (uint32_t pg = 0; pg < GTA6_SCAN_LEN / 4096; ++pg) {
        uint64_t va = g_veh + pg * 4096ull;
        uint32_t chunk = 4096 - (uint32_t)(va & 4095);   /* first chunk may be short: split at real page ends */
        uint8_t *dst = g_scan_buf + pg * 4096;
        if (phys_rw(va, dst, chunk, 0)) { memset(dst, 0xEE, chunk); h.page_bad |= 1u << pg; }
        if (chunk < 4096 && phys_rw(va + chunk, dst + chunk, 4096 - chunk, 0)) { memset(dst + chunk, 0xEE, 4096 - chunk); h.page_bad |= 1u << pg; }
    }
    if (write(g_scan_fd, &h, sizeof(h)) != (ssize_t)sizeof(h) ||
        write(g_scan_fd, g_scan_buf, sizeof(g_scan_buf)) != (ssize_t)sizeof(g_scan_buf)) {
        scan_stop_locked("write failed");
        return;
    }
    ++g_scan_seq;
    g_scan_bytes += (uint32_t)(sizeof(h) + sizeof(g_scan_buf));
    if (g_scan_seq == 1) RLOG("gear finder: first snapshot (vehicle 0x%llx class %08x)\n", (unsigned long long)g_veh, g_vclass);
    if (g_scan_bytes + sizeof(h) + sizeof(g_scan_buf) > GTA6_SCAN_MAX) scan_stop_locked("file full");
}

int gta6_gearscan(int action, const char *path, char *msg, size_t n) {
    pthread_mutex_lock(&g_lock6);
    if (action == 1) {
        scan_stop_locked("restarted");
        g_scan_fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
        g_scan_seq = 0; g_scan_bytes = 0; g_scan_last_ns = 0;
        if (g_scan_fd < 0) RLOG("gear finder: can't create %s\n", path);
        else RLOG("gear finder started (read only) -> %s\n", path);
    } else if (action == 0) {
        scan_stop_locked("stopped from the web page");
    }
    int on = g_scan_fd >= 0;
    if (msg && n)
        snprintf(msg, n, "%s|%u|%u|%s|%d|%08x", on ? "on" : "off", (unsigned)g_scan_seq, (unsigned)(g_scan_bytes / 1024),
                 gta6_state_name(g_state), g_pid > 0 ? g_in_vehicle : -1, g_vclass);
    pthread_mutex_unlock(&g_lock6);
    return on;
}

void gta6_poll(uint64_t now, int is_gta6, int hooks_allowed) {
    pthread_mutex_lock(&g_lock6);
    /* v26: frame_hits telemetry every 16 ms while hooked, so hook_age
     * (the hysteresis input) is quantized by ~16 ms instead of the old
     * 150 ms poll -- a 250 ms hitch is now measured, not guessed.
     * Vehicle/camtime/zoom/scan keep the v22 cadence (150 ms live,
     * 50 ms returning) via slow_due below. Bounded read-only sampling
     * under g_lock6; the report path no longer syscalls per report
     * (v26 accumulator flushes at injector rate), so net calls drop. */
    uint64_t call_gate = g_hooked ? 16000000ull
                                  : (g_hook_live ? 50000000ull : 16000000ull);
    if (now - g_last_call_ns < call_gate) { pthread_mutex_unlock(&g_lock6); return; }
    g_last_call_ns = now;
    g_hooks_allowed = hooks_allowed;
    if (!is_gta6) {
        /* Left the game (PS5 menu, another app). Only write if the same process is still there. */
        if (g_hooked && g_enabled_val && alive()) set_enabled_locked(0);
        g_hook_live = 0;
        if (g_pid > 0 && !alive()) detach_locked("game closed");
        if (g_pid <= 0) g_state = GTA6_ST_OFF;                  /* shown as off outside the game */
        else if (g_state == GTA6_ST_ACTIVE) g_state = GTA6_ST_ATTACHED;
        pthread_mutex_unlock(&g_lock6);
        return;
    }
    if (g_pid <= 0) {
        if (g_state == GTA6_ST_OFF) g_state = GTA6_ST_WAITING;
        if (now - g_last_try_ns >= 2000000000ull) { g_last_try_ns = now; try_attach_locked(); }
        pthread_mutex_unlock(&g_lock6);
        return;
    }
    int slow_due = now - g_last_poll_ns >= (g_hook_live ? 150000000ull : 50000000ull);
    if (!slow_due && !g_hooked) { pthread_mutex_unlock(&g_lock6); return; }
    if (slow_due) g_last_poll_ns = now;
    if (!alive()) { detach_locked("game closed"); pthread_mutex_unlock(&g_lock6); return; }

    /* Setting changed while attached (slow cadence, as v22) */
    if (slow_due) {
        if (hooks_allowed && !g_hooked && g_state == GTA6_ST_DETECT) g_state = try_hook_locked();
        if (hooks_allowed && g_hooked && g_state == GTA6_ST_DETECT) g_state = GTA6_ST_ATTACHED;
        if (!hooks_allowed && g_hooked) {
            set_enabled_locked(0);   /* the cave then runs the game's own three instructions: same as unhooked */
            if (g_state == GTA6_ST_ATTACHED || g_state == GTA6_ST_ACTIVE) g_state = GTA6_ST_DETECT;
        }
    }

    if (g_hooked) {
        /* frame_hits (0x18) .. zoom_y (0x34) in one read. v27: the
         * zoom pair rides the 16 ms telemetry cadence (was 150 ms),
         * so the scale decision is never a stale ADS transition. */
        uint32_t tel[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        if (state_rw(0x18, tel, sizeof(tel), 0)) { detach_locked("state unreadable"); pthread_mutex_unlock(&g_lock6); return; }
        uint32_t hits = tel[0];
        g_tel_hits = hits;
        g_tel_cave_last = tel[3];
        if (g_tel_prev_ns && now > g_tel_prev_ns) {
            uint64_t dh = hits - g_tel_prev_hits;   /* unsigned wrap-safe */
            uint64_t dt_ms = (now - g_tel_prev_ns) / 1000000ull;
            if (dt_ms >= 50) {   /* v26: rate only on a stable window */
                g_tel_rate_x10 = (int)(dh * 10000ull / dt_ms);
                g_tel_prev_hits = hits;
                g_tel_prev_ns = now;
            }
        } else { g_tel_prev_hits = hits; g_tel_prev_ns = now; }
        if (slow_due) {
            /* g_camtime_ms: read-only sample of the known RVA; failure just
             * marks the value invalid, it never blocks detection/raw aim. */
            uint32_t ct = 0;
            g_tel_camtime_valid = phys_rw(g_base + CAMTIME_RVA, &ct, 4, 0) == 0;
            if (g_tel_camtime_valid) {
                g_tel_camtime = ct;
                if (ct != g_tel_prev_camtime) { g_tel_prev_camtime = ct; g_camtime_change_ns = now; }
            }
        }
        if (hits != g_last_hits) { g_last_hits = hits; g_hit_change_ns = now; }
        {   /* v27 zoom sample from the same read (tel[6..7] = 0x30/0x34) */
            float z[2];
            memcpy(z, &tel[6], sizeof(z));
            g_tel_zoom_x = z[0]; g_tel_zoom_y = z[1];
            g_tel_zoom_valid = 1;
            g_tel_zoom_ns = now;
            int hook_age = g_hit_change_ns
                ? (int)((now - g_hit_change_ns) / 1000000ull) : -1;
            kbm_v27_lock_feed(&g_zoom_lock, 1, zoom_milli(z[0]),
                              zoom_milli(z[1]), 0, hook_age);
        }
        /* v26: menu/idle is declared only after 500 ms of silence
         * (hysteresis holds raw ownership through it; see kbm_v26). */
        g_hook_live = g_hit_change_ns && now - g_hit_change_ns < 500000000ull;
        if (now - g_last_cave_ns >= 1000000000ull) {   /* someone overwrote the cave? */
            g_last_cave_ns = now;
            uint8_t chk[sizeof(CAVE_BYTES)];
            if (!phys_rw(g_base + CAVE_RVA, chk, sizeof(chk), 0) && memcmp(chk, CAVE_BYTES, sizeof(chk))) {
                phys_rw(g_base + HOOK_RVA, (void *)ORIG_BYTES, HOOK_LEN, 1);
                RLOG("another patch overwrote the raw aim cave: hook removed, raw aim off\n");
                g_hooked = 0; g_state_pa = 0; g_enabled_val = 0; g_hook_live = 0;
                g_state = GTA6_ST_BLOCKED;
            }
        }
    }
    if (slow_due) {
        read_vehicle_locked();
        scan_step_locked(now);
    }
    pthread_mutex_unlock(&g_lock6);
}

int gta6_set_wanted(int want) { return gta6_set_wanted_ex(want, 0, 0); }

/* v26: hold_silent=1 is the bridge hysteresis saying raw still owns
 * the mouse through a silent hook (<=500 ms); the cave stays enabled
 * so the buffered flush lands when frames return, with no reset
 * bump. mouse_recent drives the vehicle look-around hold (reports
 * now land in the accumulator, not directly in feed). */
int gta6_set_wanted_ex(int want, int hold_silent, int mouse_recent) {
    pthread_mutex_lock(&g_lock6);
    int on = want && g_hooked && g_hooks_allowed && (g_hook_live || hold_silent);
    uint32_t en = 0;
    if (on) {
        int hold = g_in_vehicle == 1 &&
                   (mouse_recent ||
                    (g_last_mouse_ns && mono() - g_last_mouse_ns < VEH_HOLD_NS));
        en = hold ? 2u : 1u;
    }
    if (on && g_enabled_val == 0) bump_reset_locked();   /* resync: no jump from deltas made while off */
    set_enabled_locked(en);
    if (g_hooked && (g_state == GTA6_ST_ATTACHED || g_state == GTA6_ST_ACTIVE))
        g_state = on ? GTA6_ST_ACTIVE : GTA6_ST_ATTACHED;
    pthread_mutex_unlock(&g_lock6);
    return on;
}

void gta6_info(Gta6Info *o) {
    pthread_mutex_lock(&g_lock6);
    o->state = g_state;
    o->in_vehicle = g_pid > 0 ? g_in_vehicle : -1;
    o->in_menu = g_hooked ? !g_hook_live : -1;
    o->vehicle_class = g_vclass;
    o->learned_layer = g_vclass ? learned_locked(g_vclass) : -1;
    o->frame_hits = g_tel_hits;
    o->frame_hits_rate_hz_x10 = g_tel_rate_x10;
    o->camtime_ms = g_tel_camtime;
    o->camtime_valid = g_hooked && g_tel_camtime_valid;
    o->cave_last_time_ms = g_tel_cave_last;
    o->hook_live = g_hook_live;
    o->zoom_x_milli = g_tel_zoom_valid ? zoom_milli(g_tel_zoom_x) : 0;
    o->zoom_y_milli = g_tel_zoom_valid ? zoom_milli(g_tel_zoom_y) : 0;
    o->zoom_valid = g_hooked && g_tel_zoom_valid;
    o->zoom_age_ms = g_tel_zoom_ns
        ? (int)((mono() - g_tel_zoom_ns) / 1000000ull) : -1;
    o->zoom_usable = g_zoom_last_valid ? g_zoom_last.zoom_usable : 0;
    o->zoom_scale_x_milli = g_zoom_last_valid ? g_zoom_last.scale_x_milli : 1000;
    o->zoom_scale_y_milli = g_zoom_last_valid ? g_zoom_last.scale_y_milli : 1000;
    o->zoom_user_pct = g_zoom_last_valid ? g_zoom_last.user_pct : 100;
    o->zoom_context = g_zoom_last_valid ? (int)g_zoom_last.context : KBM_V27_CTX_HIP;
    o->zoom_source = g_zoom_last_valid ? (int)g_zoom_last.source : KBM_V27_SRC_FALLBACK;
    o->zoom_reason = g_zoom_last_valid ? (int)g_zoom_last.reason : KBM_V27_REASON_NO_SAMPLE;
    {
        uint64_t now = mono();
        o->hook_age_ms = g_hit_change_ns ? (int)((now - g_hit_change_ns) / 1000000ull) : -1;
        o->camtime_age_ms = (g_hooked && g_tel_camtime_valid && g_camtime_change_ns)
            ? (int)((now - g_camtime_change_ns) / 1000000ull) : -1;
    }
    pthread_mutex_unlock(&g_lock6);
}

static void feed_rad_locked(int dx_milli, int dy_milli, double rad_per_count,
                            int yratio, int ads_pct, int scope_pct,
                            int vehicle_pct, int invert_y, int ads_active) {
    if (yratio < 25) yratio = 25; else if (yratio > 400) yratio = 400;
    /* v27: one zoom source. The measured game zoom (when plausible
     * and fresh) scales the delta; the context preference is applied
     * exactly once on top. Fallback/lock are declared in the decision
     * and counted for the CAMERA-ZOOM log. */
    uint64_t now = mono();
    KbmV27Input zin;
    memset(&zin, 0, sizeof(zin));
    zin.zoom_valid = g_hooked && g_tel_zoom_valid;
    zin.zoom_x_milli = zoom_milli(g_tel_zoom_x);
    zin.zoom_y_milli = zoom_milli(g_tel_zoom_y);
    zin.sample_age_ms = g_tel_zoom_ns
        ? (int)((now - g_tel_zoom_ns) / 1000000ull) : -1;
    zin.hook_age_ms = g_hit_change_ns
        ? (int)((now - g_hit_change_ns) / 1000000ull) : -1;
    zin.zero_streak = g_zoom_lock.zero_streak;
    zin.ads_active = ads_active;
    zin.in_vehicle = g_in_vehicle == 1;
    zin.ads_pct = ads_pct;
    zin.scope_pct = scope_pct;
    zin.vehicle_pct = vehicle_pct;
    KbmV27Decision zd = kbm_v27_decide(&zin);
    g_zoom_last = zd;
    g_zoom_last_valid = 1;
    kbm_v27_stats_flush(&g_zoom_stats, &zin, &zd, dx_milli, dy_milli);
    if (zd.source == KBM_V27_SRC_LOCK_ZERO) return; /* look lock: sum nothing */
    double rx = rad_per_count * (zd.scale_x_milli / 1000.0);
    double ry = rad_per_count * (zd.scale_y_milli / 1000.0) * yratio / 100.0;
    g_acc_yaw -= dx_milli / 1000.0 * rx;
    g_acc_pitch += (invert_y ? dy_milli : -dy_milli) / 1000.0 * ry;
    if (fabs(g_acc_yaw) > 1000.0 || fabs(g_acc_pitch) > 1000.0) {
        /* v21 reset order: bump reset_req FIRST. The cave then syncs
         * prev=current and applies no delta; only then zero the
         * accumulator. The old order (zero, then reset) let a game
         * frame between the writes apply ~1000 rad of spin. */
        bump_reset_locked();
        float z[2] = {0.0f, 0.0f};
        g_acc_yaw = g_acc_pitch = 0.0;
        state_rw(0x08, z, sizeof(z), 1);
        bump_reset_locked();
    } else {
        float pair[2] = {(float)g_acc_yaw, (float)g_acc_pitch};
        state_rw(0x08, pair, sizeof(pair), 1);
    }
}

void gta6_feed_milli(int dx_milli, int dy_milli, int sens, int yratio, int ads_pct, int invert_y, int l2_held) {
    if (!dx_milli && !dy_milli) return;
    pthread_mutex_lock(&g_lock6);
    if (!g_hooked || !g_enabled_val) { pthread_mutex_unlock(&g_lock6); return; }
    g_last_mouse_ns = mono();
    if (sens < 1) sens = 1; else if (sens > 50) sens = 50;
    feed_rad_locked(dx_milli, dy_milli, SENS_SCALE * sens, yratio, ads_pct, 100, 100, invert_y, l2_held);
    pthread_mutex_unlock(&g_lock6);
}

void gta6_feed_cm360(int dx_milli, int dy_milli, int cm360_x10, int dpi,
                     int yratio, int ads_pct, int invert_y, int ads_active) {
    gta6_feed_cm360_ex(dx_milli, dy_milli, cm360_x10, dpi, yratio,
                       ads_pct, 100, 100, invert_y, ads_active);
}

void gta6_feed_cm360_ex(int dx_milli, int dy_milli, int cm360_x10, int dpi,
                        int yratio, int ads_pct, int scope_pct,
                        int vehicle_pct, int invert_y, int ads_active) {
    if (!dx_milli && !dy_milli) return;
    pthread_mutex_lock(&g_lock6);
    if (!g_hooked || !g_enabled_val) { pthread_mutex_unlock(&g_lock6); return; }
    g_last_mouse_ns = mono();
    double rad;
    if (cm360_x10 >= 10 && cm360_x10 <= 1000 && dpi >= 100 && dpi <= 32000) {
        /* rad/count = 2pi / counts-per-360; counts = cm/2.54 * dpi */
        rad = 6.283185307179586 / ((cm360_x10 / 10.0 / 2.54) * dpi);
    } else {
        rad = SENS_SCALE * 8;   /* legacy fallback, documented */
    }
    feed_rad_locked(dx_milli, dy_milli, rad, yratio, ads_pct, scope_pct, vehicle_pct, invert_y, ads_active);
    pthread_mutex_unlock(&g_lock6);
}

void gta6_feed(int dx, int dy, int sens, int yratio, int ads_pct, int invert_y, int l2_held) {
    gta6_feed_milli(dx * 1000, dy * 1000, sens, yratio, ads_pct, invert_y, l2_held);
}

int gta6_zoom_log_take(char *buf, size_t n) {
    pthread_mutex_lock(&g_lock6);
    KbmV27Stats win;
    kbm_v27_stats_window_take(&g_zoom_stats, &win);
    pthread_mutex_unlock(&g_lock6);
    if (!kbm_v27_stats_window_active(&win)) return 0;
    kbm_v27_format_log(buf, n, &win);
    return 1;
}

/* ------------------------------------------------ v25 E x F scanner backend
 * Read-only scene capture. vmmap = page-table walk (present user pages,
 * coalesced) classified by kernel_get_vmem_protection: prot==4 (XO
 * retail .text) and DEVICE/cache-disabled ranges are excluded and are
 * NEVER read through DMAP. The reader is the guarded policy from
 * kbm_exf_collect over phys_rw_ctx (same CR3/DMAP primitives as the
 * camera hook), identity revalidated per 64 KiB chunk. Only page
 * hashes are retained. Worker thread; g_lock6 is never held while
 * scanning, so poll/feed keep running. */
static KbmExfSession g_exf;
static int g_exf_init;
static pthread_mutex_t g_exf_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_exf_cancel;
static pthread_t g_exf_thread;

/* v28: session persistence (hashes only) so the 2-boot collection
 * survives closing LUNA / rebooting / reinstalling the PKG. */
static const char *exf_session_path(void) {
    /* Hardcoded: getenv would be a new payload import (E04 lesson). */
    return "/data/ps5-control-hub/exf-session.bin";
}
static void exf_persist_locked(void) {
    size_t cap = kbm_v28_session_blob_size(&g_exf);
    if (!cap) {
        g_exf.persisted = 0;
        snprintf(g_exf.persist_reason, sizeof g_exf.persist_reason,
                 "save_refused:too_big");
        return;
    }
    uint8_t *blob = malloc(cap);
    if (!blob) {
        g_exf.persisted = 0;
        snprintf(g_exf.persist_reason, sizeof g_exf.persist_reason,
                 "save_failed:oom");
        return;
    }
    int len = kbm_v28_session_serialize(&g_exf, blob, cap);
    char tmp[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", exf_session_path());
    FILE *f = len > 0 ? fopen(tmp, "wb") : NULL;
    int ok = f && fwrite(blob, 1, (size_t)len, f) == (size_t)len;
    if (f) ok = fclose(f) == 0 && ok;
    if (ok) ok = rename(tmp, exf_session_path()) == 0;
    if (!ok) unlink(tmp);
    free(blob);
    g_exf.persisted = ok;
    snprintf(g_exf.persist_reason, sizeof g_exf.persist_reason, "%s",
             ok ? "saved_to_disk" : "save_failed:io");
}
static void exf_load_locked(void) {
    /* open/read/close: already in the proven import set; fread is not. */
    int fd = open(exf_session_path(), O_RDONLY);
    if (fd < 0) return;
    uint8_t *blob = malloc(KBM_V28_MAX_BLOB);
    if (!blob) { close(fd); return; }
    size_t len = 0;
    while (len < KBM_V28_MAX_BLOB) {
        ssize_t r = read(fd, blob + len, KBM_V28_MAX_BLOB - len);
        if (r <= 0) break;
        len += (size_t)r;
    }
    close(fd);
    if (len) kbm_v28_session_deserialize(&g_exf, blob, len);
    free(blob);
}

typedef struct {
    KbmExfIdentity id;
    uint64_t dmap;
    KbmExfScene scene;
    uint32_t boot_id;
    KbmExfVma *vmas;
    size_t vma_count;
    KbmExfPageHash *pages;
    size_t page_count, page_cap;
    int truncated;
    unsigned identity_checks;
} ExfWork;

static void exf_ensure_init_locked(void) {
    if (!g_exf_init) {
        kbm_exf_session_init(&g_exf);
        exf_load_locked(); /* v28: resume 2-boot collection */
        g_exf_init = 1;
    }
}

/* Coalescing page-table walk. Leaf flags: RW=2, PCD=0x10 (device-ish),
 * NX=1<<63. Ranges are emitted ascending; classification happens after. */
typedef struct { uint64_t start, end; uint32_t flags; } ExfRange;
#define EXF_MAX_RANGES 8192u
#define EXF_MAX_TABLE_READS 4000000u

static int exf_walk(ExfWork *w, ExfRange **out, size_t *out_n) {
    ExfRange *ranges = exf_zalloc(EXF_MAX_RANGES, sizeof *ranges);
    if (!ranges) return -1;
    size_t n = 0;
    uint64_t reads = 0;
    /* Explicit stack: (table_pa, va_base, shift). User half only. */
    typedef struct { uint64_t pa, va; int sh; } Frame;
    Frame stack[1024];
    int sp = 0;
    stack[sp++] = (Frame){ w->id.cr3 & 0x000ffffffffff000ull, 0, 39 };
    while (sp > 0) {
        Frame f = stack[--sp];
        for (int i = 0; i < 512; i++) {
            if (g_exf_cancel || ++reads > EXF_MAX_TABLE_READS) {
                free(ranges);
                return -1;
            }
            uint64_t va = f.va | ((uint64_t)i << f.sh);
            if (f.sh == 39 && i >= 256) break; /* kernel half: never */
            uint64_t e = (uint64_t)kernel_getlong(
                (intptr_t)(w->dmap + f.pa + (uint64_t)i * 8));
            if (!(e & 1)) continue;            /* not present */
            if (f.sh > 12 && !(e & 0x80)) {    /* table */
                if (sp >= (int)(sizeof stack / sizeof stack[0])) {
                    free(ranges);
                    return -1;
                }
                stack[sp++] = (Frame){ e & 0x000ffffffffff000ull, va,
                                       f.sh - 9 };
                continue;
            }
            uint64_t len = 1ull << f.sh;
            uint32_t flags = (e & 2) ? KBM_EXF_PROT_WRITE : 0;
            if (!(e & (1ull << 63))) flags |= KBM_EXF_PROT_EXEC;
            if (e & 0x10) flags |= 0x100;      /* PCD: device-ish */
            if (n && ranges[n - 1].end == va &&
                ranges[n - 1].flags == flags) {
                ranges[n - 1].end = va + len;
            } else {
                if (n >= EXF_MAX_RANGES) { free(ranges); return -1; }
                ranges[n++] = (ExfRange){ va, va + len, flags };
            }
        }
    }
    *out = ranges;
    *out_n = n;
    return 0;
}

static int cmp_vma_writable_first(const void *a, const void *b) {
    const KbmExfVma *x = a, *y = b;
    int xw = (x->prot & KBM_EXF_PROT_WRITE) != 0;
    int yw = (y->prot & KBM_EXF_PROT_WRITE) != 0;
    if (xw != yw) return yw - xw; /* heap/data before read-only image */
    return x->start < y->start ? -1 : x->start > y->start;
}

/* Classify ranges into VMAs. Authoritative prot comes from
 * kernel_get_vmem_protection (the vm_map_entry prot byte); a range
 * whose entries disagree or cannot be probed is UNKNOWN = excluded.
 * PCD ranges are DEVICE = excluded regardless of prot. */
static int exf_classify(ExfWork *w) {
    ExfRange *ranges = NULL;
    size_t nr = 0;
    if (exf_walk(w, &ranges, &nr)) return -1;
    w->vmas = exf_zalloc(nr ? nr : 1, sizeof *w->vmas);
    if (!w->vmas) { free(ranges); return -1; }
    w->vma_count = nr;
    for (size_t i = 0; i < nr; i++) {
        KbmExfVma *v = &w->vmas[i];
        v->start = ranges[i].start;
        v->end = ranges[i].end;
        v->is_text = (ranges[i].flags & KBM_EXF_PROT_EXEC) &&
                     v->start < w->id.base + 0x10000000ull &&
                     v->end > w->id.base;
        if (ranges[i].flags & 0x100) {
            v->type = KBM_EXF_VMA_DEVICE;
            v->prot = 0;
            continue;
        }
        int prot = kernel_get_vmem_protection(w->id.pid,
                                              (intptr_t)v->start,
                                              (size_t)(v->end - v->start));
        if (prot < 0) {
            /* Entries disagree across the range: probe first page;
             * still failing = unclassified, excluded. */
            prot = kernel_get_vmem_protection(w->id.pid,
                                              (intptr_t)v->start, 4096);
        }
        if (prot < 0 || prot > 7) {
            v->type = KBM_EXF_VMA_UNKNOWN;
            v->prot = 0;
        } else {
            v->type = KBM_EXF_VMA_DEFAULT;
            v->prot = (uint32_t)prot;
        }
    }
    free(ranges);
    kbm_exf_sort(w->vmas, w->vma_count, sizeof *w->vmas, cmp_vma_writable_first);
    return 0;
}

static int exf_read(void *ctx, uint64_t addr, uint8_t *buf, size_t len) {
    ExfWork *w = ctx;
    /* Belt and braces: the guarded policy already filtered VMAs, but
     * the reader itself refuses anything outside a readable VMA, so
     * XO/DEVICE can never be DMAP-read even if classification lied. */
    int inside = 0;
    for (size_t i = 0; i < w->vma_count; i++) {
        const KbmExfVma *v = &w->vmas[i];
        if (addr >= v->start && addr + len <= v->end &&
            kbm_exf_vma_readable(v)) { inside = 1; break; }
    }
    if (!inside) return -1;
    if (phys_rw_ctx(w->id.cr3, w->dmap, addr, buf, len, 0)) return -1;
    return (int)len;
}

static int exf_identity(void *ctx, KbmExfIdentity *out) {
    ExfWork *w = ctx;
    if (proc_cr3(w->id.pid, NULL) != w->id.cr3) return 0;
    /* Title/base rechecked every 16 chunks (dynlib/title are pricier);
     * CR3 is checked every chunk and pins the address space. */
    if ((++w->identity_checks & 15) == 0) {
        char tid[16];
        if (title_of(w->id.pid, tid) || strcmp(tid, w->id.title_id))
            return 0;
        uint32_t h = 0;
        if (kernel_dynlib_handle(w->id.pid, "eboot.bin", &h)) return 0;
        if ((uint64_t)kernel_dynlib_mapbase_addr(w->id.pid, h) != w->id.base)
            return 0;
    }
    *out = w->id;
    return 1;
}

static uint64_t exf_now(void *ctx) {
    (void)ctx;
    return mono() / 1000000ull;
}

/* Capture drives the guarded scanner in page-sized slices so every
 * chunk_fn call is exactly one page hash. Identity/cancel/time caps
 * are enforced by the policy on every slice. */
static void *exf_worker(void *arg) {
    ExfWork *w = arg;
    KbmExfCapture cap;
    memset(&cap, 0, sizeof cap);
    cap.scene = w->scene;
    cap.boot_id = w->boot_id;
    cap.at_ms = mono() / 1000000ull;
    cap.identity = w->id;
    snprintf(cap.reason, sizeof cap.reason, "vmmap_failed");

    if (!exf_classify(w)) {
        pthread_mutex_lock(&g_exf_lock);
        kbm_exf_session_set_vmmap(&g_exf, w->vmas, w->vma_count);
        pthread_mutex_unlock(&g_exf_lock);
        RLOG("exf vmmap: %zu ranges, text_prot=%s\n", w->vma_count,
             kbm_exf_text_prot_name(w->vmas, w->vma_count));

        w->page_cap = KBM_EXF_MAX_PAGES_PER_CAPTURE;
        w->pages = exf_zalloc(w->page_cap, sizeof *w->pages);
        uint8_t *chunk = malloc(KBM_EXF_CHUNK_BYTES);
        if (w->pages && chunk) {
            /* Page-slice driver: temporarily cap each VMA window to
             * one page so chunk hashes are page hashes. */
            KbmExfScanLimits limits = { KBM_EXF_MAX_PAGES_PER_CAPTURE *
                                        KBM_EXF_PAGE_BYTES,
                                        KBM_EXF_MAX_MS, &g_exf_cancel };
            uint64_t t0 = exf_now(NULL);
            const char *reason = "ok";
            /* v29 rotating window: each full wizard rotation scans
             * the next 64 MiB window of readable memory, so a prompt
             * page beyond the first window is not a permanent blind
             * spot. Scenes inside one rotation share the window. */
            pthread_mutex_lock(&g_exf_lock);
            uint64_t skip_bytes =
                (uint64_t)((g_exf.captures_accepted / 8) % 4) *
                KBM_EXF_MAX_PAGES_PER_CAPTURE * KBM_EXF_PAGE_BYTES;
            pthread_mutex_unlock(&g_exf_lock);
            uint64_t readable_bytes = 0;
            for (size_t vi = 0; vi < w->vma_count; vi++)
                if (kbm_exf_vma_readable(&w->vmas[vi]))
                    readable_bytes += w->vmas[vi].end - w->vmas[vi].start;
            if (readable_bytes <=
                (uint64_t)KBM_EXF_MAX_PAGES_PER_CAPTURE *
                    KBM_EXF_PAGE_BYTES)
                skip_bytes = 0;
            else if (skip_bytes >= readable_bytes)
                skip_bytes = 0;
            for (size_t vi = 0; vi < w->vma_count; vi++) {
                KbmExfVma v = w->vmas[vi];
                if (!kbm_exf_vma_readable(&v)) { cap.vmas_refused++; continue; }
                cap.vmas_scanned++;
                for (uint64_t a = v.start; a < v.end; a += KBM_EXF_PAGE_BYTES) {
                    if (skip_bytes >= KBM_EXF_PAGE_BYTES) {
                        skip_bytes -= KBM_EXF_PAGE_BYTES;
                        continue;
                    }
                    if (g_exf_cancel) { reason = "cancelled"; goto done; }
                    if (exf_now(NULL) - t0 > KBM_EXF_MAX_MS) {
                        reason = "time_cap"; goto done;
                    }
                    if (w->page_count >= w->page_cap) {
                        reason = "total_cap"; w->truncated = 1; goto done;
                    }
                    KbmExfVma one = v;
                    one.start = a;
                    one.end = a + KBM_EXF_PAGE_BYTES;
                    if (one.end > v.end) one.end = v.end;
                    /* chunk_fn records via a one-page shim below. */
                    extern void exf_page_shim(void *, uint64_t, size_t, uint64_t);
                    KbmExfScanResult r = kbm_exf_scan_guarded(
                        &one, 1, &w->id, &limits, chunk,
                        KBM_EXF_CHUNK_BYTES, exf_read, exf_identity,
                        exf_now, exf_page_shim, w);
                    if (!r.completed) { reason = r.reason; goto done; }
                    cap.bytes_read += r.bytes_read;
                    pthread_mutex_lock(&g_exf_lock);
                    g_exf.progress_bytes = cap.bytes_read;
                    g_exf.progress_pages = w->page_count;
                    pthread_mutex_unlock(&g_exf_lock);
                }
            }
        done:
            snprintf(cap.reason, sizeof cap.reason, "%s", reason);
            cap.truncated = w->truncated;
            cap.pages = w->pages;
            cap.page_count = w->page_count;
            w->pages = NULL;
        }
        free(chunk);
    }

    size_t logged_pages = cap.page_count;
    pthread_mutex_lock(&g_exf_lock);
    int accepted = kbm_exf_session_accept(&g_exf, &cap);
    if (accepted) {
        /* v28 shadow log-only: no tuple is proven yet, so the honest
         * decision is keep/button_only; counters only, no draw. */
        KbmExfEvent ev;
        memset(&ev, 0, sizeof ev);
        ev.source = KBM_EXF_SRC_BUTTON_ONLY;
        KbmPrGate gate;
        memset(&gate, 0, sizeof gate);
        KbmExfShadow sh = kbm_exf_shadow_decide(
            &ev, NULL, 0, &gate, mono() / 1000000ull, 0);
        kbm_v28_shadow_log(&g_exf, &sh);
        exf_persist_locked();
    }
    g_exf.running = 0;
    pthread_mutex_unlock(&g_exf_lock);
    if (!accepted) free(cap.pages);
    RLOG("exf capture %s: %s pages=%zu bytes=%llu accepted=%d\n",
         kbm_exf_scene_name(w->scene), cap.reason, logged_pages,
         (unsigned long long)cap.bytes_read, accepted);
    free(w->pages);
    free(w->vmas);
    free(w);
    return NULL;
}

/* One-page chunk callback: appends the page hash. */
void exf_page_shim(void *ctx, uint64_t addr, size_t len, uint64_t hash) {
    ExfWork *w = ctx;
    (void)len;
    if (w->page_count < w->page_cap) {
        w->pages[w->page_count].addr = addr;
        w->pages[w->page_count].hash = hash;
        w->page_count++;
    }
}

static KbmExfScene exf_parse_scene(const char *s, int *ok) {
    *ok = 1;
    if (s && s[0] && !s[1]) {
        switch (s[0]) {
        case 'N': return KBM_EXF_SCENE_N;
        case 'E': return KBM_EXF_SCENE_E;
        case 'F': return KBM_EXF_SCENE_F;
        case 'V': return KBM_EXF_SCENE_V;
        case 'M': return KBM_EXF_SCENE_M;
        }
    }
    *ok = 0;
    return KBM_EXF_SCENE_N;
}

int gta6_exf_command(const char *action, const char *scene,
                     unsigned boot_id, char *msg, size_t n) {
    pthread_mutex_lock(&g_exf_lock);
    exf_ensure_init_locked();
    if (action && !strcmp(action, "cancel")) {
        g_exf_cancel = 1;
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n) snprintf(msg, n, "Coleta cancelada.");
        return 0;
    }
    if (action && !strcmp(action, "reset")) {
        if (g_exf.running) {
            pthread_mutex_unlock(&g_exf_lock);
            if (msg && n) snprintf(msg, n, "Coleta em andamento; cancele antes.");
            return -1;
        }
        kbm_exf_session_reset(&g_exf);
        unlink(exf_session_path());
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n) snprintf(msg, n, "Coleta reiniciada.");
        return 0;
    }
    if (action && !strcmp(action, "undo")) {
        if (g_exf.running) {
            pthread_mutex_unlock(&g_exf_lock);
            if (msg && n) snprintf(msg, n, "Coleta em andamento; cancele antes.");
            return -1;
        }
        int undone = kbm_v28_session_undo_last(&g_exf);
        if (undone) exf_persist_locked();
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n)
            snprintf(msg, n, "%s", undone
                     ? "Ultima captura desfeita; refaca a cena."
                     : "Nada para desfazer.");
        return undone ? 0 : -1;
    }
    if (!action || strcmp(action, "capture")) {
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n) snprintf(msg, n, "status");
        return 0;
    }
    if (g_exf.running) {
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n) snprintf(msg, n, "Ja existe uma coleta em andamento.");
        return -1;
    }
    int ok = 0;
    KbmExfScene sc = exf_parse_scene(scene, &ok);
    if (!ok) {
        pthread_mutex_unlock(&g_exf_lock);
        if (msg && n) snprintf(msg, n, "Cena invalida (N/E/F/V/M).");
        return -1;
    }
    pthread_mutex_unlock(&g_exf_lock);

    /* Snapshot identity read-only: attached process if we have one,
     * else find the GTA process without installing anything. */
    ExfWork *w = exf_zalloc(1, sizeof *w);
    if (!w) return -1;
    w->scene = sc;
    w->boot_id = boot_id ? boot_id : 1;
    pthread_mutex_lock(&g_lock6);
    if (g_pid > 0 && alive()) {
        w->id.pid = g_pid;
        w->id.base = g_base;
        w->id.cr3 = g_cr3;
        w->dmap = g_dmap;
        snprintf(w->id.title_id, sizeof w->id.title_id, "%s", GTA6_TITLE_ID);
    }
    pthread_mutex_unlock(&g_lock6);
    if (!w->id.pid) {
        char collect_tid[16] = "";
        pid_t pid = find_gta_family_collect(collect_tid);
        uint32_t h = 0;
        intptr_t b = 0;
        uint64_t dmap = 0, cr3 = 0;
        if (pid > 0 && !kernel_dynlib_handle(pid, "eboot.bin", &h))
            b = kernel_dynlib_mapbase_addr(pid, h);
        if (b > 0) cr3 = proc_cr3(pid, &dmap);
        if (!cr3) {
            free(w);
            if (msg && n)
                snprintf(msg, n, "GTA nao encontrado ou sem acesso as "
                                 "page tables neste firmware.");
            return -1;
        }
        w->id.pid = pid;
        w->id.base = (uint64_t)b;
        w->id.cr3 = cr3;
        w->dmap = dmap;
        /* Real title read from the process, never hardcoded: a
         * PPSA01547 collection must record PPSA01547. */
        snprintf(w->id.title_id, sizeof w->id.title_id, "%s",
                 collect_tid[0] ? collect_tid : GTA6_TITLE_ID);
    }

    pthread_mutex_lock(&g_exf_lock);
    if (g_exf.running) {
        pthread_mutex_unlock(&g_exf_lock);
        free(w);
        if (msg && n) snprintf(msg, n, "Ja existe uma coleta em andamento.");
        return -1;
    }
    g_exf_cancel = 0;
    g_exf.running = 1;
    g_exf.running_scene = sc;
    g_exf.progress_bytes = g_exf.progress_pages = 0;
    if (pthread_create(&g_exf_thread, NULL, exf_worker, w) != 0) {
        g_exf.running = 0;
        pthread_mutex_unlock(&g_exf_lock);
        free(w);
        if (msg && n) snprintf(msg, n, "Nao foi possivel iniciar a coleta.");
        return -1;
    }
    pthread_detach(g_exf_thread);
    pthread_mutex_unlock(&g_exf_lock);
    RLOG("exf capture started scene=%s pid=%d base=0x%llx\n",
         kbm_exf_scene_name(sc), w->id.pid,
         (unsigned long long)w->id.base);
    if (msg && n)
        snprintf(msg, n, "Coletando cena %s (somente leitura, hashes).",
                 kbm_exf_scene_name(sc));
    return 0;
}

int gta6_exf_json(int full_export, char *buf, size_t n) {
    pthread_mutex_lock(&g_exf_lock);
    exf_ensure_init_locked();
    int r = full_export ? kbm_exf_session_export_json(&g_exf, buf, n)
                        : kbm_exf_session_status_json(&g_exf, buf, n);
    pthread_mutex_unlock(&g_exf_lock);
    return r;
}

void gta6_exf_summary(KbmV28Summary *out) {
    pthread_mutex_lock(&g_exf_lock);
    exf_ensure_init_locked();
    kbm_v28_session_summary(&g_exf, out);
    pthread_mutex_unlock(&g_exf_lock);
}


void gta6_shutdown(void) {
    pthread_mutex_lock(&g_lock6);
    scan_stop_locked("payload exit");
    /* Raw aim off. The jump stays: with enabled = 0 the cave runs exactly the game's
     * original three instructions, and rewriting live code is the riskier step. */
    if (g_hooked && alive()) set_enabled_locked(0);
    if (g_hooked) RLOG("raw aim off for exit (hook left in place, inert until the game closes)\n");
    pthread_mutex_unlock(&g_lock6);
}

#else
/* ============================================================ host / DIAG */
static int g_fake_state = GTA6_ST_OFF;
void gta6_poll(uint64_t now, int is_gta6, int hooks_allowed) { (void)now; (void)hooks_allowed; g_fake_state = is_gta6 ? GTA6_ST_WAITING : GTA6_ST_OFF; }
int  gta6_set_wanted(int want) { (void)want; return 0; }
int  gta6_set_wanted_ex(int want, int hold_silent, int mouse_recent) { (void)want; (void)hold_silent; (void)mouse_recent; return 0; }
void gta6_info(Gta6Info *o) { memset(o, 0, sizeof(*o)); o->state = g_fake_state; o->in_vehicle = -1; o->in_menu = -1; o->vehicle_class = 0; o->learned_layer = -1; o->hook_age_ms = -1; o->camtime_age_ms = -1; o->zoom_age_ms = -1; o->zoom_scale_x_milli = 1000; o->zoom_scale_y_milli = 1000; o->zoom_user_pct = 100; o->zoom_source = KBM_V27_SRC_FALLBACK; o->zoom_reason = KBM_V27_REASON_NO_SAMPLE; }
void gta6_feed(int dx, int dy, int s, int y, int a, int i, int l) { (void)dx; (void)dy; (void)s; (void)y; (void)a; (void)i; (void)l; }
void gta6_feed_milli(int dx, int dy, int s, int y, int a, int i, int l) { (void)dx; (void)dy; (void)s; (void)y; (void)a; (void)i; (void)l; }
void gta6_feed_cm360(int dx, int dy, int c, int d, int y, int a, int i, int l) { (void)dx; (void)dy; (void)c; (void)d; (void)y; (void)a; (void)i; (void)l; }
void gta6_feed_cm360_ex(int dx, int dy, int c, int d, int y, int a, int s, int v, int i, int l) { (void)dx; (void)dy; (void)c; (void)d; (void)y; (void)a; (void)s; (void)v; (void)i; (void)l; }
int gta6_zoom_log_take(char *buf, size_t n) { (void)buf; (void)n; return 0; }
void gta6_shutdown(void) {}
void gta6_note_input(int r2, int l2, int lx, int g) { (void)r2; (void)l2; (void)lx; (void)g; }
static int g_fake_scan;
int gta6_gearscan(int action, const char *path, char *msg, size_t n) {
    (void)path;
    if (action >= 0) g_fake_scan = action;
    if (msg && n) snprintf(msg, n, "%s|0|0|%s|-1|00000000", g_fake_scan ? "on" : "off", gta6_state_name(g_fake_state));
    return g_fake_scan;
}
/* host: session/status/export work; capture needs the console. */
static KbmExfSession g_exf_host;
static int g_exf_host_init;
int gta6_exf_command(const char *action, const char *scene,
                     unsigned boot_id, char *msg, size_t n) {
    (void)scene; (void)boot_id;
    if (!g_exf_host_init) { kbm_exf_session_init(&g_exf_host); g_exf_host_init = 1; }
    if (action && !strcmp(action, "reset")) {
        kbm_exf_session_reset(&g_exf_host);
        if (msg && n) snprintf(msg, n, "Coleta reiniciada.");
        return 0;
    }
    if (action && !strcmp(action, "undo")) {
        int undone = kbm_v28_session_undo_last(&g_exf_host);
        if (msg && n)
            snprintf(msg, n, "%s", undone
                     ? "Ultima captura desfeita; refaca a cena."
                     : "Nada para desfazer.");
        return undone ? 0 : -1;
    }
    if (action && !strcmp(action, "capture")) {
        if (msg && n) snprintf(msg, n, "Coleta disponivel apenas no PS5 com o GTA aberto.");
        return -1;
    }
    if (msg && n) snprintf(msg, n, "status");
    return 0;
}
int gta6_exf_json(int full_export, char *buf, size_t n) {
    if (!g_exf_host_init) { kbm_exf_session_init(&g_exf_host); g_exf_host_init = 1; }
    return full_export ? kbm_exf_session_export_json(&g_exf_host, buf, n)
                       : kbm_exf_session_status_json(&g_exf_host, buf, n);
}
void gta6_exf_summary(KbmV28Summary *out) {
    if (!g_exf_host_init) { kbm_exf_session_init(&g_exf_host); g_exf_host_init = 1; }
    kbm_v28_session_summary(&g_exf_host, out);
}
/* host tests: learned table lookup */
int gta6_test_learned(uint32_t vt) { pthread_mutex_lock(&g_lock6); int l = learned_locked(vt); pthread_mutex_unlock(&g_lock6); return l; }
#endif
