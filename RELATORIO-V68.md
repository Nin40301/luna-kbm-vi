# LUNA KBM VI v68 — despertar cedo do injetor por evento (qualidade PC)

KBM 0.86.0 · Title PPSA51258 · PKG pretendido Jogos 01.068.000.
Base v67 intacta (ELF v67 conferido antes e depois:
`3392cf29477f83529270b7829949add9b003b3c8d32ff1029158960d5e205709`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v66–80 = qualidade PC (latência, polling, anti-judder
opcional, calibração DPI). A v66 deu grade de prazos ao injetor
e a v67 mediu a idade do movimento no flush; a v68 ataca a
espera que as duas mediram.

## Gap real que a v68 fecha

O batimento do injetor (250 Hz padrão = 4 ms) carrega botões,
sticks e o flush da câmera crua, mas só rodava **na grade**: um
clique, tecla ou movimento que chegasse logo depois de um
batimento esperava quase um período inteiro antes de chegar no
jogo — até ~4 ms a 250 Hz e ~16,7 ms a 60 Hz — mesmo com o
evento já na mão. No PC essa espera não existe.

## Melhoria real

- **Despertar cedo por evento**: a espera do injetor virou
  fatiada (250 µs) e um evento de entrada pendente desde o
  último batimento acorda um batimento **extra** na hora, pelo
  mesmo caminho de frame/flush de sempre — só mais cedo.
- **Política pura `kbm_v68.*`** (sem alocação, host-testada):
  só acorda se a espera restante valer a pena (> período/4;
  evento colado no próximo batimento pega a grade), no máximo
  um despertar por período/2 (piso de 1 ms), então mouse de
  1 kHz não vira loop de 1 kHz — no pior caso ~2× a taxa da
  grade enquanto há atividade. Evento já atendido pelo último
  batimento nunca acorda.
- **Grade v66 intacta**: o batimento extra não consome nem
  desloca o próximo prazo da grade; batimentos regulares mantêm
  a fase e a medição de atraso da v66 não mistura os extras.
- **Medição honesta**: espera economizada (prazo − despertar) e
  idade do evento no despertar, janela de 5 s + acumulado;
  suprimidos (grade perto / teto) contados uma vez por evento,
  nunca por fatia de espera. Veredito só com evidência:
  `early_wake_active` / `rate_capped` / `riding_grid` /
  `warming_up` / `waiting_events`; host = `not_collected`.
- **API/UI/log**: `/api/prompt_icons_state` expõe `v35.v68`;
  tela `/test` ganha a linha **despertar cedo v68** (veredito,
  Hz, despertares/janela, espera economizada média/p95, teto,
  próximo passo em português simples); log `v68 earlywake ...`
  na mesma cadência do INJECT.
- **Sem símbolo novo**: espera fatiada com `nanosleep` e o
  carimbo de evento pendente que já existia — sem condvar, sem
  import novo (risco LUNA-E04 não repetido). Sem filtro,
  suavização ou mudança de sensibilidade/mapeamento: a mira
  crua 1:1 entrega os mesmos counts, só mais cedo.

## Testes (VM)

- `tests/test_v68.c`: **39 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — despertar e
  economia exatos a 250 Hz, teto período/2 com supressão
  deduplicada por evento, fronteira período/4, evento velho já
  atendido, 60 Hz economizando ~15,7 ms, troca de taxa
  reiniciando a janela, janela de 5 s rolando, vereditos
  ativo/teto/grade.
- Suíte host completa + HTTP (asserts novos de `v35.v68`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v68/.sdk`): ver `logs/build-v68.log`.
  Regressões v24–v67 verdes; i18n parity PASS à parte.
- ELF bridge 3.281.504 bytes, SHA-256
  `6fe03c76b8e959fdc64f91be4528c9b4447c87092e96bc3ea40f7ce1ffd40a4d`;
  diag 3.145.856 bytes, SHA-256
  `2a52dd828f6b7470b06cb980ea5848b80644a2ec1531536fb39fd6af4960272a`.
  Imports UND idênticos aos da v67 (99 símbolos, diff vazio).
  Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.068.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório
e ZIP da entrega estão prontos em `entrega/v68/` (sem PKG); com
o ok dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v68) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhum despertar medido no console ainda**: esperado dentro
  do GTA, jogando, linha **despertar cedo v68** com
  `veredito=early_wake_active` e espera economizada média da
  ordem de 1–2 ms a 250 Hz. Se ler `rate_capped` constante com
  a mira pesando, foto das linhas v68+v66+v47 juntas.
- A espera fatiada acorda o injetor a cada 250 µs para conferir
  evento pendente; o custo real disso no PS5 (CPU/atraso de
  acordar) só a linha v66 no console prova — se `wake_late`
  piorar, a fatia é o primeiro suspeito nomeado.
- A v68 não muda sensibilidade, mapeamento nem mira:
  WASD/E/F/M/R e mouse iguais à v67. Anti-judder opcional e
  calibração DPI seguem na faixa v66–80, sem filtro forçado na
  mira crua.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v68 (01.068.000) por cima; abrir a LUNA.
2. Enter abre o GTA; jogar ~1 min (câmera, cliques, teclas).
3. F10/F11: foto das linhas v51, v53–v67 e **v68**, e exportar
   o JSON de `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v67.
