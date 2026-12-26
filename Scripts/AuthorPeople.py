"""Makes the people of Chapter One: skinned meshes with moving faces, their pictures and materials.

AH_PEOPLE_FOLDER=<folder> UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script="Scripts/AuthorPeople.py"

The folder holds what Scripts/people/make_people.py exported. The bodies are fitted to the
mannequins' own reference poses and use their skeleton, so every animation of the game fits them.
"""
import array
import base64
import glob
import gzip
import json
import os
import traceback

import unreal

FOLDER = os.environ["AH_PEOPLE_FOLDER"]
ROOT = "/Game/Ashes/Characters/People"
MASTERS = ROOT + "/Materials"
MANNEQUINS = "/Game/Characters/Mannequins/Meshes/"
GRIME = "/Game/Ashes/Textures/Erebus/T_Erebus_Erosion"
MEL = unreal.MaterialEditingLibrary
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


def save(path):
    if not EAL.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("could not save " + path)


class Graph:
    """A few words for wiring a material."""

    def __init__(self, name, **settings):
        self.path = MASTERS + "/" + name
        if EAL.does_asset_exist(self.path):
            EAL.delete_asset(self.path)
        self.material = TOOLS.create_asset(name, MASTERS, unreal.Material, unreal.MaterialFactoryNew())
        for key, value in settings.items():
            self.material.set_editor_property(key, value)
        for usage in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
            MEL.set_material_usage(self.material, usage)
        self.row = 0

    def node(self, kind, **values):
        self.row += 1
        made = MEL.create_material_expression(self.material, getattr(unreal, "MaterialExpression" + kind), -1600 + 180 * (self.row % 8), 160 * self.row)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made

    def join(self, source, target, pin="", output=""):
        if not MEL.connect_material_expressions(source, output, target, pin):
            raise RuntimeError("could not connect %s to %s.%s" % (source.get_name(), target.get_name(), pin))

    def two(self, kind, a, b, a_out="", b_out=""):
        made = self.node(kind)
        self.join(a, made, "A", a_out)
        self.join(b, made, "B", b_out)
        return made

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def colour(self, name, r, g, b):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def picture(self, name, texture, kind):
        return self.node("TextureSampleParameter2D", parameter_name=name, texture=unreal.load_asset(texture), sampler_type=kind)

    def give(self, source, target, output=""):
        if not MEL.connect_material_property(source, output, getattr(unreal.MaterialProperty, "MP_" + target)):
            raise RuntimeError("could not connect " + target)

    def finish(self):
        MEL.recompile_material(self.material)
        save(self.path)
        return self.material


COLOUR, NORMAL = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
WHITE, FLAT = "/Engine/EngineResources/WhiteSquareTexture", "/Engine/EngineMaterials/DefaultNormal"


def base_colour(graph):
    """The picture, tinted, with the soot of the war on it where Dirt asks for it."""
    picture = graph.picture("Colour", WHITE, COLOUR)
    tinted = graph.two("Multiply", picture, graph.colour("Tint", 1.0, 1.0, 1.0), "RGB", "RGB")
    uv = graph.node("TextureCoordinate", u_tiling=1.7, v_tiling=1.7)
    noise = graph.node("TextureSample", texture=unreal.load_asset(GRIME), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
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


def bumps(graph):
    normal = graph.picture("Relief", FLAT, NORMAL)
    strength = graph.scalar("ReliefStrength", 1.0)
    flat = graph.node("Constant3Vector", constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    mixed = graph.node("LinearInterpolate")
    graph.join(flat, mixed, "A")
    graph.join(normal, mixed, "B", "RGB")
    graph.join(strength, mixed, "Alpha")
    graph.give(mixed, "NORMAL")


def masters():
    unreal.EditorAssetLibrary.make_directory(MASTERS)
    out = {}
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


def texture(folder, file):
    name = "T_" + os.path.splitext(os.path.basename(file))[0]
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
    else:
        made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    save(folder + "/" + name)
    return made


def dress(folder, person, slot, look, master, sources):
    kind = look["kind"]
    if kind == "cloth" and look.get("colour", "").endswith(".png"):
        kind = "clothclear"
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
