# Diagnóstico v22 — ícones na TV (Exp0–Exp3), menor risco primeiro

Estado honesto: **ícone nativo dentro do jogo NÃO está provado** no PS5 do
Miguel (FW 14.23, GTA PPSA38500 v01.002.001). O que a v22 entrega sem risco é
a legenda dinâmica `/hud` (segunda tela/PiP) + diagnóstico HID em `/test`.
Os experimentos abaixo são o caminho para *provar* (ou matar) as trilhas
nativas, em ordem de risco crescente. Base: auditorias v21 04/06/07/08.

| Exp | O que prova | Risco | Escreve no PS5/jogo? | Arquivo |
|---|---|---|---|---|
| Exp0 | `/hud` em PiP/"Fixar ao lado" na TV com GTA aberto | ~zero | Não | `EXP0-PIP-HUD.md` |
| Exp1 | Toast do sistema com ícone (`iconUri`) aceito no 14.23 | ~zero | 1 notificação transitória | `EXP1-TOAST-ICONURI.md` |
| Exp2 | Renderer no SceShellUI desenha sobre jogo no 14.23 | Médio (crash da UI) | Payload residente até reboot | `EXP2-SCESHELLUI.md` |
| Exp3 | Sinal de prompt/contexto legível só-leitura no jogo | Baixo–médio (leitura) | Não (desenho + ferramenta host) | `EXP3-SONDA-SOMENTE-LEITURA.md` |

## Regras de todos os experimentos (fail-closed)

1. **Aprovação de Miguel por experimento**, antes de qualquer download,
   envio ou escrita no console. Mostrar antes: o que é, de onde veio,
   versão/hash, o que faz, como desliga e como reverte. Quem aplica no
   console é ele.
2. **Backup do save fora do console** (cópia verificada) + foto das settings
   do jogo antes do primeiro experimento da sessão.
3. **Offline** durante o experimento; nada em Autoloader; **um experimento
   por boot**; nenhum outro overlay no mesmo boot.
4. **Kill/reversão definidos antes de começar** (toggle, fechar jogo,
   reboot completo volta stock). Esconder ≠ descarregar.
5. **Foto/vídeo + hora de cada passo**; registrar stack exata (FW, elfldr,
   kstuff, Prospero Manager, versão do GTA).
6. **Stop conditions — parar na hora, sem empilhar payload:** crash/restart
   do ShellUI, freeze, tela preta, erro CE repetido, home instável antes de
   começar, pedido inesperado de salvar/carregar, qualquer dúvida sobre o
   save, ou Miguel querer parar. Falha registrada é resultado válido;
   não repetir no mesmo boot "para confirmar".
7. Sem material vazado/pirata, sem asset Rockstar, sem copiar código de
   licença incompatível (ex.: CC BY-NC-SA, sem licença). Arte: SVG próprios
   em `assets/icons-v22/` (GPL-3.0-or-later).

## Ferramenta host segura (sem PS5)

`tools/analyze_log.py` analisa logs já exportados (JSONL da detecção,
diagnóstico `/test`, `key=value`) **no PC**: transições de camada,
`frame_hits`/`camtime`, gaps p50/p95/max, clip127. Só leitura de arquivo
local, sem rede, sem tocar no console. `python3 tools/analyze_log.py
--self-test` roda a prova embutida.
