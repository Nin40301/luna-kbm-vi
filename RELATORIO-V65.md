# LUNA KBM VI v65 — reconhecer mudança + quarentena (fecha v51–65)

KBM 0.83.0 · Title PPSA51258 · PKG pretendido Jogos 01.065.000.
Base v64 intacta (ELF v64 conferido antes e depois:
`70cad4754cb581e8322bca431c736aa7ede666f09ddf84ee808d9575fcbdbaed`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v58 alimentaram os degraus
1–6, v59 montou o pacote de prova do degrau 7, a v60 coletou as
partes da chave de perfil, a v61 criou o registro de provas
congeladas, a v62 o teste de prontidão para congelar, a v63 o
guarda de mudança de combo e a v64 persistiu a referência entre
boots. A v65 fecha a faixa.

## Gap real que a v65 fecha

O guarda v63/v64 era fail-closed sem saída humana: o ack existia
no módulo, mas o runtime passava sempre 0 e não havia UI. Combo
legítimo novo (GTA atualizado, firmware novo, instalação movida)
ficava em só-coleta para sempre, e registro de referência
corrompido/ilegível era beco sem saída — só apagar arquivo na mão
limpava, destruindo a evidência. Guarda sem saída explícita não é
suporte multi-versão terminado; é armadilha.

## Melhoria real

- **Módulo puro `kbm_v65.*`** (sem alocação, host-testado):
  decisão de ack/quarentena amarrada ao estado exato mostrado.
  Quando há mudança conhecida, o diagnóstico emite código curto
  derivado de seq+checksum da referência, máscara de mudança e
  digest do combo atual; para registro recusado, de status +
  fingerprint dos bytes recusados. Código FNV-1a-64
  não-criptográfico: amarra a confirmação ao estado; a
  autenticação é o token de sessão do endpoint, como em toda
  mutação da API.
- **Endpoint token-gated `/api/combo_ack`**
  (`action=ack_change|quarantine&code=XXXX-XXXX`): grava pedido
  one-shot consumido na próxima avaliação. Se o estado mover
  entre ler e confirmar, recusa nomeada
  (`ack_refused_stale_code` / `quarantine_refused_stale_code`)
  sem tocar a referência. Ack exige mudança conhecida + núcleo
  atual completo (`ack_refused_no_change` /
  `ack_refused_incomplete_core`); adotado, seq+1 e salvo pela
  v64, prova antiga nunca reaproveitada (escada recomeça).
- **Quarentena no bridge**: renomeia o registro recusado para
  `combo-baseline-v64.txt.corrupt` (`.corrupt-2`…`-9`, primeiro
  nome livre), nunca apaga nem sobrescreve; só então o combo
  atual pode virar referência nova na mesma avaliação. Falha
  nomeia e mantém o registro intacto. Só
  `open/close/rename/snprintf`, já importados.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v65` (veredito,
  ack/quarantine ready, código, último resultado, próximo passo);
  tela `/test` ganha a linha **reconhecer mudança v65** e botão
  de confirmação que só aparece quando há algo para confirmar,
  com `confirm()` explicando a consequência em português simples.

## Testes (VM)

- `tests/test_v65.c`: **36 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — código
  determinístico e amarrado (digest/seq/máscara/fingerprint
  movendo recusa), ack sem mudança/núcleo incompleto recusado,
  quarentena de corrompido/too-big/ilegível, quarentena de
  registro saudável recusada, integração ack→v64 (seq 3→4,
  salvar, sem reaproveitar prova).
- Suíte host completa + HTTP (asserts novos de `v35.v65`,
  incluindo ack sem mudança recusado via endpoint) + patch via
  `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v1/.sdk`): exit 0, ver
  `logs/build-v65.log`. Regressões v24–v64 verdes; i18n parity
  PASS à parte. Primeira tentativa parou num inicializador
  faltante do `host_server` (campo novo do `KbmApi`); corrigido
  com `NULL` explícito e rebuild verde.
- ELF bridge 3.233.488 bytes, SHA-256
  `f9f42847650075d6023309c6d673ddbbcc45b002f811404a7be5baee5b4a4cb9`;
  diag 3.097.568 bytes, SHA-256
  `ab857a984b0a45608b2adfa23344f81b692e730be80ae64d09342a1ae00944e4`.
  Imports UND idênticos aos da v64 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.
- Memória antes do build: ~126 MiB livres, só sistema/runtime
  — nada encerrado.

## Fechamento da faixa v51–65

Com a v65, a faixa multi-versão tem o ciclo completo executável:
escada de promoção com prova degrau a degrau (v51), coletores de
identidade/assinatura/contexto/cave/escrita/rollback (v52–v58),
pacote de prova no console (v59), chave de perfil coletada (v60),
registro de provas congeladas como dados (v61), prontidão para
congelar (v62), guarda de mudança (v63), referência persistida
entre boots (v64) e saída humana explícita para mudança legítima
e registro corrompido (v65). O que a faixa **não** faz, por
desenho: promover combo sem prova no console dele — a tabela de
provas congeladas segue vazia até a foto/JSON do PS5 do Miguel
ser conferida fora do console. Próxima faixa do roadmap:
v66–80, qualidade PC (latência, polling, calibração DPI).

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.065.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v65/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v65) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum ack/quarentena rodou no console ainda**: esperado no
  combo atual do Miguel, linha **reconhecer mudança v65** com
  `ack_not_needed` dentro do GTA e nenhum botão. Botão só
  aparece se o combo tiver mudado desde a referência salva ou o
  registro estiver recusado — fotografar antes de apertar.
- Ack não prova combo novo nem libera escrita nova: ele só troca
  a referência; a escada de prova recomeça do zero para o combo
  adotado.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v65 (01.065.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas rodam sozinhas).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v64. F10/F11: foto
   das linhas v51, v53–v64 e **v65** (esperado `ack_not_needed`,
   sem botão) e exportar o JSON de `/api/prompt_icons_state` se
   der.
4. Se aparecer botão de confirmação, fotografar antes de
   apertar e mandar a foto.
5. Foto/vídeo do que não responder; rollback é o PKG v64.
