# Changelog — LUNA KBM VI

## v91 — roda de armas por toque (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v91` + trava no engine: escolher arma exigia segurar o Tab a visita inteira à roda enquanto rola o scroll/move o mouse. Mirar (v87), correr (v88), andar (v89) e agachar (v90) por toque tiraram os outros segurar; a roda de armas era o último prendendo um dedo durante uma escolha. A v91 é a preferência de acessibilidade salva no console (`weapon_wheel_toggle=0/1` na config global, padrão 0 = segurar o Tab, identidade com a v90), restaurada no boot: ligado, um toque no Tab trava a roda aberta (L1) e outro toque fecha/equipa, inclusive ainda apertado; scroll fica dentro da roda travada e a mira crua continua bloqueada com a roda aberta, igual ao Tab segurado. A trava só existe onde o Tab é só L1 (saída exata L1: a pé, veículo, bicicleta, avião, passageiro); menu/mapa, ponteiro e mouse-dpad nunca travam. Toque que forma chord Ctrl+Tab/Shift+Tab não é toque de roda: sem flip com o modificador já segurado e flip revertido se o chord se forma depois; chord vivo silencia a trava. Troca de camada, desconectar, soltar tudo e trocar a preferência no meio de um segurar limpam a trava; L1 de outra tecla é preservado no toque que fecha. Botões ligar/desligar na tela do teste, endpoint token-gated `/api/weapon_wheel_toggle`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `wheel_latched`, `save_pending`. API expõe `v35.v91`; UI ganha a linha **roda de armas por toque v91** (e o rótulo da linha v90 foi corrigido); host = `not_collected`.
- Desligado é identidade com a v90; nenhum filtro novo na mira crua 1:1. Limite honesto: só onde o Tab é L1 puro; a prova é ligar, tocar o Tab, soltar e ver `wheel_latched` com a roda aberta, tocar de novo e fechar/equipar.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.109.0; PKG 01.091.000 bloqueado pela verificação de risco da ferramenta local de empacotamento (não executada).

## v90 — agachar por toque (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v90` + trava no engine: agachar/sigilo a pé exigia segurar o Ctrl a travessia inteira. Mirar (v87), correr (v88) e andar (v89) por toque tiraram os outros segurar; o agachar era o último prendendo um dedo. A v90 é a preferência de acessibilidade salva no console (`crouch_toggle=0/1` na config global, padrão 0 = segurar o Ctrl, identidade com a v89), restaurada no boot: ligado, um toque no Ctrl a pé trava o agachar (Circle) e outro toque levanta, inclusive ainda apertado. A trava só existe a pé onde o Ctrl é só agachar (saída exata Circle); veículo/passageiro/natação/bicicleta/moto/avião/barco/mapa mantêm o Ctrl deles e nunca travam. Toque que forma chord Ctrl+tecla (Ctrl+Tab arma, Ctrl+M menu) não é toque de agachar: sem flip com a tecla do chord já segurada e flip revertido se o chord se forma depois; chord vivo silencia a trava igual silencia o Ctrl segurado. Menu, modo ponteiro, mouse-dpad, troca de camada, desconectar, soltar tudo e trocar a preferência no meio de um segurar limpam a trava; Circle de outra tecla é preservado no toque que levanta. Botões ligar/desligar na tela do teste, endpoint token-gated `/api/crouch_toggle`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `crouch_latched`, `save_pending`. API expõe `v35.v90`; UI ganha a linha **agachar por toque v90**; host = `not_collected`.
- Desligado é identidade com a v89; nenhum filtro novo na mira crua 1:1. Limite honesto: só a pé e só Ctrl mapeado para Circle puro; a prova é ligar, tocar o Ctrl, soltar e ver `crouch_latched` agachado, tocar de novo e levantar.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.108.0; PKG 01.090.000 e GitHub aguardando ok do Miguel.

## v89 — andar por toque (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v89` + trava no engine: andar para a frente a pé exigia segurar o W a travessia inteira. Com mirar por toque (v87) e correr por toque (v88), uma mão ainda ficava presa no teclado; jogar só com o mouse não era possível. A v89 é a preferência de acessibilidade salva no console (`walk_toggle=0/1` na config global, padrão 0 = segurar o W, identidade com a v88), restaurada no boot: ligado, um toque no W a pé trava o andar para a frente e outro toque solta, inclusive ainda apertado. Apertar o S cancela a trava na hora e o S anda para trás normal; A/D combina com a trava (diagonal funciona). A trava só existe a pé onde o W é só frente (saída exata LS_UP); W de veículo (acelerar), passageiro, natação, bicicleta, moto, avião, barco e mapa mantém o trabalho deles e nunca trava — acelerar sozinho no carro é recusado por construção. Menu, modo ponteiro, mouse-dpad, troca de camada, desconectar, soltar tudo e trocar a preferência no meio de um segurar limpam a trava; toque que forma chord Ctrl/Shift+W não é toque de andar; frente de outra tecla (seta cima) é preservada no toque que solta. Com correr por toque junto, o andar travado conta como movimento e o correr pulsa/re-pulsa. Botões ligar/desligar na tela do teste, endpoint token-gated `/api/walk_toggle`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `walk_latched`, `save_pending`. API expõe `v35.v89`; UI ganha a linha **andar por toque v89**; host = `not_collected`.
- Desligado é identidade com a v88; nenhum filtro novo na mira crua 1:1. Limite honesto: só a pé e só o W (seta cima não trava); a prova é ligar, tocar o W, soltar e ver `walk_latched` andando, tocar de novo ou apertar o S e parar.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.107.0; PKG 01.089.000 e GitHub aguardando ok do Miguel.

## v88 — correr por toque (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v88` + trava no engine: correr a pé exigia segurar o Shift a travessia inteira — difícil com pegada fraca ou uma mão só, e nenhum ajuste de sensibilidade/tick muda isso. A v88 é a preferência de acessibilidade salva no console (`sprint_toggle=0/1` na config global, padrão 0 = segurar o Shift, identidade com a v87), restaurada no boot: ligado, um toque no Shift a pé trava o correr e outro toque solta, inclusive ainda apertado. Como o Shift realmente corre aqui (lido do engine): perfis genéricos seguram L3; o GTA VI a pé usa L3+RUN_PULSE, clique momentâneo de L3 moldado pelo `shift_mode` (1 = um clique de 120 ms, 2 = clique duplo, 0 = segurar). A trava é o estado lógico de Shift segurado: emite exatamente o que o Shift segurado emitiria e, quando o movimento (re)começa, re-pulsa o L3, porque jogo de pulso cancela o próprio correr quando o analógico para — a trava segue o correr real, nunca anuncia correr que o jogo já soltou. A trava só existe a pé onde o Shift é só correr (L3 puro ou L3+RUN_PULSE); veículo/passageiro/natação/bicicleta/moto/avião mantêm o Shift deles e nunca travam. Menu, modo ponteiro, troca de camada, desconectar, soltar tudo e trocar a preferência no meio de um segurar limpam a trava; um toque que vira chord Shift+tecla (Shift+Tab, Shift+M) não é toque de correr e é revertido; um L3 de outra tecla é preservado no toque que solta. Botões ligar/desligar na tela do teste, endpoint token-gated `/api/sprint_toggle`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `sprint_latched`, `save_pending`. API expõe `v35.v88`; UI ganha a linha **correr por toque v88**; host = `not_collected`.
- Correção achada pelo teste v88: o corte do L3 do pulso (`mask &= ~KBM_BTN_L3` sem cast) apagava os bits altos do mask — as direções WASD do analógico esquerdo — depois de 120 ms de Shift segurado no modo pulso. Com a trava mantendo o RUN_PULSE presente, isso viraria perda permanente de movimento; corrigido com cast `uint64_t` e regressão no teste (desligado também ganha o WASD certo após o pulso; é a única diferença do desligado para a v87).
- Limite honesto: só a pé; no GTA de pulso, o toque que solta corta o estado da bridge na hora e garante que o movimento não re-dispara o correr — parar o personagem no ato quem prova é o console do Miguel. Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.106.0; PKG 01.088.000 e GitHub aguardando ok do Miguel.

## v87 — mirar por toque (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v87` + trava no engine: mirar a pé exigia segurar o botão direito a briga inteira — difícil com pegada fraca, switch de mira gasto (v77) ou uma mão só, e nenhum ajuste de sensibilidade/tick muda isso. A v87 é a preferência de acessibilidade salva no console (`aim_toggle=0/1` na config global, padrão 0 = segurar para mirar, identidade exata com a v86), restaurada no boot: ligado, um toque no botão direito a pé trava a mira (L2) e outro toque solta, com sensibilidade ADS, zoom no scroll e a flag ADS da mira crua seguindo a trava, não o botão solto. A trava só existe a pé onde o botão direito realmente é mirar (L2); menu, modo ponteiro, troca de camada, desconectar e soltar tudo limpam a trava, então a mira nunca fica presa atravessando contexto, e um L2 de outra tecla é preservado no toque que solta. Botões ligar/desligar na tela do teste, endpoint token-gated `/api/aim_toggle`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `aim_latched`, `save_pending`. API expõe `v35.v87`; UI ganha a linha **mirar por toque v87**; host = `not_collected`.
- Desligado é identidade exata com a v86; nenhum filtro novo na mira crua 1:1. Limite honesto: só a pé (veículo/passageiro/natação mantêm o botão direito deles); a prova é ligar, tocar para mirar, soltar o botão e ver `aim_latched` com a mira firme, tocar de novo e soltar.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.105.0; PKG 01.087.000 e GitHub aguardando ok do Miguel.

## v86 — modo TV legível (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v86`: a tela do teste cresceu para dezenas de linhas lidas do sofá, e o A+/A− da v30 guarda a fonte só no navegador (localStorage), sem contraste e sem garantia de voltar no próximo boot. A v86 é a preferência de acessibilidade salva no console (`tv_readable=0/1` na config global, padrão 0 = tela igual à v85), restaurada no boot antes de a tela ser servida: ligado aplica fonte 140%, fundo preto, texto/bordas brancas e botões maiores na tela do teste; desligado é identidade exata com a v85. Botões ligar/desligar na tela, endpoint token-gated `/api/tv_readable`; salvar falho fica `save_pending` nomeado com retry pelo loop de config suja, nunca finge que salvou. Vereditos: `off_saved`, `on_saved`, `on_restored`, `save_pending`. API expõe `v35.v86`; UI ganha a linha **modo TV legível v86**; host = `not_collected`.
- Só exibição: nenhum input, gate ou filtro novo, mira crua 1:1 idêntica à v85. Limite honesto: o A+/A− do navegador continua por cima; a prova é ligar, reiniciar o PS5 e ver `on_restored` com a fonte grande sem tocar em nada.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.104.0; PKG 01.086.000 e GitHub aguardando ok do Miguel.

## v85 — tempo até jogar (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v85`: a v81 diz o que falta agora, a v83 prova que a sessão continua pronta e a v84 cronometra a recuperação, mas nada media a **primeira viagem** — quanto tempo do abrir a tela do teste até a mira crua ficar pronta, e qual portão de partida segurou mais tempo. Partida plug and play de 40 s e briga de 12 min com um portão liam igual. A v85 amostra o mesmo feed da v83/v84 (uptime do bridge + veredito v81) e cronometra dois marcos desde a primeira amostra observada: primeiro jogável (mesmo em fallback) e primeira mira crua, acumulando os segundos de espera por portão (dwell do primeiro bloqueio) para nomear o portão mais lento com o custo dele. Já pronto na primeira amostra ou gap > 120 s antes de ficar pronto = `ready_start_unobserved`, nenhum tempo inventado; dwell só é creditado em intervalo observado, nunca através do gap; uptime andando para trás = bridge reiniciou, contadores recomeçam; jogável em fallback é marco próprio, nunca contado como mira crua. Vereditos: `waiting_startup`, `waiting_long` (> 600 s esperando), `startup_fast` (≤ 180 s), `startup_ok`, `startup_slow` (> 600 s, portão mais lento nomeado), `ready_start_unobserved`. API expõe `v35.v85`; UI ganha a linha **tempo até jogar v85**; host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita no jogo): nada lançado/aplicado, nenhum filtro novo, mira crua 1:1 idêntica à v84. Limite honesto: o cronômetro começa na primeira amostra observada (abrir a tela do teste antes de começar); fechar a tela por > 120 s antes de ficar pronto anula os marcos (nomeado), não a sessão.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.103.0; PKG 01.085.000 e GitHub aguardando ok do Miguel.

## v84 — tempo de recuperação (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v84`: a v83 conta as interrupções da mira crua e nomeia o motivo, mas nada media **quanto tempo** o jogador fica sem mira crua até ela voltar — replug de USB que se recupera em 5 s lia igual a queda que exige reiniciar na mão depois de 5 min. A v84 amostra o mesmo feed da v83 (uptime do bridge + veredito v81) e cronometra cada perda observada de `ready_raw` até a mira crua voltar: quedas, recuperações, última/pior recuperação, tempo total fora e motivo da queda. Partida (nunca esteve pronto) não é episódio de recuperação; gap > 120 s no meio anula o cronômetro (`recovery_unobserved`/`down_unobserved`, nenhum tempo inventado); uptime andando para trás = bridge reiniciou, contadores recomeçam; jogável em fallback continua "fora" até a mira crua 1:1 voltar. Vereditos: `ready_no_interruption`, `down_now`, `down_long` (> 60 s fora, não está se recuperando sozinho), `recovered_fast` (≤ 10 s), `recovered`, `recovered_slow` (> 60 s), `waiting_ready`, `fallback_session`. API expõe `v35.v84`; UI ganha a linha **tempo de recuperação v84**; host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita no jogo): nada lançado/aplicado, nenhum filtro novo, mira crua 1:1 idêntica à v83. Limite honesto: o cronômetro só é provado enquanto a tela do teste consulta a API; fechar a tela por > 120 s no meio da queda anula a medição (nomeado), não a sessão.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.102.0; PKG 01.084.000 e GitHub aguardando ok do Miguel.

## v83 — estabilidade da sessão (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v83`: a v81 diz "pronto agora" e a v82 dobra o diagnóstico em 1 botão, mas nada provava que a sessão **continua** pronta — mira crua caindo, USB replugado ou GTA fechando depois de 3 min lia igual a uma sessão limpa de 30 min. A v83 amostra uptime do bridge + veredito v81 a cada consulta da API e mede a sequência contínua de `ready_raw`, a maior sequência, tempo pronto observado, interrupções (perda observada da mira crua, primeiro bloqueio nomeado) e gaps de observação. Gap > 120 s entre consultas quebra a sequência provada e conta como tempo não observado, nunca como estável; uptime andando para trás = bridge reiniciou, contadores recomeçam e o restart é contado; `stable_30min` só com 1800 s contínuos provados de mira crua; jogável em fallback é veredito próprio (`fallback_session`), nunca "estável". API expõe `v35.v83`; UI ganha a linha **estabilidade da sessão v83**; host = `not_collected`.
- Só leitura no `kbm_api` (sem provider novo, sem escrita no jogo): nada lançado/aplicado, nenhum filtro novo, mira crua 1:1 idêntica à v82. Limite honesto: a sequência só é provada enquanto a tela do teste consulta a API; fechar a tela por > 120 s quebra a prova (gap nomeado), não a sessão.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.101.0; PKG 01.083.000 e GitHub aguardando ok do Miguel.

## v82 — diagnóstico em 1 botão (faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v82`: a v80 consolidou a qualidade PC e a v81 a partida, mas quando algo dá errado o jogador ainda fotografava 80 linhas ou exportava um JSON grande. A v82 dobra partida (v81) + qualidade (v80) + guarda de combo (v63) + estado honesto dos ícones (`renderer_ready`) num veredito só, primeiro problema primeiro (`blocked_startup` > `quality_fault` > `combo_collect_only` > `ready_with_warnings` > `playable_icons_pending` > `all_ready` só com renderer provado), um único próximo passo em português simples vindo do módulo dono do problema, e um `share_text_pt` curto colável (ASCII, uma linha por parte, caracteres de controle neutralizados). Parte nunca coletada lê `not_collected`; tudo bom com `renderer_ready=0` é `playable_icons_pending`, nunca completo fingido. API expõe `v35.v82`; UI ganha a linha **diagnóstico em 1 botão v82** + botão **Copiar diagnóstico (1 botão)** com fallback; host = `not_collected`.
- Só leitura dos diagnósticos existentes no `kbm_api` (sem provider novo, sem escrita no jogo): nada lançado/aplicado, nenhum filtro novo, mira crua 1:1 idêntica à v81.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.100.0; PKG 01.082.000 e GitHub aguardando ok do Miguel.

## v81 — pronto para jogar em 1 olhar (abre a faixa plug-and-play v81–99)

