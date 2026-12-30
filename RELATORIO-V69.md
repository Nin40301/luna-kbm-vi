# LUNA KBM VI v69 — DPI medido por arraste guiado (qualidade PC)

KBM 0.87.0 · Title PPSA51258 · PKG pretendido Jogos 01.069.000.
Base v68 intacta (ELF v68 conferido antes e depois:
`6fe03c76b8e959fdc64f91be4528c9b4447c87092e96bc3ea40f7ce1ffd40a4d`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento; a
v69 ataca a calibração: o DPI real do mouse.

## Gap real que a v69 fecha

A mira crua é forçada a 25 cm/360 **no DPI informado**
(`mouse_dpi` digitado, padrão 800). Mouse genérico cujo DPI real
não é o digitado escala a câmera inteira em silêncio: o cm/360
da tela vira ficção e "câmera lenta/inconsistente" não se separa
de DPI errado. Nada nunca mediu o mouse: a calibração guiada só
aceitava cm/graus medidos à mão.

## Melhoria real

- **Sessão de DPI medido** (módulo puro `kbm_v69.*`, sem
  alocação, host-testado): informar uma distância reta conhecida
  (5–50 cm, régua/mousepad), iniciar, arrastar o mouse só na
  horizontal uma vez, parar. O bridge alimenta os counts crus
  dx/dy que já decodifica; `DPI medido = |Σdx| / distância`.
- **Portões de qualidade fail-closed**: ≥300 counts, retidão
  |Σdx|/Σ|dx| ≥90% (ir e voltar derruba), deriva |Σdy|/|Σdx|
  ≤15% (arraste diagonal), 300 ms–30 s, resultado em
  100–32000 DPI. Arraste que falha é recusado **com nome**
  (`refused_too_short/too_fast/not_straight/drift/timeout/
  distance/dpi_range`), nunca vira chute médio. Jitter abaixo de
  2 counts não arma o relógio.
- **Nada aplicado sozinho**: a tela mostra medido × informado e
  o desvio em %; só o botão explícito **Aplicar DPI medido**
  (endpoint token-gated `/api/dpi_calibrate`, confirmação na UI)
  escreve `mouse_dpi` no perfil GTA VI e persiste pelo mesmo
  caminho de digitar o DPI. Recusado nunca aplica.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v69`;
  tela `/test` ganha a linha **DPI medido v69** (veredito,
  medido, informado, desvio, counts, retidão, deriva, próximo
  passo em português simples) + campo de distância e botões
  iniciar/parar/aplicar; log `v69 dpi calibrate ...` no parar e
  no aplicar.
- **Sem símbolo novo** (imports UND idênticos aos da v68) e sem
  filtro/suavização: a mira crua 1:1 entrega os mesmos counts;
  só o DPI pelo qual o cálculo cm/360 divide vira verdade.

## Testes (VM)

- `tests/test_v69.c`: **52 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — matemática
  exata (6300 counts/10 cm = 1600 DPI, desvio +100% contra 800),
  arraste para a esquerda, portões distância/curto/rápido/
  retidão/deriva/timeout/faixa, jitter não arma, cancelamento,
  sugestão arredondada e desvio com sinal.
- Suíte host completa + HTTP (asserts novos de `v35.v69`,
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v69/.sdk`): exit 0, ver
  `logs/build-v69.log`. Regressões v24–v68 verdes; i18n parity
  PASS à parte.
- ELF bridge 3.307.480 bytes, SHA-256
  `aa8a7956d7106fa7a1a7fde045431b2b398ae26aec69916cab08bb4f7a81d2f4`;
  diag 3.172.200 bytes, SHA-256
  `50c71bd5278df9f3ad687096d1a5771568b614eeef8a047ce7c13c321b52894b`.
  Imports UND idênticos aos da v68 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.069.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v69/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v69) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum arraste medido no console ainda**: esperado, com
  régua de 10 cm e arraste reto, linha **DPI medido v69** com
  `veredito=measured_ok` e o DPI real do mouse genérico do
  Miguel — se o desvio contra o informado for grande, era uma
  causa escondida da câmera fora do cm/360 prometido.
- A precisão depende da distância informada ser a distância
  real do arraste; distância maior (20–30 cm) erra menos.
  Aceleração do próprio mouse (se o hardware tiver) contamina a
  medida — arraste em velocidade média e constante.
- A v69 não muda sensibilidade nem mapeamento por si: WASD/
  E/F/M/R e mouse iguais à v68 até ele aplicar o DPI medido.
  Anti-judder opcional segue na faixa v66–80, sem filtro forçado
  na mira crua.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v69 (01.069.000) por cima; abrir a LUNA.
2. Na tela do teste, medir 10 cm retos no mousepad, iniciar a
   calibração de DPI, arrastar só na horizontal e parar.
3. Foto da linha **v69** (medido × informado); aplicar só se
   fizer sentido, jogar ~1 min e dizer se a câmera mudou.
4. Foto das linhas v51, v53–v68 e **v69** no F10/F11 + JSON se
   der. Rollback é o PKG v68 (ou digitar o DPI antigo).
