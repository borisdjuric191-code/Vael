# The eight fairies of the Hain (Lore-Bibel, tab Feenwesen) in Unreal, and at the Urbaum of L_Wurzelforst_Blockout.
#
# Before: per fairy in C:/Projekte/Vael_Quellen/<Name> (requisite.json, 02_tripo/<Name>.fbx):
#   blender -b --factory-startup -P Tools/Kreaturenfabrik/blender/vael_kreatur_aufbereiten.py -- requisite <Ordner>
#   blender -b --factory-startup -P Tools/Kreaturenfabrik/blender/vael_feen_takt.py -- <Ordner>
# This script then
# - imports each 04_export/SM_<Name>.fbx to /Game/Vael/Requisiten/Feen/<Name> (vael_kreatur_import.importiere_requisite),
# - builds the material M_Vael_Fee: the Tripo picture made matt (Tripo roughness is glossy like plastic), wings and legs
#   bent by World Position Offset from the UV map "Takt" and the custom data of the instances (no skeleton, as the
#   Ragwurzfee), a glow from custom data 4; one instance MI_Fee_<Name> per fairy with the hinges from 03_analyse/takt.json,
# - places them around the Urbaum: Kleelinge as swarms, Laternenfeen and Rosenmantis as small flocks (AVaelFairyFlock),
#   the larger ones alone with their gesture (AVaelHainFairy). The Hainälteste lives only in the refugium L_Urbaum
#   (BuildUrbaumRefugium.py), hidden there until the refugium of the Urbaum reaches stage 2 (Akt II).
# Everything it places is tagged HainFeen (Outliner folder Wurzelforst/3_Ewiger_Hain/Feen); rerunning replaces only that.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildHainFeen.py" -unattended -nosplash
#   (add " nur-assets" inside the script argument to skip the placing, " ziel=<level path>" to place into another level)

import json
import math
import os
import random
import sys

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "Tools", "Kreaturenfabrik", "unreal"))
import vael_kreatur_import  # noqa: E402

SOURCES = os.path.join(os.path.dirname(ROOT), "Vael_Quellen")
ASSETS = "/Game/Vael/Requisiten/Feen"
MATERIAL_PATH = ASSETS + "/M_Vael_Fee"
LEVEL_PATH = "/Game/Vael/Maps/L_Wurzelforst_Blockout"
TAG = "HainFeen"
FOLDER = "Wurzelforst/3_Ewiger_Hain/Feen"
SEED = 8

# name, kind, how many places, settings
FAIRIES = {
    "Kleeling": {"art": "schwarm", "orte": 3, "anzahl": (7, 10), "fliegen": 200.0, "schlag": (12.0, 18.0), "hoehen": (40.0, 230.0), "radius": 550.0},
    "Laternenfee": {"art": "schar", "orte": 2, "anzahl": (2, 2), "fliegen": 110.0, "schlag": (4.0, 7.0), "hoehen": (160.0, 420.0), "radius": 800.0, "schwenken": 16.0,
                    "leuchten": 1.0, "licht": 8.0, "licht_ort": (4.7, 2.4, 12.0)},
    "Rosenmantis": {"art": "schar", "orte": 2, "anzahl": (3, 3), "fliegen": 280.0, "schlag": (14.0, 20.0), "hoehen": (60.0, 220.0), "radius": 450.0},
    "Welkblatt": {"art": "geste", "orte": 2, "geste": "LEAF_HIDE"},
    "Fuehlermotte": {"art": "geste", "orte": 2, "geste": "SHIVER"},
    "Pfauenauge": {"art": "geste", "orte": 2, "geste": "EYE_SPOTS"},
    "Schleierfee": {"art": "geste", "orte": 2, "geste": "VEIL_GLOW", "schweben": 35.0, "licht": 25.0, "tropfen": "/Game/Vael/Wurzelforst/Blockout/Materialien/MI_WF_Feenlicht"},
    # the Hainälteste lives only once, on floor 4 of the refugium (BuildUrbaumRefugium.py), not at the open-world Urbaum
    "Hainaelteste": {"art": "geste", "orte": 0, "geste": "ELDER_SPREAD", "stufe": 2},
}
FERN_HOVER = 140.0  # cm the larger fairies float over the ferns at the Urbaum of the open world
RING = (9.0, 14.0)   # m from the trunk axis (the tree stands at half size: trunk 3 m, roots to 12 m)

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng = random.Random(SEED)
notes = []
WORLD = [None]


def log(message):
    unreal.log_warning("[BuildHainFeen] " + message)


