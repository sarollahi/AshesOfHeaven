"""Puts a person together from the made parts, also with a moved face. parts(name, {move: how much}) -> for quick.draw"""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, person, act, wear
from made import MADE, BUILD, eye_place
EYES = dict(Lucian="brown", Maya="brown", Ivo="ice", Sael="ice", Survivor="ice", WalkerMan="brown", WalkerWoman="brown"); P = lambda k: os.path.join(MADE, k); g = lambda k: np.load(P(k)); has = lambda k: os.path.exists(P(k))


def parts(name, moves={}, only=None):
    j = person.joints(BUILD[name][0]); O = eye_place(j); A = act.Actor(name); out = []; tex = lambda n: {k: P(f"{n}_{k}.png") for k in ("color", "normal", "orm")}
    def bent(rest, go):
        p = rest.copy()
        for m, k in moves.items(): p += (go(m) - rest) * k
        return (p + O).astype(np.float32)
    a = g(name + "_head_mesh.npz"); l = a["v"]; rest = A.closed(l); out.append(dict(v=bent(rest, lambda m: A.skin(m, l, rest)), t=a["t"], uv=a["uv"], skin=1, **tex(name + "_head")))
    a = g("eye.npz"); E = A.eye
    for s in (1, -1): r = a["v"] + E * (1, s, 1); out.append(dict(v=bent(r, lambda m: A.part("eye", m, r)), t=a["t"], uv=a["uv"], color=P(f"eye_{EYES[name]}.png"), rough=0.05))
    for k, kind in (("teeth_upper", "upper"), ("teeth_lower", "lower"), ("tongue", "tongue")):
        if has(k + "_mesh.npz"): a = g(k + "_mesh.npz"); r = a["v"] + A.lips.teeth + dict(upper=(0, 0, 0.0), lower=(0, 0, -0.0016), tongue=(-0.011, 0, -0.0068))[kind]; out.append(dict(v=bent(r, lambda m: A.part(kind, m, r)), t=a["t"], uv=a["uv"], **tex(k)))
    if has(name + "_lashes.npz"): a = g(name + "_lashes.npz"); r = a["v"]; out.append(dict(v=bent(r, lambda m: A.part("lash", m, r)), t=a["t"], tint=(0.010, 0.007, 0.006), rough=0.5))
    if has(name + "_hair.npz") and only != "bald": a = g(name + "_hair.npz"); out.append(dict(v=a["v"] + O, t=a["t"], uv=a["uv"], n=a["n"], color=P("hair_color.png"), clear=1, tint=wear.HAIR[name][0] * 3.2, rough=0.42))
    for k in ("suit", "plates"):
        if has(f"{name}_{k}_color.png") and only != "head": a = g(f"{name}_{k}_mesh.npz"); out.append(dict(v=a["v"], t=a["t"], uv=a["uv"], **tex(f"{name}_{k}")))
    return out, O


if __name__ == "__main__":
    import quick, time; t = time.time(); name, out, view, light = sys.argv[1:5]; mv = {a.split("=")[0]: float(a.split("=")[1]) for a in sys.argv[5:] if "=" in a}; ps, O = parts(name, mv, "head" if view == "face" else None); O = np.array(O)
    eye, to, lens, size = dict(face=(O + (1.05, 0.36, 0.03), O + (-0.045, 0, -0.020), 120, (620, 800)), bust=(O + (1.7, 0.8, -0.05), O + (-0.05, 0, -0.16), 80, (900, 900)), whole=((4.4, 1.7, 1.25), (0.02, 0, 0.90), 74, (620, 1000)))[view]
    L = [(O + (1.0, 1.0, 0.8), 5.5, (1, 0.95, 0.88)), (O + (-0.9, -1.1, 0.7), 6, (0.55, 0.72, 1)), (O + (0.9, -1.2, 0.0), 1.0, (1, 1, 1))] if light == "test" else [(O + (-1.0, -0.9, 0.8), 9, (0.55, 0.75, 1)), (O + (0.5, 1.2, 0.5), 2.6, (0.75, 0.86, 1)), (O + (0.9, -0.9, -0.4), 0.8, (1, 0.35, 0.15))]
    quick.draw(ps, out, size, eye, to, lens, L, 0.20 if light == "test" else 0.02, (0.10, 0.11, 0.13) if light == "test" else (0.004, 0.005, 0.007)); print("QUICK", name, view, round(time.time() - t, 1), "s")
