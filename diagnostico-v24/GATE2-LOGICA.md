# GATE 2 (lógica/sentido) — LUNA KBM VI v24

Data: 2026-12-29. Escopo lido: `ANALISE-SUSPECT-TRUEKEYS-V24.md`,
`ANALISE-LARP-MORE-BETTER-V24.md`, `kbm_prompt_icons.{c,h}`, `kbm_gta6.{c,h}`,
`kbm_engine.{c,h}`, `kbm_luna.{c,h}` (payload), `data/profiles/gta6.json`,
e, para amarrar dono/menu/raw, os trechos chamadores em `src/kbm_bridge.c`.
Nenhum arquivo de produção editado; só este relatório.

## Veredito

**REPROVADA como entrega de ícones reais / action-first. APROVADA apenas
como etapa diagnóstica fail-closed de coleta de evidência** — e só se for
apresentada ao Miguel exatamente assim ("nada foi trocado no jogo ainda",
como o próprio toast da v24 diz). Se a v24 for vendida como avanço dos
ícones dentro do jogo, reprova: é a terceira versão seguida (v22 legenda,
v23 coleta que não coletava, v24 coleta que coleta) sem um único prompt
trocado na tela dele.

Fato estrutural que decide o gate: diff v23→v24 em `kbm_gta6.c`,
`kbm_engine.c`, `kbm_luna.{c,h}` e `data/profiles/gta6.json` é **vazio**.
A v24 muda só `kbm_prompt_icons` (coleta/resumo), wiring no bridge/api e
versão. Logo, tudo que era verdade lógica na v23 continua verdade: pad
virtual como base, E/F no mesmo botão, mouse raw pelo hook de câmera,
ícone real inexistente. As análises TrueKeys/larp descrevem o destino
(action-native, prompt por binding/estado, um dono); a v24 não implementa
nenhum dos três — ela só mede title/FW e infere versão. Isso é coerente
como etapa, incoerente como cumprimento da acceptance.

## Acceptance, item a item

### 1. Ícones reais, não legenda — NÃO CUMPRIDO (por desenho, declarado)
- Não existe renderer nem injector de prompt na v24. `kbm_prompt_icons_decide()`
  nunca retorna `allowed=1` neste build: `collect()` fixa
  `prompt_signal_ok/signature_unique/shellui_overlay_ok/backup_verified/
  user_approved/kill_switch_ready = -1` e **nenhum código** os preenche.
  Overlay exige `shellui_overlay_ok==1`; native exige backup+sinal+assinatura.
  Resultado: collect-only permanente. Fail-closed correto, ícone zero.
- O card de overlay (`kbm_prompt_icons_card`) é modelo puro sem chamador
  que desenhe; âncora fixa 760/860 permille é chute, não prompt-following.
- **Conflito de sentido no estágio E:** `kbm_prompt_stage_ps(E)` retorna
  `"triangle_l1_cross"`, mas no perfil E = TRIANGLE puro a pé. Ou o prompt
  real do jogo para interagir não é triângulo puro (e então E/F não estão
  separados no jogo, ver item 3), ou a string do estágio está inventada.
  As duas leituras não podem ser verdade ao mesmo tempo; resolver antes
  de qualquer troca, senão troca-se o prompt errado com confiança.
- Estágios cobrem só 6 prompts (F/E/Espaço/R/Tab/D-pad). Sem LMB/RMB,
  Shift, Q, M, setas individuais, scroll: mesmo "done" não é ícone de PC
  completo, é subconjunto. Acceptance pede ícones reais; declarar o teto.
- Keycap é fixo por estágio, não segue binding (lição central do TrueKeys
  e do larp: keycap segue a tecla ligada à ação naquele estado). Se Miguel
  remapear F, o ícone futuro mente. Hoje é inócuo (nada desenha), mas a
  arquitetura já nasce errada para o passo seguinte.

### 2. Action-first — NÃO CUMPRIDO
- Continua pad-first: 121 ações do perfil são tradução tecla→botão
  DualSense/macro; nenhuma ação nativa do jogo é endereçada. E e F são o
  mesmo TRIANGLE; quem decide interagir vs entrar no carro é o jogo, não
  a tecla. Isso é exatamente o "fingir controle" que o TrueKeys evita e
  que a análise recomenda superar "onde provado" — na v24, provado em
  lugar nenhum, sem plano de prova por ação (native-like/driven/fallback
  não existe como classificação no código nem no perfil).
