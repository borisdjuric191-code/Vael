# Vier neue Arme der Floromantin (Boris 13./14.12.2026: "ok" zu den Wirkungen). Jede Pflanze lässt etwas in der Welt zurück, das
# eine Weile von allein wirkt (Source/Vael/Floromant/VaelWildGrowth.cpp):
#   Blasenfarn    drei Blasen um einen Verbündeten, jede schluckt einen Treffer und stößt zurück   (Schatten Faulgasfarn: Gasblasen, Feuer lässt sie explodieren)
#   Honigkanne    die Kanne lockt Gegner an, sie kleben im Honig fest                              (Schatten Schlundkanne: Säure)
#   Aschblase     Rauch, der blendet                                                               (Schatten: der Rauch brennt im Hals; noch kein eigener Name)
#   Wetterkerze   zeigt Gegner allen, ein Blitz trifft jeden, der in ihrer Nähe einen Freund schlägt (Schatten Irrkerze: lockt sie an)
#
# Look wie BuildSturmzinnenArme.py: Halme mit der Textur der Pflanze, an jeder Fingerspitze die Pflanze selbst im Kleinen. Dazu die
# Häute der Blasen und die Lachen aus Honig und Säure unter /Game/Vael/Characters/Floromant/Wildwuchs.
#
# Mit geschlossenem Editor, nach einem Build:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildWildwuchsArme.py" -AllowCommandletRendering -unattended -nosplash

import unreal

ARM_FOLDER = "/Game/Vael/Characters/Floromant/Pflanzenarm"
PLANT_FOLDER = "/Game/Vael/Characters/Floromant/Pflanzen"
WILD_FOLDER = "/Game/Vael/Characters/Floromant/Wildwuchs"
library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log_warning("[WWArme] " + message)


def lin(hex_code):
    def one(c):
        v = int(c, 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(one(hex_code[0:2]), one(hex_code[2:4]), one(hex_code[4:6]), 1.0)


# region folder, light name, shadow name, light colour, shadow colour, special, values
ARMS = {
    "Blasenfarn": ("Wurzelforst", "Blasenfarn", "Faulgasfarn", "e6cd8c", "b08a3a", "BUBBLES",
                   {"special_range": 1400.0, "special_radius": 260.0, "special_seconds": 14.0, "special_count": 3, "special_damage": 6.0,
                    "fire_interval": 3.0, "saft_per_shot": 9.0, "bar_size": 5}),
    "Honigkanne": ("Wurzelforst", "Honigkanne", "Schlundkanne", "ffa030", "b01830", "HONEY",
                   {"special_range": 1000.0, "special_radius": 650.0, "special_seconds": 8.0, "special_count": 5, "special_damage": 7.0,
                    "fire_interval": 3.0, "saft_per_shot": 10.0, "bar_size": 5}),
    "Aschblase": ("Aschenmark", "Aschblase", "Aschblase", "a8b2bc", "7a4a90", "SMOKE",
                  {"special_range": 1100.0, "special_radius": 330.0, "special_seconds": 6.0, "special_damage": 5.0,
                   "fire_interval": 2.2, "saft_per_shot": 7.0, "bar_size": 7}),
    "Wetterkerze": ("Sturmzinnen", "Wetterkerze", "Irrkerze", "ff8a28", "a040ff", "WEATHER_CANDLE",
                    {"special_range": 900.0, "special_radius": 750.0, "special_seconds": 10.0, "special_count": 4, "special_damage": 12.0,
                     "fire_interval": 3.0, "saft_per_shot": 10.0, "bar_size": 5}),
}

# The plate in her Keimgeflecht: a made-up Latin name and three labelled figures (proposals, like the older plates)
PLATES = {
    "Blasenfarn": ("Filix bullata", [("Fig. 1 Luftblase", "schluckt einen Schlag und platzt"), ("Fig. 2 Blüte", "blüht nur im Innern"), ("Fig. 3 Wedel", "fängt, was aus dem Moor steigt")]),
    "Honigkanne": ("Amphora mellita", [("Fig. 1 Deckel", "von ihm tropft der Honig"), ("Fig. 2 Kannenrand", "wer nascht, bleibt kleben"), ("Fig. 3 Laufwurzel", "geht nachts ein Stück weiter")]),
    "Aschblase": ("Vesica cineris", [("Fig. 1 Rauchblase", "hält den Rauch der Brände"), ("Fig. 2 Rippe", "springt beim ersten Treffer"), ("Fig. 3 Kohlestiel", "wächst auf kalter Asche")]),
    "Wetterkerze": ("Candela tempestatis", [("Fig. 1 Flammenblüte", "zeigt, was im Dunkeln steht"), ("Fig. 2 Blitzstängel", "jeder Knick ein Einschlag"), ("Fig. 3 Reifrosette", "silbern, schieferblau")]),
}


def load_or_create(path, cls, factory):
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, cls, factory)


