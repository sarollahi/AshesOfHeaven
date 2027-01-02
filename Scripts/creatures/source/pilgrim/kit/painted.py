"""The finished figure with its painted skin, in seconds and without Blender: colour, relief, gloss, openness, four lamps, no cast shadows.
painted.py FOLDER OUT WIDTHxHEIGHT EYE TO LENS CLIP:frame ..."""
import sys, os; folder, out, size, eye, to, lens, *shots = sys.argv[1:]; sys.path[:0] = [os.path.abspath(folder), os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")]
import numpy as np, subprocess, peek; from skeleton import HEAD
v3 = lambda s: np.array([float(x) for x in s.split(",")]); W0, H0 = (int(x) for x in size.split("x")); W, H = W0 * 2, H0 * 2; eye, to = v3(eye), v3(to); D = np.load(f"{folder}/figure.npz"); C = np.load(f"{folder}/clips.npz"); T, UV, slot = D["t"], D["uv"], D["m"]; f = to - eye; f = f / np.linalg.norm(f); r = np.cross(f, (0, 0, 1)); r /= np.linalg.norm(r); u = np.cross(r, f); F = max(W, H) * float(lens) / 36; pics = []
def picture(s, k):
    p = f"{folder}/maps/{s}-{k}.png"
    if not os.path.exists(p): return np.full((4, 4, 3), (128, 128, 255) if k == "normal" else (255, 150, 0) if k == "orm" else (110, 100, 95), np.uint8)
    got = subprocess.run(["/usr/bin/python3", "-I", "-c", "import sys; from PIL import Image; Image.MAX_IMAGE_PIXELS = None; i = Image.open(sys.argv[1]).convert('RGB'); sys.stdout.buffer.write(i.width.to_bytes(4, 'little') + i.height.to_bytes(4, 'little') + i.tobytes())", p], capture_output=True, check=True).stdout; w_, h_ = (int.from_bytes(got[j:j + 4], "little") for j in (0, 4)); return np.frombuffer(got, np.uint8, offset=8).reshape(h_, w_, 3)
def norm(a): return a / (np.linalg.norm(a, axis=-1, keepdims=True) + 1e-9)
for a in shots:
    n, k = a.split(":"); M = C[n][int(k)]; A, b = M[:, :3, :3], M[:, :3, 3]; I_ = D["i"]; v = ((np.einsum("nkij,nkj->nki", A[I_], D["p"][:, None] - HEAD[I_]) + b[I_]) * D["w"][..., None]).sum(1); q = np.stack(((v - eye) @ r, (v - eye) @ u, (v - eye) @ f), 1); x = q[:, 0] / q[:, 2] * F + W / 2; y = H / 2 - q[:, 1] / q[:, 2] * F; nv = np.zeros_like(v); e1, e2 = v[T[:, 1]] - v[T[:, 0]], v[T[:, 2]] - v[T[:, 0]]; tn = np.cross(e1, e2)
    for i in range(3): np.add.at(nv, T[:, i], tn)
    nv = norm(nv); d1, d2 = UV[:, 1] - UV[:, 0], UV[:, 2] - UV[:, 0]; det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]; sg = np.where(det < 0, -1., 1.); det = np.where(np.abs(det) < 1e-12, 1e-12, det); tg = (e1 * d2[:, 1:] - e2 * d1[:, 1:]) / det[:, None]
    X, Y, Z = x[T], y[T], q[:, 2][T]; facing = ((v[T[:, 0]] - eye) * tn).sum(1) < 0; ok = facing & (Z.min(1) > .05) & (X.max(1) > 0) & (X.min(1) < W) & (Y.max(1) > 0) & (Y.min(1) < H); t = np.nonzero(ok)[0]; e = np.maximum(np.maximum(np.hypot(X[t, 0] - X[t, 1], Y[t, 0] - Y[t, 1]), np.hypot(X[t, 1] - X[t, 2], Y[t, 1] - Y[t, 2])), np.hypot(X[t, 2] - X[t, 0], Y[t, 2] - Y[t, 0])); n_ = np.clip(np.ceil(e * 1.25), 1, 160).astype(int); best = np.full(W * H, 1e9); tri = np.full(W * H, -1); bar = np.zeros((W * H, 3), np.float32)
    for n in np.unique(n_):
        s = t[n_ == n]; i, j = np.meshgrid(np.arange(n + 1), np.arange(n + 1)); g = i + j <= n; w = np.stack((i[g], j[g], n - i[g] - j[g]), 1).astype(np.float32) / n
        for s in np.array_split(s, max(1, len(s) * len(w) // 3000000 + 1)):
            px = (X[s] @ w.T).astype(int).ravel(); py = (Y[s] @ w.T).astype(int).ravel(); z = (Z[s] @ w.T).ravel(); g = np.nonzero((px >= 0) & (px < W) & (py >= 0) & (py < H))[0]; pos = py[g] * W + px[g]; z = z[g]; o = np.argsort(-z, kind="stable"); pos, z, g = pos[o], z[o], g[o]; last = np.full(W * H, -1); last[pos] = np.arange(len(pos)); h = last[last >= 0]; h = h[z[h] < best[pos[h]]]; best[pos[h]] = z[h]; tri[pos[h]] = s[g[h] // len(w)]; bar[pos[h]] = w[g[h] % len(w)]
    img = np.zeros((W * H, 3)); img[:] = (.006, .008, .011); seen = np.nonzero(tri >= 0)[0]
    for name in np.unique(slot[tri[seen]]):
        g = seen[slot[tri[seen]] == name]; ti, wi = tri[g], bar[g]
        if name == "glow": img[g] = np.array((.36, .66, 1.)) * 5; continue
        uv = (UV[ti] * wi[..., None]).sum(1); N = norm((nv[T[ti]] * wi[..., None]).sum(1)); P = (v[T[ti]] * wi[..., None]).sum(1); tx = norm(tg[ti] - N * (tg[ti] * N).sum(1, keepdims=True)); ty = np.cross(N, tx) * sg[ti][:, None]
        def look(k): m = picture(name, k); h_, w_ = m.shape[:2]; return m[np.clip(((1 - uv[:, 1]) * h_).astype(int), 0, h_ - 1), np.clip((uv[:, 0] * w_).astype(int), 0, w_ - 1)].astype(np.float32) / 255
        c = look("color") ** 2.2; orm = look("orm"); m = look("normal") * 2 - 1; N = norm(tx * m[:, :1] + ty * m[:, 1:2] + N * m[:, 2:]); V = norm(eye - P); ao = orm[:, :1]; c = c * (1 - .75 * (1 - ao)); al = np.maximum(orm[:, 1:2], .12) ** 2; skin = name in ("body", "head", "trunk", "arm", "arms", "strands"); L_ = c * np.array((.020, .026, .036)) * ao * (1 + N[:, 2:]) 
        for at, power, hue in (((1.9, 1.9, 2.7), 120, (1, .92, .82)), ((-2.3, -1.7, 2.3), 300, (.50, .70, 1)), ((-1.8, 2.5, 1.5), 110, (.55, .75, 1)), ((1.5, -2.2, .7), 46, (1, .10, .045))):
            d = np.array(at) - P; l2 = (d * d).sum(1, keepdims=True); d = d / np.sqrt(l2); nl = (N * d).sum(1, keepdims=True); hv = norm(d + V); nh = np.clip((N * hv).sum(1, keepdims=True), 0, 1); vh = np.clip((V * hv).sum(1, keepdims=True), 0, 1); nvv = np.clip((N * V).sum(1, keepdims=True), .05, 1); wrap = np.clip((nl + np.array((.30, .12, .07))) / (1 + np.array((.30, .12, .07))), 0, 1) if skin else np.clip(nl, 0, 1); nlc = np.clip(nl, 0, 1); k_ = al / 2; spec = al * al / (np.pi * (nh * nh * (al * al - 1) + 1) ** 2 + 1e-7) * (.04 + .96 * (1 - vh) ** 5) / (4 * (nlc * (1 - k_) + k_) * (nvv * (1 - k_) + k_)); L_ = L_ + power / (4 * np.pi ** 2 * l2) * np.array(hue) * (c * wrap + spec * np.pi * nlc * np.clip(ao * 1.6, 0, 1)) * (.35 + .65 * ao)
        img[g] = L_
    z = img.reshape(H, W, 3) * 1.15; z = np.clip(z, 0, 8); z = z.reshape(H0, 2, W0, 2, 3).mean((1, 3)); z = z * (2.51 * z + .03) / (z * (2.43 * z + .59) + .14); pics.append(np.clip(z, 0, 1) ** (1 / 2.2))
peek.png(out, np.concatenate(pics, 1))
