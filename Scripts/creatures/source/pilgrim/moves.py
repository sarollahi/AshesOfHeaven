"""The Pilgrim's movements, worked out from rules: feet that stand still on the ground, a back that leads, arms and cloth that follow.
Every clip is an array (pictures, bones, 4 x 4) of turned and placed bones. moves.py writes clips.npz"""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from motion import flow
from skeleton import B, NAMES, PARENT, HEAD, TAIL, I, STRIPS, BLADES
from body import J, V, unit, mix, hand_frame
pi = np.pi; sin, cos = np.sin, np.cos


def turn(axis, deg):
    a = unit(np.asarray(axis, float)); r = np.radians(deg); K = np.array(((0, -a[2], a[1]), (a[2], 0, -a[0]), (-a[1], a[0], 0))); return np.eye(3) + sin(r) * K + (1 - cos(r)) * K @ K


def R(pitch=0., yaw=0., roll=0.): return turn((0, 0, 1), yaw) @ turn((0, 1, 0), pitch) @ turn((1, 0, 0), roll)     # pitch: forward, yaw: to the left, roll: to the right


def frame(d, n): d = unit(d); n = unit(n - d * (d @ n)); return np.stack((d, n, np.cross(d, n)), 1)


smooth = lambda t: (lambda x: x * x * x * (x * (6 * x - 15) + 10))(np.clip(t, 0, 1))
bump = lambda t, a, b, c: smooth((t - a) / (b - a)) * (1 - smooth((t - b) / (c - b)))


def keys(t, *ks):
    """Values at times, joined softly."""
    ks = sorted(ks, key=lambda k: k[0])
    if t <= ks[0][0]: return np.asarray(ks[0][1], float)
    for (a, x), (b, y) in zip(ks, ks[1:]):
        if t <= b: return np.asarray(x, float) + (np.asarray(y, float) - np.asarray(x, float)) * smooth((t - a) / (b - a))
    return np.asarray(ks[-1][1], float)


def wobble(t, seed, loops=(1, 2, 3, 5)):
    """A calm, endless unrest that closes after one round."""
    r = np.random.default_rng(seed); return sum(r.uniform(.4, 1) / l * sin(2 * pi * (l * t + r.uniform())) for l in loops) / 1.5


POLES = {}
def calm_pole(q, d, pole):
    """The side to which an elbow or knee points; the second time through it turns calmly instead of jumping over."""
    got = POLES["seen"].setdefault(q, []); got.append(pole); use = POLES.get("use")
    if use is None: return pole
    v = use[q][len(got) - 1]; v = v - d * (v @ d); l = np.linalg.norm(v); return v / l if l > .05 else pole
def twice(f, loop):
    POLES.clear(); POLES["seen"] = {}; f(); k = np.exp(-.5 * (np.arange(-9, 10) / 2.2) ** 2); k /= k.sum(); use = {q: np.stack([np.convolve(np.pad(np.array(v)[:, j], 9, mode="wrap" if loop else "edge"), k, "valid") for j in range(3)], 1) for q, v in POLES["seen"].items()}
    def again(): POLES.clear(); POLES.update(seen={}, use=use); return f()
    return again


