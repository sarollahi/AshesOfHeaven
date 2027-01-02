"""Works out the fields at full fineness: fields.py flesh|plates|head|teeth [fineness factor]. Kept in hound/made."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, body, mask, place, peek
from sdf import Field
from multiprocessing import Pool
MADE = os.path.join(HERE, "made"); os.makedirs(MADE, exist_ok=True)


def keep(name, f): np.save(os.path.join(MADE, name + ".npy"), np.clip(f.d, -0.06, 0.06).astype(np.float32)); np.savez(os.path.join(MADE, name + "_at.npz"), low=f.low, n=f.n, h=f.h, reach=f.reach)


def load(name):
    a = np.load(os.path.join(MADE, name + "_at.npz")); f = Field.__new__(Field); f.low, f.n, f.h, f.reach = a["low"], a["n"], float(a["h"]), float(a["reach"]); f.d = np.load(os.path.join(MADE, name + ".npy"), mmap_mode="r")
    f.axes = [(f.low[i] + np.arange(f.n[i]) * f.h).astype(np.float32) for i in range(3)]; return f


def head(c):
    """The head in its place, grown together with the neck."""
    m = mask.skin(0.00085 * c); w = Field((place.CUT - 0.012, 0, 0.625), (0.745, 0.130, 0.975), 0.00095 * c, 0.01)
    f = load("flesh")
    global JOIN; JOIN = m, f, w
    with Pool(3) as pool:
        for a, d in pool.imap_unordered(grow, np.array_split(np.arange(w.n[0]), 24)): w.d[a[0]:a[-1] + 1] = d
    return w


def grow(a):
    m, f, w = JOIN; s = (slice(a[0], a[-1] + 1), slice(None), slice(None)); x, y, z = w.at(s); g = np.stack(np.broadcast_arrays(x, y, z), -1).reshape(-1, 3); shape = w.d[s].shape
    q = place.local(g).astype(np.float32); d = peek.sample(m, q); out = ~(((q > m.low) & (q < m.low + (m.n - 1) * m.h)) | np.array((False, True, False))).all(1); d[out] = 0.05; have = (d * place.SIZE).reshape(shape)
    e = peek.sample(f, g).reshape(shape); e = np.where((x > 0.53) | (e > 0.029), 0.05, e); k = 0.016; t = np.maximum(k - np.abs(have - e), 0) / k; return a, np.minimum(have, e) - t * t * k * 0.25


if __name__ == "__main__":
    t = time.time(); name = sys.argv[1]; c = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
    keep(name, dict(flesh=lambda: body.flesh(0.0022 * c), plates=lambda: body.plates(0.0020 * c), head=lambda: head(c), teeth=lambda: mask.teeth(0.00075 * c))[name]()); print(name, round(time.time() - t, 1), "s", flush=True)