- Novo módulo puro `kbm_v81` + provider no bridge: a resposta de partida ("posso jogar? o que falta?") estava espalhada entre stage, código de bloqueio, status e 80 linhas de diagnóstico. A v81 dobra os 7 portões de partida (USB capturado, teclado provado, mouse provado, DualSense virtual ativo, físico desligado/confirmado, GTA aberto, mira crua ativa) num veredito só, nomeando o **primeiro bloqueio** na ordem de jogo (pausado > USB > teclado > mouse > virtual > outro título > fallback manual > abrindo > físico desligar > esperando GTA > físico ainda ligado > mira em fallback > `ready_raw`), estado por portão (ok/esperando/alerta/bloqueado — portão nunca provado nunca é ok) e **um único próximo passo** em português simples. GTA já aberto com físico ligado vira alerta (`ready_physical_on`), sem exigir Enter retroativo; GTA aberto sem mira crua é `ready_fallback` (jogável, degradado), nunca fingido como 1:1. Só leitura dos gates reais do teste guiado/runtime: nenhum gate afrouxado, nada lançado/aplicado pelo módulo, mira crua idêntica à v80. API expõe `v35.v81`; UI ganha a linha **pronto para jogar v81**; host = `not_collected`.
- **Correção de deadlock (tela do teste congelava a bridge):** os summaries rodam sob o lock da API, que no bridge é o próprio `g_lock`; o summary da v69 retomava o `g_lock` (mutex não-recursivo) ao ler o DPI informado — a primeira consulta de estado da tela `/test` travaria a bridge inteira no console. Agora lê direto sob o lock já segurado, com teste de regressão que audita o corpo de `api_v69_summary`/`api_v81_summary` e recusa `pthread_mutex_lock(&g_lock)` dentro deles.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.99.0; PKG 01.081.000 e GitHub aguardando ok do Miguel.

## v80 — qualidade PC consolidada (fecha a faixa v66–80)

- Novo módulo puro `kbm_v80`: a v66–v79 medem cada uma uma coisa (cadência do tick, idade do movimento, DPI medido, linearidade, tremor parado, switches do clique/mirar, roda, sensor no flick, tecla W) e imprimem 14 linhas; faltava a resposta única. A v80 dobra os 10 testes julgados num veredito só: cada check classificado limpo/alerta/defeito/inconclusivo/faltando pelo veredito do próprio módulo (faltando = nunca rodou, sessão recusada, aquecendo ou veredito desconhecido — nunca contado como limpo); DPI medido só é limpo se concordar com o informado que a câmera usa (|desvio| ≤10%), senão alerta nomeando aplicar o DPI medido. Veredito geral fail-closed: `pc_quality_fault` (qualquer defeito, pior nomeado por impacto: mirar/clique/W primeiro), `pc_quality_warn`, `pc_quality_incomplete` (falta teste ou inconclusivo, sem nada ruim achado), `pc_quality_ok` (10/10 limpos), `not_collected` sem provider (host). `next_action_pt` nomeia exatamente um próximo passo em português simples.
- Só leitura dos diagnósticos existentes no `kbm_api` (sem provider/callback novo no bridge, sem escrita no jogo): nada aplicado, nenhum filtro novo, mira crua 1:1 idêntica à v79. API expõe `v35.v80` com contagens, estado por check, pior item e próximo passo; UI ganha a linha **qualidade PC v80**; host = `not_collected` com os 10 checks faltando.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.98.0; PKG 01.080.000 e GitHub aguardando ok do Miguel.

## v79 — teste de saúde do teclado / tecla W (qualidade PC)

- Novo módulo puro `kbm_v79` + sessão guiada na tela `/test`: a v69 mede o DPI, a v70 a linearidade, a v71–v73 o tick, a v74 o tremor parado, a v75/v77 os switches do mouse, a v76 a roda e a v78 o sensor no flick, mas nada media o **teclado**. W gasto de teclado genérico tem chatter (um toque virando dois: personagem anda aos trancos, menu pula) ou solta sozinho segurando (personagem para de andar, carro corta a aceleração no meio) — exatamente o "movimento inconsistente", e nenhum ajuste de sensibilidade/mapeamento conserta contato morrendo. Agora: iniciar, segurar o W ~3 s (como andando/acelerando), soltar e tocar o W 10 vezes devagar (1 por segundo); conclui sozinho com janela de conferência após o 10º toque. Alimentado pelo conjunto real de teclas (NKRO quando decodificado, slots boot senão), reduzido a W/outra tecla; nada é suprimido — W na tela do teste continua entrada normal.
- Veredito honesto fail-closed pelos eventos crus do W: `key_clean`, `chatter_suspected` (≥2 toques extras ≤120 ms depois de soltar), `key_dropout_suspected` (≥2 soltadas curtas segurando), `key_fault_suspected` (os dois), `inconclusive_repeat` (um evento só pode ser o dedo). Portões nomeados: `refused_released_early`, `refused_too_fast`, `refused_other_key` (outra tecla/modificador entrou, inclusive tecla suprimida pelo guided/hotkey, vista nos slots boot originais), `refused_no_hold`, `refused_timeout`, `refused_tap_held`, `refused_incomplete`. Nada aplicado — nenhum debounce no teclado (comeria toque rápido legítimo e adicionaria latência ao movimento); o conserto nomeado na tela é físico (limpar/trocar o teclado ou remapear o movimento para uma tecla sã). Endpoint token-gated `/api/key_test` só diagnóstico; API expõe `v35.v79`; UI ganha a linha **teclado W v79** + botões iniciar/parar/cancelar; log `v79 key ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.97.0; PKG 01.079.000 e GitHub aguardando ok do Miguel.

## v78 — teste de flick rápido / sensor (qualidade PC)

- Novo módulo puro `kbm_v78` + sessão guiada na tela `/test`: a v69 mede o DPI, a v70 a linearidade, a v74 o tremor parado e a v75–v77 os switches/roda, mas nada olhava **dentro** do flick rápido. Mouse genérico a 125 Hz com delta de 8 bits bate no teto de 127 counts por report: flick forte satura report atrás de report e os counts acima do teto somem — a câmera gira menos do que a mão moveu, exatamente no giro. Sensor fraco também inverte no meio do flick (spin-out). Agora: iniciar, 5 flicks horizontais rápidos (pode ir e voltar, pausa curta entre eles); conclui sozinho. Rajadas pequenas de reposicionamento são ignoradas, não julgadas.
- Veredito honesto fail-closed pelos deltas crus: `flick_clean`, `clipping_suspected` (≥2 flicks com ≥3 reports no teto 127/−128), `spinout_suspected` (≥2 reports contra o sentido do flick depois de velocidade real), `flick_fault_suspected` (os dois), `inconclusive_repeat` (um evento só pode ser a mão). Portões nomeados: `refused_too_slow`, `refused_drift`, `refused_no_flick`, `refused_timeout`, `refused_incomplete`. Nada aplicado — nenhum filtro de compensação na mira crua 1:1 (count perdido não se inventa); o conserto nomeado na tela é físico (baixar DPI no mouse/subir polling, limpar sensor, trocar superfície/mouse). Endpoint token-gated `/api/flick_test` só diagnóstico; API expõe `v35.v78`; UI ganha a linha **flick rápido v78** + botões iniciar/parar/cancelar; log `v78 flick ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.96.0; PKG 01.078.000 e GitHub aguardando ok do Miguel.

## v77 — teste de saúde do botão de mirar / direito (qualidade PC)

- Novo módulo puro `kbm_v77` + sessão guiada na tela `/test`: a v75 mede o switch do clique esquerdo (atirar) e a v76 o encoder da roda, mas o botão **direito** é o que fica segurado mirando (ADS) — switch direito gasto solta a mira sozinho segurando ou entra de novo sozinho ao soltar, exatamente o "câmera/mira inconsistente", e nenhum ajuste de DPI (v69), linearidade (v70) ou tick (v66–v73) conserta switch. Agora: iniciar, segurar o botão direito ~3 s (como mirando), soltar e clicar com o direito 10 vezes devagar (1 por segundo); conclui sozinho com janela de conferência após o 10º clique. Só o bit do botão direito é julgado; outro botão (inclusive o esquerdo sozinho) recusa com nome.
- Veredito honesto fail-closed pelos eventos crus do botão direito: `aim_clean`, `aim_bounce_suspected` (≥2 pressões extras ≤120 ms depois de soltar), `aim_dropout_suspected` (≥2 soltadas curtas segurando a mira), `aim_fault_suspected` (os dois), `inconclusive_repeat` (um evento só pode ser o dedo). Portões nomeados: `refused_released_early`, `refused_too_fast`, `refused_other_button`, `refused_no_hold`, `refused_timeout`, `refused_click_held`, `refused_incomplete`. Nada aplicado — nenhum debounce na mira (comeria toque rápido legítimo de mirar); o conserto nomeado na tela é físico (limpar/trocar o mouse ou passar mirar para um botão são). Endpoint token-gated `/api/aim_test` só diagnóstico; API expõe `v35.v77`; UI ganha a linha **saúde do botão de mirar v77** + botões iniciar/parar/cancelar; log `v77 aim ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.95.0; PKG 01.077.000 e GitHub aguardando ok do Miguel.

## v76 — teste de saúde da roda do mouse (qualidade PC)

- Novo módulo puro `kbm_v76` + sessão guiada na tela `/test`: a v69 mede o DPI, a v70 separa aceleração do hardware, a v71–v73 tratam o degrau do tick, a v74 mede o tremor parado e a v75 mede o switch do clique, mas nada separava encoder de roda gasto de ajuste de arma/zoom. No GTA a roda troca de arma (sem mirar) e dá zoom (mirando), então estalo para trás no meio do giro (arma pula pro lado errado, zoom inverte) ou estalo dobrado (pula uma arma, zoom pula dois) parecem "scroll inconsistente". Agora: iniciar, girar devagar (1 estalo por segundo) 10 estalos num sentido e 10 de volta no contrário — o primeiro sentido visto define a primeira metade, para cima ou para baixo tanto faz; conclui sozinho com janela de conferência após o último estalo.
- Veredito honesto fail-closed pelos deltas crus da roda, nas mesmas unidades que o motor consome: `scroll_clean`, `reverse_suspected` (≥2 estalos contra o sentido da metade), `double_suspected` (≥2 extras: report com 2–3 passos num estalo devagar, ou estalo extra ≤120 ms depois do pretendido), `scroll_fault_suspected` (os dois), `inconclusive_repeat` (um evento só pode ser o dedo balançando a roda). Portões nomeados: `refused_too_fast` (estalos pretendidos a 121–349 ms ou report com >3 passos — rápido demais para separar do defeito), `refused_button_pressed`, `refused_no_scroll`, `refused_timeout`, `refused_extra_steps`, `refused_incomplete`. Nada aplicado — nenhum filtro/debounce de scroll entra (comeria giro rápido legítimo); o conserto nomeado na tela é físico (limpar/trocar o mouse ou tirar arma/zoom da roda). Endpoint token-gated `/api/scroll_test` só diagnóstico; API expõe `v35.v76`; UI ganha a linha **saúde da roda v76** + botões iniciar/parar/cancelar; log `v76 scroll ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.94.0; PKG 01.076.000 e GitHub aguardando ok do Miguel.

## v75 — teste de saúde do clique (qualidade PC)

