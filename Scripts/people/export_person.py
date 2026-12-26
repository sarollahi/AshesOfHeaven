"""Turns a person built in Blender into what the engine needs: one skinned surface on the game's
skeleton, its face movements and its pictures. Scripts/AuthorPeople.py makes the assets from it."""
import base64
import gzip
import json
import math
import os

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

from fit_pose import Fit, normals

HERE = os.path.dirname(os.path.abspath(__file__))
JOINTS = json.load(open(os.path.join(HERE, "game_joints.json")))["joints"]
UNITS = "expression/units/caucasian/"
# What a face can do. Every movement is made of the human model's own ones.
MOVES = {
    "Blink": ("eye-left-closure", "eye-right-closure"),
    "Wide": ("eye-left-opened-up", "eye-right-opened-up"),
    "BrowsDown": ("eyebrows-left-down", "eyebrows-right-down"),
    "BrowsWorry": ("eyebrows-left-inner-up", "eyebrows-right-inner-up"),
    "JawOpen": ("mouth-open",),
    "Smile": ("mouth-corner-puller",),
    "Frown": ("mouth-depression",),
    "Press": ("mouth-compression",),
    "Round": ("mouth-parling",),
}
RIGID = ("eyes", "teeth", "tongue", "hair", "eyebrows", "eyelashes", "beard")


def pack(array, kind):
    return base64.b64encode(np.ascontiguousarray(array, dtype=kind).tobytes()).decode()


def tuck(points, facing, triangles, frame):
    """Draws a suit in where it would come out through the plates that are worn over it."""
    worn = json.load(gzip.open(os.path.join(HERE, "worn_armor.json.gz")))["frames"][frame]
    plates = BVHTree.FromPolygons(worn["v"], worn["t"])
    low, high = np.min(worn["v"], 0) - 1, np.max(worn["v"], 0) + 1
    depth = np.zeros(len(points))
    for number in np.nonzero(((points > low) & (points < high)).all(1))[0]:
        at, out = Vector(points[number].tolist()), Vector(facing[number].tolist())
        under = plates.ray_cast(at + out * 0.05, -out, 5.0)
        # Either it is above the plate, or so close below that a bent knee would push it through.
        if under[0] is not None and plates.ray_cast(at + out * 0.05, out, 8.0)[0] is None:
            depth[number] = under[3] + 1.5
        else:
            over = plates.ray_cast(at, out, 1.2)
            if over[0] is not None:
                depth[number] = 0.5
    pairs = np.concatenate((triangles[:, [0, 1]], triangles[:, [1, 2]], triangles[:, [2, 0]]))
    pairs = np.concatenate((pairs, pairs[:, ::-1]))
    ways = np.bincount(pairs[:, 0], minlength=len(points))
    needed = depth.copy()
    for _ in range(6):
        around = np.bincount(pairs[:, 0], weights=depth[pairs[:, 1]], minlength=len(points)) / np.maximum(ways, 1)
        depth = np.maximum(needed, around * 0.92)
    print("TUCK", int((needed > 0.6).sum()), "deepest", round(float(needed.max()), 1))
    return points - facing * depth[:, None]


def material_of(path):
    """The pictures an .mhmat file names."""
    out = {}
    for line in open(path, encoding="utf-8", errors="replace"):
        words = line.split(None, 1)
        if len(words) == 2 and words[0].lower() in ("diffusetexture", "normalmaptexture", "bumpmaptexture"):
            picture = os.path.join(os.path.dirname(path), words[1].strip())
            if os.path.exists(picture):
                out[words[0].lower()] = picture
    return out


def garment_material(path):
    for line in open(path, encoding="utf-8", errors="replace"):
        words = line.split(None, 1)
        if len(words) == 2 and words[0].lower() == "material":
            return os.path.join(os.path.dirname(path), words[1].strip())
    return None


