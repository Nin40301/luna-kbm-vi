# LUNA KBM VI v39 — auditoria inversa ação→prompt

KBM 0.57.0 · PKG Jogos 01.039.000 · Title PPSA51258.
Base v38 intacta (PKG v38 conferido antes/depois:
`c059e613b7f4f0fafc51ef403bf9ae4fba38fde199126d06738b56122ce54001`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v39 fecha

A v35–v38 catalogam 82 prompts, mas ninguém provava que toda ação
do inventário v24/v31 (161 ações, 18 contextos) estava
classificada: catálogo pode parecer completo com ações inteiras
sem plano de prompt. "Nenhuma tecla faltando" só valia pelo lado
do catálogo.

## Melhoria real

- **Módulo puro `kbm_v39`** (sem alocação, host-testado): classifica
  cada uma das 161 ações exatamente uma vez — `prompt_planejado`
  64, `prompt_ambiguo` 26 (16 `ambiguous_button` + 10 triângulo
  sem sinal E×F), `sem_prompt_por_desenho` 56 (analógico 19,
  gatilho analógico 17, macro de roda/scroll 12, fora do jogo 8) e
  `faltando` 15 com motivo enumerado. **146/161 classificadas.**
  Classificação estrutural: toggle/kill/layout não mudam; o plano
  ao vivo segue os gates v35–v38 e `draw_allowed` segue exigindo
  renderer provado (**0**).
- **Suplemento v39 (10 prompts)** que a auditoria provou faltarem:
  botão discreto + ação viva no perfil + sem ambiguidade no
  contexto — leme aéreo □/○, atirar R1 (carro, passageiro, barco,
  paraquedas, aéreo segurar) e D-pad do mapa (esquerda planejada;
  cima/baixo dividem o D-pad com o zoom e recusam
  `ambiguous_button`). Resolvidos pela máquina v35/v38 (binding
  vivo + legenda do layout). Cobertura de prompts **69/92**
  planejados com toggle ON sem sinal E×F.
- **Gaps nomeados, sem prompt inventado**: navegação D-pad de
  menu/celular (8, sem ação no perfil para resolver a tecla),
  esquiva, recusar ligação ×2, navegação rápida, scan,
  inspecionar e pedalar forte da bicicleta (inventário diz L3,
  perfil diz CROSS+analógico — só o console decide). Também
  reportados os 26 prompts de catálogo sem ação no inventário v24
  (o catálogo cobre além do inventário; inventário incompleto
  nesses contextos, não gap de prompt).
- **Wiring real**: API `/api/prompt_icons_state` expõe `v35.v39`
  (resumo + suplemento + as 161 ações classificadas); UI `/test`
  mostra `cobertura ações 146/161 classificadas … faltando=15` com
  a lista dos gaps e o suplemento.

## Testes (VM)

- `tests/test_v39.c`: **2435 checks** — toda ação classificada
  exatamente uma vez e determinística, contagens batem com os
  catálogos v35+v38+suplemento, prompt nomeado existe no catálogo
  nomeado para a ação nomeada, triângulo nunca planejado sem E×F,
  gaps nomeados com motivo, suplemento sem overlap e com tecla
  real em todos os 6 layouts, ambíguo recusado mesmo com renderer
  provado, toggle/kill/layout não mudam a classificação estrutural.
  ASan/UBSan limpo.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch) verde;
  HTTP confirma `v39 classified=146/161 missing=15 coverage=69/92`.
- Build PS5 completo; imports idênticos aos da v38 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta). Staging
  validado com payload byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady, roundtrip
  com payload idêntico, param `01.039.000` categoria Jogos (0).

## Artefatos

- PKG Jogos 01.039.000: 5.392.145 bytes,
  SHA-256 `4a1fde8161665e5e599458a3b7ed03a64e2a44c33ac94ac6b6decd7ae29d9ce9`.
- ELF KBM 0.57.0: 2.725.120 bytes,
  SHA-256 `0f1337e1aceed1a645134477078d114f2ba7cf6208a08db3035320983bc9ae11`.

## O que só o PS5 prova

Auditoria/suplemento ao vivo no console (`146/161`, `faltando=15`,
`69/92`), o botão real do pedalar forte e dos gaps sem ação no
perfil, e, acima de tudo, a coleta E×F (PPSA38500 01.002.001,
build 930.087.019, FW 14.23) que destrava sinal+renderer para o
ícone real. Sem ela, triângulo e os ambíguos continuam recusando —
por desenho.
