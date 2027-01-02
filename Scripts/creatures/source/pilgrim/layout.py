"""Cuts a model into large patches that lie nearly flat, and lays them out tightly. layout.py SET"""
import sys, os, time; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); HERE = os.environ.get("CREATURE") or os.path.dirname(os.path.abspath(__file__)); import bpy, numpy as np
SKIN = ("body", "arms", "trunk"); T = time.time(); which = sys.argv[sys.argv.index("--") + 1]; bpy.ops.wm.open_mainfile(filepath=f"{HERE}/low-{which}.blend"); o = bpy.data.objects[which]; me = o.data; nf = len(me.polygons)
co = np.zeros(len(me.vertices) * 3, np.float32); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3); tri = np.zeros(nf * 3, np.int32); me.loops.foreach_get("vertex_index", tri); tri = tri.reshape(-1, 3); le = np.zeros(nf * 3, np.int32); me.loops.foreach_get("edge_index", le)
n = np.cross(co[tri[:, 1]] - co[tri[:, 0]], co[tri[:, 2]] - co[tri[:, 0]]); area = np.linalg.norm(n, axis=1, keepdims=True) / 2; order = np.argsort(le, kind="stable"); e, f = le[order], (order // 3); same = np.nonzero(e[1:] == e[:-1])[0]; A, B, E = f[same], f[same + 1], e[same]      # neighbours across every edge
N = n.copy()
for _ in range(10 if which in SKIN else 2): M = N.copy(); np.add.at(M, A, N[B]); np.add.at(M, B, N[A]); N = M / (np.linalg.norm(M, axis=1, keepdims=True) + 1e-12) * area
N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-12; real = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-12)
D = np.array([(x, y, z) for x in (-1, 0, 1) for y in (-1, 0, 1) for z in (-1, 0, 1) if 0 < abs(x) + abs(y) + abs(z) < 3], float); D /= np.linalg.norm(D, axis=1, keepdims=True); slot = np.zeros(nf, np.int32); me.polygons.foreach_get("material_index", slot); score = np.einsum("ij,kj->ik", N * .6 + real * .4, D); label = score.argmax(1); count = np.zeros_like(score)
for _ in range(40):
    count[:] = 0; np.add.at(count, (A, label[B]), 1); np.add.at(count, (B, label[A]), 1); new = (score + .55 * count / 3 - (score < .10) * 2).argmax(1)
    if (new == label).all(): break
    label = new


def islands(label):
    root = np.arange(nf); ok = (label[A] == label[B]) & (slot[A] == slot[B]); a, b = A[ok], B[ok]
    while True:
        low = np.minimum(root[a], root[b]); new = root.copy(); np.minimum.at(new, a, low); np.minimum.at(new, b, low); new = new[new]
        if (new == root).all(): return np.unique(root, return_inverse=True)[1]
        root = new


for turn in range(14):                                                           # crumbs join a neighbour
    isl = islands(label); size = np.bincount(isl); small = size[isl] < (60 if which in SKIN else 10); cut = label[A] != label[B]; a = np.concatenate((A[cut], B[cut])); b = np.concatenate((B[cut], A[cut])); k = small[a] & (size[isl[b]] > size[isl[a]]) & (slot[a] == slot[b])
    if not k.any(): break
    vote = {}
    for i, l in zip(isl[a[k]], label[b[k]]): vote.setdefault(i, []).append(l)
    to = np.full(len(size), -1); 
    for i, l in vote.items(): to[i] = np.bincount(l).argmax()
    m = to[isl] >= 0; label = label.copy(); label[m] = to[isl][m]
