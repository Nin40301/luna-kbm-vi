# LUNA KBM VI — pesquisa GitHub, licenças e ideias aproveitáveis (2026-12-28)

Revisor independente. Escopo cumprido: **somente pesquisa e este registro**. Nenhum código foi editado, nenhum binário de terceiros foi baixado/executado, nada foi clonado para reuso, nada foi escrito no PS5 e nada foi publicado. Frame generation ficou fora do foco e nenhum código de framegen foi consultado para reaproveitamento.

Alvo do LUNA: teclado/mouse USB → DualSense virtual, tela plug-and-play, abertura automática do GTA VI, firmware alvo **14.23**, a partir do fork local autorizado do PS5-Control-Hub.

## Como ler este documento

- **Comprovado**: fonte primária afirma teste em console/firmware/versão específicos, ou issue primária relata o fato com ambiente. Não significa comprovado no console do Miguel.
- **Declarado**: README/release afirma suporte/compatibilidade sem prova de teste naquele firmware/title/versão.
- **Pendente**: não verificado, contraditório, sem licença clara, ou dependente de teste real no 14.23 / title ID e versão do GTA do Miguel.
- **Ideia aproveitável**: conceito, arquitetura, UX, gate de segurança ou — só quando a licença permite — código com créditos e fonte correspondente.
- **Ideia descartada**: o que não copiar/não prometer agora, e por quê.
- Licença “verificável” = vista na página primária do repositório/README/LICENSE nesta consulta. Sem arquivo de licença, a regra segura é **não copiar código** (público no GitHub não é domínio público).

## Conclusões executivas

1. **A base certa continua sendo Control-Hub + Ghostcontrol, ambos GPL-3.0-or-later.** É a única linha pública encontrada que já junta teclado/mouse USB, DualSense virtual, perfis por jogo, tela web/F11, ícone homebrew e raw aim GTA VI. O LUNA deve evoluir como fork GPL com créditos, avisos de modificação e fonte correspondente em qualquer distribuição.
2. **14.23 ainda é alvo declarado, não validado, para o Control-Hub.** O README diz desenvolvido em 11.60, testadores em 5.02/10.60 e 14.00–14.42 “supported from v0.28, not tested yet”. Issues em 14.40 relatam tela preta/porta 8099 recusada. Logo: nenhuma tela, README ou release do LUNA deve dizer “funciona no 14.23” antes do teste do Miguel; dizer “build para testar no 14.23”.
3. **O maior risco de build no 14.23 é toolchain/SDK, não a lógica KBM.** Issue primária do PS5 Payload SDK relata payload aceito e morto antes de `main()` no 14.23 com `crt1.o` do ZIP v0.50 (clang-22), e funcionamento com SDK compilado da fonte com clang-18. Todo build LUNA precisa registrar SDK, clang/lld, origem do `crt1.o` e marcador de firmware; trocar SDK sem revalidar invalida a comparação entre versões.
4. **Raw aim é específico de title+versão e tem problema de licença a resolver.** O repo `soldsawn/ps5-gta6-rawaim` declara PPSA38500 v01.002.001, mas **não tem LICENSE** na raiz consultada e há issue aberta pedindo licença/permissão. O `CREDITS.md` local afirma GPL-3.0-or-later para esse repo — **isso está contradito pela fonte primária atual** e não deve ser usado como prova. Não copiar código novo dali; tratar o que já veio via Control-Hub como pendência jurídica/documental a esclarecer antes de qualquer distribuição pública, mantendo créditos e gate estrito title+versão. Versão desconhecida ou 01.003.x = sem raw aim, só DualSense virtual.
5. **Abertura automática via `sceSystemServiceLaunchApp` é plausível, não provada no 14.23.** Há usos públicos declarados e um projeto que lança/fecha titles testado só em 13.00; outra fonte primária de documentação diz que checks/erros do console são desconhecidos. Não inventar layout de parâmetro: manter experimento atrás de flag, logar retorno, confirmar title em foreground e cair para fallback manual sem travar teclado/mouse.
6. **Pasta ShadowMountPlus primeiro; PKG depois.** Layout comprovado/documentado é `/data/homebrew/<TITLEID>/eboot.bin` + `sce_sys/param.json`, sem pasta aninhada extra e sem duas cópias do mesmo title ID. `.ffpkg` (imagem UFS2 para ShadowMountPlus) não é o mesmo que `.pkg` instalável. PKG/fake-sign depende de kstuff e de instalação/remoção provadas; não é atalho para “plug-and-play” antes da pasta funcionar no 14.23.
7. **Overlay in-game nativo é o caminho mais frágil.** Projetos públicos fazem isso injetando em SceShellUI/ShellCore ou via HEN/toolbox com perfis por firmware. Para o LUNA, o custo/risco supera o benefício agora: manter F11/tela web/notificações e, no máximo, estudar integração opcional se o ambiente do Miguel já tiver HEN compatível provado no 14.23.
8. **Prompts/HUD do GTA em teclado/mouse não devem ser prometidos.** A referência pública de glyphs é de outra build/plataforma, sem licença clara para reuso e dependente de arquivos do jogo. Aproveitável agora: cartão de referência próprio na tela LUNA (ícone DualSense → tecla), gerado dos binds reais. Trocar glyph dentro do GTA exige inventário somente-leitura da build exata do Miguel, backup e prova — pendente.
9. **HID: boot é fallback, report descriptor é o caminho de compatibilidade.** Dispositivo composto real já quebrou o Control-Hub (eixos trocados/clamp e R3 fantasma). A regra é inventário por interface/endpoint, dono único por endpoint, formato decidido por interface, parser com limites/fuzz e diagnóstico de rejeição. “Qualquer teclado/mouse” é promessa falsa: vendor sem descriptor padrão, handshake proprietário, Bluetooth direto e endpoint sem interrupt-IN podem ficar fora.
10. **Licenças permissivas ajudam em ideias e testes, não mudam a natureza GPL do LUNA.** MIT (map2, Keymasq, parsers HID, AnyKBtoPS) pode ser incorporado com aviso, mas misturar código MIT num todo GPL exige manter avisos e distribuir o todo sob GPL. MPL-2.0 (hid-rp) é copyleft por arquivo: evitar copiar arquivo MPL para dentro do payload sem análise; usar como referência de comportamento/testes.

