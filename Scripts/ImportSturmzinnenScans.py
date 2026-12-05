"""Gescannte Felsen und Holz für die Sturmzinnen (Fab / Quixel Megascans, Boris' Go 05.12.2026 abends, Herkunft in
Vael_Quellen/Sturmzinnen_Fab2/HERKUNFT.txt). Boris: die selbst gebauten Blockfelsen sahen aus wie "geometrische Flächen,
die hier und da weggeschnitten wurden" - echte Felsen haben Ein- und Ausbuchtungen und Sprünge.

Importiert nach /Game/Vael/Welt/SturmzinnenLandschaft/Scan/<Name>/ mit Nanite und eigenem Material:
  M_SZ_Scan        Master: Scan-Farbe, Normalen, Rauheit, AO, dazu Schnee auf allem, was nach oben zeigt (harte Kante über
                   die Höhe des Windschnees), Parameter "Schnee" je Fels
  MI_SZ_Scan_<Name>

    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportSturmzinnenScans.py
"""
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Fab2"
ZIEL = "/Game/Vael/Welt/SturmzinnenLandschaft/Scan"
FAB_TEX = "/Game/Vael/Welt/Bodendetail/Sturmzinnen"
# Name im Spiel: (Ordner, Schneemenge, Farbton)
SCANS = {
    "SchneeHaufen": ("Fels_SnowyRocksPile", 0.35, (1.0, 1.0, 1.0)),       # hat Schnee schon im Scan
    "FelsHaufen": ("Fels_RockySnowPile", 0.5, (1.0, 1.0, 1.0)),
    "Tundra": ("Fels_TundraFormation", 1.0, (0.92, 0.95, 1.0)),
    "TundraMassiv": ("Fels_TundraMassiv", 1.0, (0.92, 0.95, 1.0)),
    "Stamm": ("Fichte_Stamm", 0.6, (1.0, 1.0, 1.0)),
    "Ast": ("Fichte_Zweig", 0.6, (1.0, 1.0, 1.0)),
}
eal = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(text):
    unreal.log_warning("[Scans] " + text)


def textur(datei, ordner, name, karte):
    task = unreal.AssetImportTask()
    for k, v in (("filename", datei), ("destination_path", ordner), ("destination_name", name), ("replace_existing", True),
                 ("automated", True), ("save", False)):
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(ordner + "/" + name)
    if karte == "Normal":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif karte != "BaseColor":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(t, False)
    return t


