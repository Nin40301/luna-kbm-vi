# LUNA KBM VI — Teclado & Mouse para GTA VI

> **Estado experimental (2026-12-28):** a v20 foi testada em um PS5 no
> firmware 14.23 e não resolveu muita coisa na prática. Este repositório
> público existe para inspeção, correção e colaboração; não é uma release
> aprovada, estável ou plug-and-play garantida. Ver `EXPORTACAO-GIT.md`.

Aplicativo/payload para PS5 desbloqueado que testa teclado e mouse USB, cria um DualSense virtual e guia o fluxo seguro antes de abrir o GTA VI.

## Teste do Miguel: PKG v20 (estudo GTA V, gate 3 agentes, combate/E/scroll)

V19 foi estudo interno; entrega é só v20. WASD só movimento a pé, RMB mirar, LMB atirar, Q cover, Tab roda, M mapa (touchpad só mapa), E pegar sequencial L1→△→✕ sem travar WASD, T Talk L2, Shift clique L3 sem pular, scroll sem mirar arma / mirando zoom / mapa-menu navega, RMB veículo/bike/air pulso L1 sacar arma + drive-by. Mouse5/Y/I/U experimentais só segurando 300 ms. Gate: Agente1 regras → Agente2 sentido → Agente3 conferência, com loops de reprovação/correção registrados em `docs/evolucao/ESTUDO-GTA-V-V20.md`. O PKG Games `01.020.000` de teste não é incluído neste repositório de código-fonte; detalhes e hash estão em `docs/RELATORIO-V20.md`.

## Conteúdo do repositório

Este é um repositório de código-fonte e documentação. Ele inclui `src/`,
`web/`, `data/`, `launcher/`, `tests/`, `tools/`, estudos de mapeamento e
auditoria de licenças. PKGs, ELFs, payloads, builds e outros binários não
são versionados aqui; quando houver uma release, ela deve ser publicada
separadamente com hash, notas de teste e fonte correspondente conforme a
GPL. Não sobrescreva uma versão antiga ao testar outra e guarde o hash da
versão que funcionou no seu console.

## Instalação de desenvolvimento por pasta (não é o teste final do Miguel)

1. Faça backup do save e de `/data/ps5-control-hub/`, se existir.
2. Não coloque no Autoloader no primeiro teste. Nunca coloque diagnóstico no Autoloader.
3. Copie a pasta `PPSA51258` para `/data/homebrew/PPSA51258/` pelo método que você já usa no Prospero Manager/ShadowMountPlus. Mostre/confirme o destino antes de escrever.
4. Teclado e mouse USB ligados direto no PS5, cada um no seu USB se possível. GTA fechado no primeiro teste.
5. Abra **LUNA KBM VI** pelo ícone. Se o Hub já estiver rodando, o app não duplica: ele abre a tela de teste.
6. Siga uma instrução por vez na tela `/test`:
   - aperte W, A, S, D, Enter e Esc;
   - mexa o mouse em X e Y, clique esquerdo e direito; roda é opcional;
   - confira se o DualSense virtual ficou ativo.
7. **Só desligue o DualSense físico depois** que teclado, mouse e virtual estiverem verdes. A tela só pede isso no passo certo.
8. Depois de desligar, aperte Enter no teclado para confirmar.
9. Escolha o title ID do GTA VI: `PPSA38500`, `PPSA01547`, `PPSA29660` ou manual `PPSA#####`.
10. Abertura automática (v7+): depois do Enter final, a LUNA tenta abrir o title ID escolhido, confirma pelo título rodando e só cai para fallback manual se a chamada falhar/não confirmar. No fallback, teclado/mouse continuam ativos: abra o GTA pelo menu usando WASD/setas, Z/X para trocar Mídia/Jogos e Enter.

## Arquitetura: app/pasta, ELF e PKG futuro

