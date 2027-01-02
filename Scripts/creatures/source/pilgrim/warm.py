"""Which bone moves which bit of skin: every bone warms the skin nearest to it and the warmth spreads along the skin."""
import numpy as np


def edges(tri): e = np.vstack((tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]])); return np.unique(np.sort(e, 1), axis=0)


def to_bones(p, n, heads, tails, allowed=None):
    """Distance from every point to every bone; bones that lie outside, in front of the skin, count as further away."""
    D = np.empty((len(p), len(heads)), np.float32)
    for i, (a, b) in enumerate(zip(heads, tails)):
        e = b - a; t = np.clip((p - a) @ e / (e @ e + 1e-12), 0, 1); v = a + t[:, None] * e - p; d = np.linalg.norm(v, axis=1); D[:, i] = np.where((v * n).sum(1) > .25 * d, d * 2.5 + .02, d)
    return D if allowed is None else np.where(allowed, D, 9)


def spread(p, tri, heads, tails, allowed=None, soft=1., rounds=250):
    a, b, c = p[tri[:, 0]], p[tri[:, 1]], p[tri[:, 2]]; f = np.cross(b - a, c - a); n = np.zeros_like(p); [np.add.at(n, tri[:, i], f) for i in range(3)]; n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    D = to_bones(p, n, heads, tails, allowed); near = D.min(1); own = (D <= near[:, None] * 1.0001 + 1e-5).astype(np.float32); own /= own.sum(1, keepdims=True); H = (1 / soft / np.maximum(near, .004) ** 2)[:, None].astype(np.float32)
    e = edges(tri); h2 = (np.linalg.norm(p[e[:, 0]] - p[e[:, 1]], axis=1) ** 2).mean(); s = np.concatenate((e[:, 0], e[:, 1])); d = np.concatenate((e[:, 1], e[:, 0])); o = np.argsort(s, kind="stable"); s, d = s[o], d[o]; who, first, many = np.unique(s, return_index=True, return_counts=True); k = np.float32(2 / 3 / h2); val = np.zeros((len(p), 1), np.float32); val[who, 0] = many
    def A(x): y = (k * val + H) * x; y[who] -= k * np.add.reduceat(x[d], first, axis=0); return y
    B = H * own; M = 1 / (k * val + H); x = own.copy(); r = B - A(x); z = M * r; q = z.copy(); rz = (r * z).sum(0); stop = 1e-6 * np.maximum((B * M * B).sum(0), 1e-12)
    for i in range(rounds):
        Aq = A(q); al = rz / np.maximum((q * Aq).sum(0), 1e-20); x += al * q; r -= al * Aq; z = M * r; new = (r * z).sum(0)
        if (new < stop).all(): break
        q = z + (new / np.maximum(rz, 1e-20)) * q; rz = new
    x = np.clip(x, 0, 1); return x / (x.sum(1, keepdims=True) + 1e-9), i + 1
