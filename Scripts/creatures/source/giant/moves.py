"""The Giant's movements: it walks on its knuckles, heavy, breathing through its ribs; the strands before its chest swing after every step."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(HERE, "..", "pilgrim")]
import numpy as np
from skeleton import *; from motion import *
from hulk import PIPES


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


class Pose:
    def __init__(s): s.R = np.tile(np.eye(3), (len(NAMES), 1, 1)); s.P = HEAD.copy(); s.local = {}; s.hips = V(0, 0, 0); s.root = np.eye(3); s.at = V(0, 0, 0)
    def bend(s, n, m): s.local[n] = m @ s.local.get(n, np.eye(3)); return s
    def solve(s, arms, legs):
        plan = {}
        for i, n in enumerate(NAMES):
            p = PARENT[i]
            if p < 0: s.R[i] = np.eye(3); s.P[i] = 0; continue
            s.P[i] = s.P[p] + s.R[p] @ (HEAD[i] - HEAD[p]) + (s.hips if n == "pelvis" else 0); k = n[-1]
            if n in plan: s.R[i] = plan[n] @ s.local.get(n, np.eye(3)); continue
            if n[:-2] == "clavicle" and k in arms: a = s.R[p] @ (TAIL[i] - HEAD[i]); d = arms[k][0] - s.P[i]; x = unit(a + unit(d) * np.linalg.norm(a) * .22); ax = np.cross(unit(a), x); l = np.linalg.norm(ax); s.R[i] = (turn(ax / l, np.degrees(np.arcsin(min(l, 1)))) if l > 1e-6 else np.eye(3)) @ s.R[p] @ s.local.get(n, np.eye(3)); continue
            if n[:-2] == "upperarm" and k in arms: s.limb(i, ("upperarm_", "forearm_", "hand_"), k, plan, *arms[k]); s.R[i] = plan[n]; continue
            if n[:-2] == "thigh" and k in legs: ball, pitch, toe, yaw = legs[k]; F = R(pitch, yaw); hock = ball + F @ (HEAD[I["foot_" + k]] - HEAD[I["toe_" + k]]); s.limb(i, ("thigh_", "calf_", "foot_"), k, plan, hock, F, turn((0, 0, 1), yaw) @ V(1, .38 * (1 if k == "l" else -1), .1)); plan["toe_" + k] = R(toe, yaw); s.R[i] = plan[n]; continue
            s.R[i] = s.R[p] @ s.local.get(n, np.eye(3))
        return s
    def limb(s, i, nm, k, plan, goal, last, pole):
        a0, b0, c0 = (HEAD[I[n + k]] for n in nm); l1, l2 = np.linalg.norm(b0 - a0), np.linalg.norm(c0 - b0); a = s.P[i]; d = goal - a; far = np.clip(np.linalg.norm(d), .2, (l1 + l2) * .992); d = unit(d); pole = calm_pole(nm[0] + k, d, unit(pole - d * (pole @ d))); x = (far * far + l1 * l1 - l2 * l2) / (2 * far); b = a + d * x + pole * np.sqrt(max(l1 * l1 - x * x, 0)); c = a + d * far; n0, n1 = np.cross(b0 - a0, c0 - b0), np.cross(b - a, c - b); U = frame(b - a, n1) @ frame(b0 - a0, n0).T; L = frame(c - b, n1) @ frame(c0 - b0, n0).T; H = L if last is None else last; plan.update({nm[0] + k: U, nm[1] + k: L, nm[2] + k: H})
        if nm[0][0] == "u": f0 = unit(c0 - b0); m = L.T @ H; w = np.array((m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1])); th = np.arccos(np.clip((np.trace(m) - 1) / 2, -1, 1)); ax = w / (np.linalg.norm(w) + 1e-9); plan["twist_" + k] = L @ turn(f0, np.degrees(2 * np.arctan2(np.sin(th / 2) * (ax @ f0), np.cos(th / 2))))
    def matrix(s): M = np.tile(np.eye(4), (len(NAMES), 1, 1)); M[:, :3, :3] = s.root @ s.R; M[:, :3, 3] = s.P @ s.root.T + s.at; return M


REST = V(.305, .515, .012); BALL = {"l": J["ball"], "r": J["ball"] * (1, -1, 1)}
def knuckles(x, y, z, pitch, yaw, e, pole=None):
    """An arm that leans on the middle joints of its fingers."""
    s = 1 if e == "l" else -1; H = R(pitch, yaw * s); return V(x, y * s, z + .012) + H @ ((J["hand"] - REST) * (1, s, 1)), H, V(-.45, .9 * s, .15) if pole is None else pole
def gate(p, o, w=0., t=0.):
    """The ribs: 0 locked, 1 torn open. They open from the top downwards, like a zip."""
    for i in range(6):
        q = np.clip(o * 1.5 - .5 * i / 5, 0, 1)
        for s, e in ((1, "l"), (-1, "r")): p.bend(f"rib{i}_{e}", turn((0, 0, 1), s * (78 * q + 2.2 * w * sin(2 * pi * t - i * .5))) @ turn((1, 0, 0), s * q * (16 - 7 * i)))
def fist(p, e, c, th=None):
    for n in ("index", "middle", "ring", "pinky"): p.bend(n + "1_" + e, turn((0, 1, 0), c * 42)).bend(n + "2_" + e, turn((0, 1, 0), c * 30))
    p.bend("thumb1_" + e, turn((0, 0, 1), (1 if e == "l" else -1) * (th if th is not None else c) * 30))
def breathe(p, w, d=1.): b = sin(w); p.bend("spine1", R(.8 * b * d)).bend("spine2", R(-1.6 * b * d)).bend("spine3", R(-1.8 * b * d)).bend("neck", R(2.2 * b * d)); [p.bend("clavicle_" + e, R(0, 0, -s * 3.2 * b * d)) for s, e in ((1, "l"), (-1, "r"))]
STANCE = {"l": (.385, .485, 5), "r": (.300, .500, 9)}; FEET = {"l": (V(-.030, .010, 0), 10), "r": (V(.060, -.010, 0), -14)}


def idle(n=165):
    out = []
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.012 * sin(w), .030 * sin(w), -.030 + .008 * sin(2 * w)); breathe(p, 2 * w, 1.1); p.bend("pelvis", R(2, 0, 2 * sin(w))).bend("spine2", R(1 + sin(w + 1), 2.5 * sin(w + .6))).bend("spine3", R(0, 3.5 * sin(w + .9), -2 * sin(w)))
        h1, h2 = smooth((t - .22) / .05) * (1 - smooth((t - .50) / .08)), smooth((t - .64) / .04) * (1 - smooth((t - .88) / .08)); p.bend("neck", R(-3 * h1, 16 * h1 - 22 * h2, 8 * h1)).bend("stump", R(4 * wobble(t, 4), 10 * h1 - 14 * h2)); gate(p, .030 + .045 * (.5 - .5 * np.cos(2 * w - .5)), 1, 2 * t); a = {}
        for e in "lr": x, y, yaw = STANCE[e]; lift = bump(t, .66, .72, .80) if e == "r" else 0; a[e] = knuckles(x + .03 * lift, y, .075 * lift, 2 + 16 * lift, yaw, e); fist(p, e, .30 * lift)
        out.append(p.solve(a, {e: (BALL[e] + FEET[e][0], 0, 0, FEET[e][1]) for e in "lr"}).matrix())
    return np.array(out), 0.


def track(u, duty, L, lift):
    """Along, height, how far in the step: for anything that stands still on the ground and then swings forward."""
    u %= 1
    if u < duty: v = u / duty; return L * duty * (.5 - v), 0., v, False
    v = (u - duty) / (1 - duty); return L * duty * (-.5 + smooth(v * .94 + .03)), lift * sin(pi * v ** .85) ** 1.2, v, True
def foot_at(e, u, duty, L, lift, curl_, dx, yaw=12):
    x, z, v, air = track(u, duty, L, lift); off = (1 - smooth(v / .35)) if air else smooth((v - .60) / .40); return BALL[e] + V(dx + x, 0, z + .018 * off), 26 * off + (curl_ * sin(pi * v) if air else 0) - 8 * ((smooth((v - .7) / .3)) if air else 1 - smooth(v / .2)), 15 * off + (20 * sin(pi * v) if air else 0), yaw * (1 if e == "l" else -1)
def hand_at(p, e, u, duty, L, lift, x0, y0, yaw, lean=16):
    x, z, v, air = track(u, duty, L, lift); fist(p, e, .45 * sin(pi * v) if air else 0.); return knuckles(x0 + x, y0 + (.05 * sin(pi * v) if air else 0), z, (-lean * (.5 - v) * 1. if not air else lean * .5 * (1 - 2 * smooth(v)) + 34 * sin(pi * v)), yaw, e)


def walk(n=46, speed=.80):
    out = []; L = speed * n / 30
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.010 * sin(2 * w), .038 * sin(w + .6), -.045 + .016 * sin(2 * w + .3)); p.bend("pelvis", R(3 + 1.6 * sin(2 * w + 1), 6 * cos(w + .5), 4.5 * sin(w + .7))).bend("spine1", R(1, -3 * cos(w + .3), -2 * sin(w + .5))).bend("spine2", R(1.5 * sin(2 * w), -5 * cos(w), -3 * sin(w + .2))).bend("spine3", R(2 * sin(2 * w - .6), -6 * cos(w - .3), -4 * sin(w)))
        p.bend("neck", R(3 * sin(2 * w - 1), 6 * cos(w - .4), 3 * sin(w))).bend("stump", R(4 * sin(2 * w - 1.6), 4 * cos(w - .8))); gate(p, .05 + .04 * sin(2 * w), 1, 2 * t); a = {e: hand_at(p, e, t + o, .64, L, .115, .315, .470, 6) for e, o in (("l", .0), ("r", .5))}
        out.append(p.solve(a, {e: foot_at(e, t + o, .62, L, .090, 22, .035) for e, o in (("l", .30), ("r", .80))}).matrix())
    return np.array(out), speed


def run(n=20, speed=3.0):
    """A gallop: both fists strike the ground almost together, the body swings through between them."""
    out = []; L = speed * n / 30
    for i in range(n):
        t = i / n; w = 2 * pi * t; p = Pose(); p.hips = V(.06 * sin(w + 2.4), .012 * sin(w), -.050 + .070 * sin(w - 2.2)); p.bend("pelvis", R(9 - 15 * sin(w - .5), 2 * cos(w))).bend("spine1", R(-1 + 9 * sin(w + .1))).bend("spine2", R(-1 + 11 * sin(w + .3), 3 * cos(w))).bend("spine3", R(-2 + 8 * sin(w + .1), 3 * cos(w), 4 * sin(w)))
        p.bend("neck", R(-3 - 9 * sin(w - .6))).bend("stump", R(-7 * sin(w - 1.2))); gate(p, .16 + .09 * sin(w + 1), 1, t); a = {e: hand_at(p, e, t + o, .36, L, .19, .44 + y, .405, 4, 34) for e, o, y in (("l", .02, .03), ("r", .90, -.02))}
        out.append(p.solve(a, {e: foot_at(e, t + o, .34, L, .15, 52, .17, 8) for e, o in (("l", .52), ("r", .42))}).matrix())
    return np.array(out), speed


def attack(n=48):
    """It stands up, its chest tears open, and both fists come down. They land at 0.62."""
    out = []
    for i in range(n):
        t = i / (n - 1); p = Pose(); up_ = smooth(t / .38); hit = np.clip((t - .47) / .15, 0, 1) ** 1.7; back = smooth((t - .76) / .24); x = up_ * (1 - hit); h = hit * (1 - back); sh = (bump(t, .18, .40, .50) * .8 + 1.8 * bump(t, .60, .63, .78)) * sin(t * 230)
        p.hips = (V(-.06 * up_ + .20 * hit, 0, -.030 + .060 * x - .055 * h)) * (1 - back) + V(0, 0, -.030) * back; p.bend("pelvis", R(-30 * x + 12 * h)).bend("spine1", R(-17 * x + 8 * h)).bend("spine2", R(-17 * x + 9 * h + .5 * sh)).bend("spine3", R(-15 * x + 8 * h + .6 * sh)).bend("neck", R(-14 * x + 16 * h + sh)).bend("stump", R(-12 * x + 14 * h)); gate(p, (.05 + .95 * smooth((t - .10) / .24)) * (1 - smooth((t - .72) / .26)) + .04 * back, 1.5, t * 6); a = {}
        for s, e in ((1, "l"), (-1, "r")):
            x0, y0, yaw = STANCE[e]; W, H, po = knuckles(x0, y0, 0, 2, yaw, e); off = smooth(t / .12) * (1 - smooth((t - .86) / .14)); G = flow(t, (0, W), (.16, V(.34, .56 * s, .62)), (.40, V(-.10, .34 * s, 2.02)), (.50, V(.28, .26 * s, 2.00)), (.57, V(.78, .22 * s, 1.20)), (.62, V(.80, .21 * s, .275)), (.78, V(.78, .22 * s, .285)), (.90, V(.52, .42 * s, .42)), (1, W), hit=5); pi_ = flow(t, (0, 2), (.18, -40), (.40, -205), (.50, -150), (.62, 4), (.80, 4), (1, 2)); H2 = R(float(pi_), yaw * s * (1 - off)); a[e] = (G, H2, V(-.45, .9 * s, .15) * (1 - x) + V(.35, 1. * s, .1) * x); fist(p, e, .35 * off, .5)
        leg = {e: (BALL[e] + FEET[e][0] + V(0, .0, .020 * h), 24 * h, 14 * h, FEET[e][1]) for e in "lr"}; out.append(p.solve(a, leg).matrix())
    return np.array(out), 0.


def death(n=135):
    """The blow lands in the open chest; it holds on to its ribs, one arm breaks away, it falls like a tower and breathes out for the last time."""
    out = []
    for i in range(n):
        s_ = i / 30; t = i / (n - 1); p = Pose(); jolt = .8 * bump(s_, 0, .16, .7); sag = smooth((s_ - .55) / .85); q0 = np.clip((s_ - 1.55) / .80, 0, 1); fall = .12 * q0 + .88 * q0 ** 2.4; rest_ = smooth((s_ - 2.4) / 1.6); hitg = bump(s_, 2.32, 2.40, 2.62); br = bump(s_, 2.9, 3.35, 4.3)
        p.hips = V(-.05 * jolt + .05 * sag + .10 * fall, -.03 * sag, -.030 + .03 * jolt - .15 * sag - .33 * fall + .014 * hitg); p.bend("pelvis", R(-9 * jolt + 6 * sag + 10 * fall, 6 * jolt, -7 * sag - 12 * fall)).bend("spine1", R(-7 * jolt + 6 * sag + 2 * fall - 1.0 * br)).bend("spine2", R(-9 * jolt + 9 * sag + 4 * fall - 1.5 * br, 7 * jolt, -4 * fall)).bend("spine3", R(-9 * jolt + 9 * sag + 2 * fall - 1.5 * br, 8 * jolt, -5 * fall)).bend("neck", R(-12 * jolt + 10 * sag - 8 * fall, 0, 0)).bend("stump", R(8 * sag - 10 * fall)); gate(p, .05 + .55 * jolt + .16 * sag + .22 * rest_ + .12 * br, 1 - rest_, t * 5)
        W, H, po = knuckles(*STANCE["l"][:2], 0, 2, 5, "l"); clutch = smooth((s_ - .15) / .35) * (1 - smooth((s_ - 1.35) / .6)); C = V(.33, .09, .86 - .12 * sag); L = W + (C - W) * clutch; L = L + (V(.66, .46, .070) - L) * smooth((s_ - 1.45) / .85); H1 = R(2 - 70 * clutch, -75 * clutch) ; fl = smooth((s_ - 1.45) / .85); M = H1 + (R(-62, 10) - H1) * fl; u, _, v = np.linalg.svd(M); H1 = u @ np.diag((1, 1, np.linalg.det(u @ v))) @ v
        W2, H3, _ = knuckles(*STANCE["r"][:2], 0, 2, 9, "r"); slip = smooth((s_ - 1.5) / .75); Rg = W2 + (V(.42, -.72, .070) - W2) * slip; M = H3 + (R(-64, -24) - H3) * slip; u, _, v = np.linalg.svd(M); H3 = u @ np.diag((1, 1, np.linalg.det(u @ v))) @ v; fist(p, "l", .5 * clutch - .2 * fl); fist(p, "r", -.25 * slip)
        a = {"l": (L, H1, V(-.45, .9, .15 + .5 * fl)), "r": (Rg, H3, V(-.45, -.9, .15 + .5 * slip))}; k = max(sag * .5, fall); leg = {e: (BALL[e] + FEET[e][0] + V(-.16 * fall, s * .04 * fall, .012 * k), 40 * k, 26 * k, FEET[e][1] * (1 + fall)) for s, e in ((1, "l"), (-1, "r"))}; out.append(p.solve(a, leg).matrix())
    return np.array(out), 0.


def reveal(n=165):
    """For the trailer: it stands in the dark and breathes; the ribs unlock one by one, and there is light behind them."""
    out = []
    for i in range(n):
        s_ = i / 30; t = i / n; w = 2 * pi * s_ / 2.4; p = Pose(); o = smooth((s_ - 1.6) / 2.2); roar = smooth((s_ - 4.1) / .30); sh = roar * sin(s_ * 120) * (1 - smooth((s_ - 4.9) / .6)); p.hips = V(.05 * o + .03 * roar, 0, -.030 + .006 * sin(w) - .085 * o - .045 * roar); breathe(p, w, 1.2 * (1 - roar)); p.bend("pelvis", R(-7 * o - 5 * roar)).bend("spine1", R(-5 * o - 4 * roar)).bend("spine2", R(-6 * o - 5 * roar + .4 * sh)).bend("spine3", R(-6 * o - 6 * roar + .5 * sh)).bend("neck", R(-6 * o - 14 * roar + 1.2 * sh)).bend("stump", R(-8 * roar)); gate(p, .03 + .62 * o + .35 * roar, 1, s_); a = {}
        for e in "lr": x, y, yaw = STANCE[e]; a[e] = knuckles(x - .02 * o, y, 0, 2 - 8 * o, yaw, e)
        out.append(p.solve(a, {e: (BALL[e] + FEET[e][0], 0, 0, FEET[e][1]) for e in "lr"}).matrix())
    return np.array(out), 0.


def swing(M, speed, loop):
    """The strands hang, lag behind and never enter the body."""
    n = len(M); hz = 5; C = [[I[f"strand{s}_{j + 1}"] for j in range(LINKS)] for s in range(len(STRANDS))]; rest = np.array([[HEAD[c[0]], *[TAIL[b] for b in c]] for c in C]); seg = np.linalg.norm(np.diff(rest, axis=1), axis=2); st = I["stump"]; home = lambda m, q: (q - HEAD[st]) @ m[st][:3, :3].T + m[st][:3, 3]; wind = V(-speed * .8, 0, 0); balls = [("spine3", V(.085, .0, .960), .205), ("spine3", V(.10, .12, 1.03), .165), ("spine3", V(.10, -.12, 1.03), .165), ("spine2", V(.06, 0, .78), .165), ("neck", V(.20, 0, 1.10), .085)]
    def tick(x, old, m, dt):
        want = home(m, rest); v = (x - old) / dt; new = x + (x - old) * .985 + (V(0, 0, -9.8) + (wind - v) * .9) * dt * dt; stiff = np.array((0, .22, .04, .01, .004, .002))[None, :, None]; new = new + (want - new) * stiff; new[:, 0] = want[:, 0]
        for _ in range(6):
            for j in range(LINKS - 1):                                                                     # it bends, but never folds back on itself
                e = new[:, j + 2] - new[:, j]; l = np.linalg.norm(e, axis=1, keepdims=True); least = .80 * (seg[:, j:j + 1] + seg[:, j + 1:j + 2]); new[:, j + 2] += e / np.maximum(l, 1e-6) * np.maximum(least - l, 0) * .6
            for j in range(LINKS): d = new[:, j + 1] - new[:, j]; l = np.linalg.norm(d, axis=1, keepdims=True); new[:, j + 1] = new[:, j] + d * (seg[:, j:j + 1] / np.maximum(l, 1e-6))
            for b, c, r in balls: k = I[b]; o = m[k][:3, :3] @ (c - HEAD[k]) + m[k][:3, 3]; d = new - o; l = np.linalg.norm(d, axis=-1, keepdims=True); hit = l < r; hit[:, 0] = False; new = np.where(hit, o + d / np.maximum(l, 1e-6) * r, new)
            new[..., 2] = np.maximum(new[..., 2], .012)
        return new, x
    x = home(M[0], rest); old = x.copy(); out = np.zeros((n, *x.shape))
    for _ in range(0 if loop else 150): x, old = tick(x, old, M[0], 1 / 30 / hz)
    for r in range(4 if loop else 1):
        for f in range(n):
            a, b = M[f - 1] if (f or loop) else M[0], M[f]
            for h in range(hz): x, old = tick(x, old, a + (b - a) * (h + 1) / hz, 1 / 30 / hz)
            out[f] = x
    M = M.copy(); zero = [(unit(TAIL[b] - HEAD[b]), b) for c in C for b in c]
    for f in range(n):
        for s, c in enumerate(C):
            A = M[f][st][:3, :3]
            for j, b in enumerate(c): d0 = A @ unit(TAIL[b] - HEAD[b]); d = unit(out[f, s, j + 1] - out[f, s, j]); ax = np.cross(d0, d); l = np.linalg.norm(ax); A = (turn(ax / l, np.degrees(np.arctan2(l, d0 @ d))) if l > 1e-7 else np.eye(3)) @ A; M[f][b][:3, :3] = A; M[f][b][:3, 3] = out[f, s, j]
    return M


CLIPS = dict(Idle=(idle, True), Walk=(walk, True), Run=(run, True), Attack=(attack, False), Death=(death, False), Reveal=(reveal, False))
def soft_ribs(M):
    """Ribs, claws and toes that would go into the ground give way and lie on it."""
    M = M.copy()
    def lay(i, lo):
        a = M[:, i, :3, 3]; d = M[:, i, :3, :3] @ (TAIL[i] - HEAD[i]); L = np.linalg.norm(d, axis=-1); z = a[:, 2] + d[:, 2]; w = np.clip(lo + .003 * np.logaddexp(0, (z - lo) / .003) - a[:, 2], -.98 * L, .98 * L); h = d.copy(); h[:, 2] = 0; h /= np.linalg.norm(h, axis=-1, keepdims=True) + 1e-9; e = h * np.sqrt(L * L - w * w)[:, None]; e[:, 2] = w; v = np.cross(d, e) / (L * L)[:, None]; c = (d * e).sum(-1) / (L * L); K = np.zeros((len(M), 3, 3)); K[:, 0, 1], K[:, 0, 2], K[:, 1, 0], K[:, 1, 2], K[:, 2, 0], K[:, 2, 1] = -v[:, 2], v[:, 1], v[:, 2], -v[:, 0], -v[:, 1], v[:, 0]; Q = np.eye(3) + K + K @ K / (1 + c)[:, None, None]; Q[z > .06] = np.eye(3)
        M[:, i, :3, :3] = Q @ M[:, i, :3, :3]
        for j in [j for j in range(len(NAMES)) if PARENT[j] == i]: M[:, j, :3, 3] = a + np.einsum("nij,nj->ni", Q, M[:, j, :3, 3] - a); M[:, j, :3, :3] = Q @ M[:, j, :3, :3]
    [lay(i, .022) for i, n in enumerate(NAMES) if n.startswith("rib")]; [lay(i, .014) for i, n in enumerate(NAMES) if n.startswith(("toe", "index", "middle", "ring", "pinky", "thumb"))]; return M


def one(name):
    f, loop = CLIPS[name]; f = twice(f, loop); M, speed = f(); M = soft_ribs(M); M = swing(M, speed, loop); s = np.abs(np.diff(M[:, :, :3, 3], axis=0)).max((0, 2)); gap = np.abs(M[0, :, :3, 3] - M[-1, :, :3, 3]).max() if loop else 0; z = M[:, [I[k] for k in ("toe_l", "toe_r", "middle2_l", "middle2_r")], 2, 3]
    return name, M.astype(np.float32), f"{name}: {len(M)} pictures, {len(M) / 30:.2f} s, speed {speed} | lowest foot or knuckle {z.min():.3f} | largest move in one picture {NAMES[int(s.argmax())]} {s.max():.3f} | last to first {gap:.3f}"


if __name__ == "__main__":
    from multiprocessing import Pool
    T = time.time(); path = os.path.join(HERE, "clips.npz"); old = np.load(path) if os.path.exists(path) else {}; out = {k: old[k] for k in old}; want = sys.argv[1:] or ["Idle", "Reveal", "Death", "Walk", "Attack", "Run"]
    with Pool(2) as pool:
        for name, M, text in pool.imap_unordered(one, want): out[name] = M; print(text, flush=True)
    np.savez_compressed(path, **out); print("bones", len(NAMES), round(time.time() - T, 1), "s")
