# Análise Suspect v3.0.1 + TrueKeys para LUNA KBM VI v24

Data: 2026-12-29. Fontes públicas consultadas sem baixar build/assets do GTA e sem executar código de terceiros.

## Fontes

- Suspect v3.0.1: https://github.com/DKSus17/Suspect/releases/tag/v3.0.1
- Suspect: https://github.com/DKSus17/Suspect
- TrueKeys: https://github.com/FiveNine/truekeys

## Licenças

- Suspect: GPL-3.0 no repositório; release declara GPL-3.0-or-later para o conjunto e créditos separados. Suspect Native é versão modificada de Darner (GPL-3.0-or-later).
- TrueKeys: release do Suspect credita FiveNine, GPL-3.0-only; README do TrueKeys declara GPL-3.0, exceto terceiros em THIRD-PARTY.md. Kenney Input Prompts CC0; editor ClearW0lf GPL-3.0-or-later; DejaVu/Bitstream Vera.
- Conclusão: estudar arquitetura e recriar é legítimo. Copiar código só com GPL compatível, crédito, avisos e fonte correspondente. Endereços/offsets/assinaturas da build Xbox/PC não são reaproveitáveis no PS5 e não devem ser transplantados.

## O que o Suspect realmente faz

Suspect é launcher + dois engines para rodar cópia própria do jogo no PC. Na v3.0.1, o ponto de teclado/mouse não é uma invenção isolada do Suspect: os créditos apontam TrueKeys, de FiveNine, como controles de teclado e mouse, com keycaps Kenney CC0 e editor de bindings.

Portanto, para a LUNA, o material útil é principalmente TrueKeys + integração: um único dono do input, desligar o modo KBM concorrente do host, prompts por estado e editor de bindings ao vivo.

## Arquitetura TrueKeys aprendida

1. **Não fingir controle.** Cada tecla envia ações próprias do jogo para o estado atual do jogador: a pé, mirando, roda, carro, moto, bicicleta, barco, heli, avião, passageiro, menu/mapa, minigames.
2. **Entrada antes do jogo.** No PC, runtime entra por DLL stand-in no lugar do loader FidelityFX, preservando original e encaminhando exports. Isso não se aplica ao PS5; o equivalente LUNA é payload residente já carregado antes do GTA, com gate de title/versão/assinatura.
3. **Bindings nativos.** A maioria das teclas usa o dispositivo teclado/mouse que o próprio sistema de controles do jogo já conhece: anexa esse device aos controles do jogador e troca a lista de fontes de cada ação para a tecla. O jogo decide contexto/ativo. Isso evita sequência cega L1→triângulo→X.
4. **Ações dirigidas.** O restante é publicado por frame para leitores de ação: valor atual, valor anterior e histórico curto, para just-pressed, hold, double-tap e pressão. Hooks só em call sites conferidos por bytes/prologo da build suportada.
5. **Mouse cru de verdade.** Thread dedicada lê raw input relativo, acumula dx/dy como par atômico sem rasgar diagonal, limpa em perda de foco e injeta no look input da própria câmera, 1:1, sem stick, deadzone ou curva. Sensibilidades separadas: geral, ADS, veículo, vertical, zoom por FOV, roda/minigame.
6. **Prompts reais.** Biblioteca GFx própria `input_icons_truekeys.gfx`, gerada do zero, servida a todos os movies UI que pedem `input_icons.gfx`; hooks trocam número do ícone do botão pelo keycap da tecla ligada à ação naquele estado. Também cobre token resolver, hint widget, gauges e grupos. Keycap segue binding, não legenda fixa.
7. **Estado/contexto.** Seções com herança e layers: foot, aim, melee, wheel, vehicle/car/motorbike/bicycle/boat/heli/plane/passenger, menu/map/radio/talk/minigame. Sintaxe tap/hold/short/toggle/layer/level/weapon/key alias.
8. **Um dono do input.** `host_pad=auto`: KBM derruba pad do host; controle real assume após silêncio; qualquer tecla/clique/roda/movimento claro devolve ao KBM. Ao trocar fontes, marca listeners para refiling, evitando crash de listener velho.
9. **Pressão analógica onde importa.** Meter de pressão para gatilhos, throttle W em nível configurável e rampa opcional de carro. Lean de moto/bike ainda usa stick porque ação sozinha não inclina: gap conhecido.
10. **Diagnóstico.** Dump de controles por contexto, árvore de foco de menus, scan de nomes INPUT_, timeline de input, logs opt-in, status file e rollback de config inválida.

## Mapeamento: lições diretas para LUNA

- F entra/sai veículo; E interage/pega/conversa por tap/hold separados, sem entrar no carro por acidente.
- Tab roda; scroll troca arma sem mirar, zoom mirando; números 1–9 slots/classes, repetir avança item.
- R recarrega; segurar R melee/grab conforme arma; LMB só atira com arma, soca sem arma.
- Q cover e menu veículo/rádio; E lock-on/talk em veículo; G buzina/positivo; H farol/negativo.
- W acelera por nível de pressão, S freia/ré, A/D direção; Espaço freio de mão; vírgula/ponto rádio.
- Mapa/menu com mouse hover/click/wheel, setas D-pad, Q/E abas, R marcador/opção.
- Ações novas/minigames têm layer própria: lockpick, pesca, sinuca, arcade, celular, foto, pressão, porta-malas/rádio/subopções.

## O que não reaproveitar

- DLL stand-in Windows, WM_INPUT, endereços fixos, hashes, offsets, nomes internos derivados da build Xbox e biblioteca GFx pronta.
- Qualquer asset/código do jogo, build vazada ou pacote de origem desconhecida.
- Promessa de apagar DualSense: TrueKeys mantém controle real como device alternável e usa ações do jogo; não remove a base de controle.

## Plano v24 LUNA

1. **Action-first no PS5:** mapear inventário de ações por contexto e separar native-like, driven-action e pad-fallback. Cada tecla com uma função lógica; E/F nunca duplicados.
2. **Mouse raw contínuo:** acumulador dx/dy atômico, drain por frame do jogo, sem clamp por eixo, sem filtro padrão, cm/360 + ADS/Y/zoom FOV, indicador de queda com motivo e timeline curta exportável.
3. **Ícones reais por binding:** biblioteca keycap própria, troca por estado/ação, um prompt por vez com assinatura e rollback; legenda só fallback declarado.
4. **Um dono do input:** DualSense físico/virtual, menu PS e ajustes com arbitragem e quiet period; retorno do menu sem layer presa.
5. **Pressão/throttle:** W/S analógicos por nível, rampa configurável, lean moto/bike tratado como eixo, não botão.
6. **Editor ao vivo:** bindings por estado, follow-game, highlight de tecla, presets, backup/rollback e status sem gravar keystrokes.
7. **Gates:** title/versão/assinatura antes de hook; desconhecido = KBM virtual seguro, sem inject; testes de sequência e checklist mensurável no console.
