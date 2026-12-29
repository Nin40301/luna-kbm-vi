# LUNA KBM VI — menu no jogo, HUD/prompts e compatibilidade

Data: 2026-12-28. Escopo desta revisão: teclado/mouse no PS5, abertura automática do GTA VI, firmware alvo 14.23, frame generation fora. Leitura do código local em `app-v1/` e fontes primárias públicas. Nenhum código foi editado, nenhum binário baixado/executado, nada escrito no PS5.

## Veredito curto

1. **Menu de ajustes sem sair do jogo é implementável já, mas não como overlay gráfico prometido.** O caminho honesto é: chord interceptado pela LUNA (equivalente a L1+touchpad = **Tab+M** no mapeamento atual) → estado de menu na própria LUNA → navegação por teclas/setas → feedback por notificação do sistema (`sceKernelSendNotificationRequest`, já usado no código) → ajustes aplicados ao vivo no perfil. Isso não desenha nada dentro do GTA, não sobrescreve arquivo do jogo e é testável na VM como máquina de estados pura. A tela completa continua no F11/navegador (já existe, com remapeamento visual e sliders).
2. **HUD com prompts trocados dentro do GTA (△→F na tela do jogo) não é promissável hoje.** Trocar o prompt que o jogo desenha exige ou modificar arquivos/assets do jogo (proibido pelo requisito do Miguel e arriscado por versão) ou hook na UI/Scaleform do jogo por title ID+versão exatos (sem prova na build do Miguel). O substituto entregável sem hook: **legenda de prompts da LUNA** (notificação contextual + cartão na tela `/test` e nos Ajustes) gerada do perfil real, por contexto (a pé/veículo/menu), atualizando quando o remapeamento muda.
3. **Compatibilidade ampla só é honesta em camadas.** Teclado/mouse como DualSense virtual pode mirar faixa larga de firmwares/modelos; raw aim 1:1 e detecção de veículo são específicos de `PPSA38500` v01.002.001; qualquer title/versão desconhecido cai para mouse-como-stick sem hook. Hoje o código só reconhece `PPSA38500` como GTA VI para hook/F7 (`src/kbm_gta6.h`, `src/kbm_bridge.c`), embora a abertura automática já aceite `PPSA01547`/`PPSA29660`/manual — essa assimetria precisa virar matriz explícita e detecção automática, não promessa genérica.

## Estado atual no código local (evidência)

| Peça | Estado | Evidência local |
|---|---|---|
| Atalhos reservados | F6 pausa virtual, F7 stick/minijogo, F8 recuperação USB, F9 cursor, F10 deadzone, F11 ajustes/teste, F12 liga/desliga/sai | `src/kbm_keys.c` (`kbm_key_reserved`), `README-LUNA.md`, `src/kbm_bridge.c` |
| Ajustes ao vivo | Sensibilidade, Y/X, ADS, suavização, deadzone, curva e inverter Y por perfil via `/api/profile`, com clamp; calibração guiada aplica sens/ADS/Y | `src/kbm_api.c`, `src/kbm_config.h`, `src/kbm_luna.h`, `web/index.html` |
| Remapeamento visual | Tabela de ações com capturar tecla/botão ou escolher da lista, 2 slots por ação, conflito tratado por camada; F6–F12 reservadas | `web/index.html`, `src/kbm_api.c` (`kbm_config_bind`, `/api/capture`) |
| Perfis/contextos | Perfil por jogo/template/padrão, regra por title ID, camadas a pé/carro/bike/avião, perfil `ps_menu` quando o menu do PS5 tem foco | `src/kbm_config.h`, `src/kbm_engine.h`, `src/kbm_bridge.c` (`g_overlay` = perfil de menu do sistema, **não** overlay gráfico) |
| Notificação no jogo | Toast do sistema já usado para modo, raw aim, recuperação, lançamento | `src/kbm_bridge.c` (`NOTIFY`), `Ghostcontrol-PS5-USB-Controller-Patcher/payload/gc_main.c`, `launcher/src/main.c` |
| Detecção de jogo | Title ID do app em execução via `sceSystemServiceGetAppIdOfRunningBigApp` + `sceSystemServiceGetAppTitleId`; foco via `sceSystemServiceGetAppFocusedAppStatus` com fallback tecla PS | `src/kbm_bridge.c` |
| Firmware | Lido e logado/diagnosticado via `kernel_get_fw_version()`; **não** usado como gate de comportamento | `src/kbm_bridge.c` |
| Modelo do PS5 | **Sem detecção local** (nenhum CFI/base/Pro no código) | busca em `src/`, `launcher/src/` |
| Versão do GTA | **Sem leitura direta de versão**; a "versão" é inferida pela assinatura dos bytes no hook site/cave/estado. Bytes diferentes = `GTA6_ST_UNSUPPORTED`, nada é lido/escrito pelo hook | `src/kbm_gta6.c` (cabeçalho e `ORIG_BYTES`), `src/kbm_gta6.h` |
| Raw aim/veículo | Só `PPSA38500` v01.002.001; cave ocupada por outro patch = só detecção; hooks desligados = só detecção | `src/kbm_gta6.h`, `src/kbm_bridge.c` (`is_gta6` compara só `GTA6_TITLE_ID`) |
| Abertura automática | Seleção `PPSA38500`/`PPSA01547`/`PPSA29660`/manual, máquina de estados com gates e fallback manual; não provada no 14.23 do Miguel | `src/kbm_test.c`, `web/test.html`, `README-LUNA.md`, `PROGRESSO.md` |
| Prompts/legenda | Ícones △□✕○ etc. já existem na UI web; legenda de prompts citada na v7 em fechamento | `web/index.html`, `PROGRESSO.md` (2026-12-28 17:10) |

