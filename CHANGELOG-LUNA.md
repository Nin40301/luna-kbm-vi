# Changelog — LUNA KBM VI

## v32 — layers reais swim/parachute/boat/map + chords/tap-hold

- Natação (7), paraquedas (8), barco (9) e mapa (10) viram layers reais: tabelas `out_*` próprias, parsing EN/PT, ciclo END completo e B só-veículos (barco entra, natação nunca dirigindo), API/HUD/web com nome e contexto próprios. Barco herda veículo com override (Espaço sem freio de mão); swim/parachute/map herdam só `both` (sem tiro/reload a pé). Mapa manual = menu de verdade (WASD/setas D-pad, D/→ índice, scroll zoom, sem macro de arma).
- Perfil GTA6 171 ações + 6 automáticas = 177 (`KBM_MAX_ACTIONS` 192); barco aprendível por classe, swim/parachute/map nunca persistidos. Perfil custom antigo recebe as ações novas no merge; JSON custom com layers/aliases PT e round-trip.
- Chords Ctrl/Shift reais (tabelas + bitmask de layers, modificador silenciado): Ctrl+Tab/Shift+Tab arma, Ctrl+→/← rádio VIP, Ctrl+M mods, Shift+M freecam; sintaxe custom `"CTRL+TAB"`.
- Tap-vs-hold: G toque pulso × segurar parceiro, T veículo/barco toque × segurar falar, Alt toque esquivar × segurar trocar de personagem.
- Coleta E×F e gate de ícone intactos — ícone continua sem troca. PKG Jogos 01.032.000, KBM 0.50.0.

## v31 — compatibilidade Fase 0 + inventário de ações completo

- Matriz completa 3 titles × 5 versões como dados; firmware discreto (14.30 e outros fora da lista recusam — a faixa antiga aceitava); KNOWN só o combo exato provado PPSA38500 01.002.001 FW 14.23, outro FW vira compat só-coleta.
- Decisão v31 é a autoridade de `write_allowed`: compat/recusado/desconhecido nunca escrevem (caminho experimental de escrita removido); known só com chave de perfil completa (instalação/modelo/kstuff/elfldr) + evidências + renderer.
- Coleta E×F enxerga qualquer title da família só-leitura e grava o title real; hook de mira continua PPSA38500-only. Ambíguo (2 processos) recusa.
- Inventário action-first 112→161 ações, 16→18 contextos (natação, paraquedas novos; carro/barco/passageiro/telefone/mapa/aéreo completados); divergências tabela×perfil corrigidas (pedal R2, yaw quadrado/círculo, farol círculo, porta-malas D-pad esq. segurar). Cobertura medida na API.
- Coleta E×F intacta. PKG Jogos 01.031.000, KBM 0.49.0, imports idênticos aos da v30.

## v30 — interface TV-first + HID amplo

- MOUSE6–8 funcionam (engine lê 8 botões), roda horizontal vira WHEEL_LEFT/RIGHT bindável, teclas ABNT2/ISO/JIS/F13–F24/MUTE/VOL bindáveis por nome.
- bInterval correto por velocidade USB (HS log, FS/LS linear); velocidade desconhecida declarada, sem ms/Hz inventado. API expõe usb_speed/interval_us/nominal_hz.
- TV-first: safe-area 5%, corpo ≥20px, alvos ≥56px, foco anel 4px, contraste de borda ≥3:1, fonte 100/125/150% persistente, reduced-motion.
- Coleta E×F da v29 intacta. PKG Jogos 01.030.000, KBM 0.48.0.

## v29 — candidato por offset, retenção por boot, janela rotativa

- Chave do diferencial E×F é offset da base da imagem (sobrevive ao ASLR entre boots), descoberta pela união E∪F, `candidates_dropped` e export `schema_version:2`.
- Evicção de capturas preserva os dois boots; parcial `time_cap` é guardado sem contar rótulo; janela do scanner gira a cada rotação do wizard.
- Cobertura negativa por cena (N≥3 e M≥2 obrigatórios), persistência formato 2 (v1 aceito), trava ao concluir a coleta.
- PKG Jogos 01.029.000, imports idênticos aos da v28. Ícone real segue dependente da coleta no console.

## v28 — coleta/sombra E×F estável (persistência entre boots)

- Sessão de coleta E×F salva no console a cada captura aceita (`/data/ps5-control-hub/exf-session.bin`, hashes apenas, checksum+validação) e retomada automaticamente ao reabrir/reiniciar/reinstalar — a coleta de 2 boots deixa de apagar no reboot.
- Desfazer última captura (UI + API `undo`): cena errada não conta, coverage/boots recalculados, wizard repede a cena.
- Sombra só-log: contadores `would_show` E/F/keep por captura, sem desenhar nada e sem alterar input; sem tupla provada, keep/button_only.
- API de ícones mostra a sessão real (coverage/cena/resumed/persisted/sombra), não defaults fixos.
- Nenhum import novo no payload (conjunto idêntico ao da v27). PKG Jogos 01.028.000. Ícone real segue bloqueado até coleta+sombra provadas (v29/v30).

## v27 — zoom/ADS medido, uma fonte de escala, sensibilidades persistidas

- Zoom do jogo medido (`[rbx+0x30]/[rbx+0x34]`, amostrado a 16 ms) é a única escala de zoom: `escala = zoom × preferência/100`. ADS/scope desacelera na tela como PC; cave intacta, escala no produtor por eixo.
- Gates com fallback declarado (faixa 0,010–2,000, frescor ≤250 ms, eixos ≤4×): fora deles vale o comportamento v26 e o log `CAMERA-ZOOM 5s` nomeia o motivo. Look lock (zero sustentado fresco) soma nada e conta o descartado.
- Sensibilidades separadas persistidas: hip cm/360, ADS %, scope % (novo), veículo % (novo), Y %. Migração única reseta ao baseline v26; depois o ajuste fica. Filtros e fallback analógico seguem forçados.
- API/UI/HUD: zoom, escala efetiva, contexto, fonte e motivo de fallback; sliders scope/veículo.
- Não é a v100: ícone dentro do jogo continua sem troca (gate v25 intacto). PKG Jogos 01.027.000, KBM 0.45.0. Nada escrito no PS5.

