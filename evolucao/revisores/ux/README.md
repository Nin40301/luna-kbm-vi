# Revisor UX — LUNA KBM VI (2026-12-28)

Revisão independente de UX/funções. Só arquivos nesta pasta; fonte principal
e v1–v3 intactas; nada escrito no PS5 (fw 14.23 não testado).

- `01-matriz-priorizada.md` — auditoria da v3, fontes primárias com URL/data,
  matriz P0/P1/P2/não-fazer.
- `02-spec-v4-v5-testavel.md` — critérios de aceite por item (host × console).
- `prototipo-calibracao.html` — protótipo TV PT-BR isolado (abrir no navegador).
- `calibracao.js` — lógica pura do protótipo.
- `test_calibracao.js` — `node test_calibracao.js` → 18 testes.

Resumo: v4 = PT-BR nos Ajustes, DPI+cm/360, anti-stuck+pânico, backup de
config validado, versão/rollback na tela. v5 = calibração guiada,
remapeamento visual TV, contexto visível, latência honesta, acessibilidade.
