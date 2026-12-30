# LUNA KBM VI v62 — pronto para congelar a prova (freeze-readiness)

KBM 0.80.0 · Title PPSA51258 · PKG pretendido Jogos 01.062.000.
Base v61 intacta (ELF v61 conferido antes e depois:
`7ca93a96ca7159adbfe781890a9a749fc2e8bbf1d18c6f1145b17e36147ec3f8`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v58 alimentaram os degraus
1–6 com coletores, v59 montou o pacote de prova do degrau 7, a
v60 coletou as partes da chave de perfil e a v61 criou o registro
de provas congeladas (tabela como dados, vazia hoje).

## Gap real que a v62 fecha

Faltava a ponte entre "evidência coletada no console do Miguel" e
"uma linha congelada numa release": nada dizia, num lugar só, se a
evidência viva está completa o bastante para congelar, exatamente
qual peça ainda falta, nem produzia a linha candidata. A primeira
prova real seria montada à mão a partir de linhas soltas de
diagnóstico — com toda a chance de congelar uma linha parcial ou
de outro estado de evidência.

## Melhoria real

- **Módulo puro `kbm_v62.*`** (sem alocação, host-testado):
  avaliador de prontidão para congelar sobre o snapshot vivo que a
  API já tem (combo, degraus 1–6, contexto v55, stack provado v60,
  pacote v59, estado do registro v61). Sete peças: combo exato,
  degraus 1–6, contexto no site original, kstuff provado, elfldr
  provado, chave de perfil completa, pacote pronto p/ foto.
- **Resposta em português simples**: veredito, máscaras
  pronto/faltando, `missing_pt` nomeando cada peça que falta e
  `next_action_pt` com o único próximo passo. Linha nova no
  F10/F11: **pronto p/ congelar v62**.
- **Linha candidata só com conferência externa**: quando tudo está
  presente e um `proof_ref` nomeando a evidência conferida fora do
  console é fornecido, a linha `KbmV61Row` é formatada como fonte C
  e validada inteira pelas regras da v61 antes de ser mostrada. No
  runtime o `proof_ref` é sempre vazio: a LUNA nunca emite a
  própria linha nem se congela sozinha — o próximo passo nomeado é
  mandar foto (código v59 legível) + JSON exportado.
- **Fail-closed honesto**: contexto só congela do site original
  (`context_unknown`/`context_match`, hash coletado); com o hook
  nosso por cima não congela os bytes debaixo do jump. Stack só em
  forma provada `nome@versão#hash` (nome visto = faltando,
  nomeado). Degrau conhecido-não (0) bloqueia
  (`freeze_blocked_known_no`); degrau desconhecido é faltando,
  nunca conhecido-não. Combo já congelado inteiro reporta
  `already_frozen`, sem oferecer segunda linha. Pronto
  (`ready_for_external_check`) não é prova nem promoção.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v62` (veredito,
  pronto, máscaras, falta, próximo passo, linha candidata,
  recusa nomeada); tela `/test` ganha a linha **pronto p/ congelar
  v62**. Sem símbolo novo no payload.

## Testes (VM)

- `tests/test_v62.c`: **38 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — completo sem
  `proof_ref` (pronto, sem linha, próximo passo foto+JSON), com
  `proof_ref` (linha candidata formatada), hooked não congela,
  nome visto/hash curto recusam, FW 14.30 não é combo, pacote/pid
  faltando, chave incompleta, desconhecido ≠ conhecido-não,
  conhecido-não bloqueia, já congelado, `proof_ref` inválido
  recusa a linha nomeando o campo.
- Suíte host completa + HTTP (asserts novos de `v35.v62`) + i18n
  via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`, SDK em cache,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`): exit 0, ver
  `logs/build-v62.log`. Primeira tentativa parou num
  `-Werror=format-truncation` meu (modelo 64→16); corrigido
  alargando o campo — valor malformado desencontra em vez de
  truncar para match.
- ELF bridge 3.175.040 bytes, SHA-256
  `3ca0acf3a4f17b0468739d858d93ae0d699b5cf5c42d33c89285ba4e903c73fa`;
  diag 3.039.088 bytes, SHA-256
  `35cf6569584d98dfd0bcc8c32e2e3d0a50bc0c1028f5ae944b20377e169b1000`.
  Imports UND idênticos aos da v61 (99 símbolos, diff vazio — sem
  import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.062.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v62/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v62) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma prova congelada ainda** e nenhuma evidência completa
  coletada no console: esperado no combo do Miguel, linha
  **pronto p/ congelar v62** com `freeze_incomplete` nomeando o
  que falta (hoje, no mínimo contexto/stack com versão+hash/
  pacote pronto), ou `not_collected` fora do GTA.
- Pronto não congela sozinho nem promove combo: foto/JSON
  conferidos fora do console + linha adicionada numa release.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v62 (01.062.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas rodam sozinhas).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v61. F10/F11: foto
   das linhas v51, v53–v61 e **v62** (esperado
   `freeze_incomplete` nomeando o que falta) e exportar o JSON de
   `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v61.
