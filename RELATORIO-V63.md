# LUNA KBM VI v63 — guarda de mudança de combo (sem reaproveitar prova)

KBM 0.81.0 · Title PPSA51258 · PKG pretendido Jogos 01.063.000.
Base v62 intacta (ELF v62 conferido antes e depois:
`3ca0acf3a4f17b0468739d858d93ae0d699b5cf5c42d33c89285ba4e903c73fa`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5 pelo agente. **PKG e GitHub
aguardando ok do Miguel** — não gerados/publicados nesta rodada.

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 tornou a escada executável, v52–v58 alimentaram os degraus
1–6, v59 montou o pacote de prova do degrau 7, a v60 coletou as
partes da chave de perfil, a v61 criou o registro de provas
congeladas e a v62 o teste de prontidão para congelar.

## Gap real que a v63 fecha

Faltava o guarda para o dia em que algo muda debaixo de um combo
provado: o GTA atualiza para outra versão, o firmware muda, outra
edição/title abre, a instalação muda para armazenamento externo ou
kstuff/elfldr trocam. Nada comparava o combo vivo com o combo sob o
qual a evidência foi coletada — prova velha podia ser lida em
silêncio como se ainda descrevesse o console na frente do jogador,
que é exatamente como um hook de outra versão quebra o jogo.

## Melhoria real

- **Módulo puro `kbm_v63.*`** (sem alocação, host-testado):
  compara dois snapshots do combo (referência = primeiro combo
  coletado neste boot, atual = combo vivo) em oito campos:
  firmware, title, versão do GTA, instalação, modelo, kstuff,
  elfldr e hash de contexto do site. Responde veredito,
  máscaras de mudança/desconhecido, direção upgrade/downgrade de
  firmware e versão do GTA, `changed_pt` nomeando cada mudança
  em português simples e `next_action_pt` com o único próximo
  passo. Linha nova no F10/F11: **guarda de combo v63**.
- **Prova só reaproveita no mesmo combo**: `proof_carryover_allowed`
  só é 1 com firmware+title+versão conhecidos dos dois lados e
  idênticos e nenhum outro campo conhecido mudado. Campo
  desconhecido de um lado é desconhecido — nunca "mudou" nem
  "igual" — e núcleo desconhecido bloqueia o reaproveitamento.
- **Mudança = só coleta, sem apagar a referência**: qualquer
  mudança conhecida vira `combo_changed_collect_only`; a
  referência não é substituída em silêncio (isso apagaria a
  evidência da mudança). Só um reconhecimento explícito adota o
  combo novo como referência — e mesmo assim a prova recomeça
  do zero. No runtime o reconhecimento ainda não tem UI, então
  combo mudado fica em só-coleta até ser provado de novo.
- **Mudança não é falha**: combo novo não é conhecido-não, é
  combo não provado ainda — a escada recomeça para ele, combo a
  combo, como o roadmap manda.
- **API/UI**: `/api/prompt_icons_state` expõe `v35.v63`
  (veredito, máscaras, reaproveitamento, só-coleta, direções,
  digest do combo atual, o que mudou e o próximo passo); tela
  `/test` ganha a linha **guarda de combo v63**. Sem símbolo
  novo no payload.

## Testes (VM)

- `tests/test_v63.c`: **45 checks PASS** + ASan/UBSan PASS
  (`detect_leaks=0`, `-fno-sanitize-recover=all`) — nada
  coletado, primeiro snapshot vira referência, mesmo combo
  reaproveita, GTA atualizado/rebaixado nomeado com direção,
  firmware/title/instalação/kstuff/contexto mudados bloqueiam,
  núcleo desconhecido bloqueia sem fingir mudança, campo
  não-núcleo desconhecido nomeado, versão ilegível sem direção
  chutada, reconhecimento adota referência sem reaproveitar
  prova, digest estável por combo.
- Suíte host completa + HTTP (asserts novos de `v35.v63`) +
  patch via `build_wsl.sh` (`KBM_SKIP_LAUNCHER=1`,
  `LLVM_CONFIG=/usr/bin/llvm-config-23`,
  `PS5_PAYLOAD_SDK=app-v1/.sdk` — o SDK em `/opt` sumiu num
  reinício do ambiente; a cópia em cache do workspace foi
  usada): exit 0, ver `logs/build-v63.log`.
- ELF bridge 3.182.416 bytes, SHA-256
  `f1738631dcd3b73fc6a3d6cbe785898b2231954d402696aa35e3525e9dd5afca`;
  diag 3.046.496 bytes, SHA-256
  `65508d1a1b9cabf588e0a87afa730f0df15e41697448d83f5350f863576c7811`.
  Imports UND idênticos aos da v62 (99 símbolos, diff vazio —
  sem import novo, sem `calloc`/`qsort`; regressão LUNA-E04 não
  repetida). Warnings do build são pré-existentes.

## Bloqueio do PKG/GitHub nesta rodada

O PKG 01.063.000 **não foi gerado** e o GitHub **não foi
publicado**: aguardando ok explícito do Miguel. ELF, relatório e
ZIP da entrega estão prontos em `entrega/v63/` (sem PKG); com o ok
dele, o PKG sai do mesmo staging das versões anteriores
(launcher + payload byte a byte = ELF v63) e o repo é atualizado
sem binários/segredos.

## Limites honestos / só o PS5 prova

- **Nenhuma mudança de combo foi observada no console ainda**:
  esperado no combo do Miguel, linha **guarda de combo v63** com
  `no_baseline` na primeira coleta do boot e `combo_same`
  depois, ou `not_collected` fora do GTA. A referência vive só
  neste boot (em memória); persistir entre boots é passo futuro.
- O guarda não libera escrita nenhuma: ele só impede ler prova
  velha como prova do combo novo.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v63 (01.063.000) por cima; abrir a LUNA.
2. Enter abre o GTA; esperar ~30 s dentro do jogo com a câmera
   rodando (coletas rodam sozinhas).
3. Sem mexer: WASD/E/F/M/R e mouse iguais à v62. F10/F11: foto
   das linhas v51, v53–v62 e **v63** (esperado `combo_same`
   após a primeira coleta) e exportar o JSON de
   `/api/prompt_icons_state` se der.
4. Foto/vídeo do que não responder; rollback é o PKG v62.
