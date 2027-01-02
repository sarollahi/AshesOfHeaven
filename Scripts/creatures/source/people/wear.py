"""What people are made of: living skin, hair shadow, war paint, woven cloth, leather, painted ceramic. Used by paint_person.py."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, peek
from skin import N, ridge, step, mix, C, warp, cells, grain, wrinkles, vessels, spots, scars, near_line
mix = lambda a, b, t: a + (b - a) * (np.asarray(t, np.float32)[:, None] if np.ndim(t) else t)              # one amount for all points is fine too
from heads import EYE, rims
from face import EAR, EAR_U, EAR_W, EAR_N
E3 = lambda *a: np.array(a, np.float32)
TONE = dict(Lucian=(C(0.455, 0.285, 0.205), C(0.36, 0.145, 0.105)), Maya=(C(0.520, 0.335, 0.235), C(0.47, 0.185, 0.130)), Ivo=(C(0.590, 0.400, 0.310), C(0.55, 0.215, 0.165)), Sael=(C(0.540, 0.370, 0.290), C(0.46, 0.185, 0.145)),
            Survivor=(C(0.560, 0.392, 0.312), C(0.47, 0.195, 0.155)), WalkerMan=(C(0.128, 0.068, 0.041), C(0.150, 0.050, 0.038)), WalkerWoman=(C(0.500, 0.330, 0.222), C(0.455, 0.185, 0.130)))
HAIR = dict(Lucian=C(0.016, 0.012, 0.010), Maya=C(0.040, 0.022, 0.014), Ivo=C(0.090, 0.055, 0.030), Sael=C(0.34, 0.33, 0.32), Survivor=C(0.42, 0.41, 0.395), WalkerMan=C(0.010, 0.009, 0.009), WalkerWoman=C(0.014, 0.011, 0.010))


def pores(l, much):
    """Small holes, no two alike, in skin that is a little uneven; no cracks between them."""
    a, _ = cells(warp(l, 0.006, 0.0008, 61), 0.00120, 62); b, _ = cells(warp(l, 0.005, 0.0006, 64), 0.00205, 65); deep = np.clip(0.55 + 0.9 * N(l, 0.0040, 63), 0, 1.4)
    return much * (-np.exp(-(a / 0.20) ** 2) * 0.000060 * deep - np.exp(-(b / 0.15) ** 2) * 0.000105 * deep + N(l, 0.0017, 66) * 0.000034 + N(l, 0.0042, 67) * 0.000060)


class Face:
    """A living head in face.py's place. hairline(l) says where the scalp begins."""
    def __init__(s, field, name, m): s.f, s.name, s.m, s.at = field, name, m, m["at"]; import act, face; s.lips = act.Lips(m); s.form = face.Form(m.get("points", face.POINTS))

    def ear(s, l):
        """Where the ears are: skin, never scalp."""
        q = l * E3(1, 0, 1) + np.abs(l[:, 1])[:, None] * E3(0, 1, 0) - E3(*(EAR + s.at["ear"])); u, w, n = q @ np.float32(EAR_U), q @ np.float32(EAR_W), q @ np.float32(EAR_N); round_ = np.sqrt(((u - 0.0135) / 0.0190) ** 2 + ((w - 0.0005) / 0.0360) ** 2)
        off = s.form.distance(l[:, 0], l[:, 1], l[:, 2]); near = step(1.08, 0.98, round_) * np.maximum(step(0.0004, 0.0016, off), step(-0.0050, -0.0020, n) * step(0.95, 0.80, round_))
        return np.maximum(near, step(1.55, 1.40, round_) * step(0.0022, 0.0040, off)) * (np.abs(l[:, 1]) > 0.045)          # what stands out here is ear, back and edge as well

    def again(s, l):
        """What an older picture had wrong: hair colour on the ears, eyes and lips on the back of the head."""
        ay, z = np.abs(l[:, 1]), l[:, 2]; return (s.ear(l) > 0) | ((l[:, 0] < -0.050) & (((ay < 0.060) & (z > -0.076) & (z < 0.060)) | (np.abs(z - s.at["mouth"][2] + 0.0655) < 0.010)))
    def fine(s, x): return peek.sample(s.f, x)
    air = fine

    def aux(s, l, n):
        ay, z, x = np.abs(l[:, 1]), l[:, 2], l[:, 0]; e = s.at["eye"]; E = EYE + np.array(e); mo = s.at["mouth"][2] - 0.0655; side = np.sign(l[:, 1]) + (l[:, 1] == 0); ang = np.degrees(np.arctan2(ay - E[1], np.maximum(x - E[0], 1e-5))); up, lo = rims(ang, s.m); eye = np.sqrt(((ay - E[1]) / 0.0205) ** 2 + ((z + 0.001) / 0.0150) ** 2)
        line = 0.066 - 9.0 * np.maximum(ay - 0.030, 0) ** 2 * 3.5 - 0.35 * np.maximum(-0.050 - x, 0) + 0.005 * N(l, 0.012, 40); rag = 0.0034 * N(l * E3(1, 1, 0.30), 0.0021, 43) + 0.0025 * N(l, 0.009, 44); end = 0.010 if s.name in ("Maya", "Survivor", "WalkerWoman") else -0.010; behind = step(-0.100, -0.108, x); hair = np.maximum(step(-0.007, 0.006, z - line + rag), (x < -0.060) * step(0.010, -0.006, x + 0.075 + rag) * (step(end - 0.010, end + 0.010, z + rag) * (1 - behind) + step(-0.052, -0.030, z + 0.35 * np.maximum(-0.09 - x, 0) + rag) * behind))
        ear = s.ear(l); hair = hair * (1 - ear); front = step(-0.078, -0.060, x)
        brow = front * np.exp(-((z - (0.0175 + 0.004 * np.clip((ay - 0.016) / 0.028, 0, 1) - 0.008 * np.clip((ay - 0.040) / 0.016, 0, 1) ** 2)) / (0.0042 * (1.15 - 0.6 * np.clip((ay - 0.012) / 0.040, 0, 1)) * (0.72 if s.name in ("Maya", "Survivor", "WalkerWoman") else 1.1))) ** 2) * step(0.009, 0.014, ay) * step(0.056, 0.048, ay)
        full, arch = s.m["lips"], np.clip(1 - (ay / (0.0258 * s.m.get("mouth", 1.0))) ** 2, 0, 1) ** 0.45; top, foot = (0.0042 + 0.0029 * full) * arch * (1 - 0.14 * np.exp(-(ay / 0.0032) ** 2)), (0.0050 + 0.0034 * full) * arch; soft = 0.0007 + 0.0005 * N(l, 0.004, 45); lips = step(soft, -soft - 0.0006, z - mo - top) * step(soft, -soft - 0.0006, mo - foot - z) * step(0.0, 0.25, arch) * (x > -0.014); beard = s.m["beard"] * step(-0.030, -0.046, z + 0.5 * (ay < 0.011) * (z > -0.05) * 0) * step(-0.100, -0.080, x) * (1 - lips); lid = step(70, 58, np.abs(ang)) * (x > E[0] + 0.0030) * (np.abs(ay - E[1]) < 0.0155); rim = lid * np.exp(-(np.minimum(np.abs(z - up), np.abs(z - lo)) / 0.0011) ** 2)
        return dict(inside=s.lips.inside(l) * (x > -0.065) * step(-0.0020, -0.0040, s.form.distance(x, l[:, 1], z)), ear=ear, front=front, ay=ay, eye=np.where(front > 0.5, eye, 9.0), hair=hair * (s.m.get("bald", 1)), brow=brow, lips=lips, beard=beard, rim=rim, up=up, mo=mo, upper=lid * step(0.0, 0.0035, z - up) * step(0.013, 0.008, z), side=side, old=s.m["age"])

    def relief(s, l, a):
        z, old = l[:, 2], a["old"]; rough = 1.15 - 0.55 * a["upper"]; nose = np.exp(-(a["ay"] / 0.018) ** 2) * step(-0.052, -0.030, z) * step(0.010, -0.005, z); cheek = np.exp(-((a["ay"] - 0.034) / 0.018) ** 2 - ((z + 0.034) / 0.020) ** 2); old2 = max(old - 0.3, 0); h = pores(l, rough * (0.60 + 1.0 * nose + 0.75 * cheek) * (1 - a["lips"])) + grain(l, 0.00085, 0.55 * (1 - 0.8 * a["lips"]), 3)
        crow = np.exp(-((a["ay"] - 0.053) / 0.0070) ** 2) * np.exp(-(z / 0.014) ** 2); under = np.exp(-((a["ay"] - 0.031) / 0.013) ** 2 - ((z + 0.0145) / 0.0055) ** 2)
        h += wrinkles(l, (0, 0, 1), 0.0098, 0.00004 + 0.00066 * old, 23, 9, 0.33) * step(0.024, 0.040, z) * step(0.085, 0.068, z) * step(0.056, 0.040, a["ay"]) + wrinkles(l, (0, 0, 1), 0.0036, 0.00004 + 0.00056 * old, 24, 8) * crow + wrinkles(l, (0, 0.25, 1), 0.0021, 0.00007 + 0.00024 * old, 25, 6) * np.maximum(under, a["upper"]) + wrinkles(l, (0, 1, 0), 0.0017, 0.00015, 26, 7) * a["lips"] + wrinkles(l, (0, 1, 0), 0.0028, 0.00022 * old2, 29, 7) * step(0.0070, 0.0095, z - a["mo"]) * step(0.019, 0.013, z - a["mo"]) * (a["ay"] < 0.022) + (wrinkles(l, (0, 0.95, 0.30), 0.0062, 0.00050 * old2, 27, 8) * np.exp(-((a["ay"] - 0.040) / 0.010) ** 2 - ((z + 0.060) / 0.022) ** 2) + wrinkles(l, (0, 0.5, 0.85), 0.0016, 0.00003 + 0.00007 * old, 31, 3) + wrinkles(l, (0, 0, 1), 0.0120, 0.00006 + 0.00042 * old, 28, 10, 0.3) * step(-0.116, -0.134, z)) * (1 - a["hair"])
        hairs = N(l * E3(1, 1, 0.22), 0.00085, 41); h += a["beard"] * (np.exp(-(cells(l, 0.0016, 42)[0] / 0.20) ** 2) * 0.00013) + a["brow"] * np.maximum(hairs, 0) * 0.00010 + a["hair"] * hairs * 0.00018; return h

    def shade(s, l, n, ao, dent, edge, h, a):
        base, red = TONE[s.name]; pale = 0.25 + 0.75 * min(float(base.mean()) / 0.34, 1); z, ay = l[:, 2], a["ay"]; fine = 0.6 * np.clip(-h / 0.00065, 0, 1) + 0.4 * np.clip(-h / 0.00018, 0, 1); big, small = N(l, 0.030, 50), N(l, 0.0075, 51); blush = np.exp(-((ay - 0.038) / 0.017) ** 2 - ((z + 0.032) / 0.017) ** 2) + 0.9 * np.exp(-(ay / 0.014) ** 2 - ((z + 0.034) / 0.012) ** 2) + 0.9 * (np.abs(l[:, 1]) > 0.072) + 0.5 * np.exp(-(ay / 0.02) ** 2 - ((z + 0.100) / 0.012) ** 2)
        c = base * (1 + 0.07 * big + 0.06 * small + 0.07 * N(l, 0.0026, 52) + 0.05 * N(l, 0.0010, 53))[:, None]; c = mix(c, red, np.clip(0.34 * blush + 0.10 * step(0, 0.7, small + big), 0, 0.6)); c = mix(c, C(0.34, 0.225, 0.215) * (base.mean() / 0.36), np.exp(-((a["eye"] - 0.95) / 0.45) ** 2) * (0.13 + 0.17 * a["old"])); c = mix(c, C(0.42, 0.10, 0.085) * pale, step(0.2, 0.9, vessels(l, 0.0070, 0.040, 54)) * 0.16 * np.clip(blush, 0, 1)); c = mix(c, C(0.20, 0.10, 0.060), np.maximum(0.40 * max(a["old"] - 0.4, 0) * spots(warp(l, 0.008, 0.0030, 47), 0.016, 0.11, 55), 0.45 * spots(warp(l, 0.003, 0.0009, 48), 0.0060, 0.13, 56)) * (0.35 + 0.3 * a["old"]) * (1 - a["lips"]))
        c = mix(c, red * C(0.95, 0.78, 0.86) * (0.6 + 0.4 * pale), a["lips"] * (0.62 if s.name in ("Maya", "WalkerWoman") else 0.42)); c = mix(c, C(0.42, 0.13, 0.11) * pale, a["rim"] * 0.50); c = mix(c, C(0.17, 0.155, 0.150), a["beard"] * (0.42 + 0.3 * np.exp(-(cells(l, 0.0016, 42)[0] / 0.24) ** 2))); c = mix(c, c * C(0.74, 0.62, 0.60), fine); dark = HAIR[s.name]; strokes = step(-0.25, 0.35, N(l * E3(1, 1, 0.20), 0.00075, 41)); c = mix(c, dark, np.clip(a["brow"], 0, 1) * (0.25 + 0.30 * strokes)); c = mix(c, dark * 1.2, a["hair"] * (0.985 if s.name == "WalkerMan" else 0.84 + 0.15 * strokes)); c = mix(c, c * C(0.55, 0.45, 0.44), np.clip(step(0.8, 0.25, dent) * 0.42, 0, 1))
        rough = 0.50 + 0.06 * small + 0.07 * N(l, 0.0019, 58) + 0.10 * fine - 0.08 * np.exp(-(ay / 0.016) ** 2) * (z > -0.055) - 0.10 * a["lips"] - 0.22 * a["rim"]
        if s.name == "Lucian": c, rough = s.warpaint(l, a, c, rough, fine, small)
        w = a["inside"]; c = mix(c, C(0.27, 0.060, 0.055) * (1 + 0.35 * small + 0.25 * N(l, 0.0022, 57))[:, None], w); rough = rough * (1 - w) + 0.20 * w; return c * (0.70 + 0.30 * ao)[:, None], np.clip(rough, 0.1, 0.9), np.zeros(len(l)), np.zeros(len(l))

    def warpaint(s, l, a, c, rough, fine, small):
        """White, worn off by sweat; black round the eyes, running down the face in old cracks; black lips."""
        z, ay = l[:, 2], a["ay"]; y = l[:, 1]; worn = N(warp(l, 0.012, 0.004, 90), 0.016, 91) * 0.5 + N(l, 0.0042, 92) * 0.35 + N(l, 0.0015, 93) * 0.2; where = (1 - a["hair"]) * step(-0.088, -0.050, l[:, 0] + 0.006 * worn) * step(-0.122, -0.088, z + 0.010 * worn); white = where * step(-0.42, -0.08, worn + 0.45 * step(0.075, 0.03, ay) - 0.85 * fine + 0.1); c = mix(c, C(0.60, 0.585, 0.56) * (1 + 0.10 * small)[:, None], white * 0.88)
        w = 0.0042 * N(l, 0.011, 94); t = np.clip(-(z + 0.006) / 0.060, 0, 1); down = np.exp(-((ay - 0.0300 + 0.006 * t + w) / (0.0058 * (1 - t) ** 0.8 + 0.0007)) ** 2) * (z < 0.004) * (z > -0.070); t2 = np.clip((z - 0.006) / 0.050, 0, 1); up = np.exp(-((ay - 0.0310 - 0.004 * t2 + w) / (0.0060 * (1 - t2) ** 0.9 + 0.0006)) ** 2) * (z > 0) * (z < 0.056); eye = step(1.55, 1.05, a["eye"] + 0.30 * small + 0.14 * N(l, 0.0035, 95)); lips = step(0.30, 0.7, a["lips"] + 0.15 * small) + np.exp(-((z - a["mo"] - 0.0006) / (0.0012 + 0.0002 * small)) ** 2) * (ay < 0.038) * (ay > 0.02) * (l[:, 0] > -0.04)
        black = a["front"] * np.clip(np.maximum(np.maximum(down, up), np.maximum(eye, lips)), 0, 1) * step(-0.75, -0.25, worn - 0.5 * fine); rim_ = cells(warp(l, 0.006, 0.0012, 96), 0.0052, 97)[1]; crack = where * step(0.085, 0.015, rim_) * step(0.0, 0.6, N(l, 0.014, 98)); c = mix(c, c * 0.45, crack * white * 0.75); c = mix(c, C(0.013, 0.012, 0.013), black * 0.95); return c, rough + 0.09 * white * (1 - black) + 0.05 * black


