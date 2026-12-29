# Third-party licenses and origin audit — LUNA KBM VI

Audit date: 2026-12-28. This file records what was used, what was only
studied, and what must not be copied. It is not a substitute for the full
license texts in `LICENSE`, `CREDITS.md` and `launcher/THIRD_PARTY_NOTICES.md`.

## Components incorporated or forked

| Component | Origin | License recorded | Use in LUNA | Required notice |
|---|---|---|---|---|
| PS5-Control-Hub | `coru182/PS5-Control-Hub` | GPL-3.0-or-later | Base fork: bridge, profiles, settings UI, launcher identity | Preserve GPL, credits and source availability for corresponding source |
| Ghostcontrol payload base | Ghostcontrol / PS5 USB controller patcher lineage credited in tree | GPL-3.0-or-later as credited locally | Virtual DualSense path and payload integration | Preserve credits/notices; verify exact upstream commit before public release |
| PS5 Payload SDK | `ps5-payload-dev/sdk` | GPL-3.0-or-later | Build toolchain/headers/runtime interfaces | Preserve SDK notices; pin commit in release notes |
| Native app boilerplate/tooling | ps5-native-app-boilerplate lineage credited in `launcher/THIRD_PARTY_NOTICES.md` | GPL-3.0-or-later for repo code; fetched tools keep upstream terms | Launcher `eboot.bin`, `libc.prx`, app folder structure | Ship `launcher/THIRD_PARTY_NOTICES.md`; do not redistribute fetched binaries without checking terms |

## Studied as ideas/specification, reimplemented independently

| Source | License/status found | Idea used | Code/assets copied? |
|---|---|---|---|
| USB HID 1.11 specification | Normative specification | Boot protocol, report descriptor items/usages, NKRO/report-ID decoding rules | No; parser/decoder written for LUNA and tested with local fixtures |
| `soldsawn/ps5-gta6-rawaim` | License not verified in local audit | Existence of version-specific raw-aim approach for GTA VI `PPSA38500` `01.002.001` | No new code copied in LUNA additions; do not claim GPL for this repo until LICENSE/permission is verified. Existing inherited profile/hook provenance must be rechecked before public GitHub release |
| LaunchApp references: AnyPS5/SharpProspero, sonicloader, AirPSX, EglantinePS5 issue | Mixed/open-source references; layouts not fully proven | Treat `rc>0` and `rc==0` as unconfirmed, confirm by running title, limited retry for slot-busy, fallback manual | No code/layout copied; state machine written for LUNA, no invented user-id offset |
| ShadowMountPlus / Prospero Manager / kstuff-ng / ElKerninoStuff | GPL-3.0 lines recorded in `docs/evolucao/PKG-FPKG-14.23-2026-12-28.md` | Runtime environment requirements: homebrew scan, PKG installer, FPKG-ready kstuff | No code bundled; these remain external runtime components on the console |
| LibProsperoPKG (SvenGDK), LibUltraPkg/UltraPack, drakmor LibProsperoPKG | GPL-3.0-or-later / GPL-3.0 recorded | Candidate fPKG builder routes and structural validation checklist | LibProsperoPKG source pinned at commit `3da91e0cbd7dfb37c6dcdf676409cc85c04f1265`; built/executed locally in the VM for v11 after Miguel specific authorization, via original wrapper `tools-pkg/LunaPkgTool/`. Preserve builder LICENSE/NOTICE and corresponding source when redistributing wrapper/PKG build materials |
| Overlay/menu/HUD research sources | Mixed; see `docs/evolucao/MENU-HUD-COMPATIBILIDADE-2026-12-28.md` | Safe legend, F11/Ctrl+Alt+M menu, live hotkeys; no invented overlay | No overlay/HUD asset/code copied |

## Explicitly not used

- **LPZ-Framegen:** not cloned, downloaded, executed or reused. Framegen is
  out of scope for this version. Any future use needs explicit permission,
  primary LICENSE verification, title/version mapping and credits.
- **PSVIETHOA FPKG Builder / Sony Publishing Tools:** not used. Project
  license was not located in the audit and bundled Sony tools are not a
  legitimate route for this build.
- **Rockstar/GTA assets and Lucia likeness assets:** not used. LUNA icon/cover
  are original evocative artwork; HUD prompts are a text/visual legend, not
  extracted game assets.
- **Third-party binaries:** no opaque third-party binary was added to the app.
  For v11, .NET SDK 10 and clang-18 were installed from Ubuntu packages and
  LibProsperoPKG was built from pinned GPL source in the VM.

## Public-release gate

Before any GitHub publication: confirm exact upstream commits for
PS5-Control-Hub, Ghostcontrol, SDK and launcher tooling; resolve raw-aim
provenance/license; include corresponding source or a valid GPL source offer;
remove local build outputs, tokens, diagnostics and user data; and run the
checklist in `GITHUB-PUBLICACAO-CHECKLIST.md`.