ELF não gera PKG. O PKG/app abre a interface; o payload residente cuida de USB HID, DualSense virtual, tela/API local e abertura do GTA. Dentro do app/PKG o payload se chama `luna-kbm.payload` (bytes ELF) para o builder de fPKG não fake-signar o residente por engano. Pasta homebrew e fPKG/PKG são diferentes: pasta depende de scan/registro do ShadowMountPlus; fPKG é instalado pelo sistema/gerenciador e exige kstuff FPKG-ready a cada boot. Reversão do PKG é desinstalar o app pelo gerenciador conferindo `PPSA51258`, não apagar o arquivo `.pkg`. Detalhes e fontes: `docs/evolucao/PKG-FPKG-14.23-2026-12-28.md`.

## Atalhos

- `M` três vezes rápido (touchpad 3×), `F11` ou `Ctrl+Alt+M`: abre a tela/menu da LUNA sem fechar o GTA. Configurável: todos, só touchpad/M 3×, F11+Ctrl+Alt+M, só F11 ou só Ctrl+Alt+M. Apertar M devagar continua sendo mapa/touchpad.
- `Ctrl+Alt+↑/↓`: sensibilidade ao vivo. `Ctrl+Alt+←/→`: ADS. `Ctrl+Alt+PageUp/PageDown`: eixo Y.
- `F8`: reconecta/recupera teclado/mouse. Se o mouse estiver silencioso, o F8 agora dispara recuperação limitada, não fica sem fazer nada.
- `F6`: pausa/remove o DualSense virtual; apertar de novo traz de volta.
- `Esc`: volta/cancela na tela; no jogo depende do perfil.
- `F12`: encerra o Hub, conforme modo configurado.

## Compatibilidade de teclado/mouse

A v2 em diante tenta, nesta ordem: boot HID simples; interface útil escolhida por inventário/score; report protocol com parser de HID report descriptor. Isso cobre muitos teclados/mouses USB genéricos, receptores únicos, dispositivos compostos, múltiplos endpoints, report ID, eixos 16-bit e teclado NKRO. Não é promessa de “qualquer” dispositivo: Bluetooth direto, interface vendor sem descriptor HID padrão, handshake proprietário ou endpoint sem interrupt-IN podem continuar fora. O diagnóstico exportável mostra interfaces úteis/ignoradas e contadores para ajustar o próximo caso real.

## Calibração guiada (v4)

Na tela `/test`, informe DPI do mouse, quantos cm você moveu, quantos graus a câmera girou e quantos cm/360 você quer. **Calcular** mostra a recomendação sem aplicar; **Aplicar calibração** grava sensibilidade/ADS/Y no perfil escolhido. Exemplo: mover 20 cm e girar 270° querendo 360° nos mesmos 20 cm multiplica a sensibilidade por 1,333. A escala absoluta só se confirma jogando no console; se o giro real ficar fora do esperado, recalibre com a nova medição.

A mesma tela mostra a saúde USB: polling estimado de teclado/mouse, gaps e estado anti-presa. Se uma tecla/botão ficar preso e os reports pararem, a LUNA solta tudo e avisa; segurar W dirigindo com reports chegando não é liberado.

Ao salvar configuração, a versão anterior fica em `config.ini.bak` com `config.ini.manifest` (tamanho/checksum). Diagnóstico compartilhável sai redigido de IP/token/segredos.

## Mapa de prompts (legenda segura)

Enquanto a troca dos ícones dentro do GTA não for comprovada para a versão exata, a LUNA mostra legenda visual e não sobrescreve arquivos do jogo. Pelo perfil `gta6.json`: △/F entrar-sair do veículo, △/E interagir/pegar item, T Talk, M mapa, ✕/Espaço pular, ✕/Enter confirmar, □/R recarregar, □/V ameaçar/golpe (S+V armlock), Shift+WASD correr, ○/Ctrl agachar, C olhar atrás, L2/botão direito mirar, R2/botão esquerdo atirar, L1/Tab segurado roda de armas, R1/Q cobertura, scroll arma anterior/seguinte, números 1–8/9 slots/mão. Padrão PC alvo: WASD andar, Shift correr, F entrar/sair do carro, E interagir/pegar item e Tab segurado para roda/equipamento. Inject de prompts só por title/versão com assinatura antes de escrever, sem sobrescrever arquivos originais e com fallback para legenda. Plano técnico e fronteira sobre material vazado/pirata: `docs/evolucao/PROMPTS-INJECT-OVERLAY-2026-12-28.md` e `docs/evolucao/MENU-HUD-COMPATIBILIDADE-2026-12-28.md`.

