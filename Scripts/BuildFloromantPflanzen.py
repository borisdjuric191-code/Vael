# Baut die sechs Pflanzen vom 13.12.2026 ins Spiel (Tripo-Modelle, Vael_Quellen/<Name>): Blasenfarn, Honigkanne, Schlundweide
# und Dracheneiblüte im Wurzelforst, Wetterkerze in den Sturmzinnen, Aschblase in der Aschenmark.
#
# - MI_FP_<Name>: Instanz von M_SZ_Pflanze (BuildSturmzinnenPflanzen.py: Farbmasken, die leuchten, pulsieren, flackern; Wind).
# - M_Pflanze_Blase + MI_FP_<Name>_Blase: durchscheinende Blasen (zweiter Materialplatz "Blase"), in denen Rauch zieht oder
#   ein Licht glimmt; wiegt sich genau wie M_SZ_Pflanze, sonst reißen die Blasen vom Stiel.
# - Erntedaten: Eigenleben (Funken, Blitze, Klang) und Name der Schattenform.
# - Plätze aus Scripts/Data/Welt/FP_Pflanzen.json (Tools/Welt/floromant_pflanzen.py), Tag "VaelFPPflanzen"; ein neuer Lauf
#   ersetzt nur das. Die Aschblase stand schon in der Aschenmark (DA_Harvest_Aschblase) und bekommt nur ihr Modell.
#
# Nach vael_kreatur_import.py für jede Pflanze, CreateMaterialAssets.py und CreateHarvestableAssets.py:
#   UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildFloromantPflanzen.py" -AllowCommandletRendering -unattended -nosplash
#   VAEL_NUR_MATERIAL=1   baut nur Materialien und Daten, setzt nichts

import json
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
MASTER = "/Game/Vael/Requisiten/Sturmzinnen/M_SZ_Pflanze"
BLASE = "/Game/Vael/Materialien/M_Pflanze_Blase"
TAG = "VaelFPPflanzen"
M = 100.0

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rng = random.Random(1312)
notes = []


def log(message):
    unreal.log_warning("[FPPflanzen] " + message)


