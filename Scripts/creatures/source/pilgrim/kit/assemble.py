"""One figure from everything: light model, bones, weights, clips, pictures. assemble.py FOLDER NAME [fbx]  -> FOLDER/<name>.blend (and .fbx)
For the Pilgrim the bound model comes from rig.py (pilgrim.blend is its input too)."""
import sys, os, ast, time, json; import bpy, numpy as np
folder, name, *more = sys.argv[sys.argv.index("--") + 1:]; folder = os.path.abspath(folder); KIT = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [folder, os.path.dirname(KIT)]; T = time.time(); C = bpy.context; FPS = 30; GAME = {"Pilgrim": "Stalker", "Crawler": "Spider", "Giant": "Teuthisan"}[name]


def coords(o): c = np.zeros(len(o.data.vertices) * 3, np.float32); o.data.vertices.foreach_get("co", c); return c.reshape(-1, 3)
def parts_of(o): p = np.zeros(len(o.data.vertices), np.int32); o.data.attributes["part"].data.foreach_get("value", p); return p, ast.literal_eval(o["parts"])
def bring(n):
    with bpy.data.libraries.load(f"{folder}/low-{n}.blend") as (s, d): d.objects = [n]
    o = d.objects[0]; C.collection.objects.link(o); return o


def weigh(o, W, rig):
    o.vertex_groups.clear(); best = np.argsort(-W, 1)[:, :4]; K = np.zeros_like(W); np.put_along_axis(K, best, np.take_along_axis(W, best, 1), 1); W = K / K.sum(1, keepdims=True); o.parent = rig; [o.modifiers.remove(m) for m in list(o.modifiers)]; m = o.modifiers.new("Armature", "ARMATURE"); m.object = rig
    for i in np.nonzero(W.max(0) > 0)[0]:
        g = o.vertex_groups.new(name=NAMES[i]); ids = np.nonzero(W[:, i] > .002)[0]; r = np.round(W[ids, i], 3)
        for v in np.unique(r): g.add(ids[r == v].tolist(), float(v), "REPLACE")


def crawler():
    import weights as w; from skeleton import ARMS, place
    t, h, a = bring("trunk"), bring("hard"), bring("arms"); out = [(t, w.trunk_skin(coords(t)))]; p, names = parts_of(h); c = coords(h); W = np.zeros((len(c), len(NAMES)), np.float32)
    for i, (n, k, b) in enumerate(names): ids = np.nonzero(p == i)[0]; W[ids] = w.hard(n, b, c[ids])
    out.append((h, W)); p, names = parts_of(a); c = coords(a); who = np.array([int(n[-1]) for n, _, _ in names])[p]; uv = np.zeros(len(a.data.loops) * 2, np.float32); a.data.uv_layers[0].data.foreach_get("uv", uv); uv = uv.reshape(-1, 2); tri = np.zeros(len(a.data.loops), np.int32); a.data.loops.foreach_get("vertex_index", tri); tri = tri.reshape(-1, 3); mat = a.data.materials[0]; V, F, U, WW, n = [], [], [], [], 0
    for k, e in ARMS:                                                                       # eleven arms out of two
        u = w.WHO[k, e]; ids = np.nonzero(who == u)[0]; q = c[ids] - ((0, .5, 0) if u == 2 else (0, 0, 0)); new = np.full(len(c), -1); new[ids] = np.arange(len(ids)); f = np.nonzero(who[tri[:, 0]] == u)[0]; g = new[tri[f]]; L = (f[:, None] * 3 + np.arange(3)); s = -1 if e == "r" else 1
        if s < 0: g, L = g[:, ::-1], L[:, ::-1]
        V.append(place(q, k, s)); F.append(g + n); U.append(uv[L.ravel()]); WW.append(w.to_all(w.arm_skin(q), k, e)); n += len(ids)
    me = bpy.data.meshes.new("arms"); me.from_pydata(np.vstack(V).tolist(), [], np.vstack(F).tolist()); me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.vstack(U).astype(np.float32).ravel()); me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool)); me.materials.append(mat); bpy.data.objects.remove(a); o = bpy.data.objects.new("arms", me); C.collection.objects.link(o); out.append((o, np.vstack(WW))); return out