---

## 1. Teclado/mouse PS5 e DualSense virtual

### 1.1 coru182/PS5-Control-Hub — base do fork

- URL: https://github.com/coru182/PS5-Control-Hub
- Licença verificável: **GPL-3.0-or-later** (README “Credits and license” e LICENSE). GitHub classifica GPL-3.0.
- Estado: **comprovado** em firmwares antigos segundo o autor/testadores (desenvolvido em 11.60; testadores 5.02/10.60); **declarado, não testado** para 14.00–14.42 desde v0.28; **pendente** no 14.23 do Miguel.
- O que a fonte afirma: teclado/mouse USB ou receptor único, Xbox e volantes viram DualSense virtual; perfil por jogo; página em `http://PS5-IP:8099`, F11 no meio do jogo; ícone `PPSA51258` em `/data/homebrew/PPSA51258` via ShadowMountPlus ou ELF direto no elfldr 9021; DualSense físico precisa desligar porque, ligado, o jogo escuta ele; diagnóstico ELF só lê, loga em `/data/ghostpad/gc_status.log`, não cria virtual e sai em 5 min; página sem senha na LAN.
- Ideia aproveitável: manter arquitetura e UX herdadas — perfil automático, F6 pausa/remove virtual, F8 reconecta, F11 ajustes, diagnóstico somente-leitura antes do virtual, exportação de diagnóstico para issue, separação “testado em console” × “passa em teste de PC”. Para o LUNA, acrescentar por cima: fluxo guiado que só pede desligar o físico depois de teclado+mouse+virtual verdes, token em comandos mutáveis da LAN e estado honesto por firmware.
- Ideia descartada: copiar a frase de suporte 14.00–14.42 como se fosse validação; manter página mutável sem autenticação; mandar desligar o DualSense físico como passo 4 antes de provar entrada/virtual (foi o beco sem saída relatado pelo Miguel).
- Risco: tela preta/sem servidor em 14.40 (issues abaixo) pode se repetir em 14.23 por SDK/launcher/kstuff, não por bind. Mitigação: ELF solto e pasta são caminhos separados de teste; log mínimo antes de qualquer tela; nunca Autoloader no primeiro teste.
- Issues primárias relevantes:
  - https://github.com/coru182/PS5-Control-Hub/issues/12 — v0.28 em 14.40: ícone mostra mensagem web, tela preta, 8099 recusada; ELFs diretos sem notificação/log nem pastas criadas. Estado: **comprovado como relato** em 14.40; causa **pendente**.
  - https://github.com/coru182/PS5-Control-Hub/issues/10 — tela preta ao abrir PPSA51258 em 14.40 sem etaHEN/nexHEN, com autoloader/kstuff/ShadowMount/ps5debug. Estado: relato **comprovado**, causa **pendente**.
  - https://github.com/coru182/PS5-Control-Hub/issues/9 — mouse composto Redragon K1NG M724 `04d9:fc7a` em 12.60 oscila entre X/Y 16-bit e boot, eixos trocados/clamp e R3 fantasma; F8/F9 não resolvem. Estado: **comprovado como relato**; correção no LUNA precisa fixture desse formato, não só “reconecta”.

### 1.2 Ghostcontrol (StonedModder / srbraboo) — caminho VDI

- URLs: https://github.com/StonedModder/Ghostcontrol-PS5-USB-Controller-Patcher e https://github.com/srbraboo/Ghostcontrol-PS5-USB-Controller-Patcher
- Licença verificável: **GPL-3.0-or-later** nos dois READMEs consultados (“unless a file says otherwise” no repo novo; preservar SPDX e licenças de dependências/fontes/UI kit).
- Estado: linha antiga single-payload USB→VDI **comprovada/declarada** pelo autor em controles específicos; linha nova 2.x (Toolbox nativo + serviço residente) declara testado “through current 13.x beta line”, **pendente** em 14.23. O Control-Hub credita Ghostcontrol de StonedModder (srbraboo) como “the virtual DualSense everything is built on” e diz que o build baixa do repo original — portanto a procedência exata da cópia local precisa estar registrada por commit/hash no pacote LUNA.
- O que a fonte afirma: lê USB HID e injeta em DualSense virtual via `scePadVirtualDeviceInsertData`; cria virtual via `scePadVirtualDeviceAddDevice(type=3)`; serviço residente dono do hardware + app nativo GUI na linha nova, sem patch de ShellUI nem tabela de offsets por firmware; setup guiado com captura ao vivo; perfis import/export; diagnósticos/log.
- Ideia aproveitável: separação serviço residente × tela; dono único do hardware; setup guiado controle-a-controle; não depender de offset de firmware para a parte de input; log/diagnóstico como função de primeira classe. Para o LUNA, isso reforça: payload residente pequeno e previsível, tela como cliente, e recuperação sem reiniciar o console.
- Ideia descartada: trocar a base inteira pela linha 2.x agora (nova superfície, beta, sem prova 14.23); assumir que “sem offset” significa “sem dependência de firmware” — SDK, kstuff, elfldr, atribuição de usuário e ShellUI continuam variando.
- Risco: atribuição de usuário do virtual (quem é o “jogador 1”) e coexistência com DualSense físico. Se o virtual nascer preso a usuário errado ou o físico continuar dono do foco, o sintoma é “teclado funciona na tela, jogo ignora”. A tela LUNA precisa mostrar usuário/virtual/foco, não só “conectado”.

