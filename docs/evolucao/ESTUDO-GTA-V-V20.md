# Estudo GTA V PC → LUNA KBM VI v20

Data: 2026-12-28. Objetivo de Miguel: só entregar v20 quando estudo e mapeamentos estiverem corretos; ação nova do GTA VI ganha tecla lógica, não aleatória. Setinha para zoom não é sem sentido, só não é prática: fica opcional (`[`/`]` e D-pad), principal é scroll contextual.

## Fontes públicas consultadas

- KeyBindr, GTA V default PC controls por contexto: https://keybindr.app/templates/gtav
- GTA BOOM, GTA 5 controls PC/PS/Xbox: https://www.gtaboom.com/gta-5-controls-pc-keyboard-playstation-and-xbox-ec1a
- BisectHosting, GTA V controls guide: https://www.bisecthosting.com/blog/gta-v-controls-guide-pc-playstation-xbox-keyboard-mouse-gamepad
- GTA Zone, controles PS5/Xbox/PC: https://gta-zone.com/news/gta-5-controls/

Sem build/código/assets vazados ou piratas. Só comportamento/documentação pública e recriação própria, respeitando licenças.

## O que o GTA V PC ensina

- WASD movimento; Shift sprint; Espaço pular/escalar/esquiva melee; Ctrl stealth; C olhar atrás.
- F veículo; E ação contextual/acessório; Tab segurado roda de armas; scroll troca arma e, mirando sniper/câmera, zoom; `[`/`]` zoom opcional.
- RMB mirar, LMB atirar, Q cobertura, G granada, R recarregar/golpe leve, O golpe pesado, Caps habilidade/foco, Z radar/objetivo, V câmera, P/Esc pausa, M menu de interação (Online), celular seta cima, T chat, Y chat equipe, B apontar.
- Veículo W/S/A/D, Espaço freio de mão, E buzina, H farol, Q roda de rádio, R câmera cinematográfica, X abaixar, rádio `,`/`.`, Caps sprint bicicleta, Shift/Ctrl inclinar moto.
- Aéreo W/S throttle, A/D leme, numpad pitch/roll, G trem, E gancho/VTOL, Espaço/LMB fogo.
- Paraquedas WASD, F abrir/soltar, Q/E freios, Shift precisão, X fumaça.
- Celular setas, Enter confirmar, Backspace voltar, Espaço especial, scroll rola lista.

## Adaptações lógicas para GTA VI / Miguel

