"""The Pilgrim's hard parts: ceramic shells with drawn outlines, blades, teeth, claws, strips of cloth and the light inside."""
import numpy as np
from sdf import Field, curve, profile
from body import J, V, unit, mix, ARC, fingers, small_fingers, toes, hand_frame


class Block(Field):
    def __init__(self, low, high, h, reach=.05):
        super().__init__(low, high, h, reach)
        self.low = np.array(low, float); self.n = np.ceil((np.array(high) - self.low) / h).astype(int) + 1
        self.d = np.full(self.n, 1.0, np.float32); self.axes = [(self.low[i] + np.arange(self.n[i]) * h).astype(np.float32) for i in range(3)]


def outline(u, v, pts):
    """Distance to a drawn outline; negative inside."""
    p = np.asarray(pts, np.float32); d = np.full(u.shape, 1e9, np.float32); inside = np.zeros(u.shape, bool)
    for a, b in zip(p, np.roll(p, -1, 0)):
        e = b - a; w0, w1 = u - a[0], v - a[1]; t = np.clip((w0 * e[0] + w1 * e[1]) / (e @ e), 0, 1)
        d = np.minimum(d, (w0 - t * e[0]) ** 2 + (w1 - t * e[1]) ** 2)
        inside ^= ((a[1] > v) != (b[1] > v)) & (u < (b[0] - a[0]) * (v - a[1]) / (b[1] - a[1] + 1e-12) + a[0])
    return np.where(inside, -1, 1) * np.sqrt(d)


def line(u, v, pts):
    p = np.asarray(pts, np.float32); d = np.full(u.shape, 1e9, np.float32)
    for a, b in zip(p, p[1:]):
        e = b - a; w0, w1 = u - a[0], v - a[1]; t = np.clip((w0 * e[0] + w1 * e[1]) / (e @ e + 1e-12), 0, 1); d = np.minimum(d, (w0 - t * e[0]) ** 2 + (w1 - t * e[1]) ** 2)
    return np.sqrt(d)


def smax(a, b, k):
    m = np.maximum(k - np.abs(a - b), 0) / k; return np.maximum(a, b) + m * m * k * .25


def shell(low, high, h, form, frame, shape, thick=.006, seams=(), through=(), edge=.0022, half=False, both=False):
    """frame: origin, u, v, w. The plate is the skin of `form`, cut out along `shape` as seen along w."""
    f = Block(low, high, h); 
    if half: f = Field(low, high, h, .05)
    form(f); out = f.d; x, y, z = f.at((slice(None),) * 3); o, U, Vv, W = (np.asarray(i, np.float32) for i in frame)
    X, Y, Z = x - o[0], y - o[1], z - o[2]
    u = X * U[0] + Y * U[1] + Z * U[2]; v = X * Vv[0] + Y * Vv[1] + Z * Vv[2]; w = X * W[0] + Y * W[1] + Z * W[2]
    u, v, w = (np.broadcast_to(i, out.shape) for i in (u, v, w))
    d = smax(out, -(out + thick), .0015); d = smax(d, outline(u, v, shape), edge)
    if not both: d = np.maximum(d, -w)
    for pts, wide, deep in seams: d = smax(d, -np.maximum(line(u, v, pts) - wide / 2, -(out + deep)), .0008)
    for pts, wide in through: d = smax(d, -np.maximum(line(u, v, pts) - wide / 2, -w), .0012)
    f.d = d.astype(np.float32); return f


def measured(f, mirror=True):
    p, t, q = f.mesh(mirror); return p, t, q, measure(f, p, mirror)


