"""Small tools for movements, shared by all figures."""
import numpy as np
from body import unit, V, mix
pi = np.pi; sin, cos = np.sin, np.cos


def turn(axis, deg):
    a = unit(np.asarray(axis, float)); r = np.radians(deg); K = np.array(((0, -a[2], a[1]), (a[2], 0, -a[0]), (-a[1], a[0], 0))); return np.eye(3) + sin(r) * K + (1 - cos(r)) * K @ K


def R(pitch=0., yaw=0., roll=0.): return turn((0, 0, 1), yaw) @ turn((0, 1, 0), pitch) @ turn((1, 0, 0), roll)     # pitch: forward, yaw: to the left, roll: to the right


def frame(d, n): d = unit(d); n = unit(n - d * (d @ n)); return np.stack((d, n, np.cross(d, n)), 1)


smooth = lambda t: (lambda x: x * x * x * (x * (6 * x - 15) + 10))(np.clip(t, 0, 1))
bump = lambda t, a, b, c: smooth((t - a) / (b - a)) * (1 - smooth((t - b) / (c - b)))


def keys(t, *ks):
    """Values at times, joined softly."""
    ks = sorted(ks, key=lambda k: k[0])
    if t <= ks[0][0]: return np.asarray(ks[0][1], float)
    for (a, x), (b, y) in zip(ks, ks[1:]):
        if t <= b: return np.asarray(x, float) + (np.asarray(y, float) - np.asarray(x, float)) * smooth((t - a) / (b - a))
    return np.asarray(ks[-1][1], float)


def wobble(t, seed, loops=(1, 2, 3, 5)):
    """A calm, endless unrest that closes after one round."""
    r = np.random.default_rng(seed); return sum(r.uniform(.4, 1) / l * sin(2 * pi * (l * t + r.uniform())) for l in loops) / 1.5


def flow(t, *ks, hit=None):
    """A flowing curve through the keys, without braking at each one and without overshooting. hit: at this key it arrives at full speed and stops dead."""
    x = np.array([k[0] for k in ks], float); y = np.array([np.atleast_1d(np.asarray(k[1], float)) for k in ks]); h = np.diff(x); s = np.diff(y, axis=0) / h[:, None]; m = np.zeros_like(y)
    for k in range(1, len(x) - 1):
        a, b = s[k - 1], s[k]; w1, w2 = 2 * h[k] + h[k - 1], h[k] + 2 * h[k - 1]; ok = a * b > 0; m[k][ok] = (w1 + w2) / (w1 / a[ok] + w2 / b[ok])
    k = int(np.clip(np.searchsorted(x, t, "right") - 1, 0, len(h) - 1)); u = float(np.clip((t - x[k]) / h[k], 0, 1)); m0, m1 = m[k], m[k + 1]
    if hit is not None: m1 = s[k] * 1.3 if k + 1 == hit else m1; m0 = m0 * 0 if k == hit else m0
    r = (2 * u ** 3 - 3 * u * u + 1) * y[k] + (u ** 3 - 2 * u * u + u) * h[k] * m0 + (3 * u * u - 2 * u ** 3) * y[k + 1] + (u ** 3 - u * u) * h[k] * m1; return r if np.ndim(ks[0][1]) else float(r[0])