### 1.3 kh-mitya/ghostcontrol-8bitdo — rework enxuto

- URL: https://github.com/kh-mitya/ghostcontrol-8bitdo
- Licença verificável: **GPL-3.0** (badge diz GPL-3.0-or-later).
- Estado: **comprovado** pelo autor em PS5 Slim FW 12.60 com adaptador 8BitDo e Xbox com fio; **pendente** 14.23 e teclado/mouse (é controle, não KBM).
- Ideia aproveitável: log com teto e `.log.prev`; parar/atualizar reenviando o payload ou arquivo de stop em vez de matar processo; aviso explícito de que force-kill no meio de transferência USB pode crashar; página de mapeamento com teste de botões e dica quando o virtual ainda não subiu; ignorar DualSense Sony no caminho genérico para não abrir seletor de usuário a cada toque.
- Ideia descartada: importar suporte a adaptador/controle como prioridade do LUNA; o problema do Miguel é KBM + GTA, não mais um pad.
- Risco: copiar comportamento de “takeover” sem o mesmo cuidado pode deixar dois donos do mesmo endpoint. Takeover precisa ser atômico e diagnosticável.

### 1.4 jpemendonca/OmniPad-CE — muitos pads, lição de firmware

- URL: https://github.com/jpemendonca/OmniPad-CE
- Licença verificável: **GPL-3.0** para o código; componentes embutidos têm licenças próprias citadas nas releases (firmware Bluetooth Realtek, certificados Mozilla MPL-2.0, ícones Apache-2.0). Não copiar componente embutido sem levar o aviso dele.
- Estado: **comprovado** pelo autor em FW 13.60 para vários pads; release v1.7.7 **declara** elevar faixa para 7.00–14.42 e endurecer tile em 14.00–14.42, mas validação citada continua 13.60; issue relata v1.7.7 fechando imediatamente em 14.42. Estado 14.23: **pendente**.
- Ideia aproveitável: tabela de compatibilidade com VID:PID e status por firmware; fallback de registro de tile (tentar caminho A, cair para B, tratar “já registrado” como sucesso); restaurar authid imediatamente após uso; checksum SHA-256 na release; catálogo `payloads.json` para Payload Manager como canal opcional futuro.
- Ideia descartada: Bluetooth via adaptador USB e firmware embutido de terceiro no LUNA agora; eleva superfície, licença e suporte sem resolver o caso USB do Miguel.
- Risco: “suporta até 14.42” em release sem teste em 14.xx gera exatamente a falha silenciosa da issue. O LUNA deve separar faixa compilada, faixa declarada e faixa testada em três linhas distintas.

### 1.5 davidmcarati/AnyKBtoPS — KBM sem jailbreak (Remote Play)

- URL: https://github.com/davidmcarati/AnyKBtoPS
- Licença verificável: **MIT**.
- Estado: implementado e coberto por testes unitários segundo o autor; gameplay real com Chiaki-ng + PS5 + DualSense **não verificado** pelo próprio README. Para o LUNA: **declarado/pendente**, e é outro caminho (Windows/Remote Play), não payload PS5.
- Ideia aproveitável: coexistência com histerese — observar o físico sem capturá-lo, soltar todo input virtual (inclusive gatilhos persistentes) quando o usuário pega o DualSense, retomar só com tecla/movimento deliberado; perfil GTA VI em camadas (pé, mira, sniper, direção, minigames, menu, analógico fino) como referência de UX de binds; “offline, auditable, no injection” como postura de confiança.
- Ideia descartada: prometer coexistência físico+virtual dentro do jogo no PS5 só porque funciona no modelo Remote Play que funde pads. No caminho Ghostcontrol, o relato consistente é o contrário: físico ligado rouba o foco.
- Risco: importar binds de guia comunitário sem conferir no GTA do Miguel. Bind é fato de perfil, não verdade universal; tela precisa permitir corrigir e salvar por contexto.

### 1.6 Darkatek7/ps5-mcp — virtual por /dev/hid e controle de titles

- URL: https://github.com/Darkatek7/ps5-mcp
- Licença verificável: **GPL-3.0**.
- Estado: **comprovado** pelo autor só em FW 13.00; README avisa que números de ioctl/layouts foram lidos do `libScePad` daquele firmware e podem diferir. **Pendente** 14.23.
- Ideia aproveitável: operações de title como serviço explícito (lançar, fechar como “Close App”, dizer app em foreground, detach de virtual preso/usuário errado); checksum de payloads; separar “start/close title” de “injetar input”.
- Ideia descartada: usar ioctl/layout de 13.00 no 14.23; usar screenshot/captura como requisito do LUNA.
- Risco: layout de request errado em firmware novo pode falhar silencioso ou crashar. Qualquer caminho `/dev/hid` alternativo exige prova por firmware, não analogia.

---

## 2. HID boot/report protocol

### 2.1 Especificação HID 1.11 (referência normativa, não código)