def measure(f, p, mirror=True, near=.0032, far=.0095):
    """Read from the distance field: how sharp an edge is, how deep a hollow, how open the place lies."""
    P = p.astype(np.float64).copy()
    if mirror: P[:, 1] = np.abs(P[:, 1])
    def at(a):
        g = (a - f.low) / f.h; g = np.clip(g, 0, np.array(f.d.shape) - 1.001); i = g.astype(np.int32); w = (g - i).astype(np.float32); out = np.zeros(len(a), np.float32)
        for c in range(8):
            b = np.array([c & 1, c >> 1 & 1, c >> 2 & 1]); k = i + b; out += f.d[k[:, 0], k[:, 1], k[:, 2]] * np.prod(np.where(b, w, 1 - w), 1)
        return out
    def around(r):
        r = max(r, f.h * 1.3); return sum(np.clip(at(P + np.eye(3)[i] * s * r), -2 * r, 2 * r) for i in range(3) for s in (1, -1)) / (6 * r)
    e = 1.2 * f.h; n = np.stack([at(P + np.eye(3)[i] * e) - at(P - np.eye(3)[i] * e) for i in range(3)], 1); n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-9
    open_ = np.ones(len(P), np.float32)
    for s, w in ((.006, .30), (.014, .30), (.030, .25), (.050, .15)): open_ -= w * (1 - np.clip(at(P + n * s) / s, 0, 1))
    a = around(near); b = around(far)
    return np.stack((np.clip(a * 4, 0, 1) * .6 + np.clip(b * 3, 0, 1) * .4, np.clip(-a * 4, 0, 1) * .6 + np.clip(-b * 3, 0, 1) * .4, open_), 1).astype(np.float32)


def flip(m):
    p, t, q, a = m; return p * (1, -1, 1), t[:, ::-1], q[:, ::-1], a


def blade(base, tip, wide, thick, lean=(0, 0, 0), h=.0016, notch=True, normal=(0, 1, 0)):
    """A tall fin, sharp on both edges, with a hard ridge along its middle."""
    base, tip = V(*base), V(*tip); n = 26; t = np.linspace(0, 1, n); mid = base + (tip - base) * t[:, None] + V(*lean) * (np.sin(t * np.pi))[:, None]
    up = unit(tip - base); N = unit(V(*normal) - up * (up @ V(*normal))); S = np.cross(up, N); pts = []; ring = 12
    w = wide * np.interp(t, (0, .08, .30, .78, .93, 1), (.62, .86, 1, .74, .46, .03)); k = thick * np.interp(t, (0, .2, .9, 1), (1.1, 1, .7, .1))
    for m, a, b in zip(mid, w, k):
        for s, e in ((1, .06), (.62, .62), (.16, 1), (-.16, 1), (-.60, .66), (-.96, .30), (-1, 0), (-.96, -.30), (-.60, -.66), (-.16, -1), (.16, -1), (.62, -.62)): pts.append(m + S * s * a + N * e * b)
    q = [(i * ring + j, i * ring + (j + 1) % ring, (i + 1) * ring + (j + 1) % ring, (i + 1) * ring + j) for i in range(n - 1) for j in range(ring)]
    pts += [mid[0] - up * .004, mid[-1] + up * .002]; c = n * ring
    tri = [(c, (j + 1) % ring, j) for j in range(ring)] + [(c + 1, (n - 1) * ring + j, (n - 1) * ring + (j + 1) % ring) for j in range(ring)]
    return outward(np.array(pts, np.float32), np.array(tri, np.int32), np.array(q, np.int32))


def outward(p, t, q):
    T = np.vstack((t, q[:, [0, 1, 2]], q[:, [0, 2, 3]])) if len(q) else t; a, b, c = (p[T[:, i]] - p.mean(0) for i in range(3))
    z = np.tile(np.array((.15, 0, 1), np.float32), (len(p), 1)); return (p, t, q, z) if np.einsum("ij,ij->i", a, np.cross(b, c)).sum() > 0 else (p, t[:, ::-1], q[:, ::-1], z)