- Macros cegas persistem (scroll = L1→D-pad→solta; slot = L1+stick;
  câmera = D-pad↓+Quadrado). Funcionam como fallback, mas são o oposto
  de action-first e quebram se o contexto real divergir do presumido
  (mitigado em menu_mode, não em roda/minigame/cutscene).

### 3. E/F separados — SEPARADOS NA TECLA, FUNDIDOS NO JOGO
- Perfil: E foot=TRIANGLE, F both=TRIANGLE; F nunca troca camada; em
  veículo E=buzina (L3), bicicleta campainha, avião D-pad direita.
  Separação de intenção existe e o acidente clássico (E entra no carro)
  só é evitado porque o jogo contextualiza o mesmo triângulo — se perto
  de carro + item, E e F fazem a mesma coisa. Declarar isso ao Miguel:
  separação real exige action-native ou sinal de prompt (o Exp3 que
  segue não coletado).
- Duplicação vizinha: em veículo Q e R são ambos SQUARE (trocar arma =
  recarregar, mesmo botão); a pé V e R ambos SQUARE. Não é bug de pad,
  é teto do pad — mas "nenhuma tecla faltando" não pode esconder que
  duas intenções PC colapsam num botão.

### 4. Mouse raw contínuo — CUMPRIDO NO CAMINHO ATIVO, COM RESSALVAS
- Bom: feed int32 sem truncar int8, acumulador double yaw/pitch em
  `feed_rad_locked`, sem deadzone/curva/filtro no caminho raw, cm/360+DPI,
  ADS/Y/invert separados, stick zerado (128/128) enquanto raw ativo —
  sem dono duplo câmera+stick. Fallback analógico é declarado com motivo
  (`aim_reason`), alinhado ao larp.
- Ressalva A (continuidade): o feed só acontece se `g_raw_active` estiver
  ligado no instante do report; `g_raw_active` é amostrado no inject
  thread. Reports que chegam durante transição (abrir roda, menu, hitch)
  são descartados, não acumulados para o próximo frame — o larp guarda
  janela viva de 350 ms justamente para não perder movimento em hitch.
  É uma explicação plausível para "câmera inconsistente" residual.
- Ressalva B: `mi.dx * 1000` em int32 — delta absurdo de mouse genérico
  com defeito estoura antes do feed; clamp barato falta.
- Ressalva C: sem escala por FOV/zoom (TrueKeys e larp têm); ADS é
  percentual fixo e só a pé (`layer==FOOT`) — mirar de passageiro/veículo
  não reduz sensibilidade. Sem sensibilidade separada de veículo/roda.
- Ressalva D: raw depende de hook PPSA38500 v01.002.001; outra edição/
  versão cai para analógico com motivo — fail-closed correto.

### 5. Nenhuma tecla faltando — QUASE; mortos e buracos nomeados
- 6 ações sem tecla nenhuma (`pc:["",""]`): `weapon_hand`, `mod_menu`,
  `vip_freecam`, `vip_radio_next/prev`, `mod_menu_alt`. Se são de mod
  externo, declarar fora de escopo; `weapon_hand` (mão/arma rápido △)
  é do jogo e está inalcançável por teclado.
- Teclas mortas por desenho, devem ser ditas: RMB em carro/moto/
  passageiro = nada; B a pé = nada; RIGHT em gameplay de veículo não é
  D-pad (só no mapa); 9 e 0 sem função (slots param no 8).
- Alias mentiroso: `inventory` diz "I; Y alias", mas Y é
  `suboptions`=HOLD_DPAD_DOWN e I é HOLD_L1_R1 — saídas diferentes,
  não alias. Corrigir label ou unificar.
- Duplicações benignas mas que confundem prompt futuro: C/Mouse4/Mouse3
  todos R3; X/LEFT/vírgula todos D-pad esquerda; Z/DOWN D-pad baixo;
  T a pé = L2, o mesmo de RMB mirar (falar = mirar pelo pad).
- SPACE não conflita: camada específica vence o `jump` a pé
  (freio de mão/hop/tiro aéreo). OK, mas é resolução implícita — o
  inventário v22 documenta; o perfil sozinho não.

### 6. Mapa: índice no D-pad direita — CUMPRIDO
- `menu_mode` (só com detecção viva, `in_menu==1`): setas e WASD viram
  D-pad real em qualquer camada, →/D abre o índice, L2/R2 cortados,
  macro de arma cancelada sem retomar, scroll vira zoom. É o item mais
  próximo de prompt-following da v24.
- Buraco: sem detecção (outra edição, hook off, `use==0`), `menu_mode=0`
  e o índice volta a depender da camada — em veículo RIGHT não abre.
  O fix do mapa depende do mesmo hook que a coleta tenta provar.

