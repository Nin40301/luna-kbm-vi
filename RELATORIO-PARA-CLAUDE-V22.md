# Relatório para o Claude — LUNA KBM VI, rumo à v22 (SEM implementar ainda)

Data: 2026-12-28. Autor do pedido: Miguel (dono do projeto, testador no console).
Ambiente dele: PS5 firmware **14.23**, GTA VI **PPSA38500 v01.002.001** (a mesma
versão desde o início, já certa e funcionando; suporte a outra versão NÃO é
prioridade). Repositório: https://github.com/Nin40301/luna-kbm-vi — este
relatório está na raiz e o código neste repo já é o da **v21**.

## GATE — leia antes de qualquer coisa

**Nenhuma modificação de código para a v22 antes da aprovação dos requisitos
da seção 7.** Miguel pediu, nesta ordem: (1) este relatório, (2) atualizar o
Git, (3) você (Claude) auditar, pesquisar e propor o plano da v22. A v22 só é
aprovada quando **todos** os requisitos da seção 7 forem aprovados por ele.
Não implemente, não "adianta uma parte", não prometa o que só o console prova.

Regras permanentes do projeto, sem exceção:

- Sem material vazado/pirata: nada de build, código, assets, offsets ou dados
  de GTA VI vazado. Só fontes públicas legítimas, documentação, repositórios
  licenciados (respeitar GPL-3.0 e créditos: Ghostcontrol, PS5 Control Hub,
  soldsawn/ps5-gta6-rawaim etc.) e comportamento observável no console dele.
- Não regredir as condições da v21 (seção 1.3).
- Separar sempre: confirmado no código / guia público / só o console confirma /
  hipótese. Achado sem prova não vira mudança.

## 1. Estado atual: v21 testada no console

### 1.1 O que é a v21

- PKG Games `01.021.000`, KBM `0.39.0`, title `PPSA51258`. Código neste repo:
  `src/` (bridge/engine/HID/hook), `data/profiles/gta6.json` (102 ações),
  `web/` (UI `/test` e ajustes), `launcher/`, `tests/`, `tools/`.
- Relatório da entrega: `RELATORIO-V21.md`. Roteiro que Miguel seguiu:
  `README-TESTE-MIGUEL.md`. Changelog: `CHANGELOG-LUNA.md`.
- Testado no PC antes da entrega: suíte host completa, testes de perfil,
  HTTP, i18n, ASan/UBSan, build ELF/launcher/PKG e round-trip.

### 1.2 Feedback real de Miguel (2026-12-28 23:40, palavras dele)

1. **Mira melhorou muito, mas ainda não está fluida igual a FPS de PC.**
   Dificuldade para mirar por "zona morta, aceleração de movimento,
   assistência de mira ou qualquer outra coisa relacionada".
2. Quer que o programa **remova qualquer coisa que influencie a mira do
   mouse**: atirar automático, assistência de mira, tudo que envolva mira ou
   assistência que **não exista em jogos de PC com teclado e mouse**.
3. **Não quer ajustar DPI nem velocidade do mouse manualmente**: "o PKG DEVE
   SE SOBRESCREVER POR CIMA de qualquer configuração de sensibilidade."
4. "Melhore **AO máximo** o MOUSE."
5. **Ícones de PC substituindo os de PlayStation: quer AGORA**, funcionando
   nativamente assim que entrar no jogo.
6. Pesquisar **TODOS os inputs** que o jogo recebe no DualSense, o que cada
   comando significa e a melhor tradução para teclado e mouse.
7. **Gostou muito do trabalho de teclas da v21** — o mapa de teclas está
   aprovado como base; não refazer por refazer.
8. **Reprovou acelerar/frear veículo com R2/L2** (botão que atira / botão que
   mira): "fica fora de padrão" para ele. Ver seção 6.

### 1.3 Condições da v21 que não podem regredir

- Detecção de veículo lida do jogo (só leitura via DMAP: byte `inveh` do
  diretor de câmera + classe pela vtable, `src/kbm_gta6.c` `read_vehicle_locked`);
  na dúvida, camada = a pé. F envia só TRIANGLE, nunca alterna camada.
- END = camada manual sem detecção, única exceção à regra do WASD (manual
  W=R2/S=L2), aviso fixo em `/test`, sai para a pé em menu PS, desconexão,
  troca de contexto e retorno da detecção.
- A pé/desconhecido/overlay, WASD nunca aciona L1/L2/R1/R2, inclusive com
  detecção errada ou indisponível (saída travada no toque: contexto muda com
  tecla segurada ⇒ solta tudo, só reapertando ganha função nova).
- Menu PS/contexto/desconexão: soltar tudo e descartar mouse acumulado.
- Mesmo SDK/compilador que já rodou no 14.23 (seção 8). Não atualizar toolchain.
- Scroll sem mirar troca arma por macro L1+D-pad sem L2/R2, cancelada ao
  abrir menu; scroll mirando é zoom. E=TRIANGLE puro; T segurar=L2 conversar
  sem multiplicador ADS; R/V=SQUARE; Ctrl=CIRCLE; RMB em veículo sem pulso L1.
