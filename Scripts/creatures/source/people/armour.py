"""Armour and harness. Every plate is a shell that keeps a fixed distance from the body, cut out by an outline, with soft edges."""
import numpy as np
from sdf import curve, profile
from skin import near_line
V = lambda *p: np.array(p, float)


def outline(u, v, pts):
    """Signed distance to a closed outline in a plane (negative inside)."""
    p = np.asarray(pts, np.float32); d = np.full(np.broadcast(u, v).shape, 9.0, np.float32); inside = np.zeros(d.shape, bool)
    for a, b in zip(p, np.roll(p, -1, 0)):
        e = b - a; wu, wv = u - a[0], v - a[1]; t = np.clip((wu * e[0] + wv * e[1]) / (e @ e), 0, 1); d = np.minimum(d, np.hypot(wu - e[0] * t, wv - e[1] * t)); c = (a[1] > v) != (b[1] > v); inside ^= c & (u < (b[0] - a[0]) * (v - a[1]) / (b[1] - a[1] + 1e-12) + a[0])
    return np.where(inside, -d, d)


def both(a, b, k=0.004): m = np.maximum(k - np.abs(a - b), 0) / k; return np.maximum(a, b) + m * m * k * 0.25


class Smith:
    def __init__(s, c, bare, j): s.c, s.bare, s.j = c, bare, j

    def shell(s, low, high, region, gap=0.004, thick=0.007, soft=0.004, k=0.0015, swell=None):
        """region(x, y, z) is negative where the plate is."""
        b = s.c.box(low, high); x, y, z = s.c.at(b); B = s.bare[b]; g = gap + (swell(x, y, z) if swell else 0); d = both(np.abs(B - g - thick / 2) - thick / 2, np.broadcast_to(region(x, y, z), B.shape), soft); s.c.join(b, d.astype(np.float32), k)

    def front(s, pts, back=False, x0=0.0, **o):
        p = np.asarray(pts); self_ = (lambda x: x - x0) if back else (lambda x: x0 - x); s.shell((-0.22 if back else x0 - 0.02, -0.02, p[:, 1].min() - 0.02), (x0 + 0.02 if back else 0.22, p[:, 0].max() + 0.02, p[:, 1].max() + 0.02), lambda x, y, z: both(outline(np.abs(y), z, pts), self_(x), 0.006), **o)

    def limb(s, A, B, t0, t1, front, half, edge=None, **o):
        """A plate round a limb from A to B; front = the direction it looks to, half = how far it reaches round (degrees)."""
        A, B, n = V(*A), V(*B), V(*front); L = np.linalg.norm(B - A); u = (B - A) / L; n = n - u * (n @ u); n /= np.linalg.norm(n); m = np.cross(u, n); r = 0.15
        def region(x, y, z):
            X, Y, Z = x - A[0], y - A[1], z - A[2]; t = (X * u[0] + Y * u[1] + Z * u[2]); p = X * n[0] + Y * n[1] + Z * n[2]; q = X * m[0] + Y * m[1] + Z * m[2]; a = np.arctan2(q, p); w = np.hypot(p, q); q2 = np.abs(a) * np.minimum(w, 0.07); b = edge(a) if edge else 0; return both(both(t0 * L - t + b, t - t1 * L + b, 0.004), both(q2 - np.radians(half) * 0.05, w - r, 0.004), 0.008)
        s.shell(np.minimum(A, B) - 0.155, np.maximum(A, B) + 0.155, region, **o)

    def strap(s, pts, width=0.015, gap=0.002, thick=0.004, n=40):
        line = curve(pts, n); lo, hi = line.min(0) - 0.05, line.max(0) + 0.05; b = s.c.box(lo, hi); g = np.stack(np.meshgrid(*[a[i] for a, i in zip(s.c.axes, b)], indexing="ij"), -1); B = s.bare[b]; ok = (B > -0.004) & (B < 0.03); d = np.full(B.shape, 1.0, np.float32)
        q = g[ok]; e, _, _ = near_line(q, line, 0.045); h = np.sqrt(np.maximum(e * e - (B[ok] - 0) ** 2, 0)); d[ok] = both(np.abs(B[ok] - gap - thick / 2) - thick / 2, h - width, 0.002); s.c.join(b, d, 0.0008)

    def block(s, at, half, turn=0.0, r=0.004, k=0.001):
        """A box with round edges, turned about the upright axis."""
        at, half = V(*at), V(*half); w = half.max() * 1.5 + 0.01; b = s.c.box(at - w, at + w); x, y, z = s.c.at(b); X, Y = x - at[0], y - at[1]; co, si = np.cos(turn), np.sin(turn); u, v = X * co + Y * si, -X * si + Y * co; q = [np.abs(a) - e + r for a, e in zip((u, v, z - at[2]), half)]
        d = np.sqrt(sum(np.maximum(a, 0) ** 2 for a in q)) + np.minimum(np.maximum(np.maximum(q[0], q[1]), q[2]), 0) - r; s.c.join(b, d.astype(np.float32), k)


