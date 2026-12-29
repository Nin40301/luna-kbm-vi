# GATE 3 — Código/sequências LUNA v24

Data: 2026-12-29. Escopo lido: `src/kbm_prompt_icons.*`, `src/kbm_gta6.*`,
`src/kbm_engine.*`, `src/kbm_luna.*`, `tests/` — e, porque surgiu durante o
gate e é exatamente o acceptance (action-first/dono/raw), também
`src/kbm_v24.*` + wiring em `src/kbm_api.c`/`src/kbm_bridge.c` e o perfil
`data/profiles/gta6.json`. Nenhuma produção editada; simulações compiladas em
`/tmp/gate3/` linkando as fontes reais.

> **Snapshot móvel:** `kbm_v24.c` cresceu durante a auditoria (14.495 →
> 15.900 bytes, ganhou raw-history). Hashes no fim. Re-rodar o gate sobre o
> snapshot final antes de entregar ao Miguel.

## Veredito

**FAIL para o acceptance do Miguel. PASS parcial só como etapa de coleta
honesta** (title/firmware/versão-por-match + lista do que falta), desde que
as claims falsas da API sejam corrigidas. Ícone real triângulo→F **não
existe**: nenhum renderer/injector consome `kbm_prompt_icons_decide/card`
nem `kbm_v24_resolve_prompt` fora do JSON de diagnóstico
(`kbm_api.c:785` resolve com sinal hardcoded, ver P0-1). Apresentar v24
como "ícones/action-first/um dono/raw atômico" é fingir controle: são
módulos puros testados, **não ligados** ao caminho de input real.

## Matriz do acceptance

| Critério | Estado | Prova |
|---|---|---|
| Ícones reais △→F | ❌ não existe | só decisão/card model; card sempre `context=0` na API (`kbm_api.c:768`), nenhum desenho no jogo |
| Mouse raw 1:1 | ⚠️ caminho real ok, módulo v24 não ligado | bridge alimenta `mi.dx*1000` direto (`kbm_bridge.c:2145-2149`), anti-jitter forçado 0 no perfil; mas float-accumulator degrada micro-mira (P1-5) e `kbm_v24_raw_*` nunca é chamado em produção |
| Action-first | ❌ tabela divergente | 112 ações v24 × 121 do perfil, saídas erradas (P0-3), contextos inventados boat/heli/plane sem camada no engine |
| Nenhuma tecla faltando | ❌ | 6 ações do perfil sem tecla; passageiro/moto/bike/air com teclas mortas; v24 omite em silêncio (P1-2) |
| E/F separados | ⚠️ no papel | resolver devolve NULL sem sinal (correto), mas sinal E×F não é coletado (`prompt_signal_ok=-1`) e a API finge resolução (P0-1); no perfil E=F=△ a pé |
| Mapa índice | ⚠️ só com hook vivo | `menu_mode` exige `in_menu==1` = hook presente e parado; blocked/detect/unsupported ⇒ seta/D não abre índice (simulado, P1-3) |
| Retorno menu PS | ⚠️ dois modos de falha | focus desconhecido + câmera viva ⇒ overlay OFF dentro do menu PS; ps_edge consumida com focus atrasado (simulado, P1-4) |
| Um dono do input | ❌ em produção | árbitro v24 nunca chamado; Xbox é somado ao KBM (`kbm_pad_merge`, `kbm_bridge.c:1402`); LAN+USB disputam por owner do engine com press perdido (P1-6) |
| Gate fail-closed | ⚠️ quase | coleta honesta e native exige tudo; mas modo inválido libera native (P0-2), overlay libera sem sinal (P0-2), rollback hardcoded `1` (P0-1) |
| Rollback v23 | ⚠️ arquivo sim, prova não | PKG v23 intacto em `../app-v23/entrega/v23/` sha256 `5c2e690f…`, param 01.023.000; mas gate recebe `rollback_v23_ready=1` hardcoded sem checar console/arquivo |
| PKG 01.024.000 | ✅ | `entrega/v24/…pkg` sha256 `702e1220…`, param.json 01.024.000 (staging e launcher) |

## P0 — finge controle / quebra o gate

