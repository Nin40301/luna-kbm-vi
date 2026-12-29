# LUNA KBM VI — Revisão independente de UX/funções (matriz priorizada)

Revisor UX · 2026-12-28 · escopo: somente esta pasta (`evolucao/revisores/ux/`).
Nada foi alterado na fonte principal nem em v1–v3; nada foi escrito no PS5.
**PS5 fw 14.23 segue não testado** — tudo abaixo é proposta + protótipo local,
não validação em console.

Base auditada: `README-LUNA.md`, `CHANGELOG-LUNA.md` (v3), `web/test.html`
(PT-BR, teclado verde, mouse, gates, title selector, diagnóstico),
`web/index.html` (Ajustes ES/EN), `src/kbm_config.h`, `data/profiles/gta6.json`,
`docs/custom-profiles.md`.

---

## 1. O que a v3 já tem (não reinventar)

| Força atual | Evidência |
|---|---|
| Onboarding guiado 1 passo por vez, TV, PT-BR | `web/test.html` (`lang="pt-BR"`, instrução 34–68px, `aria-live`) |
| Tecla validada = verde **+ ✓** (não só cor) | `.key.valid:after{content:"✓"}` |
| Gates de segurança (só desliga DualSense físico no fim) | README-LUNA passo 7–8; CHANGELOG v1/v3 |
| Perfis por jogo + camadas foot/vehicle/bike/air/both | `kbm_config.h` (`layer`), `custom-profiles.md` |
| Sens/yratio/smooth/deadzone/curve/invert/ads_pct por perfil | `kbm_config.h:31,40-42` |
| Export/import de perfil JSON, restaurar fábrica | `custom-profiles.md`; `kbm_profile_export/reset` |
| Taxa de injeção Hz configurável + nota de latência | `web/index.html` `#hz` (60/120/250, auto 250) |
| Diagnóstico exportável sem gravar keystrokes | README-LUNA; `/api/test_state` em memória |
| Foco visível nos botões do /test | `:focus-visible` outline 5px |

## 2. Gaps reais encontrados na auditoria

1. **Idioma partido**: `/test` é PT-BR, mas Ajustes é `lang="es"` com i18n só
   ES/EN (`KBM_LANG_ES/EN`, sem PT em `kbm_config.h:17-19`; `data/i18n/` só tem
   `en.json`). O usuário brasileiro cai em espanhol justamente na tela de
   configurar sensibilidade/remapeamento. **É o gap mais visível.**
2. **Sensibilidade sem unidade**: existe slider `sens`, mas **nenhum campo de
   DPI** em `web/*.html`. Trocar de mouse (ou apertar o botão de DPI) muda a
   mira silenciosamente e o usuário culpa o app.
3. **Calibração é chute**: deadzone/curve/smooth são sliders crus, sem
   medição guiada (repouso, giro 360°) nem explicação do efeito.
4. **Remapeamento pouco visual**: Ajustes é lista/select (15px, pensado p/
   celular/PC), sem teclado desenhado, sem conflito nomeado antes de salvar,
   sem mostrar camada ativa (foot × vehicle) de forma óbvia na TV.
5. **Anti-stuck não é função de UX**: há watchdog de mouse silencioso e F8,
   mas não há "soltar tudo" (pânico), nem estado visível de tecla presa,
   nem regra declarada de quando libera.
6. **Latência sem orçamento**: a nota do Hz existe, mas `smooth_ms` não mostra
   seu custo em ms; usuário não vê o trade-off suavidade × atraso.
7. **Backup é só de perfil**: export/import existe, mas sem envelope
   versionado/checksum, sem backup da config inteira, sem "guardar o anterior
   e voltar" (rollback de config), sem diff antes de aplicar.
8. **Update/rollback do app é manual e externo**: README manda guardar ZIP/hash
   da versão que funcionou — correto, mas a tela não mostra versão atual,
   nem avisa "esta é experimental" além do gate de launch, nem guia a volta.
9. **Acessibilidade TV incompleta**: /test é grande, mas Ajustes é 15px;
   sem texto maior/contraste alto/reduzir movimento; `aria-*` quase ausente
   (1 ocorrência em cada HTML); sem `prefers-reduced-motion`.
10. **Contexto invisível durante o jogo**: camadas trocam sozinhas (vehicle
    detection/B/F7), mas o usuário não tem um "onde estou" consultável
    (perfil+camada+por quê) sem abrir Ajustes.

## 3. Referências públicas consultadas (fontes primárias)

Acessadas em 2026-12-28. "Sem data" = página sem data de publicação visível
no resultado; não inventar data.

