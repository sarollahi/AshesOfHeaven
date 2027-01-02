"""A human head, made from nothing but measures of the body. Metres; x forward, y left, z up, 0 between the eyes.
The large form goes through points that every head has (brow, cheekbone, corner of the jaw...); lids, nose, lips and ears are built on it."""
import numpy as np
from sdf import Field, curve, profile

MIDDLE = np.array((-0.085, 0, 0.0))
POINTS = np.array((
    (-0.095, 0, 0.118), (-0.045, 0, 0.108), (-0.016, 0, 0.078), (-0.002, 0, 0.050), (0.000, 0, 0.020), (-0.006, 0, 0.006), (-0.005, 0, -0.015), (-0.001, 0, -0.032),
    (0.003, 0, -0.045), (0.0035, 0, -0.054), (0.002, 0, -0.065), (-0.003, 0, -0.080), (-0.0015, 0, -0.096), (-0.011, 0, -0.110), (-0.035, 0, -0.107),
    (-0.185, 0, 0.0), (-0.192, 0, 0.035), (-0.165, 0, 0.090), (-0.160, 0, -0.045),
    (-0.009, 0.030, 0.050), (-0.033, 0.053, 0.050), (-0.022, 0.030, 0.080), (-0.060, 0.058, 0.082), (-0.095, 0.050, 0.104),
    (-0.0035, 0.018, 0.018), (-0.0095, 0.032, 0.0195), (-0.020, 0.046, 0.015), (-0.032, 0.055, 0.006), (-0.050, 0.0595, 0.025), (-0.072, 0.067, 0.030),
    (-0.110, 0.076, 0.045), (-0.110, 0.073, 0.000), (-0.150, 0.060, 0.050), (-0.152, 0.057, 0.000), (-0.135, 0.055, -0.045),
    (-0.016, 0.016, 0.000), (-0.0195, 0.032, 0.000), (-0.031, 0.048, 0.000), (-0.015, 0.020, -0.020), (-0.0165, 0.034, -0.020), (-0.027, 0.048, -0.017),
    (-0.014, 0.036, -0.032), (-0.027, 0.052, -0.028), (-0.050, 0.0635, -0.020), (-0.080, 0.0685, -0.012),
    (-0.008, 0.021, -0.038), (-0.007, 0.023, -0.050), (-0.017, 0.038, -0.050), (-0.033, 0.050, -0.050), (-0.060, 0.0585, -0.045), (-0.085, 0.062, -0.040),
    (0.001, 0.012, -0.055), (-0.006, 0.024, -0.066), (-0.018, 0.036, -0.070), (-0.037, 0.0465, -0.070), (-0.065, 0.0545, -0.067), (-0.088, 0.0575, -0.065),
    (-0.007, 0.014, -0.082), (-0.016, 0.027, -0.087), (-0.034, 0.039, -0.089), (-0.060, 0.0485, -0.086), (-0.083, 0.053, -0.080),
    (-0.0045, 0.011, -0.100), (-0.013, 0.020, -0.105), (-0.035, 0.032, -0.104), (-0.060, 0.042, -0.096), (-0.060, 0.020, -0.099)))
CALM = dict(nose=1.0, nose_wide=1.0, lips=1.0, age=0.3, ears=True, move=None)


