/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA prompt render decision layer: pure, host-tested, fail-closed.
 *
 * This module is NOT a console renderer and proves nothing on the PS5.
 * It only provides the three pure pieces a future renderer must pass
 * before it may draw anything, per PLANO-SINAL-EXF-ASSINATURA-V25.md:
 *
 *  1. AOB site signature: bytes+mask scan that must match exactly once
 *     AND hold the expected bytes at that site. 0 or >=2 matches, a
 *     divergent prologue, or a degenerate pattern = refused, no guess.
 *  2. E x F signal machine: triangle on foot is intrinsically ambiguous
 *     (interact=E and vehicle=F share the button), so context alone
 *     never decides. Only an exact match against a frozen, proven tuple
 *     table (supplied by the caller from labelled collection; this file
 *     ships NO tuples and invents no hashes), with a fresh event,
 *     coherent context, toggle ON and KBM owning the input, may yield
 *     SHOW_E / SHOW_F. Everything else is SHOW_KEEP (original triangle).
 *  3. Restore journal: drain -> restore -> verify, in that order, with
 *     per-entry original bytes recorded before any write. Restore and
 *     verify go through caller callbacks (host tests use fakes; a
 *     console backend would supply its own), so rollback is never
 *     claimed without read-back comparison.
 *
 * Nothing here touches game memory, draws, or writes anywhere.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

/* ---- 1. AOB scanner ---------------------------------------------------- */

/* Pattern byte i matches when (buf[i] & mask[i]) == (bytes[i] & mask[i]).
 * mask 0xFF = exact byte, 0x00 = wildcard, partial masks are allowed. */
typedef struct {
    const uint8_t *bytes;
    const uint8_t *mask;
    size_t len;
} KbmPrAobPattern;

typedef struct {
    size_t count;      /* total matches, overlapping ones included */
    size_t offset;     /* first match offset; valid only when count >= 1 */
    int unique;        /* count == 1 */
    int expected_ok;   /* expected bytes present verbatim at the site */
    int ok;            /* unique && expected_ok: site may be used */
    const char *reason;/* machine code */
} KbmPrAobResult;

/* Count matches of pat in buf[0..len). Returns the count (overlaps
 * included) and, when first_offset != NULL and count >= 1, stores the
 * first match offset. Invalid pattern (NULL, len 0, all-wildcard mask)
 * or NULL buf returns 0: a pattern that matches everywhere proves
 * nothing and must never look like a unique site. */
size_t kbm_prompt_render_aob_count(const uint8_t *buf, size_t len,
                                   const KbmPrAobPattern *pat,
                                   size_t *first_offset);

/* Full site check: unique AOB match AND expected[0..expected_len)
 * verbatim at the match offset (the prologue check; expected may be
 * longer than the pattern). expected is required: NULL/empty refuses,
 * because uniqueness alone does not prove the site is the right code. */
KbmPrAobResult kbm_prompt_render_aob_check(const uint8_t *buf, size_t len,
                                           const KbmPrAobPattern *pat,
                                           const uint8_t *expected,
                                           size_t expected_len);

/* ---- 2. E x F signal machine ------------------------------------------- */

#define KBM_PROMPT_RENDER_MAX_AGE_MS 120u /* older event = stale */

typedef enum {
    KBM_PR_SHOW_KEEP = 0, /* keep the original triangle prompt */
    KBM_PR_SHOW_E,        /* proven interact: show keycap E */
    KBM_PR_SHOW_F         /* proven vehicle enter/exit: show keycap F */
} KbmPrShow;

typedef enum {
    KBM_PR_STATE_UNKNOWN = 0, /* no proven tuple for this event */
    KBM_PR_STATE_PROVEN_E,
    KBM_PR_STATE_PROVEN_F,
    KBM_PR_STATE_AMBIGUOUS,   /* same exact tuple proven as E and as F */
    KBM_PR_STATE_STALE,       /* event too old / frame moved / clock back */
    KBM_PR_STATE_REFUSED      /* toggle, owner, menu, context or no signal */
} KbmPrState;

typedef enum {
    KBM_PR_OWNER_UNKNOWN = 0,
    KBM_PR_OWNER_KBM,       /* keyboard+mouse owns the input */
    KBM_PR_OWNER_DUALSENSE, /* real pad: PS glyphs must stay */
    KBM_PR_OWNER_SYSTEM     /* PS menu / settings / shell UI */
} KbmPrOwner;

/* One observed prompt event (read-only collection). Hashes/ids only,
 * never game text. 0 = field absent. in_vehicle/in_menu: -1 unknown,
 * 0 no, 1 yes. hold_variant: -1 unknown, 0 tap, 1 hold.
 * frame_id 0 = frame not tracked. */
typedef struct {
    uint64_t at_ms;
    uint64_t frame_id;
    uint32_t site_id;     /* proven AOB site id, 0 = no proven site */
    uint32_t icon_id;     /* glyph the game asked for (triangle) */
    uint64_t action_hash; /* S1: action id/hash at prompt construction */
    uint64_t label_hash;  /* S2: label/localisation token hash */
    uint32_t caller_id;   /* S3: caller/site that requested the prompt */
    int in_vehicle;
    int in_menu;
    int hold_variant;
} KbmPrEvent;

/* One frozen, proven tuple from labelled collection. Lookup is exact:
 * every field must equal the event's. The only non-exact field is
 * hold_variant == -1, meaning collection proved this action does not
 * distinguish tap/hold; a tuple with hold 0/1 demands that variant.
 * in_vehicle must be concrete (0/1) and in_menu must be 0, otherwise
 * the row is invalid and never matches. At least one of
 * action_hash/label_hash/caller_id must be nonzero (context alone,
 * S4, never proves E x F on foot). show must be SHOW_E or SHOW_F. */
