"""Makes M_AHSoftStain, the decal material for soot, oil and dirt.

UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script="Scripts/AuthorStainMaterial.py"

The Phase 4 decal masters have one opacity over the whole decal, so every stain is a tinted box, and
their "dark" colour is red. This one fades to nothing inside the box and breaks up on the way there.
AHSceneryStains puts it on the decals of the authored levels.
"""
import unreal

FOLDER = "/Game/Ashes/Materials"
NAME = "M_AHSoftStain"
BREAKUP = "/Game/Ashes/Textures/Erebus/T_Erebus_Erosion"
MEL = unreal.MaterialEditingLibrary


def author():
    path = FOLDER + "/" + NAME
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log("[Stain] already there")
        return
    texture = unreal.load_asset(BREAKUP)
    if not texture:
        raise RuntimeError("missing " + BREAKUP)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError("could not create " + path)
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    def node(kind, x, y, **values):
        made = MEL.create_material_expression(material, getattr(unreal, "MaterialExpression" + kind), x, y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made

    def join(source, target, pin="", output=""):
        if not MEL.connect_material_expressions(source, output, target, pin):
            raise RuntimeError("could not connect %s to %s.%s" % (source.get_name(), target.get_name(), pin))

    def scalar(name, value, x, y):
        return node("ScalarParameter", x, y, parameter_name=name, default_value=value)

    # 1 in the middle of the decal, 0 on the circle that touches its sides.
    uv = node("TextureCoordinate", -1500, 0)
    middle = node("Constant2Vector", -1500, 140, r=0.5, g=0.5)
    distance = node("Distance", -1280, 40)
    join(uv, distance, "A")
    join(middle, distance, "B")
    diameter = node("Multiply", -1100, 40, const_b=2.0)
    join(distance, diameter, "A")
    inside = node("OneMinus", -940, 40)
    join(diameter, inside)
    inside_only = node("Saturate", -800, 40)
    join(inside, inside_only)

    # Multiplied, not added, so the noise can never bring the edge of the box back.
    seed = scalar("Seed", 0.0, -1500, 300)
    moved = node("Add", -1280, 260)
    join(uv, moved, "A")
    join(seed, moved, "B")
    noise = node("TextureSample", -1100, 240, texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    join(moved, noise, "UVs")
    strength = node("LinearInterpolate", -800, 240, const_a=0.85, const_b=2.2)
    join(noise, strength, "Alpha", "R")
    broken = node("Multiply", -620, 100)
    join(inside_only, broken, "A")
    join(strength, broken, "B")
    mask = node("Saturate", -480, 100)
    join(broken, mask)
    opacity = node("Multiply", -320, 100)
    join(mask, opacity, "A")
    join(scalar("DecalOpacity", 0.6, -480, 220), opacity, "B")

    tint = node("VectorParameter", -320, -160, parameter_name="BaseTint", default_value=unreal.LinearColor(0.02, 0.018, 0.016, 1.0))
    for source, output, target in ((tint, "RGB", unreal.MaterialProperty.MP_BASE_COLOR),
                                   (scalar("Roughness", 0.9, -320, 0), "", unreal.MaterialProperty.MP_ROUGHNESS),
                                   (opacity, "", unreal.MaterialProperty.MP_OPACITY)):
        if not MEL.connect_material_property(source, output, target):
            raise RuntimeError("could not connect " + str(target))
    MEL.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("could not save " + path)
    unreal.log("[Stain] created " + path)


author()
