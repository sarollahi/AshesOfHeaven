"""A whole person on the bones of the game: body, suit with folds, boots, gloves, and armour that follows the body.
Metres; x forward, y left, z up. The left half is made, the right half mirrors it."""
import sys, os, json; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np
from sdf import Field, curve, profile, noise
from skin import ridge, step
JOINTS = json.load(open(os.path.join(HERE, "../../../people/game_joints.json")))["joints"]
V = lambda *p: np.array(p, float)
LOW, HIGH = (-0.24, 0, -0.005), (0.34, 0.62, 1.60)


def joints(frame): return {n: V(p[1], p[0], p[2]) / 100 for n, p in JOINTS["SKM_" + frame + "_Simple"].items()}


def figure(f, j, s):
    """The body under the suit. s: how broad chest, waist, hips, arms and legs are (1 = a strong man)."""
    c, w, h, a, l = s["chest"], s["waist"], s["hips"], s["arms"], s["legs"]; z = lambda n: j[n][2]; S, E, H = (j[n] for n in ("upperarm_l", "lowerarm_l", "hand_l")); T, K, A, B = (j[n] for n in ("thigh_l", "calf_l", "foot_l", "ball_l")); top = z("spine_05")
    f.egg((0.012, 0, top - 0.105), (0.118 * c, 0.158 * c, 0.185), 0); f.egg((0.022, 0, z("spine_02") + 0.02), (0.100 * w, 0.138 * w, 0.150), 0.08); f.egg((0.010, 0, z("pelvis") - 0.01), (0.110 * h, 0.160 * h, 0.105), 0.07)
    f.egg((-0.050, 0.068, z("pelvis") - 0.040), (0.072 * h, 0.088 * h, 0.088), 0.06); f.egg((-0.060, 0, z("pelvis") - 0.020), (0.055 * h, 0.060 * h, 0.085), 0.05); f.egg((-0.050, 0.085, top - 0.07), (0.070 * c, 0.085 * c, 0.125), 0.05)
    f.egg((0.078 * c, 0.074, top - 0.062), (0.046 * s["breast"], 0.080, 0.058 * s["breast"]), 0.045)
    f.tube(curve((V(-0.030, 0.030, z("neck_01") + 0.030), V(-0.034, 0.085, z("neck_01") - 0.020), S + (0.0, -0.020, 0.028)), 9), profile((0.040, 0.043, 0.040), 9) * s.get("trap", 1), 0.045); f.tube((V(-0.018, 0, z("neck_01") - 0.05), V(0.004, 0, z("head"))), (0.066 * s["neck"], 0.058 * s["neck"]), 0.05)
    f.egg(S + (0, 0.004, -0.008), (0.062 * a, 0.060 * a, 0.072 * a), 0.05); f.tube((S, E), (0.053 * a, 0.041 * a), 0.03); m = S * 0.5 + E * 0.5; f.egg(m + (0.018, 0, 0.005), (0.040 * a, 0.041 * a, 0.072), 0.025); f.egg(m + (-0.020, 0.004, 0.02), (0.038 * a, 0.041 * a, 0.078), 0.025)
    f.tube(curve((E, E * 0.68 + H * 0.32, H), 8), profile((0.040 * a, 0.044 * a, 0.027 * a), 8), 0.02); f.egg(E + (-0.016, 0.004, 0), (0.030 * a, 0.031 * a, 0.034 * a), 0.02)
    f.tube(curve((T + (0, -0.004, 0.01), T * 0.5 + K * 0.5 + (0.014, 0.002, 0), K), 10), profile((0.090 * l, 0.078 * l, 0.053 * l), 10), 0.045); f.egg(T * 0.55 + K * 0.45 + (0.020, 0.012, 0), (0.060 * l, 0.064 * l, 0.150), 0.03); f.egg(K + (0.014, 0, 0), (0.045 * l, 0.045 * l, 0.050), 0.025)
    f.tube(curve((K, K * 0.68 + A * 0.32 + (-0.012, 0, 0), A + (0, 0, 0.05)), 9), profile((0.050 * l, 0.054 * l, 0.035 * l), 9), 0.03); f.egg(K * 0.70 + A * 0.30 + (-0.030, 0.003, 0), (0.042 * l, 0.046 * l, 0.095), 0.025)


def glove(f, j, a=1.0):
    H = j["hand_l"]; m = [j[f"{n}_01_l"] for n in ("index", "middle", "ring", "pinky")]; f.tube((j["lowerarm_l"] * 0.14 + H * 0.86, H), (0.031 * a, 0.029 * a), 0.01)
    for n, r in (("index", 0.0112), ("middle", 0.0116), ("ring", 0.0110), ("pinky", 0.0096)):
        p = [j[f"{n}_0{i}_l"] for i in (1, 2, 3)]; tip = p[2] + (p[2] - p[1]) * 0.95; r *= a; f.tube((H * 0.75 + p[0] * 0.25, p[0]), (0.0155 * a, r * 1.25), 0.014); f.tube((p[0], p[1]), (r * 1.10, r), 0.006); f.tube((p[1], p[2]), (r, r * 0.94), 0.004); f.tube((p[2], tip), (r * 0.94, r * 0.80), 0.004)
        for q in p[:2]: f.egg(q, (r * 1.18,) * 3, 0.004)
    p = [j[f"thumb_0{i}_l"] for i in (1, 2, 3)]; f.tube((H, p[0]), 0.019 * a, 0.014); f.tube((p[0], p[1]), (0.0165 * a, 0.0130 * a), 0.008); f.tube((p[1], p[2]), (0.0130 * a, 0.0120 * a), 0.004); f.tube((p[2], p[2] + (p[2] - p[1]) * 0.85), (0.0118 * a, 0.0095 * a), 0.004)


