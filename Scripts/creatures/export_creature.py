"""Writes one of our own creatures for the game, from its Blender file.

blender -b <creature>.blend -P Scripts/creatures/export_creature.py -- <Name> <folder>

Writes <Name>.fbx (the body) and <Name>_<Clip>.fbx for every action: Unreal reliably takes only the
first movement of a file made by Blender. The Blender file is in metres; here everything becomes a
hundred times larger with centimetres as the unit, so no bone carries a scale into the engine.
"""
import os
import sys

import bpy
from mathutils import Matrix

CLIPS = ("Idle", "Walk", "Run", "Attack", "Death")
name, folder = sys.argv[sys.argv.index("--") + 1:][:2]
os.makedirs(folder, exist_ok=True)

rigs = [o for o in bpy.data.objects if o.type == "ARMATURE"]
if len(rigs) != 1:
    raise SystemExit("expected one armature, found %d" % len(rigs))
rig = rigs[0]
bodies = [o for o in bpy.data.objects if o.type == "MESH" and any(m.type == "ARMATURE" and m.object == rig for m in o.modifiers)]
for clip in CLIPS:
    if clip not in bpy.data.actions:
        raise SystemExit("no movement called " + clip)
# Some can do more than every creature has to, for the scenes of the story.
CLIPS += tuple(sorted(a.name for a in bpy.data.actions if a.use_fake_user and a.name not in CLIPS))


def curves(action):
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                yield from bag.fcurves


# Centimetres. The pose has to be at rest while the bones grow.
big = Matrix.Scale(100.0, 4)
rig.animation_data_create()
rig.animation_data.action = None
for bone in rig.pose.bones:
    bone.matrix_basis = Matrix()
for o in bodies:
    o.data.transform(rig.matrix_world.inverted() @ o.matrix_world)
    o.data.transform(rig.matrix_world)
    o.data.transform(big)
    o.parent = None
    o.matrix_world = Matrix()
    o.parent = rig
    o.matrix_parent_inverse = Matrix()
rig.data.transform(rig.matrix_world)
rig.data.transform(big)
rig.matrix_world = Matrix()
for o in bodies:
    o.matrix_basis = Matrix()
for action in bpy.data.actions:
    for curve in curves(action):
        if curve.data_path.endswith(".location"):
            for key in curve.keyframe_points:
                key.co[1] *= 100.0
                key.handle_left[1] *= 100.0
                key.handle_right[1] *= 100.0
# The engine leaves out a node with this name, so the creature's own root bone stays the root.
rig.name = "Armature"
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
scene.unit_settings.scale_length = 0.01
scene.render.fps = 30


def write(path, objects, moving):
    for o in bpy.data.objects:
        o.select_set(o in objects)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, apply_scale_options="FBX_SCALE_NONE",
        use_mesh_modifiers=False, mesh_smooth_type="OFF", use_tspace=False, add_leaf_bones=False,
        primary_bone_axis="Y", secondary_bone_axis="X", use_armature_deform_only=False, armature_nodetype="NULL",
        bake_anim=moving, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=False,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
        path_mode="STRIP", axis_forward="-Z", axis_up="Y")
    print("EXPORT", os.path.basename(path), round(os.path.getsize(path) / 1e6, 2), "MB", flush=True)


scene.frame_set(1)
write(os.path.join(folder, name + ".fbx"), [rig] + bodies, False)
for clip in CLIPS:
    action = bpy.data.actions[clip]
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix()
    rig.animation_data.action = action
    if getattr(action, "slots", None):
        rig.animation_data.action_slot = action.slots[0]
    first, last = (int(round(x)) for x in action.frame_range)
    scene.frame_start, scene.frame_end = first, last
    scene.frame_set(first)
    write(os.path.join(folder, "%s_%s.fbx" % (name, clip)), [rig], True)
