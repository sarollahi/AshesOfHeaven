"""The Crawler's movements. Hands take hold of the ground one after the other in a wave, the back follows like a centipede's, the head stays still like a hunter's."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from skeleton import *; from motion import *
CHAIN = ("pelvis", "spine1", "spine2", "spine3", "spine4", "spine5", "neck"); SPOT = {"b": (.215, .455), "c": (.035, .505), "d": (-.085, .500), "e": (-.235, .440)}; AHEAD = {"b": 24, "c": 4, "d": -14, "e": -40}
rest = {}
for k_, e_ in ARMS: h = I[bone("hand", k_, e_)]; a_ = unit(HEAD[I[bone("middle1", k_, e_)]] - HEAD[h]); c_ = HEAD[I[bone("index1", k_, e_)]] - HEAD[I[bone("pinky1", k_, e_)]]; n_ = np.cross(a_, c_) * (1 if e_ != "r" else -1); n_ = unit(n_ - a_ * (a_ @ n_)); rest[k_, e_] = (a_, n_)
up_sign = {q: np.sign(v[1][2]) for q, v in rest.items()}; rest = {q: (a, n * up_sign[q]) for q, (a, n) in rest.items()}        # n: out of the back of the hand


def hand(q, along, back): a, n = rest[q]; return frame(along, back) @ frame(a, n).T


SWING = {"seen": {}}


class Pose:
    def __init__(s): s.R = np.tile(np.eye(3), (len(NAMES), 1, 1)); s.P = HEAD.copy(); s.local = {}; s.fixed = {}; s.hips = V(0, 0, 0); s.root = np.eye(3); s.at = V(0, 0, 0); s.floor = .040
    def bend(s, n, m): s.local[n] = m @ s.local.get(n, np.eye(3)); return s
    def solve(s, arms):
        """arms: (pair, side) -> wrist, turn of the hand or None, direction of the elbow, pull of the shoulder 0..1"""
        plan = {}
        for i, n in enumerate(NAMES):
            p = PARENT[i]
            if p < 0: s.R[i] = np.eye(3); s.P[i] = 0; continue
            s.P[i] = s.P[p] + s.R[p] @ (HEAD[i] - HEAD[p]) + (s.hips if n == "pelvis" else 0)
            if n in plan: s.R[i] = plan[n]; continue
            if n in s.fixed: s.R[i] = s.fixed[n]; continue
            t = n.split("_")
            if t[0] == "blade" and (t[1], t[2]) in arms:                                                # the shoulder blade is drawn towards the hand
                goal = arms[t[1], t[2]][0]; a = s.R[p] @ (TAIL[i] - HEAD[i]); d = goal - s.P[i]; much = arms[t[1], t[2]][3] if len(arms[t[1], t[2]]) > 3 else .16; x = unit(a + unit(d) * np.linalg.norm(a) * much); ax = np.cross(unit(a), x); l = np.linalg.norm(ax); s.R[i] = (turn(ax / l, np.degrees(np.arcsin(min(l, 1)))) if l > 1e-6 else np.eye(3)) @ s.R[p]; continue
            if t[0] == "upper":
                q = (t[1], t[2]) if len(t) > 2 else ("t", "t")
                if q in arms: s.limb(i, q, plan, *arms[q][:3]); s.R[i] = plan[n]; continue
            s.R[i] = s.R[p] @ s.local.get(n, np.eye(3))
        return s
    def limb(s, i, q, plan, goal, last, pole):
        nm = [bone(x, *q) for x in ("upper", "fore", "hand", "twist")]; a0, b0, c0 = (HEAD[I[n]] for n in nm[:3]); l1, l2 = np.linalg.norm(b0 - a0), np.linalg.norm(c0 - b0); a = s.P[i]; goal = s.above(goal, .055 if s.root[2, 2] < .9 else .030); up = SWING.get('lift', {}).get(q); goal = goal if up is None else goal + s.root.T @ V(0, 0, up[len(SWING['seen'].get(q, []))]); d = goal - a; far = np.clip(np.linalg.norm(d), .12, (l1 + l2) * .996); d = unit(d); pole = unit(pole - d * (pole @ d)); x = (far * far + l1 * l1 - l2 * l2) / (2 * far); wide = np.sqrt(max(l1 * l1 - x * x, 0)); b = a + d * x + pole * wide; c = a + d * far
        g = 0.                                                                                    # no elbow below the ground: it swings round until it lies on it
        if SWING.get("use"): g = SWING["use"][q][len(SWING["seen"].setdefault(q, []))]; SWING["seen"][q].append(g); b = a + d * x + turn(d, g) @ pole * wide
        else:
            if (s.root @ b + s.at)[2] < s.floor:
                tries = [(abs(g_), g_, a + d * x + turn(d, g_) @ pole * wide) for g_ in range(-170, 180, 10)]; good = [q_ for q_ in tries if (s.root @ q_[2] + s.at)[2] >= s.floor]; _, g, b = min(good, key=lambda q_: q_[0]) if good else max(tries, key=lambda q_: (s.root @ q_[2])[2])
            SWING["seen"].setdefault(q, []).append(float(g))
        n0, n1 = np.cross(b0 - a0, c0 - b0), np.cross(b - a, c - b); U = frame(b - a, n1) @ frame(b0 - a0, n0).T; L = frame(c - b, n1) @ frame(c0 - b0, n0).T; H = L if last is None else last; f0 = unit(c0 - b0); m = L.T @ H; w = np.array((m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1])); ang = 2 * np.arctan2(w @ f0 / 2, 1 + np.trace(m)) * 1.; th = np.arccos(np.clip((np.trace(m) - 1) / 2, -1, 1)); ax = w / (np.linalg.norm(w) + 1e-9); tw = 2 * np.arctan2(np.sin(th / 2) * (ax @ f0), np.cos(th / 2))
        plan.update({nm[0]: U, nm[1]: L, nm[3]: L @ turn(f0, np.degrees(tw)), nm[2]: H})
    def above(s, q, z): w = s.root @ q + s.at; w[2] = max(w[2], z); return s.root.T @ (w - s.at)
    def matrix(s): M = np.tile(np.eye(4), (len(NAMES), 1, 1)); M[:, :3, :3] = s.root @ s.R; M[:, :3, 3] = s.P @ s.root.T + s.at; return M


def curl(p, q, c, thumb=None, spread=0.):
    """Curls the fingers: 0 stretched, 1 a fist, below 0 bent back as on the ground."""
    k, e = q; a, n = rest[q]; flex = np.cross(a, -n); sg = 1 if e != "r" else -1
    for j, f in enumerate(FINGER):
        v = (c if thumb is None else thumb) if j == 0 else (c[j - 1] if np.ndim(c) else c); p.bend(bone(f + "1", k, e), turn(n, (2.5 - j) * spread * -sg if j else spread * -2.2 * sg) @ turn(flex, v * (64 if j else 34))); p.bend(bone(f + "2", k, e), turn(flex, v * (92 if j else 48) if v > 0 else v * -14))


def planted(p, q, x, y, yaw, heel, z=.0):
    """A hand on the ground: the fingers lie flat, the heel of the hand is raised."""
    g = np.radians(yaw); s = 1 if q[1] == "l" else -1; flat = V(np.cos(g), np.sin(g), 0); h = np.radians(heel); along = flat * np.cos(h) - V(0, 0, 1) * np.sin(h); back = V(0, 0, 1) * np.cos(h) + flat * np.sin(h); H = hand(q, along, back); knuckle = V(x, y, .020 + z); wrist = knuckle - along * .100; curl(p, q, -heel / 64. + .10, .1, 5); return wrist, H


def legs(p, t, L, duty, lift, heel0, heel1, order, wide=1., reach=0.):
    """All walking hands in one round. order: when which pair takes its step."""
    out = {}
    for k in "bcde":
        for e, s in (("l", 1), ("r", -1)):
            u = (t + order[k] + (.5 if s < 0 else 0)) % 1; x0 = HEAD[I[bone("upper", k, e)]][0] + SPOT[k][0] + reach; y0 = SPOT[k][1] * wide
            if u < duty: v = u / duty; x = L * duty * (.5 - v); z = 0; heel = heel0 + (heel1 - heel0) * smooth((v - .45) / .55); y = y0
            else: v = (u - duty) / (1 - duty); x = L * duty * (-.5 + smooth(v * .93 + .05 * v)); z = lift * sin(pi * v ** .8) ** 1.3; heel = heel1 + (heel0 - heel1) * smooth(v / .7) + 26 * sin(pi * v); y = y0 + .035 * sin(pi * v)
            yaw = (90 - (90 - AHEAD[k]) * .78) * 1. if k in "bc" else 62 - AHEAD[k] * 1.35; yaw = yaw - x * 60; w, H = planted(p, (k, e), x0 + x, s * y, s * yaw, heel, z); out[k, e] = (w, H, V(-.10 if k in "bc" else .05, s * .75, .95), .16 + .2 * (u >= duty) * sin(pi * v))
            if u >= duty: curl(p, (k, e), .30 * sin(pi * v), .2, -3 * sin(pi * v))
    return out


def shield_hands(p, open_=0., part=0., t=0., head=None):
    """The two hands before the mouth. open_: 0 pressed on it, 1 torn apart."""
    i = I["head"]; return {("a", e): (lambda R_, P_: (P_ + R_ @ (mix(MAW + LOOK * .052 + SIDE * s * (.020 + .012 * (e == "r")) - UP * .098 + LOOK * (.016 if e == "r" else 0), MAW + LOOK * .12 + SIDE * s * .30 + UP * .05, open_) + SIDE * s * part * .05 - HEAD[i]), R_ @ hand(("a", e), unit(UP * (1 - .15 * open_) + SIDE * s * (-.20 + .75 * open_ + .25 * part) + LOOK * (.10 - .30 * open_)), unit(LOOK * (1 - 1.9 * open_ * 0) + SIDE * s * .15 - UP * .1) if open_ < .5 else unit(-LOOK * .2 + LOOK * 1.2 + SIDE * s * .2)), V(-.15, s * .9, -.55 + .9 * open_), .25))(*head) for e, s in (("l", 1), ("r", -1))}


def head_at(p, want):
    """Keeps the head turned as wished, whatever the back does; returns its turn and place."""
    R_ = np.eye(3); P_ = HEAD[I["pelvis"]] + p.hips; last = "pelvis"
    for n in CHAIN:
        if n != "pelvis": P_ = P_ + R_ @ (HEAD[I[n]] - HEAD[I[last]])
        R_ = R_ @ p.local.get(n, np.eye(3)); last = n
    P_ = P_ + R_ @ (HEAD[I["head"]] - HEAD[I[last]]); p.fixed["head"] = want; return want, P_


def maw(p, o, t=0.):
    for n, ax in (("up", -SIDE), ("down", SIDE), ("left", UP), ("right", -UP)): p.bend("maw_" + n, turn(ax, o * 34 + 1.6 * wobble(t, hash_(n))))


hash_ = lambda n: {"up": 1, "down": 2, "left": 3, "right": 4}[n]


def tail(p, goal, yaw=180., heel=20., c=.15, up_=V(0, .25, 1)):
    g = np.radians(yaw); flat = V(np.cos(g), np.sin(g), 0); h = np.radians(heel); H = hand(("t", "t"), flat * np.cos(h) - V(0, 0, 1) * np.sin(h), V(0, 0, 1) * np.cos(h) + flat * np.sin(h)); curl(p, ("t", "t"), c, .1, 8); return {("t", "t"): (goal, H, up_)}


STILL = dict(b=.0, c=.25, d=.5, e=.75)


def idle(n=150):
    out = []; base = {}
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); b = sin(2 * w); p.hips = V(.010 * sin(w), .012 * sin(w + 1), -.052 + .006 * b)
        for j, nm in enumerate(CHAIN): p.bend(nm, R(-.55 * b * (1 if j % 2 else -1) + (-2.2 if nm == "spine5" else 0), 1.6 * sin(w - j * .6), 1.2 * sin(w - j * .5)))
        p.bend("rear1", R(.8 * b, 2 * sin(w + 1))).bend("rear2", R(-2 * b, 4 * sin(w + 1.6)))
        j1, j2 = smooth((t - .26) / .018) * (1 - smooth((t - .52) / .03)), smooth((t - .66) / .016) * (1 - smooth((t - .86) / .05)); hd = head_at(p, R(-2 + 5 * j1 - 7 * j2 + .8 * wobble(t, 5), 16 * j1 - 20 * j2, 13 * j1 - 20 * j2)); maw(p, .05 + .03 * b, t); arms = {}
        for k in "bcde":
            for e, s in (("l", 1), ("r", -1)):
                lift = bump(t, .58, .63, .70) if (k, e) == ("b", "r") else bump(t, .12, .16, .22) if (k, e) == ("d", "l") else 0; x0 = HEAD[I[bone("upper", k, e)]][0] + SPOT[k][0]; yaw = (90 - (90 - AHEAD[k]) * .78) if k in "bc" else 62 - AHEAD[k] * 1.35
                W, H = planted(p, (k, e), x0 + (.035 if s > 0 else -.03) + .02 * lift, s * SPOT[k][1], s * yaw, 26 + 14 * lift + 1.5 * sin(w + ord(k)), .055 * lift); arms[k, e] = (W, H, V(-.10 if k in "bc" else .05, s * .75, .95), .16 + .2 * lift)
        part = .5 * bump(t, .30, .40, .50); arms.update(shield_hands(p, 0, part, t, hd))
        for e, o in (("l", 0), ("r", .5)): curl(p, ("a", e), [.16 + .10 * max(sin(2 * pi * (4 * t + f * .12 + o)), 0) * bump(t, .05, .3, .6) for f in range(4)], .10, 3 + 5 * part)
        tap = abs(sin(3 * w)) * bump(t, .0, .25, .5); arms.update(tail(p, V(-1.42 + .05 * sin(w), .20 * sin(w + 2.2), .085 + .05 * tap + .03 * sin(2 * w)), 180 + 24 * sin(w + 2.0), 28 + 16 * tap, [.12 + .16 * max(sin(2 * pi * (6 * t + f * .14)), 0) for f in range(4)])); out.append(p.solve(arms).matrix())
    return np.array(out), 0.


def gait(n, speed, duty, lift, heel0, heel1, order, sway, bob, low, fast):
    out = []; L = speed * n / 30
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.008 * sin(2 * w), .018 * sin(w) * fast, low + bob * sin(2 * w + .6))
        for j, nm in enumerate(CHAIN): p.bend(nm, R(bob * 160 * sin(2 * w - j * 1.1) + (-3 if nm in ("spine5",) else 0), sway * cos(w - j * .95), sway * .55 * sin(w - j * .9)))
        p.bend("rear1", R(-bob * 120 * sin(2 * w + 1), -sway * 1.3 * cos(w + .95))).bend("rear2", R(bob * 120 * sin(2 * w + 2), -sway * 2.0 * cos(w + 1.9)))
        hd = head_at(p, R(-1 - 4 * (fast - 1) + 1.5 * sin(2 * w - 1), 2.5 * sin(w - 2.4), 3.5 * sin(w - 2))); maw(p, .06 + .22 * (fast > 1) + .04 * sin(2 * w), t); arms = legs(p, t, L, duty, lift, heel0, heel1, order); arms.update(shield_hands(p, 0, .15 * (fast > 1) + .06 * sin(2 * w), t, hd)); [curl(p, ("a", e), .20, .1, 3) for e in "lr"]
        drag = .5 + .5 * sin(w * (1 if fast > 1 else 1) + 1); arms.update(tail(p, V(-1.50 - .06 * (fast > 1) + .05 * sin(w), .10 * sin(w - 1.2) * fast, .075 + (.10 * fast - .06) * drag), 180 + 14 * sin(w - 2), 24 + 20 * drag, .18 + .15 * drag)); out.append(p.solve(arms).matrix())
    return np.array(out), speed


walk = lambda: gait(42, .46, .70, .085, 24, 52, dict(e=.0, d=.26, c=.52, b=.78), 4.2, .006, -.056, 1.)
run = lambda: gait(17, 1.55, .52, .125, 30, 64, dict(e=.0, d=.20, c=.46, b=.68), 6.5, .013, -.070, 1.6)


def rear(p, x, yaw=0.):
    """Raises the front half of the body."""
    for nm, a in (("pelvis", 3), ("spine1", 7), ("spine2", 11), ("spine3", 14), ("spine4", 13), ("spine5", 4), ("neck", -4)): p.bend(nm, R(-a * x, yaw / 6))


def attack(n=42):
    """It rears up, tears its own hands from the mouth, and throws itself forward. The bite lands at 0.56."""
    out = []
    for i in range(n):
        t = i / (n - 1); p = Pose(); up_, hit, back = smooth(t / .36), smooth((t - .44) / .12), smooth((t - .68) / .30); x = up_ * (1 - hit) ; h = hit * (1 - back); sh = (bump(t, .2, .36, .46) + .8 * bump(t, .5, .58, .72)) * sin(t * 210)
        p.hips = V(-.10 * up_ + .30 * hit, 0, -.052 + .05 * x - .03 * h) * (1 - back) + V(0, 0, -.052) * back; rear(p, 1.12 * x + .50 * h); [p.bend(nm, R(1.5 * sh * .3, 1.2 * sh)) for nm in ("spine3", "neck")]; p.bend("rear1", R(6 * x, 0)).bend("rear2", R(8 * x - 6 * h))
        o = smooth((t - .10) / .20) * (1 - smooth((t - .72) / .24)); hd = head_at(p, R(-26 * x - 21 * h - 2 * (1 - x) + sh, 1.5 * sh, 2 * sh)); maw(p, .05 + .95 * o + .06 * sh - .25 * bump(t, .54, .58, .66), t); arms = {}
        for k in "bcde":
            for e, s in (("l", 1), ("r", -1)):
                x0 = HEAD[I[bone("upper", k, e)]][0] + SPOT[k][0]; yaw = (90 - (90 - AHEAD[k]) * .78) if k in "bc" else 62 - AHEAD[k] * 1.35; fix = (.035 if s > 0 else -.03)
                W, H = planted(p, (k, e), x0 + fix, s * SPOT[k][1], s * yaw, 26 + 16 * h * (k in "de"), 0); pole, pull = V(-.10 if k in "bc" else .05, s * .75, .95), .16
                if k == "b":                                                                         # the front pair lets go of the ground and grabs
                    free = smooth(t / .16) * (1 - smooth((t - .76) / .20)); G = flow(t, (0, W), (.18, (.50, .40 * s, .42)), (.38, (.42, .52 * s, .98)), (.48, (.78, .40 * s, .84)), (.57, (1.02, .12 * s, .74)), (.70, (.80, .15 * s, .44)), (1, W)); dd = unit(flow(t, (0, (1, .2 * s, -.5)), (.38, (.45, .1 * s, 1)), (.50, (1, -.1 * s, .2)), (.60, (.6, -.65 * s, -.5)), (1, (1, .2 * s, -.5)))); pb = unit(flow(t, (0, (.3, 0, 1)), (.38, (-1, .2 * s, .35)), (.52, (-.2, .6 * s, 1)), (.62, (.4, .7 * s, .6)), (1, (.3, 0, 1)))); Q = hand((k, e), dd, pb); M = H + (Q - H) * free; u, _, v = np.linalg.svd(M); H = u @ np.diag((1, 1, np.linalg.det(u @ v))) @ v; W = G; pull = .30
                    if free > .05: curl(p, (k, e), .10 * x + .55 * bump(t, .50, .59, .78), .1, 10 * free)
                if k == "c": lift = bump(t, .44, .50, .57); W = W + V(.16 * smooth((t - .46) / .10) * (1 - smooth((t - .76) / .16)), 0, .07 * lift + .05 * bump(t, .76, .84, .92))
                arms[k, e] = (W, H, pole, pull)
        arms.update(shield_hands(p, o, 0, t, hd)); [curl(p, ("a", e), .18 - .12 * o + .3 * bump(t, .52, .58, .7), .1, 3 + 9 * o) for e in "lr"]
        arms.update(tail(p, V(-1.42 + .10 * hit * (1 - back), 0, .085 + .42 * x), 180, 28 - 60 * x, .12 + .2 * h)); out.append(p.solve(arms).matrix())
    return np.array(out), 0.


def death(n=126):
    """It bucks, its arms fail one pair after the other, it rolls over; the hands close slowly, as a dead spider's legs do."""
    out = []; wake = {"b": .20, "c": .42, "d": .34, "e": .56}
    for i in range(n):
        s_ = i / 30; t = i / (n - 1); p = Pose(); jolt = bump(s_, 0, .13, .50); fall = smooth((s_ - .30) / .48); roll = smooth((s_ - .95) / .85); last = smooth((s_ - 1.7) / 1.9); tw = bump(s_, 2.95, 3.00, 3.10) + .6 * bump(s_, 3.22, 3.26, 3.36); p.hips = V(-.04 * jolt, 0, -.052 * (1 - jolt) - .153 * fall)
        p.root = turn((1, 0, 0), 152 * roll + 3 * tw - 5 * bump(s_, 1.78, 1.88, 2.1)); mid = V(-.15, 0, .385 - .205); high = .385 - .205; p.at = mid - p.root @ mid + V(0, .34 * roll, (.235 - high) * roll + .10 * sin(pi * roll))
        rear(p, .42 * jolt - .30 * fall + .10 * roll); [p.bend(nm, R(2.5 * last * (1 if j % 2 else -.4), 7 * sin(j * .9 + 1) * roll, 4 * sin(j + 2.) * roll)) for j, nm in enumerate(CHAIN)]; p.bend("rear2", R(0, 16 * roll)); hd = head_at(p, R(-20 * jolt + 8 * fall - 26 * roll * .6, 14 * jolt + 10 * roll, 20 * jolt - 16 * last)); maw(p, .05 + .8 * jolt + .35 * last + .15 * tw, t); arms = {}
        for k in "bcde":
            for e, s in (("l", 1), ("r", -1)):
                x0 = HEAD[I[bone("upper", k, e)]][0] + SPOT[k][0]; yaw = (90 - (90 - AHEAD[k]) * .78) if k in "bc" else 62 - AHEAD[k] * 1.35; W, H = planted(p, (k, e), x0 + (.035 if s > 0 else -.03), s * SPOT[k][1], s * yaw, 26, 0); d = wake[k] + (.10 if s > 0 else 0); slip = smooth((s_ - d) / .30); up_ = smooth((s_ - 1.0 - .12 * ("bcde".index(k))) / .75); cl = smooth((s_ - 1.9 - .16 * ("bdce".index(k))) / 1.5); S0 = HEAD[I[bone("upper", k, e)]] + p.hips
                lay = V(x0 + (.10 if k in "bc" else -.10), s * .62, .035); air = S0 + V(.10 * sin(ord(k) * 2.1), s * .30, -.52); shut = S0 + V(.09 * sin(ord(k) * 1.7 + s), -s * .02, -.30 + .03 * sin(ord(k) * 3.)); W = W + (lay - W) * slip; W = W + (air - W) * up_; W = W + (shut - W) * cl + V(0, 0, .03) * tw * (k in "bd"); free = up_; h2 = hand((k, e), unit(V(.2, s * .1, -1) * (1 - cl) + V(.1, -s * 1., -.1) * cl), unit(V(.2, s * 1., .2) * (1 - cl) + V(.2, s * .3, -1) * cl)); M = H + (h2 - H) * free; u, _, v = np.linalg.svd(M); H = u @ np.diag((1, 1, np.linalg.det(u @ v))) @ v; arms[k, e] = (W, H, V(.1, s * 1., .9 - 1.2 * up_), .16 + .2 * cl)
                if up_ > .02: curl(p, (k, e), .12 * up_ + .58 * cl - .25 * tw, .5 * cl, 4)
        arms.update(shield_hands(p, .55 * jolt + .62 * smooth((s_ - 1.1) / 1.2), .5 * last, t, hd)); [curl(p, ("a", e), .2 + .25 * last - .2 * tw, .3, 5) for e in "lr"]; arms.update(tail(p, V(-1.40, .22 * roll, .10 + .22 * jolt - .05 * fall - .10 * roll), 180 - 30 * roll, 20, .15 + .4 * last)); p.solve(arms)
        out.append(p.matrix())
    return np.array(out), 0.


