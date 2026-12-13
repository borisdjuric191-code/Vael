# Creates the data of the plants, fungi and stones players can gather, and keeps them complete.
#
# - A harvestable that doesn't exist yet is created with the values below.
# - One that exists only gets values filled in that are still at the class default (an empty loot list counts as default).
#   Values that differ from the default are never overwritten, so tuning done in the editor stays.
#
# Run with the editor closed, after Scripts/CreateMaterialAssets.py (the loot points at its materials):
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateHarvestableAssets.py" -EnablePlugins=PythonScriptPlugin
#
# The kinds follow the Lore-Bibel, tab Kompendium, section "Arten der Regionen". Region gives the base color, element the glow.

import unreal

FOLDER = "/Game/Vael/Nature"
MATERIALS = "/Game/Vael/Items/Materials"

Kind = unreal.VaelHarvestKind
Trait = unreal.VaelHarvestTrait
Element = unreal.VaelElement


def color(hex_code):
    """Linear color from an sRGB hex code like 'ff7a2e'"""
    def to_linear(channel):
        value = int(channel, 16) / 255.0
        return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4

    return unreal.LinearColor(r=to_linear(hex_code[0:2]), g=to_linear(hex_code[2:4]), b=to_linear(hex_code[4:6]), a=1.0)


def loot(material, chance=1.0, min_count=1, max_count=1):
    """One loot entry; the material is the asset name in the materials folder"""
    return (material, chance, min_count, max_count)


