"""The Pilgrim's surfaces, painted by rules: what sticks out is worn, what lies deep is dark and wet. skin.py SET SIZE PASS..."""
import sys, os, pickle, time, ast; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import bpy, numpy as np
from body import J, V, mix, ARC, fingers, small_fingers, toes
from sdf import noise
T = time.time()


class Paint:
    """A short way to write a surface. Colours and numbers go in and come out as sockets."""
    def __init__(s, name):
        s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.t = s.m.node_tree; s.t.nodes.clear(); s.pos = s.new("ShaderNodeTexCoord").outputs["Object"]
    def new(s, kind, **k):
        n = s.t.nodes.new(kind)
        for a, b in k.items(): setattr(n, a, b)
        return n
    def put(s, sock, v):
        if isinstance(v, bpy.types.NodeSocket): s.t.links.new(v, sock)
        elif isinstance(v, (tuple, list)): sock.default_value = (*v, 1) if len(sock.default_value) == 4 and len(v) == 3 else v
        else: sock.default_value = v
    def op(s, kind, a, b=0., c=0., clamp=False):
        n = s.new("ShaderNodeMath", operation=kind, use_clamp=clamp)
        for i, v in enumerate((a, b, c)): s.put(n.inputs[i], v)
        return n.outputs[0]
    def mul(s, a, b): return s.op("MULTIPLY", a, b)
    def add(s, a, b): return s.op("ADD", a, b)
    def step(s, v, a, b, lo=0., hi=1.):
        n = s.new("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP"); [s.put(n.inputs[i], x) for i, x in enumerate((v, a, b, lo, hi))]; return n.outputs[0]
    def mix(s, f, a, b):
        n = s.new("ShaderNodeMix", data_type="RGBA"); s.put(n.inputs[0], f); s.put(n.inputs[6], a); s.put(n.inputs[7], b); return n.outputs[2]
    def at(s, scale):
        n = s.new("ShaderNodeVectorMath", operation="MULTIPLY"); s.put(n.inputs[0], s.pos); n.inputs[1].default_value = scale; return n.outputs[0]
    def noise(s, scale, detail=4., rough=.55, vec=None, warp=0.):
        n = s.new("ShaderNodeTexNoise"); s.put(n.inputs["Vector"], vec or s.pos); n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail; n.inputs["Roughness"].default_value = rough; n.inputs["Distortion"].default_value = warp; return n.outputs[0]
    def cells(s, scale, kind="F1", vec=None):
        n = s.new("ShaderNodeTexVoronoi", feature=kind); s.put(n.inputs["Vector"], vec or s.pos); n.inputs["Scale"].default_value = scale; return n.outputs["Distance"]
    def attr(s, name, i=None):
        n = s.new("ShaderNodeAttribute", attribute_name=name)
        if i is None: return n.outputs["Fac"]
        x = s.new("ShaderNodeSeparateXYZ"); s.t.links.new(n.outputs["Vector"], x.inputs[0]); return x.outputs[i]
    def bump(s, h, dist, under=None):
        """Relief adds up as one height in metres; a single bump at the end turns it into a direction (many nested ones are ten times slower)."""
        h = s.mul(h, dist); return h if under is None else s.add(under, h)
    def finish(s, color, rough, open_, normal, metal=0.):
        n = s.new("ShaderNodeBump"); n.inputs["Strength"].default_value = 1; n.inputs["Distance"].default_value = 1.; s.put(n.inputs["Height"], normal); normal = n.outputs[0]; s.color, s.rough, s.open, s.normal, s.metal = color, rough, open_, normal, metal; s.out = s.new("ShaderNodeOutputMaterial"); s.e = s.new("ShaderNodeEmission"); s.b = s.new("ShaderNodeBsdfPrincipled"); s.put(s.b.inputs["Normal"], normal)
        s.c = s.new("ShaderNodeCombineXYZ"); [s.put(s.c.inputs[i], v) for i, v in enumerate((open_, rough, metal))]; return s
    def show(s, what):
        if what == "normal": s.t.links.new(s.b.outputs[0], s.out.inputs[0]); return
        for l in list(s.e.inputs[0].links): s.t.links.remove(l)
        s.put(s.e.inputs[0], s.color if what == "color" else s.c.outputs[0]); s.t.links.new(s.e.outputs[0], s.out.inputs[0])