## Autoteste guiado à prova de erro

A tela mostra categoria do problema sem jargão: kstuff/loader, instalação, dispositivo, controle virtual, abertura do GTA ou versão do GTA. Cada etapa fica registrada no estado exportável: instalação/app, teclado, mouse, virtual, físico desligado e launch. O diagnóstico redigido inclui firmware/title/versão quando conhecidos, compatibilidade, tentativas/rc do launch, dispositivos e gates, sem token e sem gravar teclas digitadas.

## Idiomas e ajustes

Tela plug-and-play em português, inglês, espanhol, russo, francês, alemão, italiano, japonês e chinês. Idioma e tema ficam em menu compacto de configurações mostrando o valor atual e abrindo a lista ao clicar; tema padrão LUNA roxo/rosa, com azul, verde, vermelho e alto contraste, persistência local e fallback. Refinamentos grandes de UI ficam para depois do teste real (`docs/evolucao/UI-BACKLOG-POS-TESTE.md`). Sensibilidade/ADS/Y têm sliders e hotkeys ao vivo; remapeamento rápido visual usa captura de tecla para ações principais do perfil GTA VI.

## Frame generation

Framegen vem **desligado e não integrado** nestas versões. A tela mostra o status e não bloqueia abrir o GTA só com teclado/mouse. Nenhum código do LPZ-Framegen foi clonado, baixado ou reaproveitado aqui.

## Segurança da porta 8099

A tela e a API ficam na porta `8099` da rede local. Desde a v5, tudo que altera estado (perfil, binds, ajustes, parar, importar, diagnóstico) exige o token de sessão: abra pelo app LUNA ou aperte **F10/F11** no PS5 e use o botão **Ajustes** da tela de teste, que já leva o token. Abrir só pelo IP no PC fica somente leitura. Mesmo assim, **não exponha a porta 8099 para a internet** e não faça port forwarding.

## Diagnóstico sem gravar teclas

`/api/test_state` guarda só estado em memória: teclas atuais/validadas, deltas/botões/roda do mouse, idade dos reports, contadores aceitos/rejeitados e dispositivos capturados. A LUNA não grava keystrokes em log/disco nesse módulo. Para diagnosticar mouse silencioso, envie foto da tela, modelo do mouse, title ID/versão do GTA e, se conseguir, `/data/ghostpad/gc_status.log` ou print de `http://IP_DO_PS5:8099/test`.

## Reversão

1. Aperte `F12` para encerrar o Hub, se ele estiver respondendo.
2. Feche o GTA e reinicie o PS5 se algo travar; não desligue durante escrita em disco.
3. Remova a LUNA do Autoloader antes do próximo boot, se tiver colocado.
4. Apague/restaure `/data/homebrew/PPSA51258/` somente com confirmação do destino.
5. Restaure save/configuração só dos backups feitos antes do teste.

## Créditos e licenças

LUNA KBM VI é um fork/adaptação local do PS5-Control-Hub e usa bases do Ghostcontrol/PS5 Payload SDK conforme `LICENSE`, `NOTICE`, `CREDITS.md`, `THIRD_PARTY_LICENSES.md` e `launcher/THIRD_PARTY_NOTICES.md`. Ícone/identidade são originais; nenhum asset Rockstar/GTA ou código LPZ foi adicionado. Os PKGs v11/v12 foram gerados na VM com LibProsperoPKG GPL-3.0-or-later pinado e wrapper próprio em `tools-pkg/LunaPkgTool/`; preserve LICENSE/NOTICE do builder ao redistribuir.
