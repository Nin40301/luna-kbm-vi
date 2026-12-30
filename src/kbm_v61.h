/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA KBM VI v61 — frozen-proof registry (profile table as data).
 *
 * Roadmap v51-v65 (multi-version/firmware, combo by combo,
 * fail-closed): v51 made the promotion ladder executable, v52-v58
 * fed rungs 1-6 with real collectors, v59 built the rung-7 proof
 * bundle and v60 collected the profile-key parts. Three closures
 * were still impossible in code, not just unproven on the console:
 *   rung 3  the expected site context could never be frozen
 *           (collector passes have_expected_hash=0 forever);
 *   rung 7  external_photo_verified was hardcoded 0 in runtime
 *           with no defined place to freeze a checked photo/log;
 *   key     kstuff/elfldr could never count as FROZEN provenance
 *           (v60 accepts it, nothing could ever supply it).
 * Each future console proof would have needed a code change in
 * three places — exactly what the compat matrix forbids ("tabela
 * de perfis como dados ... a linha nova nao exigir codigo novo").
 *
 * v61 is that table: one row per frozen combo proof
 * (firmware+title+version exact, install/model constrained when
 * the row names them), carrying any of: frozen context hash
 * (rung 3), frozen stack parts name@version#hash (profile key),
 * frozen photo code+digest (rung 7), and a proof_ref naming the
 * evidence the row was frozen from. The built-in table is EMPTY
 * today — no console proof has been frozen yet, and an invented
 * row would be a fake proof. Freezing Miguel's first real proof
 * is adding one row here, nothing else.
 *
 * Fail-closed rules:
 *   - a row is validated whole (listed firmware, title/version
 *     formats, install/model whitelists, stack name@version#hash
 *     with >=8 hex, photo code LUNA-XXXX-XXXX + nonzero digest,
 *     proof_ref required, at least one frozen field); an invalid
 *     row never applies, it refuses by name;
 *   - duplicate/ambiguous rows for one combo refuse, never pick
 *     the "closest";
 *   - install/model named by the row must equal the collected
 *     values; collected-unknown does not satisfy a named
 *     constraint (unknown is not a match);
 *   - frozen context only decides rung 3 on the exact v55 state
 *     it can decide: context_unknown at the original site with a
 *     collected hash (match = 1, mismatch = known 0). A hooked
 *     site stays uncounted even on hash match: the original
 *     bytes under our jump are unprovable;
 *   - a frozen stack part only applies when this console's
 *     process probe actually saw that name: a row frozen from
 *     one console must not claim another console's stack;
 *   - frozen photo code+digest are only presented to
 *     kbm_v59_verify against the live bundle; a stale photo
 *     (evidence changed since) mismatches and rung 7 stays -1.
 *
 * Pure C, no allocation, never writes to the game. The API
 * supplies the collected combo; tests inject synthetic tables.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define KBM_V61_BIT_CONTEXT  (1u << 0)
#define KBM_V61_BIT_KSTUFF   (1u << 1)
#define KBM_V61_BIT_ELFLDR   (1u << 2)
#define KBM_V61_BIT_PHOTO    (1u << 3)

typedef struct {
    uint32_t firmware;       /* BCD, e.g. 14.23 = 0x1423 */
    char title_id[16];       /* PPSA + 5 digits */
    char game_version[16];   /* NN.NNN.NNN */
    char install[64];        /* "" = row does not constrain */
    char model[16];          /* "" | "base" | "pro" */
    uint64_t context_hash;   /* frozen v55 context hash, 0 = none */
    char kstuff[64];         /* "name@version#hash" or "" */
    char elfldr[64];         /* "name@version#hash" or "" */
    char photo_code[16];     /* "LUNA-XXXX-XXXX" or "" */
    uint64_t photo_digest;   /* frozen v59 digest, 0 = none */
    char proof_ref[48];      /* evidence the row was frozen from */
} KbmV61Row;

/* Collected combo on this console. install/model "" = unknown. */
typedef struct {
    uint32_t firmware;
    char title_id[16];
    char game_version[16];
    char install[64];
    char model[64];          /* wider than row: malformed
                                collected value mismatches
                                instead of truncating to match */
} KbmV61Combo;

typedef struct {
    int collected;           /* combo complete enough to look up */
    char verdict[36];        /* not_collected | not_frozen |
                                frozen_applies |
                                frozen_row_refused */
    char reason[64];         /* named refusal / constraint */
    int row_index;           /* applying row, -1 = none */
    uint32_t applies_mask;   /* KBM_V61_BIT_* frozen fields live */
    uint64_t context_hash;
    char kstuff[64];
    char elfldr[64];
    char photo_code[16];
    uint64_t photo_digest;
    char proof_ref[48];
    int table_rows;          /* rows in the table consulted */
} KbmV61Diag;

void kbm_v61_diag_default(KbmV61Diag *out);

/* Built-in frozen table. Empty today (count 0): no console proof
 * frozen yet. Row accessor returns NULL out of range. */
int kbm_v61_table_count(void);
const KbmV61Row *kbm_v61_table_row(int index);

/* 1 when the row is well-formed whole; else 0 + named reason. */
int kbm_v61_row_validate(const KbmV61Row *row, char *reason, size_t n);

/* 1 when every row validates and no two rows can apply to the
 * same combo (same fw+title+version+install+model). */
int kbm_v61_table_validate(const KbmV61Row *rows, int count,
                           char *reason, size_t n);

/* Exact-combo lookup. Never picks a near miss. */
void kbm_v61_lookup(const KbmV61Row *rows, int count,
                    const KbmV61Combo *combo, KbmV61Diag *out);

/* Rung-3 value after applying a frozen context hash to a v55
 * verdict. Returns current unchanged unless the frozen hash can
 * honestly decide (see header). site_kind: KbmV55SiteKind
 * (1 = original site). */
int kbm_v61_context_rung3(const KbmV61Diag *diag,
                          const char *v55_verdict, int site_kind,
                          uint64_t collected_context_hash,
                          int current);

/* Frozen stack part ("name@version#hash") when it applies AND
 * this console's probe saw that name; else "". which: 0 kstuff,
 * 1 elfldr. seen = comm name from the v60 probe ("" = not seen). */
const char *kbm_v61_stack_part(const KbmV61Diag *diag, int which,
                               const char *seen);
