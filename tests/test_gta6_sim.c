/* Runs the PS5 side of src/kbm_gta6.c against a simulated GTA VI process:
 * fake 4-level page tables in a host buffer stand in for the kernel direct map.
 * Checks what gets written into the "game" (and, more important, what doesn't). */
#define __PROSPERO__ 1
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/kbm_gta6.c"

/* ------------------------------------------------------------- fake kernel */
off_t KERNEL_OFFSET_PROC_P_VMSPACE = 0x10;
off_t KERNEL_OFFSET_VMSPACE_VM_PMAP = 0x20;
#define ARENA (8u << 20)
static uint8_t *arena;            /* "physical memory"; dmap = arena */
static uint64_t next_pa = 0x1000;
static struct { uint64_t pad[2]; uint64_t vmspace; } fproc;
static struct { uint8_t pad[0x20 + 32]; uint64_t d[2]; } fvms;
static pid_t live_pid = -1;
static uint64_t game_base;
static int writes_after_death;

int32_t kernel_copyin(const void *src, intptr_t k, size_t n) {
    if (live_pid < 0) ++writes_after_death;
    memcpy((void *)k, src, n); return 0;
}
int32_t kernel_copyout(intptr_t k, void *dst, size_t n) { memcpy(dst, (void *)k, n); return 0; }
uint64_t kernel_getlong(intptr_t a) { uint64_t v; memcpy(&v, (void *)a, 8); return v; }
intptr_t kernel_get_proc(pid_t pid) { return pid == live_pid ? (intptr_t)&fproc : 0; }
int kernel_dynlib_handle(pid_t pid, const char *n, uint32_t *h) { (void)n; *h = 1; return pid == live_pid ? 0 : -1; }
intptr_t kernel_dynlib_mapbase_addr(pid_t pid, uint32_t h) { (void)h; return pid == live_pid ? (intptr_t)game_base : 0; }
int sysctl(const int *name, unsigned nl, void *old, size_t *len, const void *nw, size_t nwl) {
    (void)name; (void)nl; (void)nw; (void)nwl;
    if (live_pid < 0) { *len = 0; return 0; }
    if (!old) { *len = sizeof(struct kinfo_proc); return 0; }
    struct kinfo_proc *k = old;
    memset(k, 0, sizeof(*k));
    k->ki_structsize = sizeof(*k); k->ki_pid = live_pid; strcpy(k->ki_comm, "eboot.bin");
    *len = sizeof(*k);
    return 0;
}
static uint64_t fake_text_lo, fake_text_hi;
int kernel_get_vmem_protection(pid_t pid, intptr_t addr, size_t len) {
    (void)len;
    if (pid != live_pid) return -1;
    uint64_t a = (uint64_t)addr;
    if (a >= fake_text_lo && a < fake_text_hi) return 4; /* XO retail .text */
    return 3;
}
int sceKernelGetAppInfo(pid_t pid, void *info) { (void)pid; memcpy((uint8_t *)info + 0x10, "PPSA38500", 9); return 0; }
void ghostpad_status_log(const char *fmt, ...) { va_list a; va_start(a, fmt); printf("    log: "); vprintf(fmt, a); va_end(a); }

