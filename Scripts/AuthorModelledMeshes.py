"""Turns the shapes modelled in Blender into static meshes.

UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script="Scripts/AuthorModelledMeshes.py"

Every Scripts/art/*.json.gz names its asset folder, material slots and pieces; the script beside it
wrote it. Existing assets are updated in place, or left alone when AH_ONLY_MISSING=1.
"""
import glob
import gzip
import json
import os

import unreal

SOURCES = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "art", "*.json.gz")
ONLY_MISSING = os.environ.get("AH_ONLY_MISSING") == "1"


def result_of(value, kind):
    """Library calls return either the object or a tuple that holds it."""
    if isinstance(value, tuple):
        return next((item for item in value if isinstance(item, kind)), None)
    return value


def build(piece, slot_count):
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_Materials.enable_material_i_ds(mesh)
    points = piece["v"]
    for slot in range(slot_count):
        faces = [f for f, m in zip(piece["t"], piece["m"]) if m == slot]
        if not faces:
            continue
        used = sorted({index for face in faces for index in face})
        place = {index: k for k, index in enumerate(used)}
        buffers = unreal.GeometryScriptSimpleMeshBuffers()
        buffers.set_editor_property("vertices", [unreal.Vector(*points[index]) for index in used])
        # The engine is left-handed, so faces that look outwards here have to be listed backwards.
        buffers.set_editor_property("triangles", [unreal.IntVector(place[a], place[c], place[b]) for a, b, c in faces])
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, slot)

    split = unreal.GeometryScriptSplitNormalsOptions()
    split.split_by_opening_angle = True
    split.opening_angle_deg = 35.0
    unreal.GeometryScript_Normals.compute_split_normals(mesh, split, unreal.GeometryScriptCalculateNormalsOptions())
    unreal.GeometryScript_UVs.set_num_uv_sets(mesh, 1)
    size = unreal.Transform()
    size.scale3d = unreal.Vector(100.0, 100.0, 100.0)
    unreal.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(mesh, 0, size, unreal.GeometryScriptMeshSelection())
    unreal.GeometryScript_Normals.compute_tangents(mesh, unreal.GeometryScriptTangentsOptions())
    return mesh


def save(path, mesh, materials):
    asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if asset:
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
            mesh, asset, unreal.GeometryScriptCopyMeshToAssetOptions(), unreal.GeometryScriptMeshWriteLOD(), False)
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.enable_collision = False
        options.enable_recompute_normals = False
        options.enable_recompute_tangents = False
        options.enable_nanite = False
        asset = result_of(unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, options),
                          unreal.StaticMesh)
    if not asset:
        raise RuntimeError("could not create " + path)
    slots = []
    for slot_name, material in materials:
        slot = unreal.StaticMaterial()
        slot.set_editor_property("material_interface", unreal.load_asset(material))
        slot.set_editor_property("material_slot_name", slot_name)
        slots.append(slot)
    asset.set_editor_property("static_materials", slots)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("could not save " + path)
    box = asset.get_bounding_box()
    unreal.log("[ModelledMeshes] %s triangles=%d size=(%.1f, %.1f, %.1f)" % (
        path, asset.get_num_triangles(0), box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z))


def run():
    for source in sorted(glob.glob(SOURCES)):
        with gzip.open(source, "rt") as handle:
            kit = json.load(handle)
        unreal.EditorAssetLibrary.make_directory(kit["folder"])
        for name, piece in kit["pieces"].items():
            path = "%s/%s%s" % (kit["folder"], kit["prefix"], name)
            if ONLY_MISSING and unreal.EditorAssetLibrary.does_asset_exist(path):
                continue
            save(path, build(piece, len(kit["slots"])), kit["slots"])
        unreal.log("[ModelledMeshes] %s: %d pieces" % (os.path.basename(source), len(kit["pieces"])))


run()