isl = islands(label); seam = np.zeros(len(me.edges), bool); seam[E[(label[A] != label[B]) | (slot[A] != slot[B])]] = True; me.edges.foreach_set("use_seam", seam); me.update(); print("patches", isl.max() + 1, round(time.time() - T, 1), flush=True)
bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.unwrap(method="MINIMUM_STRETCH", fill_holes=True, no_flip=True, iterations=12, margin=.001); print("unwrapped", round(time.time() - T, 1), flush=True)
bpy.ops.uv.average_islands_scale(); bpy.ops.object.mode_set(mode="OBJECT")
# a patch that folded over itself is laid down flat instead, as seen from its own direction
uv = np.zeros(nf * 6, np.float32); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2).astype(np.float64); k = isl.max() + 1
def signed(uv): x, y = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]; return (x[:, 0] * y[:, 1] - x[:, 1] * y[:, 0]) / 2
s = signed(uv); w = area[:, 0]; plus, minus = np.bincount(isl, np.maximum(s, 0), k), np.bincount(isl, np.maximum(-s, 0), k); whole = np.bincount(isl, w, k); dens = np.abs(s) / (w + 1e-12); mean = (plus + minus) / whole; thin = np.bincount(isl, w * (dens < mean[isl] * .12), k) / whole; bad = (np.minimum(plus, minus) > .006 * (plus + minus)) | (thin > .03) | ~np.isfinite(mean)
# every patch gets the room of its true size; what is out of shape is laid flat, and what then lies on top of something else becomes a patch of its own
def spread_of(v): lo, hi = np.full((k, v.shape[-1]), np.inf), np.full((k, v.shape[-1]), -np.inf); j = np.repeat(isl, 3); v = v.reshape(-1, v.shape[-1]); np.minimum.at(lo, j, v); np.maximum.at(hi, j, v); return lo, hi
def true_size(uv): got = np.bincount(isl, np.abs(signed(uv)), k); lo, hi = spread_of(uv); return (uv - ((lo + hi) / 2)[isl][:, None]) * np.sqrt(whole / np.maximum(got, 1e-14))[isl][:, None, None]
def wild(uv): lo, hi = spread_of(uv); a, b = spread_of(co[tri].astype(np.float64)); return np.linalg.norm(hi - lo, axis=1) > 2.6 * (np.linalg.norm(b - a, axis=1) + 1e-9)
import unfold; uv = true_size(np.where(np.isfinite(uv), uv, 0)); odd = wild(uv); before = len(np.unique(unfold.pairs(uv, isl)[0])); isl, flat, hit = unfold.split(uv, isl, bad | odd, co[tri].astype(np.float64), real, w, A, B); uv[hit] = flat[hit]; k = isl.max() + 1; whole = np.bincount(isl, w, k); uv = true_size(uv); rest = wild(uv); uv[rest[isl]] = flat[rest[isl]]; lo, hi = spread_of(uv); uv -= ((lo + hi) / 2)[isl][:, None]          # seen from the edge a patch has hardly any area: it keeps its real measures
print("LAYOUT split: triangles on top of others before", before, "| out of shape", int(odd.sum()), "now", int(wild(uv).sum()), "| patches now", k, "| laid flat", int(hit.sum()), "|", round(time.time() - T, 1), "s", flush=True); me.uv_layers[0].data.foreach_set("uv", uv.astype(np.float32).ravel())
# what nobody sees gets less room, what everybody looks at gets more
from mathutils.bvhtree import BVHTree; from mathutils import Vector
P, F = [co], [tri]
for other in [f[4:-6] for f in sorted(os.listdir(HERE)) if f.startswith("low-") and f.endswith(".blend")] if which != "arms" else []:
    if other == which: continue
    with bpy.data.libraries.load(f"{HERE}/low-{other}.blend") as (src, dst): dst.meshes = [other]
    m = dst.meshes[0]; c = np.zeros(len(m.vertices) * 3, np.float32); m.vertices.foreach_get("co", c); v = np.zeros(len(m.loops), np.int32); m.loops.foreach_get("vertex_index", v); F.append(v.reshape(-1, 3) + sum(len(p) for p in P)); P.append(c.reshape(-1, 3))
tree = BVHTree.FromPolygons(np.vstack(P).tolist(), np.vstack(F).tolist(), all_triangles=True); mid = co[tri].mean(1); rng = np.random.default_rng(1); pick = rng.permutation(nf)[:30000]; seen = np.zeros(nf); tries = np.zeros(nf)
for i in pick:
    d = Vector(real[i] * .9 + (lambda r: r / np.linalg.norm(r))(rng.normal(size=3)) * .8).normalized(); hit = tree.ray_cast(Vector(mid[i] + real[i] * .0008), d, .35); seen[i] = hit[0] is None; tries[i] = 1
k = isl.max() + 1; have = np.bincount(isl, tries, k); share = np.where(have > 0, np.bincount(isl, seen, k) / np.maximum(have, 1), .5); size = .30 + .70 * np.clip(share / .45, 0, 1); z = np.bincount(isl, mid[:, 2] * area[:, 0], k) / np.bincount(isl, area[:, 0], k); px = np.bincount(isl, mid[:, 0] * area[:, 0], k) / np.bincount(isl, area[:, 0], k)
size = np.maximum(size, .22)
if which == "body": size = size * np.where((z > 1.18) & (z < 1.46) & (px > .07), 1.35, 1)             # the human arms are looked at closely
uv = np.zeros(nf * 6, np.float32); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2); c = np.stack([np.bincount(isl, uv[:, :, i].mean(1), k) / np.bincount(isl, minlength=k) for i in (0, 1)], 1); uv = (uv - c[isl][:, None]) * size[isl][:, None, None] + c[isl][:, None]; me.uv_layers[0].data.foreach_set("uv", uv.astype(np.float32).ravel()); print("room given", round(time.time() - T, 1), flush=True)
bpy.context.scene.tool_settings.use_uv_select_sync = False
for i, m in enumerate(me.materials):
    if m.name.startswith("glow"): continue
    sel = slot == i; bpy.ops.object.mode_set(mode="OBJECT"); me.polygons.foreach_set("select", sel); me.update(); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_mode(type="FACE"); bpy.ops.object.mode_set(mode="OBJECT"); me.polygons.foreach_set("select", sel); bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=.0009, shape_method="CONCAVE"); print("packed", m.name, round(time.time() - T, 1), flush=True)
bpy.ops.object.mode_set(mode="OBJECT")
uv = np.zeros(nf * 6, np.float32); me.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 3, 2); x, y = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]; a = (x[:, 0] * y[:, 1] - x[:, 1] * y[:, 0]) / 2; dots = np.sqrt(np.abs(a) / (area[:, 0] + 1e-12)) * 4096 / 1000; vis = share[isl] > .25
for i, m in enumerate(me.materials):
    s = slot == i
    if s.any() and not m.name.startswith("glow"): w = area[:, 0] * s * vis; o_ = np.argsort(dots); c = np.cumsum(w[o_]) / w.sum(); print("LAYOUT", m.name, "used", round(float(np.abs(a[s]).sum()), 3), "| patches", len(np.unique(isl[s])), "| on top of others", len(np.unique(unfold.pairs(uv[s].astype(np.float64), np.zeros(int(s.sum()), np.int64))[0])), "of", int(s.sum()), "| dots per mm where seen: low", round(float(dots[o_][np.searchsorted(c, .05)]), 2), "middle", round(float(dots[o_][np.searchsorted(c, .5)]), 2), "|", round(time.time() - T, 1), "s", flush=True)
bpy.ops.wm.save_mainfile(compress=True)