### Correção importante sobre "△→F"

No perfil atual (`data/profiles/gta6.json`), triângulo **não** é uma tecla única:

- **E** = interagir (△ a pé);
- **F** = entrar/sair do veículo (△ + troca de modo, camada "both");
- **E** também é buzina/nitro no veículo (L3) e campainha na bike.

Ou seja: legenda correta é **por ação e contexto** ("△ Interagir = E" a pé; "△ Entrar/sair = F" perto de veículo), nunca um mapa fixo botão→tecla. Qualquer legenda gerada de um mapa fixo vai mentir em algum contexto. A fonte da legenda tem de ser o perfil resolvido (ações + camada atual + slots remapeados), não uma tabela escrita à mão.

## HUD/prompts: opções, do seguro ao proibido

### A. Legenda da LUNA (recomendado, sem hook, sem arquivo do jogo)

- Cartão "Prompts agora" na tela `/test` e nos Ajustes: contexto atual (a pé/carro/bike/avião/menu/stick), ação, botão PS5 e tecla/botão atual do usuário, gerado do perfil ao vivo. Se o Miguel remapear, a legenda muda junto — é a única forma de a legenda nunca divergir do comportamento.
- Notificação curta ao trocar de contexto (já existe para modo veículo/a pé, atrás de `notify_mode`): estender com 2–4 prompts críticos do novo contexto, ex. ao entrar no carro: "F sair · W acelerar · S frear/ré · Espaço freio de mão". Limite: toast some sozinho, texto longo é ilegível; é lembrete, não HUD permanente.
- Legenda completa imprimível/na tela do celular via página de ajustes já existente (porta 8099), para consulta sem pausar.

Implementável e verificável na VM: gerador de legenda a partir de `KbmProfile`+camada (função pura + testes), render na UI, texto de notificação com limite de tamanho. Prova no console: legibilidade/timing do toast durante o jogo e se a troca de contexto detectada bate com o jogo.

### B. Overlay gráfico próprio sobre o jogo (não prometer)

Não há no código local nenhuma superfície de desenho sobre o jogo. Fontes públicas mostram que overlays in-game existem em outras stacks (ex.: etaHEN lista "Game Overlay Menu" no README), mas isso é dependência de outra stack, não da LUNA, e a stack do Miguel é elfldr/Prospero Manager/ShadowMountPlus. Sem prova de uma API de overlay acessível ao payload residente no 14.23, overlay é item de pesquisa, não de roadmap comprometido. Se um dia houver prova (payload mínimo desenhando retângulo sobre o GTA no console do Miguel, sem crash, sem roubar foco), aí sim menu gráfico e legenda permanente entram.

### C. Hook na UI do jogo / Scaleform (não prometer, por versão)

Existe prova pública de menu dentro da interface do próprio GTA VI em build específica (menu no celular do jogo, `PPSA38500` 01.002.001, PS5/Pro declarados pelo autor), o que mostra que a técnica existe — mas é hook por title+versão, com o próprio autor pedindo testadores para outros title IDs/updates/firmwares. Para a LUNA isso significaria: nova superfície de hook além da câmera, gate por assinatura, manutenção a cada update do jogo e risco de crash na UI. Fora do escopo até raw aim e lançamento estarem provados no console do Miguel; e mesmo depois, só com gate de assinatura e fallback sem hook.

