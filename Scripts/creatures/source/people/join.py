"""Ties a person to the bones of the game and writes what the game reads: join.py <Name> [check] -> made/<Name>.json.gz and made/<Name>_bound.npz
Everything in the game's measure: centimetres, x = the body's left, y = forward, z = up."""
import sys, os, json, gzip, base64, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, person, act, wear
from made import MADE, BUILD, eye_place
from quick import normals
P = lambda k: os.path.join(MADE, k); g = lambda k: np.load(P(k)); EYES = dict(Lucian="brown", Maya="brown", Ivo="ice", Sael="ice", Survivor="ice", WalkerMan="brown", WalkerWoman="brown")
CHAIN = dict(pelvis="spine_01", spine_01="spine_02", spine_02="spine_03", spine_03="spine_04", spine_04="spine_05", spine_05="neck_01", neck_01="neck_02", neck_02="head", clavicle="upperarm", upperarm="lowerarm", lowerarm="hand", hand="middle_01", thigh="calf", calf="foot", foot="ball")
ROUND = dict(pelvis=0.150, spine_01=0.145, spine_02=0.140, spine_03=0.145, spine_04=0.155, spine_05=0.150, neck_01=0.065, neck_02=0.060, head=0.10, clavicle=0.060, upperarm=0.056, lowerarm=0.042, hand=0.034, thigh=0.088, calf=0.052, foot=0.050, ball=0.045)


def bones(j):
    """Every bone as a line from a to b with a thickness."""
    out = {}
    for n in CHAIN:
        for s in ("",) if n in j else ("_l", "_r"): out[n + s] = (j[n + s], j[CHAIN[n] + s if CHAIN[n] + s in j else CHAIN[n]], ROUND[n])
    out["head"] = (j["head"], j["head"] + (0.02, 0, 0.16), 0.10)
    for s in ("_l", "_r"):
        out["ball" + s] = (j["ball" + s], j["ball" + s] + (j["ball" + s] - j["foot" + s]) * (0.5, 0.5, 0), 0.045)
        for f in ("thumb", "index", "middle", "ring", "pinky"):
            p = [j[f"{f}_0{k}{s}"] for k in (1, 2, 3)]; p.append(p[2] * 2 - p[1])
            for k in range(3): out[f"{f}_0{k + 1}{s}"] = (p[k], p[k + 1], 0.0115)
    return out


def along(p, a, b): e = b - a; t = np.clip((p - a) @ e / (e @ e), 0, 1); return np.linalg.norm(p - a - t[:, None] * e, axis=1)


def soften(w, t, times, n):
    """Lets the weights flow into each other along the skin."""
    e = np.concatenate((t[:, (0, 1)], t[:, (1, 2)], t[:, (2, 0)])); a, b = np.concatenate((e[:, 0], e[:, 1])), np.concatenate((e[:, 1], e[:, 0])); deg = np.maximum(np.bincount(a, minlength=n), 1)[:, None]; used = np.nonzero(w.any(0))[0]
    for _ in range(times):
        for k in used: w[:, k] = 0.45 * w[:, k] + 0.55 * np.bincount(a, w[b, k], n) / deg[:, 0]
    return w


def nearest(p, q):
    out = np.zeros(len(p), int); q = q.astype(np.float32); qq = (q * q).sum(1)
    for s in range(0, len(p), 2000): out[s:s + 2000] = np.argmin(qq - 2 * p[s:s + 2000].astype(np.float32) @ q.T, 1)
    return out


def pieces(n, t):
    """Which pieces hang together."""
    c = np.arange(n)
    while True:
        m = np.minimum(np.minimum(c[t[:, 0]], c[t[:, 1]]), c[t[:, 2]]); new = c.copy(); np.minimum.at(new, t.ravel(), np.repeat(m, 3)); new = new[new]
        if (new == c).all(): return np.unique(c, return_inverse=True)[1]
        c = new


def best4(w): i = np.argsort(-w, 1)[:, :4]; s = np.take_along_axis(w, i, 1); s[s < 0.004] = 0; return i, s / s.sum(1, keepdims=True)


