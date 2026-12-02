# Die zehn Pflanzen der Sturmzinnen als Arme der Floromantin (Nachtziel 02.12.2026, Boris: "die 10 neuen Pflanzen als Arme bei
# der Floromantin einfügen ... dass sich nichts überschneidet bzw. etwas nimmt, das es schon gibt").
#
# Jede bekommt ihre eigene Art zu kämpfen (EVaelArmSpecial, Source/Vael/Floromant/VaelArmSpecial.cpp), keine davon hat einer der
# zwölf Arme vorher:
#   Raureifdorn    Reifnadeln in einer Linie, der dritte Treffer in kurzer Zeit friert ein      (Schatten Frostbiss: der zweite)
#   Blitzbart      Blitz auf den Feind vorn, springt weiter und in jeden nassen Feind in der Nähe (Schatten Aschbart: brennt)
#   Kliffsegel     Böe wirft Feinde zurück, der Aufwind hebt sie zum Gleiten                   (Schatten Sturzsegel: wirft Feinde hoch)
#   Glasurblüte    Porzellanglasur auf dem Verbündeten in Not, schluckt Treffer, zerspringt in Scherben (Schatten: auf einen Feind)
#   Orgelrohr      tiefer Ton in einem langen Kegel bricht jeden Angriff ab, je mehr er trifft, desto härter (Schatten Klagerohr: Furcht)
#   Bücherschwamm  Sporenwolke markiert alle darin, sie nehmen mehr Schaden                    (Schatten Tintenfäule: fault sie)
#   Firnlilie      Eiswand quer über den Weg                                                   (Schatten Firngrab: Eis bricht unter Feinden hervor)
#   Firnglut       Glut im Schnee: Verbündete tauen auf, Feinde brennen, gefrorene zerspringen (nur Lichtform)
#   Schweigedorn   Dorn bringt einen Feind zum Verstummen, sein Hieb bricht ab, seine Schläge werden stumpf (nur Lichtform)
#   Sturmauge      Sturmauge: Wind hält Feinde auf dem Ring, Blitze schlagen dort ein, der Kern bleibt still (Schatten Nidauge)
#
# Look: die Halme des Windhalms mit der Tripo-Textur der Pflanze, an jeder Fingerspitze die Pflanze selbst im Kleinen (ihr eigenes
# Material). Die echten Schattenformen kommen später über Tripo (Boris).
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSturmzinnenArme.py" -AllowCommandletRendering -unattended -nosplash

import unreal

ARM_FOLDER = "/Game/Vael/Characters/Floromant/Pflanzenarm"
PLANT_FOLDER = "/Game/Vael/Characters/Floromant/Pflanzen"
REQUISITEN = "/Game/Vael/Requisiten/Sturmzinnen"
library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log_warning("[SZArme] " + message)


