# LUNA KBM VI — um único `.pkg` instalável no PS5 14.23?

Data da pesquisa: 2026-12-28. Escopo cumprido: **somente pesquisa em fontes primárias e este documento**. Nenhum binário de terceiros foi baixado ou executado, nenhum código foi clonado, nada foi escrito no PS5 e nada foi publicado.

Setup declarado pelo Miguel: PS5 firmware **14.23** desbloqueado, `elfldr` na porta **9021**, **Prospero Manager v1.2.2**, **kstuff** de variante/versão exatas desconhecidas e **ShadowMountPlus** de versão/fork exatos desconhecidos. Requisito duro: testar com **um único `.pkg` instalável**, fácil, pelo gerenciador que ele já usa.

## Como ler este documento

- **Comprovado**: a fonte primária afirma teste em hardware/firmware/versão específicos, ou o arquivo local foi inspecionado nesta VM. Não significa comprovado no console do Miguel.
- **Declarado**: README/release afirma suporte/compatibilidade, sem prova de teste naquele firmware/versão exatos.
- **Pendente**: não verificado, contraditório, dependente da variante exata instalada ou de teste real no 14.23 do Miguel.
- “fPKG” aqui é o `.pkg` debug/fake-signed instalável pelo instalador do sistema. **Não** é `.ffpkg` (imagem UFS2 montada pelo ShadowMountPlus), não é ZIP de pasta e não é ELF solto.

## Veredito

**GO condicionado para gerar um único `.pkg` de teste; NO-GO para prometer hoje que ele instala e abre no console do Miguel.**

A rota existe e é coerente com o setup declarado:

1. **Build na VM** a partir de fonte aberta com licença registrada — primeira escolha: **SvenGDK/LibProsperoPKG** (GPL-3.0-or-later), que declara produzir pacotes para consoles rodando **kstuff-ng**, com programas fake-signed, imagem marcada como fake e licença de teste.
2. **Console**: uma única variante de kstuff com FPKG de 14.xx ativa e pronta — **kstuff-ng v1.06 `kstuff-14xx.elf`** (declarado para 14.23, pouco testado nesse firmware) **ou** **ElKerninoStuff 0.1.7** (instalação de FPKG e abertura de um título verificadas pelo autor em retail 14.23).
3. **Instalação**: pelo **Prospero Manager v1.2.2**, que declara instalador de `.pkg` e suporte de firmware incluindo 14.23. ShadowMountPlus **não é necessário para um fPKG já instalado** segundo a release do kstuff-ng; ele continua relevante se a pasta antiga do mesmo title ID estiver registrada e gerar duplicidade.

O bloqueio real não é “falta ferramenta de PKG”. São três fatos ainda não fechados:

- **Qual kstuff o Miguel realmente carrega.** Se for kstuff-lite antigo, kstuff-ng ≤ v1.05 ou outra variante sem FPKG 14.xx, o `.pkg` pode até ser aceito pelo instalador e **não abrir**. Sem nome/versão/arquivo e sem a notificação de prontidão, não dá para chamar a rota de pronta.
- **O payload embutido não pode ser fake-signed por engano.** Hoje o launcher lê `/app0/ps5-control-hub.elf`, exige magic ELF (`7f 45 4c 46`) e envia os bytes ao `elfldr` em `127.0.0.1:9021`. Builders de fPKG fake-signam módulos `*.elf`. Se o builder converter esse arquivo para fake-SELF, o launcher rejeita (“falta ps5-control-hub.elf”) e o app instalado nasce morto. A correção de staging é obrigatória e verificável na VM (ver seção própria).
- **Nenhuma fonte prova este app, neste formato, neste console.** Builder testado em homebrew no 11.60, kstuff testado em outros títulos no 14.23 e instalador declarado para 14.23 são evidências separadas. A soma é promissora, não é prova do LUNA.

Também é preciso dizer sem rodeio: **um único `.pkg` não elimina a stack de cada boot**. Para abrir, o console continua precisando do desbloqueio, do `elfldr:9021` (o launcher envia o payload residente para ele) e do kstuff FPKG-ready. O que o `.pkg` elimina é copiar pasta/ZIP e depender do scan do ShadowMountPlus para o tile existir.