def loft(line_, rx, ry, side, ring=14, power=2.0, seed=None):
    """A solid along a line: teeth, claws."""
    line_ = np.asarray(line_, float); n = len(line_); t = np.gradient(line_, axis=0); pts = []; side = unit(np.asarray(side, float))
    for p, g, a, b in zip(line_, t, rx, ry):
        g = unit(g); s = unit(side - g * (side @ g)); o = np.cross(g, s)
        for j in range(ring):
            c, d = np.cos(2 * np.pi * j / ring), np.sin(2 * np.pi * j / ring); e = 2 / power
            pts.append(p + s * np.sign(c) * abs(c) ** e * a + o * np.sign(d) * abs(d) ** e * b)
    q = [(i * ring + j, i * ring + (j + 1) % ring, (i + 1) * ring + (j + 1) % ring, (i + 1) * ring + j) for i in range(n - 1) for j in range(ring)]
    pts += [line_[0], line_[-1]]; c = n * ring
    tri = [(c, (j + 1) % ring, j) for j in range(ring)] + [(c + 1, (n - 1) * ring + j, (n - 1) * ring + (j + 1) % ring) for j in range(ring)]
    return outward(np.array(pts, np.float32), np.array(tri, np.int32), np.array(q, np.int32))


def join(ms):
    P, T, Q, A, n = [], [], [], [], 0
    for p, t, q, a in ms: P.append(p); A.append(a); T.append(np.asarray(t).reshape(-1, 3) + n); Q.append(np.asarray(q).reshape(-1, 4) + n); n += len(p)
    return np.vstack(P).astype(np.float32), np.vstack(T).astype(np.int32), np.vstack(Q).astype(np.int32), np.vstack(A)


# ------------------------------------------------------------------ the mask
def mask_form(f):
    f.egg((.130, 0, 1.786), (.108, .078, .094), .0); f.egg((.045, 0, 1.828), (.128, .056, .074), .07)
    f.egg((.110, 0, 1.850), (.080, .046, .072), .06); f.egg((.198, 0, 1.722), (.048, .050, .058), .05)
    f.tube(curve(((-.060, 0, 1.895), (.060, 0, 1.922), (.160, 0, 1.898), (.222, 0, 1.838), (.2475, 0, 1.775), (.2535, 0, 1.722), (.244, 0, 1.672)), 24), profile((.002, .0035, .004, .0045, .0055, .007, .005), 24), .020, mirror=False)   # a keel from the nose over the crown
    for y0, y1, y2, z in ((.030, .040, .030, .0), (.058, .062, .046, -.020)):
        f.tube(curve(((.222 - y0 * .5, y0, 1.786 + z * .3), (.176 - y0 * .6, y1, 1.858 + z), (.070, y1 * .92, 1.893 + z), (-.055, y2, 1.872 + z)), 18), profile((.001, .0040, .0040, .001), 18), .014)     # ridges beside it
    f.tube(curve(((.243, .004, 1.7470), (.229, .040, 1.7635), (.196, .066, 1.7690), (.150, .074, 1.768)), 12), profile((.0060, .0085, .0060, .0005), 12), .014)     # a brow that shades the eyes


EYE = ((.0155, 1.7300), (.034, 1.7365), (.053, 1.7465))


def mask(h=.0016):
    f = Field((-.100, 0, 1.655), (.280, .100, 1.945), h, .05); mask_form(f); out = f.d.copy(); x, y, z = f.at((slice(None),) * 3)
    x, y, z = (np.broadcast_to(i, out.shape) for i in (x, y, z))
    d = smax(out, -(out + .0065), .0015)
    side = ((.30, 1.650), (.236, 1.650), (.222, 1.698), (.190, 1.7035), (.158, 1.722), (.128, 1.728), (.108, 1.700), (.096, 1.664), (.082, 1.668), (.070, 1.716), (.020, 1.742), (-.050, 1.775), (-.12, 1.83), (-.12, 1.98), (.30, 1.98))
    d = smax(d, outline(x, z, side), .0022)
    front = ((-.2, 1.668), (0, 1.668), (.007, 1.671), (.021, 1.692), (.060, 1.704), (.2, 1.60), (.2, 2.0), (-.2, 2.0))
    d = np.where(x > .17, smax(d, outline(y, z, front), .0022), d)
    near = np.maximum(x * 0 + .16 - x, 0)
    e = line(y, z, EYE); d = smax(d, -np.maximum(np.maximum(e - .0088, -(out + .0030)), near), .003)                  # a shallow bed, and the slit in it
    d = smax(d, -np.maximum(e - .0029, near), .0010)
    for pts, wide, deep in ((((.0115, 1.872), (.0115, 1.780)), .0022, .0036), (((.0115, 1.838), (.026, 1.843)), .0020, .0030), (((.0115, 1.816), (.020, 1.819)), .0020, .0030)):
        d = np.where(x > .10, smax(d, -np.maximum(line(y, z, pts) - wide / 2, -(out + deep)), .0008), d)
    for pts in (((.150, 1.90), (.118, 1.84), (.112, 1.72)), ((.056, 1.90), (.040, 1.83), (.040, 1.70))): d = smax(d, -np.maximum(line(x, z, pts) - .0011, -(out + .0036)), .0008)   # seams
    for i in range(4): d = smax(d, -np.maximum(line(x, z, ((.088 - i * .011, 1.778 + i * .003), (.084 - i * .011, 1.752 + i * .003))) - .0021, -y + .02), .0010)     # slots behind the ear
    f.d = d.astype(np.float32); return measured(f)


