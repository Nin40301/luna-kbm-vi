# Relatório v25 — LUNA KBM VI (toggle ícones reais + perfis)

KBM 0.43.0 · PKG Jogos 01.025.000 · Title PPSA51258.
Missão continua: ícones de verdade dentro do GTA (triângulo→F primeiro),
não legenda. **Esta versão ainda NÃO troca ícone nenhum dentro do jogo** —
o renderer/injector de glifo não existe provado, e o sinal do prompt
E×F + assinatura única continuam não coletados. O que a v25 entrega é o
controle que faltava para ativar com segurança quando a evidência existir:
toggle persistente com padrão seguro, perfis por title/versão/firmware,
modo compatibilidade, gate experimental estrito e kill switch imediato.

## Toggle Ícones reais ON/OFF (padrão seguro: OFF)
- Config persistente `prompt_icons_enabled` (default **0/OFF**), mais
  `prompt_icons_experimental` e `prompt_icons_backup_confirmed` (default 0).
  Config antigo sem as chaves = OFF. Salvo no INI via `config_changed`.
- UI: card "Ícones reais no GTA" na tela F10/F11 (`web/test.html`) com
  botão ON/OFF, checkbox experimental, checkbox backup e estado ao vivo
  (`/api/prompt_icons_state` → objeto `v25`).
- API: `GET /api/prompt_icons_toggle?on=0|1&experimental=0|1&backup_confirmed=0|1`
  (token de sessão, como toda mutação) e os mesmos campos em `/api/global`.
- Jogo: **Ctrl+Alt+I** alterna o toggle sem abrir menu, com toast e log
  `PROMPT-ICONS toggle ON/OFF`.
- **Kill switch/rollback imediato:** OFF (UI, API ou Ctrl+Alt+I) derruba a
  decisão para `state=off, write_allowed=0` na hora, vencendo qualquer
  evidência; reboot também reverte (nada é escrito sem o gate completo).
  Rollback de versão: PKG v24 preservado em `app-v24/entrega/v24/`.

## Perfis title/versão/firmware (extensíveis, sem promessa)
Tabela em `src/kbm_v25.c` (`kbm_v25_profiles`), linha nova só com prova
no console para aquele combo exato:
- **Conhecido:** `PPSA38500` + `01.002.001` + FW 14.00–14.42 (provado no
  console do Miguel em 14.23). Fora da faixa de FW = compatibilidade.
- **Compatibilidade (pesquisa 5):** só `PPSA38500`/`01.003.001` e
  `PPSA01547`/`01.003.001` → só coleta. Ativação experimental só com
  aceite explícito + **assinatura única + bytes esperados + backup +
  kill switch + stack kstuff/elfldr provado + memória gravável** + sinal.
- **Recusado:** qualquer outra versão/FW de title nomeado →
  `profile_refused`, só coleta, sem caminho experimental.
- **Desconhecido:** title fora da tabela → `unknown_never_writes`, sem
  caminho experimental. Nenhuma versão é prometida sem prova.

## Ativação triângulo→F
`kbm_v25_decide()` (puro, testado): OFF → `off`; ON+conhecido sem
evidência → `collect` dizendo o que falta (sinal → assinatura → backup →
kill); gate completo sem renderer provado → `triangle_f_armed`
(**não escreve**, falta o renderer); gate + renderer → 
`triangle_f_active` com `write_allowed=1`. Hoje `renderer_ready=0` fixo
no runtime e sinal/assinatura = -1, então o estado real no console do
Miguel com toggle ON será `collect` — honesto, sem fingir troca.
Demais prompts (E, Espaço, R, Tab, D-pad) só depois do triângulo→F provado.
Evidência com procedência: aprovação = o toggle; backup = confirmação
do Miguel na UI/API (atestado, não verificado pelo runtime); kill switch
= implementado nesta build. Mouse raw/action-first e inventário de
teclas da v24 intactos (nenhuma tecla removida).

## Testado na VM
- `tests/test_v25.c`: classificação conhecido/compat/desconhecido, OFF
  vencendo evidência perfeita, ordem do gate, experimental estrito,
  unknown nunca escreve, armed≠active. PASS
- Suíte host completa + `tests/test_http.py` (toggle default OFF, ON em
  title desconhecido não escreve, kill switch OFF, persistência no INI)
  + `tests/test_i18n.py` (9 idiomas × 217 chaves): todos PASS.
  ASan/UBSan no test_v25: PASS.
