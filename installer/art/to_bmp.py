#!/usr/bin/env python3
"""Copia el arte generado por render.mjs a su lugar: fondos del instalador de Mac, imágenes BMP
del asistente de Windows, el ícono .ico del instalador de Windows y el ícono de la app."""
import os, shutil
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(HERE, "out")

for name in ("background", "background-dark"):
    for suffix in ("", "@2x"):
        shutil.copy(os.path.join(OUT, f"{name}{suffix}.png"), os.path.join(ROOT, "installer", "assets", f"{name}{suffix}.png"))

win = os.path.join(ROOT, "installer", "windows")
for kind in ("wizard", "small"):
    for k in ("100", "150", "200"):
        im = Image.open(os.path.join(OUT, f"{kind}-{k}.png")).convert("RGB")
        im.save(os.path.join(win, f"{kind}-{k}.bmp"))

icon = Image.open(os.path.join(OUT, "icon.png")).convert("RGBA")
icon.save(os.path.join(win, "inhale.ico"), sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
shutil.copy(os.path.join(OUT, "icon.png"), os.path.join(ROOT, "Resources", "icon.png"))
print("arte listo")
