# LUNA KBM VI v57 — escrita provada (degrau 5 da escada)

KBM 0.75.0 · Title PPSA51258 · PKG pretendido Jogos 01.057.000.
Base v56 intacta (ELF v56 conferido antes e depois:
`d3395419865cd97ad71ddd40a219d121bbba519c9ecd007ce472f7183e0e3dfe`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52/v53 provaram/coletaram o
degrau 1 (identidade do sistema), a v54 o degrau 2 (AOB 1 hit),
a v55 o degrau 3 (contexto do site), a v56 o degrau 4 (cave/state
limpos); a v57 ataca o degrau 5 (escrita provada neste
firmware/instalação).

## Gap real que a v57 fecha

O degrau 5 da escada v51 era alimentado por `v51in.writable_ok`,
hardcoded `-1`: nenhuma coleta existia, então o degrau nunca podia
ser provado nem recusado honestamente — mesmo no combo conhecido,
onde o instalador do hook da câmera (`try_hook_locked`) já escreve
state, cave e jump e relê cave e jump a cada instalação. Essa
evidência era jogada fora, e o state era a única escrita da
sequência sem read-back.

## Melhoria real

- **Módulo puro `kbm_v57.*`** (sem alocação, host-testado):
  avaliador do journal de instalação. O degrau 5 só conta
  (`write_proven_fresh`, `rung5_may_count=1`,
  `writable_for_ladder=1`) numa instalação **fresca neste
  processo exato**: pré-leituras ok, cave/state limpos antes
  (zerados ou comprovadamente nossos), state escrito + relido,
  cave escrita + relida, jump escrito + relido, endereço físico
  do state resolvido e identidade pid/base/CR3 estável da
  primeira leitura ao último read-back.
- **Honestidade fail-closed**: achar nosso jump+cave já instalados
  (`found_ours`) reescreve e relê state/cave, mas o jump não foi
  escrito nesta rodada → `partial_write_proven`, nunca conta.
  Probe candidato em combo não provado = `candidate_unknown`
  (coleta o journal, não conta e nunca vira conhecido-não, porque
  o próprio RVA não está provado). Bloqueado por cave/state
  estrangeiros ou jump sem nossa cave = nenhuma escrita tentada,
  writable segue desconhecido (`blocked_no_write_attempted`).
  Falha de pré-leitura sozinha também não diz nada
  (`pre_read_failed`). Falha de escrita/read-back no layout
  provado com identidade estável = conhecido-não (`write_failed`,
  etapa nomeada). Journal incompleto (etapa faltando) nunca é
  prova. Drift de identidade anula a rodada. Se outro patch
  sobrescrever a cave depois da instalação, a prova é invalidada
  (`overwritten_after_proof`, conhecido-não) em vez de seguir
  valendo por inércia.
- **Journal no instalador real** (bridge/gta6): a mesma sequência
  de instalação de sempre, agora registrada etapa a etapa, com
  contadores de tentativas/sucessos por pid, reset no detach e
  log `v57 writable collect ...` por rodada. **Nenhuma escrita
  nova no jogo**: a única mudança de comportamento é o read-back
  do state (magic `RAW6` + `enabled` são) após as escritas de
  state/cave — a única escrita que nunca era verificada. Sem
  símbolo novo no payload (imports UND idênticos aos da v56;
  regressão LUNA-E04 não repetida).
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v57` (veredito, degrau 5, proveniência, etapa de falha,
  etapas, tentativas/sucessos, pid) e alimenta a escada v51 —
  `writable_ok` só com journal deste title; parcial/candidato/
  bloqueado seguem `-1`, falha provada alimenta conhecido-não.
  A tela `/test` ganha a linha **escrita provada v57**. No host
  (sem console) segue `not_collected` honesto.

## Testes (VM)

- `tests/test_v57.c`: **60 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — instalação
  fresca completa contando o degrau 5 e alimentando a escada v51
  (degraus 1–5 em sequência → próximo é rollback, sem liberar
  escrita); found-ours parcial; candidato perfeito ou falhando
  nunca contando nem virando conhecido-não; drift anulando;
  estrangeiro/jump-sem-cave bloqueados sem tentativa; pré-leitura
  desconhecida; as 7 falhas de escrita/read-back como
  conhecido-não com etapa nomeada; journal incompleto recusado;
  sobrescrita posterior invalidando a prova.
- Suíte host completa (`make -C tests test`, incluindo regressões
  v24–v56 e `test_gta6_sim`) verde; log em `logs/test-v57.log`.
  HTTP (`tests/test_http.py`, asserts novos de `v35.v57`) PASS;
  i18n parity PASS.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`, launcher pulado):
  bridge 3.038.416 bytes, SHA-256
  `1a73bc275f38ec1ac5b3d19735e8c435f0037b09286dd721daa83f905bab525e`;
  diag 2.897.984 bytes, SHA-256
  `3b3c4e57142e4f3c1998a9e24d042d01967b4218eb882368c6a09b8c5dc26c3c`.
  Imports UND do bridge idênticos aos da v56 (99 símbolos, diff
  vazio — sem import novo, regressão LUNA-E04 não repetida).
  Warnings do build são pré-existentes (unused
  function/variable), nenhum novo da v57.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.057.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v57/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v57) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **O degrau 5 ainda não foi coletado no console do Miguel.**
  Esperado no combo dele, entrando no GTA com o hook instalando
  fresco: `write_proven_fresh`, degrau5 provado. Se a LUNA
  reabrir com o GTA já aberto e o hook já instalado de uma
  rodada anterior no mesmo processo, o honesto é
  `partial_write_proven` (degrau não conta) até o jogo reiniciar
  e a instalação ser fresca.
- **Degrau provado não pula a escada**: mesmo com
  `rung5_may_count=1`, a escada v51 só marca o degrau 5 em
  `steps_done` depois dos degraus 1–4 provados em sequência —
  hoje o degrau 3 segue sem contexto esperado congelado, então
  `steps_done_count` continua parando antes. A v57 alimenta a
  evidência real; não promove combo nenhum.
- **Combo novo continua sem escrita**: o journal só existe onde o
  instalador já roda (PPSA38500 v01.002.001); promover outro
  title/versão exige site/cave/state daquele combo provados combo
  a combo antes de qualquer escrita — a v57 não escreve em combo
  nenhum novo.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v57 (01.057.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo (instalação do
   hook + coletores rodam sozinhos; a v57 só registra a
   instalação que já acontecia, sem escrita nova).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v56. F10/F11: foto
   das linhas **escada de perfil v51**, **coletor de identidade
   v53**, **assinatura AOB v54**, **contexto do site v55**,
   **cave/state v56** e **escrita provada v57** (esperado
   `write_proven_fresh`, degrau5 provado; `partial_write_proven`
   se o hook já estava instalado neste processo).
4. Foto/vídeo do que não responder; rollback é o PKG v56.
