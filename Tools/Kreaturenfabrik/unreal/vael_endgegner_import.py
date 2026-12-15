"""
Vael – Kreaturenfabrik: Endgegner nach Unreal (ohne offenen Editor)
==================================================================

Importiert C:\\Projekte\\Vael_Quellen\\Endgegner\\04_export (SK_Endgegner.fbx mit allen Clips, Texturen/T_Endgegner_*) nach
/Game/Vael/Kreaturen/Herz/Endgegner:
  SK_Endgegner (+ Skelett, Physik-Asset), A_Endgegner_<Clip> (Lauern, Gang, Flug, Qual, Verhuellen, Schweifspeer, Schrei, Hoernerreissen, Wuergen, Packen, Fluegelstrecken, Nidgeschoss),
  M_Endgegner_Haut + MI_Endgegner_Haut (eigenes Hautmaterial: Glanz gedämpft, Haut ohne Metall), M_Endgegner_Kette (rostiges Eisen).
Boris 15.12.: der Glanz der Haut soll nah am Tripo-Original bleiben, nicht nass glänzen. Tripos Rauheit liegt um 0,3 (zu glatt):
das Material legt sie zwischen RauhMin und RauhMax (Standard 0,45..0,8, also um 0,66 = seidenmatt).

Aufruf:
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/vael_endgegner_import.py"
"""
import os
import unreal

QUELLE = r"C:\Projekte\Vael_Quellen\Endgegner\04_export"
ZIEL = "/Game/Vael/Kreaturen/Herz/Endgegner"
NAME = "Endgegner"
CLIPS = ("Lauern", "Gang", "Flug", "Qual", "Verhuellen", "Schweifspeer", "Schrei", "Hoernerreissen", "Wuergen", "Packen",
         "Fluegelstrecken", "Nidgeschoss")

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(m): unreal.log(f"[Endgegner] {m}")


def aufgabe(datei, name, optionen=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", datei)
    t.set_editor_property("destination_path", ZIEL)
    if name:
        t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    if optionen:
        t.set_editor_property("options", optionen)
    return t


# ---------- textures ----------
tex_dir = os.path.join(QUELLE, "Texturen")
arten = {"BaseColor": "T_Endgegner_BaseColor.jpg", "Normal": "T_Endgegner_Normal.png",
         "Roughness": "T_Endgegner_Roughness.jpg", "Metallic": "T_Endgegner_Metallic.jpg"}
tools.import_asset_tasks([aufgabe(os.path.join(tex_dir, d), f"T_{NAME}_{a}") for a, d in arten.items()])
tex = {}
for a in arten:
    t = eal.load_asset(f"{ZIEL}/T_{NAME}_{a}")
    if a == "Normal":
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        t.set_editor_property("flip_green_channel", True)     # Blender bakes OpenGL normals
    if a != "BaseColor":
        t.set_editor_property("srgb", False)
    t.set_editor_property("max_texture_size", 4096)            # source stays 8K, the game streams 4K
    eal.save_asset(t.get_path_name(), only_if_is_dirty=False)
    tex[a] = t
log("textures done")

# ---------- mesh + clips ----------
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", True)
ui.set_editor_property("create_physics_asset", True)
ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
task = aufgabe(os.path.join(QUELLE, "SK_Endgegner.fbx"), f"SK_{NAME}", ui)
tools.import_asset_tasks([task])
log(f"imported: {list(task.get_editor_property('imported_object_paths'))}")

# a re-import onto an existing mesh skips the takes: import the clips once more on their own, against the skeleton,
# into a side folder, and move them over the old clips
if not any(eal.load_asset(p).get_class().get_name() == "AnimSequence" and not p.split(".")[-1].startswith("A_")
           for p in eal.list_assets(ZIEL, recursive=False)):
    au = unreal.FbxImportUI()
    au.set_editor_property("import_mesh", False)
    au.set_editor_property("import_as_skeletal", True)
    au.set_editor_property("import_animations", True)
    au.set_editor_property("import_materials", False)
    au.set_editor_property("import_textures", False)
    au.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    au.set_editor_property("skeleton", eal.load_asset(f"{ZIEL}/SK_{NAME}_Skeleton"))
    au.anim_sequence_import_data.set_editor_property("convert_scene", True)
    au.anim_sequence_import_data.set_editor_property("import_bone_tracks", True)
    at = aufgabe(os.path.join(QUELLE, "SK_Endgegner.fbx"), f"Neu_{NAME}", au)
    at.set_editor_property("destination_path", ZIEL + "/_Neu")
    tools.import_asset_tasks([at])
    log(f"clips imported alone: {list(at.get_editor_property('imported_object_paths'))}")

for p in eal.list_assets(ZIEL, recursive=True):
    a = eal.load_asset(p)
    kurz = p.split(".")[-1]
    if isinstance(a, unreal.AnimSequence) and not kurz.startswith("A_"):
        clip = next((c for c in CLIPS if kurz.endswith(c)), None)
        if clip:
            ziel = f"{ZIEL}/A_{NAME}_{clip}"
            if eal.does_asset_exist(ziel):
                eal.delete_asset(ziel)
            eal.rename_asset(p.split(".")[0], ziel)
            log(f"clip {kurz} -> A_{NAME}_{clip}")
    elif isinstance(a, (unreal.Material, unreal.MaterialInstance)) and not kurz.startswith(("M_Endgegner", "MI_Endgegner")):
        log("material made by the import: " + p)

skm = eal.load_asset(f"{ZIEL}/SK_{NAME}")
if skm.get_editor_property("physics_asset") is None:
    unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).create_physics_asset(skm)