- Novo módulo puro `kbm_v75` + sessão guiada na tela `/test`: a v69 mede o DPI, a v70 separa aceleração do hardware, a v71–v73 tratam o degrau do tick e a v74 mede o tremor parado, mas nada separava switch gasto de mouse genérico (um clique virando dois, botão soltando sozinho segurando — tiro/mira cortando) de ajuste de mira. Agora: iniciar, segurar o botão esquerdo ~3 s, soltar e clicar 10 vezes devagar (1 por segundo); conclui sozinho com janela de conferência após o 10º clique.
- Veredito honesto fail-closed pelos eventos do botão cru: `click_clean`, `bounce_suspected` (≥2 pressões extras ≤120 ms depois de soltar), `hold_dropout_suspected` (≥2 soltadas curtas segurando), `click_fault_suspected` (os dois), `inconclusive_repeat` (um evento só pode ser o dedo). Portões nomeados: `refused_released_early`, `refused_too_fast` (rápido demais para separar do defeito), `refused_other_button`, `refused_no_hold`, `refused_timeout`, `refused_click_held`, `refused_incomplete`. Nada aplicado — nenhum debounce na mira (comeria clique rápido legítimo); o conserto nomeado na tela é físico (limpar/trocar o mouse ou usar botão são para atirar/mirar). Endpoint token-gated `/api/click_test` só diagnóstico; API expõe `v35.v75`; UI ganha a linha **saúde do clique v75** + botões iniciar/parar/cancelar; log `v75 click ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.93.0; PKG 01.075.000 e GitHub aguardando ok do Miguel.

## v74 — teste de tremor do mouse parado (qualidade PC)

- Novo módulo puro `kbm_v74` + sessão guiada na tela `/test`: a v69 mede o DPI, a v70 separa aceleração do hardware e a v71–v73 tratam o degrau do tick, mas nada separava câmera tremendo/andando sozinha por sensor/superfície (mouse genérico em superfície ruim gera counts parado) de DPI/tick. Agora: iniciar, tirar a mão do mouse por ~3 s (0,5 s de graça para a mão sair), concluir sozinho ou parar.
- Veredito honesto fail-closed pelo formato dos counts crus: `still_clean` (0 ou quase), `jitter_low`/`jitter_high` (oscila: líquido pequeno vs total, por counts/s), `drift_suspected` (líquido é a maior parte do total: anda sozinho num sentido), `inconclusive_repeat` no meio. Portões nomeados: report grande ou total enorme = `refused_moved` (encostou), janela curta = `refused_too_short`, longa = `refused_too_long`. Nada aplicado — nenhum filtro/deadzone novo na mira crua 1:1; o conserto nomeado na tela é físico (trocar superfície/mousepad, limpar o sensor, levantar menos). Endpoint token-gated `/api/jitter_test` só diagnóstico; API expõe `v35.v74`; UI ganha a linha **tremor do mouse v74** + botões iniciar/parar/cancelar; log `v74 jitter ...`; host = `not_collected`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.92.0; PKG 01.074.000 e GitHub aguardando ok do Miguel.

## v73 — anti-judder lembrado entre boots (qualidade PC)

- Novo módulo puro `kbm_v73`: o anti-judder da v71/v72 era **só nesta sessão** — quem ligou porque o mouse genérico de 125 Hz andava em degrau tinha que abrir o F10/F11 e ligar de novo a cada reboot, o contrário de plug and play. Agora a preferência fica salva na config (`anti_judder=0/1`, padrão 0 = mira crua 1:1 idêntica à v72) e é restaurada antes do primeiro flush do boot.
- Ligar/desligar salva na hora; se salvar falhar, o estado fica `save_pending` nomeado na tela e o loop de config suja tenta de novo sozinho — nunca finge que salvou. Salvo × agora divergindo é sempre visível. Config antiga sem a chave continua desligada.
- API expõe `v35.v73`; UI `/test` ganha a linha **anti-judder lembrado v73** (veredito, salvo, agora, voltou do boot anterior) e o botão vira **Ligar anti-judder (fica salvo)**; log `v73 judderpref ...` e `v73 anti-judder restored=on/off` no boot.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.91.0; PKG 01.073.000 e GitHub aguardando ok do Miguel.

## v72 — anti-judder adaptativo ao polling medido (qualidade PC)

- Novo módulo puro `kbm_v72`: o anti-judder da v71 espalhava o lote supondo mouse genérico de 125 Hz (um lote a cada 8 ms). Em mouse de 250/500/1000 Hz não há lote para espalhar, mas a v71 ainda segurava counts por 2 batimentos a 250 Hz — atraso à toa; em mouse mais lento que 125 Hz, 8 ms espalhava de menos e o degrau ficava. Agora o intervalo vem do polling **medido** (v47: gap p50 em grade de 500 µs, senão a classe medida), com evidência fresca de até 10 s; sem medição, vale a suposição declarada de 125 Hz (`source=assumed_125`, nunca disfarçada de medida).
- Histerese anti-oscilação: intervalo novo longe do adotado (>12,5%) só é adotado depois de 500 ms estável, então jitter do gap não faz o K piscar entre flushes. K = batimentos por intervalo medido, 1–4: mouse 250 Hz + injetor 250 Hz → K=1 identidade (nada segurado); mouse ~62 Hz → intervalo até 16 ms, K=4, e o teto de idade do pendente cresce junto (intervalo + 4 ms, máx. 20 ms) em vez do corte fixo de 12 ms da v71.
- Anti-judder continua **opcional e desligado por padrão**, só nesta sessão; desligado é identidade exata, mira crua 1:1. Counts conservados exatamente (mesmo `kbm_v71_step_ex`), flick/reversão sem atraso. API expõe `v35.v72`; UI `/test` ganha a linha **anti-judder adaptativo v72** (veredito, fonte, intervalo, K, classe/gap medidos); log `v72 adaptjudder ...`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.90.0; PKG 01.072.000 e GitHub aguardando ok do Miguel.

## v71 — anti-judder opcional (desligado por padrão, qualidade PC)

- Novo módulo puro `kbm_v71`: mouse genérico 125 Hz entrega um lote a cada 8 ms e o injetor bate a 250 Hz (4 ms), então a câmera crua anda lote, zero, lote, zero — degrau visível mesmo com DPI certo (v69), sensor linear (v70), tick na grade (v66) e lote fresco (v67). Agora há anti-judder **opcional, desligado por padrão**: desligado é identidade exata, mira crua 1:1 igual à v70.
- Ligado pelo botão na tela do teste (endpoint token-gated `/api/anti_judder`, só nesta sessão, não persiste entre boots), cada flush libera `pending/K` counts (K = batimentos por lote de ~8 ms, 1–4; 250 Hz → K=2, 60 Hz → K=1 identidade) com carry em milli-counts: total conservado exatamente, nenhum count criado, escalado ou perdido, count sozinho nunca fica preso.
- Válvulas de segurança: flick (≥240 counts num flush) passa inteiro na hora, sem atraso; reversão de direção libera o pendente na hora (sem empurrar contra); pendente com mais de 12 ms libera inteiro (atraso adicionado limitado); desligar libera tudo no próximo flush. API expõe `v35.v71`; UI `/test` ganha a linha **anti-judder v71** + botões ligar/desligar; log `v71 antijudder ...`.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.89.0; PKG 01.071.000 e GitHub aguardando ok do Miguel.

## v70 — teste de aceleração do mouse (lento × rápido, qualidade PC)

- Novo módulo puro `kbm_v70` + sessão guiada de dois arrastes: a v69 mede o DPI num arraste só, mas mouse genérico com aceleração embutida (sensor/firmware) entrega mais counts na mesma distância quando puxa rápido — flick gira mais que mira lenta ("câmera inconsistente") e o DPI medido muda conforme a velocidade do arraste. Nada separava aceleração do hardware de DPI errado ou tick lento. Agora: mesma distância marcada e mesmo sentido, arraste 1 devagar (≥0,8 s), arraste 2 pelo menos 2× mais rápido; desvio `(rápido−lento)/lento` nomeia a verdade.
- Veredito honesto fail-closed: |desvio| ≤5% = `linear_ok` (mira crua 1:1 honesta, DPI da v69 vale); ≥+10% = `accel_suspected`; ≤−10% = `decel_suspected` (rápido perde counts); no meio = `inconclusive_repeat`, nunca chute. Portões por arraste recusam com nome (`refused_slow_too_fast`, `refused_speed_ratio`, `refused_direction`, curto/reto/deriva/timeout/distância). Nada aplicado nem compensado sozinho — nenhum filtro entra na mira crua; endpoint token-gated `/api/accel_test` é só leitura. API expõe `v35.v70`; UI `/test` ganha a linha **aceleração do mouse v70** + botões iniciar/parar/cancelar (usa a mesma distância do campo da v69); log `v70 accel ...`.
- Sem símbolo novo no payload (imports UND idênticos aos da v69) e sem filtro/suavização/sensibilidade: a mira crua entrega os mesmos counts; a v70 só diz se o mouse é linear.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.88.0; PKG 01.070.000 e GitHub aguardando ok do Miguel.

## v69 — DPI medido por arraste guiado (qualidade PC)

- Novo módulo puro `kbm_v69` + sessão de calibração: a mira crua é forçada a 25 cm/360 no DPI **digitado** (padrão 800); mouse genérico com DPI real diferente escalava a câmera inteira em silêncio e o cm/360 da tela virava ficção. Agora a LUNA mede o mouse: informar distância reta conhecida (5–50 cm), iniciar, arrastar só na horizontal, parar — DPI medido = counts crus / distância.
- Portões fail-closed: ≥300 counts, retidão ≥90%, deriva ≤15%, 300 ms–30 s, 100–32000 DPI; arraste ruim é recusado com nome (`refused_too_short/too_fast/not_straight/drift/timeout/distance/dpi_range`), nunca vira chute. Nada aplicado sozinho: tela mostra medido × informado e desvio %; só o botão explícito (endpoint token-gated `/api/dpi_calibrate`) escreve `mouse_dpi` no perfil GTA VI. API expõe `v35.v69`; UI `/test` ganha a linha **DPI medido v69** + distância/botões iniciar/parar/aplicar; log `v69 dpi calibrate ...`.
- Sem símbolo novo no payload (imports UND idênticos aos da v68) e sem filtro/suavização: a mira crua 1:1 entrega os mesmos counts; só o DPI do cálculo cm/360 vira verdade.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.87.0; PKG 01.069.000 e GitHub aguardando ok do Miguel.

## v68 — despertar cedo do injetor por evento (qualidade PC)

- Novo módulo puro `kbm_v68` + espera fatiada no injetor: até a v67 o batimento (250 Hz padrão = 4 ms) só rodava na grade da v66, então clique/tecla/movimento que chegasse logo depois de um batimento esperava quase um período inteiro antes de chegar no jogo (até ~4 ms a 250 Hz, ~16,7 ms a 60 Hz), mesmo com o evento já na mão. Agora evento pendente desde o último batimento acorda um batimento extra na hora, pelo mesmo caminho de frame/flush — só mais cedo.
- Política com teto: só acorda se a espera restante passar de período/4 (evento colado no próximo batimento pega a grade), no máximo um despertar por período/2 (piso 1 ms), evento já atendido nunca acorda; a grade v66 não é consumida nem deslocada pelo batimento extra. Medição janela 5 s + acumulado: despertares, suprimidos grade-perto/teto (uma vez por evento), espera economizada p50/p95/média/máx, idade do evento. Veredito honesto: `early_wake_active` / `rate_capped` / `riding_grid` / `warming_up` / `waiting_events`. API expõe `v35.v68`; UI `/test` ganha a linha **despertar cedo v68**; log `v68 earlywake ...` na cadência do INJECT.
- Sem símbolo novo no payload (espera fatiada com `nanosleep` + carimbo de evento existente; imports UND idênticos aos da v67) e sem filtro/suavização/sensibilidade: a mira crua 1:1 entrega os mesmos counts da v67, só mais cedo.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.86.0; PKG 01.068.000 e GitHub aguardando ok do Miguel.

## v67 — idade do movimento raw no flush (qualidade PC)

- Novo módulo puro `kbm_v67` + drain em ns no acumulador v26: a v66 mediu o tick do injetor, mas ninguém media quão velho o movimento do mouse está quando o tick finalmente entrega na câmera. O acumulador carimbava em milissegundos inteiros e o drain descartava os carimbos, então câmera atrasada não se separava em "movimento esperou no lote" (polling mais lento que o tick, fase, buffer do HOLD) vs "tick atrasado" (v66) vs "frame do jogo atrasado". Agora cada report é carimbado em ns e cada drain reporta a idade do lote entregue: report mais velho, mais novo e média ponderada por counts (um flick grande pesa mais que report de 1 count).
- Medição por janela de 5 s + acumulado: flushes, reports/janela, reports por flush, maior lote, idade mais-velho/ponderada p50/p95/máx, média ponderada, descartados por velho. Veredito honesto só com evidência: `fresh` (ponderada p95 dentro de um tick) / `batched` (espera mais de um tick no lote, conferir polling na v47) / `delayed` (movimento velho chega na câmera) / `stale_dropped` (movimento descartado por velho) / `warming_up` / `waiting_raw`. API expõe `v35.v67`; UI `/test` ganha a linha **idade do movimento v67**; log `v67 rawage ...` na cadência do INJECT.
- Sem filtro, suavização ou mudança de sensibilidade: a mira crua 1:1 entrega exatamente os mesmos counts da v66; só a fronteira de descarte por velho ficou exata (250,000 ms entrega, 250,001 ms descarta — antes ±1 ms). Sem símbolo novo no payload.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.85.0; PKG 01.067.000 e GitHub aguardando ok do Miguel.

## v66 — grade de prazos do injetor + latência do tick (abre v66–80, qualidade PC)

- Novo módulo puro `kbm_v66`: o tick do injetor (250 Hz padrão) carrega botões, sticks e o flush da câmera crua, mas até a v65 um tick atrasado resetava a fase do relógio para "agora" — cada engasgo deslocava a cadência para sempre e os intervalos seguintes variavam (judder variável em câmera/botões). Agora a grade de prazos preserva a fase: o próximo prazo é o menor ponto da grade ≥ fim do tick, prazos passados são pulados e contados, nunca disparados em rajada. Troca de taxa (60/120/250) rebaseia uma vez e é contada; pausa/desativar rearma sem atraso falso.
- Medição por janela de 5 s + acumulado: atraso de início (start − prazo), trabalho do tick (fim − início), desvio do intervalo real, ticks atrasados/graves, prazos pulados, p50/p95 por histograma. Veredito honesto nomeia o gargalo só com evidência: `stable` / `wake_late` (acorda atrasado, trabalho leve) / `work_heavy` (trabalho come o período) / `skipped_deadlines` / `warming_up` / `waiting_injection`. API expõe `v35.v66`; UI `/test` ganha a linha **cadência do tick v66**; log `v66 tick ...` na mesma cadência do INJECT. Sem símbolo novo no payload.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.84.0; PKG 01.066.000 e GitHub aguardando ok do Miguel.

## v65 — reconhecer mudança + quarentena (fecha v51–65)

- Novo módulo puro `kbm_v65`: até a v64 o guarda de combo detectava mudança e registro corrompido, mas o runtime não tinha saída humana (ack hardcoded 0) — combo legítimo novo ficava em só-coleta para sempre e registro corrompido era beco sem saída. Agora a tela do teste mostra botão de confirmação quando há mudança conhecida ou registro recusado, via endpoint token-gated `/api/combo_ack`.
- Honestidade fail-closed: cada confirmação carrega código derivado do estado exato mostrado (seq/checksum da referência, máscara de mudança, digest do combo atual / fingerprint do registro recusado); se o estado mover entre ler e confirmar, recusa nomeada (`ack_refused_stale_code`/`quarantine_refused_stale_code`) sem tocar a referência. Ack exige mudança conhecida + núcleo atual completo e nunca reaproveita prova (escada recomeça). Quarentena renomeia o registro para `.corrupt` (`.corrupt-2`…`-9`), nunca apaga nem sobrescreve; só então o combo atual vira referência nova. API expõe `v35.v65`; UI `/test` ganha a linha **reconhecer mudança v65** + botão. Sem símbolo novo no payload.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.83.0; PKG 01.065.000 e GitHub aguardando ok do Miguel.

## v64 — referência de combo salva entre boots

- Novo módulo puro `kbm_v64` + store no bridge: a referência do guarda v63 vivia só em memória, então mudança feita com o console desligado (GTA atualizado, firmware novo, instalação movida, kstuff/elfldr trocados) virava silenciosamente a nova referência no boot seguinte. Agora o primeiro combo com núcleo completo (firmware+title+versão do GTA) é salvo em `/data/ps5-control-hub/combo-baseline-v64.txt` (escrita atômica tmp+fsync+rename) e carregado antes de adotar qualquer coisa nos boots seguintes: mudança com o console desligado é detectada igual à mudança dentro do boot (`baseline_loaded_changed`), sem trocar a referência em silêncio.
- Honestidade fail-closed: registro com checksum FNV-1a-64 (não-criptográfico, detecta truncamento/corrupção), decode estrito canônico (header/chaves/ordem/formatos exatos, sem lixo no fim); registro corrompido/ilegível nunca é apagado nem sobrescrito — só coleta, nomeado, até um humano decidir. Snapshot com núcleo incompleto nunca é adotado nem salvo. Falha ao salvar tenta de novo no máximo 3 vezes e nomeia. API expõe `v35.v64`; UI `/test` ganha a linha **referência salva v64**. Sem símbolo novo no payload (imports UND idênticos aos da v63).
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.82.0; PKG 01.064.000 e GitHub aguardando ok do Miguel.

## v63 — guarda de mudança de combo (sem reaproveitar prova)

- Novo módulo puro `kbm_v63`: faltava o guarda para o dia em que algo muda debaixo de um combo provado (GTA atualizado, firmware novo, outra edição/title, instalação movida, kstuff/elfldr trocados) — nada comparava o combo vivo com o combo sob o qual a evidência foi coletada, e prova velha podia ser lida em silêncio como se ainda valesse. Agora a LUNA guarda o primeiro combo coletado no boot e compara oito campos (firmware, title, versão do GTA, instalação, modelo, kstuff, elfldr, hash de contexto), respondendo veredito + o que mudou nomeado em português simples + direção upgrade/downgrade + próximo passo.
- Honestidade fail-closed: prova só reaproveita (`proof_carryover_allowed`) no mesmo combo com núcleo (firmware+title+versão) conhecido dos dois lados; campo desconhecido nunca vira "igual" nem "mudou" e núcleo desconhecido bloqueia; qualquer mudança conhecida = `combo_changed_collect_only`, sem substituir a referência em silêncio e sem virar conhecido-não — combo novo é combo não provado, a escada recomeça para ele. Reconhecimento explícito adota a referência nova, mas a prova recomeça do zero (runtime ainda sem UI de reconhecimento). API expõe `v35.v63`; UI `/test` ganha a linha **guarda de combo v63**. Sem símbolo novo no payload (imports UND idênticos aos da v62).
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.81.0; PKG 01.063.000 e GitHub aguardando ok do Miguel.

## v62 — pronto para congelar a prova (freeze-readiness)

- Novo módulo puro `kbm_v62`: faltava a ponte entre "evidência coletada no console do Miguel" e "uma linha congelada numa release" — nada dizia se a evidência viva está completa para congelar, qual peça falta, nem produzia a linha candidata; a primeira prova seria montada à mão de linhas soltas. Agora um avaliador confere as sete peças (combo exato, degraus 1–6, contexto no site original, kstuff/elfldr provados `nome@versão#hash`, chave de perfil completa, pacote v59 pronto p/ foto) e responde veredito + `missing_pt` nomeando cada falta + `next_action_pt` com o único próximo passo, em português simples.
- Honestidade fail-closed: pronto (`ready_for_external_check`) não é prova nem congela sozinho — a linha candidata `KbmV61Row` só é formatada (e validada inteira pelas regras da v61) com `proof_ref` nomeando a conferência externa da foto/JSON; no runtime o `proof_ref` é sempre vazio e nenhuma linha é auto-emitida. Contexto com o hook por cima não congela; nome visto não basta; degrau conhecido-não bloqueia (`freeze_blocked_known_no`); combo já congelado reporta `already_frozen`. API expõe `v35.v62`; UI `/test` ganha a linha **pronto p/ congelar v62**. Sem símbolo novo no payload (imports UND idênticos aos da v61).
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.80.0; PKG 01.062.000 e GitHub aguardando ok do Miguel.

## v61 — registro de provas congeladas (tabela de perfis como dados)

- Novo módulo puro `kbm_v61`: três fechamentos eram impossíveis no código, não só sem prova — o contexto do degrau 3 nunca podia ser congelado (`have_expected_hash=0` fixo no coletor v55), a foto do degrau 7 nunca podia ser marcada conferida (`external_photo_verified=0` hardcoded) e kstuff/elfldr nunca podiam entrar como proveniência `FROZEN` na chave v60. Agora existe o registro: uma linha por combo exato (firmware+title+versão; instalação/modelo restringem quando nomeados) com hash de contexto, stack `nome@versão#hash`, código+digest da foto e `proof_ref` obrigatório. **Tabela embutida vazia hoje** — nenhuma prova congelada ainda; congelar a primeira prova real do Miguel é uma linha, sem código novo.
- Honestidade fail-closed: linha validada inteira (firmware listado, formatos, whitelists, hash ≥8 hex, código `LUNA-XXXX-XXXX`+digest); duplicada/ambígua recusa, nunca "mais perto"; instalação/modelo desconhecidos não satisfazem linha que nomeia; contexto congelado só decide `context_unknown` no site original (hooked segue sem contar); stack congelado só com nome visto pela probe deste console; foto congelada é apresentada ao `kbm_v59_verify` contra o pacote vivo (foto velha não fecha). API expõe `v35.v61`, realimenta chave/escada/pacote (stack → contexto → foto); UI `/test` ganha a linha **provas congeladas v61** (esperado `not_frozen`). Sem símbolo novo no payload (imports UND idênticos aos da v60).
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.79.0; PKG 01.061.000 e GitHub aguardando ok do Miguel.

## v60 — chave de perfil coletada (instalação/modelo/stack)

