# Inventário completo — teclas/prompts por contexto (v22 gate1/2)

Gerado de `data/profiles/gta6.json` com a mesma resolução de camadas do motor
(moto herda carro; passageiro herda só `both`; tecla específica vence `both`).
Legenda/inject: `/hud` é segunda tela/PiP com ícones PC próprios; ícone nativo
dentro do GTA **não está provado** no FW 14.23 — diagnóstico reversível em
`diagnostico-v22/` (Exp0–Exp3), sem promessa de troca interna.

## Contextos especiais (motor, fora do perfil)

- **Mapa/menu do jogo (`menu_mode`)**: setas e WASD enviam D-pad real em qualquer camada — **→ ou D abre o índice**, ← ou A volta, ↑/W, ↓/S navegam; scroll = zoom; sem gatilho L2/R2. Gameplay WASD intacto fora do menu.
- **E/F separados**: E = interagir △ a pé / buzina carro+moto / campainha bicicleta / interagir avião; F = entrar/sair △ em toda camada, nunca troca camada.
- **END** (só sem detecção): a pé → carro → moto → passageiro → bicicleta → avião → a pé.
- **B** em veículo: cicla camada do veículo; a pé não faz nada (por desenho).
- **Reservadas LUNA**: F6 pausa virtual, F7 stick, F8 recuperação, F9 cursor, F10/F11 ajustes conforme modo, Shift+F10 zona morta, F12 liga/desliga, Ctrl+Alt+setas sens/ADS/Y, M 3x menu conforme modo.
- **RMB veículo/moto/passageiro: sem função** (explícito, não anunciado como mirar). RMB a pé = mirar L2; scroll mirando = zoom, sem mirar = troca arma.
- **RIGHT**: D-pad direita a pé e no mapa; no ar = roll; em carro/moto/passageiro/bicicleta gameplay não é D-pad (mapa resolve).
- Passageiro **nunca persistido por classe** do veículo.
- **Automáticas (6, fora das 121 ações)**: W/A/S/D + setas = analógico esquerdo (`move_*`, camada both), vencidas por tecla específica da camada (ex.: W=R2 no carro, RIGHT=D-pad a pé) e pelo override de mapa acima.

