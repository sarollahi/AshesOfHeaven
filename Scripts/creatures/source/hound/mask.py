"""The Hound's head: a sleeping human face that is split from the crown to the throat. Behind it there is no skull, only teeth.
Same place and measures as face.py."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import numpy as np, face
from sdf import Field, curve, profile

WHO = dict(face.CALM, age=0.22, lips=0.95, nose=0.96, nose_wide=0.92)
EDGE = np.array(((-0.075, 0, 0.099), (-0.038, 0, 0.088), (-0.017, 0, 0.058), (-0.011, 0, 0.022), (-0.012, 0, -0.008), (-0.007, 0, -0.038), (-0.009, 0, -0.064), (-0.014, 0, -0.084), (-0.030, 0, -0.098), (-0.062, 0, -0.094)))
WALL, THROAT = -0.118, np.array((-0.118, 0, -0.012))
SLIT = 0.0011
FORM = face.Form(face.POINTS)


def skin(h=0.0009):
    f = face.head(h, WHO, (-0.290, 0, -0.140), (0.030, 0.100, 0.130))
    s = (slice(None),) * 3; x, y, z = f.at(s); shell = f.d.copy()
    f.reach = 0.05; f.tube(curve(((-0.110, 0, 0.030), (-0.190, 0, 0.022), (-0.275, 0, -0.004)), 10), profile((0.070, 0.060, 0.046), 10), 0.045); f.reach = 0.012
    for g in range(7):                                                                      # cords that pull the two halves open
        a = np.pi * (-0.36 + 0.72 * g / 6); p = lambda q, r: np.array((q, np.cos(a) * r * 0.95, 0.006 + np.sin(a) * r * 1.12))
        f.tube(curve((p(-0.070, 0.073), p(-0.120, 0.074), p(-0.190, 0.061), p(-0.265, 0.047)), 16), profile((0.0015, 0.0060, 0.0075, 0.0050), 16), 0.008)
    hole = np.maximum(shell + 0.0105, WALL - x); hole = np.where(shell > 0.01, 0.01, hole)
    k = 0.006; m = np.maximum(k - np.abs(f.d + hole), 0) / k; f.d[:] = np.maximum(f.d, -hole) + m * m * k * 0.25                     # empty behind the face
    f.egg(THROAT + (0.004, 0, 0), (0.020, 0.036, 0.042), 0.012); f.tube(curve((THROAT + (0.03, 0, 0), THROAT + (-0.05, 0, 0.004), THROAT + (-0.10, 0, 0.004)), 8), profile((0.027, 0.021, 0.014), 8), 0.010, carve=True)   # the gullet
    for i in range(3): r = 0.029 - 0.004 * i; f.tube([THROAT + (0.008 - 0.016 * i, np.sin(a) * r, np.cos(a) * r * 1.15) for a in np.linspace(0, np.pi, 18)], 0.0032, 0.005)
    line = curve(EDGE, 40)
    for y0, r in ((0.0085, 0.0052), (0.0230, 0.0046), (0.0370, 0.0036)):                                       # gums
        f.tube([p * (1, 0, 1) + (-0.004 - 0.25 * y0, y0, 0) for p in line[3:-2]], r, 0.006)
    for i in range(15):                                                                        # raw folds on the wall, from the gullet outward
        a = np.pi * (i + 0.5) / 15; o = np.array((0, np.sin(a), np.cos(a) * 1.25)); f.tube(curve((THROAT + o * 0.036 + (0.006, 0, 0), THROAT + o * 0.052 + (0.010 + 0.003 * (i % 2), 0, 0), THROAT + o * 0.070 + (0.004, 0, 0)), 9), profile((0.0030, 0.0052, 0.0020), 9), 0.005)
    rng = np.random.default_rng(9)
    for i in range(13):                                                                        # sinews between the wall and the two halves
        a = np.pi * (i + 0.5) / 13; o = np.array((0, np.sin(a), np.cos(a) * 1.25)); p = THROAT + o * rng.uniform(0.044, 0.056); q = np.array((rng.uniform(-0.060, -0.030), 0, 0)) + o * 0.072 * (1, 0.86, 0.98) + (0, 0.006, -0.004)
        for _ in range(40):                                                                    # its end lies in the wall of the face, never outside
            if float(FORM.distance(*[np.array([c]) for c in q])[0]) > -0.0100: q = q * (1, 0.97, 0.97)
        f.tube(curve((p, (p + q) / 2 - o * 0.010, q), 14), profile((0.0042, 0.0016, 0.0013, 0.0016, 0.0046), 14), 0.007)
    cut = np.maximum(np.maximum(np.abs(y) - SLIT, np.where(z > 0.045, -0.142, -0.100) - x), np.abs(z) - 0.2)                                  # the split itself
    f.d[:] = np.maximum(f.d, -np.broadcast_to(cut, f.d.shape))
    return f


def teeth(h=0.0007):
    f = Field((-0.200, 0, -0.140), (0.020, 0.090, 0.130), h, 0.004); line = curve(EDGE, 90); rng = np.random.default_rng(4)
    for row, (y0, n, long, r) in enumerate(((0.0062, 27, 0.027, 0.0021), (0.0215, 21, 0.034, 0.0025), (0.0360, 15, 0.027, 0.0023))):
        for i in range(n):
            q = 7 + (i + 0.5 * (row % 2) + rng.uniform(-0.15, 0.15)) / n * 76; p = np.array([np.interp(q, range(90), line[:, a]) for a in range(3)])
            t = line[min(int(q) + 2, 89)] - line[max(int(q) - 2, 0)]; t /= np.linalg.norm(t); inward = np.array((t[2], 0, -t[0])); inward *= np.sign(inward @ (np.array((-0.085, 0, -0.005)) - p))
            g = long * rng.uniform(0.62, 1.18) * (0.72 + 0.28 * np.sin(np.pi * i / (n - 1))); a = p * (1, 0, 1) + (-0.25 * y0, y0, 0) + inward * 0.001
            b = a + inward * g * 0.55 + (0, 0.0035 if row == 0 else -0.001, 0); c = a + inward * g + t * g * 0.20 + (0, 0.0015 if row == 0 else -0.006, 0)
            f.tube(curve((a, b, c), 9), profile((r, r * 0.92, r * 0.62, 0.00035), 9), 0.0006)
    for ring, (n, r, long) in enumerate(((11, 0.0285, 0.020), (9, 0.0245, 0.016), (8, 0.0205, 0.013))):
        for i in range(n):
            a = np.pi * (i + 0.5) / n; o = np.array((0, np.sin(a), np.cos(a) * 1.15)); p = THROAT + o * r + (0.010 - 0.016 * ring, 0, 0)
            f.tube(curve((p, p - o * long * 0.55 + (0.002, 0, 0), p - o * long * 0.9 + (-0.006, 0, 0)), 7), profile((0.0022, 0.0017, 0.00035), 7), 0.0006)
    return f