def eyes():
    x = (.2290, .2155, .1900)
    m = loft(curve([(x[i], a, b) for i, (a, b) in enumerate(EYE)], 9), np.full(9, .0052), np.full(9, .0052), (1, 0, 0), 10)
    return join((m, flip(m)))


def teeth():
    rng = np.random.default_rng(5); out = []
    for upper in (True, False):
        a = 3.9 if upper else 3.6
        for i in range(9):
            size = (1.12, 1.0, 1.08, .98, .98, 1.0, .95, .9, .85)[i] * (1 if upper else .86); rx, ry = (.0605, .0360) if upper else (.0570, .0330)
            at = ARC(a, rx, ry, 0); nxt = ARC(a + 2, rx, ry, 0); along = unit(nxt - at); outw = unit(V(ry * np.cos(np.radians(a)), rx * np.sin(np.radians(a)), 0))
            root, tip = (1.6835, 1.6612 + rng.uniform(-.0008, .0010) - (.0024 if i == 2 else 0)) if upper else (1.6420, 1.6602 + rng.uniform(-.0012, .0006))
            n = 9; t = np.linspace(0, 1, n); ln = at + outw * (.0016 * np.sin(t * 2.2) - .0005)[:, None] + along * (rng.uniform(-.0007, .0007) * t)[:, None]; ln[:, 2] = root + (tip - root) * t
            w = .00405 * size * np.interp(t, (0, .35, .8, .96, 1), (.72, .90, 1, .93, .60)); k = .0034 * size * np.interp(t, (0, .4, .8, .96, 1), (1, .95, .62, .34, .16))
            if i == 2: w = w * np.interp(t, (0, .6, 1), (1, 1, .42))
            out.append(loft(ln, w, k, along, 14, 3.0)); a += np.degrees(.0081 * size / np.hypot(rx * np.sin(np.radians(a + 4)), ry * np.cos(np.radians(a + 4))))
    m = join(out); return join((m, flip(m)))


def claws():
    out = []; fs, a, c, n = fingers()
    for name, p in fs.items():
        d = unit(p[-1] - p[-2]); s = p[-1] - d * .006; l = .030 if name != "thumb" else .024; t = np.linspace(0, 1, 9)
        ln = s + d * (l * t)[:, None] - n * (.0085 * t ** 2)[:, None] + n * .0012; out.append(loft(ln, .0052 * (1 - t ** 1.6 * .97), .0044 * (1 - t ** 1.6 * .97), c, 12))
    for name, p in toes().items():
        d = unit(p[-1] - p[-2]); d = unit(d * (1, 1, .2)); s = p[-1] - d * .010; l = .048 if name != "spur" else .034; t = np.linspace(0, 1, 10)
        ln = s + d * (l * t)[:, None] + V(0, 0, 1) * (.006 * np.sin(t * np.pi) - .006 * t)[:, None]; ln[:, 2] = np.maximum(ln[:, 2], .0015); r = (.0092 if name != "spur" else .0065) * (1 - t ** 1.7 * .97)
        out.append(loft(ln, r * .85, r, np.cross(d, (0, 0, 1)), 12))
    for name, p in small_fingers().items():                                                      # human nails, grown too long
        d = unit(p[-1] - p[-2]); s = p[-1] - d * .009 + V(0, .0018, 0); t = np.linspace(0, 1, 6); out.append(loft(s + d * (.021 * t)[:, None], .0036 * np.interp(t, (0, .8, 1), (1, .9, .5)), np.full(6, .0009), (1, 0, 0), 10, 3))
    m = join(out); return join((m, flip(m)))


