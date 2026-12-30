# LUNA KBM VI v45 — mnemônicos por letra impressa do layout (HID amplo)

KBM 0.63.0 · PKG Jogos 01.045.000 · Title PPSA51258.
Base v44 intacta (PKG v44 conferido antes/depois:
`306cf5c8ad304a990bbd237d19738b7324596ed1a02b1c0fb1dcd69c0591fb3a`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v45 fecha o resíduo de layout que a v37 deixou:
legenda certa, binding ainda posicional para tudo. (bInterval por
velocidade já estava fechado na v30; legenda de keycap na v37.)

## Gap real que a v45 fecha

A v37 relabela o keycap com a legenda impressa do layout
(ABNT2/AZERTY/QWERTZ/JIS/ISO), mas o binding continuava posicional:
num AZERTY o mapa factory "M" é a posição impressa "," e a tecla
impressa M (posição SEMICOLON) não fazia nada; num QWERTZ objetivo
Z e subopções Y estavam nas letras impressas trocadas. Quem lê a
legenda aperta a letra impressa e nada acontece.

## Melhoria real

- **Módulo puro `kbm_v45.*`**: posição que imprime cada letra por
  layout (US/ABNT2/ISO/JIS identidade — letras não mudam; AZERTY
  A/Q/W/Z/M, QWERTZ Y/Z), cluster de movimento impresso
  (WASD, AZERTY ZQSD), classificação mnemônica por ação e plano de
  transformação em duas fases com recusa por conflito (destino
  ocupado em camada sobreposta com o mesmo modificador de chord
  mantém a tecla original e conta a recusa; a troca QWERTZ Y↔Z
  passa porque os dois se movem; iteração até ponto fixo para a
  recusa em cascata não criar colisão nova).
- **Config persistida** `layout_mnemonics=positional|letter`
  (INI + JSON de config). Padrão `positional` = comportamento v44
  byte a byte no mapping: instalar sem mexer não muda tecla
  nenhuma. No modo `letter`, ações mnemônicas (M=mapa, R, T, H, I,
  P, Z/Y, Ctrl+M/Shift+M, parceiro, porta-malas, modos B…) cuja
  tecla guardada é nome de letra seguem a letra impressa do
  layout: AZERTY move 4 no perfil GTA (map, map_close, Ctrl+M,
  Shift+M → posição SEMICOLON) e recusa 1 (objetivo Z: a letra Z
  impressa é a posição de movimento para frente, fica posicional);
  QWERTZ move 2 (Z/Y); ABNT2/ISO/JIS/US movem 0.
- **Movimento/cluster sempre posicional** nos dois modos: WASD
  físico (impresso ZQSD no AZERTY), cover Q, setas, rádio
  `, . /`, colchetes. Ergonomia do cluster nunca é espalhada para
  as posições das letras impressas.
- **Bridge**: a transformação roda numa cópia do perfil ao montar
  o mapping do engine (`apply_profile_locked`); o binding guardado
  nunca é reescrito, trocar de modo/layout ao vivo reaplica na
  hora (config_changed já suprime teclas seguidas) e voltar ao
  posicional é rollback imediato. Log `v45 mnemonics …` quando há
  movimento/recusa.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v45` (layout,
  modo, cluster impresso, mnemônicos=44, movidos, recusados,
  cluster=32, posição/legenda do mapa); endpoint token-gated
  `/api/prompt_icons_toggle?mnemonics=positional|letter` persiste
  via config; UI `/test` ganha o seletor **Mnemônicos** ao lado do
  layout e a linha de estado v45.

## Testes (VM)

- `tests/test_v45.c`: **252 checks PASS** (letra→posição por
  layout incl. injetividade A–Z × 6 layouts, cluster WASD/ZQSD,
  classificação mnemônica vs cluster, posicional não move nada em
  nenhum layout, AZERTY changed=4/refused=1 com mapa/Ctrl+M na
  posição SEMICOLON e objetivo/cover/movimento posicionais,
  QWERTZ changed=2 swap Z/Y, identidade ABNT2/ISO/JIS/US, mapping
  real do engine com TOUCHPAD na posição SEMICOLON e chord
  Ctrl+impresso-M, conflito forçado recusa sem roubar, dry-run não
  muta o perfil, roundtrip INI/JSON da config) + ASan/UBSan PASS
  (`logs/test-v45-asan.log`).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v44 e HTTP com
  asserts novos de `v35.v45` (posicional padrão, AZERTY+letter →
  cluster ZQSD, config JSON `layout_mnemonics`, restauração).
  Log em `logs/build-v45.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`.
- ELF bridge e diag compilados; imports UND idênticos aos da
  v44 (99 símbolos, sem `calloc`/`qsort` novos — regressão
  LUNA-E04 da v25 não repetida).
- Launcher: mesmo passo da v44 (o `build_wsl.sh` reusa
  `launcher/luna-kbm.payload` antigo); corrigido copiando o ELF
  v45 novo e rebuildando o launcher
  (`logs/build-launcher-v45.log`). Staging validado com payload
  byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady
  (source e package) e roundtrip/extract com payload idêntico
  ao ELF e `param.json` 01.045.000 categoria Jogos (0).

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `32abb539fd69fe3b6addbc28db7c8408910dc5e000e8724dd1ea00790fde7839`.
- ELF: `luna-kbm-vi-v45.elf`, 2.828.856 bytes, SHA-256
  `30eed5ec289c7ca9425d5e4efebc8d8484ddf2ffc6241437c24b91ce1f8d60d6`.
- ZIP: `luna-kbm-vi-v45.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- Modo `letter` lê os bindings como **nome da letra**: tecla
  capturada apertando a letra impressa num AZERTY/QWERTZ (guardada
  como usage da posição) é reinterpretada nesse modo. Por isso o
  padrão é posicional (fiel à captura) e o letter é opt-in.
- Só letras A–Z têm mnemônico; pontuação impressa (Ç, ~, ; do
  ABNT2, rádio/colchetes) segue posicional com legenda v37 — por
  desenho, é cluster ergonômico, não significado de letra.
- Presets que já mudam o cluster (ex.: left, mapa=COMMA) têm
  mnemônicos contados sobre o binding atual; tecla não-letra não
  é movida.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e o comportamento
  num teclado AZERTY/QWERTZ real: só o console prova. Nada aqui
  foi provado no console; no ABNT2/US do Miguel o esperado é
  movidos=0 nos dois modos.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v45 (01.045.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R iguais à v44. F10/F11: linha v45
   `positional`, movimento `WASD`, movidos 0 — foto dela.
3. Layout ABNT2 + mnemônicos por letra: movidos 0, mapa continua
   M. Voltar ao posicional desfaz na hora.
4. Foto/vídeo do que não responder; rollback é o PKG v44.
