"""Writes one creature's pictures for the game (system python, has the picture tools): give.py <folder with the maps> <prefix of the maps> <Name> <target> <part=size...>
Colour C and surface S as they are; in the relief N green points down, as the engine wants it; glow G only where something glows."""
import os, sys
from PIL import Image
Image.MAX_IMAGE_PIXELS = None; maps, prefix, name, to = sys.argv[1:5]; os.makedirs(to, exist_ok=True); total = 0
for a in sys.argv[5:]:
    part, size = a.split("="); size = int(size)
    for kind, letter in (("color", "C"), ("normal", "N"), ("orm", "S"), ("glow", "G")):
        im = Image.open(f"{maps}/{prefix}{part}_{kind}.png").convert("RGB"); most = size // 2 if letter in "SG" else size
        if letter == "G" and max(im.convert("L").getextrema()) < 8: print("no glow on", part); continue
        if im.width > most: im = im.resize((most, most), Image.LANCZOS)
        if letter == "N": r, g, b = im.split(); im = Image.merge("RGB", (r, g.point(lambda v: 255 - v), b))
        path = f"{to}/{name}_{part}_{letter}.jpg"; im.save(path, quality=92, subsampling=0, optimize=True); total += os.path.getsize(path)
print("PICTURES", name, round(total / 1e6, 1), "MB")