def reveal(n=150):
    """For the trailer: it holds its mouth shut, trembling; then the hands slide apart."""
    out = []
    for i in range(n):
        s_ = i / 30; t = i / n; p = Pose(); o = smooth((s_ - 1.5) / 1.7) * .52 + smooth((s_ - 3.5) / .22) * .48; tr = (1 - smooth((s_ - 3.4) / .2)) * smooth(s_ / 1.5); sh = sin(s_ * 61) * .6 + sin(s_ * 47); roar = smooth((s_ - 3.5) / .25); p.hips = V(-.04 * o, 0, -.052 + .004 * sin(s_ * 5)); rear(p, .30 * o + .42 * roar); [p.bend(nm, R(.12 * sh * tr, .16 * sh * tr)) for nm in ("spine4", "neck")]
        hd = head_at(p, R(5 - 11 * o - 12 * roar + .5 * sh * (tr + roar), 1. * sh * roar, 12 * smooth((s_ - .5) / .2) * (1 - smooth((s_ - 2.9) / .5)))); maw(p, .03 + .30 * o + .65 * roar + .05 * sh * roar, t); arms = {}
        for k in "bcde":
            for e, s in (("l", 1), ("r", -1)): x0 = HEAD[I[bone("upper", k, e)]][0] + SPOT[k][0]; yaw = (90 - (90 - AHEAD[k]) * .78) if k in "bc" else 62 - AHEAD[k] * 1.35; W, H = planted(p, (k, e), x0 + (.035 if s > 0 else -.03), s * SPOT[k][1], s * yaw, 26 + 8 * roar, 0); arms[k, e] = (W, H, V(-.10 if k in "bc" else .05, s * .75, .95), .16)
        arms.update(shield_hands(p, o, .12 * sh * tr * .2, t, hd)); [curl(p, ("a", e), [.20 - .16 * o + .03 * sh * tr * (f % 2)] * 4 if False else .20 - .16 * o, .1, 3 + 9 * o) for f, e in enumerate("lr")]; arms.update(tail(p, V(-1.42, .12 * sin(s_), .085 + .30 * roar), 180, 28 - 40 * roar, .15)); out.append(p.solve(arms).matrix())
    return np.array(out), 0.


