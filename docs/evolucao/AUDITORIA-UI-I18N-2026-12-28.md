# LUNA KBM VI — Auditoria de UI / UX / i18n (2026-12-28)

Auditoria **somente leitura** de `web/test.html`, `web/index.html`, `web/play.html` e APIs
relacionadas (`src/kbm_api.c`, `src/kbm_http.c`, `src/kbm_config.c/.h`, `src/kbm_test.c`,
`src/kbm_bridge.c`, `data/i18n/en.json`, `tools/embed_web.py`, `tests/test_ui.js`).
Nenhum código foi editado, nenhum binário foi baixado/executado, nada foi escrito no PS5.

**Limitação de evidência visual:** não há Chromium/Playwright instalado nesta VM
(`which chromium/google-chrome` vazio, sem `node_modules`, sem `~/.cache/ms-playwright`) e a
instrução proíbe instalar/executar binários. Portanto **não houve screenshot/renderização**;
os riscos de layout abaixo são derivados de análise estática (medidas mínimas calculadas do
CSS) e estão marcados como “a confirmar em render”. O QA da §9 fecha essa lacuna.

---

## 1. Veredito executivo

| Pedido do Miguel | Estado hoje | Nota |
|---|---|---|
| Tela plug-and-play com passos numerados | Existe em `/test`: instrução gigante + checklist 1–6 + teste visual teclado/mouse | ✅ base boa |
| Status dos dispositivos | Checklist + tabela USB (VID:PID, iface, ep) + saúde (Hz/gaps) | ✅, mas técnico demais p/ 1ª tela |
| Botão “iniciar” único e óbvio | **Não existe.** Há 8 botões equivalentes no rodapé da página, depois de calibração e mapa de prompts | ❌ P0 |
| Identidade silhueta neon | Arte 192×192 embutida em `/test` **sem nenhum CSS** (`.brand`/`#lunaArt` não têm regra); `/index` não tem arte nenhuma; 3 paletas diferentes (`test`/`index`/`play`) | ❌ P1 |
| TV-first | `/test` sim (fonte 18–68px). `/index` não: base 15px, textos 12–13px, `zoom:1.4` só ≥1500px de viewport | ⚠️ P0/P1 |
| Foco teclado/controle | `/test` tem `:focus-visible` forte; `/index` tem **zero** regras de foco. Sem navegação espacial, sem foco inicial, re-render pode derrubar o foco | ❌ P0 |
| Acessibilidade/contraste | Contraste majoritariamente bom (medido na §6); status não depende só de cor; faltam `aria-live` no toast, `aria-pressed`, reduced-motion | ⚠️ P1 |
| Idiomas pt-BR/en/es/ru | `index`: pt/es/en (204 chaves cada). **`test`: 100% pt-BR hardcoded. `ru`: inexistente em tudo** | ❌ P0 |
| fr/de/it/ja/zh | Inexistentes; arquitetura atual **quebra** se só adicionar a tradução (ver §4.3) | ❌ |
| Seletor visível | Só em `/index`, enterrado na seção “Geral” no fim de uma página longa; `/test` não tem seletor | ❌ P0 |
| Persistência | Boa: `lang=` no `config.ini` via `/api/global`. Mas valor desconhecido (ex.: `ru`) vira `auto` silenciosamente | ⚠️ |
| Detecção inicial/fallback | **Quebrada para pt** (e qualquer língua ≠ es): sistema PS5 em português cai em inglês (ver §4.2) | ❌ P0 |
| Tradução de erros/status/calibração/remapeamento | Erros da API vêm crus em pt/en/es misturados, sem `error_code` genérico; labels de ação dos perfis só existem em es (base) + en | ❌ P0 |

**Resumo:** a tela guiada (`/test`) é o ativo mais forte do produto e já entrega o espírito
plug-and-play; o que falta é (a) um CTA primário único, (b) i18n de verdade atravessando
`test` + API + notificações, (c) `/index` virar TV-first com foco visível, e (d) uma
identidade visual única. Nada disso exige reescrever o motor — é trabalho de camada web +
enum de idioma + códigos de erro.

---

## 2. O que já está bom (não regredir)

- **`/test` guiado**: instrução principal em `clamp(34px,4.4vw,68px)`, `aria-live="polite"`,
  checklist numerado 1–6 com ✓/!/× (não depende só de cor), teclado visual com tecla
  “próxima” destacada (`.key.next`), mouse visual com LMB/RMB/roda/direções, gates reais
  vindos de `/api/test_state` (stage/error_code/gates/health/devices).
- **Segurança de sessão na UI**: badge “somente leitura” sem token; botões desabilitados sem
  token; diagnóstico exportado sem token.