static uint64_t new_page(void) { uint64_t pa = next_pa; next_pa += 0x1000; assert(next_pa < ARENA); memset(arena + pa, 0, 0x1000); return pa; }
static uint64_t pml4;
static uint8_t *map(uint64_t va) {   /* 4 KiB page for va (created on demand); returns the host pointer */
    uint64_t t = pml4;
    for (int sh = 39; sh >= 12; sh -= 9) {
        uint64_t *e = (uint64_t *)(arena + t + ((va >> sh) & 0x1ff) * 8);
        if (!(*e & 1)) *e = new_page() | 1;
        t = *e & 0x000ffffffffff000ull;
    }
    return arena + t + (va & 0xfff);
}
static void new_process(pid_t pid, uint64_t base) {
    next_pa = 0x1000;
    memset(arena, 0, ARENA);
    pml4 = new_page();
    fproc.vmspace = (uint64_t)&fvms;
    fvms.d[0] = (uint64_t)arena + pml4; fvms.d[1] = pml4;
    live_pid = pid; game_base = base;
    memcpy(map(base + HOOK_RVA), ORIG_BYTES, HOOK_LEN);
    map(base + CAVE_RVA); map(base + STATE_RVA);
    *(uint32_t *)map(base + CAMTIME_RVA) = 100000; /* game clock running */
    uint64_t dir = 0x200000000ull;
    memcpy(map(base + CAM_DIR_RVA), &dir, 8);
    map(dir); map(dir + DIR_INVEH);
}
static void set_vehicle(int in, uint32_t vt_rva) {
    uint64_t dir = 0x200000000ull, veh = in ? 0x300000000ull : 0, vt = game_base + vt_rva;
    *map(dir + DIR_INVEH) = (uint8_t)in;
    memcpy(map(dir + DIR_VEHICLE), &veh, 8);
    if (in) memcpy(map(veh), &vt, 8);
}
static RawAimState *gstate(void) { return (RawAimState *)map(game_base + STATE_RVA); }
static uint64_t T = 10000000000ull;
static void tick(int is_gta6, int hooks, int hits) {   /* 200 ms of game time */
    T += 200000000ull;
    /* v58: frame_hits advance only while our jump is at the site
     * (original bytes restored = cave unreachable = hits frozen),
     * while the game clock advances regardless. */
    uint8_t jump[HOOK_LEN]; build_jump(jump);
    if (hits && g_hooked && !memcmp(map(game_base + HOOK_RVA), jump, HOOK_LEN))
        gstate()->frame_hits += 12;
    gta6_poll(T, is_gta6, hooks);
    if (live_pid > 0) *(uint32_t *)map(game_base + CAMTIME_RVA) += 200;
}
static void settle(int hooks) { for (int k = 0; k < 11; ++k) tick(1, hooks, 1); }   /* attach retries every 2 s */
static Gta6Info info(void) { Gta6Info i; gta6_info(&i); return i; }

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    arena = aligned_alloc(0x1000, ARENA);
    uint8_t jump[HOOK_LEN]; build_jump(jump);

    puts("1) clean v01.002.001: hook + cave + state, raw aim, vehicle class");
    new_process(500, 0x800000000ull);
    tick(1, 1, 0);
    assert(info().state == GTA6_ST_ATTACHED);
    assert(!memcmp(map(game_base + HOOK_RVA), jump, HOOK_LEN) && jump[0] == 0xe9);
    assert(!memcmp(map(game_base + CAVE_RVA), CAVE_BYTES, sizeof(CAVE_BYTES)));
    assert(gstate()->magic == RAW_MAGIC && gstate()->enabled == 0);
    assert(gta6_set_wanted(1) == 0);                  /* camera not running yet (no hits) */
    /* v58 rollback rehearsal runs staged across these ticks:
     * drain -> restore original -> quiet -> reinstall -> resume. */
    for (int k = 0; k < 8; ++k) tick(1, 1, 1);
    {
        KbmV58Diag d58; gta6_v58_summary(&d58);
        assert(!strcmp(d58.verdict, "rollback_rehearsed"));
        assert(d58.rung6_may_count == 1 && d58.rollback_for_ladder == 1);
        assert(d58.successes == 1 && d58.running == 0);
        assert(!memcmp(map(game_base + HOOK_RVA), jump, HOOK_LEN));
        assert(gstate()->enabled == 0);
    }
    assert(info().in_menu == 0 && gta6_set_wanted(1) == 1 && info().state == GTA6_ST_ACTIVE);
    assert(gstate()->enabled == 1 && gstate()->reset_req == 2);
    gta6_feed(100, 0, 10, 100, 100, 0, 0);
    assert(gstate()->total_yaw < -0.349f && gstate()->total_yaw > -0.351f && gstate()->total_pitch == 0.0f);
    gta6_feed(0, 10, 10, 50, 100, 0, 0);
    assert(gstate()->total_pitch < -0.0174f && gstate()->total_pitch > -0.0176f);   /* half vertical, mouse down = look down */
    set_vehicle(1, 0x0a2df1d8);
    tick(1, 1, 1);
    Gta6Info i = info();
    assert(i.in_vehicle == 1 && i.vehicle_class == 0x0a2df1d8 && i.learned_layer == -1);
    gta6_feed(5, 0, 10, 100, 100, 0, 0);
    gta6_set_wanted(1);
    assert(gstate()->enabled == 2);                   /* GTA V PC follow cam hold after mouse look */
    gta6_learn_layer(0x0a2df1d8, KBM_LAYER_BIKE);
    assert(info().learned_layer == KBM_LAYER_BIKE);

    /* v0.27 gear finder: read only, records only in a vehicle, unreadable pages flagged */
    {
        uint64_t veh = 0x300000000ull;
        *map(veh + 0x40) = 3;                         /* "gear" */
        map(veh + 0x2000);                            /* page 2 mapped, 1 and 3 not */
        uint8_t before[0x2000]; size_t arena_used = next_pa;
        memcpy(before, arena, sizeof(before));
        char msg[160];
        const char *gp = "gearscan_test.bin";
        assert(gta6_gearscan(1, gp, msg, sizeof(msg)) == 1 && !strncmp(msg, "on|0|", 5));
        gta6_note_input(200, 0, 128, 4);
        for (int k = 0; k < 4; ++k) { *map(veh + 0x40) = (uint8_t)(3 + k); tick(1, 1, 1); tick(1, 1, 1); }   /* 250 ms apart */
        set_vehicle(0, 0); tick(1, 1, 1); tick(1, 1, 1);   /* on foot: nothing recorded */
        gta6_gearscan(-1, NULL, msg, sizeof(msg));
        assert(!strncmp(msg, "on|4|", 5));
        assert(gta6_gearscan(0, NULL, msg, sizeof(msg)) == 0 && !strncmp(msg, "off|4|", 6));
        assert(next_pa == arena_used && !memcmp(before, arena, sizeof(before)));   /* nothing mapped or written */
        FILE *fp = fopen(gp, "rb"); assert(fp);
        GearScanHdr h; static uint8_t body[GTA6_SCAN_LEN]; int recs = 0;
        while (fread(&h, sizeof(h), 1, fp) == 1) {
            assert(h.magic == 0x31435347u && h.len == GTA6_SCAN_LEN && h.veh == veh && h.cls == 0x0a2df1d8);
            assert(h.r2 == 200 && h.wheel_gear == 4 && h.page_bad == 0xA && h.seq == (uint32_t)recs);
            assert(fread(body, GTA6_SCAN_LEN, 1, fp) == 1);
            assert(body[0x40] == 3 + recs && body[0x1000] == 0xEE && body[0x2000] == 0 && body[0x3fff] == 0xEE);
            ++recs;
        }
        fclose(fp); remove(gp);
        assert(recs == 4);
        set_vehicle(1, 0x0a2df1d8); tick(1, 1, 1);
    }
    set_vehicle(1, 0x01000000);                       /* pointer outside .data.rel.ro: no class */
    tick(1, 1, 1);
    assert(info().in_vehicle == 1 && info().vehicle_class == 0);
    set_vehicle(0, 0);
    tick(1, 1, 1);
    assert(info().in_vehicle == 0);
    for (int k = 0; k < 3; ++k) tick(1, 1, 0);        /* paused: camera stops */
    assert(info().in_menu == 1 && gta6_set_wanted(1) == 0 && gstate()->enabled == 0);

    puts("1b) v22 telemetry (frame_hits/camtime read-only), learned moto/passenger, adaptive poll");
    {
        *(uint32_t *)map(game_base + CAMTIME_RVA) = 987654;
        gstate()->last_time = 987600;
        uint32_t hits0 = gstate()->frame_hits;
        tick(1, 1, 1);   /* +12 hits over 200 ms = 60 Hz */
        i = info();
        assert(i.frame_hits == hits0 + 12);
        assert(i.camtime_valid == 1 && i.camtime_ms == 987654);
        assert(i.cave_last_time_ms == 987600);
        assert(i.frame_hits_rate_hz_x10 > 400 && i.frame_hits_rate_hz_x10 < 900);
        assert(i.hook_live == 1);
        /* learned layers: moto remembered; passenger NEVER by class */
        set_vehicle(1, 0x0a000100);
        gta6_learn_layer(0x0a000100, KBM_LAYER_MOTO);
        tick(1, 1, 1);
        assert(info().learned_layer == KBM_LAYER_MOTO);
        gta6_learn_layer(0x0a000100, KBM_LAYER_PASSENGER);
        tick(1, 1, 1);
        assert(info().learned_layer == KBM_LAYER_MOTO); /* gate2: seat not persisted */
        /* fast return: hook not live (menu) -> 50 ms poll sees the vehicle */
        set_vehicle(0, 0);
        for (int k = 0; k < 3; ++k) tick(1, 1, 0);
        assert(info().in_menu == 1 && info().in_vehicle == 0);
        set_vehicle(1, 0x0a000100);
        T += 60000000ull; gstate()->frame_hits += 4;
        gta6_poll(T, 1, 1);
        assert(info().in_vehicle == 1);
        /* steady gameplay: 150 ms cadence still holds a 60 ms-old change */
        tick(1, 1, 1); tick(1, 1, 1);
        assert(info().in_menu == 0);
        set_vehicle(0, 0);
        T += 60000000ull; gstate()->frame_hits += 4;
        gta6_poll(T, 1, 1);
        assert(info().in_vehicle == 1);
        T += 200000000ull; gstate()->frame_hits += 12;
        gta6_poll(T, 1, 1);
        assert(info().in_vehicle == 0);
        /* back to the paused-menu state section 2 expects */
        for (int k = 0; k < 3; ++k) tick(1, 1, 0);
        assert(info().in_menu == 1);
    }

    puts("2) setting off while attached, then on again");
    tick(1, 0, 1);
    assert(info().state == GTA6_ST_DETECT && gta6_set_wanted(1) == 0);
    tick(1, 1, 1); tick(1, 1, 1);
    assert(gta6_set_wanted(1) == 1 && info().state == GTA6_ST_ACTIVE);

    puts("3) another patch overwrites the cave while attached");
    map(game_base + CAVE_RVA)[40] ^= 0xff;
    for (int k = 0; k < 6; ++k) tick(1, 1, 1);
    assert(info().state == GTA6_ST_BLOCKED && !memcmp(map(game_base + HOOK_RVA), ORIG_BYTES, HOOK_LEN));
    assert(gta6_set_wanted(1) == 0);

    puts("4) game closed: nothing written after it");
    live_pid = -1;
    writes_after_death = 0;
    gta6_set_wanted(0);
    tick(0, 1, 0); tick(1, 1, 0);
    assert(writes_after_death == 0 && info().state == GTA6_ST_WAITING);

    puts("5) VI-Patch \"No clothing\" already in the cave: no write, vehicle detection only");
    new_process(501, 0x900000000ull);
    memset(map(game_base + CAVE_RVA), 0xcc, 64);
    settle(1);
    assert(info().state == GTA6_ST_BLOCKED);
    assert(!memcmp(map(game_base + HOOK_RVA), ORIG_BYTES, HOOK_LEN) && gstate()->magic == 0);
    set_vehicle(1, 0x0a2df1d8);
    tick(1, 1, 0);
    assert(info().in_vehicle == 1 && info().vehicle_class == 0x0a2df1d8 && info().learned_layer == KBM_LAYER_BIKE);

    puts("6) other game version: nothing read past the check, nothing written");
    live_pid = -1; tick(0, 1, 0);
    new_process(502, 0xa00000000ull);
    map(game_base + HOOK_RVA)[3] = 0x44;
    settle(1);
    assert(info().state == GTA6_ST_UNSUPPORTED && info().in_vehicle == -1);
    uint8_t z[sizeof(CAVE_BYTES)] = {0};
    assert(!memcmp(map(game_base + CAVE_RVA), z, sizeof(z)) && gstate()->magic == 0);
    tick(0, 1, 0);
    assert(info().state == GTA6_ST_OFF);

    puts("7) bridge restarted: our hook found, state re-initialised, exit leaves it inert");
    live_pid = -1; tick(0, 1, 0);
    new_process(503, 0xb00000000ull);
    memcpy(map(game_base + HOOK_RVA), jump, HOOK_LEN);
    memcpy(map(game_base + CAVE_RVA), CAVE_BYTES, sizeof(CAVE_BYTES));
    gstate()->magic = RAW_MAGIC; gstate()->enabled = 1; gstate()->total_yaw = 3.0f;
    settle(1);
    assert(info().state == GTA6_ST_ATTACHED && gstate()->total_yaw == 0.0f);
    assert(gta6_set_wanted(1) == 1 && gstate()->enabled == 1);
    gta6_shutdown();
    assert(gstate()->enabled == 0 && !memcmp(map(game_base + HOOK_RVA), jump, HOOK_LEN));


    puts("8) v25 scanner backend: vmmap XO excluded, guarded capture, candidates");
    {
        live_pid = -1; tick(0, 1, 0);
        new_process(504, 0xc00000000ull);
        fake_text_lo = game_base; fake_text_hi = game_base + 0x10000000ull;
        settle(1);
        assert(info().state == GTA6_ST_ATTACHED);
        /* prompt-object page on the heap: value changes per scene */
        uint64_t prompt_page = 0x400000000ull;
        char msg[256]; char json[32768];
        assert(gta6_exf_command("reset", NULL, 1, msg, sizeof msg) == 0);
        /* Follow the wizard rotation: read requested scene from
         * status JSON, set prompt page, capture. 24 = 3 rotations. */
        for (int i = 0; i < 24; i++) {
            assert(gta6_exf_json(0, json, sizeof json) > 0);
            const char *wp = strstr(json, "\"wizard\":{\"scene\":\"");
            assert(wp);
            char scene[2] = { wp[19], 0 };
            const char *val = scene[0] == 'E' ? "interact" :
                              scene[0] == 'F' ? "vehicle" :
                              scene[0] == 'V' ? "exit" :
                              scene[0] == 'M' ? "menu" : "none";
            memset(map(prompt_page), 0, 4096);
            memcpy(map(prompt_page), val, strlen(val) + 1);
            assert(gta6_exf_command("capture", scene, i >= 16 ? 2 : 1,
                                    msg, sizeof msg) == 0);
            int done = 0;
            for (int t = 0; t < 500 && !done; t++) {
                usleep(10000);
                assert(gta6_exf_json(0, json, sizeof json) > 0);
                done = strstr(json, "\"running\":0") != NULL;
            }
            assert(done);
        }
        assert(gta6_exf_json(1, json, sizeof json) > 0);
        printf("    exf export: %.300s...\n", json);
        assert(strstr(json, "\"text_prot\":\"xo_no_aob\""));
        assert(strstr(json, "\"captures_accepted\":24"));
        assert(strstr(json, "\"candidates_surviving\":") &&
               !strstr(json, "\"candidates_surviving\":0"));
        /* prompt page must be among candidates with E/F/N hashes */
        char needle[64];
        snprintf(needle, sizeof needle, "\"addr\":\"0x%llx\"",
                 (unsigned long long)prompt_page);
        assert(strstr(json, needle));
        assert(strstr(json, "hashes_and_candidates_only_no_dump"));
        /* invalid scene + cancel/reset paths */
        assert(gta6_exf_command("capture", "X", 1, msg, sizeof msg) == -1);
        assert(gta6_exf_command("cancel", NULL, 1, msg, sizeof msg) == 0);
        assert(gta6_exf_command("reset", NULL, 1, msg, sizeof msg) == 0);
        assert(gta6_exf_json(0, json, sizeof json) > 0);
        assert(strstr(json, "\"captures_accepted\":0"));
    }

    puts("PASS: GTA VI hook simulation (install, raw aim, vehicle class, cave clash, closed game, other version, restart)");
    return 0;
}
