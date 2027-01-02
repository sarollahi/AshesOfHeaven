"""Hair, lashes and eyes. Hair = many thin ribbons that grow from the scalp, fall with their own weight and lie on head, neck and shoulders.
hair.py <Name> (plain python) -> made/<Name>_hair.npz (v, n, t, uv), made/hair_color.png (strands with see-through gaps), made/<Name>_eye.npz, made/eye_color.png"""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, peek, person, heads, face, zlib, struct
from made import load, MADE, BUILD, eye_place
from sdf import curve, noise
STYLE = dict(Lucian=dict(count=1050, long=(0.25, 0.37), width=0.0092, points=27, part=0.004, back=0.45, wave=0.006, line=0.066, steps=20), Maya=dict(count=680, knot=(-0.198, 0, 0.030), width=0.0085, points=20, line=0.064, wave=0.003, steps=14),
             Sael=dict(count=900, long=(0.040, 0.062), width=0.0072, part=0.0, comb=(-1.0, 0.10, 0.10), lift=0.10, fall=0.22, wave=0.003, line=0.071, steps=8, lay=(0.0010, 0.0055)), Ivo=dict(count=950, long=(0.032, 0.058), width=0.0078, part=0.018, comb=(0.35, 0.75, 0.05), lift=0.45, fall=0.35, wave=0.014, line=0.063, steps=8, lay=(0.0012, 0.0120)),
             Survivor=dict(count=560, knot=(-0.192, 0, -0.004), width=0.0082, points=20, line=0.068, wave=0.004, steps=14), WalkerWoman=dict(count=600, knot=(-0.172, 0, -0.050), width=0.0085, points=20, line=0.063, wave=0.003, steps=14))


def scalp(name, F, n, rng, s):
    """Roots, spread evenly over the part of the head where hair grows."""
    e = rng.normal(size=(n * 30, 3)); e /= np.linalg.norm(e, axis=1, keepdims=True); e[:, 1] = np.abs(e[:, 1]) * rng.choice((-1, 1), len(e)); p = (face.MIDDLE + e * 0.10).astype(np.float32)
    for _ in range(12): p -= peek.normal(F, p, 0.003) * peek.sample(F, p)[:, None]
    x, y, z = p.T; ay = np.abs(y); line = s["line"] - 31 * np.maximum(ay - 0.030, 0) ** 2 - 0.35 * np.maximum(-0.050 - x, 0); ok = np.where(x > -0.075, z > line, (x < -0.082) & (z > -0.048 + 0.35 * np.maximum(-0.09 - x, 0)) & ((z > 0.018) | (x < -0.112))) & (np.abs(peek.sample(F, p)) < 0.001); p = p[ok]; rng.shuffle(p); keep = []
    grid = {}; r = 0.0062 * np.sqrt(620 / n)
    for q in p:
        c = tuple(np.floor(q / r).astype(int))
        if all(np.linalg.norm(q - o) > r for a in (-1, 0, 1) for b in (-1, 0, 1) for d in (-1, 0, 1) for o in grid.get((c[0] + a, c[1] + b, c[2] + d), ())): grid.setdefault(c, []).append(q); keep.append(q)
        if len(keep) >= n: break
    return np.array(keep)


def soft(L, times, hold):
    """Takes the kinks out of every lock; its root, and in a knot its end, stay where they are."""
    for _ in range(times): L[:, 1:-1] += 0.5 * ((L[:, :-2] + L[:, 2:]) / 2 - L[:, 1:-1]); L[:, -1] += 0 if hold else 0.25 * (2 * L[:, -2] - L[:, -3] - L[:, -1])
    return L


def finer(L, K):
    """The same curves with K points, rounded between the old ones."""
    n = L.shape[1]; u = np.linspace(0, n - 1, K); i = np.clip(u.astype(int), 0, n - 2); f = (u - i)[None, :, None]; at = lambda k: L[:, np.clip(k, 0, n - 1)]; a, b, c, d = at(i - 1), at(i), at(i + 1), at(i + 2)
    return 0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f ** 2 + (3 * b - a - 3 * c + d) * f ** 3)


