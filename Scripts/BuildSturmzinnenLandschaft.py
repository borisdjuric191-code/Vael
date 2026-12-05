"""
Landschaft der Sturmzinnen nach dem Moodboard "Region 3" (Nachtziel B2-B5, 04.12.2026), ohne Fab-Pakete:

  B2 Felsnadeln an steilen Hängen, Steintreppen, wo Wege steil sind (Schluchten), Felsbrocken am Wegrand
  B3 Eisbögen in der Höhe (einer über dem Eispfad), gefrorener Wasserfall mit Eishöhle an der höchsten Wand nahe einem Weg,
     Eiszapfen an Abbruchkanten über 60 m
  B4 dunkler Schneewald in den Tälern (Gruppen), Felsbrocken und Schneewehen
  B5 zwei Landmarken: Brustkörbe aus riesigen gefrorenen Rippen mit Monolithen (leuchtende Runen)

Teile: Tools/Welt/sturmzinnen_felsen.py (Blender) -> Vael_Quellen/Sturmzinnen_Landschaft/export, Felstextur aus
Tools/Welt/sturmzinnen_texturen.py. Material: M_Akademie (Schnee oben, Moos unten) mit eigenen Instanzen.
Kleinzeug (Wald, Brocken, Wehen, Zapfen) als Instanzen in 128-m-Zellen, große Stücke als einzelne Actors.
Alles trägt den Tag "VaelSZLandschaft"; ein neuer Lauf ersetzt nur das.

  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/BuildSturmzinnenLandschaft.py
  VAEL_NUR_IMPORT=1  importiert nur Teile und Materialien
"""
import array
import glob
import json
import math
import os
import random
import struct
import zlib

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA = os.path.join(PROJECT, "Scripts", "Data", "Welt")
SOURCE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft"
ROOT = "/Game/Vael/Welt/SturmzinnenLandschaft"
PARTS, TEX, MATS = ROOT + "/Teile", ROOT + "/Texturen", ROOT + "/Materialien"
MASTER = "/Game/Vael/Welt/Akademie/Materialien/M_Akademie"
TAG = "VaelSZLandschaft"
FOLDER = "Sturmzinnen/Landschaft"
M = 100.0
CELL = 128.0

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rng = random.Random(4242)
counts = {}

D = json.load(open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8"))
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
X1, Y1 = X0 + (NX - 1) * STEP, Y0 + (NY - 1) * STEP
heights = array.array("H")
heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())
EYE = D["auge"]


def log(text):
    unreal.log_warning("[SZLandschaft] " + text)


