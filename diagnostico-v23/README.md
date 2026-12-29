# V23 — ícones de verdade, não legendas

Miguel exigiu troca real do prompt PlayStation pela tecla PC dentro do GTA VI.
A v23 codifica o cérebro fail-closed dessa troca e os assets originais; a
troca nativa só é liberada com evidência coletada no console.

## Ordem um-prompt-por-vez
1. triângulo → **F** entrar/sair do veículo
2. triângulo/L1/X contextual → **E** interagir/pegar item
3. X → **Espaço** pular
4. quadrado → **R** recarregar
5. L1 → **Tab** roda de armas
6. D-pad → **setas** navegar/índice do mapa

## Modos (`prompt_icons_mode`)
- 0 off
- 1 collect (default): coleta automática somente-leitura de title/versão/FW/sinal/assinatura
- 2 overlay: card keycap SceShellUI sobre o jogo, só após Exp2 provado
- 3 native: troca do glifo no jogo, só com title+versão+FW+backup+aprovação+kill+sinal+assinatura única

Estado ao vivo: `GET /api/prompt_icons_state` (mode, stage, ps_prompt, pc_key,
allowed, collect_only, reason, missing, missing_mask, card).
Assets originais clean-room: `assets/icons-v23/` (SVG+PNG 128/256, GPL-3.0-or-later).
Nada vazado/pirata, nenhum asset Rockstar/Sony, nenhum offset importado.