class Graph:
    """Places material nodes in columns and checks every link (as in BuildFeenragwurz.py)"""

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

    def maximum(self, column, a, b):
        return self.op(unreal.MaterialExpressionMax, column, a, b)

    def append(self, column, a, b):
        return self.op(unreal.MaterialExpressionAppendVector, column, a, b)

    def mask(self, source, column, r=True, g=True, b=True):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=False)
        self.link(source, expression)
        return expression

    def lerp(self, a, b, alpha, column):
        expression = self.node(unreal.MaterialExpressionLinearInterpolate, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        self.link(alpha, expression, "Alpha")
        return expression

    def saturate(self, source, column):
        return self.one(unreal.MaterialExpressionSaturate, column, source)

    def sine(self, source, column):
        return self.one(unreal.MaterialExpressionSine, column, source)

    def cosine(self, source, column):
        return self.one(unreal.MaterialExpressionCosine, column, source)

    def texture(self, name, column, sampler, default):
        return self.node(unreal.MaterialExpressionTextureSampleParameter2D, column, parameter_name=name,
                         sampler_type=sampler, texture=unreal.load_asset(default))

    def to_world(self, local, column):
        expression = self.node(unreal.MaterialExpressionTransform, column,
                               transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                               transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        self.link(local, expression)
        return expression


def fresh_material(path):
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
        return material
    folder, name = path.rsplit("/", 1)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def build_material():
    material = fresh_material(MATERIAL_PATH)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("used_with_static_lighting", True)
    g = Graph(material)
    linear = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
    first = ASSETS + "/Kleeling/T_Kleeling_"

    # Picture: Tripo colour; roughness lifted to at least RauMin, metal damped (both read like plastic in the game)
    color = g.mask(g.texture("Farbe", 6, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, first + "basecolor"), 5)
    color = g.mul(4, color, g.scalar("Helligkeit", 1.0, 5))
    library.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    normal_map = g.texture("Normalen", 4, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, first + "normal")
    library.connect_material_property(normal_map, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = g.mask(g.texture("Rauheit", 6, linear, first + "roughness"), 5, g=False, b=False)
    library.connect_material_property(g.maximum(3, rough, g.scalar("RauMin", 0.62, 4)), "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal = g.mask(g.texture("Metall", 6, linear, first + "metallic"), 5, g=False, b=False)
    library.connect_material_property(g.mul(3, metal, g.scalar("MetallAnteil", 0.25, 4)), "", unreal.MaterialProperty.MP_METALLIC)
    # Glow: custom data 4 times the colour; NurWarm = 1 lights only warm (orange) parts like a lantern
    custom = [g.node(unreal.MaterialExpressionPerInstanceCustomData, 15, data_index=i, const_default_value=0.0) for i in range(5)]
    red = g.mask(color, 5, g=False, b=False)
    blue = g.mask(color, 5, r=False, g=False)
    warm = g.saturate(g.sub(4, g.mul(5, g.sub(6, red, blue), g.const(4.0, 6)), g.const(0.4, 6)), 4)
    glow_mask = g.lerp(g.const(1.0, 4), warm, g.scalar("NurWarm", 0.0, 4), 3)
    glow = g.mul(2, g.mul(3, color, glow_mask), g.mul(3, custom[4], g.scalar("Leuchtkraft", 4.0, 4)))
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Movement, all in cm of the mesh (it looks along +Y, feet at the origin)
    takt = g.node(unreal.MaterialExpressionTextureCoordinate, 16, coordinate_index=1)
    wing = g.mask(takt, 15, g=False, b=False)
    leg = g.mask(takt, 15, r=False, b=False)
    local = g.node(unreal.MaterialExpressionLocalPosition, 16)
    x = g.mask(local, 15, g=False, b=False)
    y = g.mask(local, 15, r=False, b=False)
    z = g.mask(local, 15, r=False, g=False)
    root_x = g.scalar("FluegelWurzelX", 1.0, 14)
    root_y = g.scalar("FluegelWurzelY", -1.0, 14)
    split = g.scalar("FluegelTeilung", 10.0, 14)
    hip_y = g.scalar("HueftY", 0.0, 14)
    hip_z = g.scalar("HueftZ", 8.0, 14)
    # A soft side: -1 left of the middle, 1 right of it
    side = g.sub(12, g.mul(13, g.saturate(g.add(14, g.mul(15, x, g.const(0.5, 16)), g.const(0.5, 16)), 13), g.const(2.0, 14)), g.const(1.0, 13))

    # Wings: each turns around its upright hinge at the shoulder blade
    upper = g.saturate(g.sub(13, z, g.sub(14, split, g.const(0.5, 15))), 12)
    wing_angle = g.mul(9, g.mul(10, g.lerp(custom[1], custom[0], upper, 11), side), wing)
    wing_cos = g.sub(7, g.cosine(g.div(9, wing_angle, g.const(6.283, 10)), 8), g.const(1.0, 8))
    wing_sin = g.sine(g.div(9, wing_angle, g.const(6.283, 10)), 8)
    from_x = g.sub(10, x, g.mul(11, side, root_x))
    from_y = g.sub(10, y, root_y)
    wing_x = g.sub(5, g.mul(6, from_x, wing_cos), g.mul(6, from_y, wing_sin))
    wing_y = g.add(5, g.mul(6, from_x, wing_sin), g.mul(6, from_y, wing_cos))

    # Legs: bend from the hip towards the back, swinging against each other
    leg_angle = g.mul(9, g.add(10, custom[2], g.mul(11, custom[3], side)), leg)
    leg_cos = g.sub(7, g.cosine(g.div(9, leg_angle, g.const(6.283, 10)), 8), g.const(1.0, 8))
    leg_sin = g.sine(g.div(9, leg_angle, g.const(6.283, 10)), 8)
    from_hip_y = g.sub(10, y, hip_y)
    from_hip_z = g.sub(10, z, hip_z)
    leg_y = g.add(5, g.mul(6, from_hip_y, leg_cos), g.mul(6, from_hip_z, leg_sin))
    leg_z = g.sub(5, g.mul(6, from_hip_z, leg_cos), g.mul(6, from_hip_y, leg_sin))

    offset = g.append(2, g.append(3, wing_x, g.add(4, wing_y, leg_y)), leg_z)
    library.connect_material_property(g.to_world(offset, 1), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def make_instance(parent, name):
    folder = "{}/{}".format(ASSETS, name)
    path = "{}/MI_Fee_{}".format(folder, name)
    instance = unreal.load_asset(path) if assets.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "MI_Fee_" + name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, parent)
    for param, kind in (("Farbe", "basecolor"), ("Normalen", "normal"), ("Rauheit", "roughness"), ("Metall", "metallic")):
        tex = unreal.load_asset("{}/T_{}_{}".format(folder, name, kind))
        if tex is None:
            notes.append("missing texture T_{}_{}".format(name, kind))
            continue
        library.set_material_instance_texture_parameter_value(instance, param, tex)
    takt = json.load(open(os.path.join(SOURCES, name, "03_analyse", "takt.json"), encoding="utf-8"))
    values = {
        "FluegelWurzelX": takt["fluegel_wurzel"][0], "FluegelWurzelY": takt["fluegel_wurzel"][1],
        "FluegelTeilung": takt["fluegel_teilung"], "HueftY": takt["huefte"][0], "HueftZ": takt["huefte"][1],
        "NurWarm": 1.0 if name == "Laternenfee" else 0.0,
        "Leuchtkraft": 6.0 if name == "Laternenfee" else 1.5,
    }
    for param, value in values.items():
        library.set_material_instance_scalar_parameter_value(instance, param, float(value))
    assets.save_loaded_asset(instance, False)
    return instance, takt


def import_fairies():
    parent = None
    result = {}
    for name in FAIRIES:
        folder = os.path.join(SOURCES, name)
        if not assets.does_asset_exist("{}/{}/SM_{}".format(ASSETS, name, name)) or "neu-import" in sys.argv:
            vael_kreatur_import.importiere_requisite(folder)
        mesh = unreal.load_asset("{}/{}/SM_{}".format(ASSETS, name, name))
        if mesh is None:
            notes.append("import failed: " + name)
            continue
        if parent is None:
            parent = build_material()
        instance, takt = make_instance(parent, name)
        mesh.set_material(0, instance)
        assets.save_loaded_asset(mesh, False)
        result[name] = (mesh, instance, takt)
    return result


def trace(start, end):
    hit = unreal.SystemLibrary.line_trace_single(WORLD[0], start, end,
                                                 unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    values = hit.to_tuple()
    return values[4] if values[0] else None


def find_center(level_actors):
    """The Urbaum (MODELLE TRIPO_1 of wf_blockout.py), or an actor tagged FeenMitte in other levels"""
    for actor in level_actors:
        tags = {str(t) for t in actor.tags}
        if "FeenMitte" in tags or {"TRIPO_1", "MODELL"} <= tags:
            return actor
    return None


def place(fairies, level_path):
    world = unreal.EditorLoadingAndSavingUtils.load_map(level_path)
    WORLD[0] = world
    level_actors = actors.get_all_level_actors()
    removed = 0
    for actor in level_actors:
        if unreal.Name(TAG) in actor.tags:
            actors.destroy_actor(actor)
            removed += 1
    center = find_center(level_actors)
    if center is None:
        log("no Urbaum (TRIPO_1) and no FeenMitte actor in " + level_path)
        return
    origin = center.get_actor_location()
    ring = (RING[0] * 100.0, RING[1] * 100.0)
    # spread the places evenly around the tree, every kind gets its own angles
    slots = [(name, n) for name, info in FAIRIES.items() for n in range(info["orte"])]
    step = 360.0 / len(slots)
    order = list(range(len(slots)))
    rng.shuffle(order)
    count = 0
    for slot_index, (name, number) in enumerate(slots):
        if name not in fairies:
            continue
        mesh, instance, takt = fairies[name]
        info = FAIRIES[name]
        angle = math.radians(order[slot_index] * step + rng.uniform(-step * 0.3, step * 0.3))
        distance = rng.uniform(*ring) if info["art"] != "geste" else rng.uniform(ring[0], ring[0] + 250.0)
        x, y = origin.x + math.cos(angle) * distance, origin.y + math.sin(angle) * distance
        ground = trace(unreal.Vector(x, y, origin.z + 8000.0), unreal.Vector(x, y, origin.z - 8000.0))
        z = ground.z if ground is not None else origin.z
        outward = math.degrees(angle)
        height = takt["hoehe_cm"]
        if info["art"] == "geste":
            fairy = actors.spawn_actor_from_class(unreal.VaelHainFairy, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, outward))
            fairy.set_editor_property("fairy_mesh", mesh)
            fairy.set_editor_property("fairy_material", instance)
            fairy.set_editor_property("body_height", height * 0.55)
            fairy.set_editor_property("gesture", getattr(unreal.VaelFairyGesture, info["geste"]))
            # in the open world the ferns at the foot of the Urbaum stand higher than the fairies: they float over them
            hover = info.get("schweben", 0.0) if level_path != LEVEL_PATH else max(info.get("schweben", 0.0), FERN_HOVER)
            fairy.set_editor_property("hover_height", hover)
            fairy.set_editor_property("light_intensity", info.get("licht", 0.0))
            fairy.set_editor_property("required_stage", info.get("stufe", 0))
            fairy.set_editor_property("gesture_range", 350.0 + height * 3.0)
            if "tropfen" in info:  # the Schleierfee waters: glowing drops fall while she bends forward
                fairy.set_editor_property("drop_material", unreal.load_asset(info["tropfen"]))
            fairy.build_fairy()
        else:
            fairy = actors.spawn_actor_from_class(unreal.VaelFairyFlock, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, outward))
            fairy.set_editor_property("fairy_mesh", mesh)
            fairy.set_editor_property("fairy_material", instance)
            fairy.set_editor_property("body_height", height * 0.55)
            fairy.set_editor_property("count", rng.randint(*info["anzahl"]))
            fairy.set_editor_property("swarm", info["art"] == "schwarm")
            fairy.set_editor_property("radius", info["radius"])
            fairy.set_editor_property("heights", unreal.Vector2D(*info["hoehen"]))
            fairy.set_editor_property("fly_speed", info["fliegen"])
            fairy.set_editor_property("beat_rate", unreal.Vector2D(*info["schlag"]))
            fairy.set_editor_property("glow", info.get("leuchten", 0.0))
            fairy.set_editor_property("light_intensity", info.get("licht", 0.0))
            fairy.set_editor_property("lantern_swing", info.get("schwenken", 0.0))  # the Laternenfee swings her lantern
            if "licht_ort" in info:
                fairy.set_editor_property("light_offset", unreal.Vector(*info["licht_ort"]))
            fairy.build_flock()
        fairy.set_actor_label("Fee_{}_{}".format(name, number + 1))
        fairy.set_folder_path(FOLDER)
        fairy.set_editor_property("tags", [unreal.Name(TAG)])
        count += 1
        log("{} {}: {:.0f} {:.0f} {:.0f} m".format(name, number + 1, x / 100.0, y / 100.0, z / 100.0))
    unreal.EditorLoadingAndSavingUtils.save_map(world, level_path)
    log("{} fairy places at the Urbaum ({} old removed)".format(count, removed))


def main():
    fairies = import_fairies()
    log("imported: " + ", ".join(fairies))
    if "nur-assets" not in sys.argv:
        target = next((a.split("=", 1)[1] for a in sys.argv if a.startswith("ziel=")), LEVEL_PATH)
        place(fairies, target)
    for note in notes:
        log("NOTE " + note)


main()