- ELF bridge+diag e launcher rebuildados; PKG único Jogos 01.025.000
  validado (staging OK, LunaPkgTool validate Accepted=True,
  VerifyChecksums Accepted=True, extract roundtrip payload idêntico).
  PKG 4.998.488 bytes sha256
  `02cc690597f8d126272dd020e4a1af1f39eb5b9242e3ca54ae21769f0bf6f256`;
  ELF sha256 `0e1bb098c0c55eb7646d35b7125955602c632cd8fcce7dbc4baf200433aa7152`;
  ZIP da entrega com hash no retorno da entrega (não embutido aqui).
- v24 intacta (hash do PKG v24 conferido antes/depois).
- Nada escrito no PS5; nada vazado/pirata; licenças mantidas.

## Gaps honestos / só o PS5 prova
- Ícone trocado dentro do GTA: **não existe ainda** (sem renderer provado,
  sem sinal E×F, sem assinatura coletada). A v25 arma o gate, não a troca.
- Toast Ctrl+Alt+I, toggle na tela F10/F11 e persistência após reboot:
  só o console prova.
- Instalação/abertura do PKG 01.025.000 no stack do Miguel (14.23).
- Backup é atestado pelo Miguel; o runtime não verifica o save.

## Pesquisas incorporadas (5 agentes, 29/12)
- **P5 PS5 (perfis/stack):** perfis nomeados apenas — conhecido
  PPSA38500/01.002.001; compat PPSA38500 e PPSA01547 em 01.003.001;
  **resto recusado** (`profile_refused`, só coleta). Chave de perfil
  firmware×title×versão×kstuff×elfldr (`profile_key` na API, `?` no que
  não foi coletado; kstuff/elfldr versão+hash ainda **não coletados**,
  log diz `not_collected`). Gate exige AOB único **+ bytes esperados**,
  stack kstuff/elfldr provado e memória gravável provada (PPSA sem
  ptrace; XO retail aborta). Kill switch 3 níveis
  drenar→restaurar→verificar com journal (`kbm_v25_killswitch_*`).
  SDK/gate FW 14.23 mantido (faixa 14.00–14.42).
- **P1 TrueKeys (arquitetura, sem portar offsets/DLL):** ações nativas
  por estado, teclado interno como device, mouse raw look com FOV,
  keycap GFx por binding, arbitragem host_pad automática — já é a
  direção do núcleo action-first v24 (112 ações, árbitro um-dono, raw
  sem deadzone/aceleração). Lacunas inventariadas: lean e minigames
  seguem sem ação nativa provada (fallback virtual seguro).
- **P4 GFx prompts:** troca por **ação/estado**, nunca glifo global;
  sinal ação > label > contexto; sem sinal, triângulo fica triângulo
  (nunca adivinhar E×F). Rotas em ordem: hook na construção do prompt >
  branch AS GFx redirect > swap rejeitado / overlay rejeitado. Keycaps
  originais LUNA (ou Kenney CC0); **fontes vazadas `input_icons` não
  usadas**.
- **P3 outros runtimes:** nenhum PC legítimo jogável encontrado;
  DMCA/vazados excluídos. Ideias já presentes: config/cm360 (AnyPS5),
  camadas/saturação (AnyKBtoPS), perfil com reload (shadPS4), glifo do
  último dispositivo, gate de versão fail-closed.
- Pesquisa 2 (larp) incorporada abaixo;
- **P2 larp (câmera/prompts):** câmera em radianos + zoom do jogo —
  telemetria de zoom da cave v24 mantida (mouse ainda **não**
  multiplicado pelo zoom: hipótese a provar no console); dx/dy atômico
  (acumulador v24, par único por drain); smooth **não** é padrão
  (filtros zerados no baseline); claim exclusivo = árbitro um-dono v24;
  prompts redesenhados fail-closed = gate v25 (sem sinal, sem troca).
  **Não incorporado ainda (gap honesto):** hook-live de 350 ms já existe na telemetria; blend
  latch entre 2 câmeras e limiares anti-flap 0.25/4 counts — mexem no
  caminho da câmera que o Miguel testa; entram só com prova no console,
  não por analogia. Gates de bytes = AOB único + bytes esperados (P5).

---

## Pesquisa renderer real de prompt (29/12, fontes públicas legítimas)

