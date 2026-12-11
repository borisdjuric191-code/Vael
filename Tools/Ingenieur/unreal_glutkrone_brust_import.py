"""Glutkrone chest with its inner hull (Tools/Ingenieur/vael_glutkrone_unterpanzer.py, 2026-12-11): imports only
SKM_Ing_GK_Brust again onto the skeleton of the other Glutkrone pieces, with MI_Ing_Glutkrone.

Editor closed:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="C:/Projekte/Vael/Tools/Ingenieur/unreal_glutkrone_brust_import.py"
"""
import unreal

RIG = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/05_rig"
GK = "/Game/Vael/Characters/Ingenieur/Glutkrone"
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(t):
    unreal.log("GK_BRUST_IMPORT " + t)


old = eal.load_asset(GK + "/Koerper/SKM_Ing_GK_Brust")
skeleton = old.get_editor_property("skeleton")
mats = [m.get_editor_property("material_interface") for m in old.get_editor_property("materials")]
log("skeleton %s, materials %s" % (skeleton.get_path_name(), [m.get_name() if m else None for m in mats]))
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", False)
ui.set_editor_property("create_physics_asset", False)
ui.set_editor_property("skeleton", skeleton)
ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
task = unreal.AssetImportTask()
task.set_editor_property("filename", RIG + "/SKM_Ing_GK_Brust.fbx")
task.set_editor_property("destination_path", GK + "/Koerper")
task.set_editor_property("destination_name", "SKM_Ing_GK_Brust")
task.set_editor_property("replace_existing", True)
task.set_editor_property("automated", True)
task.set_editor_property("save", True)
task.set_editor_property("options", ui)
tools.import_asset_tasks([task])
mesh = eal.load_asset(GK + "/Koerper/SKM_Ing_GK_Brust")
build = unreal.SkeletalMeshEditorSubsystem.get_lod_build_settings(mesh, 0)
build.set_editor_property("use_full_precision_u_vs", True)
unreal.SkeletalMeshEditorSubsystem.set_lod_build_settings(mesh, 0, build)
alt = list(mesh.get_editor_property("materials"))
neu = [unreal.SkeletalMaterial(material_interface=mats[0], material_slot_name=m.get_editor_property("material_slot_name")) for m in alt]
mesh.set_editor_property("materials", neu)
eal.save_asset(GK + "/Koerper/SKM_Ing_GK_Brust", False)
log("fertig: skeleton %s, material %s" % (mesh.get_editor_property("skeleton").get_name(),
                                         mesh.get_editor_property("materials")[0].get_editor_property("material_interface").get_name()))