- **`/index` i18n parcial sólida**: `STR` com **204 chaves em cada um de es/pt/en** (paridade
  verificada por script), `data-i18n`/`data-i18n-html`, `KEYNAMES`/`OUTNAMES` por idioma,
  `document.documentElement.lang` atualizado, botões de idioma (melhor que `<select>` no
  navegador do PS5 — decisão correta, manter).
- **Persistência**: idioma salvo em `config.ini` (`kbm_config.c:471`), relido no boot
  (`kbm_config.c:425`), exposto em `/api/state` (`config.lang`, `runtime.sys_lang/lang`).
- **Anti-perda-de-clique no PS5**: `setHTML` só reescreve se mudou, `freezeUntil` durante
  picker de `<select>`, guarda `editing`/`busy` nos sliders (`index.html:571-579, 809`).
  Qualquer redesign precisa preservar isso.
- **Embed offline**: `tools/embed_web.py` embute os 3 HTML no ELF; zero dependência externa —
  correto para o PS5. O plano de i18n da §8 respeita isso (geração em build, sem fetch).
- **Contraste** da maioria dos pares ≥ 4.5:1 (tabela na §6).

---

## 3. Achados de UX (priorizados)

### P0 — bloqueiam o “amigável plug-and-play TV-first”

1. **Sem botão primário “Iniciar/Continuar”.** Os controles (`test.html`, bloco `.controls`)
   ficam **depois** de calibração + mapa de prompts: Recuperar USB, Ativar virtual,
   Já desliguei—abrir GTA, Abrir GTA VI, Frame generation, Reiniciar teste, Exportar
   diagnóstico, Ajustes — todos com peso visual parecido. Na TV, o usuário rola a página
   inteira para achar a ação do passo atual. Correção: **um CTA primário orientado pelo
   `stage`** (“Iniciar”, “Continuar: testar o mouse”, “Já desliguei — abrir GTA”), fixo
   (sticky) logo abaixo da instrução, com foco inicial nele; ações secundárias em
   “Mais opções” (`<details>` ou fileira menor). Frame generation desligado/não integrado
   **não deve ser botão clicável** na tela principal — vira linha de status.
2. **`/index` não é TV-first.** Base 15px, `.muted`/h2 12–13px, botões `small` com padding
   5–9px (alvo ≈28px de altura), coluna única de 920px com ~10 seções empilhadas (status,
   volante, referência, jogo, perfil, compartilhar, binds, geral, títulos, ajuda). O
   `zoom:1.4` só entra em viewport ≥1500px — num navegador de PS5 em 1080p o viewport CSS
   pode ficar abaixo disso e a tela sai pequena no sofá. Correção: escala tipográfica
   TV-first por padrão (base ≥18px, secundário ≥15px), navegação por abas/seções com
   âncoras grandes (Status · Sensibilidade · Teclas · Geral/Idioma · Ajuda), alvos ≥44px.
3. **Foco invisível em `/index`.** Zero `:focus-visible` (contra 3 em `/test`). Quem navega
   de controle/teclado não sabe onde está. Correção: anel de foco grosso (≥3px, offset,
   cor de alto contraste) em `button/select/input/a/summary`, igual ao padrão de `/test`.
4. **Re-render derruba foco.** `renderConfig()` reescreve `innerHTML` de `#binds`, `#plist`,
   `#langRow`, `#params` a cada mudança de config (poll de 1s); `/test` reescreve
   `#checklist` e `#devices` a cada poll de 250ms. As guardas atuais protegem clique e
   `<select>`, mas não o foco de teclado/controle: após trocar o idioma, por exemplo, o
   botão focado é destruído e o foco volta ao `<body>`. Correção: preservar/restaurar foco
   por `id`/`data-*` após render; em `/test`, só reescrever checklist/devices se o HTML
   mudou (reusar o truque `setHTML` do index) e não chamar `notice()` a cada frame com a
   mesma `launch_message`.
5. **Seletor de idioma invisível na prática.** Fica no fim de `/index` e não existe em
   `/test` — justamente a primeira tela que o usuário vê. Correção: seletor no **cabeçalho
   das duas telas** (botões com nome nativo: Português (BR) · English · Español · Русский…),
   `aria-pressed`, persistindo via `/api/global?lang=`.

### P1 — refinamento e identidade