def giant():
    import weights as w; t, h, s = bring("trunk"), bring("hard"), bring("strands"); out = [(t, w.skin(coords(t)))]
    for o in (h, s):
        p, names = parts_of(o); c = coords(o); W = np.zeros((len(c), len(NAMES)), np.float32)
        for i, (n, k, b) in enumerate(names): ids = np.nonzero(p == i)[0]; W[ids] = w.hard(n, b, c[ids])
        out.append((o, W))
    return out


def dress(m):
    """Colour, roughness, metal, openness and relief from the baked pictures; thin skin lets light through."""
    n = m.name.split(".")[0].split("_")[-1]; m.name = f"{GAME}_{n}"; m.use_nodes = True; t = m.node_tree; t.nodes.clear(); out = t.nodes.new("ShaderNodeOutputMaterial"); b = t.nodes.new("ShaderNodeBsdfPrincipled"); t.links.new(b.outputs[0], out.inputs[0])
    if n == "glow": b.inputs["Base Color"].default_value = (0, 0, 0, 1); b.inputs["Emission Color"].default_value = (.36, .66, 1, 1); b.inputs["Emission Strength"].default_value = 5; return
    def pic(what): x = t.nodes.new("ShaderNodeTexImage"); x.image = bpy.data.images.load(f"{folder}/maps/{n}-{what}.png", check_existing=True); x.image.colorspace_settings.name = "sRGB" if what == "color" else "Non-Color"; return x.outputs[0]
    if not os.path.exists(f"{folder}/maps/{n}-color.png"): print("no pictures yet for", n); return
    x = t.nodes.new("ShaderNodeSeparateColor"); t.links.new(pic("orm"), x.inputs[0]); mix = t.nodes.new("ShaderNodeMix"); mix.data_type = "RGBA"; mix.blend_type = "MULTIPLY"; mix.inputs[0].default_value = .75; t.links.new(pic("color"), mix.inputs[6]); t.links.new(x.outputs[0], mix.inputs[7]); t.links.new(mix.outputs[2], b.inputs["Base Color"]); t.links.new(x.outputs[1], b.inputs["Roughness"]); t.links.new(x.outputs[2], b.inputs["Metallic"])
    if os.path.exists(f"{folder}/maps/{n}-normal.png"): r = t.nodes.new("ShaderNodeNormalMap"); t.links.new(pic("normal"), r.inputs["Color"]); t.links.new(r.outputs[0], b.inputs["Normal"])
    if n in ("body", "head", "trunk", "arm", "arms", "strands"): b.inputs["Subsurface Weight"].default_value = .30; b.inputs["Subsurface Radius"].default_value = (1, .30, .18); b.inputs["Subsurface Scale"].default_value = .008


def quats(R):
    """Turns as quaternions (w, x, y, z), many at once."""
    m = R; t = np.stack((1 + m[..., 0, 0] + m[..., 1, 1] + m[..., 2, 2], 1 + m[..., 0, 0] - m[..., 1, 1] - m[..., 2, 2], 1 - m[..., 0, 0] + m[..., 1, 1] - m[..., 2, 2], 1 - m[..., 0, 0] - m[..., 1, 1] + m[..., 2, 2]), -1); k = t.argmax(-1); a, b, c = m[..., 2, 1] - m[..., 1, 2], m[..., 0, 2] - m[..., 2, 0], m[..., 1, 0] - m[..., 0, 1]; d, e, f = m[..., 1, 0] + m[..., 0, 1], m[..., 0, 2] + m[..., 2, 0], m[..., 2, 1] + m[..., 1, 2]
    Q = np.stack((np.stack((t[..., 0], a, b, c), -1), np.stack((a, t[..., 1], d, e), -1), np.stack((b, d, t[..., 2], f), -1), np.stack((c, e, f, t[..., 3]), -1)), -2); q = np.take_along_axis(Q, k[..., None, None], -2)[..., 0, :]; q = q / np.linalg.norm(q, axis=-1, keepdims=True)
    for i in range(1, len(q)): s = (q[i] * q[i - 1]).sum(-1, keepdims=True) < 0; q[i] = np.where(s, -q[i], q[i])
    return q


