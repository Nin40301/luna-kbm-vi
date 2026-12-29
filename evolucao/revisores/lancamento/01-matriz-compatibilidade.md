# Matriz de compatibilidade — LUNA KBM VI no fw 14.23

Legenda: ✅ comprovado em fonte primária/relato de console · 🟡 declarado, sem prova
no alvo · 🔴 incompatível/ausente · ❓ desconhecido (precisa do Miguel/console).
Datas no formato ISO; URLs completas em `05-fontes.md`.

| Camada | Estado no alvo (14.23) | Evidência / observação |
|---|---|---|
| Firmware 14.23 | 🟡 alvo único | Hub upstream: desenvolvido em 11.60, testers em 5.02/10.60, "14.00–14.42 supported from v0.28, not tested yet". Issues #10 (14.40, tela preta) e #12 (14.40, 8099 nunca abre) abertas. Nenhum relato de sucesso 14.xx do Hub encontrado. |
| Exploit + elfldr :9021 | ✅ existe rota | ElNino cobre 14.00–14.42 (supported.js citado em alexmi256/ps5-esp32host#59, 2026-12-25). Launcher da LUNA depende só de `127.0.0.1:9021` + `:8099`. |
| kstuff (FSELF/FPKG) | 🟡 funciona, com instabilidade relatada | kstuff-ng declara 1.00–14.42 (14.00/14.10 mais testados). No 14.23 há relatos recentes de deadlock de mount (kstuff-ng#110, 2026-12-27) e freeze/crash pós-rest-mode (kstuff-ng-14.xx#43). Consequência prática: primeiro teste sem rest mode no meio, sem montar nada novo além da pasta da LUNA. |
| ShadowMountPlus | 🟡 exige versão certa | Upstream (branch 1.7, commit `34206a50…`) exige kstuff-lite v1.07+; scan inclui `/data/homebrew/`, registro por `sce_sys/param.json`, layout `PPSAxxxxx/eboot.bin + sce_sys/param.json`. Fork Fenix46 1.7beta11-14.23.2 (2026-12-25) adiciona offsets SceShellCore 14.00–14.42 — sinal de que builds antigos podem não registrar/montar direito em 14.xx. **Versão instalada no console do Miguel: ❓ registrar antes do teste.** |
| etaHEN | 🔴 sem rota 14.23 | Oficial 2.6b (teste) até 12.70; port não oficial "unified" 11.00–13.60 (sem 11.40). Issue etaHEN#98 "14.42 eta hen not showing" (2026-12-24). Logo: autostart via `/data/etaHEN/payloads/ps5-control-hub.elf` + marker `.auto_start` (bridge) não é caminho neste console; usar Autoloader/Prospero Manager só depois de provado manual. |
| PS5 Payload SDK / crt1.o | 🔴/🟡 **gate G0** | v0.50 cobre até 14.22; 14.23 na master desde 2026-11-27 (commit citado `dfcd88c5` ou mais novo). Release ZIP v0.50 (clang 22) crasha pré-`main()` no 14.23; fonte + clang-18 funciona (sdk#96, 2026-12-24; `__kernel_init` 2920 B quebrado × 3830 B ok — usar como sinal diagnóstico, não garantia). LUNA: fonte local tem `0x14230000`, mas build com LLVM 23 (investigação local), sem clang-18. **Não provado.** |
| Launcher `eboot.bin` (9.318 B) | 🟡 desenho são, sem prova 14.23 | Só libkernel, sem libc; lê `/app0/ps5-control-hub.elf`, envia ao elfldr, espera `:8099` por 20 s e notifica falha; bridge fecha o title via `sceSystemServiceKillApp`. Se o ELF morre pré-main, sobra tela preta até o botão PS — exatamente o sintoma das issues #10/#12. `MAX_ELF` 4 MiB > ELF atual 1.753.552 B: ok, com margem registrada. |
| ELF residente v3 | 🟡 testes de host verdes | `test-v3.log`: guided gates, HID 128 checks, simulação GTA hook etc. Nada disso prova startup no 14.23 (é pré-main o risco). Hashes v3: ELF seguro `090021af…`, launch-exp `d5854950…` (SHA256SUMS da entrega). |
| GTA title ID | ❓ do Miguel | Candidatos públicos: `PPSA38500` (rawaim/LPZ), `PPSA01547`, `PPSA29660` (save-garage). Só `PPSA38500` tem rawaim/framegen. Default da tela é `PPSA38500` — perigoso se o dele for outro: gate de confirmação explícita (`03-…`). |
| GTA versão | ❓ do Miguel | Rawaim: só 01.002.001; 01.003.001 não suportada (release v1.2.4, 2026-12-25, issue #11). LPZ: 01.002.001 testada, 01.002.002 relatada. Fora disso, LUNA degrada para stick (seguro), mas a promessa "1:1" não vale. |
| Raw aim (soldsawn) | 🟡 estreito + licença ambígua | Repo commit `f81c4a23…`, criado 2026-11-29; exige elfldr/etaHEN, DualSense físico OFF. Sem arquivo LICENSE (issue #13, 2026-12-28, pede permissão/licença) — o header local afirma GPL-3.0 sem lastro no repo. Uso pessoal: ok registrar; redistribuir pacote com esse código: resolver antes. Cave clash: port local já checa cave livre e degrada p/ detecção. |
| Framegen LPZ | 🔴 não integrar agora | GPL-3.0 (repo Lilpez/LPZ-Framegen, criado 2026-11-29; v2.0 em 2026-12-16). Base PS5 apenas (Pro não suportado), desenvolvido em fw 13.60, relatos até 13.40 — **nenhum relato 14.23 encontrado**. Exige kstuff+elfldr+Payload Manager, autoload antes do jogo, display 60 Hz. Lossless Scaling é pago e não vem incluído. |
| Display / HDR | ❓ | Só importa p/ framegen futuro (60 Hz). Para KBM manual, sem requisito novo. |
| USB teclado/mouse | ❓ modelo do mouse | v2+ amplia HID (boot → inventário/score → report descriptor). Sem promessa universal (Bluetooth direto, vendor sem descriptor, handshake proprietário fora). Modelo/conexão do mouse seguem pendentes do Miguel. |

## Gates (ordem obrigatória)

- **G0 — toolchain/crt (VM, antes do console):** provar que o `crt1.o` embutido não é
  da classe quebrada da sdk#96. Preferido: rebuild do crt com clang-18 a partir da
  fonte com `0x14230000` e relink; registrar hash novo. Alternativa fraca: documentar
  tamanho de `__kernel_init` e assumir o primeiro teste como diagnóstico. Sem G0, não
  chamar de "pronto", só de "candidato a teste".
- **G1 — inventário do console (somente leitura):** versões/hash de ShadowMountPlus,
  kstuff, elfldr/Prospero Manager; confirmar que não há outra cópia de `PPSA51258`
  em nenhum caminho de scan (duplicidade = conflito de registro, regra do próprio
  ShadowMountPlus); backup feito (`02-…`).
- **G2 — ELF solto antes da pasta:** provar startup do payload isolado do launcher
  (8099 abre, log nasce). Se falhar aqui, o problema é crt/SDK/fw, não pacote.
- **G3 — pasta/ícone:** registro pelo ShadowMountPlus, ícone abre, launcher entrega e
  é fechado pelo bridge, `/test` abre.
- **G4 — gates guiados:** teclado W/A/S/D/Enter/Esc, mouse X/Y + cliques, DualSense
  virtual ativo — só então desligar o físico e confirmar com Enter. (Já implementado;
  revisar que `launch_ok = prephysical_ok && physical_off_confirmed && title válido`.)
- **G5 — GTA manual:** abrir pelo menu com KBM; confirmar `current_title` lido pelo
  bridge = title escolhido; perfil/rawaim no estado esperado p/ a versão real.
- **G6 — launch-exp (opcional, depois):** primeiro title inofensivo, registrar `rc`,
  só então GTA. Nunca no Autoloader.
- **G7 — framegen (futuro, fora desta entrega):** só com title/versão provados
  `PPSA38500` 01.002.001/002, base PS5, e relato ou teste próprio em 14.23; payload
  separado e desligado por padrão.
