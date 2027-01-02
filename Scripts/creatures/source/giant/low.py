"""The Giant's light model. low.py trunk|hard|strands"""
import sys, os, pickle, time; HERE = os.path.dirname(os.path.abspath(__file__)); import bpy, numpy as np
T = time.time(); which = sys.argv[sys.argv.index("--") + 1]; [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]; load = lambda g: pickle.load(open(next(p for p in (f"{HERE}/parts-{g}-low.pkl", f"{HERE}/parts-{g}.pkl") if os.path.exists(p)), "rb"))
if which == "trunk": parts = load("flesh"); want = {"flesh": 80000}; slots = ["arms", "trunk"]
elif which == "hard": parts = load("plates") + load("hard"); want = {n: 2000 for n in [p[0] for p in parts if p[0][:3] in ("sho", "for", "shi", "rum")]}; slots = ["plates", "pipes", "glow"]
else: parts = load("strands"); want = {}; slots = ["strands"]
obs, names = [], []
for n, kind, bone, (p, t, q, *a) in parts:
    me = bpy.data.meshes.new(n); me.from_pydata(p.tolist(), [], np.asarray(q).tolist() + np.asarray(t).tolist()); o = bpy.data.objects.new(n, me); bpy.context.collection.objects.link(o); bpy.context.view_layer.objects.active = o; o.select_set(True)
    if n in want:
        m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, want[n] / (len(q) * 2 + len(t))); m.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier="d")
    elif n.startswith(("pipe", "strand")): m = o.modifiers.new("d", "DECIMATE"); m.ratio = .5; bpy.ops.object.modifier_apply(modifier="d")
    me = o.data; me.attributes.new("part", "INT", "POINT").data.foreach_set("value", np.full(len(me.vertices), len(names), np.int32)); names.append((n, kind, bone)); obs.append(o); o.select_set(False)
for o in obs: o.select_set(True)
bpy.context.view_layer.objects.active = obs[0]
if len(obs) > 1: bpy.ops.object.join()
o = bpy.context.view_layer.objects.active; o.name = o.data.name = which; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode="OBJECT"); me = o.data; nf = len(me.polygons); me.polygons.foreach_set("use_smooth", np.ones(nf, bool)); me.uv_layers.new(name="UVMap")
c = np.zeros(nf * 3, np.float32); me.polygons.foreach_get("center", c); c = c.reshape(-1, 3); v = np.zeros(len(me.vertices), np.int32); me.attributes["part"].data.foreach_get("value", v); l = np.zeros(nf * 3, np.int32); me.loops.foreach_get("vertex_index", l); owner = v[l.reshape(-1, 3)[:, 0]]; me.materials.clear(); [me.materials.append(bpy.data.materials.new(s)) for s in slots]
if which == "trunk": slot = (np.abs(c[:, 1]) < np.where(c[:, 2] > .75, .340, .368)).astype(np.int32)
elif which == "hard": slot = np.array([{"ceramic": 0, "claw": 0, "pale": 1, "teeth": 1, "glow": 2}[k] for _, k, _ in names], np.int32)[owner]
else: slot = np.zeros(nf, np.int32)
me.polygons.foreach_set("material_index", slot); o["parts"] = repr(names); print("LOW", which, np.bincount(slot).tolist(), len(me.vertices), "points", nf, "triangles", round(time.time() - T, 1), "s"); bpy.ops.wm.save_as_mainfile(filepath=f"{HERE}/low-{which}.blend", compress=True)