## v26 — câmera livre P0 (histerese raw, um dono, log de entrega)

- Histerese: hook silencioso ≤250 ms mantém o mouse na câmera (nunca entrega ao analógico), até 500 ms com o mouse mexendo; menu/idle só depois disso. Sinal explícito (overlay/roda Tab/pointer/F7/pausa/calib/dpad) cai na hora, sempre com motivo nomeado.
- Um acumulador atômico dx/dy (milli-counts, par nunca rasgado), um dono por report sob o mesmo lock: câmera XOR ring analógico. Ring limpo ao adquirir/cair e a cada tick com raw ativo — sem replay. Pendente >250 ms ao drenar é descartado e contado (sem salto pós-menu); queda/aquisição descartam pendente contado.
- Produtor barato: report só acumula; injector drena/flusha a cada tick com hook fresco (sem syscall por report). Telemetria frame_hits a 16 ms (idade do hook medida, não estimada pelo poll de 150 ms).
- Log `CAMERA-RAW 5s`: reports por dono, frames, holes, delivered/max_delta, dropped_stale/transition, clip127, acquires/holds, pending, gap p50/p95, quedas por motivo. API: `camera_state`/`camera_reason`.
- Não é a v100: ícone dentro do jogo continua sem troca (gate v25 intacto); zoom/ADS da cave é o P1 seguinte. PKG Jogos 01.026.000, KBM 0.44.0. Nada escrito no PS5.

## v25 — toggle ícones reais + perfis (padrão seguro OFF)

- Toggle persistente Ícones reais ON/OFF (default OFF): UI F10/F11, API `/api/prompt_icons_toggle` + `/api/global`, Ctrl+Alt+I no jogo; OFF = kill switch/rollback imediato (3 níveis drenar→restaurar→verificar com journal).
- Perfis extensíveis title/versão/firmware: conhecido PPSA38500/01.002.001; compat PPSA38500+PPSA01547/01.003.001 (coleta; experimental só assinatura única+bytes esperados+backup+kill+stack+gravável); resto recusado; desconhecido nunca escreve. Chave fw×title×versão×kstuff×elfldr.
- Triângulo→F arma só com gate completo; sem renderer/sinal/assinatura provados, estado `collect`/`armed` sem escrever. Pesquisas TrueKeys/larp/runtimes/GFx/PS5 incorporadas como arquitetura/gates, sem offsets/DLL/fontes vazadas.
- PKG Jogos 01.025.000, KBM 0.43.0. Nada escrito no PS5.

## v23 — ícones de verdade, não legendas

- Módulo `kbm_prompt_icons`: gate fail-closed um-prompt-por-vez triângulo→F, E, Espaço, R, Tab, D-pad; coleta automática title/versão/FW/sinal/assinatura; overlay/native só com evidência do console.
- Config `prompt_icons_mode/stage` (default collect/triângulo-F), API `/api/prompt_icons_state`, assets originais `assets/icons-v23/`, testes host.
- PKG Games 01.023.000, KBM 0.41.0. Nada vazado/pirata/assets Rockstar; nada escrito no PS5.

## v22 gate1+2 — correções bloqueantes (evidência: vídeo do Miguel)

- Vídeo: câmera gira em alguns momentos e fica quase parada em outros com o mouse mexendo; settings do GTA sensibilidade visão/mira H/V 14, aceleração 0, curva Agressiva 4/4, assistência desligada. Leitura: Mira 1:1 caindo para o analógico (ou analógico o tempo todo) com curva agressiva = quase nada no meio, giro na borda. Correção em três frentes: indicador de motivo, estimador analógico e checklist dividido.
- B1 `aim_reason` único (`ativa/menu_jogo/camera_idle/hook_stale/paused/dpad/calib/overlay/pointer/stick/wheel/unsupported/blocked/...`) em API/runtime, banner PT-BR no `/hud` e `/test` ("Mira 1:1 ATIVA/INATIVA — motivo"), toast só em transição sustentada >1 s (anti-spam 5 s), log `AIM-TRANSITION`, `paused` atualizando mesmo pausado. `menu_jogo` (tempo do jogo congelado) ≠ `hook_stale` (jogo rodando, hits parados) ≠ `camera_idle`.
- B2 estimador analógico boxcar com dt real coberto: velocidade constante igual em 125/250/500/1000 Hz e qualquer fase (teste ±5%); baseline forçado sens=16, analog_sat_cps=3000. Checklist: aceleração raw 0 × fallback máximo, curva Linear (nunca Agressiva), sensibilidade H/V raw não usa × fallback máxima.
- B3 DPI informado persiste (indicador no `/hud`/`/test`); forçado só raw_cm360=250 (25,0 cm/360 no DPI informado). B4 aviso Boot clip_127 no `/test`/API.
- Gate2: passageiro nunca persistido por classe; sem tecla morta no `/hud`/`/test`/ajustes (RMB veículo/passageiro sem função explícita, RIGHT só a pé/mapa/ar, E buzina/H faróis separados, END ciclo completo a pé→carro→moto→passageiro→bicicleta→avião); binds lay_5/lay_6 nos ajustes com herdados da moto; F10/F11 tabela única por modo, abrir ajustes preserva camada manual (com aviso), Shift+F10 ajuda/zona morta. Mapa: em `menu_mode` setas/WASD enviam D-pad real — **→ ou D abre o índice** — sem quebrar WASD de gameplay (teste M→mapa→→/D).
- Ícones PC/inventário: `diagnostico-v22/INVENTARIO-TECLAS-PROMPTS.md` com todas as teclas por contexto (herança resolvida); legenda `/hud` segunda tela/PiP, inject só diagnóstico reversível Exp0–Exp3 (Exp1 reversão inclui apagar o PNG), sem prometer troca interna sem prova.
- PKG Games 01.022.000 rebuildado; nada escrito no PS5, nada no GitHub nesta tarefa.

