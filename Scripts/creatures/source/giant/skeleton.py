"""Bones of the Giant."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from body import V, unit, mix
from hulk import J, RIB, STRANDS, strand_line, fingers, toes
LINKS = 5


def build():
    B = {"root": (None, V(0, 0, 0), V(0, 0, .15))}; add = lambda n, p, a, b: B.__setitem__(n, (p, np.array(a, float), np.array(b, float)))
    for n, p, a, b in (("pelvis", "root", "pelvis", "spine1"), ("spine1", "pelvis", "spine1", "spine2"), ("spine2", "spine1", "spine2", "spine3"), ("spine3", "spine2", "spine3", "neck"), ("neck", "spine3", "neck", "stump")): add(n, p, J[a], J[b])
    d = unit(J["stump"] - J["neck"]); add("stump", "neck", J["stump"], J["stump"] + d * .05)
    for s, e in ((1, "l"), (-1, "r")):
        m = V(1, s, 1); g = lambda n: J[n] * m; side = lambda n, p, a, b: add(f"{n}_{e}", p if p in B else f"{p}_{e}", a, b)
        side("clavicle", "spine3", g("clavicle"), g("arm")); side("upperarm", "clavicle", g("arm"), g("elbow")); side("forearm", "upperarm", g("elbow"), g("hand")); side("twist", "forearm", mix(g("elbow"), g("hand"), .5), g("hand")); side("hand", "forearm", g("hand"), g("knuckle"))
        for n, p in fingers().items(): side(n + "1", "hand", p[0] * m, p[1] * m); side(n + "2", n + "1", p[1] * m, p[3] * m)
        side("thigh", "pelvis", g("hip"), g("knee")); side("calf", "thigh", g("knee"), g("ankle")); side("foot", "calf", g("ankle"), g("ball")); side("toe", "foot", g("ball"), g("toe"))
        for i, (z, x, y) in enumerate(RIB): side(f"rib{i}", "spine3" if i < 3 else "spine2", V(x - .050, y * .92 * s, z + .012), V(x + .082, y * .30 * s, z - .020))
    for i in range(len(STRANDS)):
        q = strand_line(i, LINKS * 4 + 1)[::4]
        for k in range(LINKS): add(f"strand{i}_{k + 1}", "stump" if k == 0 else f"strand{i}_{k}", q[k], q[k + 1])
    return B


B = build(); NAMES = list(B); PARENT = np.array([-1 if B[n][0] is None else NAMES.index(B[n][0]) for n in NAMES]); HEAD = np.array([B[n][1] for n in NAMES]); TAIL = np.array([B[n][2] for n in NAMES]); I = {n: i for i, n in enumerate(NAMES)}
if __name__ == "__main__": assert (PARENT < np.arange(len(NAMES))).all(); print(len(NAMES), "bones")