class Suit:
    """Woven black cloth; leather on hands and boots."""
    def __init__(s, field, hard, j): s.f, s.hard, s.j = field, hard, j
    def fine(s, x): return peek.sample(s.f, x)
    def air(s, x): return np.minimum(peek.sample(s.f, x), peek.sample(s.hard, x))
    def aux(s, q, n): z, y = q[:, 2], np.abs(q[:, 1]); hand = (y > 0.42) * step(1.10, 1.085, z); boot = step(0.300, 0.290, z); return dict(leather=np.maximum(hand, boot), sole=step(0.030, 0.026, z), a=q[:, 1] * 0.7 + q[:, 0] * 0.7)

    def relief(s, q, a):
        L = a["leather"]; u, v = q[:, 2] / 0.00135, (q[:, 0] * 0.62 + q[:, 1] * 0.78) / 0.00135; over = (np.floor(u) + np.floor(v)) % 2; weave = np.where(over > 0, np.abs(np.sin(np.pi * u)), np.abs(np.sin(np.pi * v))) * 0.00022; seam = ridge(np.sin(q[:, 2] * 0 + (np.abs(q[:, 1]) - 0.075) / 0.0024), 0.25) * (np.abs(np.abs(q[:, 1]) - 0.075) < 0.0035) * (q[:, 2] > 0.95) * 0.0005
        return (weave + N(q, 0.0032, 60) * 0.00016 + wrinkles(q, (0, 0, 1), 0.0070, 0.00035, 61, 4)) * (1 - L) + L * (grain(q, 0.0016, 2.2, 62) + wrinkles(q, (0.3, 0.2, 1), 0.0060, 0.00070, 63, 4)) - seam

    def shade(s, q, n, ao, dent, edge, h, a):
        L = a["leather"]; big, small = N(q, 0.055, 64), N(q, 0.010, 65); low = step(0.55, 0.05, q[:, 2] + 0.10 * big); c = C(0.022, 0.0215, 0.023) * (1 + 0.35 * small + 0.25 * N(q, 0.0016, 66))[:, None]; c = mix(c, C(0.046, 0.043, 0.041), step(0.1, 0.8, big) * 0.6); c = mix(c, C(0.032, 0.021, 0.015) * (1 + 0.4 * small)[:, None], L * 0.85); wear = step(0.55, 0.15, edge) + step(0.3, 0.9, small + 0.4 * big) * 0.5; c = mix(c, C(0.115, 0.085, 0.064), L * np.clip(wear, 0, 1) * 0.45); dust = np.clip(low * 0.75 + step(0.2, 0.9, n[:, 2] + 0.5 * small) * 0.22, 0, 1); c = mix(c, C(0.135, 0.118, 0.100), dust * step(-0.5, 0.5, small + 0.6 * big) * 0.62); c = mix(c, C(0.050, 0.010, 0.009), step(0.48, 0.72, N(warp(q, 0.03, 0.01, 98), 0.060, 67)) * 0.5)
        return c * (0.5 + 0.5 * ao)[:, None], np.clip(0.86 - 0.36 * L + 0.08 * small + 0.15 * dust, 0.2, 0.97), np.zeros(len(q)), np.zeros(len(q))


