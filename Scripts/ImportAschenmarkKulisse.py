"""Aschenmark-Ausbau 09./10.12.2026 (Boris' Go): importiert die sechs Tripo-Wahrzeichen und die Fab-Scans (Quixel, gratis,
Bibliothek von Boris, Herkunft in Vael_Quellen/Aschenmark_Kulisse/fab/HERKUNFT.txt) nach /Game/Vael/Welt/Aschenmark/Kulisse.

  M_AM_Scan   Master für Holz, Fels und Tripo: Farbe x Ton x AO, Normalen, Rauheit, dazu zwei Arten Glut:
              RissGlut  - glimmende Risse aus der Cavity-Karte (Brandbaeume: Glutrinde, pulsiert langsam je Stamm)
              HeissGlut - was im Scan schon heiß gemalt ist (Rot weit über Blau) leuchtet (Glutkrater, Laterne)
  M_AM_Blatt  Master für Pflanzen: maskiert, zweiseitig, Durchscheinen, leichter Wind, Ton je Instanz
  Bodentexturen T_AM_<Boden>_<Karte> für BuildAschenmarkBoden.py

Schreibt die Maße nach Scripts/Data/Welt/AM_Kulisse_Masse.json.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportAschenmarkKulisse.py -unattended -nosplash
"""
import glob
import json
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Aschenmark_Kulisse"
ZIEL = "/Game/Vael/Welt/Aschenmark/Kulisse"
BODEN = "/Game/Vael/Welt/Aschenmark/Boden"
MASSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Welt", "AM_Kulisse_Masse.json")
eal = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# Name: (Quelle, Glob der FBX, Art, Kollision, RissGlut, HeissGlut, Ton)
TRIPO = {n: ("02_tripo", "AM_%s.fbx" % n) for n in ("Brandeiche", "Turmruine", "Mauerruine", "Riesengebeine", "Glutkrater", "Wegelaterne")}
GLUT_TRIPO = {"Brandeiche": (0.0, 4.0), "Glutkrater": (0.0, 2.5), "Wegelaterne": (0.0, 2.5), "Turmruine": (0.0, 0.0),
              "Mauerruine": (0.0, 0.0), "Riesengebeine": (0.0, 0.0)}
# only the hottest painted parts glow: the crater floor and the lantern flame, not the whole rim or the lantern body
HEISS_SCHWELLE = {"Glutkrater": 0.5, "Wegelaterne": 0.55}
FAB_HOLZ = {"Brandbaum": ("BurntTree", 3.0), "Brandstamm": ("BurntTrunk", 3.5), "Totbaum": ("DeadTree", 0.0),
            "Felspfad": ("RockyPath", 0.0)}
FAB_BLATT = {"Grasnelke": ("SeaThrift", (1.0, 0.95, 0.95)), "Adlerfarn": ("Bracken", (0.85, 0.8, 0.62)),
             "Schilf": ("Reed", (0.85, 0.8, 0.65))}
FAB_BODEN = {"Lavawelle": "LavaRipple", "Aschehaufen": "AshPile", "Lavasand": "LavaSand"}


def log(text):
    unreal.log_warning("[AM_Kulisse] " + text)


def textur(datei, ordner, name, karte):
    task = unreal.AssetImportTask()
    for k, v in (("filename", datei), ("destination_path", ordner), ("destination_name", name), ("replace_existing", True),
                 ("automated", True), ("save", False)):
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(ordner + "/" + name)
    if t is None:
        log("Textur fehlt: " + datei)
        return None
    if karte == "Normal":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif karte not in ("BaseColor", "Translucency"):
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(t, False)
    return t


class Graph:
    def __init__(self, mat):
        self.mat = mat

    def node(self, cls, x, y, **props):
        e = lib.create_material_expression(self.mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def con(self, a, b, inp="", out=""):
        if not lib.connect_material_expressions(a, out, b, inp):
            log("Verbindung fehlt: {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(self, cls, x, y, a, b, oa="", ob=""):
        e = self.node(cls, x, y)
        self.con(a, e, "A", oa)
        self.con(b, e, "B", ob)
        return e

    def mul(self, x, y, a, b, oa="", ob=""):
        return self.op(unreal.MaterialExpressionMultiply, x, y, a, b, oa, ob)

    def const(self, v, x, y):
        return self.node(unreal.MaterialExpressionConstant, x, y, r=v)

    def scalar(self, n, v, x, y):
        return self.node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=n, default_value=v)

    def vec(self, n, c, x, y):
        return self.node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=n, default_value=unreal.LinearColor(*c))

    def tp(self, n, art, y, default="/Engine/EngineResources/WhiteSquareTexture"):
        return self.node(unreal.MaterialExpressionTextureSampleParameter2D, -1800, y, parameter_name=n,
                         texture=unreal.load_asset(default), sampler_type=art)

    def one_minus(self, x, y, a, oa=""):
        e = self.node(unreal.MaterialExpressionOneMinus, x, y)
        self.con(a, e, "", oa)
        return e

    def sat(self, x, y, a):
        e = self.node(unreal.MaterialExpressionSaturate, x, y)
        self.con(a, e)
        return e


