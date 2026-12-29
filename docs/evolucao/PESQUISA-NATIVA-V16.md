# LUNA KBM VI v16 — sensação nativa de teclado/mouse (pesquisa)

Data: 2026-12-28. Pedido de Miguel: estudar como jogos PlayStation com
teclado/mouse nativo (Warzone, Fortnite) tratam mouse/teclado, eixos e
prompts como PC — objetivo é sensação nativa, não simulação meia-boca.

## Fronteira (obrigatória, registrada a pedido de Miguel)

- Nada de build, código, assets ou dados vazados/piratas de GTA VI, nem
  emulador pirata. O GTA de Miguel é comprado; só o sistema é desbloqueado.
- Só fontes públicas legítimas: documentação, comportamento publicamente
  descrito e repositórios públicos licenciados. Código aberto estudado é
  recriado/melhorado com crédito e licença quando aplicável (ver `NOTICE` e
  `THIRD_PARTY_LICENSES.md`). A LUNA é mod/adaptação de input: não contém
  código, assets, ícones nem arquivos do jogo e não sobrescreve arquivos
  do GTA.

## O que jogos nativos fazem (e a tradução para a LUNA)

Fontes primárias localizadas foram sobretudo de raw input (Microsoft);
páginas primárias Activision/Epic de sensibilidade KBM no console não
foram localizadas nesta rodada — o restante é fonte secundária/comunidade,
marcado como tal.

1. **Raw input, sem aceleração.** Microsoft Learn explica que `WM_INPUT`
   lê direto da pilha HID, sem ballistics/aceleração do ponteiro, enquanto
   `WM_MOUSEMOVE` aplica aceleração e é limitado à tela:
   https://learn.microsoft.com/en-us/windows/win32/dxtecharts/taking-advantage-of-high-dpi-mouse-movement
   e https://learn.microsoft.com/en-us/windows/win32/inputdev/using-raw-input
   → LUNA: caminho Mira 1:1 usa counts HID brutos, sem aceleração, sem
   smoothing pesado, sem deadzone de analógico, carry fracionário. O
   fallback analógico é rotulado como fallback (indicador na tela), nunca
   vendido como nativo.
2. **Sensibilidade em cm/360 + DPI, ADS separado.** Warzone/Fortnite têm
   sensibilidade principal, multiplicador ADS, Y separado e
   aceleração/smoothing desligáveis (fontes secundárias:
   https://gamerant.com/call-of-duty-modern-warfare-2-best-aim-sensitivity-settings-mouse-keyboard-controller/
   https://arielsdesk.com/learn/how-to-use-a-keyboard-and-mouse-on-ps5-or-xbox/).
   → LUNA: `sens` analógico × `raw_sens` Mira 1:1 separados desde a v15,
   presets, DPI/cm360, ADS/Y próprios, anti-jitter leve opcional e visível.
3. **Eixos com sinal padrão.** W3C Gamepad: eixos -1..1, esquerda
   negativo, cima negativo (https://www.w3.org/TR/2021/WD-gamepad-20210709/).
   → Engine: W ly=1 (frente), S ly=255 (trás), A lx=1, D lx=255, diagonais
   normalizadas (amplitude 90). Sem inversão de sinal — o bug relatado era
   layer/config, não eixo (ver relatório v16).
4. **Estado de dispositivo explícito e prompts dinâmicos.** Jogos nativos
   mostram prompts do último dispositivo e refletem remapeamento.
   → LUNA v16: tela de teste mostra perfil, layer (a pé/carro/moto/avião/
   menu PS), vetor WASD efetivo e legenda de prompts corrigida
   (F/E/Espaço/R/Ctrl-C/RMB/LMB/Q/Tab/scroll/números). A legenda ainda é
   estática (não reflete remapeamento/layer em tempo real) — pendência
   conhecida. Prompt dentro do
   GTA ainda é ícone PlayStation — inject é plano futuro, abaixo.
5. **Remapeamento completo com conflito por layer e perfis por contexto.**
   → LUNA: binds por layer (a pé/carro/moto/avião/menu), reparo de config
   antiga sem apagar remapeamento legítimo (ESDF preservado), movimento
   com prioridade sobre botão na mesma tecla.

## Base GTA V PC → GTA VI

Keymap GTA V PC (comunidade/manual; ex.
https://www.bisecthosting.com/blog/gta-v-controls-guide-pc-playstation-xbox-keyboard-mouse-gamepad
https://gtamaster.com/gta-5/100-percent-walkthrough/controls/):
WASD andar, Shift correr, Ctrl agachar, Espaço pular, F veículo,
E interagir, R recarregar, Q cobertura, Tab segurado roda de armas,
scroll troca arma anterior/seguinte, números selecionam slot, M mapa,
Esc pausa. No PlayStation, segurar L1 abre a roda e D-pad esquerda/direita
cicla armas; toque em L1 guarda a arma. A v16 traduz scroll/números para
macros temporizadas L1+D-pad e L1+analógico direito — hipótese de
implementação a validar no console, não comportamento comprovado do VI.

Ações do VI sem equivalente direto no V (subopções, porta-malas,
baixar/levantar, rádio/mídia, luta com quadrado+analógico para baixo =
armlock) foram mapeadas em teclas livres/contextuais (Y/T segurar,
vírgula/ponto, segurar /, [ ], Alt esquiva, S+R) e estão marcadas como
contextuais a validar no relatório v16. Nenhuma fonte vazada foi usada;
combos vêm do comportamento observável relatado por Miguel e de guias
públicos pós-lançamento.

## Inject de prompts (△→F, □→R, ○→Ctrl/C, L1→Tab, L2→RMB): plano

Não prometido na v16. Pré-requisitos, nesta ordem:

1. Title ID e versão exata do GTA de Miguel confirmados.
2. Identificar onde a build PS5 desenha prompts (suspeita Scaleform/GFx,
   não PNG solto) a partir de listagem/cópia local legítima, somente
   leitura, sem baixar assets de terceiros.
3. Um prompt por vez (primeiro △→F), patch em memória reversível ou
   overlay com cópia modificada só da interface, original intacto,
   assinatura conferida antes de escrever; versão desconhecida não injeta.
4. Prompts refletem o remapeamento atual, não só o padrão.
5. Fallback permanente: legenda/menu da LUNA (já na v16).

Detalhe anterior em `evolucao/PROMPTS-INJECT-OVERLAY-2026-12-28.md`.
