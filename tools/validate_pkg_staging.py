#!/usr/bin/env python3
"""Validate LUNA PKG staging without building or touching a console.

Expected staging layout (single app, no duplicate payload):
  eboot.bin
  luna-kbm.payload          (resident ELF bytes; .payload avoids fPKG fake-sign)
  sce_module/libc.prx
  sce_sys/param.json
  sce_sys/icon0.png

This proves file structure/hashes only. It does not prove installation or
launch on PS5 firmware 14.23.
"""
import argparse
import hashlib
import json
import struct
import sys
from pathlib import Path

REQUIRED = [
    "eboot.bin",
    "luna-kbm.payload",
    "sce_module/libc.prx",
    "sce_sys/param.json",
    "sce_sys/icon0.png",
]
FORBIDDEN_SUFFIXES = {".elf", ".zip", ".ffpkg", ".pkg"}


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def png_size(path: Path):
    data = path.read_bytes()[:24]
    if len(data) < 24 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        return None
    return struct.unpack(">II", data[16:24])


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("staging", help="staging directory containing PPSA51258 app files")
    ap.add_argument("--payload", help="original resident ELF to compare byte-for-byte")
    ap.add_argument("--manifest", help="write JSON manifest to this path")
    args = ap.parse_args()

    root = Path(args.staging)
    errors = []
    files = []
    if not root.is_dir():
        print(f"ERRO: staging não existe: {root}")
        return 2

    present = sorted(p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file())
    for rel in REQUIRED:
        if rel not in present:
            errors.append(f"faltando {rel}")
    for rel in present:
        p = root / rel
        if p.suffix.lower() in FORBIDDEN_SUFFIXES:
            errors.append(f"arquivo proibido no staging PKG: {rel}")
        if rel.startswith("PPSA51258/"):
            errors.append(f"pasta aninhada extra: {rel}")
        files.append({"path": rel, "size": p.stat().st_size, "sha256": sha256(p)})

    payload = root / "luna-kbm.payload"
    if payload.is_file():
        magic = payload.read_bytes()[:4]
        if magic != b"\x7fELF":
            errors.append("luna-kbm.payload não começa com magic ELF; pode ter sido fake-signed")
        if args.payload:
            original = Path(args.payload)
            if not original.is_file():
                errors.append(f"payload original não encontrado: {original}")
            elif sha256(original) != sha256(payload):
                errors.append("luna-kbm.payload difere byte a byte do ELF original")

    param_path = root / "sce_sys/param.json"
    param = {}
    if param_path.is_file():
        try:
            param = json.loads(param_path.read_text(encoding="utf-8"))
        except Exception as exc:
            errors.append(f"param.json inválido: {exc}")
        if param.get("titleId") != "PPSA51258":
            errors.append(f"titleId inesperado: {param.get('titleId')!r}")
        if param.get("contentId") != "UP9000-PPSA51258_00-PS5KBMBRIDGE0000":
            errors.append(f"contentId inesperado: {param.get('contentId')!r}")
        import re
        if not re.fullmatch(r"01\.\d{3}\.000", str(param.get("contentVersion", ""))):
            errors.append(f"contentVersion 01.NNN.000 esperada, veio {param.get('contentVersion')!r}")
        # v14: a v13 em Mídia (65536/badge 2) instalou, mas o PS5 pediu
        # sessão PSN ao abrir. A LUNA deve ficar em Games, alinhada ao
        # content type 0x20 do contêiner, para abrir offline.
        if param.get("applicationCategoryType") != 0:
            errors.append(
                "applicationCategoryType deve ser 0 (Games) para abertura offline, "
                f"veio {param.get('applicationCategoryType')!r}"
            )
        if param.get("contentBadgeType") != 1:
            errors.append(
                f"contentBadgeType deve ser 1 (Games), veio {param.get('contentBadgeType')!r}"
            )
        intents = param.get("gameIntent", {}).get("permittedIntents", [])
        if not any(item.get("intentType") == "launchActivity" for item in intents if isinstance(item, dict)):
            errors.append("gameIntent.permittedIntents deve permitir launchActivity")
        locales = param.get("localizedParameters", {})
        for loc in ["pt-BR", "en-US", "es-419", "ru-RU", "fr-FR", "de-DE", "it-IT", "ja-JP", "zh-Hans"]:
            if locales.get(loc, {}).get("titleName") != "LUNA KBM VI":
                errors.append(f"localizedParameters sem título LUNA em {loc}")

    icon = root / "sce_sys/icon0.png"
    if icon.is_file() and png_size(icon) != (512, 512):
        errors.append(f"icon0.png deve ser PNG 512x512, veio {png_size(icon)}")

    manifest = {
        "app": "LUNA KBM VI",
        "title_id": param.get("titleId"),
        "content_id": param.get("contentId"),
        "content_version": param.get("contentVersion"),
        "files": files,
        "errors": errors,
        "note": "Structural staging validation only; not proof of PS5 14.23 install/launch.",
    }
    if args.manifest:
        Path(args.manifest).write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    for item in files:
        print(f"{item['sha256']}  {item['size']:>9}  {item['path']}")
    if errors:
        print("FALHOU validação estrutural do staging PKG:")
        for error in errors:
            print(f"- {error}")
        return 1
    print("OK: staging PKG estrutural válido (instalação/abertura no PS5 ainda não provadas)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
