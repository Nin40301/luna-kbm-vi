# Relatório v23 — LUNA KBM VI (ícones reais)

KBM 0.41.0 · PKG Games 01.023.000 · Title PPSA51258.
Missão: ícones de verdade, não legendas — troca real prompt PS → tecla PC
dentro do GTA VI, reversível, um prompt por vez (triângulo→F, E, Espaço, R,
Tab, D-pad), coleta automática se faltar dado, fallback seguro.
Implementado: módulo puro `kbm_prompt_icons` (gate fail-closed, ordem,
evidência, missing_mask, card overlay), config `prompt_icons_mode/stage`
(default collect/triângulo-F), API `/api/prompt_icons_state`, assets originais
`assets/icons-v23/`, testes host dedicados. Troca nativa/overlay só liberam
com evidência do console (Exp1/Exp2/Exp3); sem prova, collect-only e nada é
escrito no jogo. Nada vazado/pirata/assets Rockstar. Não escrito no PS5.
