# Análise larp-more-better para LUNA KBM VI v24

Data: 2026-12-29. Leitura de fontes públicas; nenhum build/assets do GTA baixado, nenhum código de terceiros executado.

## Fontes

- Repositório: https://github.com/larp-more-better/larp-more-better
- Commit lido: `8e9044a022072158ce0f7ff0b7ecd2151727cf10` (v0.9.1 — Hotfix)
- Release v0.9.0: https://github.com/larp-more-better/larp-more-better/releases/tag/v0.9.0
- Docs no repo: `README.md`, `docs/controls-and-input.md`, `CREDITS.md`
- Código lido: `crates/larp-hle/src/modules/gameinput/mouse.rs`, `crates/larp-hle/src/mousehook.rs`, `crates/larp-game/src/prompts.rs`, `apps/larp/src/run.rs`, `apps/larp/src/prompt_switch.rs`
- Comparação: `ANALISE-SUSPECT-TRUEKEYS-V24.md` (Suspect v3.0.1 + TrueKeys/FiveNine)

## O que é

Runtime Windows x64 de compatibilidade/tradução para títulos Xbox Series (GDK), em Rust. Não é mod de KBM isolado: é loader/HLE/GPU/shader/launcher que roda cópia própria do título no PC. README declara que não inclui arquivos proprietários/assets e que o usuário fornece o diretório legalmente possuído. Na v0.9, converte localmente para `larp.exe` nativo com `larp_runtime.dll`/`larp_hal.dll`.

Arquitetura relevante:
- `crates/larp-loader`: roda imagem x86-64 original do título dentro do processo.
- `crates/larp-hle`: implementação da superfície de API Xbox que o título importa; aqui vive GameInput/KBM/DualSense.
- `crates/larp-game`: específico do título, containers, identidades de build, patches e prompts.
- `crates/larp-gpu`, `larp-shader`, `larp-pipeline`, `larp-recomp`: tradução gráfica/shader/conversão/recompilação cirúrgica.
- `launcher/`: launcher desktop, settings e presets compartilhados com F10.

## Licença

- Repo: GPL-3.0; `CREDITS.md` diz base `larp-frontier` GPL-3.0-or-later e LICENSE GPL-3.0-or-later.
- Terceiros citados: libdeflate MIT, libopus BSD-3-Clause, RenoDX MIT; créditos DualSense/Vodka/etc.
- Conclusão: estudar arquitetura e recriar é legítimo. Copiar código só com GPL compatível, crédito, avisos e fonte correspondente. Offsets/RVAs/assinaturas da build Xbox 1.0.2.1 não transplantar para PS5 PPSA38500 v01.002.001.

## Input teclado/mouse: dois caminhos

### 1) KBM próprio do LMB = virtual-pad + câmera direta

Diferente do TrueKeys, o KBM embutido do LMB ainda finge controle na maior parte:
- `gameinput/mouse.rs`: Raw Input `WM_INPUT` em thread dedicada de alta prioridade, botões viram RT/LT/R3/LB/RB, scroll vira D-pad, WASD vira left stick, teclas viram botões Xbox. Constrói `PadState` virtual.
- Perfis Modern PC e Classic PC, bindings editáveis em `bindings.ini`/F10, export/import de settings, keyboard driving opcional, flight keys, stick-drag para minigames, partial trigger, ADS sensitivity, walk scale.
- Mixed input: KBM e controle juntos por padrão; com mixed off, controle tem prioridade até idle de 300 ms; captura/liberação de mouse com clique, F10, Alt+Tab e foco.
- Mapa: mouse solto dirige mapa (clique waypoint, drag pan, wheel zoom) ou modo wheel-only.

Lição: mesmo um runtime maduro mantém virtual-pad como base segura. O ganho de sensação vem da câmera direta e dos prompts, não de apagar o pad.

### 2) Detecção de mod nativo = um dono do input

O LMB detecta TrueKeys e JF PC Native Controls por DLL/marcadores (`truekeys.dll`, `native_input.dll`, `input_icons_truekeys.gfx`, loader deslocado) e, ao detectar, suprime o virtual-pad e a injeção de mouse próprios, sem tocar teclado do título nem pads físicos. Overrides `LARP_NATIVE_KBM_PASSTHROUGH` e `LARP_TRUEKEYS` forçam/desligam. Há janela limitada de detecção e logs claros.

Lição direta para LUNA: nunca dois donos. Se houver caminho action-native/inject ativo, o fallback DualSense virtual precisa calar nas ações cobertas; se cair, volta um dono só, com motivo visível.

## Mouse raw / câmera

`mousehook.rs` é a parte mais reaproveitável conceitualmente:
- Hook no consumidor que preenche deltas radianos de heading/pitch das câmeras de look.
- Soma movimento raw desde a última chamada × sensibilidade × zoom scale do próprio jogo. Sem stick, deadzone, smoothing ou aceleração no caminho direto.
- Só instala se prólogo/bytes da build suportada conferem; build errada = sem hook.
- Enquanto roda de armas/rádio aberta, menu/mapa ou câmera não pedida recentemente, mouse volta ao right stick. Live window de 350 ms evita descartar movimento em hitch.
- Anti-judder opcional com conservação exata: residual carry, reversão/flick emite 100% imediato, pan lento leve alpha, parar flush limpo. Modo raw/off disponível.
- Blend de duas câmeras e hold de “looked lately” para não snapar follow/auto-align.