## O que o app atual realmente é (inspeção local)

Pasta inspecionada: `entrega/PPSA51258/` (somente leitura).

| Arquivo | Tamanho | SHA-256 / observação |
|---|---:|---|
| `eboot.bin` | 9.318 B | `6cdf91c598dcc01dff4f24de13f68bb7186d5fe487d4363c3f4f3bcb151b8916`; magic `4f 15 3d 1d` — não é ELF puro, é módulo já em formato SELF-like do boilerplate |
| `ps5-control-hub.elf` | 1.809.976 B | `3bb0eb20952747e8b6cf2c8b217e92cc423a92fedd053b1baf1706cb8c256f32`; magic ELF `7f 45 4c 46` — payload residente em ELF puro |
| `luna-kbm-vi-v6.elf` | 1.809.976 B | **byte a byte igual** ao `ps5-control-hub.elf` (mesmo SHA-256) — cópia duplicada que não deve entrar no PKG |
| `sce_module/libc.prx` | 1.284.674 B | `e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036`; magic `54 14 f5 ee` — também não é ELF puro |
| `sce_sys/icon0.png` | 222.012 B | PNG 512×512 |
| `sce_sys/param.json` | 850 B | ver abaixo |

`param.json` atual (comprovado localmente): `titleId` `PPSA51258`, `contentId` `UP9000-PPSA51258_00-PS5KBMBRIDGE0000`, `conceptId` `51258`, `contentVersion` `01.006.000`, `masterVersion` `01.00`, `applicationCategoryType` `65536`, `applicationDrmType` `free`, título `LUNA KBM VI` em pt-BR/en-US/es-419, `requiredSystemSoftwareVersion` e `sdkVersion` zerados.

Comportamento do launcher (`launcher/src/main.c`, comprovado localmente): lê `/app0/ps5-control-hub.elf` somente para leitura, confere o magic ELF, envia ao `elfldr` local na 9021 e espera a página do bridge na 8099. Ele **não escreve em `/app0`**. Configuração/logs do payload vivem fora do app (`/data/ps5-control-hub/`, `/data/ghostpad/` segundo o README local). Isso é favorável ao PKG, cujo `/app0` instalado deve ser tratado como somente leitura.

Consequências diretas para o empacotamento:

1. **Excluir a cópia duplicada** `luna-kbm-vi-v6.elf` do staging. Um arquivo, um nome, um hash.
2. **Proteger o payload embutido do fake-sign.** Opção preferida: renomear o arquivo embutido para uma extensão que builders não tratam como módulo (por exemplo `ps5-control-hub.payload`) e atualizar `ELF_PATH` no launcher, recompilando o `eboot.bin`. Alternativa aceitável só com prova: manter `.elf` se o builder tiver exclusão explícita **e** a extração de conferência mostrar o arquivo byte a byte idêntico ao original. Sem essa prova, não entregar.
3. **Não fake-signar às cegas `eboot.bin`/`libc.prx`.** Eles já não são ELF puro. O builder precisa tratá-los como módulos já assinados/SELF ou convertê-los de forma documentada; a extração de conferência tem de mostrar o que mudou e por quê.
4. **Ícone**: só existe `icon0.png`. Fontes primárias de builder afirmam que o console precisa da entrada CNT `sce_sys/icon0.dds` (BC7) para abrir; sem ela, instala e falha ao iniciar. O builder escolhido deve gerar o DDS a partir do PNG e a conferência deve listar essa entrada.
5. **Versão**: o PKG de teste deve ter `contentVersion` maior que a pasta já conhecida do mesmo `PPSA51258`, para o instalador/gerenciador não tratar como “mesma versão” e para o Miguel enxergar que é build nova. Não trocar title ID/content ID por impulso: trocar quebra save/config/atalho e a comparação com o Control-Hub.
6. **Duplicidade**: pasta `/data/homebrew/PPSA51258` registrada pelo ShadowMountPlus + PKG instalado `PPSA51258` é conflito de registro esperado. Antes do teste, a pasta antiga precisa sair do caminho de scan (com backup e confirmação do Miguel), ou o teste mede o conflito, não o PKG.