def grow(name):
    s = STYLE[name]; rng = np.random.default_rng(11); H = load(name + "_head"); j = person.joints(BUILD[name][0]); O = eye_place(j); body = [load(name + "_" + k) for k in ("suit", "plates")]; root = scalp(name, H, s["count"], rng, s); m = len(root); K = s["steps"]; layer = rng.uniform(*s.get("lay", (0.0015, 0.0085)), m); cb = s.get("comb", (-s.get("back", 0), 0.60, -0.10)); F = s.get("fall", 1.0)
    def dist(p): d = peek.sample(H, p.astype(np.float32)); w = (p + O).astype(np.float32); return np.minimum(d, np.minimum(*[peek.sample(b, w) for b in body]) - 0.003)
    def push(p): g = np.stack([dist(p + a) - dist(p - a) for a in np.eye(3) * 0.003], 1); return g / (np.linalg.norm(g, axis=1, keepdims=True) + 1e-9)
    n0 = push(root); line = [root]; side = np.where(np.abs(root[:, 1] - s.get("part", 0)) < 1e-9, 1, np.sign(root[:, 1] - s.get("part", 0)))[:, None]
    if "knot" in s:                                                                   # combed back into a knot
        knot = np.array(s["knot"]); t = np.linspace(0, 1, K)[1:]
        for k, u in enumerate(t):
            p = root + (knot + rng.normal(0, 0.004, (m, 3)) * 0 - root) * u; c = face.MIDDLE + (0, 0, 0.02); r0, r1 = np.linalg.norm(root - c, axis=1), np.linalg.norm(knot - c); e = p - c; e /= np.linalg.norm(e, axis=1, keepdims=True); p = c + e * ((r0 * (1 - u) + r1 * u))[:, None]
            for _ in range(4): d = dist(p); p = p + push(p) * np.maximum(layer * min(1, u * 6) * 0.8 + 0.001 - d, 0)[:, None]; d = dist(p); p = p - push(p) * np.maximum(d - layer * 0.8 - 0.0015, 0)[:, None] * (u < 0.9)
            line.append(p)
    else:
        long = rng.uniform(*s["long"], m); step = (long / (K - 1))[:, None]; v = n0 * s.get("lift", 0.12) + np.concatenate((np.full((m, 1), cb[0]), side * cb[1], np.full((m, 1), cb[2])), 1); v -= n0 * (v * n0).sum(1, keepdims=True) * 0.85; v /= np.linalg.norm(v, axis=1, keepdims=True); phase = rng.uniform(0, 6.28, m); p = root.copy()
        for k in range(1, K):
            u = k / (K - 1); v = v * (1 - 0.28 * F) + np.array((-0.05, 0, -1.0)) * (0.20 + 0.55 * u) * F; gn = push(p); v -= gn * (np.maximum((v * gn).sum(1, keepdims=True), 0) * np.exp(-np.maximum(dist(p), 0) / 0.02)[:, None] + 0.10); q = p * 1.0; w = np.stack([noise(q[:, 0], q[:, 1], q[:, 2], 0.045, 70 + i) for i in range(3)], 1); v += w * 0.22 * (0.3 + u) + np.stack((np.cos(phase + 9 * u), np.sin(phase + 7 * u), 0 * u * phase), 1) * s["wave"] * 6; v /= np.linalg.norm(v, axis=1, keepdims=True); p = p + v * step
            for _ in range(5): d = dist(p); p = p + push(p) * np.maximum(layer * (1 + 0.8 * u) + 0.0015 - d, 0)[:, None]
            v = p - line[-1]; v /= np.linalg.norm(v, axis=1, keepdims=True) + 1e-9; p = line[-1] + v * step; line.append(p)
    L = soft(np.stack(line, 1), 7, "knot" in s)
    for _ in range(3):                                                                # smoothing pulls it into the head: out again, a little at a time
        q = L[:, 1:].reshape(-1, 3); q = q + push(q) * np.maximum(np.repeat(layer, L.shape[1] - 1) * 0.8 + 0.001 - dist(q), 0)[:, None]; L[:, 1:] = q.reshape(m, -1, 3); L = soft(L, 2, "knot" in s)
    K = s.get("points", K); L = finer(L, K); e = np.diff(L, axis=1); e /= np.linalg.norm(e, axis=2, keepdims=True) + 1e-9; bend = np.degrees(np.arccos(np.clip((e[:, 1:] * e[:, :-1]).sum(2), -1, 1))).max(1); wild = bend > 50
    if s.get("long", (0,))[0] > 0.2: wild |= (e[:, K // 2:, 2] > -0.35).mean(1) > 0.25                                                                # long hair hangs; what stands out sideways goes
    print("HAIR", name, "largest bend", np.percentile(bend, (50, 90, 100)).round(1), "left out", int(wild.sum()), flush=True); L, root, layer = L[~wild], root[~wild], layer[~wild]; m = len(L)
    T = np.gradient(L, axis=1); T /= np.linalg.norm(T, axis=2, keepdims=True) + 1e-9; flat = L.reshape(-1, 3); N_ = push(flat).reshape(L.shape); far = np.clip(dist(flat).reshape(L.shape[:2]) / 0.03, 0, 1)[..., None]; out = L - np.array((-0.085, 0, 0))[None, None]; out[..., 2] = 0; out /= np.linalg.norm(out, axis=2, keepdims=True) + 1e-9; N_ = N_ * (1 - far) + out * far
    B = np.cross(T, N_); B /= np.linalg.norm(B, axis=2, keepdims=True) + 1e-9; twist = rng.uniform(-0.45, 0.45, m)[:, None, None]; B = B * np.cos(twist) + N_ * np.sin(twist); u = np.linspace(0, 1, K); wide = s["width"] * rng.uniform(0.7, 1.25, m)[:, None] * np.interp(u, (0, 0.1, 0.7, 1), (0.30, 1, 0.95, 0.30) if "knot" not in s else (0.35, 1, 0.9, 0.5))[None]; bow = N_ * (wide * 0.16)[..., None]
    rows = np.stack((L - B * wide[..., None] / 2 - bow, L, L + B * wide[..., None] / 2 - bow), 2); normal = np.stack((N_ - B * 0.5, N_, N_ + B * 0.5), 2); normal /= np.linalg.norm(normal, axis=3, keepdims=True) + 1e-9; lock = rng.integers(0, 8, m); v = rows.reshape(-1, 3); idx = np.arange(len(v)).reshape(m, K, 3); tri, uv = [], []
    flip = rng.random(m) < 0.5; U = (lock[:, None] + np.where(flip[:, None], np.array((0.97, 0.5, 0.03))[None], np.array((0.03, 0.5, 0.97))[None])) / 8
    for k in range(K - 1):
        for c in (0, 1):
            a, b, d, e = idx[:, k, c], idx[:, k, c + 1], idx[:, k + 1, c + 1], idx[:, k + 1, c]; ua, ub = U[:, c], U[:, c + 1]; y0, y1 = np.full(m, 1 - u[k]), np.full(m, 1 - u[k + 1]); tri += [np.stack((a, d, b), 1), np.stack((a, e, d), 1)]; uv += [np.stack((np.stack((ua, y0), 1), np.stack((ub, y1), 1), np.stack((ub, y0), 1)), 1), np.stack((np.stack((ua, y0), 1), np.stack((ua, y1), 1), np.stack((ub, y1), 1)), 1)]
    t, uv = np.concatenate(tri).astype(np.int32), np.concatenate(uv).astype(np.float32); p = v[t]; turned = (np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]) * normal.reshape(-1, 3)[t[:, 0]]).sum(1) < 0; t[turned] = t[turned][:, ::-1]; uv[turned] = uv[turned][:, ::-1]
    if "knot" in s: kv, kn, kt, kuv = bun(np.array(s["knot"]), rng); t = np.concatenate((t, kt + len(v))); v = np.concatenate((v, kv)); normal = np.concatenate((normal.reshape(-1, 3), kn)); uv = np.concatenate((uv, kuv))
    np.savez(os.path.join(MADE, name + "_hair.npz"), v=v.astype(np.float32), n=normal.reshape(-1, 3).astype(np.float32), t=t, uv=uv); print("HAIR", name, m, "locks", len(t), "faces", flush=True)


