# Revisão independente multi-IA da v11 (+ ciclo kstuff v12) — achados, correções v13 e backlog

Quatro revisores independentes (PKG/pacote, código/segurança, HID/USB, UX)
revisaram a v11; o ciclo paralelo v12 já tinha fechado a compatibilidade
kstuff (retry elfldr, códigos LUNA-E01..E04,
`evolucao/MATRIZ-KSTUFF-COMPATIBILIDADE.md`, PKG v12
`bf01111239d7b53c449812683c573645cfd5410feb27d93223eaeb20384a8a85`).
A v13 parte da árvore v12, sem sobrescrever v11/v12 nem a matriz.
Nada foi escrito no PS5; framegen continua fora.

## Achados por severidade e destino na v13

### Alta
- **gearscan sem token** (`?do=start/stop`, `/gearscan.bin`): dump de memória
  do GTA (até 64 MiB) acionável/baixável na LAN e via CSRF `<img>`.
  **Corrigido v13:** página, start/stop e download exigem o token de sessão
  (403 sem token); links/refresh da página carregam o token. Teste negativo
  HTTP incluído.
- **`/api/test_state` sem token:** teclas ao vivo/histórico expostos na LAN.
  **Corrigido v13:** exige token; a UI `/test` repassa o token no poll.
  Teste negativo HTTP incluído.

### Média
- **Diagnóstico fail-open em overflow/redação:** retornava texto cru.
  **Corrigido:** fail-closed com mensagem curta pedindo foto da tela.
- **Slowloris de corpo e request parcial executando:** corpo POST sem deadline
  absoluto; headers incompletos podiam executar. **Corrigido:** deadline de
  10 s no corpo; request sem fim de headers = 400, não executa.
- **Watchdog anti-presa só avisava na tela com receiver vivo.**
  **Corrigido parcialmente:** notificação única quando há input segurado +
  stream silencioso >10 s com receiver capturado. Não solta tecla segurada
  legítima (HID change-only) — decisão mantida.
- **Backup de config não verificado:** **corrigido parcialmente:** tamanho do
  `.bak` conferido contra a config anterior, divergência logada. Backup
  transacional completo fica no backlog.
- **Confirmação de físico desligado não expirava:** **corrigido:** expira em
  10 min sem launch; exige re-confirmar com Enter.
- **netin 8100 sem auth quando ligado (off por padrão):** **backlog**
  documentado; não ligar sem token em versão futura.
- **Launcher sem timeout/handshake:** socket sem timeout, ramo
  bridge-já-rodando sem identidade, loop mudo eterno em falha.
  **Corrigido:** timeouts send/recv (3 s; 5 s no envio ao elfldr), handshake
  de identidade `GET /api/ping` (só identidade/versão, sem estado/teclas),
  código novo `LUNA-E05` (8099 ocupada sem identidade / tela não fechou),
  mensagens distintas de timeout de envio e lembrete único após 30 s.
  Sair do processo big-app não é caminho provado nesta stack, por isso o
  launcher notifica e aguarda fechamento pelo botão PS em vez de retornar.
- **Validação circular do PKG (mesma lib constrói e valida):** mitigado com
  staging estrutural próprio, hashes e round-trip byte a byte; validação
  independente de formato continua backlog (só o console prova).
- **Sandbox loopback 9021/8099 e fechamento via big-app (categoria media):**
  risco real e não eliminável na VM; handshake/timeout/E05 tornam a falha
  visível e fotografável. Prova só no teste real.
- **HID: F8 só ativava se o mouse já tinha respondido; segundo F8 retake;
  F8 segurado redisparava:** **corrigido:** F8 ativa só com mouse provado E
  fresco, senão faz retake; latch global exige soltar o F8 antes de redisparar.
- **HID: decode combinado/curto perdia metade:** **corrigido:** decode parcial
  de teclado/mouse mantém a metade decodificada; `decode_both` não descarta
  uma metade por erro da outra. HID 128→130 checks.
- **HID: `req_len=max` podia colar reports:** **corrigido:** teto de dois
  pacotes (NKRO 16 B em MPS 8 B continua cabendo); reports maiores decodificam
  parcialmente em vez de colar vários reports full-packet.
- **Verde histórico sem frescor antes de desligar o físico:** **corrigido:**
  pré-checagem de frescor (e title/outro título) antes do passo physical_off
  e na confirmação.

### UX (média/baixa)
- **Bloqueios de launch só depois de desligar o físico (loop sem controle):**
  **corrigido:** etapa `blocked` com "Não desligue o DualSense físico ainda"
  antes do passo 5.
- **Botões primários enterrados e aviso fora da tela/sobrescrito:**
  **corrigido:** barra de ações + aviso sticky no rodapé da viewport; aviso de
  launch não sobrescreve mais o aviso de comando a cada poll.
- **Ninguém ensinava a desligar o DualSense:** **corrigido:** instrução na tela
  (9 idiomas: segurar PS ~10 s até a luz apagar) e no README-TESTE.
- **README mandava apertar Iniciar em tela inexistente e omitia ordem da
  stack/mensagem FPKG:** **corrigido** no README-TESTE v13 (teclado/mouse
  antes, um kstuff só, esperar `FPKG patch installed successfully`, instalar/
  abrir, foto primária, sucesso/fallback/F6).
- **Iniciar ativava o virtual cedo:** **corrigido:** Iniciar só orienta/rola;
  ativação segue prova teclado+mouse ou botão explícito.
- **Diagnóstico download inacessível no PS5:** foto virou instrução primária
  na tela (9 idiomas) e no README; download continua como extra.
- **Preview não corresponde à tela:** preview v11 rotulado como ilustração
  (`assets/PREVIEW-LEIA-ME.md`); não é screenshot da v13.
- **i18n de ajustes parcial (50/205 em 6 idiomas) e mensagens backend só PT:**
  **backlog** — completar sem regredir o fluxo guiado (9×164) exige rodada
  própria de tradução/revisão.
- **Abrir todas as interfaces HID / classificação por score pode escolher
  consumer/vendor e ignorar a interface real; alt-setting e owner podem
  travar:** **backlog** — abrir todas as interfaces muda o modelo de ownership
  e arrisca regressão no único teste real; F8 retake + diagnóstico de
  candidatos são a mitigação atual.

### Processo
- **Staging raiz defasado/contaminado e entrega com PKG+pasta juntos:**
  **corrigido:** um staging canônico na raiz sincronizado com o launcher v13
  (5 arquivos, sem `MANIFEST.json` dentro; manifesto fica fora do staging) e
  entrega v13 com PKG em destaque e pasta `PPSA51258` em
  `nao-instalar-junto/` para não incentivar duplicidade.

## Testes v13 (VM)
- i18n 9×164, JS inline (`node --check`), suíte host completa, HTTP com
  negativos sem token (gearscan/test_state) e `/api/ping`.
- ASan/UBSan: guided, hidcompat (130 checks) e luna limpos.
- Payload/launcher rebuildados; staging 01.013.000; PKG via LibProsperoPKG
  pinado/autorizado; validator/checksums/round-trip e hashes na entrega.

## Backlog explícito (não forçado na v13)
1. i18n completo dos ajustes + mensagens backend multilíngues.
2. Abrir todas as interfaces HID candidatas com ownership seguro.
3. Backup de config transacional verificado (checksum+restore testado).
4. Auth no netin 8100 antes de qualquer uso ligado.
5. Validação de PKG independente da lib construtora; prova real continua
   sendo o teste no PS5 14.23 com kstuff FPKG pronto.
