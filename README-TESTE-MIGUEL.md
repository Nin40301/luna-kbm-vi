# Teste v22 — Miguel

## Antes
1. Backup do save do GTA. Offline/sem PSN. Primeiro teste fora do Autoloader.
2. Desbloqueio normal, um kstuff só, espere a prontidão/FPKG patch. Exclua a LUNA antiga em Jogos; não instale por cima.
3. Instale só este PKG: LUNA KBM VI / PPSA51258 / 01.022.000. Teclado/mouse USB ligados, DualSense físico ligado no início; abra a LUNA, siga /test, só desligue o DualSense quando mandar; Enter abre o GTA.

## Checklist dentro do GTA (uma vez)
Control Scheme Default; Targeting Free Aim; Aim Assist Strength 0; Shooting Assist Off; Drive-By Assist Off; Aim Response Curve **Linear (nunca Agressiva)**; Stick Deadzone mínimo sem drift; Motion Blur 0; Camera Shake Off. Aceleração/sensibilidade dependem do banner: **Mira 1:1 ATIVA** = Look/Aim Acceleration **0** e sensibilidade H/V não usa (25 cm/360 no DPI informado); **INATIVA** (analógico) = Acceleration **máximo** e sensibilidade H/V **máxima**. Para não trocar toda hora: Linear + aceleração máxima + sensibilidade máxima (a Mira 1:1 ignora os três). Vídeo de evidência: sens 14 + aceleração 0 + curva Agressiva 4/4 = analógico quase para no meio e gira na borda quando a Mira cai.

## Mira (a pé)
Círculos lentos/médios e diagonais rasas sem degrau; ida-e-volta de 20 cm devagar vs rápido voltando ao mesmo ponto; microajuste 1–2 mm responde; passar mira sobre NPC segurando RMB sem puxão; flick 180° e parar seco; scroll troca arma sem engolir movimento, scroll mirando dá zoom; T conversa sem ADS, R/V, Ctrl agacha, E/F só Triangle, Shift nos 3 modos. Sensibilidade já vem forçada 25,0 cm/360 no DPI informado (fica salvo; confira o indicador de DPI no /hud e /test e atualize se mudar o DPI no mouse). Confira o banner **Mira 1:1 ATIVA/INATIVA — motivo** no /hud: se cair, o motivo (menu/hook/pausa/etc.) aparece e vira toast só se sustentar >1 s. No mapa (M), **→ ou D abre o índice**.

## Diagnóstico HID (/test)
Fotografe/anote VID:PID, protocolo boot/report, bits X/Y, bInterval, polling Hz, gap p95, clip_127, max_batch e telemetria frame_hits/camtime. Exporte log de detecção/diagnóstico se algo falhar.

## HUD/ícones (Exp0–Exp3, menor risco primeiro)
Exp0: abra /hud no celular/PC ou PiP/fixar ao lado e confira contexto a pé/carro/moto/bike/avião/passageiro e remaps. Exp1 toast, Exp2 overlay SceShellUI e Exp3 sonda somente leitura só na ordem do diagnostico-v22, com backup, foto e desligamento/reboot de reversão; pare no primeiro crash/travamento.

## Veículo
Carro/moto: W/S com rampa de pedal, A/D, Espaço freio de mão, LMB=R1, RMB sem função, **E buzina, H faróis**. Bicicleta: W pedala, Shift forte, E campainha. Passageiro: W/S sem função, LMB atira, RMB sem função; passageiro nunca fica salvo por classe do carro. END cicla a pé→carro→moto→passageiro→bicicleta→avião; abrir ajustes (F10/F11 conforme o modo) não perde a camada manual; Shift+F10 mede zona morta. Barco/heli/avião: confira camada/classe no diagnóstico e anote valores. END manual só sem detecção, com aviso fixo; menu/desconexão volta a pé.

## Menu/desconexão e falha
Menu PS com W/mouse segurados: ao voltar nada pode ficar preso. Desconectar/reconectar teclado/mouse sai do manual e volta a pé. Se falhar: pare, não reinstale várias vezes; fotografe jogo + /test, exporte log de detecção e diagnóstico, anote situação/camada/modo/in_vehicle/classe e o que a tecla fez. Para jogar, volte à v21/v14 preservadas.
