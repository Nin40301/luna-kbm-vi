# Relatório v30 — LUNA KBM VI (interface TV-first + HID amplo)

KBM 0.48.0 · PKG Jogos 01.030.000 · Title PPSA51258.
Base: `app-v29` (coleta E×F intacta, sem esperar o teste de coleta).
**Não é a v100 e não troca ícone** — `renderer_ready=0`, sombra/ícone
seguem dependendo da coleta no console. A v30 avança dois marcos que
não dependem dela: HID genérico e interface de TV.

## Melhorias reais

### HID amplo
1. **MOUSE6/MOUSE7/MOUSE8 funcionam.** O engine só lia 5 botões
   (`buttons & 0x1f`); agora lê os 8 (`& 0xFF`), com nome bindável,
   captura, disconnect soltando os três e arbitragem de dono.
   Mouse MMO/gamer deixa de perder botão lateral extra.
2. **Roda horizontal (hwheel/AC Pan) utilizável.** Era decodificada e
   descartada no bridge; agora vira pulso bindável
   `WHEEL_LEFT`/`WHEEL_RIGHT` (mesma duração da roda vertical,
   captura reconhece, expira sozinho, reset limpa).
3. **Teclas ABNT2/ISO/JIS/F13–F24 bindáveis por nome:**
   `NONUS_HASH` (0x32), `KP_COMMA` (0x85, keypad ABNT2),
   `INTL_RO`/`INTL_YEN`/`INTL2/4/5` (0x87–0x8B), `LANG1/2`,
   `F13`–`F24`, `MUTE`/`VOL_UP`/`VOL_DOWN` (página 0x07).
4. **bInterval correto por velocidade** (`src/kbm_v30.*`): LS/FS é
   linear em ms; HS é 125 µs × 2^(bInterval−1) (bInterval=4 é 1 ms,
   não 4 ms; =1 é 125 µs/8 kHz). Velocidade só é inferida quando é
   prova (`max_packet>64` ⇒ HS); sem prova fica `unknown` com
   `interval_us=0`/`nominal_hz=0` — nunca mais ms/Hz inventado.
   API `/api/test_state` expõe `usb_speed`, `interval_us`,
   `nominal_hz` ao lado dos campos antigos.

### Interface TV-first (test/index/hud)
5. **Safe-area de 5%** (`5vh 5vw`) contra overscan da TV.
6. **Corpo ≥20 px** (`clamp(20px,1.35vw,26px)`), alvos ≥56 px.
7. **Foco visível de verdade:** anel 4 px rosa + escala 1,03 em
   `:focus-visible` (nunca só cor), `scroll-padding` p/ não esconder
   o foco atrás de barra fixa.
8. **Contraste de borda** sobe de `#5b3a86` (2,27:1) para `#8b5cf6`
   (≥3:1), mantendo roxo/rosa.
9. **Fonte 100/125/150%** com botões A−/A+ persistentes
   (`luna_font_scale`) em test/index; `prefers-reduced-motion`
   respeitado nas três páginas.

## Testado na VM
- `tests/test_v30.c` novo: 64 checks — tabela LS/FS/HS × bInterval,
  unknown nunca inventa, nomes novos, MOUSE6–8 no engine/frame,
  hwheel pulso/expira/captura, disconnect, marcadores TV nas 3
  páginas. PASS + ASan/UBSan.
- Suíte host completa + HTTP + i18n (9 idiomas × 217 chaves): PASS
  (build completo `build_wsl.sh`, log em `entrega/v30/logs/`).
- Coleta v29 intacta: `test_v29` 46 checks e `test_exf_backend`
  308 checks PASS sem alteração de comportamento.
- Payload sem imports novos perigosos (sem `calloc`/`qsort`).
- Staging válido, LunaPkgTool validate/VerifyChecksums
  `Accepted=True`, `IsLaunchReady=True`, roundtrip com payload
  idêntico ao ELF, param 01.030.000.
- PKG 5.195.317 bytes
  `e486b42b1a984c396e8ff465e6c1e1a67e4d65b6fefc93ab22c97885627c0fc6`;
  ELF `8632b30eb5d47d25b7cb4a03a901702d2a65f6077edac8a2accee94e9c620e18`.
- v29 intacta (hash do PKG conferido). Nada escrito no PS5.

## Só o PS5 prova
Abertura sem tela preta, leitura a 3 m na TV do Miguel, mouse com
botões 6–8/hwheel reais e o `interval_us` do mouse dele. A coleta
E×F segue o roteiro da v29 (Boot 1 → Boot 2 → exportar JSON);
com candidato sobrevivente, o próximo marco é sombra validada e o
primeiro ícone real triângulo→F atrás do gate completo.
