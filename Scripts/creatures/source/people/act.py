"""What a face can do. All in the head's own place (face.py), metres. The head is sculpted with its lips a little apart; closed() lays them together."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, face, heads
from skin import step
MOVES = ("Blink", "Wide", "BrowsDown", "BrowsWorry", "JawOpen", "Smile", "Frown", "Press", "Round", "LookSide", "LookUp"); HALF = 0.0011; HINGE = np.array((-0.082, 0, -0.024))


class Lips:
    def __init__(s, m): a = m["at"]["mouth"]; w = m.get("mouth", 1.0); s.w = w; s.y = np.array((0, 0.0055, 0.0160 * w, 0.0255 * w)); s.zs = a[2] - 0.0655 + np.array((0.0002, -0.0010, -0.0004, -0.0010)); s.xs = a[0] + np.array((0.0052, 0.0046, 0.0004, -0.0062)); s.end = 0.0238 * w; s.mid = np.array((a[0] - 0.0310, 0, a[2] - 0.0668)); s.r = np.array((0.0285, 0.0310, 0.0165)); s.teeth = np.array((a[0] - 0.0048, 0, a[2] - 0.0672))
    def z(s, y): return np.interp(np.abs(y), s.y, s.zs)
    def x(s, y): return np.interp(np.abs(y), s.y, s.xs)
    def half(s, y): return HALF * np.sqrt(np.clip(1 - (np.abs(y) / s.end) ** 2, 0.04, 1))

    def open(s, f):
        """Cuts the lips apart and hollows the mouth behind them."""
        b = f.box(s.mid - (0.034, 0.036, 0.021), s.mid + (0.054, 0.036, 0.021)); x, y, z = f.at(b); slit = np.maximum(np.maximum(np.abs(z - s.z(y)) - s.half(y), np.abs(y) - s.end), s.mid[0] - x); r = s.r; q = np.sqrt(((x - s.mid[0]) / r[0]) ** 2 + (y / r[1]) ** 2 + ((z - s.mid[2]) / r[2]) ** 2); bag = (q - 1) * 0.0165
        d = np.minimum(slit, bag); k = 0.0009; h = f.d[b]; w = np.maximum(k - np.abs(h + d), 0) / k; f.d[b] = np.maximum(h, -d) + w * w * k * 0.25

    def bag(s, l): return np.sqrt((((l - s.mid) / s.r) ** 2).sum(1))
    def inside(s, l): return np.maximum(step(1.16, 1.08, s.bag(l)) * (l[:, 0] < s.x(l[:, 1]) - 0.0025 - 0.0075 * step(0.62, 0.90, np.abs(l[:, 1]) / s.end)), step(0.0030, 0.0050, s.x(l[:, 1]) - l[:, 0] - 0.006 * step(0.62, 0.90, np.abs(l[:, 1]) / s.end)) * (np.abs(l[:, 1]) < s.end - 0.0010) * (np.abs(l[:, 2] - s.z(l[:, 1])) < 0.0016))


class Actor:
    def __init__(s, name): s.m = dict(face.CALM, **heads.WHO[name]); s.m["at"] = heads.places(s.m); s.lips = Lips(s.m); s.eye = face.EYE + s.m["at"]["eye"]

    def closed(s, l):
        """The rest: lips laid together."""
        L = s.lips; d = l[:, 2] - L.z(l[:, 1]); near = np.exp(-(np.maximum(np.abs(d) - L.half(l[:, 1]), 0) / 0.0055) ** 2) * step(-0.016, -0.006, l[:, 0] - L.x(l[:, 1])) * step(L.end + 0.0035, L.end - 0.0015, np.abs(l[:, 1])); o = l.copy(); o[:, 2] -= np.sign(d) * (L.half(l[:, 1]) - 0.00006) * near; return o

    def jaw(s, l):
        """How much each place goes with the lower jaw (0..1)."""
        L = s.lips; y, z, x = np.abs(l[:, 1]), l[:, 2], l[:, 0]; side = y - L.end * 0.96 + 0.6 * np.maximum(L.xs[3] - 0.006 - x, 0) * (y > 0.012); drop = L.z(y) - z; a = np.degrees(np.arctan2(drop, side)); w = step(-95, 95, a); w = np.where(side < -0.002, (drop > 0).astype(float), w)
        out = w * step(-0.018, -0.040, z + 0.10 * np.maximum(-0.045 - x, 0)) * step(-0.100, -0.072, x) * step(-0.165, -0.122, z + 0.35 * np.minimum(x + 0.035, 0)); hole = L.inside(l) > 0.5; return np.where(hole, np.where(x > L.mid[0] + 0.012, (drop > 0).astype(float), step(-0.004, 0.004, drop)) * step(L.mid[0] - 0.027, L.mid[0] - 0.006, x), out)

    def turn_jaw(s, p, w, degrees): a = np.radians(degrees) * w; q = p - HINGE; c, n = np.cos(a), np.sin(a); return np.stack((HINGE[0] + q[:, 0] * c + q[:, 2] * n + 0.0035 * w, p[:, 1], HINGE[2] - q[:, 0] * n + q[:, 2] * c), 1)

    def lid(s, l, close, up_by=0.0, lash=False):
        """Brings the upper lid down over the eye (close 0..1), or lifts it; the lower one comes up a little."""
        E = s.eye; side = np.where(l[:, 1] < 0, -1, 1); q = l * np.stack((side * 0 + 1, side, side * 0 + 1), 1) - E; a = np.arctan2(q[:, 1], np.maximum(q[:, 0], 1e-6)); deg = np.degrees(a); up, lo = heads.rims(deg, s.m); r = np.linalg.norm(q, axis=1); z = q[:, 2]; meet = lo + 0.0006 * close; fold = 0.0108; near = step(0.0060, 0.0030, r - heads.REAL - 0.0005 - (0.011 if lash else 0)) * step(78, 64, np.abs(deg)) * (q[:, 0] > 0)
        new = np.where(up + 0.9 * (meet - up) * close + up_by > 0, up + (meet - up) * close + up_by, up + (meet - up) * close + up_by); upper = z > (up + lo) / 2; u = np.clip((z - up) / (fold - up), 0, 1); dz = np.where(upper, (new - up) * (1 - u) ** 1.0, np.where(z < lo, 0.0006 * close * np.exp((z - lo) / 0.004), 0.0006 * close)); behind = upper & (z < up); dz = np.where(behind, new - up, dz)
        if lash: dz = np.where(upper, new - up - 1.35 * close * np.maximum(r - heads.REAL - 0.0013, 0), 0.0006 * close)
        z2 = z + dz; rho = np.sqrt(np.maximum(r ** 2 - z2 ** 2, 1e-9)) + np.where(upper & ~behind, 0.00045 * close * (1 - u), 0); flat = np.maximum(np.hypot(q[:, 0], q[:, 1]), 1e-9); new_q = np.stack((q[:, 0] / flat * rho, q[:, 1] / flat * rho, z2), 1); o = q + (new_q - q) * near[:, None] + E; return o * np.stack((side * 0 + 1, side, side * 0 + 1), 1)

    def push(s, l, p, *by):
        """Moves skin near a place; both sides alike: (centre, reach, shift)."""
        side = np.where(l[:, 1] < 0, -1.0, 1.0); q = np.stack((l[:, 0], np.abs(l[:, 1]), l[:, 2]), 1); d = np.zeros_like(p)
        for c, r, b in by: r = np.broadcast_to(r, 3); d += np.exp(-(((q - np.array(c)) / r) ** 2).sum(1))[:, None] * np.array(b)
        mid = step(0, 0.004, np.abs(l[:, 1])); d[:, 1] *= side * mid; return p + d

    def skin(s, move, l, p):
        """l: as sculpted (lips apart), p: at rest -> where the skin goes."""
        L = s.lips; E = s.eye; cy, cz, cx = L.end, L.zs[3], L.xs[3]; up = step(-0.0004, 0.0004, l[:, 2] - L.z(l[:, 1]))[:, None]; lipsonly = (np.exp(-((l[:, 2] - L.z(l[:, 1])) / 0.0085) ** 2) * step(L.end + 0.004, L.end - 0.004, np.abs(l[:, 1])) * step(-0.018, -0.008, l[:, 0] - L.x(l[:, 1])))[:, None]; brow = (E[0] - 0.002, 0.0, E[2] + 0.019)
        if move == "Blink": return p + s.push(l, s.lid(l, 1.0), ((E[0], E[1], E[2] + 0.019), (0.02, 0.016, 0.007), (0, 0, -0.0012))) - l
        if move == "Wide": return p + s.push(l, s.lid(l, 0.0, 0.0019), ((brow[0], 0.030, brow[2]), (0.03, 0.024, 0.012), (0, 0, 0.0052)), ((brow[0], 0.022, brow[2] + 0.022), (0.03, 0.032, 0.014), (0.0005, 0, 0.0030))) - l
        if move == "BrowsDown": return s.push(l, p, ((brow[0], 0.016, brow[2] - 0.001), (0.03, 0.012, 0.011), (0.0016, -0.0026, -0.0050)), ((brow[0], 0.034, brow[2]), (0.03, 0.014, 0.010), (0.0006, -0.0010, -0.0030)), ((E[0], E[1], E[2] + 0.0110), (0.02, 0.016, 0.0045), (0, 0, -0.0014)))
        if move == "BrowsWorry": return s.push(l, p, ((brow[0], 0.014, brow[2] + 0.001), (0.03, 0.010, 0.012), (0.0006, -0.0016, 0.0064)), ((brow[0], 0.042, brow[2] - 0.002), (0.03, 0.013, 0.010), (0, 0, -0.0024)), ((E[0], E[1] - 0.007, E[2] + 0.012), (0.02, 0.009, 0.006), (0, 0, 0.0018)))
        if move == "JawOpen": return s.turn_jaw(p, s.jaw(l), 15.5) + (p - l) * 0
        if move == "Smile": return s.push(l, p, ((cx, cy, cz), (0.022, 0.013, 0.013), (-0.0036, 0.0068, 0.0052)), ((E[0] - 0.006, 0.037, -0.036), (0.022, 0.016, 0.013), (0.0034, 0.0012, 0.0040)), ((E[0], E[1], -0.0130), (0.02, 0.018, 0.0050), (0.0006, 0, 0.0018)), ((cx + 0.008, 0.008, cz), (0.016, 0.010, 0.008), (-0.0016, 0.0012, 0.0005)))
        if move == "Frown": return s.push(l, p, ((cx, cy, cz), (0.020, 0.011, 0.011), (-0.0010, 0.0014, -0.0064)), ((cx + 0.004, 0.012, cz - 0.016), (0.02, 0.014, 0.009), (0.0006, 0, 0.0022)), ((cx + 0.010, 0.0, cz - 0.006), (0.016, 0.012, 0.006), (0.0008, 0, 0.0012)))
        if move == "Press": o = p.copy(); d = l[:, 2] - L.z(l[:, 1]); o[:, 2] -= d * 0.34 * lipsonly[:, 0]; o[:, 0] -= 0.0030 * lipsonly[:, 0]; return s.push(l, o, ((cx, cy, cz), 0.011, (-0.0014, 0.0014, -0.0004)))
        if move == "Round":
            o = s.push(l, p, ((cx, cy, cz), (0.020, 0.012, 0.014), (0.0052, -0.0088, 0)), ((cx + 0.010, 0.006, cz), (0.016, 0.014, 0.011), (0.0058, -0.0008, 0))); gap = np.sqrt(np.clip(1 - (np.abs(l[:, 1]) / (L.end * 0.85)) ** 2, 0, 1)) * lipsonly[:, 0]; o[:, 2] += np.where(up[:, 0] > 0.5, 0.0026, -0.0044) * gap; return o
        return p

    def part(s, kind, move, l):
        """Things that are not skin: eye (l in the head's place), lashes, teeth (lower), tongue."""
        if kind == "lash" and move in ("Blink", "Wide"): return s.lid(l, 1.0 if move == "Blink" else 0.0, 0 if move == "Blink" else 0.0019, True)
        if kind in ("lower", "tongue") and move == "JawOpen": return s.turn_jaw(l, np.full(len(l), 1.0 if kind == "lower" else 0.86), 15.5)
        if kind == "eye" and move in ("LookSide", "LookUp"):
            E = s.eye * np.where(l[:, 1:2] < 0, (1, -1, 1), (1, 1, 1)); q = l - E; c, n = np.cos(np.radians(20)), np.sin(np.radians(20)); return E + (np.stack((q[:, 0] * c + q[:, 1] * n, -q[:, 0] * n + q[:, 1] * c, q[:, 2]), 1) if move == "LookSide" else np.stack((q[:, 0] * c - q[:, 2] * n, q[:, 1], q[:, 0] * n + q[:, 2] * c), 1))
        return l