def clips(rig):
    from moves import CLIPS
    D = np.load(f"{folder}/clips.npz"); ad = rig.data; rest = np.array([np.array(ad.bones[n].matrix_local) for n in NAMES]); par = PARENT; rig.animation_data_create(); report = []
    for cn, (_, loop) in CLIPS.items():
        M = D[cn].astype(np.float64); M = np.concatenate((M, M[:1])) if loop else M; n = len(M); P = np.tile(np.eye(4), (n, len(NAMES), 1, 1)); P[:, :, :3, :3] = M[:, :, :3, :3] @ rest[None, :, :3, :3]; P[:, :, :3, 3] = M[:, :, :3, 3]; L = np.empty_like(P)
        for i in range(len(NAMES)): L[:, i] = np.linalg.inv(rest[i]) @ P[:, i] if par[i] < 0 else np.linalg.inv(P[:, par[i]] @ (np.linalg.inv(rest[par[i]]) @ rest[i])) @ P[:, i]
        q = quats(L[..., :3, :3]); loc = L[..., :3, 3]; a = bpy.data.actions.new(cn); a.use_fake_user = True; slot = a.slots.new(id_type="OBJECT", name=rig.name); bag = a.layers.new("Layer").strips.new(type="KEYFRAME").channelbag(slot, ensure=True); frames = np.arange(1, n + 1, dtype=np.float32)
        for i, b in enumerate(NAMES):
            for path, v in (("rotation_quaternion", q[:, i]), ("location", loc[:, i])):
                for k in range(v.shape[1]): f = bag.fcurves.new(f'pose.bones["{b}"].{path}', index=k, group_name=b); f.keyframe_points.add(n); x = np.empty(n * 2, np.float32); x[::2] = frames; x[1::2] = v[:, k]; f.keyframe_points.foreach_set("co", x); f.keyframe_points.foreach_set("interpolation", np.ones(n, np.int32)); f.update()
        a.use_frame_range = True; a.frame_start, a.frame_end = 1, n; a.use_cyclic = loop; report.append((cn, n, loop))
        rig.animation_data.action = a; rig.animation_data.action_slot = slot; err = 0                                          # the clip in Blender must be the clip that was worked out
        for f in (1, n // 2, n): C.scene.frame_set(f); got = np.array([np.array(rig.pose.bones[b].head) for b in NAMES]); err = max(err, float(np.abs(got - M[f - 1, :, :3, 3]).max()))
        print("CLIP", cn, n, "largest difference", round(err * 1000, 3), "mm", flush=True); assert err < 1e-3, (cn, err)
    return report


if name == "Pilgrim":
    bpy.ops.wm.open_mainfile(filepath=f"{folder}/pilgrim.blend"); from skeleton import NAMES, PARENT, HEAD, TAIL; rig = bpy.data.objects["Pilgrim_Rig"]; obs = [bpy.data.objects[n] for n in ("body", "armor", "cloth")]; [bpy.data.actions.remove(a) for a in list(bpy.data.actions)]
else:
    [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]; from skeleton import NAMES, PARENT, HEAD, TAIL; ad = bpy.data.armatures.new(name); rig = bpy.data.objects.new(name + "_Rig", ad); C.collection.objects.link(rig); C.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode="EDIT")
    for i, n in enumerate(NAMES): b = ad.edit_bones.new(n); b.head, b.tail = HEAD[i], TAIL[i]; b.parent = ad.edit_bones[NAMES[PARENT[i]]] if PARENT[i] >= 0 else None
    bpy.ops.object.mode_set(mode="OBJECT"); obs = []
    for o, W in {"Crawler": crawler, "Giant": giant}[name](): assert np.allclose(W.sum(1), 1, atol=.02), (o.name, float(W.sum(1).min())); weigh(o, W, rig); obs.append(o)
