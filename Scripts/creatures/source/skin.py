"""Skin that holds up from close by. Everything works on points in metres (n, 3) on the body, so it follows the body and has no seams.
Relief is in metres (+ outward), masks are 0..1."""
import numpy as np
from sdf import noise

N = lambda q, size, seed=0: noise(q[:, 0], q[:, 1], q[:, 2], size, seed)
ridge = lambda n, w: np.clip(1 - np.abs(n) / w, 0, 1)
step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
mix = lambda a, b, t: a + (b - a) * t[:, None]
C = lambda *c: np.array(c, np.float32)[None]
warp = lambda q, size, much, seed: q + np.stack([N(q, size, seed + i) for i in range(3)], 1).astype(np.float32) * np.float32(much)


def cells(q, size, seed=0):
    """Distance to the middle of the nearest cell, and to the border between cells, both in cell sizes."""
    r = np.random.default_rng(seed + 900).uniform(0.12, 0.88, (4096, 3)).astype(np.float32); p = q / np.float32(size) + 200; i = np.floor(p - 0.5).astype(np.int32); a = np.full(len(q), 9.0, np.float32); b = a.copy()
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                c = i + np.array((dx, dy, dz), np.int32); h = ((c[:, 0] * 73856093) ^ (c[:, 1] * 19349663) ^ (c[:, 2] * 83492791)) & 4095; d = c + r[h] - p; d = np.sqrt((d * d).sum(1)); b = np.where(d < a, a, np.minimum(b, d)); a = np.minimum(a, d)
    return a, b - a


def grain(q, size=0.0011, deep=1.0, seed=0):
    """Pores, and the net of fine lines between them that all skin has."""
    a, e = cells(q, size, seed); a2, e2 = cells(warp(q, size * 6, size * 1.2, seed + 40), size * 2.3, seed + 1)
    return deep * (-np.exp(-(a / 0.24) ** 2) * 0.000052 - np.exp(-(e / 0.11) ** 2) * 0.000020 - np.exp(-(e2 / 0.10) ** 2) * 0.000060 + N(q, size * 0.55, seed + 2) * 0.000014)


def wrinkles(q, along, size, deep, seed=0, long=5.0, width=0.5):
    """Creases across the direction 'along' (one for all points, or one for each): long and thin, never quite parallel."""
    along = np.broadcast_to(np.asarray(along, np.float32), q.shape); w = warp(q, size * 5, size * 1.3, seed + 50); s = (w * along).sum(1, keepdims=True); p = (w - along * s) / long + along * s
    return -(ridge(N(p, size, seed), width) ** 3 * (0.55 + 0.45 * N(q, size * 7, seed + 3)) + 0.45 * ridge(N(p, size * 0.47, seed + 4), width) ** 3) * deep


def vessels(q, size, width=0.05, seed=0):
    """Branching lines: large ones are veins, small ones the tiny red vessels under thin skin."""
    w = warp(q, size * 0.8, size * 0.22, seed + 60); a = ridge(N(w, size, seed), width); b = ridge(N(w, size * 0.45, seed + 1), width * 1.3) * step(-0.15, 0.35, N(q, size * 1.6, seed + 2)); return np.maximum(a, 0.7 * b)


def spots(q, size, much=0.25, seed=0):
    """Moles and blotches: few, uneven in size."""
    a, _ = cells(warp(q, size * 0.5, size * 0.12, seed + 70), size, seed + 5); return step(much, much * 0.45, a + 0.20 * N(q, size * 0.3, seed + 6)) * step(0.0, 0.5, N(q, size * 2.2, seed + 7))


def near_line(q, line, reach=0.03):
    """Distance to a line of points, and how far along it (in metres). Points further off than reach are left out, to save time."""
    line = np.asarray(line, np.float32); best = np.full(len(q), 9.0, np.float32); where = np.zeros(len(q), np.float32); gone = 0.0; close = np.nonzero(((q > line.min(0) - reach) & (q < line.max(0) + reach)).all(1))[0]; x = q[close]
    for a, b in zip(line, line[1:]):
        c = b - a; n = float(np.linalg.norm(c)); k = np.nonzero((np.abs(x - (a + b) / 2) < reach + n / 2).all(1))[0]
        if len(k): p = x[k]; t = np.clip((p - a) @ c / (n * n), 0, 1); d = np.linalg.norm(p - a - t[:, None] * c, axis=1); i = close[k]; near = d < best[i]; best[i[near]] = d[near]; where[i[near]] = gone + t[near] * n
        gone += n
    return best, where, gone


def scars(q, lines, width=0.0032, stitch=0.0085, seed=0):
    """Old cuts: a raised, shiny seam with puckered sides; with stitches where stitch > 0. Gives relief, scar mask, stitch mask."""
    h = np.zeros(len(q), np.float32); m = h.copy(); s = h.copy()
    for i, line in enumerate(lines):
        d, t, n = near_line(q + 0.0012 * N(q, 0.006, seed + i)[:, None].astype(np.float32), line); ends = step(0, 0.012, t) * step(n, n - 0.012, t); w = width * (0.75 + 0.45 * N(q, 0.014, seed + 20 + i)); a = np.exp(-(d / w) ** 2) * ends
        h += a * 0.00060 - np.exp(-((d - 2.0 * w) / (0.9 * w)) ** 2) * ends * 0.00032; m = np.maximum(m, np.maximum(a, 0.45 * np.exp(-(d / (2.6 * w)) ** 2) * ends))
        if stitch: k = np.abs((t / stitch) % 1 - 0.5); c = step(0.13, 0.05, k) * step(3.4, 2.8, d / w) * ends; s = np.maximum(s, c); h -= c * 0.00030 - np.exp(-((d / w - 3.0) / 0.45) ** 2) * step(0.16, 0.05, k) * ends * -0.00035
    return h, m, s
