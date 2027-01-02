"""Bones of the Crawler: name -> (parent, head, tail)."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np, limb
from body import V, unit, mix
from trunk import at, where, socket, GIRDLE, SP, MAW, LOOK, UP, SIDE, ring, LONG
LINKS = (("rear2", -.66, -.90, "rear1"), ("rear1", -.46, -.66, "pelvis"), ("pelvis", -.46, -.30, "root"), ("spine1", -.30, -.15, "pelvis"), ("spine2", -.15, .0, "spine1"), ("spine3", .0, .135, "spine2"), ("spine4", .135, .265, "spine3"), ("spine5", .265, .385, "spine4"), ("neck", .385, .465, "spine5"))
CARRY = {"a": "spine5", "b": "spine4", "c": "spine2", "d": "pelvis", "e": "rear1"}; FINGER = ("thumb", "index", "middle", "ring", "pinky")


def seat(k, s=1):
    """Where an arm is sewn on: its place and its turn (the sculpted arm hangs along -z, the palm looks to +x)."""
    if k == "t": o, d = SP[0] + V(-.012, 0, 0), unit(V(-1, 0, -.10)); 
    else: o, d = socket(k); o, d = o * (1, s, 1), d * (1, s, 1)
    z = -d; x = unit(V(0, 0, -1) - z * -z[2]); return o, np.stack((x, np.cross(z, x), z), 1), (1, s, 1)


def place(p, k, s=1):
    """Moves points of the sculpted arm to their seat; the right arm is the mirror of the left."""
    o, M, m = seat(k, 1); return (np.asarray(p) @ M.T + o) * (1, s, 1)


def build():
    B = {"root": (None, V(0, 0, 0), V(0, 0, .15))}; on = lambda x: at(where(x))[0]
    for n, a, b, p in sorted(LINKS, key=lambda l: {"pelvis": 0, "rear1": 1, "rear2": 2}.get(l[0], 3)): B[n] = (p, on(a), on(b))
    B["head"] = ("neck", on(.465), MAW); fs, *_ = limb.joints()
    for n, a in (("up", 90), ("left", 0), ("down", -90), ("right", 180)): r = np.radians(a); B["maw_" + n] = ("head", ring(r, .034, -.055), ring(r, .038, .0))
    for k in "abcdet":
        for s, e in ((1, "l"), (-1, "r")) if k != "t" else ((1, "t"),):
            n = lambda x: f"{x}_{k}_{e}" if k != "t" else f"{x}_tail"; g = lambda q: place(q, k, s); parent = CARRY.get(k, "rear2")
            if k != "t": p = at(where(GIRDLE[k])); B[n("blade")] = (parent, p[0] + p[2] * .035 + V(0, .030 * s, 0), g(limb.A["s"])); parent = n("blade")
            B[n("upper")] = (parent, g(limb.A["s"]), g(limb.A["e"])); B[n("fore")] = (n("upper"), g(limb.A["e"]), g(limb.A["w"])); B[n("twist")] = (n("fore"), g(mix(limb.A["e"], limb.A["w"], .55)), g(limb.A["w"])); B[n("hand")] = (n("fore"), g(limb.A["w"]), g(limb.A["palm"]))
            for f in FINGER: q = fs[f]; B[n(f + "1")] = (n("hand"), g(q[0]), g(q[1])); B[n(f + "2")] = (n(f + "1"), g(q[1]), g(q[3]))
    return B


B = build(); NAMES = list(B); PARENT = np.array([-1 if B[n][0] is None else NAMES.index(B[n][0]) for n in NAMES]); HEAD = np.array([B[n][1] for n in NAMES]); TAIL = np.array([B[n][2] for n in NAMES]); I = {n: i for i, n in enumerate(NAMES)}
ARMS = [(k, e) for k in "abcde" for e in "lr"] + [("t", "t")]; bone = lambda x, k, e: f"{x}_tail" if k == "t" else f"{x}_{k}_{e}"
if __name__ == "__main__": assert (PARENT < np.arange(len(NAMES))).all(); print(len(NAMES), "bones")
