"""
Imports the Quarzbrille laid onto the brow of the Tripo heads (vael_quarzbrille_stirn.py) as
/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Quarzbrille_Stirn_<Mann|Frau>, with the materials of SM_Ing_Quarzbrille_Tripo.

  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="<this script>" -unattended -nosplash
"""
import unreal

SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Quarzbrille/03_stirn"
DEST = "/Game/Vael/Characters/Ingenieur/Werkstuecke"
eal = unreal.EditorAssetLibrary
plain = eal.load_asset(DEST + "/SM_Ing_Quarzbrille_Tripo")
for look in ("Mann", "Frau"):
    name = "SM_Ing_Quarzbrille_Stirn_" + look
    before = set(eal.list_assets(DEST, recursive=False))
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", f"{SRC}/{name}.fbx")
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = eal.load_asset(f"{DEST}/{name}")
    mats = list(mesh.get_editor_property("static_materials"))
    src = list(plain.get_editor_property("static_materials"))
    for i, slot in enumerate(mats):
        match = next((m for m in src if str(m.get_editor_property("material_slot_name")) == str(slot.get_editor_property("material_slot_name"))), src[min(i, len(src) - 1)])
        slot.set_editor_property("material_interface", match.get_editor_property("material_interface"))
        mats[i] = slot
    mesh.modify()
    mesh.set_editor_property("static_materials", mats)
    eal.save_asset(mesh.get_path_name(), only_if_is_dirty=False)
    for p in set(eal.list_assets(DEST, recursive=False)) - before:
        if not p.split(".")[0].endswith(name):
            eal.delete_asset(p)
    unreal.log_warning("[Vael] %s: %s, bounds %s" % (name, [str(m.get_editor_property("material_slot_name")) + "=" + str(m.get_editor_property("material_interface").get_name()) for m in mats], mesh.get_bounds().box_extent))
unreal.log_warning("[Vael] plain: %s, bounds %s" % ([str(m.get_editor_property("material_slot_name")) for m in plain.get_editor_property("static_materials")], plain.get_bounds().box_extent))
