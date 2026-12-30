# LUNA KBM VI v44 — resync de receiver que dorme via GET_REPORT (HID amplo)

KBM 0.62.0 · PKG Jogos 01.044.000 · Title PPSA51258.
Base v43 intacta (PKG v43 conferido antes/depois:
`3539d4deff25e0829ff508d20fa401ac534da8ac64801ec880877e7d6bd4314f`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v44 fecha o item receiver que dorme da
pesquisa HID (`PESQUISA-HID-GENERICO-PS5-LUNA.md`, P1 item 9).

## Gap real que a v44 fecha

O comentário do watchdog anti-stuck em `kbm_bridge.c` prometia
"resync via GET_REPORT instead" para tecla/botão segurado em
stream capturado, mas o código só avisava após 10 s e nunca
emitia o GET_REPORT. Receiver sem fio que dormiu ou perdeu o
report de soltar = personagem andando sozinho, ou input morto,
sem reconciliação de estado.

## Melhoria real

- **Módulo puro `kbm_v44.*`**: decisão de resync (segurado +
  silêncio >2 s + stream saudável/capturado ⇒ GET_REPORT;
  mínimo 1 s entre tentativas por stream; teto de 5 tentativas
  consecutivas sem resposta antes de escalar para aviso e parar;
  reset quando report real chega), parâmetros GET_REPORT
  (bRequest 0x01, wValue tipo Input<<8 | report_id),
  classificação da resposta (vazia/zerada = soltou tudo; com
  teclas/botões = estado real; stall/erro = não-fatal contado),
  lookup de report ID no descriptor e zerar X/Y/wheel do mouse
  antes de aplicar (a resposta é estado de botão, não delta
  novo — replay duplicaria movimento de câmera).
- **Bridge**: a thread dona do fd decide a cada 250 ms no loop
  do worker e emite GET_REPORT(Input) na interface de teclado
  e/ou mouse fora do `g_lock` (mesmo padrão LED v43). Segurado
  é lido do engine (dono do stream), não do estado guiado —
  funciona com a página /test fechada. A resposta é decodificada
  pelo mesmo caminho de decode (`on_report`) e aplicada ao
  engine/test state: se soltou, libera; se mantém, atualiza o
  último report. Nunca inventa estado sem resposta; falha é
  contada e não derruba a captura. O watchdog anti-stuck segue
  como backstop (release em stream não-saudável, aviso aos 10 s).
- **Diagnóstico**: API `/api/test_state` expõe
  `resync_attempts/resync_ok/resync_fail/resync_last_reason/
  resync_kb_age_ms/resync_mouse_age_ms` (idades calculadas no
  snapshot, -1 = nenhum report ainda); UI `/test` mostra a
  linha `Resync receiver (v44)` com placeholder até a API
  responder, e os campos JSON são emitidos sempre (o bug de
  placeholder da v42 não se repete; `test_http.py` confere
  presença e valores).

## Testes (VM)

- `tests/test_v44.c`: **65 checks PASS** (decisão nas bordas —
  silêncio de exatamente 2 s não dispara, 2 s+1 ns dispara;
  stream não-saudável/sem report/relógio para trás nunca
  disparam; rate-limit de 1 s exato; teto de 5 falhas escala
  uma vez e para; report real e soltar resetam streak/latch
  preservando contadores; wValue/bRequest; classificação
  erro/vazio/ID+zero/só-ID/estado; report ID de teclado e
  mouse por descriptor; zerar movimento descriptor e boot)
  + ASan/UBSan PASS (`logs/test-v44-asan.log`).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v43 e HTTP com
  asserts novos dos campos de resync. Log em
  `logs/build-v44.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`
  (`/opt/ps5-payload-sdk` não está acessível nesta VM).
- ELF bridge e diag compilados; imports UND idênticos aos da
  v43 (99 símbolos, sem `calloc`/`qsort` novos — regressão
  LUNA-E04 da v25 não repetida).
- Launcher: o passo de ícone do `build_wsl.sh` reusou o
  `launcher/luna-kbm.payload` antigo (ELF v43); corrigido
  copiando o ELF v44 novo e rebuildando o launcher
  (`logs/build-launcher-v44.log`). Staging validado com
  payload byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady
  (source e package) e roundtrip/extract com payload idêntico
  ao ELF e `param.json` 01.044.000.

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.457.717
  bytes, SHA-256
  `306cf5c8ad304a990bbd237d19738b7324596ed1a02b1c0fb1dcd69c0591fb3a`.
- ELF: `luna-kbm-vi-v44.elf`, 2.801.648 bytes, SHA-256
  `c70e2653b8a7a260c79afe154783c3f53877f4de1867b38c65279330d9832729`.
- ZIP: `luna-kbm-vi-v44.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- GET_REPORT em receiver que dorme pode stall-ar, responder
  zerado mesmo com a tecla ainda segurada (aí a LUNA solta e o
  jogador precisa reapertar — troca consciente contra andar
  sozinho para sempre) ou responder o estado em cache. Só o
  device do Miguel prova qual comportamento o receiver dele tem.
- Segurar tecla por muito tempo (W dirigindo) gera um
  GET_REPORT de confirmação a cada ~2 s de silêncio; se o
  device responder certo, nada muda no jogo.
- `ucr_actlen` segue a convenção já usada no fetch de
  descriptor (actlen quando o driver preenche, senão o tamanho
  pedido sobre buffer pré-zerado): receiver silencioso lê como
  report zerado = soltou.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e o resync
  respondendo no receiver dele: só o console prova. Nada aqui
  foi provado no console.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v44 (01.044.000) por cima; abrir a LUNA.
2. Segurar W andando ~10 s: não pode soltar sozinho. F10/F11:
   linha `Resync receiver (v44)` com tentativas subindo e
   último `kb_held` — foto dela.
3. Com receiver sem fio: segurar W e desligar/afastar o
   teclado sem soltar — o personagem deve parar em poucos
   segundos (`kb_released` ou aviso), não andar para sempre.
4. Foto/vídeo do que não responder; rollback é o PKG v43.