6. **Identidade fragmentada.** `/test`: arte JPEG 192×192 (8,6 KB em base64) sem CSS —
   renderiza no tamanho natural, acima do `<h1>`, sem alinhamento com o título; alt fixo em
   pt. `/index`: sem arte, subtítulo hardcoded em pt (“Teclado & Mouse para GTA VI · base
   PS5-Control-Hub”) mesmo em en/es, `<title>` fixo “LUNA KBM VI — Ajustes”. `/play`: outra
   paleta e outro nome (“PS5 Control Hub”). Correção: tokens únicos (fundo, painel, neon
   primário/secundário, ok/atenção/erro), silhueta como marca no cabeçalho das 3 telas com
   tamanho responsivo (`clamp`), título/subtítulo via i18n, `alt=""` decorativo ou traduzido.
   Orçamento: a arte atual já custa ~11,6 mil caracteres de base64 só em `/test`; reusar a
   mesma arte nas 3 telas triplica esse custo no ELF — preferir **SVG inline da silhueta**
   (poucos KB, escala perfeita na TV, tingível com os tokens) e aposentar o JPEG.
7. **Densidade técnica na 1ª tela.** Tabela de dispositivos (path/VID:PID/iface/ep),
   reports aceitos/rejeitados, gaps, rc hexadecimal disputam atenção com o passo atual.
   Correção: manter status amigável (teclado ✓ · mouse ✓ · virtual ✓) na superfície e mover
   o detalhe para “Detalhes técnicos” recolhido — sem remover nada do diagnóstico.
8. **Calibração e prompts competem com o fluxo.** São úteis, mas vêm antes dos botões de
   ação. Correção: ordem da página = instrução → CTA → checklist/dispositivos → teste visual
   → (calibração, prompts, técnicos) recolhidos ou após o passo 6.
9. **Sensibilidade/remapeamento escondidos.** Em `/index`, sliders de sens/ADS/Y/curva e a
   tabela de binds (2 chips + 2 botões Capturar + 2 `<select>` por ação) são poderosos, mas
   pesados para controle: dezenas de paradas de foco por perfil. Correção: agrupar binds por
   contexto (já há layers), busca/filtro de ação, e atalho “Sensibilidade” como seção própria
   com presets (Lento/Normal/Rápido + valor). Manter captura por tecla física como caminho
   principal (já é o melhor fluxo).
10. **Estados vazios/erro pouco acionáveis em `/index`.** Offline é uma faixa genérica;
    erros da API aparecem crus no toast (ver §4.4). Correção: cada erro com “o que fazer
    agora” (1 frase) + código pequeno para suporte.

### P2 — polimento

11. `confirm()` nativo para reset/stop/delete (feio na TV, texto ok via i18n) → diálogo
    próprio grande, focável, com Cancelar como foco inicial.
12. Toast sem `aria-live`, some em 2,6s (curto para ler na TV) → `role="status"`, ≥5s,
    pausa ao focar/hover.
13. Sem `prefers-reduced-motion` (animação `pulse` na captura, transições) nem
    `forced-colors`. Adicionar media queries.
14. Rodapé de `/test` mistura atalhos e aviso de rede; virar barra de atalhos consistente
    nas duas telas (F6/F8/F11/Esc) com `<kbd>` traduzível só no rótulo.

---

## 4. Achados de i18n (o núcleo do pedido)

### 4.1 `/test` é 100% pt-BR hardcoded — P0
Nenhuma chave, nenhum seletor, nenhuma leitura de idioma: título, subtítulo, checklist,
instruções por stage (`instructionFor`), botões, calibração, mapa de prompts, rodapé e até
o `alt` da arte estão fixos em português. Pior: `/api/test_state` **nem expõe o idioma**
(sem `lang`/`sys_lang` no JSON de `kbm_api_test_state_json`), então a tela não tem como
saber a preferência salva. Um usuário en/es/ru que configurou o idioma em `/index` volta
para pt na tela principal.

### 4.2 Detecção inicial quebrada para pt (e tudo ≠ es) — P0
`kbm_lang_from_system()` (`kbm_config.c:139-143`) só conhece espanhol (ids SCE 3 e 20);
**qualquer outro id válido vira `KBM_LANG_EN`**. Consequências:
- PS5 em português + `lang=auto` ⇒ interface em **inglês** (o pt só aparece se o usuário
  achar o seletor no fim de `/index` e clicar).
- O fallback por `navigator.language` em `pickLang()` (`index.html:532-539`) é praticamente
  inalcançável no console, porque `sys_lang` quase nunca vem vazio — só quando
  `sceSystemServiceParamGetInt` falha.
- O log do bridge ainda diz “unknown, using English” para um idioma que ele nem tentou mapear
  (`kbm_bridge.c:3207`).
- Os testes atuais **consagram o bug**: `tests/test_kbm.c:292` afirma que ids 1 e 18 viram EN
  (sem documentar que língua o 18 é), e `tests/host_server.c:179` só simula es/en/none.