SWING = {}
class Pose:
    def __init__(s): s.R = np.tile(np.eye(3), (len(NAMES), 1, 1)); s.P = HEAD.copy(); s.local = {}; s.fixed = {}; s.hips = V(0, 0, 0); s.root = np.eye(3); s.at = V(0, 0, 0)
    def bend(s, name, m): s.local[name] = m @ s.local.get(name, np.eye(3)); return s
    def solve(s, arms, legs):
        """arms: side -> (place of the wrist, hand turn or None, elbow direction); legs: side -> (ball of the foot, pitch of the foot, pitch of the toes, yaw)"""
        plan = {}
        for i, n in enumerate(NAMES):
            p = PARENT[i]
            if p < 0: s.R[i] = np.eye(3); s.P[i] = 0; continue
            s.P[i] = s.P[p] + s.R[p] @ (HEAD[i] - HEAD[p])
            if n == "pelvis": s.P[i] = s.P[i] + s.hips
            if n in plan: s.R[i] = plan[n]; continue
            k = n[-1]
            if n in ("upperarm_l", "upperarm_r") and k in arms: plan.update(s.limb(i, ("upperarm_", "forearm_", "hand_"), k, *arms[k])); s.R[i] = plan[n]; continue
            if n in ("thigh_l", "thigh_r") and k in legs:
                ball, pitch, toe, yaw = legs[k]; F = R(pitch, yaw); hock = ball + F @ (HEAD[I["foot_" + k]] - HEAD[I["toe_" + k]]); plan.update(s.limb(i, ("thigh_", "calf_", "foot_"), k, hock, F, turn((0, 0, 1), yaw) @ V(1, .22 * (1 if k == "l" else -1), 0))); plan["toe_" + k] = R(toe, yaw); s.R[i] = plan[n]; continue
            s.R[i] = s.R[p] @ s.local.get(n, np.eye(3))
        return s
    def limb(s, i, names, k, goal, last, pole):
        a0, b0, c0 = (HEAD[I[n + k]] for n in names); l1, l2 = np.linalg.norm(b0 - a0), np.linalg.norm(c0 - b0); a = s.P[i]; down = s.root[2, 2] < .97
        if down: w = s.root @ goal + s.at; w[2] = max(w[2], .055); goal = s.root.T @ (w - s.at)               # fallen: hands and feet lie on the ground
        d = goal - a; far = np.clip(np.linalg.norm(d), abs(l1 - l2) + .01, (l1 + l2) * .995); d = unit(d); pole = calm_pole(names[0] + k, d, unit(pole - d * (pole @ d))); x = (far * far + l1 * l1 - l2 * l2) / (2 * far); wide = np.sqrt(max(l1 * l1 - x * x, 0)); b = a + d * x + pole * wide; c = a + d * far; g = 0.; q = names[0] + k
        if SWING.get("use"): g = SWING["use"][q][len(SWING["seen"].setdefault(q, []))]; SWING["seen"][q].append(g); b = a + d * x + turn(d, g) @ pole * wide
        else:
            if down and (s.root @ b + s.at)[2] < .045:                                            # no elbow and no knee below it
                tries = [(abs(g_), g_, (s.root @ (a + d * x + turn(d, g_) @ pole * wide) + s.at)[2]) for g_ in range(-170, 180, 5)]; good = [v for v in tries if v[2] >= .045]; g = (min(good) if good else max(tries, key=lambda v: v[2]))[1]; b = a + d * x + turn(d, g) @ pole * wide
            SWING["seen"].setdefault(q, []).append(float(g))
        n0, n1 = np.cross(b0 - a0, c0 - b0), np.cross(b - a, c - b); U = frame(b - a, n1) @ frame(b0 - a0, n0).T; L = frame(c - b, n1) @ frame(c0 - b0, n0).T; return {names[0] + k: U, names[1] + k: L, names[2] + k: last if last is not None else L}
    def matrix(s): M = np.tile(np.eye(4), (len(NAMES), 1, 1)); M[:, :3, :3] = s.root @ s.R; M[:, :3, 3] = s.P @ s.root.T + s.at; return M


al, ac, an = hand_frame(); FLEX = {"l": unit(np.cross(al, -an) if an[1] > 0 else np.cross(al, an))}; FLEX["r"] = FLEX["l"] * (-1, 1, -1)


def grip(p, k, close, thumb=None, spread=0.):
    """Curls the long fingers: 0 stretched, 1 a fist."""
    for j, n in enumerate(("index", "middle", "ring", "pinky")):
        c = close[j] if np.ndim(close) else close
        for i, a in enumerate((58, 78, 52)): p.bend(f"{n}{i + 1}_{k}", turn(FLEX[k], a * c))
        if spread: p.bend(f"{n}1_{k}", turn(np.cross(FLEX[k], al * (1, 1 if k == "l" else -1, 1)), (1.5 - j) * spread * (1 if k == "l" else -1)))
    c = np.mean(close) if thumb is None else thumb
    for i, a in enumerate((26, 34, 40)): p.bend(f"thumb{i + 1}_{k}", turn(FLEX[k] + ac * .3, a * c))


def pray(p, t, tremble=1., up=0., part=0.):
    """The small human hands: they rub slowly, tremble, reach, or come apart."""
    for k, s in (("l", 1), ("r", -1)):
        p.bend("smallarm_" + k, R(-up * 34 + 1.2 * wobble(t, 41) * tremble, s * part * 20, -s * part * 10)).bend("smallforearm_" + k, R(-up * 22 + s * 2.2 * sin(2 * pi * t) * tremble, s * part * 24 + .8 * wobble(t, 44) * tremble, 0)).bend("smallhand_" + k, R(up * 14 + s * 1.6 * sin(2 * pi * t + 1) * tremble, s * part * 12, 0))
        for j, n in enumerate(("index", "middle", "ring", "pinky")): p.bend(f"small_{n}_{k}", R(3.0 * sin(2 * pi * (2 * t + j * .13)) * tremble * .6 + up * 8 * j * .2, s * part * 10, 0))


