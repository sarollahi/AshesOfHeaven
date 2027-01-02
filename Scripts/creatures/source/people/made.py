"""Keeps and brings back a person's fine shapes: made.py <Name> <suit|head> (plain python)."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, person, heads, armour, face
from sdf import Field, curve, profile
MADE = os.path.join(HERE, "made"); os.makedirs(MADE, exist_ok=True)
BUILD = dict(Lucian=("Manny", dict(chest=1.03, arms=1.04, neck=1.05), True), Maya=("Quinn", dict(chest=0.90, waist=0.84, hips=0.98, arms=0.82, legs=0.90, breast=1.25, neck=0.80), True))
import clothes
BUILD.update({k: (*v, False) for k, v in clothes.BUILD.items()}); WOMEN = ("Maya", "Survivor", "WalkerWoman")
def eye_place(j): return np.array((j["head"][0] + 0.090, 0, j["head"][2] + 0.064))                       # face.py's zero in the game's body


def keep(name, f): np.save(os.path.join(MADE, name + ".npy"), np.clip(f.d, -0.06, 0.06).astype(np.float32)); np.savez(os.path.join(MADE, name + "_at.npz"), low=f.low, n=f.n, h=f.h, reach=f.reach)
def load(name):
    a = np.load(os.path.join(MADE, name + "_at.npz")); f = Field.__new__(Field); f.low, f.n, f.h, f.reach = a["low"], a["n"], float(a["h"]), float(a["reach"]); f.d = np.load(os.path.join(MADE, name + ".npy"), mmap_mode="r"); f.axes = [(f.low[i] + np.arange(f.n[i]) * f.h).astype(np.float32) for i in range(3)]; return f


def head(name, h=0.0008):
    """The head with its neck, down into the collar."""
    fr, b, _ = BUILD[name]; j = person.joints(fr); O = eye_place(j); f, m = heads.head(name, h, True); low = np.array((-0.200, 0, -0.245)); g = Field(low, (0.034, 0.120, 0.126), h, 0.018); k = f.n[2]; s = tuple(slice(int(round((f.low[i] - g.low[i]) / h)), int(round((f.low[i] - g.low[i]) / h)) + f.n[i]) for i in range(3)); z0 = s[2].start; s = (slice(s[0].start, min(s[0].stop, g.n[0])), slice(0, min(f.n[1], g.n[1])), slice(z0, min(z0 + k, g.n[2]))); g.d[s] = f.d[: s[0].stop - s[0].start, : s[1].stop, : s[2].stop - z0]
    n = b.get("neck", 1); a, c = j["neck_01"] - O, j["head"] - O; x, y, z = g.at((slice(None),) * 3); cut = np.broadcast_to(-0.1235 - 0.34 * np.maximum(x, -0.100) + 0.10 * np.maximum(-0.100 - x, 0) - z, g.d.shape); g.d[np.broadcast_to(z < -0.139, g.d.shape)] = 1.0; kk = 0.016; w = np.maximum(kk - np.abs(g.d - cut), 0) / kk; g.d = (np.maximum(g.d, cut) + w * w * kk * 0.25).astype(np.float32); g.reach = 0.03
    # the neck: a column, two muscles from ear to breastbone, the voice box, and the soft floor under the jaw
    line = curve((a + (-0.030, 0, -0.06), a + (-0.008, 0, 0.0), c + (-0.010, 0, -0.008), c + (-0.006, 0, 0.040)), 44); wide = profile((0.064 * n, 0.0545 * n, 0.0505 * n, 0.047 * n), 44); g.tube(line, wide, 0.026)
    def on(zz, turn, out): u = np.radians(turn); return np.array((np.interp(zz, line[:, 2], line[:, 0]) + (np.interp(zz, line[:, 2], wide) + out) * np.cos(u), (np.interp(zz, line[:, 2], wide) + out) * np.sin(u), zz))
    low = a[2] + 0.004; she = name in WOMEN; g.tube(curve(((-0.108, 0.053 if she else 0.060, -0.050), on(-0.110, 62, -0.0055), on((low - 0.110) / 2, 38, -0.0045), on(low, 14, -0.0035)), 18), profile((0.0055 if she else 0.0070, 0.0078 * n if she else 0.0085 * n, 0.0066, 0.0050), 18), 0.022)
    g.reach = 0.075; g.egg((-0.056, 0, -0.106), (0.034, 0.028, 0.013), 0.026); g.reach = 0.03                 # a flat egg blends far: a small box would leave a step
    if name not in WOMEN: g.egg(on(-0.156, 0, -0.0065), (0.0100, 0.0080, 0.0130), 0.012)
    k0 = int(round((-0.116 - g.low[2]) / h)); r = 5; d = g.d[:, :, :k0 + 2 * r + 2]                           # the neck is built from short pieces; this takes away the rings between them
    for _ in range(2): c = np.cumsum(np.pad(d, ((0, 0), (0, 0), (r + 1, r)), mode="edge"), 2, dtype=np.float64); d = ((c[:, :, 2 * r + 1:] - c[:, :, :-2 * r - 1]) / (2 * r + 1)).astype(np.float32)
    w = np.clip((k0 - np.arange(d.shape[2])) / (0.012 / h), 0, 1).astype(np.float32); g.d[:, :, :d.shape[2]] = g.d[:, :, :d.shape[2]] * (1 - w) + d * w
    g.reach = 0.018; return g


if __name__ == "__main__":
    t = time.time(); name, what = sys.argv[1:3]; fr, b, armed = BUILD[name]
    if what == "head": keep(name + "_head", head(name))
    elif not armed: u, c, _, _, marks = clothes.dress(name, 0.0022); keep(name + "_suit", u); keep(name + "_plates", c); np.savez(os.path.join(MADE, name + "_marks.npz"), **marks)
    else:
        f, bare, j = person.suit(fr, b, 0.0020); what == "plates" or keep(name + "_suit", f); c = Field(person.LOW, person.HIGH, 0.0020, 0.006); armour.soldier(c, bare, j, quinn=fr == "Quinn"); keep(name + "_plates", c)
    print("MADE", name, what, round(time.time() - t, 1), "s", flush=True)
