# LUNA KBM VI v94 — freio por toque (faixa plug-and-play v81–99)

Cópia `app-v93 → app-v94`, v93 intacta (ELF conferido
`a10d5534…` antes/depois). KBM **0.112.0**. **Nenhum PKG
novo gerado** (PKG da v91 já entregue ao Miguel para
teste). GitHub publicado com a autorização ampla: fonte
sincronizada sem binários/segredos (674 arquivos,
varredura de segredos 0, nenhum .elf/.pkg/.zip),
commit remoto `COMMIT` verificado pelo helper
(tree confere, 674 blobs).
Não é a v100, não troca ícone, nada escrito no
PS5, coleta E×F intacta.

## Gap fechado

Acelerar por toque (v92) tirou segurar o W na viagem
longa, mas parar/dar ré ainda prendia o S a manobra
inteira. A v94 é a metade do freio, com as saídas
construídas dentro — e com os dois pedais por toque o
motorista toca W para ir e S para parar, sem segurar
nenhum dos dois.

## Melhoria real

- **Novo módulo puro `kbm_v94.*`** (sem alocação, host-
  testado), mesma forma honesta da v87–v92: valor salvo
  na config global (`brake_toggle=0/1`, padrão 0 =
  segurar o S, identidade com a v93), restaurado no
  boot antes do primeiro frame.
- **Trava no engine = estado lógico de S segurado**:
  ligado, um toque no S trava o freio/ré (L2) e outro
  toque solta — inclusive com o S ainda apertado no
  segundo toque, que levanta o pé na hora.
- **Onde trava**: só nas camadas de motorista onde o S
  é só freio e o W é só acelerador (saídas exatas
  L2/R2: carro, moto e barco no perfil GTA). A pé,
  passageiro, bicicleta, avião, natação, paraquedas e
  mapa mantêm o S deles e nunca travam; menu/mapa,
  modo ponteiro e mouse-dpad são donos do teclado. S
  mapeado para L2+outra coisa é recusado, e sem
  acelerador puro no W não trava (a saída tem que
  existir).
- **Acelerador sempre ganha**: apertar o W cancela a
  trava na hora e acelera normal; o freio de mão
  (Espaço = Cross puro em carro/moto) também cancela.
  No barco o Espaço não é freio de mão (NONE) e não
  cancela nada. Não trava ligando com o acelerador já
  apertado.
- **Os dois pedais por toque juntos** (v92+v94): tocar
  W vai (cancela o freio e trava o acelerador), tocar
  S para (cancela o acelerador e trava o freio) —
  nunca os dois travados ao mesmo tempo; se forçado,
  o freio ganha no frame.
- **Rampa do pedal segue a trava**: o freio travado
  conta como teclado, então continua subindo 90→255
  na rampa em vez de pular instantâneo quando o dedo
  solta o S. Toque que solta zera na hora.
- **Chords nunca alternam**: toque que forma
  Ctrl/Shift+S não é toque de freio; chord vivo
  silencia a trava igual silencia o S segurado, e ela
  volta quando o chord acaba.
- **Segurança de contexto**: troca de camada (sair do
  carro limpa), menu/mapa, ponteiro, mouse-dpad,
  desconectar, soltar tudo e trocar a preferência no
  meio de um segurar limpam a trava — o freio nunca
  fica preso atravessando contexto. L2 de outra tecla
  é preservado no toque que solta.
- **Preset de acessibilidade passa a 8 opções** (TV
  legível + os 7 por toque, incluindo o freio): o
  botão da v93 liga/desliga as 8, parcial nomeia
  quantas faltam de 8.
- **Botões** "Ligar freio por toque (fica salvo)" /
  "Desligar freio por toque" na tela do teste,
  endpoint token-gated `/api/brake_toggle`
  (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado com retry pelo loop de config suja, nunca
  finge que salvou.
- **API/UI/log**: `v35.v94` em `/api/prompt_icons_state`;
  linha **freio por toque v94** no `/test`; log
  `v94 braketoggle ...` na cadência do INJECT. Host =
  `not_collected` honesto.

## Vereditos

- `brake_latched` — freio/ré travado agora.
- `on_saved` / `on_restored` — ligado e salvo / voltou
  ligado do boot anterior.
- `off_saved` — desligado e salvo (segurar o S, v93).
- `save_pending` — salvar falhou, retry sozinho.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v94`: **108 checks PASS** + ASan/UBSan PASS
  (preferência/config antiga, desligado=segurar, trava/
  solta, rampa do pedal, acelerador/freio de mão
  cancelando, barco Espaço não cancela, os dois pedais
  por toque nunca juntos, L2 de outra tecla preservado,
  chord, contextos que limpam/nunca travam, S/W não
  puros recusados, troca de preferência no meio do
  segurar). `test_v93` atualizado para 8 opções:
  **109 checks PASS** + ASan/UBSan PASS.
- Suíte host completa + HTTP (asserts novos `v35.v94`,
  preset 8/8) + patch via `build_wsl.sh` exit 0,
  regressões v24–v93 verdes, i18n PASS.
- ELF bridge 3.684.608 B, SHA-256
  `ad89656045a21071881b039c06e892c7ddbb5f442f99e980516182a44c865d2c`;
  diag 3.566.112 B, SHA-256
  `417e3028614a12d140db86e998f23020a01532fece31af017842063f4c2ec1cb`.
- Imports UND idênticos aos da v93 (99 símbolos, diff
  vazio, sem `calloc`/`qsort` — LUNA-E04 não repetida).
  Warnings só os pré-existentes.

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Nada foi escrito no
PS5 dele. Roteiro no README: foto da linha v94, ligar,
tocar o S no carro e soltar freando/dando ré
(`brake_latched`), apertar o W e sair, reiniciar e
conferir que voltou ligado.