## Rotas ranqueadas

### Rota 1 — LibProsperoPKG (SvenGDK) a partir da fonte + Prospero Manager + kstuff FPKG 14.xx

**Recomendada.** É a linha mais atual e mais alinhada ao console alvo.

- Fonte: https://github.com/SvenGDK/LibProsperoPKG — commit consultado `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`.
- Licença: **GPL-3.0-or-later** (README e `LICENSE`; `NOTICE` nomeia projetos usados). Uso em build local é compatível com o LUNA GPL; distribuição futura exige avisos/fonte correspondente como em qualquer componente GPL.
- O que a fonte afirma: biblioteca .NET 10 para Windows/Linux/macOS que constrói, lê, confere e extrai pacotes PS5 sem outro programa; pasta com `eboot.bin` + `sce_sys/param.json` vira fPKG fake-signed; content ID e versão vêm do `param.json`; confere se o kstuff aceita o pacote, se está danificado e se os programas podem iniciar.
- Requisito de console declarado pela própria biblioteca: pacotes feitos para consoles rodando **kstuff-ng**, aceitos porque (a) programas são fake-signed, (b) a imagem não é cifrada e tem a marca de fake-signed, (c) a licença é de teste. A biblioteca cuida dos três.
- Estado: **declarado** para o formato/kstuff-ng; **pendente** para este app no 14.23. Não foi encontrada, nesta consulta, afirmação primária de teste desta versão da biblioteca instalando homebrew em retail 14.23.
- Custo na VM: precisa .NET 10 SDK (hoje `dotnet` não está instalado nesta VM) e um wrapper pequeno nosso chamando a API pública, ou uso da API C documentada. Nada disso foi baixado/executado nesta pesquisa; é trabalho futuro com pin de commit e registro de licença.
- Risco específico: “todos os programas são assinados” — exatamente o comportamento que ameaça o payload embutido `.elf`. Mitigação obrigatória da seção anterior + extração de conferência com hash.

### Rota 2 — PS5 UltraPack / LibUltraPkg a partir da fonte

**Alternativa forte, mais pesada.**

- Fonte: https://github.com/knutwurst/ps5-ultrapack — commit consultado `16e1ffb413456d11a98e38b251ca4908146b09bf`.
- Licença: **GPL-3.0** no repositório (README indica GPL-3.0-or-later; manter `LICENSE`/`NOTICE`/`NOTICES.md`).
- O que a fonte afirma: app macOS/Windows/Linux que constrói `.pkg` debug fake nativamente, sem Wine nem DLL da Sony, via LibUltraPkg (derivada da LibProsperoPkg); lê identidade do `param.json`; gera `icon0.dds`; confere o pacote depois (container, assinaturas, PlayGo, imagens, licença, versões, eboot); extrair e reconstruir devolve o mesmo arquivo byte a byte segundo o autor.
- Estado: **comprovado pelo autor** instalando e abrindo homebrew e jogo retail em **firmware 11.60 com kstuff-lite**; **pendente** em 14.23/kstuff-ng. O próprio autor diz que o firmware em que o pacote roda depende do jailbreak, não do builder — frase correta e que vale para todas as rotas.
- Por que não é a primeira: superfície maior (GUI Python + helper .NET + scripts que buscam componentes), mais peças para auditar antes de rodar na VM. Como conferência cruzada de um PKG gerado pela Rota 1, porém, é valiosa.

### Rota 3 — LibProsperoPKG (fork drakmor) `ProsperoHomebrewPackager`

**Explícita para homebrew, porém mais antiga e com alvo declarado diferente.**

