# LUNA KBM VI v49 — ponteiro absoluto vira mouse (HID amplo)

KBM 0.67.0 · PKG Jogos 01.049.000 · Title PPSA51258.
Base v48 intacta (PKG v48 conferido antes/depois:
`f75465cbef3572595536a1d1f7f886988d1964c8249742f071e07bbabf6a062b`).
Não é a v100 e não troca ícone ainda; coleta E×F e gate de ícone
intactos. Nada escrito no PS5. GitHub não publicado (aguardando
confirmação do Miguel).

Roadmap: v41–50 = HID amplo, layouts, arbitragem DualSense,
reconnect, UI TV. A v49 fecha a linha "Trackball/trackpad absoluto,
tablet: Não" da matriz da PESQUISA-HID-GENERICO-PS5-LUNA.md.

## Gap real que a v49 fecha

Até a v48 um eixo absoluto X/Y (página 0x01, usages 0x30/0x31, sem
flag relative, faixa lógica unsigned larga — trackball em modo
absoluto, trackpad, tablet/digitizer) era deliberadamente pulado
pelo decoder relativo: jogar posição num pipeline de delta giraria
a câmera sozinho. Correto, mas o device ficava morto como mouse:
botões/roda decodificavam, os eixos nunca moviam nada.

## Melhoria real

- **Módulo puro `kbm_v49.*`** (sem alocação, tempo injetado,
  host-testado), seguindo o padrão v41–v48. Estado por endpoint no
  sink ctx do bridge; diagnóstico publicado sob lock próprio.
- **Posição → delta com rebase seguro**: primeira amostra, silêncio
  >250 ms, soltar dedo/caneta (Tip Switch 0x0D/0x42 ou In Range
  0x0D/0x32 desligados) e salto de reposicionamento (>1/4 da faixa
  lógica num report só) recalibram a base **sem emitir movimento** —
  levantar e pousar em outro lugar nunca dá flick na câmera.
- **Delta normalizado pela faixa do descriptor**: uma varredura da
  faixa inteira = 2048 counts virtuais, com resto sub-count
  carregado entre reports (arrasto lento num tablet 0..32767 não
  quantiza para zero; resto com sinal consistente nos dois
  sentidos).
- **Relativo sempre vence**: mapa/report com eixo relativo X/Y fica
  com o pipeline existente (`relative_preferred`); o absoluto só
  preenche quando não há eixo relativo. Report só-absoluto (sem
  botões/roda) também decodifica, inclusive em interface
  compartilhada kb+mouse.
- **Posição fora da faixa lógica** é clampada e contada, nunca
  confiada. Eixo unsigned estreito (faixa <511) não é posição e
  continua fora. Veredito nomeado: `unknown_no_sample`,
  `absolute_active`, `first_sample_rebase`, `stale_rebase`,
  `jump_rebase`, `tip_released`, `relative_preferred`,
  `no_absolute_axes` — sem amostra, nada é inventado.
- **Diagnóstico API/UI `/test`**: `/api/test_state` (`hid.v49_*`) e
  `/api/prompt_icons_state` (`v35.v49`) expõem reports/deltas/
  rebases/saltos suprimidos/stale/soltar dedo/clampados/faixa/
  estado. UI `/test` ganha a linha **Ponteiro absoluto (v49)**.
  Log único quando um ponteiro absoluto é detectado
  (`v49 absolute pointer mouse (range …)`).

## Testes (VM)

- `tests/test_v49.c`: **32 checks PASS** (primeira amostra rebaseia,
  salto >1/4 suprimido, delta normalizado 1024/32767→64 counts,
  resto sub-count acumula nos dois sentidos, stale >250 ms
  rebaseia, clamp fora da faixa, report curto mantém base, tip
  release + pousar em outro lugar sem flick, relativo vence, eixo
  estreito recusado, reset de disconnect, diag sem estado) +
  ASan/UBSan PASS (`logs/test-v49-asan.log`).
- Suíte host completa (`build_wsl.sh`: host + HTTP + patch
  Ghostcontrol) verde, incluindo regressões v24–v48 e HTTP com
  asserts novos de `hid.v49_*` e `v35.v49`. Log em
  `logs/build-v49.log`. SDK usado:
  `~/.cache/ps5-kbm/launcher-deps/native/ps5-payload-sdk`.
- ELF bridge e diag compilados; imports UND idênticos aos da v48
  (bridge 99 símbolos, sem import novo — regressão LUNA-E04 da v25
  não repetida).
- Launcher: ELF v49 copiado para `launcher/luna-kbm.payload` e
  launcher rebuildado (`logs/build-launcher-v49.log`). Staging
  validado com payload byte a byte igual ao ELF novo, LunaPkgTool
  validate/VerifyChecksums `Accepted=True`, LaunchReady (package)
  e roundtrip/extract com payload idêntico ao ELF e `param.json`
  01.049.000 categoria Jogos (0).

## Artefatos

- PKG: `UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`, 5.588.973
  bytes, SHA-256
  `ab850173bf55b7a56c698756782d78f1a0e34c80e40b46cf1f0dcd47fa231830`.
- ELF: `luna-kbm-vi-v49.elf`, 2.908.576 bytes, SHA-256
  `e4041dcf1075e6cc8ee33e80db3c959c59f6f2b70354841cb7a615c2fc479a2b`.
- ZIP: `luna-kbm-vi-v49.zip` (hash em `SHA256SUMS.txt` da entrega).

## Limites honestos / só o PS5 prova

- **Nenhum trackball/trackpad/tablet real foi testado** — a
  conversão é provada em host com descriptor sintético. Sensação
  (2048 counts/varredura) pode precisar de ajuste com device real;
  a linha v49 mostra faixa e contadores para calibrar.
- Digitizer que só manda X/Y com a caneta encostada e sem Tip
  Switch depende do rebase por stale/salto; multi-touch (vários
  contatos com contact ID) usa só o primeiro par X/Y do report.
- Mouse comum relativo não muda em nada: o caminho v49 só entra
  quando não há eixo relativo no report.
- Instalação/abertura do PKG no stack do Miguel (kstuff FPKG
  pronto, `FPKG patch installed successfully`): só o console prova.
- Ícone real dentro do GTA segue bloqueado: falta sinal E×F
  coletado (cenas N→E→N→F→N→V→N→M, 2 boots), assinatura/site do
  prompt e renderer provado. Toggle ON/OFF e kill switch seguem
  fail-closed. Diagnóstico não é ícone real.
- Câmera fluida e compatibilidade multi-versão/firmware: prova
  combo a combo no console.

## Roteiro curto de teste (Miguel)

1. Instalar o PKG v49 (01.049.000) por cima; abrir a LUNA.
2. Sem mexer: WASD/E/F/M/R e mouse iguais à v48. F10/F11: foto da
   linha v49 (sem ponteiro absoluto: reports 0,
   `unknown_no_sample`).
3. Se tiver trackball/trackpad/tablet USB: plugar, arrastar e
   conferir a câmera seguindo sem flick ao levantar/pousar; foto
   da linha v49 (`absolute_active`, faixa, rebases).
4. Foto/vídeo do que não responder; rollback é o PKG v48.