- Fonte de referência consultada: https://wiki.osdev.org/USB_Human_Interface_Devices e explicadores que citam HID 1.11 §§4.2–4.3, 7.2, 8.3/Apêndice B. A especificação USB-IF em si não foi redistribuída aqui.
- Licença: especificação proprietária de consórcio para fins de redistribuição; **fatos de protocolo** podem ser implementados, texto/tabelas não devem ser copiados para o repo.
- Estado: **comprovado** como padrão: interface HID classe 3; subclass 1 = boot; protocol 1 = teclado, 2 = mouse; dispositivo começa em report protocol e host pede boot com `SET_PROTOCOL(0)` se quiser formato fixo; boot teclado = 8 bytes (modificadores, reservado, até 6 teclas); report protocol exige parsear report descriptor (items global/local/main, report ID, collections, Push/Pop).
- Ideia aproveitável: ordem de tentativa do LUNA — inventário → interface útil por score → report descriptor quando houver → boot como fallback explícito por interface; nunca assumir que “começou em boot” nem que report sem ID tem o mesmo layout de report com ID.
- Ideia descartada: tratar boot como formato universal de mouse/teclado gamer; NKRO, eixos 16-bit, roda lateral, botões extras e receptor composto vivem no report protocol.
- Risco: `SET_PROTOCOL`, `SET_IDLE` e leitura de descriptor mexem com dispositivo que o PS5 também pode estar enumerando. Retake precisa de dono único, timeout e restauração; diagnóstico deve dizer qual interface/protocolo venceu e quais foram rejeitadas e por quê.

### 2.2 badgeteam/esp32-component-hid-host — parser por usage

- URL: https://github.com/badgeteam/esp32-component-hid-host
- Licença verificável: **MIT**.
- Estado: **comprovado** como biblioteca ESP-IDF pelo autor; **pendente** como código PS5 (não é payload). Valor aqui é algoritmo/ideia e casos de borda.
- Ideia aproveitável: ler descriptor uma vez na conexão e localizar controles por usage, em vez de adivinhar por tamanho do report; report ID opcional muda o significado de um report de 5 bytes; teclado boot 6KRO × bitmap NKRO produzem o mesmo conjunto de usages pressionadas; hat switch repousa fora da faixa; roda lateral pode vir como consumer control (AC Pan).
- Ideia descartada: copiar parser de outro ecossistema sem fuzz/limites no caminho ugen do PS5; descriptor é entrada não confiável vinda de hardware barato.
- Risco: parser permissivo demais aceita interface errada (ex.: teclado composto virando mouse) e gera R3 fantasma. Score precisa penalizar collection errada e exigir coerência X/Y/botões/roda.

### 2.3 IntergatedCircuits/hid-rp e usb-tools/python-hid-parser — referência de descriptor

- URLs: https://github.com/IntergatedCircuits/hid-rp e https://github.com/usb-tools/python-hid-parser
- Licenças verificáveis: **MPL-2.0** (hid-rp) e **MIT** (python-hid-parser).
- Estado: bibliotecas host-side; **pendente** para payload PS5. Úteis como oráculo de teste na VM.
- Ideia aproveitável: gerar fixtures e conferir offsets/tamanhos/usages do parser LUNA contra um parser independente na VM; casos mouse/teclado simples, report ID, padding Constant, variável × array.
- Ideia descartada: embutir hid-rp C++20/MPL no payload C do LUNA; copiar saída de ferramenta sem registrar origem dos fixtures.
- Risco: fixture sintética limpa não cobre descriptor quebrado de receptor barato. Manter também fixtures capturadas de casos reais anonimizadas (VID:PID, descriptor, reports) com consentimento de quem enviou diagnóstico.

### 2.4 shiro/map2 e nyrda/keymasq — remap profissional (Linux)

- URLs: https://github.com/shiro/map2 e https://github.com/nyrda/keymasq
- Licenças verificáveis: **MIT** nos dois.
- Estado: **comprovado** como produtos Linux pelos autores; **pendente** como comportamento PS5. São referência de função, não de plataforma.
- Ideia aproveitável: garantia “release segue press” em unplug, troca de mapping/perfil e saída; teste com dispositivos falsos; perfil por app/contexto; config texto backupável; cancelar tecla presa com gesto dedicado; parar o serviço solta tudo e devolve o dispositivo ao estado normal.
- Ideia descartada: macros/rapidfire/superkeys como prioridade; no GTA offline o essencial é não prender W, não perder clique e trocar camada pé/veículo/menu sem desync.
- Risco: anti-presa agressivo demais solta W dirigindo se confundir “segurando” com “report parou”. A regra segura é watchdog por ausência de reports + estado, não por tempo de tecla pressionada.

---

## 3. Abertura automática do GTA: `sceSystemServiceLaunchApp`

### 3.1 O que as fontes realmente provam

- sonicloader (launcher web que lista titles de `app.db` e lança ao tocar): https://git.earthonion.com/soniciso/sonicloader/src/commit/c601c88369d7f8f84d2064283bf9258c9f003c23 — afirma uso de `sceSystemServiceLaunchApp`. Licença: **não verificada** nesta consulta. Estado: **declarado**.
- ps5-mcp (acima): lançar/fechar/nomear title **comprovado pelo autor em 13.00**; 14.23 **pendente**.
- Documentação anyps5 sobre libSceSystemService: https://git.etawen.dev/earthonion/anyps5/src/commit/071799dc88c4806f2aaaab1f47d38a8d0256b7a4/docs/dev/debt/libSceSystemService.md — diz que a assinatura segue referência de terceiros, contexto de launch pode ser bloco ou nulo, e **checks/erros do console são desconhecidos**. Estado: **pendente** por admissão da fonte.
- Código local do LUNA já contém formas de chamada com parâmetro nulo e com contexto atrás de flag. Isso é hipótese de trabalho do fork, **não prova**; este relatório não valida layout nenhum.

### 3.2 Decisão recomendada