def emblem(u, v, r):
    """The burden: a ring with worn rays, an upright bar and two arms that hang. In units of r; 1 where the metal is raised."""
    u, v = u / r, v / r; d = np.hypot(u, v); a = np.arctan2(u, v); ring = step(0.085, 0.055, np.abs(d - 0.66)); ray = step(0.55, 0.30, np.abs((a / (2 * np.pi) * 18 + 0.5) % 1 - 0.5) * 2 / np.clip(1.35 - d, 0.05, 1) * 0.55) * (d > 0.72) * (d < 1.02); bar = step(0.075, 0.050, np.abs(u)) * (v < 0.92) * (v > -0.92); arms = step(0.075, 0.05, np.abs(v - 0.16 + 0.55 * np.abs(u))) * (np.abs(u) < 0.46); tips = step(0.07, 0.045, np.abs(np.abs(u) - 0.44)) * (v < -0.02) * (v > -0.42); return np.clip(ring + ray + bar + arms + tips, 0, 1)


class Plates:
    """Dark ceramic, used for years: scratches, chips along the edges, dust, and the sign of those who were lost."""
    def __init__(s, hard, soft, j, tint=C(0.030, 0.031, 0.034), old=1.0): s.h, s.f, s.j, s.tint, s.old = hard, soft, j, tint, old
    def fine(s, x): return peek.sample(s.h, x)
    def air(s, x): return np.minimum(peek.sample(s.f, x), peek.sample(s.h, x))
    def aux(s, q, n): z5 = s.j["spine_05"][2]; S = s.j["upperarm_l"]; ch = emblem(q[:, 1], q[:, 2] - z5 + 0.060, 0.034) * (n[:, 0] > 0.3) * (q[:, 0] > 0.05) * (np.abs(q[:, 1]) < 0.04); sh = emblem(q[:, 0] - S[0], q[:, 2] - S[2] - 0.030, 0.030) * (np.abs(q[:, 1]) > S[1] + 0.03) * (q[:, 2] > S[2] - 0.01); return dict(sign=np.maximum(ch, sh))
    def scratch(s, q): a = ridge(N(warp(q, 0.05, 0.010, 99) * E3(1, 1.0, 0.12), 0.0055, 70), 0.055) * step(0.05, 0.5, N(q, 0.030, 71)); b = ridge(N((q + q[:, (1, 2, 0)] * 0.8) * E3(0.14, 1, 1), 0.0048, 72), 0.045) * step(0.1, 0.55, N(q, 0.026, 73)); return np.maximum(a, b) * s.old
    def relief(s, q, a): return N(q, 0.0013, 74) * 0.00003 + N(q, 0.018, 75) * 0.00022 - s.scratch(q) * 0.00016 + a["sign"] * 0.00075 - np.exp(-(cells(q, 0.033, 76)[0] / 0.055) ** 2) * 0.0006 * s.old

    def shade(s, q, n, ao, dent, edge, h, a):
        big, small = N(q, 0.060, 77), N(q, 0.0085, 78); scr = s.scratch(q); wear = np.clip(step(0.62, 0.22, edge + 0.22 * small) + 0, 0, 1) * s.old; c = s.tint * (1 + 0.30 * big + 0.12 * small)[:, None]; c = mix(c, C(0.20, 0.190, 0.178), np.clip(wear * 0.55 + scr * 0.38, 0, 1)); c = mix(c, C(0.33, 0.315, 0.29), a["sign"] * (0.60 + 0.3 * small)); dust = step(0.95, 0.45, dent) * 0.5 + step(0.25, 0.95, n[:, 2] + 0.4 * small) * 0.30 + step(0.45, 0.05, q[:, 2] + 0.08 * big) * 0.55; c = mix(c, C(0.120, 0.105, 0.088), np.clip(dust, 0, 1) * step(-0.6, 0.4, small + 0.5 * big) * 0.60 * s.old)
        metal = np.clip(wear * 0.55 + a["sign"] * 0.8, 0, 1); return c * (0.5 + 0.5 * ao)[:, None], np.clip(0.44 + 0.08 * small + 0.25 * np.clip(dust, 0, 1) - 0.10 * metal + 0.06 * scr, 0.15, 0.95), metal, np.zeros(len(q))


