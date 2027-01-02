"""Paints the Hound: paint.py <body|head|hard> [dots] . Every dot of the picture knows its place on the fine shape, so
pores, veins, soot and cracks follow the body and not the flattening. Writes made/<part>_{color,normal,orm,glow}.png"""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, peek, place, face, mask
from multiprocessing import Pool
from fields import load, MADE
from sdf import noise
OUT = os.environ.get("OUT", MADE); PART = sys.argv[1]; S = int(sys.argv[2]) if len(sys.argv) > 2 else 4096
M = np.load(os.path.join(MADE, PART + "_mesh.npz")); M = {k: M[k] for k in M.files}
F = {n: load(n) for n in ("flesh", "plates", "head", "teeth")}; FORM = face.Form(face.POINTS)


def raster(uv):
    """Which triangle covers each dot, and where in it."""
    p = uv * (S, S); lo = np.floor(p.min(1) - 0.5).astype(int); size = (np.ceil(p.max(1) + 0.5).astype(int) - lo).max(1); who = np.full(S * S, -1, np.int32); bar = np.zeros((S * S, 2), np.float32)
    for a, b in zip((0, 3, 5, 8, 12, 18, 28, 45, 80, 160, 400), (3, 5, 8, 12, 18, 28, 45, 80, 160, 400, 5000)):
        group = np.nonzero((size > a) & (size <= b))[0]; w = min(b, int(size.max()))
        for g in np.array_split(group, max(1, len(group) * w * w // 3000000 + 1)) if len(group) else ():
            gx, gy = np.meshgrid(np.arange(w), np.arange(w)); px = lo[g, 0, None] + gx.ravel(); py = lo[g, 1, None] + gy.ravel(); x, y = px + 0.5, py + 0.5; q = p[g]
            d = ((q[:, 1, 1] - q[:, 2, 1]) * (q[:, 0, 0] - q[:, 2, 0]) + (q[:, 2, 0] - q[:, 1, 0]) * (q[:, 0, 1] - q[:, 2, 1]))[:, None]; d = np.where(np.abs(d) < 1e-9, 1e-9, d)
            u = ((q[:, 1, 1] - q[:, 2, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 2, 0] - q[:, 1, 0])[:, None] * (y - q[:, 2, 1, None])) / d
            v = ((q[:, 2, 1] - q[:, 0, 1])[:, None] * (x - q[:, 2, 0, None]) + (q[:, 0, 0] - q[:, 2, 0])[:, None] * (y - q[:, 2, 1, None])) / d
            ok = (u > -0.002) & (v > -0.002) & (u + v < 1.002) & (px >= 0) & (py >= 0) & (px < S) & (py < S); r, c = np.nonzero(ok); k = py[r, c] * S + px[r, c]; who[k] = g[r]; bar[k, 0] = u[r, c]; bar[k, 1] = v[r, c]
    return who, bar


from skin import N, ridge, step, mix, C, warp, cells, grain, wrinkles, vessels, spots, scars, near_line
import body as shape
from sdf import curve


def laid(field, pts, n=70): return shape.drape(F[field], curve(pts, n))


RING = [(0.452 + 0.007 * np.sin(3 * a), 0.085 * np.sin(a), 0.838 + 0.095 * np.cos(a)) for a in np.linspace(0, 2 * np.pi, 15)]                 # the head was sewn on
CUTS = dict(head=[(laid("head", RING, 130), 1)],
            body=[(laid("flesh", p), s) for p, s in (
                (((0.22, 0.09, 0.80), (0.12, 0.125, 0.74), (0.02, 0.125, 0.66), (-0.05, 0.11, 0.60)), 1), (((0.24, -0.05, 0.72), (0.18, -0.10, 0.68), (0.10, -0.12, 0.70)), 0), (((-0.36, -0.10, 0.60), (-0.38, -0.10, 0.50), (-0.33, -0.08, 0.42)), 1),
                (((0.03, 0.37, 0.92), (0.07, 0.40, 0.82), (0.10, 0.40, 0.70)), 0), (((0.10, -0.42, 0.66), (0.16, -0.43, 0.58), (0.20, -0.43, 0.50)), 1), (((-0.44, 0.09, 0.66), (-0.52, 0.09, 0.62), (-0.58, 0.07, 0.58)), 0))])


def places(q, n=None):
    """What belongs where: face, inside of the head, limbs, soot, wounds."""
    l = place.local(q).astype(np.float32); ay = np.abs(l[:, 1]); wy = np.abs(q[:, 1]); head_ = q[:, 0] > 0.45; shell = FORM.distance(l[:, 0], l[:, 1], l[:, 2]); inner = ((shell < -0.0060) & (l[:, 0] > -0.155) & head_ & (np.abs(l[:, 2]) < 0.125)).astype(np.float32)
    face_ = step(-0.135, -0.085, l[:, 0]) * head_ * (1 - inner); plate = peek.sample(F["plates"], q); near = np.exp(-np.maximum(plate, 0) / 0.0075); big, mid, small = N(q, 0.11, 10), N(q, 0.034, 11), N(q, 0.009, 12); streak = N(q * np.array((1, 1, 0.16), np.float32), 0.010, 13)
    front, hind = step(0.24, 0.32, wy), (1 - step(0.10, 0.2, wy)) * step(-0.15, -0.28, q[:, 0])
    soot = np.maximum(front * np.maximum(step(0.92, 0.30, q[:, 2] + 0.16 * streak + 0.08 * mid), 0.7 * step(1.00, 1.12, q[:, 2] + 0.04 * mid)), hind * step(0.52, 0.16, q[:, 2] + 0.12 * streak + 0.05 * mid)); limb = np.maximum(front, hind)
    eye = np.sqrt(((ay - 0.0318) / 0.0215) ** 2 + ((l[:, 2] + 0.001) / 0.0165) ** 2); lips = face_ * step(0.026, 0.019, ay) * np.exp(-((l[:, 2] + 0.0665) / 0.0076) ** 4); split = face_ * step(0.0062, 0.0014, ay + 0.0016 * small)
    # the flat cut through the face: there is no skin on it, but the layers under the skin, by their depth
    cut = head_ * step(0.55, 0.85, np.abs(n[:, 1])) * (ay < mask.SLIT + 0.0016) if n is not None and PART == "head" else np.zeros(len(q), np.float32); cut = cut.astype(np.float32); face_, inner = face_ * (1 - cut), inner * (1 - cut); split = split * (1 - cut); lips = lips * (1 - cut); deep = -shell
    if cut.any(): deep = np.maximum(deep, -peek.sample(F["head"], (q - n * 0.0055).astype(np.float32)) / place.SIZE)                                      # the nose too: how far the skin is, a little beside the cut
    deep = deep + 0.0004 * small + 0.0003 * mid
    return dict(cut=cut, deep=deep, fat=step(0.0009, 0.0014, deep) * step(0.0036, 0.0025, deep + 0.0009 * mid), meat=step(0.0025, 0.0036, deep + 0.0009 * mid), l=l, ay=ay, head=head_, face=face_, inner=inner, near=near * (1 - inner) * (1 - face_), big=big, mid=mid, small=small, soot=np.clip(soot, 0, 1), limb=limb, eye=eye, lips=lips, split=split, streak=streak)


def fibres(l, m):
    """Torn muscle and lumps of fat: what stands out on the cut."""
    w = warp(l, 0.016, 0.0030, 141); lump, rim = cells(warp(l, 0.006, 0.0012, 144), 0.0026, 145); bundle = wrinkles(w, (0.86, 0, 0.51), 0.0031, 0.00095, 146, 11); thread = wrinkles(w, (0.86, 0, 0.51), 0.0011, 0.00034, 147, 14)
    return (bundle + thread + N(l, 0.0075, 148) * 0.00055) * m["meat"] + (np.exp(-(lump / 0.55) ** 2) * 0.00034 - np.exp(-(rim / 0.16) ** 2) * 0.00013 + N(l, 0.005, 149) * 0.00025) * m["fat"] + N(l, 0.0012, 150) * 0.00006


def relief(q, m):
    """The fine relief of the skin: pores and lines everywhere, wrinkles where skin bends, veins, scars, stitches."""
    f, l, z = m["face"], m["l"], m["l"][:, 2]; out, thin = 1 - m["inner"], 0.35 + 0.65 * (1 - f); h = grain(q, 0.0011, 1.15, 3) * out * (1 + 0.5 * f * step(0.040, 0.012, m["ay"]) * step(0.030, -0.030, z))
    along = np.where(m["limb"][:, None] > 0.5, np.float32((0.30, 0.10, -0.95)), np.float32((1, 0, 0))); body_ = (1 - f) * out
    h += wrinkles(q, along, 0.0085, 0.00085, 21) * body_ * (0.45 + 0.55 * step(-0.3, 0.5, m["mid"])) + wrinkles(q, (0, 0, 1), 0.0060, 0.00050, 22, 7) * body_ * 0.5
    if m["head"].any():
        out_eye = (l - np.float32((-0.026, 0.0, -0.001))) * np.float32((1, 0, 1)); crow = np.exp(-((m["ay"] - 0.052) / 0.0075) ** 2) * np.exp(-(z / 0.016) ** 2); lid = np.exp(-((m["eye"] - 0.75) / 0.42) ** 2)
        h += f * (wrinkles(l, (0, 0, 1), 0.0100, 0.00046, 23, 9, 0.35) * step(0.022, 0.040, z) * step(0.090, 0.070, z) + wrinkles(l, (0, 0, 1), 0.0042, 0.00042, 24, 6) * crow + wrinkles(l, (0, 0, 1), 0.0023, 0.00022, 25, 6) * lid + wrinkles(l, (0, 1, 0), 0.0027, 0.00044, 26, 7) * m["lips"] * 1.25 + wrinkles(l, (0, 0.8, 0.6), 0.0062, 0.00022, 27) * step(-0.030, -0.085, z))
        stitch = step(0.15, 0.06, np.abs((z / 0.0098 + 0.15 * N(q, 0.02, 90)) % 1 - 0.5)); hole = np.exp(-((m["ay"] - 0.0068) / 0.0011) ** 2) * stitch * f; h += -hole * 0.0011 + f * np.exp(-((m["ay"] - 0.0038) / 0.0017) ** 2) * (0.00055 + 0.0004 * m["small"]) - f * stitch * step(0.0068, 0.0060, m["ay"]) * 0.00022; m["hole"] = hole; m["stitch"] = f * stitch * step(0.0072, 0.0060, m["ay"])
    else: m["hole"] = m["stitch"] = np.zeros(len(q), np.float32)
    v = step(0, 0.9, vessels(q, 0.050, 0.060, 6)) * np.clip(0.55 + m["big"] * 1.1, 0, 1) * out * (1 - 0.70 * f); m["vein"] = v; h += v * 0.00070 * thin - ridge(N(q, 0.0032, 28), 0.5) ** 2 * 0.00012 * m["soot"]
    m["scar"] = np.zeros(len(q), np.float32); m["thread"] = m["scar"].copy()
    for i, (line, sewn) in enumerate(CUTS[PART]): a, b, c = scars(q, [line], 0.0030 if PART == "head" else 0.0036, 0.0095 if sewn else 0, 30 * i); h += a * out; m["scar"] = np.maximum(m["scar"], b * out); m["thread"] = np.maximum(m["thread"], c * out)
    h += m["inner"] * (wrinkles(q, (0, 0.6, 0.8), 0.0048, 0.00065, 29, 4) + N(q, 0.0021, 31) * 0.00012)
    if m["cut"].any(): h = h * (1 - m["cut"]) + fibres(l, m) * m["cut"]; m["hole"], m["stitch"], m["scar"], m["thread"], m["vein"] = (m[k] * (1 - m["cut"]) for k in ("hole", "stitch", "scar", "thread", "vein"))
    return h



def flesh(q, n, ao, dent, edge):
    m = places(q, n); h = relief(q, m); f, l, ay, z, inner, soot, big, mid, small, near = (m[k] for k in ("face", "l", "ay", "l", "inner", "soot", "big", "mid", "small", "near")); z = l[:, 2]; fine = np.clip(-h / 0.00035, 0, 1)
    # dead skin: grey and yellow above, blood that has sunk below; red where it is thin
    color = mix(C(0.345, 0.290, 0.258), C(0.205, 0.182, 0.195), step(-0.45, 0.55, big + 0.4 * mid)); color = mix(color, C(0.330, 0.295, 0.205), step(0.0, 0.8, N(q, 0.060, 14) + 0.3 * small) * 0.38); low = step(0.25, -0.75, n[:, 2] + 0.45 * mid); color = mix(color, C(0.205, 0.095, 0.115), low * 0.46 * (1 - 0.35 * f))
    color = mix(color, C(0.500, 0.415, 0.365), f * 0.72); color = mix(color, C(0.310, 0.155, 0.165), f * step(-0.1, 0.7, N(l, 0.020, 15) + 0.8 * np.exp(-((ay - 0.040) / 0.016) ** 2 - ((z + 0.032) / 0.018) ** 2) - 0.15) * 0.42)
    color = color * (1 + 0.13 * small + 0.10 * N(q, 0.0030, 16) + 0.07 * N(q, 0.0011, 17))[:, None]; color = mix(color, C(0.300, 0.060, 0.060), step(0.1, 0.9, vessels(q, 0.0095, 0.045, 18)) * (0.30 + 0.25 * f) * step(-0.3, 0.5, mid)); color = mix(color, C(0.120, 0.118, 0.175), m["vein"] * 0.50)
    color = mix(color, C(0.135, 0.080, 0.055), np.maximum(spots(q, 0.021, 0.22, 19), 0.7 * spots(q, 0.0080, 0.18, 20)) * (0.55 - 0.25 * f) * (1 - inner)); color = color * (1 - 0.42 * fine * (1 - 0.3 * f))[:, None]
    color = mix(color, C(0.430, 0.245, 0.225), m["scar"] * 0.62); color = mix(color, C(0.012, 0.011, 0.011), m["thread"] * 0.95)
    color = mix(color, C(0.034, 0.031, 0.031) * (1 + 0.5 * small + 0.5 * N(q, 0.0025, 34))[:, None], np.clip(soot * (0.86 + 0.14 * fine) + 0.0 * ao, 0, 1) * 0.93); color = mix(color, C(0.050, 0.042, 0.034), step(0.80, 0.25, dent) * (1 - f) * (1 - inner) * 0.85); color = mix(color, C(0.085, 0.020, 0.020), near * step(0.9, 0.35, near) * 0.85)
    if m["head"].any():
        color = mix(color, C(0.150, 0.085, 0.105), f * step(1.45, 0.45, m["eye"] + 0.25 * small) * 0.62); run = z + 0.010; wob = 0.0032 * N(l * np.float32((0.2, 0.2, 1)), 0.012, 35)
        tear = np.maximum(np.exp(-((ay - 0.0265 - wob) / (0.0019 + 0.0010 * small)) ** 2), 0.8 * np.exp(-((ay - 0.0352 - wob) / 0.0013) ** 2) * step(-0.060, -0.030, z)) * f * (run < 0.005) * step(-0.112, -0.062, z + 0.03 * small); tear = np.clip(tear * 1.2, 0, 1) * (0.72 + 0.28 * np.clip(small + 0.5, 0, 1))
        lid = f * np.exp(-((z + 0.0030) / 0.0014) ** 2) * (np.abs(ay - 0.0318) < 0.0150); color = mix(color, C(0.022, 0.014, 0.014), np.maximum(tear * 0.90, lid * 0.85)); color = mix(color, C(0.170, 0.078, 0.092) * (1 - 0.35 * fine)[:, None], m["lips"] * 0.74)
        raw = np.maximum(m["split"], np.maximum(m["hole"] * 0.9, 0.45 * f * step(0.016, 0.004, ay + 0.010 * mid))); color = mix(color, C(0.090, 0.012, 0.013), raw * 0.90); color = mix(color, C(0.010, 0.009, 0.009), m["stitch"] * step(-0.25, 0.1, N(l, 0.016, 36)) * 0.92)
        meat = mix(C(0.170, 0.020, 0.024), C(0.310, 0.105, 0.095), step(0.1, 0.7, N(q, 0.0065, 37) + 0.4 * mid)) * (1 - 0.45 * fine)[:, None]; color = mix(color, meat, inner)
        if m["cut"].any():
            c, low_ = m["cut"], np.clip(-h / 0.00075, 0, 1); blood = step(0.15, 0.75, N(warp(l, 0.012, 0.004, 151), 0.010, 154) + 0.5 * low_)
            layer = mix(C(0.360, 0.205, 0.175), C(0.400, 0.225, 0.095) * (1 + 0.20 * small)[:, None], m["fat"]); red = mix(C(0.185, 0.022, 0.020), C(0.300, 0.085, 0.066), step(-0.2, 0.7, N(l, 0.0042, 155)) * (1 - low_)); layer = mix(layer, red, m["meat"])
            layer = mix(layer, C(0.100, 0.007, 0.008), np.maximum(blood * 0.70, low_ * 0.75)); color = mix(color, layer, c); raw = raw * (1 - c)
        r = np.sqrt(ay ** 2 + (z + 0.012) ** 2); glow = ((l[:, 0] < -0.124) & (r < 0.030) & m["head"]) * step(-0.124, -0.175, l[:, 0])
    else: tear = raw = glow = np.zeros(len(q), np.float32)
    # dry and greasy places, and where it is wet
    wet = np.maximum(np.maximum(raw, inner), np.maximum(tear * 0.8, step(0.25, 0.75, N(warp(q, 0.05, 0.015, 95), 0.060, 38) + 0.35 * m["streak"]) * (0.85 - 0.25 * soot))); rough = 0.56 + 0.10 * small - 0.07 * m["vein"] + 0.10 * fine - 0.13 * m["scar"] - f * (0.11 + 0.07 * np.exp(-(ay / 0.016) ** 2)) + 0.13 * soot; rough = rough + (0.16 + 0.05 * small - rough) * np.clip(wet, 0, 1) * 0.88; rough = rough + (0.20 + 0.16 * step(-0.3, 0.5, N(l, 0.0034, 156)) - rough) * m["cut"]
    return h, color * (0.60 + 0.40 * ao)[:, None], np.clip(rough, 0.08, 0.95), np.zeros(len(q)), glow


def hard(q, n, ao, dent, edge, tooth):
    l = place.local(q).astype(np.float32); mid, small = N(q, 0.030, 30), N(q, 0.007, 31); root = np.exp(-np.maximum(peek.sample(F["flesh"], q), 0) / 0.016)
    grain = N(q * (0.35, 1, 0.35), 0.0030, 32); craq = ridge(N(warp(q, 0.016, 0.005, 80), 0.019, 33), 0.045); dust = step(0.0, 0.9, n[:, 2] * 0.6 + mid * 0.7)
    h = grain * 0.00013 + N(q, 0.0011, 34) * 0.00003 - craq * 0.00042 + small * 0.00018; wear = step(0.26, 0.02, edge) * (0.45 + 0.55 * step(-0.2, 0.6, mid))
    color = C(0.030, 0.030, 0.034) * (1 + 0.5 * mid + 0.45 * grain)[:, None]; color = mix(color, C(0.090, 0.085, 0.082), dust * 0.55); color = mix(color, C(0.33, 0.305, 0.28), wear * (0.55 + 0.45 * np.clip(grain + 0.5, 0, 1)) * 0.75); color = mix(color, C(0.055, 0.020, 0.018), root * 0.7); color = mix(color, C(0.006, 0.006, 0.007), craq * 0.9)
    spine = (np.abs(q[:, 1]) < 0.012) * (q[:, 0] < 0.45) * (q[:, 2] > 0.6); glow = craq * step(0.10, 0.9, mid + 0.35) * np.maximum(spine * 0.9, 0.35 * (q[:, 2] > 0.9)) * step(0.10, 0.45, root + 0.25)
    rough = np.clip(0.43 + 0.12 * grain + 0.20 * dust * 0.6 - 0.10 * wear, 0.15, 0.9)
    bone = mix(C(0.60, 0.53, 0.42) * (1 + 0.15 * grain)[:, None], C(0.17, 0.085, 0.050), step(0.35, 1.0, np.exp(-np.maximum(peek.sample(F["head"], q), 0) / 0.0045))); t = tooth.astype(np.float32); h = h * (1 - 0.72 * t); color = mix(color, bone, t); rough = rough + (0.20 + 0.06 * small - rough) * t; glow = glow * (1 - t)
    return h, color * (0.5 + 0.5 * ao)[:, None], rough, np.zeros(len(q)), glow


def one(job):
    k, who, bar = job; t = M["t"][who]; b = np.column_stack((bar, 1 - bar.sum(1))).astype(np.float32)[..., None]; p = (M["v"][t] * b).sum(1); n = (M["n"][t] * b).sum(1); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    tan = (M["tan"][who] * b).sum(1); tan -= n * (tan * n).sum(1, keepdims=True); tan /= np.linalg.norm(tan, axis=1, keepdims=True) + 1e-9; bit = np.cross(n, tan) * M["sign"][who][:, :1]
    tooth = (who >= int(M["first_tooth"])) if PART == "hard" else np.zeros(len(who), bool)
    def fine(x):
        if PART != "hard": return peek.sample(F["flesh" if PART == "body" else "head"], x)
        d = peek.sample(F["plates"], x); d[tooth] = peek.sample(F["teeth"], place.local(x[tooth]).astype(np.float32)) * place.SIZE; return d
    def slope(x, e): return np.stack([fine(x + s) - fine(x - s) for s in np.eye(3, dtype=np.float32) * e], 1)
    e = 0.0019 if PART == "body" else 0.00095; q = p.copy()
    for _ in range(2): g = slope(q, e); g /= np.linalg.norm(g, axis=1, keepdims=True) + 1e-9; q -= g * np.clip(fine(q), -0.004, 0.004)[:, None]
    f = slope(q, e); f /= np.linalg.norm(f, axis=1, keepdims=True) + 1e-9; f = np.where((f * n).sum(1, keepdims=True) < 0.1, n, f).astype(np.float32); q = q.astype(np.float32)
    def air(x): d = np.minimum(peek.sample(F["flesh"], x), peek.sample(F["plates"], x)); return d if PART == "body" else np.where(x[:, 0] > place.CUT, peek.sample(F["head"], x), d)
    ao = np.ones(len(q), np.float32)
    for r in (0.004, 0.010, 0.022, 0.045): a = np.clip(air(q + f * min(r, 0.028)) / min(r, 0.028), 0, 1); ao *= 0.42 + 0.58 * a
    dent = np.clip(fine(q + f * 0.005) / 0.005, 0, 1); edge = np.clip(-fine(q - f * 0.0045) / 0.0045, 0, 1)
    if PART == "hard":
        h, color, rough, metal, glow = hard(q, f, ao, dent, edge, tooth); up = lambda x: hard(x, f, ao, dent, edge, tooth)[0]
    else: h, color, rough, metal, glow = flesh(q, f, ao, dent, edge); m = places(q, f); again = lambda x: (lambda l: dict(m, l=l, ay=np.abs(l[:, 1])))(place.local(x).astype(np.float32)); up = lambda x: relief(x, again(x))
    d = 0.00035 if PART != "body" else 0.0006; t2 = tan - f * (tan * f).sum(1, keepdims=True); t2 /= np.linalg.norm(t2, axis=1, keepdims=True) + 1e-9; b2 = np.cross(f, t2); g = f - t2 * ((up(q + t2 * d) - h) / d)[:, None] - b2 * ((up(q + b2 * d) - h) / d)[:, None]; g /= np.linalg.norm(g, axis=1, keepdims=True)
    nt = np.stack([(g * a).sum(1) for a in (tan, bit, n)], 1); nt[:, 2] = np.maximum(nt[:, 2], 0.05); nt /= np.linalg.norm(nt, axis=1, keepdims=True); color = np.clip(color, 0.003, 0.9); srgb = np.where(color < 0.0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - 0.055)
    u8 = lambda a: (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8); return k, u8(srgb), u8(nt * 0.5 + 0.5), u8(np.stack((ao, rough, metal), 1)), u8(glow)


if __name__ == "__main__":
    t0 = time.time(); who, bar = raster(M["uv"]); k = np.nonzero(who >= 0)[0]
    if os.environ.get("ONLY") == "cut": b = np.column_stack((bar[k], 1 - bar[k].sum(1)))[..., None]; t = M["t"][who[k]]; k = k[(np.abs((M["n"][t] * b).sum(1)[:, 1]) > 0.5) & (np.abs(place.local((M["v"][t] * b).sum(1))[:, 1]) < mask.SLIT + 0.0016)]
    print("PAINT", PART, S, "dots", len(k), round(time.time() - t0, 1), "s", flush=True)
    out = [np.zeros((S * S, 3), np.uint8) for _ in range(3)] + [np.zeros(S * S, np.uint8)]; out[1][:] = (128, 128, 255); parts = np.array_split(k, max(3, len(k) // 250000))
    with Pool(int(os.environ.get("HANDS", 3))) as pool:
        for j, *a in pool.imap_unordered(one, ((x, who[x], bar[x]) for x in parts)):
            for o, v in zip(out, a): o[j] = v
    near = np.arange(S * S).reshape(S, S); have = (who >= 0).reshape(S, S)                                        # past the edges, so that no seam shows from afar
    for _ in range(6):
        for ax, sh in ((0, 1), (0, -1), (1, 1), (1, -1)): r, hr = np.roll(near, sh, ax), np.roll(have, sh, ax); take = ~have & hr; near[take] = r[take]; have |= take
    near = near.ravel()
    from zlib import crc32
    for name, o in zip(("color", "normal", "orm", "glow"), out):
        a = o[near].reshape(S, S, -1)[::-1]; a = np.repeat(a, 3, 2) if a.shape[2] == 1 else a; peek.png(os.path.join(OUT, f"{PART}_{name}.png"), a.astype(np.float32) / 255); print("PAINT", PART, name, crc32(a.tobytes()), flush=True)
    print("PAINT", PART, "done", round(time.time() - t0, 1), "s", flush=True)