def instance(path, parent, scalars=None, vectors=None, textures=None):
    mi = load_or_create(path, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, parent)
    for key, value in (textures or {}).items():
        if value is not None:
            library.set_material_instance_texture_parameter_value(mi, key, value)
    for key, value in (scalars or {}).items():
        library.set_material_instance_scalar_parameter_value(mi, key, float(value))
    for key, value in (vectors or {}).items():
        library.set_material_instance_vector_parameter_value(mi, key, value)
    library.update_material_instance(mi)
    assets.save_loaded_asset(mi, False)
    return mi


def data_asset(path, cls):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return load_or_create(path, cls, factory)


def wild_things():
    """The skins of the bubbles (the bladder material of the plants on a plain sphere) and the pools"""
    bladder = unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Blasenfarn/MI_FP_Blasenfarn_Blase").get_editor_property("parent")
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    skins = {
        "MI_WW_Blase": ({"Helligkeit": 0.6, "OpazMitte": 0.05, "OpazRand": 0.8, "AdernDeckung": 0.0, "LichtStaerke": 0.12, "Rauch": 0.18, "Rauheit": 0.12, "Schwanken": 0.0},
                        {"Ton": lin("dfe9e0"), "Licht": lin("ffd98a")}),
        "MI_WW_Gasblase": ({"Helligkeit": 0.4, "OpazMitte": 0.25, "OpazRand": 0.85, "AdernDeckung": 0.0, "LichtStaerke": 0.05, "Rauch": 0.75, "Rauheit": 0.25, "Schwanken": 0.0},
                           {"Ton": lin("b08a3a"), "Licht": lin("c87820")}),
        "MI_WW_Rauchblase": ({"Helligkeit": 0.3, "OpazMitte": 0.4, "OpazRand": 0.9, "AdernDeckung": 0.0, "LichtStaerke": 0.02, "Rauch": 0.9, "Rauheit": 0.2, "Schwanken": 0.0},
                             {"Ton": lin("8a929a"), "Licht": lin("ff6a24")}),
    }
    for name, (scalars, vectors) in skins.items():
        instance("{}/{}".format(WILD_FOLDER, name), bladder, scalars, vectors, {"BaseColor": white})
    pool = unreal.load_asset("/Game/Vael/Effects/Flaechen/M_Vael_Pfuetze")
    c = lambda r, g, b: unreal.LinearColor(r, g, b, 1.0)
    instance(WILD_FOLDER + "/MI_WW_Honig", pool,
             {"Kachel": 2.0, "Fluss": 0.02, "Blasen": 0.12, "Rauheit": 0.1, "Relief": 1.2, "Eigenlicht": 0.12, "Aderleuchten": 0.0},
             {"FarbeTief": c(0.16, 0.05, 0.004), "FarbeHell": c(0.62, 0.27, 0.03), "Randfarbe": c(0.3, 0.12, 0.015)})
    instance(WILD_FOLDER + "/MI_WW_Schlundsaft", pool,
             {"Kachel": 2.6, "Fluss": 0.08, "Blasen": 0.55, "Rauheit": 0.12, "Relief": 1.8, "Eigenlicht": 0.1, "Aderleuchten": 1.2},
             {"FarbeTief": c(0.05, 0.002, 0.01), "FarbeHell": c(0.3, 0.015, 0.04), "Randfarbe": c(0.09, 0.02, 0.02), "Aderfarbe": c(0.9, 0.12, 0.1)})