Para LUNA v24: acumulador dx/dy atômico, drain no frame/look do jogo, sensibilidade em rad/count derivada de cm/360, ADS/Y/FOV separados, filtro padrão desligado ou conservativo com conservação, e indicador Mira 1:1 ativa/inativa com motivo. Não copiar RVA/prólogo Xbox.

## Prompts/ícones reais

`larp-game/prompts.rs` + hook:
- Título desenha prompt como ícone de um movie UI escolhido por número; LMB reconhece o movie pela estrutura, redesenha cada ícone como keycap da tecla ligada àquele controle e entrega o movie redesenhado ao título.
- Estilos: keycaps, PlayStation, Steam; auto troca ao vivo conforme dispositivo, ou fixo por `LARP_PROMPTS`.
- Keycap segue binding real e layout impresso do teclado; controle sem tecla nomeável mantém figura de controle.
- Hook usa offsets da build e só com identidade conferida; movie não reconhecido = recusa, sem escrever.

Diferença para TrueKeys: LMB redesenha o movie de ícones por controle de pad; TrueKeys serve biblioteca GFx própria e troca número do ícone pela tecla da ação naquele estado. Para LUNA, TrueKeys é mais próximo do ideal action-first; LMB prova o padrão seguro: reconhecer estrutura, redesenhar em memória, recusar se não bater, rollback por não instalar.

## Mapeamento DualSense→KBM e contextos

Docs mostram tradução pad→tecla, não ação nativa completa:
- Modern: WASD left stick, mouse right stick/câmera, LMB RT, RMB LT, Shift A/sprint, Espaço X/jump/handbrake, F Y/veículo, E D-pad direita/interagir, Tab LB/roda, Q RB/cover, scroll D-pad, Ctrl L3, Caps focus.
- Classic: aproxima efeito PC no scheme Default do jogo: Shift corre, Espaço pula, Ctrl agacha, F/E interage, Q cover, Tab loadout, veículo com G buzina/Q rádio/H farol/Espaço freio de mão, voo com WASD/numpad.
- Contextos especiais: keyboard driving W/S gas/brake e Shift/Ctrl lean; handbrake também responde prompt na tela; flight mouse opcional; stick-drag Mouse4/Mouse5 para minigames; prompted.rs segue prompt para tecla responder ação pedida.

Lição: perfil por efeito, não por símbolo. Mas E/F, Shift, Espaço e LMB/RMB mudam de sentido por contexto; LUNA precisa inventário por estado para não duplicar nem roubar WASD.

## Inject/hooks e diagnóstico

- Hooks só com build/bytes conferidos; settings F10/launcher compartilham `lmb.toml`; logs de input path, detecção de mod nativo, prompt style e direct camera.
- Bug bundle Ctrl+F12 com privacidade, ziplogs, export/import settings sem paths/segredos, Tracy opcional.
- Mods DLL/ASI nativos em `mods/`, com kill switch `LARP_NO_MODS=1`.

Para LUNA: diagnóstico exportável redigido, timeline curta de input/câmera, estado do dono do input, motivo de fallback, config backup/rollback e kill switch de inject.

## Aplicável ao PS5 14.23 / PPSA38500 v01.002.001

Aplicável como arquitetura:
1. Um dono do input com detecção/claim e supressão do caminho concorrente.
2. Câmera direta por deltas radianos no look input, gate por title/versão/assinatura, fallback analógico declarado.
3. Prompts reais por binding/estado, reconhecimento estrutural, recusa fail-closed, um prompt por vez.
4. Perfis Modern/Classic por efeito, editor ao vivo, export/import seguro.
5. Contextos: mapa com mouse, roda, veículo, voo, minigame stick-drag, prompt-following.
6. Diagnóstico com motivo, logs e rollback.

Não aplicável:
- Loader GDK, conversão PE, HLE Xbox, D3D12, WM_INPUT, DLL/ASI, RVAs/offsets Xbox 1.0.2.1, DualSense via HID Windows/SDL.
- Copiar código GPL sem cumprir GPL; transplantar assinaturas/endereços; usar build/assets do jogo.

## Comparação com Suspect/TrueKeys e plano v24

- Suspect é launcher/engine; TrueKeys é o KBM action-native. LMB é runtime completo com KBM virtual-pad próprio e compatibilidade para ceder ao TrueKeys/JF.
- TrueKeys continua melhor modelo de ação nativa e prompt por ação/estado.
- LMB é melhor modelo de coexistência: detectar dono, suprimir concorrente, câmera direta com gate de bytes, prompt movie redesenhado com recusa segura e settings/diagnóstico maduros.
- V24 LUNA: action-first onde provado; virtual-pad seguro onde não; câmera raw direta; ícones reais por binding; arbitragem KBM/DualSense/menu/ajustes; pressão/throttle/lean; editor por estado; gates title/versão/assinatura; desconhecido sem inject.
