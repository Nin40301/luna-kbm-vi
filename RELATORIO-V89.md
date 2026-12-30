# LUNA KBM VI v89 — andar por toque (faixa plug-and-play v81–99)

Cópia `app-v88 → app-v89`, v88 intacta (ELF conferido
`c9cd34f4…` antes/depois). KBM **0.107.0**, PKG pretendido
**01.089.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado

Andar para a frente a pé exigia segurar o W a travessia
inteira. Com mirar por toque (v87) e correr por toque
(v88), uma mão ainda ficava presa no teclado — jogar só
com o mouse não era possível. Jogos de PC oferecem
auto-forward; a bridge não tinha.

## Melhoria real

- **Novo módulo puro `kbm_v89.*`** (sem alocação, host-
  testado), mesma forma honesta da v87/v88: valor salvo
  na config global (`walk_toggle=0/1`, padrão 0 =
  segurar o W, identidade com a v88), restaurado no
  boot antes do primeiro frame.
- **Trava no engine = estado lógico de W segurado**:
  ligado, um toque no W a pé trava o andar para a
  frente (analógico esquerdo para cima) e outro toque
  solta — inclusive com o W ainda apertado no segundo
  toque, que para na hora. **Apertar o S cancela a
  trava na hora** e o S anda para trás normal; W sobre
  S segurado não trava. A/D combina com a trava
  (diagonal funciona). Com correr por toque junto, o
  andar travado conta como movimento, então o correr
  pulsa e re-pulsa como com W segurado.
- **Segurança de contexto**: a trava só existe a pé
  onde o W é só frente (saída exata LS_UP, nada mais;
  W = LS_UP+outra coisa é recusado). W de veículo
  (acelerar), passageiro, natação, bicicleta, moto,
  avião, barco e mapa mantém o trabalho dele e nunca
  trava — **acelerar sozinho no carro é recusado por
  construção**. Menu, modo ponteiro, mouse-dpad, troca
  de camada, desconectar, soltar tudo e trocar a
  preferência no meio de um segurar limpam a trava — o
  andar nunca fica preso atravessando contexto. Toque
  que forma chord Ctrl/Shift+W não é toque de andar.
  Frente de outra tecla (seta cima) é preservada no
  toque que solta.
- **Botões** "Ligar andar por toque (fica salvo)" /
  "Desligar andar por toque" na tela do teste, endpoint
  token-gated `/api/walk_toggle` (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v89` em `/api/prompt_icons_state`
  (saved/live/restored/latch_active/physical_down/
  presses/resets/cancels/veredito); linha **andar por
  toque v89** no `/test`; log `v89 walktoggle ...` na
  cadência do INJECT e `v89 walk-toggle restored=on/off`
  no boot. Host = `not_collected` honesto.
- Desligado é identidade com a v88. Nenhum filtro novo
  na mira crua 1:1.

## Vereditos

- `off_saved` — desligado e salvo, segurar o W anda (v88).
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `walk_latched` — andar travado agora; W de novo ou S para.
- `save_pending` — salvar falhou, retry sozinho, nomeado.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v89`: **134 checks PASS** + ASan/UBSan PASS
  (preferência/config antiga, desligado=segurar, trava/
  solta, S cancela, diagonal, seta cima preservada,
  chord Ctrl/Shift+W recusado, andar+correr travados,
  limpezas de contexto em todas as camadas não-a-pé,
  troca de preferência no meio do segurar, W que não é
  só frente nunca trava).
- Suíte host completa + HTTP (asserts novos `v35.v89`,
  endpoint recusando no host) + patch via
  `build_wsl.sh` exit 0, regressões v24–v88 verdes,
  i18n PASS. Nota: a primeira tentativa de build foi
  encerrada pelo ambiente (restart do serviço) no meio
  da compilação dos testes, sem ELF; a segunda rodada
  completa foi verde.
- ELF bridge 3.595.168 B, SHA-256
  `3cf4aa2dd7c562e2c3800cae57cfe2fc3d5c6d98fa3f6433dd290598ae7dc20a`;
  diag 3.476.752 B, SHA-256
  `e3b14bd1ff387df1d4c81ea2df0cd8a5a35e3948e2c53f3e47fb421d061b1351`.
  Imports UND idênticos aos da v88 (bridge 99, diag
  101, diff vazio, sem calloc/qsort — LUNA-E04 não
  repetida). Base v88 intacta (hash conferido).

## Entrega local (sem PKG)

- `entrega/v89/luna-kbm-vi-v89.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v89/luna-kbm-vi-v89.elf`
- `RELATORIO-V89.md` · `README-TESTE-MIGUEL.md`

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Só a pé e só o W
(seta cima não trava). Com o ok dele: gerar PKG Jogos
01.089.000 do mesmo staging (payload = ELF v89) e
publicar no GitHub sem binários; roteiro = ligar na
tela do teste, tocar o W a pé e soltar andando, foto
da linha v89, reiniciar e conferir que voltou ligado,
entrar em veículo e confirmar que nada ficou preso.