| Fonte | URL | Data | O que aproveitar |
|---|---|---|---|
| XIM MATRIX — Aim Settings | https://guide.xim.tech/Aim-Settings/ | sem data | sens em **cm/360**, DPI declarado obrigatório, ADS herda de hip, "comece só pelo sens" |
| XIM MATRIX — Velocity Calibration | https://guide.xim.tech/Velocity-Calibration/ | sem data | calibração guiada de giro completo hip/ADS, recalibrar só se mudar setting do jogo |
| Steam Input — Concepts (Valve) | https://partner.steamgames.com/doc/features/steam_controller/concepts | sem data | **action sets** (contexto troca tudo) × **layers** (overlay pequeno); ação semântica, não botão cru |
| reWASD — Workspace (help oficial) | https://help.rewasd.com/interface/workspace.html | sem data | perfil=1 jogo, config dentro, imagem do dispositivo clicável, autodetect por processo |
| reWASD — remap mouse/keyboard | https://www.rewasd.com/blog/post/how-to-remap-mouse-buttons-with-rewasd | atualiz. ~132d antes da consulta | shift layers, unmap p/ não duplicar input, activators (single/long/double) |
| AntiMicroX (repo/README) | https://github.com/chillthrower/antimicrox/blob/HEAD/README.md | sem data | sets trocáveis, auto-profile por janela, perfis compartilháveis |
| Input Remapper (guia) | https://deepwiki.com/sezanzeb/input-remapper/3-user-guide | sem data | preset por dispositivo, **Record** (aperte a tecla p/ capturar), autoload, stop injection |
| JoyToKey — cursor moves (oficial) | https://joytokey.net/en/posts/cursor-automatically-moves/ | ~1886d antes da consulta | deadzone por dispositivo **e** por perfil; recalibrar centro antes de subir deadzone |
| Xbox Accessibility Guideline 107 | https://docs.xbox.com/build/game-principles/accessibility/xag-deep-dives/xag-107-input | atualiz. 2026-12-07 | remapear **ações**, hints atualizam c/ remapeamento, sens ±50% por controle analógico, inverter X/Y separados |
| Android TV — layouts | https://developer.android.com/training/tv/playback/compose/layouts | sem data | 10-foot UI, overscan 5% (48dp lados/27dp topo-base), texto claro em fundo escuro, chunks curtos |
| WCAG 2.2 (W3C) | https://www.w3.org/TR/WCAG22/ | Rec. 2023-10-05, ed. 2024-12-12 | contraste 4.5:1 texto / 3:1 UI, alvo ≥24px (44px AAA), foco visível e não obscurecido |

Nota de honestidade: XIM/reWASD são produtos comerciais de remapeamento;
aqui servem como referência de **UX de calibração**, não como recomendação
de uso nem cópia de código/asset. Nenhum código de terceiros foi copiado;
o protótipo desta pasta é original.

## 4. Matriz priorizada

Escala: Impacto (I), Esforço (E), Risco de quebrar o que funciona (R) — 1..5.
Prioridade = I alto, E/R baixos primeiro. **P0 = v4, P1 = v4 se sobrar / v5,
P2 = v5, ✕ = não fazer.**

| # | Função | Hoje | Proposta | I | E | R | Prior. |
|---|---|---|---|---|---|---|---|
| 1 | Idioma PT-BR nos Ajustes | só ES/EN | `KBM_LANG_PT`, strings PT, `lang` dinâmico; PT é padrão quando sistema=PT | 5 | 2 | 1 | **P0 v4** |
| 2 | DPI declarado + sens em cm/360 | slider cru | campo DPI + alvo cm/360 + sens calculado; guardar os dois no perfil | 5 | 3 | 2 | **P0 v4** |
| 3 | Anti-stuck visível + pânico | watchdog interno | tecla presa aparece; F9 solta tudo; libera só c/ evidência (ver spec) | 5 | 2 | 2 | **P0 v4** |
| 4 | Backup config inteira c/ validação | só perfil JSON | envelope schema+checksum, diff antes de aplicar, guarda anterior | 4 | 3 | 1 | **P0 v4** |
| 5 | Versão/rollback na tela | README manual | tela mostra versão+hash curto, "experimental" quando for, passo de volta | 4 | 2 | 1 | **P0 v4** |
| 6 | Calibração guiada deadzone | slider cru | medir repouso 3s → sugerir (p95+margem), aceitar/ajustar | 4 | 3 | 2 | P1 |
| 7 | Remapeamento visual TV | lista 15px | teclado desenhado clicável, camada em abas grandes, conflito nomeado | 5 | 4 | 2 | P1 (começar v4) |
| 8 | "Onde estou": perfil+camada+por quê | invisível | cartão de estado no /test e notificação ao trocar de camada | 4 | 2 | 1 | P1 |
| 9 | Orçamento de latência | nota solta | mostrar ms de poll+inject+smooth ao mexer nos sliders | 3 | 1 | 1 | P1 |
| 10 | Acessibilidade TV | /test grande só | texto maior, contraste alto, reduzir movimento, alvos ≥56px, aria | 4 | 2 | 1 | P1 |
| 11 | Onboarding pós-teste | para no launch | tour de 3 cartões: F8/F6/F9, camada vehicle, onde fica backup | 3 | 2 | 1 | P1 |
| 12 | Perfis de contexto nomeados | camadas fixas | presets "A pé / Carro / Moto / Menu" c/ sens próprio herdável (ADS herda hip) | 4 | 4 | 3 | P2 v5 |
| 13 | Activators (long/double/toggle) | toggle parcial | segurar≠tocar p/ correr/mirar; toggle acessível c/ estado visível | 3 | 4 | 3 | P2 v5 |
| 14 | Calibração giro 360° no jogo | — | assistente hip/ADS estilo velocity calibration, só após teste no console | 4 | 5 | 4 | P2 v5 |
| 15 | Compartilhar perfil (link/QR) | arquivo | export c/ nome+autor+versão do jogo; importar mostra origem | 2 | 3 | 2 | P2 v5 |
| 16 | Macros/turbo/rapid-fire | — | **não fazer**: risco p/ conta/jogo e fora do objetivo KBM limpo | — | — | 5 | ✕ |
| 17 | Auto-update silencioso | — | **não fazer**: homebrew se atualiza manual, c/ hash e rollback (item 5) | — | — | 5 | ✕ |
| 18 | Sens "IA"/automático sem mostrar | — | **não fazer**: calibração precisa ser explicável e reversível | — | — | 4 | ✕ |

