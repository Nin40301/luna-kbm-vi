# LUNA KBM VI v88 — correr por toque (faixa plug-and-play v81–99)

Cópia `app-v87 → app-v88`, v87 intacta (ELF conferido
`9e564605…` antes/depois). KBM **0.106.0**, PKG pretendido
**01.088.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
Correr a pé exigia segurar o Shift a travessia inteira.
Isso é difícil com pegada fraca ou uma mão só — e nenhum
ajuste de sensibilidade ou tick muda isso. Jogos de PC
oferecem correr por toque; a bridge não tinha (a v87 fez
o mesmo para mirar).

## Como o Shift realmente corre aqui (lido do engine)
Perfis genéricos mapeiam Shift para L3 segurado. O GTA VI
a pé mapeia Shift para **L3+RUN_PULSE**: clique momentâneo
de L3 moldado pelo `shift_mode` (1 = um clique de 120 ms,
2 = clique duplo, 0 = segurar). Em veículo o Shift é
inerte/inclinar, passageiro inerte, bicicleta pedalar
forte, moto inclinar, avião trem de pouso, natação nadar
rápido (também RUN_PULSE, mas fora do contexto a pé).

## Melhoria real
- **Novo módulo puro `kbm_v88.*`** (sem alocação, host-
  testado), mesma forma honesta da v87: valor salvo na
  config global (`sprint_toggle=0/1`, padrão 0 = segurar
  o Shift, identidade com a v87), restaurado no boot
  antes do primeiro frame.
- **Trava no engine = estado lógico de Shift segurado**:
  ligado, um toque no Shift a pé trava o correr e outro
  toque solta — inclusive com o Shift ainda apertado no
  segundo toque, que solta na hora. Travado, o engine
  emite exatamente o que o Shift segurado emitiria (L3
  segurado, ou o pulso RUN_PULSE no tempo do
  `shift_mode`) depois que o Shift físico solta. Quando
  o movimento (re)começa, re-pulsa o L3: jogo de pulso
  cancela o próprio correr quando o analógico para, então
  retomar o movimento sem re-pulsar faria a trava anunciar
  correr que o jogo já soltou. WASD não muda.
- **Segurança de contexto**: a trava só existe a pé onde
  o Shift é só correr (L3 puro ou L3+RUN_PULSE, nada
  mais; Shift = L3+outra coisa é recusado). Menu, modo
  ponteiro, mouse-dpad, troca de camada
  (veículo/passageiro/natação/bicicleta/moto/avião mantêm
  o Shift deles), desconectar, soltar tudo e trocar a
  preferência no meio de um segurar limpam a trava — o
  correr nunca fica preso atravessando contexto. Um toque
  que vira chord Shift+tecla (Shift+Tab arma anterior,
  Shift+M câmera livre) não é toque de correr e é
  revertido, nos dois sentidos. Um L3 de outra tecla é
  preservado no toque que solta.
- **Botões** "Ligar correr por toque (fica salvo)" /
  "Desligar correr por toque" na tela do teste, endpoint
  token-gated `/api/sprint_toggle` (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v88` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/veredito); linha **correr por toque
  v88** no `/test`; log `v88 sprinttoggle ...` na
  cadência do INJECT e `v88 sprint-toggle restored=on/off`
  no boot. Host = `not_collected` honesto.
- Desligado é identidade com a v87, com uma exceção
  nomeada abaixo.

## Correção achada pelo teste v88
O corte do L3 do pulso era `mask &= ~KBM_BTN_L3` sem
cast: `~KBM_BTN_L3` é 32 bits e apagava todos os bits
altos do mask — as direções WASD do analógico esquerdo —
depois de 120 ms de Shift segurado no modo pulso
(Shift+W segurados: o movimento morria no frame). Com a
trava mantendo o RUN_PULSE presente, isso viraria perda
permanente de movimento enquanto travado. Corrigido com
cast `uint64_t`, com regressão no teste desligado e no
travado (WASD vivo após o pulso). É a única diferença do
desligado para a v87, e é correção, não mudança de
comportamento pedido.

## Vereditos
- `off_saved` — desligado e salvo, segurar o Shift corre (v87).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `sprint_latched` — correr travado agora, pode soltar o Shift.
- `save_pending` — vale agora, salvar falhou, retry sozinho.
- `not_collected` — sem bridge neste ambiente.

## Testes/build (VM)
- `test_v88`: **145 checks PASS** + ASan/UBSan PASS
  (preferência, round-trip da config, config antiga sem
  a chave fica desligada, desligado = segurar nos dois
  modos L3 puro e RUN_PULSE, toque trava/solta inclusive
  ainda apertado, L3 de outra tecla preservado, pulso
  seguindo `shift_mode` 0/1/2, re-pulso ao retomar o
  movimento e ao começar a andar já travado, WASD/diagonal
  intactos, chord Shift+Tab nunca trava nem solta,
  limpezas de menu/ponteiro/mouse-dpad/camada
  veículo/passageiro/natação/bicicleta/moto/avião/
  suppress/release/disconnect, troca de preferência no
  meio do segurar, Shift fora de correr nunca trava).
- Suíte host completa + HTTP (asserts novos `v35.v88`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0 (`KBM_SKIP_LAUNCHER=1`, SDK em
  cache `.sdk`), regressões v24–v87 verdes, i18n parity
  PASS (9 idiomas × 221 chaves), embed web regenerado
  (test.html 212.080 B).
- ELF bridge 3.587.256 B, SHA-256
  `c9cd34f4694cde59a81eb9267058bb53fdb7fb45e763501ae55bd5f1f1a2358d`;
  diag 3.468.840 B, SHA-256
  `a7ce6c2c9d094bd5d3c72fabe1784963571a6d5f53e85cc5e26981f3aacf24db`.
  Imports UND idênticos aos da v87 (99, diff vazio, sem
  calloc/qsort — LUNA-E04 não repetida). Base v87
  intacta (hash conferido antes/depois).

## Limite honesto / próximo passo
Nenhum correr por toque ligado no console ainda:
esperado `off_saved` no padrão, `on_saved` ligando,
`sprint_latched` tocando o Shift a pé e soltando (o
personagem segue correndo; parar e voltar a andar corre
de novo sozinho), e `on_restored` após reiniciar o PS5
sem ligar nada — foto da linha v88 nesses momentos prova.
Só a pé: em veículo/natação o Shift continua sendo o
dele. No GTA de pulso, o toque que solta corta o estado
da bridge na hora e garante que o movimento não
re-dispara o correr; parar o personagem no ato quem
prova é o console. Ícone real segue bloqueado (sinal
E×F, assinatura/site do prompt, renderer,
`renderer_ready=0`) e câmera provada no PS5 do Miguel
segue pendente. Com o ok dele: PKG Jogos 01.088.000 do
mesmo staging (payload = ELF v88) e GitHub sem binários.
