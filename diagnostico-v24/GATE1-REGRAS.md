# Gate 1 (regras) — LUNA KBM VI v24

Data: 2026-12-29. Fontes lidas: `ANALISE-SUSPECT-TRUEKEYS-V24.md`,
`ANALISE-LARP-MORE-BETTER-V24.md`, `app-v24/RELATORIO-V24.md`,
`app-v22/diagnostico-v22/INVENTARIO-TECLAS-PROMPTS.md` (perfil
`data/profiles/gta6.json` idêntico entre v22 e v24 — diff vazio),
`diagnostico-v23/README.md`, `diagnostico-v24/README.md`,
`README-TESTE-MIGUEL.md`. Nenhum código de produção editado.

## Veredito

**REPROVADO como entrega da acceptance do Miguel. Aprovado só como etapa
honesta de coleta de evidência** — e é assim que a própria v24 se declara
("Esta versão NÃO troca ícone nenhum"). Nenhum item abaixo pode ser
apresentado como cumprido; legenda/toast/tela F10-F11/coleta são etapa,
não substituto.

| Acceptance (Miguel) | Estado v24 | Gate |
|---|---|---|
| Ícone real triângulo→F dentro do GTA (prova principal) | Não existe; collect-only, `allowed=0` | ❌ REPROVA |
| Depois E / Espaço / R / Tab / D-pad reais | Não existem; só ordem planejada (v23) | ❌ REPROVA |
| Action-first por contexto | Perfil ainda é virtual-pad (tecla→botão DualSense); sem ação nativa/dirigida provada | ❌ REPROVA |
| Mouse raw 1:1 sem deadzone/aceleração/assistência | Sem mudança nem prova nova na v24; câmera inconsistente da v21 segue sem prova de resolução no console | ❌ REPROVA (não provado) |
| Nenhuma tecla faltando | Faltam contextos inteiros (ver inventário) e há NONE explícitos | ❌ REPROVA |
| E/F separados | Separados no perfil a pé, mas **ambos saem TRIANGLE** — separação de tecla sem separação de sinal/prompt | ⚠️ PARCIAL |
| Mapa com índice (→/D abre, ←/A volta) | No motor (`menu_mode`), herdado da v22; sem reteste v24 no console | ⚠️ PARCIAL (não provado nesta versão) |
| Retorno do menu PS sem matar KBM | Sem evidência nova na v24; regressão histórica da v14 | ❌ NÃO PROVADO |
| Um dono do input | Sem arbitragem KBM×DualSense físico/virtual×menu×ajustes demonstrada na v24 | ❌ REPROVA |
| Gate title/versão/assinatura fail-closed | Fail-closed sim; mas assinatura única, sinal E×F, overlay, iconUri, backup, aprovação, kill switch = `-1` não coletados; versão é inferência, não leitura | ⚠️ PARCIAL |
| Rollback v23 | PKG v23 intacto e com hash conferido | ✅ (com ressalva abaixo) |

## Regras (valem para v24 e qualquer sucessora)

1. **Prova principal é visual dentro do GTA**: prompt do jogo mostrando a
   tecla PC (keycap F onde era △ de entrar/sair), foto/vídeo do Miguel
   jogando. Toast, legenda `/hud`, tela F10/F11, JSON e log são evidência
   de etapa — nunca contam como ícone entregue.
2. **Ordem um-prompt-por-vez, sem pular**: ① △→F (veículo) ② E interagir
   ③ X→Espaço pular ④ □→R recarregar ⑤ L1→Tab roda ⑥ D-pad→setas
   (navegação/índice do mapa). Cada um só libera com o anterior provado
   na tela do Miguel e rollback do anterior testado.
3. **Ícone segue binding + ação + estado**, não símbolo fixo (lição
   TrueKeys/LMB): se o Miguel remapear, o keycap muda; controle sem tecla
   nomeável mantém figura de controle; movie/estrutura não reconhecida =
   recusa, sem escrever.
4. **Action-first**: cada tecla dispara a ação lógica do contexto atual
   (a pé/mirando/melee/roda/veículo por classe/passageiro/menu-mapa/
   minigame). Virtual-pad é fallback seguro declarado, com motivo visível
   — não pode ser vendido como ação nativa. Sequência cega de botões
   (ex.: L1→△→X) é proibida como solução.
