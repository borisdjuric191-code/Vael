"""Glutkrone tail (2026-12-11): imports SKM_Ing_GK_Schwanz (own skeleton schwanz_root, Schwanz_0..9, Klappe_0..2) and its three
textures from Vael_Quellen/Ingenieur/Glutkrone/07_schwanz (Tools/Ingenieur/vael_glutkrone_schwanz.py) and builds M_Ing_GK_Schwanz:
Emissive = Maske.R x GlutFarbe x Glut (the game raises "Glut" while an egg wanders down the tail).

Editor closed:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="C:/Projekte/Vael/Tools/Ingenieur/unreal_glutkrone_schwanz_import.py"
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/07_schwanz"
ZIEL = "/Game/Vael/Characters/Ingenieur/Glutkrone/Schwanz"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(t):
    unreal.log("SCHWANZ_IMPORT " + t)


def importieren(datei, optionen=None, name=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(QUELLE, datei))
    task.set_editor_property("destination_path", ZIEL)
    if name:
        task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    if optionen is not None:
        task.set_editor_property("options", optionen)
    tools.import_asset_tasks([task])
    return list(task.get_editor_property("imported_object_paths"))


for name, srgb, art in (("T_Ing_GK_Schwanz_Farbe", True, None), ("T_Ing_GK_Schwanz_Normal", False, unreal.TextureCompressionSettings.TC_NORMALMAP),
                        ("T_Ing_GK_Schwanz_Maske", False, unreal.TextureCompressionSettings.TC_MASKS)):
    importieren("Texturen/" + name + ".png")
    tex = eal.load_asset("%s/%s" % (ZIEL, name))
    tex.set_editor_property("srgb", srgb)
    if art is not None:
        tex.set_editor_property("compression_settings", art)
    if "Normal" in name:
        # Tripo's normal maps are OpenGL
        tex.set_editor_property("flip_green_channel", True)
    eal.save_asset("%s/%s" % (ZIEL, name))
    log("Textur " + name)

ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", False)
ui.set_editor_property("create_physics_asset", False)
ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
log("Mesh %s" % importieren("SKM_Ing_GK_Schwanz.fbx", ui, "SKM_Ing_GK_Schwanz"))

pfad = ZIEL + "/M_Ing_GK_Schwanz"
if eal.does_asset_exist(pfad):
    eal.delete_asset(pfad)
mat = tools.create_asset("M_Ing_GK_Schwanz", ZIEL, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("used_with_skeletal_mesh", True)


def tex_knoten(name, x, y, typ):
    k = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, x, y)
    k.set_editor_property("texture", eal.load_asset("%s/%s" % (ZIEL, name)))
    k.set_editor_property("sampler_type", typ)
    return k


farbe = tex_knoten("T_Ing_GK_Schwanz_Farbe", -900, -200, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
normal = tex_knoten("T_Ing_GK_Schwanz_Normal", -900, 100, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
maske = tex_knoten("T_Ing_GK_Schwanz_Maske", -900, 400, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
glut = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 650)
glut.set_editor_property("parameter_name", "Glut")
glut.set_editor_property("default_value", 1.0)
glutfarbe = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 800)
glutfarbe.set_editor_property("parameter_name", "GlutFarbe")
glutfarbe.set_editor_property("default_value", unreal.LinearColor(6.0, 1.6, 0.3, 1.0))
mal1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 550)
mel.connect_material_expressions(maske, "R", mal1, "A")
mel.connect_material_expressions(glutfarbe, "", mal1, "B")
mal2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 600)
mel.connect_material_expressions(mal1, "", mal2, "A")
mel.connect_material_expressions(glut, "", mal2, "B")
mel.connect_material_property(farbe, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
mel.connect_material_property(maske, "G", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(maske, "B", unreal.MaterialProperty.MP_METALLIC)
mel.connect_material_property(mal2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(mat)
eal.save_asset(pfad)

mesh = eal.load_asset(ZIEL + "/SKM_Ing_GK_Schwanz")
alt = list(mesh.get_editor_property("materials"))
neu = [unreal.SkeletalMaterial(material_interface=mat, material_slot_name=m.get_editor_property("material_slot_name")) for m in alt]
mesh.set_editor_property("materials", neu)
eal.save_asset(ZIEL + "/SKM_Ing_GK_Schwanz", False)
log("Material %s" % mesh.get_editor_property("materials")[0].get_editor_property("material_interface").get_name())
sk = mesh.get_editor_property("skeleton")
log("fertig, Skelett %s, %d Knochen" % (sk.get_name(), len(sk.get_editor_property("bone_tree"))))
