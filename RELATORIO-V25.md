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
  unknown nunca escreve, armed≠active. (resultado no log da entrega)
- Suíte host completa + `tests/test_http.py` (toggle default OFF, ON em
  title desconhecido não escreve, kill switch OFF, persistência no INI)
  + `tests/test_i18n.py`. (resultados no log da entrega)
- ELF bridge+diag e launcher rebuildados; PKG único Jogos 01.025.000
  validado (staging + LunaPkgTool validate + extract roundtrip).
  Hashes em `entrega/v25/SHA256SUMS.txt`.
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