- Ideia aproveitável: fluxo em estágios com confirmação — (1) teclado/mouse/virtual verdes; (2) usuário escolhe/confirma title ID; (3) uma tentativa de launch com timeout; (4) verificar app em foreground/title; (5) sucesso mostra “GTA aberto, F11 ajustes”; falha mostra motivo/retorno e fallback manual com navegação WASD/setas/Enter, sem derrubar o virtual.
- Ideia descartada: launch automático no boot/Autoloader; matar “big app” para abrir GTA sem confirmação; repetir launch em loop; assumir que retorno 0 = jogo focado e jogável; assumir title ID do Miguel sem ele confirmar (candidatos citados no projeto não substituem a tela de escolha).
- Risco: foco errado (Mídia × Jogos), usuário errado, GTA já aberto/suspenso, atualização do jogo pendente, save em uso. Cada um precisa mensagem própria; “falhou” genérico devolve o Miguel ao beco que ele já viveu.
- Licença: nome de função de sistema é fato de API; código de launcher de terceiros só com licença verificada. Sonicloader, sem licença verificada aqui, é **referência de comportamento**, não fonte de código.

---

## 4. ShadowMountPlus, pasta homebrew e PKG

### 4.1 drakmor/ShadowMountPlus

- URL: https://github.com/drakmor/ShadowMountPlus
- Licença verificável: **GPL-3.0** (repo é fork; componentes em `licenses/` mantêm termos próprios).
- Estado: **comprovado/documentado** para scan e layout; suporte a firmware novo depende da build do ShadowMountPlus e do kstuff do ambiente. Para o ambiente 14.23 do Miguel: **pendente** até o tile LUNA aparecer e abrir.
- O que a fonte afirma: escaneia `/data/homebrew/`, `/data/etaHEN/games/`, USB/ext e raízes; layout correto `PPSA12345/eboot.bin` + `sce_sys/param.json` (ou `param.sfo`) na raiz, sem pasta extra dentro da imagem; adiciona bit de execução em `eboot.bin`/módulos de pasta gravável; evitar duas cópias do mesmo title ID; API web sem autenticação, só LAN confiável; montar imagem pode causar problema de desligamento/corrupção, backup antes.
- Ideia aproveitável: pacote LUNA como pasta versionada com manifesto/hashes, uma cópia por title ID, instruções de remoção/rollback, e aviso de LAN sem exposição à internet. Atualização deve preservar config/save fora da pasta do app ou declarar exatamente o que sobrescreve.
- Ideia descartada: distribuir LUNA como imagem `.ffpkg`/`.exfat` antes da pasta funcionar; imagem adiciona mount, cache e “não relançar logo após substituir o mesmo caminho” sem ganho para um app pequeno.
- Risco: duplicidade PPSA51258 (Control-Hub antigo + LUNA) gera conflito de registro e sintoma confuso. Instalação precisa detectar/aviso sobre cópia anterior e nunca apagar a antiga sem confirmação de destino.

### 4.2 Fenix46/ShadowMountPlus-14.23 (fork)

- URL: https://github.com/Fenix46/ShadowMountPlus-14.23
- Licença verificável: **GPL-3.0**.
- Estado: **declarado** com offsets SceShellCore para 14.00–14.42 incluindo 14.23 e releases com SHA-256; **pendente** no console do Miguel. Não baixar/executar binário por esta pesquisa.
- Nuance importante: a nota do fork diz que “homebrew IDs” para certa política de privilégios excluem prefixos `CUSA`/`PPSA`/`NPXS`. Isso **não** prova que `PPSA51258` não registra/abre; prova que privilégio/operação em background pode tratar PPSA diferente de ID homebrew “puro”. Não trocar title ID do LUNA por impulso: trocar quebra config, save, atalho e comparação com Control-Hub. Só considerar ID alternativo com teste real mostrando ganho e migração.
- Ideia aproveitável: exigir da build de ShadowMountPlus do ambiente: versão, faixa de firmware declarada/testada e hash; registrar isso no diagnóstico LUNA para separar falha do app de falha do mounter.
- Ideia descartada: embutir/forkar ShadowMountPlus dentro do LUNA; é infraestrutura do ambiente, não função KBM.
- Risco: offsets ShellCore são por firmware; “14.xx” genérico sem lista exata é sinal amarelo. O diagnóstico deve coletar firmware bruto e versão do mounter quando disponível, sem inventar.

### 4.3 Boilerplate de app nativo e catálogo homebrew

- Referências: https://github.com/brinootk/castation/blob/HEAD/docs/BOILERPLATE.md (documenta o boilerplate) e https://github.com/darkxex/ps5-homebrew-catalog
- Licenças verificáveis: boilerplate **GPL-3.0-or-later** para código do repo, ferramentas buscadas sob licenças upstream; catálogo é agregador e não hospeda binários, cada app responde pela própria licença. O `CREDITS.md` local já credita ps5-native-app-boilerplate via ScreenTester5 — manter `launcher/THIRD_PARTY_NOTICES.md` junto de qualquer pacote.
- Estado: boilerplate verificado pelos autores em firmwares citados nas docs (ex.: 6.02/12.70 na página consultada); **pendente** 14.23. Catálogo exige app nativo com title ID próprio, `contentVersion` crescente e ZIP da pasta; ELF solto não entra.
- Ideia aproveitável: identidade única e estável do app, `param.json` como fonte de versão, publicação atômica de arquivos (temporário → promove, `eboot.bin`/`param.json` por último) se um dia houver instalador; não relançar imagem substituída sem fechar title e deixar o mounter redescobrir.
- Ideia descartada: publicar em catálogo/loja antes de teste no 14.23; reutilizar title ID de template; tratar ZIP de pasta como PKG.
- Risco: `contentVersion` que não sobe faz update parecer “nada mudou”. Versionar app, payload e perfil separadamente na tela de diagnóstico.