class Form:
    """The large form: how far the skin is from the middle of the head, in every direction."""
    def __init__(self, points):
        p = np.vstack((points, points[points[:, 1] > 0] * (1, -1, 1))) - MIDDLE
        r = np.linalg.norm(p, axis=1); d = p / r[:, None]; n = len(p)
        k = np.linalg.norm(d[:, None] - d[None], axis=2) ** 3 + np.eye(n) * 2e-5
        q = np.hstack((np.ones((n, 1)), d)); a = np.block([[k, q], [q.T, np.zeros((4, 4))]])
        w = np.linalg.solve(a, np.concatenate((r, np.zeros(4))))
        self.step = np.pi / 360; lat = np.linspace(-np.pi / 2, np.pi / 2, 361); lon = np.linspace(0, np.pi, 361)
        la, lo = np.meshgrid(lat, lon, indexing="ij"); e = np.stack((np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)), -1).reshape(-1, 3)
        out = np.concatenate([(np.linalg.norm(b[:, None] - d[None], axis=2) ** 3) @ w[:n] + w[n] + b @ w[n + 1:] for b in np.array_split(e, 40)])
        self.table = out.reshape(la.shape).astype(np.float32); gy, gx = np.gradient(self.table, self.step)
        self.slope = np.sqrt(1 + (gy / self.table) ** 2 + (gx / (self.table * np.maximum(np.cos(la), 0.15))) ** 2).astype(np.float32)

    def distance(self, x, y, z):
        x, y, z = x - MIDDLE[0], np.abs(y), z - MIDDLE[2]; flat = np.sqrt(x * x + y * y); r = np.sqrt(flat * flat + z * z) + 1e-6
        a = (np.arctan2(z, flat) + np.pi / 2) / self.step; b = np.arctan2(y, x) / self.step
        i, j = np.clip(a.astype(int), 0, 359), np.clip(b.astype(int), 0, 359); a, b = a - i, b - j
        mix = lambda t: (t[i, j] * (1 - a) + t[i + 1, j] * a) * (1 - b) + (t[i, j + 1] * (1 - a) + t[i + 1, j + 1] * a) * b
        return ((r - mix(self.table)) / mix(self.slope)).astype(np.float32)


EYE, BALL = np.array((-0.0250, 0.0318, 0.0000)), 0.0136


def on_ball(a0, a1, z, drop, out, n=14, lean=0.0006):
    a = np.radians(np.linspace(a0, a1, n)); t = np.linspace(-1, 1, n); h = z - drop * (1 - t * t) + lean * t
    q = np.sqrt(np.maximum(1 - (h / BALL) ** 2, 0)) * (BALL + out)
    return np.stack((EYE[0] + q * np.cos(a), EYE[1] + q * np.sin(a), EYE[2] + h), 1)


def lids(f, m):
    f.egg(EYE, (BALL, BALL * 1.08, BALL * 0.97), 0.0085)
    f.egg((-0.0165, 0.0165, -0.001), (0.0045, 0.0035, 0.0045), 0.007, carve=True)                                         # corner beside the nose
    f.tube(on_ball(-64, 70, -0.0012, 0.0058, 0.0001), profile((0.0003, 0.0011, 0.0012, 0.0011, 0.0004), 14), 0.0016)           # edge of the upper lid
    f.tube(on_ball(-66, 72, -0.0026, 0.0060, 0.0009), profile((0.0003, 0.0007, 0.0007, 0.0007, 0.0003), 14), 0.0010, carve=True)   # where the lids meet
    f.tube(on_ball(-58, 74, 0.0068, -0.0026, 0.0012), profile((0.0004, 0.0009, 0.0010, 0.0008, 0.0004), 14), 0.0035, carve=True)   # the fold above
    a = m["age"]
    f.tube(on_ball(-52, 52, -0.0118, 0.0030, 0.0022), profile((0.0002, 0.0003 + 0.0024 * a, 0.0002), 14), 0.010)
    f.tube(curve(((-0.0135, 0.0165, -0.0110), (-0.0125, 0.0270, -0.0185), (-0.0175, 0.0390, -0.0175)), 9), profile((0.0005, 0.0002 + 0.0015 * a, 0.0002), 9), 0.010, carve=True)


