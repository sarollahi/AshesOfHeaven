"""The new Hound: three limbs, a starved chest, ceramic that grows out of the bones, and a sleeping human face.
Two fields on the same grid: flesh, and the ceramic (blades, claws)."""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import numpy as np
from sdf import Field, curve, profile
from peek import sample, normal

LOW, HIGH = (-0.90, 0, -0.01), (0.66, 0.62, 1.32)
V = lambda *p: np.array(p, float)
# Joints (left side); the skeleton uses the same ones.
J = dict(pelvis=V(-0.50, 0, 0.64), loin=V(-0.30, 0, 0.72), back=V(-0.08, 0, 0.82), chest=V(0.14, 0, 0.88), neck=V(0.29, 0, 0.86), neck2=V(0.43, 0, 0.845), head=V(0.56, 0, 0.80),
         scapula=V(0.08, 0.07, 0.92), shoulder=V(0.17, 0.175, 0.80), elbow=V(-0.05, 0.325, 1.10), wrist=V(0.20, 0.395, 0.43), palm=V(0.27, 0.405, 0.115),
         hip=V(-0.50, 0.045, 0.60), knee=V(-0.25, 0.040, 0.37), hock=V(-0.68, 0.026, 0.235), ball=V(-0.56, 0.034, 0.045))
SPINE = [J[k] for k in ("pelvis", "loin", "back", "chest", "neck", "neck2", "head")]


def line(a, b, *between):
    return curve([J[a] if isinstance(a, str) else a, *between, J[b] if isinstance(b, str) else b], 14)


def drape(f, pts, out=0.0):
    """Lays a line on the skin that is there already, so that a strand neither floats nor drowns."""
    p = np.asarray(pts, np.float32).copy()
    for _ in range(5): p -= normal(f, p, 2 * f.h) * np.clip(sample(f, p) - out, -0.03, 0.03)[:, None]
    return p


def torso(f):
    f.egg((0.05, 0, 0.715), (0.265, 0.120, 0.165), 0.0); f.egg((0.17, 0, 0.775), (0.105, 0.092, 0.095), 0.06)
    f.tube(curve((SPINE[0], SPINE[1] - (0, 0, 0.045), SPINE[2] - (0, 0, 0.08)), 10), profile((0.058, 0.046, 0.07), 10), 0.05)
    f.egg(J["pelvis"] - (0.015, 0, 0.02), (0.115, 0.078, 0.068), 0.05)
    f.egg((-0.13, 0, 0.60), (0.13, 0.085, 0.085), 0.05, carve=True)                                  # the belly is gone
    for i in range(11):                                                                           # ribs
        u = i / 10; x = 0.235 - 0.40 * u; top = np.interp(x, (-0.17, -0.08, 0.14, 0.24), (0.775, 0.805, 0.865, 0.85)); w = 0.128 * np.sin(np.pi * (0.28 + 0.52 * u)) ** 0.8
        end = 0.545 + 0.02 * u if i < 8 else 0.62 + 0.03 * (i - 8)
        pts = ((x, 0.012, top), (x - 0.030, w * 0.72, top - 0.030), (x - 0.055, w * 1.03, top - 0.125), (x - 0.045, w * 0.86, (end + 0.055)), (x + 0.010, w * (0.30 if i < 8 else 0.70), end))
        f.tube(curve(pts, 16), profile((0.0095, 0.0085, 0.0085, 0.0080, 0.0060), 16), 0.011)
        if i < 10:
            q = [V(*p) + (-0.0195, 0.008, 0) for p in pts]; f.tube(curve(q, 12), profile((0.004, 0.0085, 0.0100, 0.0085, 0.004), 12), 0.020, carve=True)
    f.tube(curve(((0.25, 0, 0.66), (0.12, 0, 0.555), (-0.03, 0, 0.55)), 10), profile((0.016, 0.013, 0.008), 10), 0.022)     # breastbone
    for y, r in ((0.024, 0.015), (0.050, 0.013)):                                                       # long cords beside the spine
        f.tube(curve([p + (0, y, 0.002) for p in SPINE[:5]], 24), profile((0.008, r, r, r, 0.010), 24), 0.012)
    f.tube(curve((J["pelvis"] + (0.07, 0.072, 0.045), J["pelvis"] + (0.0, 0.080, 0.050), J["pelvis"] + (-0.085, 0.045, 0.005)), 9), profile((0.013, 0.016, 0.012), 9), 0.014)   # hip bones
    for s in range(6):                                                                            # sides of the waist
        z = s / 5; f.tube(curve(((-0.17, 0.092 - 0.03 * z, 0.70 - 0.09 * z), (-0.30, 0.052 - 0.012 * z, 0.705 - 0.07 * z), (-0.43, 0.062 - 0.02 * z, 0.665 - 0.05 * z)), 10), profile((0.004, 0.0075, 0.005), 10), 0.010)