### 4.4 PKG instalável

- Fontes: ShadowMountPlus instala PKGs pela interface; projetos de empacotamento fPKG existem, mas licença/estado variam e nenhum foi validado aqui para o LUNA em 14.23.
- Estado: **pendente**. PKG depende de fake-sign/kstuff, registro no sistema, desinstalação limpa e convivência com pasta do mesmo title ID.
- Ideia aproveitável: só depois da pasta provada, gerar PKG do **mesmo** app, com mesmo title ID ou migração explícita, teste de instalar/abrir/remover/reinstalar e rollback para pasta.
- Ideia descartada: PKG como primeira entrega “plug-and-play”; se falhar, falha dentro do instalador do sistema, longe do log do LUNA.
- Risco: usuário com pasta + PKG do mesmo ID, update por cima de config, remoção que apaga save/config. Sem prova, PKG é promessa, não recurso.

---

## 5. Overlay/menu in-game

### 5.1 etaHEN / AniketosHEN (linha HEN/toolbox)

- URLs: https://github.com/etaHEN/etaHEN e https://github.com/xS3Cx/AniketosHEN
- Licenças verificáveis: **GPL-3.0** (etaHEN) e **GPL-3.0/GPL-3.0-or-later** (AniketosHEN, fork de OnionHEN/etaHEN, com NOTICE e licenças de terceiros; créditos devem permanecer).
- Estado: game overlay/toolbox **declarados/comprovados pelos autores** em firmwares da linha deles; fork recente declara 14.00–14.42 com offsets não testados em console para parte da faixa e preferência/teste em 13.60. Para 14.23 do Miguel: **pendente**.
- Ideia aproveitável: menu que não rouba input do jogo quando title está em foreground; atalho com combo improvável; efeitos só em memória e reversíveis ao descarregar; config versionada; diagnóstico do que quebrou por firmware.
- Ideia descartada: LUNA virar HEN, injetar toolbox na ShellUI ou depender de etaHEN que o Miguel pode não usar. O LUNA precisa funcionar no ambiente que ele já tem (elfldr/kstuff/ShadowMountPlus/Prospero Manager citados no projeto), sem trocar a stack inteira por causa de menu.
- Risco: overlay que captura input compete com o próprio KBM; combo de abertura pode colidir com bind do GTA; patch por firmware quebra em silêncio no 14.23.

### 5.2 smoxa/ps5-new-overlay

- URL: https://github.com/smoxa/ps5-new-overlay
- Licença verificável: **nenhuma localizada** na consulta. Não copiar código.
- Estado: **declarado** pelo autor; injeta em SceShellUI via ptrace/Mono e expõe painel web. Firmware validado não ficou provado para 14.23.
- Ideia aproveitável: só o conceito de painel web de configuração com preview e pré-resolução de símbolos para falhar antes de injetar.
- Ideia descartada: injeção em SceShellUI como caminho do LUNA; sem licença e com risco alto de crash da interface.
- Risco: derrubar ShellUI é pior que não ter overlay: usuário perde navegação justamente quando precisa recuperar controle.

### 5.3 Decisão para o LUNA

Manter **F11/tela web + notificações + cartão de referência** como “overlay” do produto. Se um dia houver menu in-game, ele deve ser opcional, desligado por padrão, com gate por firmware/ambiente provado e saída garantida para o físico (F6) mesmo se o menu travar.

---

## 6. Prompt icons / HUD do GTA

### 6.1 O que existe publicamente

- ScaleformUI (GTA V/FiveM): referência de “instructional buttons” que adaptam prompt a teclado × gamepad e precisam desenhar por frame. URL de release consultada: https://github.com/manups4e/ScaleformUI/releases/tag/5.7.1 — licença **não verificada** nesta consulta. Estado para GTA VI PS5: **não aplicável como código**, só conceito de UX.
- Notas públicas de glyphs de outra build de GTA (Scaleform/GFx, sprites `Main_Button_<N>`, movie lido segundos após start): espelhos fora do GitHub, licença **não verificada**, build/plataforma diferentes da do Miguel. Estado: **pendente/não reaproveitável**. Nenhum offset, layout ou asset dessa fonte deve entrar no LUNA.
- Raw aim/Control-Hub já mostram caminho seguro: cartão web “ícone PS5 → tecla” dinâmico por modo/bind. Estado: **declarado** no upstream; no LUNA é função própria a partir dos binds reais.

### 6.2 Decisão recomendada

- Ideia aproveitável agora: tela LUNA com referência visual própria (texto/teclas desenhadas pelo LUNA, sem asset Rockstar/Sony), por contexto pé/veículo/menu/minigame, destacando o que mudou ao trocar camada; modo “treino” antes de abrir o GTA; impressão/QR opcional para celular ao lado do teclado.
- Ideia descartada agora: substituir glyph dentro do GTA, editar RPF/GFx, servir movie modificado ou prometer “HUD de PC”. Isso exige build exata, inventário somente-leitura, backup, restauração e prova de que update do jogo não quebra save/boot.
- Risco: arquivo do jogo modificado pode impedir abertura, corromper instalação ou ser sobrescrito por update; asset de terceiro sem licença contamina o pacote GPL. HUD nativo é projeto separado, com autorização e teste próprios — não é requisito para teclado/mouse funcionar.

---

## 7. Raw aim GTA VI e compatibilidade title/versão

### 7.1 soldsawn/ps5-gta6-rawaim