def crown(p, open_, t=0., seed=3):
    """The blades behind the head: 0 folded, 1 spread like a threat."""
    for k, s in (("l", 1), ("r", -1)):
        for i in range(5): p.bend(f"blade{i + 1}_{k}", turn((1, 0, 0), -s * (open_ * (5 + 7.5 * i) - (1 - open_) * i * 1.5 + .5 * wobble(t, seed + i))) @ turn((0, 1, 0), open_ * -6 + .5 * wobble(t, seed + 9 + i)))


BALL = {"l": J["ball"], "r": J["ball"] * (1, -1, 1)}; WRIST = {"l": J["hand"], "r": J["hand"] * (1, -1, 1)}


def rifle(p, chest, place, aim):
    """Both hands on the rifle. place: the grip, aim: turn of the rifle; they follow the chest by `chest`."""
    Q = aim; g = place; f = g + Q @ V(.335, .045, .035); out = {}
    def hand(k, along, palm):                                                                # turns the hand so that the fingers point along and the palm looks to palm
        a0 = unit(HEAD[I["middle1_" + k]] - HEAD[I["hand_" + k]]); n0 = (an if an[1] > 0 else -an) * (1, 1 if k == "l" else -1, 1); return frame(along, -palm) @ frame(a0, n0).T
    rh = hand("r", Q @ unit(V(.62, .10, -.55)), Q @ V(0, 1, .0)); lh = hand("l", Q @ unit(V(.66, -.55, .22)), Q @ unit(V(.1, -.5, .9)))
    out["r"] = (g - rh @ (unit(HEAD[I["middle1_r"]] - HEAD[I["hand_r"]]) * .085), rh, V(-.5, -.75, -.45)); out["l"] = (f - lh @ (unit(HEAD[I["middle1_l"]] - HEAD[I["hand_l"]]) * .085), lh, V(-.1, .75, -.65)); return out


def breathe(p, t, deep=1.):
    b = sin(2 * pi * t); p.bend("spine2", R(-.8 * b * deep)).bend("spine3", R(-1.3 * b * deep)).bend("neck1", R(1.2 * b * deep))
    for k, s in (("l", 1), ("r", -1)): p.bend("clavicle_" + k, R(0, 0, -s * 2.0 * b * deep))


def idle(n=150):
    out = []
    for i in range(n):
        t = i / n; p = Pose(); lean = wobble(t, 1, (1, 2)); p.hips = V(-.012 + .006 * lean, .016 * sin(2 * pi * t), -.030 + .006 * sin(2 * pi * 2 * t)); breathe(p, 2 * t)
        p.bend("pelvis", R(3, 0, 1.6 * sin(2 * pi * t))).bend("spine1", R(3)).bend("spine2", R(4, 1.5 * lean, -1.5 * sin(2 * pi * t))).bend("spine3", R(5, 2 * lean))
        jerk = smooth((t - .30) / .016) * (1 - smooth((t - .545) / .03)); jerk2 = smooth((t - .70) / .014) * (1 - smooth((t - .80) / .05))                       # the head moves like a bird's
        p.bend("neck1", R(-5, 9 * jerk - 12 * jerk2, 3 * jerk)).bend("neck2", R(-4, 9 * jerk - 12 * jerk2, 9 * jerk - 4 * jerk2)).bend("head", R(-2 + 1.0 * wobble(t, 5), 8 * jerk - 9 * jerk2, 14 * jerk - 8 * jerk2)); chew = np.clip(sin(2 * pi * t * 15), 0, 1) * bump(t, .56, .62, .69)
        p.bend("jaw", R(1.5 + 5 * bump(t, .02, .12, .25) + 3.5 * chew)); pray(p, 2 * t); crown(p, .06 + .05 * sin(2 * pi * t) + .22 * jerk2, t); grip(p, "r", (.25, .78, .82, .85)); grip(p, "l", (.62, .66, .7, .72), .5)
        arms = rifle(p, 0, V(.235, -.135, 1.055) + V(0, .006 * sin(2 * pi * t), .006 * sin(4 * pi * t - .6)), R(20 + 1.0 * sin(4 * pi * t - .6), 24 + 1.5 * lean))
        out.append(p.solve(arms, {"l": (BALL["l"] + V(.055, .012, 0), 0, 0, 7), "r": (BALL["r"] + V(-.050, -.012, 0), 0, 0, -9)}).matrix())
    return np.array(out), 0.


def step(phase, length, duty, lift, curl, z=.046):
    """The ball of the foot in one round of walking: still on the ground, then swung forward."""
    phase %= 1
    if phase < duty: u = phase / duty; x = length * duty * (.5 - u); off = smooth((u - .62) / .38); return x, z + .020 * off, 30 * off - 9 * (1 - smooth(u / .18)), 20 * off - 10 * (1 - smooth(u / .18))
    u = (phase - duty) / (1 - duty); x = length * duty * (-.5 + smooth(u * .94 + .03 * u)); h = sin(pi * u ** .85) ** 1.2
    return x, z + .020 * (1 - smooth(u / .3)) + lift * h, 30 * (1 - smooth(u / .35)) + curl * sin(pi * min(u * 1.15, 1)) - 9 * smooth((u - .65) / .35), 20 * (1 - smooth(u / .3)) + 26 * h - 10 * smooth((u - .7) / .3)


