# LUNA KBM VI v76 — teste de saúde da roda do mouse (qualidade PC)

KBM 0.94.0 · Title PPSA51258 · PKG pretendido Jogos 01.076.000.
Base v75 intacta (ELF v75 conferido antes e depois:
`6a3f0215abb1c031ecda4b6d57c4148123a17f52f649bf11d25a9d71f5d4d0de`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71–v73
entregaram o anti-judder opcional/adaptativo/lembrado, a v74
mediu o tremor do mouse parado, a v75 mediu a saúde do clique;
a v76 mede a saúde do encoder da roda.

## Gap real que a v76 fecha

Encoder de roda gasto de mouse genérico vira dois defeitos que
parecem configuração: estalo para trás no meio do giro (arma
pula pro lado errado, zoom inverte — reverse) e estalo dobrado
(pula uma arma, zoom pula dois — double). No GTA a roda troca
de arma sem mirar e dá zoom mirando, então os dois defeitos
batem direto no gameplay. Nada separava isso de DPI errado
(v69), aceleração do hardware (v70), degrau de tick (v71–v73),
tremor parado (v74) ou switch do clique (v75), e mexer em
sensibilidade não conserta encoder.

## Melhoria real

- **Novo módulo puro `kbm_v76.*`** (sem alocação, host-testado):
  sessão guiada na tela `/test`, alimentada pelo delta cru da
  roda + byte de botões no mesmo ponto das sessões
  v69/v70/v74/v75. Iniciar, girar devagar (1 estalo por
  segundo) 10 estalos num sentido e 10 de volta no contrário.
  O primeiro sentido visto define a primeira metade (para cima
  ou para baixo tanto faz). Carência de 0,5 s ignora o clique
  que iniciou e a mão assentando. Conclui sozinho após o
  último estalo + janela de conferência de 500 ms (pega estalo
  extra/reverso depois da contagem; evento na janela reinicia
  a conferência, com teto de 5 s).
- **Veredito pelos eventos**, nas mesmas unidades que o motor
  consome (1 unidade = 1 passo): `scroll_clean` (10 + 10 sem
  extra), `reverse_suspected` (≥2 estalos contra o sentido da
  metade), `double_suspected` (≥2 extras: report com 2–3
  passos num estalo devagar, ou estalo extra ≤120 ms depois do
  pretendido), `scroll_fault_suspected` (os dois juntos),
  `inconclusive_repeat` (um evento só pode ser o dedo
  balançando a roda — nunca chute). Estalo reverso é contado,
  nunca subtraído da contagem pretendida.
- **Portões fail-closed nomeados**: girar rápido demais para
  separar do defeito (estalos pretendidos a 121–349 ms, ou
  report com >3 passos) = `refused_too_fast`, apertar botão no
  meio = `refused_button_pressed`, nunca girar =
  `refused_no_scroll`, não completar a metade no tempo =
  `refused_timeout`, estalo deliberado depois da contagem =
  `refused_extra_steps`, parar incompleto =
  `refused_incomplete`.
- **Nada aplicado**: nenhum filtro/debounce de scroll entra
  (ele comeria giro rápido legítimo e somaria latência). O
  conserto nomeado na tela é físico: limpar/trocar o mouse ou
  tirar arma/zoom da roda, e repetir para confirmar.
- **API/UI/log**: endpoint token-gated `/api/scroll_test` só
  diagnóstico (padrão v75 `/api/click_test`);
  `/api/prompt_icons_state` expõe `v35.v76`; tela `/test` ganha
  a linha **saúde da roda v76** (veredito, estalos x+x/10, para
  trás, extras, menor intervalo, próximo passo) + botões
  iniciar/parar/cancelar; log `v76 scroll ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v75, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v76.c`: **100 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — sessão
  limpa ponta a ponta nos dois sentidos (para baixo e para
  cima primeiro), roda/botão ignorados na carência, reverso ×2
  na primeira e na segunda metade, um evento só inconclusivo,
  burst ×2 (incl. fronteira 120 ms), multi-step 2–3 ×2,
  reverso+burst juntos, burst/reverso na janela de
  conferência com reinício da janela, estalo extra deliberado,
  rápido demais (fronteiras 121/349/350 ms), report girado
  (>3 passos, incl. `INT32_MIN` sem UB), botão apertado,
  nunca girar (fronteira do timeout), timeout de metade,
  parar incompleto, parar na conferência julgando,
  cancelar/feed ignorado, `not_collected` honesto.
- Suíte host completa + HTTP (asserts novos de `v35.v76` e do
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v76/.sdk`): exit 0, ver
  `logs/build-v76.log`. Regressões v24–v75 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.423.168 bytes, SHA-256
  `3515af7dbafa8a098f5e7f011840cb5994b370d6881ef1d1ea72c42734d38d7d`;
  diag 3.271.440 bytes, SHA-256
  `92b7f7f8d5e294d9b9412d39fc0a6e2f6b49e7aed54c9d685735787188657ff8`.
  Imports UND idênticos aos da v75 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~389 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.076.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v76/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v76) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum teste de roda rodou no console ainda**: esperado
  `scroll_clean` com o mouse genérico dele; se der reverso ou
  dobrado, a tela nomeia o conserto físico e repetir depois
  dele prova a causa. A foto da linha v76 com o veredito é a
  prova.
- O teste mede a roda nas unidades que o motor já consome
  (1 unidade = 1 passo de arma/zoom). Mouse de alta resolução
  que reporta frações de estalo já chegaria assim ao motor
  hoje; a v76 não muda essa escala, só julga os eventos.
- Um evento só é inconclusivo de propósito: dedo balançando a
  roda entre estalos e encoder começando a falhar são
  indistinguíveis numa ocorrência.
- A v76 não muda sensibilidade, mapeamento, scroll nem a mira:
  WASD/E/F/M/R e mouse iguais à v75; é diagnóstico, não filtro.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v75.