class Mouth:
    """Teeth that have been used for years, in wet gums; or a tongue."""
    def __init__(s, field, tooth=None): s.f, s.tooth = field, tooth
    def fine(s, x): return peek.sample(s.f, x)
    air = fine
    def aux(s, q, n): return dict(tooth=step(0.00035, 0.00010, peek.sample(s.tooth, q)) if s.tooth else np.zeros(len(q)))
    def relief(s, q, a): T = a["tooth"]; return (1 - T) * (N(q, 0.0011, 120) * 0.00006 + (0 if s.tooth else 1) * np.exp(-(cells(q, 0.0011, 121)[0] / 0.35) ** 2) * 0.00022) + T * N(q * E3(1, 1, 0.3), 0.0009, 122) * 0.000025
    def shade(s, q, n, ao, dent, edge, h, a):
        T = a["tooth"]; small, big = N(q, 0.0022, 123), N(q, 0.007, 124); gum = C(0.36, 0.105, 0.095) * (1 + 0.2 * small + 0.2 * big)[:, None]; root = step(0.0045, 0.0095, np.abs(q[:, 2])); tooth = C(0.56, 0.490, 0.375) * (1 + 0.07 * small + 0.10 * big)[:, None]; tooth = mix(tooth, C(0.36, 0.245, 0.125), np.clip(root * 0.75 + step(0.9, 0.45, dent) * 0.55 + step(0.2, 0.9, N(q * E3(1, 1, 0.25), 0.0016, 125)) * 0.25, 0, 0.85)); c = mix(gum, tooth, T); return c * (0.45 + 0.55 * ao)[:, None], 0.24 - 0.06 * T + 0.05 * small, np.zeros(len(q)), np.zeros(len(q))


