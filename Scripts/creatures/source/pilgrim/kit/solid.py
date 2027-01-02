"""Closed surfaces in seconds without Blender, to check joints. solid.py FOLDER OUT WIDTHxHEIGHT EYE TO LENS CLIP:frame|rest ...   (env NEAR: cut away what is nearer than this)"""
import sys, os; folder, out, size, eye, to, lens, *shots = sys.argv[1:]; sys.path[:0] = [os.path.abspath(folder), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")]
import numpy as np, peek
try: from skeleton import HEAD
except ImportError: HEAD = None
v3 = lambda s: np.array([float(x) for x in s.split(",")]); W, H = (int(x) for x in size.split("x")); eye, to = v3(eye), v3(to); PARTS = os.environ.get("PARTS")                                                    # PARTS=a.pkl,b.pkl draws sculpts instead of the finished figure
if PARTS:
    import pickle; P_, T_, K_, n_ = [], [], [], 0
    for f_ in PARTS.split(","):
        for nm, kind, _, (p_, t_, q_, *_) in pickle.load(open(f"{folder}/{f_}", "rb")): q_ = np.asarray(q_, int).reshape(-1, 4); tr = np.concatenate((np.asarray(t_, int).reshape(-1, 3), q_[:, (0, 1, 2)], q_[:, (0, 2, 3)])); P_.append(p_); T_.append(tr + n_); K_ += [{"flesh": "body", "ceramic": "armor", "pale": "mask", "teeth": "teeth", "claw": "armor", "glow": "glow", "cloth": "cloth"}.get(kind, kind)] * len(tr); n_ += len(p_)
    D = dict(p=np.concatenate(P_), t=np.concatenate(T_), m=K_); C = {}
else: D = dict(np.load(f"{folder}/bound.npz")); C = np.load(f"{folder}/clips.npz")
T = D["t"]; col = np.array([{"body": (.62, .47, .42), "head": (.66, .50, .45), "trunk": (.62, .47, .42), "arm": (.66, .50, .45), "arms": (.66, .50, .45), "armor": (.20, .22, .27), "plates": (.20, .22, .27), "glow": (1.5, 1.8, 2.), "cloth": (.16, .13, .12), "strands": (.3, .12, .1)}.get(str(k), (.80, .76, .68)) for k in D["m"]])
f = to - eye; f = f / np.linalg.norm(f); r = np.cross(f, (0, 0, 1)); r /= np.linalg.norm(r); u = np.cross(r, f); F = max(W, H) * float(lens) / 36; pics = []
for a in shots:
    if a == "rest": v = D["p"]
    else: n, k = a.split(":"); M = C[n][int(k)]; A, b = M[:, :3, :3], M[:, :3, 3]; v = ((np.einsum("nkij,nkj->nki", A[D["i"]], D["p"][:, None] - HEAD[D["i"]]) + b[D["i"]]) * D["w"][..., None]).sum(1)
    q = np.stack(((v - eye) @ r, (v - eye) @ u, (v - eye) @ f), 1); x = q[:, 0] / q[:, 2] * F + W / 2; y = H / 2 - q[:, 1] / q[:, 2] * F; nv = np.zeros_like(v); tn = np.cross(v[T[:, 1]] - v[T[:, 0]], v[T[:, 2]] - v[T[:, 0]]); [np.add.at(nv, T[:, i], tn) for i in range(3)]; nv /= np.linalg.norm(nv, axis=1, keepdims=True) + 1e-12
    X, Y, Z = x[T], y[T], q[:, 2][T]; ok = (Z.min(1) > float(os.environ.get("NEAR", .05))) & (X.max(1) > 0) & (X.min(1) < W) & (Y.max(1) > 0) & (Y.min(1) < H); t = np.nonzero(ok)[0]; e = np.maximum(np.maximum(np.hypot(X[t, 0] - X[t, 1], Y[t, 0] - Y[t, 1]), np.hypot(X[t, 1] - X[t, 2], Y[t, 1] - Y[t, 2])), np.hypot(X[t, 2] - X[t, 0], Y[t, 2] - Y[t, 0])); n_ = np.clip(np.ceil(e * 1.5), 1, 90).astype(int); best = np.full(W * H, 1e9); img = np.full((W * H, 3), .30); L = np.array((.45, .45, .77)); L2 = np.array((-.7, -.5, .3))
    for n in np.unique(n_):
        s = t[n_ == n]; i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); k = i + j <= n; w = np.stack((i[k], j[k], n - i[k] - j[k]), 1) / n
        for s in np.array_split(s, max(1, len(s) * len(w) // 3000000 + 1)):
            px = (X[s] @ w.T).astype(int).ravel(); py = (Y[s] @ w.T).astype(int).ravel(); z = (Z[s] @ w.T).ravel(); g = np.nonzero((px >= 0) & (px < W) & (py >= 0) & (py < H))[0]; pos = py[g] * W + px[g]; z = z[g]; o = np.argsort(-z, kind="stable"); pos, z, g = pos[o], z[o], g[o]; last = np.zeros(W * H, int) - 1; last[pos] = np.arange(len(pos)); h = last[last >= 0]; better = z[h] < best[pos[h]]; h = h[better]; gg = g[h]; ti, wi = s[gg // len(w)], w[gg % len(w)]; nn = (nv[T[ti]] * wi[..., None]).sum(1); nn /= np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12; back = (nn @ f) > .15
            shade = .16 + .80 * np.clip(nn @ L, 0, 1) + .30 * np.clip(nn @ L2, 0, 1); c = col[ti] * shade[:, None]; c[back] = (.75, .05, .55); img[pos[h]] = c; best[pos[h]] = z[h]                # pink: one looks at the inside
    pics.append(img.reshape(H, W, 3))
peek.png(out, np.concatenate(pics, 1))
