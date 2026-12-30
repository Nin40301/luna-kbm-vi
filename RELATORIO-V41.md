# LUNA KBM VI v41 — NKRO sem corte de 6 teclas (HID amplo)

KBM 0.59.0 · PKG Jogos 01.041.000 · Title PPSA51258.
Base v40 intacta (PKG v40 conferido antes/depois:
`3f737ccb89ef7569d07ab320cccae79cd88c341165969900961707e757650e63`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v41 fecha o item NKRO da pesquisa HID
(`PESQUISA-HID-GENERICO-PS5-LUNA.md`, P1 item 7) e o descriptor
de configuração grande (P0 item 3).

## Gap real que a v41 fecha

O decode de teclado normalizava tudo para o report boot de 8 bytes:
**só as 6 primeiras teclas em ordem do descriptor sobreviviam**.
Num teclado NKRO, W+A+Shift+Espaço+E+R+Tab perdia tecla — e podia
perder justamente WASD, porque bitmap ordena por usage (A antes de
W). Separado: `probe_device` lia o descriptor de configuração num
buffer de 2048 B; composite gamer (áudio+RGB+vendor) passava disso
e o device ficava invisível na varredura.

## Melhoria real

- **Decode NKRO completo** (`kbm_hid_decode_keyboard_full` /
  `kbm_hid_decode_both_full_i32`): até **32 teclas simultâneas**,
  com `total`/`truncated` declarados quando passa do cap.
  Array, bitmap NKRO e interface única kb+mouse (report IDs) usam
  o mesmo caminho. O decode legado de 8 bytes continua existindo
  para compatibilidade.
- **Engine aceita o conjunto inteiro** (`kbm_keyboard_keys`):
  press/release de todas as teclas, chord v32 preservado (release
  → modificador → tecla), ErrorRollOver mantém estado anterior,
  arbitragem de dono igual à do boot. `kbm_keyboard` virou wrapper.
- **Boot view por prioridade** (`kbm_v41_boot_view`): a tela guiada,
  hotkeys e test state continuam consumindo 8 bytes, mas os 6
  slots agora são WASD > Espaço/E > Tab/R > F/Q > Enter/Esc/M/
  setas > resto — nunca mais WASD fora por ordem do descriptor.
- **Supressão vale pro conjunto inteiro**: Enter guiado, M triplo
  e Ctrl+Alt removem a tecla também além da 6ª posição
  (`kbm_v41_remove_key`); detecção dessas teclas lê o conjunto
  completo, não só o boot view.
- **Diagnóstico NKRO**: API `/api/test_state` expõe
  `hid.kb_keys_max`, `kb_last_count`, `kb_over6_reports`,
  `kb_truncated_reports`; UI `/test` mostra a linha
  `NKRO teclas (v41)`.
- **Descriptor de configuração 2048 → 8192 B** (estático,
  serializado por mutex entre scanner/watcher): composite gamer
  grande volta a ser enumerado.

## Testes (VM)

- `tests/test_v41.c`: **45 checks PASS** (10 teclas simultâneas no
  engine, release da 7ª+, rollover, prioridade do boot view,
  supressão no conjunto, cap 32 com total=40/truncated) +
  ASan/UBSan PASS.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v26–v40, HTTP e
  simulação GTA VI. Log em `logs/build-v41.log`.
- ELF bridge e diag compilados; imports conferidos sem
  `calloc`/`qsort` novos (regressão LUNA-E04 da v25 não repetida).
- Staging PKG validado com payload byte a byte igual ao ELF novo,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  LaunchReady (source e package) e roundtrip/extract com payload
  idêntico ao ELF.

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.457.717
  bytes, SHA-256
  `bc30542e6d00a3300ddaa46ad93b2474012b3bd87332867559481a2756741a7d`.
- ELF: `luna-kbm-vi-v41.elf`, 2.797.592 bytes, SHA-256
  `e1b17afddd6c2ce17c9f61356401301ae671fc1d667b1e6ee84ce6948fc30aef`.
- ZIP: `luna-kbm-vi-v41.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- Teclado **boot 6KRO** continua limitado pelo hardware
  (ErrorRollOver na 7ª tecla); NKRO de verdade exige report
  protocol/bitmap do device. O teclado genérico do Miguel ainda
  não foi classificado NKRO × 6KRO — a linha NKRO no F10/F11
  mostra isso no teste dele.
- Report NKRO maior que 2 pacotes do endpoint continua decodando
  parcial (cap anti-cola de reports do v13 mantido de propósito:
  pedir o máximo do descriptor cola reports cheios e adiciona
  latência). Bitmap de 16 B em MPS 8 já entrega as 32 teclas.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`) e sensação com
  7+ teclas: só o console prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v41 (01.041.000) por cima; abrir a LUNA.
2. No GTA: segurar W+Shift+Espaço+E e abrir Tab sem soltar;
   conferir se nenhuma tecla some.
3. F10/F11: linha `NKRO teclas (v41)` — foto dela.
4. Foto/vídeo do que não responder; rollback é o PKG v40.
