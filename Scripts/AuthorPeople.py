"""Makes the people of Chapter One: skinned meshes with moving faces, their pictures and materials.

AH_PEOPLE_FOLDER=<folder> UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script="Scripts/AuthorPeople.py"

The folder holds what Scripts/people made: one .json.gz for a person, and the pictures it names. The bodies are fitted to the
mannequins' own reference poses and use their skeleton, so every animation of the game fits them.
"""
import array
import base64
import glob
import gzip
import json
import os
import sys
import traceback

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from material_graph import COLOUR, MASKS, MEL, WHITE, Graph as AnyGraph, bumps, save, worn

FOLDER = os.environ["AH_PEOPLE_FOLDER"]
ROOT = "/Game/Ashes/Characters/People"
MASTERS = ROOT + "/Materials"
MANNEQUINS = "/Game/Characters/Mannequins/Meshes/"
GRIME = "/Game/Ashes/Textures/Erebus/T_Erebus_Erosion"
# How many points a body may have from where it is this small on the screen. Faces still move in all of them.
LIGHTER = ((0.50, 45000), (0.22, 14000), (0.09, 4500))
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def numbers(text, kind, width):
    out = array.array(kind)
    out.frombytes(base64.b64decode(text))
    return [out[k:k + width] for k in range(0, len(out), width)] if width > 1 else out


def result_of(value, kind):
    if isinstance(value, tuple):
        return next((item for item in value if isinstance(item, kind)), None)
    return value


def Graph(name, **settings):
    return AnyGraph(MASTERS, name, **settings)


def base_colour(graph):
    """The picture, tinted, with the soot of the war on it where Dirt asks for it."""
    picture = graph.picture("Colour", WHITE, COLOUR)
    tinted = graph.two("Multiply", picture, graph.colour("Tint", 1.0, 1.0, 1.0), "RGB", "RGB")
    uv = graph.node("TextureCoordinate", u_tiling=1.7, v_tiling=1.7)
    noise = graph.node("TextureSample", texture=unreal.load_asset(GRIME), sampler_type=MASKS)
    graph.join(uv, noise, "UVs")
    amount = graph.two("Multiply", noise, graph.scalar("Dirt", 0.0), "R")
    inside = graph.node("Saturate")
    graph.join(amount, inside)
    dirty = graph.two("Multiply", tinted, graph.node("Constant3Vector", constant=unreal.LinearColor(0.22, 0.19, 0.17, 1.0)))
    mixed = graph.node("LinearInterpolate")
    graph.join(tinted, mixed, "A")
    graph.join(dirty, mixed, "B")
    graph.join(inside, mixed, "Alpha")
    graph.give(mixed, "BASE_COLOR")
    return picture


def masters():
    unreal.EditorAssetLibrary.make_directory(MASTERS)
    out = {}
    # Our own people bring a painted surface along, in 4K.
    fine = Graph("M_PersonSkinFine", shading_model=unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
    base_colour(fine)
    bumps(fine)
    worn(fine, False)
    fine.give(fine.scalar("Shine", 0.42), "SPECULAR")
    fine.give(fine.scalar("Softness", 0.85), "OPACITY")
    out["skinfine"] = fine.finish()
    for name, kind, shine in (("M_PersonClothFine", "clothfine", 0.3), ("M_PersonPlate", "plate", 0.5)):
        graph = Graph(name, two_sided=kind == "clothfine")
        base_colour(graph)
        bumps(graph)
        worn(graph, kind == "plate")
        graph.give(graph.scalar("Shine", shine), "SPECULAR")
        out[kind] = graph.finish()
    skin = Graph("M_PersonSkin", shading_model=unreal.MaterialShadingModel.MSM_SUBSURFACE_PROFILE)
    base_colour(skin)
    bumps(skin)
    skin.give(skin.scalar("Roughness", 0.46), "ROUGHNESS")
    skin.give(skin.scalar("Shine", 0.42), "SPECULAR")
    skin.give(skin.scalar("Softness", 0.85), "OPACITY")
    out["skin"] = skin.finish()
    for name, kind, rough, shine, clear in (("M_PersonCloth", "cloth", 0.82, 0.3, False), ("M_PersonClothClear", "clothclear", 0.82, 0.3, True), ("M_PersonHair", "hair", 0.52, 0.35, True),
                                            ("M_PersonEye", "eye", 0.07, 0.5, False), ("M_PersonTeeth", "teeth", 0.25, 0.45, False)):
        settings = {"blend_mode": unreal.BlendMode.BLEND_MASKED, "two_sided": True, "opacity_mask_clip_value": 0.35} if clear else {"two_sided": kind == "cloth"}
        graph = Graph(name, **settings)
        picture = base_colour(graph)
        if clear:
            graph.give(picture, "OPACITY_MASK", "A")
        if kind == "eye":
            # What the Veil lights up in an eye: the iris and the pupil, not the white around them.
            dark = graph.two("Subtract", graph.node("Constant", r=0.55), picture, "", "G")
            only = graph.node("Saturate")
            graph.join(graph.two("Multiply", dark, graph.node("Constant", r=3.0)), only)
            glow = graph.two("Multiply", graph.colour("GlowColour", 0.35, 0.9, 1.0), graph.scalar("Glow", 0.0))
            graph.give(graph.two("Multiply", glow, only), "EMISSIVE_COLOR")
        else:
            bumps(graph)
        graph.give(graph.scalar("Roughness", rough), "ROUGHNESS")
        graph.give(graph.scalar("Shine", shine), "SPECULAR")
        out[kind] = graph.finish()
    return out


SHARED = {}


def texture(folder, file):
    """A picture out of ../Shared belongs to everyone and is taken in once."""
    file = os.path.normpath(file)
    name = "T_" + os.path.splitext(os.path.basename(file))[0]
    shared = os.path.basename(os.path.dirname(file)) == "Shared"
    if shared:
        folder = ROOT + "/Shared"
        if name in SHARED:
            return SHARED[name]
    task = unreal.AssetImportTask()
    for key, value in {"filename": file, "destination_path": folder, "destination_name": name, "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    TOOLS.import_asset_tasks([task])
    made = unreal.load_asset(folder + "/" + name)
    if not isinstance(made, unreal.Texture2D):
        raise RuntimeError("could not import " + file)
    if name.endswith("_N"):
        made.set_editor_property("srgb", False)
        made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP)
    elif name.endswith("_S"):
        made.set_editor_property("srgb", False)
        made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER_SPECULAR)
    else:
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    save(folder + "/" + name)
    if shared:
        SHARED[name] = made
    return made


