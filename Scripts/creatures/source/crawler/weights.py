"""Which bone moves which bit of the Crawler. Works on any points, fine or light."""
from skeleton import *
S = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1)); ORDER = ("rear2", "rear1", "pelvis", "spine1", "spine2", "spine3", "spine4", "spine5", "neck", "head"); CUT = [where(x) for x in (-.66, -.46, -.30, -.15, 0, .135, .265, .385, .465)]


def along(p):
    """How far along the back a point lies."""
    from trunk import BACK, FAR
    best = np.full(len(p), 9., np.float32); s = np.zeros(len(p), np.float32)
    for a, b, f0, f1 in zip(BACK[:-3:3], BACK[3::3], FAR[:-3:3], FAR[3::3]): e = b - a; t = np.clip((p - a) @ e / (e @ e), 0, 1); d = np.linalg.norm(p - a - t[:, None] * e, axis=1); k = d < best; best[k] = d[k]; s[k] = (f0 + t * (f1 - f0))[k]
    return s


def chain(s, soft=.050):
    W = np.zeros((len(s), len(NAMES)), np.float32); r = np.stack([S(s, c - soft, c + soft) for c in CUT], 1); r = np.column_stack((np.ones(len(s)), r, np.zeros(len(s))))
    for i, n in enumerate(ORDER): W[:, I[n]] = r[:, i] - r[:, i + 1]
    return np.clip(W, 0, 1)


def mouth(p, W):
    v = p - MAW; d = v @ LOOK; y, z = v @ SIDE, v @ UP; r = np.hypot(y, z); m = S(d, -.062, -.008) * S(r, .078, .050); c, s = y / (r + 1e-6), z / (r + 1e-6); W = W * (1 - m)[:, None]
    for n, a in (("left", c), ("right", -c), ("up", s), ("down", -s)): W[:, I["maw_" + n]] += m * np.maximum(a, 0) ** 2
    return W


def trunk_skin(p):
    W = chain(along(p)); head = S(p[:, 0] * .6 + p[:, 2], .865, .925) * (p[:, 0] > .40); W *= (1 - head)[:, None]; W[:, I["head"]] += head
    for k in "abcde":
        o, d = socket(k); q = at(where(GIRDLE[k])); c = mix(q[0] + q[2] * .035 + V(0, .05, 0), o, .5)
        for s, e in ((1, "l"), (-1, "r")):
            x = p * (1, s, 1); g = np.exp(-(np.linalg.norm((x - c) / V(.062, .060, .060), axis=1)) ** 2) * .85; g = np.maximum(g, np.exp(-(np.linalg.norm(x - o, axis=1) / .052) ** 4)); g *= S(x[:, 1], .012, .050); W *= (1 - g)[:, None]; W[:, I[f"blade_{k}_{e}"]] += g
    return mouth(p, W)


def arm_skin(p):
    """In the arm's own space; columns: upper fore twist hand, then two for every finger."""
    fs, a, c, n = limb.joints(); z = -p[:, 2]; W = np.zeros((len(p), 14), np.float32); el = S(z, .372 - .042, .372 + .042); tw = S(z, .44, .70); hd = S(z, .742 - .026, .742 + .022); W[:, 0] = 1 - el; W[:, 1] = el * (1 - tw) * (1 - hd); W[:, 2] = el * tw * (1 - hd); W[:, 3] = hd; best = np.full(len(p), 9.); who = np.zeros(len(p), int); own = z > .742
    for i, f in enumerate(FINGER):
        q = fs[f]; L = np.vstack((mix(limb.A["w"], q[0], .25), q)); d = np.min([np.linalg.norm(p - s0 - np.clip((p - s0) @ (s1 - s0) / ((s1 - s0) @ (s1 - s0)), 0, 1)[:, None] * (s1 - s0), axis=1) for s0, s1 in zip(L, L[1:])], 0); k = d < best; best[k] = d[k]; who[k] = i
    for i, f in enumerate(FINGER):
        q = fs[f]; k = own & (who == i); d0, d1 = unit(q[1] - q[0]), unit(q[2] - q[1]); m = .013 if i else .016; a0 = S((p[k] - q[0]) @ d0, -m, m) * (S((p[k] - q[0]) @ d0, -.03, 0)); b0 = S((p[k] - q[1]) @ unit(d0 + d1), -.008, .008); W[k] *= (1 - a0)[:, None]; W[np.nonzero(k)[0], 4 + 2 * i] += a0 * (1 - b0); W[np.nonzero(k)[0], 5 + 2 * i] += a0 * b0
    return W


PART = ("upper", "fore", "twist", "hand", *[f + d for f in FINGER for d in "12"])
def to_all(w, k, e): W = np.zeros((len(w), len(NAMES)), np.float32); W[:, [I[bone(x, k, e)] for x in PART]] = w; return W
def rigid(W): m = W.mean(0); return np.tile(m / m.sum(), (len(W), 1))
def hard(name, b, p):
    """Plates, thorns, teeth, light."""
    if name.startswith("saddle"): return rigid(chain(np.array([where(GIRDLE[b])]))).repeat(len(p), 0)
    if name.startswith("fin"): return chain(np.array([float(b)])).repeat(len(p), 0)
    W = np.zeros((len(p), len(NAMES)), np.float32); W[:, I["head"]] = 1; return rigid(mouth(p, W)) if name.startswith("tooth") else W


WHO = {("a", "l"): 2, ("a", "r"): 2, ("b", "l"): 1, ("b", "r"): 2, ("c", "l"): 2, ("c", "r"): 1, ("d", "l"): 1, ("d", "r"): 2, ("e", "l"): 2, ("e", "r"): 1, ("t", "t"): 1}                                # which of the two sculpted arms sits where
def four(W): i = np.argsort(-W, 1)[:, :4]; w = np.take_along_axis(W, i, 1); return i.astype(np.int16), w / w.sum(1, keepdims=True)
