# LUNA KBM VI v51 — escada de promoção multi-versão/firmware

KBM 0.69.0 · Title PPSA51258 · PKG pretendido Jogos 01.051.000.
Base v50 intacta (ELF v50 conferido:
`2bf03cbdd81d0fb3513ef55f444adad3d554e367eacb3c61a13d85d1e22e2f3e`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v51–65 = multi-versão/firmware combo a combo fail-closed.
A v51 abre a faixa tornando executável a escada de promoção que
até a v50 existia só em prosa
(`COMPATIBILIDADE-MATRIZ-ROADMAP-V25.md` §4).

## Gap real que a v51 fecha

Nada no código dizia em que degrau um combo title×versão×firmware
estava, qual evidência era a próxima, nem recusava evidência fora
de ordem: assinatura alegada antes de identidade vinda do sistema,
identidade inferida do próprio hook (`camera_code_match`, circular
para perfil novo) ou "mesmo código de outro title" podiam parecer
progresso. Promover perfil era decisão de leitura, não de código.

## Melhoria real

- **Módulo puro `kbm_v51.*`** (sem alocação, host-testado, padrão
  v41–v50): avaliador da escada de 7 degraus sequenciais —
  1 identidade do sistema, 2 AOB com exatamente 1 hit,
  3 bytes esperados+contexto, 4 cave/state limpos, 5 escrita
  provada no FW/instalação, 6 rollback ensaiado, 7 prova no
  console do combo exato.
- **Regras fail-closed**: degrau não pula (evidência além do buraco
  é `out_of_order`, não progresso); identidade
  `camera_code_match` nunca conta o degrau 1; AOB 0/≥2/não-único
  recusa; combo COMPAT/REFUSED com escada cheia vira só
  `candidate_for_promotion` — promoção nunca é automática em
  runtime, exige release de código com a linha nova na matriz;
  `write_may_be_gated=1` só no combo já CONHECIDO
  (PPSA38500 01.002.001 FW 14.23) com escada cheia e profile key
  completa, e o gate v31 continua decidindo a ativação.
- **Diagnóstico API/UI**: `/api/prompt_icons_state` expõe
  `v35.v51` (veredito, classe, degraus feitos/faltantes, próximo
  degrau nomeado, fora-de-ordem, coleta/escrita) e a tela `/test`
  ganha a linha **escada de perfil v51**. Com a evidência real de
  hoje (identidade circular/não coletada, assinatura não coletada)
  a escada para honestamente no degrau 1 — nada inventado.

## Testes (VM)

- `tests/test_v51.c`: **46 checks PASS** + ASan/UBSan PASS —
  nada coletado = `unknown_combo` degrau 1; combo do Miguel só com
  identidade = `known_collecting` próximo `aob_one_hit`; identidade
  circular com tudo alegado = 0 degraus + fora-de-ordem; AOB
  0/2/não-único recusa, 1 avança; evidência além do buraco não
  avança; escada cheia sem profile key completa não libera;
  escada cheia + key no combo conhecido = `known_proven`;
  COMPAT/REFUSED cheios = só candidato, nunca escreve; title
  desconhecido e FW não listado (14.30) nunca liberam.
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v50 e HTTP com
  asserts novos de `v35.v51`. Log em `logs/build-v51.log`.
- ELF bridge e diag compilados com o SDK em cache
  (`~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`):
  bridge 2.919.688 bytes, SHA-256
  `c9cf2f64de0ea27158c04059829523ac687e95cbaa8013d5f4500dfb9a0b1027`.
  Imports UND idênticos aos da v50 (99 símbolos, diff vazio — sem
  import novo, regressão LUNA-E04 da v25 não repetida).

## Bloqueio do PKG nesta rodada

O PKG 01.051.000 **não foi gerado**: a ferramenta de empacotamento
local (`tools-pkg/LunaPkgTool` + `LibProsperoPKG`) segue aguardando
confirmação explícita do Miguel e não foi executada. ELF, relatório
e ZIP da entrega estão prontos; com o ok dele, o PKG sai do mesmo
staging das versões anteriores (launcher + payload byte a byte =
ELF v51).

## Limites honestos / só o PS5 prova

- **Nenhum combo novo foi promovido** e nenhum degrau novo foi
  coletado no console: a v51 é a régua executável, não a prova.
  O próximo degrau real do combo do Miguel é identidade vinda do
  sistema (hoje a versão é inferida pelo match da câmera).
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel, após o PKG)

1. Instalar o PKG v51 (01.051.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R e mouse iguais à v50. F10/F11: foto da
   linha **escada de perfil v51** (esperado hoje: veredito de
   coleta, degraus 0/7, próximo `identity_system`).
3. Foto/vídeo do que não responder; rollback é o PKG v50.