def dress(folder, person, slot, look, master, sources):
    kind = look["kind"]
    if kind == "cloth" and look.get("colour", "").endswith(".png"):
        kind = "clothclear"
    elif look.get("surface") and kind in ("skin", "cloth"):
        kind += "fine"
    name = "MI_%s_%s" % (person, slot)
    path = folder + "/" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    made = TOOLS.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(made, master[kind])
    if look.get("colour"):
        MEL.set_material_instance_texture_parameter_value(made, "Colour", texture(folder, os.path.join(sources, look["colour"])))
    if look.get("tone"):
        MEL.set_material_instance_vector_parameter_value(made, "Tint", unreal.LinearColor(*look["tone"], 1.0))
    if look.get("relief") and kind != "eye":
        MEL.set_material_instance_texture_parameter_value(made, "Relief", texture(folder, os.path.join(sources, look["relief"])))
    if look.get("surface"):
        MEL.set_material_instance_texture_parameter_value(made, "Surface", texture(folder, os.path.join(sources, look["surface"])))
    MEL.update_material_instance(made)
    save(path)
    return made


def shape(points, facing, uv, faces, slots):
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_Materials.enable_material_i_ds(mesh)
    start = 0
    for slot in range(max(slots) + 1):
        chosen = [face for face, s in zip(faces, slots) if s == slot]
        end = max(max(face) for face in chosen) + 1
        buffers = unreal.GeometryScriptSimpleMeshBuffers()
        buffers.set_editor_property("vertices", [unreal.Vector(*p) for p in points[start:end]])
        buffers.set_editor_property("normals", [unreal.Vector(*p) for p in facing[start:end]])
        buffers.set_editor_property("uv0", [unreal.Vector2D(*p) for p in uv[start:end]])
        buffers.set_editor_property("triangles", [unreal.IntVector(a - start, b - start, c - start) for a, b, c in chosen])
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, slot)
        start = end
    return mesh


def lighter(asset, folder, name):
    """Further away nobody sees every strand of hair."""
    tools = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    path = "%s/LODS_%s" % (folder, name)
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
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
                               max_num_of_verts=points, max_bones_per_vertex=bones, base_lod=0, remap_morph_targets=True).items():
            less.set_editor_property(key, value)
        group.set_editor_property("reduction_settings", less)
        groups.append(group)
    settings.set_editor_property("lod_groups", groups)
    asset.set_editor_property("lod_settings", settings)
    for _ in range(2):
        # The first time makes the levels, and only then can each be told how light it has to be.
        if not tools.regenerate_lod(asset, new_lod_count=len(groups), regenerate_even_if_imported=False, generate_base_lod=False):
            raise RuntimeError("no lighter bodies for " + name)
        asset.set_editor_property("lod_settings", settings)
    save(path)
    return [tools.get_num_verts(asset, level) for level in range(tools.get_lod_count(asset))]