## v21 — detecção sem F, END manual, diagnóstico bruto, cm/360 e Shift 3 modos (v14/v20 preservadas)

- Detecção automática só leitura via DMAP (`inveh` + classe/vtable); dúvida = a pé; F só TRIANGLE; F rescue removido. END manual cicla a pé/carro/moto/avião sem detecção confiável e é a única exceção WASD→R2/L2, com aviso fixo em `/test` e saída automática para a pé em overlay/menu PS, desconexão, contexto/título e retorno da detecção. Diagnóstico em `/test` com `in_vehicle` bruto, classe RVA hex, camada, modo, idade da leitura e exportação de log; barco/heli/passageiro não provados pelo código.
- WASD a pé/desconhecido/overlay nunca L1/L2/R1/R2; saída travada no toque ao mudar contexto. Menu PS/contexto/desconexão soltam tudo e descartam mouse acumulado; foco `fa==0`/inválido não trava overlay.
- E TRIANGLE puro; T=L2 sem ADS; R/V=SQUARE; Ctrl=CIRCLE; scroll sem mirar troca arma por macro L1/D-pad sem L2/R2, menu cancela macro/fila, scroll mirando zoom; RMB veículo sem pulso L1, LMB veículo=R1, avião A/D guinada SQUARE/CIRCLE; perfil GTA6 121→102 ações.
- DPI 100..32000, raw cm/360 x10 persistido com migração, ADS só RMB físico; raw sem filtros no caminho direto; HID int32/Boot correto; analógico de reserva sem saturação imediata e saturação configurável; Shift segurar/clique/duplo clique sem corte de 100 ms.
- Mesmo SDK/compilador da v20; PKG Games 01.021.000, KBM 0.39.0. Nada escrito no PS5, nada publicado no GitHub, framegen fora, sem vídeo e sem glifos no jogo.

## v20 — estudo GTA V, gate 3 agentes, combate/E/scroll (v18 preservada; v19 interna)

- Bugs Miguel: W atirava/RMB roda/LMB cover = layer veículo a pé; rifle L1 E não pegava/W travava. Correções: game_on_foot_rescue, E sequencial L1→△→✕ latch, touchpad só M, T Talk L2, Shift clique L3 sem Cross, RMB veículo pulso L1/drive-by, scroll contextual GTA V, setas D-pad, Mouse5/Y/I/U experimentais segurando 300 ms, migração v20.
- Gate sequencial Agente1→2→3 com loops até aprovação final.
- Testes host/HTTP/i18n 9×202/ASan; PKG Games 01.020.000 validado/round-trip na VM. Nada escrito no PS5; framegen fora; HUD sem inject.

## v18 — semântica de interação E△/T Talk/M mapa, R recarregar, V ameaçar, Shift correr (v17 preservada)

- **Feedback:** Miguel notou triângulo = E pegar itens (confundiu com X), sugeriu T = Talk; quadrado ameaça em assalto estava junto do R; Shift não corria.
- **Mapa final:** E = △ interagir/pegar item (segurar E 650 ms = social touchpad, soltando o △ para não entrar no carro cumprimentando), F = △ só veículo, T = Talk/conversar/cumprimentar (touchpad a pé; segurar T no carro = porta-malas), M = mapa (segurar), Enter = ✕ confirmar menus, Espaço = ✕ pular, R = □ recarregar, V = □ ameaçar/golpe (S+V armlock), Caps = foco a pé/carro, V = foco moto/avião. R/V e E/F compartilham botão do DualSense: quem decide é o contexto do jogo, legenda sem prometer o contrário.
- **Shift correr:** segurar Shift (esq./dir.) + WASD = L3 + pulsos de ✕ 90 ms ligado/desligado (seguro se o jogo pedir apertar X repetido para correr/sprint); Shift parado não pula; soltar Shift ou direção para na hora e volta a andar; diagonais incluídas; stamina é do jogo. Caps não é caminho único de sprint.
- **Migração:** flag `luna_v18_migrated` one-shot só para defaults antigos conhecidos (foco V→Caps, melee R→V, porta-malas T both→só veículo, E Cross→△, run L3→L3+pulsos); remapeamento deliberado preservado; ações novas `talk`/`reload`/`veh_focus`/`bike_focus`/`air_focus` entram no perfil antigo.
- **Legenda/i18n:** tela com △E, T Talk, M mapa, □R, □V em 9 idiomas (202 chaves), remapeamento rápido com Talk/Recarregar/Ameaçar, OUTNAMES com HOLD_SOCIAL/RUN_PULSE.
- **PKG v18:** `entrega/v18/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `8e185090e6c085e2e493111af20ea373ba6082b61516ce71dc6824ba29db92b3`, ELF SHA-256 `8da58136d1471294efac8c278072d7586f934980c106e370d638f27729f1fd14`, Games 01.018.000. Suíte host/HTTP/i18n 9×202/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v17 — vetor contínuo do mouse X/Y, seta para qualquer ângulo, NPC E interagir/pegar, M mapa/cumprimentar (v16 preservada)

- **Causa “sem meio-termo X/Y”:** anti-jitter decidia X e Y separados e Y-stabilize 35% apagava Y minúsculo com X dominante (ex.: (10,1) virava quase cardinal; (2,1) distorcia 2:1 para ~5,7:1); HID 16-bit clamp por eixo ((300,200)→(127,127)); Mira 1:1 truncava milli-counts para int8 com carry por eixo; pointer truncava por eixo; mouse→D-pad zerava o eixo menor; tela de teste só acendia setas cardinais por sinal de `last_dx/dy`, sem decay.
- **Correção vetorial:** anti-jitter com um ganho escalar para X+Y (ângulo preservado; flick/diagonal exatos; microvetor com carry vetorial; reversão atenua o vetor inteiro); Y-stabilize adaptativo/deferido (diagonal rasa sustentada não perde Y; flick mantém ângulo); HID clamp vetorial ((300,200)→(127,84)+carry exato); Mira 1:1 recebe milli-counts direto (`gta6_feed_milli`); pointer radial com carry; D-pad diagonal emite os dois eixos; carry analógico com truncamento de sinal estável e saturação sem linger.
- **Tela:** mira SVG com seta/ponto contínuo, rastro, ângulo (0° cima, 90° direita) e magnitude counts/s; backend agrega vetor bruto em janela de 120 ms (`vector_x_milli/vector_y_milli/vector_seq`), decai ao centro ao parar. Teste visual: mover em círculo/diagonal e ver a seta acompanhar suave, sem pular só para cima/lado.
- **NPC/layer (vídeo “CUMPRIMENTAR X”/HEATHER):** E = Cross interagir/pegar item a pé (segurar E = alias social touchpad; reparo de config antiga incluído), M = mapa/touchpad e cumprimentar, legenda em 9 idiomas; pickup nunca no M. Layer estável: entrada em veículo exige flag estável por 300 ms, saída a pé imediata, overlay com detecção desconhecida e detecção perdida voltam para a pé (nunca restauram veículo às cegas), diagnóstico `layer_reason`/`layer_seq` na tela/API/log. RMB mirar não sequestra WASD; sequência andar→mirar→soltar→E→M→andar testada.
- **PKG v17:** `entrega/v17/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `36382da99eba488f903ec1e3ce4df52841032c80ead3520638d01661fdfbaa56`, ELF SHA-256 `4f27b56a54ea3da2e00f09978314cf61d63a866a84e264675350906458e604c0`, Games 01.017.000. Suíte host/HTTP/i18n 9×198/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v16 — auditoria completa de inputs: S nunca L2 a pé, mapa PC GTA expandido (v15 preservada)

