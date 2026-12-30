# LUNA KBM VI v58 — rollback ensaiado (degrau 6 da escada)

KBM 0.76.0 · Title PPSA51258 · PKG pretendido Jogos 01.058.000.
Base v57 intacta (ELF v57 conferido antes e depois:
`1a73bc275f38ec1ac5b3d19735e8c435f0037b09286dd721daa83f905bab525e`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52/v53 provaram/coletaram o
degrau 1 (identidade do sistema), a v54 o degrau 2 (AOB 1 hit),
a v55 o degrau 3 (contexto do site), a v56 o degrau 4 (cave/state
limpos), a v57 o degrau 5 (escrita provada); a v58 ataca o
degrau 6 (rollback ensaiado: kill switch drena, restaura e
verifica).

## Gap real que a v58 fecha

O degrau 6 da escada v51 era alimentado por
`v51in.rollback_rehearsed`, hardcoded `-1`: nenhum ensaio existia.
O único "rollback" era `enabled=0` (a cave continua instalada e
roda as instruções originais do jogo) mais um PKG preservado na
VM — nenhum dos dois prova que os bytes originais podem ser
repostos no site do hook neste firmware/instalação e verificados.
Se um dia a troca de ícone escrever no jogo, é esse caminho de
volta que precisa estar provado antes.

## Melhoria real

- **Módulo puro `kbm_v58.*`** (sem alocação, host-testado):
  avaliador do journal do ensaio. O degrau 6 só conta
  (`rollback_rehearsed`, `rung6_may_count=1`,
  `rollback_for_ladder=1`) num ensaio completo neste processo
  exato: drenar, restaurar, quieto, reinstalar e retomar, com
  identidade pid/base/CR3 estável do início ao fim. Vale com
  instalação fresca ou hook já nosso (`found_ours`): rollback se
  prova fazendo agora, dos dois jeitos.
- **Ensaio real encenado no poll** (bridge/gta6), uma rodada
  decidida por processo do jogo, só no combo provado
  (PPSA38500 v01.002.001) e só com a mira crua ainda desligada
  (`enabled=0`, hook vivo, estado ATTACHED) — o Miguel não
  precisa fazer nada e não perde a mira no meio do jogo:
  1. **Drenar**: `enabled=0` escrito e relido; `frame_hits`
     continua avançando (threads passam pela cave em sync-only).
  2. **Restaurar**: os 13 bytes originais escritos de volta sobre
     o nosso jump e relidos byte a byte.
  3. **Quieto**: `frame_hits` para de avançar por ≥400 ms
     enquanto o relógio do jogo (`camtime`) avança — o site não
     alcança mais a nossa cave e o jogo está provadamente vivo.
  4. **Reinstalar**: nosso jump escrito de novo e relido.
  5. **Retomar**: `frame_hits` volta a avançar, `enabled`
     continua 0. Termina exatamente onde começou.
  Sem dormir segurando lock (máquina de estados entre ticks do
  `gta6_poll`), mira crua recusada enquanto o ensaio roda, e
  nenhuma escrita em combo/site novo — só o site já provado, com
  as mesmas checagens de identidade do instalador. Sem símbolo
  novo no payload (imports UND idênticos aos da v57; regressão
  LUNA-E04 não repetida).
- **Honestidade fail-closed**: candidato em combo não provado =
  `candidate_unknown` (não conta, nunca conhecido-não). Timeout
  de drenar/retomar (menu, loading, sem frames), relógio do jogo
  congelado no quieto e aborto antes de restaurar (saiu do jogo,
  hooks desligados) = desconhecido nomeado
  (`drain_unproven`/`quiet_unproven`/`resume_unproven`/
  `aborted_unknown`), com retry limitado (máx. 3 rodadas/pid,
  cooldown 10 s). Falha de escrita/read-back de
  restaurar/reinstalar, ou `frame_hits` avançando com os bytes
  originais de volta (restauração não pegou), no layout provado
  com identidade estável = conhecido-não (`rollback_failed`,
  etapa nomeada). Se a reinstalação falhar, o jogo fica nos bytes
  originais (estado seguro do rollback) e a mira crua é declarada
  bloqueada, nunca fingida. Drift de identidade anula a rodada.
  Journal incompleto nunca é prova.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v58` (veredito, degrau 6, proveniência, etapa de falha,
  etapas, tentativas/sucessos, pid, `running`) e alimenta a
  escada v51 — `rollback_rehearsed` só com journal deste title;
  timeout/aborto/candidato seguem `-1`, falha provada alimenta
  conhecido-não. A tela `/test` ganha a linha **rollback
  ensaiado v58**. No host (sem console) segue `not_collected`
  honesto. O sim do GTA (`test_gta6_sim`) agora modela a
  realidade — `frame_hits` só avança com nosso jump no site,
  relógio do jogo avança sempre — e assevera o ensaio completo
  (`rollback_rehearsed`, jump de volta, `enabled=0`) antes de
  liberar a mira.

## Testes (VM)

- `tests/test_v58.c`: **50 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — ensaio
  completo contando o degrau 6 (fresco e found-ours) e
  alimentando a escada v51 (degraus 1–6 em sequência → próximo é
  prova no console, sem liberar escrita); candidato perfeito ou
  falhando nunca contando nem virando conhecido-não; drift
  anulando; precheck bloqueado; timeouts/aborto desconhecidos;
  as 5 falhas provadas como conhecido-não com etapa nomeada;
  journal incompleto e `enabled` ligado no fim recusados.
- Suíte host completa (`make -C tests test`, incluindo regressões
  v24–v57 e `test_gta6_sim` com o ensaio encenado) verde; log em
  `logs/test-v58.log`. HTTP (`tests/test_http.py`, asserts novos
  de `v35.v58`) PASS; i18n parity PASS.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`, launcher pulado):
  bridge 3.068.256 bytes, SHA-256
  `cea09b518ee1e641fc5715d732b669a139123be63f1c5d42f48643bb9610e050`;
  diag 2.921.816 bytes, SHA-256
  `232c2257714cdf46ec0a2b4024b462f9066e00c848329133f4cb1bca1a2ce0c8`.
  Imports UND do bridge idênticos aos da v57 (99 símbolos, diff
  vazio — sem import novo, regressão LUNA-E04 não repetida).
  Warnings do build são pré-existentes (unused
  function/variable), nenhum novo da v58.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.058.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v58/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v58) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **O degrau 6 ainda não foi coletado no console do Miguel.**
  Esperado no combo dele, entrando no GTA com a câmera rodando e
  antes de a mira crua ligar: ensaio automático de ~1 s e
  veredito `rollback_rehearsed`, degrau6 provado. Se ele já
  estiver mirando quando o hook ficar vivo, o ensaio espera uma
  janela com a mira desligada (menu/pause) ou o próximo boot do
  jogo — nunca interrompe a mira no meio.
- **Degrau provado não pula a escada**: mesmo com
  `rung6_may_count=1`, a escada v51 só marca o degrau 6 em
  `steps_done` depois dos degraus 1–5 provados em sequência —
  hoje o degrau 3 segue sem contexto esperado congelado, então
  `steps_done_count` continua parando antes. A v58 alimenta a
  evidência real; não promove combo nenhum.
- **Combo novo continua sem escrita**: o ensaio só existe onde o
  instalador já roda (PPSA38500 v01.002.001); promover outro
  title/versão exige site/cave/state daquele combo provados combo
  a combo antes de qualquer escrita — a v58 não escreve em combo
  nenhum novo.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v58 (01.058.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (o ensaio de rollback roda sozinho, ~1 s, antes de a
   mira crua ligar; nada para apertar).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v57. F10/F11: foto
   das linhas **escada de perfil v51**, **coletor de identidade
   v53**, **assinatura AOB v54**, **contexto do site v55**,
   **cave/state v56**, **escrita provada v57** e **rollback
   ensaiado v58** (esperado `rollback_rehearsed`, degrau6
   provado).
4. Foto/vídeo do que não responder; rollback é o PKG v57.