def bun(c, rng, r=0.030, n=70, K=16):
    """Ribbons wound round a ball."""
    V_, N_, T_, U_ = [], [], [], []; base = 0
    for i in range(n):
        ax = rng.normal(size=3) * (0.6, 1, 0.6) + (1.2, 0, 0); ax /= np.linalg.norm(ax); a = np.cross(ax, (0, 0, 1)); a /= np.linalg.norm(a); b = np.cross(ax, a); w = np.linspace(0, np.pi * rng.uniform(1.0, 1.6), K) + rng.uniform(0, 6.28); lift = rng.uniform(-0.55, 0.55); R = r * rng.uniform(0.9, 1.06); d = (np.cos(w)[:, None] * a + np.sin(w)[:, None] * b) * np.sqrt(1 - lift ** 2) + ax * lift; wid = 0.0065
        for sd in (-1, 1): V_.append(c + d * R + ax * wid * sd); N_.append(d)
        q = np.arange(K - 1); A, B = base + q, base + K + q; T_ += [np.stack((A, B, B + 1), 1), np.stack((A, B + 1, A + 1), 1)]; y = 1 - np.linspace(0, 1, K); k = rng.integers(0, 8); u0, u1 = np.full(K - 1, (k + 0.03) / 8), np.full(K - 1, (k + 0.97) / 8); U_ += [np.stack((np.stack((u0, y[:-1]), 1), np.stack((u1, y[:-1]), 1), np.stack((u1, y[1:]), 1)), 1), np.stack((np.stack((u0, y[:-1]), 1), np.stack((u1, y[1:]), 1), np.stack((u0, y[1:]), 1)), 1)]; base += 2 * K
    v, nn, t, uv = np.concatenate(V_), np.concatenate(N_), np.concatenate(T_), np.concatenate(U_); p = v[t]; f = (np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]) * nn[t[:, 0]]).sum(1) < 0; t[f] = t[f][:, ::-1]; uv[f] = uv[f][:, ::-1]; return v, nn, t, uv


