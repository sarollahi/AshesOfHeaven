"""Pictures of a finished figure in a dark wet hall. shoot.py FOLDER NAME OUT WIDTH SAMPLES VIEW[:Clip:frame] ...   or   film:VIEW:Clip:first-last[/step]
In a film the figure really walks and runs, at its own speed: the hall passes by. Clips that repeat may be filmed for longer than they are."""
import sys, os, time; KIT = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [os.path.join(KIT, "..", "..")]; import bpy, numpy as np, look
folder, name, out, width, samples, *views = sys.argv[sys.argv.index("--") + 1:]; T = time.time(); width = int(width); bpy.ops.wm.open_mainfile(filepath=f"{folder}/{name}.blend"); s = bpy.context.scene; rig = bpy.data.objects[name + "_Rig"]; rig.hide_render = True
look.stage(int(samples), (width, width)); s = bpy.context.scene; s.cycles.max_bounces = 4; s.cycles.use_adaptive_sampling = True; s.cycles.adaptive_threshold = .04; s.render.use_persistent_data = any(v.startswith('film') for v in views); s.render.threads = int(os.environ.get("HANDS", 2)); s.view_settings.look = "AgX - Medium High Contrast"
if s.world and s.world.node_tree: w = s.world.node_tree.nodes["Background"]; w.inputs[0].default_value = (.0015, .002, .0028, 1)
SIZE = {"Pilgrim": 1.0, "Crawler": .50, "Giant": .85}[name]; c = (0, 0, SIZE)
look.lamp((1.9, 1.9, 2.7), c, 120, .6, (1, .92, .82)); look.lamp((-2.3, -1.7, 2.3), c, 300, .5, (.50, .70, 1)); look.lamp((-1.8, 2.5, 1.5), c, 110, .6, (.55, .75, 1)); look.lamp((1.5, -2.2, .7), c, 46, .5, (1, .10, .045))                     # cold hall, warm key, red from below as with the Hound
FILM = any(v.startswith("film") for v in views); LONG = 4 if FILM else 1
me = bpy.data.meshes.new("floor"); me.from_pydata([(-9 * LONG, -9, 0), (9 * LONG, -9, 0), (9 * LONG, 9, 0), (-9 * LONG, 9, 0)], [], [(0, 1, 2, 3)]); f = bpy.data.objects.new("floor", me); bpy.context.collection.objects.link(f); m = bpy.data.materials.new("wet floor"); m.use_nodes = True; t = m.node_tree; HALL = [f]; b = t.nodes["Principled BSDF"]; n = t.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 1.3; n.inputs["Detail"].default_value = 9; n.inputs["Roughness"].default_value = .62; co = t.nodes.new("ShaderNodeTexCoord"); t.links.new(co.outputs["Object"], n.inputs["Vector"]); r = t.nodes.new("ShaderNodeMapRange"); r.inputs[1].default_value, r.inputs[2].default_value, r.inputs[3].default_value, r.inputs[4].default_value = .42, .60, .07, .55; t.links.new(n.outputs[0], r.inputs[0]); t.links.new(r.outputs[0], b.inputs["Roughness"]); b.inputs["Base Color"].default_value = (.022, .022, .024, 1); bu = t.nodes.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = .25; bu.inputs["Distance"].default_value = .02; n2 = t.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 9; n2.inputs["Detail"].default_value = 10; t.links.new(co.outputs["Object"], n2.inputs["Vector"]); t.links.new(n2.outputs[0], bu.inputs["Height"]); t.links.new(bu.outputs[0], b.inputs["Normal"]); f.data.materials.append(m)
V = {"Pilgrim": {"front": ((3.1, 1.5, 1.25), (0, 0, 1.0), 50, 1.5), "low": ((2.2, 1.0, .45), (0, 0, 1.05), 35, 1.5), "back": ((-3.1, 1.6, 1.6), (0, 0, 1.0), 50, 1.5), "face": ((1.05, .46, 1.60), (.14, 0, 1.66), 85, 1), "chest": ((1.35, .60, 1.40), (.06, .02, 1.30), 70, 1), "hand": ((.95, .95, 1.1), (.20, .10, 1.05), 80, 1), "foot": ((.95, .85, .40), (.02, .14, .16), 75, 1), "wide": ((3.6, 2.4, 1.1), (.05, 0, .98), 40, .5625)},
     "Crawler": {"front": ((2.5, 1.5, .85), (.05, 0, .42), 46, .72), "low": ((1.75, .75, .22), (.15, 0, .48), 32, .72), "back": ((-2.5, 1.6, 1.3), (-.15, 0, .40), 46, .72), "face": ((1.55, .42, .66), (.55, 0, .66), 85, 1), "hand": ((1.35, .95, .34), (.42, .40, .16), 75, 1), "side": ((-.1, 3.1, .7), (-.15, 0, .42), 46, .6), "mouth": ((1.75, .5, .80), (.30, 0, .93), 58, 1), "wide": ((2.9, 2.1, .85), (.0, 0, .52), 38, .5625)},
     "Giant": {"front": ((3.4, 1.7, 1.15), (.02, 0, .86), 50, 1.05), "low": ((2.3, 1.0, .35), (.05, 0, .90), 33, 1.05), "back": ((-3.1, 2.0, 1.7), (-.05, 0, .90), 48, 1.05), "chest": ((1.75, .45, .95), (.20, 0, .88), 72, 1), "hand": ((1.45, 1.35, .50), (.30, .50, .22), 80, 1), "wide": ((3.9, 2.6, 1.2), (.1, 0, .90), 40, .5625)}}[name]