## 5. Leitura por tema (o que os concorrentes ensinam)

- **Calibração/DPI** — XIM acerta ao exigir DPI e falar cm/360: é a única
  forma de a mira sobreviver a troca de mouse. Steam/JoyToKey ensinam
  calibrar centro/repouso **antes** de subir deadzone. LUNA já tem os
  parâmetros; falta a **medição guiada** e a unidade real.
- **Perfis de contexto** — Steam separa *set* (troca tudo: foot→vehicle) de
  *layer* (overlay: ADS). LUNA já tem camadas; falta o usuário **ver** em
  qual está e sens herdável por contexto sem duplicar perfil inteiro.
- **Remapeamento visual** — reWASD/AntiMicroX/Input Remapper convergem:
  imagem do dispositivo + "aperte a tecla para capturar" (Record) +
  conflito na hora. Lista de selects é o padrão mais fraco dos três.
- **Anti-stuck** — nenhum concorrente vende isso como função, mas todos têm
  "stop/unmap/panic" equivalente (Input Remapper: stop injection). Num
  payload que cria controle virtual, tecla presa = personagem andando
  sozinho; precisa ser função de primeira classe, com regra pública.
- **Latência** — honestidade > número bonito: mostrar só o que é
  configurável (poll/inject/smooth) e declarar o que fica fora (USB, jogo, TV).
- **Backup** — perfil exportável já existe; o salto é config inteira
  versionada, validada e com volta de 1 clique. Importar sem validar é
  como se perde o perfil que funcionava.
- **Onboarding** — /test já é bom; o buraco é **depois** do launch (atalhos,
  camadas, backup) e **antes** (o que preparar: DPI do mouse, title ID).
- **Acessibilidade TV** — WCAG 2.2 + Android TV: contraste, foco, alvo
  grande, overscan 5%, estado nunca só por cor. /test já acerta metade;
  Ajustes precisa da outra metade.
- **Idioma** — XAG 107 lembra que hint precisa acompanhar remapeamento;
  aqui o básico é a tela de ajuste falar a língua do dono (PT-BR).
- **Update/rollback** — em homebrew, confiança = versão visível + hash +
  volta manual guiada. Auto-update silencioso destrói isso.

## 6. Protótipo entregue nesta pasta

- `prototipo-calibracao.html` — tela TV PT-BR: cm/360+DPI+ADS, deadzone por
  amostras, remapeamento c/ conflito nomeado, anti-stuck c/ pânico,
  orçamento de latência, backup validado, toggles de acessibilidade.
- `calibracao.js` — lógica pura reutilizável (sem rede/PS5).
- `test_calibracao.js` — 18 testes locais (`node test_calibracao.js`).
- `02-spec-v4-v5-testavel.md` — critérios de aceite testáveis por item.

Limite declarado: a conversão cm/360→`sens` do protótipo é **relativa**
(a partir de um ponto conhecido do usuário), porque a escala absoluta do
`sens` da LUNA só pode ser confirmada jogando no console. Não ligar o
protótipo ao perfil real sem essa medição.