Alvo fixo: `PPSA38500` `01.002.001`, FW 14.23, triângulo→F **dentro** do
jogo, com toggle (Ctrl+Alt+I / UI, padrão OFF, kill switch imediato).
Nada de vazado/pirata: uma fonte sobre o movie de prompts baseada em dump
apareceu na busca e foi **excluída** — nenhum offset/nome/asset dela é usado
aqui. Conclusão curta: **não existe renderer provado hoje**; existem duas
rotas viáveis de construção (A e B) e o gargalo comum não é desenhar o F,
é o **sinal do prompt** (saber que o triângulo na tela é "entrar no
veículo" = F, e não outra ação = E). Sem sinal, qualquer rota desenha no
escuro e viola o fail-closed da v25.

### O que já está provado no nosso código (base das rotas)
- Acesso externo à memória do jogo funciona no console do Miguel:
  `src/kbm_gta6.c` localiza o processo (`sysctl KERN_PROC` +
  `sceKernelGetAppInfo` → title), base via `kernel_dynlib_handle(pid,
  "eboot.bin")` + `kernel_dynlib_mapbase_addr`, e lê/escreve por
  CR3/DMAP (`proc_cr3`/`v2p`/`phys_rw` com `kernel_copyin/copyout` do
  ps5-payload-sdk) — é assim que o hook de câmera + cave + state com
  byte `enabled` (toggle) já roda. Leitura de `.text` execute-only (XO)
  é contornada pelo DMAP, não por ptrace.
- Gate v25 já decide permissão (toggle, perfil, assinatura única + bytes
  esperados, backup, kill switch); falta só o executor (`renderer_ready=0`).

### Rota A — patch externo via phys_rw (preferida: reusa o provado)
Mesmo padrão do hook de câmera, sem loader novo:
1. **Descoberta read-only (experimento, sem escrever):** scan diferencial
   com `phys_rw`/`mdbg_copyout(pid, addr, buf, len)` (SDK
   `target/include/ps5/mdbg.h`) em dois estados fotografados pelo Miguel:
   prompt de entrar no veículo visível × longe do veículo. Candidatos =
   bytes que mudam só com o prompt (id de glifo, ponteiro de textura/
   string, flag de visibilidade em `.data`/heap). Repetir em 2 sessões
   (ASLR) e exigir **AOB único + bytes esperados** (gate P5/v25).
2. **Escrita mínima:** se o candidato for dado (id/ponteiro), trocar só
   esse valor quando toggle ON e restaurar o original no OFF — sem tocar
   código. Se só houver ponto de código, cave nova no padrão da câmera
   (jump de 13 bytes conferido byte a byte + cave em padding zerado +
   state com `enabled`), nunca sobrescrever cave de outro patch.
3. **Toggle/kill:** byte `enabled` no state (como `RawAimState.enabled`);
   OFF restaura bytes originais e verifica por releitura (journal
   drenar→restaurar→verificar da v25). Reboot = limpo por construção.
- **Bloqueios provados/esperados:** sinal E×F ainda não coletado (o scan
  diferencial é justamente o instrumento para coletá-lo); heap pode
  realocar o objeto do prompt a cada exibição (ponteiro velho = escrita
  errada → exigir revalidação por frame/sessão e abortar se mudar);
  objeto GFx pode guardar o glifo já rasterizado (trocar id não redesenha
  até o próximo prompt — aceitável se provado em foto).

### Rota B — PRX dentro do processo do jogo (renderer de verdade)
Fonte pública: `entity6/ps5-plugin-loader` (ploader) documenta o caminho
PPSA: títulos `PPSAxxxxx` **recusam `PT_ATTACH`** e `.sprx` fake-signed
**não** é suportado; o que funciona é **pad GOT hook + manual PRX mapper**:
localiza slots GOT de `scePadReadState`/`scePadRead`/
`scePadGetDataInternal`/`scePadGetControllerInformation` no módulo
principal, planta stub+contexto em scratch, na próxima leitura de pad o
stub chama a função real e mapeia o `.prx` cru com `sceKernelMmap`,
aplica relocations, sobe para RWX e chama `module_start` dentro do
título; falha/timeout restaura os GOT. Memória do alvo via CR3/DMAP com
`mdbg` de fallback — o mesmo primitivo que já usamos.
- Com código dentro do processo, o renderer pode: (i) hookar a construção
  do prompt / invoke GFx quando a função for identificada, trocando o
  glifo por ação (keycap F original LUNA/Kenney CC0, nunca asset do
  jogo); ou (ii) desenhar o keycap no flip — mais invasivo, GPU/AGC,
  sem precedente público simples em PPSA; (i) é a ordem certa.
- **Bloqueios:** suporte do ploader a FW 14.23 não declarado (testar antes
  com PRX inofensivo só-log, fora do GTA primeiro); `module_start` roda
  no contexto da thread de leitura de pad (não bloquear, só armar thread
  própria); PRX não descarrega — toggle é só flag + restaurar hooks,
  unload só fechando o jogo; conflito possível com o pad virtual do
  LUNA (o GOT hook enxerga o mesmo pad que alimentamos — coordenar ordem
  de instalação e nunca dois donos do slot); licença do ploader não
  verificada → **estudar a técnica e reimplementar**, não copiar código.
- GFx/Scaleform (contexto GTA V público): UI é movie `.gfx` ActionScript
  chamada por natives (`REQUEST_SCALEFORM_MOVIE`,
  `BEGIN_SCALEFORM_MOVIE_METHOD`, `DRAW_SCALEFORM_MOVIE_FULLSCREEN`) e
  prompts instrucionais são movie própria; isso é GTA V — **não** prova
  formato/função no VI. Serve só como hipótese de onde procurar o sinal
  (construção do prompt), nunca como offset.

### Rota C — overlay SceShellUI (alternativa, não substitui o prompt)
Precedente público forte de desenhar **sobre** o jogo: etaHEN/OnionHEN/
AniketosHEN injetam Toolbox/overlay no SceShellUI (barra FPS/CPU/GPU
in-game; menu ShellUI via hook de render), Common FPS e fps-monitor-panel
desenham overlay sem injetar no jogo. Problemas para nós: (1) desenha por
cima em posição fixa — não apaga o triângulo nem sabe onde ele está sem
o mesmo sinal da Rota A, ou seja, vira legenda (rejeitada pelo Miguel);
(2) FW: etaHEN oficial cobre até 12.70–13.60 conforme a fonte; fork
AniketosHEN é citado para 14.00–14.42 só em mirror de terceiros, e o
stack do Miguel é Prospero/kstuff/ShadowMountPlus — trocar de HEN pelo
overlay é risco desproporcional. **Veredito: não perseguir**, salvo se
Miguel aceitar overlay como etapa nomeada (não como ícone entregue).

### Rota D — toast com ícone (só feedback do toggle, não é prompt)
Correção ao código atual (`kbm_api.c`: "iconUri nao provado"): o campo
não se chama `iconUri`. O sample público do ps5-payload-sdk
(`samples/notify/main.c`, já na nossa árvore em `launcher/.deps/`) mostra
a API concreta:

```c
int sceNotificationSend(int userId, bool isLogged, const char *payload);
// userId = 0xFE (SCE_NOTIFICATION_LOCAL_USER_ID_SYSTEM), isLogged=false
// payload JSON: rawData.viewTemplateType="InteractiveToastTemplateB",
// channelType="Downloads", viewData.icon={type:"Url",
// parameters:{url:"/path/to/icon.png"}}, message.body, subMessage.body
```

Payload público equivalente (Edigax/PS5-JB-Welcome-Notify, MIT) usa
`libSceNotification`+`libSceUserService` sem offsets de firmware.
**Não provado em 14.23:** formato aceito da `url` (caminho absoluto
`/data/...` legível pelo SceShellUI? `file://`?) e se o ícone customizado
aparece ou cai para o predefined. Experimento barato e seguro (Exp1):
toast único com keycap F original em `/data/luna/icons/f.png`, foto do
Miguel decide. Mesmo funcionando, toast tem posição/duração fixas e
spam a cada prompt é inaceitável — uso legítimo: confirmar
Ctrl+Alt+I ON/OFF com ícone, nada além.

### Rotas rejeitadas com motivo
- **ptrace / `sceKernelLoadStartModule` direto no PPSA:** recusado
  (`PT_ATTACH` negado em PPSA; `.sprx` fake-signed não suportado) —
  provado pela documentação do ploader, consistente com o nosso
  "sem ptrace" da v25.
- **Swap de asset GFx/textura nos arquivos do jogo:** sem toggle (exige
  fechar/trocar arquivo), mexe na instalação, depende de extrair asset
  do jogo (copyright) e de formato não provado no VI. Fora.
- **Glifo global triângulo→F:** triângulo também é E (interagir) em outro
  contexto; troca tem que ser por ação/estado, nunca global (P4/v24).

### Plano de experimentos (ordem, cada um com foto/log do Miguel)
1. **E-toast (Exp1):** `sceNotificationSend` com ícone F original;
   sucesso = ícone visível na foto. Só valida feedback do toggle.
2. **E-scan:** coleta read-only diferencial (prompt visível × ausente,
   2 sessões) via `phys_rw`; sucesso = candidato único estável com
   bytes esperados → vira `signature_unique`+`prompt_signal_ok` no gate.
3. **E-prx-log:** PRX inofensivo (só log) mapeado num PPSA qualquer em
   14.23 pelo padrão pad-GOT; sucesso = `module_start` rodou e jogo
   estável 5 min. Sem isso, Rota B não existe no nosso FW.
4. **E-troca:** com sinal+assinatura, escrita mínima da Rota A (ou hook
   da B) atrás do toggle OFF→ON; sucesso = foto triângulo→F ao lado do
   veículo **e** triângulo intacto num prompt de interagir (E), OFF
   restaura na hora. Só então `renderer_ready=1` e os demais prompts
   (E, Espaço, R, Tab, D-pad) um por vez.

### Fontes (públicas, acessadas 29/12/2026)
- ploader (PPSA pad GOT + manual PRX, PT_ATTACH recusado):
  https://github.com/entity6/ps5-plugin-loader
- ps5-payload-sdk (mdbg/kernel/notify sample):
  https://github.com/ps5-payload-dev/sdk
- elfldr (ptrace bootstrap, payloads isolados):
  https://github.com/ps5-payload-dev/elfldr
- Toast nativo com ícone (MIT):
  https://github.com/Edigax/PS5-JB-Welcome-Notify
- Overlay SceShellUI / HEN (FW até 13.60; fork 14.xx só via mirror):
  https://github.com/aydencharles/OnionHEN/releases ·
  https://github.com/Senaxx/ps5-fw14-payloads-mirror
- Scaleform GTA V (contexto, não prova do VI):
  https://fivemdocs.com/scripting/scaleform
- Código local provado: `src/kbm_gta6.c` (CR3/DMAP, cave, toggle por
  state), `src/kbm_v25.c` (gate), `launcher/.deps/.../samples/notify/`.

## Coleta E×F pré-console (2026-12-29, pesquisa consolidada)
Módulo puro novo `src/kbm_exf_collect.{h,c}` — prepara a coleta
automática plug-and-play, **não é entrega completa nem troca ícone**:
- Evento com fonte do sinal `token|control_id|caller|button_only|none`;
  `button_only`/`none` a pé nunca decide (triângulo sozinho não separa
  E interagir de F veículo).
- Tupla estendida exata: geração, contagem de prompts, hold/anel,
  combo_mask + base site/ícone/action/label/caller/contexto.
- Scanner guardado read-only: só VMA READ DEFAULT/VNODE/SWAP; XO
  prot=4, DEVICE/PHYS/MGTDEVICE e não-classificado recusados; chunks
  64 KiB, caps tempo/total, cancelável, buffer sentinela anti-leitura
  fantasma, pid/title/base/CR3 revalidados a cada chunk, só hashes.
- Diferencial A-B-A sobre cenas rotuladas N/E/F/V/M: candidato sobrevive
  só se estável na cena, E≠F, volta ao baseline N, ausente em M,
  ≥3 repetições e ≥2 boots.
- Wizard de cenas N→E→N→F→N→V→N→M com instrução PT-BR por cena e
  coverage de aceite (≥20 E, ≥20 F, ≥10 negativos, 2 boots, 0
  divergências) em permille.
- Sombra `would_show` E/F/keep com motivo/fonte/idade (≤120 ms),
  block_e/block_f só na janela provada; não desenha nada.
- API: objeto `exf_collect` em `/api/prompt_icons_state` e alias
  `/api/exf_collect_state` com procedência, coverage, `text_prot`,
  assinatura (`unique_expected_ok|xo_no_aob|refused_not_collected`),
  would_show; defaults honestos pré-console (signal none, keep,
  renderer_ready=0, collect_only=1).
- Testes: `tests/test_exf_collect.c` 50 checks (fontes, tupla, scanner
  prot/DEVICE/sentinela/CR3/caps/cancel, A-B-A, wizard, coverage);
  suíte host completa + HTTP + i18n PASS; ASan/UBSan PASS no módulo
  novo e no prompt_render. Registrado em tests/Makefile (CORE),
  tools/apply_to_ghostcontrol.py e payload/Makefile; cópias do payload
  sincronizadas. Sem PKG novo, sem GitHub, nada escrito no PS5.

## Backend PS5 do scanner (2026-12-29, etapa interna — não é entrega)
- `src/kbm_exf_backend.{c,h}`: sessão de coleta — capturas rotuladas
  como hashes de página 4 KiB (nunca bytes), resumo vmmap, candidatos
  A-B-A (estável E, estável≠ F, baseline N, ausente M, ≥2 boots),
  wizard/coverage avançando por captura aceita, export JSON só
  hashes/candidatos. Captura cancelada/drift/erro é rejeitada e não
  conta como evidência.
- `src/kbm_gta6.c` (PS5): vmmap por page-table walk (só metade user,
  coalescido, caps) classificado por `kernel_get_vmem_protection`;
  prot=4/XO e DEVICE (PCD) excluídos e nunca lidos via DMAP — o
  leitor recusa fora de VMA legível mesmo se a classificação mentir.
  Leitor guardado sobre os mesmos primitivos CR3/DMAP da câmera
  (`phys_rw_ctx`), identidade pid/title/base/CR3 revalidada por
  chunk, worker thread sem segurar `g_lock6`, cancelável, caps
  64 MiB/30 s por cena, writable-first.
- API token-gated: `/api/exf_scan?action=capture|cancel|reset|status`
  (`scene=N|E|F|V|M`, `boot=`) e `/api/exf_export`. UI `/test`:
  wizard de coleta automática (cena pedida, instrução PT-BR,
  progresso, vmmap, coletar/cancelar/reiniciar/exportar).
- Testes VM: `test_exf_backend` 50 checks + ASan/UBSan PASS; simulação
  PS5 (`test_gta6_sim` seção 8) com page tables falsas: XO excluído
  (`text_prot=xo_no_aob`), 24 capturas seguindo o wizard, candidato
  sobrevivente, export hashes-only; suíte host + HTTP + i18n PASS.
  Payload PS5 completo linkado (prospero-clang, SDK local):
  `ps5-control-hub.elf` 2.381.120 bytes sha256
  `8dfe9c174f3db8bc4fdeb4a50cf1127fd0ab5e7efa80583cf3ffa124abd232dc`.
- Honesto: backend pronto para coletar no console; sinal E×F,
  assinatura e renderer continuam NÃO provados. Sem PKG novo, sem
  GitHub, nada escrito no PS5, v25 não entregue como completa.

## Pacote de coleta para teste em casa (2026-12-29)
Rebuild completo com coletor E×F + wizard + backend scanner no PKG
único Jogos 01.025.000. **Não é a v25 completa e não troca ícone** —
é o instrumento de coleta read-only (hashes/candidatos, sem dump,
sem escrever no jogo). Testes VM: suíte host completa PASS
(incl. test_exf_collect 50, test_exf_backend 50, test_prompt_render,
test_v25, test_v24 112 ações, gta6_sim com scanner), HTTP PASS,
i18n PASS. Roteiro curto em README-TESTE-MIGUEL.md (cenas
N/E/F/V/M, 2 boots, exportar JSON). Rollback: PKG v24 preservado.
Hashes do PKG/ZIP finais no SHA256SUMS.txt da entrega.

## Correção E04 tela preta (29/12, vídeo do Miguel)
Sintoma: launcher "iniciado", tela preta, LUNA-E04 em 20 s, sem notify
do Ghostcontrol — payload morria antes do main/HTTP. Únicos imports
novos vs v24 eram calloc/qsort (backend scanner). Correção: sort
próprio (kbm_exf_sort), alocação malloc+loop volátil (clang
transformava malloc+memset de volta em calloc), retry de bind HTTP
~10 s. ELF final sem calloc/qsort nos undefined. Testes host+HTTP
PASS (test_exf_backend 308 checks). PKG coleta rebuildado/validado,
roundtrip payload idêntico. Continua NÃO completa, sem ícone trocado;
prova é retestar no PS5 com reboot limpo.
