# LUNA KBM VI v47 — polling medido + veredito de gargalo + drain adaptativo (HID amplo)

KBM 0.65.0 · PKG Jogos 01.047.000 · Title PPSA51258.
Base v46 intacta (PKG v46 conferido antes/depois:
`a556b99db28df4e9d1edc159da408129080c96db0d39df41859a17ee042e7e4d`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v47 fecha o item P2 11 da
PESQUISA-HID-GENERICO-PS5-LUNA.md (polling alto 2k/4k/8k: medir
primeiro, reduzir timeout do poll se o drain for o teto).

## Gap real que a v47 fecha

Até a v46 o polling era um inteiro grosseiro de reports/janela de
5 s/60 s (diluído pelo tempo parado), gap p50/p95/max (o p99 era
calculado e descartado), nominal desconhecido salvo inferência HS
por max_packet > 64, nenhum veredito de quem limita e timeout de
poll fixo em 2 ms: se o `poll()` não acorda no completion, o teto
de drenagem é ~500 drains/s qualquer que seja o mouse. Não dava
para classificar um mouse, nem provar/refutar gargalo de drain,
nem anunciar 2k/4k/8k com honestidade.

## Melhoria real

- **Módulo puro `kbm_v47.*`** (sem alocação, relógio injetado,
  host-testado), seguindo o padrão v41–v46.
- **Medição por sub-janelas de 250 ms** no worker do mouse:
  reports/s da janela (limite inferior, diluído por idle) + taxa
  pelo gap p50 (intervalo ativo), gaps p50/p95/**p99**/max
  publicados, max_batch da sub-janela e contadores de poll
  (ready/idle/late/err) por delta. Classificação em ~1 s de
  movimento, sem esperar a janela de log de 5 s/60 s.
- **Classificação medida 125/250/500/1k/2k/4k/8k só com
  evidência**: ≥32 reports (e ≥32 amostras de gap para a taxa de
  gap) e medido ≥80% do bucket. Gap p50 <100 µs é fisicamente
  impossível no fio (microframe HS = 125 µs) e vira evidência de
  batching, nunca claim de >8k. Pico da sessão guardado; classe
  efetiva expira 10 s após a última evidência (mouse trocado/
  reconfigurado não mantém claim velho).
- **Veredito de gargalo nomeado**: `device_nominal_limit`
  (medido ≈ nominal baixo: o mouse é o teto),
  `measured_ok` (drain acompanhando, incl. nominal alto
  alcançado), `drain_poll_timeout` (≥10% dos reports achados só
  após o timeout e taxa capada), `batch_coalescing`
  (max_batch ≥8 ou gap comprimido), `below_nominal_unexplained`
  (<50% do nominal sem evidência de drain/batch — nomeado, sem
  culpar o drain sem prova), `idle_low_activity`,
  `unknown_no_evidence`. Nominal desconhecido continua
  desconhecido; nenhum veredito inventa taxa do descriptor.
- **Drain adaptativo**: timeout do poll 2 ms → **1 ms** só com
  endpoint HS provado (speed/nominal ≥2k/classe medida ≥2k) ou
  classe medida ≥1k **e** mouse ativo (report há ≤250 ms);
  **0 ms** só para drenar backlog provado (último service com
  ≥2 completions), terminando no primeiro service vazio — cada
  iteração 0 ms drenou trabalho real, não gira em idle. Mouse
  genérico/parado e sleep-mode de wakeups espúrios mantêm
  exatamente o comportamento v46 (2 ms / sleep 1 ms). Log único
  ao entrar no adaptativo + linha `v47 polling` por janela de
  log e a cada troca de veredito com evidência.
- **Diagnóstico API/UI `/test`**: `/api/test_state` (`hid.v47_*`
  + `gap_us_p99`) e `/api/prompt_icons_state` (`v35.v47`) expõem
  medido/janela/gap/classe/pico/nominal/veredito/timeout/HS/
  batch/late/gaps/idade da evidência/transições/backlog. UI
  `/test` ganha a linha **Polling medido/gargalo (v47)** e o
  resumo v47 na linha de prompts. Sem provider, zeros/
  `unknown_no_evidence` — nada inventado.
- Correção colateral: o fmt JSON do hid estourou o scratch de
  1024 B do `kbm_json_fmt` ao entrar o `gap_us_p99` (truncava
  `fallback_reason`); dividido em chamadas separadas, com o
  teste HTTP cobrindo os campos novos.

## Testes (VM)

- `tests/test_v47.c`: **153 checks PASS** (buckets e regra dos
  80%, gap suspeito <100 µs, idle/sem evidência não classifica,
  classes 125–8k com evidência, gap resgata janela diluída,
  pico × expiração de 10 s, vereditos device/ok/drain/batch/
  below com fronteiras, HS provado, drain 2 ms genérico/idle/
  sleep-mode, 1 ms alto+ativo, 0 ms só backlog e fim no service
  vazio, snapshot diag) + ASan/UBSan PASS
  (`logs/test-v47-asan.log`).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v46 e HTTP com
  asserts novos de `hid.v47_*`, `gap_us_p99` e `v35.v47`. Log em
  `logs/build-v47.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`.
- ELF bridge e diag compilados; imports UND idênticos aos da v46
  (bridge 99 símbolos, diag 101, sem `calloc`/`qsort` novos —
  regressão LUNA-E04 da v25 não repetida).
- Launcher: mesmo passo da v46 (o `build_wsl.sh` reusa
  `launcher/luna-kbm.payload` antigo); corrigido copiando o ELF
  v47 novo e rebuildando o launcher
  (`logs/build-launcher-v47.log`). Staging validado com payload
  byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady
  (source e package) e roundtrip/extract com payload idêntico
  ao ELF e `param.json` 01.047.000 categoria Jogos (0).

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `ff07c975e7ef502b1064dec6b610bbd85c75f083f7b6261abc8ba4f53723aa52`.
- ELF: `luna-kbm-vi-v47.elf`, 2.871.856 bytes, SHA-256
  `8cffd1f9143b118e0a2a268980fdac3ca03f02d3705b66fa10f9fca21b15a491`.
- ZIP: `luna-kbm-vi-v47.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- **Suporte a 2k/4k/8k NÃO está declarado.** A v47 mede e reduz
  o timeout; só um mouse HS real no console do Miguel, com a
  linha v47 mostrando classe/veredito, prova a taxa alcançada.
  `max_frames=1` por endpoint continua (múltiplos frames/frames
  por endpoint não foram tentados: risco sem medição prévia).
- Gap é carimbo de drenagem (reap), não do fio: batching
  comprime gaps — tratado como evidência de batch, mas a taxa
  de gap de um mouse rápido drenado em batch pode subestimar/
  distorcer; a taxa de janela é o limite inferior honesto.
- Nominal só existe com HS inferido (max_packet > 64): mouse FS
  1k e a maioria dos genéricos seguem com nominal desconhecido
  e veredito baseado só no medido. Velocidade negociada real
  (`USB_GET_DEVICEINFO`) continua não lida.
- 1 ms ainda capa drains em ~1000/s se o `poll()` não acordar;
  0 ms só drena backlog já presente. Se o veredito no console
  for `drain_poll_timeout`/`batch_coalescing` persistente em
  mouse alto, o próximo passo é thread dedicada/COMPLETE
  bloqueante ou max_frames>1 — decisão com a medição na mão.
- Sleep-mode (wakeups espúrios → sleep 1 ms) não foi adaptado:
  nele o timeout adaptativo não se aplica (exposto em
  `v47_sleep_mode`).
- `polling_hz`/`max_batch` do hid agora são da sub-janela de
  250 ms (mais frescos; valores oscilam mais que na janela de
  5 s/60 s).
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e polling real
  do mouse dele: só o console prova. Nada aqui foi provado no
  console.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v47 (01.047.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R iguais à v46. F10/F11 mouse parado:
   foto da linha v47 (idle, timeout 2 ms).
3. Círculos rápidos com o mouse por ~5 s: foto da linha v47
   (medido/classe/pico/gargalo; timeout 1 ms enquanto mexe se
   for 1k+, voltando a 2 ms parado).
4. Se tiver mouse 2k/4k/8k, repetir nessa taxa — é a medição
   que decide o próximo passo do drain.
5. Foto/vídeo do que não responder; rollback é o PKG v46.
