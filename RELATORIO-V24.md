# Relatório v24 — LUNA KBM VI (correção da coleta de evidência)

KBM 0.42.0 · PKG Games 01.024.000 · Title PPSA51258.
Missão continua: ícones de verdade dentro do GTA (triângulo→F primeiro),
não legenda. **Esta versão NÃO troca ícone nenhum** — ela corrige a etapa
de evidência que a v23 prometeu e não entregava.

## O furo da v23 (confirmado no código)
`app-v23/src/kbm_api.c:752-758` — `kbm_api_prompt_icons_json()` só
preenchia `ev.title_id`; `game_version` ficava `""`, `firmware` ficava 0 e
`shellui_overlay_ok/toast_icon_ok/prompt_signal_ok/signature_unique/
backup_verified/user_approved/kill_switch_ready` eram hardcoded `-1`.
Nenhum outro caminho coletava: `g_rt.gta_version` nunca era escrito no
bridge, não há código de sinal de prompt, assinatura, overlay SceShellUI
(só `shellui_pad_disconnect_device`, que é desconectar controle) nem
iconUri. O README/RELATORIO da v23 afirmavam coleta automática de
title/versão/FW/sinal/assinatura — não existia. Miguel gastaria um teste
no console sem produzir a evidência prometida.

## O que a v24 coleta de verdade
- **Firmware real**: `g_rt.firmware_major/minor` (decodificado de
  `kernel_get_fw_version()` no bridge) → evidência `0x1423` + `"14.23"`.
- **Title real**: `g_rt.title`.
- **Versão por inferência provada**: `01.002.001` só quando title é
  PPSA38500 **e** o estado do hook do GTA é detect/blocked/attached/active
  — estados que `kbm_gta6.c` só alcança depois que os bytes no site do hook
  da câmera casam com os originais da v01.002.001 (ou com o nosso jump).
  Documentado como `version_source: "camera_code_match"`, **não** como
  leitura da string de versão do jogo. `unsupported` = não casou;
  `waiting/off` = ainda não provado; outra edição = sem inferência.
- Wiring puro e testável: `kbm_prompt_icons_collect()` +
  `kbm_prompt_icons_summary_pt()` em `src/kbm_prompt_icons.c`.
- **Superfície**: toast de texto (notify existente) uma vez por entrada no
  GTA quando a questão da versão se resolve (casou ou unsupported); linha
  "Evidência dos ícones reais (coleta)" na tela /test (F10/F11) lendo
  `/api/prompt_icons_state`; JSON do endpoint agora traz game_version,
  version_source, firmware, gta_state, collected{}, not_collected{},
  summary_pt. `g_rt.gta_version` passou a ser publicado pelo bridge.
- Log: linha `PROMPT-ICONS EVIDENCE ...` no log do bridge.

## O que continua faltando (não coletado, dito na tela)
Sinal do prompt E×F, assinatura única, overlay SceShellUI, ícone no toast
(iconUri), backup verificado, aprovação, kill switch — todos `-1`,
aparecem como "FALTA (nao coletado)" no toast/tela/JSON. Gate continua
fail-closed: `allowed=0`, collect-only, nada escrito no jogo pela coleta.

## Testado na VM
- Suíte host completa (`make -C tests test`): PASS (prompt_icons com casos
  novos de wiring, guided, hidcompat, luna, kbm, gta6_sim, usbfs, perfil).
- `tests/test_http.py`: PASS, com asserts novos do endpoint (firmware
  14.23/0x1423, versão não inventada, not_collected todos -1, summary).
- ASan/UBSan no test_prompt_icons: PASS. i18n parity: PASS.
- ELF bridge+diag compilados com o mesmo SDK (prospero-clang do
  ps5-payload-sdk em cache, LLVM 23): `ps5-control-hub-v0420.elf`
  sha256 `30f1e7f9...`.
- Launcher rebuildado (clang-23, USE_CCACHE=0), staging validado
  (`validate_pkg_staging.py` OK, payload byte a byte = ELF), PKG gerado
  com o LunaPkgTool/LibProsperoPKG já pinado, `validate` Accepted=True,
  extract roundtrip: payload idêntico ao ELF, param.json 01.024.000.
- PKG sha256 em `entrega/v24/SHA256SUMS.txt`.
- v14/v20/v21/v22/v23 intactas (hash do PKG v23 conferido, sem alteração).
- Memória antes do trabalho pesado: ~1,5 GiB disponíveis, só processos do
  sistema/apt em uso — nada encerrado (nada ocioso pesado para fechar).
- Finalização da entrega: suíte host (`make -C tests test`), `tests/test_http.py` e `tests/test_i18n.py` reexecutados e PASS; PKG conferido (Jogos, 01.024.000, PPSA51258, 4.932.916 bytes, sha256 `af61de5cd9f4d233876f5215cff497a41c4db9f5f805aa541abfee0d7ff8c6d0`); ZIP final `luna-kbm-vi-v24.zip` gerado na entrega; código publicado em github.com/Nin40301/luna-kbm-vi sem PKG/binários/segredos (commit e hash do ZIP confirmados no retorno da entrega). Nada escrito no PS5.

## Só o PS5 prova
- Toast de evidência aparecendo na primeira entrada no GTA com os valores
  reais do console do Miguel (title/versão/firmware/estado).
- Linha de evidência na tela F10/F11 dentro do jogo.
- Instalação/abertura do PKG 01.024.000 no stack dele (kstuff/
  ShadowMountPlus/Prospero 14.23).
- Se o estado vier `unsupported`, a inferência de versão não vale e a
  próxima etapa muda — por isso a foto importa.

## Atualização — auditoria do Claude + Etapa 1 (diagnóstico raw/zoom)
PDF: `LUNA_KBM_VI_v24_auditoria_e_plano_action-first.pdf` (Claude, 29/12).
Achados incorporados: raw pode cair calado p/ analógico; hook só em
camLookAroundHelper::Update; cave soma mouse DEPOIS de [rbx]*=[rbx+0x30]
(zoom/FOV é hipótese); E/F, R/V, T/RMB dividem botão virtual; ícones v23
só decidiam permissão; sem KBM nativo provado até 01.003.001 — ficar em
01.002.001 offline e recusar outra versão.
Implementado nesta rodada:
- Cave nova (194 bytes, tools/gta6/cave.s remontada e conferida): grava
  [rbx+0x30]/[rbx+0x34] em state+0x30 a cada hit, telemetria read-only.
  Mouse NÃO é multiplicado pelo zoom ainda. Cave antiga no mesmo processo
  = bloqueado pedindo reiniciar o jogo, nunca sobrescrever código vivo.
- Gta6Info/KbmCaveDiag/API: zoom_x_milli/zoom_y_milli/zoom_valid.
- Histórico raw-drop 64 eventos (kbm_v24): motivo, contexto, hook_age,
  camtime_age, zoom; log RAW-HISTORY + AIM-TRANSITION com zoom.
- Núcleo action-first puro kbm_v24: 112 ações/contextos, resolver de
  prompt por ação (triângulo ambíguo sem sinal E×F = recusa), árbitro de
  um dono, acumulador raw atômico sem deadzone/aceleração, gate fail-closed
  com rollback v23. Testes test_v24 + HTTP.
Gate 3 agentes: Gate1 e Gate2 REPROVARAM como entrega de ícones reais/
action-first e aprovaram só como etapa diagnóstica honesta. Ícone trocado
dentro do GTA continua NÃO provado; prova principal triângulo→F depende de
sinal E×F + assinatura coletados no console (Etapa 1/T1-T4 do Claude).