### 7. Retorno do menu PS sem layer presa — CUMPRIDO, COM CUSTO DECLARADO
- `set_overlay_locked`: entrar/sair suprime tudo que estava segurado,
  cancela macro, sai da camada manual para sempre e, na volta, só restaura
  veículo se a detecção disser `in_vehicle==1`; desconhecido/a pé = foot.
  Nada fica preso; S nunca volta como L2 por engano. Correto.
- Custo: camada manual (END) morre a cada ida ao menu PS — se a detecção
  estiver morta, Miguel refaz END toda vez. É o proxy documentado, mas é
  atrito real e deve constar no README de teste, não só no código.
- Evidência: `g_evidence_announced` só reseta quando o title deixa de ser
  o do hook. Se entrar `unsupported` e depois o estado melhorar na mesma
  sessão, não há segundo toast com a versão provada. Menor, mas é a foto
  que o Miguel vai mandar — que ela não seja a última palavra por bug de
  latch.

### 8. Um dono do input — NÃO CUMPRIDO DE VERDADE
- Teclado/mouse têm dono único no engine (owner por dispositivo, rejeita
  o segundo) e DualSense físico pausa o virtual (`ds_auto_off`) com raw
  desligado no pause. Bom.
- Mas Xbox/volante é **somado por cima** do KBM todo frame
  (`kbm_pad_merge`) sem arbitragem nem quiet period: dois donos
  simultâneos, exatamente o que TrueKeys (`host_pad=auto`) e larp
  (suprimir o concorrente) mandam evitar. Se Miguel encostar no controle
  Xbox com KBM ativo, os dois dirigem.
- Sem detecção de caminho concorrente: se um dia o inject de prompt/ação
  ligar, nada cala o pad virtual nas ações cobertas. A arquitetura de
  claim/supressão precisa nascer antes do primeiro ícone, não depois.

### 9. Fail-closed — CUMPRIDO (o ponto forte da v24)
- Gate de ícone: title+versão+FW+aprovação+kill antes de overlay;
  +backup+sinal+assinatura antes de native; desconhecido = coleta.
  Versão só inferida com title PPSA38500 e estado pós-match de bytes
  (detect/blocked/attached/active), com proveniência nomeada
  (`camera_code_match`), nunca como leitura de string. `unsupported`
  não infere. FW em BCD 0x1423 coerente com os limites 0x1400–0x1442.
- Coleta não escreve no jogo; toast/log/JSON dizem o que falta com -1
  explícito. É a correção honesta do furo da v23.
- Ressalva: `blocked` prova os bytes da câmera mas significa cave ocupada
  por outro patch — versão inferida continua válida, porém qualquer
  passo futuro de escrita herdaria um ambiente já patcheado; o gate de
  ícone não registra esse fato na evidência.

### 10. Rollback v23 — EXISTE, MAS FORA DA ENTREGA
- `app-v23/entrega/v23/` está intacta (PKG 01.023.000 + ELF + zip) e o
  relatório afirma hash conferido. Porém a entrega v24 não carrega o
  PKG v23 nem instrução de downgrade; voltar = reinstalar pacote de
  versão menor por cima de 01.024.000, caminho não testado no stack dele
  (kstuff/ShadowMountPlus podem recusar downgrade). Rollback de verdade
  precisa de instrução testável ou do artefato junto.

## Conflitos/duplicações/teclas mortas (resumo acionável)
1. Estágio E `"triangle_l1_cross"` × perfil E=TRIANGLE puro — contradição.
2. E=F=TRIANGLE; Q=R=SQUARE (veículo); V=R=SQUARE (a pé); T=RMB=L2.
3. Label "Y alias" de I é falso (saídas distintas).
4. Sem tecla: weapon_hand + 5 ações de mod. Mortas: RMB veículo/moto/
   passageiro, B a pé, RIGHT gameplay em veículo, 9/0.
5. Xbox/volante merge sem arbitragem = segundo dono permanente.
6. Keycap fixo por estágio, não por binding — nasce desalinhado do
   modelo TrueKeys/larp que as análises recomendam.
7. Latch do toast de evidência não reanuncia se o estado melhorar.

## Condição para aprovar a próxima
Não é mais coleta: é (a) resolver a contradição do prompt E com sinal
real do console, (b) um prompt trocado de verdade (triângulo→F) com
kill/rollback provados, keycap seguindo binding, e (c) claim de dono
único calando o pad nas ações cobertas. Até lá, toda versão nova deve
se chamar etapa — nunca ícone entregue.
