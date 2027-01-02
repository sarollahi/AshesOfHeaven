"""Puts a finished creature into <folder>/out the way the import wants it: pictures by give.py, <Name>.json like the Hound's. Movements and figure come from export.sh.
System python with its picture tools: python3 -I deliver.py FOLDER NAME"""
import sys, os, json, hashlib, subprocess, tempfile; from PIL import Image; Image.MAX_IMAGE_PIXELS = None
folder, name = os.path.abspath(sys.argv[1]), sys.argv[2]; kit = os.path.dirname(os.path.abspath(__file__)); out = f"{folder}/out"; os.makedirs(out, exist_ok=True); GAME = {"Pilgrim": "Stalker", "Crawler": "Spider", "Giant": "Teuthisan"}[name]; LIGHT = [.36, .66, 1.0]
INFO = {"Pilgrim": (dict(height_m=1.90, top_m=0, radius_m=.34, walk_mps=1.15, run_mps=3.4, attack_hit=.50), dict(Idle=150, Walk=38, Run=19, Attack=40, Death=114, Prayer=180), dict(body="skin", head="skin", armor="hard", mask="hard", cloth="hard")),
        "Crawler": (dict(height_m=.95, top_m=0, radius_m=.44, walk_mps=.46, run_mps=1.55, attack_hit=.56), dict(Idle=150, Walk=42, Run=17, Attack=42, Death=126, Reveal=150), dict(trunk="skin", head="skin", arm="skin", plates="hard", hood="hard")),
        "Giant": (dict(height_m=1.68, top_m=0, radius_m=.50, walk_mps=.80, run_mps=3.0, attack_hit=.62), dict(Idle=165, Walk=46, Run=20, Attack=48, Death=135, Reveal=165), dict(arms="skin", trunk="skin", plates="hard", pipes="hard", strands="skin"))}[name]
numbers, clips, slots = INFO; top = subprocess.run([os.environ["PY"], "-c", "import sys, numpy as np; D = np.load(sys.argv[1]); print(round(float(D['p'][:, 2].max()), 3), *sorted(set(D['m'].tolist())))", f"{folder}/figure.npz"], capture_output=True, text=True, check=True).stdout.split(); numbers["top_m"] = float(top[0]); have = set(top[1:])
assert have == set(slots) | {"glow"}, f"slots of the figure {sorted(have)} are not the expected ones"; missing = [f"{s}-{k}.png" for s in slots for k in ("color", "normal", "orm") if not os.path.exists(f"{folder}/maps/{s}-{k}.png")]; assert not missing, f"missing pictures: {missing}"
with tempfile.TemporaryDirectory(dir=folder) as t:
    size = {}
    for s in slots:
        for k in ("color", "normal", "orm"): os.symlink(f"{folder}/maps/{s}-{k}.png", f"{t}/{s}_{k}.png")
        size[s] = Image.open(f"{t}/{s}_color.png").width; Image.new("RGB", (16, 16)).save(f"{t}/{s}_glow.png")
    for k, c in (("color", (0, 0, 0)), ("normal", (128, 128, 255)), ("orm", (255, 110, 0)), ("glow", (255, 255, 255))): Image.new("RGB", (64, 64), c).save(f"{t}/glow_{k}.png")          # one even light needs no more
    bigger = "import sys, runpy; from PIL import ImageFile; ImageFile.MAXBLOCK = 2 ** 27; del sys.argv[0]; runpy.run_path(sys.argv[0], run_name='__main__')"          # fine-grained pictures need more room while they are packed
    subprocess.run([sys.executable, "-I", "-c", bigger, f"{kit}/../../give.py", t, "", GAME, out, *[f"{s}={w}" for s, w in size.items()], "glow=64"], check=True)
info = dict(name=GAME, **numbers, clips={k: round(v / 30, 3) for k, v in clips.items()}, slots={s: {"kind": k, **({"numbers": {"Softness": .7}} if k == "skin" else {})} for s, k in slots.items()} | {"glow": {"kind": "hard", "glow": LIGHT, "numbers": {"GlowStrength": 6.0}}})
json.dump(info, open(f"{out}/{GAME}.json", "w"), indent=1); files = [f for f in sorted(os.listdir(out)) if f != "sums.txt"]; lost = [f for f in [f"{GAME}.fbx"] + [f"{GAME}_{c}.fbx" for c in clips] if f not in files]
with open(f"{out}/sums.txt", "w") as h: [h.write(f"{hashlib.md5(open(f'{out}/{f}', 'rb').read()).hexdigest()}  {f}\n") for f in files]
print("DELIVERED", name, "as", GAME, len(files), "files; sizes", size, "; top", numbers["top_m"], "m; still without:", lost or "nothing")