CLIPS = dict(Idle=(idle, True), Walk=(walk, True), Run=(run, True), Attack=(attack, False), Death=(death, False), Reveal=(reveal, False))
def calmly(need, loop):
    """A soft curve that is never below what is needed."""
    w = 7; p = np.pad(need, 2 * w, mode="wrap" if loop else "edge"); top = np.array([p[max(0, i - w):i + w + 1].max() for i in range(len(p))]); k = np.exp(-.5 * (np.arange(-w, w + 1) / 3.) ** 2); return np.convolve(top, k / k.sum(), "same")[2 * w:-2 * w]


def flat_fingers(M):
    """Fingers that would go into the ground bend back and lie on it, joint after joint."""
    M = M.copy(); soft = lambda z, lo: lo + .004 * np.logaddexp(0, (z - lo) / .004)
    def swing(d, want, ax):                                                                        # opens the joint, like a hinge, until the bone ends at the wanted height
        L = np.linalg.norm(d, axis=-1); w = np.clip(want, -.98 * L, .98 * L); par = (ax * d).sum(-1); o = d - par[:, None] * ax; e = np.cross(ax, o); A, B, base = o[:, 2], e[:, 2], par * ax[:, 2]; a = np.arctan2(B, A) - np.arccos(np.clip((w - base) / (np.hypot(A, B) + 1e-9), -1, 1)); a = np.clip(np.mod(a + .4, 2 * np.pi) - .4, 0, 2.2); K = np.zeros((len(d), 3, 3)); K[:, 0, 1], K[:, 0, 2], K[:, 1, 0], K[:, 1, 2], K[:, 2, 0], K[:, 2, 1] = -ax[:, 2], ax[:, 1], ax[:, 2], -ax[:, 0], -ax[:, 1], ax[:, 0]; Q = np.eye(3) + np.sin(a)[:, None, None] * K + (1 - np.cos(a))[:, None, None] * (K @ K); return Q, np.einsum("nij,nj->ni", Q, d)
    for q in ARMS:
        for f_ in FINGER:
            i, j = I[bone(f_ + "1", *q)], I[bone(f_ + "2", *q)]; a, b = M[:, i, :3, 3], M[:, j, :3, 3]; d = b - a; far = (b[:, 2] > .05) & ((b + M[:, j, :3, :3] @ (TAIL[j] - HEAD[j]))[:, 2] > .05)
            ar, nr = rest[q]; fl = unit(np.cross(ar, -nr)); Q, e = swing(d, soft(b[:, 2], .0085) - a[:, 2], -(M[:, i, :3, :3] @ fl)); Q[far] = np.eye(3); e[far] = d[far]; M[:, i, :3, :3] = Q @ M[:, i, :3, :3]; M[:, j, :3, :3] = Q @ M[:, j, :3, :3]; M[:, j, :3, 3] = a + e
            g = M[:, j, :3, :3] @ (TAIL[j] - HEAD[j]); Q, e = swing(g, soft((a + M[:, j, :3, 3] - a)[:, 2] + g[:, 2], .0065) - M[:, j, 2, 3], -(M[:, j, :3, :3] @ fl)); Q[far] = np.eye(3); M[:, j, :3, :3] = Q @ M[:, j, :3, :3]
    return M