## A pé (42 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`focus`) | foot |
| DOWN | DPAD_DOWN | Cruceta ↓ (`dpad_down`) | foot |
| E | TRIANGLE | Interactuar / recoger △ puro (E) (`interact`) | foot |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | HOLD_DPAD_RIGHT | Granada/compañero (mantener G) (`partner`) | foot |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| LCTRL | CIRCLE | Agacharse / sigilo (Ctrl) (`crouch`) | foot |
| LEFT | DPAD_LEFT | Cruceta izquierda (radio / intermitente) (`dpad_left`) | foot |
| LSHIFT | L3+RUN_PULSE | Correr / esprintar (Shift) (`run`) | foot |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R2 | Disparar / agarrar (`fire`) | foot |
| MOUSE2 | L2 | Apuntar / fijar (`aim`) | foot |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| Q | R1 | Cubrirse (mantener: lanzar rápido) / bucear (`cover`) | foot |
| R | SQUARE | Recargar (R) (`reload`) | foot |
| RIGHT | DPAD_RIGHT | Cruceta → (`dpad_right`) | foot |
| RSHIFT | L3+RUN_PULSE | Correr / esprintar (Shift) (`run`) | foot |
| SPACE | CROSS | Saltar / trepar / salir a la superficie (`jump`) | foot |
| T | L2 | Hablar / conversar (mantener T = L2) (`talk`) | foot |
| TAB | L1 | Rueda de armas (mantener Tab) (`holster`) | foot |
| UP | DPAD_UP | Teléfono / celular (↑) (`phone`) | foot |
| V | SQUARE | Amenazar / golpe (V; S+V armlock) (`melee`) | foot |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| X | DPAD_LEFT | Cambiar hombro (`shoulder`) | foot |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Carro (44 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| B | MODE_CYCLE | Cambiar modo vehículo (B) (`mode_vehicle`) | vehicle |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`veh_focus`) | vehicle |
| COMMA | DPAD_LEFT | Cruceta izquierda (,) / radio anterior (`veh_radio_prev`) | vehicle |
| E | L3 | Bocina (E) (`veh_horn`) | vehicle |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | HOLD_DPAD_RIGHT | Explosivos/compañero (mantener G) (`veh_partner`) | vehicle |
| H | CIRCLE | Luces (H; mantener: agacharse) (`veh_lights`) | vehicle |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| LBRACKET | DPAD_DOWN | Bajar suspensión / bajar ([) (`veh_lower`) | vehicle |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R1 | Disparar desde el vehículo (LMB) (`veh_fire`) | vehicle |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| PERIOD | DPAD_RIGHT | Cruceta derecha (.) / radio siguiente (`veh_radio_next`) | vehicle |
| Q | SQUARE | Cambiar arma en vehículo (Q) (`veh_indicate_l`) | vehicle |
| R | SQUARE | Recargar (R) (`veh_melee`) | vehicle |
| RBRACKET | DPAD_UP | Subir suspensión / subir (]) (`veh_raise`) | vehicle |
| S | L2 | Frenar / Reversa (`veh_brake`) | vehicle |
| SLASH | HOLD_DPAD_LEFT | Radio: apagar (mantener /) (`veh_radio_off`) | vehicle |
| SPACE | CROSS | Freno de mano (`veh_handbrake`) | vehicle |
| T | HOLD_DPAD_UP | Hablar / conversar (mantener T) (`veh_talk`) | vehicle |
| TAB | L1 | Rueda de armas (mantener Tab) (`veh_holster`) | vehicle |
| U | HOLD_DPAD_LEFT | Maletero / subopciones (mantener U) (`veh_trunk`) | vehicle |
| UP | DPAD_UP | Teléfono / celular (↑) (`veh_phone`) | vehicle |
| W | R2 | Acelerar (`veh_accel`) | vehicle |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| X | DPAD_LEFT | Cambiar hombro (X) (`veh_shoulder`) | vehicle |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Moto (herda carro) (47 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| B | MODE_CYCLE | Cambiar modo vehículo (B) (`mode_moto`) | moto |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`veh_focus`) | herdado |
| COMMA | DPAD_LEFT | Cruceta izquierda (,) / radio anterior (`veh_radio_prev`) | herdado |
| E | L3 | Bocina (E) (`veh_horn`) | herdado |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | HOLD_DPAD_RIGHT | Explosivos/compañero (mantener G) (`veh_partner`) | herdado |
| H | CIRCLE | Luces (H; mantener: agacharse) (`veh_lights`) | herdado |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| LBRACKET | DPAD_DOWN | Bajar suspensión / bajar ([) (`veh_lower`) | herdado |
| LCTRL | LS_DOWN | Moto: inclinarse atrás (`moto_lean_back`) | moto |
| LSHIFT | LS_UP | Moto: inclinarse adelante (`moto_lean_fwd`) | moto |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R1 | Disparar desde el vehículo (LMB) (`veh_fire`) | herdado |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| PERIOD | DPAD_RIGHT | Cruceta derecha (.) / radio siguiente (`veh_radio_next`) | herdado |
| Q | SQUARE | Cambiar arma en vehículo (Q) (`veh_indicate_l`) | herdado |
| R | SQUARE | Recargar (R) (`veh_melee`) | herdado |
| RBRACKET | DPAD_UP | Subir suspensión / subir (]) (`veh_raise`) | herdado |
| RSHIFT | LS_UP | Moto: inclinarse adelante (`moto_lean_fwd`) | moto |
| S | L2 | Frenar / Reversa (`moto_brake`) | moto |
| SLASH | HOLD_DPAD_LEFT | Radio: apagar (mantener /) (`veh_radio_off`) | herdado |
| SPACE | CROSS | Freno de mano (`veh_handbrake`) | herdado |
| T | HOLD_DPAD_UP | Hablar / conversar (mantener T) (`veh_talk`) | herdado |
| TAB | L1 | Rueda de armas (mantener Tab) (`veh_holster`) | herdado |
| U | HOLD_DPAD_LEFT | Maletero / subopciones (mantener U) (`veh_trunk`) | herdado |
| UP | DPAD_UP | Teléfono / celular (↑) (`veh_phone`) | herdado |
| W | R2 | Acelerar (`moto_accel`) | moto |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| X | DPAD_LEFT | Cambiar hombro (X) (`veh_shoulder`) | herdado |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Passageiro (36 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| A | NONE | Izquierda (`pass_move_left`) | passenger |
| B | MODE_CYCLE | Cambiar modo vehículo (B) (`mode_passenger`) | passenger |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`pass_focus`) | passenger |
| D | NONE | Derecha (`pass_move_right`) | passenger |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | HOLD_DPAD_RIGHT | Explosivos/compañero (mantener G) (`pass_partner`) | passenger |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| LCTRL | CIRCLE | Agacharse (Ctrl) (`pass_duck`) | passenger |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R1 | Disparar desde el vehículo (LMB) (`pass_fire`) | passenger |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| Q | SQUARE | Cambiar arma en vehículo (Q) (`pass_weapon`) | passenger |
| R | SQUARE | Recargar (R) (`pass_reload`) | passenger |
| S | NONE | Retroceder (`pass_move_down`) | passenger |
| TAB | L1 | Rueda de armas (mantener Tab) (`pass_holster`) | passenger |
| UP | DPAD_UP | Teléfono / celular (↑) (`pass_phone`) | passenger |
| W | NONE | Avanzar (`pass_move_up`) | passenger |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Bicicleta (43 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| B | MODE_CYCLE | Cambiar modo vehículo (B) (`mode_bike`) | bike |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`bike_focus`) | bike |
| COMMA | DPAD_LEFT | Cruceta izquierda (,) / radio anterior (`bike_radio_prev`) | bike |
| E | L3 | Timbre (E) (`bike_bell`) | bike |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | HOLD_DPAD_RIGHT | Explosivos/compañero (mantener G) (`bike_partner`) | bike |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| LBRACKET | DPAD_DOWN | Bajar suspensión / bajar ([) (`bike_lower`) | bike |
| LCTRL | LS_DOWN | Inclinarse atrás (Ctrl) (`bike_lean_back`) | bike |
| LSHIFT | CROSS+LS_UP | Pedalear fuerte (Shift; confirmar) (`bike_sprint`) | bike |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R1 | Disparar desde el vehículo (`bike_fire`) | bike |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| PERIOD | DPAD_RIGHT | Cruceta derecha (.) / radio siguiente (`bike_radio_next`) | bike |
| R | SQUARE | Recargar (R) (`bike_melee`) | bike |
| RBRACKET | DPAD_UP | Subir suspensión / subir (]) (`bike_raise`) | bike |
| RSHIFT | CROSS+LS_UP | Pedalear fuerte (Shift; confirmar) (`bike_sprint`) | bike |
| S | L2 | Frenar (`bike_brake`) | bike |
| SLASH | HOLD_DPAD_LEFT | Radio: apagar (mantener /) (`bike_radio_off`) | bike |
| SPACE | CIRCLE | Salto (bunnyhop) (`bike_hop`) | bike |
| TAB | L1 | Rueda de armas (mantener Tab) (`bike_holster`) | bike |
| UP | DPAD_UP | Teléfono / celular (↑) (`bike_phone`) | bike |
| W | R2 | Pedalear (`bike_pedal`) | bike |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| X | DPAD_LEFT | Cambiar hombro (`bike_shoulder`) | bike |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Avião/helicóptero (46 teclas)

