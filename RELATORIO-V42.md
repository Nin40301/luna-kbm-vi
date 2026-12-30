# LUNA KBM VI v42 — teclas de mídia/consumer + SET_IDLE (HID amplo)

KBM 0.60.0 · PKG Jogos 01.042.000 · Title PPSA51258.
Base v41 intacta (PKG v41 conferido antes/depois:
`bc30542e6d00a3300ddaa46ad93b2474012b3bd87332867559481a2756741a7d`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v42 fecha o item interfaces extras
consumer/macro da pesquisa HID (`PESQUISA-HID-GENERICO-PS5-LUNA.md`,
P1 item 6, parte consumer) e o SET_IDLE (P0 item 2).

## Gap real que a v42 fecha

Teclado gamer/composite põe volume/play/próxima numa interface
HID extra Consumer (página 0x0C). A LUNA só capturava a interface
de teclado e a de mouse: a de mídia ficava com o driver do PS5 e
as teclas nunca chegavam ao engine — não eram bindáveis nem
capturáveis. Separado: sem SET_IDLE, o idle rate herdado do
driver do PS5 fazia o teclado repetir o mesmo report parado,
inflando polling stats e confundindo o anti-stuck. E os campos
NKRO da v41 não saíam na API `/api/test_state` (faltava
placeholder no JSON; os valores eram passados e descartados).

## Melhoria real

- **Interface consumer extra capturada** (`kbm_v42.*` + bridge):
  candidata HID extra (nunca vendor/other, nunca alt-setting do
  kb/mouse) só é tomada se o descriptor provar consumer-only
  (campos 0x0C mapeáveis, sem função teclado/mouse). Detach,
  protocolo report, endpoint aberto como `KBM_KIND_CONSUMER`,
  reclaim se o PS5 re-anexar o driver. Falha em qualquer passo é
  não-fatal: kb/mouse continuam sendo o produto.
- **Decode consumer completo**: campos variáveis 1-bit e arrays
  de usages, report ID honrado (report de mídia pode vir na
  interface extra ou como report ID na interface kb/mouse em
  protocolo report). AC Pan continua sendo hwheel do mouse,
  nunca mídia. Usage sem código virtual (ex.: calculadora) é
  contado como `consumer_unknown`, não inventado.
- **8 códigos virtuais bindáveis** `MEDIA_MUTE`, `MEDIA_VOL_UP`,
  `MEDIA_VOL_DOWN`, `MEDIA_PLAY_PAUSE`, `MEDIA_NEXT`,
  `MEDIA_PREV`, `MEDIA_STOP`, `MEDIA_HOME` (0xE8–0xEF, fora do
  range que um report de teclado reescreve): nome, captura no
  editor de bindings, keycap humano (v36) e arbitragem de dono
  próprios no engine (`kbm_consumer_keys`). Segurar WASD + mídia
  não apaga nenhum dos dois lados; outro device só assume o
  consumer quando nenhuma mídia está segurada; disconnect solta.
- **SET_IDLE(0)** em toda interface capturada (kb, mouse,
  consumer): report só quando muda. Recusa do receiver é
  não-fatal, logada e contada no diagnóstico.
- **Diagnóstico**: API expõe `consumer_present/iface/reports/
  last_count/unknown` e `set_idle_ok/fail`, além dos campos NKRO
  da v41 corrigidos; UI `/test` mostra a linha
  `Consumer/media (v42)`.

## Testes (VM)

- `tests/test_v42.c`: **74 checks PASS** (tabela usage→código,
  decode variável/array/report-ID, AC Pan não é mídia, merge
  WASD×mídia nos dois sentidos, arbitragem, disconnect, captura,
  elegibilidade de candidata, parâmetros SET_IDLE) +
  ASan/UBSan PASS.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v26–v41, HTTP com
  asserts novos dos campos consumer/NKRO e simulação GTA VI.
  Log em `logs/build-v42.log`. (Primeira rodada reprovou no
  test_v36: rótulos `Play/Pause`/`Home mídia` largos demais pro
  keycap legível; encurtados para `Play/Pau.`/`Home`.)
- ELF bridge e diag compilados; imports UND idênticos aos da v41
  (99 símbolos, sem `calloc`/`qsort` novos — regressão LUNA-E04
  da v25 não repetida).
- Staging PKG validado com payload byte a byte igual ao ELF novo,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  LaunchReady (source e package) e roundtrip/extract com payload
  idêntico ao ELF e `param.json` 01.042.000.

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `94f4f4acc46f7dbdc4e6022bf983833a6aa19b0362acfb91814b9aeafd23bc6c`.
- ELF: `luna-kbm-vi-v42.elf`, 2.828.440 bytes, SHA-256
  `bcd65cdd26934434e1b43782fe7efe2bf6869cbad1fcfd06f5f9d66dca22d43e`.
- ZIP: `luna-kbm-vi-v42.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- Consumer só é capturado como interface **extra de um device já
  capturado** por teclado/mouse. Device só-mídia (headset com
  volume, controle remoto) não é tomado — de propósito, para não
  roubar volume do PS5. Macro/vendor e NKRO secundário continuam
  fora (próximos itens do marco HID).
- Só 8 usages de mídia têm código virtual; o resto aparece como
  `consumer_unknown` no F10/F11 para decidir o próximo lote com
  evidência, não chute.
- SET_IDLE recusado por receiver não derruba nada, mas o efeito
  real (reports parados sumindo) só o log do console prova.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e tecla de mídia
  respondendo no jogo: só o console prova. Se o teclado dele não
  tiver interface consumer, a linha mostra `não detectada` e a
  v42 se comporta como a v41 + SET_IDLE.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v42 (01.042.000) por cima; abrir a LUNA.
2. F10/F11: linha `Consumer/media (v42)` — foto dela. Apertar
   volume/play do teclado e ver `reports` subir, se houver mídia.
3. Editor de bindings: capturar uma tecla de mídia numa ação;
   no jogo, usar segurando WASD junto.
4. Foto/vídeo do que não responder; rollback é o PKG v41.
