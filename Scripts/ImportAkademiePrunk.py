"""C3 (04.12.2026): imports the four Tripo show pieces of the Akademie (made ready by Tools/Welt/akademie_prunk.py)
as /Game/Vael/Welt/Akademie/Teile/SM_GA_Prunk_<Teil> with their own textures and a material each (Prunk/ subfolder).
Then BuildAkademieAussen.py and BuildSeherturm.py put them where the placeholders stood.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportAkademiePrunk.py
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Akademie_Prunk"
ZIEL = "/Game/Vael/Welt/Akademie/Teile"
TEILE = ("Kuppel", "Brunnen", "Tor", "Relikt", "Fassade", "Turmhelm", "Bibliothek", "Ruine")
eal = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[Prunk] " + text)


for teil in TEILE:
    fbx = os.path.join(QUELLE, teil, "export", "SM_GA_Prunk_%s.fbx" % teil)
    if not os.path.exists(fbx):
        log("fehlt: " + fbx)
        continue
    ordner = ZIEL + "/Prunk_" + teil
    for alt in eal.list_assets(ordner, recursive=True, include_folder=False):
        eal.delete_asset(alt)
    if eal.does_asset_exist(ZIEL + "/SM_GA_Prunk_" + teil):
        eal.delete_asset(ZIEL + "/SM_GA_Prunk_" + teil)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ordner)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    pfade = list(task.get_editor_property("imported_object_paths"))
    log("%s: %s" % (teil, pfade))
    mesh = next((eal.load_asset(p) for p in pfade if isinstance(eal.load_asset(p), unreal.StaticMesh)), None)
    if mesh is None:
        log("kein Mesh fuer " + teil)
        continue
    # the mesh sits next to the kit parts (BuildAkademieAussen loads SM_GA_<Name> from there)
    eal.rename_asset(mesh.get_path_name().split(".")[0], ZIEL + "/SM_GA_Prunk_" + teil)
    mesh = eal.load_asset(ZIEL + "/SM_GA_Prunk_" + teil)
    # Nanite: a dense Tripo piece without retopo stays cheap at any distance
    try:
        nan = mesh.get_editor_property("nanite_settings")
        nan.set_editor_property("enabled", True)
        mesh.set_editor_property("nanite_settings", nan)
    except Exception as error:  # noqa: BLE001
        log("Nanite: %s" % error)
    box = mesh.get_bounding_box()
    log("%s: %.0f x %.0f x %.0f cm, Material %s" % (teil, box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z,
                                                   mesh.get_material(0).get_name() if mesh.get_material(0) else "-"))
    eal.save_loaded_asset(mesh)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


# Module aus der zerlegten Tripo-Kuppel (Tools/Welt/akademie_module.py, Boris 04.12.: "Wir zerlegen das"): ohne eigenes
# Material, alle tragen das Material der Kuppel (dieselbe Textur), Nanite an
MODULE = os.path.join(QUELLE, "Module", "export")
kuppel = eal.load_asset(ZIEL + "/SM_GA_Prunk_Kuppel")
kuppel_mat = kuppel.get_material(0) if kuppel else None
for fbx in sorted(f for f in os.listdir(MODULE) if f.endswith(".fbx")) if os.path.isdir(MODULE) else []:
    name = os.path.splitext(fbx)[0]
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(MODULE, fbx))
    task.set_editor_property("destination_path", ZIEL)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = eal.load_asset(ZIEL + "/" + name)
    if mesh is None:
        log("Modul nicht importiert: " + name)
        continue
    if kuppel_mat:
        for i in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(i, kuppel_mat)
    try:
        nan = mesh.get_editor_property("nanite_settings")
        nan.set_editor_property("enabled", True)
        mesh.set_editor_property("nanite_settings", nan)
    except Exception as error:  # noqa: BLE001
        log("Nanite: %s" % error)
    box = mesh.get_bounding_box()
    log("Modul %s: %.0f x %.0f x %.0f cm" % (name, box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z))
    eal.save_loaded_asset(mesh)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
