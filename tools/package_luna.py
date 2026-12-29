#!/usr/bin/env python3
"""Package a preserved LUNA KBM VI version under entrega/vN without deleting prior versions."""
import argparse, hashlib, shutil, subprocess, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT.parent / "src" / "PS5-Control-Hub"
SKIP_DIRS = {".git", ".sdk", ".sdk-launcher", "entrega", "out", "build", "dist", ".deps", "__pycache__", "LibProsperoPKG", "bin", "obj"}
SKIP_SUFFIXES = {".elf", ".o", ".a", ".so", ".prx", ".bin", ".zip", ".pyc", ".dll", ".pdb", ".pkg"}

def sha(p: Path) -> str:
    h = hashlib.sha256()
    with p.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()

def changed_sources(dest: Path):
    copied = []
    for p in ROOT.rglob("*"):
        if not p.is_file():
            continue
        rel = p.relative_to(ROOT)
        if any(part in SKIP_DIRS for part in rel.parts):
            continue
        if rel.parts and rel.parts[0] == "Ghostcontrol-PS5-USB-Controller-Patcher":
            continue
        if p.suffix in SKIP_SUFFIXES:
            continue
        base = BASE / rel
        same = base.is_file() and base.stat().st_size == p.stat().st_size and sha(base) == sha(p)
        if same:
            continue
        out = dest / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, out)
        copied.append(str(rel))
    return copied

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("version", help="v1, v2, v3...")
    ap.add_argument("--elf", required=True)
    ap.add_argument("--app", default=str(ROOT / "launcher/dist/PPSA51258"))
    ap.add_argument("--log", action="append", default=[])
    args = ap.parse_args()
    version = args.version
    out = ROOT / "entrega" / version
    out.mkdir(parents=True, exist_ok=True)
    elf_src = Path(args.elf)
    elf_name = f"luna-kbm-vi-{version}.elf"
    shutil.copy2(elf_src, out / elf_name)
    app_src = Path(args.app)
    app_dst = out / "PPSA51258"
    if app_dst.exists():
        shutil.rmtree(app_dst)
    shutil.copytree(app_src, app_dst)
    # App folder/PKG staging must contain exactly one resident payload copy.
    shutil.copy2(ROOT / "README-LUNA.md", out / "README.md")
    shutil.copy2(ROOT / "CHANGELOG-LUNA.md", out / "CHANGELOG.md")
    for name in ["NOTICE", "THIRD_PARTY_LICENSES.md", "GITHUB-PUBLICACAO-CHECKLIST.md"]:
        src = ROOT / name
        if src.is_file():
            shutil.copy2(src, out / name)
    pkg_dir = ROOT / "pkg-staging"
    dst = out / "pkg-staging"
    if pkg_dir.is_dir() and not dst.exists():
        shutil.copytree(pkg_dir, dst)
    logs = out / "logs"; logs.mkdir(exist_ok=True)
    for item in args.log:
        p = Path(item)
        if p.is_file():
            shutil.copy2(p, logs / p.name)
    fonte = out / "fonte"
    if fonte.exists():
        shutil.rmtree(fonte)
    changed = changed_sources(fonte)
    (out / "ARQUIVOS-ALTERADOS.txt").write_text("\n".join(changed) + "\n", encoding="utf-8")
    inventory = []
    for p in sorted(out.rglob("*")):
        if p.is_file() and p.name not in {"INVENTARIO.txt", "SHA256SUMS.txt"} and not p.name.endswith(".zip"):
            inventory.append(f"{p.relative_to(out)}\t{p.stat().st_size} bytes")
    (out / "INVENTARIO.txt").write_text(
        "LUNA KBM VI — Teclado & Mouse para GTA VI\n"
        f"Versão: {version}\n"
        "Não testado no console; build/testes na VM.\n\n" + "\n".join(inventory) + "\n",
        encoding="utf-8")
    zip_path = out / f"luna-kbm-vi-{version}.zip"
    if zip_path.exists():
        zip_path.unlink()
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for p in sorted(out.rglob("*")):
            if p.is_file() and p != zip_path and p.name != "SHA256SUMS.txt":
                z.write(p, p.relative_to(out))
    sums = []
    for p in sorted(out.rglob("*")):
        if p.is_file() and p.name != "SHA256SUMS.txt":
            sums.append(f"{sha(p)}  {p.relative_to(out)}")
    (out / "SHA256SUMS.txt").write_text("\n".join(sums) + "\n", encoding="utf-8")
    print(out)
    print(subprocess.run(["ls", "-lh", str(out / elf_name), str(zip_path)], text=True, capture_output=True).stdout)
    print(subprocess.run(["file", str(out / elf_name)], text=True, capture_output=True).stdout)

if __name__ == "__main__":
    main()