def flesh(k=1.55, face=False):
    """Skin with the same sizes as the shared kit in ../skin.py: pores every 1.1 mm on the face (k = 1), larger on the body, where the picture has fewer dots."""
    p = Paint("face" if face else "flesh"); edge, deep, opened = (p.attr("m", i) for i in range(3)); dark, human, gore = (p.attr("k", i) for i in range(3)); vein = p.attr("vein"); fold, seam, thin = (p.attr("j", i) for i in range(3))
    big, mid, small, fine = p.noise(9, 5), p.noise(34, 6, .6, warp=.6), p.noise(150, 5, .65), p.noise(900 / k, 3, .6)
    def vm(kind, a, b=None, s=None, out=0):
        n = p.new("ShaderNodeVectorMath", operation=kind); p.put(n.inputs[0], a)
        if b is not None: p.put(n.inputs[1], b)
        if s is not None: p.put(n.inputs[3], s)
        return n.outputs[out]
    def bend(size, much): n = p.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 1 / size; n.inputs["Detail"].default_value = 3; p.put(n.inputs["Vector"], p.pos); return vm("ADD", p.pos, vm("SCALE", vm("SUBTRACT", n.outputs[1], (.5, .5, .5)), s=much))
    ridge = lambda v, w: p.op("SUBTRACT", 1., p.op("DIVIDE", p.op("ABSOLUTE", p.add(v, -.5)), w), clamp=True)
    at = p.new("ShaderNodeAttribute", attribute_name="along").outputs["Vector"]; w1 = bend(.020, .010); d = vm("DOT_PRODUCT", w1, at, out=1); cross = vm("ADD", vm("SCALE", vm("SUBTRACT", w1, vm("SCALE", at, s=d)), s=.20), vm("SCALE", at, s=d))         # lines that run across the limb
    crease = ridge(p.noise(1 / .0085, 2, .45, vec=cross), .060); crease2 = ridge(p.noise(1 / .0036, 2, .45, vec=cross), .075); loose = ridge(p.noise(1 / .012, 3, .5, vec=bend(.03, .012)), .045)
    vessel = p.op("MAXIMUM", p.mul(ridge(p.noise(1 / .024, 2, .5, vec=bend(.018, .009)), .030), p.step(big, .40, .58)), p.mul(ridge(p.noise(1 / .0085, 2, .5, vec=bend(.008, .004)), .032), p.step(mid, .46, .60)))
    pore = p.step(p.cells(1 / (.0011 * k)), .30, .02); net = p.step(p.cells(1 / (.0025 * k), "DISTANCE_TO_EDGE", vec=bend(.006, .0012)), .085, .0); net2 = p.step(p.cells(1 / (.0011 * k), "DISTANCE_TO_EDGE"), .10, .0)
    c = p.mix(p.step(big, .36, .64), (.064, .047, .049), (.155, .113, .106)); c = p.mix(p.mul(p.step(mid, .48, .70), .75), c, (.092, .047, .060)); c = p.mix(p.mul(p.step(mid, .50, .30), .55), c, (.140, .118, .090))
    c = p.mix(p.mul(p.step(edge, .05, .42), .70), c, (.330, .248, .200)); c = p.mix(p.mul(p.step(deep, .04, .45), .88), c, (.040, .013, .013))
    c = p.mix(p.mul(p.step(p.cells(95, vec=bend(.006, .003)), .19, .06), p.mul(p.step(mid, .5, .62), .7)), c, (.028, .016, .017)); c = p.mix(p.mul(p.step(p.cells(330, vec=bend(.003, .001)), .24, .08), p.mul(p.step(big, .46, .60), .5)), c, (.060, .030, .026))      # large and small spots
    warm = p.mix(p.step(mid, .35, .65), (.245, .172, .150), (.390, .318, .278)); warm = p.mix(p.mul(p.step(deep, .04, .5), .75), warm, (.150, .045, .035)); warm = p.mix(p.mul(p.step(small, .52, .68), .38), warm, (.300, .140, .125)); warm = p.mix(p.mul(p.step(p.cells(120, vec=bend(.005, .002)), .22, .07), .55), warm, (.150, .075, .045)); warm = p.mix(p.mul(p.step(big, .55, .35), .40), warm, (.210, .165, .160)); c = p.mix(p.mul(human, .93), c, warm)
    c = p.mix(p.mul(vessel, p.mul(p.op("SUBTRACT", 1., dark, clamp=True), .62)), c, p.mix(p.step(mid, .42, .58), (.150, .018, .020), (.050, .030, .058))); c = p.mix(p.mul(p.step(vein, .12, .7), .60), c, (.048, .030, .050))
    c = p.mix(p.mul(p.step(p.add(dark, p.mul(p.add(mid, -.5), .9)), .30, .78), .92), c, p.mix(small, (.0100, .0085, .0095), (.0230, .0180, .0180)))
    c = p.mix(p.mul(p.step(seam, .05, .75), .85), c, p.mix(p.step(small, .4, .6), (.060, .008, .009), (.190, .070, .055))); c = p.mix(p.step(seam, .86, .97), c, (.012, .011, .012))           # swollen edges of the wounds, black thread
    c = p.mix(p.step(p.add(gore, p.add(p.mul(p.add(mid, -.5), 1.5), p.mul(p.add(small, -.5), .6))), .25, .85), c, p.mix(p.step(small, .38, .62), (.038, .0050, .0050), (.120, .0140, .0120)))
    lines = p.op("MAXIMUM", p.mul(crease, fold), p.mul(crease2, p.mul(fold, .6))); c = p.mix(p.mul(lines, .50), c, (.030, .014, .014)); c = p.mix(p.mul(p.op("MAXIMUM", pore, p.mul(net, .6)), .30), c, (.034, .018, .017)); c = p.mix(p.mul(p.step(opened, .75, .25), .6), c, (.020, .008, .009)); c = p.mix(p.mul(p.step(small, .45, .75), .22), c, (.022, .014, .014)); c = p.mix(p.mul(p.step(fine, .45, .7), .16), c, (.42, .33, .28))
    dust = p.mul(p.step(p.add(p.noise(21, 6, .7), p.mul(edge, .35)), .58, .78), .32); c = p.mix(dust, c, (.120, .108, .098))
    wet = p.step(p.noise(13, 4, .6), .50, .62); r = p.add(.50, p.mul(p.add(small, -.5), .30)); r = p.add(r, p.mul(p.add(fine, -.5), .11)); r = p.add(r, p.mul(wet, -.15)); r = p.add(r, p.mul(p.step(deep, .05, .5), -.14)); r = p.add(r, p.mul(gore, -.22)); r = p.add(r, p.mul(seam, -.16)); r = p.add(r, p.mul(dust, .5)); r = p.add(r, p.mul(p.op("MAXIMUM", pore, net), .12)); r = p.op("MINIMUM", p.op("MAXIMUM", r, .23), .9)
    n = p.bump(p.mul(pore, -1.), .00009 * k); n = p.bump(p.mul(net, -1.), .00010 * k, n); n = p.bump(p.mul(net2, -1.), .00004 * k, n); n = p.bump(p.mul(p.mul(crease, fold), -1.), .00070, n); n = p.bump(p.mul(p.mul(crease2, fold), -1.), .00030, n); n = p.bump(p.mul(loose, -1.), .00026, n); n = p.bump(p.mul(vessel, p.op("SUBTRACT", 1., gore, clamp=True)), .00028, n); n = p.bump(small, .00050, n); n = p.bump(fine, .00010, n); n = p.bump(mid, .0010, n)
    return p.finish(c, r, p.mul(opened, p.add(1., p.mul(deep, -.35))), n)