- **Causa do relato v14:** W errado + S=L2/conversa + A/D certos = layer de veículo ativa a pé (W=R2, S=L2 substituem movimento; A/D seguem direção), por manual F/B dessincronizado sem detecção, overlay restaurando layer salva e/ou config antiga roubando o S. Engine sem inversão: W ly=1, S ly=255, A lx=1, D lx=255, diagonais 90.
- **Layer/config:** overlay reavalia detecção; auto→manual e variante sem hook notificam modo manual F/B; F com detecção presa resgata para a pé em 1,8 s sem aprender classe; reparo/migração one-shot de config antiga (S roubado, zoom no scroll, C olhar-atrás→agachar, notify, merge custom antigo) preservando remapeamento legítimo (ESDF com troca); bind em sessão não rouba movimento; F/B nos ajustes não alternam layer; migração de pasta retomável.
- **Mapa:** perfil GTA6 expandido (108 ações + 6 automáticas): E interagir/agarrar, Ctrl/C agachar, Shift correr, Alt esquiva, Tab segurado roda em todos os layers, scroll arma anterior/seguinte por macro L1+D-pad com fila/delta, números 1–8 slots + 9 mão, zoom `[ ]`, rádio vírgula/ponto + segurar `/` desligar, T/Y segurar subopções/porta-malas, `[ ]` baixar/levantar, luta WASD+R com S+R armlock. Mapa/pause: scroll navega, sem macro de arma.
- **Tela/API:** bússola WASD com seta, layer/perfil/vetor efetivo e aviso de reparo em `/api/test_state`; legenda de prompts corrigida; i18n 9×191.
- **Pesquisa/QA:** sensação nativa Warzone/Fortnite + GTA V PC em `evolucao/PESQUISA-NATIVA-V16.md` (fontes secundárias marcadas; fronteira anti-vazado/pirata registrada); três revisores independentes + QA final antes de empacotar, achados altos corrigidos.
- **PKG v16:** `entrega/v16/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `26d31a749f490c6720ad48395ee7b0daf1db5736fb6c2c32391c3bbb36e4e10b`, Games 01.016.000. Suíte host/HTTP/i18n/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v15 — retorno do menu PS, F10/F11 toggle e precisão do mouse (v14 preservada)

- **Teste real v14:** primeira entrada no GTA 100% no 14.23; bugs ao voltar do menu PlayStation, mouse USB sem sinal, F11 reabrindo ajustes/roubando foco, sensibilidade lenta e eixos imprecisos.
- **Menu PS ↔ GTA:** máquina de estados testável reconcilia foco, PS/Windows, Enter/clique no card e câmera viva; overlay `ps_menu` não fica preso quando a API de foco está stale.
- **Mouse USB:** contadores por geração de take; worker do teclado não apaga atividade do mouse nem dispara retake falso.
- **Ajustes:** F10 abre, F10/F11 de novo fecha com debounce e devolve controle ao jogo; Ctrl+Alt+M e M 3× alternam; Shift+F10 mede zona morta; F12 não é menu.
- **Mira:** analógico 16 × Mira 1:1 8 separados, migração segura de `sens=8`, presets Suave/Normal/Rápida/Extrema, DPI/cm360, indicador Mira 1:1 × Analógico com motivo, hotkeys no caminho ativo com repetição. Analógico radial em milli-stick com carry fracionário; GTA smooth 12 ms/deadzone 14/curva 40 no fallback.
- **Anti-oscilação:** filtro leve padrão/Forte opcional sem atraso de flick, carry milli-count nos dois caminhos, deadband adaptativo, estabilização Y, diagnóstico de oscilação/ruído e calibração guiada de centro/ruído em 3 s.
- **PKG v15:** `entrega/v15/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.670.516 bytes, SHA-256 `5928f01e4c26e893fbe8f43a430d4238329ad92bb293068202d73099bfebc22c`, Games 01.015.000. i18n 9×180, JS, ASan/UBSan, suíte host/HTTP, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v14 — categoria Games: abertura offline sem sessão PSN (v13 preservada)

