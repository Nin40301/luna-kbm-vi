# LUNA KBM VI v84 — tempo de recuperação (faixa plug-and-play v81–99)

Cópia `app-v83 → app-v84`, v83 intacta (ELF conferido
`861ba394…` antes/depois). KBM **0.102.0**, PKG pretendido
**01.084.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A v83 conta as interrupções da mira crua e nomeia o
motivo, mas nada media quanto tempo o jogador fica sem
mira crua até ela voltar: replug de USB que se recupera
em 5 s lia igual a queda que exige reiniciar na mão
depois de 5 min. Plug and play também é se curar rápido
sozinho — e isso não tinha instrumento.

## Melhoria real
- **Novo módulo puro `kbm_v84.*`** (sem alocação, host-
  testado): amostrador alimentado a cada consulta da API
  com o mesmo feed da v83 (uptime do bridge + veredito
  v81). Cronometra cada perda observada de `ready_raw`
  até a mira crua voltar: quedas, recuperações, última/
  pior recuperação, tempo total fora, motivo da queda.
- **Honestidade fail-closed**: partida (nunca esteve
  pronto) não é episódio de recuperação; gap > 120 s no
  meio da queda anula o cronômetro
  (`recovery_unobserved`/`down_unobserved`, nenhum tempo
  inventado); uptime andando para trás = bridge
  reiniciou, contadores recomeçam e o restart é contado;
  `not_collected` nunca toca o estado; jogável em
  fallback continua "fora" até a mira crua 1:1 voltar.
- **Vereditos**: `ready_no_interruption`, `down_now`,
  `down_long` (> 60 s fora, não está se recuperando
  sozinho), `recovered_fast` (≤ 10 s), `recovered`,
  `recovered_slow` (> 60 s), `waiting_ready`,
  `fallback_session`, cada um com um único próximo passo
  em português simples.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v84`;
  tela `/test` ganha a linha **tempo de recuperação
  v84**. Embed web regenerado. Host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita
  no jogo): nada lançado/aplicado, nenhum filtro novo,
  mira crua 1:1 idêntica à v83. Wiring: tests/Makefile,
  overlay `apply_to_ghostcontrol.py`, changelog e roteiro.

## Testes/build (VM)
- `tests/test_v84.c`: **49 checks PASS** + ASan/UBSan PASS
  (not_collected e estado zerado sem recuperação
  inventada, partida não é episódio, fallback continua
  fora, recuperação rápida/borda 10 s/média/lenta,
  `down_long`, gap 121 s anula sem creditar, gap de
  exatamente 120 s mantém o cronômetro, restart zera e
  conta). A primeira rodada da suíte pegou
  `last_recovery_s=0` no host (estado estático zerado);
  corrigido para `-1` sem prova e coberto por teste.
- Suíte host completa + HTTP (asserts novos `v35.v84`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v83
  verdes; i18n dentro da suíte PASS.
- ELF bridge 3.526.584 bytes, SHA-256
  `5d137e2e324549eec137044e3d5cccc447c26456da3074d6e81e0c33f7e9e720`;
  diag 3.407.920 bytes, SHA-256
  `399015af556d13e60a8c50c2e9a8c59f8bc4db983ae54f3cb2df16c214d236ba`.
- Imports UND idênticos aos da v83 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v83 intacta (hash conferido).
- Memória: ~470 MiB disponíveis antes do trabalho, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v84/luna-kbm-vi-v84.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v84/luna-kbm-vi-v84.elf`
- `RELATORIO-V84.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhuma recuperação medida no console ainda: esperado
`waiting_ready` ao abrir a tela do teste,
`ready_no_interruption` jogando com mira crua, e
`down_now` → `recovered_fast` tirando e recolocando o
USB uma vez com a tela aberta. Limite: o cronômetro só é
provado enquanto a tela consulta a API; fechar por
> 120 s no meio da queda anula a medição (nomeado), não
a sessão. Ícone real segue bloqueado (sinal E×F,
assinatura/site do prompt, renderer provado;
`renderer_ready=0`). Com o ok do Miguel: PKG Jogos
01.084.000 do mesmo staging (payload = ELF v84) e GitHub
sem binários; roteiro = instalar, Enter no GTA, jogar
~1 min, replug USB com a tela do teste aberta, foto das
linhas v81/v83/v84 no F10/F11 + diagnóstico v82 colado.