def walk(n=38, speed=1.15):
    out = []; L = speed * n / 30
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.012 * sin(2 * w + .5), .030 * sin(w + .35), -.058 + .017 * cos(2 * w - 2.3)); p.bend("pelvis", R(7 + 1.2 * sin(2 * w), 7 * cos(w), 3.6 * sin(w + .1)))
        p.bend("spine1", R(4, -3 * cos(w), -1.5 * sin(w))).bend("spine2", R(6 + 1.5 * sin(2 * w - .8), -4 * cos(w - .2), -2 * sin(w - .2))).bend("spine3", R(7 + 1.2 * sin(2 * w - 1.2), -4 * cos(w - .35), -1.5 * sin(w - .3)))
        p.bend("neck1", R(-10 - 1.8 * sin(2 * w - 1.0), 2 * cos(w - .3), .8 * sin(w))).bend("neck2", R(-8 - 1.0 * sin(2 * w - 1.2), 1.5 * cos(w - .3), 1.2 * sin(w))).bend("head", R(-4, 1 * cos(w), 3.0 * sin(w - .6))).bend("jaw", R(3 + 2 * sin(2 * w))); pray(p, t, .7); crown(p, .12 + .04 * sin(2 * w), t)
        for k, s in (("l", 1), ("r", -1)): p.bend("clavicle_" + k, R(0, -s * 3 * cos(w - .4), -s * 2.5 * sin(2 * w)))
        grip(p, "r", (.25, .78, .82, .85)); grip(p, "l", (.62, .66, .7, .72), .5); arms = rifle(p, 0, V(.262, -.120, 1.095) + V(.008 * sin(2 * w), .016 * sin(w + .1), .012 * cos(2 * w - 2.9)), R(7 + 1.5 * sin(2 * w - 1), 16 - 3 * cos(w - .4)))
        legs = {}
        for k, o, s in (("l", 0, 1), ("r", .5, -1)): x, z, a, b = step(t + o, L, .63, .105, 34); legs[k] = (V(BALL[k][0] + .035 + x, BALL[k][1] * .72, z), a, b, s * 4)
        out.append(p.solve(arms, legs).matrix())
    return np.array(out), speed


def run(n=19, speed=3.4):
    out = []; L = speed * n / 30
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.02 * sin(2 * w), .016 * sin(w + .2), -.085 + .034 * cos(2 * w - 3.6)); p.bend("pelvis", R(20 + 2.5 * sin(2 * w), 11 * cos(w), 4 * sin(w)))
        p.bend("spine1", R(7, -5 * cos(w), -2 * sin(w))).bend("spine2", R(9 + 2.5 * sin(2 * w - .9), -7 * cos(w - .25), -2 * sin(w))).bend("spine3", R(9 + 2 * sin(2 * w - 1.3), -8 * cos(w - .4)))
        p.bend("neck1", R(-20 - 2.5 * sin(2 * w - 1), 5 * cos(w - .3))).bend("neck2", R(-17 - 2 * sin(2 * w - 1.2), 4 * cos(w - .3))).bend("head", R(-8, 1.5 * cos(w), 3 * sin(w - .5))).bend("jaw", R(13 + 4 * sin(2 * w))); pray(p, t, 1.6, .05); crown(p, .30 + .07 * sin(2 * w), t)
        for k, s in (("l", 1), ("r", -1)): p.bend("clavicle_" + k, R(0, -s * 5 * cos(w - .4), -s * 4 * sin(2 * w)))
        grip(p, "r", (.25, .78, .82, .85)); grip(p, "l", (.62, .66, .7, .72), .5); arms = rifle(p, 0, V(.345, -.105, 1.030) + V(.014 * sin(2 * w - .4), .030 * sin(w), .020 * cos(2 * w - 4.1)), R(14 + 4 * sin(2 * w - 1), 30 - 7 * cos(w - .4)))
        legs = {}
        for k, o, s in (("l", 0, 1), ("r", .5, -1)): x, z, a, b = step(t + o, L, .36, .235, 62); legs[k] = (V(BALL[k][0] + .050 + x * (1 if (t + o) % 1 < .36 else 1.16), BALL[k][1] * .58, z), a, b, s * 2)
        out.append(p.solve(arms, legs).matrix())
    return np.array(out), speed


