# LUNA KBM VI v38 — cobertura estendida de prompts combo/segurar

KBM 0.56.0 · PKG Jogos 01.038.000 · Title PPSA51258.
Base v37 intacta (PKG v37 conferido antes/depois:
`7f424f2f5cbf9c17fbc6353d69b085b167aec4247e7caf572d49c84a77ace681`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v38 fecha

A v35–v37 planejam keycap para 30 prompts. O perfil GTA tem ações
com prompt fora desse catálogo: segurar (parceiro/explosivos,
subopções, falar, personagem), combo (foco L3+R3, inventário
segurar L1+R1) e contextos inteiros (buzina/faróis/freio de
mão/rádio, bicicleta, trem de pouso, mergulho, paraquedas, barco,
passageiro, mapa, pausa). Um renderer alimentado só do catálogo
v35 manteria o ícone do PS em todos eles — "nenhuma tecla
faltando" não valia para prompts.

## Melhoria real

- **Módulo puro `kbm_v38`** (sem alocação, host-testado): catálogo
  estendido action-first de **52 prompts**, resolvidos pelo binding
  vivo (v35) + keycap com legenda do layout (v37). Gestos que a
  v36 não expressava: `combo` (foco L3+R3 = Caps em 6 contextos) e
  `hold_combo` (inventário = I), além de `hold` (15 prompts;
  parceiro G com `hold_ms=350` medido, os demais 0 = não medido,
  nunca inventado).
- **Auditoria de ambiguidade fail-closed**: 17 prompts dividem
  botão+contexto+gesto com outra ação (□ golpe × recarregar,
  D-pad baixo objetivo × D-pad cru, R3 arremesso × olhar pra trás,
  aceitar/voltar de menu × pular/agachar, porta-malas × rádio off,
  celular × suspensão, rádio anterior × ombro, zoom do mapa ×
  navegar, trocar arma × recarregar do passageiro) e recusam
  `ambiguous_button`, mantendo o prompt original até um sinal
  distinguir — mesma honestidade do triângulo sem E×F. Segurar ×
  toque no mesmo botão é distinguido pelo gesto (8 prompts) e
  planejado.
- **Cobertura total 82 prompts, 61 planejados** com toggle ON sem
  sinal E×F (26 do catálogo v35 + 35 estendidos), labels 52/52
  cabem em todos os 6 layouts. Gate herdado: toggle OFF/kill
  vencem (inclusive sobre a ambiguidade), conflito/sem tecla/
  reservada recusam; `draw_allowed` segue exigindo renderer
  provado (**0**).
- **Wiring real**: API `/api/prompt_icons_state` expõe `v35.v38`
  (resumo + prompts com gesto/ambiguidade/hold_ms/keycap/motivo);
  UI `/test` mostra `cobertura v38=61/82` e lista os estendidos
  com gesto.

## Testes (VM)

- `tests/test_v38.c`: **2006 checks** — catálogo único sem overlap
  com a v35, toda ação existe no perfil com tecla real, 35
  planejados/17 ambíguos recusados em todos os layouts, combo/
  hold_combo/hold_ms, ambíguo recusado mesmo com renderer provado,
  toggle/kill vencendo, legenda ABNT2 nos estendidos e remap do
  parceiro para a posição `;` mostrando **Ç**. ASan/UBSan limpo.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch) verde;
  HTTP confirma `v38 total=52 planned=35 coverage=61/82` com preset
  canhoto ativo (foco segue o binding: BACKSLASH, buzina O,
  parceiro H) e `ambiguous_button` no □ golpe.
- Build PS5 completo; imports idênticos aos da v37 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta). Staging
  validado com payload byte a byte igual ao ELF novo (payload do
  launcher substituído e revalidado), LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady, roundtrip
  com payload idêntico, param `01.038.000` categoria Jogos (0).

## Artefatos

- PKG Jogos 01.038.000: 5.392.145 bytes,
  SHA-256 `c059e613b7f4f0fafc51ef403bf9ae4fba38fde199126d06738b56122ce54001`.
- ELF KBM 0.56.0: 2.709.760 bytes,
  SHA-256 `35d77996cc6d2f324b5658e15aae5c61db8fceaad271a0479cc98252ea2f516c`.

## O que só o PS5 prova

Lista estendida seguindo preset/remap ao vivo no console
(`cobertura v38=61/82`, gestos combo/segurar) e, acima de tudo, a
coleta E×F (PPSA38500 01.002.001, build 930.087.019, FW 14.23)
que destrava sinal+renderer para o ícone real. Sem ela, triângulo
e os 17 ambíguos continuam recusando — por desenho.