def read_picture(path, size=None):
    image = bpy.data.images.load(path, check_existing=False)
    if size and max(image.size) > size:
        image.scale(max(1, round(image.size[0] * size / max(image.size))), max(1, round(image.size[1] * size / max(image.size))))
    w, h = image.size
    pixels = np.empty(w * h * 4, np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(h, w, 4)   # the first row is the lowest


def write_picture(path, pixels, keep_alpha):
    h, w = pixels.shape[:2]
    image = bpy.data.images.new("out", w, h, alpha=bool(keep_alpha))
    image.colorspace_settings.name = "sRGB"
    image.pixels.foreach_set(np.ascontiguousarray(pixels, np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG" if path.endswith(".png") else "JPEG"
    image.save(quality=93)
    bpy.data.images.remove(image)


def resample(pixels, box, size):
    """A part of a picture (u0, v0, u1, v1) at a new size (wide, high), smoothly."""
    h, w = pixels.shape[:2]
    u = box[0] + (np.arange(size[0]) + 0.5) / size[0] * (box[2] - box[0])
    v = box[1] + (np.arange(size[1]) + 0.5) / size[1] * (box[3] - box[1])
    x, y = np.clip(u * w - 0.5, 0, w - 1.001), np.clip(v * h - 0.5, 0, h - 1.001)
    x0, y0 = x.astype(int), y.astype(int)
    fx, fy = (x - x0)[None, :, None], (y - y0)[:, None, None]
    row = lambda r: pixels[r][:, x0] * (1 - fx) + pixels[r][:, x0 + 1] * fx
    return row(y0) * (1 - fy) + row(y0 + 1) * fy


def blur(field, reach):
    k = np.exp(-0.5 * (np.arange(-3 * reach, 3 * reach + 1) / reach) ** 2)
    k /= k.sum()
    pad = len(k) // 2
    for axis in (0, 1):
        wide = np.pad(field, [(pad, pad) if a == axis else (0, 0) for a in (0, 1)], mode="edge")
        field = np.apply_along_axis(lambda line: np.convolve(line, k, "valid"), axis, wide)
    return field


def relief(pixels, strength):
    """Pores and wrinkles are painted dark in the skin picture; read that as depth."""
    light = pixels[:, :, :3] @ np.array((0.3, 0.5, 0.2))
    height = (light - blur(light, 2)) * 1.0 + (blur(light, 2) - blur(light, 10)) * 0.8
    height = np.clip(height, -0.06, 0.06)
    x = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    y = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.stack((-x, y, np.ones_like(x)), 2)   # the engine's green points down the picture
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return np.concatenate((n * 0.5 + 0.5, np.ones(x.shape + (1,))), 2)


def tint(pixels, colour, strength=1.0):
    light = pixels[:, :, :3] @ np.array((0.3, 0.5, 0.2))
    middle = light[pixels[:, :, 3] > 0.5].mean() if (pixels[:, :, 3] > 0.5).any() else light.mean()
    painted = np.clip((light / max(middle, 1e-3))[:, :, None] * np.array(colour), 0, 1)
    out = pixels.copy()
    out[:, :, :3] = pixels[:, :, :3] * (1 - strength) + painted * strength
    return out


class Exporter:
    def __init__(self, services, name, who, made, body, rig):
        self.services, self.name, self.who, self.made, self.body, self.rig = services, name, who, made, body, rig
        for thing in made.values():
            for modifier in thing.modifiers:
                if modifier.type in ("ARMATURE", "SUBSURF"):
                    modifier.show_viewport = modifier.show_render = False
        self.fit = Fit(self.person_joints(), JOINTS["SKM_" + who.get("frame", "Manny") + "_Simple"])

    def person_joints(self):
        out = {}
        for bone in self.rig.data.bones:
            place = self.rig.matrix_world
            out[bone.name] = [self.space(np.array(place @ p))[0] for p in (bone.head_local, bone.tail_local)]
        return out

    @staticmethod
    def space(points):
        return np.atleast_2d(points) * np.array((100.0, -100.0, 100.0))

    def points(self, thing):
        bpy.context.view_layer.update()
        seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = seen.to_mesh()
        flat = np.empty(len(mesh.vertices) * 3, np.float32)
        mesh.vertices.foreach_get("co", flat)
        place = np.array(thing.matrix_world)
        seen.to_mesh_clear()
        return self.space(flat.reshape(-1, 3) @ place[:3, :3].T + place[:3, 3])

    def surface(self, thing):
        """Triangles, their picture coordinates, and the skin weights of every vertex."""
        seen = thing.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = seen.to_mesh()
        mesh.calc_loop_triangles()
        corners = np.empty(len(mesh.loop_triangles) * 3, np.int32)
        loops = np.empty(len(mesh.loop_triangles) * 3, np.int32)
        mesh.loop_triangles.foreach_get("vertices", corners)
        mesh.loop_triangles.foreach_get("loops", loops)
        uv = np.empty(len(mesh.loops) * 2, np.float32)
        mesh.uv_layers.active.uv.foreach_get("vector", uv)
        uv = uv.reshape(-1, 2)[loops]
        names = {g.index: g.name for g in thing.vertex_groups}
        weights = {}
        for vertex in mesh.vertices:
            for g in vertex.groups:
                bone = names.get(g.group)
                if bone in self.rig.data.bones:
                    weights.setdefault(bone, np.zeros(len(mesh.vertices)))[vertex.index] = g.weight
        seen.to_mesh_clear()
        return corners.reshape(-1, 3), uv.reshape(-1, 3, 2), weights

    def moved_points(self):
        """Every part's points at rest and for each movement of the face."""
        root = self.services["targets"]
        load = self.services["load"]
        parts = {k: t for k, t in self.made.items() if k in RIGID and k != "hair"}
        rest = {k: self.points(t) for k, t in self.made.items()}
        moves = {}
        for move, units in MOVES.items():
            keys = []
            for unit in units:
                before = {k.name for k in self.body.data.shape_keys.key_blocks}
                load(self.body, os.path.join(root, UNITS + unit + ".target.gz"), weight=1.0)
                keys += [k for k in self.body.data.shape_keys.key_blocks if k.name not in before]
            for thing in parts.values():
                self.services["refit"](thing, self.body)
            moves[move] = {k: self.points(t) for k, t in self.made.items() if k in parts or k == "body"}
            for key in keys:
                key.value = 0.0
        for thing in parts.values():
            self.services["refit"](thing, self.body)
        # The eyes turn about their own middles.
        eyes = rest["eyes"]
        for move, axis in (("LookSide", 2), ("LookUp", 0)):
            turned, angle = eyes.copy(), math.radians(20)
            for side in (eyes[:, 0] > 0, eyes[:, 0] <= 0):
                middle = (eyes[side].min(0) + eyes[side].max(0)) / 2
                p = eyes[side] - middle
                c, s = math.cos(angle), math.sin(angle)
                m = np.array(((c, -s, 0), (s, c, 0), (0, 0, 1))) if axis == 2 else np.array(((1, 0, 0), (0, c, -s), (0, s, c)))
                turned[side] = p @ m.T + middle
            moves[move] = {"eyes": turned}
        return rest, moves

    def run(self, folder):
        os.makedirs(folder, exist_ok=True)
        rest, moves = self.moved_points()
        slots, pictures = [], {}
        out = {k: [] for k in ("v", "n", "uv", "t", "m", "wi", "ww")}
        morphs = {move: {"i": [], "d": [], "n": []} for move in moves}
        bones, count = [], 0
        for key, thing in self.made.items():
            triangles, uv, weights = self.surface(thing)
            points = rest[key]
            if key in RIGID:
                weights = {"head": np.ones(len(points))}
            placed, turned = self.fit.carry(points, weights)
            # A garment that is worn over another one stands off a little.
            loose = self.who.get("loose", {}).get(key, 0.0)
            if loose:
                placed = placed + normals(placed, triangles[:, [0, 2, 1]]) * loose
            if self.who.get("armored") and thing is not self.body and key not in RIGID:
                placed = tuck(placed, normals(placed, triangles[:, [0, 2, 1]]), triangles, "SKM_" + self.who.get("frame", "Manny") + "_Simple")
            names, order, share = self.fit.engine_weights(placed, weights)
            for bone in names:
                if bone not in bones:
                    bones.append(bone)
            order = np.array([bones.index(b) for b in names], np.uint8)[order]
            facing = normals(placed, triangles[:, [0, 2, 1]])
            for slot, chosen, slot_uv in self.split(key, thing, triangles, uv, weights, pictures):
                corner = triangles[chosen].reshape(-1)
                table = np.concatenate((corner[:, None], np.round(slot_uv.reshape(-1, 2) * 65536).astype(np.int64)), 1)
                single, first, back = np.unique(table, axis=0, return_index=True, return_inverse=True)
                vertex = single[:, 0].astype(int)
                flat = slot_uv.reshape(-1, 2)[first]
                out["v"].append(placed[vertex]); out["n"].append(facing[vertex])
                out["uv"].append(np.stack((flat[:, 0], 1 - flat[:, 1]), 1))
                out["t"].append(back.reshape(-1, 3) + count)
                out["m"].append(np.full(len(chosen), len(slots), np.uint8))
                out["wi"].append(order[vertex]); out["ww"].append(share[vertex])
                slots.append(slot)
                for move, places in moves.items():
                    if key not in places:
                        continue
                    step = np.einsum("nij,nj->ni", turned, places[key] - points)
                    if not (np.abs(step[vertex]).max() > 0.01):
                        continue
                    bent = normals(placed + step, triangles[:, [0, 2, 1]]) - facing
                    near = np.nonzero(np.abs(step[vertex]).max(1) > 0.004)[0]
                    morphs[move]["i"].append(near + count)
                    morphs[move]["d"].append(step[vertex][near]); morphs[move]["n"].append(bent[vertex][near])
                count += len(vertex)
        low = min(v[:, 2].min() for v in out["v"])
        self.save_pictures(folder, pictures)
        for look in pictures.values():
            # Eyebrows without a picture take the colour of the hair, darker. A tone is linear.
            if look["kind"] == "hair" and not look.get("file") and pictures.get("Hair", {}).get("colour"):
                hair = read_picture(os.path.join(folder, pictures["Hair"]["colour"]), 128)
                hair = hair[hair[..., 3] > 0.5][:, :3]
                light = np.where(hair <= 0.04045, hair / 12.92, ((hair + 0.055) / 1.055) ** 2.4)
                look["tone"] = [round(float(c), 4) for c in 0.45 * light.mean(0)]
        whole = {k: np.concatenate(v) for k, v in out.items()}
        data = {"name": self.name, "frame": "SKM_" + self.who.get("frame", "Manny") + "_Simple", "slots": slots, "bones": bones,
                "looks": {s: {k: v for k, v in p.items() if k in ("kind", "colour", "relief", "tone")} for s, p in pictures.items()},
                "v": pack(whole["v"], "<f4"), "n": pack(whole["n"], "<f4"), "uv": pack(whole["uv"], "<f4"), "t": pack(whole["t"], "<i4"),
                "m": pack(whole["m"], "<u1"), "wi": pack(whole["wi"], "<u1"), "ww": pack(whole["ww"], "<f4"),
                "moves": {m: {"i": pack(np.concatenate(p["i"]), "<i4"), "d": pack(np.concatenate(p["d"]), "<f4"), "n": pack(np.concatenate(p["n"]), "<f4")}
                          for m, p in morphs.items() if p["i"]}}
        with gzip.open(os.path.join(folder, self.name + ".json.gz"), "wt") as handle:
            json.dump(data, handle)
        print("PERSON", self.name, "vertices", len(whole["v"]), "triangles", len(whole["t"]), "bones", len(bones), "slots", slots,
              "lowest", round(float(low), 2), "highest", round(float(whole["v"][:, 2].max()), 2), "size", round(self.fit.size, 3),
              "moves", {m: len(np.concatenate(p["i"])) for m, p in morphs.items() if p["i"]}, flush=True)
        return data

    def split(self, key, thing, triangles, uv, weights, pictures):
        """The material slots of a part, with the triangles and picture coordinates of each."""
        everything = np.arange(len(triangles))
        if key == "body":
            skin = material_of(self.who["skin_file"])["diffusetexture"]
            above = sum(weights.get(b, 0) for b in ("head", "neck_01"))
            face = self.one_piece(uv, above[triangles].min(1) > 0.5)
            box = self.box(uv[face])
            pictures["Face"] = {"kind": "skin", "file": skin, "box": box, "size": (self.who.get("face_size", 2048) // 2, self.who.get("face_size", 2048)), "strength": self.who.get("relief", 11.0)}
            pictures["Skin"] = {"kind": "skin", "file": skin, "box": (0, 0, 1, 1), "size": (1024, 1024), "strength": 8.0}
            span = np.array((box[2] - box[0], box[3] - box[1]))
            yield "Face", everything[face], (uv[face] - np.array(box[:2])) / span
            if (~face).any():
                yield "Skin", everything[~face], uv[~face]
            return
        source = self.who["files"][key]
        look = material_of(source) if source else {}
        kind = {"eyes": "eye", "teeth": "teeth", "tongue": "teeth"}.get(key, "hair" if key in RIGID else "cloth")
        slot = {"eyes": "Eyes", "teeth": "Teeth", "tongue": "Tongue", "hair": "Hair", "eyebrows": "Brows", "eyelashes": "Lashes", "beard": "Beard"}.get(key, "Cloth_" + key)
        colour = look.get("diffusetexture")
        chosen = everything
        if kind == "eye" and colour:
            # The clear front of the eye has a see-through place in the picture. The shine comes from the material instead.
            pixels = read_picture(colour)
            middle = np.clip(uv.mean(1), 0, 0.9999)
            alpha = pixels[(middle[:, 1] * pixels.shape[0]).astype(int), (middle[:, 0] * pixels.shape[1]).astype(int), 3]
            chosen = everything[alpha > 0.5]
            print("EYES", self.name, len(everything), "kept", len(chosen), os.path.basename(colour), pixels.shape, flush=True)
        pictures[slot] = {"kind": kind, "file": colour, "normal": look.get("normalmaptexture"), "size": 512 if kind in ("eye", "teeth") else 1024,
                          "tint": self.who.get("tints", {}).get(key)}
        yield slot, chosen, uv[chosen]

    @staticmethod
    def one_piece(uv, chosen):
        """Of the chosen triangles only those that lie together in the picture; the inside of the mouth is far away in it."""
        picked = np.nonzero(chosen)[0]
        points, corner = np.unique(np.round(uv[picked].reshape(-1, 2) * 16384).astype(np.int64), axis=0, return_inverse=True)
        corner = corner.reshape(-1, 3)
        label = np.arange(len(points))
        while True:
            low = label[corner].min(1)
            after = label.copy()
            np.minimum.at(after, corner.reshape(-1), np.repeat(low, 3))
            if (after == label).all():
                break
            label = after
        piece = label[corner[:, 0]]
        a, b = uv[picked][:, 1] - uv[picked][:, 0], uv[picked][:, 2] - uv[picked][:, 0]
        area = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0])
        sizes = {int(k): float(area[piece == k].sum()) for k in np.unique(piece)}
        largest = max(sizes, key=sizes.get)
        print("PIECES", len(sizes), "largest", round(sizes[largest] / 2, 4), "of", round(sum(sizes.values()) / 2, 4), flush=True)
        out = np.zeros_like(chosen)
        out[picked[piece == largest]] = True
        return out

    @staticmethod
    def box(uv):
        low, high = uv.reshape(-1, 2).min(0), uv.reshape(-1, 2).max(0)
        side = (high - low) * 0.01
        low, high = np.clip(low - side, 0, 1), np.clip(high + side, 0, 1)
        return float(low[0]), float(low[1]), float(high[0]), float(high[1])

    def save_pictures(self, folder, pictures):
        for slot, p in pictures.items():
            if not p.get("file"):
                continue
            pixels = read_picture(p["file"])
            before = pixels.shape[:2]
            if p["kind"] == "skin":
                pixels = resample(pixels, p["box"], p["size"])
                p["relief"] = f"{self.name}_{slot}_N.jpg"
                write_picture(os.path.join(folder, p["relief"]), relief(pixels, p["strength"]), False)
            else:
                pixels = read_picture(p["file"], p["size"])
                if p.get("tint"):
                    pixels = tint(pixels, *p["tint"])
                if p.get("normal"):
                    p["relief"] = f"{self.name}_{slot}_N.jpg"
                    normal = read_picture(p["normal"], p["size"])
                    normal[:, :, 1] = 1 - normal[:, :, 1]
                    write_picture(os.path.join(folder, p["relief"]), normal, False)
            clear = p["kind"] in ("hair", "cloth") and pixels[:, :, 3].min() < 0.9
            p["colour"] = f"{self.name}_{slot}_C" + (".png" if clear else ".jpg")
            write_picture(os.path.join(folder, p["colour"]), pixels, clear)
            print("PIXELS", self.name, slot, before, "->", pixels.shape[:2], "box", [round(x, 3) for x in p.get("box", ())], "see-through" if clear else "", flush=True)