def lin(hex_code):
    def one(c):
        v = int(c, 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(one(hex_code[0:2]), one(hex_code[2:4]), one(hex_code[4:6]), 1.0)


# a / b: colour mask (weights r, g, b on the linear texture), threshold, softness; glow: colour, strength
PLANTS = {
    "Blasenfarn": {
        "region": "Wurzelforst", "folder": "Wurzelforst/Pflanzen",
        "scalars": {"Schwanken": 3.0, "SchwankTempo": 0.3, "DurchscheinBasis": 0.35},
        "vectors": {"DurchscheinFarbe": lin("9fd0c0")},
        "blase": {"Ton": lin("e8dcb4"), "Helligkeit": 0.55, "OpazMitte": 0.28, "OpazRand": 0.8, "AdernDeckung": 0.45,
                  "Licht": lin("ffd98a"), "LichtStaerke": 0.05, "Rauch": 0.15, "Rauheit": 0.28},
        "shadow": "Faulgasfarn"},
    "Honigkanne": {
        "region": "Wurzelforst", "folder": "Wurzelforst/Pflanzen",
        "a": ((1.0, 0.2, -1.0), 0.5, 0.2), "glow_a": ("ff9a30", 0.02),
        "scalars": {"Schwanken": 1.2, "SchwankTempo": 0.25, "GlanzA": 0.15, "GlanzAnteil": 0.6, "DurchscheinBasis": 0.08},
        "vectors": {"DurchscheinFarbe": lin("fff0d8"), "Toenung": lin("d2ccc4")}, "shadow": "Schlundkanne"},
    "Schlundweide": {
        "region": "Wurzelforst", "folder": "Wurzelforst/Pflanzen",
        "a": ((1.0, -1.0, -0.6), 0.22, 0.12), "glow_a": ("ff2438", 0.7),
        "scalars": {"Schwanken": 3.5, "SchwankTempo": 0.16, "PulsTempo": 0.12, "PulsAnteil": 0.5, "DurchscheinBasis": 0.05},
        "vectors": {"DurchscheinFarbe": lin("ffffff")}, "sound": ("HUM", 12.0, 0.3)},
    "Dracheneibluete": {
        "region": "Wurzelforst", "folder": "Wurzelforst/Pflanzen",
        # Neues Modell 16.12.2026 (Lava-Frost-Baum mit rosa Schuppeneiern): die Maske sucht Rosa (Rot über Grün),
        # trifft die Eier und den rosa Hauch der Blütenblätter an ihrem Ansatz (gemessen: r-g > 0.25 = 5 % der Textur)
        "a": ((1.0, -1.0, 0.0), 0.25, 0.1), "glow_a": ("ff9a8a", 0.35),
        "scalars": {"Schwanken": 0.7, "SchwankTempo": 0.2, "PulsTempo": 0.14, "PulsAnteil": 0.45, "Flackern": 0.1,
                    "DurchscheinBasis": 0.12},
        "vectors": {"DurchscheinFarbe": lin("ffe8e4"), "Toenung": lin("d8d4d6")},
        "motes": ("SPARKS", "ffc8b8", 7.0, 1.6, 1.5, 0.5), "shadow": "Narbenei"},
    "Wetterkerze": {
        "region": "Sturmzinnen", "folder": "Sturmzinnen/Pflanzen",
        "a": ((0.5, 1.0, -2.0), 0.36, 0.15), "glow_a": ("ff6a14", 0.5),
        "scalars": {"Schwanken": 3.5, "SchwankTempo": 0.4, "PulsTempo": 0.3, "PulsAnteil": 0.2, "Flackern": 0.55,
                    "DurchscheinBasis": 0.1},
        "vectors": {"DurchscheinFarbe": lin("ffffff")},
        "motes": ("ARCS", "ffd08a", 4.0, 1.2, 1.0, 0.45), "sound": ("CRACKLE", 9.0, 0.25), "shadow": "Irrkerze"},
    "Aschblase": {
        "region": "Aschenmark", "folder": None,
        "scalars": {"Schwanken": 2.0, "SchwankTempo": 0.3, "DurchscheinBasis": 0.15}, "vectors": {},
        "blase": {"Ton": lin("a8b2bc"), "Helligkeit": 0.5, "OpazMitte": 0.4, "OpazRand": 0.85, "AdernDeckung": 0.3,
                  "Licht": lin("ff6a24"), "LichtStaerke": 0.004, "Rauch": 0.5, "Rauheit": 0.35}},
}


def build_bladder():
    """See-through skin, only its near side is drawn: the rim and the ribs are denser, smoke drifts and a light glows inside"""
    if assets.does_asset_exist(BLASE):
        material = unreal.load_asset(BLASE)
        library.delete_all_material_expressions(material)
    else:
        folder, name = BLASE.rsplit("/", 1)
        material = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    material.set_editor_property("two_sided", False)
    row = [0]

    def node(cls, **props):
        row[0] += 1
        e = library.create_material_expression(material, cls, -300 * (1 + row[0] // 12), 150 * (row[0] % 12))
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(a, b, pin="", out=""):
        if not library.connect_material_expressions(a, out, b, pin):
            notes.append("link failed: {} -> {}.{}".format(a.get_name(), b.get_name(), pin))

    def op(cls, a, b):
        e = node(cls)
        link(a, e, "A")
        link(b, e, "B")
        return e

    def one(cls, source, **props):
        e = node(cls, **props)
        link(source, e)
        return e

    def scalar(name, value):
        return node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def colour(name, value):
        return node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=value)

    def const(v):
        return node(unreal.MaterialExpressionConstant, r=v)

    def mask(a, r=False, g=False, b=False):
        return one(unreal.MaterialExpressionComponentMask, a, r=r, g=g, b=b, a=False)

    def lerp(a, b, t):
        e = op(unreal.MaterialExpressionLinearInterpolate, a, b)
        link(t, e, "Alpha")
        return e

    mul = lambda a, b: op(unreal.MaterialExpressionMultiply, a, b)
    add = lambda a, b: op(unreal.MaterialExpressionAdd, a, b)
    sat = lambda a: one(unreal.MaterialExpressionSaturate, a)
    inv = lambda a: one(unreal.MaterialExpressionOneMinus, a)
    sine = lambda a: one(unreal.MaterialExpressionSine, a)

    picture = node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="BaseColor",
                   sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
                   texture=unreal.load_asset("/Engine/EngineResources/DefaultTexture"))
    grey = op(unreal.MaterialExpressionDotProduct, mask(picture, True, True, True),
              node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(0.3, 0.59, 0.11, 0)))
    ribs = sat(mul(inv(sat(mul(grey, const(1.6)))), scalar("AdernDeckung", 0.4)))

    # Smoke: slow noise in model space, rising
    local = node(unreal.MaterialExpressionLocalPosition)
    time = node(unreal.MaterialExpressionTime)
    drift = op(unreal.MaterialExpressionAppendVector,
               node(unreal.MaterialExpressionConstant2Vector, r=0.0, g=0.0), mul(time, const(-2.2)))
    smoke = node(unreal.MaterialExpressionNoise, scale=0.16, levels=2, output_min=0.0, output_max=1.0, quality=1,
                 noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX, turbulence=False)
    link(add(local, drift), smoke)     # its first input is the position (the name is refused for a local one)
    haze = mul(smoke, scalar("Rauch", 0.3))

    skin = mul(mul(add(mul(grey, const(0.8)), const(0.2)), colour("Ton", unreal.LinearColor(1, 1, 1, 1))), scalar("Helligkeit", 0.5))
    library.connect_material_property(mul(skin, inv(mul(haze, const(0.6)))), "", unreal.MaterialProperty.MP_BASE_COLOR)

    rim = node(unreal.MaterialExpressionFresnel, exponent=2.2, base_reflect_fraction=0.0)
    cover = lerp(scalar("OpazMitte", 0.3), scalar("OpazRand", 0.85), rim)
    library.connect_material_property(sat(add(add(cover, ribs), mul(haze, const(0.7)))), "", unreal.MaterialProperty.MP_OPACITY)
    library.connect_material_property(scalar("Rauheit", 0.3), "", unreal.MaterialProperty.MP_ROUGHNESS)

    # The light in the middle breathes, every plant in its own rhythm (same seed as M_SZ_Pflanze)
    place = node(unreal.MaterialExpressionObjectPositionWS)
    seed = mul(add(mask(place, r=True), mask(place, g=True)), const(0.0013))
    breath = add(const(0.75), mul(sine(add(mul(time, const(0.12)), seed)), const(0.25)))
    heart = inv(rim)
    library.connect_material_property(
        mul(mul(mul(colour("Licht", unreal.LinearColor(1, 1, 1, 1)), mul(heart, heart)), scalar("LichtStaerke", 0.3)), breath),
        "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Sway exactly as in M_SZ_Pflanze
    share = sat(op(unreal.MaterialExpressionDivide, mask(local, b=True), scalar("Hoehe", 150.0)))
    phase = add(mul(time, scalar("SchwankTempo", 0.35)), seed)
    way = op(unreal.MaterialExpressionAppendVector,
             op(unreal.MaterialExpressionAppendVector, sine(phase), sine(mul(phase, const(0.7)))), const(0.0))
    offset = one(unreal.MaterialExpressionTransform, mul(way, mul(mul(share, share), scalar("Schwanken", 1.0))),
                 transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    library.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def instance(path, parent, textures, scalars, vectors):
    folder, name = path.rsplit("/", 1)
    mi = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, parent)
    for key, value in textures.items():
        library.set_material_instance_texture_parameter_value(mi, key, value)
    for key, value in scalars.items():
        library.set_material_instance_scalar_parameter_value(mi, key, float(value))
    for key, value in vectors.items():
        library.set_material_instance_vector_parameter_value(mi, key, value)
    assets.save_loaded_asset(mi, False)
    return mi


def lighten(mesh):
    """LODs for the far ones, as for the Sturmzinnen plants"""
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    if subsystem.get_lod_count(mesh) >= 3:
        return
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


def build_materials():
    master, bladder = unreal.load_asset(MASTER), build_bladder()
    for name, plan in PLANTS.items():
        folder = "/Game/Vael/Requisiten/{}/{}".format(plan["region"], name)
        mesh = unreal.load_asset("{}/SM_{}".format(folder, name))
        if mesh is None:
            notes.append("SM_{} missing, run the import first".format(name))
            continue
        height = mesh.get_bounding_box().max.z
        textures = {p: unreal.load_asset("{}/T_{}_{}".format(folder, name, k))
                    for k, p in (("basecolor", "BaseColor"), ("normal", "Normal"), ("roughness", "Roughness"), ("metallic", "Metallic"))}
        if None in textures.values():
            notes.append("{}: a texture is missing".format(name))
            continue
        scalars = dict({"GlutA": 0.0, "GlutB": 0.0, "GlutC": 0.0, "Hoehe": height}, **plan["scalars"])
        vectors = dict(plan["vectors"])
        if "a" in plan:
            weights, scalars["SchwelleA"], scalars["WeichA"] = plan["a"]
            vectors["MaskeA"] = unreal.LinearColor(weights[0], weights[1], weights[2], 0.0)
            vectors["GlutfarbeA"], scalars["GlutA"] = lin(plan["glow_a"][0]), plan["glow_a"][1]
        body = instance("{}/MI_FP_{}".format(folder, name), master, textures, scalars, vectors)
        skin = None
        if "blase" in plan:
            look = {k: v for k, v in plan["blase"].items() if not isinstance(v, unreal.LinearColor)}
            look.update({"Hoehe": height, "Schwanken": scalars["Schwanken"], "SchwankTempo": scalars["SchwankTempo"]})
            skin = instance("{}/MI_FP_{}_Blase".format(folder, name), bladder, {"BaseColor": textures["BaseColor"]}, look,
                            {k: v for k, v in plan["blase"].items() if isinstance(v, unreal.LinearColor)})
        lighten(mesh)
        slots = list(mesh.get_editor_property("static_materials"))
        for slot in slots:
            see_through = skin is not None and str(slot.get_editor_property("material_slot_name")).endswith("Blase")
            slot.set_editor_property("material_interface", skin if see_through else body)
        mesh.set_editor_property("static_materials", slots)
        assets.save_loaded_asset(mesh, False)
        log("{}: {:.0f} cm, slots {}".format(name, height, ", ".join("{}={}".format(
            s.get_editor_property("material_slot_name"), s.get_editor_property("material_interface").get_name()) for s in slots)))


def set_data():
    """Model, shadow name and ambience into the harvest data (this script owns these values)"""
    for name, plan in PLANTS.items():
        data = unreal.load_asset("/Game/Vael/Nature/DA_Harvest_" + name)
        if data is None:
            notes.append("DA_Harvest_{} missing, run CreateHarvestableAssets.py".format(name))
            continue
        data.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/{0}/{1}/SM_{1}".format(plan["region"], name)))
        data.set_editor_property("mesh_glow", 1.0)
        if "shadow" in plan:
            data.set_editor_property("has_shadow_form", True)
            data.set_editor_property("shadow_name", unreal.Text(plan["shadow"]))
            data.set_editor_property("shadow_start", 55.0)
            data.set_editor_property("shadow_end", 75.0)
        if "motes" in plan or "sound" in plan:
            ambience = unreal.VaelPlantAmbience()
            if "motes" in plan:
                kind, hex_code, glow, rate, size, height = plan["motes"]
                for key, value in (("motes", getattr(unreal.VaelPlantMotes, kind)), ("mote_color", lin(hex_code)), ("mote_glow", glow),
                                   ("mote_rate", rate), ("mote_size", size), ("mote_from_height", height)):
                    ambience.set_editor_property(key, value)
            if "sound" in plan:
                kind, interval, volume = plan["sound"]
                for key, value in (("sound", getattr(unreal.VaelPlantSound, kind)), ("sound_interval", interval), ("sound_volume", volume)):
                    ambience.set_editor_property(key, value)
            data.set_editor_property("ambience", ambience)
        assets.save_loaded_asset(data, False)


def ground(world, x, y):
    """Height of the landscape in cm, None where something else stands there"""
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 60000.0), unreal.Vector(x, y, -10000.0),
                                                 unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    values = hit.to_tuple() if hit is not None else None
    if values is None or not values[0] or not isinstance(values[9], unreal.LandscapeProxy):
        return None
    return values[4].z


