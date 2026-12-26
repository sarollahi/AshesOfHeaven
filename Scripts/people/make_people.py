"""Builds the people of Chapter One from the openly licensed MakeHuman model, in Blender with MPFB.

  blender -b -P make_people.py -- look OUTPUT NAME...     photographs of a person, to judge the face
  blender -b -P make_people.py -- export OUTPUT NAME...   the files for the engine, with photographs made from them
  blender -b -P make_people.py -- brows OUTPUT NAME       the person with every kind of eyebrow
  blender -b -P make_people.py -- parts OUTPUT N OF       photographs of every hair and garment, in shares, and a list of all parts

Runs on GitHub (.github/workflows/people.yml), where MPFB and its CC0 parts are fetched for the run.
"""
import base64
import importlib
import json
import math
import os
import sys
import time

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ARGS = sys.argv[sys.argv.index("--") + 1:]
PEOPLE = json.load(open(os.path.join(HERE, "people.json")))["people"]


def service(module, name):
    for loaded in list(sys.modules):
        if loaded.endswith("mpfb.services." + module):
            return getattr(importlib.import_module(loaded), name)
    raise SystemExit("MPFB is not installed: " + module)


from export_person import JOINTS, Exporter, garment_material  # noqa: E402

HumanService = service("humanservice", "HumanService")
TargetService = service("targetservice", "TargetService")
LocationService = service("locationservice", "LocationService")
AssetService = service("assetservice", "AssetService")
ClothesService = service("clothesservice", "ClothesService")


def install_parts(folder):
    for name in sorted(os.listdir(folder)):
        if name.endswith(".zip"):
            problem = AssetService.fix_and_extract_asset_pack_zip(os.path.join(folder, name), LocationService.get_user_data())
            print("PACK", name, problem or "installed", flush=True)
    AssetService.update_all_asset_lists()


def part(name, kind, ending=".mhclo"):
    path = AssetService.find_asset_absolute_path(name + ending, asset_subdir=kind)
    if not path:
        raise SystemExit(f"no {kind} called {name}")
    return path


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)


def shape_face(body, face):
    root = LocationService.get_mpfb_data("targets")
    for name, weight in face.items():
        for side in ("l", "r") if "?" in name else ("",):
            TargetService.load_target(body, os.path.join(root, name.replace("?", side) + ".target.gz"), weight=weight)


def build(who, rigged=False):
    shape = {"cupsize": 0.45, "firmness": 0.6} | who["shape"]
    body = HumanService.create_human(macro_detail_dict=shape)
    shape_face(body, who.get("face", {}))
    who["skin_file"] = part(who["skin"], "skins", ".mhmat")
    HumanService.set_character_skin(who["skin_file"], body, skin_type="ENHANCED_SSS")
    rig = HumanService.add_builtin_rig(body, "game_engine") if rigged else None
    made, who["files"] = {"body": body}, {}
    wanted = [("eyes", "eyes", "high-poly", "Eyes"), ("eyebrows", "eyebrows", who.get("brows"), "Eyebrows"), ("eyelashes", "eyelashes", who.get("lashes"), "Eyelashes"),
              ("teeth", "teeth", "teeth_base", "Teeth"), ("tongue", "tongue", "tongue01", "Tongue"), ("hair", "hair", who.get("hair"), "Hair"),
              ("beard", "clothes", who.get("beard"), "Clothes")] + [(name, "clothes", name, "Clothes") for name in who.get("clothes", [])]
    for key, kind, name, label in wanted:
        if not name:
            continue
        file = part(name, kind)
        material = part(who["eyes"], "eyes", ".mhmat") if key == "eyes" else garment_material(file)
        own = who.get("materials", {}).get(key)
        if own:
            material = part(own, kind, ".mhmat")
        made[key] = HumanService.add_mhclo_asset(file, body, asset_type=label, subdiv_levels=0 if rigged else 1)
        who["files"][key] = material
    bpy.context.view_layer.update()
    return (made, body, rig) if rigged else made


def middle_of(thing):
    corners = [thing.matrix_world @ v.co for v in thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.vertices]
    return sum(corners, Vector()) / len(corners)


def studio(target, distance_scale=1.0):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    world = bpy.data.worlds.new("dark") if not scene.world else scene.world
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.02, 0.025, 0.032, 1)
    # The game's own light: a warm fire from one side, cold daylight from behind, a little from the front.
    for at, power, size, colour in (((-0.9, -0.9, 0.35), 16, 0.35, (1.0, 0.72, 0.45)), ((0.9, 0.7, 0.7), 26, 0.5, (0.55, 0.75, 1.0)), ((0.5, -1.5, 0.1), 3.0, 0.8, (0.8, 0.88, 1.0))):
        lamp = bpy.data.lights.new("lamp", "AREA")
        lamp.energy, lamp.size, lamp.color = power, size, colour
        thing = bpy.data.objects.new("lamp", lamp)
        thing.location = target + Vector(at)
        thing.rotation_euler = (target - thing.location).to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(thing)
    lens = bpy.data.cameras.new("camera")
    lens.lens = 85
    camera = bpy.data.objects.new("camera", lens)
    scene.collection.objects.link(camera)
    scene.camera = camera
    return camera