def neues_material(name):
    path = ZIEL + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew())


def puls(g, x, y):
    """0.55..1 langsam atmend, je Objekt versetzt (Objektposition), damit nicht alles im Takt glüht"""
    zeit = g.node(unreal.MaterialExpressionTime, x - 600, y)
    obj = g.node(unreal.MaterialExpressionObjectPositionWS, x - 600, y + 120)
    ox = g.node(unreal.MaterialExpressionComponentMask, x - 450, y + 120, r=True, g=True, b=False, a=False)
    g.con(obj, ox)
    dot = g.node(unreal.MaterialExpressionDotProduct, x - 300, y + 120)
    g.con(ox, dot, "A")
    g.con(g.node(unreal.MaterialExpressionConstant2Vector, x - 450, y + 240, r=0.0013, g=0.0021), dot, "B")
    phase = g.op(unreal.MaterialExpressionAdd, x - 200, y, g.mul(x - 350, y, zeit, g.scalar("PulsTempo", 0.9, x - 500, y - 80)), dot)
    sinus = g.node(unreal.MaterialExpressionSine, x - 100, y)
    g.con(phase, sinus)
    return g.op(unreal.MaterialExpressionAdd, x, y, g.mul(x - 50, y + 100, sinus, g.const(0.225, x - 150, y + 180)), g.const(0.775, x - 100, y + 240))


