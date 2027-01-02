"""Which bone moves which bit of the Giant."""
from skeleton import *; import pickle, hashlib, warm; S = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))
SKIN = [n for n in NAMES if not n.startswith(("root", "rib", "strand", "twist"))]
def helper():
    """The warmth of the bones, spread over a coarse body (made by: make.py flesh .012 -warm)."""
    p, t, q, a = pickle.load(open(f"{HERE}/parts-warm.pkl", "rb"))[0][3]; key = hashlib.md5(p.tobytes() + HEAD.tobytes()).hexdigest(); path = f"{HERE}/warm.npz"; old = np.load(path) if os.path.exists(path) else None
    if old is not None and str(old["key"]) == key: return p, old["w"]
    tri = np.vstack((t.reshape(-1, 3), q[:, [0, 1, 2]], q[:, [0, 2, 3]])); use = [I[n] for n in SKIN]; ends = np.array([n.endswith("_r") * 1 - n.endswith("_l") * 1 for n in SKIN]); ok = ~((p[:, 1:2] > .004) & (ends == 1) | (p[:, 1:2] < -.004) & (ends == -1)); w, n = warm.spread(p, tri, HEAD[use], TAIL[use], ok); np.savez(path, w=w, key=key); print("warmth in", n, "rounds", len(p), "points"); return p, w


def near(p, hp, k=6, cell=.015):
    """For every point its nearest helper points, found through a grid."""
    lo = hp.min(0) - cell * 2; n = np.ceil((hp.max(0) + cell * 2 - lo) / cell).astype(int) + 1; c = np.floor((hp - lo) / cell).astype(int); key = (c[:, 0] * n[1] + c[:, 1]) * n[2] + c[:, 2]; o = np.argsort(key, kind="stable"); ks = key[o]; D = np.full((len(p), k), 9., np.float32); J_ = np.zeros((len(p), k), np.int32); g = np.clip(np.floor((p - lo) / cell).astype(int), 1, n - 2)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                kk = ((g[:, 0] + dx) * n[1] + g[:, 1] + dy) * n[2] + g[:, 2] + dz; a, b = np.searchsorted(ks, kk), np.searchsorted(ks, kk, "right")
                for m in range(int((b - a).max(initial=0))):
                    r = np.nonzero(a + m < b)[0]; j = o[a[r] + m]; d = np.linalg.norm(p[r] - hp[j], axis=1).astype(np.float32); w = D[r].argmax(1); s = d < D[r, w]; D[r[s], w[s]] = d[s]; J_[r[s], w[s]] = j[s]
    lost = np.nonzero((D > 8).all(1))[0]                                                           # the few that lie further away
    for i in range(0, len(lost), 500): r = lost[i:i + 500]; d = np.linalg.norm(p[r][:, None] - hp[None], axis=2); a = np.argpartition(d, k, 1)[:, :k]; D[r] = np.minimum(np.take_along_axis(d, a, 1), 7); J_[r] = a
    return D, J_


def skin(p):
    hp, hw = helper(); D, j = near(p, hp); v = 1 / (D + .004) ** 2 * (D < 8); v /= v.sum(1, keepdims=True); W = np.zeros((len(p), len(NAMES)), np.float32); W[:, [I[n] for n in SKIN]] = sum(v[:, i:i + 1] * hw[j[:, i]] for i in range(j.shape[1]))
    for s, e in ((1, "l"), (-1, "r")):
        a, b = J["elbow"] * (1, s, 1), J["hand"] * (1, s, 1); t = S((p - a) @ (b - a) / ((b - a) @ (b - a)), .20, .92); w = W[:, I["forearm_" + e]].copy(); W[:, I["twist_" + e]] = w * t; W[:, I["forearm_" + e]] = w * (1 - t)
        for i, (z, x, y) in enumerate(RIB): c = V(x - .010, y * .86 * s, z); g = .62 * np.exp(-(np.linalg.norm(p - c, axis=1) / .034) ** 2); W *= (1 - g)[:, None]; W[:, I[f"rib{i}_{e}"]] += g
    return W


def one(n, k): W = np.zeros((k, len(NAMES)), np.float32); W[:, I[n]] = 1; return W
def hard(name, bone, p):
    if name.startswith("rib"): return one(bone, len(p))
    if name.startswith("strand"): i = int(name[6:]); L = strand_line(i, LINKS * 4 + 1); k = np.argmin(np.stack([np.linalg.norm(p - q, axis=1) for q in L], 1), 1) / 4. - .5; a = np.clip(np.floor(k), 0, LINKS - 1).astype(int); b = np.clip(a + 1, 0, LINKS - 1); f = np.clip(k - a, 0, 1); W = np.zeros((len(p), len(NAMES)), np.float32); ids = np.array([I[f"strand{i}_{m + 1}"] for m in range(LINKS)]); np.add.at(W, (np.arange(len(p)), ids[a]), 1 - f); np.add.at(W, (np.arange(len(p)), ids[b]), f); return W
    if name.startswith("claw"): n, e = name[5:].rsplit("_", 1); return one(f"toe_{e}" if n.startswith("toe") else f"{n}2_{e}", len(p))
    if name.startswith("pipe"): b = p[p[:, 2] < p[:, 2].min() + .03].mean(0); t = float(S(np.array([b[0]]), -.26, -.02)[0]); return one("spine3", len(p)) * t + one("spine2", len(p)) * (1 - t)
    if name.startswith("shoulder"): e = name[-1]; return one("upperarm_" + e, len(p)) * .45 + one("clavicle_" + e, len(p)) * .55
    if name == "light": W = np.where((p[:, 0] > .15)[:, None], one("neck", len(p)), one("spine3", len(p))); return W
    return one(bone, len(p))


def four(W): i = np.argsort(-W, 1)[:, :4]; w = np.take_along_axis(W, i, 1); return i.astype(np.int16), w / w.sum(1, keepdims=True)
if __name__ == "__main__":
    P, T, W, M, n = [], [], [], [], 0; get = lambda g: pickle.load(open(f"{HERE}/parts-{g}-quick.pkl", "rb"))
    for g in ("flesh", "plates", "hard", "strands"):
        for name, kind, b, (p, t, q, a) in get(g): f = np.vstack([np.asarray(t).reshape(-1, 3), q[:, [0, 1, 2]], q[:, [0, 2, 3]]]) if len(q) else t; P.append(p); T.append(f + n); W.append(four(skin(p) if g == "flesh" else hard(name, b, p))); M.append(np.full(len(f), "cloth" if g == "strands" else {"flesh": "body", "pale": "mask", "ceramic": "armor", "teeth": "mask", "glow": "glow", "claw": "armor"}[kind])); n += len(p)
    np.savez(f"{HERE}/bound.npz", p=np.vstack(P).astype(np.float32), t=np.vstack(T), i=np.vstack([w[0] for w in W]), w=np.vstack([w[1] for w in W]), m=np.concatenate(M)); print("quick figure", n, "points")