def boot(f, j):
    A, B = j["foot_l"], j["ball_l"]; d = B - A; d[2] = 0; d /= np.linalg.norm(d); n = V(-d[1], d[0], 0); o = V(A[0], A[1], 0); at = lambda u, v, z: o + d * u + n * v + (0, 0, z)
    f.tube((at(-0.040, 0, 0.060), at(0.115, 0, 0.046)), (0.043, 0.041), 0.02); f.egg(at(0.165, 0, 0.040), (0.062, 0.050, 0.036), 0.03); f.egg(at(-0.030, 0, 0.055), (0.045, 0.038, 0.060), 0.03); f.tube(curve((at(0.100, 0, 0.060), at(0.030, 0, 0.110), at(0.002, 0, 0.190), A + (0.000, 0, 0.215)), 10), profile((0.036, 0.046, 0.048, 0.052), 10), 0.03)
    f.tube([A + (0.053 * np.cos(t), 0.053 * np.sin(t), 0.212) for t in np.linspace(0, 2 * np.pi, 25)], 0.0075, 0.006)
    for i in range(6):                                                                                              # laces
        u = i / 5; c = at(0.090 - 0.062 * u, 0, 0.097 + 0.085 * u); w = 0.030; f.tube((c + n * w - (0, 0, 0.010), c + d * 0.010 + (0, 0, 0.004), c - n * w - (0, 0, 0.010)), 0.0030, 0.002)
    return at, d, n


def sole(f, at):
    """A thick, cut sole under the boot."""
    s = f.box(at(-0.11, -0.08, -0.005), at(0.26, 0.10, 0.045)); x, y, z = f.at(s); o = at(0, 0, 0); d = at(1, 0, 0) - o; n = at(0, 1, 0) - o; u = (x - o[0]) * d[0] + (y - o[1]) * d[1]; v = (x - o[0]) * n[0] + (y - o[1]) * n[1]
    half = np.interp(u, (-0.082, -0.05, 0.03, 0.12, 0.18, 0.236), (0.012, 0.037, 0.034, 0.050, 0.046, 0.010)); e = np.maximum(np.maximum(np.abs(v) - half, np.abs(z - 0.0145) - 0.0125), np.maximum(-0.084 - u, u - 0.236)); tread = np.maximum(np.abs((u / 0.021) % 1 - 0.5) * 0.021 - 0.0035, z - 0.008); f.join(s, np.maximum(e, -tread).astype(np.float32), 0.003)


def folds(f, j, much=1.0):
    """Cloth gathers where the body bends and hangs a little everywhere."""
    i = np.nonzero(np.abs(f.d) < 0.018); x, y, z = (f.axes[a][i[a]] for a in range(3)); E, K, S = j["lowerarm_l"], j["calf_l"], j["upperarm_l"]; g = lambda c, r: np.exp(-(((x - c[0]) ** 2 + (y - c[1]) ** 2 + (z - c[2]) ** 2) / r ** 2)); arm = step(0.20, 0.25, y) * (z > 0.95)
    bend = g(E, 0.085) + g(K, 0.10) + 0.9 * g(S + (0.02, -0.05, -0.06), 0.07) + 0.8 * np.exp(-((z - j["pelvis"][2] - 0.085) / 0.045) ** 2) * (1 - arm) + 0.9 * g(j["thigh_l"] + (0.06, -0.02, -0.03), 0.07) + 0.9 * np.exp(-((z - 0.315) / 0.050) ** 2)
    wx = x + 0.018 * noise(x, y, z, 0.07, 1); wy = y + 0.018 * noise(x, y, z, 0.07, 2); wz = z + 0.022 * noise(x, y, z, 0.08, 3); n = ridge(noise(wx / 2.6, wy / 2.6, wz + 0.35 * wx, 0.034, 4), 0.55) ** 1.5; n2 = ridge(noise(wx / 2.0, wy / 2.0, wz - 0.45 * wx, 0.019, 5), 0.5) ** 1.5; hang = ridge(noise(wx, wy, wz / 3.2, 0.055, 6), 0.45) ** 1.5
    d = np.clip(bend, 0, 1) * (0.0068 * n + 0.0030 * n2) + 0.0022 * hang * (1 - np.clip(bend, 0, 1)) + 0.0008 * n2; f.d[i] -= (d * much * (z < j["neck_01"][2] - 0.01) * (z > 0.27)).astype(np.float32)


def suit(frame="Manny", build=None, h=0.002):
    s = dict(chest=1, waist=1, hips=1, arms=1, legs=1, breast=1, neck=1); s.update(build or {}); j = joints(frame); f = Field(LOW, HIGH, h, 0.05); figure(f, j, s); f.reach = 0.02; bare = f.d.copy(); folds(f, j); at, d, n = boot(f, j); glove(f, j, 0.93 if frame == "Quinn" else 1.0); sole(f, at); return f, bare, j
