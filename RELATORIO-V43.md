# LUNA KBM VI v43 — LEDs Caps/Num/Scroll sincronizados (HID amplo)

KBM 0.61.0 · PKG Jogos 01.043.000 · Title PPSA51258.
Base v42 intacta (PKG v42 conferido antes/depois:
`94f4f4acc46f7dbdc4e6022bf983833a6aa19b0362acfb91814b9aeafd23bc6c`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v43 fecha o item LEDs da pesquisa HID
(`PESQUISA-HID-GENERICO-PS5-LUNA.md`, P1 item 8).

## Gap real que a v43 fecha

A LUNA nunca mandava report de saída LED: os LEDs físicos de
Caps/Num/Scroll ficavam no estado herdado do driver do PS5 e
mentiam sobre o lock real — em teclado ABNT2/60% o usuário não
tinha como saber o estado. O parser de descriptor ainda ignorava
itens Output por completo, então nem os campos LED eram conhecidos.

## Melhoria real

- **Parser captura LED de saída** (`kbm_hidcompat.*`): campos da
  página 0x08 (usages 1–5) do primeiro report de saída LED, com
  report ID, offsets e tamanho provados pelo descriptor. Output
  malformado (size/count zero) não derruba mais o mapa do teclado.
- **Estado de lock dono do bridge** (`kbm_v43.*`): padrão PC
  (Num ligado, Caps/Scroll desligados), toggle só na borda de
  subida — segurar ou report repetido não re-alterna. Report LED
  montado dos campos do descriptor (ordem de usages respeitada,
  Compose/Kana nunca acesos) ou do byte boot padrão
  (Num=bit0, Caps=bit1, Scroll=bit2) em teclado boot sem campos
  provados. Sem prova, nenhum report é inventado.
- **SET_REPORT(Output)** na captura (LED sai do estado herdado) e
  a cada toggle de Caps/Num/Scroll, na thread dona do fd e fora
  do `g_lock`. Recusa do receiver é não-fatal, logada e contada.
- **Diagnóstico**: API `/api/test_state` expõe
  `led_present/led_iface/led_caps/led_num/led_scroll/
  led_reports_ok/led_reports_fail`; UI `/test` mostra a linha
  `LEDs Caps/Num/Scroll (v43)`.

## Testes (VM)

- `tests/test_v43.c`: **53 checks PASS** (máquina de lock
  borda/segurar/junk, down-mask, byte boot, parâmetros
  SET_REPORT, captura LED boot e report-ID com usages fora de
  ordem, report montado, recusa sem LED) + ASan/UBSan PASS.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v26–v42 e HTTP com
  asserts novos dos campos LED. Log em `logs/build-v43.log`.
- ELF bridge e diag compilados; imports UND idênticos aos da v42
  (99 símbolos, sem `calloc`/`qsort` novos — regressão LUNA-E04
  da v25 não repetida).
- Staging PKG validado com payload byte a byte igual ao ELF novo,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  LaunchReady (source e package) e roundtrip/extract com payload
  idêntico ao ELF e `param.json` 01.043.000.

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `3539d4deff25e0829ff508d20fa401ac534da8ac64801ec880877e7d6bd4314f`.
- ELF: `luna-kbm-vi-v43.elf`, 2.834.800 bytes, SHA-256
  `8f4ba517d3a137e42d2112058942bfb1374c39321300e31142b6dd4fe54ec4a8`.
- ZIP: `luna-kbm-vi-v43.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- LED só é sincronizado no teclado capturado (interface de
  teclado do device tomado). Teclado só-LED/headset não é tomado.
- Receiver que stall-a SET_REPORT: falha contada na UI, teclado
  segue normal, LED físico pode continuar mentindo nesse device.
- O estado inicial é o padrão PC imposto na captura; se o Miguel
  tinha Caps ligado antes de abrir a LUNA, o LED apaga e o lock
  da bridge manda a partir daí (consistente, mas é uma troca).
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e LED respondendo
  no teclado dele: só o console prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v43 (01.043.000) por cima; abrir a LUNA.
2. LED do Num deve acender na captura. Apertar Caps Lock: LED
   acende; de novo: apaga.
3. F10/F11: linha `LEDs Caps/Num/Scroll (v43)` — foto dela.
4. Foto/vídeo do que não responder; rollback é o PKG v42.
