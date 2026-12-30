# LUNA KBM VI v35 — resolver de prompt ciente do binding real

KBM 0.53.0 · PKG Jogos 01.035.000 · Title PPSA51258.
Base v34 intacta (PKG v34 conferido antes/depois:
`44db704b5c90f5213fec2298c9d3d027ac7dc1219b202eb4a8c9c383f0c5f24b`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

## Gap real que a v35 fecha

Até a v34 a decisão/card/sombra de prompt usava a tecla **factory**
da etapa (triângulo=F, interagir=E, pular=Espaço…). Depois do editor
de bindings da v34 (presets left/mouse/compact + remap manual), essa
tecla pode não ser a que o jogador precisa apertar: no preset
canhoto interagir é O e veículo é P, mas o prompt resolvido diria
E/F. Um keycap construído assim mentiria justamente para quem
remapeou.

## Melhoria real

- **Módulo puro `kbm_v35`** (sem alocação, host-testado): catálogo de
  30 prompts action-first por contexto — a pé (triângulo
  interagir/veículo, ✕ pular, □ recarregar, ○ agachar, R1 cobertura,
  L1 roda, D-pad celular/esquerda/baixo/direita, touchpad mapa),
  carro/bicicleta/aéreo/passageiro (roda/recarregar/interagir),
  natação (interagir/superfície/roda), paraquedas (abrir/soltar),
  barco (roda) e mapa (índice/waypoint/voltar/fechar).
- **Resolução contra o binding vivo**: tecla atual da ação naquele
  contexto (slot primário, senão alternativo; chord com prefixo
  `CTRL+`/`SHIFT+`), alternativa exposta (mouse: MOUSE4/MOUSE5),
  fonte `binding` vs `factory`, tecla factory para comparação,
  preset atual e se o prompt é do contexto ao vivo.
- **Fail-closed com motivo**: toggle OFF/kill switch vencem;
  triângulo sem sinal E×F provado recusa (`no_exf_signal` — botão
  sozinho não distingue interagir de entrar no veículo, mantém o
  prompt); ação ausente/duplicada, contexto divergente, sem tecla,
  tecla reservada (F6–F12/END), tecla sem nome e conflito duro na
  mesma layer (nomeando a outra ação) recusam. Sombreamento
  intencional entre layers (F veículo × F paraquedas) não é conflito.
- **`would_show_key` só quando mostrar é permitido** e sempre com a
  tecla real; `resolved_key` reporta a verdade mesmo recusado.
  `draw_allowed` exige `renderer_ready`, que segue **0**: nenhum
  ícone é trocado/fingido nesta versão.
- **Wiring real**: API `/api/prompt_icons_state` expõe
  `v35.prompts[]` completo + resumo; `pc_key` e `card.pc_key` da
  etapa legada seguem o binding (canhoto: etapa triângulo-F reporta
  P, não F); sombra E×F ganha `would_show_key`/`would_key_reason`
  resolvidos da tecla real (keep = vazio, honesto). UI `/test` lista
  os prompts com tecla/contexto/fonte/motivo ao vivo.

## Testes (VM)

- `tests/test_v35.c`: 105 checks — factory 30/30 resolvidos, left
  (O/P/U/;), mouse (alternativas MOUSE4/5), compact (N/L), remap
  manual só-mouse, chord Ctrl+E, sem tecla/reservada/desconhecida,
  conflito na layer vs sombreamento entre layers, sem sinal E×F,
  toggle OFF/kill vencendo, sombra would_show com tecla real,
  contexto atual/herança moto→veículo, ação ausente/duplicada.
  ASan/UBSan limpo.
- Suíte host completa (`make -C tests test`) verde; HTTP verde
  (preset left → API reporta O/P `binding`, `pc_key=P`; toggle ON →
  triângulo `no_exf_signal`, pular mostraria SPACE com
  `draw_allowed=0`; reset → E/F `factory`); i18n 9 idiomas × 221
  chaves.
- Build PS5 completo; imports idênticos aos da v34 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta).
- Staging validado, payload do staging idêntico ao ELF,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`, roundtrip
  com payload idêntico, param `01.035.000` categoria Jogos (0).

## Artefatos

- PKG Jogos 01.035.000: 5.326.573 bytes,
  SHA-256 `12c0c7b22497a7cdc9a538317647eb571c2432c620b88e0a4e2151d9224f8d9e`.
- ELF KBM 0.53.0: 2.652.128 bytes,
  SHA-256 `efbc57b57bd658bf40cd5a70897a919a85034455d638db83c9e2215783309ed0`.

## O que só o PS5 prova

Lista de prompts seguindo preset/remap ao vivo no console e, acima
de tudo, a coleta E×F (PPSA38500 01.002.001, build 930.087.019,
FW 14.23) que destrava sinal+renderer para o ícone real. Sem ela,
triângulo continua recusando — por desenho.