def main():
    windhalm = unreal.load_asset(ARM_FOLDER + "/DA_Pflanzenarm_Windhalm")
    fingers = list(windhalm.get_editor_property("finger_meshes"))
    arms = list(windhalm.get_editor_property("arm_meshes"))
    halm = windhalm.get_editor_property("material")
    halm = halm.load_synchronous() if hasattr(halm, "load_synchronous") else halm
    parent = halm.get_editor_property("parent") if isinstance(halm, unreal.MaterialInstance) else halm
    wild_things()
    made = 0
    for name, (region, light, shadow, colour, shadow_colour, special, values) in ARMS.items():
        home = "/Game/Vael/Requisiten/{}/{}".format(region, name)
        mesh = unreal.load_asset("{}/SM_{}".format(home, name))
        material = unreal.load_asset("{}/MI_FP_{}".format(home, name))
        if mesh is None or material is None:
            log("missing model of " + name)
            continue
        plant = data_asset("{}/DA_Pflanze_{}".format(PLANT_FOLDER, name), unreal.VaelPlantData)
        for key, value in (("plant_id", name), ("light_name", light), ("shadow_name", shadow), ("light_only", False), ("mesh", mesh),
                           ("material", material), ("color", lin(colour)), ("shadow_color", lin(shadow_colour))):
            plant.set_editor_property(key, value)
        assets.save_loaded_asset(plant, False)

        stalk = instance("{}/MI_Halm_{}".format(ARM_FOLDER, name), parent, {"Leuchten": 0.12, "Silber": 0.05, "Rauheit": 0.5}, {"Leuchtfarbe": lin(colour)},
                         {"Textur": unreal.load_asset("{}/T_{}_basecolor".format(home, name)), "Normalkarte": unreal.load_asset("{}/T_{}_normal".format(home, name))})
        data = data_asset("{}/DA_Pflanzenarm_{}".format(ARM_FOLDER, name), unreal.VaelPlantArmData)
        extent = mesh.get_bounds().box_extent
        # the arm scales heads as if they were 10 cm meshes (TipSize / 10): the plant is about 16 cm tall on the fingertip
        tip = 16.0 * 10.0 / max(extent.x * 2.0, extent.y * 2.0, extent.z * 2.0, 1.0)
        for key, value in (("plant", plant), ("finger_meshes", fingers), ("arm_meshes", arms), ("material", stalk), ("tip_mesh", mesh), ("part_material", material),
                           ("tip_size", tip), ("finger_length", 38.0), ("finger_thickness", 0.3), ("arm_thickness", 0.4), ("rest_wind", 0.25),
                           ("special", getattr(unreal.VaelArmSpecial, special))):
            data.set_editor_property(key, value)
        for key, value in values.items():
            data.set_editor_property(key, value)
        latin, figures = PLATES[name]
        data.set_editor_property("latin_name", latin)
        plate = []
        for title, note in figures:
            figure = unreal.VaelPlateFigure()
            figure.set_editor_property("title", title)
            figure.set_editor_property("note", note)
            plate.append(figure)
        data.set_editor_property("figures", plate)
        assets.save_loaded_asset(data, False)
        made += 1
        log("{}: tip {:.2f}, slots {}".format(name, tip, len(mesh.get_editor_property("static_materials"))))
    log("{} arms".format(made))


main()
