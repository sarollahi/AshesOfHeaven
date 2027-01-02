"""Writes the pictures the game gets (system python, has the picture tools): pictures.py <folder in the project> <Name...>
Colour and surface as they are; in the relief green points down the picture, as the engine wants it."""
import os, shutil, sys
from PIL import Image
Image.MAX_IMAGE_PIXELS = None; HERE = os.path.dirname(os.path.abspath(__file__)); MADE = os.path.join(HERE, "made"); OUT = sys.argv[1]; SIZE = dict(head=(4096, 4096, 2048), suit=(4096, 4096, 2048), plates=(4096, 4096, 2048))


def put(source, target, size, flip=False, quality=92):
    im = Image.open(source).convert("RGB")
    if im.width > size: im = im.resize((size, size), Image.LANCZOS)
    if flip: r, g, b = im.split(); im = Image.merge("RGB", (r, g.point(lambda v: 255 - v), b))
    im.save(target, quality=quality, subsampling=0, optimize=True); return os.path.getsize(target)


total = 0; shared = os.path.join(OUT, "Shared"); os.makedirs(shared, exist_ok=True)
for k in ("teeth_upper", "teeth_lower", "tongue"): total += put(f"{MADE}/{k}_color.png", f"{shared}/{k}_C.jpg", 1024) + put(f"{MADE}/{k}_normal.png", f"{shared}/{k}_N.jpg", 1024, True)
for k in ("brown", "ice"): total += put(f"{MADE}/eye_{k}.png", f"{shared}/eye_{k}_C.jpg", 1024, quality=95)
shutil.copyfile(f"{MADE}/hair_color.png", f"{shared}/hair_C.png"); total += os.path.getsize(f"{shared}/hair_C.png")
for name in sys.argv[2:]:
    to = os.path.join(OUT, name); os.makedirs(to, exist_ok=True); shutil.copyfile(f"{MADE}/{name}.json.gz", f"{to}/{name}.json.gz"); total += os.path.getsize(f"{to}/{name}.json.gz")
    for part, (c, n, s) in SIZE.items():
        if os.path.exists(f"{MADE}/{name}_{part}_color.png"): total += put(f"{MADE}/{name}_{part}_color.png", f"{to}/{name}_{part}_C.jpg", c) + put(f"{MADE}/{name}_{part}_normal.png", f"{to}/{name}_{part}_N.jpg", n, True) + put(f"{MADE}/{name}_{part}_orm.png", f"{to}/{name}_{part}_S.jpg", s)
print("PICTURES", round(total / 1e6, 1), "MB")