HARVESTABLES = [
    # Plants
    {"asset": "DA_Harvest_Glutdistel", "display_name": unreal.Text("Glutdistel"), "compendium_id": "Glutdistel", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Glutsamen", 1.0, 1, 2), loot("DA_Material_Distelflaum", 1.0, 1, 1)], "regrow_seconds": 90.0, "height": 80.0, "base_color": color("1a1512"), "glow_color": color("ff7a2e")},
    {"asset": "DA_Harvest_Traenenkelch", "display_name": unreal.Text("Tränenkelch"), "compendium_id": "Traenenkelch", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Kelchtau", 1.0, 1, 2), loot("DA_Material_Traenenglitzer", 1.0, 1, 1)], "regrow_seconds": 120.0, "height": 90.0, "base_color": color("4a4640"), "glow_color": color("bfe3ff")},
    {"asset": "DA_Harvest_Aschblase", "display_name": unreal.Text("Aschblase"), "compendium_id": "Aschblase", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Rauchblase", 1.0, 1, 1)], "regrow_seconds": 90.0, "height": 70.0, "base_color": color("2a2622"), "glow_color": color("9aa3a8")},
    {"asset": "DA_Harvest_Laternenglocke", "display_name": unreal.Text("Laternenglocke"), "compendium_id": "Laternenglocke", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Glockenglut", 1.0, 1, 1)], "regrow_seconds": 120.0, "height": 100.0, "base_color": color("5e5852"), "glow_color": color("ffb259")},
    {"asset": "DA_Harvest_Russmoos", "display_name": unreal.Text("Keimpelz"), "compendium_id": "Russmoos", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Russmoos", 1.0, 1, 3), loot("DA_Material_Pelzwasser", 1.0, 1, 1)], "regrow_seconds": 60.0, "height": 25.0, "base_color": color("2b2b27"), "glow_color": color("4d5a3a")},
    {"asset": "DA_Harvest_Fleischkelch", "display_name": unreal.Text("Fleischkelch"), "compendium_id": "Fleischkelch", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Kelchschleim", 1.0, 1, 1), loot("DA_Material_Verdauungssaeure", 1.0, 1, 1)], "regrow_seconds": 180.0, "height": 110.0, "base_color": color("6b2e3a"), "glow_color": color("a24dff")},
    # Fungi
    {"asset": "DA_Harvest_Pfeifenmorchel", "display_name": unreal.Text("Pfeifenmorchel"), "compendium_id": "Pfeifenmorchel", "kind": Kind.FUNGUS,
     "loot": [loot("DA_Material_Pfeifensporen", 1.0, 1, 2)], "regrow_seconds": 120.0, "height": 60.0, "base_color": color("5a3a2a"), "glow_color": color("b0442a")},
    {"asset": "DA_Harvest_Aschenstaeubling", "display_name": unreal.Text("Aschenstäubling"), "compendium_id": "Aschenstaeubling", "kind": Kind.FUNGUS,
     "loot": [loot("DA_Material_Staeublingspulver", 1.0, 1, 2)], "regrow_seconds": 90.0, "height": 30.0, "base_color": color("6e6862"), "glow_color": color("9c958d")},
    {"asset": "DA_Harvest_Adernflechte", "display_name": unreal.Text("Adernflechte"), "compendium_id": "Adernflechte", "kind": Kind.FUNGUS,
     "loot": [loot("DA_Material_Myzelprobe", 1.0, 1, 1)], "regrow_seconds": 150.0, "height": 15.0, "base_color": color("d8d2c4"), "glow_color": color("eae4d6")},
    # Stones
    {"asset": "DA_Harvest_Schlacke", "display_name": unreal.Text("Schlacke"), "compendium_id": "Schlacke", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Schlacke", 1.0, 1, 3)], "regrow_seconds": 240.0, "height": 50.0, "base_color": color("1c1a1c"), "glow_color": color("3a3640")},
    {"asset": "DA_Harvest_Glutstein", "display_name": unreal.Text("Glutstein"), "compendium_id": "Glutstein", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Glutstein", 1.0, 1, 2)], "regrow_seconds": 240.0, "height": 90.0, "base_color": color("3a302a"), "glow_color": color("ff6a1a")},
    {"asset": "DA_Harvest_Russquarz", "display_name": unreal.Text("Rußquarz"), "compendium_id": "Russquarz", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Russquarz", 1.0, 1, 2)], "regrow_seconds": 240.0, "height": 60.0, "base_color": color("222020"), "glow_color": color("8c8a90")},
    {"asset": "DA_Harvest_Markdruse", "display_name": unreal.Text("Niddruse"), "compendium_id": "Markdruse", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Nidkristall", 1.0, 1, 1)], "regrow_seconds": 300.0, "height": 110.0, "base_color": color("2a2430"), "glow_color": color("a24dff")},
    # Wurzelforst (13.11.2026): the wild pearl plants with their Tripo models; they rock in the wind and drip (Boris 2026-11-12)
    {"asset": "DA_Harvest_Saftperle", "display_name": unreal.Text("Saftperle"), "compendium_id": "Saftperle", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Saftperle", 1.0, 1, 3), loot("DA_Material_Karminglocke", 0.6, 1, 1)], "regrow_seconds": 150.0, "height": 150.0,
     "base_color": color("c8304a"), "glow_color": color("e8a040"), "mesh_glow": 0.0},
    {"asset": "DA_Harvest_Eiterperle", "display_name": unreal.Text("Eiterperle"), "compendium_id": "Eiterperle", "kind": Kind.PLANT,
     "loot": [loot("DA_Material_Eiterperle", 1.0, 1, 2), loot("DA_Material_Welkglocke", 0.6, 1, 1)], "regrow_seconds": 180.0, "height": 150.0,
     "base_color": color("5a1a24"), "glow_color": color("b8c040"), "mesh_glow": 0.0},
    # Eisenschlund (15.11.2026): die elf Erze, in den Höhlen an den Erzstellen (Scripts/BuildHoehle.py, je seltener desto tiefer)
    {"asset": "DA_Harvest_Rosteisen", "display_name": unreal.Text("Rosteisen"), "compendium_id": "Rosteisen", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Rosteisen", 1.0, 1, 3)], "regrow_seconds": 240.0, "height": 70.0, "base_color": color("3a2418"), "glow_color": color("ff9a40")},
    {"asset": "DA_Harvest_Schwefelkies", "display_name": unreal.Text("Schwefelkies"), "compendium_id": "Schwefelkies", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Schwefelkies", 1.0, 1, 3)], "regrow_seconds": 240.0, "height": 60.0, "base_color": color("4a4020"), "glow_color": color("ffe066")},
    {"asset": "DA_Harvest_Funkenerz", "display_name": unreal.Text("Funkenerz"), "compendium_id": "Funkenerz", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Funkenerz", 1.0, 1, 2)], "regrow_seconds": 300.0, "height": 95.0, "base_color": color("141010"), "glow_color": color("ff7a1a")},
    {"asset": "DA_Harvest_Gruenspan", "display_name": unreal.Text("Grünspan"), "compendium_id": "Gruenspan", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Gruenspan", 1.0, 1, 2)], "regrow_seconds": 360.0, "height": 75.0, "base_color": color("1c2a22"), "glow_color": color("40e0b0")},
    {"asset": "DA_Harvest_Salzspat", "display_name": unreal.Text("Salzspat"), "compendium_id": "Salzspat", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Salzspat", 1.0, 1, 2)], "regrow_seconds": 360.0, "height": 80.0, "base_color": color("e0d0d0"), "glow_color": color("ffc0d0")},
    {"asset": "DA_Harvest_Drahtsilber", "display_name": unreal.Text("Drahtsilber"), "compendium_id": "Drahtsilber", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Drahtsilber", 1.0, 1, 1)], "regrow_seconds": 480.0, "height": 85.0, "base_color": color("50565e"), "glow_color": color("d8ecff")},
    {"asset": "DA_Harvest_Blutzinnober", "display_name": unreal.Text("Blutzinnober"), "compendium_id": "Blutzinnober", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Blutzinnober", 1.0, 1, 1)], "regrow_seconds": 480.0, "height": 80.0, "base_color": color("4a1420"), "glow_color": color("ff5070")},
    {"asset": "DA_Harvest_Kobaltbluete", "display_name": unreal.Text("Kobaltblüte"), "compendium_id": "Kobaltbluete", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Kobaltbluete", 1.0, 1, 1)], "regrow_seconds": 480.0, "height": 70.0, "base_color": color("3a1020"), "glow_color": color("ff50a0")},
    {"asset": "DA_Harvest_Siechglas", "display_name": unreal.Text("Siechglas"), "compendium_id": "Siechglas", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Siechglas", 1.0, 1, 1)], "regrow_seconds": 600.0, "height": 75.0, "base_color": color("1a2010"), "glow_color": color("d8ff50")},
    {"asset": "DA_Harvest_Rippenspat", "display_name": unreal.Text("Rippenspat"), "compendium_id": "Rippenspat", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Rippenspat", 1.0, 1, 1)], "regrow_seconds": 600.0, "height": 110.0, "base_color": color("3a3028"), "glow_color": color("ffd090")},
    {"asset": "DA_Harvest_Kernerz", "display_name": unreal.Text("Kernerz"), "compendium_id": "Kernerz", "kind": Kind.STONE,
     "loot": [loot("DA_Material_Kernerz", 1.0, 1, 1)], "regrow_seconds": 1200.0, "height": 120.0, "base_color": color("1a2a2a"), "glow_color": color("80fff0")},
]

# Sturmzinnen (01.12.2026): the ten seed plants of the Herbarium with their Tripo models (Scripts/BuildSturmzinnenPflanzen.py
# builds their material and places them). Picking gives the seeds; rarer ones give fewer and grow back slower.
for asset, name, rarity, height, base, glow in (
        ("Raureifdorn", "Raureifdorn", "haeufig", 140.0, "2a3448", "f4a6c8"),
        ("Blitzbart", "Blitzbart", "haeufig", 100.0, "3a4a44", "bfe8ff"),
        ("Kliffsegel", "Kliffsegel", "haeufig", 190.0, "4a5a58", "f2cf5a"),
        ("Glasurbluete", "Glasurblüte", "haeufig", 120.0, "6a5a30", "f0a8b4"),
        ("Orgelrohr", "Orgelrohr", "besonders", 170.0, "1a2a4a", "ff7a66"),
        ("Buecherschwamm", "Bücherschwamm", "besonders", 90.0, "c8b088", "3a4fa0"),
        ("Firnlilie", "Firnlilie", "besonders", 130.0, "1a3a30", "ff70b0"),
        ("Firnglut", "Firnglut", "selten", 80.0, "c8ccc0", "ffa060"),
        ("Schweigedorn", "Schweigedorn", "selten", 130.0, "3a1428", "c02040"),
        ("Sturmauge", "Sturmauge", "legendaer", 180.0, "141a18", "e8c040")):
    count, regrow = {"haeufig": ((1, 2), 150.0), "besonders": ((1, 1), 240.0), "selten": ((1, 1), 420.0), "legendaer": ((1, 1), 900.0)}[rarity]
    HARVESTABLES.append({
        "asset": "DA_Harvest_" + asset, "display_name": unreal.Text(name), "compendium_id": asset, "kind": Kind.PLANT,
        "loot": [loot("DA_Material_Samen_" + asset, 1.0 if rarity != "legendaer" else 0.5, count[0], count[1])],
        "regrow_seconds": regrow, "height": height, "base_color": color(base), "glow_color": color(glow), "mesh_glow": 1.0,
        "mesh": unreal.load_asset("/Game/Vael/Requisiten/Sturmzinnen/{0}/SM_{0}".format(asset)),
    })


# Floromant plants of 13.12.2026 (Scripts/BuildFloromantPflanzen.py builds their materials and places them); same rules
for asset, name, region, rarity, height, base, glow in (
        ("Blasenfarn", "Blasenfarn", "Wurzelforst", "haeufig", 150.0, "2c5a60", "ffe2a0"),
        ("Honigkanne", "Honigkanne", "Wurzelforst", "besonders", 130.0, "8a5a20", "ffa030"),
        ("Schlundweide", "Schlundweide", "Wurzelforst", "selten", 300.0, "1c2c44", "ff2438"),
        ("Dracheneibluete", "Dracheneiblüte", "Wurzelforst", "legendaer", 165.0, "7a2018", "ff7a20"),
        ("Wetterkerze", "Wetterkerze", "Sturmzinnen", "besonders", 155.0, "4a5a78", "ff8a28")):
    count, regrow = {"haeufig": ((1, 2), 150.0), "besonders": ((1, 1), 240.0), "selten": ((1, 1), 420.0), "legendaer": ((1, 1), 900.0)}[rarity]
    HARVESTABLES.append({
        "asset": "DA_Harvest_" + asset, "display_name": unreal.Text(name), "compendium_id": asset, "kind": Kind.PLANT,
        "loot": [loot("DA_Material_Samen_" + asset, 1.0 if rarity != "legendaer" else 0.5, count[0], count[1])],
        "regrow_seconds": regrow, "height": height, "base_color": color(base), "glow_color": color(glow), "mesh_glow": 1.0,
        "mesh": unreal.load_asset("/Game/Vael/Requisiten/{0}/{1}/SM_{1}".format(region, asset)),
    })


def plant_life(sway, period, rate, drip, glow, size):
    life = unreal.VaelPlantLife()
    life.set_editor_property("sway", sway)
    life.set_editor_property("sway_period", period)
    life.set_editor_property("drip_rate", rate)
    life.set_editor_property("drip_color", unreal.LinearColor(r=drip[0], g=drip[1], b=drip[2], a=1.0))
    life.set_editor_property("drip_glow", glow)
    life.set_editor_property("drip_size", size)
    return life


# Model and life of the pearl plants, as the VaelErz cheat shows them: clear red sap; thick yellow-green pus, slower and heavier
MODELS = {
    "DA_Harvest_Saftperle": {"mesh": "/Game/Vael/Requisiten/Wurzelforst/Saftperle/SM_Saftperle", "living_model": True,
                             "plant_life": plant_life(2.2, 4.6, 1.3, (0.36, 0.04, 0.03), 0.25, 3.6)},
    "DA_Harvest_Eiterperle": {"mesh": "/Game/Vael/Requisiten/Wurzelforst/Eiterperle/SM_Eiterperle", "living_model": True,
                              "plant_life": plant_life(1.6, 6.0, 0.9, (0.3, 0.36, 0.05), 0.3, 4.4)},
}
for definition in HARVESTABLES:
    extra = dict(MODELS.get(definition["asset"], {}))
    if "mesh" in extra:
        extra["mesh"] = unreal.load_asset(extra["mesh"])
    definition.update(extra)


# Signature traits, element sources and corruption ranges (package 2: plants; stones only as element sources so far)
TRAITS = {
    "DA_Harvest_Glutdistel": {"element_source": True, "source_element": Element.FIRE, "source_radius": 250.0,
                              "trait": Trait.IGNITE_ON_TOUCH, "trait_radius": 90.0, "trait_interval": 10.0, "trait_amount": 4.0, "trait_duration": 3.0,
                              "trait_color": color("ffd27a")},
    "DA_Harvest_Traenenkelch": {"element_source": True, "source_element": Element.WATER, "source_radius": 250.0, "max_corruption": 40.0,
                                "trait": Trait.HEALING_DRIP, "trait_radius": 110.0, "trait_interval": 3.0, "trait_amount": 5.0},
    "DA_Harvest_Aschblase": {"element_source": True, "source_element": Element.AIR, "source_radius": 250.0,
                             "trait": Trait.BURST_ON_HIT, "trait_radius": 260.0, "trait_duration": 5.0},
    "DA_Harvest_Laternenglocke": {"trait": Trait.PURITY_GLOW, "trait_color": color("8a6cff")},
    # Keimpelz (the former Russmoos, renamed 2026-10-13; asset and ids keep the old name): sprouts with every rain, half of them carry seeds
    "DA_Harvest_Russmoos": {"trait": Trait.RAIN_SPROUT, "trait_color": color("2f4a26"), "trait_amount": 0.5, "trait_duration": 120.0},
    "DA_Harvest_Fleischkelch": {"min_corruption": 50.0, "trait": Trait.BREATHING},
    # Package 3: fungi and stones
    "DA_Harvest_Pfeifenmorchel": {"trait": Trait.STORM_WHISTLE, "trait_interval": 6.0, "trait_duration": 45.0},
    "DA_Harvest_Aschenstaeubling": {"trait": Trait.PUFF_ON_STEP, "trait_radius": 220.0},
    "DA_Harvest_Adernflechte": {"trait": Trait.MARK_VEINS, "trait_radius": 2800.0, "trait_color": color("a24dff")},
    "DA_Harvest_Glutstein": {"element_source": True, "source_element": Element.FIRE, "source_radius": 250.0,
                             "trait": Trait.STEAM_ON_WATER, "trait_radius": 240.0, "trait_interval": 20.0, "trait_duration": 4.0},
    "DA_Harvest_Russquarz": {"element_source": True, "source_element": Element.EARTH, "source_radius": 250.0,
                             "trait": Trait.PURITY_CLARITY, "trait_color": color("e4ecf4")},
    "DA_Harvest_Markdruse": {"trait": Trait.NEEDS_OPEN_SOURCE, "trait_radius": 700.0},
    # Sturmzinnen (Herbarium 01.12.2026): Firnglut only while the region stays pure (wilts above 30 %) and warms like a fire;
    # Schweigedorn only where it is badly corrupted (over 70 %)
    "DA_Harvest_Firnglut": {"max_corruption": 30.0, "element_source": True, "source_element": Element.FIRE, "source_radius": 250.0},
    "DA_Harvest_Schweigedorn": {"min_corruption": 70.0},
    # Schlundweide (13.12.2026): shadow only, like the Schweigedorn
    "DA_Harvest_Schlundweide": {"min_corruption": 70.0},
}

for definition in HARVESTABLES:
    definition.update(TRAITS.get(definition["asset"], {}))


def comparable(value):
    """Brings Unreal values into a form that can be compared with =="""
    if isinstance(value, unreal.Text):
        return str(value)
    if isinstance(value, unreal.LinearColor):
        return (round(value.r, 3), round(value.g, 3), round(value.b, 3), round(value.a, 3))
    if isinstance(value, float):
        return round(value, 3)
    if isinstance(value, unreal.Name):
        return str(value)
    return value


def make_loot(entries):
    """Loot entries as Unreal structs; a missing material is reported and left out"""
    result = []
    for material, chance, min_count, max_count in entries:
        asset = unreal.load_asset("{}/{}".format(MATERIALS, material))
        if asset is None:
            unreal.log_error("Vael: material {} is missing, run CreateMaterialAssets.py first".format(material))
            continue

        entry = unreal.VaelLootEntry()
        entry.set_editor_property("material", asset)
        entry.set_editor_property("chance", chance)
        entry.set_editor_property("min_count", min_count)
        entry.set_editor_property("max_count", max_count)
        result.append(entry)
    return result


def create_or_complete_harvestables():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    defaults = unreal.get_default_object(unreal.VaelHarvestableData)
    created = 0
    completed = 0

    for definition in HARVESTABLES:
        values = dict(definition)
        name = values.pop("asset")
        loot_entries = values.pop("loot")
        values["compendium_id"] = unreal.Name(values["compendium_id"])
        path = "{}/{}".format(FOLDER, name)

        if unreal.EditorAssetLibrary.does_asset_exist(path):
            data = unreal.EditorAssetLibrary.load_asset(path)
            filled = []

            for key, value in values.items():
                current = comparable(data.get_editor_property(key))
                untouched = current == comparable(defaults.get_editor_property(key))

                if untouched and current != comparable(value):
                    data.set_editor_property(key, value)
                    filled.append(key)

            if len(data.get_editor_property("loot")) == 0:
                data.set_editor_property("loot", make_loot(loot_entries))
                filled.append("loot")

            if filled and unreal.EditorAssetLibrary.save_loaded_asset(data, False):
                completed += 1
                unreal.log("Vael: completed harvestable {}: {}".format(path, ", ".join(filled)))
            continue

        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelHarvestableData)

        data = asset_tools.create_asset(name, FOLDER, unreal.VaelHarvestableData, factory)
        if data is None:
            unreal.log_error("Vael: harvestable {} could not be created".format(path))
            continue

        for key, value in values.items():
            data.set_editor_property(key, value)
        data.set_editor_property("loot", make_loot(loot_entries))

        if unreal.EditorAssetLibrary.save_loaded_asset(data, False):
            created += 1
            unreal.log("Vael: created harvestable {}".format(path))
        else:
            unreal.log_error("Vael: harvestable {} could not be saved".format(path))

    unreal.log("Vael: {} harvestable assets created, {} completed".format(created, completed))


create_or_complete_harvestables()
