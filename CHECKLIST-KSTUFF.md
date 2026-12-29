# Checklist rápido — kstuff/FPKG/loader

- Nome/versão/arquivo exatos do kstuff carregado (foto da lista de payloads resolve). Em 14.23: ElKerninoStuff 0.1.x ou kstuff-ng v1.06 `kstuff-14xx.elf`. `kstuff.elf` da v1.06 é para ≤13.60; v1.05 e kstuff-lite não cobrem FPKG 14.xx.
- Um kstuff só por boot. Nunca empilhar variantes.
- Apareceu **`FPKG patch installed successfully`**? Foto da mensagem. Welcome sozinho não é prontidão. `FPKG patch installation failed. FPKG is disabled.` = patch não pronto, não é a LUNA.
- Ordem: exploit/loader → kstuff → esperar prontidão → ShadowMountPlus se necessário → Prospero Manager/app. Autoload com delay curto pode abrir antes do patch terminar.
- Versão/fork do ShadowMountPlus e se existe pasta/tile antigo `PPSA51258` competindo com o PKG.
- Prospero Manager mostra v1.2.2? Conferiu LUNA KBM VI / PPSA51258 / 01.021.000 antes de instalar?
- elfldr continua respondendo em 9021 depois do boot? Em stack tipo AniketosHEN, confirmar: kstuff pode vir desativado em 14.xx e o loader interno pode mudar/fechar a porta.
- Title ID e versão exata do GTA VI.
- Rest Mode em 14.23 é pendente nas fontes: primeiro teste sem depender de acordar com app/GTA aberto.

Risco: sem kstuff FPKG 14.xx pronto, o PKG pode instalar e não abrir. A validação na VM não prova abertura no 14.23. Pasta/ELF são plano B técnico para separar falha de PKG de falha de payload, não o caminho principal.