Correção: tabela completa id SCE → locale para todos os idiomas suportados. **Os ids não
estão no repositório** (busca em `src/`, `.sdk/`, `.sdk-launcher/` não achou a enum) — é
preciso confirmar na documentação/SDK do PS5 antes de codificar; não chutar. Enquanto isso,
tratar id desconhecido como `AUTO` (não EN) para o fallback do navegador funcionar, e
registrar o id bruto no diagnóstico para mapear com dados reais.

### 4.3 Adicionar idioma hoje quebra a tela — P0 (arquitetura)
- `t()` cai para **espanhol** se a chave falta (`STR[L] || STR.es || k`, `index.html:524`) —
  fallback errado para um produto cuja língua-mãe agora é pt-BR; o fallback deve ser en
  (língua franca) com pt-BR como fonte, e chave faltante deve falhar no build, não na TV.
- `kn()`/`on()` acessam `KEYNAMES[L][k]`/`OUTNAMES[L][x]` sem guarda: um locale novo sem
  essas tabelas **lança TypeError e mata o render**. Idem `pnameOf`/`alabel`/`tips`, que só
  distinguem en vs. resto — ou seja, **em pt o usuário já vê nomes de perfil, labels de ação
  e dicas em espanhol** (a base `data/profiles/*.json` é espanhola; só existe
  `data/i18n/en.json`, com 706 labels + 7 nomes). Traduzir o “chrome” sem os labels deixa o
  remapeamento — justamente onde o usuário lê mais — na língua errada.
- Backend só aceita `es|en|pt`; qualquer outro valor em `/api/global?lang=` ou no
  `config.ini` vira `auto` **sem erro** (`kbm_api.c:520`, `kbm_config.c:425`). Um `lang=ru`
  futuro, num build antigo, some silenciosamente.
- Notificações do console: `kbm_tr(es,en)` / `NOTIFY2` (`kbm_bridge.c:272-276`) — pt já
  recebe notificação em espanhol; ru/fr/etc. idem.

### 4.4 Erros da API não são traduzíveis — P0
A resposta genérica é `{ok, message|error}` com **texto pronto misturando línguas**:
pt em `test_command`/calibração (“token de sessão inválido…”, “calibração inválida…”),
en em profile/bind/title/layer/export (“unknown profile”, “invalid title id or target”…),
e as mensagens de stage/launch nascem em pt dentro de `kbm_test.c`/`kbm_bridge.c`
(`message`, `launch_message`). A UI só exibe o texto cru. Correção: API passa a devolver
**`code` estável + `params`** (e mantém `message` pt como fallback de compatibilidade);
a UI traduz `err.<code>`/`msg.<code>`. Os `error_code` de stage já existem e são bons —
é só a UI mapear cada um para instrução traduzida em vez de exibir `s.message`.

### 4.5 `/play` fora do sistema — P1
Só en/es por `navigator.language` (pt/ru ⇒ en), sem seletor nem persistência, marca antiga.
Entra no mesmo pacote i18n (são só ~7 chaves).

### 4.6 Formatação
Números usam concatenação manual (`age_ms + " ms"`, `toFixed(1)` com ponto). Para ru/de/fr
o separador decimal é vírgula; usar `Intl.NumberFormat(locale)` nos valores exibidos
(cm/360, ms, Hz) e `Intl.ListFormat` onde houver listas. Pluralização: hoje há
`dispositivo(s)`/`controle(s)` hardcoded — com chaves próprias usando categorias CLDR
(ru tem 3 formas: 1/2–4/5+; ja/zh 1 forma). Não concatenar frases por pedaços
(`"Aperte " + tecla + "."` quebra em ja/zh/ru) — sempre template com `{key}`.

---

## 5. Idiomas: recomendação por onda

| Idioma | Custo/risco | Onda |
|---|---|---|
| pt-BR (fonte), en, es | Já existem em `/index`; falta `/test` + API + labels pt | **1 (obrigatória)** |
| ru | Cirílico em `system-ui` é seguro; plural 3 formas; texto +15–25% | **1 (obrigatória)** |
| fr, de, it | Latim, mesmo pipeline; de/fr +25–40% de comprimento (pior caso de overflow); decimal com vírgula | **2** — entram juntos se houver revisão nativa; senão de por último |
| ja, zh (Hans) | Sem espaços (quebra de linha diferente), fonte CJK do navegador do PS5 **não verificada**, nomes de tecla/prompt precisam de convenção própria, texto mais curto mas glifos maiores | **3** — arquitetura pronta na onda 1, publicação após QA de fonte no console real |

Regra de ouro: **nenhum idioma entra “pela metade”**. Se um locale não tem 100% das chaves
do chrome + erros + passos, ele não aparece no seletor (fallback en é para chave faltante
em desenvolvimento, não para usuário). Labels de ação dos perfis (706) podem ficar em en
numa primeira entrega de ru/fr/de/it/ja/zh **desde que** a tela avise isso na língua do
usuário (`binds.labels_in_english`) — mas pt precisa dos labels traduzidos, é a língua do
dono do produto.

