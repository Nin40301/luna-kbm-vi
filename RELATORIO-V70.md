# LUNA KBM VI v70 — teste de aceleração do mouse (qualidade PC)

KBM 0.88.0 · Title PPSA51258 · PKG pretendido Jogos 01.070.000.
Base v69 intacta (ELF v69 conferido antes e depois:
`aa8a7956d7106fa7a1a7fde045431b2b398ae26aec69916cab08bb4f7a81d2f4`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI; a v70 ataca a linearidade do sensor.

## Gap real que a v70 fecha

A v69 mede o DPI num arraste só, mas mouse genérico com
aceleração embutida (sensor/firmware) entrega **mais counts na
mesma distância física quando puxa rápido**. Isso faz o flick
girar mais que a mira lenta — "câmera inconsistente" — e
contamina o DPI medido conforme a velocidade do arraste da v69.
Nada separava aceleração do hardware de DPI errado, tick lento
ou polling.

## Melhoria real

- **Sessão guiada de dois arrastes** (módulo puro `kbm_v70.*`,
  sem alocação, host-testado): mesma distância marcada
  (5–50 cm) e mesmo sentido; arraste 1 **devagar** (≥0,8 s),
  arraste 2 pelo menos **2× mais rápido**. O bridge alimenta os
  counts crus que já decodifica, no mesmo ponto da v69.
- **Veredito pelo desvio** `(rápido−lento)/lento`: |desvio| ≤5%
  = `linear_ok` (mira crua 1:1 honesta, DPI da v69 vale);
  ≥+10% = `accel_suspected`; ≤−10% = `decel_suspected` (rápido
  perde counts: desaceleração/suavização do sensor ou mouse
  levantando); no meio = `inconclusive_repeat`, nunca chute.
- **Portões fail-closed por arraste**, recusados com nome:
  ≥300 counts, retidão ≥90%, deriva ≤15%, lento rápido demais
  (`refused_slow_too_fast`), rápido sem ser 2×
  (`refused_speed_ratio`), sentido trocado
  (`refused_direction`), rápido demais para medir, timeout 30 s,
  distância fora de 5–50 cm.
- **Nada aplicado nem compensado**: nenhum filtro entra na mira
  crua e nenhuma sensibilidade muda; o endpoint token-gated
  `/api/accel_test` é só leitura/diagnóstico. Se der
  `accel_suspected`, o conserto nomeado na tela é desligar a
  aceleração no mouse (botão/software) ou trocar de mouse.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v70`;
  tela `/test` ganha a linha **aceleração do mouse v70** (lento ×
  rápido em counts/ms, desvio %, próximo passo em português
  simples) + botões iniciar/parar/cancelar reusando o campo de
  distância da v69; log `v70 accel ...` a cada parar.
- **Sem símbolo novo** (imports UND idênticos aos da v69, 99,
  diff vazio) e sem filtro/suavização: a mira crua 1:1 entrega
  os mesmos counts da v69.

## Testes (VM)

- `tests/test_v70.c`: **61 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — linear exato
  e na borda +5%, aceleração +20%/borda +10%, desaceleração
  −20%, inconclusivo +7%, arrastes para a esquerda, razão
  exatamente 2×, e todas as recusas nomeadas.
- Suíte host completa + HTTP (asserts novos de `v35.v70`,
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v70/.sdk`): exit 0, ver
  `logs/build-v70.log`. Regressões v24–v69 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.318.592 bytes, SHA-256
  `f78dc0fdc8210f73c713d78db6fb790d2a03141ff54c7b03a72d83240939ad6f`;
  diag 3.183.544 bytes, SHA-256
  `121134e2f4a195ec57ea0773cf41035e46851e46dbd2885b8cacdb1d5d7f8e97`.
  Imports UND idênticos aos da v69 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~470 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.070.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v70/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v70) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum arraste medido no console ainda**: esperado, com
  10 cm marcados, linha **aceleração do mouse v70** com
  `veredito=linear_ok` (mouse honesto) ou `accel_suspected`
  (aceleração escondida achada — causa direta de flick girando
  mais que mira lenta).
- A precisão depende de os dois arrastes cobrirem a **mesma**
  distância real entre as marcas; distância maior (20 cm) e
  marcas visíveis erram menos. Levantar o mouse no arraste
  rápido lê como `decel_suspected` — repetir sem levantar.
- A v70 não muda sensibilidade nem mapeamento: WASD/E/F/M/R e
  mouse iguais à v69. Anti-judder opcional segue na faixa
  v66–80, sem filtro forçado na mira crua.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v69.
