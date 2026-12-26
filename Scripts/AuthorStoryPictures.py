"""Imports the rendered pictures of the story, Scripts/art/pictures, to /Game/Ashes/Story.

They are made by PaintErebus.py, RenderFleet.py and RenderColony.py in Scripts/art and shown by
AHFrameWidget.cpp. Run it in the editor, or without one:
    UnrealEditor-Cmd AshesOfHeaven.uproject -run=pythonscript -script=Scripts/AuthorStoryPictures.py -nullrhi
"""
import glob
import os

import unreal

FOLDER = "/Game/Ashes/Story"
SOURCES = os.path.join(os.path.abspath(unreal.Paths.project_dir()), "Scripts/art/pictures")
EAL = unreal.EditorAssetLibrary

for file in sorted(glob.glob(SOURCES + "/*.jpg") + glob.glob(SOURCES + "/*.png")):
    name = "T_" + os.path.splitext(os.path.basename(file))[0]
    task = unreal.AssetImportTask()
    for key, value in {"filename": file, "destination_path": FOLDER, "destination_name": name, "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    made = unreal.load_asset(FOLDER + "/" + name)
    if not isinstance(made, unreal.Texture2D):
        unreal.log_error("[Pictures] could not import " + file)
        continue
    # The night has fine steps, which DXT1 turns into bands. They fill the screen, so there are no smaller sizes.
    made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    made.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    made.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    made.set_editor_property("srgb", True)
    made.set_editor_property("never_stream", True)
    made.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    made.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    if EAL.save_asset(FOLDER + "/" + name, only_if_is_dirty=False):
        unreal.log("[Pictures] made %s, %d x %d" % (name, made.blueprint_get_size_x(), made.blueprint_get_size_y()))
