#!/usr/bin/env python3
"""LUNA KBM VI v22 — análise host de logs já exportados (Exp3, parte segura).

Só lê arquivo local (JSONL da detecção, diagnóstico /test em JSON, ou
linhas key=value). Sem rede, sem PS5, sem escrita: imprime resumo de
transições de camada, frame_hits/camtime, gaps p50/p95/max e clip127.
Uso:  python3 analyze_log.py LOG [LOG...]
      python3 analyze_log.py --self-test
"""
import json
import sys
from collections import Counter
from pathlib import Path


def records(text):
    text = text.strip()
    if not text:
        return []
    try:  # documento JSON inteiro (diagnóstico /test exportado)
        doc = json.loads(text)
        return [doc] if isinstance(doc, dict) else [d for d in doc if isinstance(d, dict)]
    except json.JSONDecodeError:
        pass
    out = []
    for line in text.splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            obj = json.loads(line)
            if isinstance(obj, dict):
                out.append(obj)
                continue
        except json.JSONDecodeError:
            pass
        kv = {}
        for tok in line.replace(",", " ").split():
            if "=" in tok:
                k, v = tok.split("=", 1)
                kv[k.strip()] = v.strip()
        if kv:
            out.append(kv)
    return out


def num(rec, *names):
    for src in (rec, rec.get("hid") or {}, rec.get("input") or {}):
        if isinstance(src, dict):
            for n in names:
                if src.get(n) not in (None, ""):
                    try:
                        return float(src[n])
                    except (TypeError, ValueError):
                        return None
    return None


def pct(values, q):
    if not values:
        return None
    vs = sorted(values)
    return vs[min(len(vs) - 1, int(q * len(vs)))]


def analyze(recs):
    layers = [str(r.get("layer") or r.get("layer_name") or "?") for r in recs]
    transitions = [(a, b) for a, b in zip(layers, layers[1:]) if a != b]
    gaps = [g for r in recs if (g := num(r, "gap_us", "gap")) is not None]
    fh = [v for r in recs if (v := num(r, "frame_hits", "cave_frame_hits")) is not None]
    ct = [v for r in recs if (v := num(r, "camtime_ms", "g_camtime_ms", "camtime")) is not None]
    clip = [v for r in recs if (v := num(r, "clip_127", "clip127", "clip_127_hits",
                                         "boot_clip_127_hits")) is not None]
    return {
        "records": len(recs),
        "layers": dict(Counter(layers)),
        "transitions": [f"{a}->{b}" for a, b in transitions],
        "gap_us": {"n": len(gaps), "p50": pct(gaps, 0.50), "p95": pct(gaps, 0.95),
                   "max": max(gaps) if gaps else None},
        "frame_hits_max": max(fh) if fh else None,
        "camtime_ms_max": max(ct) if ct else None,
        "clip127_max": max(clip) if clip else None,
    }


def main(argv):
    if argv == ["--self-test"]:
        sample = "\n".join([
            json.dumps({"layer": "foot", "frame_hits": 10, "camtime_ms": 100, "gap_us": 1000, "clip_127": 0}),
            json.dumps({"layer": "car", "frame_hits": 25, "camtime_ms": 250, "gap_us": 2000, "clip_127": 3}),
            "layer=passenger gap_us=9000 clip127=3",
        ])
        r = analyze(records(sample))
        assert r["records"] == 3, r
        assert r["transitions"] == ["foot->car", "car->passenger"], r
        assert r["gap_us"]["max"] == 9000 and r["clip127_max"] == 3, r
        assert r["frame_hits_max"] == 25 and r["camtime_ms_max"] == 250, r
        print("PASS analyze_log self-test:", json.dumps(r, ensure_ascii=False))
        return 0
    if not argv:
        print(__doc__.strip())
        return 2
    for name in argv:
        recs = records(Path(name).read_text(encoding="utf-8", errors="replace"))
        print(name, json.dumps(analyze(recs), ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
