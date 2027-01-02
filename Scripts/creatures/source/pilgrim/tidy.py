"""Keeps only the real body of every flesh sculpt: bubbles inside and loose crumbs go. tidy.py parts-x.pkl ..."""
import sys, pickle, numpy as np


def whole(p, t, q, a):
    q = np.asarray(q, np.int64).reshape(-1, 4); t = np.asarray(t, np.int64).reshape(-1, 3); e = np.vstack((q[:, [0, 1]], q[:, [1, 2]], q[:, [2, 3]], t[:, [0, 1]], t[:, [1, 2]])); r = np.arange(len(p))
    while True:
        low = np.minimum(r[e[:, 0]], r[e[:, 1]]); w = r.copy(); np.minimum.at(w, r[e[:, 0]], low); np.minimum.at(w, r[e[:, 1]], low); w = w[w]; w = w[w]
        if (w == r).all(): break
        r = w
    c = np.bincount(r, minlength=len(p)); keep = r == c.argmax(); new = np.cumsum(keep) - 1; return (p[keep], new[t[keep[t[:, 0]]]].astype(np.int32), new[q[keep[q[:, 0]]]].astype(np.int32), a[keep]), int((c > 0).sum()) - 1, int((~keep).sum())


if __name__ == "__main__":
    for f in sys.argv[1:]:
        parts = pickle.load(open(f, "rb")); out = []
        for n, k, b, m in parts:
            if k == "flesh": m, pieces, points = whole(*m); print("TIDY", f.split("/")[-1], n, "removed", pieces, "pieces with", points, "points; left", len(m[0]), flush=True)
            out.append((n, k, b, m))
        pickle.dump(out, open(f, "wb"))