| Tecla PC | Saída DualSense | Ação | Origem |
|---|---|---|---|
| 1 | SLOT_1 | Arma/mano 1 (tecla 1) (`weapon_slot1`) | both |
| 2 | SLOT_2 | Arma/mano 2 (tecla 2) (`weapon_slot2`) | both |
| 3 | SLOT_3 | Arma/mano 3 (tecla 3) (`weapon_slot3`) | both |
| 4 | SLOT_4 | Arma/mano 4 (tecla 4) (`weapon_slot4`) | both |
| 5 | SLOT_5 | Arma/mano 5 (tecla 5) (`weapon_slot5`) | both |
| 6 | SLOT_6 | Arma/mano 6 (tecla 6) (`weapon_slot6`) | both |
| 7 | SLOT_7 | Arma/mano 7 (tecla 7) (`weapon_slot7`) | both |
| 8 | SLOT_8 | Arma/mano 8 (tecla 8) (`weapon_slot8`) | both |
| A | SQUARE | Timón izquierda (`air_yaw_left`) | air |
| B | MODE_CYCLE | Cambiar modo vehículo (B) (`mode_air`) | air |
| BACKSPACE | CIRCLE | Atrás (teléfono/menú) (`back`) | both |
| C | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| CAPSLOCK | L3+R3 | Modo foco / habilidad especial (Caps) (`air_focus`) | air |
| D | CIRCLE | Timón derecha (`air_yaw_right`) | air |
| DOWN | LS_DOWN | Morro arriba (`air_pitch_up`) | air |
| E | DPAD_RIGHT | Interactuar / contramedidas (E) (`air_interact`) | air |
| ENTER | CROSS | Aceptar (teléfono/menú) (`accept`) | both |
| ESC | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| F | TRIANGLE | Subir/bajar vehículo △ (F) (`vehicle`) | both |
| G | L3 | Tren de aterrizaje (G) (`air_gear_key`) | air |
| I | HOLD_L1_R1 | Inventario / subopciones (I; Y alias) (`inventory`) | both |
| KP4 | LS_LEFT | Alabeo izquierda (`air_roll_left`) | air |
| KP5 | LS_DOWN | Morro arriba (`air_pitch_up`) | air |
| KP6 | LS_RIGHT | Alabeo derecha (`air_roll_right`) | air |
| KP8 | LS_UP | Morro abajo (`air_pitch_down`) | air |
| LBRACKET | DPAD_DOWN | Bajar suspensión / bajar ([) (`air_lower`) | air |
| LEFT | LS_LEFT | Alabeo izquierda (`air_roll_left`) | air |
| LSHIFT | L3 | Tren de aterrizaje (`air_gear`) | air |
| M | TOUCHPAD | Mapa (mantener M) (`map`) | both |
| MOUSE1 | R1 | Disparar arma del avión (`air_fire`) | air |
| MOUSE3 | R3 | Zoom / trayectoria de lanzamiento (`throw_path`) | both |
| MOUSE4 | R3 | Mirar atrás (C o Mouse4) (`look_back`) | both |
| MOUSE5 | CAMERA_MACRO | Cambiar cámara (Mouse5; V es amenazar) (`camera`) | both |
| P | OPTIONS | Pausa / opciones (Esc o P) (`pause`) | both |
| RBRACKET | DPAD_UP | Subir suspensión / subir (]) (`air_raise`) | air |
| RIGHT | LS_RIGHT | Alabeo derecha (`air_roll_right`) | air |
| S | L2 | Frenar / bajar (`air_brake`) | air |
| SPACE | R1 | Disparar arma del avión (`air_fire`) | air |
| TAB | L1 | Rueda de armas (mantener Tab) (`air_holster`) | air |
| UP | LS_UP | Morro abajo (`air_pitch_down`) | air |
| W | R2 | Acelerar / subir (`air_throttle`) | air |
| WHEEL_DOWN | WEAPON_PREV | Arma anterior (scroll ↓ sin apuntar) (`weapon_prev`) | both |
| WHEEL_UP | WEAPON_NEXT | Arma siguiente (scroll ↑ sin apuntar) (`weapon_next`) | both |
| X | DPAD_LEFT | Cambiar hombro (`air_shoulder`) | air |
| Y | HOLD_DPAD_DOWN | Subopciones / interacción (mantener Y) (`suboptions`) | both |
| Z | DPAD_DOWN | Objetivo / minimapa (`objective`) | both |

## Sem função explícita (não é tecla morta escondida)

- RMB em carro/moto/passageiro; W/A/S/D passageiro (NONE); E/H passageiro; B a pé; END com detecção automática ativa.
- Qualquer tecla fora das tabelas acima não tem ação neste perfil.