Tamanho: cada locale do chrome ≈ 204 chaves atuais + ~150 novas (§7) ≈ 12–18 KB de texto.
Como o HTTP atual não comprime (sem gzip em `kbm_http.c`) e cada HTML é embutido no ELF,
9 locales nas duas telas ≈ +200–300 KB no binário se duplicados ingenuamente. Mitigação no
plano (§8): gerar por página só o subconjunto usado e/ou servir um único
`/i18n.js` embutido e cacheável (`Cache-Control` hoje é `no-store` para tudo).

---

## 6. Acessibilidade e contraste (medido estaticamente)

Contraste calculado (WCAG, luminância relativa) dos pares principais:

| Par | Razão | Avaliação |
|---|---|---|
| index texto `#e8edf5` / painel `#151a23` | 14,8:1 | ✅ |
| index dim `#8d99ad` / painel | 6,1:1 | ✅ AA (mas 12–13px na TV continua pequeno) |
| index branco / botão `#2a6fe0` | 4,7:1 | ✅ AA |
| test muted `#a9b8ca` / painel | 8,7:1 | ✅ |
| test branco / botão azul `#2563eb` | 5,2:1 | ✅ |
| test branco / botão verde `#16a34a` | **3,3:1** | ⚠️ só passa como texto grande (23px bold); escurecer o verde ou usar texto escuro |
| test código `#93c5fd` / instrução | 7,1:1 | ✅ |

Outros pontos: status usa ícone+cor (bom); tecla validada usa ✓ além da cor (bom);
`button:disabled{opacity:.42}` deixa o CTA principal quase ilegível justamente quando o
usuário procura “o que falta” — preferir estilo desabilitado com contraste ≥3:1 + texto do
motivo (“Falta testar o mouse”) em vez de só apagar. Faltam: `aria-pressed` no seletor de
idioma e toggles, `aria-live` no toast e no resultado da calibração, alternativa textual
para teclado/mouse visuais (`role="img"` + `aria-label` resumindo estado, ou lista sr-only),
`aria-valuetext` nos sliders, foco inicial no CTA, ordem de tabulação = ordem visual,
`prefers-reduced-motion`, alvo mínimo 44px (index) / 56px (test, TV).

---

## 7. Chaves de tradução necessárias

Convenção: `area.nome`, templates com `{param}`, sem concatenação. As 204 chaves atuais de
`/index` são reaproveitadas (renomear é opcional; se renomear, fazer com mapa de migração).
Novas chaves mínimas (~150):

**Comum / seletor / identidade**
`app.title`, `app.subtitle`, `app.tagline`, `lang.label`, `lang.auto`, `lang.auto_hint`,
`lang.changed`, `nav.status`, `nav.sensitivity`, `nav.keys`, `nav.general`, `nav.help`,
`nav.back_to_test`, `nav.settings`, `common.on`, `common.off`, `common.yes`, `common.no`,
`common.cancel`, `common.close`, `common.more_options`, `common.technical_details`,
`common.loading`, `common.retry`, `common.saved`, `common.error_code` (“Código: {code}”)

**Plug-and-play (`/test`)**
`test.title`, `test.subtitle`, `test.session_token`, `test.session_readonly`,
`test.cta_start`, `test.cta_continue` (“Continuar: {step}”), `test.cta_confirm_off`,
`test.cta_launch`, `test.cta_launch_again`, `test.cta_launching`, `test.cta_confirming`,
`test.cta_blocked` (“Falta: {reason}”), `test.step.1`…`test.step.6` (+ `test.step.done`),
`test.check.luna`, `test.check.usb`, `test.check.keyboard`, `test.check.mouse`,
`test.check.virtual`, `test.check.physical_off`, `test.check.launch`, `test.check.framegen`,
`test.devices_connected` (plural), `test.waiting_devices`, `test.signal_recent`,
`test.signal_stale`, `test.physical_on_count` (plural), `test.physical_none`,
`test.physical_confirm_enter`, `test.launch_auto`, `test.launch_manual`,
`test.launch_running` (“rodando: {title}”), `test.launch_attempt` (“tentativa {n}/{max}”),
`test.title_id_label`, `test.title_id_other`, `test.auto_launch_on`, `test.framegen_off`,
`test.keyboard`, `test.mouse`, `test.devices_title`, `test.devices_none`,
`test.col_usb`, `test.col_vidpid`, `test.col_keyboard`, `test.col_mouse`,
`test.col_interfaces`, `test.iface_ep`, `test.iface_total` (plural),
`test.stats_reports` (“aceitos {ok} · rejeitados {bad} · último há {age}”),
`test.stats_move`, `test.stats_wheel_optional`, `test.stats_recovery`,
`test.recovery_wait` (“aguarde {s} s”), `test.health_line`, `test.health_stuck_warn`,
`test.health_stuck_ok`, `test.health_releases` (plural),
`test.btn_recover`, `test.btn_activate`, `test.btn_reset`, `test.btn_diag`,
`test.btn_settings`, `test.notice_no_token`, `test.notice_hub_down`,
`test.notice_hub_down_hint`, `test.footer_shortcuts`, `test.footer_lan_warning`,
`test.diag_none`, `test.key_space` (+ nomes de tecla via `KEYNAMES` por locale)