- **Teste real da v13 no PS5 14.23:** instalou e o ícone apareceu na aba **Mídia**, mas ao abrir o PS5 pediu **“Inicie uma sessão para usar os recursos online”**. Miguel voltou sem logar; instalação OK, abertura bloqueada antes do código rodar.
- **Causa:** param de Media (`applicationCategoryType=65536`, badge 2, sem `gameIntent`) com contêiner content type `0x20` de jogo — combinação inconsistente. Media espera contêiner `0x26` e a Sony trata mídia/entretenimento como recurso com internet + PSN.
- **Correção:** Games (`applicationCategoryType=0`, `contentBadgeType=1`, `gameIntent.permittedIntents=[launchActivity]`), `contentVersion` 01.014.000, mesmo title/content ID, payload/launcher/ícone da v13. Validador de staging agora rejeita categoria Media/badge errado/sem `launchActivity`.
- **PKG v14 gerado/validado na VM:** `entrega/v14/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `899f4704602688ac0f9b8c125a83dbc39b7552add744ff6983444dc30e491b33`. Validator/checksums/reader/launch-readiness aceitos, contêiner `0x20` coerente com Games; round-trip com payload/icon byte a byte, param extraído categoria 0/badge 1/01.014.000/`launchActivity` (builder normaliza DRM free→standard e versões 0→0x0200...). Suíte host/HTTP/i18n/JS passando.
- **Reteste:** excluir a v13 antes (categoria pode ficar cacheada; update por cima pode não re-registrar), instalar a v14, procurar em **Jogos** e abrir sem logar. Detalhe/fontes em `evolucao/ERRO-ABERTURA-PSN-MIDIA.md`. Nada escrito no PS5 pela VM.

## v13 — revisão independente v11: segurança, UX guiada, HID/F8 e launcher (v11/v12 preservadas)

- **PKG v13 gerado/validado na VM:** `entrega/v13/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `27c8f9214df4de92de062fac01cf41e6c36a20160c578bcffd3abe3ccc7ecc4e`, `contentVersion` 01.013.000; ELF v13 SHA-256 `b3db9767768675a7beeeb72ce890af54df2eeaa06f03a9469286e5f0ef7a45cf`. Validator/checksums/reader/launch-readiness aceitos; round-trip com `luna-kbm.payload` e `icon0.png` byte a byte e `icon0.dds` presente. V1–v12 preservadas; nada escrito no PS5. Achados/correções/backlog em `evolucao/REVISAO-INDEPENDENTE-V11.md`.
- **Segurança:** gearscan (página/start/stop/download) e `/api/test_state` exigem token de sessão; diagnóstico fail-closed em overflow/redação; request parcial não executa; corpo POST com deadline absoluto; backup de config com tamanho verificado; confirmação de físico desligado expira em 10 min; watchdog anti-presa notifica uma vez com stream silencioso.
- **UX guiada:** bloqueios de launch (outro título, title inválido, input stale) aparecem antes do passo de desligar o físico; barra de ações/aviso sticky; instrução de desligar o DualSense na tela em 9 idiomas (i18n 9×164) e no README-TESTE; Iniciar não ativa o virtual antes da prova; foto como diagnóstico primário; preview v11 rotulado ilustração.
- **HID/F8:** F8 ativa só com mouse provado e fresco, senão retake; latch anti-redisparo com F8 segurado; decode parcial/combinado mantém a metade boa (130 checks); `req_len` limitado a dois pacotes.
- **Launcher:** timeouts send/recv, handshake de identidade `/api/ping`, `LUNA-E05` para 8099 sem identidade/tela que não fecha, mensagens distintas e lembrete único em vez de loop mudo.
- **Processo:** staging raiz canônico sincronizado (5 arquivos, sem manifesto dentro); entrega v13 com PKG em destaque e pasta `PPSA51258` em `nao-instalar-junto/`.
- **Testes:** i18n/JS, suíte host completa, HTTP com negativos sem token, ASan/UBSan (guided/hidcompat/luna), payload/launcher rebuildados. Backlog documentado: i18n completo dos ajustes/backend, abrir todas as interfaces HID, backup transacional, auth netin, validação PKG independente. Ainda **não testado no PS5 14.23**.

## v12 — matriz kstuff + diagnóstico de loader (v11 preservada)

- **PKG v12 gerado/validado na VM:** `entrega/v12/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `bf01111239d7b53c449812683c573645cfd5410feb27d93223eaeb20384a8a85`, `contentVersion` 01.012.000. Validator/checksums/reader/launch-readiness aceitos; round-trip com `luna-kbm.payload` e `icon0.png` byte a byte iguais ao staging e `icon0.dds` presente. V1–v11 preservadas; nada escrito no PS5.
- **Veredito de compatibilidade:** o PKG não é agnóstico de qualquer stack; depende do contrato kstuff FPKG/FSELF fake-signed + imagem marcada + licença de teste. Dentro dessa família é, em tese, agnóstico da variante: ElKerninoStuff 0.1.x 14.xx e kstuff-ng v1.06 `kstuff-14xx.elf` são os candidatos reais em 14.23. kstuff-ng v1.05 e kstuff-lite não cobrem FPKG 14.xx. Matriz em `evolucao/MATRIZ-KSTUFF-COMPATIBILIDADE.md`.
- **Launcher:** aguarda elfldr em 9021 por até ~15 s com uma notificação só; códigos estáveis `LUNA-E01` payload ausente, `LUNA-E02` elfldr não responde, `LUNA-E03` falha de envio, `LUNA-E04` payload enviado mas tela não subiu. Se o ícone nem abre, a falha é antes do launcher (kstuff ausente/não pronto/arquivo errado/HEN sem FPKG) e se diferencia por foto/checklist.
- **Diagnóstico:** categoria autoteste `kstuff` (9 idiomas, i18n 9×161), compatibilidade exporta `pkg_contract`, `readiness_message`, `loader_port` e `technical_fallback`; tela mostra contrato/porta/mensagem de prontidão. Pasta/ELF seguem plano B técnico, não caminho principal.
- **Testes:** i18n/JS, suíte host completa, HTTP, payload ELF v12 e launcher rebuildados. Ainda **não testado no PS5 14.23**; Rest Mode e GTA VI em 14.23 seguem com relatos/pendências nas fontes primárias.

## v11 — PKG instalável gerado/validado na VM + tema roxo/rosa compacto

- **PKG único gerado:** `entrega/v11/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.942 bytes, SHA-256 `ad4354834ef960f047776e33bf2286ce09c2a26adca80e55af97f0143c5d09a1`, `contentVersion` 01.011.000, title `PPSA51258`.
- Builder: LibProsperoPKG SvenGDK commit `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`, GPL-3.0-or-later, compilado/executado na VM com .NET SDK 10.0.116 após autorização específica de Miguel; wrapper próprio `tools-pkg/LunaPkgTool/` (build/validate/extract, warnings como falha).
- Validação VM: staging estrutural OK; launch-readiness fonte/pacote OK; validator e checksums aceitos; reader FullDebug, 15 entradas CNT, imagem plain/fake-signed; extração de 14 arquivos com payload e icon0.png byte a byte iguais, `icon0.dds` presente; `param.json` normalizado pelo builder (`applicationDrmType` free→standard, versões de sistema/SDK 0→0x0200...), registrado no round-trip.
- UI funcional/clara sem atrasar o PKG: tema padrão LUNA roxo/rosa alinhado ao ícone, personalização azul/verde/vermelho/alto contraste, idioma+tema em menu compacto mostrando valor atual, dropdowns nos ajustes, persistência, foco visível e preview `assets/luna-kbm-vi-preview-interface-v11.png`. Backlog de refinamento pós-teste em `evolucao/UI-BACKLOG-POS-TESTE.md`.
- Testes: i18n 9 idiomas × 160 chaves + overflow/temas, JS inline, suíte host completa, HTTP, payload ELF v11 e launcher rebuildados.
- **Pronto para o teste único do Miguel**, com prova final ainda no PS5 14.23 dele. Risco: kstuff FPKG 14.xx exato desconhecido; sem ele o PKG pode instalar e não abrir. Nada foi escrito no PS5.

