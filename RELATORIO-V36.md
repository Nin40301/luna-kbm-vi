# LUNA KBM VI v36 — plano de keycap estruturado (rótulo, tipo, gesto, tamanho)

KBM 0.54.0 · PKG Jogos 01.036.000 · Title PPSA51258.
Base v35 intacta (PKG v35 conferido antes/depois:
`12c0c7b22497a7cdc9a538317647eb571c2432c620b88e0a4e2151d9224f8d9e`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v36 fecha

A v35 resolve a tecla real do binding, mas só como nome interno
(`SPACE`, `MOUSE4`, `WHEEL_UP`, `CTRL+SEMICOLON`). Um renderer
alimentado disso desenharia nome de enum dentro do jogo, não saberia
teclado × mouse × roda, toque × segurar, e poderia truncar rótulo
longo no slot do prompt. A v36 transforma cada resolução num plano
pronto pro renderer, fail-closed.

## Melhoria real

- **Módulo puro `kbm_v36`** (sem alocação, host-testado): rótulo
  humano PT-BR por tecla (Espaço, Mouse 4, Roda cima, Ctrl+;,
  LMB/RMB/MMB, setas ↑↓←→, Num Enter…), tipo estruturado
  `keyboard|mouse|wheel|chord`, gesto `tap|hold` (roda de armas e
  mapa carregam o anel de segurar — 8 prompts hold no catálogo) e
  largura/fonte determinísticas: cap de até 3,6 teclas quadradas,
  fonte encolhe até caber; abaixo de 450‰ (ilegível na TV) o plano
  recusa `keycap_too_wide` em vez de truncar.
- **Cobertura exaustiva**: os 141 códigos nomeados da tabela de
  teclas têm keycap legível que cabe; chord de cada um ou cabe
  legível ou recusa limpo. Nenhum nome interno vaza pro cap.
- **Gate herdado da v35**: toggle OFF/kill switch vencem, triângulo
  sem sinal E×F provado recusa (`no_exf_signal`), conflito/sem
  tecla/reservada recusam com o mesmo motivo. `plan_allowed` exige
  gate + label que cabe; `draw_allowed` exige renderer provado,
  que segue **0** — nenhum ícone é trocado/fingido nesta versão.
- **Wiring real**: API `/api/prompt_icons_state` expõe por prompt
  `keycap_label/alt_label/kind/gesture/width/font_permille/fits/
  plan_allowed/plan_reason` e resumo `v35.v36` (planejados,
  segurar, mouse, roda, chord, labels que cabem, largura máxima).
  UI `/test` lista o keycap legível com `(segurar)` e o resumo
  `keycaps planejados=… cabem=30/30`.

## Testes (VM)

- `tests/test_v36.c`: 748 checks — exaustivo dos 141 códigos
  nomeados (label + chord), rótulos/tipos/gestos, dimensionamento
  determinístico e recusa ilegível, factory 30/30 planejados com
  8 hold, gate herdado (sem sinal E×F / toggle OFF), preset mouse
  (alternativa Mouse 4) e canhoto (P). ASan/UBSan limpo.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch) verde;
  HTTP confirma `keycap_label=Espaço`, gesto hold na roda de armas,
  plano do triângulo recusado sem sinal e resumo v36
  (planejados=26 com toggle ON — 4 triângulos recusam —, hold=8,
  cabem=30/30); i18n 9 idiomas × 221 chaves.
- Build PS5 completo; imports idênticos aos da v35 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta). Staging
  validado com payload byte a byte igual ao ELF novo (o staging do
  launcher trazia o payload da v35; foi substituído e revalidado),
  LunaPkgTool validate/VerifyChecksums `Accepted=True`, roundtrip
  com payload idêntico, param `01.036.000` categoria Jogos (0).

## Artefatos

- PKG Jogos 01.036.000: 5.326.573 bytes,
  SHA-256 `960c9ebd87cd73bf8b762bdb42e5e91b6d0b0ff9441238dd7e90c20634e957b1`.
- ELF KBM 0.54.0: 2.679.344 bytes,
  SHA-256 `f001ae786e2759e020a7b2b29a64c8f283d5622c66573765e7768431c10ca577`.

## O que só o PS5 prova

Lista de keycaps legíveis seguindo preset/remap ao vivo no console
e, acima de tudo, a coleta E×F (PPSA38500 01.002.001, build
930.087.019, FW 14.23) que destrava sinal+renderer para o ícone
real. Sem ela, triângulo continua recusando — por desenho.