def attack(n=40):
    """It lets the rifle sink, opens its crown, screams and tears with the free hand. The blow lands at 0.5 of the clip."""
    out = []
    for i in range(n):
        t = i / (n - 1); p = Pose(); wind, hit, back = smooth(t / .30), smooth((t - .33) / .18), smooth((t - .64) / .34); x = wind * (1 - back); h = hit * (1 - back); shake = h * (1 - smooth((t - .5) / .18)) * sin(t * 190)
        p.hips = V(-.10 * wind + .34 * hit, .03 * wind - .05 * hit, -.05 - .075 * wind - .05 * hit) * (1 - back) + V(-.012, 0, -.030) * back; p.bend("pelvis", R(3 - 4 * x + 17 * h, 20 * x - 46 * h, 3 * x - 5 * h)).bend("spine1", R(3 - 4 * x + 10 * h, 9 * x - 18 * h)).bend("spine2", R(4 - 6 * x + 13 * h, 11 * x - 22 * h)).bend("spine3", R(5 - 9 * x + 15 * h, 12 * x - 24 * h, -5 * x + 8 * h))
        p.bend("neck1", R(-5 - 8 * x - 6 * h, -14 * x + 35 * h)).bend("neck2", R(-4 - 9 * x - 8 * h + shake, -14 * x + 36 * h)).bend("head", R(-2 - 12 * x + 2 * h + 1.5 * shake, -12 * x + 32 * h, 9 * x - 6 * h + shake)).bend("jaw", R(2 + 20 * x + 15 * h + 2 * shake)); pray(p, 2 * t, 1 + 3 * x, .25 * x + .35 * h, .15 * x + .75 * h); crown(p, .06 + .94 * smooth(t / .26) * (1 - smooth((t - .74) / .25)), t)
        ra = rifle(p, 0, flow(t, (0, (.235, -.135, 1.055)), (.30, (.12, -.33, .93)), (.5, (.02, -.42, 1.00)), (.68, (.06, -.38, .98)), (1, (.235, -.135, 1.055))), R(flow(t, (0, 20), (.3, 52), (.68, 48), (1, 20)), flow(t, (0, 24), (.3, 2), (.68, -6), (1, 24))))
        rest = ra["l"]; claw = flow(t, (0, rest[0]), (.20, (.05, .50, 1.45)), (.33, (-.16, .46, 1.90)), (.42, (.26, .44, 1.90)), (.50, (.86, .06, 1.28)), (.59, (.66, -.32, .96)), (.72, (.42, -.18, .98)), (1, rest[0])); free = smooth(t / .14) * (1 - smooth((t - .84) / .16))
        d = flow(t, (0, (.6, .2, .3)), (.34, (.15, -.1, .9)), (.44, (.9, -.1, .4)), (.52, (.7, -.5, -.6)), (.62, (.2, -.7, -.7)), (1, (.6, -.3, .2))); a0 = unit(HEAD[I["middle1_l"]] - HEAD[I["hand_l"]]); n0 = an if an[1] > 0 else -an; palm = flow(t, (0, (0, -1, .2)), (.34, (.9, -.3, -.2)), (.5, (.2, -.9, -.5)), (.62, (-.5, -.5, -.6)), (1, (0, -1, .3))); H = frame(d, -palm) @ frame(a0, n0).T
        from_, to = rest[1], H; M = from_ + (to - from_) * free; u, _, v = np.linalg.svd(M); M = u @ np.diag((1, 1, np.linalg.det(u @ v))) @ v
        ra["l"] = (claw, M, V(-.25, .85, .15 - .5 * (1 - free))); grip(p, "r", (.5, .80, .84, .88)); grip(p, "l", .66 * (1 - free) + free * (.30 - .12 * bump(t, .2, .42, .5) + .28 * bump(t, .48, .58, .8)), .3, 15 * free)
        fl = V(*flow(t, (0, (.055, .012, 0)), (.22, (.055, .012, 0)), (.33, (.20, .0, .15)), (.44, (.50, -.02, 0)), (.70, (.50, -.02, 0)), (.82, (.26, .0, .07)), (.95, (.055, .012, 0)))); lifted = fl[2] * 120
        out.append(p.solve(ra, {"l": (BALL["l"] + fl, lifted, lifted * .7 - 8 * bump(t, .3, .40, .46), 7), "r": (BALL["r"] + V(-.050, -.012, .030 * h), 30 * h, 16 * h, -9 - 12 * h)}).matrix())
    return np.array(out), 0.