### P0-1. API inventa evidência e resolução
`src/kbm_api.c:782-801`: `KbmV24Gate{…,1}` — `rollback_v23_ready=1`
hardcoded; `tri_f` resolvido passando o sinal `"vehicle_enter_exit"` na mão
e publicado como `triangle_vehicle_key:"F"` mesmo com
`prompt_signal_ok=-1` (ninguém coletou sinal nenhum);
`"triangle_ambiguous_without_signal":1`, `"raw_mouse":"atomic_pair_…"`,
`"input_owner":"single_owner_arbitration"`, `"rollback":"v23"` são strings
fixas. Grep confirma: `kbm_v24_arbitrate/raw_*/gate_decide` só são chamados
da API/teste — **o árbitro e o raw atômico não estão no caminho do jogador**
(bridge usa engine+gta6_feed_cm360+pad_merge). Quem ler o JSON conclui que
existe dono único e raw atômico. Não existe.

### P0-2. Gate de ícones não é fail-closed de verdade
Simulado linkando as fontes:
- `kbm_prompt_icons_decide((mode)99, TRIANGLE_F, ev_completa)` →
  `allowed=1 reason=native_allowed`; modo `-1` idem. Modo desconhecido cai
  no ramo native (`kbm_prompt_icons.c:106` só trata OVERLAY; o resto é
  native). Config clampa 0–3 na leitura, mas a função pura — a "cérebro
  fail-closed" — libera. Qualquer chamador novo com enum errado injeta.
- Overlay libera **sem** `prompt_signal_ok`, `signature_unique` e
  `backup_verified` (simulado: allowed=1, card visible=1 com os três em
  -1). Ou seja: o card F pode desenhar sobre prompt E se o chamador passar
  `context_matches_stage=1` — exatamente a confusão E×F que o gate devia
  impedir. Âncora do card é chute fixo 760×860 permille, sem evidência.
- `kbm_prompt_icons_missing_mask` ignora `shellui_overlay_ok/toast_icon_ok`:
  com os dois em -1 e o resto ok, máscara = `0x00` (simulado) — "nada
  falta" falso para o modo overlay.
- Aprovação/assinatura são booleanos genéricos, **sem vínculo com stage**:
  aprovar △→F autoriza E/Space/R/Tab/Dpad com a mesma evidência.
- `summary_pt` tem a lista FALTA hardcoded: com evidência completa continua
  dizendo "FALTA (nao coletado): … Nada foi trocado" (simulado). Hoje é
  verdade porque collect sempre põe -1; no dia em que coletar, mente ao
  contrário. E "JSON-safe" só vale se title/gta_state não tiverem
  aspas/barra — collect copia strings arbitrárias sem sanitizar.

### P0-3. Tabela action-first diverge do perfil real (112 × 121)
Contagem por contexto: foot 27, aim 6, wheel 10, car 14, moto 7, bicycle 5,
boat 5, heli 5, plane 6, passenger 4, menu 6, map 5, phone 4, minigame 1,
ps_menu 6, settings 1. Divergências concretas vs `data/profiles/gta6.json`:
- `car headlights H=dpad_right` (`kbm_v24.c:60`) — perfil: H=CIRCLE.
  `car trunk U=touchpad_hold` (:63) — perfil: HOLD_DPAD_LEFT.
- `bicycle pedal W=cross, pedal_hard SHIFT=l3` (:75) — perfil: W=R2,
  Shift=CROSS+LS_UP. `heli/plane yaw A/D=l1/r1` (:87,:92) — perfil air:
  A/D=SQUARE/CIRCLE. `map_zoom SCROLL=r2_l2` (:109) — engine em menu_mode:
  scroll = D-pad up/down. `foot dodge ALT=circle` (:35) — ALT não tem ação
  no perfil GTA (morto).
- Contextos boat/heli/plane **não existem** no engine (camadas: foot/car/
  moto/passenger/bike/air); moto tem 7 ações mas no jogo herda a base do
  carro (~21); passageiro tem 4 (faltam R/Q/G/↑/Caps/C/M/Z/scroll/slots);
  aim tem 6 (△ perto do carro mirando ⇒ resolve NULL, simulado); menu sem
  WASD (engine NAV aceita WASD+setas); phone sem esquerda/direita.
- `resolve_prompt` sem sinal devolve NULL também quando as duas teclas são
  válidas (map dpad_right: SETA_DIR × D; car dpad_right: H × PONTO) —
  renderer mostraria nada justamente no índice do mapa.
