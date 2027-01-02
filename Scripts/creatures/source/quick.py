"""Draws painted meshes without Blender: a fast look at skin, hair and movements. Part = dict(v, t, uv, n?, color, normal?, orm?, tint?, clear?, rough?)"""
import numpy as np, peek, zlib, struct
unit = lambda a: a / (np.linalg.norm(a, axis=-1, keepdims=True) + 1e-9); CACHE = {}


def picture(p):
    """Reads the plain pictures that our own painter writes."""
    if p not in CACHE:
        b = open(p, "rb").read(); i, data = 8, []; w, h, _, kind = struct.unpack(">IIBB", b[16:26])
        while i < len(b): n = struct.unpack(">I", b[i:i + 4])[0]; data += [b[i + 8:i + 8 + n]] if b[i + 4:i + 8] == b"IDAT" else []; i += n + 12
        c = {2: 3, 6: 4}[kind]; a = np.frombuffer(zlib.decompress(b"".join(data)), np.uint8).reshape(h, 1 + w * c); assert not a[:, 0].any(); CACHE[p] = a[:, 1:].reshape(h, w, c)[::-1]
    return CACHE[p]


def look(im, uv): h, w = im.shape[:2]; return im[np.clip((uv[:, 1] * h).astype(int), 0, h - 1), np.clip((uv[:, 0] * w).astype(int), 0, w - 1)].astype(np.float32) / 255


def normals(v, t): f = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); n = np.stack([np.bincount(t.ravel(), np.repeat(f[:, k], 3), len(v)) for k in range(3)], 1); return unit(n)


