# Relatório v26 — LUNA KBM VI (câmera livre P0)

KBM 0.44.0 · PKG Jogos 01.026.000 · Title PPSA51258.
Base: `app-v25` intacta. Pesquisa: `../PESQUISA-CAMERA-RAW-V26.md` (P0).
**Não é a v100 e não troca ícone dentro do GTA** — gate/coletor/toggle
da v25 seguem como estavam. Esta versão ataca a causa provável nº 1 da
câmera inconsistente: queda raw→analógico + replay do ring + corrida
de dono por report.

## O que foi implementado

### 1. Histerese raw (≤250 ms sem entregar o stick)
Novo módulo puro `src/kbm_v26.{c,h}` (máquina de estados
`fallback|raw|hold`):
- Adquire raw só com hook fresco (idade ≤100 ms — anti-flap na entrada).
- Hook silencioso **≤250 ms: HOLD garantido**, mexendo o mouse ou não.
  O stick não recebe o mouse nessa janela; os counts acumulam.
- Silêncio 250–500 ms com mouse mexendo (último movimento ≤250 ms):
  continua HOLD. Só depois de 500 ms declara menu
  (`hook_silent_menu`); silêncio com mouse parado cai como
  `hook_silent_idle` depois da janela garantida.
- Sinal explícito cai na hora, com motivo nomeado: `overlay`,
  `weapon_wheel` (Tab/slot), `pointer`, `stick_mode` (F7), `paused`,
  `calib`, `mouse_dpad`, `hooks_off`, `not_gta`, `hook_unknown`.
  `menu_mode` saiu dos bloqueadores: ele é inferido do silêncio do
  hook, e quem manda no silêncio agora é a histerese.
- Cave continua habilitada durante o HOLD (`gta6_set_wanted_ex`), sem
  bump de reset: o flush acumulado cai na câmera quando os frames
  voltam. `in_menu`/menu só é declarado após 500 ms de silêncio
  (antes 350 ms) e a telemetria `frame_hits` passou a ser amostrada a
  cada 16 ms (antes a idade do hook era quantizada pelo poll de
  150 ms); veículo/camtime/zoom/scan mantêm a cadência anterior.

### 2. Acumulador atômico dx/dy, um dono
- Reports raw entram num ring timestamped de pares (dx,dy)
  milli-counts int64 (`KbmV26Accum`, 1024 entradas); add/drain/drop
  são atômicos para o par (mutex interno) — diagonal nunca rasga.
- **Um dono por report, sob o mesmo `g_lock`** que o injector usa para
  transicionar: raw/HOLD → só acumulador (motion suprimido no engine
  via `kbm_mouse_i32_ex`, botões/wheel vivos); fallback → só ring
  analógico. Acabou a leitura de `g_raw_active` fora do lock (report
  indo pros dois donos ou pra nenhum).
- **Ring limpo com raw ativo**: limpo ao adquirir, ao cair e a cada
  tick do injector com raw dono (`kbm_clear_mouse_ring`). Sem replay
  de 16–48 ms como stick na queda.
- Flush só com hook fresco (estado RAW), a cada tick do injector:
  pendente **>250 ms é descartado e contado** (`dropped_stale`), o
  resto cai na câmera num par só — sem salto pós-menu/hitch. Queda e
  aquisição descartam o pendente, contado (`dropped_transition`),
  nunca replayado. Overflow do ring descarta o mais velho, contado.
- Produtor barato: report não faz mais `kernel_copyin` por report;
  quem escreve na cave é o flush do injector (≤250 Hz).
- Conservação por eixo: `fed = delivered + dropped_stale +
  dropped_transition + dropped_overflow + pending`
  (`kbm_v26_accum_conserved`).