5. **E/F separados de verdade**: E = interagir/pegar/conversar (tap/hold
   distintos), F = entrar/sair de veículo, em todo contexto, sem um
   disparar o outro e sem prompt trocado entre eles. Enquanto os dois
   saírem como TRIANGLE, exige-se sinal que distinga o prompt E do
   prompt F antes de trocar qualquer △.
6. **Mouse raw contínuo 1:1**: vetor dx/dy atômico, drain por frame/look
   do jogo, sem quantizar eixo, sem deadzone, aceleração, smoothing,
   assistência ou tiro automático no caminho direto; cm/360 forçado pelo
   PKG (sem ajuste manual do Miguel), ADS/Y/FOV separados, indicador
   "Mira 1:1 ativa/inativa + motivo" e timeline curta exportável.
   Filtro anti-judder, se existir, é opt-in, conservativo (conserva o
   total) e desligável — padrão é raw/off. Câmera inconsistente só se
   declara resolvida com o Miguel jogando, nunca por teste local.
7. **Nenhuma tecla faltando**: inventário completo por contexto antes de
   mapear (abaixo); tecla sem função só vale se for decisão explícita,
   listada e anunciada como tal — NONE silencioso reprova.
8. **Mapa/menu PC de verdade**: M abre; setas/WASD = D-pad real no menu;
   →/D abre o índice, ←/A volta; scroll = zoom; mouse hover/click/drag/
   wheel no mapa; Q/E abas e R marcador/opção a definir/provar. WASD de
   gameplay intacto fora do menu; sair do mapa não deixa layer presa.
9. **Um dono do input**: KBM, DualSense físico, DualSense virtual, menu
   PS e tela de ajustes com arbitragem e quiet period; caminho
   action-native ativo cala o fallback nas ações cobertas; troca de dono
   solta toda tecla segurada e descarta movimento de mouse acumulado.
10. **Retorno do menu PS**: voltar ao GTA nunca mata teclado/mouse, nunca
    repete movimento velho, nunca deixa tecla presa nem layer errada;
    mesmo para morte/respawn, desconectar/reconectar USB e F10/F11.
11. **Fail-closed total**: hook/inject só com title PPSA38500 + versão
    01.002.001 + firmware + assinatura única conferidos por bytes/
    estrutura no console; desconhecido/`unsupported` = sem inject, KBM
    virtual seguro e motivo na tela. Versão inferida por match de código
    da câmera deve ser rotulada como inferência (a v24 faz certo:
    `version_source: camera_code_match`), nunca como leitura do jogo.
12. **Licença/origem**: estudar Suspect/TrueKeys/LMB e recriar; copiar
    código só cumprindo GPL com crédito/fonte; nunca transplantar
    offsets/assinaturas/RVAs Xbox/PC, DLL stand-in, GFx pronta nem
    asset/build do jogo. Keycaps próprios (CC0/original).
13. **Um PKG plug-and-play**: Miguel só instala e testa; etapa manual que
    possa invalidar build boa reprova a entrega. Diagnóstico fora do
    Autoloader no primeiro teste; nada escrito no PS5 pela LUNA sem prova
    e sem ele aplicar.
14. **Rollback sempre nomeado**: versão anterior intacta, com caminho e
    hash, e instrução de retorno que não dependa de apagar a única cópia.

## Inventário — o que existe e o que falta

Existe (perfil v22 = v24): a pé 42, carro 44, moto 47 (herda carro),
passageiro 36, bicicleta 43, avião/heli fundidos 46; automáticas
W/A/S/D+setas = analógico esquerdo; reservadas LUNA F6–F12 etc.;
`menu_mode` com índice do mapa; E/F como teclas distintas.

**Falta / reprova "nenhuma tecla faltando":**

- Contextos sem layer própria: mirando/ADS, melee, roda de armas aberta,
  nadando/mergulho, barco, helicóptero ≠ avião, celular, roda de rádio,
  conversa, foto, minigames (lockpick, pesca, sinuca, arcade, pressão,
  porta-malas/subopções) — todos citados como necessários nas duas
  análises e ausentes do inventário.
- Morte/respawn, desconectar/reconectar e retorno do menu PS não estão
  no inventário de teclas/estados.
- Números só 1–8 (análises pedem 1–9 + repetir avança item); sem prova
  de slot 9/0 nem de repetição.