V.update({"Pilgrim": {"walk": ((3.6, 2.4, 1.0), (.05, 0, 1.02), 35), "run": ((1.7, 3.5, .65), (.1, 0, .98), 33), "hit": ((2.3, .9, 1.05), (.25, 0, 1.18), 32), "rite": ((2.7, 1.3, 1.0), (.12, 0, 1.06), 34), "fall": ((3.2, 2.5, 1.2), (-.1, 0, .78), 32)},
          "Crawler": {"walk": ((2.7, 1.9, .70), (0, 0, .48), 38), "run": ((1.3, 2.8, .40), (0, 0, .48), 35), "hit": ((2.4, .9, .35), (.25, 0, .74), 31), "rite": ((2.1, .8, .60), (.25, 0, .82), 33), "fall": ((2.6, 2.0, 1.1), (0, 0, .42), 33)},
          "Giant": {"walk": ((3.8, 2.3, .90), (.1, 0, .88), 36), "run": ((1.7, 3.5, .50), (0, 0, .88), 32), "hit": ((2.9, 1.2, .55), (.2, 0, 1.08), 26), "rite": ((2.0, .7, .80), (.2, 0, .95), 38), "fall": ((3.3, 2.5, 1.2), (0, 0, .74), 31)}}[name])
SPEED = {"Pilgrim": (1.15, 3.4), "Crawler": (.46, 1.55), "Giant": (.80, 3.0)}[name]

stone = bpy.data.materials.new("stone"); stone.use_nodes = True; q = stone.node_tree.nodes["Principled BSDF"]; q.inputs["Base Color"].default_value = (.20, .215, .235, 1); q.inputs["Roughness"].default_value = .62
def box(x, y, w, h, a):
    ca, sa = np.cos(a), np.sin(a); p = [(x + ca * i * w - sa * j * w, y + sa * i * w + ca * j * w, z) for z in (0, h) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]; g = bpy.data.meshes.new("column"); g.from_pydata(p, [], [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]); g.materials.append(stone); o = bpy.data.objects.new("column", g); bpy.context.collection.objects.link(o); HALL.append(o)
if FILM: [box(-24 + 2.3 * i, y, .26, 7, 0) for i in range(22) for y in (-3.7, 5.2)]
else:
  for i in range(16): u = i / 16 * 2 * np.pi + .11; r_ = 5.4 + .5 * (i % 3); box(r_ * np.cos(u), r_ * np.sin(u), .26, 7, u)
for i in range(4): u = (i + .5) / 4 * 2 * np.pi; look.lamp((4.3 * np.cos(u), 4.3 * np.sin(u), 4.2), (6 * np.cos(u), 6 * np.sin(u), 1), 90, .8, (.50, .68, 1))


def photo(path, at, to, lens):
    """With a real lens: sharp at the figure, soft behind it."""
    d = bpy.data.cameras.new("c"); d.lens = lens; d.dof.use_dof = True; d.dof.focus_distance = float(np.linalg.norm(np.array(at) - np.array(to))) - .10; d.dof.aperture_fstop = 2.8 if lens < 60 else 5.6; o = bpy.data.objects.new("c", d); o.location = at; o.rotation_euler = (look.Vector(to) - look.Vector(at)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o); s.camera = o; s.render.filepath = path; bpy.ops.render.render(write_still=True)


def pose(clip, frame): a = bpy.data.actions[clip]; rig.animation_data.action = a; rig.animation_data.action_slot = a.slots[0]; s.frame_set(frame)
os.makedirs(out, exist_ok=True)
for v in views:
    kind, *rest = v.split(":")
    if kind == "film":
        view, clip, span = rest; span, _, st = span.partition("/"); a, b = (int(x) for x in span.split("-")); at, to, lens = V[view][:3]; s.render.resolution_x, s.render.resolution_y = width, width * 9 // 16; act = bpy.data.actions[clip]; n = int(act.frame_end); s.render.image_settings.file_format = "JPEG"; s.render.image_settings.quality = 97; pace = dict(Walk=SPEED[0], Run=SPEED[1]).get(clip, 0); at = np.array(at); to = np.array(to)
        for i in range(a, b + 1, int(st or 1)):
            p = f"{out}/{name}-{clip}-{i:04d}.jpg"
            if os.path.exists(p): continue
            for h in HALL: h.location.x = -pace * (i - 1) / 30
            near = .10 * min(i / 150, 1.5); pose(clip, (i - 1) % (n - 1) + 1 if act.use_cyclic else min(i, n)); photo(p, at + (to - at) * near, to, lens)          # the camera creeps closer
        print("FILMED", clip, a, b, round(time.time() - T, 1), "s", flush=True); continue
    pose(*(rest[0], int(rest[1])) if rest else ("Idle", 1)); at, to, lens, tall = V[kind]; s.render.resolution_x, s.render.resolution_y = width, int(width * tall) // 2 * 2; photo(f"{out}/{name}-{v.replace(':', '-')}.png", at, to, lens); print("PICTURE", v, round(time.time() - T, 1), "s", flush=True)
