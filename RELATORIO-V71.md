# LUNA KBM VI v71 — anti-judder opcional (qualidade PC)

KBM 0.89.0 · Title PPSA51258 · PKG pretendido Jogos 01.071.000.
Base v70 intacta (ELF v70 conferido antes e depois:
`f78dc0fdc8210f73c713d78db6fb790d2a03141ff54c7b03a72d83240939ad6f`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade; a v71 entrega o
anti-judder opcional que o roadmap nomeava.

## Gap real que a v71 fecha

Mouse genérico 125 Hz entrega **um lote a cada 8 ms** e o
injetor bate a 250 Hz (4 ms): a câmera crua anda lote, zero,
lote, zero — degrau visível (judder) mesmo com DPI certo,
sensor linear, tick na grade e lote fresco. Nada espalhava o
lote pelos batimentos até o próximo report esperado.

## Melhoria real

- **Opcional e desligado por padrão** (módulo puro `kbm_v71.*`,
  sem alocação, host-testado): desligado é **identidade exata**,
  mira crua 1:1 igual à v70, sem filtro forçado. Liga pelo
  botão na tela do teste (endpoint token-gated
  `/api/anti_judder`), **só nesta sessão** — não persiste entre
  boots, sensação ruim nunca sobrevive a um restart.
- Ligado, cada flush libera `pending/K` counts (K = batimentos
  por lote de ~8 ms, 1–4: 250 Hz → K=2, 60 Hz → K=1
  identidade), com carry em milli-counts para count sozinho
  nunca ficar preso nem ser inventado.
- **Counts conservados exatamente**: todo count que entra sai;
  nenhum é criado, escalado ou perdido (provado em teste com
  stream misto de 500 flushes + desligar no fim).
- **Válvulas de segurança**: flick (≥240 counts num flush)
  passa inteiro na hora, sem atraso; reversão de direção
  libera o pendente na hora, sem empurrar contra o jogador;
  pendente com mais de 12 ms libera inteiro (atraso adicionado
  limitado); desligar libera tudo no próximo flush.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v71`;
  tela `/test` ganha a linha **anti-judder v71** (veredito,
  ligado, K, espalhados, flick sem atraso, pendente, próximo
  passo em português simples) + botões ligar/desligar; log
  `v71 antijudder ...` na cadência do INJECT.
- **Sem símbolo novo** (imports UND idênticos aos da v70, 99,
  diff vazio — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v71.c`: **27 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — K por Hz,
  identidade desligado, lote 40 espalhado 20+10+… conservando
  40, count sozinho dentro de K batimentos, negativos,
  flick bypass, reversão, teto de idade 12 ms, desligar
  liberando pendente, K=1 identidade, conservação em stream
  misto.
- Suíte host completa + HTTP (asserts novos de `v35.v71`,
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v71/.sdk`): exit 0, ver
  `logs/build-v71.log`. Regressões v24–v70 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.326.272 bytes, SHA-256
  `dfdef3273b6daaf42dac6f969a7a1938da478c8cc3b53558ded4b2063213859e`;
  diag 3.190.912 bytes, SHA-256
  `3b488109cb908b23e51bd5b95ae430d70f9b3947d8f6dcdaa3f991e30a917b44`.
  Imports UND idênticos aos da v70 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~458 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.071.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v71/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v71) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum anti-judder ligado no console ainda**: esperado,
  ligando na tela do teste e jogando ~1 min, linha
  **anti-judder v71** com `veredito=on_smoothing`, k=2 e
  espalhados subindo; desligado, `veredito=off_raw_1_1` e
  câmera idêntica à v70. Se a sensação piorar, desligar na
  hora — e no próximo boot já nasce desligado.
- O espalhamento adiciona no máximo ~1 batimento de espera à
  parte segurada do lote (teto duro de 12 ms); flick e
  reversão nunca esperam. É troca opcional degrau × espera,
  decisão do olho do Miguel jogando, não do código.
- A v71 não muda sensibilidade nem mapeamento: WASD/E/F/M/R e
  mouse iguais à v70 com o anti-judder desligado.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v70.