### D. Modificar arquivos/assets do jogo (descartado)

Sobrescrever RPF/GFx/texturas de prompt viola o requisito explícito ("sem sobrescrever arquivos do jogo"), quebra a cada update, mistura com outros mods e não é reversível de forma limpa. Não fazer.

## Menu dentro do jogo (tipo L1+touchpad)

### Por que Tab+M, e o conflito que precisa ser resolvido

No perfil GTA VI, **Tab = L1** (guardar arma/roda de armas) e **M = touchpad** (mapa). O chord "L1+touchpad" em teclado/mouse é, portanto, **Tab+M**. Se a LUNA apenas observar as teclas e deixar passar, o jogo abre roda de armas/mapa junto. O chord precisa ser **interceptado antes da saída**: segurar Tab+M por ~500–700 ms abre o menu da LUNA e **suprime** L1 e touchpad desse gesto (release-all ao abrir, como já fazem F6/F7/anti-stuck); toque rápido de Tab ou M sozinhos continuam normais. Alternativa configurável para quem remapear Tab/M: chord secundário fixo (ex.: Ctrl+Alt+M) e o F11 continua sendo a tela completa. DualSense físico não serve de gatilho: ele precisa estar desligado para o jogo ouvir o virtual.

### Desenho do menu (estado na LUNA, feedback por notificação)

- Abrir: chord → pausa de raw aim e de saída de botões (frame neutro), notificação "LUNA — Sensibilidade 12 · ↑↓ escolher · ←→ ajustar · Esc sair".
- Itens (ordem fixa, poucos): Sensibilidade, ADS %, Y/X %, Inverter Y (liga/desliga), Deadzone (só onde faz sentido: modo stick), Perfil (alternar entre perfis salvos do GTA), Legenda de prompts (mostra os prompts do contexto), Sair.
- Navegação: ↑/↓ ou W/S escolhem; ←/→ ou A/D ajustam em passos (sens ±1, ADS/Y ±5%); Enter confirma/alterna; Esc ou chord de novo fecha. Timeout de inatividade (ex.: 20 s) fecha sozinho e devolve o controle — nunca deixar o jogador preso no menu com o jogo rodando.
- Aplicação ao vivo: cada ajuste escreve no perfil ativo pelos mesmos campos de `/api/profile` (`sens`, `ads_pct`, `yratio`, `invert_y`, clamp existente) e reaplica o mapping sem reiniciar; salvar em disco é debounced (não gravar INI a cada seta) com o backup `.bak`+manifesto já existente. Ao fechar, notificação resume o que mudou.
- Remapeamento dentro do menu: **não** capturar tecla nova por notificação (sem tela, erro é invisível e pode deixar ação sem tecla). Remapear continua na tela visual F11/Ajustes, que já tem capturar/conflito por camada. No menu in-game, no máximo "restaurar teclas do perfil" com confirmação em dois passos.
- Segurança de estado: abrir o menu durante raw aim, roda de armas (L1), minijogo F7, menu do PS5 (`g_overlay`) ou calibração F10 deve ser recusado ou fechar esses estados primeiro de forma determinística; F6/F8/F12 continuam tendo prioridade e fecham o menu.

Implementável/verificável na VM: máquina de estados pura do menu (chord com hold/supressão, navegação, passos/clamps, timeout, prioridade de F6/F8/F12, debounce de save) com testes host no estilo de `tests/test_guided.c`/`test_luna.c`, mais simulação de frames provando que Tab+M segurado não emite L1/touchpad e que toque rápido emite. Prova no console: toast legível e sem flood (notificação a cada seta pode empilhar/atrasar — medir; se empilhar, agrupar e só notificar ao parar de ajustar), chord não disparando em combate, e ajuste de sensibilidade perceptível sem sair do jogo.

## Compatibilidade: matriz honesta

Legenda: **Provado** = teste em console registrado por quem mantém; **Declarado** = código/README afirma, sem teste de quem mantém; **Fallback** = funciona reduzido, sem hook; **Fora** = não tentar.

### Firmware e modelo

