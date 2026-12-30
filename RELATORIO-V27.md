# Relatório v27 — LUNA KBM VI (zoom/ADS medido, uma fonte de escala)

KBM 0.45.0 · PKG Jogos 01.027.000 · Title PPSA51258.
Base: `app-v26` intacta (hashes conferidos antes/depois).
Pesquisa: `../PESQUISA-CAMERA-RAW-V26.md` (P1), relatório v26.
**Não é a v100 e não troca ícone dentro do GTA** — gate/coletor/toggle
da v25 e histerese/um-dono da v26 seguem como estavam. Esta versão
ataca o P1: ADS/scope girava em rad/count de hip (rápido demais na
tela) porque a cave soma o mouse depois do multiplicador do jogo.

## Semântica escolhida (declarada)

```
escala_efetiva = zoom_do_jogo × preferência_do_contexto / 100
```

- **Uma fonte de zoom só**: o par medido `[rbx+0x30]/[rbx+0x34]`
  (telemetria desde a v24). Não existe segunda compensação de zoom
  em nenhum caminho.
- `ads_pct`/`scope_pct`/`vehicle_pct` são **preferência do usuário**
  (default 100 = neutro), aplicada **exatamente uma vez**. `ads_pct=50`
  = metade do que o zoom do jogo der; nunca zoom². (Alternativa
  "desativar ads_pct com zoom válido" foi rejeitada: preferência
  relativa é o padrão PC — WeaponAim/Scope do jf-native.)
- Contexto: veículo > scope > ADS > hip. Scope = ADS com zoom medido
  válido ≤0,350. Sem zoom válido não há detecção de scope (cai em
  ADS, declarado). Y (`yratio`) segue razão separada sobre o eixo Y,
  que já carrega o zoom_y do jogo.

## O que foi implementado

### 1. Módulo puro `src/kbm_v27.{c,h}` (inteiro, milli)
- Gates do zoom medido, nesta ordem, sempre com motivo nomeado:
  `no_sample`, `stale_sample`/`stale_hook` (>250 ms), `partial_zero`,
  `zero_unconfirmed`, `out_of_range` (fora de 0,010–2,000 por eixo),
  `axis_mismatch` (x/y >4×). Fora dos gates = **fallback declarado**
  com comportamento v26 do contexto (hip 1,0; ADS `ads_pct`; scope
  `scope_pct`; veículo `vehicle_pct`).
- **Trava de segurança da hipótese**: se o par não for zoom
  normalizado (hip lendo 0,020 ou 35,0, por exemplo), o gate de faixa
  rejeita e a v27 se comporta exatamente como a v26 — não esmaga nem
  explode a mira. O log mostra o valor medido para calibrar depois.
- **Look lock**: os dois eixos exatamente zero, frescos, por ≥3
  amostras consecutivas ⇒ escala 0, mouse soma nada (minigame/
  cutscene), counts descartados e contados (`lock_dropped_milli`),
  nunca acumulados para salto posterior. Zero único/parcial/stale
  não trava.
- Stats/log `CAMERA-ZOOM 5s`: contexto, fonte
  (`game_zoom|fallback|lock_zero`), motivo, zoom, escala efetiva,
  `user_pct`, flushes por fonte, fallback por motivo, lock dropped.
- Sem imports novos: só `snprintf`/`memset` (já usados na v26).
  Conferido no ELF: conjunto de símbolos indefinidos idêntico ao da
  v26 (99=99, zero novos, sem calloc/qsort).

### 2. Amostragem e aplicação (`kbm_gta6.c`, cave intacta)
- Zoom amostrado na cadência rápida de 16 ms, na **mesma leitura** do
  `frame_hits` (0x18–0x38, um `state_rw`), antes era 150 ms — a
  decisão nunca usa transição de ADS velha. Frescor real vem do
  `hook_age` (a cave só escreve o par quando o hook chama).
- Conversão float→milli sem UB (NaN/huge viram sentinela fora de
  faixa e o gate rejeita com motivo).
- Escala aplicada no produtor (`feed_rad_locked`), por eixo
  (zoom_x no yaw, zoom_y no pitch), decisão atômica com a amostra
  sob `g_lock6`. **Bytes da cave inalterados** — nenhum código novo
  dentro do jogo.
- `gta6_feed_cm360_ex` (ads/scope/vehicle), `gta6_zoom_log_take`,
  `Gta6Info` com zoom/idade/usável/escala/contexto/fonte/motivo.

### 3. Sensibilidades separadas persistidas
- Novas: `scope_pct`, `vehicle_pct` (perfil, defaults, clamp 10–400,
  INI, JSON do perfil, export/import custom, mapping, API
  `/api/profile`, sliders na UI pt/es/en).
- Existentes que **não persistiam** no GTA (forçadas a cada abertura):
  hip `raw_cm360_x10`, `ads_pct`, `yratio`. Agora persistem.