def photograph(camera, target, turn, distance, path, size=(420, 520)):
    angle = math.radians(turn)
    camera.location = target + Vector((math.sin(angle) * distance, -math.cos(angle) * distance, 0.02))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    render = bpy.context.scene.render
    render.resolution_x, render.resolution_y = size
    render.filepath = path
    render.image_settings.file_format = "PNG"
    begun = time.time()
    bpy.ops.render.render(write_still=True)
    print("PICTURE", os.path.basename(path), round(time.time() - begun), "s", flush=True)


def export(folder, names):
    services = {"targets": LocationService.get_mpfb_data("targets"), "load": TargetService.load_target,
                "refit": lambda thing, body: ClothesService.fit_clothes_to_human(thing, body)}
    for name in names:
        clear()
        who = PEOPLE[name]
        made, body, rig = build(who, rigged=True)
        data = Exporter(services, name, who, made, body, rig).run(folder)
        clear()
        proof(folder, name, data)


def unpack(text, kind, width):
    return np.frombuffer(base64.b64decode(text), kind).reshape(-1, width)


def proof(folder, name, data):
    """Photographs made only from the exported files, so what is looked at is what the engine gets."""
    points, faces = unpack(data["v"], "<f4", 3).copy(), unpack(data["t"], "<i4", 3)
    uv, slot = unpack(data["uv"], "<f4", 2), unpack(data["m"], "<u1", 1)[:, 0]
    index, share = unpack(data["wi"], "<u1", 4), unpack(data["ww"], "<f4", 4)
    back = lambda p: np.asarray(p) * np.array((0.01, -0.01, 0.01))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(back(points).tolist(), [], faces.tolist())
    mesh.polygons.foreach_set("material_index", slot.astype(np.int32))
    layer = mesh.uv_layers.new()
    corner = np.stack((uv[:, 0], 1 - uv[:, 1]), 1)[faces.reshape(-1)]
    layer.uv.foreach_set("vector", corner.astype(np.float32).ravel())
    mesh.normals_split_custom_set_from_vertices(unpack(data["n"], "<f4", 3) * np.array((1.0, -1.0, 1.0)))
    for name_of_slot in data["slots"]:
        look = data["looks"][name_of_slot]
        material = bpy.data.materials.new(name_of_slot)
        material.use_nodes = True
        nodes, links = material.node_tree.nodes, material.node_tree.links
        shader = nodes["Principled BSDF"]
        shader.inputs["Roughness"].default_value = {"skin": 0.45, "eye": 0.08, "teeth": 0.25, "hair": 0.55, "cloth": 0.8}[look["kind"]]
        if look.get("colour"):
            colour = nodes.new("ShaderNodeTexImage")
            colour.image = bpy.data.images.load(os.path.join(folder, look["colour"]))
            links.new(colour.outputs["Color"], shader.inputs["Base Color"])
            if look["colour"].endswith(".png"):
                links.new(colour.outputs["Alpha"], shader.inputs["Alpha"])
        if look.get("relief"):
            bumps = nodes.new("ShaderNodeTexImage")
            bumps.image = bpy.data.images.load(os.path.join(folder, look["relief"]))
            bumps.image.colorspace_settings.name = "Non-Color"
            turn, flip = nodes.new("ShaderNodeNormalMap"), nodes.new("ShaderNodeSeparateColor")
            join, less = nodes.new("ShaderNodeCombineColor"), nodes.new("ShaderNodeMath")
            less.operation, less.inputs[0].default_value = "SUBTRACT", 1.0
            links.new(bumps.outputs["Color"], flip.inputs[0])
            links.new(flip.outputs[0], join.inputs[0]); links.new(flip.outputs[1], less.inputs[1]); links.new(less.outputs[0], join.inputs[1]); links.new(flip.outputs[2], join.inputs[2])
            links.new(join.outputs[0], turn.inputs["Color"]); links.new(turn.outputs[0], shader.inputs["Normal"])
        if look["kind"] == "skin":
            shader.inputs["Subsurface Weight"].default_value = 0.25
            shader.inputs["Subsurface Scale"].default_value = 0.01
        mesh.materials.append(material)
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    eyes = points[faces[slot == data["slots"].index("Eyes")].reshape(-1)]
    face = Vector(back(eyes.mean(0))) + Vector((0, 0, -0.035))
    camera = studio(face)

    def show(moved):
        mesh.vertices.foreach_set("co", back(moved).astype(np.float32).ravel())
        mesh.update()

    def with_moves(**amounts):
        moved = points.copy()
        for move, amount in amounts.items():
            if move in data["moves"]:
                step = data["moves"][move]
                moved[unpack(step["i"], "<i4", 1)[:, 0]] += amount * unpack(step["d"], "<f4", 3)
        return moved

    photograph(camera, face, 20, 0.95, os.path.join(folder, f"proof-{name}-0.png"))
    show(with_moves(Blink=1.0, Smile=0.7))
    photograph(camera, face, 0, 0.95, os.path.join(folder, f"proof-{name}-1.png"))
    show(with_moves(JawOpen=0.6, BrowsWorry=1.0, LookSide=0.8))
    photograph(camera, face, -20, 0.95, os.path.join(folder, f"proof-{name}-2.png"))
    # Elbows bent and one arm raised: the bones have to hold the right flesh.
    joints = {k: np.array(v) for k, v in JOINTS[data["frame"]].items()}
    moved = points.copy()
    limb = {}
    for side, raise_ in (("_l", 35), ("_r", -20)):
        sign = 1 if side == "_l" else -1
        about = lambda axis, degrees: np.array(Matrix.Rotation(math.radians(degrees), 3, axis))
        shoulder = about("Y", sign * -raise_)
        elbow = shoulder @ about("X", 45)
        for bone in data["bones"]:
            if not bone.endswith(side):
                continue
            if bone.startswith("upperarm"):
                limb[bone] = (shoulder, joints["upperarm" + side], joints["upperarm" + side])
            elif bone.split("_")[0] in ("lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb"):
                at = joints["upperarm" + side] + shoulder @ (joints["lowerarm" + side] - joints["upperarm" + side])
                limb[bone] = (elbow, joints["lowerarm" + side], at)
    moved[:] = 0
    for k in range(4):
        for number, bone in enumerate(data["bones"]):
            m, a, A = limb.get(bone, (np.eye(3), np.zeros(3), np.zeros(3)))
            near = index[:, k] == number
            moved[near] += share[near, k, None] * (A + (points[near] - a) @ m.T)
    show(moved)
    photograph(camera, Vector((0, 0, 0.9)), 25, 5.4, os.path.join(folder, f"proof-{name}-3.png"))


