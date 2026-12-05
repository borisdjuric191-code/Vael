"""Fichten für die Sturmzinnen (Boris 05.12.2026, Option B): in Blender gebaut aus gescannten Megascans-Teilen
(Tools/Welt/sturmzinnen_fichte.py: Stammfuß-Scan, kahle Äste, Nadel-Atlas "Norway Spruce"). Herkunft in
Vael_Quellen/Sturmzinnen_Fab2/HERKUNFT.txt.

Importiert nach /Game/Vael/Welt/SturmzinnenLandschaft/Scan/Fichte{A,B,C}/SM_SZ_Scan_Fichte{A,B,C} (Nanite, Kollision nur am
Stamm) mit
  M_SZ_Fichte            Nadeln: freigestellt, beidseitig, Foliage-Durchlicht, Schnee auf allem, was nach oben zeigt
  MI_SZ_Fichte_Nadeln

    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/ImportSturmzinnenFichten.py
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Fab2"
ZIEL = "/Game/Vael/Welt/SturmzinnenLandschaft/Scan"
FAB_TEX = "/Game/Vael/Welt/Bodendetail/Sturmzinnen"
NADEL_ORDNER = ZIEL + "/FichteNadeln"
eal = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(text):
    unreal.log_warning("[Fichten] " + text)


def textur(datei, name, karte):
    task = unreal.AssetImportTask()
    for k, v in (("filename", datei), ("destination_path", NADEL_ORDNER), ("destination_name", name), ("replace_existing", True),
                 ("automated", True), ("save", False)):
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(NADEL_ORDNER + "/" + name)
    if karte == "Normal":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif karte in ("Opacity", "Roughness"):
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(t, False)
    return t


def material(tex):
    path = NADEL_ORDNER + "/M_SZ_Fichte"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset("M_SZ_Fichte", NADEL_ORDNER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("opacity_mask_clip_value", 0.4)
    for flag in ("used_with_instanced_static_meshes", "used_with_nanite"):
        try:
            mat.set_editor_property(flag, True)
        except Exception:  # noqa: BLE001
            log("kein Schalter " + flag)
    S = unreal.MaterialSamplerType
    WRAP = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS

    def node(cls, x, y, **props):
        e = lib.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def con(a, b, inp="", out=""):
        if not lib.connect_material_expressions(a, out, b, inp):
            log("Verbindung fehlt: {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(cls, x, y, a, b, oa="", ob=""):
        e = node(cls, x, y)
        con(a, e, "A", oa)
        con(b, e, "B", ob)
        return e

    def const(v, x, y):
        return node(unreal.MaterialExpressionConstant, x, y, r=v)

    def scalar(n, v, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=n, default_value=v)

    def sat(a, x, y):
        e = node(unreal.MaterialExpressionSaturate, x, y)
        con(a, e)
        return e

    def tp(n, t, art, y):
        return node(unreal.MaterialExpressionTextureSampleParameter2D, -1600, y, parameter_name=n, texture=t, sampler_type=art)

    farbe = tp("Farbe", tex["BaseColor"], S.SAMPLERTYPE_COLOR, 0)
    normal = tp("Normal", tex["Normal"], S.SAMPLERTYPE_NORMAL, 300)
    deck = tp("Deckkraft", tex["Opacity"], S.SAMPLERTYPE_MASKS, 600)
    rau = tp("Rauheit", tex["Roughness"], S.SAMPLERTYPE_MASKS, 900)
    durch = tp("Durchlicht", tex["Translucency"], S.SAMPLERTYPE_COLOR, 1200)
    ton = node(unreal.MaterialExpressionVectorParameter, -1600, -250, parameter_name="Ton",
               default_value=unreal.LinearColor(0.55, 0.62, 0.6, 1))           # kaltes, dunkles Fichtengrün
    nadel = op(unreal.MaterialExpressionMultiply, -1200, 0, farbe, ton, "RGB", "")

    # Schnee auf den Oberseiten der Zweige: Flächennormale mal Seite (beidseitig), gebrochen vom Windschnee in Weltkoordinaten
    pos = node(unreal.MaterialExpressionWorldPosition, -2200, 1700)
    xy = node(unreal.MaterialExpressionComponentMask, -2000, 1700, r=True, g=True, b=False, a=False)
    con(pos, xy)
    suv = op(unreal.MaterialExpressionDivide, -1800, 1700, xy, const(180.0, -2000, 1850))
    s_h = node(unreal.MaterialExpressionTextureSample, -1600, 1700, texture=unreal.load_asset(FAB_TEX + "/T_SZ_Schnee_Displacement"),
               sampler_type=S.SAMPLERTYPE_MASKS, sampler_source=WRAP)
    con(suv, s_h, "UVs")
    vn = node(unreal.MaterialExpressionVertexNormalWS, -1800, 2000)
    nz = node(unreal.MaterialExpressionComponentMask, -1600, 2000, r=False, g=False, b=True, a=False)
    con(vn, nz)
    seite = node(unreal.MaterialExpressionTwoSidedSign, -1600, 2150)
    oben = op(unreal.MaterialExpressionMultiply, -1400, 2000, nz, seite)
    want = sat(op(unreal.MaterialExpressionMultiply, -1200, 2000,
                  op(unreal.MaterialExpressionSubtract, -1300, 2050, oben, scalar("SchneeHang", 0.2, -1500, 2300)),
                  const(2.2, -1400, 2350)), -1050, 2000)
    rand = op(unreal.MaterialExpressionAdd, -900, 2000,
              op(unreal.MaterialExpressionSubtract, -1000, 2100, op(unreal.MaterialExpressionMultiply, -1100, 2100, want, const(1.4, -1200, 2200)),
                 const(0.65, -1100, 2250)),
              op(unreal.MaterialExpressionMultiply, -1100, 1750, s_h, const(0.7, -1200, 1850), "R", ""))
    amount = sat(op(unreal.MaterialExpressionMultiply, -800, 2000, rand, const(5.0, -900, 2150)), -700, 2000)
    amount = op(unreal.MaterialExpressionMultiply, -600, 2000, amount, scalar("Schnee", 0.85, -700, 2150))
    schnee = node(unreal.MaterialExpressionConstant3Vector, -800, 1500, constant=unreal.LinearColor(0.86, 0.89, 0.95, 1))

    def lerp(a, b, al, x, y, oa="", ob=""):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        con(a, e, "A", oa)
        con(b, e, "B", ob)
        con(al, e, "Alpha")
        return e
    lib.connect_material_property(lerp(nadel, schnee, amount, -300, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    lib.connect_material_property(lerp(rau, const(0.75, -500, 950), amount, -300, 900, "R", ""), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(deck, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    sss = op(unreal.MaterialExpressionMultiply, -1000, 1200, durch, ton, "RGB", "")
    sss = op(unreal.MaterialExpressionMultiply, -800, 1200, sss, scalar("DurchlichtStaerke", 0.5, -1000, 1350))
    lib.connect_material_property(lerp(sss, const(0.0, -600, 1350), amount, -400, 1200), "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    lib.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    mi_path = NADEL_ORDNER + "/MI_SZ_Fichte_Nadeln"
    mi = unreal.load_asset(mi_path) if eal.does_asset_exist(mi_path) else tools.create_asset(
        "MI_SZ_Fichte_Nadeln", NADEL_ORDNER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi, mat)
    eal.save_loaded_asset(mi, False)
    return mi


def main():
    eal.make_directory(NADEL_ORDNER)
    src = os.path.join(QUELLE, "Fichte_Nadeln")
    tex = {}
    for f in os.listdir(src):
        for k in ("BaseColor", "Normal", "Opacity", "Roughness", "Translucency"):
            if f.endswith("_" + k + ".jpg"):
                tex[k] = textur(os.path.join(src, f), "T_SZ_Fichte_" + k, k)
    nadeln = material(tex)
    mats = {
        "Nadeln": nadeln,
        "Rinde": unreal.load_asset("/Game/Vael/Welt/SturmzinnenLandschaft/Materialien/MI_SZ_Rinde"),
        "Stamm": unreal.load_asset(ZIEL + "/Stamm/MI_SZ_Scan_Stamm"),
        "Ast": unreal.load_asset(ZIEL + "/Ast/MI_SZ_Scan_Ast"),
    }
    for v in ("A", "B", "C"):
        name = "Fichte" + v
        pfad = ZIEL + "/" + name
        eal.make_directory(pfad)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
        ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        task = unreal.AssetImportTask()
        for k, val in (("filename", os.path.join(QUELLE, "Fichte_Export", "SM_SZ_Fichte_{}.fbx".format(v))), ("destination_path", pfad),
                       ("destination_name", "SM_SZ_Scan_" + name), ("replace_existing", True), ("automated", True), ("save", False),
                       ("options", ui)):
            task.set_editor_property(k, val)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset(pfad + "/SM_SZ_Scan_" + name)
        if mesh is None:
            log("nicht importiert: " + name)
            continue
        for i, sm in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(sm.get_editor_property("material_slot_name")).split(".")[0]
            m = mats.get(slot)
            if m is None:
                log("{}: unbekannter Slot {}".format(name, slot))
                continue
            mesh.set_material(i, m)
        nan = mesh.get_editor_property("nanite_settings")
        nan.set_editor_property("enabled", True)
        try:
            nan.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)  # Nadeln dünnen sonst in der Ferne aus
        except Exception:  # noqa: BLE001
            nan.set_editor_property("b_preserve_area", True)
        mesh.set_editor_property("nanite_settings", nan)
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        eal.save_loaded_asset(mesh, False)
        b = mesh.get_bounding_box()
        log("{}: {:.0f}..{:.0f} x {:.0f}..{:.0f} x {:.0f}..{:.0f} cm, Slots {}".format(
            name, b.min.x, b.max.x, b.min.y, b.max.y, b.min.z, b.max.z,
            [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


main()
