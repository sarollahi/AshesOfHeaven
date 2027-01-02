"""Shapes as distance fields: bones, muscles and tendons melt into one another, as they do in a body.
Only the left half (y > 0) is worked out; the right half is its mirror."""
import numpy as np
BIG = 1.0


def curve(points, n):
    """A smooth line through the points, n points long."""
    p = np.asarray(points, float)
    if len(p) == 2: return p[0] + (p[1] - p[0]) * np.linspace(0, 1, n)[:, None]
    q = np.vstack((2 * p[0] - p[1], p, 2 * p[-1] - p[-2]))
    length = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))))
    out = []
    for s in np.linspace(0, length[-1], n):
        i = min(np.searchsorted(length, s, "right") - 1, len(p) - 2)
        t = (s - length[i]) / max(length[i + 1] - length[i], 1e-9)
        a, b, c, d = q[i], q[i + 1], q[i + 2], q[i + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.array(out)


def profile(values, n):
    v = np.asarray(values, float)
    return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(v)), v)


def noise(x, y, z, size, seed=0):
    """Smooth random numbers between -1 and 1."""
    r = np.random.default_rng(seed).uniform(-1, 1, 4096).astype(np.float32)
    out = 0
    px, py, pz = x / size + 100, y / size + 100, z / size + 100
    ix, iy, iz = np.floor(px).astype(np.int32), np.floor(py).astype(np.int32), np.floor(pz).astype(np.int32)
    fx, fy, fz = px - ix, py - iy, pz - iz
    sx, sy, sz = (f * f * (3 - 2 * f) for f in (fx, fy, fz))
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                h = ((ix + dx) * 73856093 ^ (iy + dy) * 19349663 ^ (iz + dz) * 83492791) & 4095
                out = out + r[h] * (sx if dx else 1 - sx) * (sy if dy else 1 - sy) * (sz if dz else 1 - sz)
    return out