def death(n=114):
    """Hit, it staggers; the knees give way, the small hands let go of each other for the first time and reach for somebody; it falls on its side."""
    out = []
    for i in range(n):
        t = i / (n - 1); p = Pose(); s = i / 30; jolt = .62 * bump(s, 0, .17, .62); kneel = smooth((s - .42) / .62); q0 = np.clip((s - 1.50) / 1.02, 0, 1); fall = (.16 * q0 + .84 * q0 ** 2.7); last = smooth((s - 2.50) / .9); sway = bump(s, 1.0, 1.35, 1.9)
        p.hips = V(-.07 * jolt - .05 * kneel, 0, -.03 - .05 * jolt - .405 * kneel + .010 * bump(s, 1.0, 1.08, 1.2)); p.bend("pelvis", R(3 - 12 * jolt - 5 * kneel + 2 * sway, 0, 0)).bend("spine1", R(3 - 9 * jolt + 9 * kneel, 4 * jolt)).bend("spine2", R(4 - 11 * jolt + 10 * kneel + 5 * fall, 7 * jolt, 4 * fall)).bend("spine3", R(5 - 13 * jolt + 9 * kneel + 8 * fall, 10 * jolt, 6 * fall))
        p.bend("neck1", R(-5 - 18 * jolt + 4 * kneel - 16 * sway + 10 * last, 0, -8 * fall + 6 * last)).bend("neck2", R(-4 - 14 * jolt + 4 * kneel - 15 * sway + 8 * last, 0, -8 * fall + 8 * last)).bend("head", R(-2 - 12 * jolt + 6 * kneel - 12 * sway + 6 * last, 6 * sway, -8 * fall + 12 * last)).bend("jaw", R(2 + 22 * jolt + 6 * kneel + 11 * sway - 2 * last))
        reach = smooth((s - .95) / .5) * (1 - .8 * last); pray(p, 2 * t, (1 + 5 * jolt) * (1 - last), .95 * reach, .55 * smooth((s - .9) / .4)); crown(p, .06 + .8 * jolt + .30 * kneel * (1 - fall) - .05 * last, t)
        drop = smooth((s - .25) / .5); g = flow(s, (0, (.235, -.135, 1.055)), (.15, (.20, -.25, 1.15)), (.95, (.10, -.36, .40)), (1.6, (.12, -.38, .36)), (2.3, (.26, -.40, .42))); ra = rifle(p, 0, g, R(20 + 35 * drop, 24 - 10 * drop)); ra["r"] = (ra["r"][0], ra["r"][1], V(-.5, -.75, -.1)); L = flow(s, (0, ra["l"][0]), (.16, (.28, .52, 1.42)), (.95, (.20, .40, .42)), (1.55, (.24, .42, .40)), (2.20, (.50, .22, .56)), (2.72, (.50, -.15, .60)))
        ra["l"] = (L, None, V(-.5, .8, -.1)); grip(p, "r", .55 - .25 * drop); grip(p, "l", .55 * (1 - jolt) - .1 * last, .3, 12 * jolt)
        fx = {"l": V(.055, .012, 0), "r": V(-.05, -.012, 0)}; loose = smooth((s - 2.1) / .8); legs = {k: (BALL[k] + fx[k] + V((-.36 if k == "r" else -.30) * kneel + (.16 if k == "l" else 0) * loose, (-.15 if k == "l" else 0) * loose, .012 * kneel), 62 * kneel, 38 * kneel, (7 if k == "l" else -9)) for k in "lr"}
        q = R(0, 0, 0); piv = V(-.30, -.16, .045); ang = 82 * fall + 3.2 * bump(s, 2.50, 2.60, 2.82) * -1; p.root = turn((1, 0, 0), ang) ; p.at = piv - p.root @ piv + V(0, 0, .03 * fall); p.solve(ra, legs); M = p.matrix(); out.append(M)
    return np.array(out), 0.


