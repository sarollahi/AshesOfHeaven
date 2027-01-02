"""The Crawler's trunk: shoulders and ribcages of several people in one row, a reared neck, a hood without eyes, a ring of human teeth."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from sdf import Field, curve, profile, noise
from body import V, unit, mix, slope, onto
from ceramic import Block, measure, measured, loft, join, flip, shell, smax, outline, line, blade
from limb import stitch
SP = V((-.900, 0, .345), (-.620, 0, .395), (-.300, 0, .415), (.000, 0, .405), (.265, 0, .435), (.390, 0, .515), (.470, 0, .610), (.530, 0, .690)); BACK = curve(SP, 180); FAR = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(BACK, axis=0), axis=1)))); LONG = FAR[-1]
GIRDLE = {"a": .415, "b": .270, "c": .000, "d": -.300, "e": -.620}                                       # a: the pair before the mouth, b-e: the walking pairs (where along x)


def at(s):
    """A place on the back line: point, forward, up."""
    i = np.clip(np.interp(s, FAR, np.arange(180)), 0, 179); p = np.array([np.interp(i, np.arange(180), BACK[:, k]) for k in range(3)]); j = int(np.clip(i, 1, 178)); t = unit(BACK[j + 1] - BACK[j - 1]); return p, t, unit(np.cross(t, (0, 1, 0)))


def where(x): return float(np.interp(x, BACK[:, 0], FAR))


def socket(k):
    """Shoulder of the left arm of a pair: place and the direction in which it hangs when nobody moves it."""
    p, t, u = at(where(GIRDLE[k]))
    if k == "a": return p + V(.030, .112, .010), unit(V(.35, .86, -.38))
    return p + V(.010, .128, -.012) * (1, {"b": .97, "c": 1.0, "d": 1.02, "e": .93}[k], 1), unit(V({"b": .26, "c": .05, "d": -.08, "e": -.30}[k], .90, -.36))


MAW = V(.632, 0, .672); LOOK = unit(V(.84, 0, -.54)); UP = unit(np.cross(LOOK, (0, 1, 0))); SIDE = V(0, 1, 0)
ring = lambda a, r, d=0.: MAW + LOOK * d + (SIDE * np.cos(a) + UP * np.sin(a)) * r                         # round the mouth


def trunk(f, fine=False):
    rng = np.random.default_rng(7)
    f.tube(BACK[::6], profile((.030, .058, .060, .060, .062, .056, .040, .026), 30), .03)
    for k in "bcde":                                                                                    # a girdle: two shoulder blades, collar bones, a breastbone
        p, t, u = at(where(GIRDLE[k])); s, d = socket(k); w = {"b": 1.0, "c": 1.06, "d": 1.0, "e": .84}[k]; f.egg(p - u * .020, (.088 * w, .100 * w, .070 * w), .035); f.egg(p - u * .045 + t * .01 + V(0, .040, 0), (.062, .052, .038), .03)
        f.tube((p - u * .010, mix(p, s, .6) - u * .010, s), (.045, .038, .036), .03)
        A, Bp, C = p + V(.018, .040, .052) + t * .01, s + u * .030 - t * .012, p - t * .105 + V(0, .060, .034); f.tube((A, mix(A, Bp, .5) + u * .007, Bp), (.0070, .0085, .0115), .010); f.tube((A, C), (.0065, .0070), .012); f.tube((C, Bp), (.0070, .0085), .014); f.egg((A + Bp + C) / 3 - u * .004, (.040, .036, .012), .018)
        cl = curve((p + t * .060 + V(0, .012, -.040), p + t * .070 + V(0, .060, -.022), s + t * .030 + u * .010), 8); f.tube(cl, (.0085, .0075, .0070, .0068, .0068, .0070, .0076, .0085), .010)
        for i in range(4):                                                                                 # from the back line to the shoulder blade, from the breastbone to the arm
            a = p + t * (.075 - .050 * i) + V(0, .012, .058); f.bundle((a, mix(a, C if i > 1 else A, .5) + u * .006, mix(A, C, i / 3.)), (.004, .007, .003), (.004, .0070, .0035), 4, .008, .5, int(40 + i + 100 * GIRDLE[k]) % 997, 8)
            a = p + t * (.055 - .045 * i) - u * .080 + V(0, .018, 0); f.bundle((a, mix(a, s, .5) - u * .022 + V(0, .008, 0), s - u * .018 + t * (.018 - .012 * i)), (.006, .012, .005), (.005, .0085, .0045), 5, .009, .5, int(80 + i + 100 * GIRDLE[k]) % 997, 9)
        f.egg(s, (.040, .030, .040), .022); c = s + d * .020; x_ = unit(np.cross(d, V(0, 0, 1))); y_ = np.cross(d, x_); R = np.array([c + (x_ * np.cos(a) + y_ * np.sin(a)) * (.0385 + .0015 * np.sin(5 * a)) for a in np.linspace(0, 2 * np.pi, 30)]); f.tube(R, .0085 + .0015 * np.sin(np.linspace(0, 20, 30)), .010, mirror=False)
        f.tube((c, c + d * .10), .0330, .006, mirror=False, carve=True)                                   # the hole into which the strange arm was sewn
    for a, b, n in (("c", "b", 4), ("d", "c", 5), ("e", "d", 5)):                                         # ribs between the girdles
        s0, s1 = where(GIRDLE[a]), where(GIRDLE[b])
        for i in range(n):
            p, t, u = at(mix(s0, s1, (i + .9) / (n + .6))); k = 1 - .12 * abs(i - n / 2); back = -t * .030
            c = curve((p + V(0, .016, 0) + u * .046, p + V(0, .070, 0) * k + u * .036 + back * .3, p + V(0, .104, 0) * k - u * .010 + back, p + V(0, .078, 0) * k - u * .060 + back * 1.1, p + V(0, .018, 0) - u * .084 + back * .4), 16); f.tube(c, profile((.0070, .0082, .0078, .0070, .0060), 16), .011)
        m, t, u = at((s0 + s1) / 2); f.egg(m - u * .016, (.5 * (s1 - s0), .086, .066), .03)
    for s in np.linspace(.03, LONG - .10, 46):                                                               # vertebrae push through the skin, long muscles beside them
        p, t, u = at(s); r = np.interp(s, (0, .2, 1.1, LONG), (.8, 1, 1, .8)); f.egg(p + u * .055 * r + V(0, 0, 0), (.0105, .0100, .0130), .012); f.egg(p + u * .046 * r + V(0, .018, 0), (.0080, .0110, .0075), .010)
    for j, o in enumerate((.024, .038)):
        for a in np.arange(.02, LONG - .22, .13): q = [at(a + e)[0] + at(a + e)[2] * (.046 - .006 * j) + V(0, o + .003 * np.sin(e * 50), 0) for e in (0, .07, .14, .20)]; f.bundle(q, (.003, .007, .003), (.003, .0068, .003), 4, .007, .6, int(a * 1000) + j, 9)
    for s in np.arange(.16, where(.25), .030): p, t, u = at(s); f.egg(p - u * .086, (.0125, .0125, .0075), .008)                                  # the breastbones
    # tail stump, where the last arm is sewn on
    p = SP[0]; f.egg(p, (.040, .034, .034), .02); R = np.array([p + V(-.020, np.cos(a) * .0365, np.sin(a) * .0365) for a in np.linspace(0, 2 * np.pi, 30)]); f.tube(R, .0085, .010, mirror=False); f.tube((p - V(.02, 0, 0), p - V(.10, 0, 0)), .032, .006, mirror=False, carve=True)
    # the reared neck
    k = "a"; p, t, u = at(where(GIRDLE[k])); s, d = socket(k); f.egg(p - u * .010 + V(0, .05, 0), (.060, .070, .055), .03); f.egg(s, (.038, .034, .038), .022); f.tube((p, s), (.045, .036), .03); c = s + d * .020; x_ = unit(np.cross(d, V(0, 0, 1))); y_ = np.cross(d, x_); R = np.array([c + (x_ * np.cos(a) + y_ * np.sin(a)) * .0385 for a in np.linspace(0, 2 * np.pi, 30)]); f.tube(R, .0085, .010, mirror=False); f.tube((c, c + d * .10), .0330, .006, mirror=False, carve=True)
    for i, (y, o, r) in enumerate(((.016, -.085, .0080), (.046, -.070, .0095), (.072, -.036, .0095), (.074, .006, .0085), (.046, .040, .0090))):            # cords with air between them
        b = at(where(.400)); a = b[0] + b[2] * o * 1.25 + V(0, y * 1.25, 0); b = at(where(.485)); m = b[0] + b[2] * o * .86 + V(0, y * .88, 0); e = MAW - LOOK * .058 + SIDE * y * .62 + UP * (-.034 + .018 * i); z = at(where(.335)); z = z[0] + z[2] * o * (.92 if i < 3 else .5) + V(0, y * (1.5 if i < 3 else .80), 0); f.bundle((z, a, m, mix(m, e, .6) + V(0, .004, 0), e), (.001, .0075, .0065, .0055, .002), (.0022, r * .66, r * .78, r * .70, .0030), 5, .008, 1.0, 300 + i, 20)                     # rooted in the chest
    for q in np.linspace(0, 1, 8): b = at(mix(where(.43), where(.515), q)); c = b[0] - b[2] * (.050 - .012 * q); f.tube([c + V(0, np.sin(a) * .016, 0) - b[2] * np.cos(a) * .012 for a in np.linspace(-1.5, 1.5, 9)], .0042, .0045)        # windpipe
    f.egg(MAW - LOOK * .050, (.050, .050, .050), .025); f.egg(V(.545, 0, .725), (.085, .100, .030), .03); f.egg(V(.520, .075, .722), (.060, .060, .018), .03)                                                     # the roof that carries the shield
    for a in np.linspace(-np.pi / 2, np.pi / 2, 15): f.bundle((ring(a, .050, -.085), ring(a, .057, -.045), ring(a, .047, -.010), ring(a, .037, .006)), (.003, .005, .003, .001), (.004, .0066, .0054, .0034), 3, .006, .4, int(500 + a * 10), 9)         # muscles that close the mouth
    L = np.array([ring(a, .0385 + .0016 * np.sin(7 * a), .002 * np.sin(5 * a)) for a in np.linspace(-np.pi / 2 - .3, np.pi / 2 + .3, 36)]); f.tube(L, .0072, .007)
    f.tube((MAW + LOOK * .03, MAW - LOOK * .010, MAW - LOOK * .060, MAW - LOOK * .11), (.036, .0315, .026, .012), .006, carve=True)                                 # throat
    for d, r in ((-.012, .0315), (-.030, .0280), (-.050, .0245)): f.tube([ring(a, r, d) for a in np.linspace(-np.pi / 2 - .3, np.pi / 2 + .3, 30)], .0044, .004)       # gums
    for a in np.linspace(-np.pi / 2, np.pi / 2, 20): f.tube((ring(a, .0395, .0085), ring(a + .03, .0445, .001), ring(a, .0485, -.010)), (.0004, .0015, .0003), .0025, carve=True)                                                  # wrinkles of the lip


def flesh(h=.0025):
    f = Field((-.985, 0, .215), (.700, .215, .800), h, .035); trunk(f); veins(f); belly(f); f.rough(.045, .0018, 21, .006); f.rough(.016, .0009, 22, .006); f.rough(.0068, .0005, 23, .006); return f


def head(h=.0012):
    """Mouth and upper neck once more, much finer."""
    f = Field((.440, 0, .560), (.700, .130, .790), h, .035); trunk(f, True); f.rough(.045, .0018, 21, .006); f.rough(.016, .0009, 22, .006); f.rough(.0068, .0005, 23, .006); f.rough(.0031, .00022, 24, .004); return f


def belly(f):
    f.seams = []
    for a, b in ((-.56, -.345), (-.255, -.045), (.045, .235)):
        L = np.array([onto(f, V(x, .0065 + .003 * np.sin(x * 70), .30)) for x in np.linspace(a, b, 34)]); stitch(f, L, .0024); f.seams.append((L, .0024, 1))
    for x0, y0, x1, y1, s in ((-.46, .075, -.38, .10, 1), (.10, .06, .17, .095, 0), (-.16, .05, -.13, .105, 1)):
        L = np.array([onto(f, V(mix(x0, x1, t), mix(y0, y1, t) + .004 * np.sin(t * 9), .50)) for t in np.linspace(0, 1, 16)]); stitch(f, L, .0019) if s else f.tube(L, profile((.0004, .0022, .0004), 16), .003, mirror=False, carve=True); f.seams.append((L, .0019, s))


def veins(f):
    rng = np.random.default_rng(11); before = f.d.copy(); starts = [(at(s)[0] + V(0, .09, .02), rng.choice((-1, 1)) * at(s)[1]) for s in np.linspace(.10, LONG - .32, 26)]
    for k in "bcde": s, d = socket(k); starts += [(s + V(.02 * j, -.02, .03), -d + V(j * .5, 0, 0)) for j in (-1, 0, 1)]
    for p, go in starts:
        go = unit(go + rng.normal(size=3) * .5); L = []; size = rng.uniform(.0014, .0022); p = onto(f, p, 8); t = go.copy()
        for _ in range(int(rng.uniform(18, 40))):
            p = onto(f, p, 2); g = slope(f, p)[1]; L.append(p.copy()); go = unit(go * .8 + t * .16 + rng.normal(size=3) * .24); go = unit(go - g * (go @ g)); p = p + go * .006
            if p[1] < .004: break
        if len(L) > 6: f.tube(curve(L[::2], len(L)), profile((size * .5, size, size * .9, size * .3), len(L)) - .0002, .0026, mirror=False)
    f.vein = before - f.d


# ------------------------------------------------------------------ hard parts
def hood(h=.0015):
    """A wide shield of pale ceramic instead of a face: two horns swept back, ribs like the rays of a church window, no eyes."""
    def form(f):
        f.egg((.520, 0, .700), (.175, .172, .082), 0); f.tube(curve(((.690, 0, .716), (.640, 0, .762), (.540, 0, .800), (.420, 0, .822), (.300, 0, .868)), 16), profile((.006, .013, .015, .012, .002), 16), .034)
        f.tube(curve(((.655, .060, .716), (.600, .135, .728), (.500, .185, .742), (.390, .212, .782), (.290, .205, .850)), 18), profile((.012, .019, .021, .015, .002), 18), .030)
        for a, l in ((22, 1.0), (44, 1.05), (68, 1.08), (94, 1.0)): d = V(np.cos(np.radians(a)), np.sin(np.radians(a)), 0); o = V(.505, 0, .775); f.tube(curve((o + d * .030 + V(0, 0, .006), o + d * .090 * l - V(0, 0, .004), o + d * .150 * l - V(0, 0, .042)), 10), profile((.0025, .0060, .0035), 10), .010)
        f.rough(.050, .0011, 31, .03)
    O = ((.712, -.1), (.712, .0), (.690, .034), (.668, .076), (.632, .120), (.580, .158), (.510, .186), (.420, .214), (.340, .222), (.270, .220), (.270, .190), (.345, .182), (.392, .160), (.416, .120), (.424, .074), (.408, .040), (.350, .016), (.280, .010), (.280, -.1))
    ray = lambda a, r0, r1, w: ((tuple(V(.505, 0) + V(np.cos(np.radians(a)), np.sin(np.radians(a))) * r0), tuple(V(.505, 0) + V(np.cos(np.radians(a)), np.sin(np.radians(a))) * r1)), w)
    cuts = [ray(33, .062, .128, .0062), ray(56, .060, .132, .0066), ray(81, .060, .134, .0062), ray(107, .058, .120, .0054)]; rim = ((.668, .030), (.646, .070), (.610, .108), (.560, .140), (.500, .163), (.425, .186)); inner = tuple(tuple(V(.505, 0) + V(np.cos(a), np.sin(a)) * .046) for a in np.linspace(0, 2.3, 12))
    f = shell((.255, 0, .655), (.720, .240, .890), h, form, ((0, 0, .688), (1, 0, 0), (0, 1, 0), (0, 0, 1)), O, .0064, ((rim, .0016, .0013), (inner, .0015, .0012)), cuts, .0028, True, False); return measured(f)


def saddles(h=.0018):
    """A shield over every pair of shoulders, open like the window of a church."""
    out = []
    for k, w in (("b", .92), ("c", 1.06), ("d", 1.0), ("e", .84)):
        p, t, u = at(where(GIRDLE[k])); O = p + t * .005
        def form(f): trunk(f); f.tube([at(where(GIRDLE[k]) + e)[0] + at(where(GIRDLE[k]) + e)[2] * .054 for e in (-.13, 0, .10)], (.020, .030, .020), .035); f.d = f.d - .0075
        S = np.array(((.098, -.1), (.098, .006), (.070, .024), (.056, .060), (.040, .094), (.012, .112), (-.014, .104), (-.022, .078), (-.052, .058), (-.082, .040), (-.118, .014), (-.140, .0), (-.140, -.1))) * (w, 1); S[:, 1] *= np.where(S[:, 1] > 0, w, 1)
        f = shell(p + (-.165, 0, -.03), p + (.125, .135, .115), h, form, (O, t, (0, 1, 0), u), S, .0060, ((((.088 * w, .016), (.050 * w, .050), (.008, .094 * w)), .0016, .0012), (((-.110 * w, .010), (-.050 * w, .044 * w), (-.016, .068 * w)), .0016, .0012)), [(((.060 * w - .027 * i, .026 + .004 * i), (.036 * w - .027 * i, .062 * w - .004 * i)), .0058 - .0008 * i) for i in range(3)], .0026, True, True); out.append((k, measured(f)))
    return out


def thorn(base, go, curl, l, wide, thick, n=18, m=12):
    """A fin like a thorn: broad below, bent back, ending in a needle."""
    t = np.linspace(0, 1, n); mid = base + go * (l * t)[:, None] + curl * (l * .30 * t ** 2)[:, None]; w = wide * np.interp(t, (0, .10, .35, .75, 1), (.80, 1, .78, .34, .015)); k = thick * np.interp(t, (0, .15, .75, 1), (1.25, 1, .50, .06)); g = np.gradient(mid, axis=0); pts = []
    for p, d, a, b in zip(mid, g, w, k): d = unit(d); N = unit(V(0, 1, 0) - d * d[1]); S = np.cross(d, N); pts += [p + S * s * a + N * e * b for s, e in ((1, .05), (.66, .56), (.2, 1), (-.2, 1), (-.66, .62), (-.95, .24), (-1, 0), (-.95, -.24), (-.66, -.62), (-.2, -1), (.2, -1), (.66, -.56))]
    from ceramic import outward
    q = [(i * m + j, i * m + (j + 1) % m, (i + 1) * m + (j + 1) % m, (i + 1) * m + j) for i in range(n - 1) for j in range(m)]; pts += [mid[0] - go * .004, mid[-1] + unit(g[-1]) * .002]; c = n * m; tri = [(c, (j + 1) % m, j) for j in range(m)] + [(c + 1, (n - 1) * m + j, (n - 1) * m + (j + 1) % m) for j in range(m)]; return outward(np.array(pts, np.float32), np.array(tri, np.int32), np.array(q, np.int32))


def fins():
    """Thorns along the back: tall over the shoulders, small between them, a crown behind the shield."""
    rng = np.random.default_rng(3); out = []
    for i, s in enumerate(np.linspace(.050, LONG - .085, 23)):
        p, t, u = at(s); near = max(np.exp(-((s - where(GIRDLE[k])) / .055) ** 2) for k in "abcde"); l = (.062 + .135 * near) * (.72 if i < 3 else 1) * rng.uniform(.92, 1.08); front = np.clip((s - where(.28)) / .2, 0, 1); go = unit(u * (1 - .35 * front) + V(0, 0, .55) * front - t * .22 * (1 - front) + V(0, rng.uniform(-.05, .05), 0)); out.append((s, thorn(p + u * .046, go, -t * (1 - front) - V(.7, 0, 0) * front, l, .0155 + .017 * near, .0046 + .0026 * near)))
    return out


def teeth():
    """Three rings of human teeth, one behind the other."""
    rng = np.random.default_rng(9); out = []
    for r, d, n, l in ((.0330, -.0060, 20, .0165), (.0290, -.0260, 17, .0150), (.0255, -.0460, 14, .0135)):
        for i in range(n):
            a = 2 * np.pi * (i + .5 * (d < -.02)) / n + rng.uniform(-.05, .05); inn = -(SIDE * np.cos(a) + UP * np.sin(a)); along = unit(-SIDE * np.sin(a) + UP * np.cos(a)); dirn = unit(inn * .90 + LOOK * (.44 + rng.uniform(-.12, .12)) + along * rng.uniform(-.14, .14)); t = np.linspace(0, 1, 9); L_ = l * rng.uniform(.80, 1.10) * (.5 if rng.uniform() < .07 else 1); ln = ring(a, r + .002, d) + dirn * (L_ * t)[:, None] + LOOK * (.0012 * np.sin(t * 2.4))[:, None]
            w = np.pi * r / n * .86 * rng.uniform(.9, 1.06) * np.interp(t, (0, .35, .8, .96, 1), (.74, .92, 1, .93, .60)); k = .0034 * np.interp(t, (0, .4, .8, .96, 1), (1.05, 1, .64, .34, .16)); out.append((a, loft(ln, w, k, along, 14, 3.0)))
    return out


def light():
    """Cold light deep in the throat and behind the slits of the hood."""
    t = np.linspace(0, 1, 7); m = loft(MAW - LOOK * (.066 + .030 * t)[:, None], .017 * np.sin(np.pi * (.12 + .80 * t)), .017 * np.sin(np.pi * (.12 + .80 * t)), (0, 1, 0), 14); s = loft(curve(((.600, .050, .742), (.555, .088, .744), (.505, .100, .746), (.470, .092, .752)), 9), np.full(9, .034), np.full(9, .0035), (1, .6, 0), 12); return join((m, s, flip(s)))