def breast(f):
    """Strands that fan out from the breastbone to the arms and up the throat; the chest must not be a smooth bag."""
    S = J["shoulder"]
    for i in range(8):
        u = i / 7; a = V(0.262 - 0.17 * u, 0.012, 0.745 - 0.175 * u); b = S + (0.020 - 0.040 * u, -0.030, -0.012 - 0.034 * u); m = (a + b) / 2 + (0.055 - 0.035 * u, 0.010, -0.030)
        q = drape(f, curve((a, m, b), 16), -0.002); q[-3:] = curve((q[-4], b + (0, 0.02, 0)), 4)[1:]; f.tube(q, profile((0.004, 0.0105, 0.0125, 0.0115, 0.006), 16), 0.007)
    for i in range(6):
        y = 0.006 + 0.016 * i; q = drape(f, curve((V(0.240, y * 0.9, 0.690 + 0.016 * i), V(0.290, y * 1.05, 0.770 + 0.012 * i), V(0.370, y * 0.7, 0.800 + 0.012 * i)), 16), -0.001)
        f.tube(q, profile((0.003, 0.0095, 0.0085, 0.004), 16), 0.007)
    f.tube(curve((V(0.285, 0.006, 0.825), V(0.262, 0.075, 0.872), V(0.175, 0.150, 0.868)), 12), profile((0.008, 0.0095, 0.008), 12), 0.010)       # collarbone
    f.egg((0.305, 0, 0.800), (0.022, 0.018, 0.028), 0.020, carve=True)                                                             # pit of the throat


def neck(f):
    a, b = V(0.20, 0, 0.825), V(0.485, 0, 0.835)
    f.tube(curve((a, J["neck2"] - (0, 0, 0.015), b), 12), profile((0.075, 0.044, 0.046), 12), 0.05)
    for s in range(6):
        g = np.pi * (-0.42 + 0.84 * s / 5); c = lambda r, t: V(0, np.cos(g + t) * r, np.sin(g + t) * r)
        f.tube(curve((a + c(0.082, -0.25) - (0.03 * (s < 2), 0, 0), V(0.34, 0, 0.845) + c(0.056, 0), J["neck2"] + c(0.050, 0.2), b + c(0.054, 0.45)), 16), profile((0.006, 0.0125, 0.0110, 0.006), 16), 0.009)
    for i in range(13):                                                                           # rings of the windpipe
        p = curve(((0.285, 0, 0.765), (0.38, 0, 0.792), (0.47, 0, 0.790)), 13)[i]; f.tube((p + (0, 0.001, 0), p + (0.002, 0.013, 0.005)), 0.0125, 0.006)


