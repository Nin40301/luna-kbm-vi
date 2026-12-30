# LUNA KBM VI v78 — teste de flick rápido / sensor (qualidade PC)

KBM 0.96.0 · Title PPSA51258 · PKG pretendido Jogos 01.078.000.
Base v77 intacta (ELF v77 conferido antes e depois:
`11e7ef6019d856b88829eba7d01ea3d761a9d217167200c393c30a30ee61b09b`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71–v73
entregaram o anti-judder opcional/adaptativo/lembrado, a v74
mediu o tremor parado, a v75/v77 mediram os switches de
atirar/mirar, a v76 o encoder da roda; a v78 mede o sensor
dentro do flick rápido.

## Gap real que a v78 fecha

Nada olhava dentro do giro rápido. Mouse genérico a 125 Hz com
delta de 8 bits bate no teto de 127 counts por report: flick
forte satura report atrás de report e os counts acima do teto
somem — a câmera gira menos do que a mão moveu, exatamente no
giro, lendo como "câmera lenta/inconsistente". Sensor fraco
também inverte no meio do flick (spin-out: reports contra o
sentido depois de velocidade real, a câmera treme/volta).
DPI (v69), linearidade (v70), tick (v66–v73), tremor (v74) e
switches/roda (v75–v77) não separam isso; sensibilidade não
recupera count perdido.

## Melhoria real

- **Novo módulo puro `kbm_v78.*`** (sem alocação, host-testado):
  sessão guiada na tela `/test`, alimentada pelos deltas crus
  no mesmo ponto das sessões v69/v70/v74. Iniciar, fazer 5
  flicks horizontais rápidos (pode ir e voltar, pausa curta
  entre eles); flicks são segmentados pela pausa (≥400 ms) e
  conclui sozinho no 5º flick qualificado. Rajadas pequenas de
  reposicionamento (<1200 counts) são ignoradas, não julgadas.
  Flick qualificado: ≥1200 counts horizontais, ≤700 ms,
  ≥3000 counts/s médios, ≥5 reports.
- **Veredito pelos eventos**: `flick_clean`,
  `clipping_suspected` (≥2 flicks com ≥3 reports no teto
  127/−128), `spinout_suspected` (≥2 reports contra o sentido
  do flick com |dx|≥24 após pico ≥64), `flick_fault_suspected`
  (os dois), `inconclusive_repeat` (um evento só pode ser a
  mão — nunca chute).
- **Portões fail-closed nomeados**: `refused_too_slow` (3 giros
  grandes mas lentos sem nenhum qualificado), `refused_drift`
  (3 flicks na diagonal, |dy|>35% de |dx|),
  `refused_no_flick`, `refused_timeout`,
  `refused_incomplete`.
- **Nada aplicado**: nenhum filtro de compensação entra na
  mira crua 1:1 (count perdido não se inventa de volta). O
  conserto nomeado na tela é físico: baixar o DPI no mouse ou
  subir o polling (report fica abaixo do teto), limpar o
  sensor, trocar superfície/mousepad ou o mouse.
- **API/UI/log**: endpoint token-gated `/api/flick_test` só
  diagnóstico (padrão v75–v77); `/api/prompt_icons_state`
  expõe `v35.v78` (flicks x/5, reports no teto, flicks
  clipados, inversões, lentos, pico, melhor counts/s);
  tela `/test` ganha a linha **flick rápido v78** + botões
  iniciar/parar/cancelar; log `v78 flick ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v77, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v78.c`: **44 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — sessão
  limpa alternando sentido, clipping nos dois tetos (127 e
  −128), spin-out, um evento inconclusivo, os dois defeitos,
  lento/diagonal recusados com nome, reposicionamento
  ignorado, graça ignorada, sem flick, incompleto, fechamento
  pelo próximo flick, fronteira de 1200 counts, 2 reports no
  teto não clipam o flick.
- Suíte host completa + HTTP (asserts novos `v35.v78`, endpoint
  `/api/flick_test` recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v77 verdes; i18n
  parity PASS. Warnings os mesmos 16 pré-existentes.
- KBM 0.96.0; ELF bridge 3.447.208 B, SHA-256
  `208c7ee026d8a4e712aab487d1c016f353a9b3d040f81b64d84671a7e80f805b`;
  diag 3.327.760 B, SHA-256
  `9caa1732ab04c39d0e0daab9d027b142d2fc41214c4bfc4f2d056e3a4c308677`.

## Entrega local (sem PKG)

- `entrega/v78/luna-kbm-vi-v78.zip` (ELF + relatório + roteiro
  + licenças/checklist + SHA256SUMS + log; **sem PKG**)
- `entrega/v78/luna-kbm-vi-v78.elf`

## Limite honesto / próximo passo

Nenhum teste de flick rodou no console ainda — esperado
`flick_clean`; foto da linha v78 é a prova. Se der
`clipping_suspected`, o conserto é no mouse (DPI/polling), não
na LUNA. Ícone real segue bloqueado (sinal E×F, assinatura/site
do prompt, renderer). Com o ok do Miguel: PKG Jogos
01.078.000 do mesmo staging (payload = ELF v78) e GitHub sem
binários; roteiro = instalar, jogar ~1 min com giros rápidos,
teste de flick na tela do teste, foto das linhas
v51/v53–v78 no F10/F11 + JSON.
