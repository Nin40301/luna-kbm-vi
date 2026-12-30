# LUNA KBM VI v37 — keycap com a legenda do layout do teclado

KBM 0.55.0 · PKG Jogos 01.037.000 · Title PPSA51258.
Base v36 intacta (PKG v36 conferido antes/depois:
`960c9ebd87cd73bf8b762bdb42e5e91b6d0b0ff9441238dd7e90c20634e957b1`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v37 fecha

A v36 gera o keycap com a legenda **US** da tecla. Binding é
posicional (usage HID): num teclado ABNT2 a posição SEMICOLON é
impressa **Ç**, no AZERTY a posição Q é **A** e W é **Z**, no
QWERTZ Y/Z trocam, JIS/ISO diferem na pontuação. Renderer/UI com
legenda US mandaria esses jogadores apertarem uma tecla que o
teclado deles não tem naquela posição. É o item "layout na
config/UI" da pesquisa HID e "keycaps por layout" do roadmap de
prompts.

## Melhoria real

- **Módulo puro `kbm_v37`** (sem alocação, host-testado): legenda
  impressa por layout — **US, ABNT2, AZERTY, QWERTZ, JIS, ISO** —
  só nas posições que diferem (ABNT2 Ç/~/;/AltGr, AZERTY A/Q/Z/W/
  M/é…, QWERTZ Z/Y/Ö/Ä/Ü/ß, JIS @/:/半全/¥, ISO #/AltGr); o resto
  cai no rótulo v36 verbatim. Chord segue a legenda
  (`Ctrl+Ç`). Movimento/cluster continua posicional — só a
  legenda muda.
- **Plano relabelado e re-dimensionado**: largura/fonte
  recalculadas com a legenda do layout; legenda larga demais
  recusa `keycap_too_wide` em vez de truncar. Gate herdado:
  toggle OFF/kill switch vencem, triângulo sem sinal E×F recusa
  (`no_exf_signal`) em qualquer layout, `draw_allowed` segue
  exigindo renderer provado (**0**).
- **Config persistida** `keyboard_layout=us|abnt2|azerty|qwertz|
  jis|iso` no INI (padrão `us` = comportamento v36), exposta no
  JSON de config e trocável ao vivo pelo seletor **Layout do
  teclado** na tela `/test` (endpoint token-gated
  `/api/prompt_icons_toggle?layout=…`, persiste via config).
- **Wiring real**: API `/api/prompt_icons_state` expõe por prompt
  `layout/layout_relabeled/layout_alt_relabeled` com
  `keycap_label` já na legenda do layout, e resumo `v35.v37`
  (layout, planejados, legendas relabeladas, cabem). UI lista
  `layout=… legendas do layout=…`.

## Testes (VM)

- `tests/test_v37.c`: **1735 checks** — legendas por layout,
  chord, mouse inalterado, exaustivo dos códigos nomeados × 6
  layouts (toda legenda cabe legível), gate herdado (sem sinal
  E×F / toggle OFF), resumo US relabela 0 e remap p/ SEMICOLON
  relabela 1 no ABNT2. ASan/UBSan limpo.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch) verde;
  HTTP confirma `v37.layout=us→abnt2→us` pelo endpoint, config
  JSON com `keyboard_layout` e planejados=26/cabem=30 com toggle
  ON; i18n 9 idiomas × 221 chaves.
- Build PS5 completo; imports idênticos aos da v36 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta). Staging
  validado com payload byte a byte igual ao ELF novo (payload do
  launcher substituído e revalidado), LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady, roundtrip
  com payload idêntico, param `01.037.000` categoria Jogos (0).

## Artefatos

- PKG Jogos 01.037.000: 5.392.145 bytes,
  SHA-256 `7f424f2f5cbf9c17fbc6353d69b085b167aec4247e7caf572d49c84a77ace681`.
- ELF KBM 0.55.0: 2.704.864 bytes,
  SHA-256 `ca8af5dde42b28192197bdcebe9d504a8b3d2a8fc2a49f86ed73ec0bbb8091de`.

## O que só o PS5 prova

Seletor de layout mudando as legendas ao vivo no console (ABNT2
do Miguel: remap/preset com `;` vira **Ç** na lista) e, acima de
tudo, a coleta E×F (PPSA38500 01.002.001, build 930.087.019,
FW 14.23) que destrava sinal+renderer para o ícone real. Sem ela,
triângulo continua recusando — por desenho.