def prayer(n=180):
    """For the trailer: it kneels in the dark, praying. Then it hears us."""
    out = []
    for i in range(n):
        s = i / 30; t = i / n; p = Pose(); hear = smooth((s - 2.55) / .10); rise = smooth((s - 3.25) / .9); roar = smooth((s - 4.45) / .30) * (1 - .25 * smooth((s - 5.6) / .4)); bow = 1 - hear * .55 - rise * .45; sh = roar * sin(s * 150) * (1 - smooth((s - 5.2) / .8))
        p.hips = V(-.03 * bow, 0, -.03 - .41 * (1 - rise) - .03 * roar); p.bend("pelvis", R(3 + 5 * bow - 5 * roar)).bend("spine1", R(3 + 9 * bow - 4 * roar)).bend("spine2", R(4 + 11 * bow - 7 * roar)).bend("spine3", R(5 + 11 * bow - 10 * roar)); breathe(p, s / 2.2, 1 - roar)
        p.bend("neck1", R(-5 + 15 * bow - 9 * roar + 9 * roar * smooth((s - 4.8) / .25) * 2, 8 * hear * (1 - rise))).bend("neck2", R(-4 + 15 * bow - 8 * roar + 8 * roar * smooth((s - 4.8) / .25) + sh, 10 * hear * (1 - rise), 8 * hear * (1 - rise))).bend("head", R(-2 + 12 * bow - 10 * roar + 1.4 * sh, 8 * hear * (1 - rise), 15 * hear * (1 - rise) + sh)).bend("jaw", R(1.5 + 2 * bow * max(sin(s * 11), 0) + 30 * roar + 2 * sh)); pray(p, s / 2.2, 1 + 2 * roar, .1 * roar, .9 * roar); crown(p, .02 + .12 * hear + .90 * roar, t)
        k = rise; arms = {}
        for c, y in (("l", 1), ("r", -1)): arms[c] = (mix(V(.20, .30 * y, .62), V(.16, .46 * y, 1.00), k) + roar * V(.10, .16 * y, .06), None, V(-.6, .75 * y, -.2)); grip(p, c, .30 - .18 * roar, .2, 16 * roar)
        legs = {c: (BALL[c] + V((.055 if c == "l" else -.05) - (.30 if c == "l" else .34) * (1 - rise), .012 * y, .012 * (1 - rise)), 62 * (1 - rise), 38 * (1 - rise), 7 * y) for c, y in (("l", 1), ("r", -1))}; out.append(p.solve(arms, legs).matrix())
    return np.array(out), 0.


# ------------------------------------------------------------------ cloth
def swing(M, speed, loop):
    """The strips hang, drag behind and are pushed by the legs."""
    n = len(M); hz = 4; names = list(STRIPS); C = [[I[f"cloth_{s}{j + 1}"] for j in range(4)] for s in names]; rest = np.array([[HEAD[c[0]], *[TAIL[b] for b in c]] for c in C]); seg = np.linalg.norm(np.diff(rest, axis=1), axis=2); pel = I["pelvis"]
    place = lambda m, q: q @ m[:3, :3].T + m[:3, 3]; home = lambda m, q: place(m, q - HEAD[pel]); legs = [(I["thigh_" + k], I["calf_" + k], I["foot_" + k]) for k in "lr"]; x = np.array([home(M[0][pel], r) for r in rest]); old = x.copy(); out = np.zeros((n, *x.shape)); rounds = 4 if loop else 1; wind = V(-speed, 0, 0)
    if not loop:
        for _ in range(60): x, old = tick(x, old, home(M[0][pel], rest), M[0], legs, seg, wind, 1 / 30 / hz)
    for r in range(rounds):
        for f in range(n):
            a, b = M[f - 1] if (f or loop) else M[0], M[f]
            for h in range(hz): u = (h + 1) / hz; m = a + (b - a) * u; x, old = tick(x, old, home(m[pel], rest), m, legs, seg, wind, 1 / 30 / hz)
            out[f] = x
    M = M.copy()
    for f in range(n):
        for s, c in enumerate(C):
            for j, b in enumerate(c):
                d = unit(out[f, s, j + 1] - out[f, s, j]); d0 = unit(TAIL[b] - HEAD[b]); Rp = M[f][pel][:3, :3] if j == 0 else M[f][C[s][j - 1]][:3, :3]; o_ = Rp @ d0; v_ = np.cross(o_, d); c_ = max(float(o_ @ d), -.995); K_ = np.array(((0, -v_[2], v_[1]), (v_[2], 0, -v_[0]), (-v_[1], v_[0], 0))); M[f][b][:3, :3] = (np.eye(3) + K_ + K_ @ K_ / (1 + c_)) @ Rp; M[f][b][:3, 3] = out[f, s, j]
    return M


def tick(x, old, want, m, legs, seg, wind, dt):
    v = (x - old) / dt; a = V(0, 0, -9.8) + (wind - v) * 1.9; new = x + (x - old) * .985 + a * dt * dt; pull = np.array((0, .10, .030, .010, .004))[None, :, None]; new = new + (want - new) * pull * .5; new[:, 0] = want[:, 0]
    for _ in range(5):
        for j in range(3):                                                                     # it bends, but never folds back on itself
            e = new[:, j + 2] - new[:, j]; l = np.linalg.norm(e, axis=1, keepdims=True); least = .80 * (seg[:, j:j + 1] + seg[:, j + 1:j + 2]); new[:, j + 2] += e / np.maximum(l, 1e-6) * np.maximum(least - l, 0) * .6
        for j in range(4):
            d = new[:, j + 1] - new[:, j]; l = np.linalg.norm(d, axis=1, keepdims=True); new[:, j + 1] = new[:, j] + d * (seg[:, j:j + 1] / np.maximum(l, 1e-6))
        for t, c, f in legs:
            for a0, b0, r0, r1 in ((m[t][:3, 3], m[c][:3, 3], .092, .062), (m[c][:3, 3], m[f][:3, 3], .060, .045)):
                e = b0 - a0; w = np.clip((new - a0) @ e / (e @ e), 0, 1); q = a0 + w[..., None] * e; d = new - q; l = np.linalg.norm(d, axis=-1); r = r0 + (r1 - r0) * w; k = (l < r)[..., None]; k[:, 0] = False; new = np.where(k, q + d / np.maximum(l, 1e-6)[..., None] * r[..., None], new)
        new[..., 2] = np.maximum(new[..., 2], .006)
    return new, x