# trousers, coat, second thing (shawl, scarf, lapel), coat is knitted?, thickness of the thread
CLOTH = dict(Sael=(C(0.018, 0.021, 0.030), C(0.040, 0.050, 0.070), C(0.030, 0.036, 0.050), False, 0.0016), Ivo=(C(0.030, 0.034, 0.042), C(0.088, 0.058, 0.032), C(0.030, 0.028, 0.026), False, 0.0015), Survivor=(C(0.040, 0.034, 0.030), C(0.125, 0.108, 0.090), C(0.070, 0.020, 0.018), True, 0.0042),
             WalkerMan=(C(0.030, 0.028, 0.026), C(0.052, 0.038, 0.028), C(0.090, 0.088, 0.084), False, 0.0017), WalkerWoman=(C(0.030, 0.030, 0.034), C(0.078, 0.078, 0.080), C(0.140, 0.072, 0.024), False, 0.0016))


def threads(q, size, knit):
    """Thread over thread, or rows of knitted loops."""
    u, v = (q[:, 0] * 0.62 + q[:, 1] * 0.78) / size, q[:, 2] / size
    if knit: a = np.abs((u % 1) - 0.5) * 2; w = (v * 1.25 + 0.9 * np.abs(a - 0.5)) % 1; return (np.sin(np.pi * w) ** 1.3 * np.sin(np.pi * np.clip(a, 0.04, 0.96)) ** 0.9) * size * 0.17
    over = (np.floor(u) + np.floor(v)) % 2; return np.where(over > 0, np.abs(np.sin(np.pi * u)), np.abs(np.sin(np.pi * v))) * size * 0.16


