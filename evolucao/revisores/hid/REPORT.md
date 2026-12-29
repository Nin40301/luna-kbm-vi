# Revisão independente HID/USB — LUNA KBM VI

Data: 2026-12-28. Revisor isolado: não escreveu no PS5, não baixou nem
executou binários de terceiros, não alterou a fonte principal nem v1–v3.
Tudo foi feito sobre cópias em `snapshot/` (hashes em
`snapshot/SHA256SUMS.txt`, capturadas 2026-12-28T18:31:56Z; a fonte
principal estava evoluindo em paralelo durante a revisão, por isso o
snapshot é a referência reproduzível). Firmware 14.23 segue **não testado**
por esta revisão: nenhum achado aqui substitui teste em console real.

## Resumo executivo

O parser `kbm_hidcompat` é bem defendido contra overflow de memória:
1,5 milhão de iterações de fuzz (mutacional + estruturado + aleatório)
com ASan/UBSan sem nenhuma falha, e a suíte existente passa (128 checks).
Os bugs reais são de **semântica/compatibilidade**, não de segurança de
memória: report combinado teclado+mouse perde o mouse, mouse dividido em
report IDs perde clique/wheel, report curto sem wheel é rejeitado inteiro,
NKRO de 256 bits e campos vendor derrubam o mapa inteiro, a seleção de
interfaces ignora NKRO e pode escolher consumer como mouse, o `req_len`
segue o MPS e não o tamanho do report (trunca NKRO), e o watchdog
anti-stuck novo solta tecla legitimamente segurada por 15 s.

25 comportamentos desejados falham no snapshot (`test_regressions.c`,
H1–H25). Os patches propostos em `patches/` corrigem 17 deles em cópia
isolada validada; os restantes precisam de mudança no bridge (descrita
abaixo) ou de decisão de produto.

## Como reproduzir

```sh
cd evolucao/revisores/hid
./run.sh            # suíte existente + regressões + fuzz 200k + -fanalyzer
FUZZ_ITERS=1000000 ./run.sh
```

Resultados obtidos nesta revisão (`results/`):

- Suíte existente sobre o snapshot: `OK: 128 checks, 0 failures`.
- Regressões independentes: 31 checks, **25 falhas de comportamento
  desejado** (bugs reproduzidos, um por linha `BUG H*`).
- Fuzz: 200k (seed padrão) + 1.000.000 (seed 0xDEADBEEF) + 300k
  (seed 12345) iterações, ASan/UBSan, zero falhas de invariante/memória.
  LibFuzzer não rodou: runtime do clang ausente na VM (link falhou);
  o harness expõe `LLVMFuzzerTestOneInput` para quando houver runtime.
- `gcc -fanalyzer` e `clang --analyze` limpos em hidcompat/usbfs.
- Patch 01 aplicado em cópia: 127/128 da suíte existente (a falha é o
  teste antigo que assertava o macro-ignore do H14) + APIs novas OK
  (`test_patched_api.c`: decode_both, AC Pan, carry 300=127+127+46).
- Patch 02 aplicado em cópia (dry-run OK nos 5 arquivos); com ele,
  H23 e H25 viram OK nas regressões.

## Achados reproduzidos (H1–H25)

Severidade: **A** = perde input/stuck em hardware plausível;
**B** = compatibilidade/latência degradada; **C** = borda/diagnóstico.

### Decode / report protocol

- **H1 (A) Report combinado kb+mouse no mesmo report ID perde o mouse.**
  `kbm_hid_decode_keyboard` retorna 1 se houver qualquer campo de teclado
  no report (mesmo zerado) e o bridge, em endpoint `KBM_KIND_BOTH`, tenta
  teclado primeiro e nunca decodifica o mouse daquele report. Receptor
  único ou mouse gamer com array de teclado no mesmo report = mouse morto
  ou teclado morto, conforme a ordem. Correção: decodificar as duas
  metades e aplicar as duas (`kbm_hid_decode_both` no patch 01; o bridge
  precisa aplicar kb **e** mouse, não escolher um).
- **H2 (A) Mouse dividido em report IDs perde clique e wheel.**
  ID1=botões+wheel, ID2=X/Y: `decode_mouse` retorna 0 sem X/Y, o bridge
  rejeita o report em protocolo report. Clique/wheel somem; se o release
  vier nesse ID, botão fica preso. Correção no patch 01 (retorna 1;
  caller mescla estado entre IDs — atenção: report XY-only não pode
  zerar botões no engine, ver "Bridge" abaixo).
