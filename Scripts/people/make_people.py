"""Builds the people of Chapter One from the openly licensed MakeHuman model, in Blender with MPFB.

  blender -b -P make_people.py -- look OUTPUT NAME...     photographs of a person, to judge the face
  blender -b -P make_people.py -- parts OUTPUT N OF       photographs of every hair and garment, in shares, and a list of all parts

Runs on GitHub (.github/workflows/people.yml), where MPFB and its CC0 parts are fetched for the run.
"""
import importlib
import json
import math
import os
import sys
import time

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ARGS = sys.argv[sys.argv.index("--") + 1:]
PEOPLE = json.load(open(os.path.join(HERE, "people.json")))["people"]


def service(module, name):
    for loaded in list(sys.modules):
        if loaded.endswith("mpfb.services." + module):
            return getattr(importlib.import_module(loaded), name)
    raise SystemExit("MPFB is not installed: " + module)


HumanService = service("humanservice", "HumanService")
TargetService = service("targetservice", "TargetService")
LocationService = service("locationservice", "LocationService")
AssetService = service("assetservice", "AssetService")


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


def build(who):
    shape = {"cupsize": 0.45, "firmness": 0.6} | who["shape"]
    body = HumanService.create_human(macro_detail_dict=shape)
    shape_face(body, who.get("face", {}))
    HumanService.set_character_skin(part(who["skin"], "skins", ".mhmat"), body, skin_type="ENHANCED_SSS")
    made = {"body": body}
    for kind, name, label in (("eyes", "high-poly", "Eyes"), ("eyebrows", who.get("brows"), "Eyebrows"), ("eyelashes", who.get("lashes"), "Eyelashes"),
                              ("teeth", "teeth_base", "Teeth"), ("tongue", "tongue01", "Tongue"), ("hair", who.get("hair"), "Hair")):
        if name:
            made[kind] = HumanService.add_mhclo_asset(part(name, kind), body, asset_type=label)
    for name in who.get("clothes", []):
        made[name] = HumanService.add_mhclo_asset(part(name, "clothes"), body, asset_type="Clothes")
    bpy.context.view_layer.update()
    return made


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


def look(folder, names):
    for name in names:
        clear()
        made = build(PEOPLE[name])
        face = middle_of(made["eyes"]) + Vector((0, 0, -0.035))
        camera = studio(face)
        for index, (turn, distance) in enumerate(((0, 1.15), (32, 1.15), (-75, 1.2))):
            photograph(camera, face, turn, distance, os.path.join(folder, f"{name}-{index}.png"))
        photograph(camera, face + Vector((0, 0, -0.75)), 20, 5.2, os.path.join(folder, f"{name}-3.png"))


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
elif ARGS[0] == "parts":
    parts(ARGS[1], int(ARGS[2]), int(ARGS[3]))
