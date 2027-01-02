"""Inside Blender: bones, weights, materials. Writes made/hound.blend, ready to be moved and photographed."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bpy, numpy as np, place, body, look
from mathutils import Vector
MADE = os.path.join(HERE, "made"); J = body.J; V = lambda *p: np.array(p, float); W = lambda *p: place.world(np.array(p, float))
t0 = time.time(); say = lambda *a: print("RIG", *a, round(time.time() - t0, 1), "s", flush=True)
# name: parent, head, tail, the places it holds (from, to, radius)
B = {"root": (None, V(0, 0, 0), V(0.15, 0, 0), ()),
     "pelvis": ("root", J["pelvis"], J["pelvis"] + (0.09, 0, 0.03), ((V(-0.47, 0, 0.625), V(-0.57, 0, 0.60), 0.085),)),
     "spine_01": ("pelvis", V(-0.41, 0, 0.67), V(-0.22, 0, 0.755), ((V(-0.40, 0, 0.66), V(-0.24, 0, 0.68), 0.055),)),
     "spine_02": ("spine_01", V(-0.22, 0, 0.755), V(-0.02, 0, 0.84), ((V(-0.17, 0, 0.74), V(-0.05, 0, 0.74), 0.115), (V(-0.12, 0, 0.66), V(-0.04, 0, 0.63), 0.09))),
     "spine_03": ("spine_02", V(-0.02, 0, 0.84), V(0.25, 0, 0.865), ((V(0.05, 0, 0.77), V(0.20, 0, 0.78), 0.115), (V(0.05, 0, 0.64), V(0.18, 0, 0.69), 0.10))),
     "neck_01": ("spine_03", V(0.25, 0, 0.865), J["neck2"] - (0.05, 0, 0), ((V(0.30, 0, 0.82), V(0.37, 0, 0.84), 0.058),)),
     "neck_02": ("neck_01", J["neck2"] - (0.05, 0, 0), V(0.50, 0, 0.835), ((V(0.40, 0, 0.845), V(0.47, 0, 0.845), 0.055),)),
     "head": ("neck_02", V(0.50, 0, 0.835), V(0.66, 0, 0.815), ((V(0.53, 0, 0.83), V(0.64, 0, 0.82), 0.085),)),
     "thigh": ("pelvis", J["hip"] * (1, 0, 1), J["knee"] * (1, 0, 1), ((J["hip"] * (1, 0, 1) + (0.03, 0, -0.05), J["knee"] * (1, 0, 1), 0.055),)),
     "calf": ("thigh", J["knee"] * (1, 0, 1), J["hock"] * (1, 0, 1), ((J["knee"] * (1, 0, 1) + (-0.05, 0, -0.02), J["hock"] * (1, 0, 1), 0.034),)),
     "foot": ("calf", J["hock"] * (1, 0, 1), J["ball"] * (1, 0, 1), ((J["hock"] * (1, 0, 1), J["ball"] * (1, 0, 1) + (-0.01, 0, 0.02), 0.026),)),
     "toes": ("foot", J["ball"] * (1, 0, 1), V(-0.44, 0, 0.035), tuple((a, b, 0.016) for a, b, _ in body.HIND) + tuple((b, c, 0.010) for _, b, c in body.HIND))}
S, E, H, K = (J[k] for k in ("shoulder", "elbow", "wrist", "palm"))
SIDE = {"clavicle": ("spine_03", V(0.05, 0.075, 0.895), S, ((V(0.06, 0.075, 0.90), V(-0.05, 0.105, 0.83), 0.022), (V(0.10, 0.10, 0.88), V(0.15, 0.15, 0.845), 0.030))),
        "upperarm": ("clavicle", S, E, ((S, E, 0.034), (E, E + (-0.22, 0.03, 0.15), 0.018))), "lowerarm": ("upperarm", E, H, ((E * 0.94 + H * 0.06, H, 0.028),)), "hand": ("lowerarm", H, K, ((H, K, 0.024),)),
        "face": ("head", W(-0.110, 0.052, -0.030), W(-0.110, 0.052, 0.030), ())}
for i, ((tip, bend), (arch, point)) in enumerate(zip(body.TOES, body.CLAWS)): SIDE[f"claw_{i + 1}"] = ("hand", K * 0.8 + bend * 0.2, tip, ((bend, tip, 0.015), (tip, arch, 0.012), (arch, point, 0.006)))
M1 = V(1, -1, 1)
for s, m in (("_l", V(1, 1, 1)), ("_r", M1)):
    for n, (p, a, b, c) in SIDE.items(): B[n + s] = (p + s if p in SIDE else p, a * m, b * m, tuple((x * m, y * m, r) for x, y, r in c))
NAMES = list(B)


def capsule(p, a, b, r): d = b - a; t = np.clip((p - a) @ d / max(d @ d, 1e-9), 0, 1); return np.linalg.norm(p - a - t[:, None] * d, axis=1) - r


def weights(p):
    d = np.full((len(p), len(NAMES)), 9.0)
    for i, n in enumerate(NAMES):
        for a, b, r in B[n][3]: d[:, i] = np.minimum(d[:, i], capsule(p, a, b, r))
        if n.endswith(("_l", "_r")): d[:, i] += np.where(p[:, 1] * (1 if n.endswith("_l") else -1) < 0.0, 0.3, 0)
    w = np.exp(-(d - d.min(1, keepdims=True)) / 0.016); w[w < 0.02] = 0; return w / w.sum(1, keepdims=True)


def smooth(w, t, rounds):
    e = np.concatenate((t[:, (0, 1)], t[:, (1, 2)], t[:, (2, 0)])); e = np.concatenate((e, e[:, ::-1])); n = np.bincount(e[:, 0], minlength=len(w))[:, None] + 1e-9
    for _ in range(rounds):
        s = np.stack([np.bincount(e[:, 0], w[e[:, 1], i], minlength=len(w)) for i in range(w.shape[1])], 1); w = 0.45 * w + 0.55 * s / n
    return w


def four(w): keep = np.argsort(w, 1)[:, :-4]; w = w.copy(); np.put_along_axis(w, keep, 0, 1); return w / (w.sum(1, keepdims=True) + 1e-12)


def pieces(n, t):
    root = np.arange(n)
    while True:
        low = np.minimum.reduce([root[t[:, i]] for i in range(3)]); new = root.copy()
        for i in range(3): np.minimum.at(new, t[:, i], low)
        new = new[new]
        if (new == root).all(): return np.unique(root, return_inverse=True)[1]
        root = new


smoothstep = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); I = {n: i for i, n in enumerate(NAMES)}


def of_head(v, t):
    l = place.local(v); w = np.zeros((len(v), len(NAMES))); f = smoothstep(-0.122, -0.080, l[:, 0] + 0.034 * smoothstep(0.02, 0.075, l[:, 2])) * (v[:, 0] > 0.49); f = smooth(f[:, None], t, 3)[:, 0]; h = smoothstep(0.44, 0.52, v[:, 0]) * (1 - f); rest = np.maximum(1 - f - h, 0)
    base = weights(v); base[:, I["head"]:] = 0; base /= base.sum(1, keepdims=True) + 1e-9; w += base * rest[:, None]; w[:, I["head"]] += h; w[:, I["face_l"]] += f * (v[:, 1] >= 0); w[:, I["face_r"]] += f * (v[:, 1] < 0); return w


def of_hard(v, t):
    who = pieces(len(v), t); n = np.bincount(who); w = weights(v); mean = np.stack([np.bincount(who, w[:, i]) for i in range(w.shape[1])], 1) / n[:, None]; c = np.stack([np.bincount(who, v[:, i]) for i in range(3)], 1) / n[:, None]
    l = place.local(c); tooth = np.zeros(len(n), bool); tooth[np.unique(who[np.unique(t[FIRST:])])] = True; top = np.argsort(mean, 1)[:, :-2]; np.put_along_axis(mean, top, 0, 1)
    for i in np.nonzero(tooth)[0]: mean[i] = 0; mean[i, I["head"] if l[i, 0] < -0.098 else I["face_l" if c[i, 1] > 0 else "face_r"]] = 1
    say("hard pieces", len(n), "teeth", int(tooth.sum())); return (mean / mean.sum(1, keepdims=True))[who]


def material(part):
    m = bpy.data.materials.new("Hound_" + part); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; pic = {}
    for k in ("color", "normal", "orm", "glow"):
        n = t.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(os.path.join(MADE, f"{part}_{k}.png"), check_existing=True); n.image.colorspace_settings.name = "sRGB" if k == "color" else "Non-Color"; pic[k] = n
    link = t.links.new; link(pic["color"].outputs[0], b.inputs["Base Color"]); nm = t.nodes.new("ShaderNodeNormalMap"); link(pic["normal"].outputs[0], nm.inputs["Color"]); link(nm.outputs[0], b.inputs["Normal"])
    sp = t.nodes.new("ShaderNodeSeparateColor"); link(pic["orm"].outputs[0], sp.inputs[0]); link(sp.outputs[1], b.inputs["Roughness"]); link(sp.outputs[2], b.inputs["Metallic"])
    b.inputs["Emission Color"].default_value = (0.42, 0.70, 1, 1); g = t.nodes.new("ShaderNodeMath"); g.operation = "MULTIPLY"; g.inputs[1].default_value = 1.8; link(pic["glow"].outputs[0], g.inputs[0]); link(g.outputs[0], b.inputs["Emission Strength"])
    if part != "hard": b.inputs["Subsurface Weight"].default_value = 0.22; b.inputs["Subsurface Radius"].default_value = (1.0, 0.32, 0.20); b.inputs["Subsurface Scale"].default_value = 0.006
    return m


if __name__ == "__main__":
    FIRST = int(np.load(os.path.join(MADE, "hard_mesh.npz"))["first_tooth"]); look.empty(); arm = bpy.data.armatures.new("Hound"); rig = bpy.data.objects.new("Hound", arm); bpy.context.collection.objects.link(rig); bpy.context.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode="EDIT")
    for n, (p, a, b, _) in B.items():
        e = arm.edit_bones.new(n); e.head, e.tail = Vector(a), Vector(b); e.parent = arm.edit_bones[p] if p else None
        e.align_roll(Vector((0, 1, 0)) if abs(b[2] - a[2]) > 0.2 * np.linalg.norm(b - a) or n.startswith("face") else Vector((0, 0, 1)))
    bpy.ops.object.mode_set(mode="OBJECT")
    for part in ("body", "head", "hard"):
        m = np.load(os.path.join(MADE, part + "_mesh.npz")); v, t = m["v"], m["t"]; o = look.thing("Hound_" + part, v, t); uv = o.data.uv_layers.new(name="UVMap"); uv.data.foreach_set("uv", m["uv"].astype(np.float32).ravel())
        w = four(smooth(weights(v), t, 4) if part == "body" else of_head(v, t) if part == "head" else of_hard(v, t))
        for i, n in enumerate(NAMES):
            g = o.vertex_groups.new(name=n); q = np.round(w[:, i] * 200).astype(int)
            for value in np.unique(q[q > 0]): g.add(np.nonzero(q == value)[0].tolist(), value / 200, "REPLACE")
        o.data.materials.append(material(part)); o.parent = rig; a = o.modifiers.new("Armature", "ARMATURE"); a.object = rig; say(part, len(v))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(MADE, "hound.blend")); say("saved")
