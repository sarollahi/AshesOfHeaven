"""Brings our own creatures into the game: bodies, movements, pictures and materials.

UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script="Scripts/AuthorCreatures.py"

Reads every Scripts/creatures/made/<Name>/<Name>.json. Beside it lie <Name>.fbx, one <Name>_<Clip>.fbx
for each movement (Scripts/creatures/export_creature.py) and the pictures <Name>_<slot>_C, _N, _S and _G:
colour, relief, surface (shade, roughness, metal) and glow. AuthorEnemyDefinitions.py runs after this.
"""
import glob
import json
import os
import sys
import traceback

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from material_graph import COLOUR, EAL, MASKS, MEL, SOME_MASK, TOOLS, WHITE, Graph, bumps, save, worn

MADE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "creatures", "made")
ROOT = "/Game/Ashes/Enemies"
MASTERS = ROOT + "/Materials"
CLIPS = ("Idle", "Walk", "Run", "Attack", "Death")
# How many points a body may have from where it is this small on the screen.
LIGHTER = ((0.45, 30000), (0.20, 10000), (0.08, 3500))


def masters():
    EAL.make_directory(MASTERS)
    out = {}
    for name, kind, settings in (
            ("M_CreatureSkin", "skin", {"shading_model": unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE}),
            ("M_CreatureHard", "hard", {})):
        graph = Graph(MASTERS, name, **settings)
        picture = graph.picture("Colour", WHITE, COLOUR)
        graph.give(graph.two("Multiply", picture, graph.colour("Tint", 1.0, 1.0, 1.0), "RGB", "RGB"), "BASE_COLOR")
        bumps(graph)
        worn(graph, kind == "hard")
        graph.give(graph.scalar("Shine", 0.45), "SPECULAR")
        if kind == "skin":
            graph.give(graph.scalar("Softness", 0.7), "OPACITY")
        glow = graph.picture("Glow", SOME_MASK, MASKS)
        light = graph.two("Multiply", graph.colour("GlowColour", 0.42, 0.70, 1.0), graph.scalar("GlowStrength", 0.0), "RGB")
        graph.give(graph.two("Multiply", glow, light, "R"), "EMISSIVE_COLOR")
        out[kind] = graph.finish()
    return out


