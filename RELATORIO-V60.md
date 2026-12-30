# LUNA KBM VI v60 — chave de perfil coletada (instalação/modelo/stack)

KBM 0.78.0 · Title PPSA51258 · PKG pretendido Jogos 01.060.000.
Base v59 intacta (ELF v59 conferido antes e depois:
`82ff4d9e9aa583dc45f8ceab475393181aa032bec19953e52367e52b00effe4b`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v59 alimentaram os degraus
1–7 com coletores reais. Restava um input que impedia a escada de
fechar: `profile_key_complete`.

## Gap real que a v60 fecha

A chave de perfil (`fw|title|versão|instalação|modelo|kstuff|elfldr`,
v31) era alimentada em `kbm_api.c` por quatro strings vazias
hardcoded (`"", "", "", ""`). Resultado: a chave **nunca** ficava
completa, a escada v51 nunca chegava a `known_proven`/
`candidate_for_promotion`, e o pacote de prova v59 nunca ficava
`ready_for_console_photo` — não importava o que o console
provasse. É o gap 3 da matriz de compatibilidade (chave sem
instalação/modelo, kstuff/elfldr `not_collected`).

## Melhoria real

- **Módulo puro `kbm_v60.*`** (sem alocação, host-testado):
  avaliador da chave com proveniência por parte
  (`none`/`user_claim`/`inferred`/`observed`/`frozen`). Só
  `observed`/`frozen` contam; alegação do usuário e inferência
  aparecem mas nunca completam. Máscaras provado/presente/
  faltando, `missing_pt` nomeando o que falta em português
  simples, digest FNV-1a-64 das partes provadas.
- **Instalação coletada de verdade**: derivada na API da fonte
  do coletor de identidade v53 (sandbox/interno/externo/system)
  + veredito de texto da v54 (legível = `_noxo`, execute-only =
  `_xo`). Fonte appmeta prova identidade, não localização —
  instalação segue não coletada nesse caso, sem chute.
- **Modelo**: probe no bridge (thread watcher, teto de 10
  rodadas, ≥30 s entre elas) de nomes sysctl candidatos
  (`hw.model`, `hw.machine`, `machdep.model`, `hw.product`),
  hipóteses registradas com o valor bruto sanitizado. Só token
  explícito `base`/`pro` classifica; string de CPU é recusada
  e mostrada crua — nunca vira "base" por silêncio.
- **Stack (kstuff/elfldr)**: probe da lista de processos por
  nome `comm` no mesmo watcher limitado. Presença **não é
  prova**: a parte só conta como `nome@versão#hash` (hash ≥8
  hex) com proveniência observada/congelada. Nome visto vira
  `kstuff_seen`/`elfldr_seen` presente-mas-incompleto, com
  "versao+hash" nomeado no que falta.
- **Formato fail-closed**: parte é token único (sem espaço, sem
  `|`, sem controle); instalação/modelo fora da whitelist com
  proveniência forte = `profile_key_refused_format`; title/
  versão fora do formato recusam. Nada coletado quebra a chave
  nem o JSON.
- **API/UI/escada**: `/api/prompt_icons_state` expõe `v35.v60`
  (veredito, máscaras, instalação/modelo provados, stack visto,
  sysctl/modelo bruto, `missing_pt`) e realimenta a escada v51,
  o pacote v59 e a chave/decisão v31 com a completude coletada;
  chave parcial mostra instalação/modelo provados em vez de `?`.
  O campo `v25.stack` deixa de ser `not_collected` hardcoded e
  mostra o nome visto. Tela `/test` ganha a linha **chave de
  perfil v60**. No host (sem probe) segue `not_collected`
  honesto. Sem símbolo novo no payload (imports UND idênticos
  aos da v59; regressão LUNA-E04 não repetida).

## Testes (VM)

- `tests/test_v60.c`: **69 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — chave
  completa alimentando a escada v51 até 7/7 `known_proven` (e
  sem ela, não), digest determinístico/sensível, presença sem
  versão+hash incompleta nomeada, user/inferred nunca contam,
  estado real de hoje (combo+instalação), formato recusado
  (injeção de `|`, instalação/modelo desconhecidos, title/
  versão fora do formato), derivação de instalação por fonte,
  classificação estrita de modelo, matchers de `comm`.
- Suíte host completa (`make -C tests test`, regressões
  v24–v59) verde; HTTP (`tests/test_http.py`, asserts novos de
  `v35.v60` + `v25.stack` + chave incompleta no host) PASS;
  i18n parity PASS. Logs em `logs/test-v60.log`,
  `logs/test-http-v60.log`, `logs/test-i18n-v60.log`.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`, launcher pulado,
  overlay reaplicado): bridge 3.115.960 bytes, SHA-256
  `14df0dfabcae42335259cb8d7c87257900d8c112e3daaf52b0f36d8a192560e7`;
  diag 2.996.392 bytes, SHA-256
  `1a5f79fe9bc4ef9046ff545fa4deb58d001fa95108abdeda81c2630852cbe1ec`.
  Imports UND do bridge idênticos aos da v59 (99 símbolos, diff
  vazio — sem import novo, sem `calloc`/`qsort`). Warnings do
  build são pré-existentes, nenhum novo da v60.
- Memória antes do trabalho pesado: ~300 MiB disponíveis, só
  processos do sistema/runtime em uso — nada encerrado.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.060.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v60/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v60) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma parte nova foi coletada no console ainda.** Esperado
  no combo do Miguel, entrando no GTA e abrindo F10/F11: linha
  **chave de perfil v60** com `profile_key_incomplete`,
  instalação derivada da fonte v53 (se a fonte não for appmeta),
  modelo conforme o sysctl que responder (ou `unknown` com o
  valor bruto para a próxima rodada), kstuff/elfldr vistos se os
  nomes aparecerem na lista de processos — e "versao+hash"
  faltando nomeado. A chave só fecha quando versão+hash do
  stack forem provados/congelados; presença não fecha.
- **Completude não pula a escada**: mesmo com a chave completa,
  promoção segue combo a combo com os degraus 1–7 em sequência
  e verificação externa; nenhum combo novo ganha escrita.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v60 (01.060.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas/probe rodam sozinhos).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v59. F10/F11: foto
   das linhas v51, v53–v59 e **v60** (esperado
   `profile_key_incomplete`, instalação/modelo/stack visto e o
   que falta nomeado) e exportar o JSON de
   `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v59.
