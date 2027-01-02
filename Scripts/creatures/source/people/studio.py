"""Inside Blender: studio.py -- <Name> <out.png> <w> <h> <samples> <eye> <to> <lens> <light: test|dark> ; builds the person (rest pose) and photographs it."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bpy, numpy as np, look, person, face, heads, wear, act
from made import MADE, BUILD, eye_place
EYES = dict(Lucian="brown", Maya="brown", Ivo="ice", Sael="ice", Survivor="ice", WalkerMan="brown", WalkerWoman="brown")


def picture(path, plain=False): i = bpy.data.images.load(path, check_existing=True); i.colorspace_settings.name = "Non-Color" if plain else "sRGB"; return i


def material(name, pre, skin=False):
    m = bpy.data.materials.new(name); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; link = t.links.new; n = {}
    for k in ("color", "normal", "orm"): n[k] = t.nodes.new("ShaderNodeTexImage"); n[k].image = picture(f"{pre}_{k}.png", k != "color")
    link(n["color"].outputs[0], b.inputs["Base Color"]); nm = t.nodes.new("ShaderNodeNormalMap"); link(n["normal"].outputs[0], nm.inputs["Color"]); link(nm.outputs[0], b.inputs["Normal"]); s = t.nodes.new("ShaderNodeSeparateColor"); link(n["orm"].outputs[0], s.inputs[0]); link(s.outputs[1], b.inputs["Roughness"]); link(s.outputs[2], b.inputs["Metallic"])
    if skin: b.inputs["Subsurface Weight"].default_value = 0.35; b.inputs["Subsurface Radius"].default_value = (1.0, 0.30, 0.16); b.inputs["Subsurface Scale"].default_value = 0.0045; b.inputs["Specular IOR Level"].default_value = 0.42
    return m


def add(name, v, t, uv=None, m=None, n=None, at=(0, 0, 0)):
    o = look.thing(name, v + np.array(at, np.float32), t)
    if uv is not None: o.data.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.astype(np.float32).ravel())
    if n is not None: o.data.normals_split_custom_set_from_vertices(n.tolist())
    if m: o.data.materials.append(m)
    return o


def build(name):
    j = person.joints(BUILD[name][0]); O = eye_place(j); P = lambda k: os.path.join(MADE, k); g = lambda k: np.load(P(k)); out = {}
    for part in ("head", "suit", "plates"): a = g(f"{name}_{part}_mesh.npz"); out[part] = add(part, act.Actor(name).closed(a["v"]).astype(np.float32) if part == "head" else a["v"], a["t"], a["uv"], material(part, P(f"{name}_{part}"), part == "head"), None, O if part == "head" else (0, 0, 0))
    m = bpy.data.materials.new("eye"); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; i = t.nodes.new("ShaderNodeTexImage"); i.image = picture(P(f"eye_{EYES[name]}.png")); t.links.new(i.outputs[0], b.inputs["Base Color"]); b.inputs["Roughness"].default_value = 0.035; b.inputs["Specular IOR Level"].default_value = 0.7; b.inputs["Coat Weight"].default_value = 1; b.inputs["Coat Roughness"].default_value = 0.01
    a = g("eye.npz"); w = dict(face.CALM, **heads.WHO[name]); at = heads.places(w)["eye"]; E = face.EYE + at
    for s in (1, -1): out[f"eye{s}"] = add("eye", a["v"], a["t"], a["uv"], m, None, O + E * (1, s, 1))
    dark = wear.HAIR[name][0]; m = bpy.data.materials.new("hair"); m.use_nodes = True; t = m.node_tree; b = t.nodes["Principled BSDF"]; i = t.nodes.new("ShaderNodeTexImage"); i.image = picture(P("hair_color.png")); x = t.nodes.new("ShaderNodeMix"); x.data_type = "RGBA"; x.blend_type = "MULTIPLY"; x.inputs[0].default_value = 1; x.inputs[7].default_value = (*(dark * 3.2), 1); t.links.new(i.outputs[0], x.inputs[6]); t.links.new(x.outputs[2], b.inputs["Base Color"]); t.links.new(i.outputs[1], b.inputs["Alpha"]); b.inputs["Roughness"].default_value = 0.44; b.inputs["Anisotropic"].default_value = 0.7; b.inputs["Specular IOR Level"].default_value = 0.38
    a = g(name + "_hair.npz"); out["hair"] = add("hair", a["v"], a["t"], a["uv"], m, a["n"], O); k = bpy.data.materials.new("lash"); k.use_nodes = True; k.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.008, 0.006, 0.005, 1); a = g(name + "_lashes.npz"); out["lash"] = add("lash", a["v"], a["t"], None, k, None, O); return out, j, O


if __name__ == "__main__":
    A = sys.argv[sys.argv.index("--") + 1:]; t0 = time.time(); v = lambda s: tuple(float(x) for x in s.split(",")); look.empty(); build(A[0]); look.stage(int(A[4]), (int(A[2]), int(A[3]))); sc = bpy.context.scene; sc.cycles.use_adaptive_sampling = True; sc.cycles.adaptive_threshold = 0.03; sc.cycles.transparent_max_bounces = 24; bg = sc.world.node_tree.nodes["Background"]; to = np.array(v(A[6])); L = lambda p, *a: look.lamp(tuple(to + np.array(p)), tuple(to), *a)
    if A[8] == "test": bg.inputs[0].default_value = (0.10, 0.11, 0.125, 1); L((1.1, 1.0, 0.9), 26, 0.5, (1, 0.95, 0.88)); L((-0.9, -1.1, 0.7), 24, 0.5, (0.55, 0.72, 1)); L((0.9, -1.3, 0.1), 5, 0.8)
    else: bg.inputs[0].default_value = (0.0035, 0.0045, 0.006, 1); L((-1.0, -0.9, 0.9), 42, 0.35, (0.55, 0.75, 1)); L((0.55, 1.25, 0.45), 11, 0.30, (0.75, 0.86, 1)); L((0.9, -0.9, -0.45), 3.0, 0.4, (1, 0.35, 0.15))
    look.shoot(A[1], v(A[5]), v(A[6]), float(A[7])); print("PHOTO", A[0], os.path.basename(A[1]), round(time.time() - t0, 1), "s", flush=True)