def fragments(p, z, W, H):
    lo = np.floor(p.min(1)).astype(int); size = (np.ceil(p.max(1)).astype(int) - lo).max(1) + 1; ok = (z.min(1) > 0.01) & (lo < (W, H)).all(1) & (p.max(1) > 0).all(1)
    for a, b in zip((0, 2, 3, 5, 8, 14, 25, 50, 120), (2, 3, 5, 8, 14, 25, 50, 120, 4000)):
        group = np.nonzero(ok & (size > a) & (size <= b))[0]; w = min(b, int(size[group].max())) if len(group) else 1
        for g in np.array_split(group, max(1, len(group) * w * w // 2000000 + 1)) if len(group) else ():
            gx, gy = np.meshgrid(np.arange(w), np.arange(w)); px = lo[g, 0, None] + gx.ravel(); py = lo[g, 1, None] + gy.ravel(); x, y = px + 0.5, py + 0.5; q = p[g]; d = ((q[:, 1, 1] - q[:, 2, 1]) * (q[:, 0, 0] - q[:, 2, 0]) + (q[:, 2, 0] - q[:, 1, 0]) * (q[:, 0, 1] - q[:, 2, 1]))[:, None]; d = np.where(np.abs(d) < 1e-9, 1e-9, d)
            u = ((q[:, 1, 1] - q[:, 2, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 2, 0] - q[:, 1, 0])[:, None] * (y - q[:, 2, 1, None])) / d; v = ((q[:, 2, 1] - q[:, 0, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 0, 0] - q[:, 2, 0])[:, None] * (y - q[:, 2, 1, None])) / d; r, c = np.nonzero((u >= 0) & (v >= 0) & (u + v <= 1) & (px >= 0) & (py >= 0) & (px < W) & (py < H)); u, v = u[r, c], v[r, c]; zi = u / z[g[r], 0] + v / z[g[r], 1] + (1 - u - v) / z[g[r], 2]
            yield py[r, c] * W + px[r, c], g[r], np.stack((u / z[g[r], 0], v / z[g[r], 1], (1 - u - v) / z[g[r], 2]), 1) / zi[:, None], 1 / zi


def draw(parts, path, size, eye, to, lens, lights, air=0.16, back=(0.10, 0.11, 0.13), over=2, gain=1.0):
    W, H = size[0] * over, size[1] * over; eye, to = np.array(eye, float), np.array(to, float); f = unit(to - eye); r = unit(np.cross(f, (0, 0, 1))); u = np.cross(r, f); k = lens / 36 * W; depth = np.full(W * H, 1e9); out = np.tile(np.array(back, np.float32), (W * H, 1))
    for P in parts:
        v, t = P["v"], P["t"]; n = P.get("n"); n = normals(v, t) if n is None else n; c = v - eye; z = c @ f; s = np.stack((W / 2 + (c @ r) / z * k, H / 2 - (c @ u) / z * k), 1); uv = P.get("uv"); im = picture(P["color"]) if isinstance(P.get("color"), str) else None; best = np.full(W * H, 1e9); who = np.full(W * H, -1, np.int64); bar = np.zeros((W * H, 3), np.float32)
        for px, tri, b, d in fragments(s[t], z[t], W, H):
            if P.get("clear"): keep = look(im, (uv[tri] * b[..., None]).sum(1))[:, 3] > 0.35; px, tri, b, d = px[keep], tri[keep], b[keep], d[keep]
            near = d < np.minimum(depth[px], best[px]); px, tri, b, d = px[near], tri[near], b[near], d[near]; o = np.argsort(-d, kind="stable"); best[px[o]] = d[o]; w = best[px] == d; who[px[w]] = tri[w]; bar[px[w]] = b[w]
        q = np.nonzero(who >= 0)[0]
        if not len(q): continue
        depth[q] = best[q]; T, b = who[q], bar[q][..., None]; pos = (v[t[T]] * b).sum(1); N = unit((n[t[T]] * b).sum(1)); view = unit(eye - pos); flip = (N * view).sum(1) < -0.15
        if P.get("clear"): N[flip] *= -1
        base = np.tile(np.array(P.get("tint", (1, 1, 1)), np.float32), (len(q), 1)); rough, metal, ao = np.full(len(q), P.get("rough", 0.5)), np.zeros(len(q)), np.ones(len(q))
        if uv is not None:
            w = (uv[T] * b).sum(1)
            if im is not None: base = base * look(im, w)[:, :3] ** 2.2
            if P.get("orm"): a = look(picture(P["orm"]), w); ao, rough, metal = a[:, 0], a[:, 1], a[:, 2]
            if P.get("normal"):
                e1, e2 = v[t[T, 1]] - v[t[T, 0]], v[t[T, 2]] - v[t[T, 0]]; d1, d2 = uv[T, 1] - uv[T, 0], uv[T, 2] - uv[T, 0]; det = d1[:, 0] * d2[:, 1] - d1[:, 1] * d2[:, 0]; det = np.where(np.abs(det) < 1e-12, 1e-12, det)[:, None]; ta = (e1 * d2[:, 1:] - e2 * d1[:, 1:]) / det; bi = (e2 * d1[:, :1] - e1 * d2[:, :1]) / det; ta = unit(ta - N * (ta * N).sum(1, keepdims=True)); sg = np.sign((np.cross(N, ta) * bi).sum(1, keepdims=True)); bi = np.cross(N, ta) * sg; m = look(picture(P["normal"]), w) * 2 - 1; N = unit(ta * m[:, :1] + bi * m[:, 1:2] + N * m[:, 2:])
        col = base * (1 - metal[:, None]) * air * (0.6 + 0.4 * N[:, 2:]) * ao[:, None]; F0 = 0.035 * (1 - metal[:, None]) + base * metal[:, None]; a2 = np.maximum(rough, 0.06) ** 4; nv = np.clip((N * view).sum(1), 0.02, 1); soft = np.array((0.34, 0.14, 0.09) if P.get("skin") else (0, 0, 0))
        for at, power, tone in lights: L = np.array(at) - pos; dd = np.linalg.norm(L, axis=1); L = L / dd[:, None]; raw = (N * L).sum(1); nl = np.clip(raw, 0, 1); h = unit(L + view); nh = np.clip((N * h).sum(1), 0, 1); D = a2 / (np.pi * (nh ** 2 * (a2 - 1) + 1) ** 2); g = 0.25 / np.maximum(nv * (1 - a2 ** 0.5) + a2 ** 0.5, 0.05); fr = F0 + (1 - F0) * ((1 - np.clip((h * view).sum(1), 0, 1)) ** 5)[:, None]; wrap = np.clip((raw[:, None] + soft) / (1 + soft), 0, 1); col = col + (base * (1 - metal[:, None]) / np.pi * wrap * (0.5 + 0.5 * ao[:, None]) + fr * (D * g * nl)[:, None]) * (power / dd ** 2)[:, None] * np.array(tone)
        out[q] = col + np.array(P.get("glow", (0, 0, 0)))
    c = out.reshape(H, W, 3)[:, :, :] * gain; c = c * (1 + c / 9) / (1 + c); c = c.reshape(size[1], over, size[0], over, 3).mean((1, 3)); im = np.clip(c, 0, 1) ** (1 / 2.2); path and peek.png(path, im.astype(np.float32)); return im
