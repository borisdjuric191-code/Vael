"""
Spielt die Zauberzeichen aus Tools/Zauber/vael_zeichen.py ein, ohne das ganze Zauberflächen-Kit neu zu bauen:
  * T_Vael_Zeichen        -> /Game/Vael/Effects/Flaechen (ersetzt, M_Vael_Zeichen liest ihn weiter)
  * T_Mnemoth_Zahnzeichen -> /Game/Vael/Kreaturen/Sturmzinnen/Mnemoth (Band für die Stoßzähne)

Editor geschlossen, dann:
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/ImportVaelZeichen.py -unattended -nosplash
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Zauber")
TEXTURES = [
    ("T_Vael_Zeichen", "/Game/Vael/Effects/Flaechen"),
    ("T_Mnemoth_Zahnzeichen", "/Game/Vael/Kreaturen/Sturmzinnen/Mnemoth"),
]


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, folder in TEXTURES:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(SOURCE, name + ".png"))
        task.set_editor_property("destination_path", folder)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        tools.import_asset_tasks([task])
        texture = unreal.load_asset(folder + "/" + name)
        if texture is None:
            unreal.log_error("[Vael] Import fehlgeschlagen: " + name)
            continue
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
        unreal.log("[Vael] Zeichen eingespielt: " + folder + "/" + name)


main()
