"""Binds the model to its bones and makes one figure of it: pilgrim.blend, and bound.npz for quick looks."""
import sys, os, ast, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE); import bpy, numpy as np
from mathutils import Vector; from skeleton import B, NAMES, I, HEAD, TAIL, STRIPS
from body import J, COLLAR, fingers, toes, small_fingers
T = time.time(); [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]; C = bpy.context; obs = {}
for n in ("body", "armor", "cloth"):
    with bpy.data.libraries.load(f"{HERE}/low-{n}.blend") as (s, d): d.objects = [n]
    o = d.objects[0]; C.collection.objects.link(o); obs[n] = o; [setattr(m, "name", "M_Pilgrim_" + m.name.split(".")[0]) for m in o.data.materials]
ad = bpy.data.armatures.new("Pilgrim"); rig = bpy.data.objects.new("Pilgrim_Rig", ad); C.collection.objects.link(rig); C.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode="EDIT")
for n in NAMES: b = ad.edit_bones.new(n); b.head, b.tail = B[n][1], B[n][2]; b.parent = ad.edit_bones[B[n][0]] if B[n][0] else None; b.use_deform = not (n == "root" or n.startswith(("cloth", "blade", "jaw")))
bpy.ops.object.mode_set(mode="OBJECT"); o = obs["body"]; nv = len(o.data.vertices); W = np.zeros((nv, len(NAMES)), np.float32)
from mathutils.bvhtree import BVHTree; from mathutils.interpolate import poly_3d_calc
import pickle; p_, t_, q_, a_ = pickle.load(open(f"{HERE}/parts-flesh.pkl", "rb"))[0][3]; me = bpy.data.meshes.new("helper"); me.from_pydata(p_.tolist(), [], q_.tolist() + t_.tolist()); h_ = bpy.data.objects.new("helper", me); C.collection.objects.link(h_)          # a simple closed body takes the warmth of the bones and hands it on
m = h_.modifiers.new("r", "REMESH"); m.mode = "VOXEL"; m.voxel_size = .0060; C.view_layer.objects.active = h_; bpy.ops.object.modifier_apply(modifier="r"); m = h_.modifiers.new("d", "DECIMATE"); m.ratio = .35; bpy.ops.object.modifier_apply(modifier="d"); print("helper", len(h_.data.vertices), round(time.time() - T, 1), flush=True)
import warm; hp = np.zeros(len(h_.data.vertices) * 3, np.float32); h_.data.vertices.foreach_get("co", hp); hp = hp.reshape(-1, 3); h_.data.calc_loop_triangles(); ht = np.zeros(len(h_.data.loop_triangles) * 3, np.int32); h_.data.loop_triangles.foreach_get("vertices", ht); ht = ht.reshape(-1, 3); use = np.array([i for i, n in enumerate(NAMES) if ad.bones[n].use_deform]); ends = np.array([n.endswith("_r") - n.endswith("_l") * 1 for n in NAMES])[use]; ok = ~((hp[:, 1:2] > .004) & (ends == 1) | (hp[:, 1:2] < -.004) & (ends == -1)); import hashlib; key = hashlib.md5(hp.tobytes() + HEAD.tobytes() + TAIL.tobytes()).hexdigest(); keep = f"{HERE}/warm.npz"; old = np.load(keep) if os.path.exists(keep) else None; w_, n_ = (old["w"], 0) if old is not None and str(old["key"]) == key else warm.spread(hp, ht, HEAD[use], TAIL[use], ok); np.savez(keep, w=w_, key=key); HW = np.zeros((len(hp), len(NAMES)), np.float32); HW[:, use] = w_
print("warmth spread in", n_, "rounds", round(time.time() - T, 1), "s", flush=True); hc = [v.co.copy() for v in h_.data.vertices]; hf = ht.tolist(); tree = BVHTree.FromPolygons(hc, hf)
for v in o.data.vertices:
    at, _, f, _ = tree.find_nearest(v.co); ids = hf[f]; W[v.index] = np.dot(poly_3d_calc([hc[i] for i in ids], at), HW[list(ids)])
bpy.data.objects.remove(h_)
co = np.zeros(nv * 3, np.float32); o.data.vertices.foreach_get("co", co); co = co.reshape(-1, 3); print("without bone:", int((W.sum(1) < .01).sum()))
S = lambda v, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((v - a) / (b - a), 0, 1)); col = lambda f: np.array([bool(f(n)) for n in NAMES]); x, y, z = co.T


def seg(p, a, b): e = b - a; t = np.clip((p - a) @ e / (e @ e), 0, 1); return np.linalg.norm(p - a - t[:, None] * e, axis=1), t


