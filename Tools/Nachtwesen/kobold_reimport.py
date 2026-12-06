"""Bringt die neue Haut der Kobolde (kobold_huelle.py + 04_export.py) nach Unreal: export/SK_<Name>.fbx über das
vorhandene SK_<Name> (gleiches Skelett, keine Animationen, Vertex-Farben der Ausrüstung mit), die gebackenen Karten
aus export/haut über T_<Name>_*, dann die Slots wieder: Ausrüstung -> M_Kobold_Ausruestung, Körper -> MI_<Name>.
Die Animationen in Unreal bleiben, wie sie sind.

Bei geschlossenem Editor:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="<diese Datei> K_Hortwaechter_0 K_Hortwaechter_1 ..."
"""
import os
import sys

import unreal

QUELLEN = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
                       "Vael_Quellen")
eal = unreal.EditorAssetLibrary
AUSRUESTUNG = "/Game/Vael/Kreaturen/Eisenschlund/M_Kobold_Ausruestung"
AUSRUESTUNG_SLOTS = ("Ausruestung", "Peitsche_Huefte", "Peitsche_Hand")


def log(text):
    unreal.log_warning("[Kobold] " + text)


def aufgabe(datei, ziel, name, optionen=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", datei)
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    if optionen is not None:
        task.set_editor_property("options", optionen)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])


def kobold(name):
    ziel = "/Game/Vael/Kreaturen/Eisenschlund/%s" % name
    sk_pfad = "%s/SK_%s" % (ziel, name)
    skm = eal.load_asset(sk_pfad)
    if skm is None:
        log("%s fehlt - erst 05_unreal_import.py" % sk_pfad)
        return
    haut = os.path.join(QUELLEN, name, "export", "haut")
    if not os.path.exists(os.path.join(haut, "T_%s_basecolor.png" % name)):
        log("%s: keine neue Haut in %s - erst kobold_huelle.py" % (name, haut))
        return
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("skeleton", skm.get_editor_property("skeleton"))
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
    ui.skeletal_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
    aufgabe(os.path.join(QUELLEN, name, "export", "SK_%s.fbx" % name), ziel, "SK_" + name, ui)

    mi = eal.load_asset("%s/MI_%s" % (ziel, name))
    for art, param in (("basecolor", "BaseColor"), ("normal", "Normal"), ("roughness", "Roughness"), ("metallic", "Metallic")):
        aufgabe(os.path.join(haut, "T_%s_%s.png" % (name, art)), ziel, "T_%s_%s" % (name, art))
        tex = eal.load_asset("%s/T_%s_%s" % (ziel, name, art))
        if tex is None:
            log("%s: Textur fehlt: %s" % (name, art))
            continue
        if art == "normal":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)
        if art in ("roughness", "metallic"):
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
        eal.save_asset(tex.get_path_name(), only_if_is_dirty=False)
        if mi is not None:
            unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, param, tex)
    if mi is not None:
        eal.save_asset(mi.get_path_name(), only_if_is_dirty=False)

    skm = eal.load_asset(sk_pfad)
    geraet = eal.load_asset(AUSRUESTUNG)
    mats = list(skm.get_editor_property("materials"))
    for slot in mats:
        if str(slot.get_editor_property("material_slot_name")) in AUSRUESTUNG_SLOTS and geraet is not None:
            slot.set_editor_property("material_interface", geraet)
        elif mi is not None:
            slot.set_editor_property("material_interface", mi)
    skm.modify()
    skm.set_editor_property("materials", mats)
    eal.save_asset(sk_pfad, only_if_is_dirty=False)
    log("%s: neue Haut, Slots %s" % (name, [str(s.get_editor_property("material_slot_name")) for s in mats]))


for n in sys.argv[1:]:
    kobold(n)
