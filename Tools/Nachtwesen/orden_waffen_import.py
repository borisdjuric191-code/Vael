"""Imports the Orden weapons (orden_waffen.py) as static meshes into /Game/Vael/Requisiten/Orden with their textures
and a material instance of M_Kreatur_Master. Editor closed:

    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="Tools/Nachtwesen/orden_waffen_import.py"
"""
import glob
import os

import unreal

QUELLE = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
                      "Vael_Quellen", "Orden", "Waffen")
ZIEL = "/Game/Vael/Requisiten/Orden"
MASTER = "/Game/Vael/Materialien/M_Kreatur_Master"
eal = unreal.EditorAssetLibrary


def log(*a):
    unreal.log_warning("[OrdenWaffen] " + " ".join(str(x) for x in a))


def importieren(datei, name, statisch):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", datei)
    task.set_editor_property("destination_path", ZIEL)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def main():
    for ordner in sorted(glob.glob(os.path.join(QUELLE, "*", "export"))):
        waffe = os.path.basename(os.path.dirname(ordner))
        texturen = {}
        for art, param in (("basecolor", "BaseColor"), ("roughness", "Roughness"), ("metallic", "Metallic")):
            datei = os.path.join(ordner, "T_Orden_%s_%s.png" % (waffe, art))
            if os.path.exists(datei):
                importieren(datei, "T_Orden_%s_%s" % (waffe, art), False)
                tex = eal.load_asset("%s/T_Orden_%s_%s" % (ZIEL, waffe, art))
                if tex and art != "basecolor":
                    tex.set_editor_property("srgb", False)
                    eal.save_asset(tex.get_path_name())
                texturen[param] = tex
        mi_name = "MI_Orden_" + waffe
        mi_pfad = "%s/%s" % (ZIEL, mi_name)
        mi = eal.load_asset(mi_pfad) if eal.does_asset_exist(mi_pfad) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            mi_name, ZIEL, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        unreal.MaterialEditingLibrary.set_material_instance_parent(mi, eal.load_asset(MASTER))
        for param, tex in texturen.items():
            if tex:
                unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, param, tex)
        eal.save_asset(mi_pfad)
        for fbx in sorted(glob.glob(os.path.join(ordner, "SM_Orden_*.fbx"))):
            name = os.path.splitext(os.path.basename(fbx))[0]
            importieren(fbx, name, True)
            sm = eal.load_asset("%s/%s" % (ZIEL, name))
            if sm is None:
                log("fehlt", name)
                continue
            for i in range(len(sm.get_editor_property("static_materials"))):
                sm.set_material(i, mi)
            eal.save_asset(sm.get_path_name(), only_if_is_dirty=False)
            log(name, sm.get_bounds().box_extent)


main()
