# LUNA KBM VI v81 — pronto para jogar em 1 olhar (abre a faixa plug-and-play v81–99)

Cópia `app-v80 → app-v81`, v80 intacta (ELF conferido
`fa24fc0a…` antes/depois). KBM **0.99.0**, PKG pretendido
**01.081.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gaps fechados
1. **Partida sem resposta única.** O fluxo guiado já prova
   teclado, mouse e DualSense virtual, pede o físico
   desligado + Enter e abre o GTA sozinho — mas "posso
   jogar? o que falta?" estava espalhado entre stage,
   código de bloqueio, status do runtime e 80 linhas de
   diagnóstico.
2. **Deadlock ao abrir a tela do teste.** Os summaries de
   diagnóstico rodam sob o lock da API, que no bridge é o
   próprio `g_lock`. O summary da v69 (DPI medido) retomava
   o `g_lock` para ler o DPI informado — mutex
   não-recursivo: a primeira consulta de estado da tela
   `/test` congelaria a bridge inteira no console (nunca
   visto porque nenhum PKG ≥ v50 foi ao console ainda).
   Auditoria de todos os summaries: só a v69 retomava o
   `g_lock`.

## Melhoria real
- **Novo módulo puro `kbm_v81.*`** (sem alocação, host-
  testado): dobra os 7 portões de partida (USB capturado,
  teclado provado, mouse provado, virtual ativo, físico
  desligado/confirmado, GTA aberto, mira crua ativa) num
  veredito só, nomeando o **primeiro bloqueio** na ordem
  de jogo: `blocked_paused` (F6) > `waiting_usb` >
  `waiting_keyboard` > `waiting_mouse` > `waiting_virtual`
  > `blocked_other_title` > `launching_gta` >
  `manual_fallback` > `waiting_physical_off` >
  `ready_to_launch` > `ready_physical_on` (alerta) >
  `ready_fallback` (jogável no analógico, mira não 1:1) >
  `ready_raw`. Estado por portão ok/esperando/alerta/
  bloqueado; portão nunca provado nunca é ok. GTA já
  aberto com físico ligado é alerta, sem exigir Enter
  retroativo quando já está desligado.
- **Um único próximo passo** em português simples
  (`next_action_pt`) por veredito.
- **Provider no bridge** (`api_v81_summary`): sincroniza e
  avalia os gates reais do teste guiado/runtime sob o lock
  da API, sem retomá-lo. API `/api/prompt_icons_state`
  expõe `v35.v81` (contagens, estado por portão,
  `ready_to_play`, `raw_ready`, bloqueio, próximo passo);
  UI `/test` ganha a linha **pronto para jogar v81**
  (embed regenerado). Host sem provider = `not_collected`.
- **Correção do deadlock da v69**: summary lê o DPI
  informado direto sob o lock já segurado pelo chamador,
  com o contrato escrito no `kbm_api.h`. Teste de
  regressão audita o corpo de `api_v69_summary` e
  `api_v81_summary` no fonte do bridge e recusa
  `pthread_mutex_lock(&g_lock)` dentro deles.
- Só leitura: nenhum gate afrouxado (teclado/mouse/
  virtual/físico continuam exigidos antes do launch),
  nada lançado/aplicado pelo módulo, nenhum filtro novo,
  mira crua 1:1 idêntica à v80. Wiring: tests/Makefile,
  host_server, overlay `apply_to_ghostcontrol.py`,
  changelog e roteiro.

## Testes/build (VM)
- `tests/test_v81.c`: **50 checks PASS** + ASan/UBSan PASS
  (host `not_collected`, console fresco nomeando USB,
  cada portão na ordem, pausado vencendo virtual, outro
  título antes do físico, launching/manual fallback,
  físico ligado × não confirmado, `ready_to_launch`,
  `ready_raw` 7/7, `ready_fallback`, `ready_physical_on`,
  GTA já aberto sem confirmação retroativa, ids/estados,
  guarda anti-deadlock no fonte).
- Suíte host completa + HTTP (asserts novos `v35.v81`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v80
  verdes; i18n dentro da suíte PASS. Primeira tentativa
  parou no `host_server` (inicializador faltante do campo
  novo `v81_summary`); corrigido e rebuild verde.
  Warnings: os mesmos 5 grupos pré-existentes da v80.
- ELF bridge 3.510.920 bytes, SHA-256
  `f97cc2ddfbe89690a60c3256ed64c6f7c33b2c28ed67993773af8b38147efb1c`;
  diag 3.392.224 bytes, SHA-256
  `32f9855cd1afb408ee7af07b186428efa4cd08ee5949ab74292727aadf864e94`.
- Imports UND idênticos aos da v80 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v80 intacta (hash conferido).
- Memória: ~409 MiB disponíveis antes do build, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v81/luna-kbm-vi-v81.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v81/luna-kbm-vi-v81.elf`
- `RELATORIO-V81.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhum veredito de partida visto no console ainda:
esperado `waiting_keyboard` (ou o primeiro bloqueio real)
abrindo a tela do teste **sem travar**, e `ready_raw`
jogando no GTA — foto da linha v81 nos dois momentos é a
prova, inclusive da correção do deadlock. Ícone real
segue bloqueado (sinal E×F, assinatura/site do prompt,
renderer provado; `renderer_ready=0`). Faixa qualidade
PC v66–80 fechada na v80; v81 abre plug-and-play v81–99
(diagnóstico 1 botão, acessibilidade, estabilidade
30min+). Com o ok do Miguel: PKG Jogos 01.081.000 do
mesmo staging (payload = ELF v81) e GitHub sem binários;
roteiro = instalar, abrir a tela do teste antes de
provar teclado/mouse (foto, sem travar), seguir a tela
guiada até o GTA, jogar ~1 min, foto da linha v81 e das
linhas v51/v53–v80 no F10/F11 + JSON.