- Teste só exige `n>=90` e ≥1 ação/contexto: passa com a tabela errada.

## P1 — sequências do jogador que quebram

### P1-1. Coleta: toast uma vez, estado que anda para trás
Bridge anuncia evidência uma vez por entrada no title
(`g_evidence_announced`). Sequência: entra `unsupported` (toast) → hook
depois casa sem sair do title ⇒ nenhum toast novo com a versão provada.
Inverso idem. `g_rt.gta_version` é reescrito a cada poll: state volta a
`waiting` ⇒ versão some (classify volta a `pending_version`). `blocked`
conta como versão provada — correto aqui (byte-check roda antes em
`try_attach_locked`), mas `unsupported` também é usado para "sem acesso a
page-table neste FW" (`kbm_gta6.c:394`): toast diz versão não coletada
quando o problema é outro. `g_bad_pid` nunca limpa: PID reusado após
fechar/reabrir o GTA (ou falha transitória de cr3) fica `unsupported` até
reiniciar o payload.

### P1-2. Teclas mortas / ações sem tecla
Perfil: `weapon_hand, mod_menu, vip_freecam, vip_radio_next/prev,
mod_menu_alt` com `pc:["",""]` — contam no inventário, inalcançáveis por
tecla (só chord acidental R3+D-pad etc.). Por camada: passageiro E/T/H/X/
←/↓/→/,/./\/[/] mortos; carro Ctrl/Shift/RMB mortos; air RSHIFT morto
(gear só LSHIFT). Macros: tap em I/Y/U// segura o botão **650 ms** mesmo
soltando (kind 4) — tap vira hold-menu; G/T no carro: tap <350 ms não faz
nada (kind 8) enquanto T a pé é L2 imediato. Scroll rápido: fila capa em
±8 passos, notches extras somem; scroll↑3+↓3 antes do frame processa os
dois sentidos em vez de net-zero.

### P1-3. Mapa/índice depende do hook
Simulado: sem `menu_mode`, RIGHT = LS_RIGHT (lx=255, buttons=0) — índice
não abre; com `menu_mode`, DPAD_RIGHT. `menu_mode = gi.in_menu==1` e
`in_menu = g_hooked ? !hook_live : -1` (`kbm_gta6.c:617`): em
detect/blocked/unsupported (outro patch, hooks off) abrir o mapa mantém
camada do carro, W/S viram R2/L2 (strip de trigger também é só menu_mode),
scroll vira macro de arma no mapa. E mesmo com hook: hook_live só cai após
350 ms sem hits — abrir mapa com M e tocar →/D rápido (<350 ms) perde o
índice. NAV também exige `end_manual_only` (perfil gta6); migração que
perca a flag desliga o conserto em silêncio.

### P1-4. Retorno do menu PS (overlay)
Simulado em `kbm_luna_overlay_decision` (`kbm_luna.c:348`):
- overlay ON + focus desconhecido + `gameplay_alive` + >500 ms ⇒ **OFF**:
  se a API de foco falhar e o GTA continuar renderizando atrás do quick
  menu, o input volta ao jogo **dentro** do menu PS.
- focus=menu PS (atrasado) + `ps_edge` de retorno ⇒ KEEP, e o watcher
  zera `g_ps_edge_pending` a cada amostra: a edge de retorno é consumida e
  perdida; resta esperar focus/grace.
- Árbitro v24 (se um dia ligar): retorno sem evento KBM fica preso em
  `ps_menu` (simulado); `release_all/discard_mouse` são flags de um tick —
  segunda chamada sem transição zera (simulado), quem não consumir na
  hora perde o release. KBM+pad no mesmo tick: KBM sempre vence e o pad
  nunca vira dono enquanto houver evento KBM (simulado).

### P1-5. Raw 1:1: degrada com o tempo e tem fallbacks silenciosos
- Acumulador float32 no estado do jogo (`kbm_gta6.c:657`): `total_yaw`
  só reseta >1000 rad (~159 voltas). Perto de 500 rad o ulp do float32 é
  ~3e-5 rad; micro-delta de 1 count a 25 cm/360@800dpi é 8e-4 (ok), mas
  DPI alto/cm grande ⇒ delta < ulp e a micro-mira quantiza/some conforme
  quantas voltas acumulou — mecanismo concreto para a "câmera
  inconsistente" do Miguel (lenta às vezes, boa em outras).
