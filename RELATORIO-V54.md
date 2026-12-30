# LUNA KBM VI v54 — coletor de assinatura AOB (degrau 2 da escada)

KBM 0.72.0 · Title PPSA51258 · PKG pretendido Jogos 01.054.000.
Base v53 intacta (ELF v53 conferido:
`84c708d092013ca40844c2ec8d08cbafe135479262ed789508d2bef27d98e35f`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. **PKG e GitHub aguardando ok do
Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52 validou o degrau 1, a v53
ligou o coletor de identidade; a v54 ataca o degrau 2.

## Gap real que a v54 fecha

O degrau 2 da escada v51 (AOB com exatamente 1 hit) era alimentado
por `ev.signature_unique`, hardcoded `-1`: nenhuma coleta existia,
então o degrau nunca podia ser provado nem recusado honestamente
num combo novo. E o hook da câmera continua preso a RVA fixo da
01.002.001 — numa versão nova do GTA, achar o site pela assinatura
é o passo multi-versão, não chutar offset.

## Melhoria real

- **Módulo puro `kbm_v54.*`** (sem alocação, host-testado): scanner
  AOB streaming dos 13 bytes originais do site
  `camLookAroundHelper::Update` (mesmos bytes já conferidos em
  `kbm_gta6.c`), com overlap entre chunks (hit partido na fronteira
  é achado uma vez), sem hit atravessando gap de range, contando
  hits dos bytes originais e do nosso jump separadamente, com RVA
  do 1º/2º hit original e do jump.
- **Veredito fail-closed**: só varredura completa de todos os ranges
  executáveis legíveis conta o degrau 2 (`aob_one_hit`). Texto
  execute-only (prot=4) = `xo_no_aob` com hits desconhecidos — o
  leitor DMAP nunca é apontado para página XO para forçar. Scan
  truncado/erro de leitura/identidade que muda no meio =
  incompleto, hits são piso, nunca prova de unicidade. Nosso jump
  achado 1× com 0 originais = `hooked_site_found`: prova que o hook
  está neste processo, **não** o degrau 2 de combo novo (os bytes
  originais estão debaixo do jump). 0 ou ≥2 originais em scan
  completo = recusa nomeada (`aob_zero`/`aob_not_unique`).
- **Coletor no bridge/gta6**: thread worker read-only reusando a
  classificação vmmap + leitor guardado do scanner E×F (XO/DEVICE
  fora, identidade pid/title/base/CR3 revalidada por chunk), só
  ranges executáveis do módulo, tetos de 256 MiB/30 s, 1 scan
  concluído por pid, máx. 3 rodadas falhas com cooldown de 10 s,
  nunca junto de captura E×F, fora do caminho quente de input.
  Sem símbolo novo no payload (mesmos imports da v53; regressão
  LUNA-E04 não repetida). Log `v54 aob collect ...` por rodada.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe `v35.v54`
  (veredito, hits, RVAs, texto legível/XO, bytes varridos) e
  alimenta a escada v51 — degrau 2 só com scan completo deste
  title; a tela `/test` ganha a linha **assinatura AOB v54**. No
  host (sem console) segue `not_collected` honesto.

## Testes (VM)

- `tests/test_v54.c`: **29 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`) — hit único com RVA, hit partido entre chunks
  e byte a byte achado uma vez, sem hit atravessando gap, 2
  originais + 1 jump contados separados, vereditos
  `aob_one_hit`/`hooked_site_found`/`aob_zero`/`aob_not_unique`,
  XO parcial/total, truncado, drift e erro de leitura recusando
  sem contar degrau.
- Suíte host completa + HTTP (`build_wsl.sh`, com asserts novos de
  `v35.v54`) verde, incluindo regressões v24–v53. Log em
  `logs/build-v54.log`.
- ELF bridge e diag compilados com o SDK em cache + LLVM 23:
  bridge 3.006.736 bytes, SHA-256
  `733596e1db8201811029289330a13eff7514008f9bd785784c7fb5102805ecc7`.
  Imports UND idênticos aos da v53 (99 símbolos, diff vazio — sem
  import novo, regressão LUNA-E04 não repetida). Primeira tentativa
  parou no `test_gta6_sim` por `maybe-uninitialized` pré-existente
  em `find_gta_family_collect`; inicialização explícita corrigiu.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.054.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos; com o ok dele, o PKG sai do mesmo
staging das versões anteriores (launcher + payload byte a byte =
ELF v54) e o repo é atualizado sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum scan rodou ainda no console do Miguel**: se o `.text`
  do GTA for execute-only no stack dele, o veredito honesto é
  `xo_no_aob` e o degrau 2 segue sem prova por essa rota — a foto
  da linha v54 no F10/F11 diz qual caso é, sem chute. Se for
  legível e o hook já estiver instalado, o esperado é
  `hooked_site_found` (jump 1×, originais 0).
- A assinatura é só a do site da câmera conhecido; assinatura do
  prompt de ícone continua não coletada.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v54 (01.054.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo (o scan roda
   sozinho em segundo plano, somente leitura).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v53. F10/F11: foto
   das linhas **escada de perfil v51**, **coletor de identidade
   v53** e **assinatura AOB v54**.
4. Foto/vídeo do que não responder; rollback é o PKG v53.