- Fonte: https://github.com/drakmor/LibProsperoPKG — commit consultado `be79990357efa6c1a873ae7443dec6e640172914`, sem releases/tags na consulta.
- Licença: **GPL-3.0-or-later** (README/`LICENSE`, com `NOTICE`).
- O que a fonte afirma: `ProsperoHomebrewPackager` transforma pasta homebrew compilada (ELF `eboot.bin` cru + `sce_sys/` opcional) em fPKG debug instalável, fake-sina o módulo, deriva a chave de mount de content ID + passcode, sem licença/rif, e checa launch-readiness; pipeline pasta → PFS interno → CNT (`\x7FCNT`) → imagem finalizada FIH (`\x7FFIH`); fake-sign opcional de `eboot.bin`/`*.elf`/`*.prx`/`*.sprx`, restaurando os originais depois.
- Estado: **declarado**; o README enquadra a saída como imagem debug para console em **debug mode** e diz que a aceitação no console depende de modo/firmware. Isso é mais fraco que o enquadramento “para kstuff-ng” da Rota 1. **Pendente** em retail 14.23.
- Uso sensato: referência de API/semântica de homebrew e segunda opinião estrutural; não primeira escolha para o arquivo que o Miguel vai instalar.

### Rota 4 — PSVIETHOA FPKG Builder / `fpkg-cli`

**Não recomendada agora, por licença/proveniência, não por falta de função.**

- Fonte: https://github.com/thanhsondev/PSVIETHOA-FPKG-Builder — commit consultado `b8cb72b11d11773e748d62f7c4dd8b9c73ee7b94`.
- Licença: **nenhum arquivo de licença do projeto foi localizado na raiz consultada**; a seção de créditos lista licenças de componentes. Público no GitHub não é domínio público: sem licença clara, não copiar código nem incorporar ao build do LUNA.
- O que a fonte afirma: constrói FPKG debug PS5 de pasta/imagem/projeto `.gp5`, verifica cada pacote, tem CLI (`fpkg-cli build --source ...`), roda em macOS/Windows/Linux a partir da fonte com .NET 10.
- Problema adicional: por padrão usa **Sony's Publishing Tools 2.79** empacotadas em `libs/sony-sdk/`, com LibProsperoPkg como alternativa. Ferramenta proprietária da Sony redistribuída em `libs/` não é rota legítima para o nosso build, mesmo que exista opção sem ela. Não baixar nem executar esses binários.
- Estado: **declarado** como builder; **bloqueado para nós** até licença do projeto e proveniência do motor ficarem claras e pinadas.

### Rotas descartadas