| Eixo | Estado | Base |
|---|---|---|
| FW 11.60 | Provado (desenvolvimento do Control-Hub) | README do PS5-Control-Hub |
| FW 5.02 / 10.60 | Provado por testadores (escopo parcial) | README + `docs/tested.md` |
| FW 14.00–14.42 (inclui **14.23**) | **Declarado desde a v0.28, não testado pelos mantenedores**; issues abertas de tela preta/porta 8099 em 14.40 | README do Control-Hub; `evolucao/PESQUISA-2026-12-28.md` |
| FW fora da faixa do SDK usado no build | Fora até rebuild+teste; o `crt1.o` precisa conter o caso do firmware (crash antes de `main()` já relatado em 14.23 com SDK binário/clang-22) | Issue do ps5-payload-dev/sdk citada em `PESQUISA-2026-12-28.md` |
| Modelos CFI-1000 / CFI-2000/2100 (slim) / CFI-7000 (Pro) | **Sem matriz própria da LUNA**: nenhum código distingue modelo; diferença prática esperada é stack de exploit/kstuff e desempenho do jogo, não o mapping. Pro não é "suportado" nem "não suportado" pela LUNA — é **não testado** | Grupos de modelo oficiais PlayStation; ausência de detecção no código local |

Conclusão de modelo: não inventar suporte por modelo. Registrar modelo manualmente no diagnóstico (pergunta na tela `/test`, campo livre/seleção) até existir leitura confiável; cada combinação modelo+firmware só vira "provado" com teste registrado (quem, quando, o que passou).

### GTA VI: title ID × versão × função

| Title / versão | Perfil KBM + menu/legenda | Detecção veículo | Raw aim 1:1 | Abertura automática |
|---|---|---|---|---|
| `PPSA38500` 01.002.001 | Sim (perfil `gta6`) | Declarado (assinatura confere) | Declarado (hook do soldsawn; port local não testado em console pelos mantenedores) | Declarado, não provado no 14.23 |
| `PPSA38500` outra versão (01.002.002, 01.003.x…) | Sim | **Fallback**: assinatura não confere → `unsupported`, sem leitura/escrita do hook; troca de camada manual (F/B) | Fora (sem hook) | Declarado |
| `PPSA01547` / `PPSA29660` qualquer versão | Perfil precisa ser associado explicitamente (hoje o hook/F7 só reconhecem `PPSA38500`; a base de títulos conhece os três IDs) | Fora hoje | Fora hoje | Selecionável na tela de teste |
| Title desconhecido/manual | Perfil padrão ou regra do usuário | Fora | Fora | Só se o usuário confirmar o ID |

Notas de evidência: os três title IDs constam da base local (`data/titledb/PS5_Titles.tsv`) e da tela de teste; relatos públicos de 2026-12 mostram executáveis diferentes entre `PPSA38500` e `PPSA01547` e versões 01.003.000/01.003.001 circulando, com ferramentas recusando builds desconhecidas sem escrever nada — exatamente o comportamento de fallback que a LUNA já tem no hook e deve manter. Versão do jogo não deve ser chutada por data nem por title ID.

### Detecção automática e perfis por versão (desenho)

Chave de compatibilidade = `(firmware, modelo_declarado, title_id, assinatura_do_build, estado_do_hook)`. Detecção, nesta ordem, sem escrever nada no jogo:

1. Firmware: `kernel_get_fw_version()` (já lido) → classificar contra a faixa declarada do build; fora da faixa, avisar e operar só no modo seguro (sem hook, sem lançamento automático) em vez de tentar e crashar.
2. Title ID em execução: API já usada → resolve perfil (regra do usuário > perfil do jogo > template > padrão, ordem atual do Control-Hub). Associar os três IDs conhecidos do GTA VI ao perfil `gta6` para KBM/menu/legenda, mantendo hook restrito a `PPSA38500`.
3. Assinatura do build: verificação atual de bytes (hook site/cave/estado) → `active/detect/blocked/unsupported`. Nunca transformar "quase igual" em hook: assinatura é igualdade exata ou fallback.
4. Modelo: manual/declarado no diagnóstico até haver leitura provada.
5. Perfil por versão: ajustes do usuário (sens/ADS/Y/binds) são do perfil do jogo e **não** devem ser duplicados por versão; o que muda por versão é só o **nível de função** (raw aim/detecção on/off) e a legenda de contexto. Se um dia houver binds diferentes por versão, chavear por `(title_id, assinatura)` com migração explícita, nunca sobrescrever o perfil bom.

Fallback em desconhecido (regra única): teclado/mouse como DualSense virtual + mouse-como-stick com deadzone mínima orientada + troca manual de camada + menu/legenda funcionando + notificação clara do que está desligado e por quê. Nada de hook, nada de leitura de memória do jogo além do que já é necessário e seguro, nada de lançamento automático para title não confirmado pelo usuário.

## O que é implementável/verificável na VM × o que exige console

### VM (código puro + testes host, sem promessa de console)