def rgba(path, a):
    a = (np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8); h, w = a.shape[:2]; c = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d)); open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + c(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) + c(b"IDAT", zlib.compress(b"".join(b"\0" + a[i].tobytes() for i in range(h)), 6)) + c(b"IEND", b""))


def strands(S=2048):
    """Eight locks side by side: grey strands (the colour comes from the person), thin and torn towards the ends."""
    rng = np.random.default_rng(5); im = np.zeros((S, S, 4), np.float32); im[..., :3] = 0.45; y = np.linspace(0, 1, S); w = S // 8
    for lock in range(8):
        for i in range(150):
            x0 = rng.beta(1.6, 1.6); drift = rng.normal(0, 0.06); wave = rng.uniform(0, 0.035) * np.sin(y * rng.uniform(3, 11) + rng.uniform(0, 6)); x = (np.clip(x0 + (0.5 - x0) * 0.35 * y ** 2 + drift * y + wave, 0.02, 0.98) * (w - 4) + 2 + lock * w); end = rng.uniform(0.70, 1.0) if rng.random() < 0.6 else 1.0; r = rng.uniform(0.9, 2.0); tone = np.clip(rng.normal(0.52, 0.20), 0.12, 1)
            for o in range(-2, 3): k = np.round(x).astype(int) + o; a = np.clip(1.3 - np.abs(k - x) / r, 0, 1) * np.clip((end - y) / 0.06, 0, 1); ok = (k >= lock * w) & (k < (lock + 1) * w); r_ = np.nonzero(ok)[0]; p = im[r_, k[ok]]; al = a[ok][:, None]; p[:, :3] = p[:, :3] * (1 - al) + tone * al; p[:, 3] = np.maximum(p[:, 3], al[:, 0]); im[r_, k[ok]] = p
    rgba(os.path.join(MADE, "hair_color.png"), im)


