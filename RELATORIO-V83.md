# LUNA KBM VI v83 — estabilidade da sessão (faixa plug-and-play v81–99)

Cópia `app-v82 → app-v83`, v82 intacta (ELF conferido
`3761d13f…` antes/depois). KBM **0.101.0**, PKG pretendido
**01.083.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A v81 diz "pronto agora" e a v82 dobra o diagnóstico em
1 botão, mas nada provava que a sessão **continua**
pronta: mira crua caindo, USB replugado ou GTA fechando
depois de 3 min lia igual a uma sessão limpa de 30 min
em todas as linhas. A "estabilidade 30min+" do roadmap
v81–99 não tinha instrumento.

## Melhoria real
- **Novo módulo puro `kbm_v83.*`** (sem alocação, host-
  testado): amostrador alimentado a cada consulta da API
  com o uptime do bridge + veredito v81. Mede sequência
  contínua de `ready_raw`, maior sequência, tempo pronto
  observado, interrupções e gaps de observação.
- **Honestidade fail-closed**: gap > 120 s entre consultas
  quebra a sequência provada e conta como tempo não
  observado, nunca como estável; uptime andando para trás
  = bridge reiniciou, contadores recomeçam e o restart é
  contado, nunca fundido; amostra `not_collected` nunca
  toca o estado; `stable_30min` só com 1800 s contínuos
  provados de mira crua; jogável em fallback é
  `fallback_session`, nunca "estável".
- **Interrupção nomeada**: perda observada da mira crua
  conta 1 interrupção com o primeiro bloqueio da v81
  (ex.: `raw`, `gta`, `usb`) e o próximo passo em
  português simples.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v83`
  (veredito, sequência/maior em s, meta %, interrupções,
  última, gaps, restarts); tela `/test` ganha a linha
  **estabilidade da sessão v83**. Embed web regenerado.
  Host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita
  no jogo): nada lançado/aplicado, nenhum filtro novo,
  mira crua 1:1 idêntica à v82. Wiring: tests/Makefile,
  overlay `apply_to_ghostcontrol.py`, changelog e roteiro.

## Testes/build (VM)
- `tests/test_v83.c`: **35 checks PASS** + ASan/UBSan PASS
  (not_collected não toca estado, fallback nunca estável,
  warming→1min→10min→30min com meta %, interrupção
  nomeada sem recontar, recuperação com maior sequência
  mantida, gap 121 s quebra prova sem virar interrupção,
  gap de exatamente 120 s mantém continuidade, restart
  zera contadores e conta).
- Suíte host completa + HTTP (asserts novos `v35.v83`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v82
  verdes; i18n dentro da suíte PASS.
- ELF bridge 3.522.240 bytes, SHA-256
  `861ba394398ac7fffab38680a0c3b9459576b3ac7c94dbe6c5502d3e11e9705f`;
  diag 3.403.584 bytes, SHA-256
  `457b76075d8f4e3760a45e80dc60e5520238f786fa1d01a7ab75f0f24264355c`.
- Imports UND idênticos aos da v82 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v82 intacta (hash conferido).
- Memória: ~617 MiB disponíveis antes do trabalho, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v83/luna-kbm-vi-v83.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v83/luna-kbm-vi-v83.elf`
- `RELATORIO-V83.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhuma sessão medida no console ainda: esperado
`waiting_ready` ao abrir a tela do teste e a sequência
subindo minuto a minuto jogando com mira crua e a tela
aberta. Limite: a sequência só é provada enquanto a tela
consulta a API; fechar por > 120 s quebra a prova (gap
nomeado), não a sessão. Ícone real segue bloqueado
(sinal E×F, assinatura/site do prompt, renderer provado;
`renderer_ready=0`). Com o ok do Miguel: PKG Jogos
01.083.000 do mesmo staging (payload = ELF v83) e GitHub
sem binários; roteiro = instalar, abrir a tela do teste,
seguir a tela guiada até o GTA, jogar com a tela aberta
até `stable_30min` ou foto da linha v83 com o motivo da
interrupção + diagnóstico v82 colado no chat.