- Máquina de estados do chord Tab+M (hold, supressão de L1/touchpad, toque rápido intacto, prioridade F6/F8/F12, timeout) e do menu (navegação, passos, clamps, debounce de save, resumo ao fechar).
- Ajustes ao vivo sens/ADS/Y/invert reusando campos/clamps existentes; alternar perfil salvo; restaurar teclas com confirmação.
- Gerador de legenda de prompts a partir do perfil+camada (inclui remapeamento e slots), texto de notificação com limite, cartão na UI `/test`/Ajustes.
- Matriz de compatibilidade como dados + classificador puro `(firmware, title, assinatura) → nível de função`, com testes de fallback (desconhecido nunca recebe hook).
- Associação dos três title IDs do GTA ao perfil KBM (sem liberar hook), campo de modelo declarado no diagnóstico, gate de firmware fora da faixa.
- Remapeamento visual: já existe; falta só a legenda refletir o remapeamento (item acima) e PT-BR consistente nos rótulos das ações do GTA (hoje em espanhol em `data/profiles/gta6.json`).

### Exige prova no console do Miguel (14.23) antes de prometer

- Payload sobe e fica residente no 14.23 (gate do `crt1.o`/clang já conhecido), ícone ShadowMountPlus abre, porta 8099 responde.
- DualSense virtual é ouvido pelo GTA com o físico desligado; F11 no meio do jogo abre e volta sem travar.
- Abertura automática do title ID real dele (e fallback manual sem travar, se falhar).
- Toast de menu/legenda: legibilidade, empilhamento, atraso; chord Tab+M sem abrir mapa/roda de armas em gameplay real.
- Raw aim/detecção **somente se** o jogo dele for `PPSA38500` 01.002.001; caso contrário, validar o fallback stick + camada manual como experiência principal, sem tratar como defeito.
- Qualquer overlay gráfico ou prompt dentro da HUD do jogo: prova separada, futura, sem data prometida.

## Ordem recomendada

1. Classificador de compatibilidade + associação dos três IDs ao perfil + legenda gerada do perfil (VM, testes). Isso torna a matriz verdade no código, não só no documento.
2. Menu in-game por chord+notificação (VM, testes de estado/frame). F11 continua como tela completa.
3. Teste no console em escada: sobe → virtual ouvido → F11 → lançamento → menu/legenda → (se aplicável) raw aim. Cada degrau registrado na matriz com data/firmware/title/versão.
4. Só depois discutir overlay/HUD no jogo, com prova mínima no console antes de qualquer promessa.

## Fontes

Primárias consultadas nesta revisão (2026-12-28):

- PS5-Control-Hub (base da LUNA): https://github.com/coru182/PS5-Control-Hub — faixa 14.00–14.42 declarada sem teste dos mantenedores, desenvolvido em 11.60, testadores 5.02/10.60, F11 no meio do jogo, ordem de resolução de perfil. Detalhe de testes: `docs/tested.md` local.
- ps5-gta6-rawaim: https://github.com/soldsawn/ps5-gta6-rawaim — raw aim/detecção só `PPSA38500` v01.002.001, físico desligado, UI ao vivo de sens/ADS/Y/invert e referência de ícones.
- Grupos de modelo oficiais: https://www.playstation.com/en-ca/support/hardware/ps5 (CFI-1000; CFI-2000/2100/7000) e Pro CFI-7021: https://www.playstation.com/en-gb/ps5/playstation-5-pro-console/
- etaHEN (overlay como recurso de outra stack, só referência): https://github.com/etaHEN/etaHEN
- Menu na UI do próprio jogo em build específica (prova de técnica, não de suporte amplo): https://github.com/gabeparra/gta6-phone-menu
- Builds/title IDs divergentes e recusa sem escrita em desconhecido (relatos públicos): https://github.com/windystrife/ps5-vicefx/issues/45 e https://github.com/mja00/kstuff-ng/issues/17
- Pesquisa local anterior (SDK/`crt1.o` 14.23, ShadowMountPlus, issues 14.40, framegen fora): `evolucao/PESQUISA-2026-12-28.md` e `evolucao/MATRIZ-FUNCOES.md`.

Código local lido: `src/kbm_bridge.c`, `src/kbm_gta6.c/.h`, `src/kbm_config.h`, `src/kbm_engine.h`, `src/kbm_api.c`, `src/kbm_keys.c`, `src/kbm_luna.h`, `src/kbm_test.c`, `data/profiles/gta6.json`, `data/titledb/PS5_Titles.tsv`, `web/index.html`, `web/test.html`, `README-LUNA.md`, `PROGRESSO.md`, `docs/tested.md`.