class Under(Suit):
    """Trousers and shoes as before, but the hands are bare skin with nails."""
    def __init__(s, field, hard, j, name, marks): super().__init__(field, hard, j); s.name, s.nails = name, marks["nails"]
    def aux(s, q, n):
        a = super().aux(q, n); y = np.abs(q[:, 1]); H, E = s.j["hand_l"], s.j["lowerarm_l"]; u = (H - E) / np.linalg.norm(H - E); p = np.stack((q[:, 0], y, q[:, 2]), 1); a["hand"] = ((p - H) @ u > -0.10) & (y > 0.30); a["leather"] = a["leather"] * ~a["hand"]; d = np.full(len(q), 9.0)
        if a["hand"].any():
            for x, yy, z, r in s.nails: d = np.minimum(d, np.sqrt(((p - (x, yy, z)) ** 2).sum(1)) / r)
        a["nail"] = step(1.05, 0.90, d); return a
    def skinrelief(s, q, a): J = [s.j[f"{f}_0{k}_l"] for f in ("index", "middle", "ring", "pinky", "thumb") for k in (1, 2, 3)]; p = np.stack((q[:, 0], np.abs(q[:, 1]), q[:, 2]), 1); k = np.max([np.exp(-((p - c) ** 2).sum(1) / 0.011 ** 2) for c in J], 0); old = dict(Survivor=1, Sael=0.9, WalkerMan=0.5).get(s.name, 0.2); return (grain(q, 0.0011, 1.3, 130) + wrinkles(q, (0.1, 0.55, -0.8), 0.0030, 0.00045, 131, 5) * k + wrinkles(q, (0.6, 0.3, 0.2), 0.0075, 0.00018 + 0.00045 * old, 132, 4) + vessels(q, 0.019, 0.075, 133) * (0.0002 + 0.0004 * old)) * (1 - a["nail"])
    def relief(s, q, a): return np.where(a["hand"], s.skinrelief(q, a), super().relief(q, a))
    def shade(s, q, n, ao, dent, edge, h, a):
        c, rough, metal, glow = super().shade(q, n, ao, dent, edge, h, a); t = CLOTH[s.name][0]; L, big, small = a["leather"], N(q, 0.06, 64), N(q, 0.010, 65); cloth = t * (1 + 0.30 * small + 0.25 * N(q, 0.0016, 66) + 0.3 * big)[:, None]; dust = step(0.62, 0.05, q[:, 2] + 0.10 * big) * 0.75 * step(-0.5, 0.5, small + 0.6 * big); cloth = mix(cloth, C(0.135, 0.118, 0.100), dust * 0.6) * (0.5 + 0.5 * ao)[:, None]; c = mix(cloth, c, np.clip(L, 0, 1)); base, red = TONE[s.name]
        skin = base * (1 + 0.08 * small + 0.07 * N(q, 0.0030, 134) + 0.05 * N(q, 0.0011, 135))[:, None]; skin = mix(skin, red, 0.16 + 0.20 * step(0.2, 0.8, small + big)); skin = mix(skin, C(0.16, 0.085, 0.055) * (base.mean() / 0.36), spots(q, 0.012, 0.16, 136) * 0.4); skin = skin * (1 - 0.34 * np.clip(-h / 0.0004, 0, 1))[:, None]; nail = mix(base * 0.8 + red * 0.35, C(0.50, 0.42, 0.33) * (0.4 + base.mean()), 0.45); skin = mix(skin, nail, a["nail"]); skin = mix(skin, C(0.050, 0.040, 0.032), np.clip(step(0.1, 0.9, N(q, 0.016, 137)) * 0.40 + step(0.95, 0.4, dent) * 0.45, 0, 0.7)); H = a["hand"]
        return np.where(H[:, None], skin * (0.65 + 0.35 * ao)[:, None], c), np.where(H, 0.50 - 0.18 * a["nail"] + 0.07 * small, rough), metal, glow