def eye(S=1024):
    """The picture of an eye seen from the front: threads of the iris, a dark ring, veins towards the corners. And its ball, with the bulge before the iris."""
    g = (np.mgrid[0:S, 0:S][::-1] + 0.5) / S * 2 - 1; u, v = g; d = np.hypot(u, v); a = np.arctan2(v, u); R = 0.0060 / 0.0121 * 1.0; t = d / R; q = lambda s, seed, k=1.0: noise(np.cos(a) * 3 + 9, np.sin(a) * 3 + 9, t * k, s, seed); thread = 0.5 * q(0.10, 1, 0.5) + 0.35 * q(0.045, 2, 0.35) + 0.2 * q(0.25, 3); st = lambda a_, b_, x: (lambda w: w * w * (3 - 2 * w))(np.clip((x - a_) / (b_ - a_), 0, 1))
    for who, inner, outer in (("brown", (0.190, 0.085, 0.030), (0.060, 0.026, 0.011)), ("ice", (0.34, 0.42, 0.46), (0.085, 0.130, 0.170))):
        mixv = st(0.35, 0.95, t)[..., None]; iris = np.array(inner) * (1 - mixv) + np.array(outer) * mixv; iris = iris * (1 + 0.85 * thread)[..., None]; iris = iris * (1 - 0.80 * st(0.80, 1.0, t))[..., None]; iris = iris * st(0.30, 0.37, t + 0.012 * q(0.3, 4))[..., None]; white = np.array((0.60, 0.545, 0.50)) * (1 - 0.30 * st(1.3, 2.0, t))[..., None]; vein = np.clip(1 - np.abs(noise(u + 0.10 * noise(u, v, v, 0.15, 6), v, v, 0.17, 7)) / 0.045, 0, 1) * st(1.15, 1.8, t); white = white * (1 - 0.55 * vein[..., None] * np.array((0.15, 0.85, 0.85))); k = st(0.965, 1.035, t)[..., None]; c = np.clip(iris * (1 - k) + white * k, 0.001, 1); peek.png(os.path.join(MADE, f"eye_{who}.png"), np.where(c < 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)[::-1])
    n, m = 40, 48; V_, U_ = [(heads.REAL + 0.00062, 0, 0)], [(0.5, 0.5)]
    for i in range(1, n + 1):
        b = np.pi * 0.62 * (i / n) ** 1.15; r = heads.REAL; s_ = r * np.sin(b); rad = r + 0.00062 * np.exp(-(s_ / 0.0052) ** 4) * (b < 1.3)
        for k in range(m): w = 2 * np.pi * k / m; V_.append((rad * np.cos(b), rad * np.sin(b) * np.cos(w), rad * np.sin(b) * np.sin(w))); e = min(s_ / r if b < np.pi / 2 else 1.0, 1.0) * 0.5; U_.append((0.5 + e * np.cos(w), 0.5 + e * np.sin(w)))
    V_, U_ = np.array(V_), np.array(U_); T_ = [(0, 1 + k, 1 + (k + 1) % m) for k in range(m)]
    for i in range(n - 1):
        for k in range(m): a_, b_, c_, d_ = 1 + i * m + k, 1 + i * m + (k + 1) % m, 1 + (i + 1) * m + (k + 1) % m, 1 + (i + 1) * m + k; T_ += [(a_, d_, c_), (a_, c_, b_)]
    T_ = np.array(T_, np.int32); np.savez(os.path.join(MADE, "eye.npz"), v=V_.astype(np.float32), t=T_, uv=U_[T_].astype(np.float32))


def lashes(name):
    """Single hairs along the rims, as thin three-sided spikes."""
    m = dict(face.CALM, **heads.WHO[name]); at = heads.places(m)["eye"]; rng = np.random.default_rng(3); V_, T_ = [], []; E = face.EYE + at; R = heads.REAL + 0.0013
    for upper, n, long in ((1, 95, 0.0082 if name in ("Maya", "WalkerWoman") else 0.0060 if name == "Survivor" else 0.0066), (0, 55, 0.0040)):
        for a in np.linspace(-50, 62, n) + rng.normal(0, 0.5, n):
            up, lo = heads.rims(np.array(a), m); h = float(up if upper else lo); q = np.sqrt(max(1 - (h / R) ** 2, 0)) * R; r = np.radians(a); p = E + (q * np.cos(r), q * np.sin(r), h); o = np.array((np.cos(r), np.sin(r) + 0.25 * (a / 60), 0)); g = long * rng.uniform(0.65, 1.1) * (0.75 + 0.35 * (a + 50) / 112); s = 1 if upper else -1; c = [p, p + o * g * 0.5 + (0, 0, -0.05 * g * s), p + o * g * 0.85 + (0, 0, 0.42 * g * s)]; w = np.array((-o[1], o[0], 0)) * 0.000055; base = len(V_)
            for k, x in enumerate(c[:2]): V_ += [x - w, x + w]
            V_.append(c[2]); T_ += [(base, base + 1, base + 3), (base, base + 3, base + 2), (base + 2, base + 3, base + 4)]
    v, t = np.array(V_), np.array(T_, np.int32); np.savez(os.path.join(MADE, name + "_lashes.npz"), v=np.concatenate((v, v * (1, -1, 1))).astype(np.float32), t=np.concatenate((t, t[:, ::-1] + len(v))))


if __name__ == "__main__":
    t = time.time(); name = sys.argv[1]; name in STYLE and grow(name); lashes(name)
    if not os.path.exists(os.path.join(MADE, "eye.npz")) or "all" in sys.argv: eye(); strands()
    print("HAIR done", round(time.time() - t, 1), "s", flush=True)