print("bound", round(time.time() - T, 1), flush=True)
for o in obs:
    for m in o.data.materials: dress(m)
if name == "Pilgrim":                                                                          # where the rifle sits: x along the barrel, z up
    from moves import rifle; a_ = np.eye(3); g_ = np.array((.2, -.1, 1.)); w_, H_, _ = rifle(None, 0, g_, a_)["r"]; h_ = HEAD[NAMES.index("hand_r")]; at = h_ + H_.T @ (g_ - w_); C.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode="EDIT"); b = rig.data.edit_bones.new("HandGrip_R"); b.head = at; b.tail = at + H_.T @ np.array((0, .08, 0)); b.align_roll(H_.T @ np.array((0, 0, 1.))); b.parent = rig.data.edit_bones["hand_r"]; b.use_deform = False; bpy.ops.object.mode_set(mode="OBJECT")
C.scene.render.fps = FPS; [setattr(b, "rotation_mode", "QUATERNION") for b in rig.pose.bones]; got = clips(rig); rig.animation_data.action = bpy.data.actions["Idle"]; C.scene.frame_set(1); P = f"{folder}/{name}"; bpy.ops.wm.save_as_mainfile(filepath=P + ".blend", compress=True)
faces = {o.name: len(o.data.polygons) for o in obs}; print("ASSEMBLED", name, faces, sum(faces.values()), "triangles", len(NAMES), "bones", got, round(time.time() - T, 1), "s", flush=True)
q_, t_, u_, m_, i_, w_, n_ = [], [], [], [], [], [], 0                                       # the same figure for kit/solid.py, which draws it painted in seconds
for o in obs:
    me = o.data; c = coords(o); l = np.zeros(len(me.loops), np.int32); me.loops.foreach_get("vertex_index", l); u = np.zeros(len(me.loops) * 2, np.float32); me.uv_layers[0].data.foreach_get("uv", u); k = np.zeros(len(me.polygons), np.int32); me.polygons.foreach_get("material_index", k); gi, gw = np.zeros((len(c), 4), np.int32), np.zeros((len(c), 4), np.float32); at = [NAMES.index(g.name) for g in o.vertex_groups]
    for j, v in enumerate(me.vertices):
        for e, g in enumerate(list(v.groups)[:4]): gi[j, e] = at[g.group]; gw[j, e] = g.weight
    q_.append(c); t_.append(l.reshape(-1, 3) + n_); u_.append(u.reshape(-1, 3, 2)); m_.append(np.array([m.name.split("_")[-1] for m in me.materials])[k]); i_.append(gi); w_.append(gw / np.maximum(gw.sum(1, keepdims=True), 1e-6)); n_ += len(c)
np.savez_compressed(f"{folder}/figure.npz", p=np.vstack(q_), t=np.vstack(t_), uv=np.vstack(u_), m=np.concatenate(m_), i=np.vstack(i_), w=np.vstack(w_)); print("figure.npz", n_, "points", round(time.time() - T, 1), "s", flush=True)
if "fbx" in more:
    [o.select_set(o in obs or o is rig) for o in C.scene.objects]; C.view_layer.objects.active = rig; bpy.ops.export_scene.fbx(filepath=P + ".fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="FACE", use_tspace=True, add_leaf_bones=False, use_armature_deform_only=False, bake_anim=True, bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0., path_mode="STRIP"); print("FBX", os.path.getsize(P + ".fbx") // 1024, "KB", round(time.time() - T, 1), "s", flush=True)
