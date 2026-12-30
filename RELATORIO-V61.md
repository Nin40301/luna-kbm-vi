# LUNA KBM VI v61 — registro de provas congeladas (tabela de perfis como dados)

KBM 0.79.0 · Title PPSA51258 · PKG pretendido Jogos 01.061.000.
Base v60 intacta (ELF v60 conferido antes e depois:
`14df0dfabcae42335259cb8d7c87257900d8c112e3daaf52b0f36d8a192560e7`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v58 alimentaram os degraus
1–6 com coletores, v59 montou o pacote de prova do degrau 7 e a
v60 coletou as partes da chave de perfil.

## Gap real que a v61 fecha

Três fechamentos eram impossíveis **no código**, não só sem prova
no console:

- **Degrau 3**: o coletor v55 sempre passava
  `have_expected_hash=0`; nenhum contexto podia ser congelado.
- **Degrau 7**: `external_photo_verified` era hardcoded `0` em
  runtime, sem lugar definido para congelar a foto/log conferidos.
- **Chave de perfil**: a v60 aceita proveniência `FROZEN` para
  kstuff/elfldr, mas nada podia fornecê-la.

Cada prova real do Miguel exigiria código novo em três lugares —
o contrário do desenho da matriz de compatibilidade ("tabela de
perfis como dados ... a linha nova não exigir código novo").

## Melhoria real

- **Módulo puro `kbm_v61.*`** (sem alocação, host-testado):
  registro de provas congeladas. Uma linha por combo
  (firmware+title+versão exatos; instalação/modelo restringem
  quando nomeados) com hash de contexto (degrau 3), stack
  `nome@versão#hash` (chave), código+digest da foto (degrau 7) e
  `proof_ref` obrigatório nomeando a evidência de origem.
- **Tabela embutida vazia hoje** — nenhuma prova foi congelada
  ainda e linha inventada seria prova falsa. Congelar a primeira
  prova real do Miguel é adicionar uma linha, sem código novo.
  Veredito honesto hoje: `not_frozen` (ou `not_collected` fora
  do GTA), nada muda no comportamento.
- **Fail-closed**: linha validada inteira (firmware listado,
  formatos de title/versão, whitelists de instalação/modelo,
  stack com hash ≥8 hex, código `LUNA-XXXX-XXXX` + digest,
  `proof_ref`, pelo menos um campo congelado); duplicada ou
  ambígua recusa (`duplicate_combo_row`/`ambiguous_rows`), nunca
  escolhe a "mais perto"; instalação/modelo nomeados exigem
  igualdade com o coletado — desconhecido não é match
  (`install_unknown`/`model_unknown`).
- **Aplicação honesta**: contexto congelado só decide o degrau 3
  no estado `context_unknown` do site original (match = 1,
  mismatch = conhecido-não 0); site com nosso jump segue sem
  contar mesmo com hash igual (bytes originais sob o jump são
  improváveis). Stack congelado só vale se a probe deste console
  viu aquele nome — linha de outro console não reivindica o
  stack daqui. Foto congelada é apresentada ao `kbm_v59_verify`
  contra o pacote vivo: evidência mudou, digest não confere e o
  degrau 7 segue `-1`.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v61` (veredito,
  motivo, linhas na tabela, máscara aplicada, `proof_ref`) e
  realimenta chave/escada/pacote na ordem stack → contexto →
  foto (o digest do pacote depende dos dois primeiros); tela
  `/test` ganha a linha **provas congeladas v61**. Sem símbolo
  novo no payload.

## Testes (VM)

- `tests/test_v61.c`: **67 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — tabela
  embutida vazia honesta, validação de linha inteira com recusas
  nomeadas, duplicada/ambígua, near-miss de firmware/versão/
  instalação/modelo, desconhecido ≠ match, degrau 3 por hash
  (match/mismatch/hooked não conta), stack só com nome visto, e
  integração: pacote v59 completo + linha congelada fecha o
  degrau 7, evidência alterada depois da foto volta a `-1`.
- Suíte host completa + HTTP (asserts novos de `v35.v61`) + i18n
  via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`, SDK em cache,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`): ver
  `logs/build-v61.log`.
- ELF bridge 3.147.368 bytes, SHA-256
  `7ca93a96ca7159adbfe781890a9a749fc2e8bbf1d18c6f1145b17e36147ec3f8`;
  diag 3.011.408 bytes, SHA-256
  `b6ff052523a17a8ff4d6687bad368f9cda7a57bd9604ef9612f033f8bc82e0e4`.
  Imports UND idênticos aos da v60 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.061.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v61/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v61) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma prova congelada ainda**: a tabela está vazia até a
  foto/JSON do console do Miguel ser conferida fora do console.
  Esperado no combo dele: linha **provas congeladas v61** com
  `not_frozen`, tabela com 0 linhas.
- Congelar não promove sozinho: a escada segue degrau a degrau
  no combo exato, e nenhum combo novo ganha escrita.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v61 (01.061.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas rodam sozinhas).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v60. F10/F11: foto
   das linhas v51, v53–v60 e **v61** (esperado `not_frozen`) e
   exportar o JSON de `/api/prompt_icons_state` se der — essa
   foto/JSON é a matéria-prima da primeira linha congelada.
4. Foto/vídeo do que não responder; rollback é o PKG v60.
