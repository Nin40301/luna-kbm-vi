# LUNA KBM VI v86 — modo TV legível (faixa plug-and-play v81–99)

Cópia `app-v85 → app-v86`, v85 intacta (ELF conferido
`5523b83c…` antes). KBM **0.104.0**, PKG pretendido
**01.086.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A tela do teste cresceu para dezenas de linhas de
diagnóstico lidas do sofá, a metros da TV. O A+/A− da
v30 guarda o tamanho da fonte só no navegador
(localStorage) — não é escolha salva no console, não
volta garantido no próximo boot e não muda contraste.
Acessibilidade de verdade (fonte grande + alto
contraste, lembrado entre boots) não existia.

## Melhoria real
- **Novo módulo puro `kbm_v86.*`** (sem alocação, host-
  testado), mesma forma honesta da preferência v73:
  valor salvo na config global (`tv_readable=0/1`,
  padrão 0 = tela igual à v85), restaurado no boot
  antes de a tela do teste ser servida.
- **Ligado**: a tela do teste aplica a classe
  `tv-readable` — fonte 140%, linhas de diagnóstico
  maiores e espaçadas, fundo preto, texto branco,
  bordas brancas, botões maiores (≥72 px). Desligado é
  identidade exata com a v85. O A+/A− do navegador
  continua funcionando por cima, sem conflito.
- **Botões** "Ligar modo TV legível (fica salvo)" /
  "Desligar modo TV legível" na tela do teste, endpoint
  token-gated `/api/tv_readable` (on/off/status).
- **Salvar honesto**: ligar/desligar salva na hora pelo
  caminho atômico da config; falha fica `save_pending`
  nomeado na tela, config continua suja e o loop de
  retry tenta de novo sozinho. Nunca finge que salvou.
- **API/UI/log**: `v35.v86` em `/api/prompt_icons_state`
  (saved/live/restored/font_pct/high_contrast/veredito);
  linha **modo TV legível v86** no `/test`; log
  `v86 tvreadable ...` na cadência do INJECT e
  `v86 tv-readable restored=on/off` no boot. Host =
  `not_collected` honesto.
- Só exibição: nenhum input, gate ou mira alterado;
  mira crua 1:1 idêntica à v85.

## Vereditos
- `off_saved` — desligado e salvo, tela igual à v85.
- `on_saved` — ligado e salvo, volta no próximo boot.
- `on_restored` — voltou ligado do boot anterior.
- `save_pending` — vale agora, salvar falhou, retry sozinho.
- `not_collected` — sem bridge neste ambiente.

## Testes/build (VM)
- `test_v86`: **40 checks PASS** + ASan/UBSan PASS
  (padrão desligado, restauração ligado, dívida de
  salvar, falha nunca vira salvo, retry fecha,
  round-trip da config, config antiga sem a chave
  fica desligada).
- Suíte host completa + HTTP (asserts novos `v35.v86`,
  endpoint recusando no host) + patch via
  `build_wsl.sh`, regressões v24–v85. Primeira rodada
  parou no `host_server` (inicializador posicional):
  campos v86 movidos para o fim da `KbmApi` e NULLs
  adicionados; rebuild verde.
- ELF bridge 3.570.952 B, SHA-256
  `3b24cc89c11dabf31a4a44d2cb7e2888c9c1a9cec76ab17042351c7afa37ee10`;
  diag 3.419.712 B. Imports UND idênticos aos da v85
  (99, diff vazio, sem calloc/qsort — LUNA-E04 não
  repetida). Base v85 intacta (hash conferido).

## Limite honesto / próximo passo
Nenhum modo TV legível ligado no console ainda:
esperado `off_saved` no padrão, `on_saved` ligando
(fonte cresce na hora) e `on_restored` após reiniciar
o PS5 sem ligar nada — foto da linha v86 nos três
momentos prova. Ícone real segue bloqueado (sinal
E×F, assinatura/site do prompt, renderer,
`renderer_ready=0`) e câmera provada no PS5 do
Miguel segue pendente. Com o ok dele: PKG Jogos
01.086.000 do mesmo staging (payload = ELF v86) e
GitHub sem binários.