- v14/v20/v21 preservadas para voltar (fora deste repo; não tocar).

## 2. Pipeline da mira hoje, de ponta a ponta — onde ainda pode haver "porcaria"

Audite cada elo com arquivo/linha e diga, para cada influência possível sobre
a mira, em qual caixa ela cai: **(a)** a LUNA controla hoje; **(b)** está nas
configurações do jogo e o PKG poderia sobrescrever/forçar; **(c)** só mexendo
em memória/arquivos do jogo (risco, versão exata); **(d)** hipótese sem prova.

### 2.1 Entrada HID USB

- `src/kbm_bridge.c:1510-1610` — SET_PROTOCOL boot (0) vs report (1),
  detach/reclaim quando driver do PS5 retoma a interface. Boot protocol
  limita delta a 8 bits (±127) e pode perder roda/botões extras; report
  depende do descriptor. **Pergunta:** no mouse real do Miguel (modelo/DPI/
  polling ainda não registrados), qual protocolo está ativo e qual o teto
  real de counts/report? Como diagnosticar isso na tela `/test`?
- `src/kbm_bridge.c:1641-1701` (`on_report`) — v21 corrigiu: pacote Boot 4B
  nunca é decodificado como report rico (`want_decode`, linhas 1658-1670);
  caminho int32 sem truncamento int8/carry preso antes de engine/raw;
  `src/kbm_hidcompat.c` e `src/kbm_hidfix.c` sem clamp por eixo.
- Polling: reports chegam por USB interrupt; taxa efetiva, batching
  (`nFrames`) e latência USB→bridge não estão medidos no console.
  **Pergunta:** onde pode haver perda/coalescência de reports, jitter de
  amostragem ou teto de Hz que o jogador sente como mira "não fluida"?

### 2.2 Caminho raw 1:1 (o que Miguel usa a pé)

- `src/kbm_bridge.c:1895` — mouse vai direto para
  `gta6_feed_cm360(dx*1000, dy*1000, raw_cm360_x10, dpi, yratio, ads, invert_y, ads_active)`,
  **sem** anti_jitter/y_stabilize (removidos do caminho direto na v21;
  `data/profiles/gta6.json` traz `anti_jitter=0`, `y_stabilize=0` e a
  migração em `src/kbm_config.c:822-823` desliga o par legado 1/35).
- `src/kbm_gta6.c:601-617` — `rad/count = 2π / ((cm360/2,54) × DPI)`;
  fallback legado `SENS_SCALE*8` (`src/kbm_gta6.c:131`, 0,00035 rad/count por
  passo) se cm360/DPI fora da faixa.
- `src/kbm_gta6.c:565-589` (`feed_rad_locked`) — acumula yaw/pitch em double,
  escreve o par float no estado via DMAP a cada report; ADS multiplica só
  com RMB físico em contexto de mira (não por qualquer L2); yratio e
  invert_y aplicados aqui. Reset do acúmulo >1000 rad com ordem corrigida
  na v21 (reset_req primeiro).
- `tools/gta6/cave.s` — hook em `camLookAroundHelper::Update`: a cave soma o
  delta acumulado à câmera do jogo. **Suspeito conhecido:** `.Lreuse_frame`
  (linhas 44-57) reaplica o mesmo delta (`g_rawaim_state+0x28`) quando
  `g_camtime_ms` repete entre chamadas — se a função roda mais de uma vez por
  frame físico, o deslocamento pode duplicar; se roda menos, pode atrasar.
  Isso é suavização/duplicação dentro do jogo, fora do controle do engine.
  **Pergunta central:** esse comportamento é necessário (câmera em sub-tick)
  ou é uma fonte de aceleração/irregularidade que dá para neutralizar com
  segurança nesta versão exata? Prove com análise do cave e do estado, não
  com chute.
- O que a LUNA **não** controla neste caminho: tudo que o jogo faz depois —
  suavização de câmera, limites de pitch/yaw por contexto, assistência de
  mira/lock-on/snap ao apertar L2, atirar automático/contextual, deadzone e
  curva do stick (se o jogo ainda lê o stick direito em paralelo), FOV/ADS,
  frame rate e amostragem por frame (a câmera só anda quando o jogo roda o
  update; a 30 fps o degrau mínimo de tempo é ~33 ms, o que nenhum tradutor
  remove). Separe o que é física do frame rate do que é filtro removível.

### 2.3 Fallback analógico (roda de armas, mapa, menus, sem hook, outros jogos)

- `src/kbm_engine.c:630-712` — janela triangular sobre ring de reports
  (`smooth_ms=12` no perfil, janela efetiva 24 ms), velocidade counts/s,
  saturação configurável `analog_sat_cps=3000`, curva convexa
  (`shape_stick_milli`, linhas 364-380), deadzone do perfil `deadzone=14`,
  `curve=40` (`data/profiles/gta6.json:1042-1046`), carry fracionário.