def ceramic(pale=False):
    p = Paint("pale" if pale else "ceramic"); edge, deep, opened = (p.attr("m", i) for i in range(3)); stain = p.attr("k", 2)
    big, mid, small = p.noise(7, 6, .6), p.noise(42, 6, .62, warp=.4), p.noise(260, 4, .6); scratch = p.step(p.noise(1, 3, .5, vec=p.at((900, 640, 26)), warp=.3), .64, .74); scratch2 = p.step(p.noise(1, 3, .5, vec=p.at((60, 700, 520)), warp=.3), .68, .76)
    bent = p.new("ShaderNodeVectorMath", operation="ADD"); wob = p.new("ShaderNodeTexNoise"); wob.inputs["Scale"].default_value = 26; wob.inputs["Detail"].default_value = 5; p.put(wob.inputs["Vector"], p.pos); amp = p.new("ShaderNodeVectorMath", operation="SCALE"); p.put(amp.inputs[0], wob.outputs[1]); amp.inputs[3].default_value = .055; p.put(bent.inputs[0], p.pos); p.put(bent.inputs[1], amp.outputs[0]); bent = bent.outputs[0]
    crack = p.mul(p.step(p.cells(11, "DISTANCE_TO_EDGE", vec=bent), .013, .003), p.step(big, .51 if pale else .56, .60 if pale else .64)); hair = p.mul(p.step(p.cells(62, "DISTANCE_TO_EDGE"), .030, .006), p.step(mid, .55, .66)); worn = p.step(p.add(edge, p.mul(p.add(mid, -.5), .9)), .20 if pale else .52, .48 if pale else .86)
    if pale:
        c = p.mix(p.step(big, .34, .66), (.355, .320, .268), (.560, .520, .445)); c = p.mix(p.mul(p.step(mid, .50, .72), .45), c, (.250, .205, .150)); c = p.mix(p.mul(worn, .55), c, (.690, .655, .580)); c = p.mix(p.mul(p.step(deep, .03, .40), .92), c, (.045, .030, .022)); c = p.mix(p.mul(scratch, .45), c, (.200, .165, .125))
        c = p.mix(p.mul(p.step(p.add(stain, p.mul(p.add(p.noise(1, 5, .62, vec=p.at((480, 480, 9)), warp=.25), -.5), 1.7)), .38, .98), .86), c, (.046, .019, .013))          # thin trickles
    else:
        c = p.mix(p.step(big, .34, .66), (.0150, .0162, .0200), (.0330, .0350, .0400)); c = p.mix(p.mul(p.step(mid, .56, .76), .4), c, (.050, .042, .034)); c = p.mix(p.mul(worn, .80), c, (.340, .325, .300)); c = p.mix(p.mul(p.step(deep, .03, .40), .85), c, (.0110, .0085, .0080)); c = p.mix(p.mul(p.add(scratch, scratch2), .35), c, (.150, .148, .145))
    run = p.mul(p.step(p.noise(1, 5, .65, vec=p.at((165, 165, 6.5)), warp=.45), .50, .84), p.step(p.noise(16, 4, .6, warp=.5), .40, .78)); dust = p.step(p.add(p.mul(opened, -1.), p.mul(mid, .7)), -.62, -.18)                 # dirty water has run down for years, and dirt sits in every corner
    c = p.mix(p.mul(run, .46 if pale else .30), c, (.150, .102, .066) if pale else (.062, .056, .050)); c = p.mix(p.mul(dust, .62 if pale else .40), c, (.105, .074, .050) if pale else (.040, .034, .029))
    c = p.mix(p.mul(crack, .92), c, (.012, .009, .008)); c = p.mix(p.mul(hair, .55), c, (.050, .036, .028) if pale else (.010, .009, .009)); c = p.mix(p.mul(p.step(opened, .75, .25), .55), c, (.012, .009, .008))
    r = p.add(.44 if pale else .48, p.mul(p.add(mid, -.5), .55)); r = p.add(r, p.mul(worn, -.10)); r = p.add(r, p.mul(p.step(deep, .03, .4), .22)); r = p.add(r, p.mul(scratch, .12)); r = p.add(r, p.mul(p.add(run, dust), .13)); r = p.op("MINIMUM", p.op("MAXIMUM", r, .24), .92)
    pit = p.mul(p.step(p.cells(330), .20, .05), p.step(mid, .48, .62)); pit2 = p.mul(p.step(p.cells(95), .15, .04), p.step(big, .48, .6)); tiny = p.noise(1400, 2, .6); c = p.mix(p.mul(p.op("MAXIMUM", pit, pit2), .65), c, (.030, .022, .016) if pale else (.008, .007, .007)); c = p.mix(p.mul(p.step(tiny, .5, .75), .14), c, (.72, .69, .62) if pale else (.10, .10, .10)); r = p.add(r, p.mul(p.add(tiny, -.5), .14)); n = p.bump(small, .00016); n = p.bump(tiny, .00004, n); n = p.bump(p.mul(p.add(pit, pit2), -1.), .00030, n); n = p.bump(p.mul(p.add(scratch, scratch2), -1.), .00014, n); n = p.bump(p.mul(p.add(crack, p.mul(hair, .4)), -1.), .00045, n); n = p.bump(mid, .00055, n); n = p.bump(p.mul(worn, -1.), .00030, n); return p.finish(c, r, p.mul(opened, p.add(1., p.mul(deep, -.4))), n)


