# LUNA KBM VI — Revisão independente de segurança/concorrência

- **Revisor:** agente independente (outra IA), somente leitura na fonte principal.
- **Data:** 2026-12-28, ~15:29–15:35 America/Sao_Paulo (18:29–18:35Z).
- **Escopo auditado:** `src/kbm_test.*`, `src/kbm_api.*`, `src/kbm_http.*`,
  `src/kbm_bridge.c`, `launcher/src/main.c`, `web/test.html` (+ `kbm_netin.*`,
  `kbm_profiles_io.c`, `kbm_config.c` JSON e `gc_main.c` só onde tocam o escopo).
- **Não feito (por instrução):** nada baixado/executado de terceiros, sem LPZ,
  sem escrever no PS5, sem alterar entrega v1–v3 nem a fonte principal.
  Testes rodaram só na VM, loopback, compilados para esta pasta.
- **Aviso de snapshot:** a árvore estava em evolução durante a auditoria
  (coordenador integrando `kbm_luna.*` às 18:30–18:32Z). Linhas citadas são
  da árvore ~18:32Z; `kbm_http.c` e `launcher/` não mudaram desde a v3
  (18:15/18:18Z). Reconfirmar linhas ao integrar.
- **Repros:** `run_repros.sh` (compila `test_repro_seguranca.c` +
  host_server real `kbm_http+kbm_api` com ASan/UBSan, loopback :18099).
  Resultado em 2026-12-28: R1–R3, H1–H8 e o UB de shift **reproduzidos**.
  Patches mínimos propostos (não aplicados) em `patches-propostos.patch`.

## Veredito curto

O token de sessão protege só `/api/test_command` (e `luna_calibrate apply`).
Todo o resto da superfície 8099 — incluindo parar o Hub, ligar input LAN
(teclado/mouse de rede = injeção de input), autostart persistente, importar
perfil gravando em disco, apagar perfil, diag com log e o estado ao vivo das
teclas — está aberto para qualquer dispositivo da LAN, com CORS `*` e sem
validação de Host/Origin. Na prática o token do `/test` é decorativo enquanto
isso não mudar. Somam-se um UB alcançável por GET sem autenticação
(`/api/layer?l=-1`, provado com UBSan), slowloris trivial na thread única e
gates do teste guiado que são históricos (não provam o presente) e aceitam
reports vindos da rede como se fossem USB.

Severidades assumem o modelo declarado: PS5 desbloqueado em rede doméstica,
porta 8099 **não** exposta à internet. Se houver port-forwarding ou rede
pública/compartilhada, S1/S2 viram críticos.

---

## Achados

### S1 — ALTA: mutações e leituras sensíveis sem autenticação na LAN (repro H1/H2)
- **Onde:** `src/kbm_api.c:287-296` (token só em `test_command`),
  `:298-346` (calibrate: token só com `apply`), `:348+` (`autostart`,
  `retake`, `activate`, `stop`, `profile`, `bind`, `capture`, `title`,
  `global`, `layer`, `pointer`, `pause`, `stick`, `delete_profile`,
  `reset`), `kbm_api_import` (POST `/api/import`, grava em
  `profiles_dir`), `src/kbm_http.c:174-180` (`/gearscan?do=start|stop`,
  `/gearscan.bin`, `/api/diag`), `src/kbm_http.c:218` (`INADDR_ANY`).
- **Prova:** H1 ligou `lan_input=1`, `autostart=1`, `retake`, `activate`,
  `pause`, `ds_auto_off=1&game_hooks=0` sem token; H2 leu
  `state/test_state/diag/gearscan` sem token.
- **Cadeia pior:** `GET /api/global?lan_input=1` → WebSocket :8100
  (`src/kbm_netin.c`, sem auth/Origin) → reports entram por `on_report`
  (`src/kbm_bridge.c:2681 net_report`) como teclado/mouse: injeção de
  input no jogo/menu (F6/F8/F12 inclusive) e ainda validam os gates do
  teste guiado (S6). O comentário em `kbm_netin.h:10-11` reconhece o risco
  ("anyone on the network could type into the PS5") e o default é off —
  mas o interruptor está sem chave.