class Over:
    """The coat, jacket, sweater, and what is worn with it."""
    def __init__(s, field, soft, j, name, marks): s.f, s.soft, s.j, s.name, s.buttons = field, soft, j, name, marks["buttons"]
    def fine(s, x): return peek.sample(s.f, x)
    def air(s, x): return np.minimum(peek.sample(s.f, x), peek.sample(s.soft, x))
    def aux(s, q, n):
        z5, zn, zp = s.j["spine_05"][2], s.j["neck_01"][2], s.j["pelvis"][2]; x, y, z = q[:, 0], np.abs(q[:, 1]), q[:, 2]; b = np.full(len(q), 9.0); p = np.stack((x, y, z), 1)
        for c in s.buttons: b = np.minimum(b, np.sqrt(((p - c) ** 2).sum(1)))
        second = dict(Sael=lambda: (np.abs(z - zp - 0.088) < 0.026) & (y < 0.26) | (z > zn + 0.0) & (y < 0.12), Ivo=lambda: (z < zp) & (y < 0.25) | (y > 0.5) & (z < 1.12), Survivor=lambda: z > z5 - 0.168 - 0.55 * np.maximum(-x, 0) + 0.28 * y + 0.30 * np.maximum(y - 0.2, 0) + 0.008 * np.sin(np.arctan2(y, x) * 9), WalkerMan=lambda: (z > zn - 0.025) & (y < 0.14) | (x < -0.150) & (z > z5 - 0.32), WalkerWoman=lambda: (z > zn - 0.025) & (y < 0.14))[s.name]().astype(float); return dict(button=step(0.0125, 0.0110, b), second=second, strap=(s.name == "Sael") * (np.abs(z - zp - 0.088) < 0.026) * (y < 0.26))
    def relief(s, q, a): t = CLOTH[s.name]; W = (threads(q, t[4], True) if t[3] else threads(q, 0.0031, False) * 0.16 + N(q * E3(1, 1, 0.45), 0.0042, 149) * 0.00013) * (1 - a["second"]) + (threads(q, 0.0050, True) if s.name in ("Survivor", "WalkerWoman", "WalkerMan") else threads(q, 0.0031, False) * 0.2) * a["second"]; L = np.clip(a["button"] + a["strap"], 0, 1); return W * (1 - L) + N(q, 0.0030, 140) * 0.00018 * (1 - a["button"]) + wrinkles(q, (0.2, 0.2, 1), 0.012, 0.00035, 141, 3) * (1 - L) + a["strap"] * grain(q, 0.0016, 2.0, 142)
    def shade(s, q, n, ao, dent, edge, h, a):
        t = CLOTH[s.name]; big, small = N(q, 0.065, 143), N(q, 0.011, 144); c = np.where(a["second"][:, None] > 0.5, t[2], t[1]) * (1 + 0.22 * small + 0.26 * big + 0.22 * N(q, 0.0017, 145) + 0.12 * N(q, 0.0007, 146))[:, None]; c = mix(c, c * 1.7 + 0.012, step(0.60, 0.20, edge + 0.2 * small) * 0.5); dust = step(0.75, 0.25, q[:, 2] + 0.14 * big) * 0.8 + step(0.35, 0.95, n[:, 2] + 0.4 * small) * 0.30; c = mix(c, C(0.150, 0.132, 0.112), np.clip(dust, 0, 1) * step(-0.5, 0.5, small + 0.5 * big) * 0.55); c = mix(c, c * 0.35, step(0.42, 0.75, N(warp(q, 0.03, 0.010, 147), 0.055, 148)) * 0.5); c = mix(c, C(0.026, 0.018, 0.013) * (1 + 0.3 * small)[:, None], a["strap"]); c = mix(c, C(0.42, 0.29, 0.11) * (1 + 0.15 * small)[:, None], a["button"]); return c * (0.45 + 0.55 * ao)[:, None], np.clip(0.88 - 0.38 * a["strap"] - 0.52 * a["button"] + 0.06 * small, 0.2, 0.97), a["button"] * 0.9, np.zeros(len(q))
