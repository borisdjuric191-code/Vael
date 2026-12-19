"""Imports the chalice of the Glasurbluete (Tools/Pflanzenarm/glasurbluete_kelch.py) for the Bluetenstaubdrache and gives it
the Glasurbluete's own material. Run with the editor closed:
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportGlasurKelch.py
"""
import unreal

FBX = "C:/Projekte/Vael_Quellen/Glasurbluete/05_kelch/SM_Glasurbluete_Kelch.fbx"
FOLDER = "/Game/Vael/Characters/Floromant/Pflanzenarm/Glasurbluete"
NAME = "SM_Glasurbluete_Kelch"
MATERIAL = "/Game/Vael/Requisiten/Sturmzinnen/Glasurbluete/MI_Glasurbluete"

assets = unreal.EditorAssetLibrary
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", False)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
data = ui.static_mesh_import_data
data.set_editor_property("combine_meshes", True)
data.set_editor_property("auto_generate_collision", False)
data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
data.set_editor_property("generate_lightmap_u_vs", False)
task = unreal.AssetImportTask()
task.set_editor_property("filename", FBX)
task.set_editor_property("destination_path", FOLDER)
task.set_editor_property("destination_name", NAME)
task.set_editor_property("replace_existing", True)
task.set_editor_property("automated", True)
task.set_editor_property("save", True)
task.set_editor_property("options", ui)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh = unreal.load_asset(FOLDER + "/" + NAME)
if mesh is None:
    unreal.log_error("KELCH import failed")
else:
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    material = unreal.load_asset(MATERIAL)
    if material is not None:
        mesh.set_material(0, material)
    assets.save_loaded_asset(mesh, False)
    unreal.log("KELCH imported, bounds %s, material %s" % (mesh.get_bounds(), material))