**Instruções por stage/erro** (1 chave por `error_code` existente + stages)
`instr.hub`, `instr.connect`, `instr.press_key` (“Aperte {key}.”), `instr.keyboard_almost`,
`instr.mouse_move_x`, `instr.mouse_move_y`, `instr.mouse_lmb`, `instr.mouse_rmb`,
`instr.virtual_paused`, `instr.virtual_wait`, `instr.physical_off_now`,
`instr.ready`, `instr.launching`, `instr.confirming`, `instr.blocked`,
`instr.manual_fallback`, `instr.launched`, e `err.HUB_NOT_READY`,
`err.USB_RECEIVER_NOT_CAPTURED`, `err.NO_KEYBOARD_INTERFACE`,
`err.KEYBOARD_REPORTS_REJECTED`, `err.KEYBOARD_TEST_PENDING`, `err.NO_MOUSE_INTERFACE`,
`err.MOUSE_REPORTS_REJECTED`, `err.MOUSE_SILENT_ENDPOINT`, `err.MOUSE_MOVEMENT_PENDING`,
`err.MOUSE_CLICKS_PENDING`, `err.VIRTUAL_PAD_NOT_ACTIVE`,
`err.PHYSICAL_DUALSENSE_STILL_ON`, `err.PHYSICAL_DUALSENSE_CONFIRMATION_PENDING`,
`err.INPUT_STATE_STALE`, `err.TITLE_ID_INVALID`, `err.OTHER_TITLE_RUNNING`,
`err.LAUNCH_AUTO_DISABLED`, `err.LAUNCH_GATES_INCOMPLETE`,
`err.LAUNCH_SYMBOL_UNAVAILABLE`, `err.LAUNCH_NOT_CONFIRMED`,
`err.LAUNCH_ATTEMPTS_EXHAUSTED`, `err.LAUNCH_MANUAL_FALLBACK`,
`err.HUB_HTTP_UNREACHABLE`, `msg.launch_already_open`, `msg.launch_opening`,
`msg.launch_requested`, `msg.launch_busy_retry`, `msg.launch_refused_retry`,
`msg.launch_refused_wait`, `msg.launch_confirmed`, `msg.physical_back_on`

**Calibração**
`calib.title`, `calib.help`, `calib.profile`, `calib.dpi`, `calib.measured_cm`,
`calib.measured_deg`, `calib.desired_cm360`, `calib.calc`, `calib.apply`,
`calib.calculating`, `calib.result_applied`, `calib.result_recommended`,
`calib.result_detail` (sens/ADS/Y/cm360/counts), `calib.clamped`, `calib.failed`,
`err.CALIBRATION_INVALID`, `err.UNKNOWN_PROFILE`

**Prompts do GTA**
`prompts.title`, `prompts.help`, `prompts.vehicle`, `prompts.jump_confirm`,
`prompts.reload`, `prompts.back_crouch`, `prompts.aim`, `prompts.shoot`,
`prompts.cover_weapon`, `prompts.interact`, `prompts.menu_help`, `prompts.key_space_enter`,
`prompts.key_rmb`, `prompts.key_lmb`, `prompts.key_wheel`

**API genérica / ajustes**
`err.TOKEN_INVALID`, `err.ACTION_MISSING`, `err.TEST_UNAVAILABLE`,
`err.INVALID_TITLE_OR_TARGET`, `err.NO_VEHICLE_MODE`, `err.NO_SUCH_MODE`,
`err.NOT_CUSTOM_PROFILE`, `err.TOO_LARGE`, `err.UNKNOWN_ENDPOINT`,
`err.IMPORT_INVALID` (+ detalhe), `msg.import_saved_warn`, `binds.labels_in_english`,
`settings.subtitle`, `aria.lang_selector`, `aria.slider_value`, `aria.keyboard_state`,
`aria.mouse_state`, `aria.status_dot`

**`/play`** — reaproveitar: `play.intro`, `play.go`, `play.again`, `play.keys`,
`play.connecting`, `play.ok`, `play.off`

