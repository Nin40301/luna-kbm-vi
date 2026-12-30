# LUNA KBM VI v48 — scanner faixa estendida fatiada + custo medido (HID amplo)

KBM 0.66.0 · PKG Jogos 01.048.000 · Title PPSA51258.
Base v47 intacta (PKG v47 conferido antes/depois:
`ff07c975e7ef502b1064dec6b610bbd85c75f083f7b6261abc8ba4f53723aa52`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v48 fecha o item P2 12 da
PESQUISA-HID-GENERICO-PS5-LUNA.md (scanner: ampliar faixa ugen com
custo medido).

## Gap real que a v48 fecha

Até a v47 o scanner só probava `/dev/ugen<bus 0–2>.<dev 2–31>`
(90 paths). Teclado/mouse atrás de hub grande ou KVM que enumerasse
fora dessa caixa (bus 3, ou dev 32+) nunca era visto — sem log, sem
diagnóstico, device morto. Ampliar a caixa de uma vez probaria
~2,8× paths a cada passada de 1 s num console onde o custo de probe
não está provado.

## Melhoria real

- **Módulo puro `kbm_v48.*`** (sem alocação, medições injetadas,
  host-testado), seguindo o padrão v41–v47.
- **Espaço canônico de 248 paths**: primário bus 0–2 × dev 2–31
  (90, exatamente a faixa/ordem da v47) + estendido bus 3 × dev
  2–63 e bus 0–2 × dev 32–63 (158).
- **Passadas fatiadas**: toda passada varre o primário inteiro
  (latência de plug do caso comum inalterada) + **uma fatia** do
  estendido (`extended_index % slices == slice`). Padrão 8 fatias:
  device estendido é visto em até 8 passadas (~8 s na cadência de
  1 s) e a passada cresce só ~20 paths (110 no total). O cache
  negativo da v46 continua pulando path conhecido; a capacidade do
  cache subiu de 96 para 256 para cobrir os 248 paths.
- **Custo medido + backoff adaptativo**: o bridge alimenta duração
  e contadores probe/skip/find de cada passada. Passada >250 ms
  dobra as fatias (até 16, ~10 paths estendidos/passada); 8
  passadas seguidas <50 ms dividem de volta (mínimo 4), com
  histerese. Veredito nomeado: `unknown_no_pass`,
  `scan_cost_ok`, `scan_cost_high_backoff` — sem passada, nada é
  inventado. Log quando as fatias mudam e quando um match acontece
  fora da faixa v47 (`v48 extended scan: matched ...`).
- **Diagnóstico API/UI `/test`**: `/api/test_state` (`hid.v48_*`) e
  `/api/prompt_icons_state` (`v35.v48`) expõem passadas/fatias/
  paths/probes/skips/finds/achados estendidos/duração última e
  máxima/backoffs/speedups/veredito. UI `/test` ganha a linha
  **Scanner faixa estendida (v48)**. Sem provider, zeros/
  `unknown_no_pass`.

## Testes (VM)

- `tests/test_v48.c`: **1486 checks PASS** (coordenadas canônicas
  primário = caixa/ordem v47, estendido bus 3 + dev 32–63,
  unicidade dos 248, cobertura: primário toda passada e estendido
  exatamente uma vez por ciclo de fatias, note skip≠probe/find
  estendido separado, backoff >250 ms com fronteira, teto 16,
  speedup só após 8 passadas rápidas com reset por passada média,
  piso 4, diag sem passada) + ASan/UBSan PASS
  (`logs/test-v48-asan.log`).
- `tests/test_v46.c` adaptado à capacidade nova (248 paths cabem,
  eviction continua stalest): 219 checks PASS.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v47 e HTTP com
  asserts novos de `hid.v48_*` e `v35.v48`. Log em
  `logs/build-v48.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`.
- ELF bridge e diag compilados; imports UND idênticos aos da v47
  (bridge 99 símbolos, diag 101, sem `calloc`/`qsort` novos —
  regressão LUNA-E04 da v25 não repetida).
- Launcher: ELF v48 copiado para `launcher/luna-kbm.payload` e
  launcher rebuildado (`logs/build-launcher-v48.log`). Staging
  validado com payload byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady (package)
  e roundtrip/extract com payload idêntico ao ELF e `param.json`
  01.048.000 categoria Jogos (0).

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.523.289
  bytes, SHA-256
  `f75465cbef3572595536a1d1f7f886988d1964c8249742f071e07bbabf6a062b`.
- ELF: `luna-kbm-vi-v48.elf`, 2.880.208 bytes, SHA-256
  `ee2d151457ceda3623e54d73f782e31f2c54eecfdd877e7965c71a6b48fa2e5c`.
- ZIP: `luna-kbm-vi-v48.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- **Não está provado que o PS5 enumera bus 3 ou dev 32+** para
  hub/KVM, nem o custo real de abrir path ugen inexistente no
  console. A v48 mede esse custo na linha v48 e se protege com
  backoff, mas só um hub/KVM real no console do Miguel prova o
  achado estendido (`total_extended_finds` > 0).
- Device estendido leva até ~8 passadas (~8 s) para ser visto no
  pior caso (4 s se as fatias caírem para 4, 16 s se o backoff
  subir para 16). Primário continua na passada seguinte, como na
  v47.
- Passada que captura device termina cedo (um device novo por
  passada, regra antiga): `last_paths` parcial é honesto, e a fatia
  seguinte continua o ciclo — cobertura estendida completa pode
  levar um ciclo a mais em sequência de capturas.
- O scanner só roda com slot livre e captura desejada (regra
  antiga): com 3 workers KBM + pad ocupados, nenhuma passada nova
  é contada.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`): só o console prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v48 (01.048.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R iguais à v47. F10/F11: foto da linha
   v48 (passadas subindo, fatias 8, última ~110 paths, custo
   `scan_cost_ok`, duração baixa).
3. Se tiver hub USB/KVM: plugar teclado/mouse atrás dele e esperar
   até ~10 s; foto da linha v48 (achados fora da faixa v47) e do
   log se aparecer `v48 extended scan`.
4. Foto/vídeo do que não responder; rollback é o PKG v47.