- `gta6_feed_cm360` com cm/dpi inválidos cai para `SENS_SCALE*8` sem
  avisar (sensibilidade pula). `ads_pct/yratio` ≠100 escalam a mira (perfil
  força 100/100, mas config suja/migração reintroduz sem o label mudar).
- Em veículo, `enabled=2` segura look-around por 2,5 s após o mouse parar
  (VEH_HOLD) — comportamento de câmera modificado, não 1:1 puro; vale
  declarar ao Miguel.
- Corrida: `g_raw_active` é lido fora do lock após o report; mover o mouse
  na transição p/ menu/overlay pode alimentar a câmera do menu, e mover na
  volta cai no ring analógico (stick) antes do próximo tick do injector.
- Módulo v24 raw: drain trunca e **zera o resto** — 1 milli a scale 500 ⇒
  0; 3 milli a ads 25% ⇒ 0 (simulado), contra o "micro não é comido" do
  teste (que só testa scale/ads 100). `scale<=0/ads<=0` viram 1000/100 em
  silêncio; overflow int64 em `add_milli`/drain com valores extremos (UB).
- Jitter (se anti_jitter ≠0 fora do perfil forçado): 10× 1 count isolado
  a 400 ms ⇒ 48% do movimento entregue (simulado) — não é 1:1; bias é
  subtraído por report, sem dt (muda com polling rate).

### P1-6. Um dono: press perdido e soma de donos
Simulado no engine: kb1 segura W, kb2 (interface de teclado do mouse)
aperta E ⇒ report rejeitado; soltar W não entrega o E ainda segurado
(change-only HID não reenvia) — E perdido até re-apertar. Mouse idem:
dono2 move com LMB do dono1 segurado ⇒ movimento rejeitado e perdido.
Em produção ainda somam: Xbox via `kbm_pad_merge` por cima do KBM,
DualSense físico no modo pausado, LAN (`KBM_NET_OWNER`) disputando owner
com USB. Rollback do hook: `gta6_shutdown` deixa jump+cave inertes no jogo
(não restaura bytes); cave sobrescrita por outro patch ⇒ escreve
ORIG_BYTES sem re-checar `alive()` na hora (race com fechamento do jogo);
`feed/set_enabled` escrevem no PA cacheado sem `alive()` — jogo fechado +
página reusada + mouse mexendo = escrita em memória alheia (janela curta,
mas é o caminho do "não faz cagada").

### P1-7. Macros atrasadas e suppress assimétrico
Simulado: slot1 ativo + slot2 pending, frame em pointer_mode, volta 4 s
depois ⇒ macro do slot2 dispara atrasada (L1) no jogo. Pending/active não
expiram em pointer/settings (só menu_mode cancela weapon macro).
Shift segurado através de pointer/overlay gera novo clique L3 ao voltar
(run_active reseta). Layer switch: tudo segurado é suprimido até
soltar/re-apertar (segurar W entrando no carro ⇒ carro não acelera até
re-apertar W) — anti-stuck correto, mas é atrito action-first a declarar.
Ordem de scan ascendente: B+W no mesmo report ⇒ W já nasce na camada nova
(R2); W+END ⇒ W suprimido. Rollover 0x01 congela o estado anterior
(soltar W durante rollover mantém W até report válido); >6 teclas NKRO é
truncado no boot protocol. Capture/calib comem a tecla PS (retorno de
emergência) e `ps_presses` só conta se a camada atual tiver o bit PS.

## P2 — honestidade menor / robustez

- `kbm_v24_context_from_name("passanger")` ⇒ foot com retorno de sucesso;
  `"bike"` ⇒ moto (colide com bicycle); `context_name(inválido)` ⇒ "foot".
  Fail-open com nome errado troca passageiro por movimento.
- `kbm_luna_classify_compatibility`: FW 99 + title/versão certos ⇒
  `raw_aim_hook_allowed=1` (simulado) — gate de diagnóstico sem checar FW.
- `menu_hotkey_allows(99, F10)=1` e label default (simulado); shift_mode
  desconhecido = hold. Config corrompida vira comportamento, não erro.
