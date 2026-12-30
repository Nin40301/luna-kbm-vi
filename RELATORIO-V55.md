# LUNA KBM VI v55 — contexto do site (degrau 3 da escada)

KBM 0.73.0 · Title PPSA51258 · PKG pretendido Jogos 01.055.000.
Base v54 intacta (ELF v54 conferido antes e depois:
`733596e1db8201811029289330a13eff7514008f9bd785784c7fb5102805ecc7`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. **PKG e GitHub aguardando ok do
Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52/v53 provaram/coletaram o
degrau 1 (identidade do sistema), a v54 coletou o degrau 2 (AOB
1 hit); a v55 ataca o degrau 3 (bytes esperados + contexto).

## Gap real que a v55 fecha

O degrau 3 da escada v51 era alimentado por
`v51in.expected_bytes_ok`, hardcoded `-1`: nada lia os bytes ao
redor do hit único da v54, então o degrau nunca podia ser provado
nem recusado honestamente num combo novo. E há um limite de
conhecimento que a v55 não finge: as únicas constantes conhecidas
em `kbm_gta6.c` são os 13 bytes originais do site
`camLookAroundHelper::Update` (e o nosso jump sobre eles), para
PPSA38500 v01.002.001. **Nenhum byte vizinho (antes/depois do
site) é conhecido para combo nenhum** — inventar contexto
esperado seria chute, não prova.

## Melhoria real

- **Módulo puro `kbm_v55.*`** (sem alocação, host-testado): dado o
  resultado da v54, valida a janela de ±32 bytes ao redor do site
  único. Reconfere os 13 bytes do site na leitura fresca da
  janela (site que mudou entre a varredura e a janela =
  `site_changed_to_jump`/`site_changed_to_orig`/`site_mismatch`,
  drift nomeado, nunca prova), classifica janela truncada por
  fronteira de range, XO, drift de identidade, scan
  incompleto/truncado/erro, 0/≥2 hits e o caso ambíguo
  original+jump presentes (dois sites, recusa escolher), e guarda
  hash FNV-1a-64 do contexto (domínio separado, comprimentos e
  tipo do site no preimage: janela parcial nunca passa por cheia)
  e da janela inteira.
- **Veredito fail-closed**: o degrau 3 só conta
  (`context_match`, `rung3_may_count=1`) com scan v54 completo +
  identidade estável + exatamente 1 hit original e nenhum jump +
  janela cheia legível + site reconferido + contexto esperado
  congelado em código (bytes esperados ou hash congelado)
  conferindo. Como hoje nenhum contexto esperado existe, o
  veredito honesto é **`context_unknown`** (coleta o hash para
  congelar numa release futura a partir da prova no console) e o
  degrau 3 **não conta ainda**. Nosso jump 1× = 
  `hooked_context_unknown`/`hooked_context_match`: coleta/confere
  o contexto, mas **nunca prova os bytes originais debaixo do
  jump**, então nunca conta o degrau. Contexto divergente =
  `context_mismatch` (conhecido-não para a escada, com índice do
  byte divergente); truncado/XO/drift/erro recusam sem contar.
- **Coletor no worker da v54** (bridge/gta6): ao fim da varredura
  AOB, na mesma thread, reusando a classificação vmmap + leitor
  guardado do scanner E×F (XO/DEVICE fora, janela só dentro de
  range de texto legível que contém o site, identidade
  pid/title/base/CR3 revalidada antes e depois da leitura da
  janela), fora do caminho quente de input, nunca junto de
  captura E×F. Sem símbolo novo no payload (imports UND idênticos
  aos da v54; regressão LUNA-E04 não repetida). Log
  `v55 context collect ...` por rodada, com veredito, RVA do
  site, janela e hash.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v55` (veredito, degrau 3, tipo/RVA do site, janela,
  site/context match, hashes) e alimenta a escada v51 — degrau 3
  só com prova deste title; mismatch provado alimenta
  conhecido-não, desconhecido segue `-1`. A tela `/test` ganha a
  linha **contexto do site v55**. No host (sem console) segue
  `not_collected` honesto.

## Testes (VM)

- `tests/test_v55.c`: **56 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — vetores
  FNV-1a-64, framing do hash (tipo/comprimento mudam o hash),
  `context_unknown` coletando sem contar, `context_match` por
  bytes e por hash congelados (fixtures sintéticas de teste,
  nenhum byte de jogo alegado), mismatch com índice, jump nunca
  contando, site trocado/mismatch, truncado, XO de janela/texto,
  incompleto/truncado/erro/drift recusando, zero/não-único/
  ambíguo, e contexto perfeito sem scan completo não contando
  (degrau não pula).
- Suíte host completa + HTTP (`build_wsl.sh`, com asserts novos de
  `v35.v55`) verde, incluindo regressões v24–v54. Log em
  `logs/build-v55.log`.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  launcher pulado via `KBM_SKIP_LAUNCHER=1`): bridge 2.973.936
  bytes, SHA-256
  `c28a4fff51093d9b2ed300f34bc97d23a618cdd472e56a55f07e1e63d5341cf6`;
  diag 2.858.640 bytes, SHA-256
  `12bf09dd6215949bbad57bd5e186368df81912453fb087442a8d1d25e80bd782`.
  Imports UND idênticos aos da v54 (bridge 99 símbolos, diag 101,
  diff vazio nos dois — sem import novo, regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes (unused
  function/variable), nenhum novo da v55.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.055.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v55/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v55) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **O degrau 3 ainda não está provado em combo nenhum**: falta o
  contexto esperado congelado. A v55 coleta o hash no console do
  Miguel; uma release futura congela esse hash (ou os bytes, se
  coletados) e aí `context_match` passa a ser alcançável. Até lá,
  `context_unknown`/`hooked_context_unknown` é o sucesso esperado
  da coleta, não falha.
- **Nenhuma coleta rodou ainda no console do Miguel**: se o
  `.text` do GTA for execute-only no stack dele, os vereditos
  honestos são `xo_no_aob` (v54) / `xo_no_context` (v55) e os
  degraus 2–3 seguem sem prova por essa rota — a foto das linhas
  v54/v55 no F10/F11 diz qual caso é, sem chute. Se for legível e
  o hook já estiver instalado, o esperado é
  `hooked_site_found` + `hooked_context_unknown` com hash.
- FNV-1a-64 não é criptográfico: o hash congelado vale combinado
  com hit AOB único + bytes do site + identidade do sistema,
  nunca como prova isolada.
- A assinatura/contexto são só os do site da câmera conhecido;
  assinatura/site do prompt de ícone continuam não coletados.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v55 (01.055.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo (varredura +
   janela rodam sozinhas em segundo plano, somente leitura).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v54. F10/F11: foto
   das linhas **escada de perfil v51**, **coletor de identidade
   v53**, **assinatura AOB v54** e **contexto do site v55** (o
   hash da v55 é o dado que congela o contexto).
4. Foto/vídeo do que não responder; rollback é o PKG v54.