## v10 — staging PKG pronto, builder aguardando confirmação específica

- Staging de PKG v10 em `entrega/v10/pkg-staging/`: somente `eboot.bin`, `luna-kbm.payload`, `sce_module/libc.prx`, `sce_sys/icon0.png` e `sce_sys/param.json`; manifesto fora do staging para não entrar no pacote.
- `contentVersion` 01.010.000, title ID `PPSA51258`, content ID `UP9000-PPSA51258_00-PS5KBMBRIDGE0000`; payload residente continua `luna-kbm.payload` para não ser fake-signed por engano e confere byte a byte com o ELF v9.
- LibProsperoPKG auditado em texto: SvenGDK, commit `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`, GPL-3.0-or-later, .NET 10, pacotes para kstuff-ng com fake-sign/imagem fake/licença de teste.
- **`.pkg` ainda não gerado**: a compilação/execução do builder foi interrompida por checagem de risco de execução do ambiente. Próximo passo é confirmação específica para compilar/executar esse código pinado na VM, gerar `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg` e validar round-trip/hash/payload.
- Roteiro curto do Miguel e checklist de kstuff/FPKG em `entrega/v10/README-TESTE-MIGUEL.md` e `entrega/v10/CHECKLIST-KSTUFF.md`. Nada escrito no PS5.

## v9 — triple touchpad/M, padrão PC e plano de inject seguro

- Menu sobre o jogo por gesto do Miguel: **touchpad/M três vezes rápido** abre a tela LUNA de sensibilidade, mapeamento, teste e configurações sem fechar o GTA. Detector puro host-testado: 3 toques em até 0,9 s, gaps até 0,45 s; segurar/devagar não dispara; terceiro toque é suprimido do jogo para não alternar o mapa de novo.
- `menu_hotkey` configurável: `all` é o padrão novo (triple touchpad/M + F11 + Ctrl+Alt+M), além de `triple_touchpad`, `both`, `f11` e `ctrl_alt_m`, com seletor multilíngue na tela `/test`, persistência INI/API e testes HTTP.
- Padrão PC documentado e conferido no perfil: WASD andar, Shift correr, F entrar/sair do carro, E interagir/pegar item, Tab segurado roda/equipamento, M mapa/touchpad.
- Pesquisa/plano de inject de prompts em `evolucao/PROMPTS-INJECT-OVERLAY-2026-12-28.md`: só por title/versão, assinatura antes de escrever, sem sobrescrever arquivos originais, um prompt por vez e fallback para legenda LUNA. Overlay nativo continua não provado; entrega é menu por hotkey/browser/notificação + ajustes ao vivo.
- Fronteira registrada: nenhum build/código/assets vazado ou pirata de GTA foi baixado, usado ou redistribuído; só fontes públicas legítimas, documentação, repositórios licenciados e comportamento observável.
- `contentVersion` 01.009.000. Continua sem `.pkg` final e sem prova no PS5 14.23; Miguel só testa com PKG.

## v8 — plug-and-play multilíngue, autoteste e staging PKG

- Tela `/test` refinada TV-first: botão Iniciar, status de dispositivos, passos numerados, autoteste por categoria (instalação/dispositivo/virtual/launch/versão GTA), compatibilidade, sliders de sensibilidade/ADS/Y, seletor de atalho do menu e remapeamento rápido visual.
- Idiomas da tela plug-and-play: pt-BR, en, es, ru, fr, de, it, ja e zh, com seletor visível, detecção inicial, persistência local/config e fallback; teste de paridade 9 idiomas × 152 chaves e guarda de overflow de rótulos curtos. Ajustes ganham núcleo traduzido e botões para os mesmos idiomas, com fallback seguro.
- Backend `/api/test_state`: autoteste em 6 etapas, compatibilidade firmware/title/versão, raw aim só com par provado `PPSA38500` + `01.002.001`, fallback KBM sem hook em versão desconhecida, framegen sempre desligado e estado do menu/perfil.
- Menu verificável na VM: F11 e/ou Ctrl+Alt+M configurável, ajustes ao vivo Ctrl+Alt+setas/PageUp/PageDown para sensibilidade/ADS/Y com clamp e notificação, sem inventar overlay in-game nem chord L1+touchpad sem prova.
- Legenda de prompts corrigida contra `data/profiles/gta6.json`; HUD dentro do jogo continua sem sobrescrever arquivos e sem promessa por versão.
- Staging PKG: payload residente renomeado para `luna-kbm.payload` para builders fPKG não fake-signarem o ELF; app sem cópia duplicada; `contentVersion` 01.008.000; validador estrutural `tools/validate_pkg_staging.py` com manifesto/hash.
- Licenças/origem: `NOTICE`, `THIRD_PARTY_LICENSES.md` e checklist de GitHub; ideias estudadas e reimplementadas, GPL/créditos preservados, LPZ/Sony/Rockstar fora.
- **Ainda sem `.pkg` final e sem prova no PS5 14.23.** Miguel só testa com PKG; pasta/ELF/ZIP são desenvolvimento. Bloqueios para o PKG: builder auditado pinado/build local autorizado e variante exata do kstuff FPKG 14.xx do console.