def lin(hex_code):
    def one(c):
        v = int(c, 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (one(hex_code[0:2]), one(hex_code[2:4]), one(hex_code[4:6]))


# light name, shadow name (None: only its light form), light colour, shadow colour, special, values
ARMS = {
    "Raureifdorn": ("Raureifdorn", "Frostbiss", "cfe8ff", "7a60d0", "FROST_NEEDLES",
                    {"special_range": 1100.0, "special_damage": 5.0, "fire_interval": 0.22, "saft_per_shot": 0.8, "bar_size": 40}),
    "Blitzbart": ("Blitzbart", "Aschbart", "a8dcff", "c05030", "CHAIN_LIGHTNING",
                  {"special_range": 1000.0, "special_count": 3, "special_damage": 9.0, "fire_interval": 0.7, "saft_per_shot": 2.5, "bar_size": 24}),
    "Kliffsegel": ("Kliffsegel", "Sturzsegel", "ffd060", "8a5aa8", "GUST",
                   {"special_range": 650.0, "special_seconds": 2.5, "special_damage": 4.0, "fire_interval": 1.2, "saft_per_shot": 4.0, "bar_size": 12}),
    "Glasurbluete": ("Glasurblüte", "Scherbenblüte", "fff0f0", "b03050", "GLAZE",
                     {"special_range": 1400.0, "special_radius": 260.0, "special_seconds": 8.0, "special_damage": 10.0, "fire_interval": 2.5,
                      "saft_per_shot": 8.0, "bar_size": 6}),
    "Orgelrohr": ("Orgelrohr", "Klagerohr", "ff5a48", "6a2a80", "RESONANCE",
                  {"special_range": 1100.0, "special_damage": 6.0, "fire_interval": 1.0, "saft_per_shot": 3.0, "bar_size": 16}),
    "Buecherschwamm": ("Bücherschwamm", "Tintenfäule", "ffcc66", "302050", "SPORES",
                       {"special_range": 1000.0, "special_radius": 260.0, "special_seconds": 6.0, "special_damage": 4.0, "fire_interval": 1.6,
                        "saft_per_shot": 5.0, "bar_size": 10}),
    "Firnlilie": ("Firnlilie", "Firngrab", "40e8c0", "b060ff", "ICE_WALL",
                  {"special_range": 600.0, "special_radius": 300.0, "special_count": 5, "special_seconds": 7.0, "special_damage": 10.0,
                   "fire_interval": 2.5, "saft_per_shot": 8.0, "bar_size": 6}),
    "Firnglut": ("Firnglut", None, "ff7a30", "ff7a30", "EMBER",
                 {"special_range": 900.0, "special_radius": 280.0, "special_seconds": 7.0, "special_damage": 4.0, "fire_interval": 2.0,
                  "saft_per_shot": 6.0, "bar_size": 8}),
    "Schweigedorn": ("Schweigedorn", None, "c01030", "c01030", "SILENCE",
                     {"special_range": 1000.0, "special_seconds": 4.0, "special_damage": 6.0, "fire_interval": 0.9, "saft_per_shot": 3.0, "bar_size": 14}),
    "Sturmauge": ("Sturmauge", "Nidauge", "ffc830", "9a40ff", "STORM_EYE",
                  {"special_range": 1000.0, "special_radius": 320.0, "special_seconds": 6.0, "special_damage": 10.0, "fire_interval": 3.0,
                   "saft_per_shot": 10.0, "bar_size": 5}),
}


# The plate in her Keimgeflecht: a made-up Latin name and three labelled figures (proposals, like the older plates)
PLATES = {
    "Raureifdorn": ("Spina pruinosa", [("Fig. 1 Reifnadel", "wächst in einer Nacht, bricht bei Wärme"), ("Fig. 2 Eiskapsel", "hält den Frost im Dorn"), ("Fig. 3 Wurzelstock", "kriecht unter Firn")]),
    "Blitzbart": ("Barba fulminis", [("Fig. 1 Bartfäden", "sammeln die Ladung des Sturms"), ("Fig. 2 Funkenknoten", "springen zum nächsten Wasser"), ("Fig. 3 Felsfuß", "erdet die Pflanze")]),
    "Kliffsegel": ("Velum rupestre", [("Fig. 1 Segelhaut", "fängt den Aufwind an der Klippe"), ("Fig. 2 Samenschirm", "trägt den Samen meilenweit"), ("Fig. 3 Haftscheibe", "hält im Sturm am Fels")]),
    "Glasurbluete": ("Flos vitreatus", [("Fig. 1 Porzellanblatt", "glasiert sich im Mondlicht"), ("Fig. 2 Scherbenrand", "springt bei Erschütterung"), ("Fig. 3 Goldader", "zieht Glanz aus dem Stein")]),
    "Orgelrohr": ("Tubus organalis", [("Fig. 1 Pfeife", "jede in ihrer eigenen Tonhöhe"), ("Fig. 2 Resonanzkammer", "schwingt mit allem, was sie trifft"), ("Fig. 3 Knochenwand", "leicht durchscheinend")]),
    "Buecherschwamm": ("Fungus librarius", [("Fig. 1 Blätterlamellen", "wie Seiten eines Buches"), ("Fig. 2 Sporenstaub", "zeigt Schwächen, wo er sich setzt"), ("Fig. 3 Tintenmyzel", "nährt sich von altem Papier")]),
    "Firnlilie": ("Lilium nivale", [("Fig. 1 Eisglocke", "dunkles Eis mit wanderndem Polarlicht"), ("Fig. 2 Säulenstempel", "wächst zur Eissäule"), ("Fig. 3 Firnblatt", "bleibt dunkel")]),
    "Firnglut": ("Pruna nivis", [("Fig. 1 Glutkern", "brennt unter dem Schnee"), ("Fig. 2 Wärmehof", "taut den Firn um die Pflanze"), ("Fig. 3 Funkenhaar", "sprüht beim Berühren")]),
    "Schweigedorn": ("Spina silentii", [("Fig. 1 Schweigedorn", "nimmt dem Getroffenen die Stimme"), ("Fig. 2 Summblatt", "brummt leise im Wind"), ("Fig. 3 Pilgerknoten", "wächst an Wegkreuzen")]),
    "Sturmauge": ("Oculus tempestatis", [("Fig. 1 Auge", "sieht dem Sturm entgegen"), ("Fig. 2 Windkranz", "hält den Wirbel auf dem Ring"), ("Fig. 3 Stiller Kern", "kein Lüftchen in der Mitte")]),
}


def load_or_create(path, cls, factory):
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    folder, name = path.rsplit("/", 1)
    return tools.create_asset(name, folder, cls, factory)


def plant_data(name, light, shadow, colour, shadow_colour):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
    data = load_or_create("{}/DA_Pflanze_{}".format(PLANT_FOLDER, name), unreal.VaelPlantData, factory)
    data.set_editor_property("plant_id", name)
    data.set_editor_property("light_name", light)
    data.set_editor_property("shadow_name", shadow or "")
    data.set_editor_property("light_only", shadow is None)
    mesh = unreal.load_asset("{}/{}/SM_{}".format(REQUISITEN, name, name))
    material = unreal.load_asset("{}/{}/MI_SZ_{}".format(REQUISITEN, name, name))
    if mesh is not None:
        data.set_editor_property("mesh", mesh)
    if material is not None:
        data.set_editor_property("material", material)
    c = lin(colour)
    s = lin(shadow_colour)
    data.set_editor_property("color", unreal.LinearColor(c[0], c[1], c[2], 1.0))
    data.set_editor_property("shadow_color", unreal.LinearColor(s[0], s[1], s[2], 1.0))
    assets.save_loaded_asset(data, False)
    return data, mesh, material


def stalk_material(name, parent, colour):
    mi = load_or_create("{}/MI_Halm_{}".format(ARM_FOLDER, name), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, parent)
    c = lin(colour)
    library.set_material_instance_vector_parameter_value(mi, "Leuchtfarbe", unreal.LinearColor(c[0], c[1], c[2], 1.0))
    library.set_material_instance_scalar_parameter_value(mi, "Leuchten", 0.12)
    library.set_material_instance_scalar_parameter_value(mi, "Silber", 0.05)
    library.set_material_instance_scalar_parameter_value(mi, "Rauheit", 0.5)
    picture = unreal.load_asset("{}/{}/T_{}_basecolor".format(REQUISITEN, name, name))
    if picture is not None:
        library.set_material_instance_texture_parameter_value(mi, "Textur", picture)
    normal = unreal.load_asset("{}/{}/T_{}_normal".format(REQUISITEN, name, name))
    if normal is not None:
        library.set_material_instance_texture_parameter_value(mi, "Normalkarte", normal)
    assets.save_loaded_asset(mi, False)
    return mi


def main():
    windhalm = unreal.load_asset(ARM_FOLDER + "/DA_Pflanzenarm_Windhalm")
    if windhalm is None:
        log("no DA_Pflanzenarm_Windhalm")
        return
    fingers = list(windhalm.get_editor_property("finger_meshes"))
    arms = list(windhalm.get_editor_property("arm_meshes"))
    halm = windhalm.get_editor_property("material")
    halm = halm.load_synchronous() if hasattr(halm, "load_synchronous") else halm
    parent = halm.get_editor_property("parent") if isinstance(halm, unreal.MaterialInstance) else halm
    made = 0
    for name, (light, shadow, colour, shadow_colour, special, values) in ARMS.items():
        plant, mesh, material = plant_data(name, light, shadow, colour, shadow_colour)
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantArmData)
        data = load_or_create("{}/DA_Pflanzenarm_{}".format(ARM_FOLDER, name), unreal.VaelPlantArmData, factory)
        data.set_editor_property("plant", plant)
        data.set_editor_property("finger_meshes", fingers)
        data.set_editor_property("arm_meshes", arms)
        data.set_editor_property("material", stalk_material(name, parent, colour))
        if mesh is not None:
            data.set_editor_property("tip_mesh", mesh)
        if material is not None:
            data.set_editor_property("part_material", material)
        # the arm scales heads as if they were 10 cm meshes (TipSize / 10): the plant is about 16 cm tall on the fingertip
        tip = 20.0
        if mesh is not None:
            extent = mesh.get_bounds().box_extent
            tip = 16.0 * 10.0 / max(extent.x * 2.0, extent.y * 2.0, extent.z * 2.0, 1.0)
        data.set_editor_property("tip_size", tip)
        data.set_editor_property("finger_length", 38.0)
        data.set_editor_property("finger_thickness", 0.3)
        data.set_editor_property("arm_thickness", 0.4)
        data.set_editor_property("rest_wind", 0.25)
        data.set_editor_property("special", getattr(unreal.VaelArmSpecial, special))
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
    log("{} arms of the Sturmzinnen".format(made))


main()