def ground(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def slope(x, y, d=3.0):
    gx = (ground(x + d, y) - ground(x - d, y)) / (2 * d)
    gy = (ground(x, y + d) - ground(x, y - d)) / (2 * d)
    return math.hypot(gx, gy), math.atan2(-gy, -gx)          # Steigung, Richtung bergab


# ---------------------------------------------------------------- freie Flächen: Wege, Lager, Kampfplätze, Auge, Orte

BLOCK = 4.0
blocked = {}


def mark(x, y, radius, level=1):
    r = int(radius / BLOCK) + 1
    cx, cy = int(x / BLOCK), int(y / BLOCK)
    for i in range(cx - r, cx + r + 1):
        for j in range(cy - r, cy + r + 1):
            if (i * BLOCK - x) ** 2 + (j * BLOCK - y) ** 2 <= radius * radius:
                blocked[(i, j)] = max(blocked.get((i, j), 0), level)


def free(x, y):
    return blocked.get((int(x / BLOCK), int(y / BLOCK)), 0) == 0


def build_blocked():
    for w in D["wege"]:
        pts = w["points"]
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            n = max(1, int(math.hypot(bx - ax, by - ay) / 3.0))
            for i in range(n + 1):
                t = i / n
                mark(ax + (bx - ax) * t, ay + (by - ay) * t, 9.0)
    for p in D["lager"].values():
        mark(p["x"], p["y"], 40.0)
    for p in D["kampf"]:
        mark(p["x"], p["y"], 32.0)
    for name, p in D["orte"].items():
        mark(p["x"], p["y"], 30.0)
    mark(EYE["x"], EYE["y"], 175.0)
    hb = D.get("haengebruecke")
    if hb:
        for p in (hb["von"], hb["nach"]):
            mark(p["x"], p["y"], 14.0)


def land(x, y):
    return X0 + 20 < x < X1 - 20 and Y0 + 20 < y < Y1 - 20 and ground(x, y) > 4.0


# ---------------------------------------------------------------- Import und Materialien

FAB_TEX = "/Game/Vael/Welt/Bodendetail/Sturmzinnen"         # Megascans-Fels und -Schnee (BuildSturmzinnen.import_fab)


def fels_schnee_material():
    """Fels mit Schneekappen (Boris 05.12.2026: "Felsen mit Ecken und Kanten ... Schnee an den Ausstülpungen"): Megascans-Fels
    dreiseitig in Weltkoordinaten projiziert (3-m-Kachel, passt für Instanzen jeder Größe), auf allem, was nach oben schaut,
    liegt Windschnee. Die Kante folgt den Höhenkarten von Fels und Schnee, damit sie hart und unregelmäßig ist wie auf den
    Bergbildern der Pinnwand, nicht weich verlaufend."""
    path = MATS + "/M_SZ_FelsSchnee"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mat = tools.create_asset("M_SZ_FelsSchnee", MATS, unreal.Material, unreal.MaterialFactoryNew())
    rows = {}
    WRAP = unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS

    def node(cls, col, **props):
        row = rows.get(col, 0)
        rows[col] = row + 1
        e = library.create_material_expression(mat, cls, -300 * col, 140 * row)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(a, b, inp="", out=""):
        if not library.connect_material_expressions(a, out, b, inp):
            log("Verbindung fehlt: {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(cls, col, a, b):
        e = node(cls, col)
        link(a, e, "A")
        link(b, e, "B")
        return e

    def const(v, col):
        return node(unreal.MaterialExpressionConstant, col, r=v)

    def scalar(name, v, col):
        return node(unreal.MaterialExpressionScalarParameter, col, parameter_name=name, default_value=v)

    def mask(src, col, **ch):
        e = node(unreal.MaterialExpressionComponentMask, col, **dict(dict(r=False, g=False, b=False, a=False), **ch))
        link(src, e)
        return e

    def color(name, c, col):
        p = node(unreal.MaterialExpressionVectorParameter, col, parameter_name=name, default_value=unreal.LinearColor(c[0], c[1], c[2], 1.0))
        return mask(p, col - 1, r=True, g=True, b=True)

    def lerp(a, b, alpha, col):
        e = node(unreal.MaterialExpressionLinearInterpolate, col)
        link(a, e, "A")
        link(b, e, "B")
        link(alpha, e, "Alpha")
        return e

    def sat(src, col):
        e = node(unreal.MaterialExpressionSaturate, col)
        link(src, e)
        return e

    def mul(a, b, col):
        return op(unreal.MaterialExpressionMultiply, col, a, b)

    def add(a, b, col):
        return op(unreal.MaterialExpressionAdd, col, a, b)

    def sub(a, b, col):
        return op(unreal.MaterialExpressionSubtract, col, a, b)

    def tx(name, uv, col, art):
        e = node(unreal.MaterialExpressionTextureSample, col, texture=unreal.load_asset(FAB_TEX + "/" + name), sampler_source=WRAP)
        e.set_editor_property("sampler_type", {"farbe": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                                               "normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
                                               "maske": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}[art])
        link(uv, e, "UVs")
        return e

    rgb = lambda e, col: mask(e, col, r=True, g=True, b=True)        # noqa: E731
    red = lambda e, col: mask(e, col, r=True)                        # noqa: E731

    pos = node(unreal.MaterialExpressionWorldPosition, 16)
    normal = node(unreal.MaterialExpressionVertexNormalWS, 15)
    nz = mask(normal, 14, b=True)

    def uv(src, size, col=13):
        return op(unreal.MaterialExpressionDivide, col, src, const(size, col + 1))

    plane, side_x, side_y = mask(pos, 15, r=True, g=True), mask(pos, 15, r=True, b=True), mask(pos, 15, g=True, b=True)
    absn = node(unreal.MaterialExpressionAbs, 14)
    link(normal, absn)
    weights = node(unreal.MaterialExpressionPower, 13)
    link(absn, weights, "Base")
    link(const(4.0, 14), weights, "Exp")
    total = add(add(mask(weights, 12, r=True), mask(weights, 12, g=True), 11), mask(weights, 12, b=True), 10)
    wx = op(unreal.MaterialExpressionDivide, 9, mask(weights, 12, r=True), total)
    wy = op(unreal.MaterialExpressionDivide, 9, mask(weights, 12, g=True), total)
    wz = op(unreal.MaterialExpressionDivide, 9, mask(weights, 12, b=True), total)
    ROCK = 300.0
    uv_top, uv_fx, uv_fy = uv(plane, ROCK), uv(side_x, ROCK), uv(side_y, ROCK)

    def tri(name, art, comp):
        a = comp(tx(name, uv_top, 12, art), 11)
        b = comp(tx(name, uv_fx, 12, art), 11)
        c = comp(tx(name, uv_fy, 12, art), 11)
        return add(add(mul(a, wz, 10), mul(b, wy, 10), 9), mul(c, wx, 10), 8)

    rock = mul(mul(tri("T_SZ_Fels_BaseColor", "farbe", rgb), color("FelsFarbe", (1.35, 1.45, 1.65), 9), 7),
               tri("T_SZ_Fels_AO", "maske", red), 6)
    rock_h = tri("T_SZ_Fels_Displacement", "maske", red)
    # Wandnormalen: die Seitenprojektionen bekommen die Fels-Normalkarte auch (grob, reicht für die Kanten im Licht)
    rock_n = lerp(node(unreal.MaterialExpressionConstant3Vector, 8, constant=unreal.LinearColor(0, 0, 1, 1)),
                  tx("T_SZ_Fels_Normal", uv_top, 9, "normal"), scalar("FelsRelief", 0.8, 9), 7)

    s_uv = uv(plane, 250.0)
    snow_base = rgb(tx("T_SZ_Schnee_BaseColor", s_uv, 12, "farbe"), 11)
    snow_ao = red(tx("T_SZ_Schnee_AO", s_uv, 12, "maske"), 11)
    snow_h = red(tx("T_SZ_Schnee_Displacement", s_uv, 12, "maske"), 11)
    shade = lerp(color("SchneeSchatten", (0.55, 0.66, 0.9), 11), const(1.0, 11), snow_ao, 10)
    snow = mul(mul(snow_base, color("SchneeFarbe", (0.97, 0.99, 1.04), 10), 9), shade, 8)

    # Schneekappe: alles, was flacher als die Schwelle nach oben schaut; harte Kante über die Höhenkarten
    want = sat(mul(sub(nz, scalar("KappeHang", 0.5, 10), 9), const(3.0, 9), 8), 7)
    relief = mul(sub(snow_h, rock_h, 7), scalar("Kantenrelief", 0.8, 7), 6)
    edge = add(sub(mul(want, const(1.4, 6), 5), const(0.5, 6), 5), relief, 4)
    amount = sat(add(mul(edge, scalar("Kantenschaerfe", 10.0, 5), 4), const(0.5, 4), 3), 3)
    amount = mul(amount, scalar("Schnee", 1.0, 3), 2)

    library.connect_material_property(lerp(rock, snow, amount, 1), "", unreal.MaterialProperty.MP_BASE_COLOR)
    snow_n = tx("T_SZ_Schnee_Normal", s_uv, 4, "normal")
    library.connect_material_property(lerp(rock_n, snow_n, amount, 1), "", unreal.MaterialProperty.MP_NORMAL)
    snow_r = red(tx("T_SZ_Schnee_Roughness", s_uv, 4, "maske"), 3)
    rock_r = red(tx("T_SZ_Fels_Roughness", uv_top, 4, "maske"), 3)
    library.connect_material_property(lerp(rock_r, mul(snow_r, const(0.9, 3), 2), amount, 1), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.recompile_material(mat)
    assets.save_loaded_asset(mat, False)
    return mat


SPUREN_QUELLE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Boden/Spuren"   # Tools/Welt/sturmzinnen_spuren.py
SPUREN = ROOT + "/Spuren"
SCAN_QUELLE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Fab2"                # Megascans (Fab), Herkunft in HERKUNFT.txt


def spuren_materialien():
    """Fußspuren als Decals (Boris 05.12.2026): ein Streifen 0,5 x 2 m, kachelt in Laufrichtung. Menschen: Megascans Snow
    Footprints (Fab), Kreaturen: eigene Krallenabdrücke. Ein Master mit Texturparametern, "Ende" blendet die zweite
    Streifenhälfte aus (letztes Stück einer Spur)."""
    assets.make_directory(SPUREN)
    own = {}
    for tier in ("Kreatur", "Hase", "Fuchs"):
        for karte in ("Normal", "Opacity", "AO"):
            name = "T_SZ_{}_{}".format(tier, karte)
            task = unreal.AssetImportTask()
            for k, v in (("filename", os.path.join(SPUREN_QUELLE, "{}_{}.png".format(tier, karte))), ("destination_path", SPUREN),
                         ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
                task.set_editor_property(k, v)
            tools.import_asset_tasks([task])
            t = unreal.load_asset(SPUREN + "/" + name)
            t.set_editor_property("srgb", False)
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if karte == "Normal"
                                  else unreal.TextureCompressionSettings.TC_MASKS)
            assets.save_loaded_asset(t, False)
            own[tier + "_" + karte] = t
    path = SPUREN + "/M_SZ_Spur"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mat = tools.create_asset("M_SZ_Spur", SPUREN, unreal.Material, unreal.MaterialFactoryNew())
    bm = unreal.BlendMode
    mat.set_editor_property("blend_mode", getattr(bm, "BLEND_TRANSLUCENT_GREY_TRANSMITTANCE", None) or getattr(bm, "BLEND_TRANSLUCENT"))
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    S = unreal.MaterialSamplerType

    def node(cls, x, y, **props):
        e = library.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def tp(name, tex, art, y):
        return node(unreal.MaterialExpressionTextureSampleParameter2D, -1200, y, parameter_name=name, texture=tex, sampler_type=art)

    def op(cls, x, y, a, b, ia="A", ib="B"):
        e = node(cls, x, y)
        library.connect_material_expressions(a, "", e, ia)
        library.connect_material_expressions(b, "", e, ib)
        return e

    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    farbe = tp("Farbe", white, S.SAMPLERTYPE_COLOR, 0)
    normal = tp("Normal", own["Kreatur_Normal"], S.SAMPLERTYPE_NORMAL, 300)
    deck = tp("Deckkraft", own["Kreatur_Opacity"], S.SAMPLERTYPE_MASKS, 600)
    ao = tp("AO", own["Kreatur_AO"], S.SAMPLERTYPE_MASKS, 900)
    tint = node(unreal.MaterialExpressionVectorParameter, -1200, -250, parameter_name="Toenung",
                default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    shadow = node(unreal.MaterialExpressionVectorParameter, -1200, 1150, parameter_name="SchneeSchatten",
                  default_value=unreal.LinearColor(0.45, 0.56, 0.85, 1.0))
    shade = node(unreal.MaterialExpressionLinearInterpolate, -800, 900)
    library.connect_material_expressions(shadow, "", shade, "A")
    library.connect_material_expressions(node(unreal.MaterialExpressionConstant, -1000, 1050, r=1.0), "", shade, "B")
    library.connect_material_expressions(ao, "R", shade, "Alpha")
    col = op(unreal.MaterialExpressionMultiply, -600, 0, op(unreal.MaterialExpressionMultiply, -800, 0, farbe, tint), shade)
    library.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(node(unreal.MaterialExpressionConstant, -600, 400, r=0.75), "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Ende: ab der Streifenmitte ausblenden; V aus der Decal-UV
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 1300)
    v = node(unreal.MaterialExpressionComponentMask, -1200, 1300, g=True)
    library.connect_material_expressions(uv, "", v, "")
    fade = node(unreal.MaterialExpressionSaturate, -800, 1300)
    library.connect_material_expressions(op(unreal.MaterialExpressionMultiply, -1000, 1300,
                                            op(unreal.MaterialExpressionSubtract, -1100, 1300, node(unreal.MaterialExpressionConstant, -1300, 1450, r=1.0), v),
                                            node(unreal.MaterialExpressionConstant, -1300, 1550, r=2.2)), "", fade, "")
    ende = node(unreal.MaterialExpressionScalarParameter, -1000, 1450, parameter_name="Ende", default_value=0.0)
    keep = node(unreal.MaterialExpressionLinearInterpolate, -600, 1300)
    library.connect_material_expressions(node(unreal.MaterialExpressionConstant, -800, 1450, r=1.0), "", keep, "A")
    library.connect_material_expressions(fade, "", keep, "B")
    library.connect_material_expressions(ende, "", keep, "Alpha")
    masked = node(unreal.MaterialExpressionMultiply, -600, 600)
    library.connect_material_expressions(deck, "R", masked, "A")
    library.connect_material_expressions(keep, "", masked, "B")
    alpha = op(unreal.MaterialExpressionMultiply, -400, 600, masked,
               node(unreal.MaterialExpressionScalarParameter, -800, 750, parameter_name="Staerke", default_value=0.9))
    library.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
    library.recompile_material(mat)
    assets.save_loaded_asset(mat, False)

    # Menschen: einzelne gescannte Stiefelabdrücke (Fab, Boris' Go 05.12. abends; die 2-m-Streifen sahen aus der Ferne wie
    # Sprossen aus). Ferse links (U=0), Spitze rechts.
    stiefel = {}
    for form, ordner in (("A", "Spur_Stiefel_A"), ("B", "Spur_Stiefel_B")):
        src = os.path.join(SCAN_QUELLE, ordner)
        for f in os.listdir(src):
            for karte in ("Normal", "Opacity", "AO"):
                if f.endswith("_" + karte + ".jpg"):
                    name = "T_SZ_Stiefel{}_{}".format(form, karte)
                    task = unreal.AssetImportTask()
                    for k, v in (("filename", os.path.join(src, f)), ("destination_path", SPUREN), ("destination_name", name),
                                 ("replace_existing", True), ("automated", True), ("save", False)):
                        task.set_editor_property(k, v)
                    tools.import_asset_tasks([task])
                    t = unreal.load_asset(SPUREN + "/" + name)
                    if karte != "BaseColor":
                        t.set_editor_property("srgb", False)
                        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if karte == "Normal"
                                              else unreal.TextureCompressionSettings.TC_MASKS)
                    assets.save_loaded_asset(t, False)
                    stiefel[form + karte] = t
    out = {}
    for alt in ("T_SZ_StiefelA_BaseColor", "T_SZ_StiefelB_BaseColor", "MI_SZ_Spur_Mensch", "MI_SZ_Spur_Mensch_Ende"):  # nicht mehr gebraucht
        if assets.does_asset_exist(SPUREN + "/" + alt):
            assets.delete_asset(SPUREN + "/" + alt)
    # Die Farbkarte des Scans ist brauner Matsch (Abdruck im Schlamm): nur Form (Normal, AO, Maske) nehmen, Farbe = Schnee
    arten = [("Stiefel" + f, {"Farbe": white, "Normal": stiefel[f + "Normal"], "Deckkraft": stiefel[f + "Opacity"],
                              "AO": stiefel[f + "AO"]}, (0.5, 0.55, 0.68)) for f in ("A", "B")]
    arten += [(tier, {"Farbe": white, "Normal": own[tier + "_Normal"], "Deckkraft": own[tier + "_Opacity"], "AO": own[tier + "_AO"]}, ton)
              for tier, ton in (("Kreatur", (0.42, 0.47, 0.6)), ("Hase", (0.45, 0.5, 0.63)), ("Fuchs", (0.45, 0.5, 0.63)))]
    for art, tex, tint_c in arten:
        for ende in (0.0, 1.0):
            name = "MI_SZ_Spur_{}{}".format(art, "_Ende" if ende else "")
            p = SPUREN + "/" + name
            mi = unreal.load_asset(p) if assets.does_asset_exist(p) else tools.create_asset(name, SPUREN, unreal.MaterialInstanceConstant,
                                                                                         unreal.MaterialInstanceConstantFactoryNew())
            library.set_material_instance_parent(mi, mat)
            for k, t in tex.items():
                library.set_material_instance_texture_parameter_value(mi, k, t)
            library.set_material_instance_vector_parameter_value(mi, "Toenung", unreal.LinearColor(tint_c[0], tint_c[1], tint_c[2], 1.0))
            library.set_material_instance_scalar_parameter_value(mi, "Ende", ende)
            assets.save_loaded_asset(mi, False)
            out[(art, ende > 0)] = mi
    return out


def import_all():
    for folder in (ROOT, PARTS, TEX, MATS):
        assets.make_directory(folder)
    tex = {}
    for path in sorted(glob.glob(os.path.join(SOURCE, "texturen", "*.png"))):
        name = os.path.splitext(os.path.basename(path))[0]
        task = unreal.AssetImportTask()
        for k, v in (("filename", path), ("destination_path", TEX), ("destination_name", name), ("replace_existing", True),
                     ("automated", True), ("save", False)):
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
        t = unreal.load_asset(TEX + "/" + name)
        if name.endswith("_N"):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            t.set_editor_property("srgb", False)
            t.set_editor_property("flip_green_channel", True)
        assets.save_loaded_asset(t, False)
        tex[name] = t
    holz = unreal.load_asset("/Game/Vael/Welt/Akademie/Texturen/T_GA_Holz_D"), unreal.load_asset("/Game/Vael/Welt/Akademie/Texturen/T_GA_Holz_N")
    master = unreal.load_asset(MASTER)
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")

    def mi(name, textures=None, kachel=1.0, farbe=(0.5, 0.5, 0.5), rauheit=0.85, russ=0.2, moos=0.15, schnee=0.9, leuchten=(0, 0, 0),
           staerke=0.0, flacker=0.0, metall=0.0):
        path = MATS + "/" + name
        m = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, MATS, unreal.MaterialInstanceConstant,
                                                                                            unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(m, master)
        library.set_material_instance_texture_parameter_value(m, "Textur", textures[0] if textures else white)
        if textures:
            library.set_material_instance_texture_parameter_value(m, "Normal", textures[1])
        for k, v in (("Kachel", kachel), ("Rauheit", rauheit), ("Metall", metall), ("Russ", russ), ("Moos", moos), ("Schnee", schnee),
                     ("LeuchtStaerke", staerke), ("FlackerTempo", flacker), ("NormalFlach", 0.0 if textures else 1.0)):
            library.set_material_instance_scalar_parameter_value(m, k, v)
        library.set_material_instance_vector_parameter_value(m, "Farbe", unreal.LinearColor(farbe[0], farbe[1], farbe[2], 1.0))
        library.set_material_instance_vector_parameter_value(m, "Leuchten", unreal.LinearColor(leuchten[0], leuchten[1], leuchten[2], 1.0))
        assets.save_loaded_asset(m, False)
        return m

    fels = (tex["T_SZ_Fels_D"], tex["T_SZ_Fels_N"])
    mats = {
        "Fels": fels_schnee_material(),                     # bis 05.12. MI_SZ_Fels (M_Akademie), jetzt Megascans mit Schneekappen
        "Eis": mi("MI_SZ_Eis", None, farbe=(0.45, 0.66, 0.85), rauheit=0.12, russ=0.0, moos=0.0, schnee=0.35, leuchten=(0.25, 0.55, 1.0),
                  staerke=0.35, flacker=0.3, metall=0.2),
        "Knochen": mi("MI_SZ_Knochen", fels, kachel=0.6, farbe=(0.82, 0.79, 0.70), russ=0.2, moos=0.0, schnee=0.8),
        "Rune": mi("MI_SZ_Rune", None, farbe=(0.02, 0.03, 0.06), rauheit=0.4, russ=0.0, moos=0.0, schnee=0.0, leuchten=(0.3, 0.6, 1.0),
                   staerke=6.0, flacker=0.8),
        "Rinde": mi("MI_SZ_Rinde", holz, kachel=0.5, farbe=(0.2, 0.15, 0.12), russ=0.1, moos=0.3, schnee=0.4),
        "Nadeln": mi("MI_SZ_Nadeln", None, farbe=(0.035, 0.07, 0.055), rauheit=0.9, russ=0.0, moos=0.0, schnee=1.1),
        "Schnee": mi("MI_SZ_Schnee", None, farbe=(0.86, 0.89, 0.95), rauheit=0.7, russ=0.0, moos=0.0, schnee=1.0),
    }
    meshes = {}
    for path in sorted(glob.glob(os.path.join(SOURCE, "export", "SM_SZ_*.fbx"))):
        name = os.path.splitext(os.path.basename(path))[0]
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
        ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        task = unreal.AssetImportTask()
        for k, v in (("filename", path), ("destination_path", PARTS), ("destination_name", name), ("replace_existing", True),
                     ("automated", True), ("save", False), ("options", ui)):
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset(PARTS + "/" + name)
        if mesh is None:
            log("nicht importiert: " + name)
            continue
        for index, sm in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(sm.get_editor_property("material_slot_name")).split(".")[0]
            mesh.set_material(index, mats.get(slot, mats["Fels"]))
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assets.save_loaded_asset(mesh, False)
        meshes[name[6:]] = mesh
    log("importiert: {} Teile".format(len(meshes)))
    return meshes


# ---------------------------------------------------------------- gescannte Felsen statt der gebauten (Boris 05.12.2026 abends)
# Die Blockfelsen aus sturmzinnen_felsen.py sahen "wie geometrische Flächen" aus. Jeder gebaute Fels wird beim Setzen durch
# einen Megascans-Scan ähnlicher Größe ersetzt (ImportSturmzinnenScans.py); die Platzierung bleibt, wie sie war.
SCAN = ROOT + "/Scan"
# gebauter Fels: (Scan, Größenfaktor, aufgestellt?)  aufgestellt = die große Formation hochkant als Felsnadel
ERSATZ = {
    "SM_SZ_Felsbrocken_A": ("FelsHaufen", 0.55, False),
    "SM_SZ_Felsbrocken_B": ("SchneeHaufen", 0.7, False),
    "SM_SZ_Felsbrocken_C": ("FelsHaufen", 0.32, False),
    "SM_SZ_Felshaufen_A": ("SchneeHaufen", 1.15, False),
    "SM_SZ_Felshaufen_B": ("Tundra", 1.4, False),
    "SM_SZ_Felshaufen_C": ("TundraMassiv", 0.85, False),
    "SM_SZ_Felsgrat": ("TundraMassiv", 1.5, False),
    "SM_SZ_Felsnadel_A": ("TundraMassiv", 1.1, False),
    "SM_SZ_Felsnadel_B": ("Tundra", 1.6, False),
    "SM_SZ_Felsnadel_C": ("TundraMassiv", 1.4, False),
    # Fichten aus Scan-Teilen (sturmzinnen_fichte.py, ImportSturmzinnenFichten.py) statt der Dreiecks-Tannen, gleiche Höhen
    "SM_SZ_Tanne_A": ("FichteA", 1.0, False),
    "SM_SZ_Tanne_B": ("FichteB", 1.0, False),
    "SM_SZ_Tanne_C": ("FichteC", 1.0, False),
}
scans = {}


def ersatz(mesh, z, scale, pitch):
    """gescannter Fels statt des gebauten: Mesh, Höhe, Größe, Neigung"""
    e = ERSATZ.get(mesh.get_name())
    if not e:
        return mesh, z, scale, pitch
    name, f, hoch = e
    if name not in scans:
        scans[name] = unreal.load_asset("{}/{}/SM_SZ_Scan_{}".format(SCAN, name, name))
    if scans[name] is None:
        return mesh, z, scale, pitch
    s = tuple(v * f for v in scale) if isinstance(scale, (tuple, list)) else scale * f
    if hoch:                                     # hochkant: die 26-m-Länge steht senkrecht, Fuß 2 m im Boden
        k = s if not isinstance(s, tuple) else s[0]
        return scans[name], z + 13.5 * k - 2.0, s, pitch + 88.0
    if mesh.get_name().startswith("SM_SZ_Felsnadel"):
        # Hochkant sah die Formation aus wie eine Platte (05.12.): liegend, aber nicht so tief wie die Nadel (3 m) eingegraben
        z += 2.2
    return scans[name], z, s, pitch


# ---------------------------------------------------------------- setzen

def spawn_mesh(mesh, x, y, z, yaw, folder, label, scale=1.0, pitch=0.0, roll=0.0, collision=True):
    mesh, z, scale, pitch = ersatz(mesh, z, scale, pitch)
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(roll, pitch, yaw))
    actor.set_folder_path(FOLDER + "/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.static_mesh_component.set_static_mesh(mesh)
    s = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
    actor.set_actor_scale3d(unreal.Vector(*s))
    if not collision:
        actor.static_mesh_component.set_collision_profile_name("NoCollision")
    counts[folder] = counts.get(folder, 0) + 1
    return actor


cells = {}


def instance(mesh, x, y, z, yaw, scale, collision, pitch=0.0, roll=0.0, kind="", material=None):
    mesh, z, scale, pitch = ersatz(mesh, z, scale, pitch)
    key = (int((x - X0) // CELL), int((y - Y0) // CELL), kind.startswith("Klippen"))
    group = cells.setdefault(key, {})
    t = unreal.Transform(unreal.Vector(x * M, y * M, z * M), unreal.Rotator(roll, pitch, yaw),
                         unreal.Vector(*(scale if isinstance(scale, (tuple, list)) else (scale,) * 3)))
    mkey = material.get_name() if material else ""
    group.setdefault((mesh.get_name(), collision, mkey), (mesh, collision, [], material))[2].append(t)
    counts[kind] = counts.get(kind, 0) + 1


def flush_cells(world):
    for (cx, cy, immer), group in cells.items():
        batches = []
        for mesh, collision, transforms, material in group.values():
            b = unreal.VaelInstanceBatch()
            b.set_editor_property("mesh", mesh)
            b.set_editor_property("transforms", transforms)
            b.set_editor_property("collision", collision)
            if material is not None:
                b.set_editor_property("materials", [material] * len(mesh.get_editor_property("static_materials")))
            batches.append(b)
        origin = unreal.Vector((X0 + (cx + 0.5) * CELL) * M, (Y0 + (cy + 0.5) * CELL) * M, 0.0)
        cell = unreal.VaelWorldBuilder.spawn_instance_cell(world, origin, batches, unreal.Name(TAG), FOLDER + "/Zellen",
                                                           "{} {}_{}".format("Klippen" if immer else "Zelle", cx, cy))
        if immer and cell is not None:
            # Klippen sind von weit her zu sehen: ihre Zellen bleiben immer geladen, sonst stehen ferne Wände kahl da wie
            # geschnittene Formen mit Puderzucker (Boris 05.12.2026)
            cell.set_editor_property("is_spatially_loaded", False)
    log("{} Zellen".format(len(cells)))


def scan(step):
    """Gitter mit Zittern über das ganze Land"""
    x = X0 + 30
    while x < X1 - 30:
        y = Y0 + 30
        while y < Y1 - 30:
            yield x + rng.uniform(-step * 0.4, step * 0.4), y + rng.uniform(-step * 0.4, step * 0.4)
            y += step
        x += step


def far_from(points, x, y, d):
    return all((x - px) ** 2 + (y - py) ** 2 >= d * d for px, py in points)


# B2 Felsnadeln
def felsnadeln(meshes):
    placed = []
    cands = []
    for x, y in scan(24.0):
        if not land(x, y) or not free(x, y):
            continue
        s, down = slope(x, y, 6.0)
        h = ground(x, y)
        if s > 0.32 and 25.0 < h < 215.0:
            cands.append((s + rng.uniform(0, 0.3), x, y, h, down))
    cands.sort(reverse=True)
    for s, x, y, h, down in cands:
        if len(placed) >= 34:
            break
        if not far_from(placed, x, y, 55.0):
            continue
        # in kleinen Gruppen: eine große, ein bis zwei kleinere daneben
        name = rng.choice(("Felsnadel_A", "Felsnadel_A", "Felsnadel_B", "Felsnadel_C"))
        k = rng.uniform(0.6, 1.1) if name != "Felsnadel_C" else rng.uniform(0.55, 0.85)
        spawn_mesh(meshes[name], x, y, ground(x, y) - 3.0, rng.uniform(0, 360), "Felsnadeln", "Felsnadel", k)
        placed.append((x, y))
        for _ in range(rng.randint(0, 2)):
            a = rng.uniform(0, 6.28)
            qx, qy = x + math.cos(a) * rng.uniform(10, 18), y + math.sin(a) * rng.uniform(10, 18)
            if land(qx, qy) and free(qx, qy):
                spawn_mesh(meshes["Felsnadel_B"], qx, qy, ground(qx, qy) - 2.0, rng.uniform(0, 360), "Felsnadeln", "Felsnadel klein",
                           rng.uniform(0.35, 0.6))
        mark(x, y, 12.0)
    log("Felsnadeln: {}".format(len(placed)))


# Steilwände (Boris 05.12.2026: "Mit Felsen verkleiden"): Tools/Welt/sturmzinnen_klippen.py plant vor jeder Wand Platten aus
# gescanntem Fels (SZ_Klippen.json); hier werden sie gesetzt. Die Felsfläche (lokal +Z) zeigt aus der Wand heraus und leicht
# nach oben, die Länge (lokal X) liegt etwa waagerecht entlang der Wand. Wo ein Weg auf gleicher Höhe vorbeiführt, bleibt frei.
KLIPPEN_GROESSE = {"TundraMassiv": 1.0, "Tundra": 2.6, "FelsHaufen": 1.0, "SchneeHaufen": 1.0}


def klippen():
    path = os.path.join(DATA, "SZ_Klippen.json")
    if not os.path.exists(path):
        log("Klippen: keine SZ_Klippen.json")
        return
    data = json.load(open(path, encoding="utf-8"))
    mesh = {n: unreal.load_asset("{}/{}/SM_SZ_Scan_{}".format(SCAN, n, n)) for n in KLIPPEN_GROESSE}
    kr = random.Random(77)                                   # eigener Zufall: der Wald danach bleibt, wie er war
    n = 0
    for p in data["platten"]:
        x, y, z = p["x"], p["y"], p["z"]
        if not free(x, y):
            # neben einem Weg: nur weglassen, wenn die Platte bis auf Weghöhe reicht; tiefer verkleidet sie die Wand unter dem Weg
            weg = max(ground(x + ox, y + oy) for ox, oy in ((0, 0), (6, 0), (-6, 0), (0, 6), (0, -6)))
            if z + 7.5 * p["k"] * KLIPPEN_GROESSE[p["art"]] > weg - 1.5:
                continue
        t = math.radians(p["kipp"])
        nx, ny, nz = p["nx"] * math.cos(t), p["ny"] * math.cos(t), math.sin(t)
        tx, ty, tz = -p["ny"], p["nx"], 0.0
        d = math.radians(p["dreh"])                             # um die Normale gedreht
        cx, cy, cz = ny * tz - nz * ty, nz * tx - nx * tz, nx * ty - ny * tx
        ax, ay, az = tx * math.cos(d) + cx * math.sin(d), ty * math.cos(d) + cy * math.sin(d), tz * math.cos(d) + cz * math.sin(d)
        rot = unreal.MathLibrary.make_rot_from_xz(unreal.Vector(ax, ay, az), unreal.Vector(nx, ny, nz))
        k = p["k"] * KLIPPEN_GROESSE[p["art"]]
        instance(mesh[p["art"]], x, y, z, rot.yaw, k, True, pitch=rot.pitch, roll=rot.roll, kind="Klippen")
        n += 1
    # Fels auch auf der Oberfläche (Boris 05.12.2026): liegende Platten über Kanten, Rundungen und ganze Hornkuppen, die Fläche
    # (lokal +Z) folgt dem Gelände, nichts schwebt (Tools/Welt/sturmzinnen_klippen.py dachflaechen)
    r = 0
    for p in data.get("dach", []):
        rr_ = p.get("r", 4.0) + 2.0                          # die ganze Platte samt Rand bleibt vom Weg weg (keine Kanten am Weg)
        if not all(free(p["x"] + ox * rr_, p["y"] + oy * rr_) for ox, oy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1),
                                                                               (0.7, 0.7), (-0.7, -0.7), (0.7, -0.7), (-0.7, 0.7))):
            continue
        ux, uy, uz = p["up"]
        yaw = math.radians(p["gier"])
        rot = unreal.MathLibrary.make_rot_from_zx(unreal.Vector(ux, uy, uz), unreal.Vector(math.cos(yaw), math.sin(yaw), 0.0))
        instance(mesh[p["art"]], p["x"], p["y"], p["z"], rot.yaw, p["k"], True, pitch=rot.pitch, roll=rot.roll, kind="Klippendach")
        r += 1
    log("Klippendach: {} Platten".format(r))
    g = 0
    for p in data["geroell"]:
        if not free(p["x"], p["y"]):
            continue
        instance(mesh[p["art"]], p["x"], p["y"], p["z"] - 0.5, p["gier"], p["k"], True, pitch=kr.uniform(-8, 8), kind="Klippengeröll")
        g += 1
    log("Klippen: {} Platten, {} Geröll".format(n, g))


# B2 Steintreppen, wo Wege steil sind
def treppen(meshes):
    n = 0
    for w in D["wege"]:
        if w["name"] in ("Turmweg",):
            continue
        pts = w["points"]
        fine = []
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            k = max(1, int(math.hypot(bx - ax, by - ay) / 1.0))
            for i in range(k):
                fine.append((ax + (bx - ax) * i / k, ay + (by - ay) * i / k))
        i = 0
        run = 0
        while i + 4 < len(fine):
            (ax, ay), (bx, by) = fine[i], fine[i + 4]
            L = math.hypot(bx - ax, by - ay)
            if L < 2.5:
                i += 4
                continue
            za, zb = ground(ax, ay), ground(bx, by)
            grade = abs(zb - za) / L
            if 0.22 < grade < 0.9:
                lo, hi = ((ax, ay, za), (bx, by, zb)) if za < zb else ((bx, by, zb), (ax, ay, za))
                yaw = math.degrees(math.atan2(hi[1] - lo[1], hi[0] - lo[0]))
                mx, my = (ax + bx) / 2, (ay + by) / 2
                rise = hi[2] - lo[2]
                instance(meshes["Felstreppe"], mx, my, lo[2] - 0.05, yaw, (L / 4.0, 1.0, max(0.3, rise / 2.0)), True, kind="Treppen")
                n += 1
                run += 1
                # Schluchtwände: Felsbrocken links und rechts
                if run % 2 == 0:
                    for side in (-1, 1):
                        a = math.radians(yaw + 90 * side)
                        qx, qy = mx + math.cos(a) * rng.uniform(4.5, 6.5), my + math.sin(a) * rng.uniform(4.5, 6.5)
                        instance(meshes[rng.choice(("Felsbrocken_A", "Felsbrocken_B"))], qx, qy, ground(qx, qy) - 0.8, rng.uniform(0, 360),
                                 rng.uniform(0.7, 1.3), True, kind="Schluchtfels")
            else:
                run = 0
            i += 4
    log("Steintreppen: {} Läufe".format(n))


# B3 Eis
def eis(meshes):
    # Eisbogen über dem Eispfad: eine Stelle, wo das Gelände quer zum Weg flach ist
    eispfad = next(w for w in D["wege"] if w["name"] == "Eispfad")["points"]
    best = None
    for (ax, ay, _), (bx, by, _) in zip(eispfad, eispfad[1:]):
        mx, my = (ax + bx) / 2, (ay + by) / 2
        heading = math.atan2(by - ay, bx - ax)
        nx, ny = -math.sin(heading), math.cos(heading)
        h1, h2, hm = ground(mx + nx * 11, my + ny * 11), ground(mx - nx * 11, my - ny * 11), ground(mx, my)
        score = abs(h1 - h2) + abs((h1 + h2) / 2 - hm) * 0.5 - hm * 0.01
        if hm > 90 and (best is None or score < best[0]):
            best = (score, mx, my, heading, min(h1, h2))
    arches = []
    if best:
        _, mx, my, heading, z = best
        spawn_mesh(meshes["Eisbogen"], mx, my, z, math.degrees(heading) + 90.0, "Eis", "Eisbogen über dem Eispfad", 1.0)
        arches.append((mx, my))
    for x, y in scan(40.0):
        if len(arches) >= 5:
            break
        h = ground(x, y)
        if h > 110 and land(x, y) and free(x, y) and slope(x, y, 8.0)[0] < 0.3 and far_from(arches, x, y, 140.0) and rng.random() < 0.3:
            yaw = rng.uniform(0, 360)
            a = math.radians(yaw)
            z = min(ground(x + math.cos(a) * 11, y + math.sin(a) * 11), ground(x - math.cos(a) * 11, y - math.sin(a) * 11))
            spawn_mesh(meshes["Eisbogen"], x, y, z, yaw, "Eis", "Eisbogen", rng.uniform(0.7, 1.1))
            arches.append((x, y))
            mark(x, y, 16.0)
    log("Eisbögen: {}".format(len(arches)))

    # Gefrorener Wasserfall: die höchste Wand (Abbruch über 14 m auf 12 m), 15-70 m von einem Weg, nicht im Auge
    best = None
    for x, y in scan(10.0):
        if not land(x, y):
            continue
        s, down = slope(x, y, 6.0)
        h = ground(x, y)
        if s < 0.9 or h < 40:
            continue
        top = ground(x - math.cos(down) * 6, y - math.sin(down) * 6)
        foot = ground(x + math.cos(down) * 8, y + math.sin(down) * 8)
        drop = top - foot
        if drop < 12 or drop > 45 or foot < 8.0 or not land(x + math.cos(down) * 8, y + math.sin(down) * 8):
            continue
        near_path = not free(x + math.cos(down) * 16, y + math.sin(down) * 16) or not free(x + math.cos(down) * 30, y + math.sin(down) * 30)
        score = drop + (60 if near_path else 0)
        if best is None or score > best[0]:
            best = (score, x, y, down, drop)
    if best:
        _, x, y, down, drop = best
        fx, fy = x + math.cos(down) * 7.0, y + math.sin(down) * 7.0           # Fuß vor der Wand
        # Vorderseite -Y soll bergab zeigen: yaw = Richtung + 90
        spawn_mesh(meshes["Eisfall"], fx, fy, ground(fx, fy) - 0.2, math.degrees(down) + 90.0, "Eis", "Gefrorener Wasserfall mit Eishöhle",
                   (1.0, 1.0, max(0.8, min(1.4, (drop + 6) / 22.0))))
        log("Eisfall bei {:.0f}/{:.0f}, Wand {:.0f} m".format(fx, fy, drop))
        light = editor.spawn_actor_from_class(unreal.PointLight, unreal.Vector(fx * M - math.cos(down) * 500, fy * M - math.sin(down) * 500,
                                                                                (ground(fx, fy) + 2.5) * M), unreal.Rotator(0, 0, 0))
        light.set_folder_path(FOLDER + "/Eis")
        light.set_actor_label("Eishöhle Schein")
        light.set_editor_property("tags", [unreal.Name(TAG)])
        light.light_component.set_editor_property("intensity", 120.0)
        light.light_component.set_light_color(unreal.LinearColor(0.4, 0.7, 1.0, 1.0))
        light.light_component.set_editor_property("attenuation_radius", 900.0)
        mark(fx, fy, 14.0)

    # Eiszapfen an Abbruchkanten über 60 m
    n = 0
    for x, y in scan(14.0):
        if n >= 140:
            break
        h = ground(x, y)
        if h < 60 or not land(x, y):
            continue
        s, down = slope(x, y, 2.0)
        ahead = ground(x + math.cos(down) * 3.0, y + math.sin(down) * 3.0)
        if h - ahead > 2.2 and slope(x - math.cos(down) * 3, y - math.sin(down) * 3, 2.0)[0] < 0.6:
            ex, ey = x + math.cos(down) * 0.6, y + math.sin(down) * 0.6
            instance(meshes["Eiszapfen"], ex, ey, h + 0.05, math.degrees(down) + 90.0, rng.uniform(0.8, 1.5), False, kind="Eiszapfen")
            n += 1


# B4 Schneewald, Brocken, Wehen
# Unter den Fichten liegt weniger Schnee (Boris 05.12.2026: "direkt unter den Bäumen mit Übergang eher weniger Schnee und
# dann wieder nach außen hin mehr"). wald() merkt sich jede Krone, baumschnee() schreibt daraus die Maske
# Scripts/Data/Welt/T_SZ_Baumschnee.png (R = Schutz unter den Kronen, 0..255; Bild x = Welt X, Bild y = Welt Y wie T_SZ_Wege),
# die BuildSturmzinnen.py ins Bodenmaterial M_SZ_Boden einbaut.
KRONE = {"Tanne_A": 3.1, "Tanne_B": 4.1, "Tanne_C": 2.4}       # unterster Astquirl der Fichten A/B/C (sturmzinnen_fichte.py), m
krone = []
BAUMSCHNEE_PX = 4096


def baumschnee():
    w = BAUMSCHNEE_PX
    px = NX * STEP / w
    schutz = [0.0] * (w * w)
    for x, y, rad in krone:
        cx, cy = (x - X0) / px, (y - Y0) / px
        r = int(rad * 1.4 / px) + 1
        for j in range(max(0, int(cy) - r), min(w, int(cy) + r + 2)):
            dy = (j + 0.5 - cy) * px
            row = j * w
            for i in range(max(0, int(cx) - r), min(w, int(cx) + r + 2)):
                d = math.hypot((i + 0.5 - cx) * px, dy) / rad
                if d >= 1.4:
                    continue
                t = min(1.0, (1.4 - d) / 0.85)                 # voll geschützt bis ~0,55 Kronenradius, frei ab 1,4
                v = t * t * (3.0 - 2.0 * t)
                k = row + i
                schutz[k] = 1.0 - (1.0 - schutz[k]) * (1.0 - v)  # dichte Gruppen schützen mehr
    roh = bytearray()
    for j in range(w):
        roh.append(0)
        roh.extend(int(v * 255.0 + 0.5) for v in schutz[j * w:(j + 1) * w])

    def chunk(art, daten):
        return struct.pack(">I", len(daten)) + art + daten + struct.pack(">I", zlib.crc32(art + daten) & 0xFFFFFFFF)
    with open(os.path.join(DATA, "T_SZ_Baumschnee.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, w, 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(roh), 6)) + chunk(b"IEND", b""))
    log("Baumschnee-Maske: {} Kronen, {} px".format(len(krone), w))


def wald(meshes):
    trees = 0
    for x, y in scan(9.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        s, _ = slope(x, y, 4.0)
        if not (8.0 < h < 75.0) or s > 0.35:
            continue
        dens = 0.5 + 0.5 * math.sin(x * 0.013 + math.sin(y * 0.009) * 2.0) * math.cos(y * 0.011 + math.sin(x * 0.007))
        if dens < 0.62 or rng.random() > (dens - 0.55) * 1.6:
            continue
        name = rng.choice(("Tanne_A", "Tanne_A", "Tanne_B", "Tanne_C", "Tanne_C"))
        k = rng.uniform(0.7, 1.05) * (0.7 if name == "Tanne_B" else 1.0)
        instance(meshes[name], x, y, ground(x, y) - 0.3, rng.uniform(0, 360), k, True, pitch=rng.uniform(-3, 3), kind="Tannen")
        krone.append((x, y, KRONE[name] * k))
        trees += 1
    rocks = 0
    for x, y in scan(16.0):
        if not land(x, y) or not free(x, y):
            continue
        s, _ = slope(x, y, 4.0)
        if s > 0.7 or rng.random() > 0.12:
            continue
        name = rng.choice(("Felsbrocken_A", "Felsbrocken_B", "Felsbrocken_C", "Felsbrocken_C"))
        instance(meshes[name], x, y, ground(x, y) - 0.6, rng.uniform(0, 360), rng.uniform(0.7, 1.4), True, pitch=rng.uniform(-10, 10),
                 kind="Felsbrocken")
        rocks += 1
    drifts = 0
    wind = 35.0                                                       # Wind aus Südwest: Wehen quer dazu
    for x, y in scan(22.0):
        if not land(x, y):
            continue
        h = ground(x, y)
        s, _ = slope(x, y, 5.0)
        if h < 20 or s > 0.25 or rng.random() > 0.3:
            continue
        if not free(x, y) and rng.random() < 0.7:
            continue
        instance(meshes[rng.choice(("Schneewehe_A", "Schneewehe_B"))], x, y, ground(x, y) - 0.25, wind + rng.uniform(-20, 20),
                 (rng.uniform(0.7, 1.3), rng.uniform(0.8, 1.2), rng.uniform(0.6, 1.0)), False, kind="Schneewehen")
        drifts += 1
    log("Wald: {} Tannen, {} Brocken, {} Wehen".format(trees, rocks, drifts))


# Felshaufen und Grate (Boris 05.12.2026: "aneinander gehäufte Felsen, die Berge bilden"): an Hängen und Kuppen, Grate
# quer zum Hang (entlang der Höhenlinie), die großen Haufen gern in Gruppen mit einem kleineren davor
def felsgrate(meshes):
    cands = []
    for x, y in scan(20.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        s, down = slope(x, y, 6.0)
        if h > 14.0 and 0.18 < s < 1.2:
            cands.append((s + h / 250.0 + rng.uniform(0, 0.35), x, y, down))
    cands.sort(reverse=True)
    placed = []
    for _, x, y, down in cands:
        if len(placed) >= 90:
            break
        if not far_from(placed, x, y, 34.0):
            continue
        r = rng.random()
        name = "Felsgrat" if r < 0.3 else "Felshaufen_C" if r < 0.5 else "Felshaufen_B" if r < 0.8 else "Felshaufen_A"
        k = rng.uniform(0.75, 1.25)
        yaw = math.degrees(down) + 90.0 + rng.uniform(-20, 20) if name == "Felsgrat" else rng.uniform(0, 360)
        # tief genug einsinken, dass auch die Bergseite im Hang steckt
        sink = 1.0 + slope(x, y, 6.0)[0] * 4.0 * k
        instance(meshes[name], x, y, ground(x, y) - sink, yaw, k, True, pitch=rng.uniform(-6, 6), roll=rng.uniform(-6, 6), kind="Felshaufen")
        if len(placed) < 4:
            log("Felshaufen {} bei {:.0f}/{:.0f}, {:.0f} m".format(name, x, y, ground(x, y)))
        placed.append((x, y))
        for _ in range(rng.randint(0, 2)):                     # Geröll davor, hangabwärts
            a = down + rng.uniform(-0.7, 0.7)
            d = rng.uniform(9, 16) * k
            qx, qy = x + math.cos(a) * d, y + math.sin(a) * d
            if land(qx, qy) and free(qx, qy):
                instance(meshes[rng.choice(("Felshaufen_A", "Felsbrocken_A", "Felsbrocken_B"))], qx, qy, ground(qx, qy) - 0.8,
                         rng.uniform(0, 360), rng.uniform(0.6, 1.1), True, kind="Felshaufen")
        mark(x, y, 10.0)
    log("Felshaufen: {}".format(len(placed)))

# Schneefelder. Jedes Decal ist ein 2-m-Stück der Spur, das letzte blendet aus.
# Fußspuren (Boris 05.12.2026): Menschen als einzelne gescannte Stiefelabdrücke in echter Schrittfolge neben den Wegen
# (links/rechts, 72 cm Schritt, Füße leicht nach außen gedreht, der linke gespiegelt); Tiere als 2-m-Streifen quer durch die
# Schneefelder: Schneehase (Sprunggruppen), Fuchs (Schnürgang) und selten die große Krallenkreatur. Das letzte Stück einer
# Tierfährte blendet aus.
SPUR_LANG = 2.0


def decal(mi, x, y, yaw, art, size=(70.0, 25.0, SPUR_LANG * M * 0.5), spiegel=False):
    z = ground(x, y)
    actor = editor.spawn_actor_from_class(unreal.DecalActor, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0.0, -90.0, yaw))
    actor.set_folder_path(FOLDER + "/Spuren")
    actor.set_actor_label("Spur " + art)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.decal.set_decal_material(mi)
    actor.decal.set_editor_property("decal_size", unreal.Vector(*size))
    # Tierfährten wirkten von weitem wie dunkle Flecken: sie blenden früher aus
    actor.decal.set_editor_property("fade_screen_size", 0.002 if art == "Mensch" else 0.01)
    if spiegel:
        actor.set_actor_scale3d(unreal.Vector(1.0, 1.0, -1.0))
    counts["Spuren " + art] = counts.get("Spuren " + art, 0) + 1


def spur(mis, art, x, y, heading, stuecke, wander=0.12):
    for i in range(stuecke):
        nx, ny = x + math.cos(heading) * SPUR_LANG, y + math.sin(heading) * SPUR_LANG
        if not land(nx, ny) or ground(nx, ny) < 10.0 or slope(nx, ny, 2.0)[0] > 0.6:
            stuecke = i
            break
        decal(mis[(art, i == stuecke - 1)], (x + nx) / 2, (y + ny) / 2, math.degrees(heading), art)
        x, y = nx, ny
        heading += rng.uniform(-wander, wander)
    return stuecke


def schritte(mis, x, y, heading, n):
    """ein Mensch geht: einzelne Abdrücke, abwechselnd links und rechts"""
    form = rng.choice(("StiefelA", "StiefelB"))
    schritt = rng.uniform(0.66, 0.8)
    gesetzt = 0
    for i in range(n):
        if not land(x, y) or ground(x, y) < 10.0 or slope(x, y, 2.0)[0] > 0.5:
            break
        links = i % 2 == 0
        side = 1.0 if links else -1.0
        px, py = x - math.sin(heading) * side * 0.11, y + math.cos(heading) * side * 0.11
        aus = math.radians(rng.uniform(4.0, 10.0)) * side          # Fußspitze leicht nach außen
        # Ferse→Spitze liegt auf der lokalen Y-Achse des Decals, daher Gierwinkel = Laufrichtung − 90°
        decal(mis[(form, False)], px, py, math.degrees(heading + aus) - 90.0, "Mensch", (40.0, 19.0, 9.5), spiegel=links)
        gesetzt += 1
        x, y = x + math.cos(heading) * schritt, y + math.sin(heading) * schritt
        heading += rng.uniform(-0.04, 0.04)
    return gesetzt


def spuren(mis):
    n_m = 0
    stuecke = 0
    for w in D["wege"]:
        pts = w["points"]
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            seg = math.hypot(bx - ax, by - ay)
            if seg < 6.0 or rng.random() > 0.2 or n_m > 900:
                continue
            t = rng.uniform(0.0, 0.5)
            side = rng.choice((-1, 1))
            hd = math.atan2(by - ay, bx - ax) + (math.pi if rng.random() < 0.5 else 0.0)
            off = rng.uniform(4.5, 7.0) * side                    # neben dem festgetretenen Weg (9 m frei)
            px, py = ax + (bx - ax) * t - math.sin(hd) * off, ay + (by - ay) * t + math.cos(hd) * off
            if ground(px, py) > 12.0:
                if stuecke < 4:
                    log("Menschenspur ab {:.0f}/{:.0f}, {:.0f} m".format(px, py, ground(px, py)))
                n_m += schritte(mis, px, py, hd + rng.uniform(-0.15, 0.15), rng.randint(14, 34))
                stuecke += 1
    tiere = {"Hase": 0, "Fuchs": 0, "Kreatur": 0}
    grenze = {"Hase": 16, "Fuchs": 12, "Kreatur": 8}
    for x, y in scan(60.0):
        if not land(x, y) or rng.random() > 0.14:
            continue
        if ground(x, y) < 12.0 or slope(x, y, 4.0)[0] > 0.35:
            continue
        offen = [t for t in tiere if tiere[t] < grenze[t]]
        if not offen:
            break
        art = rng.choice(offen)
        if tiere[art] < 1:
            log("{}fährte ab {:.0f}/{:.0f}, {:.0f} m".format(art, x, y, ground(x, y)))
        wander = {"Hase": 0.35, "Fuchs": 0.1, "Kreatur": 0.18}[art]
        spur(mis, art, x, y, rng.uniform(0, 6.28), rng.randint(6, 20), wander)
        tiere[art] += 1
    log("Spuren: {} Abdrücke Menschen ({} Spuren), Tierfährten {}".format(n_m, stuecke, tiere))


# B5 Rippen und Monolithen
def landmarken(meshes):
    sites = []
    cands = []
    for x, y in scan(30.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        ok = all(free(x + dx, y + dy) and abs(ground(x + dx, y + dy) - h) < 4.0 for dx in (-24, 0, 24) for dy in (-24, 0, 24))
        if ok and 15.0 < h < 160.0:
            cands.append((rng.random(), x, y, h))
    cands.sort()
    for _, x, y, h in cands:
        if len(sites) >= 2:
            break
        if not far_from(sites, x, y, 600.0):
            continue
        sites.append((x, y))
        axis = rng.uniform(0, 180)
        a = math.radians(axis)
        ux, uy = math.cos(a), math.sin(a)                       # quer (die Rippen stehen sich gegenüber)
        vx, vy = -uy, ux                                        # entlang des Brustkorbs
        for i, k in enumerate((0.8, 1.0, 0.95, 0.8, 0.6)):
            along = (i - 2) * 9.0
            for side in (-1, 1):
                px, py = x + vx * along + ux * side * 18.0 * k, y + vy * along + uy * side * 18.0 * k
                yaw = axis + (180.0 if side > 0 else 0.0)
                spawn_mesh(meshes["Rippe"], px, py, ground(px, py) - 1.0, yaw, "Landmarken", "Gefrorene Rippe", k, roll=rng.uniform(-4, 4))
        for j in range(3):
            b = math.radians(axis + 90 + rng.uniform(-40, 40))
            r = rng.uniform(30, 42)
            mx, my = x + math.cos(b) * r * (1 if j % 2 else -1), y + math.sin(b) * r * (1 if j % 2 else -1)
            spawn_mesh(meshes[rng.choice(("Monolith_A", "Monolith_B"))], mx, my, ground(mx, my) - 0.5,
                       math.degrees(math.atan2(y - my, x - mx)) + 90.0, "Landmarken", "Monolith", rng.uniform(0.8, 1.2),
                       pitch=rng.uniform(-6, 6))
        # bläulicher Runenschein in der Mitte
        light = editor.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x * M, y * M, (h + 6.0) * M), unreal.Rotator(0, 0, 0))
        light.set_folder_path(FOLDER + "/Landmarken")
        light.set_actor_label("Runenschein")
        light.set_editor_property("tags", [unreal.Name(TAG)])
        light.light_component.set_editor_property("intensity", 300.0)
        light.light_component.set_light_color(unreal.LinearColor(0.35, 0.6, 1.0, 1.0))
        light.light_component.set_editor_property("attenuation_radius", 4500.0)
        mark(x, y, 50.0)
        log("Landmarke (Rippen) bei {:.0f}/{:.0f}, {:.0f} m".format(x, y, h))


# ---------------------------------------------------------------- Pflanzen aus dem Wurzelforst, winterlich
# Boris 05.12.2026 abends: die Megascans-Pflanzen des Wurzelforsts wiederverwenden, "mit etwas Schnee bedecken oder die
# Farbe etwas ändern und hier und da mal etwas einbauen". Ein eigenes Material: Farbe verwelkt und kalt, Schnee auf den
# Blattoberseiten; die Meshes bleiben die des Wurzelforsts (nur ein anderes Material je Instanzgruppe).
PFL = ROOT + "/Pflanzen"
MS = "/Game/Fab/Megascans/Plants/"
PFLANZEN = {   # Name: (Ordner, Code, Varianten, Welke 0-1, Ton)
    "Farn": ("Lady_Fern_wdvlditia/Raw/wdvlditia_tier_0", "wdvlditia", "ABCDEFGHI", 0.55, (0.78, 0.72, 0.6)),
    "Holunder": ("Elderberry_wfzobb2ia/Raw/wfzobb2ia_tier_0", "wfzobb2ia", "ACDEFG", 0.75, (0.7, 0.66, 0.6)),
    "Klette": ("Greater_Burdock_xh5pdgiqx/Raw/xh5pdgiqx_tier_0", "xh5pdgiqx", "ABCD", 0.85, (0.72, 0.62, 0.5)),
    "Sauerklee": ("Wood_Sorrel_wcwmchzja/Raw/wcwmchzja_tier_0", "wcwmchzja", "A", 0.35, (0.75, 0.8, 0.78)),
}


def pflanzen_material():
    assets.make_directory(PFL)
    path = PFL + "/M_SZ_PflanzeSchnee"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    mat = tools.create_asset("M_SZ_PflanzeSchnee", PFL, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("opacity_mask_clip_value", 0.33)
    for flag in ("used_with_instanced_static_meshes", "used_with_nanite"):
        mat.set_editor_property(flag, True)
    S = unreal.MaterialSamplerType

    def node(cls, x, y, **props):
        e = library.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def con(a, b, inp="", out=""):
        if not library.connect_material_expressions(a, out, b, inp):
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

    def lerp(a, b, al, x, y, oa="", ob=""):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        con(a, e, "A", oa)
        con(b, e, "B", ob)
        con(al, e, "Alpha")
        return e
    first = PFLANZEN["Farn"]
    t0 = "{}{}/Textures/T_{}_8K_".format(MS, first[0], first[1])
    farbe = node(unreal.MaterialExpressionTextureSampleParameter2D, -1600, 0, parameter_name="Farbe", texture=unreal.load_asset(t0 + "B"),
                 sampler_type=S.SAMPLERTYPE_COLOR)
    normal = node(unreal.MaterialExpressionTextureSampleParameter2D, -1600, 300, parameter_name="Normal",
                  texture=unreal.load_asset(t0 + "N"), sampler_type=S.SAMPLERTYPE_NORMAL)
    maske = node(unreal.MaterialExpressionTextureSampleParameter2D, -1600, 600, parameter_name="Maske",
                 texture=unreal.load_asset(t0 + "ORT"), sampler_type=S.SAMPLERTYPE_MASKS)
    # verwelkt: zur Graustufe hin, dann kalt-braun getönt
    grau = node(unreal.MaterialExpressionDesaturation, -1300, 0)
    con(farbe, grau, "", "RGB")
    con(scalar("Welke", 0.6, -1500, -100), grau, "Fraction")
    ton = node(unreal.MaterialExpressionVectorParameter, -1300, -250, parameter_name="Ton", default_value=unreal.LinearColor(0.75, 0.7, 0.6, 1))
    blatt = op(unreal.MaterialExpressionMultiply, -1100, 0, grau, ton)
    # Schnee auf allem, was nach oben zeigt (beidseitig), fleckig über den Windschnee
    pos = node(unreal.MaterialExpressionWorldPosition, -2200, 1700)
    xy = node(unreal.MaterialExpressionComponentMask, -2000, 1700, r=True, g=True, b=False, a=False)
    con(pos, xy)
    suv = op(unreal.MaterialExpressionDivide, -1800, 1700, xy, const(90.0, -2000, 1850))
    s_h = node(unreal.MaterialExpressionTextureSample, -1600, 1700, texture=unreal.load_asset(FAB_TEX + "/T_SZ_Schnee_Displacement"),
               sampler_type=S.SAMPLERTYPE_MASKS, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    con(suv, s_h, "UVs")
    vn = node(unreal.MaterialExpressionVertexNormalWS, -1800, 2000)
    nz = node(unreal.MaterialExpressionComponentMask, -1600, 2000, r=False, g=False, b=True, a=False)
    con(vn, nz)
    oben = op(unreal.MaterialExpressionMultiply, -1400, 2000, nz, node(unreal.MaterialExpressionTwoSidedSign, -1600, 2150))
    want = sat(op(unreal.MaterialExpressionMultiply, -1200, 2000,
                  op(unreal.MaterialExpressionSubtract, -1300, 2050, oben, scalar("SchneeHang", 0.25, -1500, 2300)), const(2.0, -1400, 2350)),
               -1050, 2000)
    rand = op(unreal.MaterialExpressionAdd, -900, 2000,
              op(unreal.MaterialExpressionSubtract, -1000, 2100, op(unreal.MaterialExpressionMultiply, -1100, 2100, want, const(1.4, -1200, 2200)),
                 const(0.7, -1100, 2250)),
              op(unreal.MaterialExpressionMultiply, -1100, 1750, s_h, const(0.7, -1200, 1850), "R", ""))
    amount = sat(op(unreal.MaterialExpressionMultiply, -800, 2000, rand, const(5.0, -900, 2150)), -700, 2000)
    amount = op(unreal.MaterialExpressionMultiply, -600, 2000, amount, scalar("Schnee", 0.8, -700, 2150))
    schnee = node(unreal.MaterialExpressionConstant3Vector, -800, 1500, constant=unreal.LinearColor(0.86, 0.89, 0.95, 1))
    blatt = op(unreal.MaterialExpressionMultiply, -900, 0, blatt, maske, "", "R")          # AO
    library.connect_material_property(lerp(blatt, schnee, amount, -300, 0), "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(lerp(maske, const(0.75, -500, 650), amount, -300, 600, "G", ""), "",
                                      unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(farbe, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    sss = op(unreal.MaterialExpressionMultiply, -900, 1200, blatt, maske, "", "B")
    sss = op(unreal.MaterialExpressionMultiply, -700, 1200, sss, const(0.6, -900, 1350))
    library.connect_material_property(lerp(sss, const(0.0, -600, 1350), amount, -400, 1200), "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    library.recompile_material(mat)
    assets.save_loaded_asset(mat, False)

    out = {}
    for name, (ordner, code, varianten, welke, ton_c) in PFLANZEN.items():
        tdir = "{}{}/Textures/T_{}_8K_".format(MS, ordner, code)
        p = PFL + "/MI_SZ_Winter_" + name
        mi = unreal.load_asset(p) if assets.does_asset_exist(p) else tools.create_asset(
            "MI_SZ_Winter_" + name, PFL, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(mi, mat)
        for param, k in (("Farbe", "B"), ("Normal", "N"), ("Maske", "ORT")):
            library.set_material_instance_texture_parameter_value(mi, param, unreal.load_asset(tdir + k))
        library.set_material_instance_scalar_parameter_value(mi, "Welke", welke)
        library.set_material_instance_vector_parameter_value(mi, "Ton", unreal.LinearColor(ton_c[0], ton_c[1], ton_c[2], 1))
        assets.save_loaded_asset(mi, False)
        meshes_v = [unreal.load_asset("{}{}/StaticMeshes/SM_{}_Var{}".format(MS, ordner, code, v)) for v in varianten]
        out[name] = ([m for m in meshes_v if m is not None], mi)
    return out


def pflanzen(arten):
    """im Wald dicht (Farn, Sauerklee, ab und zu Holunder), am Waldrand und an Hängen vereinzelt Klette und Holunder"""
    n = {}

    def setze(name, x, y, k):
        ms, mi = arten[name]
        instance(rng.choice(ms), x, y, ground(x, y) - 0.05, rng.uniform(0, 360), k, False, pitch=rng.uniform(-4, 4),
                 roll=rng.uniform(-4, 4), kind="Pflanzen", material=mi)
        n[name] = n.get(name, 0) + 1
    for x, y in scan(4.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        s, _ = slope(x, y, 3.0)
        if not (6.0 < h < 90.0) or s > 0.45:
            continue
        dens = 0.5 + 0.5 * math.sin(x * 0.013 + math.sin(y * 0.009) * 2.0) * math.cos(y * 0.011 + math.sin(x * 0.007))
        r = rng.random()
        if dens > 0.6:                                   # Waldboden
            if r < 0.22:
                for _ in range(rng.randint(1, 4)):       # Farngruppen
                    setze("Farn", x + rng.uniform(-1.5, 1.5), y + rng.uniform(-1.5, 1.5), rng.uniform(0.7, 1.2))
            elif r < 0.30:
                for _ in range(rng.randint(3, 8)):
                    setze("Sauerklee", x + rng.uniform(-1, 1), y + rng.uniform(-1, 1), rng.uniform(0.9, 1.5))
            elif r < 0.34:
                setze("Holunder", x, y, rng.uniform(0.8, 1.4))
        elif dens > 0.5 and h < 60.0:                    # Waldrand
            if r < 0.06:
                setze("Klette", x, y, rng.uniform(0.8, 1.3))
            elif r < 0.09:
                setze("Holunder", x, y, rng.uniform(0.7, 1.2))
            elif r < 0.13:
                setze("Farn", x, y, rng.uniform(0.6, 1.0))
        elif r < 0.008 and h < 45.0:                     # hier und da im offenen Schnee
            setze(rng.choice(("Klette", "Holunder")), x, y, rng.uniform(0.6, 1.0))
    log("Pflanzen: {}".format(n))


def main():
    meshes = import_all()
    if os.environ.get("VAEL_NUR_IMPORT"):
        return
    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))
    old = [a for a in editor.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    # Im Commandlet löscht das Speichern die externen Actor-Pakete zerstörter Actors nicht: bis 05.12.2026 lag die Landschaft
    # nach jedem Lauf einmal mehr im Level (383 Felsnadeln statt 54, 6000 Spur-Decals). Die Dateien werden darum nach dem
    # Speichern selbst entfernt.
    content = os.path.join(PROJECT, "Content")
    old_files = []
    for actor in old:
        package = actor.get_outermost().get_name()
        if package.startswith("/Game/__ExternalActors__/"):
            old_files.append(os.path.join(content, package[len("/Game/"):] + ".uasset"))
        editor.destroy_actor(actor)
    log("{} alte Actors entfernt ({} externe Pakete)".format(len(old), len(old_files)))
    build_blocked()
    landmarken(meshes)
    eis(meshes)
    felsnadeln(meshes)
    felsgrate(meshes)
    treppen(meshes)
    klippen()
    wald(meshes)
    baumschnee()
    pflanzen(pflanzen_material())
    spuren(spuren_materialien())
    flush_cells(world)
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    left = [f for f in old_files if os.path.exists(f)]
    for f in left:
        os.remove(f)
    log("{} verwaiste Actor-Dateien gelöscht".format(len(left)))
    log("fertig: {}".format(counts))


main()
