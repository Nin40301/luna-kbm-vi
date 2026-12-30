# LUNA KBM VI v92 — acelerar por toque / cruise (faixa plug-and-play v81–99)

Cópia `app-v91 → app-v92`, v91 intacta (ELF conferido
`9b72e2cd…` antes/depois). KBM **0.110.0**, PKG pretendido
**01.092.000 não gerado**: a ferramenta local de
empacotamento segue bloqueada pela verificação de risco
de execução do ambiente (não executada, aguardando
aprovação explícita do Miguel para rodá-la). GitHub publicado com a autorização ampla: fonte
sincronizada sem binários/segredos (666 arquivos,
varredura de segredos 0, nenhum .elf/.pkg/.zip),
commit remoto `86b2caeec4c1e24f4364541bd0e0ffaa36f8df95`
verificado pelo helper (tree confere, 666 blobs).
Não é a v100, não troca ícone, nada escrito no PS5,
coleta E×F intacta.

## Gap fechado

Viagem longa de carro prende o W apertado o caminho
inteiro. Mirar (v87), correr (v88), andar (v89), agachar
(v90) e roda de armas (v91) por toque tiraram os
segurar a pé, mas o andar por toque recusava o veículo
de propósito: acelerar sozinho sem saída seria perigo,
não acessibilidade. A v92 é essa peça que faltava, com
as saídas construídas dentro.

## Melhoria real

- **Novo módulo puro `kbm_v92.*`** (sem alocação, host-
  testado), mesma forma honesta da v87–v91: valor salvo
  na config global (`cruise_toggle=0/1`, padrão 0 =
  segurar o W, identidade com a v91), restaurado no
  boot antes do primeiro frame.
- **Trava no engine = estado lógico de W segurado**:
  ligado, um toque no W trava o acelerador (R2) e outro
  toque solta — inclusive com o W ainda apertado no
  segundo toque, que levanta o pé na hora.
- **Onde trava**: só nas camadas de motorista onde o W
  é só acelerador e o S é só freio (saídas exatas
  R2/L2: carro, moto e barco no perfil GTA). A pé,
  passageiro, bicicleta (W pedala), avião (W é
  acelerador, mas pouso não briga com trava), natação,
  paraquedas e mapa mantêm o W deles e nunca travam;
  menu/mapa, modo ponteiro e mouse-dpad são donos do
  teclado. W mapeado para R2+outra coisa é recusado, e
  sem freio puro no S não trava (a saída tem que
  existir).
- **Freio sempre ganha**: apertar o S cancela a trava
  na hora e freia normal; o freio de mão (Espaço =
  Cross puro em carro/moto) também cancela. No barco o
  Espaço não é freio de mão (NONE) e não cancela nada.
  Não trava ligando com o freio já apertado.
- **Rampa do pedal segue a trava**: o acelerador
  travado conta como teclado, então continua subindo
  75→255 na rampa em vez de pular instantâneo quando o
  dedo solta o W. Toque que solta zera na hora.
- **Chords nunca alternam**: toque que forma
  Ctrl/Shift+W não é toque de cruise; chord vivo
  silencia a trava igual silencia o W segurado, e ela
  volta quando o chord acaba.
- **Segurança de contexto**: troca de camada (sair do
  carro limpa), menu/mapa, ponteiro, mouse-dpad,
  desconectar, soltar tudo e trocar a preferência no
  meio de um segurar limpam a trava — o acelerador
  nunca fica preso atravessando contexto. R2 de outra
  tecla é preservado no toque que solta.
- **Botões** "Ligar acelerar por toque (fica salvo)" /
  "Desligar acelerar por toque" na tela do teste,
  endpoint token-gated `/api/cruise_toggle`
  (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v92` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/cancels/veredito); linha **acelerar
  por toque v92** no `/test`; log `v92 cruisetoggle
  ...` na cadência do INJECT e `v92 cruise-toggle
  restored=on/off` no boot. Host = `not_collected`
  honesto.
- Desligado é identidade com a v91. Nenhum filtro novo
  na mira crua 1:1.

## Vereditos

- `off_saved` — desligado e salvo, segurar o W acelera (v91).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `cruise_latched` — acelerador travado agora; W, S ou Espaço solta.
- `save_pending` — salvar falhou, retry sozinho, nomeado.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v92`: **100 checks PASS** + ASan/UBSan PASS
  (preferência/config antiga, desligado=segurar, trava/
  solta, rampa do pedal seguindo a trava sem pulo,
  freio e freio de mão cancelando, Espaço no barco não
  cancelando, sem travar com freio apertado, moto e
  barco travando, pé/bicicleta/avião/passageiro/mapa
  nunca travando, R2 de outra tecla preservado, chord
  Ctrl+W sem flip/silenciando, limpezas de contexto,
  W que não é só R2 e S que não é só L2 recusados,
  troca de preferência no meio do segurar).
- Suíte host completa + HTTP (asserts novos `v35.v92`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v91 verdes,
  i18n PASS.
- ELF bridge 3.652.824 B, SHA-256
  `c8f0dd7cc57683d4fc37c89fecabde9588c8e38d282a5c05771354220265af95`;
  diag 3.518.120 B, SHA-256
  `8441334b14ef956c8961fb65c09d58ba2b0396fb69699992d38c9b055ef4284c`.
- Imports UND idênticos aos da v91 (99 símbolos, diff
  vazio, sem `calloc`/`qsort` — LUNA-E04 não repetida).
  Warnings os mesmos 16 pré-existentes.

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Nada foi escrito
no PS5 dele. Com a aprovação explícita dele para a
ferramenta de empacotamento: gerar PKG Jogos
01.092.000 do mesmo staging (payload = ELF v92);
roteiro no README (foto da linha v92 em `off_saved` →
`on_saved` → `cruise_latched` no carro → freio
cancelando → `on_restored` após reiniciar).
