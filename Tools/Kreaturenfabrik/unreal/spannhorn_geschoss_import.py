"""Spannhornkäfer-Angriff (2026-12-11): importiert Dornnuss, Splitter und Seidenfaden aus
Vael_Quellen/Spannhornkaefer/07_geschoss (blender/vael_spannhorn_geschoss.py) nach
/Game/Vael/Kreaturen/Wurzelforst/Spannhornkaefer/Geschoss und baut zwei Materialien:
  M_Spannhorn_Geschoss  Punktfarbe R Schale (grün-beige gefleckt wie die Flügeldecken), G Seide (hell, schimmernd),
                        B Dornen (hornbraun)
  M_Spannhorn_Faden     Seide; "Color" setzt der Code (beim Durchbrennen glutrot), "Glow" lässt sie leuchten
Editor geschlossen:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/spannhorn_geschoss_import.py"
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Spannhornkaefer/07_geschoss"
ZIEL = "/Game/Vael/Kreaturen/Wurzelforst/Spannhornkaefer/Geschoss"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty


def log(t):
    unreal.log_warning("[SpannhornGeschoss] " + t)


def mesh_importieren(name):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(QUELLE, name + ".fbx"))
    task.set_editor_property("destination_path", ZIEL)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    tools.import_asset_tasks([task])
    mesh = eal.load_asset(ZIEL + "/" + name)
    b = mesh.get_bounding_box()
    log("%s: %s cm" % (name, b.max - b.min))
    return mesh


def neues_material(name):
    pfad = ZIEL + "/" + name
    if eal.does_asset_exist(pfad):
        eal.delete_asset(pfad)
    return tools.create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew()), pfad


def konst(mat, farbe, x, y):
    k = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, x, y)
    k.set_editor_property("constant", unreal.LinearColor(*farbe, 1.0))
    return k


def zahl(mat, wert, x, y):
    k = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x, y)
    k.set_editor_property("r", wert)
    return k


def mischen(mat, a, b, alpha, alpha_pin, x, y):
    k = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, "", k, "A")
    mel.connect_material_expressions(b, "", k, "B")
    mel.connect_material_expressions(alpha, alpha_pin, k, "Alpha")
    return k


def geschoss_material():
    mat, pfad = neues_material("M_Spannhorn_Geschoss")
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1400, 0)
    # Flecken wie auf den Flügeldecken: Rauschen über der Lage im Mesh (dreht sich mit der Nuss mit)
    lage = mel.create_material_expression(mat, unreal.MaterialExpressionLocalPosition, -1700, -400)
    rauschen = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -1450, -400)
    rauschen.set_editor_property("scale", 0.32)
    rauschen.set_editor_property("levels", 3)
    rauschen.set_editor_property("output_min", 0.0)
    rauschen.set_editor_property("output_max", 1.0)
    mel.connect_material_expressions(lage, "", rauschen, "Position")
    flecken = mel.create_material_expression(mat, unreal.MaterialExpressionPower, -1200, -400)
    flecken.set_editor_property("const_exponent", 2.2)
    mel.connect_material_expressions(rauschen, "", flecken, "Base")
    gruen = konst(mat, (0.13, 0.17, 0.055), -1200, -650)
    beige = konst(mat, (0.42, 0.37, 0.2), -1200, -550)
    schale = mischen(mat, gruen, beige, flecken, "", -950, -500)
    seide = konst(mat, (0.74, 0.71, 0.6), -950, -250)
    dorn = konst(mat, (0.36, 0.25, 0.13), -950, -150)
    farbe1 = mischen(mat, schale, seide, vc, "G", -700, -400)
    farbe = mischen(mat, farbe1, dorn, vc, "B", -450, -300)
    mel.connect_material_property(farbe, "", MP.MP_BASE_COLOR)
    rau1 = mischen(mat, zahl(mat, 0.62, -950, 50), zahl(mat, 0.38, -950, 130), vc, "G", -700, 80)
    rau = mischen(mat, rau1, zahl(mat, 0.5, -700, 200), vc, "B", -450, 100)
    mel.connect_material_property(rau, "", MP.MP_ROUGHNESS)
    # die Seide schimmert ein wenig, damit der Wurf im dunklen Wald zu sehen ist
    schein = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -450, 300)
    mel.connect_material_expressions(vc, "G", schein, "A")
    mel.connect_material_expressions(konst(mat, (0.09, 0.085, 0.065), -700, 350), "", schein, "B")
    mel.connect_material_property(schein, "", MP.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(pfad)
    return mat


def faden_material():
    mat, pfad = neues_material("M_Spannhorn_Faden")
    farbe = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, -200)
    farbe.set_editor_property("parameter_name", "Color")
    farbe.set_editor_property("default_value", unreal.LinearColor(0.86, 0.82, 0.7, 1.0))
    glow = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 50)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.12)
    mal = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 0)
    mel.connect_material_expressions(farbe, "", mal, "A")
    mel.connect_material_expressions(glow, "", mal, "B")
    mel.connect_material_property(farbe, "", MP.MP_BASE_COLOR)
    mel.connect_material_property(mal, "", MP.MP_EMISSIVE_COLOR)
    mel.connect_material_property(zahl(mat, 0.35, -400, 200), "", MP.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_asset(pfad)
    return mat


def zuweisen(mesh, mat, name):
    mesh.set_material(0, mat)
    eal.save_asset(ZIEL + "/" + name)


geschoss = geschoss_material()
faden = faden_material()
for name, mat in (("SM_Spannhorn_Dornnuss", geschoss), ("SM_Spannhorn_Splitter", geschoss), ("SM_Spannhorn_Faden", faden)):
    zuweisen(mesh_importieren(name), mat, name)
log("fertig")