typedef struct {
    uint32_t site_id;
    uint32_t icon_id;
    uint64_t action_hash;
    uint64_t label_hash;
    uint32_t caller_id;
    int in_vehicle;
    int in_menu;
    int hold_variant;
    KbmPrShow show;
} KbmPrTuple;

/* Current gate values at decision time (not at event time): toggle OFF
 * or a non-KBM owner kills the swap immediately, however perfect the
 * event evidence is. */
typedef struct {
    int toggle_on;
    KbmPrOwner owner;
} KbmPrGate;

typedef struct {
    KbmPrShow show;
    KbmPrState state;
    const char *reason; /* machine code */
    /* Input follows the icon: while SHOW_E, F must not send triangle;
     * while SHOW_F, E must not. SHOW_KEEP blocks neither (both send
     * triangle, as today). */
    int block_e;
    int block_f;
} KbmPrDecision;

/* Decide E/F/KEEP for one event against the frozen tuple table.
 * now_frame 0 = frame not tracked; when both frames are known and
 * differ, the event is stale. Any doubt -> SHOW_KEEP. */
KbmPrDecision kbm_prompt_render_decide(const KbmPrEvent *ev,
                                       const KbmPrTuple *tuples,
                                       size_t tuple_count,
                                       const KbmPrGate *gate,
                                       uint64_t now_ms, uint64_t now_frame);

const char *kbm_prompt_render_show_name(KbmPrShow show);
const char *kbm_prompt_render_state_name(KbmPrState state);

/* ---- 3. Restore journal: drain -> restore -> verify -------------------- */

#define KBM_PR_JOURNAL_MAX_ENTRIES 16
#define KBM_PR_JOURNAL_MAX_BYTES 16

typedef enum {
    KBM_PR_JOURNAL_IDLE = 0, /* recording originals; writes may happen */
    KBM_PR_JOURNAL_DRAIN,    /* stop new writes/input, let in-flight end */
    KBM_PR_JOURNAL_RESTORE,  /* put original bytes back, entry by entry */
    KBM_PR_JOURNAL_VERIFY,   /* read back and compare every entry */
    KBM_PR_JOURNAL_DONE,     /* drained, restored and verified */
    KBM_PR_JOURNAL_FAILED    /* a step failed; retry that step, no claim */
} KbmPrJournalPhase;

typedef struct {
    uint64_t id; /* caller-defined site id/offset; 0 is allowed */
    uint8_t original[KBM_PR_JOURNAL_MAX_BYTES];
    size_t len;
    int restored; /* original bytes written back ok */
    int verified; /* read-back matched the original */
} KbmPrJournalEntry;

typedef struct {
    KbmPrJournalPhase phase;
    KbmPrJournalEntry entries[KBM_PR_JOURNAL_MAX_ENTRIES];
    size_t count;
    int journal[3]; /* drain/restore/verify: -1 pending, 0 fail, 1 ok */
    const char *reason;
} KbmPrJournal;

/* Backend callbacks supplied by the caller. Return 1 on success.
 * write_fn puts bytes back at id; read_fn fills buf[0..len) from id. */
typedef int (*KbmPrWriteFn)(void *ctx, uint64_t id,
                            const uint8_t *bytes, size_t len);
typedef int (*KbmPrReadFn)(void *ctx, uint64_t id,
                           uint8_t *buf, size_t len);

void kbm_prompt_render_journal_init(KbmPrJournal *j);

/* Record original bytes for a site BEFORE writing over it. Only while
 * IDLE. Re-recording the same id with identical bytes is a no-op;
 * the same id with different bytes/len refuses (restoring either one
 * could be wrong). Full journal or len outside 1..MAX_BYTES refuses.
 * Returns 1 when recorded (or already recorded identically). */
int kbm_prompt_render_journal_record(KbmPrJournal *j, uint64_t id,
                                     const uint8_t *original, size_t len);

/* IDLE -> DRAIN. Returns 1 on transition. Recording closes here. */
int kbm_prompt_render_journal_begin_drain(KbmPrJournal *j);

/* Report the drain outcome (1 = drained). Only in DRAIN. Success moves
 * to RESTORE; failure stays FAILED at drain and may be retried by
 * calling this again. Returns the resulting phase. */
KbmPrJournalPhase kbm_prompt_render_journal_drain_done(KbmPrJournal *j,
                                                       int ok);

/* Write every not-yet-restored entry back through write_fn. Only in
 * RESTORE (drain must have succeeded first). Already-restored entries
 * are not rewritten, so a retry after a partial failure only redoes
 * the pending ones. All restored -> VERIFY; any failure -> FAILED
 * (retryable). An empty journal restores trivially but is journaled.
 * Returns the resulting phase. */
KbmPrJournalPhase kbm_prompt_render_journal_restore(KbmPrJournal *j,
                                                    KbmPrWriteFn write_fn,
                                                    void *ctx);

/* Read every entry back through read_fn and compare with the recorded
 * original. Only in VERIFY. All match -> DONE; any read failure or
 * mismatch -> FAILED (retryable; restored flags are kept). Returns
 * the resulting phase. DONE is the only phase that may be reported
 * as "rolled back". */
KbmPrJournalPhase kbm_prompt_render_journal_verify(KbmPrJournal *j,
                                                   KbmPrReadFn read_fn,
                                                   void *ctx);

const char *kbm_prompt_render_journal_phase_name(KbmPrJournalPhase phase);