**Notificações do console** — as mesmas `msg.*`/`instr.*` servem; o bridge precisa da
tabela no lado C (gerada da mesma fonte, §8) ou de enviar só `code` para a UI.

---

## 8. Plano implementável

**Fase 0 — fundação i18n (sem mudar visual)**
1. Fonte única: `data/i18n/<locale>.json` (pt-BR fonte; en/es/ru; depois fr/de/it/ja/zh),
   incluindo chrome + erros + `KEYNAMES`/`OUTNAMES`. `tools/gen_i18n.py` gera
   `web/i18n.gen.js` (e, se notificações forem traduzidas no C, uma tabela C equivalente);
   `embed_web.py` injeta no HTML ou serve `/i18n.js` embutido com cache. Build **falha**
   se faltar chave em qualquer locale publicado ou sobrar placeholder divergente.
2. Runtime: `t(key, params)` com fallback `locale → en → chave`, plural via
   `Intl.PluralRules`, números via `Intl.NumberFormat`. Guardas em `kn()/on()/pnameOf()`.
3. Backend: enum `KBM_LANG_RU/FR/DE/IT/JA/ZH`; `kbm_lang_code/from_system` com tabela SCE
   **confirmada**; desconhecido ⇒ `AUTO`; `/api/global?lang=` inválido ⇒ erro
   `err.INVALID_LANG` (não `auto` silencioso); `/api/test_state` passa a expor
   `lang` + `sys_lang`; respostas de comando ganham `code`+`params` (manter `message`).
4. Labels de perfil: gerar `label_pt` (e depois demais locales) a partir de
   `data/i18n/*.json` no `gen_builtin.py`, do mesmo jeito que `label_en` hoje; UI escolhe
   por locale com fallback en e aviso `binds.labels_in_english` quando aplicável.

**Fase 1 — `/test` multilíngue + CTA (o coração do pedido)**
5. Seletor no cabeçalho, detecção `config → sistema → navigator → en`, persistência igual
   ao index; `document.lang` correto (`pt-BR`, `ru`, …); título/alt traduzidos.
6. CTA primário por stage + foco inicial + sticky; secundárias recolhidas; framegen vira
   status; técnicos/calibração/prompts abaixo do fluxo principal.
7. Instrução/mensagem derivadas de `stage`+`error_code` via chaves `instr.*`/`err.*`
   (parar de exibir `s.message` cru; manter código visível pequeno p/ suporte).
8. Render econômico: `setHTML` no checklist/devices, `notice` só quando muda, preservar foco.

**Fase 2 — `/index` TV-first**
9. Tokens visuais únicos + silhueta SVG; escala TV (base 18px, alvos ≥44px), abas de seção,
   seletor de idioma no cabeçalho, `:focus-visible` global, preservação de foco no render,
   diálogo próprio no lugar de `confirm()`, toast acessível.
10. Sensibilidade como seção própria com presets; binds com filtro e agrupamento por
    contexto; reduzir paradas de foco (select de tecla só ao expandir a linha).

**Fase 3 — ondas de idioma e `/play`**
11. fr/de/it com revisão nativa; ja/zh após validar fonte/quebra de linha no navegador do
    PS5 real. `/play` no mesmo sistema, com a marca LUNA.

Critérios de aceite por fase: paridade de chaves no build; nenhum texto hardcoded novo
(lint simples: grep de strings fora do catálogo nas telas); troca de idioma sem reload e
sem perder foco; persistência após reiniciar o payload; erro da API exibido traduzido com
código; screenshot QA da §9 verde.

---

## 9. Riscos de overflow (análise estática — confirmar em render)

1. **`/test` teclado estoura em larguras médias e no mobile.** Linha inferior mínima:
   Shift 150 + Espaço 360 + 4×72 + gaps ≈ **848px**; com padding/borda do card, a coluna
   central precisa de ≈896px. Grade fixa 340+1fr+360 com gaps e padding `4vw` ⇒ só fecha
   sem overflow perto de **1920px**. Em 1366/1440/1600 a fileira (flex sem wrap, teclas com
   `min-width`) tende a empurrar a página / cortar teclas. No breakpoint ≤1200px as teclas
   caem para 54px e o espaço para 240px, mas o Shift largo continua 150px: linha ≈656px
   **> 390px de um celular**. Correção: teclas fluidas (`flex:1 1 0`, `min-width:0`,
   espaço com `flex-grow`), ou grade de teclado com `aspect-ratio`, testado em 360px.
2. **`/test` cabeçalho**: `.badge{white-space:nowrap}` + `h1` grande + arte 192px sem CSS —
   em ru/de o badge (“Sessão somente leitura” → equivalente longo) pode espremer o título.
   Permitir wrap e reduzir arte no mobile.