- **H3 (A) Report curto sem o byte de wheel é rejeitado inteiro.**
  Descriptor declara wheel, device manda 3 bytes: `extract_bits` falha no
  wheel e o report todo (botões+X/Y válidos) é descartado. Variantes
  reais mandam o byte de wheel só quando há scroll. Patch 01 tolera
  wheel/hwheel ausente no fim; os demais campos continuam exigidos.
- **H4 (B) AC Pan (Consumer 0x0C/0x0238) é descartado em silêncio.**
  Tilt wheel / scroll horizontal não tem canal na API de 4 bytes.
  Patch 01 adiciona `kbm_hid_decode_mouse_ex` com `hwheel`; falta mapear
  no engine/perfil (ex.: wheel horizontal → D-pad ou L1/R1 configurável).
- **H5 (B) Clamp de eixo 12/16-bit joga fora o resto.**
  Flick de +300 counts num report vira 127 e perde 173; a 125 Hz com
  mouse de DPI alto isso é rotina, e o caminho decodificado não tem o
  carry que `kbm_hidfix` já tem para o caminho boot. Patch 01: carry
  por eixo em `KbmHidMouseState` (300 drena 127+127+46).
- **H6 (B) Eixo absoluto unsigned é tratado como delta relativo.**
  X absoluto 10 vira dx=+10 todo report (câmera girando sozinha).
  Patch 01 ignora X/Y absoluto não-assinado; suporte de verdade a
  digitizer exige estado (posição anterior) no caller.
- **H13 (A) Slot 0x02/0x03 no array envenena o report.**
  O decode passa POSTFail/Undefined como tecla e o engine rejeita o
  report inteiro: A não entra e o W anterior fica preso. Patch 01/02:
  decode e engine ignoram 0x02/0x03; só 0x01 (ErrorRollOver) mantém o
  estado anterior.
- **Sign-extend está correto** nos casos testados: 12-bit −2048/+2047,
  16-bit, logical min/max com largura do item. Ressalvas: (i) eixo
  `relative` com logical 0..255 é sign-extended pelo flag — quase sempre
  o desejado, mas é heurística, não spec; (ii) logical max codificado
  `0xFF` em 1 byte vira −1 (descriptor quebrado comum; o Linux tem
  fixups desse tipo) — hoje só afeta o flag SIGNED, não quebra o decode;
  (iii) Resolution Multiplier (feature 0x01/0x48) é ignorado: wheel
  hi-res pode vir multiplicado sem o host saber (ver fontes).

### Parser de report descriptor

- **H7 (A) NKRO 256-bit + modificadores não parseia.**
  8+256 campos > `KBM_HID_MAX_FIELDS` 256 → mapa inteiro rejeitado,
  teclado report-only fica sem decode. Patch 01: 384 campos (custo:
  mapa maior por endpoint; alternativa é compactar bitmap NKRO num
  campo só).
- **H8 (A) Campo vendor de 64 bits derruba o mapa.**
  `report_size > 32` em campo não-constante rejeita o descriptor todo,
  mesmo com mouse perfeito depois. Patch 01: pula o campo, mantém offset.
- **H9 (A) Report vendor oversized derruba os outros report IDs.**
  ID vendor de 65 bytes → `ERR_OVERFLOW` global; o ID do mouse, válido,
  morre junto. Patch 01: pula os campos daquele report, segue parseando.
- **H10 (B) Mais de 32 usages locais explícitos rejeita o mapa.**
  NKRO/macro com usages listados um a um (sem range) estoura
  `MAX_LOCAL_USAGES`. Patch 01: 128.
- **H11 (B) Range de botões com count maior que o range inventa botão.**
  Botões 1..3 com count 8 (padding não-constante, descriptor relaxado
  comum): bits de padding viram Button 3 fantasma. Patch 01: elemento
  além do usage_max não gera campo.
- **H12 (C) Usage min > max é aceito e inventa usages.**
  Todos os campos viram usage_max. Patch 01 rejeita o descriptor.
- Limites que continuam duros após o patch (decisão consciente):
  descriptor > 4096 bytes, Push/Pop > 4, coleções > 16 de profundidade,
  report ID 0 explícito, mistura ID/sem-ID. Todos rejeitam o mapa
  inteiro; para device real quebrado, o ideal é degradar (boot protocol
  se houver) e logar o motivo — hoje o log só diz "map unavailable".

### Inventário de configuração / seleção de interface

- **H14 (A) Interface NKRO report-only é marcada macro e ignorada**
  quando já há boot kb+mouse. É exatamente o layout de teclado gamer
  (boot + NKRO + consumer): perde-se NKRO e teclas extras. Patch 01 só
  marca suspect; o bridge ainda precisa **abrir e classificar** as
  interfaces extras (ver abaixo) para o NKRO ser usado.