## v7 — abertura automática do GTA e fluxo plug-and-play numerado

- Máquina de estados de lançamento no backend: `idle → launching → confirming → launched` ou `manual_fallback/blocked`, com exatamente-uma-vez, geração anti-TOCTOU, deadline de 45 s, confirmação pelo título rodando e retry limitado/logado.
- Gates antes de lançar: teclado+mouse validados e frescos, DualSense virtual ativo, físico desligado confirmado por Enter em borda de subida, title ID `PPSA#####` válido, nenhum outro big app aberto e físico conhecido não ligado. Enter segurado desde o teste não confirma; duplo Enter/clique não duplica launch.
- Formas de chamada pesquisadas sem inventar layout: primeira tentativa `argv={NULL}`, `param=NULL`; erro genérico pode tentar contexto de 32 bytes só com `structsize=32`; `rc>0` e `rc==0` só viram sucesso após `current_title == selected_title`; slot busy `0x80940033` tem retry limitado; erros sem retry caem para fallback após janela curta.
- Fallback manual imediato sem travar e sem perder teclado/mouse, com instrução WASD/setas + Z/X + Enter.
- UI `/test` plug-and-play: passos numerados 1–6, status de dispositivos conectados, sinal recente, físico conhecido/ligado, tentativa/rc do launch, estados launching/confirming/blocked/manual_fallback/launched e legenda visual de prompts.
- Ativação guiada: quando teclado+mouse ficam verdes no teste, a LUNA solicita o DualSense virtual mesmo se uma configuração antiga tinha auto-activate desligado, respeitando diagnóstico/standby/pausa.
- `/api/test_state` expõe objeto `launch` redigido (estado, tentativas, modo de parâmetro, rc hex, app_id, deadlines relativos), físico conhecido/contagem e frescor dos gates; sem token e sem log de keystrokes.
- Framegen continua desligado/não integrado e fora do caminho crítico.
- Testes host/HTTP simulados: sucesso, erro, timeout, slot busy, símbolo ausente, title inválido, gates incompletos, stale, físico ligado, outro título, já rodando, duplo Enter/launch e fallback.
- Continua **não provado no PS5 14.23**: a prova final é o teste único do Miguel com o pacote automático.

## v1 — tela guiada, F8 e fluxo seguro

- Nome oficial: **LUNA KBM VI**, subtítulo **“Teclado & Mouse para GTA VI”**.
- Nova tela `/test` em português, tela cheia para TV, uma instrução por vez.
- Teclado virtual grande: tecla pressionada acende; validada fica verde com check.
- Painel do mouse: movimento X/Y, clique esquerdo/direito e roda.
- Checklist Hub/USB/teclado/mouse/DualSense virtual/DualSense físico/GTA/framegen.
- `/api/test_state` somente em memória, sem gravar keystrokes em log/disco.
- Comandos sensíveis do teste protegidos por token de sessão.
- Correção do bug do F8: mouse silencioso sem ativação agora dispara recuperação limitada com backoff, em vez de não fazer nada.
- Watchdog de mouse silencioso mais rápido e com recuperação automática limitada.
- Fluxo seguro: só pede desligar o DualSense físico depois de teclado, mouse e virtual provados; confirmação por Enter.
- Seletor de title ID do GTA VI com opções conhecidas e manual validado `PPSA#####`.
- Abertura automática atrás de flag desligada por padrão; fallback manual visível sem travar.
- Framegen apenas status desligado/não integrado; não bloqueia o jogo.
- Launcher abre `/test`, detecta Hub já rodando e não duplica.
- Ícone original simples da LUNA; créditos/licenças das bases preservados.

## v2 — compatibilidade HID ampla e identidade visual

- Inventário completo de interfaces/endpoints do config descriptor, com score e seleção automática da interface útil.
- Boot HID simples continua prioritário para teclado/mouse genéricos com USB próprio.
- Fallback report protocol com parser de HID report descriptor: report ID, eixos 8/12/16-bit, wheel, botões, teclado array e NKRO bitmap.
- Dispositivo composto/receptor único, segunda interface útil, múltiplos endpoints interrupt-IN e alt setting como fallback.
- USB_FS ampliado para até 8 endpoints, com identidade iface/endpoint/candidato/protocolo por report.
- Owner por endpoint: chatter idle de outro endpoint não derruba tecla/botão; mouse com botão segurado não é roubado.
- Reclaim de driver do PS5 continua rate-limited sem parar após 10 vezes; protocolo boot/report restaurado.
- Diagnóstico exportável na tela e inventário resumido em `/api/test_state`.
- Ícone/capa original LUNA KBM VI: silhueta feminina fictícia, lua rosa, skyline/palmeiras, teclado/mouse e texto legível; PNGs 1024/512/256/128 e `icon0.png` 512×512.
- Fixtures HID variadas: 128 checks no teste host.
- Sem promessa de suporte universal a dispositivo proprietário/vendor sem descriptor padrão, Bluetooth direto ou handshake proprietário.

## v3 — lançamento, gates e polimento