def soldier(c, bare, j, heavy=1.0, quinn=False):
    """The armour of the front: breastplate, belly lames, back, shoulders, arms, thighs, knees, shins, belt and harness."""
    s = Smith(c, bare, j); z5, zp = j["spine_05"][2], j["pelvis"][2]; S, E, H, T, K, A = (j[n] for n in ("upperarm_l", "lowerarm_l", "hand_l", "thigh_l", "calf_l", "foot_l")); W = 0.90 if quinn else 1.0
    s.front([(-0.02, z5 + 0.040), (0.050 * W, z5 + 0.062), (0.098 * W, z5 + 0.046), (0.138 * W, z5 - 0.030), (0.142 * W, z5 - 0.110), (0.082 * W, z5 - 0.165), (-0.02, z5 - 0.180)], gap=0.005, thick=0.010, swell=lambda x, y, z: 0.006 * np.exp(-(y / 0.022) ** 2) + 0.005 * np.exp(-((z - z5 + 0.055) / 0.030) ** 2))
    s.front([(0.016, z5 + 0.018), (0.050 * W, z5 + 0.038), (0.088 * W, z5 + 0.024), (0.120 * W, z5 - 0.036), (0.110 * W, z5 - 0.078), (0.045 * W, z5 - 0.088), (0.016, z5 - 0.070)], gap=0.0145, thick=0.0055, swell=lambda x, y, z: 0.006 * np.exp(-(y / 0.022) ** 2) + 0.005 * np.exp(-((z - z5 + 0.055) / 0.030) ** 2))
    for i in range(4):
        a, b = z5 - 0.178 - 0.050 * i, z5 - 0.238 - 0.050 * i; w = (0.112, 0.104, 0.102, 0.108)[i] * W; s.front([(-0.02, a - 0.010), (w * 0.5, a), (w, a + 0.012), (w * 1.04, b + 0.020), (w * 0.5, b + 0.004), (-0.02, b - 0.010)], gap=0.0035 + 0.0016 * (3 - i), thick=0.0065)
    s.front([(-0.02, z5 + 0.050), (0.085 * W, z5 + 0.045), (0.135 * W, z5 - 0.040), (0.105 * W, z5 - 0.160), (0.030, z5 - 0.215), (-0.02, z5 - 0.215)], back=True, x0=-0.03, gap=0.005, thick=0.009, swell=lambda x, y, z: 0.007 * np.exp(-(y / 0.016) ** 2))
    for i in range(6): s.front([(-0.02, z5 - 0.205 - 0.036 * i), (0.024, z5 - 0.209 - 0.036 * i), (0.031, z5 - 0.222 - 0.036 * i), (0.022, z5 - 0.240 - 0.036 * i), (-0.02, z5 - 0.244 - 0.036 * i)], back=True, x0=-0.03, gap=0.006, thick=0.008)
    u = (E - S) / np.linalg.norm(E - S); out = V(-0.10, 0.72, 0.55)                                                 # shoulders: three plates, each over the next
    for i, (o, r, a, b) in enumerate(((V(-0.002, 0.004, 0.010), 0.084, -0.085, 0.022), (V(0, 0.012, -0.004), 0.079, 0.012, 0.062), (V(0, 0.016, -0.010), 0.074, 0.052, 0.098))):
        m = S + o; r *= (0.90 if quinn else 1.0); bx = c.box(m - 0.15, m + 0.15); x, y, z = c.at(bx); X, Y, Z = x - m[0], y - m[1], z - m[2]; t = X * u[0] + Y * u[1] + Z * u[2]; q = np.sqrt((X * 0.94) ** 2 + Y ** 2 + Z ** 2 - 0.35 * np.clip(t, 0, 1) ** 2) - r; side = X * out[0] + Y * out[1] + Z * out[2]
        c.join(bx, both(np.abs(q) - 0.0042, both(both(a - t, t - b, 0.004), 0.004 - side - 0.018, 0.006), 0.005).astype(np.float32), 0.001)
        rim = np.maximum(np.abs(q - 0.002) - 0.0055, np.maximum(np.abs(t - b + 0.005) - 0.0045, -0.014 - side)); c.join(bx, rim.astype(np.float32), 0.003)
    s.limb(S, E, 0.52, 0.90, (-0.3, 1, 0.3), 95, gap=0.0035, thick=0.0060)
    s.limb(E, H, 0.16, 0.90, (-0.2, 1, 0.5), 172, gap=0.0035, thick=0.0060); s.limb(E, H, 0.10, 0.62, (-0.35, 1, 0.55), 74, lambda a: 0.018 * np.abs(a), gap=0.0100, thick=0.0060); s.limb(E, H, 0.60, 0.86, (-0.35, 1, 0.55), 62, gap=0.0090, thick=0.0055)
    for t in (0.24, 0.46, 0.72): s.limb(E, H, t, t + 0.055, (0, 1, 0.3), 179, gap=0.0105, thick=0.0038, soft=0.0015); p = E * (1 - t - 0.027) + H * (t + 0.027); s.block(p + V(0.040, -0.012, -0.014) * (0.96 if t < 0.5 else 0.82), (0.006, 0.010, 0.011), 0.2, 0.002)
    w = E; s.limb(S * 0.16 + E * 0.84, E * 0.80 + H * 0.20, 0.10, 0.95, (-1, 0.35, 0.1), 60, gap=0.0060, thick=0.0075)                                     # elbow
    k = j["middle_01_l"]; s.limb(H, k, 0.10, 0.95, (0.15, 1, 0.45), 62, gap=0.0030, thick=0.0045)                                                  # back of the hand
    s.limb(T, K, 0.16, 0.66, (0.75, 0.66, 0), 80, lambda a: 0.030 * np.abs(a) ** 1.5, gap=0.0055, thick=0.0085); s.limb(T, K, 0.23, 0.56, (0.75, 0.66, 0), 46, lambda a: 0.022 * np.abs(a), gap=0.0135, thick=0.0050)
    for t in (0.34, 0.56): s.limb(T, K, t, t + 0.050, (1, 0, 0), 179.5, gap=0.0018, thick=0.0040, soft=0.0015)
    s.limb(K + (0, 0, 0.075), K - (0, 0, 0.075), 0.06, 0.94, (1, 0.05, 0), 70, lambda a: 0.030 * np.abs(a) ** 2, gap=0.0080, thick=0.0090, swell=lambda x, y, z: 0.014 * np.exp(-((z - K[2]) / 0.036) ** 2)); s.limb(K, A, 0.17, 0.84, (1, 0.12, 0), 82, lambda a: 0.020 * np.abs(a) ** 2, gap=0.0050, thick=0.0085, swell=lambda x, y, z: 0.007 * np.exp(-((y - K[1] - 0.008) / 0.012) ** 2))
    for t in (0.30, 0.62): s.limb(K, A, t, t + 0.048, (1, 0, 0), 179.5, gap=0.0018, thick=0.0040, soft=0.0015)
    zb = zp + 0.062; s.shell((-0.2, -0.02, zb - 0.06), (0.22, 0.24, zb + 0.06), lambda x, y, z: np.abs(z - zb - 0.05 * x) - 0.021, gap=0.0060, thick=0.0065, soft=0.003); s.block((0.142 if not quinn else 0.128, 0, zb + 0.008), (0.009, 0.029, 0.025), 0, 0.004)        # belt, buckle
    for a, h, dz in ((0.62, 0.034, -0.030), (1.15, 0.040, -0.040), (1.75, 0.036, -0.034), (2.45, 0.040, -0.036)):
        R = np.array((0.128, 0.178)) * (0.95 if quinn else 1.0); p = V(np.cos(a) * R[0], np.sin(a) * R[1], zb + dz); n = np.arctan2(np.sin(a) / R[1], np.cos(a) / R[0]); s.block(p, (0.019, 0.027, h), n, 0.007); s.block(p + (0.003 * np.cos(n), 0.003 * np.sin(n), h * 0.55), (0.020, 0.0285, h * 0.45), n, 0.005); s.block(p + (0.022 * np.cos(n), 0.022 * np.sin(n), h * 0.18), (0.0035, 0.006, 0.009), n, 0.0015)
    s.shell((-0.12, -0.02, j["neck_01"][2] - 0.06), (0.14, 0.13, j["neck_01"][2] + 0.06), lambda x, y, z: both(np.abs(z - j["neck_01"][2] - 0.012 + 0.20 * x) - 0.026, x - 0.055 - 0.3 * np.abs(y), 0.004), gap=0.010, thick=0.0060)                            # the high collar, open in front
    s.strap([(0.10, 0.050 * W, z5 - 0.17), (0.11, 0.060 * W, z5 - 0.26), (0.11, 0.066 * W, zb)], 0.012); s.strap([(-0.09, 0.060, z5 - 0.20), (-0.085, 0.075, z5 - 0.28), (-0.08, 0.085, zb)], 0.012)