- **H15 (A) Interface desconhecida é escolhida sem ler o report
  descriptor.** Consumer (MPS 64, intervalo 1) pontua 75 contra 73 do
  mouse report-only real e vira `best_keyboard` **e** `best_mouse`.
  Score por endpoint não distingue função. Correção: no probe, buscar o
  report descriptor dos candidatos unknown (control transfer read-only)
  e classificar por coleção (Keyboard/Mouse/Consumer) antes de pontuar
  — é o equivalente ao `HID_QUIRK_MULTI_INPUT`/input-per-application do
  Linux. Sem isso, qualquer heurística de score continua chutando.
- **H16 (B) Alt settings da mesma interface são selecionadas juntas**
  (alt0=teclado, alt1=mouse): só uma alt pode estar ativa; o bridge faz
  SET_ALT duas vezes e abre endpoints da alt inativa. Patch 01 descarta
  o papel de menor score no conflito.
- **H17 (B) Mais de 16 candidatos rejeita a configuração inteira**,
  mesmo com o teclado boot sendo o 18º. Patch 01: 32 candidatos e
  excedente é pulado, não fatal.
- **H18 (B) HID descriptor com Physical antes de Report** perde o
  `report_desc_len` (só o primeiro subordinado era olhado) e a interface
  report-only fica sem mapa. Patch 01 varre os subordinados.
- **H19 (B) Só os 4 primeiros endpoints interrupt-IN são mantidos**;
  o melhor (MPS/intervalo) pode ser o 5º. Patch 01 mantém os 4 melhores.
- **H20 (C) `total_endpoint_count` uint8 dá wrap** (260 → 4). Patch 01
  usa uint16.
- **bInterval é pontuado como milissegundos sempre.** Em high-speed,
  bInterval é expoente (2^(n−1) microframes de 125 µs): intervalo 4 =
  1 ms, 7 = 8 ms. O score atual prefere HS intervalo 7 a FS 10 ms pela
  razão errada e pode escolher endpoint pior. Corrigir exige saber a
  velocidade do device no inventário (probe tem o device descriptor;
  `bcdUSB`/speed não é passado ao parser).
- **Só best_kb/best_mouse são abertos.** Interfaces extras (consumer,
  vendor que copia eventos, segunda interface de mouse/teclado) nunca
  são drenadas. O Linux tem quirks `ALWAYS_POLL` exatamente porque
  alguns receivers seguram o report do mouse até a interface vendor ser
  lida (ASUS ProArt, 2026-12-21) ou reenumeram se ninguém polla
  (AULA Mini dongle). O contraponto também existe: pollar interface sem
  input reports pode derrubar teclas da interface irmã (ASUS ROG N-Key).
  Regra proposta: abrir candidatos extras até o orçamento de 8 endpoints
  **somente se** o report descriptor deles tiver input reports, em modo
  drain/classify, sem deixar report de macro roubar owner.

### Owner / watchdog / stuck

- **H22 (A) Watchdog anti-stuck solta hold legítimo.**
  `kbm_luna_stuck_decision`: segurado ≥15 s + silêncio ≥3 s = RELEASE.
  Mas HID change-only **não manda report enquanto a tecla está segurada**
  (sem SET_IDLE periódico, que o bridge não faz): andar reto com W por
  15 s, ou mirar com RMB parado, é silêncio normal. O watchdog solta
  tudo, e como o device não remanda o estado, a tecla só volta ao
  soltar e reapertar. É o bug mais provável de aparecer em jogo.
  Correção (patch 02): silêncio sozinho nunca solta; RELEASE só com
  stream não-saudável (worker morto, erros de start/complete, endpoint
  stall repetido). A cura de verdade para release perdido é resync:
  `GET_REPORT` periódico ou após reclaim, ou `SET_IDLE` com duração
  (ex.: 125×4 ms = 500 ms) para o device repetir o estado — nenhum dos
  dois existe hoje no bridge (grep: zero SET_IDLE/GET_REPORT).
- **H21 (A) Owner silencioso nunca cede.** No engine, outro device só
  assume se o atual estiver idle; se o owner some com W segurado (sem
  disconnect), o outro teclado é rejeitado para sempre. Idem endpoint
  owner no bridge: `mouse_owner_buttons` trava o outro endpoint de mouse
  sem expiração. Correção: expiração por tempo **combinada** com resync
  (não confundir com H22: expirar owner para outro device assumir é
  diferente de soltar a tecla no jogo).