| Ação | Tecla v20 | Justificativa |
|---|---|---|
| Frente/trás/esquerda/direita | W/S/A/D | GTA V e padrão PC; S nunca L2 a pé |
| Correr | Shift segurado | GTA V sprint; pulso ✕ só andando, nunca mirando |
| Pular/escalar/esquiva | Espaço | GTA V jump/climb/melee dodge |
| Agachar/stealth | Ctrl | GTA V stealth; C liberado para olhar atrás |
| Olhar atrás | C ou Mouse4 | GTA V C; Mouse4 é alias natural |
| Interagir/pegar/contexto | E | GTA V context action; prompt △ de item |
| Entrar/sair veículo | F | GTA V; prompt △ de veículo |
| Conversar/cumprimentar | T | Talk; GTA V T é chat, mesma família social |
| Mapa | M segurado | Miguel/modern; GTA V M é interação, por isso subopções vão para Y/I |
| Pausa/options | Esc ou P | GTA V P pause; Esc padrão PC |
| Roda de armas | Tab segurado | GTA V |
| Scroll sem mirar | ↑ seguinte / ↓ anterior | Direção GTA V mouse wheel |
| Scroll mirando ADS/sniper | ↑ zoom in / ↓ zoom out | GTA V sniper/camera zoom; `[`/`]` opcional |
| Scroll mapa/menu/celular | zoom/navegar/roda lista | Contexto, nunca troca arma |
| Mirar/atirar | RMB/LMB | Invariante de combate; nenhum clique abre mapa/roda/cover |
| Cobertura | Q | GTA V cover; separado do mouse |
| Granada/explosivos/parceiro | G, segurar menu | GTA V grenade; parceiro é extensão lógica |
| Recarregar/golpe leve | R | GTA V reload/light melee |
| Ameaçar/golpe | V | GTA VI novo; desvio consciente: GTA V V=câmera |
| Câmera | Mouse5 | Compensa V ameaçar; botão lateral natural |
| Golpe pesado | O | GTA V heavy melee |
| Foco/habilidade | Caps | GTA V special ability, todas camadas |
| Objetivo/radar | Z | GTA V radar zoom/info |
| Celular | ↑ | GTA V phone; P fica pausa |
| Inventário/subopções | I, Y alias | I=Inventory padrão PC; Y segurado subopções |
| Apontar/gesto | B a pé | GTA V point; B em veículo troca modo |
| Ombro/abaixar veículo | X | X shoulder a pé, duck no carro |
| Trajetória/zoom throw | Mouse3 | Clique do meio natural |
| Carro | W/S/A/D, Espaço, E, H, `,`/`.`/`/` | GTA V dirigir/buzina/farol/rádio; U segurado porta-malas/menu veículo VI |
| Moto/bike | Shift sprint/inclinar, Ctrl inclinar trás | GTA V lean; Caps foco, não sprint |
| Avião/heli | W/S, A/D, setas pitch/roll, G, E | GTA V, trocando numpad distante por setas com alias numpad |
| Nadar | Shift rápido, Espaço superfície, Q mergulhar | Extensão lógica dos botões do jogo |
| Paraquedas | WASD, F, Q/E, Shift | GTA V; depende do prompt/contexto do jogo |
| Menu | setas/WASD, Enter, Backspace/Esc, scroll | Navegação PC; seta é D-pad, não zoom principal |

## Bloqueante de combate

Miguel relatou arma na mão: W atirava, RMB abria roda/mapa, LMB pegava cover, R recarregava. Assinatura de layer veículo presa a pé: W=R2, RMB=L1 roda, LMB=R1 cover/fire veículo. Correções v20:

- Se o jogo diz `in_vehicle == 0`, bridge força layer a pé mesmo sem controle auto-layer completo (`game_on_foot_rescue`).
- A pé: WASD só movimento, RMB=L2 mirar, LMB=R2 atirar, R recarregar, Q cover, Tab roda, M mapa.
- Drive-by real no carro continua RMB+LMB = L1+R1; não confundir com combate a pé.
- Teste sequência completa com arma no `test_kbm.c`.

## Pendências honestas

- Botões exatos de ações VI novas (inventário, gestos, paraquedas, subopções) dependem da tela de controles/prompt do jogo de Miguel; mapa usa saída DualSense mais provável e legenda, sem inventar promessa.
- Mapa/menu/celular sem hook são indistinguíveis em alguns titles; scroll D-pad serve zoom/navegação/lista.
- Prompts HUD dentro do GTA ainda são ícones PlayStation; inject futuro por title/versão/assinatura.
- Frame generation fora.

## Gate 3 agentes — rodadas

- Rodada 1 Agente1: REPROVADO. Touchpad só mapa, E sequencial, Shift sem Cross, RMB veículo/bike/air não L2, setas D-pad, experimentais isolados.
- Rodada 1 Agente2: REPROVADO como final, aprovável para teste com bloqueantes 1–6. Correções aplicadas: E L1→△→✕ isolado/latch, segurar E/T Talk L2, M só touchpad, ↓ D-pad a pé, Shift clique L3 hipótese, RMB veículo pulso L1 + drive-by L1+R1, Mouse5/Y/I/U experimentais após segurar 300 ms, fila prioridade combate, matriz regenerada.
- Scroll arma mantém L1+D-pad até evidência do Miguel; RS slot especulativo não substitui base.
- Nadar/paraquedas/moto: por prompt/layer existente, não confirmado como layer próprio.
