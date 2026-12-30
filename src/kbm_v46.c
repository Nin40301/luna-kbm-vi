/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v46 — endpoint health + scanner cache (see kbm_v46.h).
 * Pure C, no allocation, injected clock. */
#include "kbm_v46.h"
#include <string.h>

/* ---- endpoint health ---------------------------------------------- */

const char *kbm_v46_reason_name(KbmV46Reason reason) {
    switch (reason) {
    case KBM_V46_REASON_STALL: return "stall";
    case KBM_V46_REASON_OTHER: return "other_status";
    case KBM_V46_REASON_START: return "start_fail";
    default: return "none";
    }
}

void kbm_v46_health_init(KbmV46EpHealth *h) {
    if (h) memset(h, 0, sizeof(*h));
}

void kbm_v46_health_reset_episode(KbmV46EpHealth *h) {
    if (!h) return;
    h->consec_stall = h->consec_other = h->consec_start = 0;
    h->stall_since_ns = h->other_since_ns = h->start_since_ns = 0;
    h->escalated = 0;
}

void kbm_v46_health_success(KbmV46EpHealth *h) {
    kbm_v46_health_reset_episode(h);
}

void kbm_v46_health_start_ok(KbmV46EpHealth *h) {
    if (!h) return;
    h->consec_start = 0;
    h->start_since_ns = 0;
    if (h->escalated && h->last_reason == KBM_V46_REASON_START)
        h->escalated = 0;
}

KbmV46Reason kbm_v46_health_note(KbmV46EpHealth *h, KbmV46Reason kind,
                                 unsigned count, uint64_t now_ns) {
    if (!h || !count) return KBM_V46_REASON_NONE;
    unsigned *streak;
    uint64_t *since;
    unsigned threshold;
    switch (kind) {
    case KBM_V46_REASON_STALL:
        streak = &h->consec_stall; since = &h->stall_since_ns;
        threshold = KBM_V46_STALL_THRESHOLD; break;
    case KBM_V46_REASON_OTHER:
        streak = &h->consec_other; since = &h->other_since_ns;
        threshold = KBM_V46_OTHER_THRESHOLD; break;
    case KBM_V46_REASON_START:
        streak = &h->consec_start; since = &h->start_since_ns;
        threshold = KBM_V46_START_THRESHOLD; break;
    default:
        return KBM_V46_REASON_NONE;
    }
    /* A streak that started longer than the window ago (or a clock
     * step backwards) restarts: scattered failures over minutes are
     * not a consecutive episode. */
    if (!*streak || now_ns < *since ||
        now_ns - *since > KBM_V46_WINDOW_NS) {
        *streak = count;
        *since = now_ns;
    } else {
        *streak += count;
    }
    if (*streak < threshold || h->escalated) return KBM_V46_REASON_NONE;
    h->escalated = 1;
    h->last_reason = kind;
    h->last_escalation_ns = now_ns;
    ++h->escalations;
    return kind;
}

KbmV46Reason kbm_v46_health_note_batch(KbmV46EpHealth *h,
                                       unsigned ok_delta,
                                       unsigned stall_delta,
                                       unsigned other_delta,
                                       unsigned start_ok_delta,
                                       unsigned start_err_delta,
                                       uint64_t now_ns) {
    if (!h) return KBM_V46_REASON_NONE;
    if (ok_delta) kbm_v46_health_success(h);
    KbmV46Reason r = kbm_v46_health_note(h, KBM_V46_REASON_STALL,
                                         stall_delta, now_ns);
    if (r != KBM_V46_REASON_NONE) return r;
    r = kbm_v46_health_note(h, KBM_V46_REASON_OTHER, other_delta, now_ns);
    if (r != KBM_V46_REASON_NONE) return r;
    if (start_ok_delta) {
        kbm_v46_health_start_ok(h);
        return KBM_V46_REASON_NONE; /* success in interval: see header */
    }
    return kbm_v46_health_note(h, KBM_V46_REASON_START,
                               start_err_delta, now_ns);
}

/* ---- scanner cache ------------------------------------------------- */

void kbm_v46_cache_init(KbmV46ScanCache *c) {
    if (c) memset(c, 0, sizeof(*c));
}

