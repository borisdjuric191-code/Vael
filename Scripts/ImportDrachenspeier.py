"""Drachenspeier der Akademie (Boris 05.12.2026, Tripo-Ouroboros, vorbereitet von Tools/Welt/akademie_drachenspeier.py):
importiert als /Game/Vael/Welt/Akademie/Teile/SM_GA_Drachenspeier mit eigenen Texturen und Material (Ordner Drachenspeier/),
Nanite an. BuildAkademieAussen.py setzt ihn dann an Bergfried, Rundtürme und Ringmauer.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportDrachenspeier.py
"""
import unreal

FBX = "C:/Projekte/Vael_Quellen/Akademie/Drachenspeier/export/SM_GA_Drachenspeier.fbx"
ZIEL = "/Game/Vael/Welt/Akademie/Teile"
ORDNER = ZIEL + "/Drachenspeier"
eal = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[Speier] " + text)


for alt in eal.list_assets(ORDNER, recursive=True, include_folder=False):
    eal.delete_asset(alt)
if eal.does_asset_exist(ZIEL + "/SM_GA_Drachenspeier"):
    eal.delete_asset(ZIEL + "/SM_GA_Drachenspeier")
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
task.set_editor_property("filename", FBX)
task.set_editor_property("destination_path", ORDNER)
task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True)
task.set_editor_property("save", True)
task.set_editor_property("options", ui)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
pfade = list(task.get_editor_property("imported_object_paths"))
mesh = next((eal.load_asset(p) for p in pfade if isinstance(eal.load_asset(p), unreal.StaticMesh)), None)
if mesh is None:
    log("kein Mesh: %s" % pfade)
else:
    eal.rename_asset(mesh.get_path_name().split(".")[0], ZIEL + "/SM_GA_Drachenspeier")
    mesh = eal.load_asset(ZIEL + "/SM_GA_Drachenspeier")
    nan = mesh.get_editor_property("nanite_settings")
    nan.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", nan)
    # Eigenes PBR-Material statt der Phong-Instanz des FBX-Imports (die nahm die Rauheit als Glanz): Grundfarbe aufgehellt
    # und etwas entsättigt (Tripos Sandstein war neben dem hellen Mauerstein der Akademie fast braunschwarz), Normalen, Rauheit,
    # kein Metall
    lib = unreal.MaterialEditingLibrary
    pfad = ORDNER + "/M_GA_Drachenspeier"
    if eal.does_asset_exist(pfad):
        eal.delete_asset(pfad)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_GA_Drachenspeier", ORDNER, unreal.Material, unreal.MaterialFactoryNew())

    def textur(name, x, y, art):
        t = lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
        t.set_editor_property("texture", unreal.load_asset(ORDNER + "/dragon_sculpture_3d_model_" + name))
        t.set_editor_property("sampler_type", art)
        return t

    farbe = textur("basecolor", -900, 0, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    grau = lib.create_material_expression(mat, unreal.MaterialExpressionDesaturation, -650, 0)
    anteil = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, -150)
    anteil.set_editor_property("r", 0.35)
    lib.connect_material_expressions(anteil, "", grau, "Fraction")
    lib.connect_material_expressions(farbe, "RGB", grau, "")
    hell = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 0)
    lib.connect_material_expressions(grau, "", hell, "A")
    k = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -650, 150)
    k.set_editor_property("parameter_name", "Helligkeit")
    k.set_editor_property("default_value", 1.9)
    lib.connect_material_expressions(k, "", hell, "B")
    lib.connect_material_property(hell, "", unreal.MaterialProperty.MP_BASE_COLOR)
    normal = textur("normal", -900, 300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    lib.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rau = textur("roughness", -900, 600, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    lib.connect_material_property(rau, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    eal.save_loaded_asset(mat)
    mesh.set_material(0, mat)
    box = mesh.get_bounding_box()
    log("%.0f x %.0f x %.0f cm, Material %s" % (box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z,
                                                 mesh.get_material(0).get_name() if mesh.get_material(0) else "-"))
    eal.save_loaded_asset(mesh)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