def place_all():
    spots = json.load(open(os.path.join(DATA, "FP_Pflanzen.json"), encoding="utf-8"))["pflanzen"]
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
        log("could not open " + LEVEL)
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    everything = actors.get_all_level_actors()
    old = [a for a in everything if unreal.Name(TAG) in a.get_editor_property("tags")]
    others = [a.get_actor_location() for a in everything if isinstance(a, unreal.VaelHarvestable) and a not in old]
    for actor in old:
        actors.destroy_actor(actor)
    log("{} old ones removed".format(len(old)))
    for name, groups in spots.items():
        data = unreal.load_asset("/Game/Vael/Nature/DA_Harvest_" + name)
        wanted, places, count, first = PLANTS[name].get("places", groups["plaetze"]), 0, 0, None
        for group in groups["gruppen"]:
            if places >= wanted:
                break
            grown = 0
            for x, y in group:
                x, y = x * M, y * M
                z = ground(world, x, y)
                if z is None or any((x - o.x) ** 2 + (y - o.y) ** 2 < 250.0 ** 2 for o in others):
                    continue
                actor = actors.spawn_actor_from_class(unreal.VaelHarvestable, unreal.Vector(x, y, z - 3.0),
                                                      unreal.Rotator(0.0, 0.0, rng.uniform(0.0, 360.0)))
                actor.set_editor_property("data", data)
                actor.set_folder_path("{}/{}".format(PLANTS[name]["folder"], name))
                actor.set_actor_label("{}_{:02d}_{}".format(name, places + 1, grown + 1))
                actor.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelNatur")])
                grown += 1
                first = first or (x / M, y / M, z / M)
            places += 1 if grown else 0
            count += grown
        log("{}: {} places, {} plants, first {}".format(name, places, count, first))
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)


def main():
    build_materials()
    set_data()
    if os.environ.get("VAEL_NUR_MATERIAL") != "1":
        place_all()
    for note in notes:
        log("NOTE " + note)
    log("done")


main()