static KbmV46CacheEntry *find_entry(KbmV46ScanCache *c, const char *path) {
    if (!c || !path) return NULL;
    for (size_t i = 0; i < c->n; ++i)
        if (!strcmp(c->entries[i].path, path)) return &c->entries[i];
    return NULL;
}

const KbmV46CacheEntry *kbm_v46_cache_lookup(const KbmV46ScanCache *c,
                                             const char *path) {
    /* find_entry does not mutate through the returned pointer here. */
    return find_entry((KbmV46ScanCache *)c, path);
}

int kbm_v46_cache_should_skip(KbmV46ScanCache *c, const char *path,
                              uint16_t vid, uint16_t pid, uint64_t now_ns) {
    KbmV46CacheEntry *e = find_entry(c, path);
    if (!e || !e->negative) return 0;
    if (now_ns >= e->expires_ns) return 0;      /* TTL over: re-probe */
    if (e->vid != vid || e->pid != pid) return 0; /* swapped: re-probe */
    ++e->skips;
    ++c->skipped_total;
    return 1;
}

static KbmV46CacheEntry *entry_for(KbmV46ScanCache *c, const char *path) {
    KbmV46CacheEntry *e = find_entry(c, path);
    if (e) return e;
    if (c->n < KBM_V46_CACHE_MAX) {
        e = &c->entries[c->n++];
    } else {
        /* Evict the stalest entry: earliest of expiry/last match. */
        size_t victim = 0;
        uint64_t stalest = UINT64_MAX;
        for (size_t i = 0; i < c->n; ++i) {
            uint64_t t = c->entries[i].negative
                ? c->entries[i].expires_ns : c->entries[i].last_match_ns;
            if (t < stalest) { stalest = t; victim = i; }
        }
        e = &c->entries[victim];
        ++c->evictions;
    }
    memset(e, 0, sizeof(*e));
    size_t len = strlen(path);
    if (len >= sizeof(e->path)) len = sizeof(e->path) - 1;
    memcpy(e->path, path, len);
    e->path[len] = 0;
    return e;
}

void kbm_v46_cache_record(KbmV46ScanCache *c, const char *path,
                          uint16_t vid, uint16_t pid, int found,
                          uint64_t now_ns) {
    if (!c || !path || !path[0]) return;
    KbmV46CacheEntry *old = find_entry(c, path);
    if (old && old->negative &&
        (now_ns >= old->expires_ns || old->vid != vid || old->pid != pid))
        ++c->reprobes;
    KbmV46CacheEntry *e = entry_for(c, path);
    e->vid = vid;
    e->pid = pid;
    if (found) {
        e->negative = 0;
        e->expires_ns = 0;
        e->last_match_ns = now_ns;
    } else {
        e->negative = 1;
        e->expires_ns = now_ns + (vid ? KBM_V46_PRESENT_TTL_NS
                                      : KBM_V46_ABSENT_TTL_NS);
    }
}

void kbm_v46_cache_note_released(KbmV46ScanCache *c, const char *path,
                                 uint16_t vid, uint16_t pid,
                                 uint64_t now_ns) {
    if (!c || !path || !path[0] || !vid) return;
    KbmV46CacheEntry *e = entry_for(c, path);
    e->last_released_ns = now_ns;
    e->released_vid = vid;
    e->released_pid = pid;
}

int kbm_v46_cache_debounce(KbmV46ScanCache *c, const char *path,
                           uint16_t vid, uint16_t pid, uint64_t now_ns) {
    KbmV46CacheEntry *e = find_entry(c, path);
    if (!e || !e->last_released_ns || !vid) return 0;
    if (e->released_vid != vid || e->released_pid != pid) return 0;
    if (now_ns < e->last_released_ns) return 0;
    if (now_ns - e->last_released_ns >= KBM_V46_REPLUG_DEBOUNCE_NS)
        return 0;
    ++c->debounce_hits;
    return 1;
}

size_t kbm_v46_cache_active_paths(const KbmV46ScanCache *c,
                                  uint64_t now_ns) {
    size_t active = 0;
    if (!c) return 0;
    for (size_t i = 0; i < c->n; ++i)
        if (c->entries[i].negative && now_ns < c->entries[i].expires_ns)
            ++active;
    return active;
}
