# Revisão independente — lançamento / pacote / compatibilidade (LUNA KBM VI)

Data: 2026-12-28. Revisor independente (outra IA), escopo só lançamento, pacote e
compatibilidade. Nada foi escrito no PS5, nenhum binário de terceiros foi baixado,
executado ou clonado; framegen foi só pesquisa de compatibilidade/licença em páginas
públicas. Fonte principal e entregas v1–v3 não foram alteradas.

Alvo: PS5 fw **14.23** (elfldr/Prospero Manager + ShadowMountPlus), app pasta
`PPSA51258` + ELF residente, v3 segura manual (`KBM_ENABLE_LAUNCH_APP=0`) e variante
`luna-kbm-vi-v3-launch-exp.elf` (`=1`, `sceSystemServiceLaunchApp`). Title ID/versão do
GTA do Miguel: **desconhecidos**. Framegen: **não integrado**.

## Veredito

| Item | Veredito |
|---|---|
| v3 segura manual (pasta + ELF) | **GO condicionado** ao gate G0 (crt/toolchain) e ao plano de teste em etapas (`04-plano-teste-real.md`). É a única via de primeiro teste. |
| v3 launch-exp | **NO-GO como padrão / primeiro teste.** Só depois da v3 manual provada no console, e primeiro contra um title inofensivo, nunca estreando no GTA. |
| Framegen (LPZ) | **NO-GO integrar agora.** Sem relato em fw 14.23, só `PPSA38500` 01.002.001 (01.002.002 relatado), base PS5 apenas. Futuro: payload opcional separado, desligado. |
| etaHEN no 14.23 | **Não existe rota comprovada.** Oficial até 12.70; port não oficial até 13.60. O caminho `/data/etaHEN/payloads/` do bridge está morto neste alvo — não instruir o Miguel a usá-lo. |
| Raw aim 1:1 | Só `PPSA38500` **v01.002.001**. Outra versão/title = emulação de stick (degradação segura já prevista). Licença do rawaim upstream está ambígua (sem LICENSE) — risco só para redistribuição. |

## Achado nº 1 (bloqueante): crt1.o × clang no fw 14.23

O sintoma "ícone abre, tela preta, porta 8099 nunca abre, nenhum log" já foi relatado
no upstream em fw 14.40 (PS5-Control-Hub issue #12, 2026-12-28; issue #10, 2026-12-26) e
a causa raiz conhecida da classe é o `crt1.o` do PS5 Payload SDK: o ZIP de release
v0.50 (clang 22) crasha **antes do `main()`** no 14.23; `crt1.o` compilado da fonte com
**clang-18** funciona (sdk issue #96, 2026-12-24). SDK v0.50 nem cobre 14.23 (só até
14.22); suporte 14.23 entrou na master em 2026-11-27.

A favor da LUNA: o `.sdk` local foi compilado da fonte local, cujo `crt/kernel.c` tem
`case 0x14230000` (14.23) — offsets presentes. Contra: a investigação local registra
apenas LLVM/clang **23** na VM, sem clang-18; ou seja, o `crt1.o` embutido nos ELFs v1–v3
foi gerado por um compilador fora da combinação validada (clang-18), exatamente a
variável que a issue #96 mostra ser decisiva. **Não dá para declarar o ELF "pronto para
14.23" sem provar esse ponto.** Gate G0 em `04-plano-teste-real.md`: recompilar o crt
com clang-18 (ou provar equivalência) antes do primeiro teste no console; se não for
possível, o primeiro teste vira diagnóstico dessa hipótese, com expectativa explícita
de tela preta/sem 8099 e plano de saída pelo botão PS.

## Arquivos desta revisão

- `01-matriz-compatibilidade.md` — matriz por camada (fw, exploit, kstuff,
  ShadowMountPlus, etaHEN, SDK/crt, launcher, ELF, GTA, rawaim, framegen) + gates.
- `02-lancamento-e-pacote.md` — APIs de launch, riscos do `PPSA51258`, pacote,
  update/rollback/backup.
- `03-deteccao-title-versao.md` — como descobrir title/versão do GTA sem inventar
  offsets/APIs; escada de detecção somente-leitura.
- `04-plano-teste-real.md` — plano em etapas T0–T6 com critérios de abortar e
  evidências a capturar.
- `05-fontes.md` — fontes primárias com URL, commit/data quando a página expõe.