3. **`/index` binds**: `td.out{white-space:nowrap}`, chips `nowrap`, nomes de ação longos
   (de/ru +30–40%) ⇒ tabela estoura antes do breakpoint de 640px; o modo bloco mobile já
   existe, mas falta um intermediário (tablet/TV estreita). Idem botões de perfil com nomes
   longos e `langRow` com “Automático (idioma do PS5)” traduzido.
4. **Sliders**: grade fixa `150px 1fr 54px` — rótulos de sensibilidade em de/ru quebram em
   3 linhas ou cortam; usar `minmax(120px,auto)` e permitir rótulo acima em telas estreitas
   (já feito ≤640px; estender o critério por comprimento de locale).
5. **Instrução gigante** `clamp(...,4.4vw,68px)`: frases de erro longas em de/ru viram
   4–5 linhas e empurram o CTA para fora da dobra na TV. Limitar instrução a ~90 caracteres
   por locale (revisão de tradução) e/ou `text-wrap:balance`.
6. **ja/zh**: sem espaços, `overflow-wrap` padrão pode não quebrar onde deve; testar
   `line-break` e fonte. **ru/de**: palavras compostas longas pedem `hyphens:auto` com
   `lang` correto (mais um motivo para o `document.lang` estar certo).
7. **`zoom:1.4`** em `/index` ≥1500px interage com media queries de forma não portátil
   entre navegadores; preferir escala por `font-size` raiz/`rem`.

## 10. QA sugerido

Estender `tests/test_ui.js` (hoje: desktop 1200×900 + mobile 390×844, só `/index`,
es→en, overflow só no index) para:

- **Matriz visual**: viewports 3840×2160, 1920×1080, 1366×768, 1280×720, 1024×768,
  768×1024, 390×844, 360×740 × telas `/test` e `/index` × locales pt-BR/en/es/ru (+de como
  pior caso de comprimento, +ja/zh quando entrarem). Screenshot por combinação + assert
  `scrollWidth - innerWidth ≤ 2` e nenhum elemento cortado (bounding box dentro da viewport
  para CTA/instrução).
- **Pseudo-locale** de expansão (+40%, com acentos/cirílico/CJK de mentira) para caçar
  overflow antes da tradução real.
- **Fluxo de foco**: Tab/Shift+Tab e setas (simulando controle) percorrem CTA → checklist →
  secundárias sem beco; foco visível em screenshot; troca de idioma mantém foco; poll de
  250ms/1s não rouba foco nem fecha `<select>`.
- **i18n funcional**: detecção (config > sistema simulado pt/ru/es/en/desconhecido >
  navigator), persistência após restart do host_server, `lang` inválido ⇒ erro traduzido,
  chave faltante ⇒ build falha, plural ru (1/2/5 dispositivos), decimal vírgula em ru/de,
  `document.lang` por locale.
- **Erros**: forçar cada `error_code` de stage e cada erro de API; conferir instrução
  traduzida + código visível, sem texto cru em outra língua.
- **Acessibilidade**: contraste automatizado dos pares de tokens, `aria-live` do toast/
  instrução, alvos ≥44px, reduced-motion, leitura da tela só por teclado.
- **Console real (Miguel)**: fonte CJK/cirílica no navegador do PS5, viewport CSS real em
  1080p/4K (decide a escala TV), navegação com DualSense, overscan da TV (margem segura
  ~3–5% — hoje `main` usa `4vw` em `/test`, ok; `/index` usa 16px, pouco para overscan).

---

## 11. Prioridades (ordem de execução recomendada)

1. **P0** Detecção de idioma (tabela SCE + desconhecido⇒auto) e seletor visível nas duas
   telas — sem isso, pt/ru nem chegam à tela.
2. **P0** Fundação i18n (catálogo único, build com paridade, fallback en, guardas) +
   `/test` traduzido (pt/en/es/ru) com `lang` no `test_state`.
3. **P0** CTA primário por stage + foco inicial/visível + preservação de foco nos renders.
4. **P0** Erros com `code`+`params` traduzidos (API, calibração, launch) e labels pt dos
   perfis/remapeamento.
5. **P1** `/index` TV-first (escala, abas, alvos, overscan) e identidade única (tokens +
   silhueta SVG nas 3 telas).
6. **P1** Overflow do teclado visual e da tabela de binds; QA visual da §10 no CI.
7. **P2** fr/de/it; depois ja/zh com validação de fonte no PS5; `/play` no sistema;
   diálogo próprio, toast acessível, reduced-motion.

*Fim da auditoria. Nenhum arquivo de código foi alterado; este relatório é o único artefato.*