- Analógico é velocidade de stick, nunca 1:1 — mas é o caminho que aparece
  em contextos onde Miguel também mira (veículo, roda, mapa). **Pergunta:**
  quais contextos de mira dele caem no analógico sem ele perceber, e como
  deixar isso visível e o mais cru possível (deadzone/curva/suavização
  zeradas ou mínimas sem quebrar diagonal lenta)?

### 2.4 Configurações do jogo e salvas

- Hoje a LUNA não lê nem escreve nenhuma configuração de sensibilidade,
  deadzone, aceleração ou assistência **dentro do jogo**. Se o jogo tem
  opções de assistência de mira, deadzone, aceleração, sensibilidade X/Y,
  ADS, atirar automático etc., elas estão como Miguel deixou (ou no padrão).
- Configuração da LUNA persiste em perfil + config salvo no console
  (`src/kbm_config.c` leitura/escrita/migração, linhas 700-940 aprox.):
  sens, raw_cm360_x10, mouse_dpi, ads_pct, yratio, smooth_ms, deadzone,
  curve, anti_jitter, y_stabilize, invert_y. Valores salvos antigos podem
  sobreviver à troca de PKG — é exatamente o que Miguel quer sobrescrever
  (seção 3).
- **Perguntas:** quais opções de mira do jogo existem de fato (fonte: guias
  públicos + o que dá para observar no console dele, sem material vazado)?
  Quais dá para forçar pelo PKG sem tocar em arquivo do jogo (ex.: orientar/
  detectar pela tela, escrever em settings do usuário com backup, ou só
  neutralizar pelo caminho raw)? Quais exigiriam memória/arquivo do jogo
  (caixa c), com qual risco e reversão?

### 2.5 O que pedimos nesta seção

Para cada influência — zona morta, aceleração, curva, suavização de câmera,
assistência/lock-on, atirar automático, ADS multiplier, sensibilidade do
jogo, frame rate/amostragem, cave reaplicando delta, polling/batch HID,
config salva — entregue: evidência (arquivo/linha ou fonte), caixa (a/b/c/d),
como remover/neutralizar para mira crua estilo FPS PC, risco, e como provar
no PC (teste) e no PS5 (roteiro curto: círculos, diagonais rasas, ida-e-volta
de 20 cm, microajuste em alvo parado, flick e parar).

## 3. Sensibilidade sobrescrita pelo PKG, sem ajuste manual

Requisito literal: Miguel não quer ajustar DPI nem velocidade manualmente;
"o PKG DEVE SE SOBRESCREVER POR CIMA de qualquer configuração de
sensibilidade". Estado hoje:

- Padrão migrado `raw_cm360_x10=71` (7,1 cm/360, preserva o legado
  raw_sens=8 a 800 DPI — rápido demais para a maioria) e DPI informado por
  ele na UI (100..32000). Se o DPI informado não for o real, o cm/360 físico
  é outro. Config salvo pode manter valores antigos entre versões.

Limite físico, dito sem maquiagem: **sem saber o DPI real do mouse, cm/360
físico é indeterminado** — o mesmo rad/count gira o dobro num mouse de
1600 DPI contra um de 800. Mesmo assim Miguel exige não ajustar manualmente.
Avalie e proponha, com prova do que é possível:

1. Forçar valores conhecidos a cada abertura, ignorando config salvo de
   sensibilidade (quais campos, o que acontece com remapeamento dele, como
   não apagar ajuste legítimo de outra coisa).
2. Detectar/estimar DPI sem pedir ajuste: descriptor HID anuncia DPI?
   Mouse gamer com botão de DPI muda sem avisar? Dá para inferir por
   velocidade de report? O que é fisicamente possível e o que é ilusão.
3. Valor único rad/count bem escolhido (sem cm/360): qual, baseado em quê
   (padrão FPS PC, DPI mais comum, teste dele), e como ele se comporta em
   400/800/1600/3200 DPI numa tabela.
4. Calibração automática guiada de um gesto só (ex.: "mova até a marca")
   conta como ajuste manual? Ele disse que não quer ficar ajustando; se
   propuser, que seja uma vez, opcional e com padrão bom sem ela.
5. Sensibilidade dentro do jogo: se o jogo multiplica a câmera por setting
   próprio, forçar/neutralizar como (ligar com a seção 2.4).
6. ADS: hoje `ads_pct=100`. Mira crua estilo PC costuma ter ADS igual ou
   proporcional ao FOV. Proponha o padrão e justifique; nada de assistência
   disfarçada de multiplier.

Entregue a decisão recomendada e o que Miguel precisa aprovar. Não presuma
que "sobrescrever tudo" inclui apagar remapeamento de teclas — ele aprovou
as teclas da v21.

## 4. Ícones de PC substituindo PlayStation, nativamente ao entrar no jogo

Requisito de Miguel: quer agora, funcionando nativamente assim que entrar no
jogo. Registrado como requisito, **não como promessa** — hoje isso não existe.

Estado atual:

- Só há legenda segura fora do jogo (`README-LUNA.md` seção "Mapa de prompts
  (legenda segura)" e tela `/test`). Nenhum ícone dentro do GTA é trocado.
- Pesquisa anterior no repo: `docs/evolucao/PROMPTS-INJECT-OVERLAY-2026-12-28.md`
  e `docs/evolucao/MENU-HUD-COMPATIBILIDADE-2026-12-28.md`. Resumo: não
  injetar em versão desconhecida; identificar title+versão+assinatura antes
  de escrever; não sobrescrever arquivos originais; um prompt por vez;
  fallback para legenda. Falta provar onde os prompts são desenhados nesta
  build (Scaleform/GFx, textura, fonte ou UI nativa) — sem isso, inject é chute.
- **Problema de contexto (o coração da questão):** o mesmo botão do DualSense
  significa teclas diferentes conforme o contexto, então troca estática de
  textura mente: TRIANGLE = E interagir ou F entrar/sair do veículo;
  SQUARE = R recarregar ou V ameaçar/golpe; L2 = RMB mirar ou T conversar;
  CROSS = Espaço pular, Enter confirmar ou freio de mão; CIRCLE = Ctrl
  agachar, Backspace voltar ou faróis; D-pad direita = G parceiro/detonar ou
  ponto no carro. Qualquer solução precisa ser sensível a contexto ou
  admitir onde não é.

Opções clean-room para você avaliar com evidência, risco e licença:

1. Atlas/glifos em memória na cópia dele (patch volátil por assinatura
   genérica, ícones próprios CC0 — ex. Kenney Input Prompts, conferir licença
   na origem; nunca redistribuir textura/arquivo do jogo).
2. Overlay no compositor/ShellUI desenhado pela LUNA (barra de prompts do
   contexto ativo), sem tocar no jogo — provar que existe superfície estável
   no FW 14.23 com o GTA em foreground.
3. Legenda dinâmica melhorada (segunda tela/`/hud` por contexto, notificação
   ao trocar de camada) como fallback honesto.
4. Interceptar a rotina de glifos do jogo em memória (só nesta versão, com
   assinatura e reversão) para desenhar a tecla certa por contexto.

Para cada opção: o que precisa ser pesquisado/provado antes de aprovar, risco
de crash/save, comportamento se o jogo atualizar, e um primeiro passo mínimo
verificável no console dele (ex.: um único prompt, foto antes/depois, reversão).
Se nenhuma opção for aprovável com segurança agora, diga isso com prova e
proponha o caminho mais curto até ela — Miguel quer agora, mas não quer
crash nem save corrompido.

## 5. Inventário completo de inputs DualSense do jogo

A tabela abaixo é gerada de `data/profiles/gta6.json` v21 (102 ações) mais os
inputs estruturais (sticks, WASD, mouse, PS). Ela é o ponto de partida, não
a verdade final: **confira, corrija e complete** contra guias públicos do
esquema Padrão do jogo e marque cada linha como confirmado / guia público /
só o console confirma. Não invente ação sem fonte.

Lacunas conhecidas que você precisa pesquisar e fechar (hoje sem ação própria
provada no perfil): barco, helicóptero separado de avião, passageiro,
natação/mergulho, paraquedas, minigames (sinuca, pesca, hotwire), celular
completo (navegar/confirmar/voltar), mapa completo (cursor/zoom/marcar),
roda de armas completa (itens, uso rápido), porta-malas/inventário,
troca de personagem, câmera (modos), touchpad físico (clique/toque/deslize),
Create, botão PS, mute do microfone, gatilhos adaptativos/rumble/gyro como
saída do jogo (o que o DualSense virtual precisa responder), combinações
segurar vs toque de cada botão e o que acontece ao segurar além do tempo.

Ícone PC que deveria aparecer = a tecla/mouse da coluna "Tecla/mouse v21",
salvo onde você propuser tradução melhor (justifique; Miguel aprovou as
teclas da v21, então mudança de tecla precisa de motivo forte).

### 5.1 Inputs estruturais (fora das 102 ações)

| Contexto | Input DualSense | Significado no jogo | Tecla/mouse v21 | Ícone PS | Ícone PC alvo | Fonte/confiança |
|---|---|---|---|---|---|---|
| a pé/veículo | Analógico esquerdo | mover / direção | WASD | LS | W A S D | código v21 |
| a pé (raw) | — (câmera direta via cave) | girar câmera/mira 1:1 | Mouse | RS | Mouse | código v21; só PPSA38500 01.002.001 |
| fallback/menus | Analógico direito | câmera/roda/mapa por velocidade | Mouse | RS | Mouse | código v21 |
| global | PS | menu do PS5 / voltar ao jogo | Win (e fluxo LUNA) | PS | Win | código/guia; confirmar |
| global | Touchpad clique | mapa (segurar M na LUNA) | M segurar | Touchpad | M | perfil v21; confirmar toque vs clique |
| global | Create | captura do sistema (não é do jogo) | — | Create | — | pesquisar se jogo usa |
| global | Mute microfone | sistema | — | Mute | — | pesquisar se jogo usa |
| saída do jogo | Gatilhos adaptativos/rumble/gyro | feedback; gyro pode mirar? | — | — | — | pesquisar; não inventar |

### 5.2 As 102 ações do perfil v21 (`data/profiles/gta6.json`)

| # | Contexto (layer) | Ação (id) | Significado (label do perfil) | Input DualSense (ps5) | Tecla/mouse v21 | Ícone PC alvo |
|---:|---|---|---|---|---|---|
| 1 | foot | `run` | Correr / esprintar (Shift) | L3+RUN_PULSE | LSHIFT / RSHIFT | LSHIFT / RSHIFT |
| 2 | both | `jump` | Saltar / trepar / salir a la superficie | CROSS | SPACE | SPACE |
| 3 | foot | `crouch` | Agacharse / sigilo (Ctrl) | CIRCLE | LCTRL | LCTRL |
| 4 | foot | `melee` | Amenazar / golpe (V; S+V armlock) | SQUARE | V | V |
| 5 | foot | `reload` | Recargar (R) | SQUARE | R | R |
| 6 | foot | `interact` | Interactuar / recoger △ puro (E) | TRIANGLE | E | E |
| 7 | foot | `talk` | Hablar / conversar (mantener T = L2) | L2 | T | T |
| 8 | foot | `aim` | Apuntar / fijar | L2 | MOUSE2 | MOUSE2 |
| 9 | foot | `fire` | Disparar / agarrar | R2 | MOUSE1 | MOUSE1 |
| 10 | foot | `cover` | Cubrirse (mantener: lanzar rápido) / bucear | R1 | Q | Q |
| 11 | both | `holster` | Rueda de armas (mantener Tab) | L1 | TAB | TAB |
| 12 | foot | `shoulder` | Cambiar hombro | DPAD_LEFT | X | X |
| 13 | both | `throw_path` | Zoom / trayectoria de lanzamiento | R3 | MOUSE3 | MOUSE3 |
| 14 | foot | `focus` | Modo foco / habilidad especial (Caps) | L3+R3 | CAPSLOCK | CAPSLOCK |
| 15 | vehicle | `veh_focus` | Modo foco / habilidad especial (Caps) | L3+R3 | CAPSLOCK | CAPSLOCK |
| 16 | bike | `bike_focus` | Modo foco / habilidad especial (Caps) | L3+R3 | CAPSLOCK | CAPSLOCK |
| 17 | air | `air_focus` | Modo foco / habilidad especial (Caps) | L3+R3 | CAPSLOCK | CAPSLOCK |
| 18 | both | `vehicle` | Subir/bajar vehículo △ (F) | TRIANGLE | F | F |
| 19 | foot | `phone` | Teléfono / celular (↑) | DPAD_UP | UP | UP |
| 20 | both | `objective` | Objetivo / minimapa | DPAD_DOWN | Z | Z |
| 21 | foot | `dpad_left` | Cruceta izquierda (radio / intermitente) | DPAD_LEFT | LEFT | LEFT |
| 22 | foot | `partner` | Granada/compañero (mantener G) | HOLD_DPAD_RIGHT | G | G |
| 23 | vehicle | `veh_partner` | Explosivos/compañero (mantener G) | HOLD_DPAD_RIGHT | G | G |
| 24 | bike | `bike_partner` | Explosivos/compañero (mantener G) | HOLD_DPAD_RIGHT | G | G |
| 25 | both | `look_back` | Mirar atrás (C o Mouse4) | R3 | C / MOUSE4 | C / MOUSE4 |
| 26 | both | `map` | Mapa (mantener M) | TOUCHPAD | M | M |
| 27 | both | `pause` | Pausa / opciones (Esc o P) | OPTIONS | ESC / P | ESC / P |
| 28 | both | `accept` | Aceptar (teléfono/menú) | CROSS | ENTER | ENTER |
| 29 | both | `back` | Atrás (teléfono/menú) | CIRCLE | BACKSPACE | BACKSPACE |
| 30 | vehicle | `veh_accel` | Acelerar | R2 | W | W |
| 31 | vehicle | `veh_brake` | Frenar / Reversa | L2 | S | S |
| 32 | vehicle | `veh_handbrake` | Freno de mano | CROSS | SPACE | SPACE |
| 33 | vehicle | `veh_fire` | Disparar desde el vehículo (LMB) | R1 | MOUSE1 | MOUSE1 |
| 34 | vehicle | `veh_holster` | Rueda de armas (mantener Tab) | L1 | TAB | TAB |
| 35 | vehicle | `veh_horn` | Bocina / nitro / sirena | L3 | E | E |
| 36 | vehicle | `veh_lights` | Luces (mantener: agacharse) | CIRCLE | H | H |
| 37 | vehicle | `veh_melee` | Recargar (R) | SQUARE | R | R |
| 38 | vehicle | `veh_indicate_l` | Cambiar arma en vehículo (Q) | SQUARE | Q | Q |
| 39 | bike | `bike_pedal` | Pedalear (W = R2; a confirmar en consola) | R2 | W | W |
| 40 | bike | `bike_sprint` | Pedalear fuerte (Shift; confirmar) | CROSS+LS_UP | LSHIFT / RSHIFT | LSHIFT / RSHIFT |
| 41 | bike | `bike_brake` | Frenar | L2 | S | S |
| 42 | bike | `bike_hop` | Salto (bunnyhop) | CIRCLE | SPACE | SPACE |
| 43 | bike | `bike_bell` | Timbre | L3 | E | E |
| 44 | bike | `bike_fire` | Disparar desde el vehículo | R1 | MOUSE1 | MOUSE1 |
| 45 | bike | `bike_melee` | Recargar (R) | SQUARE | R | R |
| 46 | air | `air_throttle` | Acelerar / subir | R2 | W | W |
| 47 | air | `air_brake` | Frenar / bajar | L2 | S | S |
| 48 | air | `air_yaw_left` | Timón izquierda | SQUARE | A | A |
| 49 | air | `air_yaw_right` | Timón derecha | CIRCLE | D | D |
| 50 | air | `air_pitch_down` | Morro abajo | LS_UP | UP / KP8 | UP / KP8 |
| 51 | air | `air_pitch_up` | Morro arriba | LS_DOWN | DOWN / KP5 | DOWN / KP5 |
| 52 | air | `air_roll_left` | Alabeo izquierda | LS_LEFT | LEFT / KP4 | LEFT / KP4 |
| 53 | air | `air_roll_right` | Alabeo derecha | LS_RIGHT | RIGHT / KP6 | RIGHT / KP6 |
| 54 | air | `air_fire` | Disparar arma del avión | R1 | MOUSE1 / SPACE | MOUSE1 / SPACE |
| 55 | air | `air_gear` | Tren de aterrizaje | L3 | LSHIFT | LSHIFT |
| 56 | both | `weapon_prev` | Arma anterior (scroll ↓ sin apuntar) | WEAPON_PREV | WHEEL_DOWN | WHEEL_DOWN |
| 57 | both | `weapon_next` | Arma siguiente (scroll ↑ sin apuntar) | WEAPON_NEXT | WHEEL_UP | WHEEL_UP |
| 58 | both | `weapon_slot1` | Arma/mano 1 (tecla 1) | SLOT_1 | 1 | 1 |
| 59 | both | `weapon_slot2` | Arma/mano 2 (tecla 2) | SLOT_2 | 2 | 2 |
| 60 | both | `weapon_slot3` | Arma/mano 3 (tecla 3) | SLOT_3 | 3 | 3 |
| 61 | both | `weapon_slot4` | Arma/mano 4 (tecla 4) | SLOT_4 | 4 | 4 |
| 62 | both | `weapon_slot5` | Arma/mano 5 (tecla 5) | SLOT_5 | 5 | 5 |
| 63 | both | `weapon_slot6` | Arma/mano 6 (tecla 6) | SLOT_6 | 6 | 6 |
| 64 | both | `weapon_slot7` | Arma/mano 7 (tecla 7) | SLOT_7 | 7 | 7 |
| 65 | both | `weapon_slot8` | Arma/mano 8 (tecla 8) | SLOT_8 | 8 | 8 |
| 66 | both | `weapon_hand` | Mano/arma rápido △ (sin tecla) | TRIANGLE | — (sem tecla) | — (sem tecla) |
| 67 | both | `suboptions` | Subopciones / interacción (mantener Y) | HOLD_DPAD_DOWN | Y | Y |
| 68 | vehicle | `veh_trunk` | Maletero / subopciones (mantener U) | HOLD_DPAD_LEFT | U | U |
| 69 | vehicle | `veh_radio_prev` | Cruceta izquierda (,) / radio anterior | DPAD_LEFT | COMMA | COMMA |
| 70 | vehicle | `veh_radio_next` | Cruceta derecha (.) / radio siguiente | DPAD_RIGHT | PERIOD | PERIOD |
| 71 | vehicle | `veh_radio_off` | Radio: apagar (mantener /) | HOLD_DPAD_LEFT | SLASH | SLASH |
| 72 | vehicle | `veh_lower` | Bajar suspensión / bajar ([) | DPAD_DOWN | LBRACKET | LBRACKET |
| 73 | vehicle | `veh_raise` | Subir suspensión / subir (]) | DPAD_UP | RBRACKET | RBRACKET |
| 74 | bike | `bike_holster` | Rueda de armas (mantener Tab) | L1 | TAB | TAB |
| 75 | bike | `bike_lean_back` | Inclinarse atrás (Ctrl) | LS_DOWN | LCTRL | LCTRL |
| 76 | air | `air_holster` | Rueda de armas (mantener Tab) | L1 | TAB | TAB |
| 77 | air | `air_interact` | Interactuar / contramedidas (E) | DPAD_RIGHT | E | E |
| 78 | air | `air_gear_key` | Tren de aterrizaje (G) | L3 | G | G |
| 79 | both | `mod_menu` | Menú Leonida VI-Patch (sin tecla) | R3+DPAD_RIGHT | — (sem tecla) | — (sem tecla) |
| 80 | both | `vip_freecam` | Cámara libre VI-Patch (sin tecla) | R3+DPAD_LEFT | — (sem tecla) | — (sem tecla) |
| 81 | both | `vip_radio_next` | Radio propia siguiente (sin tecla) | L3+DPAD_RIGHT | — (sem tecla) | — (sem tecla) |
| 82 | both | `vip_radio_prev` | Radio propia anterior (sin tecla) | L3+DPAD_LEFT | — (sem tecla) | — (sem tecla) |
| 83 | both | `mod_menu_alt` | Menú de mods (sin tecla) | L3+SQUARE | — (sem tecla) | — (sem tecla) |
| 84 | bike | `bike_radio_prev` | Cruceta izquierda (,) / radio anterior | DPAD_LEFT | COMMA | COMMA |
| 85 | bike | `bike_radio_next` | Cruceta derecha (.) / radio siguiente | DPAD_RIGHT | PERIOD | PERIOD |
| 86 | bike | `bike_radio_off` | Radio: apagar (mantener /) | HOLD_DPAD_LEFT | SLASH | SLASH |
| 87 | bike | `bike_lower` | Bajar suspensión / bajar ([) | DPAD_DOWN | LBRACKET | LBRACKET |
| 88 | bike | `bike_raise` | Subir suspensión / subir (]) | DPAD_UP | RBRACKET | RBRACKET |
| 89 | air | `air_lower` | Bajar suspensión / bajar ([) | DPAD_DOWN | LBRACKET | LBRACKET |
| 90 | air | `air_raise` | Subir suspensión / subir (]) | DPAD_UP | RBRACKET | RBRACKET |
| 91 | vehicle | `veh_shoulder` | Cambiar hombro (X) | DPAD_LEFT | X | X |
| 92 | bike | `bike_shoulder` | Cambiar hombro | DPAD_LEFT | X | X |
| 93 | air | `air_shoulder` | Cambiar hombro | DPAD_LEFT | X | X |
| 94 | both | `camera` | Cambiar cámara (Mouse5; V es amenazar) | CAMERA_MACRO | MOUSE5 | MOUSE5 |
| 95 | both | `inventory` | Inventario / subopciones (I; Y alias) | HOLD_L1_R1 | I | I |
| 96 | vehicle | `mode_vehicle` | Cambiar modo vehículo (B) | MODE_CYCLE | B | B |
| 97 | bike | `mode_bike` | Cambiar modo vehículo (B) | MODE_CYCLE | B | B |
| 98 | air | `mode_air` | Cambiar modo vehículo (B) | MODE_CYCLE | B | B |
| 99 | vehicle | `veh_phone` | Teléfono / celular (↑) | DPAD_UP | UP | UP |
| 100 | bike | `bike_phone` | Teléfono / celular (↑) | DPAD_UP | UP | UP |
| 101 | vehicle | `veh_talk` | Hablar / conversar (mantener T) | HOLD_DPAD_UP | T | T |
| 102 | foot | `dpad_down` | Cruceta ↓ | DPAD_DOWN | DOWN | DOWN |

Notas da tabela: labels do perfil estão em espanhol (herança do Control Hub);
traduza/confira o significado em português na sua auditoria. `HOLD_*` = segurar;
`WEAPON_PREV/NEXT` e `SLOT_1..8` são macros da LUNA (L1 + D-pad/RS), não botões
físicos do DualSense; `MODE_CYCLE` é interno da LUNA (B troca camada), não vai
ao jogo; `CAMERA_MACRO` idem. Ações sem tecla foram desvinculadas de propósito
na v21 (9/F1–F5 causavam efeito colateral) e estão mantidas para remapear.


## 6. Veículo: acelerar/frear fora do padrão R2/L2

Por que hoje é assim: no DualSense, o jogo recebe acelerador em **R2** e
freio/ré em **L2** (gatilhos analógicos). A LUNA traduz W→R2 e S→L2
(`veh_accel`/`veh_brake`, `bike_pedal`/`bike_brake`, `air_throttle`/`air_brake`
na tabela acima) porque é o input que o jogo entende como acelerar/frear.
A pé, os mesmos R2/L2 são atirar/mirar — daí a sensação de Miguel de que
"acelerar com o botão que atira e frear com o de mirar fica fora de padrão".
Ele reprovou isso e quer alternativa.

Avalie com prova, sem inventar input que o jogo não aceita:

1. Existe outro caminho de entrada que o jogo aceite como acelerador/freio
   (outro botão, stick, esquema de controle alternativo do próprio jogo)?
   Fonte obrigatória.
2. Escrita de throttle/brake na memória do jogo (como o raw aim escreve a
   câmera): o que precisaria ser provado (endereço/assinatura nesta versão,
   reversão, risco), e se isso resolve a sensação ou só troca o problema.
3. Remapear atirar/mirar **no veículo** para não colidir conceitualmente
   (hoje LMB no veículo = R1; RMB não envia pulso L1), mantendo W/S como
   acelerador/freio — isso atende o que ele pediu ou é maquiagem?
4. Analógico proporcional no W/S (rampa de gatilho) vs digital 0/255 de hoje:
   sensação de pedal, sem assistência que não existe no PC.
5. Manter R2/L2 explicando, com prova, por que não há alternativa segura —
   só aceite esta saída se as outras caírem com evidência, porque Miguel já
   reprovou o estado atual.

Cubra carro, moto, bicicleta (pedalar), barco, helicóptero, avião e
passageiro (passageiro não acelera; o que W/S devem fazer ali?). Lembre a
regra: modo manual END é a única exceção WASD→R2/L2 e a pé WASD nunca vira
gatilho; qualquer alternativa precisa respeitar isso.

## 7. Gate de aprovação da v22 — requisitos numerados

A v22 só é aprovada quando **todos** estes requisitos forem aprovados por
Miguel a partir da sua auditoria/plano. Nenhuma modificação antes disso.

1. **Mira crua estilo FPS PC:** toda influência removível sobre a mira do
   mouse removida ou neutralizada — zona morta, aceleração, curva,
   suavização, assistência de mira/lock-on, atirar automático e qualquer
   assistência que não exista em jogo de PC com teclado e mouse — com cada
   item classificado (a/b/c/d da seção 2) e prova do que não dá para remover.
2. **Sensibilidade sobrescrita pelo PKG:** abrir o app/jogo já deixa a mira
   no valor certo, por cima de qualquer configuração de sensibilidade salva,
   sem Miguel ajustar DPI ou velocidade manualmente (seção 3, incluindo o
   limite físico do DPI desconhecido e a solução proposta).
3. **Mouse no máximo:** polling, protocolo HID, latência, batching, cave e
   amostragem auditados; nenhum filtro, truncamento, carry ou duplicação de
   delta no caminho; diagnóstico na tela do que está ativo de verdade.
4. **Ícones de PC nativos:** prompts do jogo mostrando tecla/mouse em vez de
   PlayStation, funcionando ao entrar no jogo, sensível a contexto ou com
   limite admitido e provado (seção 4).
5. **Inventário completo de inputs:** tabela da seção 5 conferida, corrigida
   e completada (incluindo lacunas), cada linha com fonte/confiança e a
   melhor tradução para teclado e mouse.
6. **Veículo fora do padrão R2/L2 resolvido ou justificado com prova**
   (seção 6), cobrindo carro/moto/bike/barco/heli/avião/passageiro.
7. **Sem regressão:** condições da v21 (seção 1.3) intactas, teclas aprovadas
   preservadas salvo motivo forte aprovado, v14/v20/v21 intactas para voltar,
   mesmo SDK/compilador, sem material vazado/pirata, licenças e créditos
   respeitados.

O que pedimos de você (Claude) nesta rodada, **sem implementar**:

- Auditoria do repo neste estado (v21 + este relatório), com arquivo/linha.
- Respostas às perguntas das seções 2–6, separando confirmado/guia público/
  só-console/hipótese.
- Plano da v22 em etapas, na ordem de risco/benefício, dizendo o que entra,
  o que fica de fora e por quê.
- Testes automatizados novos para cada requisito (o que prova no PC).
- Roteiro curto de teste no PS5 para Miguel (o que só o console prova),
  incluindo como ele confere mira fluida, ícones e veículo.
- Riscos, incertezas e o que você **não** consegue provar sem console.
- Lista do que Miguel precisa aprovar/decidir antes de qualquer código.

## 8. Como rodar testes/build e onde está cada coisa

Estrutura: `src/` núcleo C (bridge `kbm_bridge.c`, engine `kbm_engine.c`,
config `kbm_config.c`, HID `kbm_hidcompat.c`/`kbm_hidfix.c`/`kbm_usbfs.c`,
hook GTA `kbm_gta6.c`, UI/API `kbm_http.c`/`kbm_api.c`), `data/profiles/`
(perfis, `gta6.json` é o do GTA VI), `web/` (`test.html`, `index.html`),
`launcher/` (app PPSA51258), `tests/`, `tools/` (inclui `tools/gta6/cave.s`),
`docs/` e `docs/evolucao/` (pesquisas anteriores), `tools-pkg/LunaPkgTool/`
(fonte do empacotador; builder LibProsperoPKG é dependência externa pinada,
não vendorizada aqui).

Testes no host (PC):

```sh
make -C tests clean test
make -C tests host_server
python3 tests/test_http.py
python3 tests/test_i18n.py
python3 tests/test_profile_v21.py
```

Build do payload: `./build_wsl.sh` (gera `src/kbm_builtin_gen.*` e
`src/kbm_webui_gen.h`, ignorados pelo Git; requer PS5 Payload SDK em
`/opt/ps5-payload-sdk` ou `PS5_PAYLOAD_SDK`). Toolchain que já rodou no
FW 14.23 do Miguel e **não deve ser atualizada sem aprovação**: SDK local com
`prospero-clang` **Ubuntu clang 23.1.8, target x86_64-sie-ps5**; host
`cc` **Ubuntu 13.3.0**, `clang-18` **18.1.3**, Python **3.12.3**,
.NET **10.0.116** para o LunaPkgTool. Detalhes em `docs/building.md`.

Licença GPL-3.0 (`LICENSE`, `NOTICE`, `CREDITS.md`, `THIRD_PARTY_LICENSES.md`).
Sem binário/PKG/ELF neste repo: só fonte, docs e testes.
