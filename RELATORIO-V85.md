# LUNA KBM VI v85 — tempo até jogar (faixa plug-and-play v81–99)

Cópia `app-v84 → app-v85`, v84 intacta (ELF conferido
`5d137e2e…` antes/depois). KBM **0.103.0**, PKG pretendido
**01.085.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A v81 diz o que falta agora, a v83 prova que a sessão
continua pronta e a v84 cronometra a recuperação, mas
nada media a primeira viagem: quanto tempo do abrir a
tela do teste até a mira crua ficar pronta, e qual
portão de partida segurou mais tempo. Partida plug and
play de 40 s e briga de 12 min com um portão liam igual
em todas as linhas — e plug and play também é chegar
rápido, não só se curar rápido.

## Melhoria real
- **Novo módulo puro `kbm_v85.*`** (sem alocação, host-
  testado): amostrador alimentado a cada consulta da API
  com o mesmo feed da v83/v84 (uptime do bridge +
  veredito v81). Cronometra dois marcos desde a primeira
  amostra observada — primeiro jogável (mesmo em
  fallback) e primeira mira crua — e acumula os segundos
  de espera por primeiro bloqueio (dwell), nomeando o
  portão mais lento com o custo dele.
- **Honestidade fail-closed**: já pronto na primeira
  amostra ou gap > 120 s antes de ficar pronto =
  `ready_start_unobserved`, nenhum tempo inventado;
  dwell só é creditado em intervalo observado, nunca
  através do gap; uptime andando para trás = bridge
  reiniciou, contadores recomeçam e o restart é contado;
  `not_collected` nunca toca o estado; jogável em
  fallback é marco próprio, nunca contado como mira
  crua; depois de pronto o tempo congela (queda posterior
  não reescreve a partida — isso é a v84).
- **Vereditos**: `waiting_startup`, `waiting_long`
  (> 600 s esperando), `startup_fast` (≤ 180 s),
  `startup_ok` (≤ 600 s), `startup_slow` (> 600 s,
  portão mais lento nomeado), `ready_start_unobserved`,
  cada um com um único próximo passo em português
  simples.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v85`;
  tela `/test` ganha a linha **tempo até jogar v85**.
  Embed web regenerado. Host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita
  no jogo): nada lançado/aplicado, nenhum filtro novo,
  mira crua 1:1 idêntica à v84. Wiring: tests/Makefile,
  overlay `apply_to_ghostcontrol.py`, changelog e roteiro.

## Testes/build (VM)
- `tests/test_v85.c`: **57 checks PASS** + ASan/UBSan PASS
  (not_collected e estado zerado sem tempo inventado,
  dwell creditado ao portão anterior, marcos jogável ×
  mira crua separados, já-pronto e gap 121 s não
  observados sem creditar dwell, gap de exatamente 120 s
  mantém o cronômetro, bordas 180/181/600/601 s,
  `waiting_long`, restart zera e conta, fallback de
  bloqueio para o veredito v81).
- Suíte host completa + HTTP (asserts novos `v35.v85`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v84
  verdes; i18n dentro da suíte PASS; 0 FAIL no log.
- ELF bridge 3.565.560 bytes, SHA-256
  `5523b83c228fc328f0d8d31b0c77d63349a3b4393e74359f69e0881727d5ec4d`;
  diag 3.414.136 bytes, SHA-256
  `95b03fb1256160637048191cb90d26693a776a04c068dd40f1bd09f2a7231933`.
- Imports UND idênticos aos da v84 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v84 intacta (hash conferido).
- Memória: ~418 MiB disponíveis antes do trabalho, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v85/luna-kbm-vi-v85.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v85/luna-kbm-vi-v85.elf`
- `RELATORIO-V85.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhuma partida cronometrada no console ainda: esperado
`waiting_startup` abrindo a tela do teste antes de
começar, e `startup_fast`/`startup_ok` com o tempo total
e o portão mais lento ao entrar no GTA com mira crua.
Limite: o cronômetro começa na primeira amostra
observada; abrir a tela já pronto ou fechá-la por
> 120 s no meio anula os marcos (nomeado), não a sessão.
Ícone real segue bloqueado (sinal E×F, assinatura/site do
prompt, renderer provado; `renderer_ready=0`). Com o ok
do Miguel: PKG Jogos 01.085.000 do mesmo staging (payload
= ELF v85) e GitHub sem binários; roteiro = instalar,
abrir a tela do teste antes de começar, seguir a tela
guiada até o GTA com mira crua, foto da linha v85 no
F10/F11 + diagnóstico v82 colado.
