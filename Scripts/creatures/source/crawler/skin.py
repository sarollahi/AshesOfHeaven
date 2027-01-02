"""The Crawler's surfaces, with the same skin as the Pilgrim. skin.py arms|trunk|hard SIZE PASS..."""
import sys, os, pickle, ast; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [os.path.join(HERE, "..", "pilgrim")]; import bpy, numpy as np, importlib.util
spec = importlib.util.spec_from_file_location("paint_kit", os.path.join(HERE, "..", "pilgrim", "skin.py")); K = importlib.util.module_from_spec(spec); spec.loader.exec_module(K); sys.path.insert(0, HERE)
import limb, trunk as tr; from sdf import noise; from body import V, unit, mix
which, size, *passes = sys.argv[sys.argv.index("--") + 1:]; size = int(size); load = lambda g: pickle.load(open(f"{HERE}/parts-{g}.pkl", "rb")); APART = np.array((0, .5, 0), np.float32); S = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))


def along_of(q, bones):
    best = np.full(len(q), 9., np.float32); out = np.zeros((len(q), 3), np.float32)
    for a, b in bones: d = K.near_line(q, a, b)[0]; k = d < best; best[k] = d[k]; out[k] = unit(b - a)
    return out


def wounds(q, seams, j):
    for line, wide, stitched in seams:
        lo, hi = line.min(0) - .02, line.max(0) + .02; near = np.nonzero(((q > lo) & (q < hi)).all(1))[0]; d = np.full(len(near), 9.); far = np.zeros(len(near)); gone = 0
        for a, b in zip(line, line[1:]): e, t = K.near_line(q[near], a, b); k = e < d; L = np.linalg.norm(b - a); d[k] = e[k]; far[k] = gone + t[k] * L; gone += L
        v = np.exp(-(d / (wide * 2.1)) ** 2) * .82
        if stitched: c = np.abs(((far - .005) / .0085 + .5) % 1 - .5) * .0085; v = np.where((c < .0011) & (d < .0070), np.maximum(v, 1.), v)
        j[near, 1] = np.maximum(j[near, 1], v)
    return j


FS, _, _, _ = limb.joints(); ARM = [(limb.A["s"], limb.A["e"]), (limb.A["e"], limb.A["w"])] + [(limb.A["w"], f[0]) for f in FS.values()] + [s for f in FS.values() for s in zip(f, f[1:])]
def arm_marks(n, p):
    """One arm is still almost alive, the other has long been dead; both are black from the ground they crawl on."""
    k = np.zeros((len(p), 3), np.float32); z = -p[:, 2]; u = .5 + .5 * noise(p[:, 0], p[:, 1], p[:, 2], .07, n); k[:, 1] = (.95 if n == 1 else .42) * S(z, .96, .62) + .12 * u; k[:, 0] = S(z + .10 * (u - .5), .66 if n == 1 else .50, .93) * (.72 if n == 1 else 1.0); return k
def arm_more(n, p):
    j = np.zeros((len(p), 3), np.float32); j[:, 0] = .25
    for x, r in [(limb.A["e"], .055), (limb.A["w"], .042)] + [(x, .0165) for f in FS.values() for x in f[:-1]]: j[:, 0] = np.maximum(j[:, 0], np.exp(-(np.linalg.norm(p - x, axis=1) / r) ** 2))
    return wounds(p, pickle.load(open(f"{HERE}/seams-arm{n}.pkl", "rb")), j), along_of(p, ARM)


def trunk_marks(p):
    k = np.zeros((len(p), 3), np.float32); q = p * (1, 1, 1); q[:, 1] = np.abs(q[:, 1]); u = .5 + .5 * noise(p[:, 0], p[:, 1], p[:, 2], .11, 5); who = sum(c * np.exp(-((p[:, 0] - tr.GIRDLE[g]) / .16) ** 2) for g, c in (("b", .75), ("c", .25), ("d", .85), ("e", .35))); k[:, 1] = np.clip(who, 0, .9) * S(u, .15, .75) * S(p[:, 0], .46, .34)               # every chest belonged to somebody else
    k[:, 0] = S(p[:, 0], -.70, -.92) * .9; v = p - tr.MAW; d = v @ tr.LOOK; r = np.linalg.norm(v - d[:, None] * tr.LOOK, axis=1); k[:, 2] = np.maximum(S(r, .045, .030) * S(d, -.14, -.02) , S(r, .066, .040) * S(d, -.055, -.005) * (.45 + .6 * u)); return k
def trunk_more(p):
    q = p.copy(); q[:, 1] = np.abs(q[:, 1]); j = np.zeros((len(p), 3), np.float32); j[:, 0] = .30
    for g in "abcde": o, d = tr.socket(g); j[:, 0] = np.maximum(j[:, 0], .8 * np.exp(-(np.linalg.norm(q - o, axis=1) / .055) ** 2)); dd = np.linalg.norm(q - (o + d * .026), axis=1); j[:, 1] = np.maximum(j[:, 1], .8 * np.exp(-((dd - .0385) / .0085) ** 2) * (((q - o) @ d) > .004))
    dd = np.linalg.norm((p - (tr.SP[0] - V(.022, 0, 0))), axis=1); j[:, 1] = np.maximum(j[:, 1], .8 * np.exp(-((dd - .0365) / .0085) ** 2)); bones = list(zip(tr.BACK[:-6:6], tr.BACK[6::6])); return wounds(q, pickle.load(open(f"{HERE}/seams-flesh.pkl", "rb")), j), along_of(p * (1, 0, 1), bones)


def marks(kind, name, p):
    if kind in ("flesh", "face"): return arm_marks(int(name[3:]), p - (APART if name == "arm2" else 0)) if name.startswith("arm") else trunk_marks(p)
    k = np.zeros((len(p), 3), np.float32)
    if kind == "pale": under = S(p[:, 2], .742, .700) * S(p[:, 0], .50, .66); run = noise(p[:, 1], p[:, 1] * 0, p[:, 1] * 0 + .3, .0060, 3) * .5 + .5; k[:, 2] = np.clip(under * .9 + S(p[:, 0], .600, .690) * S(run, .45, .70) * .8, 0, 1)                                     # its own hands have smeared it
    elif kind == "teeth": v = p - tr.MAW; d = v @ tr.LOOK; r = np.linalg.norm(v - d[:, None] * tr.LOOK, axis=1); k[:, 0] = np.maximum(S(r, .0245, .0315) * .9, S(d, -.016, -.036) * .55)
    return k


def cut(part, keep): n, k, b, (p, t, q, a) = part; return n, k, b, (p, t[keep(p[t[:, 0]])], q[keep(p[q[:, 0]])], a)
head = lambda p, m: (p[:, 0] > .490 - m) & (p[:, 2] > .605 - m)
if which == "arms": parts = [(n, "face" if k == "flesh" else "claw", b, m) for n, k, b, m in load("arm1") + [(n, k, b, (m[0] + APART, *m[1:])) for n, k, b, m in load("arm2")]]; K.flesh_size = 1.
elif which == "trunk": f, h = load("flesh")[0], load("head")[0]; parts = [cut(f, lambda p: ~head(p, 0.)), (h[0], "face", h[2], cut(h, lambda p: head(p, .012))[3])]
else: parts = load("hood") + load("hard")
bpy.ops.wm.open_mainfile(filepath=f"{HERE}/low-{which}.blend"); K.bake(which, bpy.data.objects[which], parts, marks, lambda n, p: arm_more(int(n[3:]), p - (APART if n == "arm2" else 0)) if n.startswith("arm") else trunk_more(p), size, passes, f"{HERE}/maps")
