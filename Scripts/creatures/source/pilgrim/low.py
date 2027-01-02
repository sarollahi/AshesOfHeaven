"""The model the game draws: the fine sculpt with far fewer faces, and a flat layout for its skin. low.py body|armor|cloth"""
import sys, os, pickle, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import bpy, numpy as np
T = time.time(); which = sys.argv[sys.argv.index("--") + 1]; HD = {"body": 84000, "armor": 30000, "cloth": 0}[which]
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
load = lambda g: pickle.load(open(next(p for p in (f"{HERE}/parts-{g}-low.pkl", f"{HERE}/parts-{g}.pkl") if os.path.exists(p)), "rb"))          # a calmer sculpt, where there is one: the fine folds come back with the picture
if which == "body": parts = load("flesh")
elif which == "armor": parts = load("mask") + load("plates") + [p for p in load("rest") if p[1] in ("ceramic", "teeth", "claw", "glow")]
else: parts = [p for p in load("rest") if p[1] == "cloth"]


def area(p, t, q):
    s = 0
    for a, b, c in ((t[:, 0], t[:, 1], t[:, 2]), (q[:, 0], q[:, 1], q[:, 2]), (q[:, 0], q[:, 2], q[:, 3])): s += np.linalg.norm(np.cross(p[b] - p[a], p[c] - p[a]), axis=1).sum() / 2
    return s


def two_steps(o, near, face, rest):
    """Exactly so many triangles for the face and for the rest: first only the rest is made lighter, then only the face."""
    for step in (0, 1):
        me = o.data; c = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c); near_ = near(c.reshape(-1, 3)); tri = np.zeros(len(me.polygons), np.int32); me.polygons.foreach_get("loop_total", tri); start = np.zeros(len(me.polygons), np.int32); me.polygons.foreach_get("loop_start", start); l = np.zeros(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", l); f = near_[l[start]]; tri = tri - 2; a, b = int(tri[f].sum()), int(tri[~f].sum())
        move = np.nonzero(near_ if step else ~near_)[0]; want = (face + b) if step else (a + rest); g = o.vertex_groups.new(name="free"); g.add(move.tolist(), 1., "REPLACE"); m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, want / (a + b)); m.use_collapse_triangulate = True; m.vertex_group = "free"; m.vertex_group_factor = 1.; bpy.ops.object.modifier_apply(modifier="d"); o.vertex_groups.clear(); print("step", step, "face", a, "rest", b, "->", len(o.data.polygons), flush=True)


HEAD_SHARE = 27000
sculpted = lambda n: n in ("flesh", "mask", "collar", "breast") or n.startswith("scale") or n.endswith(("_l", "_r"))
weigh = {n: area(*m[:3]) ** .62 * (2.3 if n == "mask" else .45 if n.startswith("scale") else 1) for n, k, b, m in parts if sculpted(n) and k != "cloth"}; total = sum(weigh.values()) or 1; obs = []; names = []
for n, kind, bone, (p, t, q, a) in parts:
    me = bpy.data.meshes.new(n); me.from_pydata(p.tolist(), [], q.tolist() + t.tolist()); o = bpy.data.objects.new(n, me); bpy.context.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True)
    if n in weigh:
        have = len(q) * 2 + len(t); want = HD * weigh[n] / total; m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, want / have); m.use_collapse_triangulate = True
        if n == "flesh": o.modifiers.remove(m); two_steps(o, lambda c: (c[:, 2] > 1.585) & (c[:, 0] > -.06), HEAD_SHARE, want - HEAD_SHARE)
        else: bpy.ops.object.modifier_apply(modifier="d")
    elif kind in ("cloth", "teeth") or n == "blades": m = o.modifiers.new("d", "DECIMATE"); m.ratio = .55; bpy.ops.object.modifier_apply(modifier="d")
    me = o.data; me.attributes.new("part", "INT", "POINT").data.foreach_set("value", np.full(len(me.vertices), len(names), np.int32)); names.append((n, kind, bone)); obs.append(o); o.select_set(False)
for o in obs: o.select_set(True)
bpy.context.view_layer.objects.active = obs[0]
if len(obs) > 1: bpy.ops.object.join()
o = bpy.context.view_layer.objects.active; o.name = o.data.name = which; o.data.polygons.foreach_set("use_smooth", np.ones(len(o.data.polygons), bool)); print("joined", round(time.time() - T, 1), flush=True)
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.uv.smart_project(angle_limit=np.radians(68), island_margin=.0012 if which != "cloth" else .004, area_weight=.3, scale_to_bounds=False)
bpy.ops.object.mode_set(mode="OBJECT"); uv = np.zeros(len(o.data.loops) * 2, np.float32); o.data.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2); e, f = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
me = o.data; nf = len(me.polygons); c = np.zeros(nf * 3, np.float32); me.polygons.foreach_get("center", c); c = c.reshape(-1, 3); v = np.zeros(len(me.vertices), np.int32); me.attributes["part"].data.foreach_get("value", v); l = np.zeros(nf * 3, np.int32); me.loops.foreach_get("vertex_index", l); owner = v[l.reshape(-1, 3)[:, 0]]
slots = {"body": ("body", "head"), "armor": ("armor", "mask", "glow"), "cloth": ("cloth",)}[which]; me.materials.clear(); [me.materials.append(bpy.data.materials.new(s)) for s in slots]
if which == "body": slot = ((c[:, 2] > 1.590 + np.clip((.02 - c[:, 0]) * .5, 0, .2)) & (c[:, 0] > -.06) & (np.abs(c[:, 1]) < .12)).astype(np.int32)
elif which == "armor": slot = np.array([2 if k == "glow" else 1 if k in ("pale", "teeth") else 0 for _, k, _ in names], np.int32)[owner]
else: slot = np.zeros(nf, np.int32)
me.polygons.foreach_set("material_index", slot); print("LOW", which, np.bincount(slot).tolist(), len(o.data.vertices), "points", len(o.data.polygons), "triangles; skin layout used", round(float(np.abs(e[:, 0] * f[:, 1] - e[:, 1] * f[:, 0]).sum() / 2), 3), round(time.time() - T, 1), "s"); o["parts"] = repr(names)
bpy.ops.wm.save_as_mainfile(filepath=f"{HERE}/low-{which}.blend", compress=True)