- Novo módulo puro `kbm_v60` + probe no bridge: a chave de perfil v31 (`fw|title|versão|instalação|modelo|kstuff|elfldr`) era alimentada por quatro strings vazias hardcoded em `kbm_api.c`, então `profile_key_complete` nunca era 1, a escada v51 nunca fechava e o pacote v59 nunca ficava pronto para foto. Agora instalação é derivada da fonte v53 + texto v54 (legível=`_noxo`, XO=`_xo`; appmeta não prova localização), modelo vem de probe sysctl limitado no watcher com classificação estrita (só token `base`/`pro`; CPU recusada e mostrada crua) e kstuff/elfldr de probe da lista de processos por `comm`.
- Honestidade: presença não é prova — stack só conta como `nome@versão#hash` (≥8 hex) observado/congelado; nome visto é presente-mas-incompleto com "versao+hash" nomeado. User/inferred nunca contam; formato fora da whitelist/token recusa nomeado. API `/api/prompt_icons_state` expõe `v35.v60`, realimenta escada v51/pacote v59/chave v31, `v25.stack` mostra o nome visto; UI `/test` ganha a linha **chave de perfil v60**. No host segue `not_collected`. Sem símbolo novo no payload (imports UND idênticos aos da v59).
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.78.0; PKG 01.060.000 e GitHub aguardando ok do Miguel.

## v59 — pacote de prova no console (degrau 7 da escada)

- Novo módulo puro `kbm_v59`: o degrau 7 da escada v51 (prova foto/log no console do combo exato) era alimentado por `console_proof` hardcoded `-1` e não existia artefato definido para fotografar/exportar — foto de linhas soltas não se amarrava a um estado exato de evidência. Agora a LUNA monta, dos degraus 1–6 coletados para este title (vereditos + hashes de contexto/cave/state + pid dos journals), um pacote de prova determinístico: digest FNV-1a-64 com domínio próprio sobre a evidência canônica e código curto `LUNA-XXXX-XXXX` derivado dele, mostrado na tela `/test` (linha **prova no console v59**) e em `/api/prompt_icons_state` (`v35.v59`). Foto da tela com o código + JSON exportado descrevem o mesmo estado; quem confere fora do console recalcula o digest dos campos do pacote.
- Honestidade: o pacote nunca prova a si mesmo. `ready_for_console_photo` exige degraus 1–6 provados + chave de perfil completa e mesmo assim o degrau 7 segue `-1` — ele só conta com verificação externa de foto/log congelada numa release futura (`external_photo_verified` com código+digest conferindo, via `kbm_v59_verify`). Pacote incompleto nomeia a máscara do que falta (hoje: contexto do degrau 3 ainda não congelado) e o código sai mesmo assim para a foto do estado atual ser amarrável, sem provar nada. Degrau anterior conhecido-não = `evidence_known_no` (degrau 7 continua desconhecido, nunca conhecido-não próprio); journals de processos diferentes = `pid_mismatch_unknown`; foto velha/código errado = `proof_mismatch_unknown`; candidato/host nunca conta nem emite código. FNV-1a não é criptográfico nem assinatura — amarra foto↔log contra troca acidental. Sem símbolo novo no payload.
- API alimenta a escada v51 com `console_proof_for_ladder` calculado (não mais hardcoded); no host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.77.0; PKG 01.059.000 e GitHub aguardando ok do Miguel.

## v58 — rollback ensaiado (degrau 6 da escada)

- Novo módulo puro `kbm_v58` + ensaio encenado no poll do gta6: o degrau 6 da escada v51 (rollback ensaiado: kill switch drena, restaura e verifica) era alimentado por `rollback_rehearsed` hardcoded `-1` — nenhum ensaio existia, só `enabled=0` com a cave instalada e um PKG preservado na VM. Agora, uma vez por processo do jogo, só no combo provado e só com a mira crua ainda desligada, a LUNA drena (`enabled=0` relido + `frame_hits` avançando), repõe os 13 bytes originais sobre o jump e relê, confirma o quieto (`frame_hits` parado ≥400 ms com o relógio do jogo avançando), reinstala o jump e relê, e confirma a retomada (`frame_hits` voltando, `enabled` ainda 0) — termina onde começou, sem dormir segurando lock e sem interromper a mira.
- Honestidade: degrau 6 só com ensaio completo neste processo (fresco ou found-ours). Candidato em combo não provado = `candidate_unknown` (não conta, nunca conhecido-não). Timeout de drenar/quieto/retomar e aborto antes de restaurar = desconhecido nomeado com retry limitado (3/pid, cooldown 10 s). Falha provada de restaurar/reinstalar ou `frame_hits` avançando sobre os bytes originais = conhecido-não (`rollback_failed`); reinstalação que falha deixa o jogo nos bytes originais e declara a mira bloqueada. Drift anula; journal incompleto recusa. Sem símbolo novo no payload (imports UND idênticos aos da v57). O sim do GTA agora modela `frame_hits` só com nosso jump no site e assevera o ensaio completo.
- API `/api/prompt_icons_state` expõe `v35.v58` e alimenta a escada v51 (degrau 6 só com prova deste title; timeout/aborto/candidato seguem `-1`, falha provada = conhecido-não); UI `/test` ganha a linha **rollback ensaiado v58**. No host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.76.0; PKG 01.058.000 e GitHub aguardando ok do Miguel.

## v57 — escrita provada (degrau 5 da escada)

- Novo módulo puro `kbm_v57` + journal no instalador real do hook da câmera: o degrau 5 da escada v51 (escrita provada neste firmware/instalação) era alimentado por `writable_ok` hardcoded `-1` — nenhuma coleta existia, mesmo com o instalador já escrevendo state/cave/jump e relendo cave/jump a cada instalação no combo conhecido. Agora a sequência inteira é registrada etapa a etapa (pré-leituras, cave/state limpos, state/cave/jump escritos e relidos, endereço físico do state, identidade pid/base/CR3 estável), com contadores por pid e log `v57 writable collect`. **Nenhuma escrita nova no jogo**: a única mudança de comportamento é o read-back do state (magic + `enabled` são), a única escrita que nunca era verificada.
- Honestidade: o degrau 5 só conta com instalação fresca neste processo (`write_proven_fresh`). Hook já instalado de rodada anterior no mesmo processo = `partial_write_proven` (state/cave reescritos e relidos, jump não escrito agora), nunca conta. Candidato em combo não provado = `candidate_unknown` (não conta, nunca conhecido-não). Cave/state estrangeiros = `blocked_no_write_attempted` (nenhuma escrita tentada, desconhecido). Falha de escrita/read-back no layout provado = conhecido-não com etapa nomeada; journal incompleto e drift de identidade recusam; cave sobrescrita por outro patch depois invalida a prova (`overwritten_after_proof`). Sem símbolo novo no payload (imports UND idênticos aos da v56).
- API `/api/prompt_icons_state` expõe `v35.v57` e alimenta a escada v51 (degrau 5 só com prova fresca deste title; parcial/candidato/bloqueado seguem `-1`, falha provada = conhecido-não); UI `/test` ganha a linha **escrita provada v57**. No host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.75.0; PKG 01.057.000 e GitHub aguardando ok do Miguel.

## v56 — cave/state limpos (degrau 4 da escada)

- Novo módulo puro `kbm_v56` + coletor read-only no worker da v54: o degrau 4 da escada v51 (cave/state zerados ou comprovadamente nossos) era alimentado por `cave_clean` hardcoded `-1` — nenhuma coleta existia. Agora a LUNA classifica a cave (194 bytes) e o state (64 bytes, magic `RAW6`) pelo mesmo leitor guardado/vmmap (XO/DEVICE nunca lidos via DMAP, identidade revalidada antes/depois de cada leitura, fora do caminho quente), com hashes FNV-1a-64 e state "nosso" exigindo magic + `enabled` são + floats finitos (magic com campo insano = `corrupt`).
- Honestidade: os RVAs da cave/state só são conhecidos para PPSA38500 v01.002.001. O degrau 4 só conta com proveniência provada do local (site único da v54 exatamente no `HOOK_RVA` conhecido, ou nosso hook verificado vivo neste processo) e cave/state zerados ou nossos, com o site concordando (jump sobre cave zerada = conhecido-não). Em outro combo é probe candidato: classifica/hash mas não conta (`candidate_unknown`); cave/state estrangeiros ou corrompidos sob proveniência provada = conhecido-não; XO/drift/erro seguem desconhecidos com veredito nomeado, e coleta indecisa no title do hook repete dentro do teto (3 rodadas/pid). Sem símbolo novo no payload.
- API `/api/prompt_icons_state` expõe `v35.v56` e alimenta a escada v51 (degrau 4 só com prova; estrangeiro provado = conhecido-não, candidato/XO seguem `-1`); UI `/test` ganha a linha **cave/state v56**. No host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.74.0; PKG 01.056.000 e GitHub aguardando ok do Miguel.

## v55 — contexto do site (degrau 3 da escada)

- Novo módulo puro `kbm_v55` + coletor read-only no worker da v54: o degrau 3 da escada v51 (bytes esperados + contexto vizinho) era alimentado por `expected_bytes_ok` hardcoded `-1` — nenhuma coleta existia. Agora, dado o hit AOB único da v54 (ou o nosso jump), a LUNA relê a janela de ±32 bytes ao redor do site pelo mesmo leitor guardado/vmmap (XO/DEVICE nunca lidos via DMAP, identidade revalidada antes/depois da leitura, fora do caminho quente), reconfere os 13 bytes do site nessa leitura fresca (site que mudou entre varredura e janela = drift nomeado, não prova) e guarda o hash FNV-1a-64 do contexto.
- Honestidade: só os 13 bytes do site são constantes conhecidas (`kbm_gta6.c`); nenhum byte vizinho é conhecido para combo nenhum, então nada é inventado — o veredito é `context_unknown`/`hooked_context_unknown` (coleta o hash para congelar o contexto esperado numa release futura) e o degrau 3 **não** conta ainda. Ele só conta com scan completo + hit original único + janela cheia legível + site reconferido + contexto esperado congelado (bytes ou hash) conferindo; nosso jump nunca prova os bytes originais debaixo dele, e contexto divergente/truncado/XO/drift/erro recusam com veredito nomeado. Sem símbolo novo no payload.
- API `/api/prompt_icons_state` expõe `v35.v55` e alimenta a escada v51 (degrau 3 só com prova; mismatch provado = conhecido-não, desconhecido segue `-1`); UI `/test` ganha a linha **contexto do site v55**. No host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.73.0; PKG 01.055.000 e GitHub aguardando ok do Miguel.

## v54 — coletor de assinatura AOB (degrau 2 da escada)

- Novo módulo puro `kbm_v54` + coletor read-only no gta6: o degrau 2 da escada v51 (AOB exatamente 1 hit) era alimentado por `signature_unique` hardcoded `-1` — nenhuma coleta existia. Agora uma thread worker varre os ranges executáveis do módulo (vmmap + leitor guardado do scanner E×F, XO/DEVICE nunca lidos via DMAP, identidade revalidada por chunk, tetos 256 MiB/30 s, 1 scan por pid) procurando os 13 bytes originais do site da câmera, com overlap entre chunks, sem hit atravessando gap e hits originais separados dos do nosso jump. Só scan completo conta o degrau (`aob_one_hit`); texto execute-only = `xo_no_aob`, truncado/drift/erro = incompleto, nosso jump 1× com 0 originais = `hooked_site_found` (prova o hook neste processo, não o degrau de combo novo), 0/≥2 = recusa nomeada. Sem símbolo novo no payload.
- API `/api/prompt_icons_state` expõe `v35.v54` e alimenta a escada v51 (degrau 2 só com scan completo deste title); UI `/test` ganha a linha **assinatura AOB v54**. No host segue `not_collected` honesto.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.72.0; PKG 01.054.000 e GitHub aguardando ok do Miguel.

## v53 — coletor de identidade do sistema no bridge

- Novo módulo puro `kbm_v53` + coletor no bridge: a v52 validava a identidade do sistema mas nada no console alimentava o validador (`not_collected` para sempre). Agora, com um jogo rodando, a thread watcher sonda até 6 caminhos candidatos do `param.json` daquele title (appmeta, sandbox, árvore instalada, externo, system_ex), lê com teto de 64 KiB usando só `open/read/close` já importados (sem símbolo novo, sem repetir o LUNA-E04) e só atesta proveniência `SYSTEM_PARAM_JSON` para bytes que passam em toda a validação v52. Arquivo legível mas errado/malformado recusa com motivo e a sonda continua; nenhum legível = `not_collected` com classe do erro registrada — caminho candidato é hipótese a provar no console, não fato.
- Sonda limitada: 1 rodada por troca de title, máx. 5 rodadas falhas por title com cooldown de 10 s, prova em cache por title e nunca carregada entre titles; IO fora do caminho quente de input. API `/api/prompt_icons_state` expõe `v35.v53` e alimenta `v35.v52`/escada v51 (degrau 1 só com coleta provada do title em execução); UI `/test` ganha a linha **coletor de identidade v53** com fonte/último erro.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.71.0; PKG 01.053.000 e GitHub aguardando ok do Miguel.

## v52 — identidade do sistema (degrau 1 da escada multi-versão)

- Novo módulo puro `kbm_v52`: validador estrito da evidência de identidade do sistema (`param.json`: `titleId`/`contentVersion`/`contentId`) que alimenta o degrau 1 da escada v51. Até a v51 o degrau confiava no rótulo `SYSTEM` do chamador; agora só proveniência de arquivo do sistema + formato + checagens cruzadas (contentId confere com titleId, title confere com o processo, firmware na lista discreta, combo na matriz) contam. Chave duplicada, escape, campo faltando, mismatch, FW 14.30 e title desconhecido recusam com motivo nomeado; `camera_code_match` e alegação do usuário nunca contam.
- API `/api/prompt_icons_state` expõe `v35.v52`; UI `/test` ganha a linha **identidade do sistema v52**. Sem coletor no bridge ainda, o estado real é `not_collected` e a escada segue no degrau 1 — nada inventado, nenhum combo novo promovido.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.70.0; PKG 01.052.000 e GitHub aguardando ok do Miguel.

## v51 — escada de promoção multi-versão/firmware

