"""Draws a Field straight from its distances, without Blender: quick clay pictures to judge a shape."""
import numpy as np, zlib, struct


def png(path, a):
    a = (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8); h, w = a.shape[:2]
    raw = b"".join(b"\0" + a[i].tobytes() for i in range(h))
    c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + c(b"IDAT", zlib.compress(raw, 4)) + c(b"IEND", b""))


def sample(f, p, mirror=True):
    """The distance at the points p (n, 3), smoothly between the grid's places."""
    q = p.astype(np.float32).copy()
    if mirror: q[:, 1] = np.abs(q[:, 1])
    g = (q - f.low.astype(np.float32)) / f.h; n = f.n
    out = np.full(len(p), f.reach, np.float32)
    ok = ((g >= 0) & (g < n - 1.001)).all(1); g = g[ok]; i = g.astype(np.int32); t = g - i
    k = (i[:, 0] * n[1] + i[:, 1]) * n[2] + i[:, 2]; d = f.d.ravel(); a, b = n[1] * n[2], n[2]
    z = lambda o: d[k + o] * (1 - t[:, 2]) + d[k + o + 1] * t[:, 2]
    y = lambda o: z(o) * (1 - t[:, 1]) + z(o + b) * t[:, 1]
    out[ok] = y(0) * (1 - t[:, 0]) + y(a) * t[:, 0]
    return out


def normal(f, p, e=None):
    e = e or f.h * 0.9; o = np.zeros_like(p)
    for i in range(3):
        s = np.zeros(3, np.float32); s[i] = e; o[:, i] = sample(f, p + s) - sample(f, p - s)
    return o / (np.linalg.norm(o, axis=1, keepdims=True) + 1e-9)


def draw(f, eye, to, size=(480, 600), lens=60, lights=None, steps=110):
    w, h = size; eye, to = np.array(eye, float), np.array(to, float)
    z = to - eye; z /= np.linalg.norm(z); x = np.cross(z, (0, 0, 1)); x /= np.linalg.norm(x); y = np.cross(x, z)
    u, v = np.meshgrid((np.arange(w) + 0.5 - w / 2) / max(w, h) * 36 / lens, (h / 2 - np.arange(h) - 0.5) / max(w, h) * 36 / lens)
    r = (z + u[..., None] * x + v[..., None] * y).reshape(-1, 3); r /= np.linalg.norm(r, axis=1, keepdims=True); r = r.astype(np.float32)
    lo, hi = f.low.copy(), f.low + (f.n - 1) * f.h; lo[1] = -hi[1]
    with np.errstate(divide="ignore", invalid="ignore"): a, b = (lo - eye) / r, (hi - eye) / r
    near, far = np.minimum(a, b).max(1), np.maximum(a, b).min(1)
    t = np.maximum(near, 0) + 1e-4; live = np.nonzero(far > t)[0]; hit = np.zeros(len(r), bool); reach = f.reach * 0.95
    e32 = eye.astype(np.float32)
    for _ in range(steps):
        d = np.minimum(sample(f, e32 + r[live] * t[live, None].astype(np.float32)), reach)
        done = d < f.h * 0.12; hit[live[done]] = True; t[live] += np.where(done, 0, np.maximum(d * 0.92, f.h * 0.1)); live = live[~done & (t[live] < far[live])]
        if not len(live): break
    img = np.ones((len(r), 3), np.float32) * (0.045, 0.05, 0.06); i = np.nonzero(hit)[0]; p = e32 + r[i] * t[i, None].astype(np.float32); n = normal(f, p)
    ao = np.ones(len(i), np.float32)
    for s in (2, 5, 11, 20): q = min(s * f.h, reach); ao *= np.clip(0.35 + 0.65 * np.maximum(sample(f, p + n * q), 0) / q, 0, 1) ** 0.6
    c = np.full((len(i), 3), 0.035, np.float32) * ao[:, None] * (1 + n[:, 2:3] * 0.5)
    for at, power, color in lights or (((0.5, 0.5, 0.45), 1.0, (1, 0.95, 0.88)), ((0.15, -0.9, 0.2), 0.45, (0.55, 0.72, 1))):
        l = np.array(at, np.float32) + to.astype(np.float32) - p; far_l = np.linalg.norm(l, axis=1, keepdims=True); l /= far_l
        sh = np.ones(len(i), np.float32); s = np.full(len(i), f.h * 3, np.float32)
        for _ in range(26):
            d = sample(f, p + n * f.h + l * s[:, None]); sh = np.minimum(sh, np.where(d >= reach * 0.95, 1, np.clip(d / s * 9 + 0.1, 0, 1))); s += np.clip(d, f.h * 1.5, reach)
        lam = np.clip((n * l).sum(1), 0, 1); hv = l - r[i]; hv /= np.linalg.norm(hv, axis=1, keepdims=True); sp = np.clip((n * hv).sum(1), 0, 1) ** 40 * 0.18
        c += ((lam * 0.42 + sp * (lam > 0)) * sh * (0.4 + 0.6 * ao) * power)[:, None] * np.array(color, np.float32)
    img[i] = c; img = 1 - np.exp(-img * 2.2); return (img ** (1 / 2.2)).reshape(h, w, 3)


def sheet(f, path, views, size=(480, 600), lens=60, lights=None):
    png(path, np.concatenate([draw(f, a, b, size, lens, lights) for a, b in views], 1))
