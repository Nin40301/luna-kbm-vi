# Erro de instalação 0x80B21101 — registro leve, aguardando confirmação

Data: 2026-12-28 19:02–19:03 America/Sao_Paulo.

Miguel enviou foto do PS5 14.23 com `Install package failed: Package installation failed (0x80B21101)` ao tentar instalar a LUNA KBM VI v13 (`UP9000-PPSA51258_00-PS5KBMBRIDGE0000.pkg`). Logo depois disse: “Ah não, perdão, perdão, esquece que eu mandei pra você, tá? Consegui baixar aqui.”

Interpretação: ambígua. Pode ter conseguido baixar/instalar depois. **Não gerar v14 só por esse erro** sem confirmar falha persistente, se instalou e se abriu.

## Achado técnico registrado para investigação futura

- `param.json` da v13 declara app de mídia: `applicationCategoryType=65536`, `contentBadgeType=2`.
- O validator local registrou content type do contêiner `0x20`.
- Fonte pública de builder testado em hardware (BlackBearRevived/ps5-pkgkit) afirma: categoria 0 (game) usa content type `0x20`; categoria 65536 (app/mídia) usa `0x26`, e o verificador deve conferir que o tipo do contêiner casa com a categoria.
- LibProsperoPKG local sempre gera volume Application/content type `0x20` para esse modo e não expõe volume de mídia.
- Hipótese futura, se a falha persistir: alinhar param para Games (`applicationCategoryType=0`, `contentBadgeType=1`) ou gerar contêiner de mídia `0x26` com builder que suporte. Não aplicar sem confirmação do console.

## Dados que faltam

- Apareceu `FPKG patch installed successfully` antes de instalar?
- Nome/versão exata do ElKerninoStuff.
- Instalou depois da foto? Abriu a LUNA?
- Existe tile/pasta antiga `PPSA51258` competindo?
- Se falhar de novo: foto da mensagem do kstuff + foto do erro + etapa exata.

Estado: aguardando confirmação de Miguel. Nenhuma v14 gerada por este episódio. Nada escrito no PS5 pela VM.
