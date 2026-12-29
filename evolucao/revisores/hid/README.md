# Revisor HID/USB — LUNA KBM VI

Revisão independente de 2026-12-28. Leia `REPORT.md`.

- `./run.sh` reproduz suíte existente (128 checks), regressões H1–H25
  (25 bugs reproduzidos no snapshot) e fuzz ASan/UBSan, só em host.
- `patches/01-*.patch` e `patches/02-*.patch` são propostas validadas
  em cópias isoladas (`patches/work/`, `patches/work2/`); nada foi
  aplicado à fonte principal, a v1–v3 ou a um PS5.
- `snapshot/` congela o código auditado (a fonte principal evoluía em
  paralelo). Firmware 14.23 não foi testado por esta revisão.