class Field:
    def __init__(self, low, high, h, reach=0.02):
        self.h = h
        self.reach = reach      # shapes are worked out this far beyond their skin: at least the largest k used later
        self.low = np.array([low[0], -4 * h, low[2]])
        self.n = np.ceil((np.array(high) - self.low) / h).astype(int) + 1
        self.d = np.full(self.n, BIG, np.float32)
        self.axes = [(self.low[i] + np.arange(self.n[i]) * h).astype(np.float32) for i in range(3)]

    def box(self, low, high):
        a = np.clip(np.floor((np.asarray(low) - self.low) / self.h).astype(int), 0, self.n)
        b = np.clip(np.ceil((np.asarray(high) - self.low) / self.h).astype(int) + 1, 0, self.n)
        return tuple(slice(i, max(i, j)) for i, j in zip(a, b))

    def at(self, s):
        return (self.axes[0][s[0]][:, None, None], self.axes[1][s[1]][None, :, None], self.axes[2][s[2]][None, None, :])

    def join(self, s, d, k):
        have = self.d[s]
        if k > 0:
            m = np.maximum(k - np.abs(have - d), 0) / k
            self.d[s] = np.minimum(have, d) - m * m * k * 0.25
        else: self.d[s] = np.minimum(have, d)

    def carve(self, s, d, k):
        """Takes the shape d away."""
        have = self.d[s]; d = -d
        m = np.maximum(k - np.abs(have - d), 0) / k if k > 0 else 0
        self.d[s] = np.maximum(have, d) + (m * m * k * 0.25 if k > 0 else 0)

    def tube_of(self, pts, radii, margin, flat=None):
        pts, radii = np.asarray(pts, float), np.asarray(radii, float)
        s = self.box(pts.min(0) - radii.max() - margin, pts.max(0) + radii.max() + margin)
        if any(i.stop <= i.start for i in s): return None, None
        x, y, z = self.at(s)
        out = np.full([i.stop - i.start for i in s], BIG, np.float32)
        for a, b, ra, rb in zip(pts, pts[1:], radii, radii[1:]):
            r = max(ra, rb) + margin
            t = self.box(np.minimum(a, b) - r, np.maximum(a, b) + r)
            u = tuple(slice(max(i.start, j.start) - j.start, min(i.stop, j.stop) - j.start) for i, j in zip(t, s))
            if any(i.stop <= i.start for i in u): continue
            X, Y, Z = x[u[0]] - np.float32(a[0]), y[:, u[1]] - np.float32(a[1]), z[:, :, u[2]] - np.float32(a[2])
            c = (b - a).astype(np.float32); cc = float(c @ c) + 1e-12
            w = np.clip((X * c[0] + Y * c[1] + Z * c[2]) / cc, 0, 1)
            X, Y, Z = X - w * c[0], Y - w * c[1], Z - w * c[2]
            q = X * X + Y * Y + Z * Z
            if flat is not None:
                n, f = np.asarray(flat[0], np.float32), flat[1]
                o = X * n[0] + Y * n[1] + Z * n[2]; q = q + (f * f - 1) * o * o
            e = np.sqrt(q) - (ra + (rb - ra) * w)
            out[u] = np.minimum(out[u], e)
        return s, out

    def tube(self, pts, radii, k=0.01, flat=None, mirror=True, carve=False):
        """A line with a thickness. Near the middle its mirror image is added as well."""
        pts = np.asarray(pts, float); radii = np.broadcast_to(np.asarray(radii, float), len(pts))
        for side in ((1, -1) if mirror and pts[:, 1].min() - radii.max() - k < 0 else (1,)):
            p = pts * (1, side, 1)
            f = None if flat is None else (np.asarray(flat[0], float) * (1, side, 1), flat[1])
            s, d = self.tube_of(p, radii, max(k, self.reach) + 2 * self.h, f)
            if s is not None: (self.carve if carve else self.join)(s, d, k)

    def egg(self, middle, size, k=0.02, carve=False):
        middle, size = np.asarray(middle, float), np.asarray(size, float)
        e = max(k, self.reach) + 2 * self.h; s = self.box(middle - size - e, middle + size + e); x, y, z = self.at(s)
        q = np.sqrt(((x - middle[0]) / size[0]) ** 2 + ((y - middle[1]) / size[1]) ** 2 + ((z - middle[2]) / size[2]) ** 2)
        g = np.sqrt(((x - middle[0]) / size[0] ** 2) ** 2 + ((y - middle[1]) / size[1] ** 2) ** 2 + ((z - middle[2]) / size[2] ** 2) ** 2) + 1e-6
        (self.carve if carve else self.join)(s, (q * (q - 1) / g).astype(np.float32), k)

    def bundle(self, path, R, r, n, k=0.006, twist=0.6, seed=0, steps=12, spread=(0, 1), squash=None):
        """A muscle: n strands around a line, thin at both ends, thick in between."""
        rng = np.random.default_rng(seed)
        line = curve(path, steps); R, r = profile(R, steps), profile(r, steps)
        t = np.gradient(line, axis=0); t /= np.linalg.norm(t, axis=1, keepdims=True)
        side = np.cross(t[0], (0.13, 0.31, 0.94)); side /= np.linalg.norm(side)
        frames = []
        for v in t:
            side = side - v * (side @ v); side /= np.linalg.norm(side); frames.append((side.copy(), np.cross(v, side)))
        for i in range(n):
            a0 = 2 * np.pi * (spread[0] + (spread[1] - spread[0]) * (i + rng.uniform(-0.25, 0.25)) / n)
            g, tw, off = rng.uniform(0.78, 1.18), twist * rng.uniform(0.6, 1.3), rng.uniform(-0.12, 0.12)
            a = a0 + tw * np.linspace(0, 1, steps)
            o = np.array([(f[0] * np.cos(b) + f[1] * np.sin(b)) * q for f, b, q in zip(frames, a, R * (1 + off))])
            self.tube(line + o, r * g, k)

    def rough(self, size, depth, seed=0, near=0.02, where=None):
        """Unevenness of the surface."""
        idx = np.nonzero(np.abs(self.d) < near)
        x, y, z = (self.axes[i][idx[i]] for i in range(3))
        n = noise(x, y, z, size, seed)
        if where is not None: n = n * where(x, y, z)
        self.d[idx] += (n * depth).astype(np.float32)

    def mesh(self, mirror=True, crop=None):
        """The skin as points and faces. The two halves go into the grid one after the other, to save memory."""
        import openvdb
        w = 3 * self.h; low = self.low.copy(); zero = 4; g = openvdb.FloatGrid(background=w)
        d = np.clip(self.d, -w, w)
        if mirror:
            n = self.n[1] - 1 - zero; low[1] = -n * self.h
            g.copyFromArray(np.ascontiguousarray(d[:, zero:]), ijk=(0, int(n), 0), tolerance=0.0); d = np.ascontiguousarray(d[:, :zero:-1]); g.copyFromArray(d, ijk=(0, 0, 0), tolerance=0.0)
        else: g.copyFromArray(d, tolerance=0.0)
        del d; g.transform = openvdb.createLinearTransform(voxelSize=self.h); p, tri, quad = g.convertToPolygons(isovalue=0.0, adaptivity=0.0)
        return (p + low).astype(np.float32), tri.astype(np.int32), quad.astype(np.int32)