# ------------------------------------------------------------------ plates
def plates():
    """name -> (mesh, bone). Left side; `both` ones sit on the middle line."""
    out = {}; s, e, w = J["arm"], J["elbow"], J["hand"]; h, k, a, b = (J[i] for i in ("hip", "knee", "hock", "ball")); H = .0018
    # shoulder: a tall slab that stands away from the arm
    U, W = V(1, 0, 0), unit(V(0, .80, .42)); Vv = unit(np.cross(W, U)); Vv = Vv if Vv[2] > 0 else -Vv; o = s + V(-.002, .020, .0)
    form = lambda f: (f.egg(s + V(-.002, .004, .006), (.074, .066, .086), 0), f.tube((s + V(0, .030, .04), mix(s, e, .62) + V(0, .018, 0)), (.050, .037), .04))
    shape = ((-.020, .105), (.018, .108), (.044, .070), (.050, .010), (.034, -.070), (.006, -.150), (-.004, -.150), (-.040, -.060), (-.054, .010), (-.050, .070))
    out["shoulder_l"] = (measured(shell(s + V(-.10, -.06, -.17), s + V(.10, .15, .13), H, form, (o, U, Vv, W), shape, .0065, seams=(((( -.034, .088), (-.030, .0), (.0, -.120)), .0020, .0035), ((( .030, .084), (.030, .0), (.008, -.100)), .0020, .0035)),
                               through=((((.0, .070), (.0, .020)), .0050), (((.0, .004), (.0, -.045)), .0050))), False), "upperarm_l")
    # second, thinner slab under it
    shape = ((-.030, .0), (.030, .0), (.030, -.110), (.004, -.185), (-.006, -.185), (-.034, -.100))
    form = lambda f: f.tube((s + V(0, .004, .02), mix(s, e, .5) + V(0, .006, 0), e + V(0, .004, .02)), (.058, .0405, .032), 0)
    out["upperarm_l"] = (measured(shell(s + V(-.08, -.02, -.24), s + V(.08, .24, .04), H, form, (s + V(0, .03, -.02), U, unit(s - e), unit(np.cross(unit(s - e), U)) * (1 if np.cross(unit(s - e), U)[1] > 0 else -1)), shape, .005, seams=((((0, -.02), (0, -.165)), .0020, .003),)), False), "upperarm_l")
    # forearm
    al, c, n = hand_frame(); g = unit(w - e); n2 = unit(np.cross(g, c)); n2 = n2 if n2[1] > 0 else -n2
    form = lambda f: f.tube((e + n2 * .004 - g * .02, mix(e, w, .30) + n2 * .006, w + n2 * .006), (.040, .0395, .0275), 0)
    shape = ((-.012, .068), (.012, .050), (.030, .0), (.030, -.120), (.020, -.235), (.0, -.262), (-.018, -.235), (-.034, -.110), (-.032, .010))
    lo, hi = np.minimum(e, w) - .07, np.maximum(e, w) + .07
    out["forearm_l"] = (measured(shell(lo, hi, H, form, (e, c, -g, n2), shape, .006, seams=((((-.006, .050), (-.006, -.240)), .0020, .0035), (((-.006, -.080), (.032, -.066)), .0020, .0035), (((-.006, -.080), (-.036, -.066)), .0020, .0035)),
                              through=((((.012, -.100), (.012, -.150)), .0040), (((.012, -.160), (.012, -.200)), .0040))), False), "forearm_l")
    # back of the hand
    form = lambda f: f.egg(w + al * .058, (.046, .030, .066), 0)
    shape = ((-.022, .004), (.022, .004), (.030, -.070), (.012, -.092), (.0, -.082), (-.012, -.092), (-.030, -.066))
    nn = hand_frame()[2]; nn = nn if nn[1] > 0 else -nn
    # thigh
    d = unit(k - h); F = unit(V(1, .55, .0) - d * (d @ V(1, .55, 0))); S = np.cross(d, F)
    form = lambda f: f.tube(curve((h + F * .010, mix(h, k, .45) + F * .012, k + F * .002 - d * .03), 7), profile((.082, .070, .046), 7), 0)
    shape = ((-.030, -.030), (.022, -.050), (.050, -.090), (.046, -.220), (.020, -.318), (.0, -.335), (-.020, -.318), (-.044, -.210), (-.050, -.090))
    out["thigh_l"] = (measured(shell(np.minimum(h, k) - .10, np.maximum(h, k) + .11, H, form, (h, S, -d, F), shape, .0065, seams=((((.0, -.06), (.0, -.31)), .0020, .0035), (((.0, -.16), (.050, -.13)), .0020, .0035), (((.0, -.16), (-.050, -.13)), .0020, .0035)),
                            through=((((.020, -.170), (.020, -.235)), .0045), (((-.020, -.170), (-.020, -.235)), .0045))), False), "thigh_l")
    # shin, with a spike over the knee
    d = unit(a - k); F = unit(V(1, .10, 0) - d * (d @ V(1, .10, 0))); S = np.cross(d, F)
    form = lambda f: (f.tube(curve((k + F * .010 - d * .012, mix(k, a, .35) + F * .008, a + F * .004), 7), profile((.043, .0375, .0285), 7), 0), f.tube((k + F * .030, k + F * .052 - d * .095), (.022, .004), .022))
    shape = ((-.006, .110), (.006, .110), (.026, .030), (.032, -.040), (.028, -.180), (.014, -.285), (.0, -.300), (-.014, -.285), (-.028, -.180), (-.032, -.040), (-.026, .030))
    out["shin_l"] = (measured(shell(np.minimum(k, a) - .09, np.maximum(k, a) + V(.13, .09, .13), H, form, (k, S, -d, F), shape, .006, seams=((((.0, .02), (.0, -.285)), .0020, .0035), (((-.034, -.085), (0, -.062), (.034, -.085)), .0020, .0035)),
                           through=((((.014, -.110), (.014, -.165)), .0040), (((-.014, -.110), (-.014, -.165)), .0040))), False), "calf_l")
    # foot
    d = unit(b - a); F = unit(V(1, 0, .0) - d * (d @ V(1, 0, 0))); S = np.cross(d, F)
    form = lambda f: f.tube((a + F * .004, mix(a, b, .5) + F * .003, b + F * .006), (.0315, .0270, .0330), 0)
    shape = ((-.014, -.030), (.014, -.030), (.022, -.110), (.026, -.215), (.0, -.245), (-.026, -.215), (-.022, -.110))
    out["foot_l"] = (measured(shell(np.minimum(a, b) - .06, np.maximum(a, b) + .07, H, form, (a, S, -d, F), shape, .005, seams=((((.0, -.04), (.0, -.235)), .0018, .003),)), False), "foot_l")
    # hips
    form = lambda f: f.egg((-.014, .010, 1.000), (.108, .146, .110), 0)
    W = unit(V(.35, 1, .1)); U = unit(np.cross(V(0, 0, 1), W)); Vv = np.cross(W, U)
    shape = ((-.045, .075), (.040, .068), (.058, .020), (.034, -.060), (.006, -.120), (-.008, -.120), (-.046, -.050), (-.062, .020))
    out["hip_l"] = (measured(shell((-.13, .03, .85), (.12, .175, 1.11), H, form, ((-.006, .100, 1.010), U, Vv, W), shape, .006, seams=((((-.03, .06), (-.034, 0), (-.004, -.10)), .0020, .0035), (((.028, .056), (.034, .01), (.008, -.08)), .0020, .0035))), False), "pelvis")
    # collar around the neck: two halves that rise at the back and carry the blades
    form = lambda f: (f.tube(curve(((.070, 0, 1.485), (.050, .090, 1.506), (-.030, .118, 1.528), (-.085, .060, 1.545), (-.098, 0, 1.55)), 14), profile((.020, .024, .030, .034, .036), 14), .03, flat=((0, 0, 1), .85)),)
    f = Field((-.165, 0, 1.40), (.13, .18, 1.64), H, .05); form(f); o_ = f.d; x, y, z = (np.broadcast_to(i, o_.shape) for i in f.at((slice(None),) * 3))
    d_ = smax(o_, -(o_ + .0075), .0015); d_ = smax(d_, -(z - (1.500 + np.clip((.07 - x) * .16, 0, .04))), .003)
    ang = np.degrees(np.arctan2(y, x + .012)); d_ = smax(d_, 14 * .0012 - np.hypot(x - .07, y) + .0, .003)
    for deg in (52, 84, 116, 148): r = np.abs(np.radians(ang - deg)) * np.hypot(x + .012, y); d_ = smax(d_, -np.maximum(r - .0011, -(o_ + .004)), .0008)
    f.d = d_.astype(np.float32); out["collar"] = (measured(f), "spine3")
    # breastbone: a narrow plate with a slit for the light
    f = Field((.03, 0, 1.20), (.17, .06, 1.50), H, .05); f.tube(curve(((.070, 0, 1.485), (.098, 0, 1.40), (.109, 0, 1.305), (.103, 0, 1.235)), 10), .034, 0, flat=((1, 0, 0), 1.35), mirror=False); o_ = f.d; x, y, z = (np.broadcast_to(i, o_.shape) for i in f.at((slice(None),) * 3))
    d_ = smax(o_, -(o_ + .006), .0015); d_ = smax(d_, outline(y, z, ((-.1, 1.478), (.012, 1.478), (.027, 1.440), (.024, 1.335), (.010, 1.240), (0, 1.222), (-.1, 1.222))), .0022); d_ = np.maximum(d_, .085 - x + (1.36 - z) * .0)
    for z0, z1 in ((1.440, 1.385), (1.372, 1.317), (1.304, 1.268)): d_ = smax(d_, -(np.hypot(y, np.maximum(np.maximum(z1 - z, z - z0), 0)) - .0026), .001)
    f.d = d_.astype(np.float32); out["breast"] = (measured(f), "spine3")
    return out