- URL: https://github.com/soldsawn/ps5-gta6-rawaim
- Release consultada: https://github.com/soldsawn/ps5-gta6-rawaim/releases/tag/v1.2.4
- Licença verificável: **nenhuma na raiz**; README credita base GPL, mas não concede licença do código novo. Issue aberta: https://github.com/soldsawn/ps5-gta6-rawaim/issues/13 pede licença/permissão porque catálogo exige. Estado jurídico: **pendente/bloqueante para copiar código novo**.
- Estado técnico: **declarado/comprovado pelo autor** para PPSA38500 v01.002.001; release v1.2.4 diz 01.003.001 ainda não suportado. Outros title IDs/regiões/versões: **pendente**. Firmware do autor/testadores não equivale ao 14.23 do Miguel.
- Ideia aproveitável (conceito, sem copiar código novo): raw aim só com gate title+versão; camadas automáticas pé/veículo/menu; modo stick para minigame (F7) e pausa que remove/recria virtual (F6); restaurar bytes originais ao sair (F12); status web Active/Attached/Waiting; sensibilidade/ADS/Y/inverter ao vivo.
- Ideia descartada: portar cave/offset/layout novo desse repo sem licença; ativar raw aim por “parece GTA VI”; misturar gyro/steering no caminho crítico KBM.
- Risco: patch em versão errada pode crashar o jogo ou corromper estado; coexistência com outros mods que usam caves próximas exige checagem de colisão e recusa limpa. Sem title/versão confirmados do Miguel, raw aim fica desligado e a tela diz isso sem bloquear o modo DualSense virtual.
- Ação documental recomendada: corrigir/qualificar o crédito local que afirma GPL desse repo até haver LICENSE/permissão escrita; manter crédito de autoria e link, separar “base GPL do Control-Hub/Ghostcontrol” de “raw aim sem licença verificada”. Isto é registro de risco, não edição feita nesta pesquisa.

### 7.2 Matriz de compatibilidade que o LUNA deve exibir

| Dimensão | Comprovado (fonte) | Declarado | Pendente para o Miguel |
|---|---|---|---|
| Firmware | Control-Hub 11.60 autor, 5.02/10.60 testadores; SDK issue com workaround 14.23 | Control-Hub 14.00–14.42 v0.28; OmniPad até 14.42; ShadowMount fork offsets 14.00–14.42 | LUNA abrir, criar virtual e jogar no **14.23** dele |
| Title GTA | Raw aim PPSA38500 | Candidatos de title ID no fluxo LUNA | Title ID real instalado no console dele |
| Versão GTA | Raw aim 01.002.001; 01.003.001 não suportado na v1.2.4 | Relatos de outras versões em mods vizinhos não transferem prova | Versão real dele; raw aim só se casar exatamente |
| Teclado/mouse | USB genérico no Control-Hub; composto específico quebrou | “Nearly any USB pair” | Modelo/receptor dele, VID:PID, interface vencedora |
| Instalação | Pasta `/data/homebrew/<ID>` documentada | Tile em 14.xx em vários projetos | Tile LUNA aparecer/abrir sem tela preta no ambiente dele |
| Launch automático | Titles em 13.00 (ps5-mcp) | LaunchApp em launcher web | Abrir GTA e focar no 14.23 com fallback manual |
| Overlay/HUD | F11/web no Control-Hub; overlay HEN em firmwares deles | Overlay in-game genérico | Menu nativo/HUD de teclado no GTA dele — fora do caminho crítico |

---

## 8. SDK, build e reprodutibilidade

### 8.1 ps5-payload-dev/sdk

- URL: https://github.com/ps5-payload-dev/sdk
- Issue 14.23: https://github.com/ps5-payload-dev/sdk/issues/96
- Licença verificável: **GPL-3.0-or-later** no geral; `include/freebsd` sob licenças BSD. Manter avisos.
- Estado: issue **comprovada como relato** com ambiente ElNino/14.23/SDK v0.50/clang; workaround SDK da fonte com clang-18 relatado funcionando. Outras issues vizinhas relatam SIGILL pré-`main()` quando SDK não conhece o firmware.
- Ideia aproveitável: manifesto de build por versão LUNA — commit do fork, commit/origem do Ghostcontrol, SDK (fonte × ZIP, versão/commit), clang/lld exatos, tamanho/marcador de `__kernel_init` quando aplicável, hashes dos ELFs e da pasta, testes de VM executados. Release sem manifesto não é comparável.
- Ideia descartada: “compilou, logo roda no 14.23”; atualizar SDK/clang no meio de uma sequência de teste sem nova versão e novo hash.
- Risco: falha pré-`main()` não deixa log do app; sem manifesto, o diagnóstico vira adivinhação entre launcher, kstuff, ShadowMountPlus e payload.

### 8.2 PlayStation-Titles e dados

- O `CREDITS.md` local credita base de titles MIT e perfis a partir de fatos de guias. Manter licença MIT dos dados e fontes por perfil; fato de bind pode ser usado, texto/arte de guia não.
- Ideia aproveitável: perfil GTA com fonte e data, editável pelo usuário, sem fingir que guia comunitário é manual oficial.
- Risco: base de titles desatualizada escolhe perfil errado; tela deve mostrar title detectado e permitir trocar manualmente.

---

## 9. Regras de licença para qualquer reuso futuro

