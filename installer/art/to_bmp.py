#!/usr/bin/env python3
"""Copia el arte generado por render.mjs a su lugar: fondos del instalador de Mac, imágenes BMP
del asistente de Windows, el ícono .ico del instalador de Windows y el ícono de la app.

Uso: python3 installer/art/to_bmp.py [inhale|exhale|hum]   (o PRODUCT=...; sin nada, INHALE)"""
import os, shutil, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))

# out: dónde dejó render.mjs las imágenes · assets: fondos de Mac · win: imágenes e ícono de Inno Setup
PRODUCTS = {
    "inhale": {"out": os.path.join(HERE, "out"),
               "assets": os.path.join(ROOT, "installer", "assets"),
               "win": os.path.join(ROOT, "installer", "windows"),
               "ico": "inhale.ico",
               "icon": os.path.join(ROOT, "Resources", "icon.png")},
    "exhale": {"out": os.path.join(HERE, "out", "exhale"),
               "assets": os.path.join(ROOT, "installer", "exhale", "assets"),
               "win": os.path.join(ROOT, "installer", "exhale", "windows"),
               "ico": "exhale.ico",
               "icon": os.path.join(ROOT, "exhale", "Resources", "icon.png")},
    "hum":    {"out": os.path.join(HERE, "out", "hum"),
               "assets": os.path.join(ROOT, "installer", "hum", "assets"),
               "win": os.path.join(ROOT, "installer", "hum", "windows"),
               "ico": "hum.ico",
               "icon": os.path.join(ROOT, "hum", "Resources", "icon.png")},
}

product = (sys.argv[1] if len(sys.argv) > 1 else os.environ.get("PRODUCT")) or "inhale"
if product not in PRODUCTS:
    sys.exit(f"Producto desconocido: {product} (usa inhale, exhale o hum)")
P = PRODUCTS[product]
OUT = P["out"]
for d in (P["assets"], P["win"], os.path.dirname(P["icon"])):
    os.makedirs(d, exist_ok=True)

for name in ("background", "background-dark"):
    for suffix in ("", "@2x"):
        shutil.copy(os.path.join(OUT, f"{name}{suffix}.png"), os.path.join(P["assets"], f"{name}{suffix}.png"))

win = P["win"]
for kind in ("wizard", "small"):
    for k in ("100", "150", "200"):
        im = Image.open(os.path.join(OUT, f"{kind}-{k}.png")).convert("RGB")
        im.save(os.path.join(win, f"{kind}-{k}.bmp"))

icon = Image.open(os.path.join(OUT, "icon.png")).convert("RGBA")
icon.save(os.path.join(win, P["ico"]), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
shutil.copy(os.path.join(OUT, "icon.png"), P["icon"])
print("arte listo:", product)