# ---------- materials ----------
def neues_material(name):
    pfad = f"{ZIEL}/{name}"
    if eal.does_asset_exist(pfad):
        eal.delete_asset(pfad)
    return tools.create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew())


def skalar(mat, name, wert, x, y):
    s = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    s.set_editor_property("parameter_name", name)
    s.set_editor_property("default_value", wert)
    return s


def textur(mat, name, t, typ, x, y):
    n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    n.set_editor_property("parameter_name", name)
    n.set_editor_property("sampler_type", typ)
    n.set_editor_property("texture", t)
    return n


haut = neues_material("M_Endgegner_Haut")
farbe = textur(haut, "BaseColor", tex["BaseColor"], unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -800, -300)
normal = textur(haut, "Normal", tex["Normal"], unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -800, 300)
rauh = textur(haut, "Roughness", tex["Roughness"], unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, -800, 0)
rmin = skalar(haut, "RauhMin", 0.45, -800, 150)
rmax = skalar(haut, "RauhMax", 0.80, -800, 220)
dehn = mel.create_material_expression(haut, unreal.MaterialExpressionMultiply, -550, 0)
dehn.set_editor_property("const_b", 2.0)
mel.connect_material_expressions(rauh, "R", dehn, "A")
sat = mel.create_material_expression(haut, unreal.MaterialExpressionSaturate, -450, 0)
mel.connect_material_expressions(dehn, "", sat, "")
lerp = mel.create_material_expression(haut, unreal.MaterialExpressionLinearInterpolate, -300, 50)
mel.connect_material_expressions(rmin, "", lerp, "A")
mel.connect_material_expressions(rmax, "", lerp, "B")
mel.connect_material_expressions(sat, "", lerp, "Alpha")
spec = skalar(haut, "Glanz", 0.35, -300, 200)
metall = skalar(haut, "Metall", 0.0, -300, 260)
mel.connect_material_property(farbe, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
mel.connect_material_property(metall, "", unreal.MaterialProperty.MP_METALLIC)
haut.set_editor_property("used_with_skeletal_mesh", True)
mel.recompile_material(haut)
eal.save_asset(haut.get_path_name())

mi_pfad = f"{ZIEL}/MI_{NAME}_Haut"
mi = eal.load_asset(mi_pfad) if eal.does_asset_exist(mi_pfad) else tools.create_asset(
    f"MI_{NAME}_Haut", ZIEL, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mel.set_material_instance_parent(mi, haut)
eal.save_asset(mi_pfad)

kette = neues_material("M_Endgegner_Kette")
for prop, wert, y in ((unreal.MaterialProperty.MP_METALLIC, 0.85, 0), (unreal.MaterialProperty.MP_ROUGHNESS, 0.72, 100)):
    c = mel.create_material_expression(kette, unreal.MaterialExpressionConstant, -300, y)
    c.set_editor_property("r", wert)
    mel.connect_material_property(c, "", prop)
# rust: two browns mixed by a world-space noise, so the links are not all one colour
rost_a = mel.create_material_expression(kette, unreal.MaterialExpressionConstant3Vector, -700, -300)
rost_a.set_editor_property("constant", unreal.LinearColor(0.11, 0.06, 0.038, 1))
rost_b = mel.create_material_expression(kette, unreal.MaterialExpressionConstant3Vector, -700, -200)
rost_b.set_editor_property("constant", unreal.LinearColor(0.045, 0.04, 0.038, 1))
rauschen = mel.create_material_expression(kette, unreal.MaterialExpressionNoise, -700, -100)
rauschen.set_editor_property("scale", 0.15)
mix = mel.create_material_expression(kette, unreal.MaterialExpressionLinearInterpolate, -400, -250)
mel.connect_material_expressions(rost_a, "", mix, "A")
mel.connect_material_expressions(rost_b, "", mix, "B")
mel.connect_material_expressions(rauschen, "", mix, "Alpha")
mel.connect_material_property(mix, "", unreal.MaterialProperty.MP_BASE_COLOR)
kette.set_editor_property("used_with_skeletal_mesh", True)
mel.recompile_material(kette)
eal.save_asset(kette.get_path_name())

mats = list(skm.get_editor_property("materials"))
for slot in mats:
    sn = str(slot.get_editor_property("material_slot_name"))
    slot.set_editor_property("material_interface", kette if "kette" in sn.lower() else mi)
    log(f"slot {sn} -> {'Kette' if 'kette' in sn.lower() else 'Haut'}")
skm.modify()
skm.set_editor_property("materials", mats)
eal.save_asset(skm.get_path_name(), only_if_is_dirty=False)
eal.save_directory(ZIEL)
log("DONE " + ", ".join(p.split(".")[-1] for p in eal.list_assets(ZIEL, recursive=True)))
