# Baut die zehn Saatpflanzen der Sturmzinnen (Lore-Bibel, Herbarium "Sturmzinnen und Eisenschlund", Tripo-Modelle vom
# 01.12.2026) ins Spiel: Material, Modelle und ihre Plätze in L_Vael.
#
# - M_SZ_Pflanze: gemeinsames Material aller zehn. Die Tripo-Textur, dazu zwei Farbmasken (A, B): Teile, deren Farbe in
#   eine Richtung zeigt (z. B. Rot minus Blau für die rosa Knospen im blauen Eis), leuchten in ihrer Glutfarbe, pulsieren
#   langsam und flackern auf Wunsch (Blitz, Flammen). Maske A kann außerdem glänzen (Porzellan) oder metallisch werden
#   (Goldschnitt). "Toenung" färbt das ganze Bild (Schweigedorn zurück zur Aubergine). "Schatten" (0-1) ist für die
#   Schattenformen vorbereitet: schwarzviolett mit rotem Glühen. Die Pflanze wiegt sich, oben mehr als unten (WPO).
#   "GlutStaerke" setzt AVaelHarvestable (0 gepflückt, nachts stärker).
# - MI_SZ_<Name> je Pflanze mit ihren Masken und Farben (PLANTS unten), auf SM_<Name> (und SM_<Name>_Fels), LODs,
#   Texturen 2K außer der Normalen.
# - Plätze: jede Pflanze in ihrer Zone des Herbariums als AVaelHarvestable mit DA_Harvest_<Name>, in kleinen Gruppen, nie
#   auf Wegen, an Lagern, im Kratersee oder an steilen Hängen. Blitzbart und Kliffsegel wachsen an jedem dritten Platz noch
#   auf ihrem Fels (Variante SM_<Name>_Fels). Der Schweigedorn steht am Seherpfad hinauf zum Seherturm des Ordens (die
#   Pilgerstiege ist noch kein Ort der Karte; meine Deutung) und ist nur bei Verderbnis über 70 % da, die Firnglut welkt
#   über 30 %. Das Sturmauge wächst einmal, am Tränenkanal.
# Alles trägt den Tag "VaelSZPflanzen" (Ordner "Sturmzinnen/Pflanzen/<Name>"); ein neuer Lauf ersetzt nur das.
#
# Mit geschlossenem Editor, nach dem Import (Tools/Kreaturenfabrik/unreal/vael_kreatur_import.py für jede Pflanze),
# CreateMaterialAssets.py, CreateHarvestableAssets.py und CreateCompendiumAssets.py:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSturmzinnenPflanzen.py" -AllowCommandletRendering -unattended -nosplash
#   VAEL_NUR_MATERIAL=1   baut nur die Materialien, setzt nichts

import array
import json
import math
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
REQUISITEN = "/Game/Vael/Requisiten/Sturmzinnen"
MASTER = REQUISITEN + "/M_SZ_Pflanze"
TAG = "VaelSZPflanzen"
FOLDER = "Sturmzinnen/Pflanzen"
M = 100.0
SEED = 1201

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
rng = random.Random(SEED)
notes = []


def log(message):
    unreal.log_warning("[SZPflanzen] " + message)


