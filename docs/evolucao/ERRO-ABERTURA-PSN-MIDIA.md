# LUNA KBM VI — erro de abertura pedindo sessão PSN (v13 → v14)

Data: 2026-12-28 (America/Sao_Paulo). Nada foi escrito no PS5 pela VM; a
evidência é do teste real de Miguel no PS5 14.23.

## Evidência

- A v13 **instalou** e o ícone **LUNA KBM VI** apareceu na aba **Mídia**.
- Ao apertar Iniciar/X, o PS5 mostrou **“Inicie uma sessão para usar os
  recursos online”** com botão “Iniciar sessão”.
- Miguel voltou sem logar. Instalação OK; abertura bloqueada antes do código
  da LUNA rodar. Não pedir login PSN como solução.

## Causa

A v13 estava internamente inconsistente:

- `sce_sys/param.json`: `applicationCategoryType=65536`,
  `contentBadgeType=2`, sem `gameIntent` → área **Mídia**.
- Contêiner gerado pelo LibProsperoPKG: content type `0x20` → **jogo**.
- Fontes públicas independentes mapeiam Games como categoria `0`, badge `1`,
  `gameIntent.permittedIntents=[launchActivity]`, contêiner `0x20`; Media
  como categoria `65536`, badge `2`, sem `gameIntent`, contêiner `0x26`.
- A Sony trata o espaço de mídia/entretenimento como recurso que exige
  internet + conta PSN. O prompt visto é o comportamento esperado de um
  título classificado como Media num console não logado; não prova que o
  código da LUNA chamou algo online.

Ressalva: categoria Media sozinha não bloqueia todo homebrew em todo
contexto (há app Media instalado/aberto em hardware e apps via
ShadowMountPlus). Ainda assim, Games é a hipótese mais forte e a única que
também alinha param e contêiner sem trocar o builder. Se a v14 em Games
ainda pedir sessão, os próximos suspeitos são outros campos do param
(`deeplinkUri` — ausente aqui —, `applicationDrmType` normalizado pelo
builder, versões SDK/sistema) ou pedido de sign-in no código; comparar com
param Games conhecido-bom antes de outra mudança.

## Correção v14

- `applicationCategoryType`: `65536` → `0` (Games)
- `contentBadgeType`: `2` → `1`
- `gameIntent.permittedIntents`: adicionado `launchActivity`
- `contentVersion`: `01.013.000` → `01.014.000`
- Mantidos: `titleId=PPSA51258`,
  `contentId=UP9000-PPSA51258_00-PS5KBMBRIDGE0000`, `conceptId=51258`,
  título/locales, payload/launcher/ícone da v13.
- `tools/validate_pkg_staging.py` agora falha se a categoria voltar a
  Media, se o badge não for 1 ou se faltar `launchActivity`.
- Contêiner deve continuar content type `0x20`, agora coerente com Games.

## Reteste: desinstalar a v13 antes

Não há fonte primária garantindo que PKG de versão maior, mesmo
title/content ID mas categoria diferente, atualiza por cima e re-registra a
categoria; há relato de update sobre título instalado ser reportado como
concluído sem aplicar, e categoria pode ficar cacheada no registro do
Shell. Como a v13 nunca abriu, não há config/save a preservar. Apagar a v13
e instalar a v14 limpa é o teste mais simples e conclusivo.

1. Aba **Mídia** → LUNA KBM VI → **Options** → **Excluir** (só esse app).
2. Instalar a v14 do mesmo jeito, com kstuff FPKG pronto
   (`FPKG patch installed successfully`).
3. Procurar o ícone na aba **Jogos** e abrir **sem logar na PSN** (logar
   mascararia o teste).
4. Foto do que aparecer. Se der `0x80b21605` (“already installed”), é o
   instalador recusando duplicado: excluir a v13 e reinstalar.

## Fontes

- Categoria Games/Media e identidade estável:
  https://git.richey.dev/gh-blackbearreloaded/ProsperoLight/src/commit/71778fccc78306e97ef07ef8c27c523caf0c8ca9/docs/CONFIGURATION.md
- Content type 0x20 jogo / 0x26 app:
  https://github.com/BlackBearRevived/ps5-pkgkit
- Sony, mídia exige internet + PSN:
  https://blog.playstation.com/2020/10/22/new-media-experience-and-top-entertainment-streaming-apps-coming-to-ps5
- Update sobre instalado pode não aplicar:
  https://github.com/ItsJokerZz/nexHEN/issues/129
