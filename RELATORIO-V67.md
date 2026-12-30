# LUNA KBM VI v67 — idade do movimento raw no flush (qualidade PC)

KBM 0.85.0 · Title PPSA51258 · PKG pretendido Jogos 01.067.000.
Base v66 intacta (ELF v66 conferido antes e depois:
`bb749a36f1921ae6e8cf8559cfdf54d7d092ba4bd7a4f9183b224e7c991ff26a`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 mediu o tick do injetor; a v67
mede o outro lado do mesmo atraso: quão velho o movimento do
mouse está quando o tick entrega na câmera.

## Gap real que a v67 fecha

Até a v66, o acumulador raw carimbava cada report em
milissegundos inteiros e o drain descartava os carimbos. Se a
câmera parecia atrasada, não havia como separar "movimento
esperou no lote" (polling do mouse mais lento que o tick de
250 Hz, fase entre polling e tick, buffer durante HOLD) de
"tick acordou atrasado" (v66) ou "frame do jogo atrasado".
O descarte por movimento velho também trabalhava com ±1 ms de
resolução.

## Melhoria real

- **Acumulador em ns** (`kbm_v26_accum_add_ex/drain_ex`): cada
  report é carimbado em ns e cada drain reporta a idade do lote
  entregue — report mais velho, mais novo e média ponderada por
  counts (um flick grande pesa mais que um report de 1 count;
  lote de counts zero cai para a média simples). Carimbo no
  futuro (relógio andou para trás) lê idade 0 e é contado,
  nunca negativo. A fronteira de descarte ficou exata:
  250,000 ms entrega, 250,001 ms descarta. Conservação
  fed = delivered + dropped + pending intacta; as APIs em ms
  seguem como wrappers (testes v26 sem mudança).
- **Módulo puro `kbm_v67.*`** (sem alocação, host-testado):
  janela de 5 s + acumulado de flushes, reports/janela, reports
  por flush, maior lote, idade mais-velho/ponderada p50/p95/máx
  por histograma (overflow reporta o máximo real), média
  ponderada e descartados por velho.
- **Veredito honesto, causa nomeada só com evidência**:
  `fresh` (idade ponderada p95 dentro de um tick) / `batched`
  (espera mais de um tick no lote — conferir polling na linha
  v47) / `delayed` (movimento velho chega na câmera: buffer do
  HOLD ou engasgo antes do flush) / `stale_dropped` (movimento
  descartado por velho, sinal mais forte) / `warming_up` /
  `waiting_raw`. Host sem flush raw = `not_collected`.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v67`;
  tela `/test` ganha a linha **idade do movimento v67**
  (veredito, Hz, reports/janela, por flush, idade ponderada e
  mais-velho p95, descartados, próximo passo em português
  simples); log `v67 rawage ...` na mesma cadência do INJECT.
  Estado escrito só pela thread do injetor, lock próprio breve
  uma vez por flush raw, nunca aninhado em `g_lock`.
- **Sem filtro novo**: a mira crua 1:1 entrega exatamente os
  mesmos counts da v66 — sem suavização, sem anti-judder
  forçado, sem mudança de sensibilidade/mapeamento.

## Testes (VM)

- `tests/test_v67.c`: **42 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — idade do
  lote (mais velho/mais novo/ponderada exata), fronteira de
  descarte em ns, carimbo futuro, lote zero, drain vazio,
  vereditos fresh/batched/delayed/stale/warming/waiting,
  janela de 5 s rolando com recuperação, 60 Hz lendo fresco
  contra período de 16,6 ms, taxa desconhecida = 250.
- Suíte host completa + HTTP (asserts novos de `v35.v67`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v67/.sdk`): exit 0, ver
  `logs/build-v67.log`. Regressões v24–v66 verdes; i18n parity
  PASS à parte. Memória antes do build: ~1,4 GiB disponíveis,
  só sistema/runtime — nada encerrado.
- ELF bridge 3.272.304 bytes, SHA-256
  `3392cf29477f83529270b7829949add9b003b3c8d32ff1029158960d5e205709`;
  diag 3.136.344 bytes, SHA-256
  `5a54054b2e08181bc039deb78851a603cb6d4c1742febb4992b0fa43d953cffb`.
  Imports UND idênticos aos da v66 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.067.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v67/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v67) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma idade medida no console ainda**: esperado dentro do
  GTA, mexendo o mouse, linha **idade do movimento v67** com
  `veredito=fresh` (ou `warming_up` nos primeiros segundos).
  Mouse genérico de 125 Hz contra tick de 250 Hz pode ler
  `batched` de forma legítima — a foto das linhas v67+v66+v47
  juntas é que separa polling de tick de buffer.
- A v67 não muda sensibilidade, mapeamento nem mira:
  WASD/E/F/M/R e mouse iguais à v66. Anti-judder opcional e
  calibração DPI seguem na faixa v66–80, sem filtro forçado na
  mira crua.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v67 (01.067.000) por cima; abrir a LUNA.
2. Enter abre o GTA; jogar ~1 min mexendo a câmera sem parar
   (círculos e flicks).
3. F10/F11: foto das linhas v51, v53–v66 e **v67**, e exportar
   o JSON de `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v66.