def teeth():
    """Old teeth: yellow, brown and black towards the gum, each with its own stains, fine cracks along their length, a film of spit."""
    p = Paint("teeth"); k = p.attr("k", 0); big, mid, small = p.noise(48, 4, .6), p.noise(150, 6, .65), p.noise(1, 4, .6, vec=p.at((1500, 1500, 120))); crack = p.mul(p.step(p.noise(1, 3, .5, vec=p.at((900, 900, 60)), warp=.3), .60, .68), p.step(mid, .45, .6))
    c = p.mix(p.step(mid, .35, .65), (.300, .205, .095), (.560, .450, .285)); c = p.mix(p.mul(p.step(big, .50, .66), .72), c, (.150, .082, .032)); low = p.add(k, p.mul(p.add(mid, -.5), .9)); c = p.mix(p.mul(p.step(low, -.05, .55), .85), c, (.120, .052, .022)); c = p.mix(p.mul(p.step(low, .40, .95), .95), c, (.040, .010, .007)); c = p.mix(p.mul(p.step(small, .55, .72), .5), c, (.130, .070, .030)); c = p.mix(p.mul(crack, .75), c, (.030, .016, .009))
    return p.finish(c, p.add(.17, p.mul(mid, .30)), p.step(k, 1.2, .2, .25, 1.), p.bump(p.mul(crack, -1.), .00018, p.bump(small, .00022, p.bump(mid, .0005))))