def lin(hex_code, strength=1.0):
    def one(c):
        v = int(c, 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(one(hex_code[0:2]) * strength, one(hex_code[2:4]) * strength, one(hex_code[4:6]) * strength, 1.0)


# ---------------------------------------------------------------- Die zehn Pflanzen
# mask: (weights r, g, b), threshold, softness - in linear colour, tested on the textures (masks preview in the night log)
# glow: colour, strength; pulse: speed (turns per s), share; flicker: share; gloss/metal: on mask A
PLANTS = {
    "Raureifdorn": {"zone": "hoerner", "places": 11, "group": (2, 4), "spread": 6.0,
                    "a": ((1, 0, -1), 0.05, 0.15), "glow_a": ("ffb0c8", 6.0), "pulse": (0.12, 0.3),
                    "b": ((0.333, 0.333, 0.333), 0.75, 0.15), "glow_b": ("cfe8ff", 0.25), "gloss_a": 0.0, "sway": 0.8},
    "Blitzbart": {"zone": "kiefer", "places": 11, "group": (2, 4), "spread": 6.0, "rock": True,
                  "a": ((0.333, 0.333, 0.333), 0.82, 0.1), "glow_a": ("d8f0ff", 5.0), "flicker": 0.6, "pulse": (0.3, 0.2),
                  "b": ((-0.5, 0.2, 0.6), 0.25, 0.2), "glow_b": ("9ad8ff", 0.6), "sway": 1.6},
    "Kliffsegel": {"zone": "kueste", "places": 9, "group": (1, 3), "spread": 5.0, "rock": True,
                   "a": ((1, 0, -1), 0.3, 0.2), "glow_a": ("ffd060", 1.0), "pulse": (0.1, 0.25), "sway": 5.0, "sway_speed": 0.55},
    "Glasurbluete": {"zone": "akademie", "places": 9, "group": (2, 4), "spread": 4.0,
                     "a": ((1, -1, 0), 0.15, 0.2), "glow_a": ("ffb0b8", 0.12), "gloss_a": 0.12, "gloss_share": 0.85,
                     "b": ((0, 1, -1), 0.3, 0.2), "glow_b": ("ffd070", 1.5), "tint": "fff0f0", "sway": 1.2},
    "Orgelrohr": {"zone": "kiefer", "places": 6, "group": (1, 3), "spread": 5.0,
                  "a": ((1, 0, -1), 0.15, 0.2), "glow_a": ("ff5a48", 4.0), "pulse": (0.18, 0.35), "sway": 1.4},
    "Buecherschwamm": {"zone": "akademie", "places": 7, "group": (1, 3), "spread": 3.0,
                       "a": ((0.5, 0.5, -1), 0.36, 0.1), "glow_a": ("ffcc66", 0.08), "metal_a": 0.6, "gloss_a": 0.35,
                       "gloss_share": 0.5, "pulse": (0.08, 0.4), "sway": 0.3},
    "Firnlilie": {"zone": "hoerner", "places": 6, "group": (1, 3), "spread": 5.0,
                  "a": ((1, -1, 0), 0.08, 0.12), "glow_a": ("ff6ab4", 8.0), "pulse": (0.1, 0.35),
                  "sway": 2.2, "sway_speed": 0.4},   # aurora on the bells: a mask for it caught the leaves too (later)
    "Firnglut": {"zone": "hoerner", "places": 4, "group": (1, 1), "spread": 0.0,
                 "a": ((1, 0, -1), 0.4, 0.3), "glow_a": ("ff7a30", 1.2), "flicker": 0.35, "pulse": (0.25, 0.2),
                 "b": ((0, 1, -1), 0.45, 0.2), "glow_b": ("ffd060", 2.5), "sway": 0.6},
    "Schweigedorn": {"zone": "pilger", "places": 4, "group": (1, 2), "spread": 3.0,
                     "a": ((1, -0.5, -0.5), 0.18, 0.15), "glow_a": ("c01030", 1.2), "pulse": (0.07, 0.5),
                     "tint": "c8a0c8", "sway": 0.9, "sway_speed": 0.25},
    "Sturmauge": {"zone": "traenen", "places": 1, "group": (1, 1), "spread": 0.0,
                  "a": ((1, 0, -1), 0.25, 0.15), "glow_a": ("ffc830", 10.0), "pulse": (0.2, 0.25),
                  "b": ((0.333, 0.333, 0.333), 0.72, 0.1), "glow_b": ("c8e4ff", 6.0), "flicker": 0.8, "sway": 1.2},
}


# ---------------------------------------------------------------- Material

class Graph:
    """Places material nodes in columns and checks every link (as in BuildHarzkolben.py)"""

    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, expression_class, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = library.create_material_expression(self.material, expression_class, -300 * column, 140 * row)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def link(self, source, target, target_input="", source_output=""):
        if not library.connect_material_expressions(source, source_output, target, target_input):
            notes.append("link failed: {} -> {}.{}".format(source.get_name(), target.get_name(), target_input))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def vector(self, name, value, column):
        return self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name, default_value=value)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def op(self, expression_class, column, a, b):
        expression = self.node(expression_class, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression

    def one(self, expression_class, column, a):
        expression = self.node(expression_class, column)
        self.link(a, expression)
        return expression

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(self, column, a, b):
        return self.op(unreal.MaterialExpressionSubtract, column, a, b)

    def div(self, column, a, b):
        return self.op(unreal.MaterialExpressionDivide, column, a, b)

    def maxi(self, column, a, b):
        return self.op(unreal.MaterialExpressionMax, column, a, b)

    def dot(self, column, a, b):
        return self.op(unreal.MaterialExpressionDotProduct, column, a, b)

    def append(self, column, a, b):
        return self.op(unreal.MaterialExpressionAppendVector, column, a, b)

    def lerp(self, column, a, b, alpha):
        expression = self.node(unreal.MaterialExpressionLinearInterpolate, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        self.link(alpha, expression, "Alpha")
        return expression

    def mask(self, source, column, r=True, g=True, b=True):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=False)
        self.link(source, expression)
        return expression

    def saturate(self, source, column):
        return self.one(unreal.MaterialExpressionSaturate, column, source)

    def sine(self, source, column):
        return self.one(unreal.MaterialExpressionSine, column, source)

    def texture(self, name, column, sampler):
        return self.node(unreal.MaterialExpressionTextureSampleParameter2D, column, parameter_name=name, sampler_type=sampler,
                         texture=unreal.load_asset(DEFAULT_TEXTURES[sampler]))

    def to_world(self, local, column):
        expression = self.node(unreal.MaterialExpressionTransform, column,
                               transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                               transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        self.link(local, expression)
        return expression


S = unreal.MaterialSamplerType
DEFAULT_TEXTURES = {
    S.SAMPLERTYPE_COLOR: "/Engine/EngineResources/DefaultTexture",
    S.SAMPLERTYPE_NORMAL: "/Engine/EngineMaterials/DefaultNormal",
    # linear samplers need linear defaults (creature-factory gotcha)
    S.SAMPLERTYPE_LINEAR_COLOR: "/Engine/ArtTools/RenderToTexture/Textures/127grey",
}


def fresh_material(path):
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
        return material
    folder, name = path.rsplit("/", 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def build_master():
    material = fresh_material(MASTER)
    material.set_editor_property("two_sided", True)
    g = Graph(material)

    picture = g.texture("BaseColor", 12, S.SAMPLERTYPE_COLOR)
    rgb = g.mask(picture, 11)
    tint = g.mul(10, rgb, g.vector("Toenung", unreal.LinearColor(1, 1, 1, 1), 11))

    # Two colour masks: dot(colour, weights) above a threshold, soft edge
    def colour_mask(letter, column):
        weights = g.vector("Maske" + letter, unreal.LinearColor(0, 0, 0, 0), column + 2)
        raw = g.sub(column + 1, g.dot(column + 2, rgb, g.mask(weights, column + 3)), g.scalar("Schwelle" + letter, 1.0, column + 2))
        return g.saturate(g.div(column, raw, g.scalar("Weich" + letter, 0.15, column + 1)), column - 1)

    mask_a = colour_mask("A", 8)
    mask_b = colour_mask("B", 8)

    # Shadow form: black-violet body, red glow
    shadow = g.scalar("Schatten", 0.0, 9)
    tone_a = g.lerp(7, tint, g.mul(8, tint, g.vector("TonA", unreal.LinearColor(1, 1, 1, 1), 9)), mask_a)
    base = g.lerp(6, tone_a, g.mul(7, tone_a, g.vector("Schattenfarbe", lin("3a1f48"), 8)), shadow)
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    normal_map = g.texture("Normal", 3, S.SAMPLERTYPE_NORMAL)
    library.connect_material_property(normal_map, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough_map = g.mask(g.texture("Roughness", 5, S.SAMPLERTYPE_LINEAR_COLOR), 4, g=False, b=False)
    rough = g.lerp(3, rough_map, g.scalar("GlanzA", 0.2, 4), g.mul(4, mask_a, g.scalar("GlanzAnteil", 0.0, 5)))
    library.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal_map = g.mask(g.texture("Metallic", 5, S.SAMPLERTYPE_LINEAR_COLOR), 4, g=False, b=False)
    metal = g.maxi(3, metal_map, g.mul(4, mask_a, g.scalar("MetallA", 0.0, 5)))
    library.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    # Pulse and flicker, every plant in its own rhythm (Sine counts whole turns)
    place = g.node(unreal.MaterialExpressionObjectPositionWS, 10)
    seed = g.mul(8, g.add(9, g.mask(place, 9, g=False, b=False), g.mask(place, 9, r=False, b=False)), g.const(0.0013, 9))
    time = g.node(unreal.MaterialExpressionTime, 10)
    pulse_phase = g.add(6, g.mul(7, time, g.scalar("PulsTempo", 0.15, 8)), seed)
    pulse = g.add(4, g.const(1.0, 5), g.mul(5, g.sine(pulse_phase, 6), g.scalar("PulsAnteil", 0.25, 6)))
    flick_a = g.sine(g.add(7, g.mul(8, time, g.const(3.7, 9)), seed), 6)
    flick_b = g.sine(g.add(7, g.mul(8, time, g.const(1.13, 9)), g.mul(8, seed, g.const(3.0, 9))), 6)
    flick = g.saturate(g.add(4, g.const(1.0, 6), g.mul(5, g.mul(6, flick_a, flick_b), g.mul(6, g.scalar("Flackern", 0.0, 7), g.const(1.6, 7)))), 3)
    life = g.mul(2, g.mul(3, pulse, flick), g.scalar("GlutStaerke", 1.0, 4))

    red = g.vector("Schattenglut", lin("ff1a2a"), 6)
    colour_a = g.lerp(4, g.vector("GlutfarbeA", lin("ffffff"), 5), red, shadow)
    colour_b = g.lerp(4, g.vector("GlutfarbeB", lin("ffffff"), 5), red, shadow)
    glow_a = g.mul(3, g.mul(4, colour_a, mask_a), g.scalar("GlutA", 0.0, 5))
    glow_b = g.mul(3, g.mul(4, colour_b, mask_b), g.scalar("GlutB", 0.0, 5))
    emissive = g.mul(1, g.add(2, glow_a, glow_b), life)
    library.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Sway: more the higher up (share of the model height), two slow sines
    local_z = g.mask(g.node(unreal.MaterialExpressionLocalPosition, 9), 8, r=False, g=False)
    share = g.saturate(g.div(7, local_z, g.scalar("Hoehe", 150.0, 8)), 6)
    amount = g.mul(4, g.mul(5, share, share), g.scalar("Schwanken", 1.0, 5))
    sway_phase = g.add(5, g.mul(6, time, g.scalar("SchwankTempo", 0.35, 7)), seed)
    sway = g.append(2, g.append(3, g.sine(sway_phase, 4), g.sine(g.mul(5, sway_phase, g.const(0.7, 6)), 4)), g.const(0.0, 3))
    library.connect_material_property(g.to_world(g.mul(1, sway, amount), 1), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def plant_instance(name, plan, master, height):
    folder = "{}/{}".format(REQUISITEN, name)
    path = "{}/MI_SZ_{}".format(folder, name)
    mi = unreal.load_asset(path) if assets.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "MI_SZ_" + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, master)
    for kind, param in (("basecolor", "BaseColor"), ("normal", "Normal"), ("roughness", "Roughness"), ("metallic", "Metallic")):
        texture = unreal.load_asset("{}/T_{}_{}".format(folder, name, kind))
        if texture is None:
            notes.append("missing texture T_{}_{}".format(name, kind))
            continue
        library.set_material_instance_texture_parameter_value(mi, param, texture)
    scalars = {"Hoehe": height, "Schwanken": plan.get("sway", 1.0), "SchwankTempo": plan.get("sway_speed", 0.35),
               "Flackern": plan.get("flicker", 0.0), "GlanzA": plan.get("gloss_a", 0.2), "GlanzAnteil": plan.get("gloss_share", 0.0),
               "MetallA": plan.get("metal_a", 0.0)}
    if "pulse" in plan:
        scalars["PulsTempo"], scalars["PulsAnteil"] = plan["pulse"]
    vectors = {"Toenung": lin(plan.get("tint", "ffffff")), "TonA": lin(plan.get("tone_a", "ffffff"))}
    for letter in ("a", "b"):
        if letter not in plan:
            scalars["Glut" + letter.upper()] = 0.0
            continue
        weights, threshold, soft = plan[letter]
        vectors["Maske" + letter.upper()] = unreal.LinearColor(weights[0], weights[1], weights[2], 0.0)
        scalars["Schwelle" + letter.upper()] = threshold
        scalars["Weich" + letter.upper()] = soft
        colour, strength = plan["glow_" + letter]
        vectors["Glutfarbe" + letter.upper()] = lin(colour)
        scalars["Glut" + letter.upper()] = strength
    for key, value in scalars.items():
        library.set_material_instance_scalar_parameter_value(mi, key, float(value))
    for key, value in vectors.items():
        library.set_material_instance_vector_parameter_value(mi, key, value)
    assets.save_loaded_asset(mi, False)
    return mi


def lighten(mesh, folder, name):
    """LODs for the far ones, textures at 2K except the normal map, the material on every slot"""
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    if subsystem.get_lod_count(mesh) < 3:
        options = unreal.StaticMeshReductionOptions()
        options.set_editor_property("auto_compute_lod_screen_size", False)
        settings = []
        for percent, screen in ((1.0, 1.0), (0.35, 0.3), (0.1, 0.1)):
            setting = unreal.StaticMeshReductionSettings()
            setting.set_editor_property("percent_triangles", percent)
            setting.set_editor_property("screen_size", screen)
            settings.append(setting)
        options.set_editor_property("reduction_settings", settings)
        subsystem.set_lods(mesh, options)
    for kind in ("basecolor", "roughness", "metallic"):
        picture = unreal.load_asset("{}/T_{}_{}".format(folder, name, kind))
        if picture is not None and picture.get_editor_property("max_texture_size") != 2048:
            picture.set_editor_property("max_texture_size", 2048)
            assets.save_loaded_asset(picture, False)


def build_materials():
    master = build_master()
    meshes = {}
    for name, plan in PLANTS.items():
        folder = "{}/{}".format(REQUISITEN, name)
        mesh = unreal.load_asset("{}/SM_{}".format(folder, name))
        if mesh is None:
            notes.append("SM_{} missing, run the import first".format(name))
            continue
        bounds = mesh.get_bounding_box()
        height = max(bounds.max.z - bounds.min.z, 10.0)
        mi = plant_instance(name, plan, master, height)
        variants = [mesh]
        rock = unreal.load_asset("{}/SM_{}_Fels".format(folder, name)) if plan.get("rock") else None
        if rock is not None:
            variants.append(rock)
        for model in variants:
            lighten(model, folder, name)
            slots = list(model.get_editor_property("static_materials"))
            for slot in slots:
                slot.set_editor_property("material_interface", mi)
            model.set_editor_property("static_materials", slots)
            assets.save_loaded_asset(model, False)
        meshes[name] = variants
        log("{}: MI_SZ_{}, {:.0f} cm, {} Modell(e)".format(name, name, height, len(variants)))
    return meshes


def set_rock_variants(meshes):
    """Blitzbart and Kliffsegel: every third place grows on its rock (Variants of the harvest data)"""
    for name, variants in meshes.items():
        if len(variants) < 2:
            continue
        data = unreal.load_asset("/Game/Vael/Nature/DA_Harvest_" + name)
        if data is None:
            notes.append("DA_Harvest_{} missing".format(name))
            continue
        entries = []
        for model in (variants[0], variants[0], variants[1]):
            entry = unreal.VaelHarvestVariant()
            entry.set_editor_property("mesh", model)
            entries.append(entry)
        data.set_editor_property("variants", entries)
        assets.save_loaded_asset(data, False)


# ---------------------------------------------------------------- Plätze

with open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8") as f:
    D = json.load(f)
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
heights = array.array("H")
heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())


def ground_at(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def slope(x, y):
    dx = ground_at(x + 2.0, y) - ground_at(x - 2.0, y)
    dy = ground_at(x, y + 2.0) - ground_at(x, y - 2.0)
    return math.hypot(dx, dy) / 4.0


PATHS = [[(p[0], p[1]) for p in w["points"]] for w in D["wege"]]
CAMPS = [(p["x"], p["y"]) for p in D["lager"].values()]
PLACES = {k: (p["x"], p["y"]) for k, p in D["orte"].items()}
EYE = (D["auge"]["x"], D["auge"]["y"], D["auge"]["radius"])


def path_distance(x, y):
    best = 1e9
    for line in PATHS:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            dx, dy = bx - ax, by - ay
            t = min(max(((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-6), 0.0), 1.0)
            best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best


def place_named(fragment):
    return next(p for k, p in PLACES.items() if fragment in k)


def in_zone(zone, x, y):
    """The zones of the Herbarium on the map of Tools/Welt/sturmzinnen_welt.py (world metres, X north, Y east)"""
    if zone == "hoerner":       # the rising north-east: Hornbiwak, Eispfad, glacier, below the summits
        return x > 4180.0 and y > 4880.0 and ground_at(x, y) < 160.0
    if zone == "kiefer":        # high cliffs in the south and west: Kliffhütte, Zahnreihe, Blitzfeld, Wetterwarte
        return x < 3620.0 and 4150.0 < y < 5450.0
    if zone == "kueste":        # the same cliffs, but right at their edge where the wind comes off the sea
        if not in_zone("kiefer", x, y):
            return False
        return min(ground_at(x + dx, y + dy) for dx, dy in ((-60, 0), (0, -60), (0, 60), (-45, -45), (-45, 45))) < 2.0
    if zone == "akademie":      # crater rim of the Auge and the Akademie, down to the Archiv im Fels
        ex, ey, r = EYE
        d = math.hypot(x - ex, y - ey)
        archive = place_named("Archiv")
        return (r + 25.0 < d < r + 150.0 and y > ey - 60.0) or math.hypot(x - archive[0], y - archive[1]) < 90.0
    if zone == "pilger":        # along the Seherpfad up to the Seherturm des Ordens
        line = next(w for w in D["wege"] if w["name"] == "Seherpfad")["points"]
        best = min(math.hypot(x - p[0], y - p[1]) for p in line)
        return 6.0 < best < 25.0 and x > 3950.0
    if zone == "traenen":       # the Tränenkanal of the Auge
        tear = place_named("nenkanal")
        return math.hypot(x - tear[0], y - tear[1]) < 30.0
    return False


def free(x, y, taken, spacing):
    if ground_at(x, y) < 3.0 or slope(x, y) > 0.55:
        return False
    ex, ey, r = EYE
    if math.hypot(x - ex, y - ey) < r + 12.0:
        return False
    if any(math.hypot(x - cx, y - cy) < 28.0 for cx, cy in CAMPS):
        return False
    if path_distance(x, y) < 5.0:
        return False
    return all(math.hypot(x - a, y - b) > spacing for a, b in taken)


def trace_ground(world, x, y):
    """Exact ground and a check that nothing stands there (houses, towers, rocks): only the landscape counts"""
    top, bottom = unreal.Vector(x * M, y * M, 600.0 * M), unreal.Vector(x * M, y * M, -100.0 * M)
    hit = unreal.SystemLibrary.line_trace_single(world, top, bottom, unreal.TraceTypeQuery.ECC_VISIBILITY, True, [],
                                                 unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    values = hit.to_tuple()
    if not values[0]:
        return None
    actor = values[9] if len(values) > 9 else None
    if actor is not None and not isinstance(actor, unreal.LandscapeProxy):
        return False
    return values[4].z / M


def spots(world, name, plan, taken_all):
    zone = plan["zone"]
    xs = (2902.0, 4800.0)
    ys = (3767.0, 6000.0)
    groups, taken, tries = [], [], 0
    spacing = 35.0 if zone in ("akademie", "pilger") else 50.0     # metres between two places of one kind
    while len(groups) < plan["places"] and tries < 60000:
        tries += 1
        x, y = rng.uniform(*xs), rng.uniform(*ys)
        if not in_zone(zone, x, y) or not free(x, y, taken + taken_all, spacing if len(taken) else 0.0):
            continue
        z = trace_ground(world, x, y)
        if z is False:
            continue
        group = [(x, y, ground_at(x, y) if z is None else z)]
        for _ in range(rng.randint(*plan["group"]) - 1):
            for _ in range(15):
                a, d = rng.uniform(0.0, 2.0 * math.pi), rng.uniform(plan["spread"] * 0.4, plan["spread"])
                gx, gy = x + math.cos(a) * d, y + math.sin(a) * d
                if not free(gx, gy, [], 0.0) or any(math.hypot(gx - p[0], gy - p[1]) < 1.6 for p in group):
                    continue
                gz = trace_ground(world, gx, gy)
                if gz is False:
                    continue
                group.append((gx, gy, ground_at(gx, gy) if gz is None else gz))
                break
        groups.append(group)
        taken.append((x, y))
    taken_all.extend((x, y) for x, y in taken)
    return groups, tries


def place_all():
    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
        log("{} Actor-Beschreibungen geladen".format(len(descs)))
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))

    old = [a for a in actors.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        actors.destroy_actor(actor)
    log("{} alte Pflanzen entfernt".format(len(old)))

    taken_all, report = [], {}
    for name, plan in PLANTS.items():
        data = unreal.load_asset("/Game/Vael/Nature/DA_Harvest_" + name)
        if data is None:
            notes.append("DA_Harvest_{} missing, run CreateHarvestableAssets.py".format(name))
            continue
        groups, tries = spots(world, name, plan, taken_all)
        count = 0
        for gi, group in enumerate(groups):
            for pi, (x, y, z) in enumerate(group):
                actor = actors.spawn_actor_from_class(unreal.VaelHarvestable, unreal.Vector(x * M, y * M, z * M - 4.0),
                                                      unreal.Rotator(0.0, 0.0, rng.uniform(0.0, 360.0)))
                actor.set_editor_property("data", data)
                actor.set_folder_path("{}/{}".format(FOLDER, name))
                actor.set_actor_label("{}_{:02d}_{}".format(name, gi + 1, pi + 1))
                actor.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelNatur")])
                count += 1
        report[name] = (len(groups), count, tries, groups[0][0] if groups else None)

    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    for name, (places, count, tries, first) in report.items():
        where = "erster Platz {:.0f} / {:.0f} / {:.0f} m".format(*first) if first else "kein Platz gefunden"
        log("{}: {} Plätze, {} Pflanzen ({} Versuche), {}".format(name, places, count, tries, where))


def main():
    meshes = build_materials()
    set_rock_variants(meshes)
    if os.environ.get("VAEL_NUR_MATERIAL") != "1":
        place_all()
    for note in notes:
        log("NOTE " + note)
    log("fertig")


main()
