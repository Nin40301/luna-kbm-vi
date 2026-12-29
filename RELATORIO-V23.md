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

Build final VM: suíte host completa + HTTP + i18n 9x217 + ASan prompt_icons,
ELF/launcher, staging Games 5 arquivos, LibProsperoPKG validator/checksums/
reader/launch-readiness aceitos, round-trip 14 arquivos com payload e icon0
byte a byte. PKG 4.932.916 bytes SHA-256
5c2e690f4f61a19baae48906341f8def17ac61d6d1256cdee27ca1163b37cd88;
ELF SHA-256 c0a6ba40b4761c09cc6e491270887fa3f1c2ce3b3a27366a0027a6f2c88f7689.
Entrega: app-v23/entrega/v23/. Só o PS5 prova Exp1/Exp2/Exp3 e a troca nativa.
