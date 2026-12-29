# Exportação Git — LUNA KBM VI

Preparada em 2026-12-28 para revisão e colaboração pública. O nome
sugerido do repositório é **`luna-kbm-vi`** e a visibilidade escolhida é
**pública**. Esta árvore local ainda não foi publicada por esta tarefa e
nenhum remote foi configurado aqui.

## Estado honesto

- A v20 foi testada em um PS5 no firmware 14.23 e, nas palavras do
  testador, “não resolveu muita coisa”. Este repositório é para inspeção e
  correção, não uma release aprovada ou estável.
- O código corresponde à árvore pós-v20, filtrada para fonte e
  documentação.
- Nada foi escrito no PS5 nesta exportação.

## Incluído

- `src/`, `web/`, `data/` (perfis, templates, i18n e titledb MIT),
  `launcher/src/`, `launcher/sce_sys/`, `launcher/tools/` e
  `launcher/tooling/`.
- `tests/` somente com fontes/fixtures; binários e logs de teste fora.
- `tools/` e wrapper `tools-pkg/LunaPkgTool/` (somente fonte).
- `docs/evolucao/ESTUDO-GTA-V-V20.md` e
  `docs/evolucao/MATRIZ-CONFLITOS-V20.md`, além das pesquisas/relatórios.
- `README.md`, `CHANGELOG-LUNA.md`, `PROGRESSO.md`, `LICENSE`, `NOTICE`,
  `CREDITS.md`, `THIRD_PARTY_LICENSES.md` e checklist de publicação.
- Ícone/preview originais selecionados em `assets/` e `launcher/sce_sys/`.

## Excluído de propósito

- PKGs, ELFs, ZIPs, payloads, `.prx`, builds, `entrega/`, `pkg-staging/`,
  SDK local, caches, logs e binários de teste.
- `Ghostcontrol-PS5-USB-Controller-Patcher/` vendorizado e
  `tools-pkg/LibProsperoPKG/` vendorizado. As origens/licenças estão em
  `THIRD_PARTY_LICENSES.md`; o builder LibProsperoPKG pinado é dependência
  externa para reproduzir o PKG.
- Assets Rockstar/GTA, material vazado/pirata, código LPZ-Framegen e
  ferramentas Sony.
- Segredos: a varredura local não encontrou chave/token real; IPs privados
  e e-mails pessoais não foram encontrados na árvore exportada.

## Build/teste

- Payload: `./build_wsl.sh` (requer PS5 Payload SDK/toolchain compatível;
  o script gera `src/kbm_builtin_gen.*` e `src/kbm_webui_gen.h`, ignorados
  pelo Git).
- Testes host: ver `tests/Makefile` e scripts em `tests/`.
- Launcher/PKG: ver `launcher/Makefile`, `launcher/tools/` e
  `tools/validate_pkg_staging.py`. Reproduzir o PKG exige LibProsperoPKG
  externo pinado e .NET; nenhum binário de builder foi incluído.

## Push para o GitHub

1. Criar um repositório público vazio chamado `luna-kbm-vi`, sem README,
   `.gitignore` ou licença automáticos.
2. Na raiz desta árvore, conectar o remote usando a URL da conta:

   ```sh
   git remote add origin https://github.com/<usuario>/luna-kbm-vi.git
   git push -u origin main
   ```

   Para SSH, use `git@github.com:<usuario>/luna-kbm-vi.git`.
3. Antes de anunciar uma release binária, resolver os gates restantes de
   `GITHUB-PUBLICACAO-CHECKLIST.md`, especialmente commits exatos das bases,
   proveniência/licença do raw aim e fonte correspondente GPL.