def spine_plates():
    """Overlapping scales down the back, each with a small fin."""
    out = []; back = curve(((-.110, 0, 1.000), (-.084, 0, 1.11), (-.102, 0, 1.22), (-.140, 0, 1.34), (-.132, 0, 1.44)), 12); bones = ("pelvis", "spine1", "spine1", "spine2", "spine2", "spine2", "spine3", "spine3", "spine3", "spine3", "spine3", "spine3")
    for i, (p, g) in enumerate(zip(back, np.gradient(back, axis=0))):
        g = unit(g); N = unit(np.cross((0, 1, 0), g)); N = N if N[0] < 0 else -N; f = Field(p - .065, (p[0] + .065, .06, p[2] + .065), .0017, .05)
        f.tube((p - g * .03 - N * .012, p + g * .03 - N * .016), (.036, .030), 0, mirror=False); f.tube((p + N * .012 + g * .004, p + N * (.040 + .012 * np.sin(i / 11 * np.pi)) - g * .030), (.0120, .0015), .012, flat=((0, 1, 0), 2.2), mirror=False)
        o_ = f.d; x, y, z = (np.broadcast_to(j, o_.shape) for j in f.at((slice(None),) * 3)); v = (x - p[0]) * g[0] + (z - p[2]) * g[2]; w = (x - p[0]) * N[0] + (z - p[2]) * N[2]
        d = smax(o_, -(o_ + .0055), .0015); d = smax(d, outline(y, v, ((-.1, .024), (.014, .022), (.027, .006), (.020, -.016), (.0, -.042), (-.1, -.042))), .002); d = np.maximum(d, -w - .006); f.d = d.astype(np.float32); out.append((measured(f), bones[i]))
    return out


