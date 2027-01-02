"""Clothes of the people who do not wear armour: coats, jackets, sweaters, shawls, trousers, shoes, and bare hands with nails.
Every garment is a loose skin round the body with its own hem, opening, folds and thickness."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, person
from sdf import Field, curve, profile, noise
from skin import ridge, step
from armour import both
V = lambda *p: np.array(p, float)


NAILS = []


def hands(f, j, a=1.0, old=0.0):
    """Bare hands: knuckles, sinews, nails."""
    person.glove(f, j, a * 0.90); H = j["hand_l"]
    for n, r in (("index", 0.0100), ("middle", 0.0104), ("ring", 0.0098), ("pinky", 0.0086), ("thumb", 0.0112)):
        p = [j[f"{n}_0{i}_l"] for i in (1, 2, 3)]; d = p[2] - p[1]; d /= np.linalg.norm(d); up = V(0.10, 0.70, 0.70); up -= d * (up @ d); up /= np.linalg.norm(up); tip = p[2] + (p[2] - p[1]) * 0.78; r *= a
        NAILS.append((*(tip + up * r * 1.05 + d * r * 0.30), r * 0.80)); f.egg(tip + up * r * 0.62 + d * r * 0.25, (r * 0.62, r * 0.62, r * 0.62), 0.0010)
        if n != "thumb": q = p[0]; f.tube((H + up * 0.016 + (q - H) * 0.25, q + up * r * 0.95), (0.0018 + 0.0010 * old, 0.0026 + 0.0008 * old), 0.006); f.egg(q + up * r * 0.55, (r * 0.85,) * 3, 0.005)
    return f


class Tailor:
    """c: the field the clothes go into; body: distances to the bare body (positive outside)."""
    def __init__(s, c, body, j): s.c, s.body, s.j = c, body, j

    def garment(s, region, loose, thick=0.0045, fold=0.006, size=0.055, hang=1.0, seed=0, k=0.002, soft=0.003, deep=0.07):
        """region(x, y, z) < 0 where the cloth is; loose(x, y, z) = how far it stands off the body. Solid inside, hollow near every edge, so that it has a thickness there."""
        B = s.body; x, y, z = s.c.at((slice(None),) * 3); i = np.nonzero(B < 0.14); X, Y, Z = (np.broadcast_to(a, B.shape)[i] for a in (x, y, z)); g = loose(X, Y, Z); J = s.j; big = size * 1.7
        wx, wy, wz = X + 0.4 * size * noise(X, Y, Z, big, seed + 1), Y + 0.4 * size * noise(X, Y, Z, big, seed + 2), Z + 0.3 * size * noise(X, Y, Z, big, seed + 5); fall = 0.65 * noise(wx, wy, wz / (1 + 3.5 * hang), size, seed + 3) + 0.35 * ridge(noise(wx, wy, wz / (1 + 2.5 * hang), size * 0.7, seed + 4), 0.5)          # long folds that hang
        near = lambda c, r: np.exp(-((X - c[0]) ** 2 + (Y - c[1]) ** 2 + (Z - c[2]) ** 2) / r ** 2); pull = np.clip(near(J["lowerarm_l"], 0.085) + 0.8 * near(J["upperarm_l"] + (0.02, -0.06, -0.07), 0.075) + 0.7 * np.exp(-((Z - J["pelvis"][2] - 0.10) / 0.05) ** 2) * (Y < 0.22) + 0.8 * near(J["hand_l"] * 0.8 + J["lowerarm_l"] * 0.2, 0.06), 0, 1); cross = ridge(noise(X / 2.4 + 0.3 * wz, Y / 2.4, wz + 0.5 * X, size * 0.55, seed + 6), 0.5) ** 1.4                                # short ones where it is pulled
        still = 1 - 0.68 * step(J["pelvis"][2] + 0.03, J["pelvis"][2] + 0.13, Z) * step(0.24, 0.18, Y)                                 # chest and back lie smooth
        g = np.maximum(g + fold * still * np.clip(g / 0.014, 0.5, 2.2) * (0.5 - fall) * (1 - 0.5 * pull) - 0.0055 * pull * cross + (0.0035 * pull if fold else 0), 0.0065 if fold else 0.003); R = region(X, Y, Z); d = both(B[i] - g - thick, R, soft); hollow = np.maximum(B[i] - g, -deep - R); d = np.maximum(d, -hollow); o = np.full(B.shape, 1.0, np.float32); o[i] = d; s.c.join((slice(None),) * 3, o, k)

    def roll(s, pts, r, k=0.004): s.c.tube(pts, r, k)


BUILD = dict(Sael=("Manny", dict(chest=0.91, waist=1.02, arms=0.80, legs=0.92, neck=0.94, trap=0.80)), Ivo=("Manny", dict(chest=0.86, waist=0.93, hips=0.95, arms=0.75, legs=0.90, neck=0.92, trap=0.74)), Survivor=("Quinn", dict(chest=0.84, waist=0.98, hips=1.04, arms=0.70, legs=0.88, breast=1.02, neck=0.80, trap=0.66)),
             WalkerMan=("Manny", dict(chest=0.95, waist=1.08, arms=0.84, legs=0.96, neck=1.0, trap=0.86)), WalkerWoman=("Quinn", dict(chest=0.84, waist=0.90, hips=1.02, arms=0.72, legs=0.90, breast=1.08, neck=0.80, trap=0.66)))


def column(f, j, low, a, b):
    """Fills the room between the legs, so that a coat falls as one piece."""
    zp = j["pelvis"][2]; s = f.box((-0.24, 0, low), (0.3, 0.3, zp + 0.06)); x, y, z = f.at(s); u = np.clip((zp - z) / (zp - low), 0, 1); q = np.sqrt(((x + 0.012) / (a * (0.96 + 0.20 * u))) ** 2 + (y / (b * (0.98 + 0.16 * u))) ** 2); d = (q - 1) * a; d = np.maximum(d, z - zp - 0.03); k = 0.05; h = f.d[s]; w = np.maximum(k - np.abs(h - d), 0) / k; f.d[s] = np.minimum(h, np.broadcast_to(d, h.shape)) - w * w * k * 0.25


def calm(d, h, r):
    """Cloth does not follow every muscle: the distances are averaged over a small box, and never come nearer than the body."""
    out = d
    for ax in (0, 1, 2):
        k = max(1, int(round(r / h))); n = d.shape[ax]
        for _ in range(2):
            pad = [(0, 0)] * 3; pad[ax] = (k + 1, k); q = np.pad(out, pad, mode="reflect" if ax == 1 else "edge"); c = np.cumsum(q, ax, dtype=np.float32 if n < 200 else np.float64); hi = np.take(c, np.arange(2 * k + 1, 2 * k + 1 + n), ax); lo = np.take(c, np.arange(0, n), ax); out = ((hi - lo) / (2 * k + 1)).astype(np.float32); del q, c, hi, lo
    return np.minimum(out, d - 0.002)


def dress(name, h=0.002):
    NAILS.clear(); buttons = []
    fr, b = BUILD[name]; s = dict(chest=1, waist=1, hips=1, arms=1, legs=1, breast=1, neck=1); s.update(b); j = person.joints(fr); q = fr == "Quinn"; old = dict(Sael=0.8, Survivor=1.0, WalkerMan=0.5).get(name, 0)
    under = Field(person.LOW, person.HIGH, h, 0.05); person.figure(under, j, s); core = Field(person.LOW, person.HIGH, h, 0.14); person.figure(core, j, s); bare = core.d.copy(); zp, z5, zn, zk = j["pelvis"][2], j["spine_05"][2], j["neck_01"][2], j["calf_l"][2]; S, E, H = (j[n] for n in ("upperarm_l", "lowerarm_l", "hand_l")); long_ = name in ("Sael", "WalkerMan", "WalkerWoman"); hem = dict(Sael=zk - 0.07, WalkerMan=zk + 0.10, WalkerWoman=zk - 0.02).get(name)
    if long_: column(core, j, hem - 0.06, 0.118 if not q else 0.108, 0.168 if not q else 0.158)
    # underneath: trousers that hang, shoes, bare hands
    under.reach = 0.02; x, y, z = under.at((slice(None),) * 3); legs = step(zp + 0.02, zp - 0.05, z) * step(0.24, 0.30, z); under.d -= (0.007 * legs).astype(np.float32); person.folds(under, j, 1.25); at, d, n = person.boot(under, j); hands(under, j, 0.90 if q else 1.0, old); person.sole(under, at)
    core.d = calm(core.d, h, 0.022); c = Field(person.LOW, person.HIGH, h, 0.006); t = Tailor(c, core.d, j); u = (H - E) / np.linalg.norm(H - E); wrist = lambda x, y, z: ((x - H[0]) * u[0] + (y - H[1]) * u[1] + (z - H[2]) * u[2])
    arm = lambda y: step(0.22, 0.27, y); skirt = lambda z: np.clip((zp + 0.05 - z) / 0.5, 0, 1)
    def cut(low, cuff, neck=0.012, open_=None, tilt=0.0):
        def region(x, y, z): a = arm(y) * (z > 0.9); r = both(np.where(a > 0.5, wrist(x, y, z) + cuff, low - z), np.maximum(np.minimum(z - zn - neck + 0.28 * x, (0.083 if q else 0.090) - np.sqrt((x + 0.020) ** 2 + y * y)), z - zn - neck - 0.050 + tilt * x), 0.004); return r if open_ is None else both(r, open_(x, y, z), 0.003)
        return region
    def top(y, z): xs = np.linspace(0.30, 0.02, 400); d = person_at(c, xs, y, z); return xs[np.argmax(d < 0)] if (d < 0).any() else None
    def patch(yc, zc, hw, hh, loose, flap=0.018):                                       # a pocket with its flap
        turn = lambda x, y: np.arctan2(y, np.maximum(x, 1e-4)) * 0.15
        t.garment(lambda x, y, z: both(np.abs(turn(x, y) - yc) - hw, np.abs(z - zc) - hh, 0.004) + 9 * (x < 0.01), loose, 0.0040, 0.0, 0.05, 1, 40, deep=9); t.garment(lambda x, y, z: both(np.abs(turn(x, y) - yc) - hw - 0.002, np.abs(z - zc - hh + flap / 2) - flap + 0.10 * np.abs(turn(x, y) - yc), 0.004) + 9 * (x < 0.01), lambda x, y, z: loose(x, y, z) + 0.0035, 0.0035, 0.0, 0.05, 1, 41, deep=9)
    if name == "Sael":                                                                # the officer's greatcoat
        gap = lambda x, y, z: np.where(x > 0, 0.0035 + 0.020 * np.clip((zp - 0.02 - z) / 0.4, 0, 1) - np.abs(y), -1)
        t.garment(cut(hem, 0.006, -0.004, gap, 0.22), lambda x, y, z: 0.011 + 0.006 * step(1.0, 1.2, z) * (1 - arm(y)) + 0.030 * skirt(z) + 0.007 * arm(y), 0.0055, 0.0075, 0.075, 1.6, 10); t.garment(lambda x, y, z: both(np.abs(z - zn - 0.018 + 0.22 * x) - 0.032, 0.0060 - np.abs(y) - 9 * (x < 0), 0.004), lambda x, y, z: 0.017 + 0.10 * np.clip(z - zn, 0, 1), 0.0065, 0.002, 0.06, 1, 30)
        t.garment(lambda x, y, z: np.abs(z - zp - 0.085 - 0.04 * x) - 0.022, lambda x, y, z: 0.0175 + 0 * x, 0.0050, 0.0, 0.05, 1, 31); m = __import__("armour").Smith(c, core.d, j); m.block((0.158, 0, zp + 0.092), (0.006, 0.026, 0.026), 0, 0.003)
        for k in range(5):                                                            # two rows of buttons
            zz = z5 + 0.012 - 0.070 * k; yy = 0.050 + 0.016 * (4 - k) / 4; hit = top(yy, zz)
            if hit: buttons.append((hit + 0.003, yy, zz)); c.egg((hit + 0.0008, yy, zz), (0.0042, 0.0105, 0.0105), 0.0006)
        t.garment(lambda x, y, z: both(both(np.abs(z - z5 + 0.02) - 0.085, 0.004 - y, 0.002), y - 0.020 - 0.95 * np.maximum(z - z5 + 0.105, 0) + 2.2 * np.maximum(z - z5 - 0.02, 0), 0.003) + 9 * (x < 0.0), lambda x, y, z: 0.0205 + 0 * x, 0.0050, 0.0, 0.05, 1, 42); patch(0.112, zp - 0.055, 0.050, 0.052, lambda x, y, z: 0.0135 + 0.030 * skirt(z))
        m.limb(S * 1.0 + V(0.02, -0.11, 0.035), S + V(0.01, 0.02, 0.035), 0.10, 0.92, (0.1, 0.1, 1), 36, gap=0.0195, thick=0.0055); m.limb(E, H, 0.72, 0.985, (0, 1, 0), 179, gap=0.0165, thick=0.0045)
    elif name == "Ivo":                                                               # a worker's jacket, the hood lying on his back
        gap = lambda x, y, z: np.where(x > 0, 0.0030 + 0.055 * step(z5 - 0.02, zn, z) - np.abs(y), -1); t.garment(cut(zp - 0.045, 0.014, 0.012, gap), lambda x, y, z: 0.010 + 0.010 * step(zp + 0.02, zp + 0.12, z) * (1 - arm(y)) + 0.008 * arm(y) * step(0.02, -0.06, wrist(x, y, z)), 0.0048, 0.0070, 0.070, 0.5, 11)
        for lo, hi, g in ((zp - 0.050, zp - 0.002, 0.0120),): t.garment(lambda x, y, z: both(both(lo - z, z - hi), np.where(x > 0, 0.004 - np.abs(y), -1), 0.003) + 9 * (arm(y) > 0.5), lambda x, y, z: g + 0.0012 * np.sin(np.arctan2(y, x) * 95), 0.0050, 0, 0.05, 1, 32)
        t.garment(lambda x, y, z: both(-0.050 - wrist(x, y, z), wrist(x, y, z) + 0.010) + 9 * (arm(y) < 0.5), lambda x, y, z: 0.0075 + 0.0010 * np.sin(np.arctan2(z - H[2], x - H[0]) * 26), 0.0045, 0, 0.05, 1, 33)
        patch(0.078, z5 - 0.060, 0.034, 0.040, lambda x, y, z: 0.0215 + 0 * x); patch(0.108, zp + 0.055, 0.040, 0.038, lambda x, y, z: 0.0175 + 0 * x)
        a = np.linspace(-2.6, 2.6, 26); ring = np.stack((-0.045 + 0.085 * np.cos(a) * np.where(np.cos(a) > 0, 1.1, 0.75), 0.098 * np.sin(a), zn + 0.020 - 0.055 * np.cos(a) - 0.02 * (np.cos(a) < 0)), 1); c.tube(ring[ring[:, 1] > -0.02], 0.017, 0.012); c.egg((-0.120, 0, zn - 0.045), (0.040, 0.085, 0.075), 0.04)
        m = __import__("armour").Smith(c, core.d, j); m.limb(V(0, 0.075, z5 - 0.005), V(0, 0.078, z5 - 0.11), 0.10, 0.92, (1, 0.2, 0), 46, gap=0.0265, thick=0.004)
    elif name == "Survivor":                                                          # a thick sweater and a shawl round the shoulders
        t.garment(cut(zp - 0.085, 0.004, 0.016), lambda x, y, z: 0.011 + 0.006 * step(zp, zp + 0.16, z) * (1 - arm(y)) + 0.005 * arm(y), 0.0060, 0.0060, 0.060, 0.5, 12); t.garment(lambda x, y, z: both(z5 - 0.165 - 0.55 * np.maximum(-x, 0) + 0.28 * np.abs(y) + 0.30 * np.maximum(y - 0.2, 0) - z + 0.008 * np.sin(np.arctan2(y, x) * 9), z - zn - 0.038 + 0.55 * x, 0.004), lambda x, y, z: 0.030 + 0.018 * step(z5 + 0.02, z5 - 0.16, z) - 0.006 * step(zn - 0.02, zn + 0.03, z), 0.0065, 0.0095, 0.062, 1.2, 14)
        a = np.linspace(-3.0, 3.0, 30); c.tube(np.stack((0.008 + 0.078 * np.cos(a), 0.072 * np.sin(a), zn + 0.022 - 0.034 * np.cos(a)), 1)[15:], profile((0.018, 0.016, 0.014), 15), 0.014); c.egg((0.108, 0.006, z5 + 0.012), (0.018, 0.022, 0.020), 0.014)
    else:                                                                            # coats for the road, a scarf, and a bag on the man's back
        gap = lambda x, y, z: np.where((x > 0) & (z < zn - 0.030), 0.004 + 0.040 * np.clip((zp - z) / 0.4, 0, 1) - np.abs(y), -1); t.garment(cut(hem, 0.002, 0.010, gap), lambda x, y, z: 0.013 + 0.007 * step(1.0, 1.2, z) * (1 - arm(y)) + 0.034 * skirt(z) + 0.007 * arm(y), 0.0055, 0.0080, 0.070, 1.4, 15 + q)
        a = np.linspace(-0.2, 3.14, 24)
        for k, (r, zz) in enumerate(((0.024, 0.016), (0.021, 0.046))): c.tube(np.stack((0.006 + (0.084 - 0.01 * k) * np.cos(a), (0.080 - 0.008 * k) * np.sin(a), zn + zz - 0.030 * np.cos(a)), 1), r, 0.010)
        if not q: c.egg((-0.215, 0, z5 - 0.10), (0.070, 0.150, 0.190), 0.03); m = __import__("armour").Smith(c, core.d, j); m.strap([(-0.12, 0.085, z5 + 0.01), (0.0, 0.088, zn - 0.005), (0.11, 0.090, z5 - 0.03), (0.06, 0.140, z5 - 0.15), (-0.10, 0.130, z5 - 0.20)], 0.019, 0.024, 0.005)
    return under, c, bare, j, dict(nails=np.array(NAILS), buttons=np.array(buttons).reshape(-1, 3))


def person_at(f, xs, y, z): import peek; return peek.sample(f, np.stack((xs, np.full(len(xs), y), np.full(len(xs), z)), 1).astype(np.float32))
