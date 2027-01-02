"""Paints the maps of any mesh straight from its fine shape. A subject gives: fine(x), air(x), aux(q), relief(q, aux) and shade(q, n, ao, dent, edge, h, aux).
All places are in metres. Writes <out>_{color,normal,orm,glow}.png ; orm = occlusion, roughness, metal."""
import os, struct, time, zlib, numpy as np, peek
from multiprocessing import Pool
from zlib import crc32


def raster(uv, S):
    p = uv * (S, S); lo = np.floor(p.min(1) - 0.5).astype(int); size = (np.ceil(p.max(1) + 0.5).astype(int) - lo).max(1); who = np.full(S * S, -1, np.int32); bar = np.zeros((S * S, 2), np.float32)
    for a, b in zip((0, 3, 5, 8, 12, 18, 28, 45, 80, 160, 400), (3, 5, 8, 12, 18, 28, 45, 80, 160, 400, 5000)):
        group = np.nonzero((size > a) & (size <= b))[0]; w = min(b, int(size.max()))
        for g in np.array_split(group, max(1, len(group) * w * w // 3000000 + 1)) if len(group) else ():
            gx, gy = np.meshgrid(np.arange(w), np.arange(w)); px = lo[g, 0, None] + gx.ravel(); py = lo[g, 1, None] + gy.ravel(); x, y = px + 0.5, py + 0.5; q = p[g]
            d = ((q[:, 1, 1] - q[:, 2, 1]) * (q[:, 0, 0] - q[:, 2, 0]) + (q[:, 2, 0] - q[:, 1, 0]) * (q[:, 0, 1] - q[:, 2, 1]))[:, None]; d = np.where(np.abs(d) < 1e-9, 1e-9, d)
            u = ((q[:, 1, 1] - q[:, 2, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 2, 0] - q[:, 1, 0])[:, None] * (y - q[:, 2, 1, None])) / d; v = ((q[:, 2, 1] - q[:, 0, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 0, 0] - q[:, 2, 0])[:, None] * (y - q[:, 2, 1, None])) / d
            ok = (u > -0.002) & (v > -0.002) & (u + v < 1.002) & (px >= 0) & (py >= 0) & (px < S) & (py < S); r, c = np.nonzero(ok); k = py[r, c] * S + px[r, c]; who[k] = g[r]; bar[k, 0] = u[r, c]; bar[k, 1] = v[r, c]
    return who, bar


unit = lambda a: a / (np.linalg.norm(a, axis=1, keepdims=True) + 1e-9)
u8 = lambda a: (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8)


def one(job):
    k, who, bar = job; M, s, e, d = WORK; t = M["t"][who]; b = np.column_stack((bar, 1 - bar.sum(1))).astype(np.float32)[..., None]; p = (M["v"][t] * b).sum(1); n = unit((M["n"][t] * b).sum(1)); tan = (M["tan"][who] * b).sum(1); tan = unit(tan - n * (tan * n).sum(1, keepdims=True)); bit = np.cross(n, tan) * M["sign"][who][:, :1]
    slope = lambda x: unit(np.stack([s.fine(x + a) - s.fine(x - a) for a in np.eye(3, dtype=np.float32) * e], 1)); q = p.copy()
    for _ in range(2): q -= slope(q) * np.clip(s.fine(q), -0.004, 0.004)[:, None]
    f = slope(q); f = np.where((f * n).sum(1, keepdims=True) < 0.1, n, f).astype(np.float32); q = q.astype(np.float32); ao = np.ones(len(q), np.float32)
    for r in (0.004, 0.010, 0.022): ao *= 0.42 + 0.58 * np.clip(s.air(q + f * r) / r, 0, 1)
    dent, edge = np.clip(s.fine(q + f * 0.005) / 0.005, 0, 1), np.clip(-s.fine(q - f * 0.0045) / 0.0045, 0, 1); aux = s.aux(q, f); h = s.relief(q, aux); color, rough, metal, glow = s.shade(q, f, ao, dent, edge, h, aux)
    t2 = unit(tan - f * (tan * f).sum(1, keepdims=True)); b2 = np.cross(f, t2); g = unit(f - t2 * ((s.relief(q + t2 * d, aux) - h) / d)[:, None] - b2 * ((s.relief(q + b2 * d, aux) - h) / d)[:, None]); nt = np.stack([(g * a).sum(1) for a in (tan, bit, n)], 1); nt[:, 2] = np.maximum(nt[:, 2], 0.05); nt = unit(nt)
    color = np.clip(color, 0.002, 0.92); srgb = np.where(color < 0.0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - 0.055); return k, u8(srgb), u8(nt * 0.5 + 0.5), u8(np.stack((ao, rough, metal), 1)), u8(glow)


def unpng(path):
    """Reads back what peek.png writes: eight bits, three colours, no filter."""
    b = open(path, "rb").read(); i, data = 8, []
    while i < len(b):
        n, kind = struct.unpack(">I4s", b[i:i + 8]); part = b[i + 8:i + 8 + n]; i += n + 12
        if kind == b"IHDR": w, h = struct.unpack(">II", part[:8])
        elif kind == b"IDAT": data.append(part)
    a = np.frombuffer(zlib.decompress(b"".join(data)), np.uint8).reshape(h, w * 3 + 1); assert not a[:, 0].any(), "another kind of png"; return a[:, 1:].reshape(h, w, 3)


def paint(M, subject, out, S=4096, e=0.001, d=0.0004, hands=3):
    global WORK; WORK = M, subject, e, d; t0 = time.time(); who, bar = raster(M["uv"], S); k = np.nonzero(who >= 0)[0]; pic = [np.zeros((S * S, 3), np.uint8) for _ in range(3)] + [np.zeros(S * S, np.uint8)]; pic[1][:] = (128, 128, 255)
    if os.environ.get("AGAIN"):                                                # keeps the older pictures and paints only what subject.again() names
        for i, name in enumerate(("color", "normal", "orm", "glow")): a = unpng(f"{out}_{name}.png")[::-1]; pic[i] = a.reshape(S * S, 3).copy() if i < 3 else a[..., 0].ravel().copy()
        bad = [x[subject.again((M["v"][M["t"][who[x]]] * np.column_stack((bar[x], 1 - bar[x].sum(1)))[..., None]).sum(1).astype(np.float32))] for x in np.array_split(k, 20)]; k = np.concatenate(bad)
    with Pool(hands) as pool:
        for j, *a in pool.imap_unordered(one, ((x, who[x], bar[x]) for x in np.array_split(k, max(3, len(k) // 250000)))):
            for o, v in zip(pic, a): o[j] = v
    near = np.arange(S * S).reshape(S, S); have = (who >= 0).reshape(S, S)
    for _ in range(6):
        for ax, sh in ((0, 1), (0, -1), (1, 1), (1, -1)): r, hr = np.roll(near, sh, ax), np.roll(have, sh, ax); take = ~have & hr; near[take] = r[take]; have |= take
    near = near.ravel(); sums = []
    for name, o in zip(("color", "normal", "orm", "glow"), pic):
        a = o[near].reshape(S, S, -1)[::-1]; a = np.repeat(a, 3, 2) if a.shape[2] == 1 else a; peek.png(f"{out}_{name}.png", a.astype(np.float32) / 255); sums.append(crc32(a.tobytes()))
    print("PAINT", os.path.basename(out), S, "dots", len(k), "sums", sums, round(time.time() - t0, 1), "s", flush=True)