- **H23 (B) `kbm_release_all` não limpa owners** (engine nem estado de
  endpoint do bridge: `mouse_owner_buttons`, `f*_was`). Patch 02 limpa
  owners do engine; o bridge precisa limpar o estado do sink junto.
- **Wheel-only do endpoint não-owner é tratado como idle** e descartado
  (`report_active` ignora `buf[3]`): scroll do segundo mouse/endpoint
  some e o owner não troca. Patch 02 inclui wheel no active.
- **Reclaim sem resync:** se o driver do PS5 reassume a interface por
  até 5 s (intervalo do reclaim) e consome o release, o estado fica
  preso até o próximo report — sem GET_REPORT não há como saber.
- **Take sem estado inicial:** tecla/botão já segurado durante take/
  retake não registra até mudar. GET_REPORT após take resolve.

### USB_FS / polling / latência

- **H24 (A) `req_len` = MPS trunca report maior que o pacote.**
  NKRO de 16 bytes em endpoint MPS 8: pede 8, decodifica truncado
  (rejeitado) e o resto chega como lixo no próximo transfer. O pedido
  certo é **exatamente um report** (`map.max_input_bytes`), não um
  pacote: report 16/MPS 8 coleta 2 pacotes e completa cheio; report
  5 com buffer 9 completa no short packet. O medo original de "colar
  reports" só existe se req > tamanho do report e o report for múltiplo
  do MPS. Patch 02 ajusta `req_len` no bridge a partir do mapa; falta o
  mesmo para o caminho boot (8/4 fixos) e para IDs de tamanhos distintos
  no mesmo endpoint (usar o maior, aceitar short).
- **H25 (B) Rearm só depois de drenar tudo.** Ordem medida no fake
  kernel: `H0 H1 S0 S1` — o endpoint 0 espera o handler do 1 para ser
  rearmado; nesse intervalo o device NAKa/coalesce (delta de mouse pode
  ser capped/perdido, transição de botão pode sumir). Patch 02 rearma
  por completion: `H0 S0 H1 S1`.
- **Poll de 2 ms** (`KBM_POLL_MS`) + injector a 250 Hz: se o `poll()`
  não acordar com a completion (comportamento no PS5 não verificado),
  são até 2 ms extras por report; o fallback sleep é 1 ms. Timestamp do
  report é o do service, não o da completion: batch inteiro com o mesmo
  `t_ns` distorce a velocidade no ring do engine. Medir no console com
  os contadores `poll[ready/idle/late]` já existentes antes de mexer.
- **START error fatal por contagem, sem backoff:** 50 erros seguidos
  matam o worker; a ~500 tentativas/s são ~100 ms de erro transitório.
  Trocar por janela de tempo (ex.: erro contínuo por 2 s) com backoff.
- **Stall rearma imediatamente** com CLEAR_STALL no mesmo service;
  device em stall-loop vira busy-loop limitado só pelo poll.
- **`fetch_report_map` usa buffer `static` compartilhado** entre workers:
  dois devices buscando descriptor ao mesmo tempo podem trocar mapas.
  Patch 02 usa `__thread` (verificar suporte no toolchain do PS5;
  alternativa: buffer por worker ou mutex).
- **`ensure_hid_protocol` aceita GET_PROTOCOL falhando** como sucesso:
  device pode ficar em report protocol sendo lido como boot. O
  `want_decode` por forma do mapa (patch 02) mitiga, mas o correto é
  registrar o protocolo **real** e decodificar por ele.
- **Decode só por comprimento:** mouse 16-bit de 6 bytes em boot
  protocol não decodificava (len ≤ 8) e caía na heurística do hidfix;
  teclado report de 8 bytes idem. Patch 02 decodifica quando a forma do
  mapa difere do boot. Cuidado com o inverso: NKRO truncado para 8
  bytes em boot protocol deve continuar caindo no caminho boot.
- Teardown: STOP só em `in_flight`, service de drenagem pode não ver a
  completion de cancelamento antes do CLOSE/UNINIT. Sem evidência de
  dano; registrar como risco a verificar no console.

## Bridge: mudanças que o patch 01 exige

1. Endpoint BOTH: aplicar as duas metades de `decode_both` (kb e mouse),
   com owner/wheel/active calculados por metade.
2. Mouse split-ID: mesclar estado — report XY-only não zera botões,
   report botão/wheel-only não zera movimento; guardar último estado de
   botões por endpoint.
3. `KbmHidMouseState` por endpoint (carry + hwheel), zerado em
   disconnect/retake; hwheel mapeado no perfil.