def look(folder, names):
    for name in names:
        clear()
        made = build(PEOPLE[name])
        face = middle_of(made["eyes"]) + Vector((0, 0, -0.035))
        camera = studio(face)
        for index, (turn, distance) in enumerate(((0, 1.15), (32, 1.15), (-75, 1.2))):
            photograph(camera, face, turn, distance, os.path.join(folder, f"{name}-{index}.png"))
        photograph(camera, face + Vector((0, 0, -0.75)), 20, 5.2, os.path.join(folder, f"{name}-3.png"))


def brows(folder, name):
    root = AssetService.get_asset_roots("eyebrows")
    for path in sorted(str(p) for p in AssetService.find_asset_files_matching_pattern(root, "*.mhclo")):
        clear()
        kind = os.path.basename(path)[:-6]
        made = build(dict(PEOPLE[name], brows=kind, clothes=[]))
        face = middle_of(made["eyes"])
        camera = studio(face)
        bpy.context.scene.cycles.samples = 10
        photograph(camera, face, 15, 0.7, os.path.join(folder, f"Brows-{kind}.png"), (240, 200))


def parts(folder, share, shares):
    """Photographs its share of everything that can be worn, on a plain person, and lists all parts."""
    listing = {}
    for kind, ending in (("hair", "mhclo"), ("eyebrows", "mhclo"), ("eyelashes", "mhclo"), ("clothes", "mhclo"), ("eyes", "mhclo"), ("teeth", "mhclo"), ("skins", "mhmat"), ("eyes", "mhmat"), ("hair", "mhmat")):
        root = AssetService.get_asset_roots(kind)
        listing[kind + "." + ending] = sorted(str(p) for p in AssetService.find_asset_files_matching_pattern(root, "*." + ending))
    json.dump(listing, open(os.path.join(folder, "parts.json"), "w"), indent=1)
    worn = [("Hair", p) for p in listing["hair.mhclo"]] + [("Clothes", p) for p in listing["clothes.mhclo"]]
    for kind, path in worn[share::shares]:
        clear()
        name = os.path.basename(path)[:-6]
        try:
            made = build(dict(PEOPLE["Lucian"], hair=None, clothes=[]))
            HumanService.add_mhclo_asset(path, made["body"], asset_type=kind)
        except Exception as problem:
            print("SKIPPED", name, problem, flush=True)
            continue
        face = middle_of(made["eyes"])
        close = kind == "Hair" or any(word in path.lower() for word in ("hat", "cap", "beard", "moust", "glasses", "mask"))
        camera = studio(face)
        bpy.context.scene.cycles.samples = 10
        if close:
            photograph(camera, face, 35, 1.6, os.path.join(folder, f"{kind}-{name}.png"), (240, 280))
        else:
            photograph(camera, face + Vector((0, 0, -0.72)), 25, 4.6, os.path.join(folder, f"{kind}-{name}.png"), (240, 420))


os.makedirs(ARGS[1], exist_ok=True)
if os.environ.get("PARTS_FOLDER"):
    install_parts(os.environ["PARTS_FOLDER"])
if ARGS[0] == "look":
    look(ARGS[1], ARGS[2:] or list(PEOPLE))
elif ARGS[0] == "export":
    export(ARGS[1], ARGS[2:] or list(PEOPLE))
elif ARGS[0] == "brows":
    brows(ARGS[1], ARGS[2])
elif ARGS[0] == "parts":
    parts(ARGS[1], int(ARGS[2]), int(ARGS[3]))