def blades():
    """The dark altar behind the head: they show their broad side to whoever stands before it."""
    out = []
    for base, tip, wide, lean in (((-.104, .020, 1.505), (-.172, .027, 2.060), .0290, (-.030, 0, 0)), ((-.098, .056, 1.508), (-.170, .090, 1.985), .0310, (-.030, .002, 0)), ((-.084, .088, 1.506), (-.160, .160, 1.880), .0300, (-.028, .004, 0)),
                                  ((-.064, .112, 1.502), (-.144, .224, 1.760), .0270, (-.022, .006, 0)), ((-.040, .126, 1.498), (-.120, .268, 1.640), .0225, (-.014, .006, 0))):
        out.append(blade(base, tip, wide, .0056, lean, normal=(1, .30 * (base[1] / .12), .12)))
    m = join(out); return join((m, flip(m)))


def cloth():
    """Strips of an old robe. Each: points, faces, name of its bone chain."""
    rng = np.random.default_rng(9); out = []
    for name, a0, wide, length in (("front", 0, .050, .50), ("front_l", 30, .040, .40), ("side_l", 88, .050, .34), ("back_l", 148, .046, .52), ("back", 180, .046, .46), ("front_r", -30, .040, .36), ("side_r", -88, .050, .38), ("back_r", -148, .046, .48)):
        n, m = 46, 14; P = np.zeros((n, m, 3)); r = np.radians(a0); cut = np.abs(noise1(np.linspace(0, 5, m), 31 + len(out))) * .14 + .02 * rng.uniform(0, 1, m)
        for i in range(n):
            t = i / (n - 1)
            for j in range(m):
                s = (j / (m - 1) - .5) * 2; tt = t * (1 - cut[j]); a = r + s * wide / .125 * (1 - .12 * t); rad = 1 + .10 * tt + .035 * np.sin(s * 5 + tt * 4 + a0) * tt + .03 * np.sin(s * 9 + a0 * 2) * (.3 + tt)
                P[i, j] = (-.014 + .100 * np.cos(a) * rad + (.03 * tt if abs(a0) < 40 else 0), .134 * np.sin(a) * rad, 1.045 - .016 * np.cos(a * 2) - length * tt)
        p = P.reshape(-1, 3); q = np.array([(i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j) for i in range(n - 1) for j in range(m - 1)], np.int32)
        du = np.gradient(P, axis=0); dv = np.gradient(P, axis=1); N = np.cross(du, dv); N /= np.linalg.norm(N, axis=2, keepdims=True) + 1e-9; back = (P - N * .0022).reshape(-1, 3); c = len(p)
        ring = [(0, j) for j in range(m)] + [(i, m - 1) for i in range(1, n)] + [(n - 1, j) for j in range(m - 2, -1, -1)] + [(i, 0) for i in range(n - 2, 0, -1)]; idx = [i * m + j for i, j in ring]
        rim = np.array([(u, u + c, v + c, v) for u, v in zip(idx, idx[1:] + idx[:1])], np.int32)
        out.append((outward(np.vstack((p, back)).astype(np.float32), np.zeros((0, 3), np.int32), np.vstack((q, q[:, ::-1] + c, rim))), "cloth_" + name))
    return out


def noise1(t, seed):
    r = np.random.default_rng(seed).uniform(-1, 1, 64); i = np.floor(t).astype(int); f = t - i; s = f * f * (3 - 2 * f); return r[i] * (1 - s) + r[i + 1] * s


def core():
    """The cold light inside the chest and the throat."""
    return join((loft(curve(((.088, 0, 1.445), (.096, 0, 1.36), (.098, 0, 1.262)), 8), np.full(8, .0045), np.full(8, .0045), (0, 1, 0), 8),))
