# LUNA KBM VI v73 — anti-judder lembrado entre boots (qualidade PC)

KBM 0.91.0 · Title PPSA51258 · PKG pretendido Jogos 01.073.000.
Base v72 intacta (ELF v72 conferido antes e depois:
`23bde284f3eb36e3146c296293425ee835dbe70be049ddf7ebf51a1673de7ed2`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade ao injetor, a v67
mediu a idade do movimento, a v68 acordou cedo por evento, a
v69 mediu o DPI, a v70 testou a linearidade, a v71 entregou o
anti-judder opcional, a v72 fez o anti-judder seguir o polling
real; a v73 lembra a escolha entre boots.

## Gap real que a v73 fecha

O anti-judder da v71/v72 era **só nesta sessão**: quem ligou
porque o mouse genérico de 125 Hz andava em degrau tinha que
abrir o F10/F11 e ligar de novo depois de cada reboot — o
contrário de plug and play. Todas as outras escolhas de
qualidade (DPI medido, cm/360, ADS/scope/veículo %) já
persistiam na config; o anti-judder era a exceção.

## Melhoria real

- **Novo módulo puro `kbm_v73.*`** (sem alocação, host-testado):
  máquina de estados da preferência — valor salvo na config ×
  valor valendo agora, restauração no boot, dívida de salvar.
- **Persistência na config global** (`anti_judder=0/1`, padrão
  0): desligado continua identidade exata, mira crua 1:1 igual
  à v72, até o Miguel ligar. Config antiga sem a chave continua
  desligada. A escolha é restaurada depois de carregar a config
  e antes do primeiro flush, com log
  `v73 anti-judder restored=on/off`.
- **Salvar honesto**: ligar/desligar salva na hora pelo mesmo
  caminho atômico da config (tmp+rename+backup). Se salvar
  falhar, o estado fica `save_pending` nomeado na tela, a
  config continua suja e o loop de retry tenta de novo sozinho;
  o sucesso de qualquer salvamento que carregue o valor vigente
  fecha a dívida. Nunca finge que salvou, e salvo × agora
  divergindo é sempre visível.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v73`;
  tela `/test` ganha a linha **anti-judder lembrado v73**
  (veredito, salvo, agora, voltou do boot anterior) e o botão
  vira **Ligar anti-judder (fica salvo)**; log
  `v73 judderpref ...` na cadência do INJECT. Vereditos:
  `off_saved` / `on_saved` / `on_restored` / `save_pending`;
  host = `not_collected`.
- **Sem símbolo novo** (imports UND idênticos aos da v72, 99,
  diff vazio, sem calloc/qsort — sem repetir o LUNA-E04).
  `save_config` agora devolve sucesso/falha e mantém a config
  suja em falha de escrita (antes limpava o dirty antes de
  escrever e a falha sumia).

## Testes (VM)

- `tests/test_v73.c`: **33 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — padrão
  desligado, restauração ligado nomeada, normalização de valor,
  dívida de salvar, falha nunca vira salvo, retry fecha,
  voltar ao valor salvo quita a dívida, `not_collected`
  honesto e round-trip da config (padrão 0, `anti_judder=1`
  sobrevive write+parse, config antiga sem a chave fica 0,
  JSON expõe o campo).
- Suíte host completa + HTTP (asserts novos de `v35.v73`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v73/.sdk`): exit 0, ver
  `logs/build-v73.log`. Regressões v24–v72 verdes; i18n parity
  PASS à parte (9 idiomas × 221 chaves).
- ELF bridge 3.355.064 bytes, SHA-256
  `a0b61df86ca8492c5f876853287278ba872a60789686f705772193bdb4fd6d4d`;
  diag 3.219.624 bytes, SHA-256
  `c738dc0b87fcbef02210ca393334c399a7dbccb03fa358f932ec6b260bc0811e`.
  Imports UND idênticos aos da v72 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.
- Memória antes do build: ~415 MiB disponíveis, só
  sistema/runtime — nada encerrado sem prejudicar produção.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.073.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v73/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v73) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma restauração observada no console ainda**: esperado
  `off_saved` no padrão; ligando na tela do teste, `on_saved`;
  reiniciando o PS5 e abrindo a LUNA sem ligar nada,
  `on_restored` com o anti-judder já ligado sozinho. A foto da
  linha v73 nos três momentos prova a persistência.
- A preferência lembrada é global (não por perfil/jogo): o
  anti-judder só atua no caminho raw do GTA, então ligar uma
  vez vale para todo boot até desligar.
- A v73 não muda sensibilidade nem mapeamento: WASD/E/F/M/R e
  mouse iguais à v72 com o anti-judder desligado.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  como na v72.
