# LUNA KBM VI v50 — descriptor/report HID grandes (HID amplo)

KBM 0.68.0 · Title PPSA51258 · PKG pretendido Jogos 01.050.000.
Base v49 intacta (PKG v49 conferido antes/depois:
`ab850173bf55b7a56c698756782d78f1a0e34c80e40b46cf1f0dcd47fa231830`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v50 fecha o item de limites da matriz da
PESQUISA-HID-GENERICO-PS5-LUNA.md ("descriptor >4096 B ou >384
campos = rejeitado; report >64 B truncado").

## Gap real que a v50 fecha

Até a v49 um report descriptor acima de 4096 bytes era rejeitado
inteiro, um mapa acima de 384 campos expandidos descartava os
campos do fim em silêncio e um report de entrada acima de 64 bytes
era truncado em todas as etapas (parser, buffer USB_FS e tamanho
pedido pelo bridge). Teclado/mouse gamer composite (bitmap NKRO +
consumer + macro no mesmo descriptor, mouse MMO com report longo)
morria ou perdia tecla/botão sem motivo nomeado.

## Melhoria real

- **Caps dobrados de ponta a ponta**: descriptor 4096→**8192 B**,
  campos expandidos 384→**768**, report 64→**128 B**
  (`KBM_HID_MAX_DESC_BYTES/FIELDS/REPORT_BYTES` e `KBM_MAX_REPORT`
  do USB_FS, que limita buffer e pedido do bridge).
- **Módulo puro `kbm_v50.*`** (sem alocação, host-testado, padrão
  v41–v49): classifica cada descriptor parseado contra os caps
  antigos e novos — `standard_within_v49_caps`,
  `large_accepted_v50`, `over_v50_cap_refused`,
  `unknown_no_descriptor` — e conta parseados/grandes aceitos/
  recusados/falhas com máximos vistos. Descriptor declarado maior
  que o buffer é recusa nomeada, nunca corte silencioso.
- **Diagnóstico API/UI `/test`**: `/api/test_state` (`hid.v50_*`) e
  `/api/prompt_icons_state` (`v35.v50`) expõem veredito, contadores,
  máximos e caps em vigor. UI `/test` ganha a linha
  **Descriptor/report grande (v50)**. Log único quando um device
  grande é aceito (`v50 large HID descriptor accepted: ...`).

## Testes (VM)

- `tests/test_v50.c`: **32 checks PASS** + ASan/UBSan PASS —
  fronteiras de classificação nos caps antigos/novos; bitmap NKRO
  de 512 usages (520 campos, report de 65 B) parseia inteiro e a
  tecla A decodifica (na v49 os campos após 384 sumiam e o report
  truncava em 64); descriptor de ~5 KB (long items de padding)
  parseia; 8193 B é recusado `KBM_HID_ERR_TOO_MANY` e contado
  `over_cap`; device padrão segue `standard`; falha de parse não
  vira `over_cap`.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v49 e HTTP com
  asserts novos de `hid.v50_*`. Log em `logs/build-v50.log`.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`):
  bridge 2.914.312 bytes, SHA-256
  `2bf03cbdd81d0fb3513ef55f444adad3d554e367eacb3c61a13d85d1e22e2f3e`.
  Imports UND idênticos aos da v49 (99 símbolos, diff vazio — sem
  import novo, regressão LUNA-E04 da v25 não repetida).

## Bloqueio do PKG nesta rodada

O PKG 01.050.000 **não foi gerado**: a ferramenta de empacotamento
local (`tools-pkg/LunaPkgTool` + `LibProsperoPKG`) caiu numa
verificação de risco de execução do ambiente e não foi executada
sem confirmação explícita do Miguel. ELF, relatório e ZIP da
entrega estão prontos; com o ok dele, o PKG sai do mesmo staging
das versões anteriores (launcher + payload byte a byte = ELF v50).

## Limites honestos / só o PS5 prova

- **Nenhum device grande real foi testado** — a aceitação é provada
  em host com descriptor sintético. Device acima dos caps novos
  (descriptor >8192 B, >768 campos, report >128 B) continua
  recusado/truncado, agora com motivo nomeado na linha v50.
- Mapa maior ocupa mais memória por endpoint (~18 KB) e o
  `pre_maps[2]` do worker dobra para ~37 KB de stack; sem prova de
  stack no console, instalação/abertura só o PS5 do Miguel prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v50 (01.050.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R e mouse iguais à v49. F10/F11: foto da
   linha v50 (device comum: `standard_within_v49_caps`).
3. Se tiver teclado/mouse gamer composite ou NKRO grande: plugar
   e conferir se todas as teclas/botões respondem; foto da linha
   v50 (`large_accepted_v50`, maior desc/campos/report).
4. Foto/vídeo do que não responder; rollback é o PKG v49.