- **Contexto upstream:** o README do PS5-Control-Hub declara "settings page
  has no password: anyone on your home network can change settings"
  (fonte F1). Para o Hub original é decisão documentada; para a LUNA, que
  adicionou token e fluxo de segurança (só desligar o DualSense físico no
  fim), a inconsistência é o problema: README-LUNA diz "comandos sensíveis
  do teste protegidos por token", mas `stop/autostart/import/lan_input`
  são igualmente sensíveis.
- **Correção mínima:** P2 do patch (default-deny: token em toda mutação +
  `diag/gearscan/import`; fail-closed se `test_token` NULL/vazio — hoje
  `if (api->test_token && ...)` em `kbm_api.c:288,305` é fail-open).
  Decisão de produto: ajustes pelo celular viram somente-leitura sem
  token, ou pareamento/PIN curto. Não deixar como está fingindo proteção.

### S2 — ALTA: CSRF/DNS-rebinding a partir de qualquer site (repro H3)
- **Onde:** `src/kbm_http.c:47` (`Access-Control-Allow-Origin: *`,
  `Allow-Methods: GET, POST, OPTIONS`), mutações via GET, nenhum check de
  `Host`/`Origin`/`Referer` em `handle()` (`kbm_http.c:111-189`).
- **Prova:** H3 fez mutação com `Host: evil.example` +
  `Origin: https://evil.example` → 200. Com CORS `*`, JS de outra origem
  também **lê** as respostas (state/diag/test_state) onde o navegador
  permitir acesso à rede privada; rebinding contorna a noção de origem.
  Private Network Access do Chrome mitiga parte do drive-by público→privado,
  mas não é defesa do servidor e não cobre LAN/rebinding/outros browsers.
- **Correção mínima:** P3 (remover CORS — a UI é same-origin —, validar
  Host IP/localhost, Origin same-origin, headers `nosniff`,
  `Referrer-Policy: no-referrer`, `frame-ancestors 'none'`).

### S3 — MÉDIA-ALTA: UB por GET sem auth — shift negativo + overflow de inteiro (repro UBSan)
- **Onde:** `src/kbm_api.c:479` `1 << l` com `l` vindo de
  `get_int` (`:270-277`, `strtol` sem `errno`/faixa, cast `(int)x`).
- **Prova:** `GET /api/layer?l=-1` (perfil com layers) →
  `kbm_api.c:479:50: runtime error: shift exponent -1 is negative`
  (log em `host_server.log`). `l=31/32/100` idem; `sens=4294967297`
  trunca para `1` em vez de rejeitar.
- **Correção mínima:** P1 (faixa em `get_int` + `0<=l<=30`).

### S4 — MÉDIA: thread HTTP única + slowloris = DoS da UI/API (repro H7)
- **Onde:** `src/kbm_http.c:191-206` (accept→handle serial),
  `:112-114` (`SO_RCVTIMEO/SNDTIMEO` 2 s **por recv**, sem deadline
  total), `:90-109` (`gearscan.bin` com send timeout 15 s na mesma
  thread), buffers estáticos `g_body/g_req/g_post/g_diag` (`:27-30`).
- **Prova:** H7: cliente pingando header fez o 2º request esperar 2,0 s;
  pingando 1 byte a cada <2 s, segura a thread por ~4095×1,9 s (headers)
  ou ~32K×1,9 s (body do import). A tela `/test` faz poll a cada 250 ms
  (`web/test.html:217`): um cliente lento congela o teste guiado inteiro.
  O probe do launcher (connect em :8099) ainda sucede via backlog,
  dando falso "Hub rodando" com a API travada.
- **Correção mínima:** P4 (deadline absoluto ~5 s/conexão); estrutural:
  thread por conexão com cap pequeno ou poll não-bloqueante, download
  fora da thread de API.

