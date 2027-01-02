"""Plain clay pictures, to judge a shape: look.save(path, [(points, faces)], views)"""
import bpy, math, numpy as np
from mathutils import Vector


def thing(name, p, tri, quad=None, smooth=True):
    me = bpy.data.meshes.new(name); faces = [] if quad is None or not len(quad) else quad.tolist()
    me.from_pydata(p.tolist(), [], faces + (tri.tolist() if tri is not None and len(tri) else []))
    if smooth: me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    me.update(); ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob); return ob


def clay(color=(0.42, 0.40, 0.38), rough=0.5):
    m = bpy.data.materials.new("clay"); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1); b.inputs["Roughness"].default_value = rough; return m


def stage(samples=24, size=(960, 720)):
    s = bpy.context.scene; s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = samples; s.cycles.use_denoising = True
    s.render.resolution_x, s.render.resolution_y = size; s.render.threads_mode = "FIXED"; s.render.threads = 2; s.cycles.max_bounces = 3
    w = bpy.data.worlds.new("w"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.055, 0.065, 1); s.world = w
    s.view_settings.view_transform = "AgX"


def lamp(at, to, power, size=0.5, color=(1, 1, 1)):
    l = bpy.data.lights.new("l", "AREA"); l.energy = power; l.size = size; l.color = color
    o = bpy.data.objects.new("l", l); o.location = at; o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o); return o


def shoot(path, at, to, lens=60):
    c = bpy.data.cameras.new("c"); c.lens = lens; o = bpy.data.objects.new("c", c); o.location = at
    o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o)
    bpy.context.scene.camera = o; bpy.context.scene.render.filepath = path; bpy.ops.render.render(write_still=True)


def empty():
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
