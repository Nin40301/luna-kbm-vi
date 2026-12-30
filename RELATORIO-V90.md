# LUNA KBM VI v90 — agachar por toque (faixa plug-and-play v81–99)

Cópia `app-v89 → app-v90`, v89 intacta (ELF conferido
`3cf4aa2d…` antes/depois). KBM **0.108.0**, PKG pretendido
**01.090.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado

Agachar/sigilo a pé exigia segurar o Ctrl a travessia
inteira. Mirar por toque (v87), correr por toque (v88) e
andar por toque (v89) tiraram os outros segurar; o agachar
era o último prendendo um dedo. Jogos de PC oferecem
agachar por toque; a bridge não tinha.

## Melhoria real

- **Novo módulo puro `kbm_v90.*`** (sem alocação, host-
  testado), mesma forma honesta da v87–v89: valor salvo
  na config global (`crouch_toggle=0/1`, padrão 0 =
  segurar o Ctrl, identidade com a v89), restaurado no
  boot antes do primeiro frame.
- **Trava no engine = estado lógico de Ctrl segurado**:
  ligado, um toque no Ctrl a pé trava o agachar (Circle)
  e outro toque levanta — inclusive com o Ctrl ainda
  apertado no segundo toque, que levanta na hora.
  Agachar combina com movimento (andar/correr travados
  junto funcionam).
- **Chords nunca alternam**: toque que forma chord
  Ctrl+tecla (Ctrl+Tab arma, Ctrl+M menu) não é toque de
  agachar — sem flip com a tecla do chord já segurada, e
  flip revertido (contado em `latch_cancels`) se o chord
  se forma depois do toque no Ctrl. Chord vivo silencia a
  trava igual silencia o Ctrl segurado (agachar não dispara
  atrás do Ctrl+Tab); quando o chord acaba, a trava volta.
- **Segurança de contexto**: a trava só existe a pé onde
  o Ctrl é só agachar (saída exata Circle, nada mais;
  Ctrl = Circle+outra coisa é recusado). Ctrl de veículo,
  passageiro, natação, bicicleta, moto, avião, barco e
  mapa mantém o trabalho dele e nunca trava. Menu, modo
  ponteiro, mouse-dpad, troca de camada, desconectar,
  soltar tudo e trocar a preferência no meio de um segurar
  limpam a trava — o agachar nunca fica preso atravessando
  contexto. Circle de outra tecla é preservado no toque
  que levanta. RCTRL também trava se for ele o agachar.
- **Botões** "Ligar agachar por toque (fica salvo)" /
  "Desligar agachar por toque" na tela do teste, endpoint
  token-gated `/api/crouch_toggle` (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v90` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/cancels/veredito); linha **agachar por
  toque v90** no `/test`; log `v90 crouchtoggle ...` na
  cadência do INJECT e `v90 crouch-toggle restored=on/off`
  no boot. Host = `not_collected` honesto.
- Desligado é identidade com a v89. Nenhum filtro novo
  na mira crua 1:1.

## Vereditos

- `off_saved` — desligado e salvo, segurar o Ctrl agacha (v89).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `crouch_latched` — agachado travado agora; Ctrl de novo levanta.
- `save_pending` — salvar falhou, retry sozinho, nomeado.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v90`: **81 checks PASS** + ASan/UBSan PASS
  (preferência/config antiga, desligado=segurar, trava/
  levanta, Circle de outra tecla preservado, chord
  Ctrl+Tab sem flip/revertendo/silenciando, limpezas de
  contexto, veículo nunca trava, Ctrl que não é só
  Circle recusado, RCTRL, troca de preferência no meio
  do segurar).
- Suíte host completa + HTTP (asserts novos `v35.v90`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v89 verdes,
  i18n PASS.
- ELF bridge 3.619.864 B, SHA-256
  `4b88e48c93c10dd518c9d23bba7abcdbb3b06c9cafca1eece271d011a4327770`;
  diag 3.485.000 B, SHA-256
  `aa53f1eaa92dd5fba8c1d1cb8b63608711e49268795857ad5f2457870698547c`.
  Imports UND idênticos aos da v89 (99, diff vazio, sem
  calloc/qsort — LUNA-E04 não repetida). Base v89 intacta
  (hash conferido).

## Entrega local (sem PKG)

- `entrega/v90/luna-kbm-vi-v90.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v90/luna-kbm-vi-v90.elf`
- `RELATORIO-V90.md` · `README-TESTE-MIGUEL.md`

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Só a pé e só Ctrl
mapeado para Circle puro. Com o ok dele: gerar PKG Jogos
01.090.000 do mesmo staging (payload = ELF v90) e
publicar no GitHub sem binários; roteiro = ligar na tela
do teste, tocar o Ctrl a pé e soltar agachado, foto da
linha v90, reiniciar e conferir que voltou ligado, entrar
em veículo e confirmar que nada ficou preso.
