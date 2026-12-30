/* SPDX-License-Identifier: GPL-3.0-or-later
 * LUNA v28: coleta/sombra E x F estavel.
 *
 * Melhoria real sobre v27: a coleta completa deixa de ser
 * estruturalmente impossivel.
 *  1. Persistencia da sessao E x F (hashes/candidatos apenas) em
 *     arquivo proprio, com checksum e validacao de caps: sobrevive a
 *     fechar a LUNA, reiniciar o console (boot 2) e reinstalar o PKG.
 *     Retomada automatica no primeiro uso.
 *  2. Historico de capturas aceitas + desfazer a ultima (cena errada
 *     nao conta como evidencia e pode ser refeita sem reset total).
 *  3. Sombra so-log: contadores would_show E/F/keep + motivos, sem
 *     desenhar nada e sem alterar input. Sem tupla provada, keep.
 *  4. Resumo real da sessao para a API de icones (antes: defaults
 *     pre-console fixos, mesmo com coleta em andamento).
 *
 * Nada aqui le/escreve memoria do jogo, desenha icone ou inventa
 * sinal: renderer_ready continua 0 ate prova no console.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "kbm_exf_backend.h"

#define KBM_V28_SESSION_MAGIC "LUNEXF28"
#define KBM_V28_SESSION_FORMAT 1u
/* Hard cap on the persisted blob: 20 captures x 16384 pages x 16 B
 * is ~5.2 MiB; anything bigger is refused, never truncated silently. */
#define KBM_V28_MAX_BLOB (8u * 1024u * 1024u)

/* Serialize the session (wizard, coverage, boot ids, vmmap summary,
 * shadow counters, history and every stored capture's page hashes).
 * Returns bytes written, or -1 when cap is too small / session bad.
 * Caller owns buf. No raw game bytes: hashes and metadata only. */
int kbm_v28_session_serialize(const KbmExfSession *s, uint8_t *buf,
                              size_t cap);
/* Upper bound for the blob of this session, 0 when invalid. */
size_t kbm_v28_session_blob_size(const KbmExfSession *s);
/* Restore into a fresh/reset session. Validates magic, format,
 * checksum, scene/page caps and string bounds; any mismatch refuses
 * the whole blob (session left reset, reason in last_reason).
 * Returns 1 restored, 0 refused. Sets resumed=1 on success when the
 * blob carried at least one accepted capture. */
int kbm_v28_session_deserialize(KbmExfSession *s, const uint8_t *buf,
                                size_t len);

/* Undo the last accepted capture: removes its stored page hashes
 * (when still stored), decrements the wizard coverage it added and
 * re-asks that scene. Returns 1 undone, 0 nothing to undo. */
int kbm_v28_session_undo_last(KbmExfSession *s);

/* Shadow log-only accounting. decision is a KbmExfShadow from
 * kbm_exf_shadow_decide; only counters move. block_e/block_f are
 * deliberately ignored here: shadow never alters input. */
void kbm_v28_shadow_log(KbmExfSession *s, const KbmExfShadow *d);

/* One-line PT summary of collection progress for UI/toast. */
int kbm_v28_progress_pt(const KbmExfSession *s, char *buf, size_t n);

/* Real session summary for the prompt-icons API (v28: no more fixed
 * pre-console defaults while a collection is in progress). */
typedef struct {
    KbmExfCoverage coverage;
    KbmExfScene scene;
    char text_prot[16];
    int resumed, persisted;
    unsigned history_count, captures_accepted;
    KbmExfShadowStats shadow;
} KbmV28Summary;
void kbm_v28_session_summary(const KbmExfSession *s, KbmV28Summary *out);
