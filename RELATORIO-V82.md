# LUNA KBM VI v82 — diagnóstico em 1 botão (faixa plug-and-play v81–99)

Cópia `app-v81 → app-v82`, v81 intacta (ELF conferido
`f97cc2dd…` antes/depois). KBM **0.100.0**, PKG pretendido
**01.082.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A v80 consolidou a qualidade PC e a v81 a partida, mas
quando algo dá errado o jogador ainda tinha que fotografar
80 linhas ou exportar um JSON grande e adivinhar qual parte
importa — o suporte começava com vinte perguntas. Faltava o
"diagnóstico em 1 botão" do roadmap v81–99: um texto curto,
pronto para colar e mandar, com o primeiro problema primeiro.

## Melhoria real
- **Novo módulo puro `kbm_v82.*`** (sem alocação, host-
  testado): dobra partida (v81) + qualidade PC (v80) +
  guarda de combo (v63) + estado honesto dos ícones
  (`renderer_ready`) num veredito só, primeiro problema
  primeiro: `blocked_startup` > `quality_fault` >
  `combo_collect_only` > `ready_with_warnings` >
  `playable_icons_pending` > `all_ready` (este só com
  renderer provado; hoje impossível). Parte nunca coletada
  lê `not_collected`, nunca "ok"; tudo bom com
  `renderer_ready=0` é `playable_icons_pending`, nunca
  fingido como completo.
- **Um único próximo passo** em português simples, vindo do
  módulo dono do primeiro problema.
- **`share_text_pt` curto e colável** (ASCII, uma linha por
  parte: veredito, partida com portões/pode jogar/mira
  crua/falta, qualidade com limpos/pior, combo, ícones
  "ainda nao trocados (renderer_ready=0)", próximo passo).
  Caracteres de controle dos campos são neutralizados para
  nunca quebrar o formato nem injetar linha falsa.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v82`
  (veredito, pior, próximo passo, texto); tela `/test`
  ganha a linha **diagnóstico em 1 botão v82** + botão
  **Copiar diagnóstico (1 botão)** (clipboard com fallback
  por seleção; se não copiar, pede foto da linha v82).
  Embed web regenerado. Host = `not_collected`.
- Só leitura dos diagnósticos existentes no `kbm_api` (sem
  provider/callback novo no bridge, sem escrita no jogo):
  nada lançado/aplicado, nenhum filtro novo, mira crua 1:1
  idêntica à v81. Wiring: tests/Makefile, overlay
  `apply_to_ghostcontrol.py`, changelog e roteiro.

## Testes/build (VM)
- `tests/test_v82.c`: **38 checks PASS** + ASan/UBSan PASS
  (host `not_collected`, tudo bom = `playable_icons_pending`
  com `renderer_ready=0`, `all_ready` só com renderer=1,
  partida bloqueada vencendo defeito+combo, defeito
  vencendo combo, combo mudado nomeado, fallback/físico
  ligado/incompleto = alerta, parte faltando = alerta,
  `ready_to_launch` não é bloqueio, texto imune a quebra
  de linha injetada).
- Suíte host completa + HTTP (asserts novos `v35.v82`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v81
  verdes; i18n dentro da suíte PASS. Primeira tentativa de
  build foi encerrada pelo ambiente (SIGTERM) no meio da
  suíte; segunda rodada completa verde. Correção na
  rodada: `worst_id` alargado após `-Werror=format-
  truncation`.
- ELF bridge 3.517.760 bytes, SHA-256
  `3761d13f28909ddafa953f872984f7e5981c38d145717fc2245f3bf9f4c36f04`;
  diag 3.399.104 bytes, SHA-256
  `53d208054652f6971014338a37ad52c9db6f36c716c984003c5611dfb3b622d2`.
- Imports UND idênticos aos da v81 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v81 intacta (hash conferido).
- Memória: ~363 MiB disponíveis antes do trabalho, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v82/luna-kbm-vi-v82.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v82/luna-kbm-vi-v82.elf`
- `RELATORIO-V82.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhum diagnóstico copiado no console ainda: esperado
`blocked_startup` nomeando o primeiro portão ao abrir a
tela do teste, e `playable_icons_pending` (ou alerta
nomeado) jogando no GTA — colar o texto copiado no chat é
a prova, sem foto de 80 linhas. Ícone real segue bloqueado
(sinal E×F, assinatura/site do prompt, renderer provado;
`renderer_ready=0`). Com o ok do Miguel: PKG Jogos
01.082.000 do mesmo staging (payload = ELF v82) e GitHub
sem binários; roteiro = instalar, abrir a tela do teste,
tocar em **Copiar diagnóstico** e colar no chat, seguir a
tela guiada até o GTA, jogar ~1 min, copiar de novo e
colar.
