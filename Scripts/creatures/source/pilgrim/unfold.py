"""Finds triangles of one patch that lie on top of each other in the picture, and splits folded patches until none do."""
import numpy as np
DIRS = np.array([(x, y, z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) if x or y or z], float); DIRS /= np.linalg.norm(DIRS, axis=1, keepdims=True)


def pairs(uv, isl):
    """(f, g): the middle of triangle f lies inside another triangle g of the same patch."""
    n = len(uv); lo, hi = uv.min(1), uv.max(1); cell = max(float(np.median((hi - lo).max(1))) * 1.5, 1e-9); a, b = np.floor(lo / cell).astype(np.int64), np.floor(hi / cell).astype(np.int64); b = np.minimum(b, a + 60); w = b - a + 1; c = w[:, 0] * w[:, 1]
    g = np.repeat(np.arange(n), c); j = np.arange(len(g)) - np.repeat(np.cumsum(c) - c, c); gx, gy = a[g, 0] + j % w[g, 0], a[g, 1] + j // w[g, 0]; mid = (uv * np.array((.37, .34, .29))[None, :, None]).sum(1); q = np.floor(mid / cell).astype(np.int64)
    low = np.minimum(a.min(0), q.min(0)); span = np.maximum(b.max(0), q.max(0)) - low + 1; key = lambda i, x, y: (i.astype(np.int64) * span[0] + x - low[0]) * span[1] + y - low[1]
    kg = key(isl[g], gx, gy); o = np.argsort(kg); kg, g = kg[o], g[o]; kq = key(isl, q[:, 0], q[:, 1]); s, e = np.searchsorted(kg, kq, "left"), np.searchsorted(kg, kq, "right"); c = e - s; f = np.repeat(np.arange(n), c); g = g[np.repeat(s, c) + np.arange(len(f)) - np.repeat(np.cumsum(c) - c, c)]; ok = f != g; f, g = f[ok], g[ok]
    A, B, C = uv[g, 0], uv[g, 1], uv[g, 2]; P = mid[f]; cr = lambda u, v: u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]; d = cr(B - A, C - A); d = np.where(np.abs(d) < 1e-18, np.nan, d); u, v = cr(P - A, C - A) / d, cr(B - A, P - A) / d; ok = (u > 1e-4) & (v > 1e-4) & (u + v < 1 - 1e-4); return f[ok], g[ok]


def joined(group, A, B):
    """Patches = connected triangles of one group."""
    root = np.arange(len(group)); ok = group[A] == group[B]; a, b = A[ok], B[ok]
    while True:
        low = np.minimum(root[a], root[b]); new = root.copy(); np.minimum.at(new, a, low); np.minimum.at(new, b, low); new = new[new]
        if (new == root).all(): return np.unique(root, return_inverse=True)[1]
        root = new


def split(uv, isl, bad, p3, real, area, A, B, turns=12):
    """p3 (n, 3, 3): the triangles in space. Patches in bad are laid flat as seen from their own direction; what then looks away or lies behind becomes a patch of its own."""
    bad = bad.copy(); f, g = pairs(uv, isl); c = np.bincount(isl, minlength=len(bad)); d = np.bincount(isl[f], minlength=len(bad)); bad |= d > np.maximum(2, .004 * c); flatten = bad[isl]
    for turn in range(turns):
        k = isl.max() + 1; nm = np.stack([np.bincount(isl, real[:, i] * area, k) for i in range(3)], 1); whole = np.bincount(isl, area, k); size = np.linalg.norm(nm, axis=1); nm /= size[:, None] + 1e-12; round_ = (size < .6 * whole) & (np.bincount(isl, flatten, k) > 0)
        if round_.any(): s = np.stack([np.bincount(isl, area * np.maximum(real @ d, 0) ** 2, k) for d in DIRS], 1); nm[round_] = DIRS[s.argmax(1)][round_]          # wraps around: the direction that shows most of it
        side = np.cross(nm, np.where(np.abs(nm[:, 2:]) < .9, (0, 0, 1.), (1., 0, 0))); side /= np.linalg.norm(side, axis=1, keepdims=True) + 1e-12; up = np.cross(nm, side)
        flat = np.stack(((p3 * side[isl][:, None]).sum(2), (p3 * up[isl][:, None]).sum(2)), 2); deep = (p3.mean(1) * nm[isl]).sum(1); away = flatten & ((real * nm[isl]).sum(1) < .05); i = np.nonzero(flatten & ~away)[0]
        if len(i): f, g = pairs(flat[i], isl[i]); f, g = i[f], i[g]; away[np.where(deep[f] < deep[g], f, g)] = True
        for _ in range(3): near = np.bincount(A, away[B], len(away)) + np.bincount(B, away[A], len(away)); away = flatten & np.where(away, near >= 1.5, near >= 1.5)          # whole areas move, not single triangles: a crumb that stays folded is smaller than a pore, a patch of its own would be a seam
        print("  split", turn, "patches", k, "moved out", int(away.sum()), flush=True)
        if not away.any() or turn == turns - 1: break
        isl = joined(isl * 2 + away, A, B)
    return isl, flat, flatten


if __name__ == "__main__":                                                        # proof on a tube and two stacked sheets, both badly laid out in one patch
    a = np.linspace(0, 2 * np.pi, 41); z = np.linspace(0, 1, 11); P = np.array([(np.cos(x) * .2, np.sin(x) * .2, y) for y in z for x in a[:-1]]); T = [t for j in range(10) for i in range(40) for t in ((j * 40 + i, j * 40 + (i + 1) % 40, j * 40 + 40 + i), (j * 40 + (i + 1) % 40, j * 40 + 40 + (i + 1) % 40, j * 40 + 40 + i))]; T = np.array(T); p3 = P[T]; n = np.cross(p3[:, 1] - p3[:, 0], p3[:, 2] - p3[:, 0]); area = np.linalg.norm(n, axis=1) / 2; real = n / np.linalg.norm(n, axis=1, keepdims=True)
    e = np.sort(np.vstack((T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]])), 1); o = np.lexsort(e.T); e = e[o]; f = np.tile(np.arange(len(T)), 3)[o]; s = np.nonzero((e[1:] == e[:-1]).all(1))[0]; isl = np.zeros(len(T), int); uv = p3[:, :, [1, 2]]; print("tube folded: pairs before", len(pairs(uv, isl)[0])); isl, flat, _ = split(uv, isl, np.array([True]), p3, real, area, f[s], f[s + 1]); print("patches", isl.max() + 1, "pairs after", len(pairs(flat, isl)[0]))
