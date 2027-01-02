"""Real teeth in their gums, and a tongue; one set that fits every mouth. teeth.py (plain python) -> made/teeth_upper.npy, teeth_lower.npy, tongue.npy"""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np
from sdf import Field, curve, profile
WIDE = (0.0086, 0.0066, 0.0078, 0.0070, 0.0068, 0.0098, 0.0094); LOWW = (0.0054, 0.0060, 0.0069, 0.0071, 0.0072, 0.0106, 0.0102); TALL = (0.0100, 0.0088, 0.0098, 0.0082, 0.0076, 0.0070, 0.0066); THICK = (0.0060, 0.0054, 0.0068, 0.0082, 0.0086, 0.0102, 0.0100)


def arch(widths, a, b):
    """Places of the teeth along a half ellipse; zero is the place between the two front teeth."""
    t = np.linspace(0, np.pi / 2, 400); p = np.stack((a * np.cos(t) - a, b * np.sin(t)), 1); p = np.concatenate((p, np.stack((-a - np.linspace(0.0005, 0.025, 50), b + np.linspace(0, 0.001, 50)), 1))); s = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1)))); out = []; at = 0.0
    for w in widths: c = at + w / 2; q = np.array([np.interp(c, s, p[:, k]) for k in (0, 1)]); e = np.array([np.interp(c + 0.0005, s, p[:, k]) - np.interp(c - 0.0005, s, p[:, k]) for k in (0, 1)]); e /= np.linalg.norm(e); out.append((q, e)); at += w
    return out


def row(upper, h=0.00028):
    sgn = 1 if upper else -1; W = WIDE if upper else LOWW; A = arch(W, 0.0330 if upper else 0.0300, 0.0262 if upper else 0.0240); f = Field((-0.050, 0, -0.016), (0.008, 0.036, 0.016), h, 0.006); rng = np.random.default_rng(4 if upper else 9); pts = []
    for i, ((c, e), w) in enumerate(zip(A, W)):
        tall, th = TALL[i] * (1 if upper else 0.90), THICK[i]; out = np.array((e[1], -e[0])); lean = rng.normal(0, 0.03); low = rng.normal(0, 0.00025); s = f.box((c[0] - 0.012, c[1] - 0.012, -0.015), (c[0] + 0.012, c[1] + 0.012, 0.015)); x, y, z = f.at(s); X, Y = x - c[0], y - c[1]; u = X * e[0] + Y * e[1]; v = X * out[0] + Y * out[1]; t = (z * sgn - low) / tall            # t: 0 at the edge that bites, 1 at the gum
        u = u - lean * (z * sgn); half = w / 2 * (1.0 - 0.17 * np.clip(t - 0.15, 0, 1) ** 1.5 - 0.25 * np.clip(0.14 - t, 0, 0.3)); front = i < 3; deep = th / 2 * (np.interp(np.clip(t, 0, 1), (0, 0.35, 1), (0.30, 0.72, 1.0)) if front else 1.0); v2 = v + (0.0010 * (1 - np.clip(t, 0, 1)) if front else 0) + (0.0016 * np.clip(t, 0, 1.2) ** 2)
        q = (np.abs(u / half) ** 2.7 + np.abs(v2 / deep) ** 2.3) ** (1 / 2.5); d = (q - 1) * np.minimum(half, deep); cusp = 0 if front else 0.0007 * np.cos(u / w * 4 * np.pi) * np.cos(np.clip(v / th, -0.5, 0.5) * 2 * np.pi); tip = (0.0011 if i == 2 else 0) * (np.abs(u) / half) ** 1.5
        edge = np.maximum(-(z * sgn - low) + 0.0 + tip - cusp, z * sgn - tall - 0.004); k = 0.0011; w_ = np.maximum(k - np.abs(d - edge), 0) / k; d = np.maximum(d, edge) + w_ * w_ * k * 0.25; f.join(s, np.broadcast_to(d, f.d[s].shape).astype(np.float32), 0.0001); pts.append((c[0] - out[0] * 0.0022, c[1] - out[1] * 0.0022, sgn * (tall + 0.0016)))
    tooth = f.d.copy(); pts = [(pts[0][0], 0, pts[0][2])] + pts; q = np.array(pts); u = np.linspace(0, len(q) - 1, 30); line = np.stack([np.interp(u, np.arange(len(q)), q[:, k]) for k in range(3)], 1); line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4; f.tube(line, profile([0.0040, 0.0040, 0.0044, 0.0052, 0.0058], 30), 0.0009)
    for a, b in zip(A[:-1], A[1:]): m = (a[0] + b[0]) / 2; f.egg((m[0], m[1], sgn * 0.0078), (0.0016, 0.0016, 0.0026), 0.0008)                       # the gum between two teeth
    return f, tooth


def tongue(h=0.0006):
    f = Field((-0.050, 0, -0.012), (0.004, 0.026, 0.014), h, 0.008); f.egg((-0.012, 0, 0.000), (0.012, 0.0155, 0.0050), 0.004); f.egg((-0.028, 0, 0.0015), (0.018, 0.0185, 0.0075), 0.008); f.tube(((0.0, 0, 0.0062), (-0.036, 0, 0.0105)), 0.0006, 0.004, carve=True); return f


if __name__ == "__main__":
    from made import keep
    t = time.time()
    for n, u in (("teeth_upper", True), ("teeth_lower", False)): f, tooth = row(u); keep(n, f); np.save(os.path.join(HERE, "made", n + "_bare.npy"), tooth.astype(np.float32))
    keep("tongue", tongue()); print("TEETH", round(time.time() - t, 1), "s", flush=True)
