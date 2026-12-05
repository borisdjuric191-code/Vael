# Baut die Sturmzinnen (Region III, Kopf der Urdrachin) grob in die offene Welt L_Vael, nach dem Zonenprofil
# Docs/Karte/sturmzinnen_zonen.svg (Boris 13.11.2026: "Passt, bau los"; erst grob, die Details kommen später).
#
# Aus Scripts/Data/Welt/SZ_Hoehen.r16, SZ_Orte.json und T_SZ_Wege.png (Tools/Welt/sturmzinnen_welt.py):
# - Landschaft "Sturmzinnen Gelaende" östlich an den Kiefer des Wurzelforsts; Boden M_SZ_Boden: kaltes Gras, Fels an
#   Hängen, Schnee über der Schneegrenze (Parameter "Schneegrenze", später je nach Verderbnis tiefer), die Wege.
# - Kratersee im Auge, ein Meer für alle Karten, unsichtbare Küstenwände.
# - Seilbrücke über die Lücke (Schwanzspitze -> Kiefer).
# - Vier Lager (sicherer Ort, Feuer, Zelte), die Orte als Platzhalter (Akademie, Wetterwarte, Seherturm, Zahnreihe ...),
#   Elementquellen (Feuer an den Lagern, Wasser am See und an der Küste, Fels für Erde), die Nid-Quelle als Platzhalter.
# - Region "Sturmzinnen" mit Wetter nach Verderbnis (Boris 13.11.2026): rein meist klar, Wind, leichter Schnee; je verdorbener,
#   desto mehr Sturm, Schnee und Blizzard. Darin die Region "Hörner" (Vorrang, liest die Verderbnis der Sturmzinnen): dort
#   immer eine Stufe kälter. Die Schneegrenze des Bodens sinkt mit Verderbnis und Schneefall (MPC_SZ_Wetter, "SchneeAbsenkung").
# - Routenpunkte ab 200 für den Lauftest (-VaelStreamTest).
# Alles trägt den Tag "VaelSturmzinnen" (Ordner "Sturmzinnen/..."); ein neuer Lauf entfernt erst das.
#
# Mit geschlossenem Editor, nach Tools/Welt/sturmzinnen_welt.py:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSturmzinnen.py" -AllowCommandletRendering -unattended -nosplash

import json
import math
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
FOLDER = "Sturmzinnen"
TAG = "VaelSturmzinnen"
ASSETS = "/Game/Vael/Maps/Sturmzinnen"
BLOCKOUT = "/Game/Vael/Maps/Blockout"
M = 100.0

CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
CONE = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")
PLANE = unreal.load_asset("/Engine/BasicShapes/Plane.Plane")
SHAPE_MATERIAL = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")
TEXTURES = {
    "grass": "/Game/Fab/Megascans/Surfaces/Uncut_Grass_oeeb70/Low/oeeb70_tier_3/Textures/T_oeeb70_1K_B",
    "rock": "/Game/Rock_Collection_04/Meshes/Rock_01/Textures/T_Rock_01_A",
    "sand": "/Game/MS/Surfaces/Dry_Sandy_Mud_wdunfjf/T_Dry_Sandy_Mud_wdunfjf_D",
}

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rng = random.Random(1311)
counts = {}

with open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8") as f:
    D = json.load(f)
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
NORTH, EAST = X0 + (NX - 1) * STEP, Y0 + (NY - 1) * STEP


def log(message):
    unreal.log_warning("[BuildSturmzinnen] " + message)


def srgb(hex_code):
    def lin(c):
        value = int(c, 16) / 255.0
        return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(lin(hex_code[0:2]), lin(hex_code[2:4]), lin(hex_code[4:6]), 1.0)


def shape_material(name, hex_code):
    path = "{}/{}".format(BLOCKOUT, name)
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    instance = tools.create_asset(name, BLOCKOUT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, SHAPE_MATERIAL)
    library.set_material_instance_vector_parameter_value(instance, "Color", srgb(hex_code))
    assets.save_loaded_asset(instance, False)
    return instance


# ---------------------------------------------------------------- ground material

class Graph:
    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, cls, column, **props):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        e = library.create_material_expression(self.material, cls, -300 * column, 140 * row)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(self, a, b, inp="", out=""):
        if not library.connect_material_expressions(a, out, b, inp):
            log("link failed: {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(self, cls, column, a, b):
        e = self.node(cls, column)
        self.link(a, e, "A")
        self.link(b, e, "B")
        return e

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def color(self, name, rgb, column):
        p = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name, default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(p, column - 1, r=True, g=True, b=True)

    def mask(self, source, column, r=False, g=False, b=False, a=False):
        e = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=a)
        self.link(source, e)
        return e

    def sample(self, texture, uv, column, masks=False):
        e = self.node(unreal.MaterialExpressionTextureSample, column, texture=texture)
        if masks:
            e.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
        self.link(uv, e, "UVs")
        return e

    def lerp(self, a, b, alpha, column):
        e = self.node(unreal.MaterialExpressionLinearInterpolate, column)
        self.link(a, e, "A")
        self.link(b, e, "B")
        self.link(alpha, e, "Alpha")
        return e

    def saturate(self, source, column):
        e = self.node(unreal.MaterialExpressionSaturate, column)
        self.link(source, e)
        return e


def import_paths(name="T_SZ_Wege"):
    """Graustufen-Maske über die ganze Landschaft aus Scripts/Data/Welt (T_SZ_Wege, T_SZ_Baumschnee)"""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(DATA, name + ".png"))
    task.set_editor_property("destination_path", ASSETS)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(ASSETS + "/" + name)
    texture.set_editor_property("srgb", False)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("never_stream", True)
    assets.save_loaded_asset(texture, False)
    return texture