1. **GPL-3.0-or-later (Control-Hub, Ghostcontrol, ShadowMountPlus, SDK, etaHEN/AniketosHEN, OmniPad, ghostcontrol-8bitdo, ps5-mcp):** pode usar/modificar, inclusive comercialmente em tese, mas distribuir exige mesma licença no todo, avisos, marca de modificação com data, fonte correspondente e nenhuma restrição extra. Crédito não substitui fonte; fonte sem crédito também falha.
2. **MIT (map2, Keymasq, AnyKBtoPS, parsers HID citados, dados PlayStation-Titles):** pode incorporar mantendo copyright e texto MIT; ao distribuir dentro do LUNA GPL, o conjunto vai sob GPL e os avisos MIT permanecem.
3. **MPL-2.0 (hid-rp):** copyleft por arquivo; não copiar arquivo MPL para o payload sem manter esse arquivo sob MPL e disponibilizar fonte dele. Preferência: referência/oráculo de teste.
4. **Sem licença verificada (raw aim novo, smoxa overlay, ScaleformUI nesta consulta, sonicloader nesta consulta, notas de glyph):** não copiar código, asset, layout ou texto. Ideia genérica de UX pode inspirar implementação própria; fato técnico específico (offset/cave/layout) não é “ideia genérica” segura.
5. **Assets:** ícone/arte do LUNA devem ser originais ou com licença registrada. Não usar arte Sony/Rockstar, screenshot de jogo como asset do pacote, nem fonte sem licença no ZIP.
6. **Distribuição:** enquanto for só teste local do Miguel, o risco prático é menor, mas o pacote já deve nascer com LICENSE, CREDITS, THIRD_PARTY_NOTICES, fonte correspondente e hashes. Publicar depois sem isso é retrabalho e exposição.

---

## 10. Prioridades derivadas desta pesquisa

### Fazer antes de qualquer promessa plug-and-play

1. Teste real guiado no 14.23 em estágios: diagnóstico somente-leitura → ELF solto → pasta/tile → virtual → menu PS5 → GTA manual → launch automático experimental. Cada estágio com foto/log/retorno e critério de parar.
2. Manifesto de build + diagnóstico exportável redigido (firmware bruto, versões, title detectado, VID:PID/interface/protocolo, contadores, último erro) sem keystrokes, IP ou token.
3. Gate duro raw aim por title+versão; desconhecido = virtual comum com aviso claro.
4. Fallback manual de abertura do GTA sempre disponível, mesmo se launch automático existir.
5. Corrigir documentação de licença do raw aim e registrar procedência exata Ghostcontrol/Control-Hub por commit/hash.

### Fazer depois que o básico provar no console

1. Calibração guiada e cartão de referência por contexto já na tela LUNA.
2. Catálogo/Payload Manager opcional, update com rollback e `contentVersion` correto.
3. PKG do mesmo app com teste instalar/remover.
4. Integração opcional com HEN/overlay somente se o ambiente provado pedir.

### Não fazer agora

1. Overlay injetado em ShellUI, HUD/glyph dentro do GTA, Bluetooth direto, suporte a “qualquer dispositivo”, framegen integrado, launch no Autoloader, troca de title ID por especulação.
2. Copiar código de repo sem licença ou de componente embutido sem levar a licença dele.
3. Declarar 14.23, title ou versão do GTA como suportados antes da prova no console do Miguel.

## Fontes primárias consultadas

- Control-Hub: https://github.com/coru182/PS5-Control-Hub ; issues https://github.com/coru182/PS5-Control-Hub/issues/9 , https://github.com/coru182/PS5-Control-Hub/issues/10 , https://github.com/coru182/PS5-Control-Hub/issues/12
- Ghostcontrol: https://github.com/StonedModder/Ghostcontrol-PS5-USB-Controller-Patcher ; https://github.com/srbraboo/Ghostcontrol-PS5-USB-Controller-Patcher ; https://github.com/kh-mitya/ghostcontrol-8bitdo ; https://github.com/jpemendonca/OmniPad-CE
- KBM alternativo/coexistência: https://github.com/davidmcarati/AnyKBtoPS ; https://github.com/Darkatek7/ps5-mcp
- HID/remap: https://wiki.osdev.org/USB_Human_Interface_Devices ; https://github.com/badgeteam/esp32-component-hid-host ; https://github.com/IntergatedCircuits/hid-rp ; https://github.com/usb-tools/python-hid-parser ; https://github.com/shiro/map2 ; https://github.com/nyrda/keymasq
- Launch: https://git.earthonion.com/soniciso/sonicloader/src/commit/c601c88369d7f8f84d2064283bf9258c9f003c23 ; https://git.etawen.dev/earthonion/anyps5/src/commit/071799dc88c4806f2aaaab1f47d38a8d0256b7a4/docs/dev/debt/libSceSystemService.md
- ShadowMountPlus/app: https://github.com/drakmor/ShadowMountPlus ; https://github.com/Fenix46/ShadowMountPlus-14.23 ; https://github.com/brinootk/castation/blob/HEAD/docs/BOILERPLATE.md ; https://github.com/darkxex/ps5-homebrew-catalog
- Overlay: https://github.com/etaHEN/etaHEN ; https://github.com/xS3Cx/AniketosHEN ; https://github.com/smoxa/ps5-new-overlay
- GTA/raw aim/HUD: https://github.com/soldsawn/ps5-gta6-rawaim ; https://github.com/soldsawn/ps5-gta6-rawaim/releases/tag/v1.2.4 ; https://github.com/soldsawn/ps5-gta6-rawaim/issues/13 ; https://github.com/manups4e/ScaleformUI/releases/tag/5.7.1
- SDK: https://github.com/ps5-payload-dev/sdk ; https://github.com/ps5-payload-dev/sdk/issues/96

Arquivos locais lidos para contexto, sem edição de código: `README-LUNA.md`, `LICENSE`, `CREDITS.md`, `evolucao/PESQUISA-2026-12-28.md`, `evolucao/MATRIZ-FUNCOES.md`.
