"""One human arm of the Crawler, sculpted alone and very fine. The shoulder is 0, the arm hangs along -z, the palm looks to +x, the thumb to +y."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from sdf import Field, curve, profile, noise
from body import V, unit, mix, finger, slope, onto
from ceramic import Block, measure, loft, join, flip
A = dict(s=V(0, 0, 0), e=V(-.016, .004, -.372), w=V(.010, .010, -.742), palm=V(.014, .012, -.842))
FINGERS = {"index": (.0265, 9, .98), "middle": (.0085, 2, 1.08), "ring": (-.0095, -5, 1.0), "pinky": (-.0260, -13, .80)}


def joints():
    a = unit(A["palm"] - A["w"]); c = V(0, 1, 0); n = V(-1, 0, 0); out = {}                          # n: out of the back of the hand
    for name, (off, fan, size) in FINGERS.items():
        d = unit(a * np.cos(np.radians(fan)) + c * np.sin(np.radians(fan))); k = A["w"] + a * .098 * (.95 + .05 * size) + c * off + n * (.003 + .002 * (name in ("middle", "ring"))); p = [k]; bend = 5
        for l in (.056, .036, .030): p.append(p[-1] + unit(d * np.cos(np.radians(bend)) - n * np.sin(np.radians(bend))) * l * size); bend += 8
        out[name] = np.array(p)
    k = A["w"] + a * .022 + c * .022 - n * .008; d = unit(a * .66 + c * .68 - n * .30); p = [k]
    for l, e in ((.048, 0), (.040, .18), (.033, .26)): p.append(p[-1] + unit(d - c * e + a * e * .5) * l)
    out["thumb"] = np.array(p); return out, a, c, n


def sculpt(seed=1, h=.0015, thin=1.):
    f = Block((-.085, -.085, -1.055), (.085, .105, .085), h, .035); s, e, w = A["s"], A["e"], A["w"]; fs, a, c, n = joints(); u = unit(e - s); g = unit(w - e); rng = np.random.default_rng(seed); q = lambda *v: V(*v); K = dict(mirror=False); t_ = thin
    tube = lambda p, r, k=.01, **o: f.tube(p, r, k, mirror=False, **o); bundle = lambda p, R, r, m, k, tw, sd: muscle(f, p, R, r, m, k, tw, sd + seed * 100)
    f.egg(s + q(0, 0, .005), (.034, .036, .040), .03); tube((s, mix(s, e, .5), e), (.0250, .0165, .0190), .02)
    bundle((s + q(.018, .018, .035), s + q(.022, .030, -.03), mix(s, e, .46) + q(.004, .016, 0)), (.008, .017 * t_, .004), (.006, .0105, .004), 5, .010, .5, 1); bundle((s + q(-.018, .016, .035), s + q(-.024, .024, -.03), mix(s, e, .46) + q(-.004, .014, 0)), (.008, .016 * t_, .004), (.006, .0105, .004), 5, .010, .5, 2)
    bundle((s + q(.020, -.008, -.02), mix(s, e, .56) + q(.021, 0, 0), e + q(.014, .004, .012)), (.006, .0170 * t_, .0035), (.005, .0092, .0040), 6, .008, .5, 3); bundle((s + q(-.020, -.006, -.03), mix(s, e, .45) + q(-.021, 0, 0), e + q(-.016, 0, .020)), (.007, .0180 * t_, .0045), (.005, .0096, .0042), 7, .008, .4, 4)
    f.egg(e + q(-.021, 0, -.002), (.0135, .0135, .0190), .010); f.egg(e + q(0, .025, .006), (.0120, .0105, .0125), .010); f.egg(e + q(0, -.026, .006), (.0120, .0110, .0125), .010); f.egg(e, (.020, .024, .020), .014)
    tube((e + c * .012, mix(e, w, .5) + c * .013, w + c * .014), (.0150, .0105, .0108), .012); tube((e - c * .012 - q(.006, 0, 0), mix(e, w, .5) - c * .012, w - c * .012), (.0130, .0090, .0092), .012)
    for i, (x, y, R) in enumerate(((.012, .014, .0165), (.014, -.012, .0155), (-.011, .013, .0150), (-.011, -.013, .0135))):
        bundle((e + q(x * .9, y * 1.3, .018), mix(e, w, .24) + q(x * 1.25, y * 1.15, 0), mix(e, w, .62) + q(x, y * .8, 0), w + q(x * .9, y * .6, .01)), (.005, R * .80 * t_, .0062, .0022), (.0042, .0080, .0044, .0025), 5, .007, .5, 11 + i)
    f.egg(w + q(-.006, -.018, .012), (.0095, .0085, .0110), .008); tube((w, w + a * .020), (.0170, .0175), .012, flat=((1, 0, 0), 1.25))                      # the knob of the wrist
    for y in (-.006, .004): tube(curve((mix(e, w, .66) + q(.016, y, 0), w + q(.0165, y, .02), w + q(.0150, y, -.012)), 9), profile((.0022, .0030, .0024), 9), .004)                       # cords inside the wrist
    for name, p in fs.items():
        if name == "thumb": tube((w + a * .004 + c * .012, p[0]), (.0130, .0140), .012); f.egg(mix(w, p[1], .62) - n * .006, (.0155, .0150, .0230), .012); bones(f, p, (.0126, .0104, .0096, .0078), .006, n, c); continue
        b = w + a * .016 + c * FINGERS[name][0] * .55; tube((b, mix(b, p[0], .55), p[0]), (.0092, .0082, .0104), .009); r = np.array((.0100, .0086, .0077, .0064)) * (1 if name != "pinky" else .86); bones(f, p, r, .0045, n, c)
        L = curve((mix(w, b, .3) + n * .0125, mix(b, p[0], .6) + n * .0115, p[0] + n * .0112, mix(p[0], p[1], .6) + n * .0070), 12); tube(L, profile((.0030, .0027, .0028, .0012), 12), .0040)
    f.egg(w + a * .055 - n * .003, (.0135, .0370, .0440), .014); f.egg(w + a * .060 - c * .026 - n * .008, (.0110, .0130, .0330), .012); f.egg(w + a * .062 - n * .022, (.0120, .0150, .0270), .012, carve=True)
    for j, (x0, y0, x1, y1) in enumerate(((.030, .030, .078, -.006), (.050, -.030, .070, .030), (.082, -.034, .088, .020))): L = curve([onto(f, w + a * x + c * y - n * .022) for x, y in ((x0, y0), ((x0 + x1) / 2, (y0 + y1) / 2 - .006), (x1, y1))], 12); tube(L, profile((.0003, .0011, .0003), 12), .0022, carve=True)     # lines of the palm
    smooth = f.d.copy(); run = 0
    for p0, p1, r0, many, size in ((mix(s, e, .1), e, .04, 5, .0020), (mix(e, w, .02), w, .035, 7, .0021), (w, w + a * .10, .03, 7, .0017)):                                                         # veins
        for _ in range(many):
            t = unit(p1 - p0); o = unit(np.cross(t, rng.normal(size=3))); o = unit(o + n * (.9 if run > 11 else .2)); p = p0 + o * r0; go = t.copy(); line = []; run += 1
            for _ in range(int(np.linalg.norm(p1 - p0) / .005)):
                p = onto(f, p, 2); gr = slope(f, p)[1]; line.append(p.copy()); go = unit(go * .80 + t * .22 + rng.normal(size=3) * .22); go = unit(go - gr * (go @ gr)); p = p + go * .005
            if len(line) > 6: tube(curve(line[::2], len(line)), profile((size * .5, size, size * .9, size * .4), len(line)) - .0002, .0024)
    f.vein = smooth - f.d
    o = V(0, 0, -.040); ring = np.array([onto(f, o + V(np.cos(x), np.sin(x), .18 * np.sin(2 * x)) * .045) for x in np.linspace(0, 2 * np.pi, 40)]); f.seams = [(ring, .0026, 1)]; stitch(f, ring, .0026)                  # sewn on
    for p, r in [(p, .0105) for k, v in fs.items() for p in v[1:3]]:                                                                                   # folds on the knuckles
        for z in (-.0030, 0, .0030):
            x = onto(f, p + n * r - a * z); L = np.array([onto(f, x + c * y - n * abs(y) * .35) for y in np.linspace(-.0065, .0065, 7)]); tube(L, profile((.0002, .0009, .0002), 7), .0016, carve=True)
    f.rough(.040, .0011, 1 + seed, .005); f.rough(.014, .0007, 2 + seed, .005); f.rough(.0058, .0004, 3 + seed, .005); return f


def bones(f, p, r, k, n, c):
    for a, b, ra, rb in zip(p, p[1:], r, r[1:]): f.tube((a, mix(a, b, .5), b), (ra * .97, (ra + rb) * .485, rb * .97), k, mirror=False)
    for q, s in zip(p[1:-1], r[1:]): f.egg(q - (q - q) + n * .0008, (s * 1.03, s * 1.05, s * 1.06), k)
    d = unit(p[-1] - p[-2]); f.egg(p[-1] - d * .002 - n * .0015, (r[-1] * .98, r[-1] * 1.0, r[-1] * 1.20), .004)                                                   # fingertip
    side = unit(np.cross(d, n)); x = p[-1] - d * .0045 + n * r[-1] * .86; f.tube((x - side * r[-1] * .66 - d * .003, x - side * r[-1] * .74 + d * .006), .0011, .0012, mirror=False); f.tube((x + side * r[-1] * .66 - d * .003, x + side * r[-1] * .74 + d * .006), .0011, .0012, mirror=False); f.tube((x - side * r[-1] * .5 - d * .0052, x + side * r[-1] * .5 - d * .0052), .0011, .0012, mirror=False)      # bed of the nail


def nails():
    fs, a, c, n = joints(); out = []
    for name, p in fs.items():
        r = {"thumb": .0074, "pinky": .0053}.get(name, .0062); d = unit(p[-1] - p[-2]); nn = unit(n - d * (n @ d)); side = np.cross(d, nn); x = p[-1] - d * .0095 + nn * r * .80; t = np.linspace(0, 1, 8); L = x + d * (.0195 * t)[:, None] + nn * (.0016 * np.sin(t * 2.6) - .0008 * t)[:, None]; out.append(loft(L, r * .74 * np.interp(t, (0, .2, .8, 1), (.72, 1, .95, .45)), np.full(8, .00085), side, 14, 3))
    return join(out)


def muscle(f, path, R, r, n, k, twist, seed, steps=12):
    rng = np.random.default_rng(seed); line = curve(path, steps); R, r = profile(R, steps), profile(r, steps); t = np.gradient(line, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True); side = unit(np.cross(t[0], (.13, .31, .94))); fr = []
    for v in t: side = unit(side - v * (side @ v)); fr.append((side.copy(), np.cross(v, side)))
    for i in range(n):
        a = 2 * np.pi * (i + rng.uniform(-.25, .25)) / n + twist * rng.uniform(.6, 1.3) * np.linspace(0, 1, steps); o = np.array([(x[0] * np.cos(b) + x[1] * np.sin(b)) * q for x, b, q in zip(fr, a, R * rng.uniform(.88, 1.12))]); f.tube(line + o, r * rng.uniform(.8, 1.18), k, mirror=False)


def stitch(f, line, wide, gap=.0085):
    m = len(line) * 2; L = curve(line, m); G = np.array([slope(f, p)[1] for p in L]); f.tube(L + G * wide * .15, profile((wide * 1.4, wide * 1.9, wide * 1.9, wide * 1.4), m), .004, mirror=False); f.tube(L + G * wide * 1.15, np.full(m, wide * .72), .0016, mirror=False, carve=True); T = np.gradient(L, axis=0); far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))))
    for d in np.arange(.005, far[-1] - .003, gap):
        i = min(int(np.searchsorted(far, d)), m - 1); s = unit(np.cross(T[i], G[i])); q = [onto(f, L[i] + s * x + unit(T[i]) * x * .25, 4) + G[i] * y for x, y in ((-.0068, -.0006), (-.0046, .0013), (0, .0022), (.0046, .0013), (.0068, -.0006))]; f.tube(curve(q, 9), .00100, .0006, mirror=False)
