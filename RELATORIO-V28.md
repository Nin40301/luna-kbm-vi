# Relatório v28 — LUNA KBM VI (coleta/sombra E×F estável)

KBM 0.46.0 · PKG Jogos 01.028.000 · Title PPSA51258.
Base: `app-v27` intacta (hashes conferidos antes/depois).
Roadmap: v28 = coletor abre estável + coleta completa viável;
v29 = sombra validada/assinatura; v30 = primeiro ícone real.
**Não é a v100 e não troca ícone dentro do GTA** — `renderer_ready=0`,
triângulo original permanece, nenhuma escrita no jogo pela coleta.

## O problema real que a v28 fecha

A coleta completa era estruturalmente inviável: ela exige **2 boots**
do console (≥20 E + ≥20 F + ≥10 negativos), mas a sessão vivia só
em RAM — fechar a LUNA ou reiniciar para o boot 2 apagava tudo.
Além disso, a API de ícones mostrava defaults fixos pré-console
mesmo com coleta em andamento, e cena errada só tinha reset total.

## O que foi implementado

### 1. Persistência + retomada automática (`src/kbm_v28.{c,h}`)
- Sessão E×F serializada (wizard, coverage, boot ids, vmmap,
  histórico, sombra e page hashes de todas as capturas guardadas)
  em `/data/ps5-control-hub/exf-session.bin`, escrita atômica
  (tmp+rename) após **cada captura aceita**.
- Retomada automática no primeiro uso: fechar a LUNA, reiniciar o
  console ou reinstalar o PKG não perde a coleta; a UI mostra
  "RETOMADA DO DISCO".
- Blob com magic/formato/checksum FNV e validação de caps
  (cena, páginas, histórico, strings seguras p/ JSON): blob
  corrompido é recusado inteiro, com motivo nomeado, sessão limpa.
- Só hashes/metadados — nenhum byte cru do jogo vai para o disco.
- Reset apaga o arquivo; undo também persiste.

### 2. Desfazer última captura
- Histórico das capturas aceitas (cena/boot/avançou wizard).
- Botão "Desfazer última (cena errada)" na UI + ação `undo` na API:
  remove os hashes guardados, decrementa a coverage, recalcula
  boots e pede a mesma cena de novo. Sem reset total.

### 3. Sombra só-log
- A cada captura aceita, a decisão de sombra é avaliada e contada
  (`would_show` E/F/keep, motivos, fonte). Sem tupla provada, a
  decisão honesta é keep/button_only — triângulo sozinho nunca
  decide E×F.
- Sombra **não desenha nada e não altera input** (declarado na API:
  `draws_nothing:1, alters_input:0`). É a base de contagem da v29.

### 4. API/UI reais
- `/api/prompt_icons_state` → `exf_collect` agora vem da sessão
  viva (coverage, cena do wizard, text_prot, resumed/persisted,
  histórico, contadores de sombra, proveniência
  `collecting_on_console`/`resumed_from_disk_collecting`), não mais
  de defaults fixos.
- Status/export do scanner ganham `resumed`, `persisted`,
  `persist_reason`, `history`, `undo_available` e bloco `shadow`.
- UI do wizard: botão desfazer, estado salva/retomada e contadores
  de sombra no progresso.

### 5. Segurança de abertura (lição E04)
- Nenhum import novo no payload: conjunto de símbolos indefinidos
  **idêntico ao da v27** (99=99, sem calloc/qsort). `fread`/`getenv`/
  `remove` foram evitados de propósito (open/read/close, unlink e
  caminho fixo já estavam no conjunto provado).

## Testado na VM
- `tests/test_v28.c` novo: 91 checks — rotação completa do wizard,
  serialize→reboot simulado→restore (coverage/capturas/hashes/
  histórico idênticos), boot 2 após retomada, blob corrompido
  recusado, undo (E decrementa, cena repedida, boot desfeito),
  sombra button_only=keep, resumo/progresso PT, JSON v28. PASS,
  inclusive ASan/UBSan.
- Suíte host completa (`make -C tests test`): PASS (v28–v24, exf,
  prompt, guided, hidcompat, luna, kbm, gta6_sim, usbfs, perfis).
- `test_http.py` PASS; `test_i18n.py` PASS (9 idiomas).
- Build completo `build_wsl.sh` (SDK `.sdk`): ELF 0.46.0
  `7769425661160288d99170c69f03472d290d7eb738f6fca9dca2d80095cc1db7`.
- Launcher rebuildado com o ELF novo (armadilha do payload velho
  conferida byte a byte), staging válido, LunaPkgTool
  `validate Accepted=True`, `VerifyChecksums Accepted=True`,
  extract roundtrip com payload idêntico ao ELF, param 01.028.000.
- PKG 5.195.317 bytes
  `38506dd9bff3376a5b0b9b8000676ac3f62903e8917207406ff950d2da7204ac`.
- v27 intacta: hashes conferidos antes/depois, sem mudança.
- Nada escrito no PS5 pelo agente; licenças mantidas.

## Só o PS5 prova
- Abertura estável (3 aberturas + 1 após reboot, sem tela preta/E04).
- Coleta completa nas cenas N→E→N→F→N→V→N→M nos 2 boots, com
  retomada real entre eles e export do JSON de hashes/candidatos.
- Se algum candidato sobreviver ao diferencial A-B-A, a v29 valida
  a sombra contra os rótulos; sem candidato, o resultado honesto é
  "sinal não separa neste build" e o plano muda — sem chute.
- Câmera/zoom da v27 seguem aguardando o log do console.
