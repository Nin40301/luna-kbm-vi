# LUNA KBM VI v64 — referência de combo salva entre boots

KBM 0.82.0 · Title PPSA51258 · PKG pretendido Jogos 01.064.000.
Base v63 intacta (ELF v63 conferido antes e depois:
`f1738631dcd3b73fc6a3d6cbe785898b2231954d402696aa35e3525e9dd5afca`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v58 alimentaram os degraus
1–6, v59 montou o pacote de prova do degrau 7, a v60 coletou as
partes da chave de perfil, a v61 criou o registro de provas
congeladas, a v62 o teste de prontidão para congelar e a v63 o
guarda de mudança de combo.

## Gap real que a v64 fecha

A referência do guarda v63 vivia só em memória, neste boot. Se
algo mudasse com o console desligado — GTA atualizado, firmware
novo, instalação movida para armazenamento externo, kstuff/elfldr
trocados — o primeiro combo coletado no boot seguinte virava
silenciosamente a nova referência e a mudança nunca era nomeada:
exatamente o furo que o guarda existia para fechar, aberto em
todo reboot.

## Melhoria real

- **Módulo puro `kbm_v64.*`** (sem alocação, host-testado):
  codec estrito do registro de referência + decisão. Formato
  texto canônico de 11 linhas (header versionado, seq, firmware
  BCD, title, versão do GTA, instalação, modelo, kstuff, elfldr,
  hash de contexto, checksum FNV-1a-64 não-criptográfico).
  Decode exige header/chaves/ordem/formatos exatos, núcleo
  completo, checksum conferindo e re-encode byte a byte igual —
  truncamento, adulteração, lixo no fim e grafias alternativas
  recusam com motivo nomeado.
- **Store no bridge**: `/data/ps5-control-hub/combo-baseline-v64.txt`,
  leitura limitada a 1 KiB, escrita atômica tmp+fsync+rename.
  Só símbolos já importados pelo payload (fsync já vinha de
  `kbm_profiles_io`): imports UND idênticos aos da v63.
- **Ciclo de vida fail-closed**: o registro é carregado uma vez,
  antes de adotar qualquer coisa. Primeiro combo com núcleo
  completo (firmware+title+versão conhecidos) é adotado e salvo
  (`baseline_adopted_persist`); boots seguintes comparam com a
  referência do disco (`baseline_loaded_same` /
  `baseline_loaded_changed`, com o que mudou nomeado pela v63).
  Combo mudado nunca sobrescreve a referência em silêncio
  (ack continua 0 no runtime). Snapshot com núcleo incompleto
  nunca é adotado nem salvo (`baseline_waiting_core`) — metade
  conhecida não vira referência de todos os boots seguintes.
  Registro corrompido/ilegível nunca é apagado nem sobrescrito:
  só coleta, nomeado, até um humano decidir. Falha ao salvar
  tenta de novo no máximo 3 vezes e nomeia.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v64`
  (veredito, salva no console, veio do disco, seq, checksum,
  status/motivo da leitura, tentativas de salvar, próximo passo);
  tela `/test` ganha a linha **referência salva v64**. O JSON
  `v35.v63` segue igual, alimentado pelo guarda interno da v64.

## Testes (VM)

- `tests/test_v64.c`: **68 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — round-trip
  completo e com partes desconhecidas, encode recusando núcleo
  incompleto/firmware não-BCD/campo malformado, decode recusando
  adulteração (checksum), truncamento, lixo e registro grande,
  adoção+salvar no primeiro boot, núcleo incompleto esperando,
  memória-apenas sem store, boot seguinte mesmo combo com
  reaproveitamento, mudança com console desligado detectada sem
  trocar a referência, ack adotando com seq+1, corrompido/
  ilegível só-coleta sem sobrescrever, retry de salvar.
- Suíte host completa + HTTP (asserts novos de `v35.v64`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v1/.sdk`): exit 0, ver
  `logs/build-v64.log`. Regressões v24–v63 verdes.
- ELF bridge 3.220.232 bytes, SHA-256
  `70cad4754cb581e8322bca431c736aa7ede666f09ddf84ee808d9575fcbdbaed`;
  diag 3.067.920 bytes, SHA-256
  `92c24d783373ab98b8ee6429c7a0340f59b2b208a0c7ea1605a0db06d3c17fec`.
  Imports UND idênticos aos da v63 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.
- Memória antes do build: ~349 MiB livres, só sistema/runtime
  e o próprio build — nada encerrado.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.064.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v64/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v64) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum registro foi salvo/lido no console ainda**: esperado
  no combo do Miguel, linha **referência salva v64** com
  `baseline_adopted_persist` e salva=sim na primeira entrada no
  GTA, e `baseline_loaded_same` após reiniciar o console — a
  foto dos dois momentos é a prova de que a referência
  sobrevive ao boot. Se `/data/ps5-control-hub` não for
  gravável no stack dele, o veredito nomeia a falha de salvar
  em vez de fingir persistência.
- A referência salva não é prova congelada (v61) nem libera
  escrita: ela só impede ler prova de um combo como prova de
  outro, agora também entre boots.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v64 (01.064.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas rodam sozinhas).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v63. F10/F11: foto
   das linhas v51, v53–v63 e **v64** (esperado
   `baseline_adopted_persist`, salva=sim) e exportar o JSON de
   `/api/prompt_icons_state` se der.
4. Reiniciar o console, abrir LUNA/GTA e fotografar a linha
   v64 de novo (esperado `baseline_loaded_same`).
5. Foto/vídeo do que não responder; rollback é o PKG v63.