4. Classificar candidatos unknown pelo report descriptor no probe e
   abrir extras com input reports em modo drain (orçamento de 8 EPs:
   hoje kb 4 + mouse 4 pode consumir tudo; priorizar best de cada papel,
   depois extras).
5. Resync de estado: GET_REPORT após take/reclaim e, se o device
   aceitar, SET_IDLE periódico no teclado; watchdog só com stream
   não-saudável (patch 02 já muda a decisão; falta alimentar
   `stream_healthy` com erros reais de start/complete/stall, não só
   `g_rt.receiver`).
6. Limpar estado do sink (`kb_ep_owner`, `mouse_ep_owner`,
   `mouse_owner_buttons`, `f*_was`) junto com `kbm_release_all`.

## Prioridade sugerida

1. H22 (watchdog solta hold legítimo) — aparece em jogo normal.
2. H1 + H2 + H3 (perda de input em layouts reais de receiver/mouse).
3. H24 (NKRO truncado por MPS) + H7/H8/H9 (mapa derrubado).
4. H15/H14 (classificação por descriptor; NKRO/consumer).
5. H5 carry, H4 hwheel, H25 rearm, H21 expiração de owner.
6. Restante (score HS, limites, diagnósticos).

## Fontes (acessadas em 2026-12-28)

- USB-IF, *Device Class Definition for HID 1.11* (2001-05-27/06-27):
  https://www.usb.org/sites/default/files/hid1_11.pdf
- USB-IF, página HID (Usage Tables 1.7 atual):
  https://www.usb.org/hid
- USB-IF, *HID Usage Tables 1.3* (2022-01-01):
  https://usb.org/sites/default/files/hut1_3_0.pdf
- USB-IF, *HID Parser Error Checking 1.2* (2000-02-23):
  https://www.usb.org/sites/default/files/hidpar.pdf
- Linux kernel, *Introduction to HID report descriptors*:
  https://docs.kernel.org/hid/hidintro.html
- Linux, rework de `HID_QUIRK_MULTI_INPUT` (2016-05-12):
  https://lore.kernel.org/linux-input/1463155787.17131.351.camel@linux.intel.com/T/
- Linux, `ALWAYS_POLL` por interface vendor que segura o report
  (2026-12-21): https://lists.openwall.net/linux-kernel/2026/12/21/1859
- Linux, `ALWAYS_POLL` por dongle que reenumera sem poll (2026-11-18):
  https://lore.kernel.org/stable/20261118150208.160652038@linuxfoundation.org/
- Linux, poll de interface sem input derruba teclas (2026-08-28):
  https://lore.kernel.org/stable/20260828104159.62399-2-yaseen@ghoul.dev/T/
- Linux, AC Pan / Resolution Multiplier / hi-res wheel (2018-12-04):
  https://lkml.indiana.edu/hypermail/linux/kernel/1812.0/03290.html
- FreeBSD, `usb_quirk(4)` (UQ_MS_LEADING_BYTE, UQ_MS_REVZ,
  UQ_SPUR_BUT_UP, UQ_HID_IGNORE…):
  https://man.freebsd.org/cgi/man.cgi?query=usb_quirk&sektion=4&apropos=0&manpath=FreeBSD+10.3-RELEASE
- FreeBSD, refatoração de `usb_generic.c`/USB_FS (2023-04-30):
  https://mail-archive.freebsd.org/cgi/getmsg.cgi?fetch=196867+0+archive/2023/dev-commits-src-all/20230507.dev-commits-src-all
- Microsoft, *HID Usages* (extended usage, usage range):
  https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/hid-usages

## Arquivos desta revisão

- `REPORT.md` — este relatório. `README.md` — índice curto.
- `fixtures.h` — descriptors hand-built dos casos H1–H13.
- `test_regressions.c` — 31 checks; `BUG H*` = bug reproduzido.
- `fuzz_hid.c` — fuzz determinístico + entrada LibFuzzer.
- `test_patched_api.c` — valida as APIs novas do patch 01.
- `patches/01-hidcompat-proposed.patch` — parser/decode/config (aplicável
  ao snapshot, validado em cópia; `patches/work/` é o resultado).
- `patches/02-usbfs-engine-watchdog-proposed.patch` — rearm, owners,
  watchdog health-aware, bridge (dry-run OK; `patches/work2/`).
- `snapshot/` — cópias auditadas + `SHA256SUMS.txt`.
- `results/` — saídas da última execução de `run.sh`.
- `run.sh` — reproduz tudo em host, sem tocar fonte principal/PS5.
