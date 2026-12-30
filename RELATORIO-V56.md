# LUNA KBM VI v56 — cave/state limpos (degrau 4 da escada)

KBM 0.74.0 · Title PPSA51258 · PKG pretendido Jogos 01.056.000.
Base v55 intacta (ELF v55 conferido antes e depois:
`c28a4fff51093d9b2ed300f34bc97d23a618cdd472e56a55f07e1e63d5341cf6`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. **PKG e GitHub aguardando ok do
Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, a v52/v53 provaram/coletaram o
degrau 1 (identidade do sistema), a v54 coletou o degrau 2 (AOB
1 hit), a v55 coletou o degrau 3 (contexto do site); a v56 ataca
o degrau 4 (cave/state zerados ou comprovadamente nossos).

## Gap real que a v56 fecha

O degrau 4 da escada v51 era alimentado por `v51in.cave_clean`,
hardcoded `-1`: mesmo no combo conhecido, onde o instalador do
hook já recusa cave/state estrangeiros, nenhuma coleta alimentava
a escada — o degrau nunca podia ser provado nem recusado
honestamente. E há um limite que a v56 não finge: os RVAs da cave
(194 bytes) e do state (64 bytes, magic `RAW6`) só são conhecidos
para PPSA38500 v01.002.001. Em outro combo eles são só um probe
candidato: o que estiver lá é classificado e hasheado como
evidência, mas **nunca conta o degrau**, porque o próprio local
candidato não está provado para aquele combo.

## Melhoria real

- **Módulo puro `kbm_v56.*`** (sem alocação, host-testado):
  classifica cave e state em `zero`/`ours`/`foreign`/`corrupt`/
  `unknown`, com hashes FNV-1a-64 de domínio separado, contagem
  de bytes nonzero e índice do primeiro byte divergente da cave.
  State "nosso" exige magic exato + `enabled` em {0,1,2} + todos
  os floats finitos + `last_reset <= reset_req`; magic com campo
  insano é `corrupt`, nunca herda a nossa proveniência.
- **Veredito fail-closed**: o degrau 4 só conta
  (`rung4_may_count=1`, `cave_clean_for_ladder=1`) com
  proveniência provada do local candidato — site único da v54
  exatamente no `HOOK_RVA` conhecido em PPSA38500
  (`site_rva_match`, mesmo layout) ou nosso hook verificado vivo
  neste processo exato no momento da avaliação
  (`installed_by_us`) — **e** cave/state cada um zerado ou
  comprovadamente nosso, com o site concordando (nosso jump
  sobre cave zerada = `jump_without_cave`, conhecido-não).
  Cave estrangeira (outro patch, ex. VI-Patch "No clothing"),
  state estrangeiro/corrompido = conhecido-não (`0`) sob
  proveniência provada, inclusive sobrescrevendo a flag de hook
  instalado (corrida de sobrescrita). Probe candidato em combo
  novo = `candidate_unknown` (coleta classe/hash, escada segue
  `-1`). XO/ilegível, drift de identidade e falha do coletor
  seguem desconhecido (`-1`) com veredito nomeado — o leitor
  guardado nunca é apontado para XO/DEVICE para forçar. Única
  exceção: `installed_by_us` com cave ilegível ainda prova
  (`installed_ours_unreadable`), porque a escrita+read-back da
  instalação e a checagem de sobrescrita de 1 s são a prova.
- **Coletor no worker da v54** (bridge/gta6): ao fim da
  varredura AOB + contexto v55, na mesma thread, reusando a
  classificação vmmap + leitor guardado do scanner E×F
  (XO/DEVICE fora, identidade pid/title/base/CR3 revalidada
  antes e depois de cada leitura, proveniência `installed`
  reconferida fresca sob lock no fim da varredura), fora do
  caminho quente de input, nunca junto de captura E×F. Scan
  encerrado com degrau 4 indeciso no title do hook pode repetir
  dentro do teto existente (máx. 3 rodadas/pid, cooldown 10 s),
  para uma coleta anterior à instalação do hook não congelar
  `unknown` no pid; probe candidato em outro title não repete.
  Sem símbolo novo no payload (imports UND idênticos aos da v55;
  regressão LUNA-E04 não repetida). Log
  `v56 cave/state collect ...` por rodada.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v56` (veredito, degrau 4, proveniência, classes, RVAs,
  hashes) e alimenta a escada v51 — `cave_clean` só com prova
  deste title; estrangeiro provado alimenta conhecido-não,
  candidato/XO seguem `-1`. A tela `/test` ganha a linha
  **cave/state v56**. No host (sem console) segue
  `not_collected` honesto.

## Testes (VM)

- `tests/test_v56.c`: **25 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — clean_zero,
  ours/ours, ours/zero, zero/ours contando sob proveniência
  provada; jump sem cave, cave/state estrangeiros e state
  corrompido (enabled insano, NaN, last_reset adiantado) como
  conhecido-não; probe candidato perfeito ou estrangeiro nunca
  contando nem virando conhecido-não; XO/erro de leitura
  desconhecidos com nome; `installed_by_us` ilegível provando,
  cave estrangeira legível sobrescrevendo a flag e site
  original contradizendo a alegação; framing dos hashes.
- Suíte host completa + HTTP (`build_wsl.sh`, com asserts novos
  de `v35.v56`) verde, incluindo regressões v24–v55. Log em
  `logs/build-v56.log`. i18n parity PASS.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`,
  launcher pulado via `KBM_SKIP_LAUNCHER=1`): bridge 3.001.864
  bytes, SHA-256
  `d3395419865cd97ad71ddd40a219d121bbba519c9ecd007ce472f7183e0e3dfe`;
  diag 2.867.568 bytes, SHA-256
  `a5cee4fa203ce034d412a4c6f8159ab28612f3facb854fc07f0b9e85808097e1`.
  Imports UND do bridge idênticos aos da v55 (99 símbolos, diff
  vazio — sem import novo, regressão LUNA-E04 não repetida).
  Warnings do build são pré-existentes (unused
  function/variable), nenhum novo da v56.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.056.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v56/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v56) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **O degrau 4 ainda não foi coletado no console do Miguel.**
  Esperado no combo dele, com o hook instalado: `ours`
  (cave/state legíveis) ou `installed_ours_unreadable` (cave
  execute-only), ambos com `degrau4=provado` na linha v56. Se a
  coleta rodar antes do hook e o texto for XO, o veredito
  honesto é `xo_no_cave` e a rodada repete dentro do teto.
- **Degrau provado não pula a escada**: mesmo com
  `rung4_may_count=1`, a escada v51 só marca o degrau 4 em
  `steps_done` depois dos degraus 1–3 provados em sequência —
  hoje o degrau 3 segue sem contexto esperado congelado, então
  `steps_done_count` continua parando antes. A v56 alimenta a
  evidência real; não promove combo nenhum.
- **Combo novo continua sem prova de local**: probe candidato
  classifica/hash mas não conta; promover outro title/versão
  exige o site/cave/state daquele combo provados combo a combo.
- FNV-1a-64 não é criptográfico: os hashes valem combinados com
  proveniência + classes + identidade, nunca como prova isolada.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v56 (01.056.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo (varredura +
   contexto + cave/state rodam sozinhos em segundo plano,
   somente leitura).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v55. F10/F11: foto
   das linhas **escada de perfil v51**, **coletor de identidade
   v53**, **assinatura AOB v54**, **contexto do site v55** e
   **cave/state v56** (esperado `ours` ou
   `installed_ours_unreadable`, degrau4 provado).
4. Foto/vídeo do que não responder; rollback é o PKG v55.
