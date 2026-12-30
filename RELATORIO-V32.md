# Relatório v32 — LUNA KBM VI (layers reais swim/parachute/boat/map + chords/tap-hold)

KBM 0.50.0 · PKG Jogos 01.032.000 · Title PPSA51258.
Base: `app-v31` intacta (hash do PKG conferido antes/depois:
`4f69008da11e2ef03a49aa50c8fffa93b1af6ec3b105170f8ff8c6ed460a5226`).
**Não é a v100 e não troca ícone** — `renderer_ready=0`, sombra/ícone
seguem dependendo da coleta E×F no console, que continua igual.
A v32 fecha a dívida da v31: natação/paraquedas deixam de ser só
inventário, barco deixa de usar a layer de carro e mapa deixa de ser
só o `menu_mode` detectado. São layers reais no runtime, no perfil
`gta6.json` e no engine.

## Melhorias reais

### Layers novos (engine + perfil + API/UI)
1. **IDs 7–10**: `KBM_LAYER_SWIM=7`, `PARACHUTE=8`, `BOAT=9`,
   `MAP=10`, com tabelas próprias `out_swim/out_parachute/out_boat/
   out_map[256]` no `KbmMapping`. `kbm_layer_name/from_name` centrais
   aceitam EN e PT (`natacao/paraquedas/barco/mapa`, `vehicle`,
   `bicicleta`, `aircraft`, números 0–10); desconhecido = -1.
2. **Ciclos seguros**: END manual completo a pé → carro → moto →
   passageiro → bicicleta → aéreo → barco → natação → paraquedas →
   mapa → a pé. B com detecção em veículo cicla só veículos
   (…aéreo → barco → a pé), nunca cai em natação dirigindo. B a pé
   continua inerte; F continua só Triângulo, nunca troca layer.
3. **Herança por layer**: barco herda a tabela de veículo e
   sobrescreve (Espaço `NONE` bloqueia freio de mão); natação/
   paraquedas/mapa herdam só `both` — nunca tiro/reload a pé nem
   gatilho de motorista. `KBM_MAX_ACTIONS` 128→192 (perfil GTA6:
   171 ações + 6 automáticas = 177).
4. **Perfil GTA6 por layer**: natação (WASD stick, Espaço
   superfície, Q mergulhar, RMB strafe, Shift rápido, LMB inerte,
   E interagir); paraquedas (A/D/W/S, Espaço abrir, F soltar,
   LMB atirar R1, RMB inerte); barco (W/S rampa analógica, E
   buzina, H faróis, rádio/trunk herdados); mapa (WASD/setas D-pad,
   D e → índice, Enter waypoint, Esc voltar, M fechar, Home voltar
   ao jogador, scroll zoom, F inerte, número sem macro de arma).
5. **Mapa = menu de verdade**: layer mapa manual se comporta como
   menu detectado (scroll zoom D-pad, sem weapon macros, sem
   L2/R2, cancela macros); menu detectado mostra as ações reais da
   layer mapa no HUD. WASD/setas navegam, sem left-stick.
6. **API/UI**: HUD contextos `swim/parachute/boat/map` (PT completo),
   aliases `swim_surface/swim_dive/para_deploy/para_cut/boat_accel/
   map_index/map_waypoint/character_switch`, barco herda ações de
   veículo no HUD com override; perfil JSON expõe `layer/mod/
   layer_name` por ação; web (index/test/hud) com labels dos layers
   novos nos idiomas; endpoint de layer aceita 7–10.
7. **Barco aprendível por classe** de veículo (salvo/lido como
   `boat/barco`); natação/paraquedas/mapa nunca são persistidos por
   classe — seleção é manual END/B/web (mapa também via menu
   detectado). Perfil custom antigo `gta6` recebe as ações novas no
   merge de load; JSON custom parseia/exporta layers novos e aliases
   PT com round-trip.

### Chords Ctrl/Shift + tap-vs-hold
8. **Chords reais**: tabelas `chord_ctrl/chord_shift[256]` com
   bitmask de layers; chord vivo substitui a saída plain e silencia
   a saída própria do modificador (Ctrl+Tab não agacha, Shift+Tab
   não corre, Shift+M não dispara run). Ordem HID: releases primeiro
   (Ctrl solto + Tab no mesmo report = Tab puro), depois presses de
   modificador, depois teclas (Shift+Tab simultâneo = chord).
   Perfil: Ctrl+Tab arma seguinte, Shift+Tab anterior, Ctrl+→/←
   rádio VIP, Ctrl+M menu de mods, Shift+M freecam. Sintaxe custom
   `"CTRL+TAB"`/`"SHIFT+TAB"` com round-trip; chord não colide com
   bind plain no clash.