def front_limb(f):
    S, E, W, K = (J[k] for k in ("shoulder", "elbow", "wrist", "palm"))
    f.tube(curve((J["scapula"] + (0.03, -0.03, 0.02), J["scapula"] + (-0.02, 0.035, 0.005), V(-0.07, 0.115, 0.80)), 10), profile((0.016, 0.020, 0.010), 10), 0.03)   # shoulder blade
    f.egg(S, (0.048, 0.050, 0.055), 0.035)
    f.tube((S, E), (0.030, 0.021), 0.03)
    f.bundle((V(0.05, 0.075, 0.905), V(0.15, 0.185, 0.885), S * 0.55 + E * 0.45 + (0.018, 0.020, 0.012)), (0.014, 0.038, 0.010), (0.007, 0.0155, 0.007), 7, 0.007, 0.5, 1)       # over the shoulder
    f.bundle((V(0.20, 0.06, 0.70), V(0.215, 0.165, 0.765), S * 0.6 + E * 0.4 + (0.03, 0, -0.01)), (0.030, 0.030, 0.008), (0.008, 0.0140, 0.006), 6, 0.007, 0.4, 2)          # from the breast
    f.bundle((S + (-0.015, 0.01, -0.05), S * 0.5 + E * 0.5 + (-0.040, 0.010, -0.030), E + (-0.020, 0, -0.020)), (0.012, 0.032, 0.010), (0.006, 0.0135, 0.007), 7, 0.007, 0.5, 3)
    f.bundle((S + (0.035, 0.01, 0.02), S * 0.5 + E * 0.5 + (0.030, 0.012, 0.025), E + (0.030, 0.004, -0.035)), (0.010, 0.022, 0.008), (0.006, 0.0110, 0.006), 6, 0.007, 0.6, 4)
    for i in range(5):                                                                            # cords from the arm to the ribs
        t = 0.30 + 0.13 * i; p = S * (1 - t) + E * t + (-0.030, -0.012, -0.022); q = V(0.02 - 0.050 * i, 0.118 - 0.006 * i, 0.765 - 0.012 * i)
        f.tube(curve((p, (p + q) / 2 + (-0.012, 0.004, -0.030 - 0.008 * (i % 2)), q), 12), profile((0.0075, 0.0038, 0.0075), 12), 0.016)
    f.egg(E, (0.030, 0.026, 0.032), 0.020); f.egg(E + (-0.024, 0.004, 0.022), (0.022, 0.017, 0.022), 0.016)            # the elbow's knob
    mid = E * 0.5 + W * 0.5
    f.tube(curve((E, mid + (0.030, 0.012, 0), W), 14), profile((0.021, 0.0165, 0.0185), 14), 0.022)
    f.bundle((E + (0.012, 0.004, -0.015), E * 0.70 + W * 0.30 + (0.034, 0.008, 0.01), mid + (0.040, 0.010, -0.03), W + (0.010, 0, 0.02)), (0.016, 0.031, 0.020, 0.012), (0.007, 0.0135, 0.0065, 0.0040), 9, 0.006, 0.7, 5, 16)
    f.bundle((E + (-0.016, 0, -0.02), E * 0.72 + W * 0.28 + (-0.012, 0.002, 0), mid + (0.004, 0.006, -0.02), W + (-0.014, 0, 0.02)), (0.012, 0.024, 0.014, 0.010), (0.006, 0.0115, 0.0060, 0.0040), 7, 0.006, -0.5, 6, 16)
    f.egg(W, (0.027, 0.024, 0.032), 0.018); f.egg(W + (-0.020, 0.002, 0.006), (0.014, 0.013, 0.019), 0.012)
    for dy, r in ((-0.016, 0.0115), (0.0, 0.0135), (0.016, 0.0115)):                                        # bones of the palm
        f.tube(curve((W + (0.004, dy * 0.7, -0.015), (W + K) / 2 + (0.014, dy * 1.05, 0), K + (0, dy * 1.5, 0)), 10), profile((r, r * 0.74, r * 1.12), 10), 0.009)
        f.tube(curve((W + (0.022, dy * 0.5, -0.005), (W + K) / 2 + (0.028, dy * 0.9, 0), K + (0.016, dy * 1.5, 0.004)), 10), 0.0036, 0.007)
    for tip, bend in TOES:
        f.tube(curve((K + (0, (bend[1] - K[1]) * 0.25, 0), bend, tip), 10), profile((0.0165, 0.0125, 0.0150, 0.0120), 10), 0.012); f.egg(bend, (0.0165, 0.0155, 0.0155), 0.010)