- **`.ffpkg` / `.exfat` / `.ffpfsc` via ShadowMountPlus**: são imagens montáveis, não `.pkg` instalável. Não atendem ao requisito duro, embora o ShadowMountPlus as recomende para jogos. Não entregar `.ffpkg` chamando de PKG.
- **ZIP da pasta `PPSA51258`**: continua sendo pasta homebrew dependente de scan/registro. É o formato atual, não o pedido.
- **Prospero Manager ou ShadowMountPlus como “builder”**: são instalador/gerenciador e mounter/registrador. Nenhuma fonte primária consultada afirma que eles geram fPKG a partir de pasta homebrew. Eles instalam/registram o que o builder produz.
- **etaHEN Direct PKG Installer**: o README primário (https://github.com/etaHEN/etaHEN, GPL-3.0) lista DPI opcional e kstuff para fself/fpkg, mas **não declara suporte a 14.23**; a linha pública consultada não cobre esse firmware. Adicionar etaHEN trocaria a stack do Miguel sem evidência. **Não aplicável** a este setup.
- **Sony Publishing Tools vazadas/redistribuídas**: fora por proveniência/licença, independentemente de funcionarem.
- **Pacote “não assinado” de exemplo/emulador**: sem teste em hardware e sem os três requisitos que o kstuff espera (fake-sign, marca fake, licença de teste), não é rota de instalação em retail desbloqueado.

## Evidência por peça do setup

### kstuff — a peça que decide

| Variante | Fonte primária | Licença | Estado para 14.23 |
|---|---|---|---|
| kstuff-ng v1.06 (`kstuff-14xx.elf`) | https://github.com/EchoStretch/kstuff-ng e release https://github.com/EchoStretch/kstuff-ng/releases/tag/v1.06 | GPL-3.0 | **Declarado** para 14.00–14.42 incluindo 14.23, com FPKG/FSELF; release avisa que 14.20/14.22/14.23/14.40 tiveram **muito menos teste** que 14.00/14.10, rest mode com FPKG **não confirmado** em 14.23 e GTA VI crashando para algumas pessoas em 14.10/14.23. Os dois arquivos da release **não são intercambiáveis** e nenhum confere o firmware: em 14.xx tem de ser o `kstuff-14xx.elf`. |
| ElKerninoStuff 0.1.7 (fork Fenix46) | https://github.com/Fenix46/kstuff-ng-14.xx | GPL-3.0 | **Comprovado pelo autor** em retail 14.23: instalação de FPKG e abertura de Minecraft `PPSA17221` 01.059.000 verificadas; outros títulos herdam status upstream. Continua linha experimental/no-TF, com releases rápidas em dezembro de 2026. |
| kstuff-lite / kstuff-ng ≤ v1.05 | citado nas fontes acima como linha anterior | GPL-3.0 (linha kstuff) | **Não cobre FPKG 14.xx** segundo as releases consultadas. Se é isso que o Miguel carrega, é o bloqueio. |

Sinais operacionais das fontes: esperar a notificação que começa com **`FPKG patch installed successfully`** antes de abrir fPKG (a notificação de boas-vindas vem antes e não é o sinal de prontidão); carregar **uma única** variante de kstuff por boot; ordem recomendada nas releases recentes é kstuff → ShadowMountPlus → demais payloads, com a nota de que ShadowMountPlus é desnecessário só para FPKGs.

### Prospero Manager v1.2.2 — instalador que o Miguel já usa

- Fonte: https://github.com/notmaj0r/ProsperoMgr — commit consultado `7d6efec77b6c514c6c7f0cb720f095dd147dd868`.
- Licença: **GPL-3.0**.
- O que a fonte afirma: instalador de `.pkg` a partir de armazenamento do PS5, USB/estendido, URL direta ou streaming do PC/celular sem cópia temporária; etapa de revisão mostrando o que cada pacote é antes de instalar; fila sequencial; biblioteca Home com apps/homebrew e desinstalação; roda como ELF único servindo HTTP na porta 7070 em console já desbloqueado.
- Versão: a release v1.2.2 é descrita como atualização de compatibilidade com suporte de firmware até 14.42, incluindo **14.23**, e instalador de PKG cobrindo essa faixa. Estado: **declarado**; nesta consulta não foi encontrada prova primária de instalação de fPKG homebrew em retail 14.23 com essa versão. Como o Miguel já usa o gerenciador nesse console, a parte “o gerenciador abre e navega” é fato do setup dele; a parte “instala este fPKG e o tile abre” continua pendente de teste.

### ShadowMountPlus — registro/mount, não builder; risco é duplicidade

- Fonte: https://github.com/drakmor/ShadowMountPlus — commit consultado `34206a50bd8513c71a6a95fed8e721b6de957696`; release https://github.com/drakmor/ShadowMountPlus/releases/tag/1.7beta13 declara “Support FW 14.00-14.23”.
- Licença: **GPL-3.0** (componentes em `licenses/` mantêm termos próprios).
- O que a fonte afirma: escaneia `/data/homebrew/` e outros caminhos, registra pastas/imagens, layout correto é `PPSA12345/eboot.bin` + `sce_sys/param.json` na raiz sem pasta extra; evita duas cópias do mesmo title ID; interface web (porta padrão 10101, **sem autenticação**, só LAN confiável) instala PKGs/updates/DLC e desinstala pela Library; desinstalar não apaga necessariamente a fonte, e apagar o `.pkg` instalador não desinstala o jogo; montar imagens pode causar problema de desligamento/corrupção, backup antes.
- Fork: https://github.com/Fenix46/ShadowMountPlus-14.23 (GPL-3.0) declara offsets SceShellCore para 14.00–14.42 incluindo 14.23. Estado: **declarado**, pendente no console do Miguel.
- Nuance de requisito: o README atual ainda pede “kstuff-lite v1.07 ou newer”, texto que não reflete sozinho a linha kstuff-ng/ElKerninoStuff de 14.xx. Não usar essa frase para decidir a variante do Miguel; decidir pelo nome/versão/arquivo que ele realmente carrega.
- Para o PKG do LUNA, o papel do ShadowMountPlus é **não atrapalhar**: sem pasta duplicada do mesmo ID no scan e sem apagar fonte/save por engano na reversão.

### Estrutura CNT/PKG, assinatura e `param.json`

- Pipeline declarado pelas fontes de builder: pasta do app → imagem PFS interna → container de metadados CNT → imagem finalizada FIH debug/fake. O `.pkg` instalável não é um ZIP com outro nome; renomear pasta/ZIP/`.ffpkg` para `.pkg` não cria pacote válido.
- Fake-signing é requisito do caminho kstuff, não assinatura Sony retail: programas fake-signed, imagem com marca fake e licença de teste/debug. Sem material de chave retail, não existe “PKG oficial assinado” para homebrew — e não é isso que o Miguel precisa.
- Identidade vem do `param.json`: title ID, content ID, versão e título. Nome de arquivo recomendado para o teste, por clareza e convenção dos builders: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`. O nome não substitui os metadados internos; a revisão do Prospero Manager deve mostrar LUNA KBM VI / `PPSA51258` / versão nova antes de instalar.
- `applicationDrmType: free` atual é coerente com app gratuito/homebrew nas fontes de builder. Campos zerados (`requiredSystemSoftwareVersion`, `sdkVersion`) e `masterVersion` divergente da `contentVersion` devem ser **inspecionados na saída do builder**, não “corrigidos” à mão por palpite: se o builder normalizar, registrar o antes/depois; se preservar, o teste no console decide.
- `icon0.dds` gerado no CNT é tratado como necessário para abrir por fonte primária de builder; `pic0`/fundo não foi provado como obrigatório para este app e não deve virar requisito inventado.

## O que dá para validar estruturalmente na VM (antes de qualquer teste no console)

Tudo abaixo é validação de arquivo, sem tocar no PS5:

1. **Pin e licença**: registrar repositório, commit exato, `LICENSE`/`NOTICE` do builder e do wrapper nosso; nenhum binário de terceiros baixado; build a partir da fonte somente após autorização para essa etapa.
2. **Staging limpo e manifesto**: pasta de staging separada da entrega atual, contendo só os arquivos do app; manifesto com caminho, tamanho e SHA-256 de cada arquivo; cópia duplicada do payload fora; payload embutido renomeado para extensão não-módulo (ou exclusão de fake-sign provada).
3. **Launcher coerente**: `ELF_PATH` apontando para o nome embutido final; `eboot.bin` recompilado registrado com hash; nenhum caminho absoluto de PC dentro do pacote.
4. **`param.json` conferido**: JSON válido; title ID/content ID/concept ID coerentes entre si; `contentVersion` do PKG maior que a da pasta conhecida; título/locales presentes; diff explícito de qualquer normalização feita pelo builder.
5. **Ícone**: `icon0.png` 512×512 válido e entrada `sce_sys/icon0.dds` presente no CNT gerado.
6. **Validador do builder**: rodar a checagem de aceitação/launch-readiness da biblioteca e guardar a saída completa; aviso não é sucesso silencioso.
7. **Round-trip**: ler o `.pkg` gerado com o reader da mesma biblioteca e extrair para diretório temporário; listar entradas CNT e arquivos internos; comparar hashes com o staging.
   - Payload embutido: **byte a byte idêntico** ao ELF original. Se mudar um byte, reprovar.
   - `eboot.bin`/`libc.prx`: idênticos ou transformação documentada e explicada; mudança inexplicada reprova.
   - Nenhum arquivo extra, nenhum arquivo faltando, nenhuma pasta aninhada extra.
8. **Conferência cruzada opcional**: validar o mesmo `.pkg` com a segunda biblioteca (Rota 2) somente leitura, para pegar divergência de formato antes do console.
9. **Entrega identificável**: um único `.pkg`, com tamanho, SHA-256, versão do app, commit do builder e lista de pré-requisitos do console. Se houver dois arquivos “quase iguais”, o teste já nasceu confuso.
10. **O que a VM não prova**: instalação pelo AppInst do sistema, registro do tile, sandbox do app instalado (loopback para 9021/8099), abertura do launcher, criação do DualSense virtual, comportamento em rest mode e convivência com o GTA. Isso só o teste guiado no 14.23 prova.

## Bloqueios reais e riscos no 14.23

1. **Variante do kstuff desconhecida** — bloqueio nº 1. Sem FPKG 14.xx pronto, não há rota.
2. **Payload embutido fake-signed por engano** — bloqueio de staging, resolvível e verificável na VM. Sem a prova de hash, não entregar.
3. **Duplicidade `PPSA51258`** pasta × PKG — pode gerar tile errado, registro duplicado ou teste inválido. Resolver antes, com backup.
4. **Maturidade 14.xx**: kstuff-ng v1.06 declara pouco teste em 14.23, rest mode não confirmado nesse firmware e relatos de crash do GTA VI em 14.10/14.23; ElKerninoStuff é linha experimental recente. Primeiro teste deve ser curto, com save/config com backup e sem rest mode com o app/GTA abertos.
5. **Sandbox do app instalado**: o launcher depende de ler `/app0/...` e conectar em `127.0.0.1:9021`/`8099`. Na pasta ShadowMountPlus esse desenho é o atual; no app instalado via PKG, permissões podem diferir. Pendente de prova — é exatamente o que o primeiro teste mede.
6. **Desinstalação/save**: desinstalar pelo gerenciador, apagar o arquivo `.pkg` e apagar dados do sistema são operações diferentes; fontes alertam que remover dados pelas configurações pode levar saves junto. Reversão tem de usar desinstalação do app, não “limpeza” genérica, e nunca rebuild de banco de dados como primeiro passo.
7. **Atualização por cima**: instalar versão nova sobre a instalada sem desinstalar é comportamento a provar depois; no primeiro ciclo, provar instalar → abrir → desinstalar → reinstalar. Não prometer update in-place antes disso.
8. **Rede local**: interfaces do ShadowMountPlus/Prospero e página do bridge são serviços de LAN; manter só rede confiável, sem exposição à internet.

## Perguntas mínimas ao Miguel (versões exatas)

Responder com foto da tela/lista de payloads já resolve a maioria:

1. Qual é o **nome, versão e arquivo exatos do kstuff** que você carrega hoje? Exemplos do que precisamos distinguir: `kstuff-14xx.elf` do kstuff-ng v1.06, ElKerninoStuff 0.1.x, kstuff-lite, outro. Aparece a notificação **“FPKG patch installed successfully”**? Foto dela ajuda.
2. Qual é a **versão/fork exatos do ShadowMountPlus** (ex.: 1.7beta13 do drakmor, fork 14.23 do Fenix46, outra) e ele carrega antes ou depois do kstuff no seu autoloader?
3. O **Prospero Manager** mostra mesmo **v1.2.2** em Settings → About? Ele já instalou algum `.pkg` nesse console com sucesso — e esse app/jogo **abriu** depois? Qual title, se puder dizer?
4. Hoje existe tile/pasta **`PPSA51258`** (Control-Hub/LUNA) registrado no console ou em `/data/homebrew/`? Podemos tirar essa cópia do caminho durante o teste do PKG, com backup, para não duplicar o mesmo ID?
5. A ordem de boot atual é qual, exatamente? (desbloqueio → elfldr → kstuff → ShadowMountPlus → Prospero, ou outra) — e você usa rest mode com jogo/app aberto?

Sem a resposta 1, qualquer `.pkg` entregue é aposta. Com ela, a rota vira procedimento.

## Passo a passo simples de instalação e reversão (quando a rota estiver liberada)

Pré-condições: `.pkg` único validado na VM com hash conhecido; kstuff FPKG 14.xx confirmado e pronto; backup de save e de `/data/ps5-control-hub/` se existir; nenhuma pasta `PPSA51258` duplicada no scan; console em rede local confiável.

### Instalar e testar

1. Ligar o PS5 e carregar a stack na ordem combinada: desbloqueio/`elfldr:9021` → **um** kstuff FPKG 14.xx → aguardar **“FPKG patch installed successfully”** → ShadowMountPlus/Prospero Manager conforme o uso atual.
2. Abrir o **Prospero Manager** e usar **Install PKG** com o arquivo único do LUNA (do PC/celular ou USB, pelo fluxo que ele já usa).
3. Na tela de revisão, conferir antes de confirmar: **LUNA KBM VI**, title ID **`PPSA51258`**, versão nova do pacote e tamanho esperado. Se mostrar outro title/versão, cancelar — arquivo errado.
4. Instalar e aguardar a conclusão reportada pelo gerenciador/console. Não fechar a página no meio se o fluxo for streaming do PC.
5. Abrir o tile **LUNA KBM VI** na tela inicial. Sucesso mínimo: notificação de início e página de teste do bridge respondendo; depois, teclado/mouse e virtual conforme o roteiro de teste do app.
6. Se falhar, anotar/fotografar: etapa exata (instalar, registrar tile, abrir, conectar no elfldr, página 8099), código/mensagem e qual kstuff estava carregado. Não reinstalar por cima repetidamente sem registrar o erro.

### Reverter

1. Fechar o LUNA/GTA e encerrar o bridge pelo fluxo normal do app (não matar processo no meio de escrita).
2. Desinstalar o app pelo **Prospero Manager (Home/Library → desinstalar)** ou pela **Library do ShadowMountPlus**, conferindo title ID `PPSA51258`. Não confundir com apagar o arquivo `.pkg` instalador — isso não desinstala nada.
3. Confirmar que o tile sumiu. Manter o arquivo `.pkg` e os backups fora do console para diagnóstico/reinstalação.
4. Se for voltar à pasta: restaurar a cópia `PPSA51258` de backup para o caminho combinado, deixar o ShadowMountPlus redescobrir e conferir o tile antes de abrir.
5. Restaurar save/config somente dos backups feitos antes do teste, se algo tiver mudado. Não usar rebuild de banco de dados nem apagar dados do sistema como atalho de reversão.

## Fontes primárias consultadas

- LibProsperoPKG (SvenGDK): https://github.com/SvenGDK/LibProsperoPKG — GPL-3.0-or-later.
- LibProsperoPKG (fork drakmor): https://github.com/drakmor/LibProsperoPKG — GPL-3.0-or-later.
- PS5 UltraPack / LibUltraPkg: https://github.com/knutwurst/ps5-ultrapack — GPL-3.0 (README: GPL-3.0-or-later).
- PSVIETHOA FPKG Builder: https://github.com/thanhsondev/PSVIETHOA-FPKG-Builder — licença do projeto não localizada na raiz consultada; componentes com licenças próprias e Sony Publishing Tools empacotadas.
- kstuff-ng: https://github.com/EchoStretch/kstuff-ng e https://github.com/EchoStretch/kstuff-ng/releases/tag/v1.06 — GPL-3.0.
- ElKerninoStuff: https://github.com/Fenix46/kstuff-ng-14.xx — GPL-3.0.
- ShadowMountPlus: https://github.com/drakmor/ShadowMountPlus e https://github.com/drakmor/ShadowMountPlus/releases/tag/1.7beta13 — GPL-3.0.
- ShadowMountPlus fork 14.23: https://github.com/Fenix46/ShadowMountPlus-14.23 — GPL-3.0.
- Prospero Manager: https://github.com/notmaj0r/ProsperoMgr — GPL-3.0.
- etaHEN: https://github.com/etaHEN/etaHEN — GPL-3.0; sem declaração de suporte a 14.23 na fonte consultada.

Arquivos locais lidos/inspecionados, sem edição: `entrega/PPSA51258/` (inventário, hashes, magics, `param.json`, ícone), `launcher/src/main.c`, `launcher/Makefile`, `README-LUNA.md`, `LICENSE`, `launcher/LICENSE` e `evolucao/PESQUISA-GITHUB-LICENCAS-2026-12-28.md`.