def master_scan():
    mat = neues_material("M_AM_Scan")
    g = Graph(mat)
    S = unreal.MaterialSamplerType
    farbe = g.tp("Farbe", S.SAMPLERTYPE_COLOR, 0)
    normal = g.tp("Normal", S.SAMPLERTYPE_NORMAL, 300, "/Engine/EngineMaterials/DefaultNormal")
    rau = g.tp("Rauheit", S.SAMPLERTYPE_MASKS, 600)
    ao = g.tp("AO", S.SAMPLERTYPE_MASKS, 900)
    riss = g.tp("Riss", S.SAMPLERTYPE_MASKS, 1200)
    ton = g.vec("Ton", (1, 1, 1, 1), -1800, -250)
    col = g.mul(-1300, 0, g.mul(-1500, 0, farbe, ton, "RGB", ""), ao, "", "R")
    lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = g.mul(-1300, 600, rau, g.scalar("RauheitMal", 1.0, -1500, 700), "R", "")
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    glutfarbe = g.vec("GlutFarbe", (1.0, 0.32, 0.06, 1), -1100, 1500)
    p = puls(g, -700, 1700)
    # Risse: tiefe Cavity (dunkel) glimmt, scharf abgegrenzt
    rmask = g.node(unreal.MaterialExpressionPower, -1350, 1200)
    g.con(g.one_minus(-1500, 1250, riss, "R"), rmask, "Base")
    g.con(g.scalar("RissSchaerfe", 5.0, -1500, 1350), rmask, "Exp")
    rglut = g.mul(-1100, 1200, rmask, g.scalar("RissGlut", 0.0, -1300, 1300))
    # Heiß Gemaltes: Rot deutlich über Blau, hell genug
    rot = g.node(unreal.MaterialExpressionComponentMask, -1500, 1800, r=True, g=False, b=False, a=False)
    blau = g.node(unreal.MaterialExpressionComponentMask, -1500, 1900, r=False, g=False, b=True, a=False)
    g.con(farbe, rot, "", "RGB")
    g.con(farbe, blau, "", "RGB")
    heiss = g.sat(-1100, 1800, g.mul(-1200, 1800, g.op(unreal.MaterialExpressionSubtract, -1300, 1800,
                                                       g.op(unreal.MaterialExpressionSubtract, -1400, 1800, rot, blau),
                                                       g.scalar("HeissSchwelle", 0.35, -1500, 2000)), g.const(4.0, -1300, 1950)))
    hglut = g.mul(-950, 1800, g.mul(-1000, 1900, heiss, farbe, "", "RGB"), g.scalar("HeissGlut", 0.0, -1100, 2000))
    summe = g.op(unreal.MaterialExpressionAdd, -500, 1400, g.mul(-800, 1300, rglut, glutfarbe), hglut)
    lib.connect_material_property(g.mul(-300, 1400, summe, p), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    return mat


def master_blatt():
    mat = neues_material("M_AM_Blatt")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g = Graph(mat)
    S = unreal.MaterialSamplerType
    farbe = g.tp("Farbe", S.SAMPLERTYPE_COLOR, 0)
    normal = g.tp("Normal", S.SAMPLERTYPE_NORMAL, 300, "/Engine/EngineMaterials/DefaultNormal")
    rau = g.tp("Rauheit", S.SAMPLERTYPE_MASKS, 600)
    deck = g.tp("Deckung", S.SAMPLERTYPE_MASKS, 900)
    durch = g.tp("Durchschein", S.SAMPLERTYPE_COLOR, 1200)
    ton = g.vec("Ton", (1, 1, 1, 1), -1800, -250)
    col = g.mul(-1300, 0, farbe, ton, "RGB", "")
    lib.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    lib.connect_material_property(rau, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    lib.connect_material_property(deck, "R", unreal.MaterialProperty.MP_OPACITY_MASK)
    sub = g.mul(-1100, 1200, g.mul(-1300, 1200, durch, ton, "RGB", ""), g.scalar("Durchscheinen", 0.6, -1300, 1350))
    lib.connect_material_property(sub, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    wind = unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions01/WorldPositionOffset/SimpleGrassWind")
    if wind is not None:
        f = g.node(unreal.MaterialExpressionMaterialFunctionCall, -800, 1600)
        f.set_editor_property("material_function", wind)
        g.con(g.scalar("Wind", 0.25, -1100, 1600), f, "WindIntensity")
        g.con(g.const(0.3, -1100, 1700), f, "WindSpeed")
        g.con(g.const(1.0, -1100, 1800), f, "WindWeight")
        lib.connect_material_property(f, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    lib.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    return mat


def fbx_import(fbx, ordner, name, materials=False):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", materials)
    ui.set_editor_property("import_textures", materials)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    ui.static_mesh_import_data.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    for k, v in (("filename", fbx), ("destination_path", ordner), ("destination_name", name),
                 ("replace_existing", True), ("automated", True), ("save", False), ("options", ui)):
        task.set_editor_property(k, v)
    tools.import_asset_tasks([task])
    return unreal.load_asset(ordner + "/" + name)


def instanz(ordner, name, parent, tex, scalars=None, ton=None):
    pfad = ordner + "/" + name
    mi = unreal.load_asset(pfad) if eal.does_asset_exist(pfad) else tools.create_asset(
        name, ordner, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi, parent)
    for param, t in tex.items():
        if t is not None:
            lib.set_material_instance_texture_parameter_value(mi, param, t)
    for param, v in (scalars or {}).items():
        lib.set_material_instance_scalar_parameter_value(mi, param, v)
    if ton:
        lib.set_material_instance_vector_parameter_value(mi, "Ton", unreal.LinearColor(ton[0], ton[1], ton[2], 1))
    eal.save_loaded_asset(mi, False)
    return mi


def fertig(mesh, mi, kollision, nanite=True):
    for i in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(i, mi)
    nan = mesh.get_editor_property("nanite_settings")
    nan.set_editor_property("enabled", nanite)
    mesh.set_editor_property("nanite_settings", nan)
    body = mesh.get_editor_property("body_setup")
    if body is not None:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if kollision
                                 else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    eal.save_loaded_asset(mesh, False)
    b = mesh.get_bounding_box()
    return {"mesh": mesh.get_path_name().split(".")[0], "min": [b.min.x, b.min.y, b.min.z], "max": [b.max.x, b.max.y, b.max.z],
            "kollision": kollision}


def karten(src, prefix_ordner, prefix, keys):
    out = {}
    for f in sorted(os.listdir(src)):
        if not f.lower().endswith(".jpg") or "Billboard" in f:
            continue
        for k in keys:
            if f.endswith("_" + k + ".jpg") or f.lower().endswith("_" + k.lower() + ".jpg"):
                out[k] = textur(os.path.join(src, f), prefix_ordner, "T_AM_%s_%s" % (prefix, k), k)
    return out


def main():
    eal.make_directory(ZIEL)
    eal.make_directory(BODEN)
    scan = master_scan()
    blatt = master_blatt()
    masse = {}

    for name, (unter, muster) in TRIPO.items():
        src = os.path.join(QUELLE, unter)
        ordner = ZIEL + "/" + name
        eal.make_directory(ordner)
        fbm = os.path.join(src, "AM_%s.fbm" % name)
        tex = {}
        for k, datei in (("BaseColor", "basecolor"), ("Normal", "normal"), ("Roughness", "roughness")):
            pfad = os.path.join(fbm, "AM_%s_%s.jpg" % (name, datei))
            if os.path.exists(pfad):
                tex[k] = textur(pfad, ordner, "T_AM_%s_%s" % (name, k), k)
        mesh = fbx_import(os.path.join(src, muster), ordner, "SM_AM_" + name)
        if mesh is None:
            log("kein Mesh: " + name)
            continue
        rg, hg = GLUT_TRIPO[name]
        mi = instanz(ordner, "MI_AM_" + name, scan, {"Farbe": tex.get("BaseColor"), "Normal": tex.get("Normal"),
                                                     "Rauheit": tex.get("Roughness") },
                     {"RissGlut": rg, "HeissGlut": hg, "RissSchaerfe": 9.0, "HeissSchwelle": HEISS_SCHWELLE.get(name, 0.35)})
        masse[name] = fertig(mesh, mi, True)

    for name, (ordner_q, rissglut) in FAB_HOLZ.items():
        src = os.path.join(QUELLE, "fab", ordner_q)
        ordner = ZIEL + "/" + name
        eal.make_directory(ordner)
        tex = karten(src, ordner, name, ("BaseColor", "Normal", "Roughness", "AO", "Cavity"))
        fbx = glob.glob(os.path.join(src, "*.fbx"))[0]
        mesh = fbx_import(fbx, ordner, "SM_AM_" + name)
        mi = instanz(ordner, "MI_AM_" + name, scan, {"Farbe": tex.get("BaseColor"), "Normal": tex.get("Normal"),
                                                     "Rauheit": tex.get("Roughness"), "AO": tex.get("AO"), "Riss": tex.get("Cavity")},
                     {"RissGlut": rissglut})
        masse[name] = fertig(mesh, mi, name != "Felspfad")
        if rissglut > 0:
            # dieselbe Form ohne Glut, für erkaltete Brandbäume
            kalt = instanz(ordner, "MI_AM_%s_Kalt" % name, scan, {"Farbe": tex.get("BaseColor"), "Normal": tex.get("Normal"),
                                                                  "Rauheit": tex.get("Roughness"), "AO": tex.get("AO")}, {"RissGlut": 0.0})
            masse[name]["kalt"] = kalt.get_path_name().split(".")[0]
            masse[name]["mi"] = mi.get_path_name().split(".")[0]

    for name, (ordner_q, ton) in FAB_BLATT.items():
        src = os.path.join(QUELLE, "fab", ordner_q)
        ordner = ZIEL + "/" + name
        eal.make_directory(ordner)
        tex = karten(src, ordner, name, ("BaseColor", "Normal", "Roughness", "Opacity", "Translucency"))
        mi = instanz(ordner, "MI_AM_" + name, blatt, {"Farbe": tex.get("BaseColor"), "Normal": tex.get("Normal"),
                                                      "Rauheit": tex.get("Roughness"), "Deckung": tex.get("Opacity"),
                                                      "Durchschein": tex.get("Translucency")}, None, ton)
        varianten = []
        for fbx in sorted(glob.glob(os.path.join(src, "*_LOD0.fbx"))):
            var = fbx.split("_Var")[1][0]
            mesh = fbx_import(fbx, ordner, "SM_AM_%s_%s" % (name, var))
            if mesh is not None:
                varianten.append(fertig(mesh, mi, False))
        masse[name] = {"varianten": varianten, "mi": mi.get_path_name().split(".")[0]}

    for name, ordner_q in FAB_BODEN.items():
        src = os.path.join(QUELLE, "fab", ordner_q)
        tex = karten(src, BODEN, name, ("BaseColor", "Normal", "Roughness", "AO", "Displacement"))
        masse["Boden_" + name] = {k: (t.get_path_name().split(".")[0] if t else "") for k, t in tex.items()}

    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    os.makedirs(os.path.dirname(MASSE), exist_ok=True)
    with open(MASSE, "w", encoding="utf-8") as handle:
        json.dump(masse, handle, indent=1, sort_keys=True)
    for k, v in masse.items():
        if "min" in v:
            log("%s: %.0f x %.0f x %.0f cm" % (k, v["max"][0] - v["min"][0], v["max"][1] - v["min"][1], v["max"][2] - v["min"][2]))
    log("fertig: %d Einträge" % len(masse))


main()
