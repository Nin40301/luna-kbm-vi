# LUNA KBM VI v87 — mirar por toque (faixa plug-and-play v81–99)

Cópia `app-v86 → app-v87`, v86 intacta (ELF conferido
`3b24cc89…` antes/depois). KBM **0.105.0**, PKG pretendido
**01.087.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
Mirar a pé exigia segurar o botão direito a briga
inteira. Isso é difícil com pegada fraca, switch de mira
gasto (o teste v77 mede exatamente esse botão soltando
sozinho) ou uma mão só — e nenhum ajuste de
sensibilidade, tick ou anti-judder muda isso. Jogos de
PC oferecem mirar por toque; a bridge não tinha.

## Melhoria real
- **Novo módulo puro `kbm_v87.*`** (sem alocação, host-
  testado), mesma forma honesta das preferências
  v73/v86: valor salvo na config global
  (`aim_toggle=0/1`, padrão 0 = segurar para mirar,
  identidade exata com a v86), restaurado no boot antes
  do primeiro frame.
- **Trava no engine**: ligado, um toque no botão
  direito **a pé** trava a mira (L2) e outro toque
  solta — inclusive com o botão ainda apertado no
  segundo toque, que solta na hora. Sensibilidade ADS,
  zoom no scroll e a flag ADS da mira crua seguem a
  trava (`kbm_aim_is_down`), não o botão solto; atirar
  com a mira travada funciona com o botão direito solto.
- **Segurança de contexto**: a trava só existe a pé onde
  o botão direito realmente é mirar (L2). Menu, modo
  ponteiro, mouse-dpad, troca de camada (veículo/
  passageiro/natação mantêm o botão direito deles),
  desconectar, soltar tudo e trocar a preferência no
  meio de um segurar limpam a trava — a mira nunca fica
  presa atravessando contexto. Um L2 vindo de outra
  tecla é preservado no toque que solta.
- **Botões** "Ligar mirar por toque (fica salvo)" /
  "Desligar mirar por toque" na tela do teste, endpoint
  token-gated `/api/aim_toggle` (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v87` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/veredito); linha **mirar por toque
  v87** no `/test`; log `v87 aimtoggle ...` na cadência
  do INJECT e `v87 aim-toggle restored=on/off` no boot.
  Host = `not_collected` honesto.
- Desligado é identidade exata com a v86; nenhum filtro
  novo, mira crua 1:1 idêntica.

## Vereditos
- `off_saved` — desligado e salvo, segurar mira (v86).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `aim_latched` — mira travada agora, pode soltar o botão.
- `save_pending` — vale agora, salvar falhou, retry sozinho.
- `not_collected` — sem bridge neste ambiente.

## Testes/build (VM)
- `test_v87`: **80 checks PASS** + ASan/UBSan PASS
  (preferência, round-trip da config, config antiga sem
  a chave fica desligada, desligado = segurar, toque
  trava/solta, atirar travado, L2 de outra tecla
  preservado, zoom no scroll seguindo a trava, limpezas
  de menu/ponteiro/camada/suppress/release/disconnect,
  troca de preferência no meio do segurar, botão direito
  fora de L2 nunca trava).
- Suíte host completa + HTTP (asserts novos `v35.v87`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0 (`KBM_SKIP_LAUNCHER=1`, SDK em
  cache), regressões v24–v86 verdes, i18n PASS.
- ELF bridge 3.577.280 B, SHA-256
  `9e564605a9d496aa6e9b46fe724c675ea5ccf80c0c50e037fd527968f8958356`;
  diag 3.442.400 B, SHA-256
  `889fdf0cd386543375a70940a29bf8b207c247a831302e790d46cb528b50d4a7`.
  Imports UND idênticos aos da v86 (99, diff vazio, sem
  calloc/qsort — LUNA-E04 não repetida). Base v86
  intacta (hash conferido antes/depois).

## Limite honesto / próximo passo
Nenhum mirar por toque ligado no console ainda:
esperado `off_saved` no padrão, `on_saved` ligando,
`aim_latched` tocando para mirar a pé e soltando o
botão, e `on_restored` após reiniciar o PS5 sem ligar
nada — foto da linha v87 nesses momentos prova. Só a
pé: em veículo o botão direito continua sendo o dele.
Ícone real segue bloqueado (sinal E×F, assinatura/site
do prompt, renderer, `renderer_ready=0`) e câmera
provada no PS5 do Miguel segue pendente. Com o ok dele:
PKG Jogos 01.087.000 do mesmo staging (payload = ELF
v87) e GitHub sem binários.