- Novo módulo puro `kbm_v51`: avaliador executável da escada de promoção de perfil (identidade do sistema → AOB 1-hit → bytes esperados → cave limpa → escrita provada → rollback ensaiado → prova no console do combo exato), que até a v50 existia só em prosa. Degrau não pula (evidência além do buraco é fora-de-ordem), identidade `camera_code_match` circular nunca conta, AOB 0/≥2 recusa, combo COMPAT/REFUSED com escada cheia vira só candidato — promoção nunca é automática em runtime.
- API `/api/prompt_icons_state` expõe `v35.v51`; UI `/test` ganha a linha **escada de perfil v51**. Com a evidência real de hoje a escada para no degrau 1 — nada inventado, nenhum combo novo promovido.
- Renderer continua NÃO provado (`renderer_ready=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.69.0; PKG 01.051.000 pendente de confirmação do Miguel para rodar a ferramenta de empacotamento local. GitHub não publicado (aguardando confirmação do Miguel).

## v50 — descriptor/report HID grandes (HID amplo)

- Caps HID dobrados de ponta a ponta: descriptor 4096→8192 B, campos expandidos 384→768, report 64→128 B (parser, buffer USB_FS e pedido do bridge). Até a v49 descriptor grande era rejeitado, campo além de 384 sumia em silêncio e report além de 64 B truncava — teclado/mouse gamer composite morria ou perdia tecla/botão sem motivo.
- Novo módulo puro `kbm_v50`: classifica cada descriptor contra caps antigos/novos (`standard_within_v49_caps`/`large_accepted_v50`/`over_v50_cap_refused`/`unknown_no_descriptor`), conta parseados/grandes/recusados/falhas e máximos vistos; descriptor declarado maior que o buffer é recusa nomeada.
- API `/api/test_state` expõe `hid.v50_*` e `/api/prompt_icons_state` expõe `v35.v50`; UI `/test` ganha a linha **Descriptor/report grande (v50)**. Sem descriptor, zeros/`unknown_no_descriptor` — nada inventado.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. KBM 0.68.0; PKG 01.050.000 pendente de confirmação do Miguel para rodar a ferramenta de empacotamento local. GitHub não publicado (aguardando confirmação do Miguel).

## v49 — ponteiro absoluto vira mouse (HID amplo)

- Novo módulo puro `kbm_v49`: eixo absoluto X/Y (trackball/trackpad/tablet/digitizer, página 0x01 sem flag relative e faixa lógica larga), até a v48 pulado pelo decoder relativo, vira delta de mouse por endpoint. Primeira amostra, silêncio >250 ms, soltar dedo/caneta (Tip Switch/In Range) e salto >1/4 da faixa recalibram sem emitir movimento (sem flick ao levantar/pousar); delta normalizado pela faixa do descriptor (varredura inteira = 2048 counts) com resto sub-count carregado; eixo relativo sempre vence; posição fora da faixa é clampada e contada.
- API `/api/test_state` expõe `hid.v49_*` e `/api/prompt_icons_state` expõe `v35.v49`; UI `/test` ganha a linha **Ponteiro absoluto (v49)**. Sem amostra, zeros/`unknown_no_sample` — nada inventado.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.049.000, KBM 0.67.0. GitHub não publicado (aguardando confirmação do Miguel).

## v48 — scanner faixa estendida fatiada + custo medido (HID amplo)

- Novo módulo puro `kbm_v48`: espaço ugen de 248 paths (primário bus 0–2 × dev 2–31, exatamente a faixa/ordem da v47, + estendido bus 3 × dev 2–63 e bus 0–2 × dev 32–63 para hub grande/KVM). Toda passada varre o primário inteiro e uma fatia do estendido (padrão 8 fatias, ~20 paths/passada, device estendido visto em até ~8 passadas); cache negativo da v46 ampliado para 256 entradas.
- Custo de passada medido (duração/probes/skips/finds) com backoff adaptativo: passada >250 ms dobra as fatias até 16, 8 passadas seguidas <50 ms dividem de volta até 4, com histerese. Veredito nomeado `unknown_no_pass`/`scan_cost_ok`/`scan_cost_high_backoff`; match fora da faixa v47 é logado.
- API `/api/test_state` expõe `hid.v48_*` e `/api/prompt_icons_state` expõe `v35.v48`; UI `/test` ganha a linha **Scanner faixa estendida (v48)**. Sem provider, zeros/`unknown_no_pass` — nada inventado.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.048.000, KBM 0.66.0. GitHub não publicado (aguardando confirmação do Miguel).

## v47 — polling medido + veredito de gargalo + drain adaptativo (HID amplo)

- Novo módulo puro `kbm_v47`: medição de polling real do mouse por sub-janelas de 250 ms (reports/s da janela como limite inferior + taxa pelo gap p50 ativo; p50 abaixo do microframe HS de 125 µs é artefato de batching, nunca evidência de >8k), classificação medida 125/250/500/1k/2k/4k/8k só com evidência (≥32 reports/amostras e ≥80% do bucket; pico da sessão guardado, classe efetiva expira 10 s após a última evidência) e veredito de gargalo nomeado (`device_nominal_limit`/`measured_ok`/`drain_poll_timeout`/`batch_coalescing`/`below_nominal_unexplained`/`idle_low_activity`/`unknown_no_evidence`) comparando nominal conhecido × medido × completions late do poll × batch. Nominal desconhecido continua desconhecido.
- Drain adaptativo no worker: timeout do poll 2 ms → 1 ms só com endpoint HS ou classe medida ≥1k provada **e** mouse ativo (report há ≤250 ms); 0 ms só para drenar backlog provado (último service com ≥2 completions), terminando no primeiro service vazio. Idle/genérico mantém exatamente o comportamento v46 (2 ms), sem busy-loop. Gap p99, que já era calculado, passa a ser publicado.
- API `/api/test_state` expõe `hid.v47_*` (+ `gap_us_p99`) e `/api/prompt_icons_state` expõe `v35.v47`; UI `/test` ganha a linha **Polling medido/gargalo (v47)** e o resumo v47 na linha de prompts. Sem provider, zeros/`unknown_no_evidence` — nada inventado.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.047.000, KBM 0.65.0. GitHub não publicado (aguardando confirmação do Miguel).

## v46 — saúde de endpoint + cache do scanner (HID amplo/reconnect)

- Novo módulo puro `kbm_v46`: saúde por endpoint (stall/outro status/START consecutivos dentro de 10 s escalam uma vez por episódio, com motivo nomeado, para a recovery USB limitada existente), cache negativo do scanner com TTL (presente 10 s com check barato de VID/PID; ausente 2 s) e debounce de replug do mesmo VID/PID+path em <2 s (recovery intencional não é segurada).
- API `/api/test_state` expõe `hid.v46_*` e `/api/prompt_icons_state` expõe `v35.v46`; UI `/test` ganha a linha **Saúde endpoint/scanner (v46)**.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.046.000, KBM 0.64.0. GitHub não publicado (aguardando confirmação do Miguel).

## v45 — mnemônicos por letra impressa do layout (HID amplo)

- Novo módulo puro `kbm_v45`: posição que imprime cada letra por layout (US/ABNT2/ISO/JIS identidade; AZERTY A/Q/W/Z/M, QWERTZ Y/Z), cluster de movimento impresso (WASD/ZQSD) e plano de transformação em duas fases com recusa por conflito (destino ocupado em camada sobreposta com o mesmo modificador de chord mantém a tecla original; a troca QWERTZ Y↔Z passa porque os dois se movem).
- Config persistida `layout_mnemonics=positional|letter` (INI + JSON, padrão `positional` = comportamento v44). No modo `letter`, ações mnemônicas (M=mapa, R, T, H, I, P, Z/Y, Ctrl+M/Shift+M…) seguem a letra impressa do layout (AZERTY mapa → posição SEMICOLON, 4 movimentos no perfil GTA; objetivo Z recusado porque a letra Z impressa é a posição de movimento). Movimento/cluster (WASD, Q cover, setas, rádio, colchetes) sempre posicional. A transformação roda numa cópia do perfil ao montar o mapping do engine; binding guardado nunca é reescrito e voltar ao posicional é rollback imediato.
- API `/api/prompt_icons_state` expõe `v35.v45` (layout, modo, cluster impresso, mnemônicos, movidos, recusados, posição/legenda do mapa); endpoint token-gated aceita `mnemonics=…`; UI `/test` ganha o seletor Mnemônicos ao lado do layout e a linha de estado v45.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.045.000, KBM 0.63.0. GitHub não publicado (aguardando confirmação do Miguel).

## v44 — resync de receiver que dorme via GET_REPORT (HID amplo)

- Novo módulo puro `kbm_v44`: decisão de resync (tecla/botão segurado + silêncio >2 s em stream capturado ⇒ `GET_REPORT(Input)`; mínimo 1 s entre tentativas por stream; teto de 5 tentativas consecutivas sem resposta antes de escalar para aviso e parar; reset quando report real chega), parâmetros do `GET_REPORT` (bRequest 0x01, wValue tipo Input<<8 | report_id), classificação da resposta (vazia/zerada = soltou tudo; com teclas/botões = estado real; stall/erro = não-fatal contado), lookup de report ID no descriptor e zerar movimento do mouse antes de aplicar (resposta é estado de botão, não delta novo).
- Bridge: a thread dona do fd emite o `GET_REPORT` na interface de teclado e/ou mouse fora do `g_lock` (mesmo padrão do LED v43); a resposta é decodificada pelo mesmo caminho de decode e aplicada ao engine/test state — se soltou, libera; se mantém, atualiza o último report. Nunca inventa estado sem resposta; falha é contada e não derruba a captura. Fecha o gap do watchdog anti-stuck, que prometia resync via GET_REPORT no comentário mas só avisava após 10 s.
- API `/api/test_state` expõe `resync_attempts/resync_ok/resync_fail/resync_last_reason/resync_kb_age_ms/resync_mouse_age_ms`; UI `/test` mostra a linha `Resync receiver (v44)`.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.044.000, KBM 0.62.0. GitHub não publicado (aguardando confirmação do Miguel).

## v43 — LEDs Caps/Num/Scroll sincronizados (HID amplo)

- Parser de report descriptor passa a capturar os campos de saída LED (página 0x08, usages 1–5) do primeiro report de saída LED, com report ID e offsets provados; Output/Feature malformado não derruba mais o mapa do teclado.
- Novo módulo puro `kbm_v43`: estado de lock dono do bridge (padrão PC Num ligado, Caps/Scroll desligados), toggle só na borda de subida (segurar/repetir não re-alterna), report LED montado dos campos do descriptor ou do byte boot padrão.
- Bridge manda `SET_REPORT(Output)` na captura (LED físico sai do estado herdado do driver do PS5) e a cada toggle de Caps/Num/Scroll, fora do `g_lock`, na thread dona do fd; recusa do receiver é não-fatal e contada.
- API `/api/test_state` expõe `led_present/led_iface/led_caps/led_num/led_scroll/led_reports_ok/led_reports_fail`; UI `/test` mostra a linha `LEDs Caps/Num/Scroll (v43)`.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.043.000, KBM 0.61.0. GitHub não publicado (aguardando confirmação do Miguel).

## v40 — gaps de ações fechados (161/161 classificadas)

- Macros tap/hold novas na engine: **Z** toque=objetivo / segurar=navegação rápida, **Y** toque=scan Waink (D-pad cima+R1) / segurar=subopções, **Mouse3** toque=trajetória (R3) / segurar=inspecionar (L2+R3). Esquiva já era Alt toque; setas já navegam menu/celular; Backspace já recusa ligação/volta (Circle).
- Novo módulo puro `kbm_v40`: suplemento com os 15 gaps da v39 e auditoria completa — **161/161 classificadas**, planejadas 68, ambíguas 37, sem prompt por desenho 56, **faltando 0**. Menu/celular/recusar/pedalar forte ficam ambíguos fail-closed (botão dividido ou conflito inventário×perfil), sem prompt inventado.
- Cobertura de prompts **73/107** planejados com toggle ON sem sinal E×F. API expõe `v35.v39.v40`; UI mostra auditoria v40 e lista dos gaps.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.040.000, KBM 0.58.0. GitHub não publicado (aguardando confirmação do Miguel).

## v39 — auditoria inversa ação→prompt (161 ações classificadas, 15 gaps nomeados)

- Novo módulo puro `kbm_v39`: classifica **cada uma das 161 ações** do inventário v24/v31 (18 contextos) exatamente uma vez — `prompt_planejado` 64, `prompt_ambiguo` 26 (16 `ambiguous_button` + 10 triângulo sem sinal E×F), `sem_prompt_por_desenho` 56 (analógico 19, gatilho analógico 17, macro de roda/scroll 12, fora do jogo 8) e `faltando` 15 com motivo. Cobertura de ações **146/161 classificadas**; a classificação é estrutural (toggle/kill/layout não mudam), o plano ao vivo segue os gates v35–v38.
- A auditoria achou 10 prompts de botão discreto com ação viva no perfil que nenhum catálogo cobria e os adicionou como suplemento v39 resolvido pela mesma máquina v35/v38: leme aéreo □/○, atirar R1 (carro/passageiro/barco/paraquedas/aéreo segurar) e navegação do mapa no D-pad (esquerda planejada; cima/baixo dividem o D-pad com o zoom do mapa e recusam `ambiguous_button`). Cobertura total de prompts **69/92** planejados com toggle ON sem sinal E×F.
- Gaps reais ficam nomeados, sem prompt inventado: navegação D-pad de menu/celular (8, sem ação no perfil), esquiva, recusar ligação ×2, navegação rápida, scan, inspecionar e pedalar forte da bicicleta (inventário diz L3, perfil diz CROSS+analógico — só o console decide). Também reportados os 26 prompts de catálogo sem ação no inventário v24 (catálogo cobre além do inventário).
- API `/api/prompt_icons_state` expõe `v35.v39` (resumo + suplemento + as 161 ações classificadas); UI `/test` mostra `cobertura ações 146/161 classificadas … faltando=15` com a lista dos gaps e o suplemento.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.039.000, KBM 0.57.0. GitHub não publicado (aguardando confirmação do Miguel).

## v38 — cobertura estendida de prompts combo/segurar (52 prompts auditados)

- Novo módulo puro `kbm_v38`: catálogo estendido action-first com 52 prompts fora do catálogo v35 — segurar (parceiro/explosivos G ~350 ms, subopções Y, falar T, personagem Alt, correr Shift), combo (foco L3+R3 = Caps em 6 contextos), segurar+combo (inventário L1+R1 = I) e contextos que faltavam (buzina/faróis/freio de mão/rádio no veículo, salto/campainha na bicicleta, trem de pouso, mergulho, roda no paraquedas, buzina/luzes no barco, agachar do passageiro, voltar no mapa, pausa). Resolvidos pelo binding vivo (v35) + legenda do layout (v37); cobertura total 82 prompts, 61 planejados com toggle ON sem sinal E×F.
- Auditoria de ambiguidade fail-closed: 17 prompts que dividem botão+contexto+gesto com outra ação (□ golpe × recarregar, D-pad baixo objetivo × D-pad cru, R3 arremesso × olhar pra trás, aceitar/voltar de menu × pular/agachar, porta-malas × rádio off, celular × suspensão, rádio anterior × ombro, zoom do mapa × navegar, trocar arma × recarregar do passageiro) recusam `ambiguous_button` e mantêm o prompt original até um sinal distinguir — mesma honestidade do triângulo sem E×F. Segurar × toque no mesmo botão é distinguido pelo gesto (8 prompts) e planejado.
- API `/api/prompt_icons_state` expõe `v35.v38` (resumo + prompts com gesto/ambiguidade/hold_ms/keycap); UI `/test` mostra cobertura e lista os estendidos. Gate herdado (toggle OFF/kill vencem).
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.038.000, KBM 0.56.0. GitHub não publicado (aguardando confirmação do Miguel).

## v37 — keycap com a legenda do layout do teclado (ABNT2/AZERTY/QWERTZ/JIS/ISO)

- Novo módulo puro `kbm_v37`: a legenda do keycap segue o layout escolhido (`keyboard_layout` persistido no INI, padrão `us` = v36) — ABNT2 Ç/~/AltGr, AZERTY A/Q/Z/W/M, QWERTZ Z/Y/Ö/Ä/Ü, JIS @/:/¥, ISO #/AltGr; chord segue (`Ctrl+Ç`), movimento continua posicional. Plano re-dimensionado com a legenda do layout; gate herdado (toggle OFF/kill/triângulo sem sinal E×F recusam).
- Seletor **Layout do teclado** na tela `/test` (endpoint token-gated, persiste); API `/api/prompt_icons_state` expõe `layout/layout_relabeled` por prompt e resumo `v35.v37`; config JSON expõe `keyboard_layout`.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.037.000, KBM 0.55.0. GitHub não publicado (aguardando confirmação do Miguel).

## v36 — plano de keycap estruturado (rótulo legível, tipo, gesto, tamanho)

- Novo módulo puro `kbm_v36`: cada prompt resolvido pela v35 vira plano pronto pro renderer — rótulo humano PT-BR (Espaço, Mouse 4, Roda cima, Ctrl+;, LMB/RMB/MMB, setas), tipo estruturado (teclado/mouse/roda/chord), gesto toque vs **segurar** (roda de armas e mapa carregam o anel de hold) e largura/fonte determinísticas que cabem no slot sem truncar. Cobertura exaustiva host-testada: os 141 códigos nomeados têm keycap legível; chord largo demais recusa (`keycap_too_wide`) em vez de encolher até ilegível.
- Gate herdado da v35: toggle OFF/kill switch/triângulo sem sinal E×F/conflito recusam o plano com o mesmo motivo; `plan_allowed` só com gate + label que cabe. API `/api/prompt_icons_state` expõe por prompt `keycap_label/alt_label/kind/gesture/width/font_permille/fits/plan_allowed/plan_reason` e resumo `v35.v36` (planejados/segurar/mouse/roda/chord/cabem); UI `/test` lista o keycap legível com `(segurar)` e o resumo.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.036.000, KBM 0.54.0. GitHub não publicado (aguardando confirmação do Miguel).

## v35 — resolver de prompt ciente do binding real

- Novo módulo puro `kbm_v35`: catálogo de 30 prompts por contexto (a pé/carro/bicicleta/aéreo/passageiro/natação/paraquedas/barco/mapa + sempre) resolvidos contra o binding vivo do perfil GTA, não contra a tecla factory da etapa. Preset `left` faz triângulo-interagir resolver O e triângulo-veículo P; `mouse` expõe MOUSE4/MOUSE5 como alternativa; `compact` move celular/D-pad/índice para N/L; remap manual (inclusive só-botão-do-mouse e chord Ctrl+tecla) é seguido.
- Decisão fail-closed por prompt: toggle OFF/kill switch vencem, triângulo sem sinal E×F provado recusa (mantém o prompt, sem adivinhar E vs F), ação ausente/duplicada, sem tecla, tecla reservada/sem nome e conflito duro na mesma layer recusam com motivo. `resolved_key` sempre reporta a tecla real + fonte `binding`/`factory` + tecla factory; `would_show_key` só quando mostrar é permitido.
- API `/api/prompt_icons_state` expõe `v35.prompts[]` (ação/contexto/tecla atual/alternativa/factory/fonte/motivo), `pc_key`/`card.pc_key` da etapa seguem o binding e a sombra E×F ganha `would_show_key` resolvido da tecla real. UI `/test` lista os prompts com a tecla atual.
- Renderer continua NÃO provado (`renderer_ready=0`, `draw_allowed=0`): nenhuma troca de ícone é fingida; coleta E×F e gate intactos. PKG Jogos 01.035.000, KBM 0.53.0.

## v34 — editor de bindings ao vivo por contexto + presets/backup/rollback

- Editor web por contexto completo: atual/todos/sempre/a pé/carro/moto/passageiro/bicicleta/aéreo/barco/natação/paraquedas/mapa. Corrige o gap real da v33: swim/parachute/boat/map existiam no perfil mas não apareciam para editar. Segue o contexto do jogo ao vivo, busca ação/tecla, mostra herdadas (sempre + veículo em moto/barco), selo "alterada" vs factory e conflito duro na mesma layer.
- Presets transacionais `pc` (factory), `compact` (sem setas/numpad), `mouse` (botões extras) e `left` (canhoto IJKL), aplicáveis a um contexto ou todos; conflito recusa sem tocar nas teclas. Contexto específico não altera silenciosamente ações globais.
- Backup persistente por perfil no `config.ini` (`backup_key.*`, seq/motivo/preset): snapshot automático antes de bind/capture/reset/import/preset, backup manual e rollback que troca atual↔backup (segundo clique = redo). Preset inválido não apaga backup anterior. Teto do config 32K→128K; dirty só limpa após escrita OK.
- Repair não reseta mais movimento remapeado no restart (preset canhoto IJKL persiste; Tab/MOUSE1/2 mantidos por hardcode do engine); aplicar bind/preset solta teclas seguradas (sem botão fantasma); capture recusada reporta erro; chords com prefixo Ctrl/Shift no editor.
- API token-gated: `/api/bindings_state|backup|rollback|preset`; state expõe `binding_editor`, `def_keys` e `changed` por ação.
- Coleta E×F e gate de ícone intactos — ícone continua sem troca. PKG Jogos 01.034.000, KBM 0.52.0.

## v33 — detecção automática de contexto/layer + arbitragem

- Árbitro puro `kbm_v33`: prioridade overlay > F7 stick > menu > pin manual > veículo automático > a pé; entrada em veículo estável 300 ms, saída imediata/provada, perda breve segura 750 ms, dúvida = a pé + manual, pin sobrevive a flicker/menu/F7/overlay.
- API/HUD expõem contexto/fonte/motivo/confiança/pin/transições/flicker. Coleta E×F e gate de ícone intactos. PKG Jogos 01.033.000, KBM 0.51.0.

## v32 — layers reais swim/parachute/boat/map + chords/tap-hold

- Natação (7), paraquedas (8), barco (9) e mapa (10) viram layers reais: tabelas `out_*` próprias, parsing EN/PT, ciclo END completo e B só-veículos (barco entra, natação nunca dirigindo), API/HUD/web com nome e contexto próprios. Barco herda veículo com override (Espaço sem freio de mão); swim/parachute/map herdam só `both` (sem tiro/reload a pé). Mapa manual = menu de verdade (WASD/setas D-pad, D/→ índice, scroll zoom, sem macro de arma).
- Perfil GTA6 171 ações + 6 automáticas = 177 (`KBM_MAX_ACTIONS` 192); barco aprendível por classe, swim/parachute/map nunca persistidos. Perfil custom antigo recebe as ações novas no merge; JSON custom com layers/aliases PT e round-trip.
- Chords Ctrl/Shift reais (tabelas + bitmask de layers, modificador silenciado): Ctrl+Tab/Shift+Tab arma, Ctrl+→/← rádio VIP, Ctrl+M mods, Shift+M freecam; sintaxe custom `"CTRL+TAB"`.
- Tap-vs-hold: G toque pulso × segurar parceiro, T veículo/barco toque × segurar falar, Alt toque esquivar × segurar trocar de personagem.
- Coleta E×F e gate de ícone intactos — ícone continua sem troca. PKG Jogos 01.032.000, KBM 0.50.0.

## v31 — compatibilidade Fase 0 + inventário de ações completo

- Matriz completa 3 titles × 5 versões como dados; firmware discreto (14.30 e outros fora da lista recusam — a faixa antiga aceitava); KNOWN só o combo exato provado PPSA38500 01.002.001 FW 14.23, outro FW vira compat só-coleta.
- Decisão v31 é a autoridade de `write_allowed`: compat/recusado/desconhecido nunca escrevem (caminho experimental de escrita removido); known só com chave de perfil completa (instalação/modelo/kstuff/elfldr) + evidências + renderer.
- Coleta E×F enxerga qualquer title da família só-leitura e grava o title real; hook de mira continua PPSA38500-only. Ambíguo (2 processos) recusa.
- Inventário action-first 112→161 ações, 16→18 contextos (natação, paraquedas novos; carro/barco/passageiro/telefone/mapa/aéreo completados); divergências tabela×perfil corrigidas (pedal R2, yaw quadrado/círculo, farol círculo, porta-malas D-pad esq. segurar). Cobertura medida na API.
- Coleta E×F intacta. PKG Jogos 01.031.000, KBM 0.49.0, imports idênticos aos da v30.

## v30 — interface TV-first + HID amplo

- MOUSE6–8 funcionam (engine lê 8 botões), roda horizontal vira WHEEL_LEFT/RIGHT bindável, teclas ABNT2/ISO/JIS/F13–F24/MUTE/VOL bindáveis por nome.
- bInterval correto por velocidade USB (HS log, FS/LS linear); velocidade desconhecida declarada, sem ms/Hz inventado. API expõe usb_speed/interval_us/nominal_hz.
- TV-first: safe-area 5%, corpo ≥20px, alvos ≥56px, foco anel 4px, contraste de borda ≥3:1, fonte 100/125/150% persistente, reduced-motion.
- Coleta E×F da v29 intacta. PKG Jogos 01.030.000, KBM 0.48.0.

## v29 — candidato por offset, retenção por boot, janela rotativa

- Chave do diferencial E×F é offset da base da imagem (sobrevive ao ASLR entre boots), descoberta pela união E∪F, `candidates_dropped` e export `schema_version:2`.
- Evicção de capturas preserva os dois boots; parcial `time_cap` é guardado sem contar rótulo; janela do scanner gira a cada rotação do wizard.
- Cobertura negativa por cena (N≥3 e M≥2 obrigatórios), persistência formato 2 (v1 aceito), trava ao concluir a coleta.
- PKG Jogos 01.029.000, imports idênticos aos da v28. Ícone real segue dependente da coleta no console.

## v28 — coleta/sombra E×F estável (persistência entre boots)

- Sessão de coleta E×F salva no console a cada captura aceita (`/data/ps5-control-hub/exf-session.bin`, hashes apenas, checksum+validação) e retomada automaticamente ao reabrir/reiniciar/reinstalar — a coleta de 2 boots deixa de apagar no reboot.
- Desfazer última captura (UI + API `undo`): cena errada não conta, coverage/boots recalculados, wizard repede a cena.
- Sombra só-log: contadores `would_show` E/F/keep por captura, sem desenhar nada e sem alterar input; sem tupla provada, keep/button_only.
- API de ícones mostra a sessão real (coverage/cena/resumed/persisted/sombra), não defaults fixos.
- Nenhum import novo no payload (conjunto idêntico ao da v27). PKG Jogos 01.028.000. Ícone real segue bloqueado até coleta+sombra provadas (v29/v30).

## v27 — zoom/ADS medido, uma fonte de escala, sensibilidades persistidas

- Zoom do jogo medido (`[rbx+0x30]/[rbx+0x34]`, amostrado a 16 ms) é a única escala de zoom: `escala = zoom × preferência/100`. ADS/scope desacelera na tela como PC; cave intacta, escala no produtor por eixo.
- Gates com fallback declarado (faixa 0,010–2,000, frescor ≤250 ms, eixos ≤4×): fora deles vale o comportamento v26 e o log `CAMERA-ZOOM 5s` nomeia o motivo. Look lock (zero sustentado fresco) soma nada e conta o descartado.
- Sensibilidades separadas persistidas: hip cm/360, ADS %, scope % (novo), veículo % (novo), Y %. Migração única reseta ao baseline v26; depois o ajuste fica. Filtros e fallback analógico seguem forçados.
- API/UI/HUD: zoom, escala efetiva, contexto, fonte e motivo de fallback; sliders scope/veículo.
- Não é a v100: ícone dentro do jogo continua sem troca (gate v25 intacto). PKG Jogos 01.027.000, KBM 0.45.0. Nada escrito no PS5.

## v26 — câmera livre P0 (histerese raw, um dono, log de entrega)

- Histerese: hook silencioso ≤250 ms mantém o mouse na câmera (nunca entrega ao analógico), até 500 ms com o mouse mexendo; menu/idle só depois disso. Sinal explícito (overlay/roda Tab/pointer/F7/pausa/calib/dpad) cai na hora, sempre com motivo nomeado.
- Um acumulador atômico dx/dy (milli-counts, par nunca rasgado), um dono por report sob o mesmo lock: câmera XOR ring analógico. Ring limpo ao adquirir/cair e a cada tick com raw ativo — sem replay. Pendente >250 ms ao drenar é descartado e contado (sem salto pós-menu); queda/aquisição descartam pendente contado.
- Produtor barato: report só acumula; injector drena/flusha a cada tick com hook fresco (sem syscall por report). Telemetria frame_hits a 16 ms (idade do hook medida, não estimada pelo poll de 150 ms).
- Log `CAMERA-RAW 5s`: reports por dono, frames, holes, delivered/max_delta, dropped_stale/transition, clip127, acquires/holds, pending, gap p50/p95, quedas por motivo. API: `camera_state`/`camera_reason`.
- Não é a v100: ícone dentro do jogo continua sem troca (gate v25 intacto); zoom/ADS da cave é o P1 seguinte. PKG Jogos 01.026.000, KBM 0.44.0. Nada escrito no PS5.

## v25 — toggle ícones reais + perfis (padrão seguro OFF)

- Toggle persistente Ícones reais ON/OFF (default OFF): UI F10/F11, API `/api/prompt_icons_toggle` + `/api/global`, Ctrl+Alt+I no jogo; OFF = kill switch/rollback imediato (3 níveis drenar→restaurar→verificar com journal).
- Perfis extensíveis title/versão/firmware: conhecido PPSA38500/01.002.001; compat PPSA38500+PPSA01547/01.003.001 (coleta; experimental só assinatura única+bytes esperados+backup+kill+stack+gravável); resto recusado; desconhecido nunca escreve. Chave fw×title×versão×kstuff×elfldr.
- Triângulo→F arma só com gate completo; sem renderer/sinal/assinatura provados, estado `collect`/`armed` sem escrever. Pesquisas TrueKeys/larp/runtimes/GFx/PS5 incorporadas como arquitetura/gates, sem offsets/DLL/fontes vazadas.
- PKG Jogos 01.025.000, KBM 0.43.0. Nada escrito no PS5.

## v23 — ícones de verdade, não legendas

- Módulo `kbm_prompt_icons`: gate fail-closed um-prompt-por-vez triângulo→F, E, Espaço, R, Tab, D-pad; coleta automática title/versão/FW/sinal/assinatura; overlay/native só com evidência do console.
- Config `prompt_icons_mode/stage` (default collect/triângulo-F), API `/api/prompt_icons_state`, assets originais `assets/icons-v23/`, testes host.
- PKG Games 01.023.000, KBM 0.41.0. Nada vazado/pirata/assets Rockstar; nada escrito no PS5.

## v22 gate1+2 — correções bloqueantes (evidência: vídeo do Miguel)

- Vídeo: câmera gira em alguns momentos e fica quase parada em outros com o mouse mexendo; settings do GTA sensibilidade visão/mira H/V 14, aceleração 0, curva Agressiva 4/4, assistência desligada. Leitura: Mira 1:1 caindo para o analógico (ou analógico o tempo todo) com curva agressiva = quase nada no meio, giro na borda. Correção em três frentes: indicador de motivo, estimador analógico e checklist dividido.
- B1 `aim_reason` único (`ativa/menu_jogo/camera_idle/hook_stale/paused/dpad/calib/overlay/pointer/stick/wheel/unsupported/blocked/...`) em API/runtime, banner PT-BR no `/hud` e `/test` ("Mira 1:1 ATIVA/INATIVA — motivo"), toast só em transição sustentada >1 s (anti-spam 5 s), log `AIM-TRANSITION`, `paused` atualizando mesmo pausado. `menu_jogo` (tempo do jogo congelado) ≠ `hook_stale` (jogo rodando, hits parados) ≠ `camera_idle`.
- B2 estimador analógico boxcar com dt real coberto: velocidade constante igual em 125/250/500/1000 Hz e qualquer fase (teste ±5%); baseline forçado sens=16, analog_sat_cps=3000. Checklist: aceleração raw 0 × fallback máximo, curva Linear (nunca Agressiva), sensibilidade H/V raw não usa × fallback máxima.
- B3 DPI informado persiste (indicador no `/hud`/`/test`); forçado só raw_cm360=250 (25,0 cm/360 no DPI informado). B4 aviso Boot clip_127 no `/test`/API.
- Gate2: passageiro nunca persistido por classe; sem tecla morta no `/hud`/`/test`/ajustes (RMB veículo/passageiro sem função explícita, RIGHT só a pé/mapa/ar, E buzina/H faróis separados, END ciclo completo a pé→carro→moto→passageiro→bicicleta→avião); binds lay_5/lay_6 nos ajustes com herdados da moto; F10/F11 tabela única por modo, abrir ajustes preserva camada manual (com aviso), Shift+F10 ajuda/zona morta. Mapa: em `menu_mode` setas/WASD enviam D-pad real — **→ ou D abre o índice** — sem quebrar WASD de gameplay (teste M→mapa→→/D).
- Ícones PC/inventário: `diagnostico-v22/INVENTARIO-TECLAS-PROMPTS.md` com todas as teclas por contexto (herança resolvida); legenda `/hud` segunda tela/PiP, inject só diagnóstico reversível Exp0–Exp3 (Exp1 reversão inclui apagar o PNG), sem prometer troca interna sem prova.
- PKG Games 01.022.000 rebuildado; nada escrito no PS5, nada no GitHub nesta tarefa.

## v21 — detecção sem F, END manual, diagnóstico bruto, cm/360 e Shift 3 modos (v14/v20 preservadas)

- Detecção automática só leitura via DMAP (`inveh` + classe/vtable); dúvida = a pé; F só TRIANGLE; F rescue removido. END manual cicla a pé/carro/moto/avião sem detecção confiável e é a única exceção WASD→R2/L2, com aviso fixo em `/test` e saída automática para a pé em overlay/menu PS, desconexão, contexto/título e retorno da detecção. Diagnóstico em `/test` com `in_vehicle` bruto, classe RVA hex, camada, modo, idade da leitura e exportação de log; barco/heli/passageiro não provados pelo código.
- WASD a pé/desconhecido/overlay nunca L1/L2/R1/R2; saída travada no toque ao mudar contexto. Menu PS/contexto/desconexão soltam tudo e descartam mouse acumulado; foco `fa==0`/inválido não trava overlay.
- E TRIANGLE puro; T=L2 sem ADS; R/V=SQUARE; Ctrl=CIRCLE; scroll sem mirar troca arma por macro L1/D-pad sem L2/R2, menu cancela macro/fila, scroll mirando zoom; RMB veículo sem pulso L1, LMB veículo=R1, avião A/D guinada SQUARE/CIRCLE; perfil GTA6 121→102 ações.
- DPI 100..32000, raw cm/360 x10 persistido com migração, ADS só RMB físico; raw sem filtros no caminho direto; HID int32/Boot correto; analógico de reserva sem saturação imediata e saturação configurável; Shift segurar/clique/duplo clique sem corte de 100 ms.
- Mesmo SDK/compilador da v20; PKG Games 01.021.000, KBM 0.39.0. Nada escrito no PS5, nada publicado no GitHub, framegen fora, sem vídeo e sem glifos no jogo.

## v20 — estudo GTA V, gate 3 agentes, combate/E/scroll (v18 preservada; v19 interna)

- Bugs Miguel: W atirava/RMB roda/LMB cover = layer veículo a pé; rifle L1 E não pegava/W travava. Correções: game_on_foot_rescue, E sequencial L1→△→✕ latch, touchpad só M, T Talk L2, Shift clique L3 sem Cross, RMB veículo pulso L1/drive-by, scroll contextual GTA V, setas D-pad, Mouse5/Y/I/U experimentais segurando 300 ms, migração v20.
- Gate sequencial Agente1→2→3 com loops até aprovação final.
- Testes host/HTTP/i18n 9×202/ASan; PKG Games 01.020.000 validado/round-trip na VM. Nada escrito no PS5; framegen fora; HUD sem inject.

## v18 — semântica de interação E△/T Talk/M mapa, R recarregar, V ameaçar, Shift correr (v17 preservada)

- **Feedback:** Miguel notou triângulo = E pegar itens (confundiu com X), sugeriu T = Talk; quadrado ameaça em assalto estava junto do R; Shift não corria.
- **Mapa final:** E = △ interagir/pegar item (segurar E 650 ms = social touchpad, soltando o △ para não entrar no carro cumprimentando), F = △ só veículo, T = Talk/conversar/cumprimentar (touchpad a pé; segurar T no carro = porta-malas), M = mapa (segurar), Enter = ✕ confirmar menus, Espaço = ✕ pular, R = □ recarregar, V = □ ameaçar/golpe (S+V armlock), Caps = foco a pé/carro, V = foco moto/avião. R/V e E/F compartilham botão do DualSense: quem decide é o contexto do jogo, legenda sem prometer o contrário.
- **Shift correr:** segurar Shift (esq./dir.) + WASD = L3 + pulsos de ✕ 90 ms ligado/desligado (seguro se o jogo pedir apertar X repetido para correr/sprint); Shift parado não pula; soltar Shift ou direção para na hora e volta a andar; diagonais incluídas; stamina é do jogo. Caps não é caminho único de sprint.
- **Migração:** flag `luna_v18_migrated` one-shot só para defaults antigos conhecidos (foco V→Caps, melee R→V, porta-malas T both→só veículo, E Cross→△, run L3→L3+pulsos); remapeamento deliberado preservado; ações novas `talk`/`reload`/`veh_focus`/`bike_focus`/`air_focus` entram no perfil antigo.
- **Legenda/i18n:** tela com △E, T Talk, M mapa, □R, □V em 9 idiomas (202 chaves), remapeamento rápido com Talk/Recarregar/Ameaçar, OUTNAMES com HOLD_SOCIAL/RUN_PULSE.
- **PKG v18:** `entrega/v18/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `8e185090e6c085e2e493111af20ea373ba6082b61516ce71dc6824ba29db92b3`, ELF SHA-256 `8da58136d1471294efac8c278072d7586f934980c106e370d638f27729f1fd14`, Games 01.018.000. Suíte host/HTTP/i18n 9×202/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v17 — vetor contínuo do mouse X/Y, seta para qualquer ângulo, NPC E interagir/pegar, M mapa/cumprimentar (v16 preservada)

- **Causa “sem meio-termo X/Y”:** anti-jitter decidia X e Y separados e Y-stabilize 35% apagava Y minúsculo com X dominante (ex.: (10,1) virava quase cardinal; (2,1) distorcia 2:1 para ~5,7:1); HID 16-bit clamp por eixo ((300,200)→(127,127)); Mira 1:1 truncava milli-counts para int8 com carry por eixo; pointer truncava por eixo; mouse→D-pad zerava o eixo menor; tela de teste só acendia setas cardinais por sinal de `last_dx/dy`, sem decay.
- **Correção vetorial:** anti-jitter com um ganho escalar para X+Y (ângulo preservado; flick/diagonal exatos; microvetor com carry vetorial; reversão atenua o vetor inteiro); Y-stabilize adaptativo/deferido (diagonal rasa sustentada não perde Y; flick mantém ângulo); HID clamp vetorial ((300,200)→(127,84)+carry exato); Mira 1:1 recebe milli-counts direto (`gta6_feed_milli`); pointer radial com carry; D-pad diagonal emite os dois eixos; carry analógico com truncamento de sinal estável e saturação sem linger.
- **Tela:** mira SVG com seta/ponto contínuo, rastro, ângulo (0° cima, 90° direita) e magnitude counts/s; backend agrega vetor bruto em janela de 120 ms (`vector_x_milli/vector_y_milli/vector_seq`), decai ao centro ao parar. Teste visual: mover em círculo/diagonal e ver a seta acompanhar suave, sem pular só para cima/lado.
- **NPC/layer (vídeo “CUMPRIMENTAR X”/HEATHER):** E = Cross interagir/pegar item a pé (segurar E = alias social touchpad; reparo de config antiga incluído), M = mapa/touchpad e cumprimentar, legenda em 9 idiomas; pickup nunca no M. Layer estável: entrada em veículo exige flag estável por 300 ms, saída a pé imediata, overlay com detecção desconhecida e detecção perdida voltam para a pé (nunca restauram veículo às cegas), diagnóstico `layer_reason`/`layer_seq` na tela/API/log. RMB mirar não sequestra WASD; sequência andar→mirar→soltar→E→M→andar testada.
- **PKG v17:** `entrega/v17/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `36382da99eba488f903ec1e3ce4df52841032c80ead3520638d01661fdfbaa56`, ELF SHA-256 `4f27b56a54ea3da2e00f09978314cf61d63a866a84e264675350906458e604c0`, Games 01.017.000. Suíte host/HTTP/i18n 9×198/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v16 — auditoria completa de inputs: S nunca L2 a pé, mapa PC GTA expandido (v15 preservada)

- **Causa do relato v14:** W errado + S=L2/conversa + A/D certos = layer de veículo ativa a pé (W=R2, S=L2 substituem movimento; A/D seguem direção), por manual F/B dessincronizado sem detecção, overlay restaurando layer salva e/ou config antiga roubando o S. Engine sem inversão: W ly=1, S ly=255, A lx=1, D lx=255, diagonais 90.
- **Layer/config:** overlay reavalia detecção; auto→manual e variante sem hook notificam modo manual F/B; F com detecção presa resgata para a pé em 1,8 s sem aprender classe; reparo/migração one-shot de config antiga (S roubado, zoom no scroll, C olhar-atrás→agachar, notify, merge custom antigo) preservando remapeamento legítimo (ESDF com troca); bind em sessão não rouba movimento; F/B nos ajustes não alternam layer; migração de pasta retomável.
- **Mapa:** perfil GTA6 expandido (108 ações + 6 automáticas): E interagir/agarrar, Ctrl/C agachar, Shift correr, Alt esquiva, Tab segurado roda em todos os layers, scroll arma anterior/seguinte por macro L1+D-pad com fila/delta, números 1–8 slots + 9 mão, zoom `[ ]`, rádio vírgula/ponto + segurar `/` desligar, T/Y segurar subopções/porta-malas, `[ ]` baixar/levantar, luta WASD+R com S+R armlock. Mapa/pause: scroll navega, sem macro de arma.
- **Tela/API:** bússola WASD com seta, layer/perfil/vetor efetivo e aviso de reparo em `/api/test_state`; legenda de prompts corrigida; i18n 9×191.
- **Pesquisa/QA:** sensação nativa Warzone/Fortnite + GTA V PC em `evolucao/PESQUISA-NATIVA-V16.md` (fontes secundárias marcadas; fronteira anti-vazado/pirata registrada); três revisores independentes + QA final antes de empacotar, achados altos corrigidos.
- **PKG v16:** `entrega/v16/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.736.088 bytes, SHA-256 `26d31a749f490c6720ad48395ee7b0daf1db5736fb6c2c32391c3bbb36e4e10b`, Games 01.016.000. Suíte host/HTTP/i18n/JS/ASan-UBSan, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v15 — retorno do menu PS, F10/F11 toggle e precisão do mouse (v14 preservada)

- **Teste real v14:** primeira entrada no GTA 100% no 14.23; bugs ao voltar do menu PlayStation, mouse USB sem sinal, F11 reabrindo ajustes/roubando foco, sensibilidade lenta e eixos imprecisos.
- **Menu PS ↔ GTA:** máquina de estados testável reconcilia foco, PS/Windows, Enter/clique no card e câmera viva; overlay `ps_menu` não fica preso quando a API de foco está stale.
- **Mouse USB:** contadores por geração de take; worker do teclado não apaga atividade do mouse nem dispara retake falso.
- **Ajustes:** F10 abre, F10/F11 de novo fecha com debounce e devolve controle ao jogo; Ctrl+Alt+M e M 3× alternam; Shift+F10 mede zona morta; F12 não é menu.
- **Mira:** analógico 16 × Mira 1:1 8 separados, migração segura de `sens=8`, presets Suave/Normal/Rápida/Extrema, DPI/cm360, indicador Mira 1:1 × Analógico com motivo, hotkeys no caminho ativo com repetição. Analógico radial em milli-stick com carry fracionário; GTA smooth 12 ms/deadzone 14/curva 40 no fallback.
- **Anti-oscilação:** filtro leve padrão/Forte opcional sem atraso de flick, carry milli-count nos dois caminhos, deadband adaptativo, estabilização Y, diagnóstico de oscilação/ruído e calibração guiada de centro/ruído em 3 s.
- **PKG v15:** `entrega/v15/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.670.516 bytes, SHA-256 `5928f01e4c26e893fbe8f43a430d4238329ad92bb293068202d73099bfebc22c`, Games 01.015.000. i18n 9×180, JS, ASan/UBSan, suíte host/HTTP, validator/checksums/round-trip OK. Nada escrito no PS5; framegen fora; HUD ainda sem inject.

## v14 — categoria Games: abertura offline sem sessão PSN (v13 preservada)

- **Teste real da v13 no PS5 14.23:** instalou e o ícone apareceu na aba **Mídia**, mas ao abrir o PS5 pediu **“Inicie uma sessão para usar os recursos online”**. Miguel voltou sem logar; instalação OK, abertura bloqueada antes do código rodar.
- **Causa:** param de Media (`applicationCategoryType=65536`, badge 2, sem `gameIntent`) com contêiner content type `0x20` de jogo — combinação inconsistente. Media espera contêiner `0x26` e a Sony trata mídia/entretenimento como recurso com internet + PSN.
- **Correção:** Games (`applicationCategoryType=0`, `contentBadgeType=1`, `gameIntent.permittedIntents=[launchActivity]`), `contentVersion` 01.014.000, mesmo title/content ID, payload/launcher/ícone da v13. Validador de staging agora rejeita categoria Media/badge errado/sem `launchActivity`.
- **PKG v14 gerado/validado na VM:** `entrega/v14/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `899f4704602688ac0f9b8c125a83dbc39b7552add744ff6983444dc30e491b33`. Validator/checksums/reader/launch-readiness aceitos, contêiner `0x20` coerente com Games; round-trip com payload/icon byte a byte, param extraído categoria 0/badge 1/01.014.000/`launchActivity` (builder normaliza DRM free→standard e versões 0→0x0200...). Suíte host/HTTP/i18n/JS passando.
- **Reteste:** excluir a v13 antes (categoria pode ficar cacheada; update por cima pode não re-registrar), instalar a v14, procurar em **Jogos** e abrir sem logar. Detalhe/fontes em `evolucao/ERRO-ABERTURA-PSN-MIDIA.md`. Nada escrito no PS5 pela VM.

## v13 — revisão independente v11: segurança, UX guiada, HID/F8 e launcher (v11/v12 preservadas)

- **PKG v13 gerado/validado na VM:** `entrega/v13/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `27c8f9214df4de92de062fac01cf41e6c36a20160c578bcffd3abe3ccc7ecc4e`, `contentVersion` 01.013.000; ELF v13 SHA-256 `b3db9767768675a7beeeb72ce890af54df2eeaa06f03a9469286e5f0ef7a45cf`. Validator/checksums/reader/launch-readiness aceitos; round-trip com `luna-kbm.payload` e `icon0.png` byte a byte e `icon0.dds` presente. V1–v12 preservadas; nada escrito no PS5. Achados/correções/backlog em `evolucao/REVISAO-INDEPENDENTE-V11.md`.
- **Segurança:** gearscan (página/start/stop/download) e `/api/test_state` exigem token de sessão; diagnóstico fail-closed em overflow/redação; request parcial não executa; corpo POST com deadline absoluto; backup de config com tamanho verificado; confirmação de físico desligado expira em 10 min; watchdog anti-presa notifica uma vez com stream silencioso.
- **UX guiada:** bloqueios de launch (outro título, title inválido, input stale) aparecem antes do passo de desligar o físico; barra de ações/aviso sticky; instrução de desligar o DualSense na tela em 9 idiomas (i18n 9×164) e no README-TESTE; Iniciar não ativa o virtual antes da prova; foto como diagnóstico primário; preview v11 rotulado ilustração.
- **HID/F8:** F8 ativa só com mouse provado e fresco, senão retake; latch anti-redisparo com F8 segurado; decode parcial/combinado mantém a metade boa (130 checks); `req_len` limitado a dois pacotes.
- **Launcher:** timeouts send/recv, handshake de identidade `/api/ping`, `LUNA-E05` para 8099 sem identidade/tela que não fecha, mensagens distintas e lembrete único em vez de loop mudo.
- **Processo:** staging raiz canônico sincronizado (5 arquivos, sem manifesto dentro); entrega v13 com PKG em destaque e pasta `PPSA51258` em `nao-instalar-junto/`.
- **Testes:** i18n/JS, suíte host completa, HTTP com negativos sem token, ASan/UBSan (guided/hidcompat/luna), payload/launcher rebuildados. Backlog documentado: i18n completo dos ajustes/backend, abrir todas as interfaces HID, backup transacional, auth netin, validação PKG independente. Ainda **não testado no PS5 14.23**.

## v12 — matriz kstuff + diagnóstico de loader (v11 preservada)

- **PKG v12 gerado/validado na VM:** `entrega/v12/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.944 bytes, SHA-256 `bf01111239d7b53c449812683c573645cfd5410feb27d93223eaeb20384a8a85`, `contentVersion` 01.012.000. Validator/checksums/reader/launch-readiness aceitos; round-trip com `luna-kbm.payload` e `icon0.png` byte a byte iguais ao staging e `icon0.dds` presente. V1–v11 preservadas; nada escrito no PS5.
- **Veredito de compatibilidade:** o PKG não é agnóstico de qualquer stack; depende do contrato kstuff FPKG/FSELF fake-signed + imagem marcada + licença de teste. Dentro dessa família é, em tese, agnóstico da variante: ElKerninoStuff 0.1.x 14.xx e kstuff-ng v1.06 `kstuff-14xx.elf` são os candidatos reais em 14.23. kstuff-ng v1.05 e kstuff-lite não cobrem FPKG 14.xx. Matriz em `evolucao/MATRIZ-KSTUFF-COMPATIBILIDADE.md`.
- **Launcher:** aguarda elfldr em 9021 por até ~15 s com uma notificação só; códigos estáveis `LUNA-E01` payload ausente, `LUNA-E02` elfldr não responde, `LUNA-E03` falha de envio, `LUNA-E04` payload enviado mas tela não subiu. Se o ícone nem abre, a falha é antes do launcher (kstuff ausente/não pronto/arquivo errado/HEN sem FPKG) e se diferencia por foto/checklist.
- **Diagnóstico:** categoria autoteste `kstuff` (9 idiomas, i18n 9×161), compatibilidade exporta `pkg_contract`, `readiness_message`, `loader_port` e `technical_fallback`; tela mostra contrato/porta/mensagem de prontidão. Pasta/ELF seguem plano B técnico, não caminho principal.
- **Testes:** i18n/JS, suíte host completa, HTTP, payload ELF v12 e launcher rebuildados. Ainda **não testado no PS5 14.23**; Rest Mode e GTA VI em 14.23 seguem com relatos/pendências nas fontes primárias.

## v11 — PKG instalável gerado/validado na VM + tema roxo/rosa compacto

- **PKG único gerado:** `entrega/v11/UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 4.604.942 bytes, SHA-256 `ad4354834ef960f047776e33bf2286ce09c2a26adca80e55af97f0143c5d09a1`, `contentVersion` 01.011.000, title `PPSA51258`.
- Builder: LibProsperoPKG SvenGDK commit `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`, GPL-3.0-or-later, compilado/executado na VM com .NET SDK 10.0.116 após autorização específica de Miguel; wrapper próprio `tools-pkg/LunaPkgTool/` (build/validate/extract, warnings como falha).
- Validação VM: staging estrutural OK; launch-readiness fonte/pacote OK; validator e checksums aceitos; reader FullDebug, 15 entradas CNT, imagem plain/fake-signed; extração de 14 arquivos com payload e icon0.png byte a byte iguais, `icon0.dds` presente; `param.json` normalizado pelo builder (`applicationDrmType` free→standard, versões de sistema/SDK 0→0x0200...), registrado no round-trip.
- UI funcional/clara sem atrasar o PKG: tema padrão LUNA roxo/rosa alinhado ao ícone, personalização azul/verde/vermelho/alto contraste, idioma+tema em menu compacto mostrando valor atual, dropdowns nos ajustes, persistência, foco visível e preview `assets/luna-kbm-vi-preview-interface-v11.png`. Backlog de refinamento pós-teste em `evolucao/UI-BACKLOG-POS-TESTE.md`.
- Testes: i18n 9 idiomas × 160 chaves + overflow/temas, JS inline, suíte host completa, HTTP, payload ELF v11 e launcher rebuildados.
- **Pronto para o teste único do Miguel**, com prova final ainda no PS5 14.23 dele. Risco: kstuff FPKG 14.xx exato desconhecido; sem ele o PKG pode instalar e não abrir. Nada foi escrito no PS5.

## v10 — staging PKG pronto, builder aguardando confirmação específica

- Staging de PKG v10 em `entrega/v10/pkg-staging/`: somente `eboot.bin`, `luna-kbm.payload`, `sce_module/libc.prx`, `sce_sys/icon0.png` e `sce_sys/param.json`; manifesto fora do staging para não entrar no pacote.
- `contentVersion` 01.010.000, title ID `PPSA51258`, content ID `UP9000-PPSA51258_00-PS5KBMBRIDGE0000`; payload residente continua `luna-kbm.payload` para não ser fake-signed por engano e confere byte a byte com o ELF v9.
- LibProsperoPKG auditado em texto: SvenGDK, commit `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`, GPL-3.0-or-later, .NET 10, pacotes para kstuff-ng com fake-sign/imagem fake/licença de teste.
- **`.pkg` ainda não gerado**: a compilação/execução do builder foi interrompida por checagem de risco de execução do ambiente. Próximo passo é confirmação específica para compilar/executar esse código pinado na VM, gerar `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg` e validar round-trip/hash/payload.
- Roteiro curto do Miguel e checklist de kstuff/FPKG em `entrega/v10/README-TESTE-MIGUEL.md` e `entrega/v10/CHECKLIST-KSTUFF.md`. Nada escrito no PS5.

## v9 — triple touchpad/M, padrão PC e plano de inject seguro

- Menu sobre o jogo por gesto do Miguel: **touchpad/M três vezes rápido** abre a tela LUNA de sensibilidade, mapeamento, teste e configurações sem fechar o GTA. Detector puro host-testado: 3 toques em até 0,9 s, gaps até 0,45 s; segurar/devagar não dispara; terceiro toque é suprimido do jogo para não alternar o mapa de novo.
- `menu_hotkey` configurável: `all` é o padrão novo (triple touchpad/M + F11 + Ctrl+Alt+M), além de `triple_touchpad`, `both`, `f11` e `ctrl_alt_m`, com seletor multilíngue na tela `/test`, persistência INI/API e testes HTTP.
- Padrão PC documentado e conferido no perfil: WASD andar, Shift correr, F entrar/sair do carro, E interagir/pegar item, Tab segurado roda/equipamento, M mapa/touchpad.
- Pesquisa/plano de inject de prompts em `evolucao/PROMPTS-INJECT-OVERLAY-2026-12-28.md`: só por title/versão, assinatura antes de escrever, sem sobrescrever arquivos originais, um prompt por vez e fallback para legenda LUNA. Overlay nativo continua não provado; entrega é menu por hotkey/browser/notificação + ajustes ao vivo.
- Fronteira registrada: nenhum build/código/assets vazado ou pirata de GTA foi baixado, usado ou redistribuído; só fontes públicas legítimas, documentação, repositórios licenciados e comportamento observável.
- `contentVersion` 01.009.000. Continua sem `.pkg` final e sem prova no PS5 14.23; Miguel só testa com PKG.

## v8 — plug-and-play multilíngue, autoteste e staging PKG

- Tela `/test` refinada TV-first: botão Iniciar, status de dispositivos, passos numerados, autoteste por categoria (instalação/dispositivo/virtual/launch/versão GTA), compatibilidade, sliders de sensibilidade/ADS/Y, seletor de atalho do menu e remapeamento rápido visual.
- Idiomas da tela plug-and-play: pt-BR, en, es, ru, fr, de, it, ja e zh, com seletor visível, detecção inicial, persistência local/config e fallback; teste de paridade 9 idiomas × 152 chaves e guarda de overflow de rótulos curtos. Ajustes ganham núcleo traduzido e botões para os mesmos idiomas, com fallback seguro.
- Backend `/api/test_state`: autoteste em 6 etapas, compatibilidade firmware/title/versão, raw aim só com par provado `PPSA38500` + `01.002.001`, fallback KBM sem hook em versão desconhecida, framegen sempre desligado e estado do menu/perfil.
- Menu verificável na VM: F11 e/ou Ctrl+Alt+M configurável, ajustes ao vivo Ctrl+Alt+setas/PageUp/PageDown para sensibilidade/ADS/Y com clamp e notificação, sem inventar overlay in-game nem chord L1+touchpad sem prova.
- Legenda de prompts corrigida contra `data/profiles/gta6.json`; HUD dentro do jogo continua sem sobrescrever arquivos e sem promessa por versão.
- Staging PKG: payload residente renomeado para `luna-kbm.payload` para builders fPKG não fake-signarem o ELF; app sem cópia duplicada; `contentVersion` 01.008.000; validador estrutural `tools/validate_pkg_staging.py` com manifesto/hash.
- Licenças/origem: `NOTICE`, `THIRD_PARTY_LICENSES.md` e checklist de GitHub; ideias estudadas e reimplementadas, GPL/créditos preservados, LPZ/Sony/Rockstar fora.
- **Ainda sem `.pkg` final e sem prova no PS5 14.23.** Miguel só testa com PKG; pasta/ELF/ZIP são desenvolvimento. Bloqueios para o PKG: builder auditado pinado/build local autorizado e variante exata do kstuff FPKG 14.xx do console.

## v7 — abertura automática do GTA e fluxo plug-and-play numerado

- Máquina de estados de lançamento no backend: `idle → launching → confirming → launched` ou `manual_fallback/blocked`, com exatamente-uma-vez, geração anti-TOCTOU, deadline de 45 s, confirmação pelo título rodando e retry limitado/logado.
- Gates antes de lançar: teclado+mouse validados e frescos, DualSense virtual ativo, físico desligado confirmado por Enter em borda de subida, title ID `PPSA#####` válido, nenhum outro big app aberto e físico conhecido não ligado. Enter segurado desde o teste não confirma; duplo Enter/clique não duplica launch.
- Formas de chamada pesquisadas sem inventar layout: primeira tentativa `argv={NULL}`, `param=NULL`; erro genérico pode tentar contexto de 32 bytes só com `structsize=32`; `rc>0` e `rc==0` só viram sucesso após `current_title == selected_title`; slot busy `0x80940033` tem retry limitado; erros sem retry caem para fallback após janela curta.
- Fallback manual imediato sem travar e sem perder teclado/mouse, com instrução WASD/setas + Z/X + Enter.
- UI `/test` plug-and-play: passos numerados 1–6, status de dispositivos conectados, sinal recente, físico conhecido/ligado, tentativa/rc do launch, estados launching/confirming/blocked/manual_fallback/launched e legenda visual de prompts.
- Ativação guiada: quando teclado+mouse ficam verdes no teste, a LUNA solicita o DualSense virtual mesmo se uma configuração antiga tinha auto-activate desligado, respeitando diagnóstico/standby/pausa.
- `/api/test_state` expõe objeto `launch` redigido (estado, tentativas, modo de parâmetro, rc hex, app_id, deadlines relativos), físico conhecido/contagem e frescor dos gates; sem token e sem log de keystrokes.
- Framegen continua desligado/não integrado e fora do caminho crítico.
- Testes host/HTTP simulados: sucesso, erro, timeout, slot busy, símbolo ausente, title inválido, gates incompletos, stale, físico ligado, outro título, já rodando, duplo Enter/launch e fallback.
- Continua **não provado no PS5 14.23**: a prova final é o teste único do Miguel com o pacote automático.

## v1 — tela guiada, F8 e fluxo seguro

- Nome oficial: **LUNA KBM VI**, subtítulo **“Teclado & Mouse para GTA VI”**.
- Nova tela `/test` em português, tela cheia para TV, uma instrução por vez.
- Teclado virtual grande: tecla pressionada acende; validada fica verde com check.
- Painel do mouse: movimento X/Y, clique esquerdo/direito e roda.
- Checklist Hub/USB/teclado/mouse/DualSense virtual/DualSense físico/GTA/framegen.
- `/api/test_state` somente em memória, sem gravar keystrokes em log/disco.
- Comandos sensíveis do teste protegidos por token de sessão.
- Correção do bug do F8: mouse silencioso sem ativação agora dispara recuperação limitada com backoff, em vez de não fazer nada.
- Watchdog de mouse silencioso mais rápido e com recuperação automática limitada.
- Fluxo seguro: só pede desligar o DualSense físico depois de teclado, mouse e virtual provados; confirmação por Enter.
- Seletor de title ID do GTA VI com opções conhecidas e manual validado `PPSA#####`.
- Abertura automática atrás de flag desligada por padrão; fallback manual visível sem travar.
- Framegen apenas status desligado/não integrado; não bloqueia o jogo.
- Launcher abre `/test`, detecta Hub já rodando e não duplica.
- Ícone original simples da LUNA; créditos/licenças das bases preservados.

## v2 — compatibilidade HID ampla e identidade visual

- Inventário completo de interfaces/endpoints do config descriptor, com score e seleção automática da interface útil.
- Boot HID simples continua prioritário para teclado/mouse genéricos com USB próprio.
- Fallback report protocol com parser de HID report descriptor: report ID, eixos 8/12/16-bit, wheel, botões, teclado array e NKRO bitmap.
- Dispositivo composto/receptor único, segunda interface útil, múltiplos endpoints interrupt-IN e alt setting como fallback.
- USB_FS ampliado para até 8 endpoints, com identidade iface/endpoint/candidato/protocolo por report.
- Owner por endpoint: chatter idle de outro endpoint não derruba tecla/botão; mouse com botão segurado não é roubado.
- Reclaim de driver do PS5 continua rate-limited sem parar após 10 vezes; protocolo boot/report restaurado.
- Diagnóstico exportável na tela e inventário resumido em `/api/test_state`.
- Ícone/capa original LUNA KBM VI: silhueta feminina fictícia, lua rosa, skyline/palmeiras, teclado/mouse e texto legível; PNGs 1024/512/256/128 e `icon0.png` 512×512.
- Fixtures HID variadas: 128 checks no teste host.
- Sem promessa de suporte universal a dispositivo proprietário/vendor sem descriptor padrão, Bluetooth direto ou handshake proprietário.

## v3 — lançamento, gates e polimento

- Gate de lançamento explícito em `/api/test_state`: `launch_auto_enabled` mostra se a build é segura/manual ou experimental/automática.
- Build padrão `luna-kbm-vi-v3.elf`: abertura automática desligada, fallback manual visível, sem travar teclado/mouse.
- Variante separada `luna-kbm-vi-v3-launch-exp.elf`: tenta `sceSystemServiceLaunchApp(title, NULL, NULL)` somente depois de todos os gates; assinatura/semântica ainda não provadas no 14.23.
- Tela mostra “abertura manual segura” ou “abertura automática experimental” no checklist do GTA.
- Página de ajustes renomeada para LUNA KBM VI, preservando crédito à base PS5-Control-Hub.
- Diagnóstico exportável e inventário HID mantidos; framegen continua desligado/não integrado.
- Segunda capa original semirrealista preservada como alternativa em PNGs, sem substituir o icon0 de silhueta até o Miguel escolher.
- Próximo avanço depende de teste real no PS5, title ID/versão exata do GTA e resultado do mouse USB; por isso as iterações param na v3.

## v4 — calibração, saúde USB, anti-presa e backup

- Calibração guiada na tela `/test`: DPI, cm medidos, graus girados e cm/360 desejado geram sensibilidade, ADS e razão Y recomendados, com cálculo visível antes de aplicar. Aplicar exige token da sessão quando a tela foi aberta pelo app/F11.
- Saúde USB ao vivo em `/api/test_state` e na tela: polling estimado, gap médio/jitter/máximo, gaps acima de 50 ms, idade do último report e status ok/silencioso/jitter/gappy para teclado e mouse.
- Anti-tecla/botão preso: segurar tecla por muito tempo só avisa; liberação automática só se os reports pararem, com notificação em português. Não libera tecla segurada legitimamente enquanto há reports.
- Diagnóstico `/api/diag` redigido: IPv4, token, Authorization, api_key, secret e password são mascarados antes de compartilhar.
- Backup de configuração: ao salvar, guarda `config.ini.bak` anterior e `config.ini.manifest` com tamanho/checksum; se `config.ini` sumir ou ficar vazio, tenta restaurar do `.bak`.
- Testes host novos `test_luna` cobrindo calibração, health, watchdog, redação e manifesto; suíte completa e HTTP passando na VM.
- Continua não testado no PS5 14.23; abertura automática segue desligada na build segura e framegen segue não integrado.

## v5 — português nos ajustes e segurança da rede local

- Ajustes completos em **Português (BR)**: dicionário PT-BR da página de ajustes, nomes de teclas ABNT2, botão de idioma Português/Español/English, `lang=pt-BR` e detecção pelo idioma do navegador. Espanhol e inglês preservados.
- Segurança LAN: removido `Access-Control-Allow-Origin: *`; respostas com `nosniff` e `Referrer-Policy: no-referrer`.
- Todos os comandos que alteram estado (perfil, binds, global, título, camada, ponteiro, pausa, autostart, retake, activate, stop, reset, apagar perfil, importar) e o diagnóstico exigem o token de sessão. Leitura de estado/perfil/export e prévia de calibração continuam abertas na rede local.
- Fluxo sem fricção: abrir pelo app/F11 já leva o token; o botão **Ajustes** da tela de teste repassa o token, e a página de ajustes anexa o token em todas as chamadas. Abrir só pelo IP no PC fica somente leitura, com erro em português explicando.
- Testes HTTP novos: mutação/import/diag sem token recusados, com token OK, CORS ausente, PT-BR presente na página.
- Continua não testado no PS5 14.23; framegen não integrado; abertura automática desligada na build segura.

## v6 — correções das auditorias independentes (HID, segurança, watchdog)

- **Watchdog anti-presa corrigido (bug provável em jogo):** segurar W dirigindo ou RMB mirando em silêncio é normal em HID change-only; a v4/v5 soltaria a tecla após 15 s. Agora silêncio com stream saudável só avisa; liberação automática só com stream não saudável.
- **HID report protocol:** report combinado teclado+mouse aplica as duas metades; mouse dividido em report IDs não perde clique/roda; report curto sem byte de roda é aceito; carry de eixo (flick de 300 counts drena 127+127+46 em vez de perder o resto); NKRO 256-bit parseia; campo/report vendor grande não derruba o mapa inteiro; interface NKRO extra vira suspeita, não ignorada; `req_len` pede um report inteiro, não um pacote (NKRO 16 B em endpoint de 8 B); rearm imediato por completion; slots 0x02/0x03 não envenenam o report; `kbm_release_all` limpa owners; buffer de descriptor serializado por mutex entre workers.
- **Segurança:** `get_int` com faixa/errno (fim do UB de `/api/layer?l=-1` e truncamento de inteiros); validação de Host (IP/localhost) e Origin same-host contra DNS-rebinding/CSRF; deadline absoluto de 5 s por conexão contra slowloris; Content-Length estrito e único.
- Testes: suíte host completa + HTTP passando; HID/LUNA também com ASan/UBSan. Revisores independentes: fuzz HID de 1,5 milhão de iterações sem falha de memória no snapshot auditado.
- Continua não testado no PS5 14.23. Gate G0 registrado: crt1.o compilado com LLVM 23 na VM, fora da combinação clang-18 validada na issue do SDK; primeiro teste no console é também diagnóstico disso.

## v22
- Sens analógica forçada 20, smooth 8ms, deadzone 8, curve/anti-jitter/y-stabilize 0.
- Rampa R2/L2 veículo/manual 180/120ms.
- Ícones PC: legenda + diagnóstico reversível; glifo interno só com prova E1 14.23.
- Parte C: nova página `/hud` (contextos foot/car/moto/bike/air/passenger/ps_menu/menu/F7, poll sequencial em `/api/hud_state`, W = Acelerar/S = Frear sem rótulo de gatilho, checklist Free Aim/Assist 0/Linear/Acceleration 0/Deadzone mínimo/Motion Blur 0/Camera Shake Off); `/test` ganha diagnóstico HID (vid:pid, protocolo, bits, bInterval, max_packet/req_len, max_dx/dy, clip127, polling, gap p50/p95/max, max_batch, frame_hits/camtime) e link `/hud`; i18n `layer_moto`/`layer_passenger` nos 9 idiomas (moto ≠ bicicleta); `embed_web.py` gera `KBM_HUD_HTML`; `diagnostico-v22/` Exp0–Exp3 fail-closed. Sem promessa de ícone nativo provado.
