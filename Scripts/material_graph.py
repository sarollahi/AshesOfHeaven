"""Wiring materials for our own people and creatures, used by AuthorPeople.py and AuthorCreatures.py."""
import unreal

MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
COLOUR, NORMAL, MASKS = (getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + kind) for kind in ("COLOR", "NORMAL", "MASKS"))
WHITE, FLAT = "/Engine/EngineResources/WhiteSquareTexture", "/Engine/EngineMaterials/DefaultNormal"
# A picture of the kind a mask sampler asks for; any other kind stops the material from compiling.
SOME_MASK = "/Game/Ashes/Textures/Erebus/T_Erebus_Erosion"


def save(path):
    if not EAL.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("could not save " + path)


class Graph:
    """A few words for wiring a material."""

    def __init__(self, folder, name, **settings):
        self.path = folder + "/" + name
        if EAL.does_asset_exist(self.path):
            EAL.delete_asset(self.path)
        self.material = TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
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


def bumps(graph):
    normal = graph.picture("Relief", FLAT, NORMAL)
    strength = graph.scalar("ReliefStrength", 1.0)
    flat = graph.node("Constant3Vector", constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    mixed = graph.node("LinearInterpolate")
    graph.join(flat, mixed, "A")
    graph.join(normal, mixed, "B", "RGB")
    graph.join(strength, mixed, "Alpha")
    graph.give(mixed, "NORMAL")


def worn(graph, metal):
    """Roughness and metal, painted for every spot: what is wet, rubbed bare or dusty."""
    picture = graph.picture("Surface", SOME_MASK, MASKS)
    graph.give(graph.two("Multiply", picture, graph.scalar("Roughness", 1.0), "G"), "ROUGHNESS")
    graph.give(picture, "AMBIENT_OCCLUSION", "R")
    if metal:
        graph.give(graph.two("Multiply", picture, graph.scalar("Metal", 1.0), "B"), "METALLIC")