def claw():
    p = Paint("claw"); mid, fine = p.noise(90, 5, .6), p.noise(1, 4, .6, vec=p.at((700, 700, 700))); c = p.mix(p.step(mid, .4, .65), (.0140, .0110, .0100), (.060, .044, .033)); return p.finish(c, p.add(.24, p.mul(mid, .22)), 1., p.bump(fine, .0002, p.bump(mid, .0006)))


def cloth():
    p = Paint("cloth"); uv = p.new("ShaderNodeUVMap").outputs[0]; low = p.attr("k", 0); big, mid = p.noise(11, 6, .6), p.noise(70, 5, .65)
    def threads(axis): n = p.new("ShaderNodeTexWave", wave_type="BANDS", bands_direction=axis); n.inputs["Scale"].default_value = 210; n.inputs["Distortion"].default_value = 1.6; n.inputs["Detail"].default_value = 2; n.inputs["Detail Scale"].default_value = 1.2; p.put(n.inputs["Vector"], p.pos); return n.outputs["Fac"]
    a, b = threads("Z"), threads("DIAGONAL"); c = p.mix(p.step(big, .36, .64), (.0165, .0140, .0135), (.0420, .0350, .0300)); c = p.mix(p.mul(p.step(p.add(low, p.mul(p.add(mid, -.5), .8)), .45, 1.05), .75), c, (.100, .082, .064)); c = p.mix(p.mul(p.step(p.noise(8, 5, .7), .57, .66), .75), c, (.042, .009, .007)); c = p.mix(p.mul(p.op("MINIMUM", a, b), .5), c, (.008, .007, .007))
    return p.finish(c, p.add(.80, p.mul(mid, .15)), 1., p.bump(a, .00035, p.bump(b, .00035, p.bump(mid, .0014))))