### S5 — MÉDIA: token em URL, sem expiração/rotação; status errado
- **Onde:** geração boa (`arc4random_buf` 32 bytes → 64 hex,
  `kbm_bridge.c:~2840`), comparação sem early-exit ok
  (`kbm_test.c` `kbm_test_token_equal`, repro R4), **mas**: token vai na
  query de `/test?token=...` (`kbm_bridge.c:2469`) e de cada
  `test_command` (`web/test.html:120-121`) — fica no histórico do
  browser do PS5, na barra de endereço na TV (foto/print vaza), e vale a
  sessão inteira sem rotação/expiração/limite de tentativas (256 bits
  tornam brute-force irrelevante; vazamento é o vetor). Falha retorna
  **400**, não 401/403 (`kbm_api.c:261-268 reply`, repro H4), o que
  confunde cliente e monitoramento. Ponto positivo: o log registra só
  `KBM_TEST_URL` sem token (`kbm_bridge.c:~2471`) e `test_state` não
  inclui o token.
- **Correção mínima:** aceitar token também via header; rotacionar a cada
  abertura do `/test` (F11/app) invalidando o anterior; `Referrer-Policy:
  no-referrer` (P3); 403 para token inválido; não logar query string
  (hoje não loga — manter).

### S6 — MÉDIA: gates do teste são históricos e aceitam rede como USB (repro R3)
- **Onde:** `kbm_test.c:148-158 evaluate` (`keyboard_ok/mouse_ok` só de
  `keys_validated`/flags acumuladas, sem frescor nem presença da
  interface), `kbm_bridge.c:672-681 confirm_physical_off` (só exige
  `prephysical_ok`; `physical_seen` ignorado, sem prova de que o físico
  desligou), `web/test.html:196-198` (auto-confirm se `ENTER` em
  `keys_down` >700 ms após o stage — Enter segurado/stale confirma sem
  aperto novo), `net_report` validando gates (S1), launch
  `kbm_bridge.c:694-738` (destrava o lock, chama `LaunchApp`, religa e
  escreve `launched` mesmo se houve reset/select_title no meio; sem
  idempotência — reload da página re-dispara; qualquer `PPSA#####`
  manual lança, não só GTA).
- **Prova:** R3 validou tudo, avançou o relógio 1 h sem dispositivos e os
  gates seguiram verdes; Enter nunca solto segue `down`.
- **Risco real:** usuário valida, mouse/teclado cai (ou era LAN), tela diz
  "tudo provado, desligue o físico" com prova velha → exatamente o
  cenário que o fluxo queria evitar (ficar sem controle).
- **Correção mínima:** P5 (frescor 30 s + interface presente; borda nova
  de Enter no servidor; origem rede não valida teste USB; launch
  idempotente com revalidação; allowlist GTA ou confirmação extra p/
  title manual).

### S7 — MÉDIA: recuperação USB — race no claim, orçamento resetável, retake travado (repro R1/R2)
- **Onde:** `kbm_bridge.c:286-303 request_recovery` (check
  `g_retake_req` fora do lock, set depois: F8+watchdog+web podem
  consumir 2 tentativas por 1 retake, ou notificar dobrado),
  `kbm_test.c:105` (qualquer report de mouse com botão/dx/dy zera o
  orçamento — R1: 1 clique após o limite libera de novo),
  `kbm_test_reset` (zera orçamento — R2; quem tem token, ou a página,
  contorna o rate-limit), scanner `kbm_bridge.c:~2150` (se workers nunca
  soltarem, `g_retake_req=1` para sempre: scanner não escaneia, F8 vira
  noop, sem timeout/escalação), F8 `kbm_bridge.c:1347`
  (`g_mouse_activity` é histórico da sessão, nunca zera por take:
  mouse que funcionou uma vez e morreu antes da ativação faz F8
  "ativar" em vez de recuperar — usar `g_mouse_since_take`/recente).
  Doc vs código: header promete espaçamento 2/5/10 s, código é 0/2/5.
- **Correção mínima:** P5 (claim dentro do lock; só limpa orçamento com
  mouse provado; reset preserva orçamento; timeout do retake com log +
  notificação; F8 por atividade recente).

### S8 — MÉDIA-BAIXA: parsing HTTP/JSON permissivo (repro H5/H6)
- **Onde:** `kbm_http.c:129` (`sscanf %7s %2047s`: método/target
  truncam em silêncio e roteiam truncados; sem validar versão — H6
  `GET /api/state GARBAGE` → 200), `:140-145` (Content-Length duplicado:
  último vence; `123junk` aceito via `strtol` — H5), headers >4 KiB:
  GET roteia mesmo sem terminador de header; query
  `kbm_api.c:28-44` (máx. 16 params, 1ª ocorrência vence, chave 23/val
  127 truncam, `%00` embute NUL que trunca o valor em C). Import sem
  checar `Content-Type`. Nada disso, sozinho, fura o token (truncamento
  falha fechado), mas é superfície clássica de smuggling/confusão se um
  proxy entrar na frente um dia.