9. **Tap-vs-hold**: G toque = pulso D-pad direita 90 ms, G segurar
   ≥350 ms = parceiro; T em veículo/barco toque = pulso D-pad cima,
   segurar = falar; Alt toque = esquivar (Círculo), Alt segurar =
   D-pad direita+R1 trocar de personagem (bit novo
   `HOLD_CHAR_SWITCH`). U/Y mantêm hold imediato da v21. Troca de
   layer cancela tap pendente.

## Testado na VM
- `tests/test_v32.c` novo: **110 checks** — máscara de layers,
  nomes/aliases, ciclo END completo, B veículo sem natação, B a pé
  inerte, saída real por layer (natação sem gatilho/LMB inerte/R
  sem reload; paraquedas RMB inerte; barco rampa 75→255 e Espaço
  inerte; mapa WASD D-pad, D/→ índice, scroll zoom, número sem
  macro), chords (Tab puro × Ctrl+Tab × Shift+Tab, sem agachar/
  correr vazado), tap-vs-hold G/Alt/T, custom JSON swim/map/chord
  round-trip, merge de perfil antigo. PASS.
- Suíte host completa (`make -C tests clean test`): PASS — test_v32
  110, v31 75, v30 64, v29 46, v28 91, v27, v26, prompt_render,
  exf_collect 50, exf_backend 308, v25, v24, prompt_icons, guided,
  hidcompat 169, luna, test_kbm, test_gta6_sim, config JSON 59
  perfis, test_usbfs, test_profile_v22 (cap 192, colisão zero nas
  10 layers efetivas).
- HTTP (`tests/test_http.py`, asserts v32 novos: `/api/layer?l=7..10`,
  HUD contexto/layer_name/layer_id, barco herdando rádio, mapa sem
  aim/fire, perfil com `mod/layer_name`): PASS. i18n 9 idiomas × 221
  chaves: PASS. `tools/test_patch.py`: PASS.
- ASan/UBSan (`-fsanitize=address,undefined -fno-sanitize-recover=all`,
  leak detect): `test_v32` e `test_kbm` PASS.
- Build completo `build_wsl.sh` exit 0 (log em `entrega/v32/logs/`):
  suíte + HTTP + patch anchors dentro do build, ELF bridge e diag
  0.50.0, launcher rebuildado com o ELF novo byte a byte no payload
  (conferido com `cmp`; o payload velho da v31 foi substituído).
- Imports do payload idênticos aos da v31: **99, sem calloc/qsort**
  (diff de `readelf --dyn-syms` UND vazio).
- PKG Jogos 01.032.000: staging válido, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, `IsLaunchReady=True`
  (source e package), roundtrip com payload idêntico ao ELF e
  param `01.032.000`.
- PKG 5.260.889 bytes
  `35c2884dbbaba779fc5ceda66e61bb775b781f7b05c4804d028367a042412f43`;
  ELF 2.599.600 bytes
  `85c21088eda5443a3dd52695b35af50f3dd127b4af757cdd001b159dd1b13c5c`;
  ZIP em `SHA256SUMS.txt` da entrega.

## Limites honestos (só o PS5 prova)
- **Detecção automática de natação/paraquedas/barco pelo jogo não
  foi implementada nem provada.** O que é real: layer/runtime/
  perfil/API/UI e seleção manual END/B/web; barco pode ser
  aprendido por classe após correção com B; mapa entra também pelo
  menu detectado. Sensação em cada contexto só jogando.
- **Ícone continua sem troca** e a coleta E×F continua pendente —
  nada aqui promete ícone nem coleta resolvida.
- Chord exige modificador primeiro ou simultâneo no mesmo report;
  tecla plain apertada antes do modificador já pode ter disparado.
- Alt é o esquerdo (LALT); RALT não está ligado a trocar de
  personagem. Tab continua L1 imediato (tap-vs-hold novo é G/T/Alt).
- Nada foi escrito no PS5; quem instala/testa é o Miguel.
