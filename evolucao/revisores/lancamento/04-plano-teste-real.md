# Plano de teste real — etapas, abortos e evidências

Regras gerais: uma variável por vez; nada no Autoloader até T5 aprovado; DualSense
físico ligado até o gate mandar desligar; sem rest mode durante a sessão de teste
(relatos 14.23 de crash pós-resume); LAN confiável, 8099 nunca exposta; cada etapa só
começa com a anterior aprovada e registrada. Qualquer escrita no console só com o
Miguel autorizando e confirmando o destino antes (regra dele para o PS5).

## T0 — Pré-voo na VM (sem console)

- Gate G0: rebuild do crt com clang-18 (fonte com `0x14230000`) ou decisão explícita
  de testar como diagnóstico. Registrar: commit/origem do SDK, versão do clang,
  hashes finais dos ELFs, `contentVersion` da pasta.
- Conferir pacote: layout `PPSA51258/{eboot.bin, ps5-control-hub.elf, sce_module/libc.prx, sce_sys/{param.json,icon0.png}}`,
  hashes = `SHA256SUMS.txt`, launch-exp **fora** da pasta.
- **Abortar se:** hash diverge, G0 sem decisão registrada.

## T1 — Inventário e backup no console (somente leitura + backup)

- Anotar fw, ShadowMountPlus (versão), kstuff, elfldr/Prospero Manager; procurar
  cópias existentes de `PPSA51258` em todos os caminhos de scan; title/versão do GTA
  pela escada de `03-…` (passo 1); modelo de teclado/mouse.
- Backup completo de `02-…` §4.
- **Abortar se:** já existe Hub rodando de outra cópia, backup incompleto, ou
  ShadowMountPlus em versão sem suporte 14.xx conhecido (resolver isso antes, não
  junto).

## T2 — ELF solto (isola payload de pacote)

- GTA fechado, bridge antigo parado. Enviar só `luna-kbm-vi-v3.elf` (seguro) ao
  elfldr pelo método já usado pelo Miguel.
- Esperado: notificação, `:8099/test` abre, `/data/ghostpad/gc_status.log` nasce,
  `/api/test_state` responde com `launch_auto_enabled=0`.
- **Se nada abrir em ~20 s:** é a assinatura sdk#96/Hub#12 (morte pré-main). Não
  insistir com a pasta nem com launch-exp; voltar ao G0. Registrar foto/log.
- **Abortar se:** console congela, log mostra crash repetido, ou 8099 abre mas de um
  bridge antigo (conferir versão/estado).

## T3 — Pasta/ícone via ShadowMountPlus

- Copiar `PPSA51258` para `/data/homebrew/PPSA51258/` (destino confirmado em voz
  alta/print), uma cópia só; reiniciar ShadowMountPlus/console; conferir ícone na
  área Mídia, nome "LUNA KBM VI" e versão na biblioteca.
- Abrir pelo ícone: notificação "iniciado", launcher fecha sozinho, `/test` abre.
  Repetir abrindo de novo com bridge já rodando (não pode duplicar).
- **Abortar se:** ícone não registra (ver `/data/shadowmount/debug.log`), tela preta
  >20 s sem notificação de falha (sair pelo botão PS), ou dois bridges sobem.

## T4 — Gates guiados (sem GTA)

- Seguir `/test`: W/A/S/D/Enter/Esc verdes, mouse X/Y + cliques, DualSense virtual
  ativo; F8/F6/F11 respondem; só então desligar o físico e confirmar com Enter.
- Selecionar o title **confirmado** do GTA (não o default cego).
- Evidência: foto da tela verde + JSON de `/api/test_state` + trecho do
  `gc_status.log`.
- **Abortar se:** mouse silencioso sem recuperação pelo F8 (capturar diagnóstico
  exportável e modelo do mouse — é o dado que falta), ou virtual não ativa.

## T5 — GTA manual (ainda sem launch automático)

- Abrir o GTA pelo menu com KBM (WASD/setas, Z/X Mídia/Jogos, Enter). Confirmar
  `current_title` = title selecionado; estado do rawaim coerente com a versão real
  (`ACTIVE` só em PPSA38500 01.002.001; senão stick/`UNSUPPORTED` sem escrita).
- Jogar 10–15 min: a pé, veículo, menu/mapa, pausa; F6 devolve o físico; F12 encerra
  limpo (hook desfeito) com o jogo ainda aberto e depois fechado.
- **Abortar se:** jogo fecha/crasha ao anexar, câmera gira sozinha, ou F12 não
  restaura. Capturar log antes de rebootar.

## T6 — Launch-exp (opcional, outro dia/boot)

- Pré: T2–T5 aprovados em 2 boots frios; backup refeito.
- Trocar só o ELF solto pelo `luna-kbm-vi-v3-launch-exp.elf` (nunca dentro da pasta
  neste estágio), refazer T4 e lançar primeiro um **title inofensivo** instalado;
  registrar `rc` cru, tempo até `current_title` mudar, e comportamento da tela.
- Só com isso limpo, repetir mirando o GTA. Se `rc=0` com jogo abrindo, corrigir a
  semântica antes de qualquer promoção a padrão (`02-…` §1).
- **Abortar se:** rc de erro, title errado abre, foco preso, ou fallback manual
  inalcançável.

## T7 — Soak e só então Autoloader

- 2–3 sessões normais sem incidente; testar reboot frio completo (exploit →
  payloads → ícone) antes de cogitar Autoloader; rest mode por último e isolado.
- Framegen continua fora; qualquer teste dele é projeto separado (G7), com
  title/versão provados e payload próprio desligado por padrão.

## Evidência mínima por etapa

Data/hora, fw, versões (ShadowMountPlus/kstuff/elfldr), hash do ELF testado, foto da
tela, `/api/test_state`, `gc_status.log`, e uma frase de veredito (passou/falhou/
abortou + motivo). Sem isso, "funcionou" não vira fato para a próxima versão.