CLIPS = dict(Idle=(idle, True), Walk=(walk, True), Run=(run, True), Attack=(attack, False), Death=(death, False), Prayer=(prayer, False))
def flat_toes(M):
    """Toes that would go into the ground bend back and lie on it."""
    M = M.copy()
    def lay(i, lo):
        a = M[:, i, :3, 3]; d = M[:, i, :3, :3] @ (TAIL[i] - HEAD[i]); L = np.linalg.norm(d, axis=-1); z = a[:, 2] + d[:, 2]; w = np.clip(lo + .003 * np.logaddexp(0, (z - lo) / .003) - a[:, 2], -.98 * L, .98 * L); h = d.copy(); h[:, 2] = 0; h /= np.linalg.norm(h, axis=-1, keepdims=True) + 1e-9; e = h * np.sqrt(L * L - w * w)[:, None]; e[:, 2] = w; v = np.cross(d, e) / (L * L)[:, None]; c = (d * e).sum(-1) / (L * L); K = np.zeros((len(M), 3, 3)); K[:, 0, 1], K[:, 0, 2], K[:, 1, 0], K[:, 1, 2], K[:, 2, 0], K[:, 2, 1] = -v[:, 2], v[:, 1], v[:, 2], -v[:, 0], -v[:, 1], v[:, 0]; Q = np.eye(3) + K + K @ K / (1 + c)[:, None, None]; Q[z > .06] = np.eye(3)
        M[:, i, :3, :3] = Q @ M[:, i, :3, :3]
        for j in [j for j in range(len(NAMES)) if PARENT[j] == i]: M[:, j, :3, 3] = a + np.einsum("nij,nj->ni", Q, M[:, j, :3, 3] - a); M[:, j, :3, :3] = Q @ M[:, j, :3, :3]
    for k in "lr":
        lay(I["toe_" + k], .012); [lay(I[f"toe_{x}_{k}"], .014) for x in ("outer", "middle", "inner")]
    return M


def one(name):
    f, loop = CLIPS[name]; SWING.clear(); SWING["seen"] = {}; f = twice(f, loop); SWING.clear(); SWING["seen"] = {}; M, speed = f()
    if any(np.any(v) for v in SWING["seen"].values()):                                            # a second time with calm turns of the elbows
        calm = {}; k_ = np.exp(-.5 * (np.arange(-12, 13) / 4.) ** 2); k_ /= k_.sum()
        for q, v in SWING["seen"].items(): calm[q] = np.convolve(np.pad(np.degrees(np.unwrap(np.radians(v))), 12, mode="edge"), k_, "valid")
        SWING.clear(); SWING.update(seen={}, use=calm); M, speed = f()
    M = flat_toes(M); M = swing(M, speed, loop); z = M[:, [I["toe_l"], I["toe_r"]], 2, 3]; s = np.abs(np.diff(M[:, :, :3, 3], axis=0)).max((0, 2)); gap = np.abs(M[0, :, :3, 3] - M[-1, :, :3, 3]).max() if loop else 0
    return name, M.astype(np.float32), f"{name}: {len(M)} pictures, {len(M) / 30:.2f} s, speed {speed} | lowest ball of the foot {z.min():.3f} | largest move in one picture {NAMES[int(s.argmax())]} {s.max():.3f} | last to first {gap:.3f}"


if __name__ == "__main__":
    from multiprocessing import Pool
    T = time.time(); path = os.path.join(HERE, "clips.npz"); old = np.load(path) if os.path.exists(path) else {}; out = {k: old[k] for k in old}; want = sys.argv[1:] or ["Death", "Prayer", "Idle", "Attack", "Walk", "Run"]
    with Pool(3) as pool:
        for name, M, text in pool.imap_unordered(one, want): out[name] = M; print(text, flush=True)
    np.savez_compressed(path, **out); print("bones", len(NAMES), round(time.time() - T, 1), "s")