def bring(source, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in dict(filename=source, destination_path=folder, destination_name=name, automated=True,
                           replace_existing=True, replace_existing_settings=True, save=False).items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    TOOLS.import_asset_tasks([task])
    return [unreal.load_asset(path.split(".")[0]) for path in task.get_editor_property("imported_object_paths") or []]


def body(source, folder, name):
    options = unreal.FbxImportUI()
    # The materials only carry the names of the parts.
    for key, value in dict(import_mesh=True, import_as_skeletal=True, import_materials=True, import_textures=False,
                           import_animations=False, create_physics_asset=False,
                           mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH).items():
        options.set_editor_property(key, value)
    data = options.get_editor_property("skeletal_mesh_import_data")
    for key, value in dict(convert_scene=True, force_front_x_axis=False, convert_scene_unit=True, import_morph_targets=False,
                           import_meshes_in_bone_hierarchy=False, use_t0_as_ref_pose=False,
                           normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        data.set_editor_property(key, value)
    meshes = [made for made in bring(source, folder, "SKM_" + name, options) if isinstance(made, unreal.SkeletalMesh)]
    if len(meshes) != 1:
        raise RuntimeError("%s: one body expected, %d came" % (name, len(meshes)))
    mesh = meshes[0]
    skeleton = mesh.get_editor_property("skeleton")
    path, wanted = skeleton.get_path_name().split(".")[0], "%s/SKM_%s_Skeleton" % (folder, name)
    if path != wanted:
        EAL.rename_asset(path, wanted)
    return mesh


def movement(source, folder, name, clip, skeleton, seconds):
    options = unreal.FbxImportUI()
    for key, value in dict(import_mesh=False, import_as_skeletal=True, import_materials=False, import_textures=False,
                           import_animations=True, skeleton=skeleton,
                           mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION).items():
        options.set_editor_property(key, value)
    data = options.get_editor_property("anim_sequence_import_data")
    for key, value in dict(import_bone_tracks=True, remove_redundant_keys=False, convert_scene=True, convert_scene_unit=True).items():
        data.set_editor_property(key, value)
    asset = "AS_%s_%s" % (name, clip)
    bring(source, folder, asset, options)
    made = unreal.load_asset(folder + "/" + asset)
    if not isinstance(made, unreal.AnimSequence):
        raise RuntimeError("%s did not arrive" % asset)
    # A movement that lasts one picture is a body that stands still, and nothing else says so.
    if abs(made.get_play_length() - seconds) > 0.05:
        raise RuntimeError("%s lasts %.2f s instead of %.2f s" % (asset, made.get_play_length(), seconds))
    save(folder + "/" + asset)


def picture(source, folder, kind):
    name = "T_" + os.path.splitext(os.path.basename(source))[0]
    bring(source, folder, name)
    made = unreal.load_asset(folder + "/" + name)
    if not made:
        raise RuntimeError("no picture " + name)
    groups = unreal.TextureGroup
    if kind == "N":
        made.set_editor_property("srgb", False)
        made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        made.set_editor_property("lod_group", groups.TEXTUREGROUP_CHARACTER_NORMAL_MAP)
    elif kind in ("S", "G"):
        made.set_editor_property("srgb", False)
        made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        made.set_editor_property("lod_group", groups.TEXTUREGROUP_CHARACTER_SPECULAR)
        made.set_editor_property("max_texture_size", 2048)
    else:
        made.set_editor_property("lod_group", groups.TEXTUREGROUP_CHARACTER)
    save(folder + "/" + name)
    return made


def dress(mesh, source, folder, name, looks, master):
    slots = mesh.get_editor_property("materials")
    left = set(looks)
    brought = set()
    for index, slot in enumerate(slots):
        label = str(slot.get_editor_property("material_slot_name"))
        part = label[len(name) + 1:] if label.startswith(name + "_") else label
        if part not in looks:
            raise RuntimeError("%s has a part nobody described: %s" % (name, label))
        left.discard(part)
        look = looks[part]
        path = "%s/MI_%s_%s" % (folder, name, part)
        made = TOOLS.create_asset(os.path.basename(path), folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(made, master[look["kind"]])
        for kind, parameter in (("C", "Colour"), ("N", "Relief"), ("S", "Surface"), ("G", "Glow")):
            found = glob.glob("%s/%s_%s_%s.*" % (source, name, part, kind))
            if found:
                MEL.set_material_instance_texture_parameter_value(made, parameter, picture(found[0], folder, kind))
            elif kind != "G":
                raise RuntimeError("%s has no picture %s for %s" % (name, kind, part))
        for key, value in look.get("numbers", {}).items():
            MEL.set_material_instance_scalar_parameter_value(made, key, value)
        if "glow" in look:
            MEL.set_material_instance_vector_parameter_value(made, "GlowColour", unreal.LinearColor(*look["glow"], 1.0))
        MEL.update_material_instance(made)
        save(path)
        old = slot.get_editor_property("material_interface")
        if old and old.get_path_name().startswith(folder + "/"):
            brought.add(old.get_path_name().split(".")[0])
        slot.set_editor_property("material_interface", made)
        slot.set_editor_property("material_slot_name", part)
        # A list of structs hands out copies, so the changed one has to be put back.
        slots[index] = slot
    if left:
        raise RuntimeError("%s lacks the parts %s" % (name, ", ".join(sorted(left))))
    mesh.set_editor_property("materials", slots)
    return brought


def bodies_for_falling(mesh, folder, name):
    """Without it a creature cannot fall, and a shot does not know what it hit."""
    tools = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    made = tools.create_physics_asset(mesh)
    if not made:
        raise RuntimeError("no physics body for " + name)
    wanted = "%s/PA_%s" % (folder, name)
    if made.get_path_name().split(".")[0] != wanted:
        EAL.rename_asset(made.get_path_name().split(".")[0], wanted)
        made = unreal.load_asset(wanted)
    tools.assign_physics_asset(mesh, made)
    save(wanted)
    build = tools.get_lod_build_settings(mesh, 0)
    for key, value in dict(use_high_precision_tangent_basis=True, recompute_normals=False, recompute_tangents=True).items():
        build.set_editor_property(key, value)
    tools.set_lod_build_settings(mesh, 0, build)


def lighter(mesh, folder, name):
    """Further away nobody sees a hundred thousand points. The order is the one PrepareTeuthisanGameMesh.py measured."""
    tools = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    settings = TOOLS.create_asset("LODS_" + name, folder, unreal.SkeletalMeshLODSettings, None)
    groups = []
    # The first one is the whole body: left alone, it would be halved when the game is built.
    for screen, points, bones in ((1.0, 2000000, 12), *((screen, points, 4) for screen, points in LIGHTER)):
        group = unreal.SkeletalMeshLODGroupSettings()
        size = unreal.PerPlatformFloat()
        size.set_editor_property("default", screen)
        group.set_editor_property("screen_size", size)
        less = group.get_editor_property("reduction_settings")
        for key, value in dict(termination_criterion=unreal.SkeletalMeshTerminationCriterion.SMTC_ABS_NUM_OF_VERTS,
                               max_num_of_verts=points, max_bones_per_vertex=bones, base_lod=0).items():
            less.set_editor_property(key, value)
        group.set_editor_property("reduction_settings", less)
        groups.append(group)
    settings.set_editor_property("lod_groups", groups)
    mesh.set_editor_property("lod_settings", settings)
    for _ in range(2):
        # The first time makes the levels, and only then can each be told how light it has to be.
        if not tools.regenerate_lod(mesh, new_lod_count=len(groups), regenerate_even_if_imported=False, generate_base_lod=False):
            raise RuntimeError("no lighter bodies for " + name)
        mesh.set_editor_property("lod_settings", settings)
    save("%s/LODS_%s" % (folder, name))
    return [tools.get_num_verts(mesh, level) for level in range(tools.get_lod_count(mesh))]


def creature(path, master):
    with open(path) as handle:
        about = json.load(handle)
    name, source = about["name"], os.path.dirname(path)
    folder = ROOT + "/" + name
    if EAL.does_directory_exist(folder):
        EAL.delete_directory(folder)
    EAL.make_directory(folder)
    mesh = body(os.path.join(source, name + ".fbx"), folder, name)
    tall = mesh.get_bounds()
    top = tall.origin.z + tall.box_extent.z
    # height_m is the height of the creature that bumps into things; spines may reach above it.
    wanted = about.get("top_m", about["height_m"]) * 100.0
    if abs(top - wanted) > 2.0:
        raise RuntimeError("%s is %.1f cm tall in the game instead of %.1f" % (name, top, wanted))
    # Some can do more than a fight needs, for the scenes that tell the story.
    clips = [*CLIPS, *(clip for clip in about["clips"] if clip not in CLIPS)]
    for clip in clips:
        movement(os.path.join(source, "%s_%s.fbx" % (name, clip)), folder, name, clip, mesh.get_editor_property("skeleton"), about["clips"][clip])
    brought = dress(mesh, source, folder, name, about["slots"], master)
    bodies_for_falling(mesh, folder, name)
    try:
        unreal.log("[Creatures] %s has %s points, near to far" % (name, lighter(mesh, folder, name)))
    except Exception:
        unreal.log_warning("[Creatures] %s is drawn whole even far away: %s" % (name, traceback.format_exc()))
    EAL.save_directory(folder, only_if_is_dirty=False, recursive=True)
    for old in brought:
        EAL.delete_asset(old)
    unreal.log("[Creatures] %s: %.0f cm, %d parts, %d movements" % (name, top, len(about["slots"]), len(clips)))


def run():
    sources = sorted(glob.glob(os.path.join(MADE, "*", "*.json")))
    if not sources:
        raise RuntimeError("nobody in " + MADE)
    master = masters()
    failed = 0
    for source in sources:
        # Whichever cannot be made leaves the others in the game.
        try:
            creature(source, master)
        except Exception:
            failed += 1
            unreal.log_error("[Creatures] %s: %s" % (os.path.basename(source), traceback.format_exc()))
    unreal.log("[Creatures] %d creatures, %d failed" % (len(sources) - failed, failed))


if __name__ == "__main__":
    run()
