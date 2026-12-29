# Detecção de title ID e versão do GTA — sem inventar offsets/APIs

Problema: title/versão do GTA do Miguel são desconhecidos, e três decisões dependem
disso — (a) qual title selecionar/lançar, (b) rawaim 1:1 só vale em
`PPSA38500` v01.002.001, (c) framegen futuro idem (+01.002.002 relatada). A tela hoje
tem default `PPSA38500` e aceita manual `PPSA#####` (validação só de formato). Default
silencioso é o risco: lançar/selecionar o title errado parece "não funcionou".

## O que já existe e é confiável

- **Title em execução:** `sceSystemServiceGetAppIdOfRunningBigApp` +
  `sceSystemServiceGetAppTitleId` (bridge já usa; assinaturas como no websrv).
  Serve para *confirmar* depois de abrir manualmente e para validar um launch-exp.
  Não serve para descobrir a versão nem para listar instalados.
- **Versão mora no `param.json`:** `contentVersion` (ex.: `01.002.001`) em
  `sce_sys/param.json` do title; é o número que patches/catálogos usam (AnyPS5;
  boilerplate nativo). Para title instalado, o sonicloader lê nome de
  `tbl_appbrowse`/`tbl_appinfo` em `/system_data/priv/mms/app.db` e de
  `/user/appmeta/<titleId>/param.json` — ou seja, `/user/appmeta/PPSA#####/param.json`
  é um caminho público e somente-leitura para metadados de title instalado.
- **ShadowMountPlus** mostra nome/title/versão na biblioteca (web `:10101`) para
  pastas/imagens e PKGs instalados — leitura humana, sem código novo.

## Escada de detecção proposta (somente leitura, falha = manual)

1. **Perguntar primeiro (custo zero):** Miguel lê na tela do PS5 — ícone do GTA →
   Opções → Informações, ou biblioteca do ShadowMountPlus — e informa title ID +
   versão. Foto da tela vale como evidência. Enquanto não souber, a tela da LUNA
   deve tratar o title como **não confirmado** (não pré-selecionar `PPSA38500` como
   se fosse fato; no máximo "sugerido").
2. **Confirmar pelo bridge:** abrir o GTA manualmente uma vez (G5) e ler
   `current_title` em `/api/test_state`. Se divergir do selecionado, a tela deve
   apontar a divergência e oferecer corrigir a seleção — nunca lançar outro title
   por cima.
3. **Versão por arquivo (futuro, opcional):** ler, somente leitura e com falha
   silenciosa para "desconhecida", nesta ordem: `/user/appmeta/<TID>/param.json`
   (`contentVersion`, conferir `titleId` bate) → pasta de origem conhecida do
   ShadowMountPlus (`<origem>/sce_sys/param.json`). Não editar `app.db`; no máximo
   leitura, e só se os caminhos acima falharem — banco do sistema não é API.
4. **Classificar, não adivinhar:** resultado vira um de três estados exibidos:
   `rawaim suportado` (só `PPSA38500`+01.002.001), `stick apenas` (qualquer outro
   title/versão conhecidos) ou `desconhecido — confirme`. Framegen idem, com
   01.002.002 como "relatada, não testada aqui".

## O que NÃO fazer

- Não inventar offset de versão na memória do jogo, nem "API de versão" sem fonte.
  A checagem de bytes da câmera que o port já faz (estado `UNSUPPORTED` sem escrever
  nada) é o mecanismo certo de proteção do hook; ela não substitui saber a versão,
  só evita dano.
- Não varrer o disco inteiro atrás de `param.json` de GTA: lento, ambíguo (backups,
  staging, outra cópia) e pode achar justamente a cópia errada. Caminhos fechados
  da escada acima, ou nada.
- Não tratar os três candidatos (`PPSA38500`/`PPSA01547`/`PPSA29660`) como
  intercambiáveis: perfil de teclas pode valer para todos, rawaim/framegen não.
  A UI deve dizer isso ao lado de cada opção.
- Não gravar title/versão detectados em config sem o Miguel confirmar uma vez;
  detecção errada persistida vira default errado permanente.
