"""11.12.2026: imports the strike shapes of vael_effekt_dorne.py (Vael_Quellen/Effekte/Dorne) to /Game/Vael/Effekte/Dorne.
AVaelGroundStrike uses them instead of the engine cone; its materials come from code (look materials), so none here.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Tools/Kreaturenfabrik/unreal/effekt_dorne_import.py
"""
import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Effekte/Dorne"
ZIEL = "/Game/Vael/Effekte/Dorne"

for name in ("SM_Vael_Felsdorn", "SM_Vael_Kristalldorn"):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    sm.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", QUELLE + "/" + name + ".fbx")
    task.set_editor_property("destination_path", ZIEL)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = unreal.load_asset(ZIEL + "/" + name)
    box = mesh.get_bounding_box()
    unreal.log_warning("[Dorne] {} {:.0f}..{:.0f} x {:.0f}..{:.0f} z {:.0f}..{:.0f}".format(name, box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z))
