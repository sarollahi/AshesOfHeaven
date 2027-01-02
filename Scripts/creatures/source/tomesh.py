"""Inside Blender: from a fine shape to a light mesh that lies exactly on it, flattened for painting."""
import bpy, numpy as np, openvdb, peek, look


def polygons(f, step=1, lazy=0.0):
    d = np.clip(np.asarray(f.d[::step, ::step, ::step]), -4 * f.h, 4 * f.h); zero = 4 // step; h = f.h * step; d = np.concatenate((d[:, :zero:-1], d[:, zero:]), 1); g = openvdb.FloatGrid(background=4 * f.h); g.copyFromArray(d, tolerance=0.0); g.transform = openvdb.createLinearTransform(voxelSize=h)
    p, tri, quad = g.convertToPolygons(isovalue=0.0, adaptivity=lazy); return p + np.array((f.low[0], -(d.shape[1] // 2) * h, f.low[2])), tri, quad


def light(name, f, count, step=1, lazy=0.1, good=None):
    p, tri, quad = polygons(f, step, lazy)
    if good: ok = good(p); tri, quad = tri[ok[tri].all(1)], quad[ok[quad].all(1)]; used = np.zeros(len(p), bool); used[tri.ravel()] = True; used[quad.ravel()] = True; new = np.cumsum(used) - 1; p, tri, quad = p[used], new[tri], new[quad]
    o = look.thing(name, p, tri, quad); bpy.ops.object.select_all(action="DESELECT"); bpy.context.view_layer.objects.active = o; o.select_set(True); m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, count / (len(tri) + 2 * len(quad))); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d"); o.modifiers.new("t", "TRIANGULATE"); bpy.ops.object.modifier_apply(modifier="t"); print("light", name, len(tri), len(quad), "->", len(o.data.polygons), flush=True)
    v = np.zeros(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", v); v = v.reshape(-1, 3)
    for _ in range(3): v -= peek.normal(f, v) * np.clip(peek.sample(f, v), -f.h * 2, f.h * 2)[:, None] * 0.9
    o.data.vertices.foreach_set("co", v.ravel()); o.data.update(); return o


def flatten(o, angle=72):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.smart_project(angle_limit=np.radians(angle), island_margin=0.0012, area_weight=0.3); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, rotate_method="CARDINAL", scale=True, margin_method="FRACTION", margin=0.0008, shape_method="CONVEX"); bpy.ops.object.mode_set(mode="OBJECT")


def write(o, path, **more):
    me = o.data; me.calc_tangents(); n, k = len(me.vertices), len(me.polygons); g = lambda c, a, w, kind=np.float32: (lambda b: (c.foreach_get(a, b), b.reshape(-1, w))[1])(np.zeros(len(c) * w, kind))
    out = dict(v=g(me.vertices, "co", 3), n=g(me.vertices, "normal", 3), t=g(me.polygons, "vertices", 3, np.int32), uv=g(me.uv_layers.active.data, "uv", 2).reshape(k, 3, 2), tan=g(me.loops, "tangent", 3).reshape(k, 3, 3), sign=g(me.loops, "bitangent_sign", 1).reshape(k, 3)); np.savez(path, **out, **more)
    u = out["uv"]; a, b = u[:, 1] - u[:, 0], u[:, 2] - u[:, 0]; return n, k, round(float(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / 2), 2)
