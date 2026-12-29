# LUNA KBM VI — matriz priorizada de funções

Legenda: evidência = fonte/observação; risco = dano se errar; teste = prova mínima na VM; alvo = versão planejada.

## Obrigatórias

| Função | Evidência | Risco | Teste | Alvo |
|---|---|---|---|---|
| Fluxo seguro: físico só desliga após teclado+mouse+virtual verdes | Teste real do Miguel ficou preso em Mídia/GTA pediu controle | Usuário sem navegação | test_guided + HTTP | v1 feito |
| F8 recupera mouse silencioso, limitado/backoff | Bug confirmado no Control-Hub: F8 no-op sem mouse activity | Loop de retake/USB instável | test_guided | v1 feito |
| Compatibilidade HID ampla com inventário e parser descriptor | Issue mouse composto 04d9:fc7a; HID 1.11 | Eixo trocado, R3 fantasma, crash parser | fixtures + fuzz host | v2 feito, v5 reforça |
| Diagnóstico compartilhável sem token/keystrokes/IP | Issues pedem diag; porta 8099 LAN | Vazamento de rede/sessão | redaction unit + HTTP | v4 |
| Saúde de reports: polling estimado, gaps, rejeitados, idade | Mouse silencioso sem causa fechada | Diagnóstico cego | health tracker unit | v4 |
| Anti-tecla/botão preso: release all + watchdog de estado | map2/Keymasq: release em unplug/troca/saída | Personagem andando sozinho | engine unit + simulação | v4 |
| Calibração guiada sensibilidade/DPI/cm360/ADS/Y | Apps KBM profissionais; raw aim depende de sens | Mira inutilizável | fórmula unit + UI | v4 |
| Backup/restauração de config/perfis com checksum e rollback | Update homebrew pode trocar pasta inteira | Perder mapeamento | manifest/checksum unit + docs | v4/v5 |
| Segurança LAN: token em comandos sensíveis, sem CORS amplo desnecessário | API atual tem comandos GET mutáveis | Outro aparelho na LAN para/altera | HTTP auth tests | v5 |
| Gate title/versão/firmware para raw aim/framegen | Raw aim PPSA38500 01.002.001; LPZ idem | Patch em versão errada | gate unit | v3/v5 |
| Logs rotativos/limitados e sem keystrokes | Diag inclui tail de log | Disco/privacidade | redaction + limite | v5 |

## Importantes

| Função | Evidência | Risco | Teste | Alvo |
|---|---|---|---|---|
| Remapeamento visual por contexto pé/carro/moto/avião/menu | Perfis/layers já existem no Hub | Usuário não acha ação | UI + bind/capture HTTP | v5 |
| Perfis por contexto com nome/estado atual na tela /test | GTA troca pé/veículo | Tecla errada no veículo | state JSON | v5 |
| Latência/polling: p50/p95 evento→injeção e report gap | Injector já mede insert/event | Sensação de atraso sem causa | health JSON | v4/v5 |
| Onboarding primeira vez e acessibilidade TV: fonte grande, foco, contraste, sem depender só de cor | Tela /test v1 | Ilegível na TV | HTML checks + revisão visual | v5 |
| Idioma PT-BR completo na LUNA; EN/ES herdados sem quebrar | Miguel PT-BR; base ES/EN | Mensagem confusa | strings audit | v5 |
| Atualização segura: manifesto, hashes, versão anterior preservada | ShadowMountPlus scan/duplicidade | Duas cópias/title ID conflito | package verify script | v5 |
| Detecção de versão/title sem inventar offsets | Title/versão do Miguel desconhecidos | Raw aim/framegen indevido | gate manual + current_title | v5 |
| Recuperação sem reiniciar: retake, release all, voltar ao físico F6 | F6/F8 existentes | Reiniciar console no meio | guided/HTTP | v4/v5 |

## Futuras / dependem de hardware ou autorização

| Função | Evidência | Risco | Teste | Alvo |
|---|---|---|---|---|
| Abertura automática do GTA provada no 14.23 | sceSystemServiceLaunchApp plausível, não provado | Tela preta/foco errado | máquina de estados/testes simulados v7-v8; teste real Miguel com PKG | v7-v8 VM; prova pendente |
| PKG instalável do mesmo app validado | Miguel só testa com PKG; pesquisa PKG/fPKG 14.23 | Instalação/remoção quebrar; kstuff errado não abre | staging validado na VM; builder pinado + console real | v8 staging feito; PKG final pendente |
| Framegen integrado | LPZ só PPSA38500 01.002.001, fw menor | Crash/corrupção visual | autorização + title/versão + console | futuro |
| HUD prompts teclado/mouse no GTA | Estrutura GFx/RPF não confirmada na build dele | Sobrescrever arquivo do jogo | inventário somente leitura | futuro |
| Bluetooth direto teclado/mouse | Caminho atual é ugen USB | Emparelhamento/segurança | hardware real | futuro |
| Suporte literal a qualquer dispositivo proprietário | Vendor sem descriptor padrão existe | Promessa falsa | fixtures por VID:PID | contínuo |

## Atualização v8 (2026-12-28)

| Função | Estado |
|---|---|
| Autoteste guiado à prova de erro | Feito na VM: categorias instalação/dispositivo/virtual/launch/versão GTA e 6 etapas exportáveis |
| Idiomas plug-and-play | Feito na VM: pt/en/es/ru/fr/de/it/ja/zh, 152 chaves, seletor/persistência/fallback |
| Menu no jogo | Verificável feito: F11/Ctrl+Alt+M + hotkeys ao vivo; overlay/L1+touchpad sem prova, não prometido |
| HUD prompts | Legenda segura corrigida; troca dentro do GTA sem sobrescrever arquivos continua pendente por title/versão |
| Compatibilidade ampla | Matriz/detecção/fallback sem hook em desconhecido; sem promessa literal de todos modelos/versões |
| PKG final | Staging validado; `.pkg` pendente de builder auditado/autorização e kstuff exato |