def person(source, master):
    with gzip.open(source, "rt") as handle:
        data = json.load(handle)
    name = data["name"]
    folder = ROOT + "/" + name
    EAL.make_directory(folder)
    points, facing, uv = numbers(data["v"], "f", 3), numbers(data["n"], "f", 3), numbers(data["uv"], "f", 2)
    faces, slots = numbers(data["t"], "i", 3), numbers(data["m"], "B", 1)
    # Slots follow each other in the file, and so do their vertices: a vertex keeps its number.
    mesh = shape(points, facing, uv, faces, slots)
    frame = unreal.load_asset(MANNEQUINS + data["frame"])
    model = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(frame, model, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    library = unreal.GeometryScript_BoneWeights
    library.copy_bones_from_mesh(model, mesh)
    library.mesh_create_bone_weights(mesh)
    places = []
    for bone in data["bones"]:
        found = library.get_bone_index(mesh, bone)
        index = next(value for value in found if isinstance(value, int) and not isinstance(value, bool))
        if index < 0 or False in [value for value in found if isinstance(value, bool)]:
            raise RuntimeError("the skeleton has no bone " + bone)
        places.append(index)
    index, share = numbers(data["wi"], "B", 4), numbers(data["ww"], "f", 4)
    for vertex in range(len(points)):
        weights = []
        for bone, weight in zip(index[vertex], share[vertex]):
            if weight > 0.002:
                one = unreal.GeometryScriptBoneWeight()
                one.set_editor_property("bone_index", places[bone])
                one.set_editor_property("weight", weight)
                weights.append(one)
        library.set_vertex_bone_weights(mesh, vertex, weights)

    path = folder + "/SKM_" + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    options = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
    options.set_editor_property("enable_recompute_normals", False)
    options.set_editor_property("enable_recompute_tangents", True)
    options.set_editor_property("use_mesh_bone_proportions", True)
    options.set_editor_property("materials", {slot: dress(folder, name, slot, data["looks"][slot], master, os.path.dirname(source)) for slot in data["slots"]})
    asset = result_of(unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(
        mesh, frame.get_editor_property("skeleton"), path, options), unreal.SkeletalMesh)
    if not asset:
        raise RuntimeError("could not create " + path)
    moves = list(data["moves"])
    for number, move in enumerate(moves):
        step = data["moves"][move]
        bent, turned = [list(p) for p in points], [list(p) for p in facing]
        for vertex, by, turn in zip(numbers(step["i"], "i", 1), numbers(step["d"], "f", 3), numbers(step["n"], "f", 3)):
            for axis in range(3):
                bent[vertex][axis] += by[axis]
                turned[vertex][axis] += turn[axis]
        write = unreal.GeometryScriptCopyMorphTargetToAssetOptions()
        write.set_editor_property("overwrite_existing_target", True)
        write.set_editor_property("emit_transaction", False)
        write.set_editor_property("copy_normals", True)
        write.set_editor_property("defer_mesh_post_edit_change", number + 1 < len(moves))
        unreal.GeometryScript_AssetUtils.copy_morph_target_to_skeletal_mesh(
            shape(bent, turned, uv, faces, slots), asset, move, write, unreal.GeometryScriptMeshWriteLOD())
    try:
        unreal.log("[People] %s has %s points, near to far" % (name, lighter(asset, folder, name)))
    except Exception:
        unreal.log_warning("[People] %s is drawn whole even far away: %s" % (name, traceback.format_exc()))
    save(path)
    made = [str(move) for move in asset.get_all_morph_target_names()]
    order = [str(slot.get_editor_property("material_slot_name")) for slot in asset.get_editor_property("materials")]
    box = asset.get_bounds().box_extent
    unreal.log("[People] %s vertices=%d triangles=%d slots=%s moves=%s size=(%.0f, %.0f, %.0f)" % (
        path, len(points), len(faces), order, made, box.x * 2, box.y * 2, box.z * 2))
    if order != data["slots"] or sorted(made) != sorted(moves):
        raise RuntimeError("%s came out with slots %s and moves %s" % (path, order, made))


def run():
    sources = sorted(glob.glob(os.path.join(FOLDER, "**", "*.json.gz"), recursive=True))
    if not sources:
        raise RuntimeError("nobody in " + FOLDER)
    master = masters()
    failed = []
    for source in sources:
        # Whoever cannot be made leaves the others in the game.
        try:
            person(source, master)
        except Exception:
            failed.append(source)
            unreal.log_error("[People] %s: %s" % (os.path.basename(source), traceback.format_exc()))
    unreal.log("[People] %d people, %d failed" % (len(sources) - len(failed), len(failed)))


run()
