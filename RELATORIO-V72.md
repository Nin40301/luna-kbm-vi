# LUNA KBM VI v72 — anti-judder adaptativo ao polling medido (qualidade PC)

KBM 0.90.0 · Title PPSA51258 · PKG pretendido Jogos 01.072.000.
Base v71 intacta (ELF v71 conferido antes e depois:
`dfdef3273b6daaf42dac6f969a7a1938da478c8cc3b53558ded4b2063213859e`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71 entregou o
anti-judder opcional; a v72 faz o anti-judder seguir o polling
real do mouse em vez de supor 125 Hz.

## Gap real que a v72 fecha

O anti-judder da v71 espalha o lote supondo **mouse genérico de
125 Hz** (um lote a cada 8 ms, K=2 a 250 Hz). Em mouse de
250/500/1000 Hz não há lote para espalhar — mas a v71 ainda
segurava counts por 2 batimentos: atraso adicionado à toa,
justo no mouse bom. Em mouse mais lento que 125 Hz (ex.:
~62 Hz, lote a cada ~16 ms), 8 ms espalhava de menos e o
degrau continuava, com o corte fixo de idade de 12 ms
liberando o pendente antes da hora. A medição do polling já
existia desde a v47 (gap p50 + classe com expiração de
evidência); nada a ligava ao anti-judder.

## Melhoria real

- **Novo módulo puro `kbm_v72.*`** (sem alocação, host-testado):
  o intervalo do lote vem da evidência fresca da v47 (até
  10 s) — gap p50 arredondado numa grade de 500 µs, senão a
  classe medida (125–8000 Hz). Sem medição fresca, vale a
  suposição declarada da v71 (8000 µs, `source=assumed_125`),
  nunca disfarçada de medida; evidência vencida para de se
  dizer medida.
- **Histerese anti-oscilação**: intervalo novo longe do
  adotado (>12,5%) só é adotado depois de 500 ms estável
  (`holding_stable` enquanto espera), então jitter do gap não
  faz o K piscar entre flushes. Dentro da faixa de jitter, o
  intervalo fica e só a proveniência acompanha a evidência.
- **K pelo intervalo medido** (`kbm_v71_k_for_interval`,
  1–4): mouse 250 Hz + injetor 250 Hz → K=1 identidade, nada
  segurado; 125 Hz → K=2 como na v71; ~62 Hz → intervalo até
  16 ms, K=4. O teto de idade do pendente cresce com o
  intervalo (intervalo + 4 ms, máx. 20 ms) em vez do corte
  fixo de 12 ms pensado para 125 Hz.
- **Nada muda desligado**: anti-judder continua opcional,
  desligado por padrão e só nesta sessão; desligado é
  identidade exata, mira crua 1:1. Counts conservados
  exatamente pelo mesmo caminho (`kbm_v71_step_ex`), flick e
  reversão sem atraso, como na v71.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v72`;
  tela `/test` ganha a linha **anti-judder adaptativo v72**
  (veredito, fonte, intervalo, K, classe/gap medidos, próximo
  passo em português simples); log `v72 adaptjudder ...` na
  cadência do INJECT. Vereditos: `measured_identity` (mouse
  rápido, nada segurado) / `measured_spread` / `assumed_125` /
  `holding_stable` / `waiting_raw`; host = `not_collected`.
- **Sem símbolo novo** (imports UND idênticos aos da v71, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v72.c`: **44 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — candidato
  sem evidência/vencido/suspeito/classe inválida, grade de
  500 µs, clamp de mouse lento, K por intervalo, adoção
  inicial medida, jitter dentro da faixa, mudança real só
  após 500 ms estáveis, candidato oscilante reiniciando o
  relógio, proveniência subindo para medida sem trocar o
  intervalo, `step_ex` identidade em intervalo rápido e
  espalhamento K=4 conservando 40 counts sem o corte de
  12 ms liberar antes.
- Suíte host completa + HTTP (asserts novos de `v35.v72`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v72/.sdk`): exit 0, ver
  `logs/build-v72.log`. Regressões v24–v71 verdes; i18n
  parity PASS à parte (9 idiomas × 221 chaves). Correção
  nesta rodada: `test_v72` entrou também na lista de execução
  do alvo `test` (antes só compilava via `all`); suíte
  reexecutada verde com ele rodando.
- ELF bridge 3.350.376 bytes, SHA-256
  `23bde284f3eb36e3146c296293425ee835dbe70be049ddf7ebf51a1673de7ed2`;
  diag 3.215.096 bytes, SHA-256
  `216e8b06ef926873f96ee348cb650c5bcfa710fbe10b0e4ff0a8b4950a5a9a3b`.
  Imports UND idênticos aos da v71 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~416 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.072.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v72/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v72) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum intervalo medido no console ainda**: esperado,
  jogando ~1 min, linha **anti-judder adaptativo v72** com
  `veredito=measured_spread` e intervalo ~8000 µs se o mouse
  genérico do Miguel for 125 Hz mesmo, ou
  `measured_identity` (K=1, nada segurado) se ele for mais
  rápido do que o suposto. Antes de medir, `assumed_125`
  declarado. A foto das linhas v71+v72 juntas prova a fonte.
- A adaptação só vale com o anti-judder ligado pelo Miguel;
  desligado (padrão), a câmera é idêntica à v71. A troca
  degrau × ~1 batimento de espera continua decisão do olho
  dele jogando.
- A v72 não muda sensibilidade nem mapeamento: WASD/E/F/M/R e
  mouse iguais à v71 com o anti-judder desligado.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v71.