def nose(f, m):
    n, w = m["nose"], m["nose_wide"]
    f.tube(curve(((-0.0085, 0, 0.010), (-0.0030, 0, -0.002), (0.0050 * n, 0, -0.016), (0.0125 * n, 0, -0.030)), 12), profile((0.0050, 0.0044, 0.0052, 0.0062), 12) * (0.45 + 0.55 * w), 0.005 + 0.008 * w)
    f.tube(curve(((-0.0100, 0.0065, -0.006), (-0.0045, 0.0085, -0.020), (0.0005, 0.0100 * w, -0.032)), 8), profile((0.0030, 0.0040, 0.0040), 8) * (0.3 + 0.7 * w), 0.004 + 0.009 * w)   # its flanks
    f.egg((0.0150 * n, 0.0024 * w, -0.0350), (0.0072, 0.0060 * w, 0.0064), 0.0065)
    f.egg((0.0035 * n, 0.0118 * w, -0.0392), (0.0092, 0.0050 * w, 0.0062), 0.0060)
    f.tube(((0.0140 * n, 0, -0.0410), (0.0030, 0, -0.0452)), (0.0027, 0.0034), 0.0045)
    f.tube(curve(((0.0115 * n, 0.0060 * w, -0.0462), (0.0070, 0.0072 * w, -0.0438), (0.0020, 0.0062 * w, -0.0360)), 7), profile((0.0018, 0.0030, 0.0020), 7), 0.0018, carve=True)
    s = np.clip((w - 0.80) / 0.20, 0, 1)                                                                           # on a narrow nose it would be a scar
    if s > 0: f.tube(curve(((0.0085 * n, 0.0150 * w, -0.0335), (-0.0010, 0.0176 * w, -0.0365), (-0.0035, 0.0172 * w, -0.0435)), 8), profile((0.0003, 0.0007, 0.0005), 8) * s, 0.0012 + 0.0033 * s, carve=True)


def mouth(f, m):
    l, z, a = m["lips"], -0.0655, m["age"]; w = m.get("mouth", 1.0)
    f.tube(curve(((-0.0065, 0.0240 * w, z + 0.0006), (-0.0006, 0.0130 * w, z + 0.0036), (0.0020, 0.0042, z + 0.0058), (0.0018, 0, z + 0.0049)), 14), profile((0.0006, 0.0025 * l, 0.0031 * l, 0.0031 * l), 14), 0.0050)
    f.tube(curve(((-0.0065, 0.0235 * w, z - 0.0012), (-0.0018, 0.0125 * w, z - 0.0056), (0.0004, 0, z - 0.0070)), 14), profile((0.0006, 0.0031 * l, 0.0041 * l), 14), 0.0055)
    f.tube(curve(((-0.0062, 0.0255 * w, z - 0.0010), (0.0004, 0.0160 * w, z - 0.0004), (0.0046, 0.0055, z - 0.0010), (0.0052, 0, z + 0.0002)), 16), profile((0.0006, 0.0006, 0.0007, 0.0007), 16), 0.0020, carve=True)
    f.egg((-0.0055, 0.0270 * w, z - 0.0012), (0.0022, 0.0018, 0.0022), 0.0042, carve=True)
    f.tube(((0.0086, 0, -0.0470), (0.0070, 0, -0.0530), (0.0076, 0, -0.0580)), (0.0008, 0.0014, 0.0010), 0.0026, carve=True)
    f.tube(curve(((-0.0035, 0.0195, -0.0400), (-0.0055, 0.0265, -0.0510), (-0.0090, 0.0310, -0.0640)), 9), profile((0.0004, 0.0004 + 0.0018 * a, 0.0002), 9), 0.0022 + 0.0068 * a, carve=True)


# An ear stands on its own slanted plane: u goes back and outwards, w up (leaning back a little), n away from the head.
EAR = np.array((-0.0875, 0.0675, -0.0080)); EAR_U = np.array((-0.875, 0.455, -0.165)); EAR_W = np.array((-0.150, 0.065, 0.985)); EAR_U /= np.linalg.norm(EAR_U); EAR_N = np.cross(EAR_W, EAR_U); EAR_N /= np.linalg.norm(EAR_N); EAR_N *= np.sign(EAR_N[1]); EAR_W = np.cross(EAR_N, EAR_U); EAR_W *= np.sign(EAR_W[2])


def on_ear(*p): return [EAR + EAR_U * u + EAR_W * w + EAR_N * n for u, w, n in p]