- **JSON:** escape correto de aspas/barra/controle
  (`kbm_config.c:494-503`), mas bytes UTF-8 inválidos de perfil importado
  passam crus (JSON inválido p/ o browser); `reply()` ignora overflow e
  devolve JSON truncado com 200/400; `kbm_json_fmt` trunca em 512 sem
  sinalizar; página gearscan injeta `gst/cls` sem escape HTML
  (`kbm_http.c:69-87`, hoje valores internos — frágil, não explorável).
- **Correção mínima:** P4 (CL estrito/duplicado rejeita, versão válida,
  target truncado rejeita) + overflow de `reply` → 500.

### S9 — MÉDIA-BAIXA: diag/log sensíveis e sem rotação
- **Onde:** `/api/diag` sem auth (S1) entrega config, title IDs, IP,
  `lan_peer`, firmware e **tail de 24 KiB do log**
  (`kbm_bridge.c:565+ api_diag_extra`); a redação nova
  (`kbm_luna_redact_diagnostic`, `kbm_api.c:570`) ajuda no export, não
  no acesso. Log grava tecla do capture pelo nome
  (`kbm_bridge.c:1304`), bytes de amostra do mouse (`:1407`), títulos,
  IDs de DualSense/usuário (gc_main). Positivo: keycodes do teste não
  são logados e o token também não. Log é truncado a cada start
  (`gc_main.c:57-63`: 2ª instância apaga o log da 1ª antes de falhar no
  bind) e cresce sem rotação durante a sessão.
- **Correção mínima:** diag atrás de token (P2); não logar nome da tecla
  capturada (ou só com diag); rotação/teto do log; 2ª instância não
  truncar antes de provar que é a dona da porta.

### S10 — BAIXA: concorrência `volatile` e locks longos
- Flags/contadores compartilhados são `volatile` (não atômicos C11:
  data race formal, na prática x86-64 ok) — `g_retake_req`,
  `g_mouse_activity`, `g_win_*`, `g_take_count/g_mouse_hint_done` sem
  lock entre workers; `f12_toggle_on()/lang_en()` leem `g_cfg` fora do
  lock em alguns caminhos; `save_config` limpa `dirty` antes de gravar
  e usa o mesmo `.tmp` se shutdown e watcher salvam juntos;
  `kbm_api_import/delete_profile` fazem IO+fsync **com `g_lock` preso**
  (trava `on_report`/input), `state_json` monta 48 KiB sob lock;
  `api_test_command reset` chama `test_snapshot_locked(&g_test)` sobre o
  próprio estado (campos de snapshot vazam p/ o estado guardado);
  shutdown espera workers só 3 s e segue com threads detached vivas.
- **Correção mínima:** `_Atomic` nas flags quentes; IO fora do lock
  (snapshot → solta → grava); `dirty` só limpa após rename ok.

