# LUNA KBM VI v59 — pacote de prova no console (degrau 7 da escada)

KBM 0.77.0 · Title PPSA51258 · PKG pretendido Jogos 01.059.000.
Base v58 intacta (ELF v58 conferido antes e depois:
`cea09b518ee1e641fc5715d732b669a139123be63f1c5d42f48643bb9610e050`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52/v53 provaram/coletaram o
degrau 1 (identidade do sistema), a v54 o degrau 2 (AOB 1 hit),
a v55 o degrau 3 (contexto do site), a v56 o degrau 4 (cave/state
limpos), a v57 o degrau 5 (escrita provada), a v58 o degrau 6
(rollback ensaiado); a v59 ataca o degrau 7 (prova foto/log no
console do combo exato).

## Gap real que a v59 fecha

O degrau 7 da escada v51 era alimentado por
`v51in.console_proof`, hardcoded `-1`: nenhum artefato de prova
existia. Mesmo que o Miguel fotografasse a tela F10/F11 e
exportasse o JSON, nada amarrava a foto àquele estado exato de
evidência — linhas soltas de diagnóstico podem vir de outro boot,
outro combo ou outro estado dos degraus, e não havia verificação
definida para conferir foto contra log.

## Melhoria real

- **Módulo puro `kbm_v59.*`** (sem alocação, host-testado):
  pacote de prova determinístico montado dos degraus 1–6
  coletados para este title — digest FNV-1a-64 com domínio
  próprio (`LUNA-V59-CONSOLE-PROOF`) sobre a evidência canônica
  (title/versão/firmware, valor de cada degrau, chave de perfil,
  hashes de contexto/cave/state da v55/v56, pid dos journals
  v57/v58) e código curto `LUNA-XXXX-XXXX` derivado do digest,
  legível numa foto de TV. Mesmo estado, mesmo digest, no host e
  no console: quem confere fora do console recalcula o digest
  dos campos exportados e confirma que foto e log descrevem a
  mesma evidência.
- **Prontidão honesta**: `ready_for_console_photo` só com
  degraus 1–6 provados (1) neste title + chave de perfil
  completa. Pacote incompleto nomeia a máscara do que falta
  (`missing_mask`; no estado real de hoje o degrau 3 segue sem
  contexto esperado congelado, então o esperado no combo do
  Miguel é `bundle_incomplete` com o bit do degrau 3 — e
  possivelmente o da chave de perfil — faltando). O código sai
  mesmo incompleto, para a foto do estado atual ser amarrável,
  sem provar nada.
- **O pacote nunca prova a si mesmo**: gerar código no console é
  prontidão, não prova. O degrau 7 só conta
  (`console_proof_verified`, `rung7_may_count=1`) com verificação
  externa de foto/log congelada numa release futura —
  `external_photo_verified` com código+digest apresentados
  conferindo neste pacote exato, via `kbm_v59_verify`. Em
  runtime esse flag é sempre 0: não existe auto-atestado.
- **Fail-closed**: degrau anterior conhecido-não =
  `evidence_known_no` (o degrau 7 continua desconhecido `-1`,
  nunca conhecido-não próprio — ausência de foto não prova nada);
  journals de escrita/rollback de processos diferentes =
  `pid_mismatch_unknown` (anula a prontidão); foto velha/código
  ou digest errado = `proof_mismatch_unknown`; candidato/host
  nunca conta, nunca vira conhecido-não e não emite código; sem
  combo exato (title/versão/firmware) não há pacote nem código.
  FNV-1a não é criptográfico nem assinatura — amarra foto↔log
  contra troca acidental e foto velha, e é dito assim.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v59` (veredito, degrau 7, prontidão, máscaras
  provado/faltando, digest, código, pid, combo) e alimenta a
  escada v51 com `console_proof_for_ladder` calculado, não mais
  hardcoded. A tela `/test` ganha a linha **prova no console
  v59** com o código para fotografar. No host (sem coletores)
  segue `not_collected` honesto, sem código. Sem símbolo novo no
  payload (imports UND idênticos aos da v58; regressão LUNA-E04
  não repetida).

## Testes (VM)

- `tests/test_v59.c`: **66 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — pacote
  completo pronto para foto sem se auto-provar; digest
  determinístico e sensível a qualquer campo; verificação
  externa com código+digest contando o degrau 7 e alimentando a
  escada v51 até 7/7; foto velha/código/digest errados
  desconhecidos; incompleto nomeando a máscara (incl. o caso
  real do degrau 3) e nunca contando mesmo com alegação externa;
  conhecido-não anterior, pid mismatch, candidato/host e sem
  combo recusados nos termos acima.
- Suíte host completa (`make -C tests test`, incluindo regressões
  v24–v58) verde; HTTP (`tests/test_http.py`, asserts novos de
  `v35.v59`) PASS; i18n parity PASS. Log em `logs/test-v59.log`.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`, launcher pulado, overlay
  reaplicado): bridge 3.084.232 bytes, SHA-256
  `82ff4d9e9aa583dc45f8ceab475393181aa032bec19953e52367e52b00effe4b`;
  diag 2.937.792 bytes, SHA-256
  `b1a6d83ed83db835f55b100437ce95943884a603c613a2481479e6dc3d264db4`.
  Imports UND do bridge idênticos aos da v58 (99 símbolos, diff
  vazio — sem import novo, sem `calloc`/`qsort`). Warnings do
  build são pré-existentes (unused function/variable), nenhum
  novo da v59.
- Memória antes do trabalho pesado: ~340 MiB disponíveis, só
  processos do sistema/runtime em uso — nada encerrado (nada
  ocioso pesado para fechar sem prejudicar).

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.059.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v59/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v59) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma prova de console foi coletada ainda.** Esperado no
  combo do Miguel, entrando no GTA e abrindo F10/F11: linha
  **prova no console v59** com veredito `bundle_incomplete`
  (degrau 3 sem contexto congelado), código `LUNA-XXXX-XXXX` e
  digest do estado real dele. Foto dessa tela + JSON exportado
  amarram aquele estado — e são a matéria-prima para congelar o
  contexto esperado do degrau 3 e, quando os degraus 1–6
  fecharem, para a verificação externa que conta o degrau 7.
- **Prontidão não pula a escada**: mesmo `ready_for_photo=1`, o
  degrau 7 só marca em `steps_done` depois dos degraus 1–6 em
  sequência e da verificação externa congelada — ninguém é
  promovido automaticamente, e nenhum combo novo ganha escrita.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v59 (01.059.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coleta/ensaio dos degraus rodam sozinhos).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v58. F10/F11: foto
   das linhas v51, v53, v54, v55, v56, v57, v58 e **v59**
   (esperado `bundle_incomplete`, código `LUNA-XXXX-XXXX`
   visível) e exportar o JSON de `/api/prompt_icons_state` se
   der.
4. Foto/vídeo do que não responder; rollback é o PKG v58.
