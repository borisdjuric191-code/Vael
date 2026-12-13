# The Schnappwurz as a still plant for the garden beds (Tools/Pflanzenarm/schnappwurz_standmodell.py), with the material of the
# creature: /Game/Vael/Requisiten/Wurzelforst/Schnappwurz/SM_Schnappwurz. Logs the heights of all garden plants as a check.
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSchnappwurzModell.py" -AllowCommandletRendering -unattended -nosplash
import unreal

TARGET = "/Game/Vael/Requisiten/Wurzelforst/Schnappwurz"
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", False)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
task = unreal.AssetImportTask()
for key, value in (("filename", "C:/Projekte/Vael_Quellen/Schnappwurz/04_export/SM_Schnappwurz.fbx"), ("destination_path", TARGET),
                   ("destination_name", "SM_Schnappwurz"), ("replace_existing", True), ("automated", True), ("save", True), ("options", ui)):
    task.set_editor_property(key, value)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh = unreal.load_asset(TARGET + "/SM_Schnappwurz")
mesh.set_material(0, unreal.load_asset("/Game/Vael/Kreaturen/Wurzelforst/Schnappwurz/MI_Schnappwurz"))
unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)

for plant in unreal.get_default_object(unreal.load_class(None, "/Script/Vael.VaelGardenSettings")).get_editor_property("plants"):
    get = plant.get_editor_property
    model, seed, shadow = get("mesh"), get("seed"), get("shadow_mesh")
    size = model.get_bounds().box_extent if model else None
    unreal.log_warning("[Garten] {} level {} model {} seed {} shadow {}".format(
        get("id"), get("level"), "%d x %d x %d cm" % (2 * size.x, 2 * size.y, 2 * size.z) if size else "MISSING",
        "ok, icon %s" % (seed.get_editor_property("icon") is not None) if seed else "MISSING", "own" if shadow else "overlay"))