- Gate de lançamento explícito em `/api/test_state`: `launch_auto_enabled` mostra se a build é segura/manual ou experimental/automática.
- Build padrão `luna-kbm-vi-v3.elf`: abertura automática desligada, fallback manual visível, sem travar teclado/mouse.
- Variante separada `luna-kbm-vi-v3-launch-exp.elf`: tenta `sceSystemServiceLaunchApp(title, NULL, NULL)` somente depois de todos os gates; assinatura/semântica ainda não provadas no 14.23.
- Tela mostra “abertura manual segura” ou “abertura automática experimental” no checklist do GTA.
- Página de ajustes renomeada para LUNA KBM VI, preservando crédito à base PS5-Control-Hub.
- Diagnóstico exportável e inventário HID mantidos; framegen continua desligado/não integrado.
- Segunda capa original semirrealista preservada como alternativa em PNGs, sem substituir o icon0 de silhueta até o Miguel escolher.
- Próximo avanço depende de teste real no PS5, title ID/versão exata do GTA e resultado do mouse USB; por isso as iterações param na v3.

## v4 — calibração, saúde USB, anti-presa e backup

- Calibração guiada na tela `/test`: DPI, cm medidos, graus girados e cm/360 desejado geram sensibilidade, ADS e razão Y recomendados, com cálculo visível antes de aplicar. Aplicar exige token da sessão quando a tela foi aberta pelo app/F11.
- Saúde USB ao vivo em `/api/test_state` e na tela: polling estimado, gap médio/jitter/máximo, gaps acima de 50 ms, idade do último report e status ok/silencioso/jitter/gappy para teclado e mouse.
- Anti-tecla/botão preso: segurar tecla por muito tempo só avisa; liberação automática só se os reports pararem, com notificação em português. Não libera tecla segurada legitimamente enquanto há reports.
- Diagnóstico `/api/diag` redigido: IPv4, token, Authorization, api_key, secret e password são mascarados antes de compartilhar.
- Backup de configuração: ao salvar, guarda `config.ini.bak` anterior e `config.ini.manifest` com tamanho/checksum; se `config.ini` sumir ou ficar vazio, tenta restaurar do `.bak`.
- Testes host novos `test_luna` cobrindo calibração, health, watchdog, redação e manifesto; suíte completa e HTTP passando na VM.
- Continua não testado no PS5 14.23; abertura automática segue desligada na build segura e framegen segue não integrado.

## v5 — português nos ajustes e segurança da rede local

- Ajustes completos em **Português (BR)**: dicionário PT-BR da página de ajustes, nomes de teclas ABNT2, botão de idioma Português/Español/English, `lang=pt-BR` e detecção pelo idioma do navegador. Espanhol e inglês preservados.
- Segurança LAN: removido `Access-Control-Allow-Origin: *`; respostas com `nosniff` e `Referrer-Policy: no-referrer`.
- Todos os comandos que alteram estado (perfil, binds, global, título, camada, ponteiro, pausa, autostart, retake, activate, stop, reset, apagar perfil, importar) e o diagnóstico exigem o token de sessão. Leitura de estado/perfil/export e prévia de calibração continuam abertas na rede local.
- Fluxo sem fricção: abrir pelo app/F11 já leva o token; o botão **Ajustes** da tela de teste repassa o token, e a página de ajustes anexa o token em todas as chamadas. Abrir só pelo IP no PC fica somente leitura, com erro em português explicando.
- Testes HTTP novos: mutação/import/diag sem token recusados, com token OK, CORS ausente, PT-BR presente na página.
- Continua não testado no PS5 14.23; framegen não integrado; abertura automática desligada na build segura.

## v6 — correções das auditorias independentes (HID, segurança, watchdog)

- **Watchdog anti-presa corrigido (bug provável em jogo):** segurar W dirigindo ou RMB mirando em silêncio é normal em HID change-only; a v4/v5 soltaria a tecla após 15 s. Agora silêncio com stream saudável só avisa; liberação automática só com stream não saudável.
- **HID report protocol:** report combinado teclado+mouse aplica as duas metades; mouse dividido em report IDs não perde clique/roda; report curto sem byte de roda é aceito; carry de eixo (flick de 300 counts drena 127+127+46 em vez de perder o resto); NKRO 256-bit parseia; campo/report vendor grande não derruba o mapa inteiro; interface NKRO extra vira suspeita, não ignorada; `req_len` pede um report inteiro, não um pacote (NKRO 16 B em endpoint de 8 B); rearm imediato por completion; slots 0x02/0x03 não envenenam o report; `kbm_release_all` limpa owners; buffer de descriptor serializado por mutex entre workers.
- **Segurança:** `get_int` com faixa/errno (fim do UB de `/api/layer?l=-1` e truncamento de inteiros); validação de Host (IP/localhost) e Origin same-host contra DNS-rebinding/CSRF; deadline absoluto de 5 s por conexão contra slowloris; Content-Length estrito e único.
- Testes: suíte host completa + HTTP passando; HID/LUNA também com ASan/UBSan. Revisores independentes: fuzz HID de 1,5 milhão de iterações sem falha de memória no snapshot auditado.
- Continua não testado no PS5 14.23. Gate G0 registrado: crt1.o compilado com LLVM 23 na VM, fora da combinação clang-18 validada na issue do SDK; primeiro teste no console é também diagnóstico disso.

## v22
- Sens analógica forçada 20, smooth 8ms, deadzone 8, curve/anti-jitter/y-stabilize 0.
- Rampa R2/L2 veículo/manual 180/120ms.
- Ícones PC: legenda + diagnóstico reversível; glifo interno só com prova E1 14.23.
- Parte C: nova página `/hud` (contextos foot/car/moto/bike/air/passenger/ps_menu/menu/F7, poll sequencial em `/api/hud_state`, W = Acelerar/S = Frear sem rótulo de gatilho, checklist Free Aim/Assist 0/Linear/Acceleration 0/Deadzone mínimo/Motion Blur 0/Camera Shake Off); `/test` ganha diagnóstico HID (vid:pid, protocolo, bits, bInterval, max_packet/req_len, max_dx/dy, clip127, polling, gap p50/p95/max, max_batch, frame_hits/camtime) e link `/hud`; i18n `layer_moto`/`layer_passenger` nos 9 idiomas (moto ≠ bicicleta); `embed_web.py` gera `KBM_HUD_HTML`; `diagnostico-v22/` Exp0–Exp3 fail-closed. Sem promessa de ícone nativo provado.