def bind(name):
    fr = BUILD[name][0]; j = person.joints(fr); B = bones(j); names = list(B); idx = {n: i for i, n in enumerate(names)}; O = np.array(eye_place(j)); A = act.Actor(name); parts = []
    def one(n): w = np.zeros(len(names)); w[idx[n]] = 1; return w
    a = g(name + "_suit_mesh.npz"); v, t = a["v"].astype(float), a["t"]; d = np.stack([along(v, *B[n][:2]) / B[n][2] + (0.25 if n.startswith("clavicle") else 0) + 9 * ((n.endswith("_l") and True) * (v[:, 1] < -0.004) + n.endswith("_r") * (v[:, 1] > 0.004)) for n in names], 1); w = np.zeros_like(d); w[np.arange(len(v)), d.argmin(1)] = 1; w = soften(w, t, 18, len(v)); suit_v, suit_w = v, w; parts.append(("Suit", a, v, w, None))
    a = g(name + "_plates_mesh.npz"); v, t = a["v"].astype(float), a["t"]; w = suit_w[nearest(v, suit_v)]; c = pieces(len(v), t); n = c.max() + 1; size = np.bincount(c, minlength=n).astype(float); mean = np.stack([np.bincount(c, w[:, k], n) / size for k in range(w.shape[1])], 1); own = np.bincount(c, np.abs(w - mean[c]).sum(1), n) / size; stiff = own < 0.62; soft = soften(w.copy(), t, 10, len(v)); w = np.where(stiff[c][:, None], mean[c], soft); parts.append(("Plates", a, v, w, None)); print("plates", n, "pieces,", int(stiff.sum()), "stiff", flush=True)
    a = g(name + "_head_mesh.npz"); l = a["v"].astype(float); rest = A.closed(l); v = rest + O; z0, z1, z2 = j["neck_01"][2], j["neck_02"][2], j["head"][2]; st = lambda p, q, x: (lambda u: u * u * (3 - 2 * u))(np.clip((x - p) / (q - p), 0, 1)); lean = v[:, 2] + 0.55 * np.minimum(v[:, 0] + 0.02, 0) * -1 * 0 - 0.35 * (v[:, 0] - 0.0); h = st(z2 - 0.020, z2 + 0.050, lean + 0.02); n2 = st(z1 - 0.03, z1 + 0.03, lean) * (1 - h); n1 = st(z0 - 0.045, z0 + 0.02, lean) * (1 - h - n2); w = np.outer(h, one("head")) + np.outer(n2, one("neck_02")) + np.outer(n1, one("neck_01")) + np.outer(1 - h - n1 - n2, one("spine_05")); parts.insert(0, ("Face", a, v, w, {m: A.skin(m, l, rest) + O for m in act.MOVES}))
    hard = lambda slot, a, r, kind, moves, n=None: parts.append((slot, a, r + O, np.tile(one("head"), (len(r), 1)), {m: A.part(kind, m, r) + O for m in moves}, n)); e = g("eye.npz"); both = dict(v=np.concatenate([e["v"] + A.eye * (1, s, 1) for s in (1, -1)]), t=np.concatenate((e["t"], e["t"] + len(e["v"]))), uv=np.concatenate((e["uv"], e["uv"]))); hard("Eyes", both, both["v"], "eye", ("LookSide", "LookUp"))
    for k, kind, by in (("teeth_upper", "upper", (0, 0, 0)), ("teeth_lower", "lower", (0, 0, -0.0016)), ("tongue", "tongue", (-0.011, 0, -0.0068))): a = g(k + "_mesh.npz"); hard(dict(upper="TeethUpper", lower="TeethLower", tongue="Tongue")[kind], a, a["v"] + A.lips.teeth + by, kind, ("JawOpen",) if kind != "upper" else ())
    a = g(name + "_lashes.npz"); hard("Lashes", dict(t=a["t"], uv=np.full((len(a["t"]), 3, 2), 0.5)), a["v"].astype(float), "lash", ("Blink", "Wide"))
    a = g(name + "_hair.npz"); v = a["v"] + O; h = st(z0 - 0.01, z2 + 0.02, v[:, 2]); w = np.outer(h, one("head")) + np.outer(1 - h, one("spine_05")); parts.append(("Hair", a, v, w, {}, a["n"])); return names, parts


def split(t, uv):
    """A corner with two places on the picture becomes two points."""
    key = np.column_stack((t.ravel(), np.round(uv.reshape(-1, 2) * 65536).astype(np.int64))); u, first, back = np.unique(key[:, 0] * (1 << 40) + key[:, 1] * (1 << 20) + key[:, 2], return_index=True, return_inverse=True); return key[first, 0], uv.reshape(-1, 2)[first], back.reshape(-1, 3)


