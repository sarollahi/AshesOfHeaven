"""Inside Blender: films the Hound in a dark tunnel. film.py -- <shot a|b|still> <folder> <w> <h> <samples> <from> <to> [every]
Pictures that exist already are left alone, so the work can be split and continued."""
import sys, os, time, math, copy; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bpy, numpy as np, look, move
from move import Pose, keys, ease
from mathutils import Vector
A = sys.argv[sys.argv.index("--") + 1:]; SHOT, OUT = A[0], A[1]; W, H, S, F0, F1 = (int(x) for x in A[2:7]); EVERY = int(A[7]) if len(A) > 7 else 1; FPS = 24; t0 = time.time(); os.makedirs(OUT, exist_ok=True)


def between(a, b, k):
    """A pose between two poses."""
    p = Pose(); mid = lambda x, y: [mid(i, j) for i, j in zip(x, y)] if isinstance(x, (list, tuple)) else x + (y - x) * k
    for n in vars(p): setattr(p, n, mid(getattr(a, n), getattr(b, n)))
    return p


loop = lambda clip, t: move.CLIPS[clip][1](t % move.CLIPS[clip][0], (t % move.CLIPS[clip][0]) / move.CLIPS[clip][0])


def shot_a(t):                                                              # close: it listens, turns to us, the face begins to open
    p = loop("Idle", 1.0 + t * 0.9); k = keys(t, (1.9, 0), (2.25, 1)); shake = (math.sin(t * 75) + math.sin(t * 101)) * 0.5 * k; g = keys(t, (1.95, 0), (2.10, 16), (2.25, 9), (2.60, 46), (3.0, 58)) ; p.face = [max(p.face[0], g) + 1.5 * shake, max(p.face[1], g) - 1.5 * shake]; p.head = [p.head[0] * (1 - 0.7 * k) + 2 * shake, p.head[1] - 3 * k, p.head[2] * (1 - k) + 2 * shake]; return p, 0.0


RUN = 1.35
def shot_b(t):                                                              # it comes out of the dark, bounds, rears up before the camera and strikes
    x = -7.6 + 4.9 * min(t, RUN) + 0.25 * ease((t - RUN) / 0.45) * (t > RUN); a, b = loop("Run", t + 0.25), move.attack(max(t - RUN, 0) * 0.92 + 0.10, 0); return between(a, b, ease((t - RUN + 0.06) / 0.20)), x


bpy.ops.wm.open_mainfile(filepath=os.path.join(HERE, "made", "hound.blend")); rig = bpy.data.objects["Hound"]; sc = bpy.context.scene; sc.render.fps = FPS; puppet = move.Body(rig); puppet.last = {}
act = bpy.data.actions.new("Film"); rig.animation_data_create(); rig.animation_data.action = act; rule = shot_b if SHOT == "b" else shot_a
for f in range(F0 - 1, F1 + 2): p, x = rule(f / FPS); puppet.key(puppet.put(p), f); rig.location = (x, 0, 0); rig.keyframe_insert("location", frame=f)
HEAD = {}
for f in range(F0 - 1, F1 + 2): sc.frame_set(f); HEAD[f] = tuple(rig.matrix_world @ rig.pose.bones["head"].matrix.translation)


def concrete(name, color, rough, wet=0.0, scale=1.6):
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; co = t.nodes.new("ShaderNodeTexCoord"); link = t.links.new
    n, d = t.nodes.new("ShaderNodeTexNoise"), t.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = scale; d.inputs["Scale"].default_value = scale * 14
    for x in (n, d): x.inputs["Detail"].default_value = 9; link(co.outputs["Object"], x.inputs["Vector"])
    ramp = t.nodes.new("ShaderNodeValToRGB"); ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = 0.36, 0.68; ramp.color_ramp.elements[0].color = (*[c * 0.28 for c in color], 1); ramp.color_ramp.elements[1].color = (*color, 1); link(n.outputs[0], ramp.inputs[0]); link(ramp.outputs[0], b.inputs["Base Color"])
    r = t.nodes.new("ShaderNodeMapRange"); r.inputs["From Min"].default_value, r.inputs["From Max"].default_value = 0.43, 0.58; r.inputs["To Min"].default_value, r.inputs["To Max"].default_value = (0.04 if wet else rough * 0.7), rough; link(n.outputs[0], r.inputs[0]); link(r.outputs[0], b.inputs["Roughness"])
    u = t.nodes.new("ShaderNodeBump"); u.inputs["Strength"].default_value = 0.55; u.inputs["Distance"].default_value = 0.012; link(d.outputs[0], u.inputs["Height"]); link(u.outputs[0], b.inputs["Normal"]); return m


def box(at, size, m, turn=(0, 0, 0)): bpy.ops.mesh.primitive_cube_add(size=1, location=at, rotation=turn); o = bpy.context.object; o.scale = size; bpy.ops.object.transform_apply(location=False, rotation=False); w = o.modifiers.new("b", "BEVEL"); w.width = 0.018; w.segments = 2; o.data.materials.append(m); return o
def pipe(y, z, r, m): bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=26, location=(-6, y, z), rotation=(0, math.pi / 2, 0), vertices=24); bpy.ops.object.shade_smooth(); bpy.context.object.data.materials.append(m)


