# Fontes primárias consultadas (2026-12-28)

Somente páginas públicas lidas nesta revisão. Nenhum binário baixado/executado, nenhum
repo clonado. Commits/datas são os expostos pelas próprias páginas.

## PS5 Payload SDK / firmware 14.xx

- sdk issue #96 — "Release ZIP crt1.o (clang-22) crashes on FW 14.23 — source-built
  crt1.o (clang-18) works", publicada 2026-12-24:
  https://github.com/ps5-payload-dev/sdk/issues/96
- Repo do SDK (loaders conhecidos, build da fonte × ZIP):
  https://github.com/ps5-payload-dev/sdk
- websrv (assinaturas SystemService, layout `/data/homebrew/<nome>/eboot.elf`):
  https://github.com/ps5-payload-dev/websrv
- Suporte 14.23 na master em 2026-11-27, bundle antigo sem 14.x (ProsperoWeb#11,
  2026-12-24): https://github.com/kvaps/ProsperoWeb/issues/11
- "SDK v0.50 covers up to 14.22; for 14.23/14.40/14.42 use main at dfcd88c5 or newer"
  (README PS5-Download-Manager): https://github.com/jpemendonca/PS5-Download-Manager
- Rebuild com SDK commit `dfcd88c` verificado em console 14.23 (HearBridge#3,
  2026-12-26): https://github.com/X-F1REBALL-X/HearBridge-Browser/issues/3
- Helper sem 14.23 quebra; rebuild com SDK `c733146` (2026-12-16) resolve (PC5#1083,
  2026-12-24): https://github.com/bornaradusin/PC5/issues/1083
- kstuff-ng (faixa 1.00–14.42 declarada; v0.50 sem 14.23):
  https://github.com/EchoStretch/kstuff-ng
- Deadlock de mount no 14.23 (kstuff-ng#110, 2026-12-27):
  https://github.com/EchoStretch/kstuff-ng/issues/110
- Freeze/crash 14.23 pós-rest-mode (kstuff-ng-14.xx#43):
  https://github.com/Fenix46/kstuff-ng-14.xx/issues/43

## ShadowMountPlus / empacotamento homebrew

- Repo upstream, branch 1.7, commit `34206a50bd8513c71a6a95fed8e721b6de957696`,
  GPL-3.0; exige kstuff-lite v1.07+; scan `/data/homebrew/`, `/data/etaHEN/games/`,
  USB/ext; layout `eboot.bin + sce_sys/param.json`; evitar title ID duplicado;
  chmod +x em eboot/.prx; web `:10101` sem autenticação:
  https://github.com/drakmor/ShadowMountPlus
- Fork com offsets SceShellCore 14.00–14.42 (criado 2026-12-22):
  https://github.com/Fenix46/ShadowMountPlus-14.23
- Release 1.7beta11-14.23.2 (2026-12-25):
  https://github.com/Fenix46/ShadowMountPlus-14.23/releases/tag/1.7beta11-14.23.2
- Boilerplate nativo: identidade/`contentVersion` no param.json, deploy com
  temporário+rename e `eboot.bin`/`param.json` por último, verificado em 6.02/12.70:
  https://github.com/brinootk/castation/blob/HEAD/docs/BOILERPLATE.md
- Categorias Games × Media (`applicationCategoryType` 0 × 65536) e versionamento:
  https://git.richey.dev/gh-blackbearreloaded/ProsperoLight/src/commit/71778fccc78306e97ef07ef8c27c523caf0c8ca9/docs/CONFIGURATION.md
- Catálogo homebrew: title ID único, `contentVersion` sobe a cada release:
  https://git.richey.dev/gh-blackbearreloaded/ps5-homebrew-catalog/src/commit/453a4d2fb928849764ac4bf28d4dbb45dba605a7/docs/submitting.md
- `contentVersion` em `sce_sys/param.json` como versão do jogo:
  https://anyps5.gg/docs/guide/dump

## etaHEN

- Issues do repo oficial (incl. #98 "14.42 eta hen not showing", 2026-12-24):
  https://github.com/etaHEN/etaHEN/issues
- Port não oficial unified 11.00–13.60 (sem 11.40), criado 2026-09-30:
  https://github.com/GronedWaffel/etahen-11.00-13.60
- Oficial 2.6b (teste) até 12.70 — fonte secundária, usar só como teto declarado:
  https://onejailbreak.com/blog/etahen/

## Launch APIs / detecção de title

- Assinatura `sceSystemServiceLaunchApp` via SharpProspero, contexto 0x20 ou null,
  erros desconhecidos (AnyPS5, commit `4a9b25956426ae7293367f3c66dbf4495eabb2f6`):
  https://git.etawen.dev/earthonion/anyps5/src/commit/4a9b25956426ae7293367f3c66dbf4495eabb2f6/docs/dev/debt/libSceSystemService.md
- Uso real em payload + leitura de `app.db`/`/user/appmeta/<id>/param.json`
  (sonicloader, commit `c601c88369d7f8f84d2064283bf9258c9f003c23`):
  https://git.earthonion.com/soniciso/sonicloader/src/commit/c601c88369d7f8f84d2064283bf9258c9f003c23

## Hub upstream / PPSA51258 / issues 14.xx

- Repo (PPSA51258, 14.00–14.42 "supported from v0.28, not tested yet", GPL-3.0):
  https://github.com/coru182/PS5-Control-Hub
- Issue #12 — v0.28 em 14.40, tela preta, 8099 nunca abre (2026-12-28):
  https://github.com/coru182/PS5-Control-Hub/issues/12
- Issue #10 — tela preta no ícone PPSA51258 em 14.40 (2026-12-26):
  https://github.com/coru182/PS5-Control-Hub/issues/10

## Rawaim / GTA profiles / framegen (só compatibilidade e licença)

- soldsawn/ps5-gta6-rawaim — commit `f81c4a23532074a4dcb397733bb97633f91671f0`,
  criado 2026-11-29; só `PPSA38500` v01.002.001:
  https://github.com/soldsawn/ps5-gta6-rawaim
- Release v1.2.4 (2026-12-25): 01.003.001 não suportada:
  https://github.com/soldsawn/ps5-gta6-rawaim/releases/tag/v1.2.4
- Issue #13 (2026-12-28): repo sem LICENSE, permissão pedida:
  https://github.com/soldsawn/ps5-gta6-rawaim/issues/13
- Lilpez/LPZ-Framegen — GPL-3.0, criado 2026-11-29; base PS5, fw de desenvolvimento
  13.60 (relatos 4.03–13.40), `PPSA38500` 01.002.001 (01.002.002 relatada), Lossless
  pago não incluído: https://github.com/Lilpez/LPZ-Framegen

## Fontes locais (workspace, somente leitura)

- `README-LUNA.md`, `CHANGELOG-LUNA.md`, `entrega/` (v1–v3, hashes, param.json),
  `launcher/src/main.c`, `src/kbm_bridge.c` (launch/gates/autostart),
  `src/kbm_test.c` (gates), `src/kbm_gta6.h` (title/versão do hook),
  `data/profiles/gta6.json`, `build-notes/` (investigação SDK/launcher, logs v3),
  `tools/package_luna.py`.