def glow():
    p = Paint("glow"); return p.finish((.60, .84, 1.), .3, 1., p.bump(0., .001))


def near_line(p, a, b): e = b - a; t = np.clip(((p - a) @ e) / (e @ e), 0, 1); return np.linalg.norm(p - a - t[:, None] * e, axis=1), t


def marks(kind, name, p):
    """Where hands and feet die off, where the body is still human, where there is blood."""
    k = np.zeros((len(p), 3), np.float32); q = p * 1.0; q[:, 1] = np.abs(q[:, 1]); s = lambda v, a, b: np.clip((v - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((v - a) / (b - a), 0, 1))
    if kind == "flesh":
        d, t = near_line(q, J["elbow"], J["hand_end"]); k[:, 0] = np.where(d < .09, s(t, .30, .80), 0); k[:, 0] = np.maximum(k[:, 0], s(q[:, 2], .30, .10)); mine = np.full(len(q), 9.)
        for a, b in (("sarm", "selbow"), ("selbow", "shand"), ("shand", "shand_end")): mine = np.minimum(mine, near_line(q, J[a], J[b])[0])
        k[:, 1] = s(mine, .040, .022) * s(q[:, 0], .052, .082) * s(q[:, 2], 1.455, 1.425); k[:, 0] *= 1 - k[:, 1]
        m = np.minimum(np.linalg.norm((q - V(.196, 0, 1.662)) / V(.048, .052, .026), axis=1), 9); k[:, 2] = s(m, 1.25, .72)
    elif kind == "pale":
        ez = np.interp(q[:, 1], (.0155, .034, .053), (1.7300, 1.7365, 1.7465)); below = ez - q[:, 2]; run = noise(q[:, 1] + .0016 * noise(q[:, 2], q[:, 2] * 0, q[:, 2] * 0, .012, 8), q[:, 1] * 0, q[:, 1] * 0 + np.sign(p[:, 1]) * .3, .0060, 3) * .5 + .5; length = .016 + .075 * run ** 2
        k[:, 2] = s(below, -.003, .004) * s(below / length, 1.10, .05) * (.45 + .55 * s(run, .25, .70)) * s(q[:, 1], .008, .015) * s(q[:, 1], .064, .054) * (q[:, 0] > .15); k[:, 2] = np.maximum(k[:, 2], s(q[:, 2], 1.694, 1.672) * (q[:, 0] > .2) * .8)
    elif kind == "teeth": k[:, 0] = np.where(q[:, 2] > 1.6608, s(q[:, 2], 1.668, 1.682), s(q[:, 2], 1.6545, 1.643))
    elif kind == "cloth": k[:, 0] = s(q[:, 2], .95, .55)
    return k


def bones():
    fs, a, c, n = fingers(); S = [("pelvis", "spine1"), ("spine1", "spine2"), ("spine2", "spine3"), ("spine3", "neck1"), ("neck1", "neck2"), ("neck2", "head"), ("arm", "elbow"), ("elbow", "hand"), ("hand", "hand_end"), ("hip", "knee"), ("knee", "hock"), ("hock", "ball"), ("ball", "toe"), ("sarm", "selbow"), ("selbow", "shand"), ("shand", "shand_end")]
    S = [(J[a], J[b]) for a, b in S]
    for p in list(fs.values()) + list(small_fingers().values()) + list(toes().values()): S += list(zip(p, p[1:]))
    return S


def more_marks(p):
    q = p.copy(); q[:, 1] = np.abs(q[:, 1]); best = np.full(len(p), 9., np.float32); along = np.zeros((len(p), 3), np.float32); j = np.zeros((len(p), 3), np.float32); j[:, 0] = .22
    for a, b in bones():
        d = near_line(q, a, b)[0]; k = d < best; best[k] = d[k]; along[k] = (b - a) / np.linalg.norm(b - a)
    along[p[:, 1] < 0] *= (1, -1, 1); fs, *_ = fingers(); S = [(J[n], r) for n, r in (("elbow", .050), ("hand", .040), ("knee", .060), ("hock", .050), ("ball", .050), ("selbow", .026), ("shand", .024), ("arm", .060), ("hip", .070))] + [(x, .016) for f in fs.values() for x in f[:-1]] + [(x, .012) for f in small_fingers().values() for x in f[:-1]] + [(x, .022) for f in toes().values() for x in f[:-1]]
    for x, r in S: j[:, 0] = np.maximum(j[:, 0], np.exp(-(np.linalg.norm(q - x, axis=1) / r) ** 2))
    j[:, 0] = np.maximum(j[:, 0], .75 * np.exp(-((q[:, 2] - 1.575) / .045) ** 2) * (np.hypot(q[:, 0] - .05, q[:, 1]) < .075)); j[:, 0] = np.maximum(j[:, 0], .6 * np.exp(-((q[:, 2] - 1.11) / .05) ** 2) * (q[:, 1] < .11))
    for line, wide, stitched in pickle.load(open(f"{HERE}/seams.pkl", "rb")):
        lo, hi = line.min(0) - .02, line.max(0) + .02; near = np.nonzero(((q > lo) & (q < hi)).all(1))[0]; d = np.full(len(near), 9.); far = np.zeros(len(near)); gone = 0
        for a, b in zip(line, line[1:]): e, t = near_line(q[near], a, b); k = e < d; L = np.linalg.norm(b - a); d[k] = e[k]; far[k] = gone + t[k] * L; gone += L
        v = np.exp(-(d / (wide * 2.1)) ** 2) * .82
        if stitched: c = np.abs(((far - .005) / .0082 + .5) % 1 - .5) * .0082; v = np.where((c < .0011) & (d < .0068), np.maximum(v, 1.), v)
        j[near, 1] = np.maximum(j[near, 1], v)
    return j, along


make = dict(flesh=flesh, face=lambda: flesh(1., True), ceramic=ceramic, pale=lambda: ceramic(True), teeth=teeth, claw=claw, cloth=cloth, glow=glow)


def bake(which, low, parts, marks_, more_, size, passes, folder):
    """Paints the fine sculpt and carries the picture over to the light model."""
    M = {}
    P, F, L, A, K, W, X, mats, n = [], [], [], [], [], [], [], [], 0
    for name, kind, bone, (p, t, q, a) in parts:
        if kind not in M: M[kind] = make[kind](); mats.append(kind)
        P.append(p); F.append((t + n, q + n)); A.append(a[:, :3]); W.append(a[:, 3] if a.shape[1] > 3 else np.zeros(len(p), np.float32)); K.append(marks_(kind, name, p)); X.append(more_(name, p) if kind in ("flesh", "face") else (np.zeros((len(p), 3), np.float32), np.tile(np.array((0, 0, 1), np.float32), (len(p), 1)))); L.append((len(t), len(q), mats.index(kind))); n += len(p)
    me = bpy.data.meshes.new("high"); nt, nq = sum(l[0] for l in L), sum(l[1] for l in L); loops = np.concatenate([np.concatenate((t.ravel(), q.ravel())) for t, q in F]).astype(np.int32); sizes = np.concatenate([np.concatenate((np.full(a, 3), np.full(b, 4))) for a, b, _ in L]).astype(np.int32)
    me.vertices.add(n); me.vertices.foreach_set("co", np.vstack(P).ravel()); me.loops.add(len(loops)); me.loops.foreach_set("vertex_index", loops); me.polygons.add(len(sizes)); me.polygons.foreach_set("loop_start", np.concatenate(([0], np.cumsum(sizes)[:-1])).astype(np.int32)); me.polygons.foreach_set("material_index", np.concatenate([np.full(a + b, i) for a, b, i in L]).astype(np.int32)); me.polygons.foreach_set("use_smooth", np.ones(len(sizes), bool)); me.update(calc_edges=True)
    for nm, v in (("m", np.vstack(A)), ("k", np.vstack(K)), ("j", np.vstack([x[0] for x in X])), ("along", np.vstack([x[1] for x in X]))): me.attributes.new(nm, "FLOAT_VECTOR", "POINT").data.foreach_set("vector", v.astype(np.float32).ravel())
    me.attributes.new("vein", "FLOAT", "POINT").data.foreach_set("value", np.concatenate(W)); [me.materials.append(M[k].m) for k in mats]; high = bpy.data.objects.new("high", me); bpy.context.collection.objects.link(high); del P, F, A, K, W, parts; print("high", n, round(time.time() - T, 1), flush=True)
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.render.threads_mode = "FIXED"; s.render.threads = int(os.environ.get("HANDS", 2)); s.cycles.use_denoising = False; s.cycles.max_bounces = 0
    nodes = {}
    for m in low.data.materials:
        m.use_nodes = True; x = m.node_tree.nodes.new("ShaderNodeTexImage"); m.node_tree.nodes.active = x; nodes[m.name.split(".")[0]] = x
    high.select_set(True); low.select_set(True); bpy.context.view_layer.objects.active = low; os.makedirs(f"{folder}", exist_ok=True)
    only = [x for x in os.environ.get("ONLY", "").split(",") if x]                                        # one picture slot per run keeps every run short
    tile = [int(v) for v in os.environ.get("TILE", "").split(",") if v]; mark = ""                        # TILE=x,y,n: only this part of a large picture, kit/stitch.py puts the parts together
    if tile:
        a_, b_, n_ = tile; u_ = low.data.uv_layers.active.data; v_ = np.zeros(len(u_) * 2, np.float32); u_.foreach_get("uv", v_); u_.foreach_set("uv", (v_.reshape(-1, 2) * n_ - (a_, b_)).astype(np.float32).ravel()); full, size, mark = size, size // n_, f"@{a_}{b_}"
    for what in passes:
        for name, x in nodes.items(): d = 8 if name == "glow" or (only and name not in only) else size; x.image = bpy.data.images.new(f"{name}-{what}", d, d); x.image.colorspace_settings.name = "sRGB" if what == "color" else "Non-Color"
        s.cycles.samples = 2 if size > 2048 or tile else 4; [m.show(what) for m in M.values()]
        bpy.ops.object.bake(type="NORMAL" if what == "normal" else "EMIT", use_selected_to_active=True, cage_extrusion=.0030, max_ray_distance=.0085, margin=max(4, size // 400), normal_space="TANGENT")
        for name, x in nodes.items():
            if name != "glow" and (not only or name in only): x.image.filepath_raw = f"{folder}/{name}-{what}{mark}.png"; x.image.file_format = "PNG"; x.image.save()
            i = x.image; x.image = None; bpy.data.images.remove(i)
        print("BAKED", which, os.environ.get("ONLY", ""), what, size, mark, round(time.time() - T, 1), "s", flush=True)


if __name__ == "__main__":
    which, size, *passes = sys.argv[sys.argv.index("--") + 1:]; size = int(size); load = lambda g: pickle.load(open(f"{HERE}/parts-{g}.pkl", "rb"))
    bpy.ops.wm.open_mainfile(filepath=f"{HERE}/low-{which}.blend"); low = bpy.data.objects[which];
    def cut(part, keep):                                  # only the faces above or below a height
        n, k, b, (p, t, q, a) = part; return n, k, b, (p, t[keep(p[t[:, 0], 2])], q[keep(p[q[:, 0], 2])], a)
    if which == "body": parts = [cut(load("flesh")[0], lambda z: z < 1.592)] + [(n, "face", b, m) for n, k, b, m in (cut(load("face")[0], lambda z: z > 1.580), cut(load("flesh")[0], lambda z: z > 1.752))]
    elif which == "armor": parts = load("mask") + load("plates") + [p for p in load("rest") if p[1] != "cloth"]
    else: parts = [p for p in load("rest") if p[1] == "cloth"]
    bake(which, low, parts, lambda kind, name, p: marks("flesh" if kind == "face" else kind, name, p), lambda name, p: more_marks(p), size, passes, f"{HERE}/maps")
