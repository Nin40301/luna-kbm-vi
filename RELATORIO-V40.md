# LUNA KBM VI v40 — gaps de ações fechados (161/161)

KBM 0.58.0 · PKG Jogos 01.040.000 · Title PPSA51258.
Base v39 intacta (PKG v39 conferido antes/depois:
`4a1fde8161665e5e599458a3b7ed03a64e2a44c33ac94ac6b6decd7ae29d9ce9`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v40 fecha

A v39 provou 15 ações do inventário sem classificação de prompt:
esquiva, navegação rápida, scan Waink, inspecionar, recusar
ligação ×2, navegação D-pad de menu (4) e celular (4) e pedalar
forte da bicicleta. A v40 fecha os 15 no papel, na engine e na
auditoria — sem inventar prompt onde o botão é ambíguo.

## Melhoria real

- **Novas macros tap/hold na engine** (mesmo padrão Alt/Tab):
  - bit 59 `HOLD_DPAD_DOWN_TAP`: **Z toque** = objetivo (D-pad
    baixo); **Z segurar ≥350 ms** = navegação rápida (D-pad baixo
    segurado).
  - bit 60 `TAP_SCAN_HOLD_SUBOPTIONS`: **Y toque** = scan Waink
    (D-pad cima+R1); **Y segurar ≥350 ms** = subopções (D-pad
    baixo).
  - bit 61 `TAP_THROW_HOLD_INSPECT`: **Mouse3 toque** = trajetória
    (R3); **Mouse3 segurar ≥350 ms** = inspecionar (L2+R3).
  - Esquiva já existia: **Alt toque** = Circle/esquiva; Alt
    segurar = trocar personagem. Setas já navegam menu/celular
    via D-pad; **Backspace** = Circle (voltar/recusar ligação).
- **Perfil GTA atualizado** (`data/profiles/gta6.json`): objective
  (Z), suboptions (Y) e throw_path (Mouse3) usam as macros novas.
  Tokens novos no gerador, no parser de outputs e labels EN dentro
  do limite de 47 bytes. Correção real achada pela suíte: buffer
  `part[24]` em `kbm_out_parse` era pequeno para
  `TAP_SCAN_HOLD_SUBOPTIONS` (24 caracteres) — virou `part[32]`;
  sem isso persistência/custom load rejeitava o token novo.
- **Módulo puro `kbm_v40`** (sem alocação, host-testado): auditoria
  inversa completa — **161/161 ações classificadas**, planejadas
  68, ambíguas 37, sem prompt por desenho 56, **faltando 0**,
  gaps fechados 15. Cobertura de prompts **73/107** planejados
  com toggle ON e sem sinal E×F (suplemento v40: 15 prompts,
  4 planejados, 11 ambíguos). Catálogo sem âncora no inventário:
  26 (inalterado).
- **Ambíguo continua fail-closed, sem prompt inventado**:
  menu/celular/recusar ligação dividem botão com ações a pé;
  pedalar forte tem conflito inventário (L3) × perfil
  (Cross+analógico) — só o console decide o prompt desenhado.
- **Renderer continua não provado**: `renderer_ready=0`,
  `draw_allowed=0`; nenhum ícone é trocado ainda. Legenda/
  diagnóstico não é ícone real.
- **Wiring real**: API `/api/prompt_icons_state` expõe
  `v35.v39.v40` e a lista `actions` usa a classificação v40
  (buffer JSON 131072→196608 bytes); UI `/test` mostra auditoria
  v40, gaps fechados, cobertura e a lista dos gaps.

## Testes (VM)

- `tests/test_v40.c`: **843 checks PASS** (ações 161/161,
  gaps=15 fechados, cobertura=73/107).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v26–v39, HTTP e
  simulação GTA VI. Log em `logs/build-v40.log`.
- ELF bridge e diag compilados; imports conferidos sem
  `calloc`/`qsort` novos (regressão LUNA-E04 da v25 não repetida).
- Staging PKG validado com payload byte a byte igual ao ELF novo,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  LaunchReady (source e package) e roundtrip/extract com payload
  idêntico ao ELF.

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.457.717
  bytes, SHA-256
  `3f737ccb89ef7569d07ab320cccae79cd88c341165969900961707e757650e63`.
- ELF: `luna-kbm-vi-v40.elf`, 2.774.248 bytes, SHA-256
  `795ef8c2e521728a3a90a7543082b23fdd9151738408de6c6ba0483354cab4fa`.
- ZIP: `luna-kbm-vi-v40.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`), Z/Y/Mouse3
  tap/hold em jogo, esquiva no Alt, recusar ligação no Backspace
  e pedalar forte: só o console prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console; arquitetura multi-perfil não é prova
  universal.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v40 (01.040.000) por cima; abrir a LUNA.
2. No GTA: Z toque (objetivo) e Z segurado (navegação rápida);
   Y toque (scan) e Y segurado (subopções); Mouse3 toque
   (trajetória) e segurado (inspecionar); Alt toque (esquiva).
3. Menu/celular: setas navegam, Backspace volta/recusa ligação.
4. Foto/vídeo do que não responder; rollback é o PKG v39.
