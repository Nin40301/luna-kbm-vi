# Checklist de publicação no GitHub — LUNA KBM VI

Miguel autorizou a criação do repositório completo e escolheu visibilidade
pública. Nome sugerido: `luna-kbm-vi`. Este checklist separa o push do
código-fonte dos gates adicionais para anunciar releases binárias.

## Antes de criar o repositório

- [x] Nome sugerido `luna-kbm-vi` e visibilidade pública escolhidos; falta apenas a URL/conta para o push.
- [ ] Confirmar commits exatos das bases: PS5-Control-Hub, Ghostcontrol,
      PS5 Payload SDK e launcher/boilerplate.
- [ ] Resolver licença/proveniência do raw aim herdado; sem LICENSE ou
      permissão verificável, não apresentar como GPL nem copiar código novo.
- [x] Revisar `LICENSE`, `NOTICE`, `CREDITS.md`,
      `THIRD_PARTY_LICENSES.md` e `launcher/THIRD_PARTY_NOTICES.md`.
- [x] Garantir que nenhum asset Rockstar/GTA, código LPZ, ferramenta Sony ou
      binário de terceiros entrou no repo.
- [x] Remover `.sdk`, `.deps`, `entrega`, builds, ELFs, PKGs, logs com dados
      pessoais, tokens, IPs privados e diagnósticos da árvore exportada.
- [x] Conferir `.gitignore`: `*.elf`, `*.pkg`, `pkg-staging/`, builds,
      `launcher/luna-kbm.payload`, caches e saídas de teste fora do Git.

## README público mínimo

- [ ] O que é, estado real e firmwares declarados vs testados.
- [ ] Instalação por PKG quando houver PKG validado; pasta/ELF só como
      desenvolvimento, sem chamar de caminho principal para usuário final.
- [ ] Pré-requisitos por boot: desbloqueio, elfldr 9021, kstuff FPKG-ready
      quando PKG, ShadowMountPlus/Prospero conforme rota.
- [ ] Fluxo plug-and-play em passos numerados e autoteste guiado.
- [ ] Compatibilidade honesta: firmware/modelo/title ID/versão GTA,
      comprovado/declarado/pendente; sem prometer “tudo”.
- [ ] Menu F11/Ctrl+Alt+M, hotkeys de sensibilidade/ADS/Y, remapeamento,
      idiomas e legenda de prompts.
- [ ] Framegen fora desta versão; nenhum código LPZ incluído.
- [ ] Segurança da porta 8099: LAN confiável, token, nunca internet.
- [ ] Reversão/desinstalação e backup de save/config.

## Release

- [ ] Tag e `contentVersion` coerentes; um único `.pkg` de teste quando a
      rota PKG estiver liberada, com SHA-256 e tamanho.
- [ ] Validar PKG estruturalmente: staging, manifesto, payload embutido
      byte a byte, `param.json`, `icon0.png`/`icon0.dds`, round-trip/extração
      e validador do builder.
- [ ] Anexar fonte correspondente ou oferta válida conforme GPL.
- [ ] Notas de release com testes na VM e, separadamente, prova no console.
- [ ] Não declarar “funciona no 14.23” antes de teste real registrado.
