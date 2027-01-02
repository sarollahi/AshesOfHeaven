"""paint_person.py <Name> <head|suit|plates> [dots]"""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, easel, wear, face, heads, person
from made import load, MADE, BUILD
name, part = sys.argv[1:3]; S = int(sys.argv[3]) if len(sys.argv) > 3 else 4096; M = np.load(os.path.join(MADE, f"{name}_{part}_mesh.npz")); M = {k: M[k] for k in M.files}; j = person.joints(BUILD[name][0]); hands = int(os.environ.get("HANDS", 3))
if part == "head": m = dict(face.CALM, **heads.WHO[name]); m["at"] = heads.places(m); s, e, d = wear.Face(load(name + "_head"), name, m), 0.0008, 0.00032
elif not BUILD[name][2]:
    K = np.load(os.path.join(MADE, name + "_marks.npz")); s, e, d = (wear.Under(load(name + "_suit"), load(name + "_plates"), j, name, K), 0.0018, 0.0005) if part == "suit" else (wear.Over(load(name + "_plates"), load(name + "_suit"), j, name, K), 0.0018, 0.0005)
elif part == "suit": s, e, d = wear.Suit(load(name + "_suit"), load(name + "_plates"), j), 0.0018, 0.0005
else: s, e, d = wear.Plates(load(name + "_plates"), load(name + "_suit"), j, *((wear.C(0.030, 0.031, 0.034), 1.0) if name == "Lucian" else (wear.C(0.062, 0.070, 0.082), 0.35))), 0.0017, 0.0005
easel.paint(M, s, os.path.join(MADE, f"{name}_{part}"), S, e, d, hands)
