"""make.py GROUP [voxel] [-quick]: flesh | plates | hard | strands"""
import sys, os, time, pickle; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np, hulk as u; from ceramic import measure, flip
g = sys.argv[1]; h = float(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2][0] != "-" else None; T = time.time(); parts = []
if g == "flesh": f = u.flesh(h or .0024); p, t, q = f.mesh(); a = measure(f, p, True, .006, .018); P = p.copy(); P[:, 1] = np.abs(P[:, 1]); i = np.clip(np.round((P - f.low) / f.h).astype(int), 0, f.n - 1); parts.append(("flesh", "flesh", "", (p, t, q, np.column_stack((a, np.clip(f.vein[i[:, 0], i[:, 1], i[:, 2]] / .0035, 0, 1), f.seam[i[:, 0], i[:, 1], i[:, 2]] / 255.)).astype(np.float32))))
if g == "plates":
    for n, b, m in u.plates(h or .0026): parts += [(n + "_" + e, "ceramic", b if b == "pelvis" else b + "_" + e, m if e == "l" else flip(m)) for e in "lr"]
if g == "hard": parts += [(f"pipe{i}_{'l' if s > 0 else 'r'}", "pale", "spine3", m) for i, s, m in u.pipes()] + [(f"rib{i}_{'l' if s > 0 else 'r'}", "teeth", f"rib{i}_{'l' if s > 0 else 'r'}", m) for i, s, m in u.ribs()] + [(f"claw_{n}_{e}", "claw", f"{n}_{e}", m if e == "l" else flip(m)) for n, m in u.claws() for e in "lr"] + [("light", "glow", "spine3", u.light())]
if g == "strands": parts += [(f"strand{i}", "flesh", i, m) for i, m in u.strands()]
pickle.dump(parts, open(f"{HERE}/parts-{g}{os.environ.get('TRY', '')}.pkl", "wb")); print(g, round(time.time() - T, 1), "s", sum(len(p[3][0]) for p in parts), "points", flush=True)