def one(name):
    f, loop = CLIPS[name]; SWING.clear(); SWING["seen"] = {}; M, speed = f()
    if any(np.any(v) for v in SWING["seen"].values()):                                               # second time with calm swings
        calm = {}; k = np.exp(-.5 * (np.arange(-12, 13) / 4.) ** 2); k /= k.sum()
        for q, v in SWING["seen"].items(): v = np.degrees(np.unwrap(np.radians(v))); calm[q] = np.convolve(np.pad(v, 12, mode="wrap" if loop else "edge"), k, "valid")
        SWING.clear(); SWING.update(seen={}, use=calm); M, speed = f()
    for _ in range(2):                                                                               # no finger below the ground: that arm reaches a little higher
        lift = dict(SWING.get("lift", {})); use = SWING.get("use")
        for q in SWING["seen"]:
            ids = [I[bone(f_ + "2", *q)] for f_ in FINGER]; F_ = M[:, ids]; tip = F_[..., :3, 3] + np.einsum("nbij,bj->nbi", F_[..., :3, :3], TAIL[ids] - HEAD[ids]); knuckle = M[:, [I[bone(f_ + "1", *q)] for f_ in FINGER]][..., 2, 3].min(1); over = np.clip((.9 - M[:, 0, 2, 2]) / .5, 0, 1) if name == "Death" else 0.; low = np.minimum(knuckle - .006, .006 + over * (np.minimum(tip[..., 2], F_[..., 2, 3]).min(1) - .006)); need = calmly(np.maximum(.006 - low, 0), loop)
            if need.max() > .002: lift[q] = lift.get(q, 0) + need
        SWING.clear(); SWING.update(seen={}, lift=lift, **({"use": use} if use else {})); M, speed = f()
    M = flat_fingers(M)
    if name == "Death": ids = [I[bone("fore", *q)] for q in ARMS]; need = calmly(np.maximum(.030 - M[:, ids][..., 2, 3].min(1), 0), False); M[:, 1:, 2, 3] += need[:, None]          # rolling over its own bent arms lifts the body
    s = np.abs(np.diff(M[:, :, :3, 3], axis=0)).max((0, 2)); gap = np.abs(M[0, :, :3, 3] - M[-1, :, :3, 3]).max() if loop else 0; z = M[:, [I[bone("middle1", k, e)] for k, e in ARMS if k in "bcde"], 2, 3]
    return name, M.astype(np.float32), f"{name}: {len(M)} pictures, {len(M) / 30:.2f} s, speed {speed} | lowest knuckle {z.min():.3f} | largest move in one picture {NAMES[int(s.argmax())]} {s.max():.3f} | last to first {gap:.3f}"


if __name__ == "__main__":
    from multiprocessing import Pool
    T = time.time(); path = os.path.join(HERE, "clips.npz"); old = np.load(path) if os.path.exists(path) else {}; out = {k: old[k] for k in old}; want = sys.argv[1:] or ["Death", "Idle", "Reveal", "Attack", "Walk", "Run"]
    with Pool(2) as pool:
        for name, M, text in pool.imap_unordered(one, want): out[name] = M; print(text, flush=True)
    np.savez_compressed(path, **out); print("bones", len(NAMES), round(time.time() - T, 1), "s")
