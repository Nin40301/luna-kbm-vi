# Relatório v33 — LUNA KBM VI (detecção automática de contexto/layer + arbitragem)

KBM 0.51.0 · PKG Jogos 01.033.000 · Title PPSA51258.
Base: `app-v32` intacta (hash do PKG conferido:
`35c2884dbbaba779fc5ceda66e61bb775b781f7b05c4804d028367a042412f43`).
**Não é a v100 e não troca ícone** — `renderer_ready=0`, sombra/ícone
seguem dependendo da coleta E×F no console. A v33 formaliza a
detecção automática de contexto: a decisão de layer sai do código
ad-hoc do bridge e vira uma máquina de estados pura e testável
(`src/kbm_v33.*`), com arbitragem explícita entre detecção do jogo,
escolha manual do jogador, menu, F7 e overlay.

## Melhorias reais

1. **Árbitro de contexto (`kbm_v33_step`)**: uma decisão por tick com
   `want_layer/menu_mode/in_vehicle/auto_layer/manual_active` +
   contexto, fonte, motivo e confiança (0–100). Prioridade fixa:
   overlay > F7 stick > menu > pin manual > veículo automático > a pé.
2. **Entrada em veículo estável (300 ms, regra v17 mantida)** e saída
   para a pé imediata e provada (dúvida = a pé; WASD nunca vira
   R2/L2 a pé).
3. **Perda breve de detecção não derruba mais a layer**: sinal
   desconhecido segura o último contexto confirmado por até 750 ms
   (grace contada como flicker suprimido); depois disso, a pé +
   modo manual (END). Antes, qualquer `unknown` resetava na hora.
4. **Pin manual com escopo**: B em veículo, END sem detecção e layer
   pela web viram pin do contexto confirmado (a pé ou classe do
   veículo). O pin sobrevive a flicker/desconhecido, menu, F7 e
   overlay, e só expira numa transição provada (entrar/sair do
   veículo, troca de classe estável). Detecção automática nunca
   desfaz a escolha do jogador em silêncio. Overlay/PS menu e pausa
   continuam encerrando o manual (regra v21).
5. **Saída do menu sem bounce**: voltar do mapa/pause para um veículo
   exige 200 ms de sinal estável antes de restaurar a layer do
   veículo (pin incluído); flicker de `in_menu` não alterna W entre
   stick e acelerador.
6. **Classe de veículo estável**: classe 0 (falha de leitura da
   vtable) mantém a layer atual; classe nova precisa de 300 ms
   estável para recarregar a layer aprendida e expirar pin da classe
   anterior. Passageiro continua nunca aprendido por classe.
7. **Observabilidade**: API/HUD/test_state expõem `ctx_context`,
   `ctx_source`, `ctx_reason`, `ctx_confidence`, `ctx_pin_layer`,
   `ctx_transitions`, `ctx_flicker`; log `AUTO-LAYER v33 -> ...`
   com contexto/fonte/confiança a cada troca.

## Testado na VM
- `tests/test_v33.c` novo: **32 checks** — entrada estável/flicker,
  pin moto sobrevivendo a desconhecido/menu/F7, saída de menu com
  estabilização, saída provada expirando pin, grace 750 ms →
  dúvida=a pé, barco aprendido, classe 0 mantendo, troca de classe
  estável, pin natação expirando só na entrada provada, overlay.
  PASS + ASan/UBSan.
- Suíte host completa + HTTP (asserts `ctx_*` novos) + i18n dentro
  do `build_wsl.sh`: ver `entrega/v33/logs/build-v33.log`.
- Imports do payload conferidos contra a v32 (sem calloc/qsort).

## Limites honestos (só o PS5 prova)
- Detecção automática de natação/paraquedas pelo jogo continua sem
  sinal provado: essas layers são pin manual (END/web), agora
  protegidas pelo árbitro. Barco entra por classe aprendida.
- Sensação de transição (entrar/sair/menu) só jogando no console do
  Miguel; confiança é heurística declarada, não medição do jogo.
- Ícone continua sem troca; coleta E×F pendente igual à v32.
- Nada foi escrito no PS5; quem instala/testa é o Miguel.

## Entrega
- PKG Jogos 01.033.000: 5.260.889 bytes,
  SHA-256 `9bc4659b0f6c584a5b2fd20464c24503a478512113c7967c429157e55d24fd9e`.
- ELF 2.605.384 bytes,
  SHA-256 `450e1bc974b1ea9e3b54caa18020a826f7193dbbf81e8d179d34da5dcd38d075`;
  payload do staging idêntico ao ELF (o `luna-kbm.payload` velho da
  v32 foi substituído antes de rebuildar o launcher).
- LunaPkgTool validate/VerifyChecksums `Accepted=True`,
  `IsLaunchReady=True`, roundtrip com payload idêntico e param
  `01.033.000`. Imports idênticos aos da v32 (99, sem calloc/qsort).
- ZIP `luna-kbm-vi-v33.zip` SHA-256 em `entrega/v33/SHA256SUMS.txt`.