def leaf(f, c, size, k, carve=False, taper=0.0):
    """An egg that lies in the plane of the ear."""
    c = on_ear(c)[0]; r = max(size) * 1.3 + max(k, f.reach); s = f.box(c - r, c + r); x, y, z = f.at(s); q = [(x - c[0]) * a[0] + (y - c[1]) * a[1] + (z - c[2]) * a[2] for a in (EAR_U, EAR_W, EAR_N)]; wide = 1 + taper * np.clip(q[1] / size[1], -1, 1)
    q = [q[0] / (size[0] * wide), q[1] / size[1], q[2] / size[2]]; l = np.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2) + 1e-6; g = np.sqrt((q[0] / size[0]) ** 2 + (q[1] / size[1]) ** 2 + (q[2] / size[2]) ** 2) + 1e-6; d = np.maximum(l * (l - 1) / g, np.sqrt((x - c[0]) ** 2 + (y - c[1]) ** 2 + (z - c[2]) ** 2) - max(size) * (1 + taper)); h = f.d[s]                              # far from a thin leaf the first rule says much too little
    if carve: m = np.maximum(k - np.abs(h + d), 0) / k; f.d[s] = np.maximum(h, -d) + m * m * k * 0.25
    else: m = np.maximum(k - np.abs(h - d), 0) / k; f.d[s] = np.minimum(h, d) - m * m * k * 0.25


def ear(f):
    leaf(f, (0.0100, -0.0010, -0.0060), (0.0110, 0.0165, 0.0085), 0.0050)                                       # the back of the bowl, grown onto the head
    leaf(f, (0.0135, 0.0030, 0.0000), (0.0142, 0.0285, 0.0026), 0.0030, taper=0.14)                             # the leaf itself
    leaf(f, (0.0082, -0.0245, 0.0008), (0.0072, 0.0080, 0.0030), 0.0050)                                        # the lobe
    rim = on_ear((0.0075, 0.0010, 0.0012), (0.0025, 0.0065, 0.0026), (0.0005, 0.0165, 0.0034), (0.0048, 0.0272, 0.0036), (0.0140, 0.0318, 0.0036), (0.0240, 0.0262, 0.0036), (0.0284, 0.0125, 0.0034), (0.0265, -0.0025, 0.0030), (0.0205, -0.0150, 0.0024), (0.0145, -0.0230, 0.0014))
    f.tube(curve(rim, 34), profile((0.0009, 0.0018, 0.0022, 0.0025, 0.0026, 0.0026, 0.0024, 0.0020, 0.0016, 0.0012), 34), 0.0022)
    f.tube(curve(on_ear((0.0060, 0.0205, 0.0030), (0.0135, 0.0258, 0.0034), (0.0206, 0.0212, 0.0034), (0.0240, 0.0110, 0.0034), (0.0226, -0.0020, 0.0032), (0.0178, -0.0125, 0.0028)), 20), profile((0.0006, 0.0012, 0.0013, 0.0013, 0.0011, 0.0006), 20), 0.0024, carve=True)      # the furrow under the rim
    f.tube(curve(on_ear((0.0120, 0.0170, 0.0022), (0.0172, 0.0085, 0.0032), (0.0188, -0.0010, 0.0034), (0.0160, -0.0105, 0.0034), (0.0100, -0.0158, 0.0036)), 18), profile((0.0014, 0.0023, 0.0025, 0.0023, 0.0024), 18), 0.0030)                                                 # the inner fold and the knob at its foot
    f.tube(curve(on_ear((0.0160, 0.0100, 0.0030), (0.0105, 0.0125, 0.0022), (0.0050, 0.0120, 0.0014)), 8), profile((0.0018, 0.0014, 0.0008), 8), 0.0030)
    leaf(f, (0.0088, -0.0040, 0.0040), (0.0074, 0.0098, 0.0072), 0.0026, carve=True)                             # the bowl
    leaf(f, (0.0042, -0.0058, 0.0000), (0.0032, 0.0040, 0.0068), 0.0018, carve=True)                             # and the way in
    leaf(f, (0.0010, -0.0060, 0.0042), (0.0034, 0.0056, 0.0026), 0.0030)                                         # the flap before it


def head(h=0.0008, m=CALM, low=(-0.200, 0, -0.130), high=(0.030, 0.100, 0.124), points=None):
    f = Field(low, high, h, 0.018); x, y, z = f.at((slice(None),) * 3)
    f.d[:] = Form(POINTS if points is None else points).distance(x, y, z)
    lids(f, m); nose(f, m); mouth(f, m)
    if m["ears"]: ear(f)
    return f