- `aim_reason`: raw_active tem prioridade sobre overlay/paused (label
  "ATIVA" com overlay se o flag estiver stale); detect/waiting/off caem
  em "aguardando" genérico. Tracker: `now < candidate_since` (wrap/reset)
  dispara toast imediato.
- Health: `gaps_over_50ms` é cumulativo — status "gappy" para sempre após
  3 gaps; gap sub-ms trunca p/ 0 (polling 8k lê 0 Hz). Stuck: stream_healthy
  stale ⇒ nunca libera; stream doente + W segurado 15 s dirigindo ⇒ libera
  no meio. Triple-tap M: abrir/fechar mapa 3× em 900 ms abre settings
  (mode triple/all), e os 3 M já foram p/ o jogo. Settings toggle: fechar
  por fora dessincroniza `open` (próximo F11 "fecha" em vez de abrir);
  debounce 700 ms engole o segundo toque rápido.
- Redact não cobre `key=`/hex longo apesar do header; checksum usa offset
  FNV errado (…603 em vez de …6037) — manifest auto-consistente mas não é
  FNV-1a64 como diz. Mouse-calib sem nenhum report em 3 s ⇒ "ok" bias 0
  (mouse desconectado calibra). Calibrate recomenda ads 75/yratio 95 se
  vier 0 — muda 1:1 em silêncio se aplicado.
- CHANGELOG-LUNA.md ainda diz PKG 01.023.000/KBM 0.41.0 (stale p/ v24).
- Testes: prompt_icons/v24/luna PASS compilados p/ /tmp neste gate.
  Lacunas: modo inválido, overlay sem sinal, máscara overlay/toast,
  summary com evidência completa, arbiter simultâneo/flag perdida, drain
  com scale/ads ≠100, contexto typo, tabela v24 × perfil (divergência
  automática), macro pending através de pointer, mapa sem hook.

## O que está certo (não regredir)

Coleta v24 é honesta no núcleo: versão só com title PPSA38500 + state
detect/blocked/attached/active (byte-check antes), `version_source=
camera_code_match`, resto -1 nomeado no toast/tela/JSON, gate native exige
title+versão+FW+aprovação+kill+backup+sinal+assinatura. Resolver △ sem
sinal = NULL (E×F não chuta). Perfil força mira (25 cm/360, ads/yratio
100, jitter/curve/deadzone 0) e E/F = △ puro sem trocar camada; END manual
só sem detecção; passageiro nunca persistido por classe; suppress em troca
de contexto; mapa NAV com D-pad real quando menu_mode; PKG 01.024.000 e
v23 de rollback intactos no workspace.

## Correções mínimas antes de entregar ao Miguel

1. API: tirar claims hardcoded (rollback/sinal/raw/owner) ou ligar de
   verdade; `triangle_vehicle_key` só com sinal coletado.
2. Gate: modo inválido ⇒ collect_only; overlay exige prompt_signal (e
   máscara inclui overlay/toast); aprovação/assinatura por stage.
3. Tabela v24: gerar/conferir automaticamente contra o perfil (teste de
   divergência) ou remover até existir renderer; corrigir H/U/bike/air/
   map_zoom/ALT e contextos sem camada.
4. Declarar no README do teste: ícone ainda não troca, mapa-índice só com
   hook vivo, W segurado ao entrar no carro precisa re-apertar, hold de
   câmera 2,5 s no carro.
5. Re-rodar este gate no snapshot final (arquivos mudando durante o gate).

## Snapshot auditado (sha256, 2026-12-29 ~12:40 UTC)

```
7e4fee12 src/kbm_prompt_icons.c   f7830112 src/kbm_prompt_icons.h
caa66317 src/kbm_gta6.c           fc754a0b src/kbm_gta6.h
37660a90 src/kbm_engine.c         5bca1bca src/kbm_engine.h
5e95b227 src/kbm_luna.c           4bc6afce src/kbm_luna.h
9174b9d4 src/kbm_v24.c            1f355916 src/kbm_v24.h
a5381c86 tests/test_prompt_icons.c d8fc502f tests/test_v24.c
702e1220 entrega/v24 PKG 01.024.000
5c2e690f ../app-v23/entrega/v23 PKG 01.023.000 (rollback)
```
Simulações: `/tmp/gate3/sim.c`, `/tmp/gate3/sim2.c` (descartáveis).
