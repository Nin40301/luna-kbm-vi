#!/usr/bin/env python3
"""LUNA UI i18n parity/overflow guard.

The plug-and-play screen must ship complete dictionaries for every UI
language.  Long strings are allowed in instructions, but button/step labels
must stay short enough for TV/mobile layouts.
"""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
html = (ROOT / "web/test.html").read_text(encoding="utf-8")
m = re.search(r"const I18N=(\{.*?\});\nconst LANGS", html, re.S)
assert m, "I18N dictionary not found"
data = json.loads(m.group(1))
langs = ["pt", "en", "es", "ru", "fr", "de", "it", "ja", "zh"]
assert list(data) == langs, list(data)
base = set(data["pt"])
assert len(base) >= 140
for lang in langs:
    assert set(data[lang]) == base, (lang, base ^ set(data[lang]))
    for key, value in data[lang].items():
        assert isinstance(value, str) and value.strip(), (lang, key)
        assert "{key}" not in value or key == "press_key", (lang, key)
        assert "{n}" not in value or key in {"devices_connected", "physical_on"}, (lang, key)

short_keys = [
    "start", "language", "token_ok", "token_ro", "checklist", "keyboard",
    "mouse", "calculate", "apply_cal", "recover", "activate", "confirm_off",
    "launch", "reset", "export_diag", "settings", "step1", "step2", "step3",
    "step4", "step5", "step6", "sens", "ads", "y", "remap_vehicle",
    "remap_interact", "remap_jump", "remap_melee", "remap_cover", "remap_map",
    "remap_talk", "remap_reload",
    "theme", "theme_luna", "theme_blue", "theme_green", "theme_red", "theme_mono",
]
for lang in langs:
    for key in short_keys:
        # CJK glyphs are wider; use a conservative visual-length estimate.
        visual = sum(2 if ord(ch) > 0x2E7F else 1 for ch in data[lang][key])
        assert visual <= 42, (lang, key, data[lang][key], visual)

settings = (ROOT / "web/index.html").read_text(encoding="utf-8")
for lang in langs:
    assert f'"{lang}"' in settings, lang
for label in ["Português (BR)", "English", "Español", "Русский", "Français",
              "Deutsch", "Italiano", "日本語", "中文"]:
    assert label in settings, label
    assert label in html, label

print(f"PASS: i18n parity {len(langs)} languages x {len(base)} keys; short-label overflow guard")

for theme in ["luna", "blue", "green", "red", "mono"]:
    assert f'value="{theme}"' in html, theme
    assert f'data-theme="{theme}"' in settings or f'"{theme}"' in settings, theme
assert 'localStorage.getItem("luna-theme")' in html
assert 'localStorage.getItem("luna-theme")' in settings
assert '--accent:#a855f7' in html and '--accent2:#ec4899' in html
print("PASS: LUNA purple/pink default theme + accessible theme selector persistence")

# ---- v22 Parte C: /hud, diagnóstico HID, checklist, i18n moto/passageiro ----
# Novas chaves layer_moto/layer_passenger entram nos 9 idiomas (paridade
# acima já cobre); a seção v22 de /test e o /hud são PT-BR conscientes
# (nomes de settings são os do jogo, em inglês) — marcador explícito.
assert data["pt"]["layer_moto"] == "moto" and data["pt"]["layer_passenger"] == "passageiro"
assert data["pt"]["layer_bike"] == "bicicleta"  # moto != bicicleta
hud = (ROOT / "web/hud.html").read_text(encoding="utf-8")
for ctx in ["foot", "car", "moto", "bike", "air", "passenger", "ps_menu", "menu", "f7"]:
    assert f"{ctx}:" in hud or f'"{ctx}"' in hud, ctx
for needle in ["/api/hud_state", "Acelerar", "Frear", "Pedalar", "Passageiro",
               "MODO MANUAL", "Free Aim", "Aim Assist Strength", "Shooting Assist",
               "Drive-By Assist", "Linear", "Acceleration", "Deadzone",
               "Motion Blur", "Camera Shake", "aria-live", "prefers-reduced-motion"]:
    assert needle in hud, needle
assert "R2" not in hud and "L2" not in hud  # legenda sem rótulo de gatilho
assert "http://" not in hud and "https://" not in hud  # sem CDN/asset externo
assert "setTimeout(pollOnce" in hud and "AbortController" in hud  # poll sequencial
for needle in ['data-i18n-fallback="pt-BR"', 'href="/hud"', "25 cm/360", "800 DPI",
               "ADS 100%", "sem pedir DPI manual", "clip127", "bInterval",
               "max_packet", "req_len", "max_dx", "max_batch", "frame_hits",
               "camtime", "p50", "p95", "Free Aim", "Camera Shake",
               "W = Acelerar", "S = Frear", "MODO MANUAL ATIVO"]:
    assert needle in html, needle
embed = (ROOT / "tools/embed_web.py").read_text(encoding="utf-8")
assert "KBM_HUD_HTML" in embed and "hud.html" in embed
print("PASS: v22 Parte C /hud contextos+checklist+sem CDN, /test HID+PT-BR consciente, embed KBM_HUD_HTML")
