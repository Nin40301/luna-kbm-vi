# LUNA KBM VI v93 — preset de acessibilidade em 1 botão (faixa plug-and-play v81–99)

Cópia `app-v92 → app-v93`, v92 intacta (ELF conferido
`c8f0dd7c…` antes/depois). KBM **0.111.0**. **Nenhum PKG
novo gerado** (PKG da v91 já entregue ao Miguel para
teste). GitHub publicado com a autorização ampla: fonte
sincronizada sem binários/segredos (670 arquivos,
varredura de segredos 0, nenhum .elf/.pkg/.zip),
commit remoto `26db754309b90d4c25cea9f0e314d8f00a3c55ec`
verificado pelo helper (tree confere, 670 blobs).
Não é a v100, não troca ícone, nada escrito no
PS5, coleta E×F intacta.

## Gap fechado

TV legível (v86) e os seis por toque — mirar (v87),
correr (v88), andar (v89), agachar (v90), roda de armas
(v91) e acelerar (v92) — eram sete botões separados na
tela do teste. Quem precisa do conjunto tinha que ligar
um por um. A v93 é um botão só para o conjunto inteiro.

## Melhoria real

- **Novo módulo puro `kbm_v93.*`** (sem alocação, host-
  testado): avalia as 7 preferências (ao vivo × salvas)
  e nomeia o estado sem maquiagem. Parcial nunca lê
  como ligado: nomeia quantas estão ligadas e quais
  faltam, em português simples.
- **Botões** "Ligar preset de acessibilidade (7 opções,
  fica salvo)" / "Desligar preset de acessibilidade" na
  tela do teste, endpoint token-gated
  `/api/access_preset` (on/off/status).
- **Ligar acende as 7 de uma vez**, desligar apaga as
  7, exatamente como apertar cada botão individual:
  cada preferência individual é sincronizada (ao vivo e
  salva), as travas do engine são limpas na troca e a
  escolha salva pelo caminho atômico da config existente,
  voltando no próximo boot.
- **Não mexe** em anti-judder nem nos ícones do prompt.
  Nenhuma trava nova no engine; padrão continua tudo
  desligado = identidade com a v92 para quem não usar.
- **Salvar honesto**: falha fica `save_pending` nomeado
  com retry pelo loop de config suja, nunca finge que
  salvou.
- **API/UI/log**: `v35.v93` em `/api/prompt_icons_state`
  (on_count/saved_on_count/save_pending/live[7]/saved[7]/
  missing_pt/veredito); linha **preset acessibilidade
  v93** no `/test`; log `v93 accesspreset ...` na
  cadência do INJECT. Host = `not_collected` honesto.

## Vereditos

- `preset_all_on` — as 7 ligadas e salvas.
- `preset_all_off` — as 7 desligadas e salvas (v92).
- `preset_partial` — algumas ligadas; faltantes nomeadas.
- `save_pending` — salvar falhou, retry sozinho, nomeado.
- `not_collected` — sem coleta neste ambiente (host).

## Testes/build (VM)

- `test_v93`: **99 checks PASS** + ASan/UBSan PASS
  (all_on/all_off, cada subconjunto de 1 ligada e de 1
  desligada com faltantes nomeadas, parcial misto,
  save_pending vencendo os outros vereditos, entradas
  não-booleanas normalizadas, formas not_collected).
- Suíte host completa + HTTP (asserts novos `v35.v93`) +
  patch via `build_wsl.sh` exit 0, regressões v24–v92
  verdes, i18n PASS. Primeira rodada parou no
  inicializador do `host_server` (campo novo); corrigido
  e rebuild verde.
- ELF bridge 3.675.664 B, SHA-256
  `a10d5534e713b705cfc54a6c226083aca27b9bd281f8bb496fe30c9bdce76f93`;
  diag 3.524.320 B, SHA-256
  `180255ae7a0009162430e667955426fca96eb679617e1c384033c02fb17a9cf6`.
- Imports UND idênticos aos da v92 (99 símbolos, diff
  vazio, sem `calloc`/`qsort` — LUNA-E04 não repetida).

## Limite honesto / próximo passo

Não é a v100 e **nenhum ícone foi trocado dentro do
GTA** (`renderer_ready=0`; sinal E×F, assinatura/site
do prompt e renderer seguem o bloqueio). Câmera fluida
ainda não provada no PS5 do Miguel. Nada foi escrito no
PS5 dele. Roteiro no README: foto da linha v93, ligar o
preset e ver `preset_all_on` com as linhas v86–v92
ligadas, reiniciar e conferir que voltou, desligar e
voltar ao segurar tecla.