small = col(lambda n: n.startswith("small")); limb = lambda s: col(lambda n: n.endswith("_" + s)); W[np.ix_(y > .004, limb("r"))] = 0; W[np.ix_(y < -.004, limb("l"))] = 0; q = co * (1, 0, 1) + np.abs(co) * (0, 1, 0)
d = np.full(nv, 9.); far = np.zeros(nv)
for k, (a, b) in enumerate((("sarm", "selbow"), ("selbow", "shand"), ("shand", "shand_end"))): e, t = seg(q, J[a], J[b]); n = e < d; d[n] = e[n]; far[n] = k + t[n]
W[np.ix_(d > .042, small)] = 0; own = (d < .030) & (far > .22) & (x > .065) & (z < 1.46); W[np.ix_(own, ~small)] *= np.where(far[own] > .4, 0, .3)[:, None]
lost = W.sum(1) < 1e-4                                                                                # whoever lost everything takes the nearest bone
if lost.any():
    ids = [i for i, n in enumerate(NAMES) if ad.bones[n].use_deform]; D = np.stack([seg(co[lost], HEAD[i], TAIL[i])[0] for i in ids], 1); W[np.nonzero(lost)[0], np.array(ids)[D.argmin(1)]] = 1
W /= W.sum(1, keepdims=True); ed = np.zeros(len(o.data.edges) * 2, np.int32); o.data.edges.foreach_get("vertices", ed); ed = ed.reshape(-1, 2); hand = (np.linalg.norm(q - J["hand"], axis=1) < .28) | own
for _ in range(3): M = W.copy(); c = np.ones(nv); np.add.at(M, ed[:, 0], W[ed[:, 1]]); np.add.at(M, ed[:, 1], W[ed[:, 0]]); np.add.at(c, ed.ravel(), 1); M /= c[:, None]; W = np.where(hand[:, None], W, M)
# jaw and skull
h, j = I["head"], I["jaw"]; top = S(z, 1.665, 1.700) * S(x, -.06, .03) * (np.abs(y) < .11); top = np.maximum(top, ((z > 1.655) & (x > .13)) * 1.); W *= (1 - top)[:, None]; W[:, h] += top
open_ = S(z, 1.6825, 1.6500) * S(x, .100, .142) * S(z, 1.588, 1.612) * (np.abs(y) < .09); inner = (x > .125) & (z < 1.6605) & (z > 1.6); open_ = np.where(inner & (x > .155), S(z, 1.588, 1.608), open_); W *= (1 - open_)[:, None]; W[:, j] += open_
near = S(np.min([seg(q, a, b)[0] - r for a, b, r in zip(COLLAR[0], COLLAR[0][1:], COLLAR[1])], axis=0), .012, .002); W *= (1 - near)[:, None]; W[:, I["spine3"]] += near          # what has grown into the collar stays with it
best = np.argsort(-W, axis=1)[:, :4]; K = np.zeros_like(W); np.put_along_axis(K, best, np.take_along_axis(W, best, 1), 1); W = K / K.sum(1, keepdims=True); WW = {"body": W}


def pieces(o, ids):
    """Numbers the separate pieces among these points."""
    e = np.zeros(len(o.data.edges) * 2, np.int32); o.data.edges.foreach_get("vertices", e); e = e.reshape(-1, 2); n = np.full(len(o.data.vertices), -1); n[ids] = np.arange(len(ids)); e = n[e]; e = e[(e >= 0).all(1)]; w = np.arange(len(ids))
    while True:
        low = np.minimum(w[e[:, 0]], w[e[:, 1]]); new = w.copy(); np.minimum.at(new, e[:, 0], low); np.minimum.at(new, e[:, 1], low)
        if (new == w).all(): return w
        w = new


def side(n, s): return f"{n}_{s}"


o = obs["armor"]; names = ast.literal_eval(o["parts"]); part = np.zeros(len(o.data.vertices), np.int32); o.data.attributes["part"].data.foreach_get("value", part); W = np.zeros((len(part), len(NAMES)), np.float32)
def give(ids, **w):
    for n, v in w.items(): W[ids, I[n]] = v
def run_of(ids, sizes, owners):
    k = 0
    for s in ("l", "r"):
        for size, own in zip(sizes, owners): give(ids[k:k + size], **{(f"{own}_{s}" if f"{own}_{s}" in I else own): 1}); k += size
    assert k == len(ids), (k, len(ids))
