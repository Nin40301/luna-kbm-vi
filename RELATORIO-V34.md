# LUNA KBM VI v34 — editor de bindings ao vivo por contexto + presets/backup/rollback

KBM 0.52.0 · PKG Jogos 01.034.000 · Title PPSA51258.
Base v33 intacta. Não é a v100 e não troca ícone ainda; coleta E×F e
gate de ícone intactos. Nada escrito no PS5.

## Gap real que a v34 fecha

As layers natação (7), paraquedas (8), barco (9) e mapa (10) existem
no perfil desde a v32, mas o editor web só listava
sempre/a pé/veículo/moto/passageiro/bicicleta/aéreo. Ou seja: 47 ações
(12 swim + 10 parachute + 12 boat + 13 map) não eram editáveis pela
interface. A v34 expõe todos os contextos.

## Melhoria real

- **Editor por contexto**: abas Atual/Todos/Sempre/A pé/Carro/Moto/
  Passageiro/Bicicleta/Aéreo/Barco/Natação/Paraquedas/Mapa, seguir o
  contexto do jogo ao vivo (troca de layer no GTA reflete no editor),
  busca por ação/tecla, ações herdadas visíveis (sempre + tabela de
  veículo em moto/barco), selo "alterada" vs factory e selo de
  conflito duro (mesma tecla na mesma layer; herança que sombreia não
  é conflito).
- **Presets transacionais** por contexto ou todos:
  - `pc`: restaura factory (só bindings, não mexe em sensibilidade).
  - `compact`: sem setas/numpad/Home nas ações centrais
    (celular ↑→N, D-pad J/K/L, pitch/roll aéreo em ; ' , .).
  - `mouse`: alternativas em MOUSE3–8 (interagir MOUSE4, veículo
    MOUSE5, recarregar MOUSE3, cover MOUSE8…).
  - `left`: canhoto, movimento IJKL, interagir O, veículo P, etc.
  Preset que geraria conflito é recusado sem tocar em nenhuma tecla.
  Contexto específico não altera silenciosamente ações globais
  (`both` só entra em "todos" ou contexto explícito "sempre");
  moto/barco incluem a tabela herdada de veículo.
- **Backup/rollback persistente por perfil**: snapshot das teclas no
  `config.ini` (`backup_key.*` + seq/motivo/preset), gravado no mesmo
  rename atômico da mutação. Snapshot automático antes de
  bind/capture/reset/import/preset; backup manual; rollback troca
  atual↔backup (segundo clique = redo). Preset inválido não apaga o
  backup anterior. Reset também é desfazível. Import só anexa
  rollback se id/ações/ordem forem idênticos (sem inventar por índice).
- **Persistência de movimento remapeado (P0 da auditoria)**: o repair
  resetava `move_*` para WASD a cada load/import (só preservava remap
  em migração one-shot), o que mataria o preset canhoto no restart.
  Agora remap deliberado (IJKL/ESDF) sobrevive sempre, com movimento
  vencendo botão foot/both na mesma tecla. Preset canhoto mantém
  Tab/MOUSE1/MOUSE2 (hardcodes de roda/ADS do engine).
- **Aplicação ao vivo sem fantasma**: `config_changed` cancela macro
  e solta tudo antes de trocar o mapping; capture recusada reporta
  `rejected` em vez de sucesso. Chords mostram `Ctrl+`/`Shift+` no
  editor e não capturam pela tecla física (só pela lista).
- **Robustez de config**: teto de save/load 32K→128K (backup dobra as
  linhas de tecla), `dirty` só limpa após escrita OK, seção
  backup-only não reescreve escalares/teclas factory.
- **API token-gated**: `/api/bindings_state|backup|rollback|preset`;
  state expõe `binding_editor` (preset/backup/contextos) e por ação
  `def_keys`/`changed`.

## Testes (VM)

- `tests/test_v34.c`: 56 checks — layers novas presentes, factory sem
  conflito, compact/mouse/left sem conflito, rollback+redo, PC só no
  mapa sem tocar a pé, preset inválido atômico, persistência INI de
  preset/backup e rollback após parse. ASan/UBSan limpo.
- Suíte host completa (`make -C tests test`) verde.
- HTTP: editor/presets/contexto/backup/rollback/redo/reset-undo e
  token recusando mutação sem token. i18n 9 idiomas × 221 chaves.
- Build PS5 completo; imports idênticos aos da v33 (99, sem
  calloc/qsort — a regressão do LUNA-E04 não volta).
- Staging validado, payload do staging idêntico ao ELF,
  LunaPkgTool validate/VerifyChecksums `Accepted=True`, roundtrip
  com payload idêntico, param `01.034.000` categoria Jogos.

## Artefatos

- PKG Jogos 01.034.000: 5.326.573 bytes,
  SHA-256 `44db704b5c90f5213fec2298c9d3d027ac7dc1219b202eb4a8c9c383f0c5f24b`.
- ELF KBM 0.52.0: 2.639.272 bytes,
  SHA-256 `97b4fb45a0b294b1daa9eced831aa773bd529b9159ed7810aa66ab029503649b`.

## O que só o PS5 prova

Editor seguindo o contexto no jogo, preset aplicado valendo na hora
sem reiniciar, rollback restaurando no console e persistência do
backup após reboot. Ícone real segue dependendo da coleta E×F.