- NONE explícitos que precisam de decisão do Miguel, não de silêncio:
  RMB em carro/moto/passageiro; W/A/S/D passageiro; E/H passageiro;
  B a pé. Passageiro sem buzina/interagir e veículo sem mirar RMB são
  buracos de função até prova contrária no jogo.
- Pressão analógica/throttle W-S por nível e lean moto/bike como eixo:
  hoje botão/LS discreto; gap conhecido também no TrueKeys, mas continua
  gap aqui.
- Editor de bindings ao vivo por estado com backup/rollback de config:
  não demonstrado na v24.

## Conflitos (matriz mínima — todos abertos)

| Conflito | Por quê reprova |
|---|---|
| E e F → TRIANGLE a pé | Trocar △→F sem sinal E×F mostra F no prompt de interagir (e vice-versa). É o bloqueio nº 1 da prova principal; sinal segue `-1` não coletado. |
| Espaço = X (pular) × Enter = X (aceitar) × Espaço = X (freio de mão) | Ícone X→Espaço só vale no contexto pular; em menu o aceite é Enter e no carro é freio — troca por símbolo mostraria tecla errada. |
| R = □ recarregar × V = □ melee × Q/R = □ em veículo/passageiro | □→R sem estado/ação mente no melee e no veículo. |
| Tab = L1 roda × hold/tap e layers de veículo | L1→Tab exige distinguir roda aberta/fechada e contexto; não provado. |
| D-pad: setas × WASD × X/Z/G/Y/U/T holds × scroll | Mesmo D-pad tem 4+ rotas conforme contexto; keycap de seta só é verdade onde a seta é a rota ativa (mapa/índice primeiro). |
| T = L2 falar × RMB = L2 mirar; LMB = R2 atirar × R1 em veículo | Ação muda por contexto com a mesma tecla; prompt/ícone precisa seguir o estado, e LMB sem arma (soco) não está inventariado. |
| Shift: correr × lean moto × pedal bike × trem de pouso; Ctrl: agachar × lean × duck passageiro | Mesma tecla, 3–4 ações; layer errada = função errada (já queimou rodadas: W atirando, S=L2). |
| M mapa × M 3× menu LUNA; F10/F11 ajustes × foco do jogo | Reservadas roubando foco já regrediram (v14/v15); exige prova de retorno limpo. |
| Scroll: troca arma × zoom mirando × zoom mapa | Três sentidos; sem estado mirando/mapa confiável, um deles quebra. |
| Detecção de layer errada/ausente | Padrão seguro tem de ser a pé, com estado visível e reset em menu/morte/desconexão; END/B manuais não substituem detecção. |

## Gate fail-closed e rollback — estado real

- Fail-closed: **ok na postura** (`allowed=0`, collect-only, nada escrito
  no jogo). **Reprova na completude**: assinatura única, sinal E×F,
  overlay SceShellUI, iconUri, backup verificado, aprovação e kill
  switch continuam não coletados (`-1`); sem eles, modo native não pode
  liberar — qualquer liberação antes disso reprova o gate.
- Title/firmware reais coletados; versão 01.002.001 é inferência provada
  por match do código da câmera, rotulada como tal. Se vier
  `unsupported` no console, a inferência cai e a etapa muda.
- Rollback v23: PKG intacto em `app-v23/entrega/v23/`
  (`UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, sha256 `5c2e690f…`),
  hash conferido no relatório v24. Ressalvas: (a) o roteiro v24 manda
  excluir a LUNA antiga antes de instalar — rollback passa a depender de
  reinstalar o PKG v23 guardado, o que tem de ser dito ao Miguel;
  (b) a v23 é rollback de instalação, não versão recomendada de teste,
  porque a coleta dela era o furo que a v24 corrige.

## O que destrava (ordem)

1. Foto do toast/tela v24 no console: title PPSA38500, versão inferida,
   firmware 14.23, estado active/attached (ou `unsupported` — também é
   resultado). Sem isso, nada avança.
2. Coletar de verdade sinal E×F + assinatura única (somente leitura),
   com backup/kill switch definidos — só então discutir △→F.
3. △→F dentro do GTA com foto do Miguel; depois E, Espaço, R, Tab,
   D-pad, um por vez, cada um com rollback.
4. Em paralelo, sem roubar a missão: prova de câmera raw consistente,
   retorno do menu PS, um dono do input e fechamento dos contextos
   faltantes do inventário.