TOES = ((V(0.375, 0.412, 0.052), V(0.325, 0.409, 0.092)), (V(0.335, 0.487, 0.048), V(0.302, 0.450, 0.088)), (V(0.340, 0.335, 0.048), V(0.306, 0.366, 0.088)), (V(0.195, 0.400, 0.055), V(0.232, 0.403, 0.092)))
CLAWS = ((V(0.455, 0.416, 0.052), V(0.490, 0.418, 0.004)), (V(0.395, 0.545, 0.046), V(0.418, 0.566, 0.004)), (V(0.405, 0.288, 0.046), V(0.430, 0.270, 0.004)), (V(0.145, 0.398, 0.045), V(0.128, 0.397, 0.004)))
HIND = ((V(-0.465, 0.066, 0.038), V(-0.395, 0.085, 0.040), V(-0.365, 0.092, 0.004)), (V(-0.455, 0.022, 0.040), V(-0.380, 0.028, 0.044), V(-0.345, 0.030, 0.004)), (V(-0.630, 0.062, 0.036), V(-0.685, 0.088, 0.032), V(-0.705, 0.096, 0.004)))


def hind_limb(f):
    H, N, C, B = (J[k] for k in ("hip", "knee", "hock", "ball"))
    f.tube((H, N), (0.040, 0.030), 0.03); f.tube((N, C), (0.026, 0.019), 0.02); f.tube((C, B), (0.019, 0.021), 0.018)
    f.bundle((H + (0.035, 0.022, 0.035), H * 0.45 + N * 0.55 + (0.045, 0.022, 0.030), N + (0.022, 0.002, 0.022)), (0.018, 0.036, 0.010), (0.008, 0.0170, 0.007), 8, 0.007, 0.5, 7)
    f.bundle((H + (-0.065, 0.018, 0.000), H * 0.45 + N * 0.55 + (-0.045, 0.022, -0.040), N + (-0.030, 0.002, -0.014)), (0.018, 0.036, 0.010), (0.008, 0.0165, 0.006), 8, 0.007, -0.5, 8)
    f.egg(N, (0.036, 0.028, 0.034), 0.02)
    f.bundle((N + (-0.030, 0.006, -0.006), N * 0.66 + C * 0.34 + (-0.005, 0.012, -0.034), C + (0.045, 0.002, -0.006), C + (-0.020, 0, 0.010)), (0.012, 0.030, 0.012, 0.006), (0.007, 0.0140, 0.0060, 0.0050), 8, 0.006, 0.6, 9, 16)
    f.tube(curve((N + (-0.05, 0.0, 0.020), N * 0.45 + C * 0.55 + (0, 0.004, 0.034), C + (-0.030, 0, 0.020)), 10), profile((0.008, 0.0060, 0.0095), 10), 0.010)     # the great tendon stands free
    f.egg(C + (-0.018, 0, 0.008), (0.030, 0.022, 0.026), 0.016)
    for dy in (-0.010, 0.012): f.tube(curve((C + (0.004, dy * 0.7, -0.01), (C + B) / 2 + (-0.016, dy, 0), B + (0, dy * 1.4, 0)), 10), profile((0.011, 0.0085, 0.0125), 10), 0.008)
    f.egg(B, (0.030, 0.028, 0.024), 0.014)
    for bend, tip, _ in HIND: f.tube(curve((B, bend, bend * 0.45 + tip * 0.55), 9), profile((0.018, 0.0145, 0.0125), 9), 0.012); f.egg(bend, (0.0170, 0.0160, 0.0150), 0.010)


