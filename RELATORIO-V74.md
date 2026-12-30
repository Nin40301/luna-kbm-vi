# LUNA KBM VI v74 — teste de tremor do mouse parado (qualidade PC)

KBM 0.92.0 · Title PPSA51258 · PKG pretendido Jogos 01.074.000.
Base v73 intacta (ELF v73 conferido antes e depois:
`a0b61df86ca8492c5f876853287278ba872a60789686f705772193bdb4fd6d4d`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71 entregou o
anti-judder opcional, a v72 fez o anti-judder seguir o polling
real, a v73 lembra a escolha entre boots; a v74 mede o tremor
do mouse parado.

## Gap real que a v74 fecha

Câmera tremendo ou andando sozinha com a mão fora do mouse pode
ser o sensor/superfície gerando counts parado (mouse genérico em
superfície ruim, sensor sujo, lift-off alto) — e esse ruído entra
na mira crua 1:1 sem ninguém separar de DPI errado (v69),
aceleração do hardware (v70) ou degrau de tick (v71–v73). Sem
medir, o conserto vira chute: mexer em sensibilidade não resolve
superfície, e trocar mousepad não resolve DPI.

## Melhoria real

- **Novo módulo puro `kbm_v74.*`** (sem alocação, host-testado):
  sessão guiada alimentada pelos counts crus no mesmo ponto das
  sessões v69/v70. Iniciar na tela `/test`, tirar a mão do mouse;
  0,5 s de graça (a mão saindo/clique de iniciar não contam),
  janela de ~3 s que **conclui sozinha** (ou parar na mão).
- **Veredito pelo formato dos counts**: total (caminho) × líquido
  (deslocamento) × counts/s. `still_clean` (0 ou quase counts),
  `jitter_low`/`jitter_high` (oscila: líquido pequeno vs total),
  `drift_suspected` (líquido ≥60% do total: anda sozinho num
  sentido), `inconclusive_repeat` no meio — nunca chute.
- **Portões fail-closed nomeados**: report grande (≥16 counts) ou
  total enorme (>900) = `refused_moved` (encostou no mouse),
  janela <2 s = `refused_too_short`, >10 s = `refused_too_long`.
- **Nada aplicado**: nenhum filtro/deadzone novo na mira crua
  1:1. O conserto nomeado na tela é físico: trocar
  superfície/mousepad, limpar o sensor, levantar menos o mouse.
- **API/UI/log**: endpoint token-gated `/api/jitter_test` só
  diagnóstico (padrão v70 `/api/accel_test`);
  `/api/prompt_icons_state` expõe `v35.v74`; tela `/test` ganha a
  linha **tremor do mouse v74** (veredito, counts, counts/s,
  líquido, maior report, próximo passo) + botões
  iniciar/parar/cancelar; log `v74 jitter ...`; host =
  `not_collected` honesto.
- **Sem símbolo novo** (imports UND idênticos aos da v73, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).

## Testes (VM)

- `tests/test_v74.c`: **115 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — limpo,
  graça de settle descartando o clique, bordas clean/low/
  inconclusive/high (10,0 e 30,0 counts/s), drift e borda de
  60%, líquido abaixo do piso vira jitter, `refused_moved` por
  report e por total, curto/longo nomeados, parada manual,
  auto-conclusão, reports zerados, cancel/feed ignorado,
  `not_collected` honesto.
- Suíte host completa + HTTP (asserts novos de `v35.v74` e do
  endpoint recusando no host) + patch via `build_wsl.sh`
  (`KBM_SKIP_LAUNCHER=1`, `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v74/.sdk`): exit 0, ver
  `logs/build-v74.log`. Regressões v24–v73 verdes; i18n parity
  PASS à parte (STR 3 idiomas × 251 chaves; THEME_I18N 9
  idiomas × 6 chaves — `web/index.html` não foi tocado).
- ELF bridge 3.365.672 bytes, SHA-256
  `186329f3604a9c2ff33ee63f1a28411440ea25e279d2dbe8b18c8c49abde39b7`;
  diag 3.246.840 bytes, SHA-256
  `f592c96d30832ef7e248b4ff3d9d462ff01ed07a49735362fa83050f5b5000c6`.
  Imports UND idênticos aos da v73 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~405 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.074.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v74/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v74) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum teste de tremor rodou no console ainda**: esperado
  `still_clean` com o mouse parado num mousepad; se der
  `jitter_low/high` ou `drift_suspected`, a tela nomeia o
  conserto físico e repetir depois dele prova a causa. A foto
  da linha v74 com o veredito é a prova.
- O teste mede counts crus do mouse genérico dele; superfície
  que vibra com a mesa (encostar na mesa) pode contaminar —
  por isso `refused_moved`/`inconclusive_repeat` existem em vez
  de veredito forçado.
- A v74 não muda sensibilidade, mapeamento nem a mira: WASD/
  E/F/M/R e mouse iguais à v73; é diagnóstico, não filtro.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v73.
