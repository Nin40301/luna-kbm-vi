# LUNA KBM VI v46 — saúde de endpoint + cache do scanner (HID amplo/reconnect)

KBM 0.64.0 · PKG Jogos 01.046.000 · Title PPSA51258.
Base v45 intacta (PKG v45 conferido antes/depois:
`32abb539fd69fe3b6addbc28db7c8408910dc5e000e8724dd1ea00790fde7839`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v46 fecha os itens P2 12/13 da
PESQUISA-HID-GENERICO-PS5-LUNA.md (scanner e stall/recovery).

## Gap real que a v46 fecha

Até a v45 só o mouse silencioso tinha recovery automática. Um
endpoint capturado com stall repetido, outro status de erro
repetido ou falha de `USB_FS_START` consecutiva só engordava os
contadores do log RATE — clear-stall + re-arm em loop silencioso,
sem escalar. E o scanner reprova(va) todo path ugen não-HID/sem
match a cada passagem de 1 s, sem cache e sem debounce de replug:
replug rápido podia colidir com o worker anterior no mesmo path.

## Melhoria real

- **Módulo puro `kbm_v46.*`** (sem alocação, relógio injetado,
  host-testado), seguindo o padrão v41–v45.
- **Saúde por endpoint**: contadores consecutivos de stall, outro
  status de erro (incl. timeout; cancelled é teardown e não conta)
  e falha de START. Sucesso de completion zera tudo e desarma o
  latch; sucesso de START zera só o streak de START (o re-arm após
  clear-stall não pode apagar o streak de stall, senão endpoint
  stallando nunca escalaria). Limiares dentro de janela de 10 s:
  stall ≥5, outro ≥5, START ≥8. Streak mais velho que a janela
  reinicia (falha espalhada por minutos não acumula). **Uma
  escalação por episódio** (latch até sucesso/reset), com motivo
  nomeado (`stall`/`other_status`/`start_fail`).
- **Wiring real no bridge**: o worker alimenta a saúde a cada
  250 ms a partir dos deltas dos stats de endpoint/START já
  existentes (`st_ok/st_stalled/st_other+st_timeout/start_ok/
  start_err`, com reset de janela do `log_window` tratado).
  Regra de ordem no intervalo: sucesso primeiro, depois as falhas
  do intervalo contam como streak novo — mouse saudável com stall
  ocasional nunca acumula; endpoint que só stalla escala.
  Escalação chama o `request_recovery` existente (orçamento/
  cooldown já existentes, nunca loop), com log `v46 endpoint
  health: …` e notify únicos por episódio. Se o recovery for
  negado por orçamento/cooldown, o episódio não re-escala até
  sucesso/reset (F8 manual continua disponível).
- **Cache do scanner**: path conhecido não-HID/sem match é pulado
  por TTL curto. Device presente: TTL 10 s do probe completo, mas
  identidade (VID/PID) é conferida barato a cada passagem (open +
  device descriptor, sem fetch/parse do config) — troca de
  VID/PID no mesmo path ou expiração do TTL reprova na hora.
  Path ausente: TTL 2 s sem nem abrir (plug novo é visto dentro
  disso). Capacidade 96 paths (faixa do scanner = 90), evicção do
  mais velho.
- **Debounce de replug**: mesmo VID/PID + mesmo path reaparecendo
  <2 s depois da liberação da captura é segurado aquela passagem
  (log `v46 replug debounce: …`), em vez de recapturar em loop.
  Retake intencional de recovery (F8/mouse silencioso/v46) **não**
  é debounced — retoma na hora. Pad/volante não é debounced.
- **Diagnóstico API/UI `/test`**: `/api/test_state` (`hid.v46_*`)
  e `/api/prompt_icons_state` (`v35.v46`) expõem escalações,
  último motivo (ex.: `stall_ep81`), streaks atuais, paths em
  cache, passagens puladas, reprobes e hits de debounce. UI
  `/test` ganha a linha **Saúde endpoint/scanner (v46)** no grid
  HID e o resumo v46 na linha de prompts. Sem provider, zeros/
  `none` — nada inventado.

## Testes (VM)

- `tests/test_v46.c`: **219 checks PASS** (limiares stall/outro/
  START, latch de uma escalação por episódio, sucesso zera,
  start_ok preserva streak de stall, janela de 10 s reinicia
  streak velho, batch com sucesso+stall não acumula, cache
  presente/ausente com TTL, swap VID/PID reprova, expiração
  reprova, debounce <2 s mesmo VID/PID+path e não segura device/
  path diferente, capacidade 90 paths + evicção) + ASan/UBSan
  PASS (`logs/test-v46-asan.log`).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v45 e HTTP com
  asserts novos de `hid.v46_*` e `v35.v46`. Log em
  `logs/build-v46.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`.
- ELF bridge e diag compilados; imports UND idênticos aos da v45
  (bridge 99 símbolos, diag idêntico, sem `calloc`/`qsort` novos
  — regressão LUNA-E04 da v25 não repetida).
- Launcher: mesmo passo da v45 (o `build_wsl.sh` reusa
  `launcher/luna-kbm.payload` antigo); corrigido copiando o ELF
  v46 novo e rebuildando o launcher
  (`logs/build-launcher-v46.log`). Staging validado com payload
  byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady
  (source e package) e roundtrip/extract com payload idêntico
  ao ELF e `param.json` 01.046.000 categoria Jogos (0).

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `a556b99db28df4e9d1edc159da408129080c96db0d39df41859a17ee042e7e4d`.
- ELF: `luna-kbm-vi-v46.elf`, 2.843.560 bytes, SHA-256
  `5d1f365cc96bae00a494a20ecd42f958308b4d5c196ba1f6f542a0abffa7aee3`.
- ZIP: `luna-kbm-vi-v46.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- A saúde é alimentada por deltas de stats a cada 250 ms, não por
  evento individual: dentro de um intervalo a ordem sucesso/falha
  é a regra documentada acima, não a ordem real do kernel. Streak
  é "consecutivo sem intervalo de sucesso", aproximação honesta —
  limiares foram escolhidos para não disparar em device saudável.
- Escalação negada por orçamento/cooldown do recovery não é
  repetida no mesmo episódio (por desenho, anti-loop): device
  morto de verdade pode precisar de F8/replug manual.
- Cache: device presente não-HID ainda é aberto a cada passagem
  para o check de identidade (economiza fetch+parse do config,
  não o open). Path ausente pode atrasar a detecção de um plug
  novo em até ~2 s + 1 passagem. Device que muda de modo com o
  mesmo VID/PID (ex.: volante em mode-switch) só é reprovado
  após o TTL de 10 s. Sony/DualSense continua nunca tocado
  (identidade excluída como no probe).
- Debounce pode segurar recaptura legítima rápida (desplugou e
  replugou o mesmo device em <2 s) por até 2 s. É o preço do
  anti-loop; recovery intencional não é afetado.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`), stall real de
  endpoint e replug real: só o console prova. Nada aqui foi
  provado no console.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v46 (01.046.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R iguais à v45. F10/F11: linha v46 com
   escalações 0, último `none`, cache paths >0 e pulados subindo
   — foto dela.
3. Desplugar e replugar o mouse rápido: deve voltar sozinho
   (debounce segura <2 s se for o mesmo path; log/notificação
   não deve entrar em loop).
4. Foto/vídeo do que não responder; rollback é o PKG v45.
