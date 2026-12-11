"""11.12.2026: imports the arrow and bolt of vael_geschosse_ingenieur.py (Vael_Quellen/Effekte/Geschosse) to /Game/Vael/Effekte/Geschosse.
AVaelEngineerShot flies them instead of the stretched engine sphere; its materials come from code.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Tools/Kreaturenfabrik/unreal/geschosse_import.py
"""
import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Effekte/Geschosse"
ZIEL = "/Game/Vael/Effekte/Geschosse"

for name in ("SM_Vael_Pfeil", "SM_Vael_Bolzen"):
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
    unreal.log_warning("[Geschosse] {} {:.0f}..{:.0f} x {:.0f}..{:.0f} z {:.0f}..{:.0f}".format(name, box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z))
