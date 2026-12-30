# LUNA KBM VI v52 — identidade do sistema (degrau 1 da escada)

KBM 0.70.0 · Title PPSA51258 · PKG pretendido Jogos 01.052.000.
Base v51 intacta (ELF v51 conferido:
`c9cf2f64de0ea27158c04059829523ac687e95cbaa8013d5f4500dfb9a0b1027`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. **PKG e GitHub aguardando ok do
Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada de promoção executável; a v52 fecha o furo do
degrau 1 dela.

## Gap real que a v52 fecha

Na v51, o degrau 1 (`identity_system`) confiava na alegação do
chamador: qualquer title/versão/firmware não-vazios rotulados
`SYSTEM` contavam, sem conferir se os valores vieram de metadado do
sistema, se estavam bem-formados ou se concordavam entre si. E a
única identidade que o bridge tinha era `camera_code_match` —
circular, recusada com razão. Ou seja: não existia caminho honesto
para o degrau 1 ser provado.

## Melhoria real

- **Módulo puro `kbm_v52.*`** (sem alocação, host-testado, padrão
  v41–v51): extrator estrito e limitado dos campos de identidade do
  `param.json` do sistema (`titleId`/`contentVersion`/`contentId`,
  mesmo formato do `sce_sys/param.json` do launcher) + checagens
  cruzadas antes de qualquer coisa contar como degrau 1.
- **Proveniência é atestação do coletor**: só
  `SYSTEM_PARAM_JSON` (coletor leu o arquivo do sistema) pode
  provar; `camera_match`, alegação do usuário e não-coletado nunca
  contam, por melhor formado que o texto esteja — o parser sozinho
  não prova de onde os bytes vieram, e o código diz isso.
- **Recusas nomeadas, fail-closed**: chave duplicada (nunca
  first-match), escape/controle no valor, campo faltando, entrada
  >64 KiB, `titleId` fora de PPSA+5 dígitos, versão fora de
  NN.NNN.NNN, `contentId` de outro title emprestando identidade,
  `param.json` de outro title que o processo aberto, firmware fora
  da lista discreta v31 (14.30 recusa) e title fora da família
  conhecida (`unknown_combo`).
- **Semântica da matriz preservada**: versão futura do title
  conhecido prova a identidade mas a classe segue `REFUSED`
  (coleta apenas) até existir linha com evidência; COMPAT prova
  degrau 1 e continua coleta; só o combo exato do Miguel é
  `KNOWN`. Identidade provada alimenta a escada v51 como `SYSTEM`
  (próximo degrau: AOB 1-hit) sem liberar escrita.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v52` (veredito, classe, campos achados, degrau 1 provado ou
  não) e a tela `/test` ganha a linha **identidade do sistema
  v52**. Como ainda não há coletor no bridge lendo o `param.json`
  do GTA, o estado real hoje é `not_collected` e a escada continua
  parando honestamente no degrau 1 — nada inventado.

## Testes (VM)

- `tests/test_v52.c`: **38 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`; LeakSanitizer não roda neste ambiente) —
  combo do Miguel via param.json do sistema = provado/KNOWN e a
  escada v51 avança só o degrau 1; mesma bytes com proveniência
  circular/usuário recusa; duplicada/faltando/mismatch de
  content/title recusam; escape, versão malformada, não-objeto,
  valor não-string e chave enterrada em string recusam; COMPAT
  prova identidade sem virar suporte; versão futura = identidade
  provada + classe REFUSED; title desconhecido e FW 14.30/0
  recusam; entrada oversized recusa antes de parsear.
- Suíte host completa + HTTP (`build_wsl.sh` etapas 1–4, com
  asserts novos de `v35.v52`) verde, incluindo regressões
  v24–v51. Log em `logs/build-v52.log` (duas primeiras tentativas
  pararam no ELF por `LLVM_CONFIG` ausente/relativo no ambiente;
  testes/HTTP passaram nas três).
- ELF bridge e diag compilados com o SDK em cache + LLVM 23
  (`LLVM_CONFIG=/usr/bin/llvm-config-23`): bridge 2.970.256 bytes,
  SHA-256
  `e2901b01dc2222926d53733a0574517744d5b15498d53e276b5161e439b32a12`.
  Imports UND idênticos aos da v51 (99 símbolos, diff vazio — sem
  import novo, regressão LUNA-E04 da v25 não repetida).

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.052.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos; com o ok dele, o PKG sai do mesmo
staging das versões anteriores (launcher + payload byte a byte =
ELF v52) e o repo é atualizado sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma identidade nova foi coletada no console**: a v52 é o
  validador do degrau 1, não a coleta. Falta o coletor no bridge
  ler o `param.json` do GTA instalado (caminho/permissão no stack
  do Miguel ainda não provados) e atestar a proveniência.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v52 (01.052.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R e mouse iguais à v51. F10/F11: foto das
   linhas **escada de perfil v51** e **identidade do sistema v52**
   (esperado hoje: `not_collected`, degrau 1 não provado).
3. Foto/vídeo do que não responder; rollback é o PKG v51.