def blade(c, root, tip, side, wide, thick, bend=0.0, k=0.002, n=12):
    """A curved, thin blade: wide at the root, pointed at the end. side = the direction in which it is thin."""
    root, tip, side = V(*root), V(*tip), V(*side); side = side / np.linalg.norm(side); d = tip - root; up = np.cross(d / np.linalg.norm(d), side)
    c.tube(curve((root, (root + tip) / 2 + up * bend, tip), n), profile((wide, wide * 0.88, wide * 0.62, wide * 0.30, 0.0012), n), k, flat=(side, wide / thick))


def ceramic(c):
    line = curve([p + (0, 0, 0.012) for p in SPINE], 60)
    for i, s in enumerate(np.linspace(2, 53, 19)):                                                     # blades of the spine
        p = np.array([np.interp(s, range(60), line[:, a]) for a in range(3)]); u = i / 18; long = 0.045 + 0.150 * np.exp(-((u - 0.60) / 0.20) ** 2) + 0.022 * np.sin(i * 2.4)
        blade(c, p - (0, 0, 0.012), p + (-0.62 * long - 0.015, 0, long * 0.95), (0, 1, 0), 0.0235 - 0.006 * abs(u - 0.5), 0.0050, -0.18 * long)
        if 2 < i < 17: blade(c, p + (0, 0.018, -0.004), p + (-0.040 - long * 0.16, 0.046 + long * 0.10, 0.018 + long * 0.10), (0.25, -0.55, 0.80), 0.0165, 0.0038, -0.006)   # scales beside them
    E, W = J["elbow"], J["wrist"]
    blade(c, E + (0.035, 0.004, -0.040), E + (-0.235, 0.030, 0.165), (0.10, 1, 0.05), 0.036, 0.0070, -0.060, n=18)                      # the scythe over the elbow
    blade(c, E * 0.92 + W * 0.08 + (-0.016, 0.014, 0), E * 0.55 + W * 0.45 + (-0.075, 0.030, 0.050), (0.15, 1, 0), 0.030, 0.0055, 0.030, n=16)
    blade(c, E * 0.62 + W * 0.38 + (-0.006, 0.014, 0), E * 0.25 + W * 0.75 + (-0.055, 0.026, 0.045), (0.15, 1, 0), 0.024, 0.0050, 0.024, n=16)
    blade(c, E * 0.34 + W * 0.66 + (0.000, 0.012, 0), W + (-0.050, 0.020, 0.040), (0.15, 1, 0), 0.019, 0.0045, 0.018, n=14)
    for i, t in enumerate((0.10, 0.30, 0.50)):                                                        # plates on the shoulder
        p = J["scapula"] * (1 - t) + J["shoulder"] * t + (0.02, 0.020, 0.040); blade(c, p, p + (-0.085 - 0.012 * i, 0.040, 0.020), (0.05, -0.45, 0.9), 0.034 - 0.004 * i, 0.0055, 0.014)
    for (tip, bend), (arch, point) in zip(TOES, CLAWS):
        c.tube(curve((tip * 0.9 + bend * 0.1, arch, point), 14), profile((0.0135, 0.0115, 0.0080, 0.0010), 14), 0.002)
    for bend, tip, point in HIND: c.tube(curve((bend * 0.45 + tip * 0.55, tip + (0, 0, 0.006), point), 14), profile((0.0135, 0.0110, 0.0070, 0.0010), 14), 0.002)
    N, C = J["knee"], J["hock"]; blade(c, N + (0.010, 0, 0.010), N + (0.085, 0.006, 0.060), (0, 1, 0), 0.026, 0.0070, 0.010); blade(c, C + (-0.02, 0, 0.0), C + (-0.130, 0.004, 0.062), (0, 1, 0), 0.020, 0.0055, -0.010)


def flesh(h):
    f = Field(LOW, HIGH, h, 0.05); torso(f); f.reach = 0.03; neck(f); breast(f); front_limb(f); hind_limb(f); return f


def plates(h):
    c = Field(LOW, HIGH, h, 0.006); ceramic(c); return c
