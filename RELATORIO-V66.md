# LUNA KBM VI v66 — grade de prazos do injetor + latência do tick (abre v66–80)

KBM 0.84.0 · Title PPSA51258 · PKG pretendido Jogos 01.066.000.
Base v65 intacta (ELF v65 conferido antes e depois:
`f9f42847650075d6023309c6d673ddbbcc45b002f811404a7be5baee5b4a4cb9`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 ataca a cadência do tick do
injetor, que é onde botões, sticks e o flush da câmera crua
saem a 250 Hz (padrão).

## Gap real que a v66 fecha

Até a v65, o agendamento do tick era `next += period; if (next
<= now) next = now;` — um tick atrasado (engasgo, log de 5 s,
contenção de lock) resetava a fase do relógio para "agora", e
todos os intervalos seguintes ficavam deslocados até o próximo
engasgo deslocar de novo. Cadência irregular depois de cada
hitch é judder variável em câmera/botões, exatamente o sintoma
"às vezes boa, às vezes quase parada" sem causa nomeada. E nada
media o tick: só existiam duração do insert e uma amostra
evento→insert, sem separar "acordou atrasado" de "trabalho
pesado".

## Melhoria real

- **Módulo puro `kbm_v66.*`** (sem alocação, host-testado):
  grade de prazos com fase preservada. O próximo prazo é o menor
  ponto da grade ≥ fim do tick; prazos já passados são pulados e
  contados, nunca disparados em rajada (sem catch-up storm, sem
  busy-loop: o sleep é sempre prazo − fim ≥ 0, e zero só quando
  o trabalho termina exatamente num ponto da grade). Troca de
  taxa (60/120/250) rebaseia a grade uma vez e é contada;
  pausa/desativar rearma sem atraso falso.
- **Medição por janela de 5 s + acumulado**: atraso de início
  (start − prazo), trabalho do tick (fim − início, incluindo o
  log de estatísticas quando ele cai no tick), desvio do
  intervalo real contra o período, ticks atrasados (> período/8)
  e graves (> período/2), prazos pulados, p50/p95 de atraso e
  trabalho por histograma (bucket de overflow reporta o máximo
  real, p95 nunca subestima a cauda).
- **Veredito honesto, gargalo nomeado só com evidência**:
  `stable` / `wake_late` (acorda atrasado com trabalho leve —
  overshoot do sleep) / `work_heavy` (trabalho come metade do
  período no p95 ou um período inteiro uma vez) /
  `skipped_deadlines` / `warming_up` / `waiting_injection`.
  Host sem injetor = `not_collected`, nada inventado.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v66`;
  tela `/test` ganha a linha **cadência do tick v66** (veredito,
  Hz, % atrasados, pulados, atraso/trabalho p95, próximo passo
  em português simples); log `v66 tick ...` na mesma cadência do
  INJECT. Estado escrito só pela thread do injetor, lock próprio
  breve uma vez por tick, nunca aninhado em `g_lock`.

## Testes (VM)

- `tests/test_v66.c`: **2274 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — grade exata
  em regime, hitch de 6 ms sem deslocar a fase (próximo prazo na
  grade original, 1 pulado contado), fim exatamente no ponto da
  grade (sleep 0, nada pulado), wake-late com fase segurada,
  work-heavy sem pular, overshoot longo nomeado skipped,
  troca de taxa rebaseando uma vez, pausa sem atraso falso,
  janela de 5 s rolando (veredito se recupera, acumulado guarda
  o histórico), relógio andando para trás sem trabalho/sleep
  negativo.
- Suíte host completa + HTTP (asserts novos de `v35.v66`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v66/.sdk`): exit 0, ver
  `logs/build-v66.log`. Regressões v24–v65 verdes; i18n parity
  PASS à parte. Memória antes do build: ~1,9 GiB disponíveis,
  só sistema/runtime — nada encerrado.
- ELF bridge 3.243.928 bytes, SHA-256
  `bb749a36f1921ae6e8cf8559cfdf54d7d092ba4bd7a4f9183b224e7c991ff26a`;
  diag 3.124.528 bytes, SHA-256
  `0a6c32e790af252d8c63a118192dca983d2cd29493f6c40cc176fff7a59f6b5f`.
  Imports UND idênticos aos da v65 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.066.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v66/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v66) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum tick medido no console ainda**: esperado dentro do
  GTA, jogando, linha **cadência do tick v66** com
  `veredito=stable` (ou `warming_up` nos primeiros segundos).
  Se `wake_late`/`work_heavy`/`skipped_deadlines` aparecer de
  forma constante, a foto da linha diz qual custo atacar — a
  grade já segura a fase, mas overshoot do sleep no firmware
  dele só a medição no console confirma.
- A v66 não muda sensibilidade, mapeamento nem mira: WASD/E/F/
  M/R e mouse iguais à v65. Anti-judder opcional e calibração
  DPI seguem na faixa v66–80, sem filtro forçado na mira crua.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v66 (01.066.000) por cima; abrir a LUNA.
2. Enter abre o GTA; jogar ~1 min mexendo a câmera sem parar
   (círculos e flicks) e sentir se ficou mais regular.
3. F10/F11: foto das linhas v51, v53–v65 e **v66**, e exportar
   o JSON de `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v65.
