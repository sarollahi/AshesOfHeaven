"""The Crawler's light model. low.py arms|trunk|hard"""
import sys, os, pickle, time; HERE = os.path.dirname(os.path.abspath(__file__)); import bpy, numpy as np
T = time.time(); which = sys.argv[sys.argv.index("--") + 1]; [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]; load = lambda g: pickle.load(open(f"{HERE}/parts-{g}.pkl", "rb")); APART = np.array((0, .5, 0), np.float32)
if which == "arms": parts = load("arm1") + [(n, k, b, (m[0] + APART, *m[1:])) for n, k, b, m in load("arm2")]; want = {"arm1": 5000, "arm2": 5000}; slots = ["arm"]
elif which == "trunk": parts = load("flesh"); want = {"flesh": 38000}; slots = ["trunk", "head"]
else: parts = load("hood") + load("hard"); want = {"hood": 9000, "saddle_b": 1800, "saddle_c": 2000, "saddle_d": 1800, "saddle_e": 1600}; slots = ["plates", "hood", "glow"]
obs, names = [], []
def two_steps(o, near, face, rest):
    """Exactly so many triangles for the face and for the rest: first only the rest is made lighter, then only the face."""
    for step in (0, 1):
        me = o.data; c = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", c); near_ = near(c.reshape(-1, 3)); tri = np.zeros(len(me.polygons), np.int32); me.polygons.foreach_get("loop_total", tri); start = np.zeros(len(me.polygons), np.int32); me.polygons.foreach_get("loop_start", start); l = np.zeros(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", l); f = near_[l[start]]; tri = tri - 2; a, b = int(tri[f].sum()), int(tri[~f].sum())
        move = np.nonzero(near_ if step else ~near_)[0]; want = (face + b) if step else (a + rest); g = o.vertex_groups.new(name="free"); g.add(move.tolist(), 1., "REPLACE"); m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, want / (a + b)); m.use_collapse_triangulate = True; m.vertex_group = "free"; m.vertex_group_factor = 1.; bpy.ops.object.modifier_apply(modifier="d"); o.vertex_groups.clear(); print("step", step, "face", a, "rest", b, "->", len(o.data.polygons), flush=True)


for n, kind, bone, (p, t, q, a) in parts:
    me = bpy.data.meshes.new(n); me.from_pydata(p.tolist(), [], q.tolist() + t.tolist()); o = bpy.data.objects.new(n, me); bpy.context.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True)
    if n in want:
        m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, want[n] / (len(q) * 2 + len(t))); m.use_collapse_triangulate = True
        if n == "flesh": o.modifiers.remove(m); two_steps(o, lambda c: (c[:, 0] > .50) & (c[:, 2] > .58), 17000, 21000)
        else: bpy.ops.object.modifier_apply(modifier="d")
    elif kind == "teeth": m = o.modifiers.new("d", "DECIMATE"); m.ratio = .38; bpy.ops.object.modifier_apply(modifier="d")
    me = o.data; me.attributes.new("part", "INT", "POINT").data.foreach_set("value", np.full(len(me.vertices), len(names), np.int32)); names.append((n, kind, bone)); obs.append(o); o.select_set(False)
for o in obs: o.select_set(True)
bpy.context.view_layer.objects.active = obs[0]
if len(obs) > 1: bpy.ops.object.join()
o = bpy.context.view_layer.objects.active; o.name = o.data.name = which; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode="OBJECT"); me = o.data; nf = len(me.polygons); me.polygons.foreach_set("use_smooth", np.ones(nf, bool)); me.uv_layers.new(name="UVMap")
c = np.zeros(nf * 3, np.float32); me.polygons.foreach_get("center", c); c = c.reshape(-1, 3); v = np.zeros(len(me.vertices), np.int32); me.attributes["part"].data.foreach_get("value", v); l = np.zeros(nf * 3, np.int32); me.loops.foreach_get("vertex_index", l); owner = v[l.reshape(-1, 3)[:, 0]]; me.materials.clear(); [me.materials.append(bpy.data.materials.new(s)) for s in slots]
if which == "trunk": slot = ((c[:, 0] > .490) & (c[:, 2] > .605)).astype(np.int32)
elif which == "hard": slot = np.array([{"ceramic": 0, "pale": 1, "teeth": 1, "glow": 2}[k] for _, k, _ in names], np.int32)[owner]
else: slot = np.zeros(nf, np.int32)
me.polygons.foreach_set("material_index", slot); o["parts"] = repr([(n, k, float(b) if not isinstance(b, str) else b) for n, k, b in names]); print("LOW", which, np.bincount(slot).tolist(), len(me.vertices), "points", nf, "triangles", round(time.time() - T, 1), "s"); bpy.ops.wm.save_as_mainfile(filepath=f"{HERE}/low-{which}.blend", compress=True)
