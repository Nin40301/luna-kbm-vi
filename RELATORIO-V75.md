# LUNA KBM VI v75 — teste de saúde do clique (qualidade PC)

KBM 0.93.0 · Title PPSA51258 · PKG pretendido Jogos 01.075.000.
Base v74 intacta (ELF v74 conferido antes e depois:
`186329f3604a9c2ff33ee63f1a28411440ea25e279d2dbe8b18c8c49abde39b7`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71–v73
entregaram o anti-judder opcional/adaptativo/lembrado, a v74
mediu o tremor do mouse parado; a v75 mede a saúde do clique.

## Gap real que a v75 fecha

Switch gasto de mouse genérico vira dois defeitos que parecem
mira: um clique registra dois (tiro/ADS pisca, menu dispara
dobrado — bounce) e o botão solta sozinho segurando (fogo
automático ou mira cortam no meio — dropout). Nada separava
isso de DPI errado (v69), aceleração do hardware (v70),
degrau de tick (v71–v73) ou tremor parado (v74), e mexer em
sensibilidade não conserta switch.

## Melhoria real

- **Novo módulo puro `kbm_v75.*`** (sem alocação, host-testado):
  sessão guiada na tela `/test`, alimentada pelo byte de botões
  cru no mesmo ponto das sessões v69/v70/v74. Iniciar, segurar
  o botão esquerdo por ~3 s, soltar e clicar 10 vezes devagar
  (1 por segundo). Carência de 0,5 s ignora o clique que
  iniciou o teste; segurar além da carência já conta como o
  segurar. Conclui sozinho após o 10º clique + janela de
  conferência de 300 ms (pega clique extra depois do último).
- **Veredito pelos eventos**: `click_clean` (segurou firme, 10
  cliques sem extra), `bounce_suspected` (≥2 pressões extras
  ≤120 ms depois de soltar), `hold_dropout_suspected` (≥2
  soltadas curtas segurando), `click_fault_suspected` (os dois
  juntos), `inconclusive_repeat` (um evento só pode ser o
  dedo — nunca chute).
- **Portões fail-closed nomeados**: soltar antes da hora =
  `refused_released_early`, clicar rápido demais para separar
  do defeito (intervalo 121–349 ms, ou "extra" segurado como
  clique de verdade) = `refused_too_fast`, outro botão no
  meio = `refused_other_button`, nunca segurar =
  `refused_no_hold`, não completar = `refused_timeout` /
  `refused_incomplete`, clique que vira segurar =
  `refused_click_held`.
- **Nada aplicado**: nenhum filtro de debounce entra (ele
  comeria clique rápido legítimo e somaria latência). O
  conserto nomeado na tela é físico: limpar/trocar o mouse ou
  passar atirar/mirar para um botão são, e repetir para
  confirmar.
- **API/UI/log**: endpoint token-gated `/api/click_test` só
  diagnóstico (padrão v74 `/api/jitter_test`);
  `/api/prompt_icons_state` expõe `v35.v75`; tela `/test` ganha
  a linha **saúde do clique v75** (veredito, cliques x/10,
  extras, soltando segurando, menor intervalo, próximo passo)
  + botões iniciar/parar/cancelar; log `v75 click ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v74, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v75.c`: **124 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — sessão
  limpa ponta a ponta, clique de iniciar ignorado na carência,
  segurar além da carência, reports duplicados, bounce ×2
  (incl. fronteira 120 ms e extra depois do 10º clique), um
  evento só inconclusivo, dropout ×2 segurando, os dois
  defeitos juntos, soltar cedo (ficando solto e reapertando
  tarde), soltar no fim do segurar como conclusão,
  rápido demais, "extra" segurado como clique, outro botão,
  nunca segurar, timeout, clique-segurar, parar incompleto,
  parar na conferência julgando, cancelar/feed ignorado,
  estatísticas de duração do clique, `not_collected` honesto.
- Suíte host completa + HTTP (asserts novos de `v35.v75` e do
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v75/.sdk`): exit 0, ver
  `logs/build-v75.log`. Regressões v24–v74 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.394.552 bytes, SHA-256
  `6a3f0215abb1c031ecda4b6d57c4148123a17f52f649bf11d25a9d71f5d4d0de`;
  diag 3.259.744 bytes, SHA-256
  `676bd39c1f4041b2c7a4d5dd6b8d264bba4897b30b47f25cb341721c2c69dfd7`.
  Imports UND idênticos aos da v74 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~429 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.075.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v75/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v75) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum teste de clique rodou no console ainda**: esperado
  `click_clean` com o mouse genérico dele; se der bounce ou
  dropout, a tela nomeia o conserto físico e repetir depois
  dele prova a causa. A foto da linha v75 com o veredito é a
  prova.
- O teste mede só o botão esquerdo (atirar); o direito (mirar)
  usa o mesmo desenho de switch, mas não foi medido — se o
  esquerdo der limpo e a mira ainda cortar, o próximo passo é
  repetir o desenho para o direito.
- Um evento só é inconclusivo de propósito: dedo escorregando
  e switch começando a falhar são indistinguíveis numa
  ocorrência.
- A v75 não muda sensibilidade, mapeamento nem a mira: WASD/
  E/F/M/R e mouse iguais à v74; é diagnóstico, não filtro.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v74.