def master():
    path = ZIEL + "/M_SZ_Scan"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = tools.create_asset("M_SZ_Scan", ZIEL, unreal.Material, unreal.MaterialFactoryNew())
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

    def tp(n, art, y):
        white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
        if art == S.SAMPLERTYPE_MASKS:
            white = unreal.load_asset(FAB_TEX + "/T_SZ_Fels_Roughness")
        return node(unreal.MaterialExpressionTextureSampleParameter2D, -1500, y, parameter_name=n, texture=white, sampler_type=art)

    farbe = tp("Farbe", S.SAMPLERTYPE_COLOR, 0)
    normal = tp("Normal", S.SAMPLERTYPE_NORMAL, 300)
    rau = tp("Rauheit", S.SAMPLERTYPE_MASKS, 600)
    ao = tp("AO", S.SAMPLERTYPE_MASKS, 900)
    normal.set_editor_property("texture", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
    ton = node(unreal.MaterialExpressionVectorParameter, -1500, -250, parameter_name="Ton", default_value=unreal.LinearColor(1, 1, 1, 1))
    fels = op(unreal.MaterialExpressionMultiply, -1100, 0, farbe, ton, "RGB", "")
    fels = op(unreal.MaterialExpressionMultiply, -900, 0, fels, ao, "", "R")

    # Schnee in Weltkoordinaten (2,5-m-Kachel des Windschnees), damit er über Instanzen jeder Größe gleich aussieht
    pos = node(unreal.MaterialExpressionWorldPosition, -2100, 1300)
    xy = node(unreal.MaterialExpressionComponentMask, -1900, 1300, r=True, g=True, b=False, a=False)
    con(pos, xy)
    suv = op(unreal.MaterialExpressionDivide, -1700, 1300, xy, const(250.0, -1900, 1450))

    def stex(name, art, y):
        e = node(unreal.MaterialExpressionTextureSample, -1500, y, texture=unreal.load_asset(FAB_TEX + "/" + name), sampler_type=art,
                 sampler_source=WRAP)
        con(suv, e, "UVs")
        return e
    s_col = stex("T_SZ_Schnee_BaseColor", S.SAMPLERTYPE_COLOR, 1200)
    s_h = stex("T_SZ_Schnee_Displacement", S.SAMPLERTYPE_MASKS, 1500)
    s_n = stex("T_SZ_Schnee_Normal", S.SAMPLERTYPE_NORMAL, 1800)
    snow = op(unreal.MaterialExpressionMultiply, -1100, 1200, s_col,
              node(unreal.MaterialExpressionConstant3Vector, -1300, 1100, constant=unreal.LinearColor(0.97, 0.99, 1.04, 1)), "RGB", "")

    # Kappe: Flächennormale des Scans (die Pixelnormale darf die Normale nicht selbst speisen); die Kante kommt aus AO und Schneehöhe
    pn = node(unreal.MaterialExpressionVertexNormalWS, -1500, 2100)
    nz = node(unreal.MaterialExpressionComponentMask, -1300, 2100, r=False, g=False, b=True, a=False)
    con(pn, nz)
    want = op(unreal.MaterialExpressionMultiply, -1100, 2100,
              op(unreal.MaterialExpressionSubtract, -1200, 2200, nz, scalar("KappeHang", 0.55, -1400, 2250)), const(3.0, -1300, 2350))
    sat1 = node(unreal.MaterialExpressionSaturate, -950, 2100)
    con(want, sat1)
    edge = op(unreal.MaterialExpressionAdd, -800, 2100,
              op(unreal.MaterialExpressionSubtract, -900, 2200, op(unreal.MaterialExpressionMultiply, -1000, 2200, sat1, const(1.4, -1100, 2300)),
                 const(0.55, -1000, 2350)),
              op(unreal.MaterialExpressionMultiply, -1000, 1600, op(unreal.MaterialExpressionSubtract, -1150, 1600, s_h, ao, "R", "R"),
                 const(0.8, -1250, 1700)))
    amount = node(unreal.MaterialExpressionSaturate, -500, 2100)
    con(op(unreal.MaterialExpressionAdd, -600, 2100, op(unreal.MaterialExpressionMultiply, -700, 2100, edge, const(9.0, -800, 2250)),
           const(0.5, -700, 2250)), amount)
    amount = op(unreal.MaterialExpressionMultiply, -400, 2100, amount, scalar("Schnee", 1.0, -500, 2250))

    def lerp(a, b, al, x, y, oa="", ob=""):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        con(a, e, "A", oa)
        con(b, e, "B", ob)
        con(al, e, "Alpha")
        return e
    lib.connect_material_property(lerp(fels, snow, amount, -200, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(lerp(normal, s_n, op(unreal.MaterialExpressionMultiply, -300, 300, amount, const(0.6, -400, 400)),
                                       -200, 300, "RGB", "RGB"), "", unreal.MaterialProperty.MP_NORMAL)
    lib.connect_material_property(lerp(rau, const(0.8, -400, 650), amount, -200, 600, "R", ""), "", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    return mat


def main():
    eal.make_directory(ZIEL)
    m = master()
    for name, (ordner, schnee, ton) in SCANS.items():
        pfad = ZIEL + "/" + name
        eal.make_directory(pfad)
        src = os.path.join(QUELLE, ordner)
        fbx = next(f for f in os.listdir(src) if f.endswith(".fbx"))
        karten = {}
        for f in os.listdir(src):
            for k in ("BaseColor", "Normal", "Roughness", "AO", "Opacity"):
                if f.endswith("_" + k + ".jpg"):
                    karten[k] = textur(os.path.join(src, f), pfad, "T_SZ_Scan_{}_{}".format(name, k), k)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
        ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        task = unreal.AssetImportTask()
        for k, v in (("filename", os.path.join(src, fbx)), ("destination_path", pfad), ("destination_name", "SM_SZ_Scan_" + name),
                     ("replace_existing", True), ("automated", True), ("save", False), ("options", ui)):
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset(pfad + "/SM_SZ_Scan_" + name)
        mi_pfad = pfad + "/MI_SZ_Scan_" + name
        mi = unreal.load_asset(mi_pfad) if eal.does_asset_exist(mi_pfad) else tools.create_asset(
            "MI_SZ_Scan_" + name, pfad, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        lib.set_material_instance_parent(mi, m)
        for param, k in (("Farbe", "BaseColor"), ("Normal", "Normal"), ("Rauheit", "Roughness"), ("AO", "AO")):
            if k in karten:
                lib.set_material_instance_texture_parameter_value(mi, param, karten[k])
        lib.set_material_instance_scalar_parameter_value(mi, "Schnee", schnee)
        lib.set_material_instance_vector_parameter_value(mi, "Ton", unreal.LinearColor(ton[0], ton[1], ton[2], 1))
        eal.save_loaded_asset(mi, False)
        for i in range(len(mesh.get_editor_property("static_materials"))):
            mesh.set_material(i, mi)
        nan = mesh.get_editor_property("nanite_settings")
        nan.set_editor_property("enabled", True)
        mesh.set_editor_property("nanite_settings", nan)
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        eal.save_loaded_asset(mesh, False)
        b = mesh.get_bounding_box()
        log("{}: {:.0f}..{:.0f} x {:.0f}..{:.0f} x {:.0f}..{:.0f} cm".format(name, b.min.x, b.max.x, b.min.y, b.max.y, b.min.z, b.max.z))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


main()