### S11 — BAIXA: launcher confia em qualquer listener e pode travar
- **Onde:** `launcher/src/main.c:89-121`: connect em :8099 sucesso =
  "Hub rodando" (qualquer serviço serve; sem Hub, ninguém mata o
  launcher nem abre o browser → tela presa até PS). `connect_local` e
  `send_all` sem timeout (connect/send podem bloquear p/ sempre).
  Duplo clique/autostart+ícone: dois launchers sondam antes do bind e
  enviam o ELF duas vezes ao elfldr (o perdedor morre no bind — ok, mas
  trunca o log, S9). `read_elf` rejeita ELF de exatamente 4 MiB
  (`total >= MAX_ELF`) e não distingue truncado; sem hash do ELF em
  `/app0` (confiança local do pacote — aceitável, registrar).
  Positivo: bounds do notify/ELF corretos, só loopback, espera de 20 s
  com aviso (issue #10 upstream).
- **Correção mínima:** P6 (timeouts + probe HTTP de verdade + `> MAX`).

### Pontos sólidos (manter)
Token 256-bit de `arc4random_buf`, comparação constante-ish, `test_state`
sem token, keystrokes do teste só em memória, `PPSA#####` validado,
`POST` com teto 32 KiB, profile id `[a-z0-9_]` (sem path traversal no
import/delete), `snprintf` pervasivo (sem strcpy/sprintf no escopo),
bits de tecla com código `uint8_t` seguros, single-instance via bind,
launch automático atrás de flag desligada com fallback manual visível,
framegen desligado/não integrado, recuperação com teto (quando não
resetada, S7), F8 não é mais noop no mouse silencioso.

---

## Fontes primárias (pesquisa 2026-12-28; sem baixar/executar binários)

- **F1. PS5-Control-Hub (upstream)** — https://github.com/coru182/PS5-Control-Hub
  (commit `a6ee102c329d8ca1fc75ba22fa03cac59e5b2b42` na consulta;
  criado 2026-11-01). README: desenvolvido em 11.60, testers 5.02/10.60,
  **14.00–14.42 suportado desde v0.28, não testado**; settings sem senha
  por decisão ("anyone on your home network can change settings");
  LAN play 🧪 (não testado em console). Bate com o estado declarado da
  LUNA (fw14.23 não testado).
- **F2. Issue upstream #9** — https://github.com/coru182/PS5-Control-Hub/issues/9
  (2026-12-25, aberta): mouse composto oscila 16-bit/boot, F8/F9 não
  corrigem — contexto p/ S6/S7 (gates/recuperação não podem assumir
  report = saúde).
- **F3. Ghostcontrol (base VDA)** — https://github.com/srbraboo/Ghostcontrol-PS5-USB-Controller-Patcher
  (criado 2026-06-08; citado pelo Hub como origem do DualSense virtual;
  deploy via elfldr :9021). A cópia local em
  `Ghostcontrol-PS5-USB-Controller-Patcher/payload/` é idêntica a `src/`
  nos arquivos do escopo (conferido com `diff -q` em kbm_bridge.c) —
  risco de drift se um lado for corrigido sem o outro
  (`tools/apply_to_ghostcontrol.py` é o caminho de sincronização).
- **F4. ps5-payload-sdk** — https://github.com/ps5-payload-dev/sdk
  (loaders conhecidos: elfldr/websrv etc.; sample `browser` usa
  `sceSystemServiceLaunchWebBrowser(uri, NULL)` após
  `sceUserServiceInitialize` — mesmo padrão do bridge, com a ressalva de
  que aqui quem inicializa é o gc_main). Cópia local `.sdk/samples/browser/main.c`
  confere. Não há sample local de `launch_app`; a assinatura
  `sceSystemServiceLaunchApp(title, argv, param)` segue não provada no
  14.23 — manter atrás de flag (como está).
- **F5. ShadowMountPlus** — https://github.com/drakmor/ShadowMountPlus
  (criado 2026-02-13; scan de `/data/homebrew/`, payload via :9021).
  Fork 14.23 citado só como existência:
  https://github.com/Fenix46/ShadowMountPlus-14.23 (2026-12-22) — não
  auditado, não baixar daqui sem decisão do Miguel.

## Ordem sugerida de integração (coordenador)
1. P1 (UB) + P2/P3 (auth/CORS/Host) — antes de qualquer teste no console
   com a rede da casa "de verdade".
2. P5 (gates frescos/origem/recovery) — antes de confiar no fluxo
   "desligue o físico".
3. P4 (deadline HTTP) + P6 (launcher) + S9/S10 conforme sobrar fôlego.
4. Re-rodar `run_repros.sh` invertendo as asserções corrigidas e os
   testes host existentes (`tests/test_http.py` vai precisar de token
   nas mutações — atualizar junto, não afrouxar o servidor p/ o teste).

## Arquivos desta revisão (só aqui)
- `RELATORIO-SEGURANCA.md` (este arquivo)
- `patches-propostos.patch` (P1–P6, não aplicados)
- `test_repro_seguranca.c`, `repro_http.py`, `run_repros.sh`, `host_server.log`