wall, floor, iron = concrete("wall", (0.115, 0.115, 0.118), 0.8), concrete("floor", (0.050, 0.050, 0.052), 0.55, 1.0, 0.9), concrete("iron", (0.060, 0.045, 0.038), 0.5, 0, 5)
box((-6, 0, -0.25), (26, 7, 0.5), floor); rnd = np.random.default_rng(3)
for s in (-1, 1): box((-6, s * 2.55, 1.6), (26, 0.3, 3.4), wall); pipe(s * 2.25, 2.35, 0.09, iron); pipe(s * 2.28, 2.08, 0.055, iron); pipe(s * 2.27, 0.30, 0.07, iron)
box((-6, 0, 3.25), (26, 5.4, 0.3), wall)
for i in range(13):
    x = 5.2 - 1.9 * i
    for s in (-1, 1): box((x, s * 2.25, 1.5), (0.32, 0.42, 3.2), wall); box((x, s * 1.80, 2.72), (0.30, 0.9, 0.26), wall, (s * 0.62, 0, 0))
    box((x, 0, 2.98), (0.34, 4.6, 0.30), wall)
for i in range(46): r = rnd.uniform(0.02, 0.11); box((rnd.uniform(-13, 2.0), rnd.choice((-1, 1)) * rnd.uniform(1.15, 2.1), r * 0.4), (r * 2, r * 1.5, r), wall, tuple(rnd.uniform(0, 1.2, 3)))
look.stage(S, (W, H)); sc.cycles.max_bounces = 4; sc.cycles.use_adaptive_sampling = True; sc.cycles.adaptive_threshold = 0.04; sc.render.use_persistent_data = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.0012, 0.0016, 0.0022, 1); sc.view_settings.look = "AgX - Medium High Contrast"
sc.render.use_motion_blur = SHOT == "b" and "STILL" not in os.environ; sc.render.motion_blur_shutter = 0.35; COLD, RED, WARM = (0.50, 0.70, 1.0), (1.0, 0.085, 0.03), (1, 0.72, 0.48)


def camera(places, lens, stop, focus):
    c = bpy.data.cameras.new("film"); c.lens = lens; o = bpy.data.objects.new("film", c); bpy.context.collection.objects.link(o); c.dof.use_dof = True; c.dof.aperture_fstop = stop; aim = bpy.data.objects.new("focus", None); bpy.context.collection.objects.link(aim); c.dof.focus_object = aim; o.rotation_mode = "QUATERNION"
    for f in range(F0 - 1, F1 + 2):
        t = f / FPS; at, to = places(t); o.location = at; o.rotation_quaternion = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y"); aim.location = focus(t, to)
        for x, n in ((o, "location"), (o, "rotation_quaternion"), (aim, "location")): x.keyframe_insert(n, frame=f)
    sc.camera = o


if SHOT == "b":
    def places(t): k = keys(t, (0, 0), (RUN, 0.2), (RUN + 0.45, 1), (2.4, 1)); hit = max(0, t - RUN - 0.44); j = 0.035 * math.exp(-7 * hit) * (hit > 0); q = j * math.sin(t * 90); return (2.55 - 0.15 * t + 0.10 * k, 0.50 + q, 0.48 + q * 0.6), (HEAD[round(t * FPS)][0], HEAD[round(t * FPS)][1] * 0.6 + q, (0.62 + 0.10 * k) * (1 - 0.72 * k) + 0.72 * k * (HEAD[round(t * FPS)][2] - 0.06))
    camera(places, 30, 4.0, lambda t, to: (HEAD[round(t * FPS)][0] + 0.10, HEAD[round(t * FPS)][1], HEAD[round(t * FPS)][2]))
    look.lamp((-9.5, 0.3, 2.6), (-4, 0, 0.6), 900, 1.1, COLD); look.lamp((-4.6, -1.7, 2.75), (-4.2, 0, 0.5), 120, 0.35, COLD); look.lamp((-0.6, -1.9, 2.65), (0.1, 0, 0.9), 190, 0.35, COLD); look.lamp((-0.9, 2.0, 1.9), (0.1, 0, 0.8), 95, 0.3, COLD); look.lamp((1.9, 1.7, 0.35), (0.3, 0, 0.9), 34, 0.4, RED); look.lamp((2.9, -1.3, 1.9), (0.4, 0, 1.0), 30, 0.6, WARM)
else:
    def places(t): k = ease(t / 3.2); return (1.78 - 0.20 * k, 0.40 - 0.24 * k, 0.72 + 0.03 * k), (0.60, 0.0, 0.775)
    camera(places, 66, 8.0, lambda t, to: (0.72 - 0.11 * keys(t, (2.1, 0), (2.7, 1)), 0.03, 0.80)); look.lamp((-1.3, -1.5, 2.1), (0.5, 0, 0.8), 170, 0.35, COLD); look.lamp((-0.5, 1.9, 1.5), (0.55, 0, 0.8), 105, 0.3, COLD); look.lamp((1.35, 1.15, 1.55), (0.66, 0, 0.78), 13, 0.30, WARM); look.lamp((1.25, -1.25, 0.25), (0.6, 0, 0.75), 11, 0.3, RED); look.lamp((-7.0, 0, 2.6), (-3, 0, 0.5), 300, 1.0, COLD)
print("FILM ready", round(time.time() - t0, 1), "s", flush=True)
for f in range(F0, F1 + 1, EVERY):
    path = os.path.join(OUT, f"{SHOT}_{f:04d}.png")
    if os.path.exists(path): continue
    sc.frame_set(f); sc.render.filepath = path + ".part.png"; bpy.ops.render.render(write_still=True); os.replace(path + ".part.png", path); print("FILM", SHOT, f, round(time.time() - t0, 1), "s", flush=True)
