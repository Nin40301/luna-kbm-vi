# LUNA KBM VI v91 — roda de armas por toque (faixa plug-and-play v81–99)

Cópia `app-v90 → app-v91`, v90 intacta (ELF conferido
`4b88e48c…` antes/depois). KBM **0.109.0**, PKG pretendido
**01.091.000 não gerado**: a ferramenta local de
empacotamento caiu numa verificação de risco de execução
do ambiente e não foi executada (bloqueio real, aguardando
aprovação explícita para rodá-la). GitHub publicado:
fonte v34–v91 sincronizada sem binários/segredos
(662 arquivos), commit remoto
`2ca355ec4fa420613cc34327b4c0e41fc404fc4c` verificado. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado

Escolher arma exigia segurar o Tab a visita inteira à
roda enquanto rola o scroll/move o mouse para escolher.
Mirar (v87), correr (v88), andar (v89) e agachar (v90)
por toque tiraram os outros segurar; a roda de armas era
o último prendendo um dedo durante uma escolha. Jogos de
PC oferecem roda de armas por toque; a bridge não tinha.

## Melhoria real

- **Novo módulo puro `kbm_v91.*`** (sem alocação, host-
  testado), mesma forma honesta da v87–v90: valor salvo
  na config global (`weapon_wheel_toggle=0/1`, padrão 0 =
  segurar o Tab, identidade com a v90), restaurado no
  boot antes do primeiro frame.
- **Trava no engine = estado lógico de Tab segurado**:
  ligado, um toque no Tab trava a roda aberta (L1) e
  outro toque fecha/equipa — inclusive com o Tab ainda
  apertado no segundo toque, que fecha na hora. Scroll
  fica dentro da roda travada e a mira crua continua
  bloqueada com a roda aberta, igual ao Tab segurado
  (blocker do bridge e checks de scroll/macro seguem a
  trava, não o Tab físico).
- **Onde trava**: só onde o Tab é só L1 (saída exata L1;
  a pé, veículo, bicicleta, avião, passageiro no perfil
  GTA). Menu/mapa, modo ponteiro e mouse-dpad são donos
  do teclado e nunca travam; Tab = L1+outra coisa é
  recusado.
- **Chords nunca alternam**: toque que forma Ctrl+Tab ou
  Shift+Tab (trocar arma) não é toque de roda — sem flip
  com o modificador já segurado, e flip revertido
  (contado em `latch_cancels`) se o modificador forma o
  chord depois do toque no Tab. Chord vivo silencia a
  trava igual silencia o trabalho do modificador; quando
  o chord acaba, a trava volta.
- **Segurança de contexto**: troca de camada, menu/mapa,
  ponteiro, mouse-dpad, desconectar, soltar tudo e
  trocar a preferência no meio de um segurar limpam a
  trava — a roda nunca fica presa atravessando contexto.
  L1 de outra tecla é preservado no toque que fecha.
- **Botões** "Ligar roda de armas por toque (fica salvo)"
  / "Desligar roda de armas por toque" na tela do teste,
  endpoint token-gated `/api/weapon_wheel_toggle`
  (on/off/status). De quebra, o rótulo da linha v90 na
  tela foi corrigido ("agachado travado/Ctrl", estava
  copiado da v89).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v91` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/cancels/veredito); linha **roda de
  armas por toque v91** no `/test`; log
  `v91 wheeltoggle ...` na cadência do INJECT e
  `v91 weapon-wheel-toggle restored=on/off` no boot.
  Host = `not_collected` honesto.
- Desligado é identidade com a v90. Nenhum filtro novo
  na mira crua 1:1.

## Vereditos

- `off_saved` — desligado e salvo, segurar o Tab abre a roda (v90).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `wheel_latched` — roda aberta travada agora; Tab de novo fecha.
- `save_pending` — salvar falhou, retry sozinho, nomeado.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v91`: **82 checks PASS** + ASan/UBSan PASS
  (preferência/config antiga, desligado=segurar, trava/
  fecha, L1 de outra tecla preservado, chords Ctrl+Tab e
  Shift+Tab sem flip/revertendo/silenciando, limpezas de
  contexto, veículo trava, mapa nunca trava, Tab que não
  é só L1 recusado, troca de preferência no meio do
  segurar).
- Suíte host completa + HTTP (asserts novos `v35.v91`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v90 verdes,
  i18n PASS.
- ELF bridge 3.644.560 B, SHA-256
  `9b72e2cd2bf2bf4c901c1338fe39071c4978b196114c3015b5c25658bdd9b995`;
  diag 3.509.848 B, SHA-256
  `0fdd176ed0123b9206245c30f5c05ef043840420f1dfe8ff129af2c4e9a80ec4`.
  Imports UND idênticos aos
  da v90 (99, diff vazio, sem calloc/qsort — LUNA-E04
  não repetida). Base v90 intacta (hash conferido).

## Entrega local (sem PKG)

- `entrega/v91/luna-kbm-vi-v91.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v91/luna-kbm-vi-v91.elf`
- `RELATORIO-V91.md` · `README-TESTE-MIGUEL.md`

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Só onde o Tab é L1
puro. Com aprovação explícita para rodar a ferramenta
de empacotamento local: gerar PKG Jogos 01.091.000 do
mesmo staging (payload = ELF v91). roteiro = ligar na tela do teste, tocar o
Tab e soltar com a roda aberta, foto da linha v91,
reiniciar e conferir que voltou ligado, entrar em
veículo e confirmar que nada ficou preso.
