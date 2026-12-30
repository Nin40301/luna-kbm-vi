# LUNA KBM VI v53 — coletor de identidade do sistema no bridge

KBM 0.71.0 · Title PPSA51258 · PKG pretendido Jogos 01.053.000.
Base v52 intacta (ELF v52 conferido:
`e2901b01dc2222926d53733a0574517744d5b15498d53e276b5161e439b32a12`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. **PKG e GitHub aguardando ok do
Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52 validou a evidência do
degrau 1, a v53 liga o coletor que alimenta o validador.

## Gap real que a v53 fecha

Na v52, nenhum código no console lia o `param.json` do GTA: a API
reportava `not_collected` para sempre e a escada parava no degrau
1 por falta de coletor, não por falta de regra. O validador era
código morto em produção.

## Melhoria real

- **Módulo puro `kbm_v53.*`** (sem alocação, leitor injetado,
  host-testado): sonda limitada de 6 caminhos candidatos do
  `param.json` do title em execução — `/user/appmeta/<T>/param.json`,
  `/mnt/sandbox/<T>_000/app0/sce_sys/param.json`,
  `/user/app/<T>/sce_sys/param.json`, os mesmos dois primeiros em
  `/mnt/ext0/...` e `/system_ex/app/<T>/sce_sys/param.json`.
  Candidato é hipótese a provar no stack do Miguel, não fato: cada
  tentativa e sua classe de falha (`not_found`/`denied`/`too_big`/
  `empty`/`io_error`/`refused`) fica no diagnóstico.
- **Atestação só com validação**: proveniência
  `SYSTEM_PARAM_JSON` só é declarada para bytes lidos de um desses
  caminhos do title em execução **e** aprovados pela validação
  completa da v52 (formato, contentId×titleId, title×processo,
  firmware discreto, matriz v31). Arquivo legível mas errado ou
  malformado recusa com motivo nomeado e a sonda continua para o
  próximo candidato; nenhum legível = `not_collected`, degrau 1
  não provado, nada inventado.
- **Coletor no bridge**: thread watcher (nunca o caminho quente de
  input) roda 1 rodada por troca de title, máx. 5 rodadas falhas
  por title com cooldown de 10 s, prova em cache por title e nunca
  carregada entre titles. Leitor com teto de 64 KiB usando só
  `open/read/close` já importados — imports UND idênticos aos da
  v52 (99 símbolos, diff vazio; regressão LUNA-E04 não repetida).
  Log `v53 identity collect ...` por rodada.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v53` (veredito, provado, rodadas, tentativas, fonte, último
  erro) e alimenta `v35.v52` e a escada v51 — degrau 1 só conta
  com coleta provada do title em execução; a tela `/test` ganha a
  linha **coletor de identidade v53**. No host (sem bridge) segue
  `not_collected` honesto.

## Testes (VM)

- `tests/test_v53.c`: **41 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`) — caminhos candidatos e title inválido recusam
  sem sondar; nada legível = `not_collected` com 6 tentativas,
  cooldown e teto de 5 rodadas; combo do Miguel legível no
  candidato 2 = provado/KNOWN com fonte registrada e cache sem
  novo IO; prova não atravessa title; arquivo de outro title no
  candidato 0 não para a sonda e o certo no 1 prova; só o errado
  legível = `title_mismatch`/`refused`; negado em tudo registra
  `denied`; FW 14.30 recusa mesmo com arquivo real.
- Suíte host completa + HTTP (`build_wsl.sh`, com asserts novos de
  `v35.v53`) verde, incluindo regressões v24–v52. Log em
  `logs/build-v53.log` (primeira tentativa parou no `host_server`
  por inicializador faltante do novo callback; testes host já
  tinham passado).
- ELF bridge e diag compilados com o SDK em cache + LLVM 23:
  bridge 2.979.448 bytes, SHA-256
  `84c708d092013ca40844c2ec8d08cbafe135479262ed789508d2bef27d98e35f`.
  Imports UND idênticos aos da v52 (99 símbolos).

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.053.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos; com o ok dele, o PKG sai do mesmo
staging das versões anteriores (launcher + payload byte a byte =
ELF v53) e o repo é atualizado sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum caminho candidato foi provado legível no console do
  Miguel**: a v53 é o coletor + o registro de tentativas. A foto
  da linha v53 no F10/F11 diz qual caminho funciona no stack dele
  (ou se todos negam/não existem — aí a próxima versão ataca a
  fonte alternativa com esse dado, sem chute).
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v53 (01.053.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~15 s dentro do jogo.
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v52. F10/F11: foto
   das linhas **escada de perfil v51**, **identidade do sistema
   v52** e **coletor de identidade v53**.
4. Foto/vídeo do que não responder; rollback é o PKG v52.
