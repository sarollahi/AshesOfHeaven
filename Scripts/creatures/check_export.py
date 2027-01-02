"""Inside Blender: reads the exported files back and compares them with the original. check_export.py -- <blend> <Name> <folder>"""
import bpy, sys, os, numpy as np
blend, name, folder = sys.argv[sys.argv.index("--") + 1:][:3]
bpy.ops.wm.open_mainfile(filepath=blend); sc = bpy.context.scene; rig = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; want = {}
for clip in ("Walk", "Attack", "Death"):
    a = bpy.data.actions[clip]; rig.animation_data_create(); rig.animation_data.action = a; rig.animation_data.action_slot = a.slots[0]; f0, f1 = (int(round(x)) for x in a.frame_range); want[clip] = (f1 - f0, {})
    for k in (0, (f1 - f0) // 2, f1 - f0): sc.frame_set(f0 + k); want[clip][1][k] = {b.name: np.array(rig.matrix_world @ b.head) for b in rig.pose.bones}
tris = sum(len(o.data.polygons) for o in bpy.data.objects if o.type == "MESH" and any(m.type == "ARMATURE" for m in o.modifiers)); bones = len(rig.data.bones)
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.fbx(filepath=os.path.join(folder, name + ".fbx")); r = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; m = [o for o in bpy.data.objects if o.type == "MESH"]
print("CHECK body: triangles", sum(len(o.data.polygons) for o in m), "of", tris, "bones", len(r.data.bones), "of", bones, "slots", [s.name for o in m for s in o.material_slots], "scale", [round(x, 4) for x in r.scale], "height", round(max((o.matrix_world @ v.co).z for o in m for v in o.data.vertices), 3), "weights max", max(len([g for g in v.groups if g.weight > 0]) for o in m for v in o.data.vertices))
for clip, (n, at) in want.items():
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.render.fps = 30; bpy.ops.import_scene.fbx(filepath=os.path.join(folder, f"{name}_{clip}.fbx"), automatic_bone_orientation=False); r = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]; a = r.animation_data.action; f0, f1 = a.frame_range; worst = (0, "")
    for k, pose in at.items():
        bpy.context.scene.frame_set(int(round(f0)) + k)
        for b in r.pose.bones: worst = max(worst, (float(np.linalg.norm(np.array(r.matrix_world @ b.head) - pose[b.name])), b.name))
    print("CHECK", clip, "frames", round(f1 - f0), "of", n, "largest joint error", round(worst[0] * 1000, 2), "mm at", worst[1], flush=True)