for i, (n, kind, bone) in enumerate(names):
    ids = np.nonzero(part == i)[0]
    if n == "teeth": me_ = o.data; cc = np.zeros(len(me_.vertices) * 3, np.float32); me_.vertices.foreach_get("co", cc); cc = cc.reshape(-1, 3)[ids]; who = pieces(o, ids); [give(ids[who == k], **{"head" if cc[who == k, 2].mean() > 1.6608 else "jaw": 1}) for k in np.unique(who)]
    elif n == "claws":                                                                                # every claw moves exactly like the skin it grows out of
        me_ = o.data; cc = np.zeros(len(me_.vertices) * 3, np.float32); me_.vertices.foreach_get("co", cc); cc = cc.reshape(-1, 3)[ids]; k = 0
        for s_ in ("l", "r"):
            for size in [9 * 12 + 2] * 5 + [10 * 12 + 2] * 4 + [6 * 10 + 2] * 5: root_ = cc[k:k + 10].mean(0); W[ids[k:k + size]] = WW["body"][np.argsort(np.linalg.norm(co - root_, axis=1))[:12]].mean(0); k += size
        assert k == len(ids)
    elif n == "blades":
        me_ = o.data; cc = np.zeros(len(me_.vertices) * 3, np.float32); me_.vertices.foreach_get("co", cc); cc = cc.reshape(-1, 3)[ids]; who = pieces(o, ids); B5 = [f"blade{k + 1}_{s}" for k in range(5) for s in "lr"]
        for k in np.unique(who): m_ = cc[who == k].mean(0); give(ids[who == k], **{min(B5, key=lambda b: seg(m_[None], HEAD[I[b]], TAIL[I[b]])[0][0]): 1})
    elif n.startswith("shoulder"): give(ids, **{side("upperarm", n[-1]): .55, side("clavicle", n[-1]): .45})
    elif n.startswith("upperarm"): give(ids, **{side("upperarm", n[-1]): .9, side("clavicle", n[-1]): .1})
    elif n.startswith("thigh"): give(ids, **{side("thigh", n[-1]): .9, "pelvis": .1})
    else: give(ids, **{bone: 1})
WW["armor"] = W; o = obs["cloth"]; names = ast.literal_eval(o["parts"]); part = np.zeros(len(o.data.vertices), np.int32); o.data.attributes["part"].data.foreach_get("value", part); c = np.zeros(len(part) * 3, np.float32); o.data.vertices.foreach_get("co", c); c = c.reshape(-1, 3); W = np.zeros((len(part), len(NAMES)), np.float32)
for i, (n, kind, bone) in enumerate(names):
    ids = np.nonzero(part == i)[0]; u = (1.040 - c[ids, 2]) / STRIPS[n[6:]][1] * 4 - .5; a = np.clip(np.floor(u), 0, 3).astype(int); b = np.clip(a + 1, 0, 3); f = np.clip(u - a, 0, 1); k = np.array([I[f"{n}{m + 1}"] for m in range(4)]); np.add.at(W, (ids, k[a]), 1 - f); np.add.at(W, (ids, k[b]), f)
WW["cloth"] = W; P, F, V_, M_ = [], [], [], []; base = 0
for n, o in obs.items():
    o.vertex_groups.clear(); W = WW[n]; assert np.allclose(W.sum(1), 1, atol=1e-3), n; o.parent = rig; [o.modifiers.remove(m) for m in list(o.modifiers)]; m = o.modifiers.new("Armature", "ARMATURE"); m.object = rig
    for i in np.nonzero(W.max(0) > 0)[0]:
        g = o.vertex_groups.new(name=NAMES[i]); ids = np.nonzero(W[:, i] > .002)[0]; w = W[ids, i]; r = np.round(w, 3)
        for v in np.unique(r): g.add(ids[r == v].tolist(), float(v), "REPLACE")
    c = np.zeros(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", c); t = np.zeros(len(o.data.loops), np.int32); o.data.loops.foreach_get("vertex_index", t); mi = np.zeros(len(o.data.polygons), np.int32); o.data.polygons.foreach_get("material_index", mi); P.append(c.reshape(-1, 3)); F.append(t.reshape(-1, 3) + base); base += len(c) // 3; V_.append(W); M_ += [o.data.materials[k].name.split("_")[-1] for k in mi]
W = np.vstack(V_); idx = np.argsort(-W, 1)[:, :4]; np.savez(f"{HERE}/bound.npz", p=np.vstack(P), t=np.vstack(F), i=idx.astype(np.int16), w=np.take_along_axis(W, idx, 1), m=np.array(M_)); [setattr(ad.bones[n], "use_deform", n != "root") for n in NAMES]
bpy.ops.wm.save_as_mainfile(filepath=f"{HERE}/pilgrim.blend", compress=True); print("BOUND", sum(len(o.data.vertices) for o in obs.values()), "points,", sum(len(o.data.polygons) for o in obs.values()), "triangles,", len(NAMES), "bones", round(time.time() - T, 1), "s")