### 3. Log de entrega (holes/dropped/clip/quedas com motivo)
A cada 5 s, quando houve atividade:
```
CAMERA-RAW 5s state=raw reports_raw=N reports_fallback=N flushes=N
frames=N holes=N delivered_milli=N max_delta_milli=N
dropped_stale_milli=N dropped_transition_milli=N clip127=N
acquires=N holds=N pending_milli=dx,dy gap_us p50=N p95=N
falls=overlay:1,hook_silent_menu:2
```
Holes = lote de frames do jogo com entrega zero entre lotes com
movimento (mouse mexendo). Queda/aquisição também logam na hora
(`CAMERA-RAW fall reason=... hook_age_ms=... dropped_milli=...`).
API/runtime ganham `camera_state` (`raw|hold|fallback`) e
`camera_reason` (último motivo de queda/bloqueio).

## Testado na VM
- `tests/test_v26.c` novo: histerese (fronteiras 100/250/500 ms,
  explícitos, unknown), conservação exata a 125/250/500/1000 Hz com
  diagonal/reversão/flick e dreno a 60 Hz em fase deslocada, stale
  250 entregue × 251 descartado, drop de transição, overflow contado,
  par dx/dy íntegro com 4 produtores + drenos concorrentes, stats/
  holes/log, ring do engine limpo sob raw, simulação de transição
  (hitch 200 ms conservado sem stick; menu >500 cai limpo). PASS,
  inclusive ASan/UBSan.
- Suíte host completa (`make -C tests test`): PASS — inclui
  `test_gta6_sim` (hook/cave/veículo), `test_kbm`, v24/v25, exf,
  hidcompat, usbfs, perfis. `test_http.py` PASS no build.
- Build completo `build_wsl.sh` (SDK `.sdk`): ELF diag+bridge
  0.44.0, launcher PPSA51258 refeito com o payload novo.
  - ELF `4871fb72a9da8102897e0b84f79caaf312108188ca940a169b109370d187c4ff`
  - PKG 5.064.173 bytes
    `99ec358229e5c2514a70b7ec80ccf88bd9fa80b0b84be504ff9ecbcda35f6949`
  - Staging válido, LunaPkgTool `validate Accepted=True`,
    `VerifyChecksums Accepted=True`, extract roundtrip com payload
    byte-idêntico ao ELF.
- Achado no caminho: `launcher/luna-kbm.payload` não é atualizado
  pelo `build_wsl.sh` — estava com o ELF da v25. Atualizado e
  launcher rebuildado antes do PKG; staging conferido byte a byte
  contra o ELF 0.44.0 (sem isso o PKG sairia com payload velho).
- v25 intacta: hashes do PKG/ELF de `app-v25/entrega/v25/`
  conferidos antes/depois, sem mudança.
- `kbm_builtin_gen.c` regenerado pelo build (ordem do pool de
  strings muda por hash seed; testes de title DB/perfis PASS).
- Nada escrito no PS5; nada publicado; licenças mantidas.

## Gaps honestos / só o PS5 prova
- **Abertura do PKG no console não provada.** A coleta v25 deu tela
  preta/LUNA-E04 no console do Miguel; esta versão herda o launcher e
  não diagnostica essa regressão. Se repetir, foto+reboot.
- Câmera fluida de verdade (pan sem holes, flick sem clip, mapa/roda
  sem salto, veículo) só o teste do Miguel prova — checklist curto em
  `README-TESTE-MIGUEL.md`. O log `CAMERA-RAW` é a evidência para
  tunar depois (holes/quedas/clip com motivo).
- Trade-off declarado: abrir mapa/menu e mexer o mouse na hora tem
  até ~500 ms em que o mouse ainda é da câmera (movimento velho é
  descartado, sem salto). Se incomodar no mapa, o próximo ajuste é
  sinal explícito de menu (tecla M/Options) — não entrou no P0.
- P1 seguinte (não feito): zoom/ADS na cave a partir de `[rbx+0x30]`
  medido, uma fonte de escala só; P2: fixed-point cumulativo e clamp
  proporcional. Ícones reais seguem bloqueados sem sinal E×F/
  assinatura/renderer provados.
