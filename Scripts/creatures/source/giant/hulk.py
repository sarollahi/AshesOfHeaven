"""The Giant: no head, strands where the face should be, organ pipes on its back, a ribcage that opens like jaws, a skin sewn together from many."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from sdf import Field, curve, profile, noise
from body import V, unit, mix, slope, onto
from ceramic import measure, measured, loft, join, flip, shell, smax, outward, blade
J = dict(pelvis=V(-.330, 0, .720), spine1=V(-.250, 0, .860), spine2=V(-.110, 0, 1.010), spine3=V(.060, 0, 1.110), neck=V(.215, 0, 1.140), stump=V(.300, 0, 1.100),
         clavicle=V(.130, .100, 1.150), arm=V(.130, .345, 1.120), elbow=V(.050, .560, .720), hand=V(.215, .515, .285), knuckle=V(.270, .505, .135), hip=V(-.330, .165, .690), knee=V(-.090, .265, .440), ankle=V(-.350, .270, .145), ball=V(-.225, .285, .045), toe=V(-.085, .300, .030))
RIB = [(1.045, .215, .165), (.975, .250, .180), (.900, .255, .180), (.825, .235, .168), (.752, .195, .150), (.690, .140, .125)]                          # height, how far forward, half width


def fingers():
    """Four thick fingers, folded: it walks on the middle joints. The thumb stands off."""
    w, k = J["hand"], J["knuckle"]; out = {}
    for n, y, s in (("index", -.060, 1.), ("middle", -.018, 1.06), ("ring", .026, 1.), ("pinky", .066, .84)):
        a = w + V(.045, y * .95, -.075); b = a + V(.085, y * .10, -.085) * s; b[2] = .040; c = b + V(-.072, 0, .004) * s; c[2] = .034; d = c + V(-.040, 0, .022) * s; out[n] = np.array((a, b, c, d))
    out["thumb"] = np.array((w + V(.020, -.070, -.030), w + V(.060, -.120, -.090), w + V(.100, -.125, -.150), w + V(.120, -.110, -.195))); return out


def toes():
    b = J["ball"]; return {n: np.array((b + V(-.02, y, .012), b + V(.060, y * 1.25, .012) * (1, 1, 1), b + V(.060 + .060 * s, y * 1.45, -.006), b + V(.060 + .105 * s, y * 1.55, -.018))) for n, y, s in (("big", -.046, 1.1), ("mid", .002, 1.), ("out", .046, .86))}


def body(f):
    m = lambda p, R, r, n, k=.014, tw=.5, sd=0, st=12, **o: f.bundle(p, R, r, n, k, tw, sd, st, **o); j = J; rng = np.random.default_rng(5)
    # the trunk: a barrel bent forward, a hump over the shoulders, a starved waist
    f.tube(curve([j[k] for k in ("pelvis", "spine1", "spine2", "spine3", "neck")], 20), profile((.120, .110, .155, .175, .120), 20), .06); f.egg((.085, .0, .960), (.185, .205, .225), .07); f.egg((.020, .110, 1.120), (.165, .165, .120), .07); f.egg((-.020, .0, 1.190), (.150, .130, .095), .06); f.egg((-.030, .085, .800), (.140, .100, .130), .05); f.egg((-.330, .070, .710), (.125, .135, .110), .05); f.egg((-.440, .085, .660), (.090, .095, .105), .05)
    for i in range(7):                                                                          # from the hump to the shoulder and down the back
        a = mix(V(.170, .020, 1.215), V(-.220, .025, .960), i / 6.); m((a, mix(a, j["arm"], .55) + V(-.02, 0, .055 - .010 * i), j["arm"] + V(-.030 - .008 * i, -.010, .060 - .020 * i)), (.008, .026, .010), (.010, .0165, .009), 6, .016, .5, 10 + i)
    for i in range(6):
        a = mix(V(-.120, .050, 1.000), V(-.330, .050, .760), i / 5.); m((a, mix(a, j["arm"], .5) + V(-.010, .075, -.060), j["arm"] + V(-.050, -.030, -.085)), (.008, .024, .010), (.009, .0160, .008), 5, .015, .5, 20 + i)
    for i in range(6):                                                                         # chest muscles, torn open along the middle
        a = mix(V(.255, .100, 1.090), V(.235, .150, .820), i / 5.); m((a, mix(a, j["arm"], .5) + V(.065, 0, -.010), j["arm"] + V(.055, -.005, -.030 - .008 * i)), (.006, .024, .011), (.008, .0160, .009), 5, .014, .5, 30 + i)
    for i in range(9):                                                                         # ribs under the skin of the flank
        z = 1.05 - .055 * i; lo = max(0, i - 3); w = (.245 - .012 * abs(i - 3)) * (1 - .085 * lo); c = curve((V(-.150 - .012 * i, .070, z + .050), V(-.060 - .016 * i, w * .92, z + .030), V(.070 - .040 * lo, w * (1 - .03 * lo), z - .020), V(.170 - .062 * lo, w * (.80 - .06 * lo), z - .060 + .006 * lo)), 14); f.tube(c, profile((.010, .0135, .0120, .0045), 14), .024)
    for s in (.030, .062): m(curve([mix(j["pelvis"], j["spine1"], .2) + V(-.10, s, .02), j["spine1"] + V(-.105, s, .030), j["spine2"] + V(-.095, s, .105), j["spine3"] + V(-.06, s, .140)], 8), (.008, .022, .010), (.010, .0160, .010), 6, .014, .6, int(s * 1000), 14)
    for t in np.linspace(0, 1, 13): q = curve([j[k] for k in ("pelvis", "spine1", "spine2", "spine3", "neck")], 30)[int(t * 29)]; n = unit(V(-.8 + .9 * t, 0, .45 + .5 * t)); r = np.interp(t, (0, .4, .8, 1), (.128, .145, .205, .125)); f.egg(q + n * r, (.022, .018, .022), .020); f.egg(q + n * r * .95 + V(0, .034, 0), (.013, .022, .013), .016)
    # arms like trees
    s, e, w = j["arm"], j["elbow"], j["hand"]; f.egg(s, (.105, .100, .110), .05); f.tube((j["clavicle"], s), (.040, .050), .04); f.tube((s, mix(s, e, .5), e), (.070, .052, .056), .04)
    for i, o in enumerate((V(.060, .020, .0), V(.045, .060, .0), V(.0, .078, .010), V(-.050, .060, .0), V(-.065, .010, .0))): m((s + o * .9 + V(0, .0, .070), s + o * 1.20 + V(0, .018, -.050), mix(s, e, .52) + o * .62), (.010, .034, .012), (.011, .0195, .009), 6, .016, .5, 50 + i)
    m((s + V(.055, -.030, -.04), mix(s, e, .55) + V(.066, -.015, 0), e + V(.045, -.010, .030)), (.014, .042, .012), (.012, .0220, .010), 7, .016, .5, 60); m((s + V(-.060, -.030, -.05), mix(s, e, .50) + V(-.068, -.005, 0), e + V(-.052, .005, .040)), (.018, .044, .016), (.012, .0230, .011), 8, .016, .4, 61)
    f.egg(e + V(-.052, .010, -.004), (.034, .034, .044), .022); f.egg(e + V(0, .050, .010), (.032, .028, .034), .022); f.egg(e, (.062, .060, .060), .03); u = unit(w - e); f.tube((e, mix(e, w, .35), w), (.058, .060, .046), .04)
    for i, a in enumerate(np.linspace(0, 2 * np.pi, 8)[:-1]): o = V(np.cos(a), np.sin(a), 0); o = unit(o - u * (o @ u)); R = .050 if np.cos(a) > -.4 else .040; m((e + o * .048 + V(0, 0, .03), mix(e, w, .26) + o * .078, mix(e, w, .62) + o * .060, w + o * .040), (.010, R * .80, .020, .007), (.010, .0220, .0130, .0070), 6, .014, .55, 70 + i, 13)
    # hands
    F = fingers(); f.egg(mix(w, j["knuckle"], .45), (.052, .084, .078), .03); f.egg(w, (.046, .056, .046), .03)
    for n, p in F.items():
        r = np.array((.0300, .0285, .0250, .0205)) * {"pinky": .84, "thumb": .92}.get(n, 1); f.tube((mix(w, p[0], .3), p[0]), (.026, r[0]), .022)
        for a, b, ra, rb in zip(p, p[1:], r, r[1:]): f.tube((a, mix(a, b, .5), b), (ra, min(ra, rb) * .93, rb), .010)
        for q, x in zip(p[:3], r): f.egg(q + V(.004, 0, .004), (x * 1.08, x * 1.06, x * 1.08), .012)
        if n != "thumb": L = curve((w + V(.046, (p[0] - w)[1] * .55, -.005), mix(w, p[0], .6) + V(.040, 0, .006), p[0] + V(.029, 0, .010), mix(p[0], p[1], .55) + V(.026, 0, .010)), 12); f.tube(L, profile((.0060, .0066, .0070, .0030), 12), .010)
    # legs: short, bent, strong
    h, k, a, b = j["hip"], j["knee"], j["ankle"], j["ball"]; f.egg(h, (.100, .085, .105), .05); f.tube((h, mix(h, k, .5), k), (.078, .060, .052), .04); f.tube((k, mix(k, a, .5), a), (.050, .044, .036), .03); f.tube((a, b), (.042, .040), .03)
    for i, o in enumerate((V(.030, .062, .055), V(.060, .020, .060), V(.050, -.030, .040), V(-.030, .055, -.040), V(-.050, .0, -.065), V(-.030, -.040, -.050))): m((h + o * 1.05, mix(h, k, .48) + o * 1.02, k + o * .62), (.014, .036, .010), (.011, .0210, .009), 7, .016, .5, 90 + i)
    f.egg(k + V(.034, .004, .010), (.030, .034, .038), .020); f.egg(k, (.052, .054, .052), .03)
    for i, o in enumerate((V(-.045, .020, -.03), V(-.050, -.020, -.03), V(.035, .020, .02), V(.0, .045, .0))): m((k + o * .85, mix(k, a, .35) + o * 1.05, a + o * .50), (.010, .026, .007), (.009, .0165, .007), 6, .013, .5, 100 + i)
    f.tube((mix(k, a, .55) + V(-.045, 0, -.01), a + V(-.045, 0, .01), a + V(-.050, 0, -.040)), (.011, .0120, .0200), .014); f.egg(a + V(-.040, 0, -.070), (.042, .040, .040), .022); f.egg(mix(a, b, .6), (.070, .066, .044), .025)
    for n, p in toes().items():
        r = (.034, .030, .026, .019)
        for q, q2, ra, rb in zip(p, p[1:], r, r[1:]): f.tube((q, mix(q, q2, .5), q2), (ra, min(ra, rb) * .95, rb), .012)
        for q, x in zip(p[1:3], r[1:]): f.egg(q + V(0, 0, .004), (x * 1.06, x * 1.10, x * 1.04), .010)
    # the stump, where no head ever was: a collar of torn folds
    n, t = j["neck"], j["stump"]; d = unit(t - n); f.tube((j["spine3"], n, t), (.140, .105, .070), .05)
    for i in range(3): c = mix(n, t, .15 + .42 * i); R = .104 - .016 * i; up = unit(np.cross(d, V(0, 1, 0))); f.tube([c + (V(0, np.cos(q), 0) + up * np.sin(q)) * (R + .006 * np.sin(q * 5 + i)) + d * .010 * np.sin(q * 3 + i * 2) for q in np.linspace(-2.2, 2.2, 30)], .0125 - .002 * i, .014)
    f.tube((t + d * .07, t - d * .03), (.050, .022), .016, carve=True)
    # the gate in the chest
    for z, x, y in RIB[:-1]: f.egg((x - .020, 0, z - .03), (.150, y * .74, .056), .022, carve=True)
    f.egg((.060, 0, .880), (.145, .112, .165), .03, carve=True); G = curve([V(x - .010, y * .80, z) for z, x, y in RIB], 22); f.tube(G, profile((.018, .024, .024, .016), 22), .018)                     # swollen rim
    for z, x, y in RIB[:-1]: f.egg(V(x - .020, y * .86, z), (.032, .030, .028), .016)                                                                         # where the ribs grow out of the rim
    for i in range(9): a = rng.uniform(.3, 1.0); z = rng.uniform(.76, 1.0); L = curve((V(.045, .02 * i % .09, z + .02), V(.010 + .01 * i % .05, .06 + .005 * i, z), V(.060, .105, z - .02)), 9); f.tube(L, profile((.004, .0085, .004), 9), .008)
    f.egg((.045, .0, .905), (.060, .050, .075), .012); f.egg((.070, .020, .945), (.036, .032, .042), .010); [f.tube(curve((V(.050, .018 * (1 + i), .950 - .010 * i), V(.020, .045 + .012 * i, 1.000), V(-.010, .060, 1.050)), 9), profile((.0085, .0060, .0075), 9), .008) for i in range(2)]     # the heart


PIPES = ((.000, .000, .560, .046), (.030, .088, .500, .042), (-.075, .060, .470, .040), (-.020, .165, .415, .037), (-.120, .130, .380, .034), (-.170, .050, .400, .034), (-.085, .225, .290, .029), (-.205, .120, .285, .027), (-.265, .050, .270, .025), (.085, .160, .330, .030))
def root_of(x, y, s): return V(x - .020, s * y, 1.165 - 1.15 * max(-x - .05, 0) * .75 - .30 * y), unit(V(-.34 - .25 * max(-x, 0), s * (.05 + y * .85), 1))
CELLS = np.random.default_rng(12).uniform((-.55, .0, .05), (.42, .68, 1.32), (74, 3)).astype(np.float32); TONE = np.random.default_rng(4).uniform(0, 1, 74)
def patches(p):
    """Which of the sewn skins a point belongs to, how far the next seam is, and its direction."""
    w = np.stack([noise(p[:, 0], p[:, 1], p[:, 2], .09, s) for s in (51, 52, 53)], 1) * .018; q = p + w; d = np.full((len(p), 2), 9., np.float32); who = np.zeros((len(p), 2), np.int32)
    for i, c in enumerate(CELLS):
        e = np.linalg.norm(q - c, axis=1); a = e < d[:, 0]; b = ~a & (e < d[:, 1]); d[a, 1] = d[a, 0]; who[a, 1] = who[a, 0]; d[a, 0] = e[a]; who[a, 0] = i; d[b, 1] = e[b]; who[b, 1] = i
    n = CELLS[who[:, 1]] - CELLS[who[:, 0]]; l = np.linalg.norm(n, axis=1); return who[:, 0], (d[:, 1] ** 2 - d[:, 0] ** 2) / (2 * l + 1e-9), n / (l[:, None] + 1e-9), (CELLS[who[:, 1]] + CELLS[who[:, 0]]) / 2


def collars(f):
    """Swollen flesh where a pipe has broken through."""
    for i, (x, y, l, r) in enumerate(PIPES):
        b, go = root_of(x, y, 1); p = b.copy()
        for _ in range(60):
            if slope(f, p)[0] > 0: break
            p = p + go * .006
        X = unit(V(1, 0, .1) - go * go[0]); Y = np.cross(go, X)
        for g, R, w in ((.004, 1.10, .0125), (-.012, 1.45, .0150)): f.tube([p + go * (g + .006 * np.sin(3 * a + i)) + (X * np.cos(a) + Y * np.sin(a)) * r * (R + .06 * np.sin(4 * a + i)) for a in np.linspace(0, 2 * np.pi, 26)], w, .018)


def sewn(f):
    """Grooves between the skins, swollen edges, thick thread across."""
    i = np.nonzero(np.abs(f.d) < .010); p = np.stack([f.axes[a][i[a]] for a in range(3)], 1); who, d, n, mid = patches(p); g = np.stack([f.d[tuple(np.clip(i[b] + (1 if b == a else 0), 0, f.n[b] - 1) for b in range(3))] - f.d[tuple(np.clip(i[b] - (1 if b == a else 0), 0, f.n[b] - 1) for b in range(3))] for a in range(3)], 1); t = np.cross(n, g); t /= np.linalg.norm(t, axis=1, keepdims=True) + 1e-9
    run = ((p - mid) * t).sum(1); st = np.abs((run / .019) % 1 - .5) * .019; inside = d < .013; v = -.0024 * np.exp(-((d - .008) / .0060) ** 2) + .0042 * np.exp(-(d / .0022) ** 2); v = np.where((st < .0021) & inside, -.0026 * np.sqrt(np.clip(1 - (st / .0021) ** 2, 0, 1)), v); f.d[i] += v.astype(np.float32); f.seam = np.zeros(f.d.shape, np.uint8); f.seam[i] = np.where((st < .0024) & inside, 255, 200 * np.exp(-(d / .0075) ** 2)).astype(np.uint8)


def flesh(h=.0026):
    f = Field((-.580, 0, -.005), (.480, .700, 1.345), h, .06); body(f); collars(f); f.rough(.060, .0032, 21, .008); f.rough(.022, .0016, 22, .008); sewn(f); veins(f); f.rough(.0085, .0007, 23, .006); return f


def veins(f):
    rng = np.random.default_rng(8); before = f.d.copy(); s, e, w, h, k, a = (J[i] for i in ("arm", "elbow", "hand", "hip", "knee", "ankle"))
    for p0, p1, r0, many, size in ((mix(s, e, .1), mix(s, e, .9), .09, 6, .0042), (mix(e, w, .05), w, .08, 11, .0046), (w, J["knuckle"], .05, 5, .0036), (h, k, .09, 5, .0040), (k, a, .06, 5, .0034), (V(-.2, .16, .95), V(.05, .22, .80), .03, 4, .0036), (V(.1, .12, 1.25), V(-.2, .1, 1.05), .02, 4, .0036)):
        for _ in range(many):
            t = unit(p1 - p0); o = unit(np.cross(t, rng.normal(size=3))); p = p0 + o * r0; p[1] = max(p[1], .02); go = t.copy(); L = []
            for _ in range(int(np.linalg.norm(p1 - p0) / .010)):
                p = onto(f, p, 3); g = slope(f, p)[1]; L.append(p.copy()); go = unit(go * .80 + t * .2 + rng.normal(size=3) * .26); go = unit(go - g * (go @ g)); p = p + go * .010
                if p[1] < .006: break
            if len(L) > 5: f.tube(curve(L[::2], len(L)), profile((size * .5, size, size * .9, size * .35), len(L)) - .0006, .0050, mirror=False)
    f.vein = before - f.d


# ------------------------------------------------------------------ hard parts
def pipe(base, go, l, r, seed, n=30, m=22):
    """An organ pipe of ceramic: a foot that grows out of the flesh, a mouth with a sharp lip, hollow and broken at the top."""
    rng = np.random.default_rng(seed); go = unit(go); X = unit(V(1, 0, .1) - go * go[0]); Y = np.cross(go, X); t = np.concatenate((np.linspace(0, .16, 5), np.linspace(.18, .34, 8), np.linspace(.37, 1, n - 13))); R = r * np.interp(t, (0, .05, .16, .18, .9, .97, 1), (.62, .70, .93, 1, 1, 1.10, 1.06)); bend = V(*rng.normal(size=3)) * l * .03; pts = []; a = 2 * np.pi * np.arange(m) / m; top = .030 * l * np.sin(a * 2 + seed) + .022 * l * np.sin(a * 3 + 2 * seed) + .012 * l * np.sin(a * 7 + seed)
    def ringat(u, rr, lip=0.): c = base + go * l * u + bend * np.sin(u * 2.4); return c + np.outer(np.cos(a) * rr, X) + np.outer(np.sin(a) * rr, Y)
    for u, rr in zip(t, R):
        mouth = np.exp(-((u - .25) / .050) ** 2) * np.clip(np.cos(a) - .55, 0, 1) / .45; ring = ringat(u, rr * (1 - .62 * mouth)); pts.append(ring + np.outer(top * np.clip((u - .8) / .2, 0, 1), go))
    for u, rr in ((1., R[-1] * .90), (.92, R[-1] * .84), (.70, R[-1] * .80), (.40, R[-1] * .74)): pts.append(ringat(u, rr) + np.outer(top * np.clip((u - .8) / .2, 0, 1), go))
    k = len(pts); P = np.vstack(pts + [(base - go * .01)[None], (base + go * l * .40 + bend * .8)[None]]); q = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(k - 1) for j in range(m)]; c = k * m; tri = [(c, (j + 1) % m, j) for j in range(m)] + [(c + 1, (k - 1) * m + j, (k - 1) * m + (j + 1) % m) for j in range(m)]; p, tt, qq, aa = outward(P.astype(np.float32), np.array(tri, np.int32), np.array(q, np.int32)); aa = aa.copy(); aa[m * (k - 4):, 2] = .25; return p, tt, qq, aa


def pipes(): return [(i, s, pipe(*root_of(x, y, s), l * (1.14 if i < 3 else 1), r, 3 * i + (s < 0))) for i, (x, y, l, r) in enumerate(PIPES) for s in ((1, -1) if y else (1,))]


def ribs():
    """Long teeth made of ribs: each grows out of the rim and ends in front of the gap, left and right by turns."""
    out = []
    for i, (z, x, y) in enumerate(RIB):
        for s in (1, -1):
            o = -.016 if s < 0 else .016; L = curve((V(x - .050, y * .92, z + .012), V(x + .030, y * .86, z + .006), V(x + .082, y * .50, z - .012 + o), V(x + .088, y * .08, z - .034 + o), V(x + .072, -y * .14, z - .046 + o)), 20); t = np.linspace(0, 1, 20); w = .0225 * (1 - .09 * i) * np.interp(t, (0, .12, .5, .85, 1), (1.30, 1, .84, .40, .04)); m = loft(L, w, w * .66, (0, .2, 1), 14, 2.4, None); out.append((i, s, m if s > 0 else flip(m)))
    return out


STRANDS = [(-96, .050, .34, 1.1), (-78, .056, .52, .8), (-60, .050, .40, 1.3), (-44, .060, .60, .9), (-28, .054, .47, 1.5), (-10, .062, .70, 1.0), (6, .052, .55, 1.25), (22, .060, .63, .85), (38, .052, .43, 1.4), (54, .058, .58, .9), (70, .050, .46, 1.15), (90, .054, .37, .85), (-36, .032, .66, .7), (14, .034, .76, .75), (48, .030, .52, .7)]
def strand_line(i, n=33):
    """Where a strand hangs when nothing moves: over the edge of the stump and down before the chest, each with its own bends."""
    a, r, l, _ = STRANDS[i]; a = np.radians(a); rng = np.random.default_rng(60 + i); d = unit(J["stump"] - J["neck"]); up = unit(np.cross(d, V(0, 1, 0))); up = up if up[2] > 0 else -up; b = J["stump"] + (V(0, 1, 0) * np.sin(a) + up * (np.cos(a) * .65 + .15)) * r - d * .012; out = unit(V(.62, np.sin(a) * .62, .30)); t = np.linspace(0, 1, n); f1, f2, p1, p2 = rng.uniform(4, 8), rng.uniform(4, 8), rng.uniform(0, 6), rng.uniform(0, 6)
    w = np.column_stack((np.sin(t * f1 + p1) - np.sin(p1), np.sin(t * f2 + p2) - np.sin(p2), np.zeros(n))) * (.017 * np.clip(t * 2, 0, 1))[:, None]; return b + out * ((.070 + .03 * rng.uniform()) * (1 - np.exp(-t * 6)))[:, None] + V(0, 0, -1) * (l * np.clip(t - .03, 0, 1) ** 1.2)[:, None] + V(-.09, 0, 0) * (np.clip(t - .25, 0, 1) ** 1.3)[:, None] + w


def strands():
    """Wet ropes of flesh, each twisted out of three."""
    out = []
    for i, (a, r, l, fat) in enumerate(STRANDS):
        L = strand_line(i); t = np.linspace(0, 1, len(L)); parts = []
        for k in range(3): ph = 2 * np.pi * (k / 3 + 2.6 * t) + i; o = .0072 * fat * np.interp(t, (0, .2, 1), (1, 1, .25)); q = L + np.column_stack((np.cos(ph) * o, np.sin(ph) * o, np.zeros(len(t)))); w = .0088 * fat * np.interp(t, (0, .1, .6, .93, 1), (1.45, 1, .62, .34, .06)) * (1 + .10 * np.sin(t * 60 + k)); parts.append(loft(q, w, w, (1, 0, 0), 9))
        out.append((i, join(parts)))
    return out


def plates(h=.0026):
    """Dark shields on shoulders, forearms and shins."""
    out = []; s, e, w, k, a = (J[i] for i in ("arm", "elbow", "hand", "knee", "ankle"))
    def form(grow):
        def g(f): body(f); f.rough(.060, .0032, 21, .03); f.d = f.d - grow
        return g
    n = unit(V(-.10, .80, .62)); v = unit(V(0, .62, -.80) - n * (n @ V(0, .62, -.80))); u = np.cross(v, n); o = s + V(0, .03, .02); P = ((-.125, -.120), (-.060, -.165), (.040, -.160), (.120, -.105), (.130, -.010), (.098, .090), (.030, .165), (-.035, .215), (-.085, .120), (-.130, .030)); out.append(("shoulder", "upperarm", shell(o - .24, o + .24, h, form(.014), (o, u, v, n), P, .012, ((((-.100, -.095), (.0, -.128), (.095, -.080)), .0032, .0026), (((-.085, .060), (.0, .020), (.090, .035)), .0030, .0024)), [(((-.060 + .040 * i, -.075), (-.050 + .036 * i, .0)), .0085) for i in range(4)], .005)))
    d = unit(w - e); n = unit(V(-.35, .90, .10) - d * (d @ V(-.35, .90, .10))); u = np.cross(d, n); o = mix(e, w, .45); P = ((-.060, -.190), (.0, -.235), (.062, -.180), (.078, -.060), (.066, .070), (.040, .165), (.0, .205), (-.042, .160), (-.070, .060), (-.080, -.070)); out.append(("forearm", "forearm", shell(o - .27, o + .27, h, form(.012), (o, u, d, n), P, .010, ((((0, -.200), (.0, .170)), .0030, .0024), (((-.065, -.080), (.0, -.120), (.064, -.072)), .0028, .0022)), [(((.022 * s_, -.040 + .050 * i), (.046 * s_, -.062 + .050 * i)), .0070) for i in range(3) for s_ in (1, -1)], .0045)))
    def vault(f): form(.014)(f); f.egg((-.425, 0, .690), (.120, .165, .200), .09); f.egg((-.440, 0, .560), (.055, .075, .150), .08)          # one closed shield behind, like the back of an old pew, ending in a point
    n = V(-1, 0, 0); v = V(0, 0, -1); u = V(0, 1, 0); o = V(-.360, .0725, .690); P = ((-.0740, -.260), (-.020, -.235), (.030, -.165), (.078, -.120), (.098, -.030), (.080, .080), (.040, .175), (-.010, .260), (-.050, .330), (-.0740, .365))
    out.append(("rump", "pelvis", shell(o - V(.34, .09, .42), o + V(.06, .14, .32), h, vault, (o, u, v, n), P, .012, ((((-.074, -.120), (.0, -.105), (.090, -.075)), .0034, .0028), (((-.074, .030), (.0, .045), (.090, .070)), .0034, .0028), (((-.074, .170), (-.020, .180), (.045, .200)), .0032, .0026)), [(((-.044 + .034 * i, -.080), (-.044 + .034 * i, .010)), .0080) for i in range(3)] + [(((-.044 + .030 * i, .075), (-.044 + .030 * i, .145)), .0075) for i in range(3)], .0045)))
    d = unit(a - k); n = unit(V(.75, .45, .30) - d * (d @ V(.75, .45, .30))); u = np.cross(d, n); o = mix(k, a, .40); P = ((-.045, -.145), (.0, -.175), (.045, -.140), (.052, -.030), (.036, .085), (.0, .150), (-.036, .085), (-.052, -.030)); out.append(("shin", "calf", shell(o - .20, o + .20, h, form(.010), (o, u, d, n), P, .009, ((((0, -.140), (0, .120)), .0026, .0022),), [(((-.020, -.060), (.020, -.072)), .006), (((-.020, -.030), (.020, -.042)), .006)], .004))); return [(a_, b_, measured(c, False)) for a_, b_, c in out]


def claws():
    out = []
    for n, p in toes().items(): d = unit((p[3] - p[2]) * (1, 1, .1)); t = np.linspace(0, 1, 9); L = p[3] - d * .012 + d * (.058 * t)[:, None] + V(0, 0, 1) * (.010 * np.sin(t * np.pi) - .012 * t)[:, None]; L[:, 2] = np.maximum(L[:, 2], .002); r = .0170 * (1 - t ** 1.7 * .96); out.append(("toe_" + n, loft(L, r * .9, r, np.cross(d, (0, 0, 1)), 12)))
    for n, p in fingers().items():
        d = unit(p[3] - p[2]); up = unit(V(-.3, 0, -1) if n != "thumb" else V(1, 0, 0)); up = unit(up - d * (up @ d)); t = np.linspace(0, 1, 7); L = p[3] - d * .016 + up * .0165 + d * (.044 * t)[:, None] - up * (.008 * t ** 2)[:, None]; out.append((n, loft(L, .0155 * np.interp(t, (0, .7, 1), (1, .9, .35)), np.full(7, .0030), np.cross(d, up), 12, 3)))
    return out


def light():
    t = np.linspace(0, 1, 9); return join([loft(curve((V(-.005, s * .060, 1.000), V(-.030, s * .085, .900), V(.0, s * .060, .790)), 9), .006 * np.sin(np.pi * (.1 + .8 * t)) + .002, .006 * np.sin(np.pi * (.1 + .8 * t)) + .002, (1, 0, 0), 8) for s in (1, -1)] + [loft(J["stump"] - unit(J["stump"] - J["neck"]) * (.016 + .02 * t)[:, None], np.full(9, .016), np.full(9, .016), (0, 1, 0), 12)])