- **Migração única v27** (`luna_v27_migrated`): config pré-v27 tem o
  conjunto resetado uma vez ao baseline que já era forçado
  (25,0 cm/360, ADS/scope/veículo/Y 100%, sens analógico 16/sat 3000)
  — a sensação não pula — e depois o ajuste do Miguel fica. Filtros
  (anti-jitter/Y-stabilize/curve/deadzone/smooth/bias/noise) e
  sens/sat do fallback analógico seguem forçados; DPI informado,
  remaps, shift e pedal ramp preservados. Custom `gta6` mantém o
  conjunto escrito no arquivo. Fresh install nasce no baseline sem
  migração.
- Fallback analógico: preferência de veículo aplicada uma vez na
  camada de veículo (sem zoom nesse caminho, nada empilha); ADS
  analógico segue `ads_pct`.

### 4. API/UI/log
- Runtime (`/api/state`), `/hud` e `cave` do `/api/test_state`:
  `zoom_x/y_milli`, `zoom_valid/age_ms/usable`,
  `zoom_scale_x/y_milli`, `zoom_user_pct`, `zoom_context`,
  `zoom_source`, `zoom_reason`. Menu/HUD expõem
  `ads/scope/vehicle_pct` + `yratio`.
- UI: sliders scope/veículo, nota da semântica, stat "Zoom/escala"
  com contexto, zoom, escala, fonte e motivo de fallback.
- Log `CAMERA-ZOOM 5s` na mesma cadência do `CAMERA-RAW`.

## Testado na VM
- `tests/test_v27.c` novo: zoom 1/0,5/0,25 e por eixo; não-empilhar
  (zoom 0,5 × pref 100 = 0,5; × 50 = 0,25 uma vez); scope separado
  de ADS; veículo prioritário; lock zero confirmado (3 amostras) ×
  não confirmado × stale × parcial; fallbacks nomeados (no_sample,
  stale_sample/hook fronteira 250, out_of_range 0,005–35,0,
  axis_mismatch fronteira 4×); conservação exata da soma aplicada e
  ângulo da diagonal; micro-counts sem truncar; stats/log;
  persistência (defaults, migração pré-v27 reseta, pós-v27 preserva,
  roundtrip INI, mapping, JSON, export→custom). PASS, inclusive
  ASan/UBSan.
- Suíte host completa (`make -C tests test`): PASS — v26, v25, v24,
  exf, hidcompat, usbfs, perfis, `test_gta6_sim` (hook/cave/veículo).
  `test_http.py` PASS com asserts novos (scope/vehicle via API,
  zoom no runtime/HUD). Testes antigos que afirmavam o force de
  sensibilidade foram atualizados para a semântica v27 (migração
  reseta uma vez; depois persiste; custom mantém o arquivo).
- Build completo `build_wsl.sh` (SDK `.sdk`): ELF diag+bridge 0.45.0.
  - ELF `15f7e7117360fd09a90e9261a583e98aadd43eb711d58e2abe4d7fd279e63fae`
  - PKG 5.129.745 bytes
    `9cf1aed3faf0d4f394bd1ec428c105ccb14c4b39010a849455c1de9aaec9bc78`
  - Staging válido (`validate_pkg_staging.py`, payload byte-idêntico
    ao ELF), LunaPkgTool `validate Accepted=True`,
    `VerifyChecksums Accepted=True`, extract roundtrip com payload
    byte-idêntico ao ELF.
- Armadilha v26 repetida e corrigida: `launcher/luna-kbm.payload`
  estava com o ELF da v26 após o `build_wsl.sh`; atualizado para o
  ELF 0.45.0 e launcher rebuildado antes do PKG; staging conferido
  byte a byte (sem isso o PKG sairia com payload velho).
- v26 intacta: hashes do PKG/ELF de `app-v26/entrega/v26/`
  conferidos antes/depois, sem mudança.
- Nada escrito no PS5; nada publicado; licenças mantidas.

## Gaps honestos / só o PS5 prova
- **A hipótese zoom ainda não foi medida no console.** Não há log do
  Miguel com valores de `[rbx+0x30]` em hip/ADS/scope. Se o par for
  zoom normalizado (hip ≈1,0), ADS/scope desacelera na tela como PC.
  Se não for, o gate de faixa mantém o comportamento v26 e o
  `CAMERA-ZOOM` mostra o valor real para a próxima calibração
  (ex.: baseline de hip medido). Não declarar resolvido sem o teste.
- Limiar de scope (0,350) é chute declarado: se o ADS comum já ler
  ≤0,350, `scope_pct` passa a valer no ADS comum (default 100, sem
  efeito até o Miguel mexer). Log mostra contexto+zoom para ajustar.
- Lock zero: se algum estado normal de gameplay ler zero sustentado
  com hook fresco, o mouse para de girar nesse estado (contado no
  log). É o comportamento PC (larp), mas só o console confirma que
  zero = lock neste jogo.
- Abertura do PKG no console não provada (herda o launcher; a tela
  preta/LUNA-E04 da coleta v25 segue sem diagnóstico próprio).
- Ícones reais seguem bloqueados sem sinal E×F/assinatura/renderer
  provados. P2 seguinte: fixed-point cumulativo e clamp proporcional.
