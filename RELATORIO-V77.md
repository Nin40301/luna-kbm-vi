# LUNA KBM VI v77 — teste de saúde do botão de mirar / direito (qualidade PC)

KBM 0.95.0 · Title PPSA51258 · PKG pretendido Jogos 01.077.000.
Base v76 intacta (ELF v76 conferido antes e depois:
`3515af7dbafa8a098f5e7f011840cb5994b370d6881ef1d1ea72c42734d38d7d`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71–v73
entregaram o anti-judder opcional/adaptativo/lembrado, a v74
mediu o tremor do mouse parado, a v75 mediu a saúde do clique
esquerdo, a v76 mediu a saúde do encoder da roda; a v77 mede a
saúde do switch do botão direito, o de mirar.

## Gap real que a v77 fecha

O botão direito é o que fica segurado mirando (ADS). Switch
direito gasto de mouse genérico vira dois defeitos que parecem
configuração: a mira solta sozinha segurando o botão (dropout)
e um clique direito registra duas vezes ao soltar (bounce, a
mira entra de novo sozinha). Os dois leem exatamente como
"câmera/mira inconsistente" — a queixa central do Miguel — e
nada separava isso de DPI errado (v69), aceleração do hardware
(v70), degrau de tick (v71–v73), tremor parado (v74), switch
do clique esquerdo (v75) ou encoder da roda (v76). Mexer em
sensibilidade não conserta switch.

## Melhoria real

- **Novo módulo puro `kbm_v77.*`** (sem alocação, host-testado):
  sessão guiada na tela `/test`, alimentada pelo byte cru de
  botões no mesmo ponto das sessões v69/v70/v74/v75/v76.
  Iniciar, segurar o botão direito ~3 s (como mirando), soltar
  e clicar com o direito 10 vezes devagar (1 por segundo).
  Carência de 0,5 s ignora o clique que iniciou; conclui
  sozinho após o 10º clique + janela de conferência de 300 ms
  (pega clique extra sozinho depois da contagem). Só o bit do
  botão direito (bit1) é julgado.
- **Veredito pelos eventos**: `aim_clean` (segurou firme, 10
  cliques sem extra), `aim_dropout_suspected` (≥2 soltadas
  curtas segurando a mira), `aim_bounce_suspected` (≥2
  pressões extras ≤120 ms depois de soltar),
  `aim_fault_suspected` (os dois juntos),
  `inconclusive_repeat` (um evento só pode ser o dedo — nunca
  chute).
- **Portões fail-closed nomeados**: soltar antes dos 3 s =
  `refused_released_early`, clicar rápido demais para separar
  do defeito = `refused_too_fast`, outro botão no meio
  (inclusive o esquerdo sozinho, que não é mirar) =
  `refused_other_button`, nunca segurar = `refused_no_hold`,
  não completar no tempo = `refused_timeout`, clique virando
  segurar = `refused_click_held`, parar incompleto =
  `refused_incomplete`.
- **Nada aplicado**: nenhum debounce/filtro entra na mira
  (ele comeria toque rápido legítimo de mirar e somaria
  latência). O conserto nomeado na tela é físico: limpar/
  trocar o mouse ou passar mirar para um botão são, e repetir
  para confirmar.
- **API/UI/log**: endpoint token-gated `/api/aim_test` só
  diagnóstico (padrão v75 `/api/click_test`, v76
  `/api/scroll_test`); `/api/prompt_icons_state` expõe
  `v35.v77`; tela `/test` ganha a linha **saúde do botão de
  mirar v77** (veredito, cliques x/10, extras, soltando
  segurando, menor intervalo, próximo passo) + botões
  iniciar/parar/cancelar; log `v77 aim ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v76, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v77.c`: **132 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — sessão
  limpa ponta a ponta, clique de início ignorado na carência,
  segurar desde a carência contando como o segurar, reports
  duplicados sem efeito, bounce ×2 (incl. fronteira 120 ms),
  bounce na janela de conferência, um evento só inconclusivo,
  dropout ×2 segurando, dropout+bounce juntos, soltar cedo,
  soltar perto dos 3 s sem virar dropout, rápido demais,
  bounce segurado virando clique rápido recusado, outro botão
  (esquerdo sozinho não conta como mirar; lateral durante o
  segurar), nunca segurar, timeout, parar incompleto, durações
  de clique min/máx/média, `not_collected` honesto.
- Suíte host completa + HTTP (asserts novos de `v35.v77` e do
  endpoint `/api/aim_test` recusando no host) + patch via
  `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v77/.sdk`): exit 0, ver
  `logs/build-v77.log`. Regressões v24–v76 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.435.176 bytes, SHA-256
  `11e7ef6019d856b88829eba7d01ea3d761a9d217167200c393c30a30ee61b09b`;
  diag 3.316.320 bytes, SHA-256
  `806baf2f1a09c6509c888f7a8927e209e537a3752ebb6a923895d9d37d18d2f2`.
  Imports UND idênticos aos da v76 (99 símbolos, diff vazio).
  Warnings do build são os mesmos 16 pré-existentes da v76.
- Memória antes do build: ~397 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.077.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v77/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v77) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum teste do botão de mirar rodou no console ainda**:
  esperado `aim_clean` com o mouse genérico dele; se der
  soltando/dobrado, a tela nomeia o conserto físico e repetir
  depois dele prova a causa. A foto da linha v77 com o
  veredito é a prova.
- O teste mede só o botão direito, na mesma escala de eventos
  que o motor já consome. Um evento só é inconclusivo de
  propósito: dedo escorregando e switch começando a falhar são
  indistinguíveis numa ocorrência.
- A v77 não muda sensibilidade, mapeamento, scroll nem a mira:
  WASD/E/F/M/R e mouse iguais à v76; é diagnóstico, não filtro.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v76.