def snow_collection():
    """Parametersammlung, deren "SchneeAbsenkung" (m) die Region im Spiel setzt"""
    path = ASSETS + "/MPC_SZ_Wetter"
    if assets.does_asset_exist(path):
        mpc = unreal.load_asset(path)
    else:
        mpc = tools.create_asset("MPC_SZ_Wetter", ASSETS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    # Keep an existing parameter: a new one gets a new id, and the material node that points at the old id compiles
    # with "CollectionParameter has invalid parameter None" (the Sturmzinnen ground showed the default checkerboard)
    if not any(str(p.get_editor_property("parameter_name")) == "SchneeAbsenkung" for p in mpc.get_editor_property("scalar_parameters")):
        param = unreal.CollectionScalarParameter()
        param.set_editor_property("parameter_name", "SchneeAbsenkung")
        param.set_editor_property("default_value", 0.0)
        mpc.set_editor_property("scalar_parameters", [param])
        assets.save_loaded_asset(mpc, False)
    return mpc



FAB = "C:/Projekte/Vael_Quellen/Sturmzinnen_Boden/Fab"
FAB_ZIEL = "/Game/Vael/Welt/Bodendetail/Sturmzinnen"


def import_fab():
    """Megascans von Fab (Boris' Go 05.12.2026, Herkunft in Vael_Quellen/Sturmzinnen_Boden/Fab/HERKUNFT.txt): Schnee, Fels,
    Fußspuren in 2K als T_SZ_<Art>_<Karte>. Normalen als Normalmap, Masken linear."""
    out = {}
    for art, ordner in (("Schnee", "Schnee"), ("Fels", "Fels"), ("Spur", "Fussspuren")):
        for datei in sorted(os.listdir(os.path.join(FAB, ordner))):
            karte = datei.rsplit("_", 1)[1].split(".")[0]
            name = "T_SZ_{}_{}".format(art, karte)
            path = FAB_ZIEL + "/" + name
            if not assets.does_asset_exist(path):
                task = unreal.AssetImportTask()
                task.set_editor_property("filename", os.path.join(FAB, ordner, datei))
                task.set_editor_property("destination_path", FAB_ZIEL)
                task.set_editor_property("destination_name", name)
                task.set_editor_property("automated", True)
                task.set_editor_property("replace_existing", True)
                task.set_editor_property("save", False)
                tools.import_asset_tasks([task])
                t = unreal.load_asset(path)
                if karte == "Normal":
                    t.set_editor_property("srgb", False)
                    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                elif karte != "BaseColor":
                    t.set_editor_property("srgb", False)
                    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
                assets.save_loaded_asset(t, False)
            out[art + "_" + karte] = unreal.load_asset(path)
    return out


def ground_material():
    """Boden der Sturmzinnen, neu am 05.12.2026 (Boris: "der Schnee sieht aus wie Wolken"; Moodboard Region 3): Schnee liegt
    auf allem, was flach genug ist, mit harter Kante zum Fels, wie auf den Bergbildern der Pinnwand. Die Kante folgt den
    Höhenkarten von Schnee und Fels (Schnee füllt die Mulden im Fels zuerst), keine weichen Rauschwolken mehr. Steile Hänge
    zeigen dunklen, kantigen Fels (Megascans Gouged Rock Cliff, dreiseitig projiziert, damit er an Wänden nicht verzerrt),
    der Schnee ist echter Windschnee (Megascans Fresh Windswept Snow) mit bläulichen Schatten in den Riffeln. Unter der
    Schneegrenze (Parameter, sinkt mit "SchneeAbsenkung") bleibt in flachen Mulden gefrorenes Gras."""
    path = ASSETS + "/M_SZ_Boden"
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset("M_SZ_Boden", ASSETS, unreal.Material, unreal.MaterialFactoryNew())
    tex = {k: unreal.load_asset(v) for k, v in TEXTURES.items()}
    fab = import_fab()
    paths = import_paths()
    g = Graph(material)
    WRAP = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS

    def tx(texture, uv, column, art="farbe"):
        e = g.node(unreal.MaterialExpressionTextureSample, column, texture=texture, sampler_source=WRAP)
        e.set_editor_property("sampler_type", {"farbe": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                                               "normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                                               "maske": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}[art])
        g.link(uv, e, "UVs")
        return e

    def rgb(e, column):
        return g.mask(e, column, r=True, g=True, b=True)

    def r(e, column):
        return g.mask(e, column, r=True)

    def mul(a, b, column):
        return g.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(a, b, column):
        return g.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(a, b, column):
        return g.op(unreal.MaterialExpressionSubtract, column, a, b)

    position = g.node(unreal.MaterialExpressionWorldPosition, 16)
    plane = g.mask(position, 15, r=True, g=True)
    side_x = g.mask(position, 15, r=True, b=True)          # Wand, die nach ±Y schaut
    side_y = g.mask(position, 15, g=True, b=True)          # Wand, die nach ±X schaut
    height_m = g.op(unreal.MaterialExpressionDivide, 14, g.mask(position, 15, b=True), g.const(100.0, 15))
    normal = g.node(unreal.MaterialExpressionVertexNormalWS, 15)
    normal_z = g.mask(normal, 14, b=True)

    def uv(source, size, column=13):
        return g.op(unreal.MaterialExpressionDivide, column, source, g.const(size, column + 1))

    # --- Schnee: 4-m-Kachel, dazu großräumige Helligkeitswellen aus derselben Höhenkarte (gegen sichtbare Wiederholung)
    s_uv = uv(plane, 400.0)
    snow_base = rgb(tx(fab["Schnee_BaseColor"], s_uv, 12), 11)
    snow_ao = r(tx(fab["Schnee_AO"], s_uv, 12, "maske"), 11)
    snow_h = r(tx(fab["Schnee_Displacement"], s_uv, 12, "maske"), 11)
    snow_rough = r(tx(fab["Schnee_Roughness"], s_uv, 12, "maske"), 11)
    snow_n = tx(fab["Schnee_Normal"], s_uv, 12, "normal")
    macro = r(tx(fab["Schnee_Displacement"], uv(plane, 5300.0), 12, "maske"), 11)
    macro = add(g.const(0.74, 11), mul(macro, g.const(0.4, 11), 10), 10)
    # Windwellen auf 30 m: dieselbe Schnee-Normalkarte groß gezogen, damit die Fläche auch aus der Ferne Struktur hat
    snow_n_big = tx(fab["Schnee_Normal"], uv(plane, 3000.0), 12, "normal")
    # bläuliche Schatten in Riffeln und Mulden, das Licht bleibt weiß
    shade = g.lerp(g.color("SchneeSchatten", (0.55, 0.66, 0.9), 11), g.const(1.0, 11), snow_ao, 10)
    snow = mul(mul(mul(snow_base, g.color("SchneeFarbe", (0.97, 0.99, 1.04), 10), 9), shade, 9), macro, 8)

    # --- Fels: dreiseitig projiziert (6-m-Kachel), Gewichte aus der Flächennormalen
    absn = g.node(unreal.MaterialExpressionAbs, 14)
    g.link(normal, absn)
    weights = g.node(unreal.MaterialExpressionPower, 13)
    g.link(absn, weights, "Base")
    g.link(g.const(4.0, 14), weights, "Exp")
    total = add(add(g.mask(weights, 12, r=True), g.mask(weights, 12, g=True), 11), g.mask(weights, 12, b=True), 10)
    wx = g.op(unreal.MaterialExpressionDivide, 9, g.mask(weights, 12, r=True), total)
    wy = g.op(unreal.MaterialExpressionDivide, 9, g.mask(weights, 12, g=True), total)
    wz = g.op(unreal.MaterialExpressionDivide, 9, g.mask(weights, 12, b=True), total)
    ROCK = 600.0
    uv_top, uv_fx, uv_fy = uv(plane, ROCK), uv(side_x, ROCK), uv(side_y, ROCK)

    def tri(name, art, comp):
        a = comp(tx(fab[name], uv_top, 12, art), 11)
        b = comp(tx(fab[name], uv_fx, 12, art), 11)
        c = comp(tx(fab[name], uv_fy, 12, art), 11)
        return add(add(mul(a, wz, 10), mul(b, wy, 10), 9), mul(c, wx, 10), 8)
    rock = mul(tri("Fels_BaseColor", "farbe", rgb), g.color("FelsFarbe", (0.78, 0.84, 0.96), 9), 7)
    rock_h = tri("Fels_Displacement", "maske", r)
    rock_ao = tri("Fels_AO", "maske", r)
    rock = mul(rock, rock_ao, 6)
    rock_n = g.lerp(g.node(unreal.MaterialExpressionConstant3Vector, 8, constant=unreal.LinearColor(0, 0, 1, 1)),
                    tx(fab["Fels_Normal"], uv_top, 9, "normal"), wz, 7)

    # --- gefrorenes Gras und Ufer wie bisher
    grass = mul(rgb(g.sample(tex["grass"], uv(plane, 1100.0), 10), 9), g.color("GrasFarbe", (0.32, 0.31, 0.3), 10), 9)
    shore = mul(rgb(g.sample(tex["sand"], uv(plane, 500.0), 10), 9), g.color("UferFarbe", (0.5, 0.52, 0.55), 10), 9)
    steep = g.saturate(mul(sub(g.const(0.9, 11), normal_z, 10), g.const(6.0, 10), 9), 8)
    wet = g.saturate(mul(sub(g.const(3.0, 11), height_m, 10), g.const(0.4, 10), 9), 8)
    ground = g.lerp(grass, rock, steep, 6)
    ground = g.lerp(ground, shore, wet, 5)

    # --- wo Schnee liegt: flach genug (Hang-Schwelle), über der Schneegrenze mehr; die Kante folgt den Höhenkarten
    collection = snow_collection()
    drop = g.node(unreal.MaterialExpressionCollectionParameter, 13, collection=collection, parameter_name="SchneeAbsenkung")
    line = sub(g.scalar("Schneegrenze", 8.0, 12), drop, 11)
    above = g.saturate(g.op(unreal.MaterialExpressionDivide, 10, sub(height_m, line, 11), g.const(25.0, 11)), 9)
    cover = g.lerp(g.scalar("SchneeUnten", 0.45, 9), g.const(1.0, 9), above, 8)
    flat = g.saturate(mul(sub(normal_z, g.scalar("SchneeHang", 0.74, 10), 9), g.const(5.0, 9), 8), 7)
    want = mul(flat, cover, 6)
    relief = mul(sub(snow_h, rock_h, 7), g.scalar("Kantenrelief", 0.7, 7), 6)
    edge = add(sub(mul(want, g.const(1.5, 6), 5), g.const(0.55, 6), 5), relief, 4)
    snow_amount = g.saturate(add(mul(edge, g.scalar("Kantenschaerfe", 9.0, 5), 4), g.const(0.5, 4), 3), 3)

    # --- Waldboden (Boris 05.12.2026 abends): unter den Fichten der braune Wurzelmoos-Boden aus dem Wurzelforst, nur fleckig
    # verschneit. Wo Wald steht, rechnet das Material mit derselben Dichteformel wie wald() in BuildSturmzinnenLandschaft.py.
    def sine(a, column):
        e = g.node(unreal.MaterialExpressionSine, column, period=2.0 * math.pi)
        g.link(a, e)
        return e

    def cosine(a, column):
        e = g.node(unreal.MaterialExpressionCosine, column, period=2.0 * math.pi)
        g.link(a, e)
        return e
    xm = g.op(unreal.MaterialExpressionDivide, 14, g.mask(position, 15, r=True), g.const(100.0, 15))
    ym = g.op(unreal.MaterialExpressionDivide, 14, g.mask(position, 15, g=True), g.const(100.0, 15))
    wa = sine(add(mul(xm, g.const(0.013, 13), 12), mul(sine(mul(ym, g.const(0.009, 13), 12), 11), g.const(2.0, 12), 11), 10), 9)
    wb = cosine(add(mul(ym, g.const(0.011, 13), 12), sine(mul(xm, g.const(0.007, 13), 12), 11), 10), 9)
    dens = add(g.const(0.5, 9), mul(mul(wa, wb, 8), g.const(0.5, 9), 8), 7)
    in_dens = g.saturate(mul(sub(dens, g.scalar("WaldSchwelle", 0.585, 8), 7), g.const(14.0, 7), 6), 6)
    in_h = mul(g.saturate(mul(sub(height_m, g.const(8.0, 9), 8), g.const(0.5, 8), 7), 7),
               g.saturate(mul(sub(g.const(75.0, 9), height_m, 8), g.const(0.5, 8), 7), 7), 6)
    forest = mul(mul(in_dens, in_h, 5), g.saturate(mul(sub(normal_z, g.const(0.8, 7), 6), g.const(8.0, 6), 5), 5), 5)
    MOSS = "/Game/Fab/Megascans/Surfaces/Nordic_Forest_Ground_Root_Moss_Coarse_xiekec0/Low/xiekec0_tier_3/Textures/T_xiekec0_1K_"
    m_uv = uv(plane, 330.0)
    moss = mul(rgb(tx(unreal.load_asset(MOSS + "B"), m_uv, 12), 11), g.color("WaldbodenFarbe", (0.5, 0.56, 0.66), 11), 10)
    moss_orm = tx(unreal.load_asset(MOSS + "ORM"), m_uv, 12, "maske")
    moss = mul(moss, r(moss_orm, 11), 9)
    moss_n = tx(unreal.load_asset(MOSS + "N"), m_uv, 12, "normal")
    ground = g.lerp(ground, moss, forest, 4)
    rock_n = g.lerp(rock_n, moss_n, forest, 6)
    # Schnee im Wald (Boris 05.12.2026): zwischen den Bäumen meist gut bedeckt, gegendweise dünner; direkt unter den Kronen
    # wenig, nach außen auslaufend wieder mehr. Schneehöhe plus Wellen auf 17 m und 90 m entscheiden, wo er liegen bleibt;
    # die Kronenmaske T_SZ_Baumschnee (BuildSturmzinnenLandschaft.baumschnee) nimmt unter den Fichten davon ab.
    patch_n = r(tx(fab["Schnee_Displacement"], uv(plane, 1700.0), 12, "maske"), 11)
    region_n = r(tx(fab["Schnee_Displacement"], uv(plane, 9000.0), 12, "maske"), 11)
    region = mul(sub(region_n, g.const(0.5, 11), 10), g.scalar("WaldSchneeWechsel", 0.7, 10), 9)
    crown_tex = g.node(unreal.MaterialExpressionTextureSample, 12, texture=import_paths("T_SZ_Baumschnee"),
                       sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
    crown_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    g.link(g.op(unreal.MaterialExpressionDivide, 13, sub(plane, g.node(unreal.MaterialExpressionConstant2Vector, 15, r=X0 * M, g=Y0 * M), 14),
                g.node(unreal.MaterialExpressionConstant2Vector, 14, r=NX * STEP * M, g=NY * STEP * M)), crown_tex, "UVs")
    shelter = mul(r(crown_tex, 11), g.scalar("KronenSchutz", 1.1, 11), 10)
    lying = add(add(mul(snow_h, g.const(0.6, 10), 9), mul(patch_n, g.const(0.8, 10), 9), 8), region, 8)
    patch = g.saturate(mul(sub(sub(lying, shelter, 7), g.scalar("WaldSchneeSchwelle", 0.42, 8), 7), g.const(4.0, 8), 7), 6)
    snow_amount = mul(snow_amount, g.lerp(g.const(1.0, 5), patch, forest, 4), 3)

    # Hinter den Abbruchkanten der Klippen liegt Fels statt einer glatten Schneehaube (Boris 05.12.2026); Schnee bleibt nur in
    # den Mulden des Felsreliefs. Maske T_SZ_Kantenfels aus Tools/Welt/sturmzinnen_klippen.py.
    edge_tex = g.node(unreal.MaterialExpressionTextureSample, 12, texture=import_paths("T_SZ_Kantenfels"),
                      sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
    edge_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    g.link(g.op(unreal.MaterialExpressionDivide, 13, sub(plane, g.node(unreal.MaterialExpressionConstant2Vector, 15, r=X0 * M, g=Y0 * M), 14),
                g.node(unreal.MaterialExpressionConstant2Vector, 14, r=NX * STEP * M, g=NY * STEP * M)), edge_tex, "UVs")
    kfels = mul(r(edge_tex, 11), g.scalar("Kantenfels", 1.0, 11), 10)
    ground = g.lerp(ground, rock, kfels, 4)
    rock_n = g.lerp(rock_n, tx(fab["Fels_Normal"], uv_top, 9, "normal"), kfels, 6)
    # wo der Fels frei liegt, entscheiden vor allem die großen Schneewellen (17 m, 90 m), das Felsrelief nur wenig: sonst
    # wiederholt sich das 6-m-Muster der Felstextur als Karomuster über die ganze Kuppe
    bare = add(add(mul(patch_n, g.const(0.8, 9), 8), mul(region_n, g.const(0.6, 9), 8), 7), mul(rock_h, g.const(0.25, 9), 8), 7)
    bare = g.saturate(mul(sub(bare, g.scalar("KantenSchnee", 0.78, 8), 7), g.const(3.0, 7), 6), 5)
    snow_amount = mul(snow_amount, sub(g.const(1.0, 5), mul(kfels, bare, 4), 4), 3)

    base = g.lerp(ground, snow, snow_amount, 3)
    # --- Wege: im Schnee festgetreten (grauer, glatter), sonst Kies
    path_uv = g.op(unreal.MaterialExpressionDivide, 11, sub(plane, g.node(unreal.MaterialExpressionConstant2Vector, 13, r=X0 * M, g=Y0 * M), 12),
                   g.node(unreal.MaterialExpressionConstant2Vector, 12, r=NX * STEP * M, g=NY * STEP * M))
    path_tex = g.node(unreal.MaterialExpressionTextureSample, 8, texture=paths,
                      sampler_source=unreal.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
    path_tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    g.link(path_uv, path_tex, "UVs")
    on_path = g.saturate(mul(sub(r(path_tex, 7), g.const(0.45, 7), 6), g.const(4.0, 6), 5), 4)
    gravel = mul(rgb(g.sample(tex["sand"], uv(plane, 300.0), 6), 5), g.color("WegFarbe", (0.42, 0.42, 0.44), 6), 5)
    trodden = g.lerp(gravel, mul(snow, g.color("SpurFarbe", (0.7, 0.74, 0.82), 5), 4), snow_amount, 3)
    base = g.lerp(base, trodden, on_path, 2)
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    flat_n = g.node(unreal.MaterialExpressionConstant3Vector, 4, constant=unreal.LinearColor(0, 0, 1, 1))
    snow_mix = g.node(unreal.MaterialExpressionNormalize, 4)
    g.link(add(snow_n, mul(snow_n_big, g.const(0.9, 5), 5), 4), snow_mix)
    snow_normal = g.lerp(flat_n, snow_mix, g.scalar("SchneeRelief", 0.9, 4), 3)
    out_n = g.lerp(rock_n, snow_normal, snow_amount, 2)
    out_n = g.lerp(out_n, flat_n, mul(on_path, g.const(0.6, 3), 2), 1)
    library.connect_material_property(out_n, "", unreal.MaterialProperty.MP_NORMAL)
    rough = g.lerp(g.const(0.88, 3), mul(snow_rough, g.const(0.9, 3), 2), snow_amount, 1)
    library.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


# ---------------------------------------------------------------- placing

def at(p, up=0.0):
    return unreal.Vector(p["x"] * M, p["y"] * M, (p["z"] + up) * M)


def spawn(cls, location, folder, label, yaw=0.0, streamed=True):
    actor = editor.spawn_actor_from_class(cls, location, unreal.Rotator(0.0, 0.0, yaw))
    actor.set_folder_path("{}/{}".format(FOLDER, folder))
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    if not streamed:
        actor.set_editor_property("is_spatially_loaded", False)
    counts[folder.split("/")[0]] = counts.get(folder.split("/")[0], 0) + 1
    return actor


def shape(mesh, material, p, size, folder, label, yaw=0.0, up=0.0, collision=True, pitch=0.0):
    """Grundform, Größe in Metern, steht auf dem Punkt"""
    actor = spawn(unreal.StaticMeshActor, unreal.Vector(p["x"] * M, p["y"] * M, (p["z"] + up + size[2] * 0.5) * M), folder, label, yaw)
    actor.set_actor_rotation(unreal.Rotator(0.0, pitch, yaw), False)
    actor.static_mesh_component.set_static_mesh(mesh)
    actor.static_mesh_component.set_material(0, material)
    actor.set_actor_scale3d(unreal.Vector(*size))
    if not collision:
        actor.static_mesh_component.set_collision_profile_name("NoCollision")
    return actor


def near(p, dx, dy, dz=0.0):
    return {"x": p["x"] + dx, "y": p["y"] + dy, "z": p["z"] + dz}


def pack_rocks():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = []
    for a in registry.get_assets_by_path("/Game/Rock_Collection_04", recursive=True):
        if str(a.asset_class_path.asset_name) == "StaticMesh" and "Rock" in str(a.asset_name):
            found.append(a.get_asset())
    return found[:8]


def camp(p, name, mat):
    folder = "Lager/" + name
    zone = spawn(unreal.VaelSafeZone, at(p), folder, "Sicherer Ort")
    zone.set_editor_property("radius", 1600.0)
    spawn(unreal.VaelFireLight, at(p, 1.0), folder, "Lagerfeuer-Licht")
    spawn(unreal.VaelFireSpot, at(p, 0.1), folder, "Lagerfeuer")
    shape(CYLINDER, mat["stone"], p, (1.6, 1.6, 0.4), folder, "Feuerstelle", up=-0.2, collision=False)
    for index in range(4):
        angle = index * 90.0 + rng.uniform(-20.0, 20.0) + 30.0
        d = rng.uniform(7.0, 10.0)
        shape(CONE, mat["tent"], near(p, math.cos(math.radians(angle)) * d, math.sin(math.radians(angle)) * d), (4.0, 4.0, 3.0),
              folder, "Zelt {}".format(index + 1), yaw=angle, up=-0.3)


def places(mat):
    o = D["orte"]
    # Akademie am Auge: Ruinen am Kraterrand, Seherturm, Vorhof und Damm baut BuildAkademieAussen (Tag VaelAkademie)
    eye = D["auge"]
    # Wetterwarte: Turm mit Blitzableiter
    p = o["Wetterwarte"]
    shape(CYLINDER, mat["stone"], p, (6.0, 6.0, 18.0), "Orte/Wetterwarte", "Turm", up=-0.5)
    shape(CYLINDER, mat["metal"], p, (0.3, 0.3, 10.0), "Orte/Wetterwarte", "Blitzableiter", up=17.5, collision=False)
    # Ordenswache: Vorposten des Ordens vor dem Auge (früher "Seherturm des Ordens")
    p = o["Ordenswache"]
    shape(CYLINDER, mat["order"], p, (5.0, 5.0, 16.0), "Orte/Ordenswache", "Wachturm", up=-0.5)
    shape(CONE, mat["order"], p, (6.0, 6.0, 5.0), "Orte/Ordenswache", "Spitze", up=15.5, collision=False)
    # Seherturm der alten Akademie auf dem Pupillenhügel (Boris 03.12.2026): außen in der offenen Welt, innen Etagen als
    # eigene Level (nach oben bis zum Relikt). Das Bauwerk setzt BuildAkademieAussen, hier nur der Eingangspunkt am Tor.
    p = o["Seherturm"]
    tr = eye["turm_radius"]
    lager = D["lager"]["Akademie am Auge"]
    richtung = math.atan2(lager["y"] - p["y"], lager["x"] - p["x"])
    tor = near(p, math.cos(richtung) * (tr + 1.0), math.sin(richtung) * (tr + 1.0))
    eingang = spawn(unreal.TargetPoint, unreal.Vector(tor["x"] * M, tor["y"] * M, (tor["z"] + 1.0) * M), "Orte/Seherturm", "Seherturm Eingang")
    eingang.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelSeherturmEingang")])
    # Archiv im Fels
    p = o["Archiv im Fels"]
    shape(CUBE, mat["stone"], p, (14.0, 10.0, 8.0), "Orte/Archiv", "Archiv", up=-0.5)
    # Zahnreihe: Felszähne an beiden Lippen des Maulspalts (Kopfform 03.12.2026), unten große, oben kleinere hängende
    maul = D["maul"]
    for i in range(10):
        y = maul[0]["y"] + 120 + i * 105 + rng.uniform(-20, 20)
        k = max(j for j in range(len(maul) - 1) if maul[j]["y"] <= y) if y < maul[-1]["y"] else len(maul) - 2
        a, b = maul[k], maul[k + 1]
        t = min(max((y - a["y"]) / (b["y"] - a["y"]), 0.0), 1.0)
        mx, hw = a["x"] + (b["x"] - a["x"]) * t, a["halbe_breite"] + (b["halbe_breite"] - a["halbe_breite"]) * t
        for seite, groesse, name in ((-1, (9, 16), "Zahn unten"), (1, (6, 11), "Zahn oben")):
            if seite > 0 and i % 2:
                continue
            q = {"x": mx + seite * (hw + 7 + rng.uniform(0, 6)), "y": y}
            q["z"] = ground_at(q["x"], q["y"])
            h = rng.uniform(*groesse)
            shape(CONE, mat["tooth"], q, (h * 0.45, h * 0.45, h), "Orte/Zahnreihe", "{} {}".format(name, i + 1), yaw=rng.uniform(0, 360), up=-1.5,
                  pitch=seite * -rng.uniform(5, 15))
    # Blitzfeld: dunkle Glassäulen (Blitzglas)
    p = o["Blitzfeld"]
    for i in range(12):
        q = near(p, rng.uniform(-30, 30), rng.uniform(-30, 30))
        q["z"] = ground_at(q["x"], q["y"])
        shape(CYLINDER, mat["glass"], q, (0.8, 0.8, rng.uniform(1.5, 4.0)), "Orte/Blitzfeld", "Blitzglas {}".format(i + 1), up=-0.3, pitch=rng.uniform(-15, 15))
    # Sturmglocken (Pflanze, Platzhalter)
    p = o["Sturmglocken"]
    for i in range(7):
        q = near(p, rng.uniform(-25, 25), rng.uniform(-25, 25))
        q["z"] = ground_at(q["x"], q["y"])
        shape(CONE, mat["bell"], q, (1.0, 1.0, 1.4), "Orte/Sturmglocken", "Sturmglocke {}".format(i + 1), up=0.6, pitch=180.0, collision=False)
    # Frostspat-Bruch
    p = o["Frostspat-Bruch"]
    for i in range(8):
        q = near(p, rng.uniform(-25, 25), rng.uniform(-25, 25))
        q["z"] = ground_at(q["x"], q["y"])
        shape(CUBE, mat["ice"], q, (rng.uniform(1.5, 3.5), rng.uniform(1.5, 3.5), rng.uniform(2, 5)), "Orte/Frostspat", "Frostspat {}".format(i + 1),
              yaw=rng.uniform(0, 360), up=-0.5, pitch=rng.uniform(-20, 20))
    # Doppeluhu-Horste: Nester auf Felsen
    p = o["Doppeluhu-Horste"]
    for i in range(4):
        q = near(p, rng.uniform(-40, 40), rng.uniform(-40, 40))
        q["z"] = ground_at(q["x"], q["y"])
        shape(CYLINDER, mat["stone"], q, (4.0, 4.0, 6.0), "Orte/Horste", "Horstfels {}".format(i + 1), up=-0.5)
        shape(CYLINDER, mat["nest"], q, (3.0, 3.0, 0.8), "Orte/Horste", "Horst {}".format(i + 1), up=5.5, collision=False)
    # Gipfel: Steinkreis der Bossarena
    p = o["Gipfel"]
    for i in range(12):
        a = math.radians(i * 30)
        q = near(p, math.cos(a) * 27, math.sin(a) * 27)
        q["z"] = ground_at(q["x"], q["y"])
        shape(CUBE, mat["stone"], q, (2.0, 1.5, rng.uniform(3, 5)), "Orte/Gipfel", "Stein {}".format(i + 1), yaw=math.degrees(a), up=-0.5)
    # Nid-Quelle (Tränenkanal), versiegelt: nur ein Platzhalter
    shape(CYLINDER, mat["nid"], D["nid_quelle"], (5.0, 5.0, 0.6), "Orte/Traenenkanal", "Nid-Quelle (versiegelt)", up=-0.2, collision=False)
    # Weg zum Nackenstieg: Wegweiser
    shape(CUBE, mat["wood"], o["Zum Nackenstieg"], (0.3, 0.3, 3.0), "Orte/Nackenstieg", "Wegweiser zum Eisenschlund")


heights = None


def ground_at(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def bridge(mat):
    """Seilbrücke über die Lücke, von der Schwanzspitze (Wurzelforst) zum Kiefer"""
    import array
    wf = json.load(open(os.path.join(DATA, "WF_Welt.json"), encoding="utf-8"))
    raw = array.array("H")
    raw.frombytes(open(os.path.join(DATA, "WF_Welt_Hoehen.r16"), "rb").read())
    wnx = wf["punkte"][0]

    def wf_ground(x, y):
        ix = int(round((x * M - wf["ursprung_cm"][0]) / wf["schritt_cm"]))
        iy = int(round((y * M - wf["ursprung_cm"][1]) / wf["schritt_cm"]))
        return (raw[iy * wnx + ix] - 32768) / 128.0
    a, b = D["bruecke"]["von"], D["bruecke"]["nach"]
    a = {"x": a["x"], "y": a["y"], "z": wf_ground(a["x"], a["y"]) + 0.3}
    b = {"x": b["x"], "y": b["y"], "z": wf_ground(b["x"], b["y"]) + 0.3}
    length = math.hypot(b["x"] - a["x"], b["y"] - a["y"])
    yaw = math.degrees(math.atan2(b["y"] - a["y"], b["x"] - a["x"]))
    pitch = math.degrees(math.atan2(b["z"] - a["z"], length))
    mid = {"x": (a["x"] + b["x"]) * 0.5, "y": (a["y"] + b["y"]) * 0.5, "z": (a["z"] + b["z"]) * 0.5}
    deck = shape(CUBE, mat["wood"], mid, (length + 4.0, 3.0, 0.3), "Lücke/Seilbrücke", "Brückensteg", yaw=yaw, up=-0.15, pitch=pitch)
    for side in (-1.6, 1.6):
        rope = shape(CYLINDER, mat["rope"], mid, (0.12, 0.12, length + 4.0), "Lücke/Seilbrücke", "Seil", yaw=yaw, up=1.0, collision=False)
        rope.set_actor_rotation(unreal.Rotator(0.0, 90.0 - pitch, yaw), False)
        off = unreal.Vector(-math.sin(math.radians(yaw)) * side * M, math.cos(math.radians(yaw)) * side * M, 0.0)
        rope.set_actor_location(rope.get_actor_location() + off, False, False)
        for end in (a, b):
            post = near(end, -math.sin(math.radians(yaw)) * side, math.cos(math.radians(yaw)) * side, -0.3)
            shape(CYLINDER, mat["wood"], post, (0.4, 0.4, 2.0), "Lücke/Seilbrücke", "Pfosten", up=-0.5)
    # Der Steg ist begehbar, aber nicht der Rand: links und rechts unsichtbare Geländer
    for side in (-1.7, 1.7):
        rail = shape(CUBE, mat["wood"], mid, (length + 4.0, 0.2, 1.5), "Lücke/Seilbrücke", "Geländer (unsichtbar)", yaw=yaw, up=0.0, pitch=pitch)
        off = unreal.Vector(-math.sin(math.radians(yaw)) * side * M, math.cos(math.radians(yaw)) * side * M, 0.0)
        rail.set_actor_location(rail.get_actor_location() + off, False, False)
        rail.static_mesh_component.set_editor_property("visible", False)
        rail.set_actor_hidden_in_game(True)
    log("Seilbrücke {:.0f} m lang, {:.1f} m -> {:.1f} m".format(length, a["z"], b["z"]))
    return deck


HOLZ = "/Game/Megascans/3D_Assets"


def holz_schnee_material():
    """Holz mit Schnee auf allem, was nach oben zeigt (Hängebrücke, 05.12.2026); Instanzen je Megascans-Holz"""
    path = ASSETS + "/M_SZ_HolzSchnee"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mat = tools.create_asset("M_SZ_HolzSchnee", ASSETS, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    S = unreal.MaterialSamplerType

    def node(cls, x, y, **props):
        e = library.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def op(cls, x, y, a, b, oa="", ob=""):
        e = node(cls, x, y)
        library.connect_material_expressions(a, oa, e, "A")
        library.connect_material_expressions(b, ob, e, "B")
        return e

    def const(v, x, y):
        return node(unreal.MaterialExpressionConstant, x, y, r=v)

    def scalar(n, v, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=n, default_value=v)

    def sat(a, x, y):
        e = node(unreal.MaterialExpressionSaturate, x, y)
        library.connect_material_expressions(a, "", e, "")
        return e
    farbe = node(unreal.MaterialExpressionTextureSampleParameter2D, -1400, 0, parameter_name="Farbe",
                 texture=unreal.load_asset(HOLZ + "/WoodenPlank/T_WoodenPlank_A"), sampler_type=S.SAMPLERTYPE_COLOR)
    normal = node(unreal.MaterialExpressionTextureSampleParameter2D, -1400, 300, parameter_name="Normal",
                  texture=unreal.load_asset(HOLZ + "/WoodenPlank/T_WoodenPlank_N"), sampler_type=S.SAMPLERTYPE_NORMAL)
    ton = node(unreal.MaterialExpressionVectorParameter, -1400, -250, parameter_name="Ton", default_value=unreal.LinearColor(0.8, 0.82, 0.86, 1))
    holz = op(unreal.MaterialExpressionMultiply, -1100, 0, farbe, ton, "RGB", "")
    pos = node(unreal.MaterialExpressionWorldPosition, -2000, 1000)
    xy = node(unreal.MaterialExpressionComponentMask, -1800, 1000, r=True, g=True, b=False, a=False)
    library.connect_material_expressions(pos, "", xy, "")
    s_h = node(unreal.MaterialExpressionTextureSample, -1400, 1000, texture=unreal.load_asset("/Game/Vael/Welt/Bodendetail/Sturmzinnen/T_SZ_Schnee_Displacement"),
               sampler_type=S.SAMPLERTYPE_MASKS, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    library.connect_material_expressions(op(unreal.MaterialExpressionDivide, -1600, 1000, xy, const(160.0, -1800, 1150)), "", s_h, "UVs")
    vn = node(unreal.MaterialExpressionVertexNormalWS, -1800, 1300)
    nz = node(unreal.MaterialExpressionComponentMask, -1600, 1300, r=False, g=False, b=True, a=False)
    library.connect_material_expressions(vn, "", nz, "")
    want = op(unreal.MaterialExpressionSubtract, -1300, 1300, nz, scalar("SchneeHang", 0.55, -1500, 1450))
    rand = op(unreal.MaterialExpressionAdd, -1100, 1200, op(unreal.MaterialExpressionMultiply, -1200, 1300, want, const(3.0, -1300, 1450)),
              op(unreal.MaterialExpressionSubtract, -1200, 1100, s_h, const(0.55, -1300, 1150), "R", ""))
    amount = op(unreal.MaterialExpressionMultiply, -800, 1200, sat(op(unreal.MaterialExpressionMultiply, -950, 1200, rand, const(4.0, -1050, 1350)), -900, 1200),
                scalar("Schnee", 0.8, -900, 1400))
    schnee = node(unreal.MaterialExpressionConstant3Vector, -800, 900, constant=unreal.LinearColor(0.86, 0.89, 0.95, 1))
    lerp = node(unreal.MaterialExpressionLinearInterpolate, -400, 0)
    library.connect_material_expressions(holz, "", lerp, "A")
    library.connect_material_expressions(schnee, "", lerp, "B")
    library.connect_material_expressions(amount, "", lerp, "Alpha")
    library.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rl = node(unreal.MaterialExpressionLinearInterpolate, -400, 600)                # Altholz matt (die Megascans-Rauheit
    library.connect_material_expressions(const(0.86, -600, 600), "", rl, "A")       # liegt mal als Farbe, mal als Maske vor)
    library.connect_material_expressions(const(0.7, -600, 700), "", rl, "B")
    library.connect_material_expressions(amount, "", rl, "Alpha")
    library.connect_material_property(rl, "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.recompile_material(mat)
    assets.save_loaded_asset(mat, False)

    def mi(name, ordner, a, n, ton_c, schnee_v):
        p = ASSETS + "/" + name
        inst = unreal.load_asset(p) if assets.does_asset_exist(p) else tools.create_asset(name, ASSETS, unreal.MaterialInstanceConstant,
                                                                                          unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(inst, mat)
        for param, t in (("Farbe", a), ("Normal", n)):
            library.set_material_instance_texture_parameter_value(inst, param, unreal.load_asset("{}/{}/{}".format(HOLZ, ordner, t)))
        library.set_material_instance_vector_parameter_value(inst, "Ton", unreal.LinearColor(*ton_c))
        library.set_material_instance_scalar_parameter_value(inst, "Schnee", schnee_v)
        assets.save_loaded_asset(inst, False)
        return inst
    return {"brett": mi("MI_SZ_Bruecke_Brett", "OldWoodenBoards", "T_OldWoodenBoards_A", "T_OldWoodenBoards_N",
                        (0.95, 0.95, 0.98, 1), 0.85),
            "balken": mi("MI_SZ_Bruecke_Balken", "WornWoodenBeamA", "T_WornWoodenBeamA_A", "T_WornWoodenBeamA_N",
                         (0.9, 0.9, 0.95, 1), 0.7),
            "pfosten": mi("MI_SZ_Bruecke_Pfosten", "WoodenPost", "T_WoodenPost_A", "T_WoodenPost_N", (0.95, 0.95, 0.98, 1), 0.8),
            # Hanfseil: die Faser des alten Pfahls, heller und gelblicher getönt
            "seil": mi("MI_SZ_Bruecke_Seil", "OldWoodenPole", "T_OldWoodenPole_A", "T_OldWoodenPole_N", (1.5, 1.25, 0.85, 1), 0.35)}


def suspension_bridge(mat):
    """Hängebrücke über die Meerenge zum Osthorn (04.12.2026; Boris 05.12.2026: richtig gebaut): Bohlen aus gescanntem Altholz
    quer auf zwei Längsbalken, getragen von zwei Tragseilen, darüber zwei Handlaufseile mit Hängeseilen alle 1,5 m, an jedem
    Kopf zwei dicke Ankerpfosten mit Rückhalteseilen zu Pflöcken im Fels. Schnee liegt auf allem, was nach oben zeigt.
    Alles steht in einer Instanzen-Zelle (ein Actor); begehbar sind die Bohlen, an den Rändern halten unsichtbare Geländer."""
    hb = D.get("haengebruecke")
    if not hb:
        return 0
    br = random.Random(424)
    m = holz_schnee_material()
    a, b = dict(hb["von"]), dict(hb["nach"])
    a["z"] += 0.3
    b["z"] += 0.3
    length = math.hypot(b["x"] - a["x"], b["y"] - a["y"])
    yaw = math.degrees(math.atan2(b["y"] - a["y"], b["x"] - a["x"]))
    fx, fy = (b["x"] - a["x"]) / length, (b["y"] - a["y"]) / length
    sx, sy = -fy, fx
    sag = length * 0.035
    BREIT = 1.25                                                            # halbe Breite des Stegs, m

    def point(t, up=0.0, side=0.0, back=0.0):
        z = a["z"] + (b["z"] - a["z"]) * t - sag * 4.0 * t * (1.0 - t) + up
        return unreal.Vector((a["x"] + fx * (length * t + back) + sx * side) * M, (a["y"] + fy * (length * t + back) + sy * side) * M, z * M)

    batches = {}

    def put(key, mesh, mi, loc, rot, scale, collision=True):
        e = batches.setdefault(key, (unreal.load_asset(mesh), mi, collision, []))
        e[3].append(unreal.Transform(loc, rot, unreal.Vector(*scale)))

    def strang(key, p0, p1, dicke, mi=None, collision=False):
        """Seil oder Balken von p0 nach p1 (Zylinder bzw. Balken, lokale Z-Achse entlang)"""
        d = p1 - p0
        n = d.length()
        rot = unreal.MathLibrary.make_rot_from_z(d / n)
        mid = (p0 + p1) * 0.5
        if key == "seil":
            put(key, "/Engine/BasicShapes/Cylinder.Cylinder", m["seil"], mid, rot, (dicke, dicke, n / 100.0), collision)
        else:
            put(key, HOLZ + "/WornWoodenBeamA/SM_WornWoodenBeamA_0{}".format(br.randint(0, 1)), m["balken"], mid,
                unreal.MathLibrary.make_rot_from_zx(d / n, unreal.Vector(0, 0, 1)), (dicke, dicke, n / 256.0), collision)
    # Bohlen: 26 cm breit, 8 cm Fuge, quer zum Steg, jede ein wenig anders
    steps = int(length / 0.34)
    for i in range(steps):
        t = (i + 0.5) / steps
        if br.random() < 0.02:                                              # hier fehlt eine Bohle
            continue
        loc = point(t, up=br.uniform(-0.02, 0.02), side=br.uniform(-0.06, 0.06))
        t0, t1 = point(max(0.0, t - 0.01)), point(min(1.0, t + 0.01))
        along = (t1 - t0)
        along = along / along.length()
        rot = unreal.MathLibrary.make_rot_from_xz(along, unreal.Vector(sx, sy, 0.0))
        rot = unreal.Rotator(rot.roll + br.uniform(-1.5, 1.5), rot.pitch, rot.yaw + br.uniform(-2.5, 2.5))
        put("brett", HOLZ + "/OldWoodenBoards/SM_WoodenPlank_01", m["brett"], loc, rot, (1.6, 1.4, 1.38))
    # Längsbalken unter den Bohlen und Tragseile unter den Balken, in Stücken entlang der Kurve
    n = max(12, int(length / 2.4))
    for i in range(n):
        for side in (-BREIT + 0.25, BREIT - 0.25):
            strang("balken", point(i / n, -0.13, side), point((i + 1) / n, -0.13, side), 0.75, collision=False)
        for side in (-BREIT - 0.05, BREIT + 0.05):
            strang("seil", point(i / n, -0.2, side), point((i + 1) / n, -0.2, side), 0.055)
            strang("seil", point(i / n, 1.1, side), point((i + 1) / n, 1.1, side), 0.05)              # Handlauf
            strang("seil", point(i / n, 0.55, side), point((i + 1) / n, 0.55, side), 0.025)           # Mittelseil
    # Hängeseile alle 1,5 m vom Handlauf zum Tragseil
    for i in range(int(length / 1.5) + 1):
        t = i / int(length / 1.5)
        for side in (-BREIT - 0.05, BREIT + 0.05):
            strang("seil", point(t, 1.1, side), point(t, -0.2, side), 0.025)
    # Köpfe: Ankerpfosten (dick, leicht nach außen geneigt), Seile vom Pfosten zur Brücke, Rückhalteseile zu Pflöcken
    for end, richtung in ((0.0, -1.0), (1.0, 1.0)):
        for side in (-BREIT - 0.35, BREIT + 0.35):
            fuss = point(end, -1.0, side, back=richtung * 0.8)
            kopf = point(end, 1.45, side * 1.05, back=richtung * 1.0)
            d = kopf - fuss
            put("pfosten", HOLZ + "/WoodenPost/SM_WoodenPost", m["pfosten"], fuss, unreal.MathLibrary.make_rot_from_z(d / d.length()),
                (1.9, 1.9, d.length() / 150.0 + 0.02))
            strang("seil", kopf - unreal.Vector(0, 0, 25), point(end, 1.1, side - 0.3 * (1 if side > 0 else -1)), 0.05)
            strang("seil", kopf - unreal.Vector(0, 0, 50), point(end, -0.2, side - 0.3 * (1 if side > 0 else -1)), 0.055)
            pflock = point(end, 0.0, side * 1.4, back=richtung * 5.5)
            gz = ground_at(pflock.x / M, pflock.y / M)
            pflock = unreal.Vector(pflock.x, pflock.y, gz * M)
            put("pfosten", HOLZ + "/WoodenPost/SM_WoodenPost", m["pfosten"], pflock - unreal.Vector(0, 0, 60),
                unreal.Rotator(br.uniform(-8, 8), br.uniform(-8, 8), br.uniform(0, 360)), (1.1, 1.1, 0.75))
            strang("seil", kopf - unreal.Vector(0, 0, 10), pflock + unreal.Vector(0, 0, 40), 0.045)
            strang("seil", kopf - unreal.Vector(0, 0, 40), pflock + unreal.Vector(0, 0, 25), 0.045)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    out = []
    for key, (mesh, mi, collision, transforms) in batches.items():
        e = unreal.VaelInstanceBatch()
        e.set_editor_property("mesh", mesh)
        e.set_editor_property("transforms", transforms)
        e.set_editor_property("collision", collision)
        e.set_editor_property("materials", [mi] * len(mesh.get_editor_property("static_materials")))
        out.append(e)
    mid = point(0.5)
    unreal.VaelWorldBuilder.spawn_instance_cell(world, unreal.Vector(mid.x, mid.y, 0.0), out, unreal.Name(TAG), FOLDER + "/Hörner/Hängebrücke",
                                                "Hängebrücke")
    # Der Steg ist begehbar, aber nicht der Rand: links und rechts unsichtbare Geländer, je Segment
    for i in range(n):
        p0, p1 = point(i / n), point((i + 1) / n)
        seg = (p1 - p0).length() / M
        pitch = math.degrees(math.atan2(p1.z - p0.z, length / n * M))
        for side in (-BREIT - 0.15, BREIT + 0.15):
            q = point((i + 0.5) / n, 0.0, side)
            rail = shape(CUBE, mat["wood"], {"x": q.x / M, "y": q.y / M, "z": q.z / M}, (seg, 0.2, 1.6), "Hörner/Hängebrücke",
                         "Geländer (unsichtbar)", yaw=yaw, up=0.0, pitch=pitch)
            rail.static_mesh_component.set_editor_property("visible", False)
            rail.set_actor_hidden_in_game(True)
    log("Hängebrücke {:.0f} m lang, {} Bohlen, {:.1f} m -> {:.1f} m".format(length, len(batches["brett"][3]), a["z"], b["z"]))
    return len(batches["brett"][3])


def pass_fog():
    """Nebelbänke in den Pässen und Senken (LocalFogVolume), dicht am Boden"""
    spots = [(3820, 3960, 90), (3760, 4080, 70), (3700, 4230, 70), (3420, 5700, 90), (3200, 5800, 80), (3020, 5830, 70),
             (3480, 4480, 60), (4380, 5650, 70)]
    count = 0
    for x, y, r in spots:
        z = ground_at(x, y)
        fog = spawn(unreal.LocalFogVolume, unreal.Vector(x * M, y * M, (z + 4.0) * M), "Wetter/Nebel", "Nebelbank {}".format(count + 1))
        fog.set_actor_scale3d(unreal.Vector(r / 5.0, r / 5.0, 0.6))
        comp = fog.get_component_by_class(unreal.LocalFogVolumeComponent)
        if comp is not None:
            comp.set_editor_property("radial_fog_extinction", 0.6)
            comp.set_editor_property("height_fog_extinction", 1.2)
            comp.set_editor_property("height_fog_falloff", 1200.0)
            comp.set_editor_property("fog_albedo", unreal.LinearColor(0.75, 0.8, 0.88, 1.0))
        count += 1
    return count


def cold_grading():
    """Eigene Farbstimmung der Sturmzinnen: kühler und etwas entsättigt, damit Schnee weiß statt beige wirkt (Nachtziel B4)"""
    cx, cy = (X0 + NORTH) * 0.5, (Y0 + EAST) * 0.5
    post = spawn(unreal.PostProcessVolume, unreal.Vector(cx * M, cy * M, 100.0 * M), "Wetter", "Farbstimmung Sturmzinnen", streamed=False)
    post.set_actor_scale3d(unreal.Vector((NORTH - X0) * M / 200.0, (EAST - Y0) * M / 200.0, 800.0 * M / 200.0))
    post.set_editor_property("blend_radius", 6000.0)
    post.set_editor_property("priority", 1.0)
    settings = post.get_editor_property("settings")
    for key, value in (("white_temp", 5300.0), ("color_saturation", unreal.Vector4(0.82, 0.82, 0.82, 1.0)),
                       ("color_gain", unreal.Vector4(0.96, 1.0, 1.06, 1.0))):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    post.set_editor_property("settings", settings)


def lightning_targets():
    """Blitzziele (Tag VaelBlitzziel) auf den Gipfeln und Spitzen: höchster Punkt je 80-m-Feld über 70 m, der höher als
    seine Nachbarfelder ist. Im Gewitter schlagen dort sichtbare Blitze ein (AVaelRegion::TickPeakLightning)."""
    cell = 40                                            # Punkte (je 2 m) = 80 m
    best = {}
    for j in range(0, NY, 2):
        for i in range(0, NX, 2):
            z = (heights[j * NX + i] - 32768) / 128.0
            k = (i // cell, j // cell)
            if z > best.get(k, (-1e9,))[0]:
                best[k] = (z, i, j)
    count = 0
    for (ci, cj), (z, i, j) in best.items():
        if z < 70.0:
            continue
        if any(best.get((ci + di, cj + dj), (-1e9,))[0] > z for di in (-1, 0, 1) for dj in (-1, 0, 1) if di or dj):
            continue
        x, y = X0 + i * STEP, Y0 + j * STEP
        point = spawn(unreal.TargetPoint, unreal.Vector(x * M, y * M, (z + 2.0) * M), "Wetter/Blitzziele", "Blitzziel {}".format(count + 1))
        point.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelBlitzziel")])
        count += 1
    return count


def walls():
    n = 0
    for line in D["kueste"]:
        for a, b in zip(line, line[1:]):
            length = math.hypot(b["x"] - a["x"], b["y"] - a["y"])
            yaw = math.degrees(math.atan2(b["y"] - a["y"], b["x"] - a["x"]))
            z = min(a["z"], b["z"]) - 4.0
            wall = spawn(unreal.StaticMeshActor, unreal.Vector((a["x"] + b["x"]) * 50.0, (a["y"] + b["y"]) * 50.0, (z + 9.0) * M),
                         "Grenzen/Kueste", "Kuestenwand", yaw)
            wall.static_mesh_component.set_static_mesh(CUBE)
            wall.static_mesh_component.set_editor_property("visible", False)
            wall.set_actor_hidden_in_game(True)
            wall.set_actor_scale3d(unreal.Vector(length + 2.0, 3.0, 18.0))
            n += 1
    return n


def main():
    global heights
    import array
    heights = array.array("H")
    heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())

    assets.make_directory(ASSETS)
    ground = ground_material()
    if os.environ.get("VAEL_NUR_BODEN"):          # nur das Bodenmaterial neu bauen, die Karte bleibt wie sie ist
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        log("nur Boden: M_SZ_Boden neu")
        return
    mat = {
        "stone": shape_material("MI_Blockout_Stone", "5a554f"), "tent": shape_material("MI_Blockout_Tent", "6b5a44"),
        "order": shape_material("MI_Blockout_Order", "4d4651"), "academy": shape_material("MI_Blockout_Akademie", "8a8f9a"),
        "roof": shape_material("MI_Blockout_Dach_Blau", "3d5a7a"), "metal": shape_material("MI_Blockout_Metall", "9aa0a6"),
        "tooth": shape_material("MI_Blockout_Zahn", "d8d0bf"), "glass": shape_material("MI_Blockout_Blitzglas", "1d2433"),
        "bell": shape_material("MI_Blockout_Sturmglocke", "7aa3c8"), "ice": shape_material("MI_Blockout_Frostspat", "bfe3ff"),
        "nest": shape_material("MI_Blockout_Horst", "5a4630"), "nid": shape_material("MI_Blockout_Nid", "a24dff"),
        "wood": shape_material("MI_Blockout_Holz", "6a4e33"), "rope": shape_material("MI_Blockout_Seil", "b59a6a"),
        "water": shape_material("MI_Blockout_Water", "2c4a5c"),
    }

    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if os.environ.get("VAEL_NUR_BRUECKE"):        # nur die Hängebrücke zum Osthorn neu bauen
        try:
            descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
            unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
        except Exception as error:  # noqa: BLE001
            log("konnte nicht alle Actors laden: {}".format(error))
        content = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Content")
        old_files = []
        for actor in editor.get_all_level_actors():
            if str(actor.get_folder_path()).startswith(FOLDER + "/Hörner/Hängebrücke"):
                package = actor.get_outermost().get_name()
                if package.startswith("/Game/__ExternalActors__/"):
                    old_files.append(os.path.join(content, package[len("/Game/"):] + ".uasset"))
                editor.destroy_actor(actor)
        log("Hängebrücke: {} alte Actors entfernt".format(len(old_files)))
        suspension_bridge(mat)
        unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        left = [f for f in old_files if os.path.exists(f)]
        for f in left:
            os.remove(f)
        log("Hängebrücke: {} verwaiste Actor-Dateien gelöscht, gesetzt {}".format(len(left), counts))
        return
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))
    level_actors = editor.get_all_level_actors()
    old = [a for a in level_actors if unreal.Name(TAG) in a.get_editor_property("tags")
           or (isinstance(a, unreal.LandscapeProxy) and a.get_actor_location().y >= Y0 * M - 10.0)]
    for actor in old:
        editor.destroy_actor(actor)
    log("{} Actors des letzten Laufs entfernt".format(len(old)))

    land = unreal.VaelWorldBuilder.create_landscape_from_raw(world, os.path.join(DATA, "SZ_Hoehen.r16"), NX, NY,
                                                             unreal.Vector(X0 * M, Y0 * M, 0.0), unreal.Vector(STEP * M, STEP * M, 100.0), ground, 2)
    if land is None:
        log("die Landschaft konnte nicht angelegt werden")
        return
    land.set_actor_label("Sturmzinnen Gelaende")
    land.set_folder_path(FOLDER)
    land.set_editor_property("tags", [unreal.Name(TAG)])

    # Kratersee im Auge
    # echtes Wasser (BuildGrabenwasser.py), sonst das alte
    sea_mat = unreal.load_asset("/Game/Vael/Welt/Akademie/Materialien/M_GA_Grabenwasser") or unreal.load_asset("/Game/VFX/Water/Materials/MI_Water_Meer") or mat["water"]
    eye = D["auge"]
    lake = shape(PLANE, sea_mat, {"x": eye["x"], "y": eye["y"], "z": eye["spiegel"]}, (2.0 * eye["radius"] + 30.0, 2.0 * eye["radius"] + 30.0, 1.0),
                 "Orte/Auge", "Kratersee", collision=False)
    lake.set_actor_location(unreal.Vector(eye["x"] * M, eye["y"] * M, eye["spiegel"] * M), False, False)
    lake.static_mesh_component.set_editor_property("cast_shadow", False)
    lake.set_actor_label("Graben")
    (ax, ay), (bx, by) = eye["rinne"]
    laenge = math.hypot(bx - ax, by - ay)
    rinne = shape(PLANE, sea_mat, {"x": (ax + bx) / 2, "y": (ay + by) / 2, "z": eye["spiegel"] - 0.5}, (laenge + 6.0, 9.0, 1.0),
                  "Orte/Auge", "Tränenrinne", yaw=math.degrees(math.atan2(by - ay, bx - ax)), collision=False)
    rinne.set_actor_location(unreal.Vector((ax + bx) * 50.0, (ay + by) * 50.0, (eye["spiegel"] - 0.5) * M), False, False)
    rinne.static_mesh_component.set_editor_property("cast_shadow", False)
    area = spawn(unreal.VaelGroundArea, unreal.Vector(eye["x"] * M, eye["y"] * M, eye["spiegel"] * M), "Quellen/Wasser", "Graben (Wasser)")
    area.set_editor_property("element", unreal.VaelElement.WATER)
    area.set_editor_property("radius", eye["radius"] * M)
    area.set_editor_property("extinguishable", False)
    disc = area.get_component_by_class(unreal.StaticMeshComponent)   # das Wasser ist die Ebene "Graben", keine Platzhalterscheibe
    if disc is not None:
        disc.set_editor_property("visible", False)

    for name, p in D["lager"].items():
        camp(p, name, mat)
    places(mat)
    bridge(mat)
    suspension_bridge(mat)

    # Elementquellen: Wasser an der Küste, Fels für Erde (Feuer an den Lagern, Luft bringt das Wetter)
    for i, p in enumerate(D["quellen"]["Wasser"][:2]):
        spring = spawn(unreal.VaelGroundArea, at(p, 0.1), "Quellen/Wasser", "Brandungsbecken {}".format(i + 1))
        spring.set_editor_property("element", unreal.VaelElement.WATER)
        spring.set_editor_property("radius", 400.0)
        spring.set_editor_property("extinguishable", False)
    rocks = pack_rocks()
    for i, p in enumerate(D["quellen"]["Erde"]):
        for k in range(3):
            if not rocks:
                break
            q = near(p, rng.uniform(-6, 6), rng.uniform(-6, 6))
            q["z"] = ground_at(q["x"], q["y"])
            rock = spawn(unreal.StaticMeshActor, at(q, -0.4), "Quellen/Erde", "Fels {}-{}".format(i + 1, k + 1), yaw=rng.uniform(0, 360))
            rock.static_mesh_component.set_static_mesh(rng.choice(rocks))
            s = rng.uniform(1.4, 2.4)
            rock.set_actor_scale3d(unreal.Vector(s, s, s))

    # Wetter nach Gebieten (Boris 04.12.2026): Winter und Schneesturm oft, aber nicht immer; auch Gewitter mit Blitzen und
    # klare Tage und Nächte mit Polarlicht. Die Sturmzinnen selbst (Täler, Lager) sind oft klar; die Hörner meist Schnee und
    # Schneesturm; Auge und Akademie öfter Gewitter; die Pässe Wind und Nebel. Verderbnis schiebt alles zum Harten.
    W = unreal.VaelWeather

    def region_actor(label, name, box, weights_pure, weights_corrupted, start, priority=0, parent=None, aurora=True, peaks=True):
        (s0, n0), (w0, e0) = box
        actor = spawn(unreal.VaelRegion, unreal.Vector((s0 + n0) * 50.0, (w0 + e0) * 50.0, 0.0), "Spiel", label, streamed=False)
        actor.set_editor_property("region_name", unreal.Text(name))
        actor.set_editor_property("start_weather", start)
        actor.set_editor_property("available_weathers", list(weights_pure.keys()))
        actor.set_editor_property("weather_weights_pure", weights_pure)
        actor.set_editor_property("weather_weights_corrupted", weights_corrupted)
        actor.set_editor_property("nordlicht", aurora)
        actor.set_editor_property("blitze_in_spitzen", peaks)
        if priority:
            actor.set_editor_property("priority", priority)
        if parent is not None:
            actor.set_editor_property("corruption_from", parent)
        actor.set_editor_property("snow_line_collection", snow_collection())
        actor.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector((n0 - s0) * 50.0, (e0 - w0) * 50.0, 200000.0))
        return actor

    region = region_actor("Region Sturmzinnen", "Sturmzinnen", ((X0, NORTH), (Y0, EAST)),
                          {W.CLEAR: 3.0, W.WIND: 1.5, W.RAIN: 0.4, W.SNOW: 1.6, W.STORM: 0.9, W.BLIZZARD: 0.3},
                          {W.CLEAR: 0.3, W.WIND: 0.7, W.RAIN: 0.5, W.SNOW: 1.6, W.STORM: 2.2, W.BLIZZARD: 2.6}, W.CLEAR)
    hs, hn, hw, he = 4150.0, NORTH, 5100.0, EAST         # Nordhorn und Osthorn: meist Schnee und Schneesturm, sehr kalt
    region_actor("Region Hoerner", "Hörner", ((hs, hn), (hw, he)),
                 {W.CLEAR: 1.0, W.WIND: 0.8, W.SNOW: 2.6, W.STORM: 0.3, W.BLIZZARD: 1.4},
                 {W.CLEAR: 0.1, W.WIND: 0.3, W.SNOW: 1.4, W.STORM: 0.6, W.BLIZZARD: 4.0}, W.SNOW, priority=1, parent=region)
    ax, ay = D["auge"]["x"], D["auge"]["y"]                # Auge und Akademie: das Gewitter sammelt sich über dem Turm
    region_actor("Region Auge", "Das Auge", ((ax - 230.0, ax + 230.0), (ay - 230.0, ay + 230.0)),
                 {W.CLEAR: 1.6, W.WIND: 0.8, W.RAIN: 0.6, W.SNOW: 0.8, W.STORM: 2.2, W.BLIZZARD: 0.2},
                 {W.CLEAR: 0.2, W.WIND: 0.4, W.RAIN: 0.6, W.SNOW: 0.8, W.STORM: 3.6, W.BLIZZARD: 1.2}, W.STORM, priority=2, parent=region)
    for label, name, box in (("Region Lueckenpass", "Lückenpass", ((3640.0, 4020.0), (Y0, 4150.0))),
                             ("Region Nackenpass", "Nackenpass", ((X0, 3700.0), (5450.0, EAST)))):
        region_actor(label, name, box,                    # Pässe: Wind und Nebel
                     {W.CLEAR: 1.0, W.WIND: 3.0, W.SNOW: 1.0, W.STORM: 0.6, W.BLIZZARD: 0.3},
                     {W.CLEAR: 0.2, W.WIND: 2.4, W.SNOW: 1.2, W.STORM: 1.4, W.BLIZZARD: 2.0}, W.WIND, priority=1, parent=region, aurora=False)
    n_fog = pass_fog()
    n_peaks = lightning_targets()
    cold_grading()
    log("Wettergebiete gesetzt, {} Nebelbänke, {} Blitzziele".format(n_fog, n_peaks))

    n_walls = walls()

    # Lauftest: über die Brücke und den Kiefer zum Hauptweg, dann bis zum Gipfel (Punkte ab 200)
    route = [D["bruecke"]["von"], D["bruecke"]["nach"], {"x": 3810.0, "y": 3300.0}]
    last = None
    for x, y, z in next(w for w in D["wege"] if w["name"] == "Hauptweg")["points"]:
        if last is None or math.hypot(x - last[0], y - last[1]) >= 150.0:
            route.append({"x": x, "y": y})
            last = (x, y)
    for number, p in enumerate(route, start=200):
        z = ground_at(p["x"], p["y"]) if p["y"] >= Y0 else 40.0
        point = spawn(unreal.TargetPoint, unreal.Vector(p["x"] * M, p["y"] * M, (z + 1.0) * M), "Spiel/Route", "Route {}".format(number), streamed=False)
        point.set_editor_property("tags", [unreal.Name("VaelRoute"), unreal.Name(str(number)), unreal.Name(TAG)])

    # Ein Meer für alle Karten: das Meer der Aschenmark wächst bis über die Sturmzinnen (nie kleiner)
    for actor in level_actors:
        if actor.get_actor_label() == "Meer" and isinstance(actor, unreal.StaticMeshActor):
            l, s = actor.get_actor_location(), actor.get_actor_scale3d()
            south, north = min(l.x - s.x * 50.0, -60000.0), max(l.x + s.x * 50.0, (NORTH + 600.0) * M)
            west, east = min(l.y - s.y * 50.0, -60000.0), max(l.y + s.y * 50.0, (EAST + 600.0) * M)
            actor.set_actor_location(unreal.Vector((south + north) * 0.5, (west + east) * 0.5, l.z), False, True)
            actor.set_actor_scale3d(unreal.Vector((north - south) / 100.0, (east - west) / 100.0, 1.0))

    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {} Küstenwände, {} Routenpunkte, gesetzt {}".format(n_walls, len(route), counts))


main()
