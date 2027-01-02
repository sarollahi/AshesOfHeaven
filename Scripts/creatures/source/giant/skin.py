"""The Giant's surfaces: many skins, one body. skin.py trunk|hard|strands SIZE PASS..."""
import sys, os, pickle; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [os.path.join(HERE, "..", "pilgrim")]; import bpy, numpy as np, importlib.util
spec = importlib.util.spec_from_file_location("paint_kit", os.path.join(HERE, "..", "pilgrim", "skin.py")); K = importlib.util.module_from_spec(spec); spec.loader.exec_module(K); sys.path.insert(0, HERE)
import hulk as u; from hulk import J; from sdf import noise; from body import V, unit, mix
which, size, *passes = sys.argv[sys.argv.index("--") + 1:]; size = int(size); load = lambda g: pickle.load(open(f"{HERE}/parts-{g}.pkl", "rb")); S = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1))
FS, TS = u.fingers(), u.toes(); LINES = [(J[a], J[b]) for a, b in (("pelvis", "spine1"), ("spine1", "spine2"), ("spine2", "spine3"), ("spine3", "neck"), ("neck", "stump"), ("arm", "elbow"), ("elbow", "hand"), ("hand", "knuckle"), ("hip", "knee"), ("knee", "ankle"), ("ankle", "ball"), ("ball", "toe"))] + [s for f in [*FS.values(), *TS.values()] for s in zip(f, f[1:])]; seams = {}


def marks(kind, name, p):
    k = np.zeros((len(p), 3), np.float32); q = p.copy(); q[:, 1] = np.abs(q[:, 1]); un = .5 + .5 * noise(p[:, 0], p[:, 1], p[:, 2], .12, 5)
    if name.startswith("strand"): k[:, 2] = .55 + .4 * un; k[:, 0] = S(p[:, 2], .75, .50) * .8; return k
    if kind == "flesh":
        who, d, _, _ = u.patches(q); tone = u.TONE[who]; k[:, 1] = np.where(tone > .62, .92, np.where(tone > .34, .50, .06)); k[:, 1] *= 1 - .5 * np.exp(-(d / .012) ** 2)                # every skin keeps the colour of whoever it belonged to
        k[:, 0] = np.maximum(S(q[:, 2], .24, .05) * .85, np.where((tone > .18) & (tone <= .34), .42, 0)); k[:, 1] *= 1 - k[:, 0] * .7
        inside = S(q[:, 0], .215, .150) * S(q[:, 1], .165, .120) * S(q[:, 2], .66, .74) * S(q[:, 2], 1.10, 1.03) * (q[:, 0] > -.10); rim = np.min([np.linalg.norm((q - V(x - .010, y * .80, z)) / V(.05, .045, .05), axis=1) for z, x, y in u.RIB], 0); k[:, 2] = np.maximum(inside, S(rim, 1.15, .35) * (.45 + .55 * un)); k[:, 2] = np.maximum(k[:, 2], S(np.linalg.norm(q - J["stump"], axis=1), .085, .045))
    elif kind == "pale": low = p[:, 2] - p[:, 2].min(); k[:, 2] = np.clip(S(low, .16 + .0, .04) * (.55 + .6 * un), 0, 1)                                                 # the pipes are stained where they break through
    elif kind == "teeth": x = np.abs(p[:, 1]); i = int(name[3]); z, a, y = u.RIB[i]; k[:, 0] = np.maximum(S(p[:, 0], a + .060, a - .020), .25 * un)
    return k


def more(name, p):
    j = np.zeros((len(p), 3), np.float32); q = p.copy(); q[:, 1] = np.abs(q[:, 1]); best = np.full(len(q), 9., np.float32); along = np.zeros((len(q), 3), np.float32)
    if name.startswith("strand"): along[:, 2] = 1; j[:, 0] = .8; return j, along
    for a, b in LINES: d = K.near_line(q, a, b)[0]; k = d < best; best[k] = d[k]; along[k] = unit(b - a)
    along[p[:, 1] < 0] *= (1, -1, 1); j[:, 0] = .30
    for x, r in [(J["elbow"], .10), (J["hand"], .08), (J["knee"], .09), (J["ankle"], .08), (J["arm"], .14), (J["hip"], .14), (J["neck"], .16)] + [(x, .034) for f in FS.values() for x in f[:-1]] + [(x, .036) for f in TS.values() for x in f[:-1]]: j[:, 0] = np.maximum(j[:, 0], np.exp(-(np.linalg.norm(q - x, axis=1) / r) ** 2))
    j[:, 1] = seams[name]; return j, along


if which == "trunk": parts = load("flesh")
elif which == "strands": parts = [(n, "flesh", b, (*m[:3], np.column_stack((m[3], np.zeros(len(m[0]))))[:, :4])) for n, _, b, m in load("strands")]
else: parts = load("plates") + load("hard")
for n, kind, b, m in parts: seams[n] = m[3][:, 4] if m[3].shape[1] > 4 else np.zeros(len(m[0]), np.float32)
bpy.ops.wm.open_mainfile(filepath=f"{HERE}/low-{which}.blend"); K.bake(which, bpy.data.objects[which], parts, marks, more, size, passes, f"{HERE}/maps")
