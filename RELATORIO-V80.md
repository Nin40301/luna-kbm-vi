# LUNA KBM VI v80 — qualidade PC consolidada (fecha a faixa v66–80)

Cópia `app-v79 → app-v80`, v79 intacta (ELF conferido
`b8fda324…` antes/depois). KBM **0.98.0**, PKG pretendido
**01.080.000 não gerado** e GitHub **não publicado** —
aguardando ok do Miguel. Não é a v100, não troca ícone,
nada escrito no PS5, coleta E×F intacta.

## Gap fechado
A faixa qualidade PC (v66–80) mediu cada coisa separada —
cadência do tick (v66), idade do movimento (v67),
despertar cedo (v68), DPI medido (v69), linearidade (v70),
anti-judder (v71–v73), tremor parado (v74), switches do
clique/mirar (v75/v77), roda (v76), sensor no flick (v78)
e tecla W (v79) — mas o resultado eram 14 linhas soltas na
tela do teste. Faltava a resposta única: está bom ou não,
qual é o pior item e qual é o próximo passo. Defeito
escondido embaixo de nove linhas limpas lia como "tudo
bem", e teste que nunca rodou não se distinguia de teste
limpo sem ler linha por linha.

## Melhoria real
- **Novo módulo puro `kbm_v80.*`** (sem alocação, host-
  testado): dobra os 10 testes julgados (tick, idade, DPI,
  aceleração, tremor, clique, roda, mirar, flick, W) num
  veredito só. Cada check é classificado
  limpo/alerta/defeito/inconclusivo/faltando pelo veredito
  do próprio módulo; faltando (nunca rodou, sessão
  recusada, aquecendo, veredito desconhecido) **nunca**
  conta como limpo.
- **DPI com portão**: DPI medido só é limpo se concordar
  com o informado que a câmera usa (|desvio| ≤10%); desvio
  grande é alerta nomeando aplicar o DPI medido, porque o
  cm/360 prometido é ficção até lá.
- **Veredito geral fail-closed**: `pc_quality_fault`
  (qualquer defeito; pior nomeado por impacto no jogo —
  mirar/clique/W primeiro), `pc_quality_warn`,
  `pc_quality_incomplete` (falta teste ou inconclusivo,
  nada ruim achado ainda), `pc_quality_ok` (10/10 limpos),
  `not_collected` sem provider (host).
- **Um único próximo passo** em português simples
  (`next_action_pt`): consertar o pior defeito, aplicar o
  DPI medido, repetir o inconclusivo, fazer o próximo
  teste guiado (DPI primeiro) ou só jogar.
- **Só leitura**: calculado no `kbm_api` a partir dos
  diagnósticos que já eram coletados — sem provider/
  callback novo no bridge, sem escrita no jogo, nada
  aplicado, nenhum filtro novo, mira crua 1:1 idêntica à
  v79. API `/api/prompt_icons_state` expõe `v35.v80`
  (contagens, estado por check, pior item, próximo passo);
  UI `/test` ganha a linha **qualidade PC v80** (embed
  regenerado). Wiring: tests/Makefile, overlay
  `apply_to_ghostcontrol.py`, changelog e roteiro.

## Testes/build (VM)
- `tests/test_v80.c`: **74 checks PASS** + ASan/UBSan PASS
  (classificação de cada veredito, portão de desvio do DPI
  nos dois sinais e na borda exata, defeito escondido sob
  nove limpos nomeado primeiro, prioridade mirar > roda >
  tick, alerta > incompleto, inconclusivo, recusado =
  faltando, console fresco = incompleto pedindo DPI, host
  = `not_collected`, entrada NULL segura).
- Suíte host completa + HTTP (asserts novos `v35.v80`) +
  patch via `build_wsl.sh` exit 0 (SDK em cache
  `app-v1/.sdk`, launcher pulado), regressões v24–v79
  verdes; i18n dentro da suíte PASS. Warnings: os mesmos
  16 pré-existentes.
- ELF bridge 3.503.800 bytes, SHA-256
  `fa24fc0a219c73e149a21824069dcf21d3d20d8ff49727ded91c6df8ff7c816d`;
  diag 3.368.736 bytes, SHA-256
  `ac076f3d51e2dec6148edbf9a7bc019a069609a55dc3e3af0b03b35904a9aa95`.
- Imports UND idênticos aos da v79 (99 símbolos, diff
  vazio, sem calloc/qsort — regressão LUNA-E04 não
  repetida). Base v79 intacta (hash conferido).
- Memória: ~370 MiB disponíveis antes do build, só
  sistema/runtime nos processos — nada encerrado.

## Entrega local (sem PKG)
- `entrega/v80/luna-kbm-vi-v80.zip` (ELF + relatório +
  roteiro + licenças/checklist + SHA256SUMS + log)
- `entrega/v80/luna-kbm-vi-v80.elf`
- `RELATORIO-V80.md` · `README-TESTE-MIGUEL.md`

## Limites honestos / próximo passo
Nenhum veredito consolidado visto no console ainda:
esperado `pc_quality_incomplete` na primeira abertura
(nomeando o teste de DPI como próximo passo) e
`pc_quality_ok` só depois dos 10 testes limpos — foto da
linha v80 é a prova. Ícone real segue bloqueado (sinal
E×F, assinatura/site do prompt, renderer provado;
`renderer_ready=0`). Faixa qualidade PC v66–80 fechada;
próxima faixa do roadmap: v81–99 plug-and-play,
diagnóstico 1 botão, acessibilidade, estabilidade 30min+.
Com o ok do Miguel: PKG Jogos 01.080.000 do mesmo staging
(payload = ELF v80) e GitHub sem binários; roteiro =
instalar, jogar ~1 min, foto da linha v80, fazer os
testes que ela pedir e foto das linhas v51/v53–v80 no
F10/F11 + JSON.
