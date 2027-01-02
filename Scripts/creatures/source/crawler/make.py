"""make.py GROUP [voxel]: flesh | head | hood | hard | arm1 | arm2 -> parts-GROUP.pkl"""
import sys, os, time, pickle; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np, trunk as t, limb; from ceramic import measure
g = sys.argv[1]; h = float(sys.argv[2]) if len(sys.argv) > 2 else None; T = time.time(); parts = []
def skin(f, mirror):
    p, tr, q = f.mesh(mirror); a = measure(f, p, mirror); P = p.copy(); P[:, 1] = np.abs(P[:, 1]) if mirror else P[:, 1]; v = np.zeros(len(p))
    if hasattr(f, "vein"): i = np.clip(np.round((P - f.low) / f.h).astype(int), 0, f.n - 1); v = np.clip(f.vein[i[:, 0], i[:, 1], i[:, 2]] / .0016, 0, 1)
    return p, tr, q, np.column_stack((a, v)).astype(np.float32)
if g == "flesh": f = t.flesh(h or .0022); parts.append(("flesh", "flesh", "", skin(f, True))); pickle.dump(f.seams, open(f"{HERE}/seams-flesh.pkl", "wb"))
if g == "head": parts.append(("head", "flesh", "", skin(t.head(h or .0011), True)))
if g == "hood": parts.append(("hood", "pale", "head", t.hood(h or .0013)))
if g == "hard": parts += [(f"saddle_{k}", "ceramic", k, m) for k, m in t.saddles(h or .0016)] + [(f"fin{i}", "ceramic", s, m) for i, (s, m) in enumerate(t.fins())] + [(f"tooth{i}", "teeth", a, m) for i, (a, m) in enumerate(t.teeth())] + [("light", "glow", "head", t.light())]
if g.startswith("arm"): n = int(g[3:]); f = limb.sculpt(n, h or .0012, {1: 1.0, 2: .86}[n]); parts += [(g, "flesh", "", skin(f, False)), (f"nails{n}", "nail", "", limb.nails())]; pickle.dump(f.seams, open(f"{HERE}/seams-{g}.pkl", "wb"))
pickle.dump(parts, open(f"{HERE}/parts-{g}{'-quick' if '-quick' in sys.argv else ''}.pkl", "wb")); print(g, round(time.time() - T, 1), "s", sum(len(p[3][0]) for p in parts), "points", flush=True)
