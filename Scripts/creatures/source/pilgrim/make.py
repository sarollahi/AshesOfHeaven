"""make.py GROUP [voxel]: flesh | mask | plates | rest. Every group is its own file, so they can run side by side."""
import sys, os, time, pickle; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np, body, ceramic as c
g = sys.argv[1]; h = float(sys.argv[2]) if len(sys.argv) > 2 else None; T = time.time(); parts = []
if g == "flesh":
    f = body.flesh(h or .004); p, t, q = f.mesh(); a = c.measure(f, p); P = p.copy(); P[:, 1] = np.abs(P[:, 1]); i = np.clip(np.round((P - f.low) / f.h).astype(int), 0, f.n - 1); v = f.vein[i[:, 0], i[:, 1], i[:, 2]]
    parts.append(("flesh", "flesh", "", (p, t, q, np.column_stack((a, np.clip(v / .0016, 0, 1))).astype(np.float32))))
    pickle.dump(f.seams, open(os.path.join(HERE, "seams.pkl"), "wb")) if not os.environ.get("TRY") else None
if g == "face":
    f = body.face(h or .0011); p, t, q = f.mesh(); parts.append(("face", "flesh", "", (p, t, q, np.column_stack((c.measure(f, p), np.zeros(len(p)))).astype(np.float32))))
if g == "mask": parts.append(("mask", "pale", "head", c.mask(h or .0016)))
if g == "plates":
    for n, (m, b) in c.plates().items():
        parts.append((n, "ceramic", b, m))
        if n.endswith("_l"): parts.append((n[:-1] + "r", "ceramic", b.replace("_l", "_r"), c.flip(m)))
if g == "rest":
    for i, (m, b) in enumerate(c.spine_plates()): parts.append((f"scale{i}", "ceramic", b, m))
    parts += [("blades", "ceramic", "spine3", c.blades()), ("teeth", "teeth", "", c.teeth()), ("claws", "claw", "", c.claws()), ("eyes", "glow", "head", c.eyes()), ("core", "glow", "spine3", c.core())]
    for m, b in c.cloth(): parts.append((b, "cloth", b, m))
pickle.dump(parts, open(os.path.join(HERE, f"parts-{g}{os.environ.get('TRY', '')}.pkl"), "wb")); print(g, round(time.time() - T, 1), "s", sum(len(p[3][0]) for p in parts), "points", flush=True)