game = lambda p: np.stack((p[:, 1], p[:, 0], p[:, 2]), 1)
pack = lambda a, k: base64.b64encode(np.ascontiguousarray(a, dtype=k).tobytes()).decode()


def single(t):
    """Without the leaves of two triangles back to back that thinning a mesh can leave: they show nothing and have no direction."""
    _, back, n = np.unique(np.sort(t, 1), axis=0, return_inverse=True, return_counts=True); return n[back.ravel()] == 1


def write(name, names, parts):
    out = {k: [] for k in ("v", "n", "uv", "t", "m", "wi", "ww")}; moves = {m: dict(i=[], d=[], n=[]) for m in act.MOVES}; slots, looks, count = [], {}, 0
    for p in parts:
        slot, a, v, w, mv = p[:5]; a = dict(t=a["t"][(ok := single(a["t"]))], uv=a["uv"][ok]); n = p[5] if len(p) > 5 and p[5] is not None else normals(v, a["t"]); src, uv, t = split(a["t"], a["uv"]); slots.append(slot); i, s = best4(w[src]); out["v"].append(game(v[src]) * 100); out["n"].append(game(n[src])); out["uv"].append(np.stack((uv[:, 0], 1 - uv[:, 1]), 1)); out["t"].append(t + count); out["m"].append(np.full(len(t), len(slots) - 1)); out["wi"].append(i); out["ww"].append(s)
        for m, q in (mv or {}).items():
            by = (q - v)[src]; far = np.nonzero(np.linalg.norm(by, axis=1) > 0.00004)[0]
            if len(far): moves[m]["i"].append(far + count); moves[m]["d"].append(game(by[far]) * 100); moves[m]["n"].append(game((normals(q, a["t"]) - normals(v, a["t"]))[src][far]))
        count += len(src)
    own = lambda part, kind: dict(kind=kind, colour=f"{name}_{part}_C.jpg", relief=f"{name}_{part}_N.jpg", surface=f"{name}_{part}_S.jpg"); kinds = dict(Face=own("head", "skin"), Suit=own("suit", "cloth"), Plates=own("plates", "plate"), Eyes=dict(kind="eye", colour="../Shared/eye_" + EYES[name] + "_C.jpg"), TeethUpper=dict(kind="teeth", colour="../Shared/teeth_upper_C.jpg", relief="../Shared/teeth_upper_N.jpg"), TeethLower=dict(kind="teeth", colour="../Shared/teeth_lower_C.jpg", relief="../Shared/teeth_lower_N.jpg"), Tongue=dict(kind="teeth", colour="../Shared/tongue_C.jpg", relief="../Shared/tongue_N.jpg"), Lashes=dict(kind="cloth", tone=[0.010, 0.007, 0.006]), Hair=dict(kind="hair", colour="../Shared/hair_C.png", tone=[float(x) for x in wear.HAIR[name][0] * 3.2])); cat = {k: np.concatenate(x) for k, x in out.items()}
    data = dict(name=name, frame="SKM_%s_Simple" % BUILD[name][0], slots=slots, looks={s: kinds[s] for s in slots}, bones=names, **{k: pack(cat[k], f) for k, f in dict(v="<f4", n="<f4", uv="<f4", t="<i4", m="<u1", wi="<u1", ww="<f4").items()}, moves={m: {k: pack(np.concatenate(x[k]), f) for k, f in dict(i="<i4", d="<f4", n="<f4").items()} for m, x in moves.items() if x["i"]})
    with gzip.GzipFile(P(name + ".json.gz"), "wb", 6, mtime=0) as h: h.write(json.dumps(data).encode())
    print("JOIN", name, "points", count, "triangles", len(cat["t"]), "slots", slots, "moves", {m: sum(map(len, x["i"])) for m, x in moves.items()}, "box", np.round(cat["v"].min(0)), np.round(cat["v"].max(0)), round(os.path.getsize(P(name + ".json.gz")) / 1e6, 1), "MB", flush=True)


if __name__ == "__main__": t = time.time(); N_, parts = bind(sys.argv[1]); write(sys.argv[1], N_, parts); print("JOIN done", round(time.time() - t, 1), "s", flush=True)
