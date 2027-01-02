"""Inside Blender: light meshes that lie exactly on the fine shape, flattened for painting. Writes made/mesh.npz and made/mesh.blend."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bpy, numpy as np, openvdb, place, peek, look
from fields import load, MADE
t0 = time.time(); say = lambda *a: print("MESH", *a, round(time.time() - t0, 1), "s", flush=True)


def polygons(f, step, lazy=0.0):
    d = np.clip(np.asarray(f.d[::step, ::step, ::step]), -0.03, 0.03); zero = 4 // step; h = f.h * step; d = np.concatenate((d[:, :zero:-1], d[:, zero:]), 1)
    g = openvdb.FloatGrid(background=0.03); g.copyFromArray(d, tolerance=0.0); g.transform = openvdb.createLinearTransform(voxelSize=h)
    p, tri, quad = g.convertToPolygons(isovalue=0.0, adaptivity=lazy); low = np.array((f.low[0], -(f.n[1] // step + (f.n[1] % step > 0) - 1 - zero) * h, f.low[2]))
    return p + low, tri, quad


def crop(p, tri, quad, good):
    tri, quad = tri[good[tri].all(1)], quad[good[quad].all(1)]; used = np.zeros(len(p), bool); used[tri.ravel()] = True; used[quad.ravel()] = True; new = np.cumsum(used) - 1
    return p[used], new[tri], new[quad]


def light(name, f, step, count, good=None, to_world=None, rounds=3, lazy=0.0):
    p, tri, quad = polygons(f, step, lazy)
    if good: p, tri, quad = crop(p, tri, quad, good(p))
    o = look.thing(name, p, tri, quad); bpy.context.view_layer.objects.active = o; o.select_set(True); n = len(tri) + 2 * len(quad)
    m = o.modifiers.new("d", "DECIMATE"); m.ratio = min(1, count / n); m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d")
    v = np.zeros(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", v); v = v.reshape(-1, 3)
    for _ in range(rounds): v -= peek.normal(f, v) * np.clip(peek.sample(f, v), -f.h * 2, f.h * 2)[:, None] * 0.9
    if to_world: v = to_world(v).astype(np.float32)
    o.data.vertices.foreach_set("co", v.ravel()); o.data.update(); say(name, n, "->", len(o.data.polygons)); return o


look.empty(); part = sys.argv[sys.argv.index("--") + 1]
if part == "body": o = light("body", load("flesh"), 2, 64000, lambda p: p[:, 0] < place.CUT + 0.003)
elif part == "head": o = light("head", load("head"), 1, 50000, lambda p: p[:, 0] > place.CUT - 0.003, lazy=0.12)
else:
    o = light("plates", load("plates"), 1, 24000, lazy=0.1); first = len(o.data.polygons); tt = light("teeth", load("teeth"), 1, 15000, None, place.world, lazy=0.1)
    bpy.ops.object.select_all(action="DESELECT"); tt.select_set(True); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.join()
bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=np.radians(72), island_margin=0.0012, area_weight=0.3); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale()
bpy.ops.uv.pack_islands(rotate=True, rotate_method="CARDINAL", scale=True, margin_method="FRACTION", margin=0.0008, shape_method="CONVEX"); bpy.ops.object.mode_set(mode="OBJECT")
me = o.data; me.calc_tangents(); n, k = len(me.vertices), len(me.polygons); g = lambda c, a, w, kind=np.float32: (lambda b: (c.foreach_get(a, b), b.reshape(-1, w))[1])(np.zeros(len(c) * w, kind))
out = dict(v=g(me.vertices, "co", 3), n=g(me.vertices, "normal", 3), t=g(me.polygons, "vertices", 3, np.int32), uv=g(me.uv_layers.active.data, "uv", 2).reshape(k, 3, 2), tan=g(me.loops, "tangent", 3).reshape(k, 3, 3), sign=g(me.loops, "bitangent_sign", 1).reshape(k, 3))
if part == "hard": out["first_tooth"] = np.array(first)
u = out["uv"]; a, b = u[:, 1] - u[:, 0], u[:, 2] - u[:, 0]; f = load(dict(body="flesh", head="head", hard="plates")[part]); right = (peek.normal(f, out["v"]) * out["n"]).sum(1); np.savez(os.path.join(MADE, part + "_mesh.npz"), **out)
say(part, "points", n, "faces", k, "picture used", round(float(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / 2), 2), "normals outward", round(float((right > 0).mean()), 3))
