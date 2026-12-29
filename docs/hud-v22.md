# `/hud` v22 — contrato para o agente http/api (Parte C)

Página: `web/hud.html`, embutida por `tools/embed_web.py` como
**`KBM_HUD_HTML`** em `src/kbm_webui_gen.h`. Rota esperada: `GET /hud`
(200, `text/html; charset=utf-8`). A página não usa CDN nem asset externo;
ícones são SVG inline próprios.

## `GET /api/hud_state` (poll sequencial, ~4×/s, sem overlap)

A página agenda o próximo poll só depois que o atual termina (timeout
1,8 s) e mantém a última legenda com aviso visível se falhar — nunca
inventa contexto. JSON mínimo esperado:

```json
{
  "ok": true,
  "layer": "foot",
  "manual_layer": false,
  "remaps": { "interact": "E", "vehicle": "F", "veh_accel": "W", "veh_brake": "S" }
}
```

- `layer` (ou `layer_name`/`context`): `foot | car | moto | bike | air |
  passenger | ps_menu` (aliases tolerados: `vehicle→car`, `plane/helicopter→air`,
  `menu`, `f7`/`stick_mode:1`). Valor desconhecido cai para `foot`
  (dúvida = a pé). **Moto ≠ bicicleta; passageiro é camada própria.**
- `manual_layer` (ou `manual`): bool — liga o aviso manual fixo no topo.
- `remaps`/`binds`/`keys`/`actions` (opcional): objeto ação→tecla ou lista
  `[{action, key}]`. Ações reconhecidas: `interact, vehicle, jump, sprint,
  fire, aim, wheel, scroll, reload, melee, crouch, talk, map, dpad_right,
  veh_accel, veh_brake, steer, handbrake, veh_fire, veh_aim, veh_weapon,
  horn, radio, moto_lean_fwd, moto_lean_back, bike_pedal, bike_brake,
  bike_sprint, bike_jump, air_throttle, air_brake, air_yaw, air_pitch,
  duck, cover, confirm, back`. Sem remap, a página usa os padrões v22.
- Campos podem vir aninhados em `hud`/`input`/`runtime`; `ok:false` é erro.
- Token: se a página for aberta com `?token=...`, ela repassa o token.

Legenda de veículo mostra função (**W = Acelerar, S = Frear**, bicicleta
W = Pedalar; passageiro W/S não acelera nem atira) — nunca rótulo de
gatilho. Checklist de settings do jogo e aviso manual são fixos na página.

## `GET /api/test_state` — campos HID que `/test` já consome

Em `hid` aninhado ou planos (aliases tolerados em `web/test.html`):
`vid`/`pid` (ou `vid_pid`), `protocol` (0=boot, 1=report), `bits_x`/`bits_y`
(ou `bits_xy`), `b_interval`/`bInterval`, `max_packet`, `req_len`,
`max_dx`, `max_dy`, `clip_127`/`clip127`/`boot_clip_127_hits`,
`polling_hz`, `gap_us_p50`, `gap_us_p95`, `gap_us_max`, `max_batch`,
`frame_hits`, `camtime_ms`/`g_camtime_ms`, `layer_name`. Campo ausente
aparece como "aguardando API" — a UI não inventa valor.

## Limite honesto

`/hud` é segunda tela/PiP. Ícone nativo dentro do jogo e overlay
SceShellUI **não estão provados** no FW 14.23; experimentos e portões em
`diagnostico-v22/` (Exp0–Exp3).

## Gate1/2 (correções bloqueantes)

- `aim_reason` único + `aim_label` PT-BR em `/api/hud_state`,
  `/api/test_state` e runtime: `ativa | menu_jogo | camera_idle |
  hook_stale | paused | dpad | calib | overlay | pointer | stick |
  wheel | unsupported | blocked | hooks_desligados | sem_gta6 |
  aguardando`. `/hud` renderiza o banner "Mira 1:1 ATIVA/INATIVA —
  motivo"; transição sustentada >1 s vira toast (anti-spam 5 s) e log
  `AIM-TRANSITION`. `paused` atualiza mesmo com o injetor pausado.
- `dpi_informed`/`mouse_dpi` + `raw_cm360_x10=250`, `sens=16`,
  `analog_sat_cps=3000`: DPI informado persiste, só o cm/360 é forçado.
- Checklist com `raw_value`/`fallback_value`: aceleração raw 0 ×
  fallback máximo; curva Linear (nunca Agressiva); sensibilidade H/V
  raw não usa × fallback máxima.
- Sem tecla morta: RMB veículo/passageiro sem função (não anunciado
  como mirar), `RIGHT` só a pé/mapa, E buzina e H faróis separados,
  moto herda binds do carro (`inherited:1` em `actions`), passageiro
  nunca persistido por classe. No mapa (`menu_mode`), setas/WASD
  enviam D-pad real — **→ ou D abre o índice** — sem tocar no WASD
  de gameplay.
- `boot_clip_warning`/`boot_clip_warning_pt` em `/api/test_state`
  quando protocolo Boot e `clip_127_hits > 0`.
