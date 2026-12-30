# LUNA KBM VI v79 — teste de saúde do teclado / tecla W (qualidade PC)

KBM 0.97.0 · Title PPSA51258 · PKG pretendido Jogos 01.079.000.
Base v78 intacta (ELF v78 conferido antes e depois:
`208c7ee026d8a4e712aab487d1c016f353a9b3d040f81b64d84671a7e80f805b`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71–v73
entregaram o anti-judder opcional/adaptativo/lembrado, a v74
mediu o tremor parado, a v75/v77 mediram os switches de
atirar/mirar, a v76 o encoder da roda, a v78 o sensor dentro
do flick rápido; a v79 mede o teclado, na tecla de movimento.

## Gap real que a v79 fecha

Nada media o teclado. W gasto de teclado genérico tem chatter
(um toque registrando duas vezes: personagem anda aos
trancos, menu pula) ou dropout segurando (W solta sozinho:
personagem para de andar, carro corta a aceleração no meio
do hold) — lendo exatamente como "movimento inconsistente".
DPI (v69), linearidade (v70), tick (v66–v73), tremor (v74),
switches/roda do mouse (v75–v77) e flick (v78) não separam
isso; sensibilidade/mapeamento não conserta contato morrendo.

## Melhoria real

- **Novo módulo puro `kbm_v79.*`** (sem alocação, host-testado,
  relógio injetado), adaptando a máquina de estados da v75:
  sessão guiada na tela `/test`. Iniciar, segurar o W ~3 s,
  soltar e tocar o W 10 vezes devagar (1 por segundo);
  conclui sozinho com janela de conferência após o 10º toque.
  Alimentada no callback de report de teclado pelo conjunto
  real de teclas (NKRO `kb_full` quando decodificado, slots
  boot senão), reduzido a `w_down` (usage 0x1A) /
  `other_down` (outra tecla ou modificador — inclusive tecla
  suprimida pelo guided/hotkey, vista nos slots boot
  originais), só com sessão ativa, lock próprio breve no
  padrão v75–v78. Nada é suprimido: W na tela do teste
  continua entrada normal, hotkeys/guided intactos.
- **Veredito pelos eventos**: `key_clean`,
  `chatter_suspected` (≥2 toques extras ≤120 ms depois de
  soltar), `key_dropout_suspected` (≥2 soltadas curtas
  segurando), `key_fault_suspected` (os dois),
  `inconclusive_repeat` (um evento só pode ser o dedo —
  nunca chute).
- **Portões fail-closed nomeados**: `refused_released_early`,
  `refused_too_fast` (toques a 121–349 ms, extra segurado
  como toque, 11º toque no settle), `refused_other_key`,
  `refused_no_hold`, `refused_timeout`, `refused_tap_held`,
  `refused_incomplete`.
- **Nada aplicado**: nenhum debounce entra no teclado
  (comeria toque rápido legítimo e adicionaria latência ao
  movimento). O conserto nomeado na tela é físico: limpar/
  trocar o teclado ou remapear o movimento para uma tecla sã.
- **API/UI/log**: endpoint token-gated `/api/key_test` só
  diagnóstico (padrão v75–v78); `/api/prompt_icons_state`
  expõe `v35.v79` (toques x/10, extras, soltando segurando,
  maior gap, menor intervalo, duração dos toques); tela
  `/test` ganha a linha **teclado W v79** + botões
  iniciar/parar/cancelar; log `v79 key ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v78, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v79.c`: **158 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — sessão
  limpa, chatter (inclusive no settle), dropout, os dois,
  um evento inconclusivo (chatter e dropout), recusas
  nomeadas (cedo, rápido, outra tecla sozinha/junto/segurando,
  sem segurar, timeout, toque virando segurar, incompleto,
  11º toque no settle), fronteiras 120/121 ms, 349/350 ms,
  dropout 300/301 ms, tap-held 1500/1501 ms, graça, duplicados,
  orientação PT intermediária ("segure o W...").
- Suíte host completa + HTTP (asserts novos `v35.v79`, endpoint
  `/api/key_test` recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v78 verdes; i18n
  parity PASS (9 idiomas × 221 chaves, nenhuma chave nova).
  Warnings os mesmos da v78.
- KBM 0.97.0; ELF bridge 3.493.336 B, SHA-256
  `b8fda324408ab876da9cb74b4d7470cec2abb694c4e745fa5cc0c9533f250d8e`;
  diag 3.341.880 B, SHA-256
  `d621a0d00510f7f351558408e5fd015ec13a3bf8be3574256fc46f5b99ad5b37`.

## Entrega local (sem PKG)

- `entrega/v79/luna-kbm-vi-v79.zip` (ELF + relatório + roteiro
  + licenças/checklist + SHA256SUMS + log; **sem PKG**)
- `entrega/v79/luna-kbm-vi-v79.elf`

## Limite honesto / próximo passo

Nenhum teste de teclado rodou no console ainda — esperado
`key_clean`; foto da linha v79 é a prova. Se der
chatter/dropout, o conserto é no teclado (limpar/trocar ou
remapear o movimento), não na LUNA. Ícone real segue
bloqueado (sinal E×F, assinatura/site do prompt, renderer).
Com o ok do Miguel: PKG Jogos 01.079.000 do mesmo staging
(payload = ELF v79) e GitHub sem binários; roteiro =
instalar, jogar ~1 min andando/dirigindo com o W, teste do
teclado na tela do teste, foto das linhas v51/v53–v79 no
F10/F11 + JSON.
