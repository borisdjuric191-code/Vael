"""Glutei (2026-12-11): importiert SM_Ing_Glutei und seine drei Texturen aus Vael_Quellen/Ingenieur/Glutkrone/06_glutei und
baut M_Ing_Glutei (Emissive = Maske.R x GlutFarbe x Glut; der Code lässt "Glut" pulsieren und vor dem Platzen aufflammen).

Editor geschlossen:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="C:/Projekte/Vael/Tools/Ingenieur/unreal_glutei_import.py"
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/06_glutei"
ZIEL = "/Game/Vael/Characters/Ingenieur/Glutkrone/Glutei"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(t):
    unreal.log("GLUTEI_IMPORT " + t)


def importieren(datei, optionen=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(QUELLE, datei))
    task.set_editor_property("destination_path", ZIEL)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    if optionen is not None:
        task.set_editor_property("options", optionen)
    tools.import_asset_tasks([task])
    return list(task.get_editor_property("imported_object_paths"))


for name, srgb, art in (("T_Ing_Glutei_Farbe", True, None), ("T_Ing_Glutei_Normal", False, unreal.TextureCompressionSettings.TC_NORMALMAP),
                        ("T_Ing_Glutei_Maske", False, unreal.TextureCompressionSettings.TC_MASKS)):
    importieren(name + ".png")
    tex = eal.load_asset("%s/%s" % (ZIEL, name))
    tex.set_editor_property("srgb", srgb)
    if art is not None:
        tex.set_editor_property("compression_settings", art)
    eal.save_asset("%s/%s" % (ZIEL, name))
    log("Textur " + name)

ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", False)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
log("Mesh %s" % importieren("SM_Ing_Glutei.fbx", ui))

pfad = ZIEL + "/M_Ing_Glutei"
if eal.does_asset_exist(pfad):
    eal.delete_asset(pfad)
mat = tools.create_asset("M_Ing_Glutei", ZIEL, unreal.Material, unreal.MaterialFactoryNew())


def tex_knoten(name, x, y, typ):
    k = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
    k.set_editor_property("texture", eal.load_asset("%s/%s" % (ZIEL, name)))
    k.set_editor_property("sampler_type", typ)
    return k


farbe = tex_knoten("T_Ing_Glutei_Farbe", -900, -200, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
normal = tex_knoten("T_Ing_Glutei_Normal", -900, 100, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
maske = tex_knoten("T_Ing_Glutei_Maske", -900, 400, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
glut = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 650)
glut.set_editor_property("parameter_name", "Glut")
glut.set_editor_property("default_value", 1.0)
glutfarbe = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 800)
glutfarbe.set_editor_property("parameter_name", "GlutFarbe")
glutfarbe.set_editor_property("default_value", unreal.LinearColor(9.0, 2.6, 0.45, 1.0))
# Glut in den Fugen: Maske.R hoch 1.5 (schmaler, heller Kern), mal Farbe mal Glut
hoch = mel.create_material_expression(mat, unreal.MaterialExpressionPower, -550, 450)
hoch.set_editor_property("const_exponent", 1.5)
mel.connect_material_expressions(maske, "R", hoch, "Base")
mal1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 550)
mel.connect_material_expressions(hoch, "", mal1, "A")
mel.connect_material_expressions(glutfarbe, "", mal1, "B")
mal2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 600)
mel.connect_material_expressions(mal1, "", mal2, "A")
mel.connect_material_expressions(glut, "", mal2, "B")
mel.connect_material_property(farbe, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
mel.connect_material_property(maske, "G", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(maske, "B", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
mel.connect_material_property(mal2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mat)
eal.save_asset(pfad)

mesh = eal.load_asset(ZIEL + "/SM_Ing_Glutei")
mesh.set_material(0, mat)
eal.save_asset(ZIEL + "/SM_Ing_Glutei")
b = mesh.get_bounding_box()
log("fertig, Größe %s" % (b.max - b.min))
