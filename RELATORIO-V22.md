# Relatório v22 — LUNA KBM VI

KBM 0.40.0 · PKG Games 01.022.000 · Title PPSA51258 · Content ID UP9000-PPSA51258_00-PS5KBMBRIDGE0000.
Alvo: PS5 FW 14.23, GTA PPSA38500 v01.002.001. Mesmo SDK prospero-clang 23.1.8 da v21.
Nada foi escrito no PS5 e nada foi publicado no GitHub nesta entrega.

## Implementado

- Mouse/mira: preferência Report Protocol HID 16/12/8 bits com fallback Boot seguro; re-arm USB antes de callback/locks/UI/kernel_copyin; snapshot pesado fora do caminho quente; scroll de arma sem pausar raw nem descartar delta (só Tab físico roda); ADS imediato só com Mouse2 físico, T nunca ADS; poll adaptativo; fallback analógico linear deadzone=0/curve=0/smooth_ms=8 com carry fracionário; diagnóstico HID completo em /test e /api/test_state; telemetria somente leitura da cave. Nenhum offset/gate/comportamento da cave alterado.
- Baseline a cada abertura: raw_cm360_x10=250 (25,0 cm/360 no DPI informado), sens=16, analog_sat_cps=3000, ads_pct=100, filtros/bias/noise zerados, yratio=100; DPI informado persiste (indicador /hud+/test), preserva key.*, shift_mode, invert_y, idioma/tema/menu_hotkey e rampa. Limite físico: DPI interno do mouse pode não ser informado via HID — por isso o indicador.
- Checklist do jogo em /test, /hud e /api/hud_state: Default, Free Aim, Aim Assist 0, Shooting/Drive-By Off, Linear, Acceleration 0, Deadzone mínimo, Motion Blur 0, Camera Shake Off. Save do jogo não é editado.
- HUD/ícones: /hud dinâmico por contexto (foot/car/moto/bike/air/passenger/menu/F7), remaps ao vivo, aviso manual, checklist, PT-BR, sem CDN, SVG próprios clean-room; /api/hud_state completo; toast de contexto anti-spam; diagnostico-v22 Exp0–Exp3 (PiP, toast iconUri, SceShellUI, sonda somente leitura) como diagnóstico separado fail-closed.
- Inventário/veículo: RIGHT=dpad_right toque, G hold exclusivo; moto separada de bicicleta; passageiro W/S nunca R2/L2; rampa pedal configurável (160 ms aceleração, 110 ms freio, até 0), só motorista, legendas W=Acelerar/S=Frear; perfil 121 ações + 6 automáticas, zero colisão não intencional por camada.
- Sem regressão v21: dúvida=a pé, F só Triangle, END única exceção WASD com aviso/saídas, WASD a pé nunca gatilho, release-all+descartar mouse, scroll macro sem L2/R2 cancelada no menu, Shift 3 modos, detecção bruta/log.

## Testado no PC/VM

Suíte completa PASS (HID 169 checks 0 falhas, engine, GTA sim, config 59 perfis, USBFS re-arm, perfil v22); host server PASS; HTTP PASS (/hud, /api/hud_state, diagnóstico HID, telemetria, contextos, remap ao vivo, checklist, toast fail-closed); i18n 9×217 PASS; JS syntax OK; ASan/UBSan PASS; ELF PS5 PASS (3 warnings pré-existentes Ghostcontrol); launcher PASS contentVersion 01.022.000; staging/PKG/validação/checksums/launch-readiness/round-trip nos logs desta entrega; ZIP testzip e SHA256SUMS conferidos.

## Só o PS5 prova (não provado)

Instalação/abertura no 14.23, DualSense virtual, HID/polling/Report Protocol do mouse real, menu PS, detecção carro/moto/bicicleta/barco/heli/avião/passageiro, sensação de mira, .Lreuse_frame duplicando ou não, [rbx+0x30]/pós-hook, Free Aim removendo assistência residual, HUD/PiP na TV, toast com ícone, overlay SceShellUI e sonda de glifos. Ícone nativo dentro do GTA não está provado; /hud é contexto/PiP, não substituição do prompt do jogo.

## Gate1+2 (correções bloqueantes, evidência vídeo do Miguel)

Vídeo: câmera gira em alguns momentos e fica quase parada em outros com o mouse mexendo; GTA sens H/V 14, aceleração 0, curva Agressiva 4/4, assistência desligada — assinatura de raw caindo p/ analógico com curva agressiva.

- B1 aim_reason único separando menu_jogo/camera_idle/hook_stale/paused/dpad/calib/overlay/pointer/stick/wheel/unsupported/blocked (+ativa/aguardando/sem_gta6/hooks_desligados); banner PT-BR Mira 1:1 ATIVA/INATIVA-motivo no /hud e /test; toast só transição sustentada >1 s anti-spam 5 s; paused atualiza; log AIM-TRANSITION.
- B2 boxcar/dt real coberto, teste velocidade constante fases 125/250/500/1000 Hz ±5% PASS; sens=16/analog_sat=3000 baseline; checklist raw accel 0 × fallback accel máximo, Linear nunca Agressiva, sens H/V raw não usa × fallback máxima.
- B3 DPI informado persiste, forçado só raw_cm360=250, indicador DPI. B4 aviso Boot clip_127 (/test+API).
- Gate2 passageiro nunca persistido por classe (learn/load/save/bridge); /hud/test/ajustes sem tecla morta (RMB veículo/passageiro sem função explícita, RIGHT só onde existe, E buzina/H faróis, END ciclo completo); lay_5/6 + herdados moto nos binds/HUD/API; F10/F11 tabela única, abrir preserva camada manual com aviso, Shift+F10 ajuda. Mapa: menu_mode setas/WASD = D-pad real, →/D abre índice, teste M→mapa→→/D, legenda /hud.
- Ícones PC: inventário completo teclas/prompts por contexto em diagnostico-v22/INVENTARIO-TECLAS-PROMPTS.md; legenda /hud + inject só diagnóstico reversível (Exp1 reversão apaga PNG), sem prometer troca interna sem prova.
