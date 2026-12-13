# The shadow forms of the Floromant's plant arms with the parts of their own models (Boris 2026-12-13: "der Reihe nach bauen").
#
# - Parts: FBX from Tools/Pflanzenarm/schattenteile.py (Vael_Quellen/<Name>/05_pflanzenarm), imported to Pflanzenarm/<Name>/.
# - M_Halm gets a glow mask (Glutkarte, Glutfarbe, GlutkarteStaerke), black and 0 for all that have none.
# - MI_Halm_<Name>: the pictures of the model (Aschenmark/<light form>/T_<Name>_*, see BuildSaatSchatten.py).
# - DA_Schattenarm_<Name>: only the look of the arm (meshes, material, measures), a copy of the light arm with the parts changed;
#   DA_Pflanzenarm_<light form> points to it as ShadowLook. All rules stay in the light asset.
#
# Run with the editor closed; VAEL_ARM=Blutrose does only that one, parts are imported anew each time:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSchattenarme.py"

import os
import unreal

FOLDER = "/Game/Vael/Characters/Floromant/Pflanzenarm"
PROPS = "/Game/Vael/Requisiten/Aschenmark"
SOURCES = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Vael_Quellen")
BLACK = "/Engine/EngineResources/Black"

library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
P = unreal.MaterialProperty

STEMS = ["Halm_1", "Halm_2"]


def hexa(code):
    """sRGB code to linear"""
    parts = [int(code[k:k + 2], 16) / 255.0 for k in (0, 2, 4)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in parts)


def glow(code, power, shine=0.02, rough=0.45, flash=0.12):
    """flash: how strongly the parts light up when the arm fires (Leuchtfarbe carries it, so it dims the resting shine too)"""
    return {"Leuchten": shine, "Leuchtfarbe": tuple(v * flash for v in hexa(code)), "Glutfarbe": hexa(code), "GlutkarteStaerke": power, "Metall": 0.0, "Rauheit": rough}


# light: whose arm; meshes: field -> parts; values: scalars and colours of the material; data: measures that differ from the light;
# rules: values written to the light asset; also_light: the parts go into the light asset itself; new: the arm is made from another one
ARMS = {
    "Blutrose": {
        "light": "Russrose", "picture": "T_Blutrose",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "shoulder_mesh": "Bluete"},
        "values": glow("ff2418", 0.6), "data": {"heart_light_scale": 0.05},
    },
    "Schwelklee": {
        "light": "Glimmklee", "picture": "T_Schwelklee",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Blatt", "leaf_mesh": "Blatt"},
        "values": glow("ff4a14", 1.0), "data": {"heart_light_scale": 0.3},
    },
    "Schwarzmohn": {
        "light": "Funkenmohn", "picture": "T_Schwarzmohn",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "petal_mesh": "Bluetenblatt", "capsule_mesh": "Kapsel"},
        "values": glow("a860e0", 1.0, flash=0.04), "data": {"heart_light_scale": 0.02},
    },
    # before the Wuergwinde, whose look starts as a copy of this arm
    "SchlotwindeNeu": {
        "light": "Schlotwinde", "picture": "T_SchlotwindeNeu", "also_light": True,
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Blatt", "leaf_mesh": "Trichter"},
        "values": glow("ff6a10", 0.2), "data": {},
    },
    "Wuergwinde": {
        "light": "Schlotwinde", "picture": "T_Wuergwinde",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Blatt", "leaf_mesh": "Trichter"},
        "values": glow("ff1030", 1.0), "data": {"heart_light_scale": 0.3},
    },
    "Faulblatt": {
        "light": "Taublatt", "picture": "T_Faulblatt", "foul_water": True,
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Trichter", "leaf_mesh": "Trichter",
                   "petal_mesh": "Bluetenblatt"},
        "values": glow("7a4ad0", 1.0), "data": {"heart_light_scale": 0.35},
    },
    "Fluesterhalm": {
        "light": "Windhalm", "picture": "T_Fluesterhalm",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Aehre"},
        "values": glow("c01838", 1.0), "data": {"tip_size": 12.0, "heart_light_scale": 0.35},
        "rules": {"whisper_hits": 3, "whisper_seconds": 5.0},
    },
    "Milchstern": {
        "light": "Milchstern", "picture": "T_Milchstern", "also_light": True, "new": "Raureifdorn", "special": "STAR_DROP",
        "plant": ("Milchstern", "Gallstern", "d8d4ff", "d8961c", "Aschenmark/Milchstern"),
        "meshes": {"finger_meshes": STEMS, "arm_meshes": ["Halm_1"], "vine_meshes": ["Ranke"], "tip_mesh": "Bluete", "leaf_mesh": "Bluete"},
        "values": dict(glow("cfd8ff", 0.0, 0.05, 0.4), Silber=0.72, Grundton=(0.78, 0.80, 0.84)),     # the stems of the picture are too blue
        "data": {"leaf_count": 9, "leaf_size": 9.0, "tip_size": 13.0, "finger_length": 16.0, "finger_thickness": 0.45, "arm_thickness": 0.55, "special_range": 1400.0, "special_radius": 650.0,
                 "special_seconds": 8.0, "special_count": 3, "special_damage": 6.0, "special_share": 0.25, "fire_interval": 1.4, "saft_per_shot": 5.0, "bar_size": 10},
        "plate": ("Stella lactea", [("Sternblüte", "öffnet sich nur unter klarem Himmel"), ("Sterntropfen", "macht den stark, auf den er fällt"),
                                    ("Milchstängel", "der Saft leuchtet bis zum Morgen")]),
    },
    "Gallstern": {
        "light": "Milchstern", "picture": "T_Gallstern",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": STEMS, "vine_meshes": ["Ranke"], "tip_mesh": "Bluete", "leaf_mesh": "Bluete"},
        "values": glow("e8a020", 2.0), "data": {"leaf_count": 9, "leaf_size": 11.0, "tip_size": 15.0},
    },
    "Hainschoessling": {
        "light": "Hainschoessling", "picture": "T_Hainschoessling", "also_light": True, "new": "Raureifdorn", "special": "CLEANSE",
        "plant": ("Hainschössling", "Wundtrieb", "ffdc7a", "c81c30", "Aschenmark/Hainschoessling"),
        "meshes": {"finger_meshes": STEMS, "arm_meshes": ["Halm_1"], "vine_meshes": ["Ranke"], "tip_mesh": "Blatt", "leaf_mesh": "Laub"},
        "values": dict(glow("ffd060", 0.0, 0.015, 0.55), Silber=0.35, Grundton=(0.8, 0.62, 0.3)),     # old gold, not yellow
        "data": {"leaf_count": 16, "leaf_size": 12.0, "tip_size": 14.0, "finger_length": 16.0, "finger_thickness": 0.5, "arm_thickness": 0.6, "special_range": 800.0, "special_radius": 450.0,
                 "special_seconds": 4.0, "special_count": 3, "special_damage": 8.0, "special_share": 0.1, "fire_interval": 1.8, "saft_per_shot": 6.0, "bar_size": 8},
        "plate": ("Surculus nemoris", [("Jungblatt", "trinkt das Verderbte aus dem Boden"), ("Goldader", "führt reines Licht bis in die Wurzel"),
                                       ("Drehstamm", "wächst der Sonne nach")]),
    },
    "Wundtrieb": {
        "light": "Hainschoessling", "picture": "T_Wundtrieb",
        "meshes": {"finger_meshes": STEMS, "arm_meshes": ["Halm_3"], "vine_meshes": ["Ranke"], "tip_mesh": "Blatt", "leaf_mesh": "Laub"},
        "values": glow("d01020", 1.5), "data": {"leaf_count": 16, "leaf_size": 13.0, "tip_size": 15.0},
    },
}


def log(text):
    unreal.log_warning("[Schattenarm] " + text)


def add_glow_mask():
    material = unreal.load_asset(FOLDER + "/M_Halm")
    if "GlutkarteStaerke" in [str(n) for n in library.get_scalar_parameter_names(material)]:
        return material

    def node(kind, x, y, **properties):
        expression = library.create_material_expression(material, kind, x, y)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    before = library.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR)
    out = library.get_material_property_input_node_output_name(material, P.MP_EMISSIVE_COLOR)
    card = node(unreal.MaterialExpressionTextureSampleParameter2D, -1000, 2600, parameter_name="Glutkarte", texture=unreal.load_asset(BLACK),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    colour = node(unreal.MaterialExpressionVectorParameter, -1000, 2850, parameter_name="Glutfarbe", default_value=unreal.LinearColor(1, 1, 1, 1))
    power = node(unreal.MaterialExpressionScalarParameter, -1000, 3050, parameter_name="GlutkarteStaerke", default_value=0.0)
    lit = node(unreal.MaterialExpressionMultiply, -700, 2650)
    library.connect_material_expressions(card, "R", lit, "A")
    library.connect_material_expressions(colour, "", lit, "B")
    strong = node(unreal.MaterialExpressionMultiply, -500, 2700)
    library.connect_material_expressions(lit, "", strong, "A")
    library.connect_material_expressions(power, "", strong, "B")
    total = node(unreal.MaterialExpressionAdd, -250, 2700)
    library.connect_material_expressions(before, out, total, "A")
    library.connect_material_expressions(strong, "", total, "B")
    library.connect_material_property(total, "", P.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    log("glow mask added to M_Halm")
    return material


def bring(name, part):
    """Imports a part anew; importing over an existing mesh would keep the old shape"""
    mesh_name = "SM_{}_{}".format(name, part)
    path = "{}/{}/{}".format(FOLDER, name, mesh_name)
    fbx = os.path.join(SOURCES, name, "05_pflanzenarm", mesh_name + ".fbx")
    if not os.path.exists(fbx):
        raise RuntimeError("missing " + fbx)
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    for key, value in {"filename": fbx, "destination_path": "{}/{}".format(FOLDER, name), "destination_name": mesh_name, "replace_existing": True,
                       "automated": True, "save": True, "options": ui}.items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    mesh = unreal.load_asset(path)
    # Bent along splines, so no Nanite; nothing collides with them
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", nanite)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    unreal.EditorStaticMeshLibrary.set_generate_lightmap_uv(mesh, False)
    return mesh


def make_material(name, spec, master):
    path = "{}/MI_Halm_{}".format(FOLDER, name)
    instance = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        "MI_Halm_" + name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, master)
    picture = "{}/{}/{}".format(PROPS, spec["light"], spec["picture"])
    for parameter, kind in {"Textur": "_basecolor", "Normalkarte": "_normal", "Glutkarte": "_glut"}.items():
        texture = unreal.load_asset(picture + kind)
        if texture is None and kind == "_glut":
            continue
        if texture is None:
            raise RuntimeError("missing " + picture + kind)
        library.set_material_instance_texture_parameter_value(instance, parameter, texture)
    for key, value in dict({"Silber": 0.0, "Glut": 0.0}, **spec["values"]).items():
        if isinstance(value, tuple):
            library.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
        else:
            library.set_material_instance_scalar_parameter_value(instance, key, value)
    assets.save_loaded_asset(instance, False)
    return instance


def foul_water():
    """The water of the Faulblatt: the plant water of the Taublatt gone bad, violet black and thick (UVaelElementSource::bFoul)"""
    water = "/Game/VFX/Water"
    target = water + "/Sources/DA_ElementSource_Water_Faulblatt"
    found = [p.split(".")[0] for p in assets.list_assets(water, recursive=True)]
    made = {}
    for new, base, colours, scalars in (
            ("MI_Water_Faulblatt", "MI_Water_Taublatt", {"DeepColor": (0.012, 0.002, 0.02), "ShallowColor": (0.05, 0.016, 0.09)},
             {"Murkiness": 0.9, "EmissiveStrength": 0.12, "WobbleStrength": 1.4}),
            ("MI_Water_Wave_Faulblatt", "MI_Water_Wave_Taublatt", {"DeepColor": (0.006, 0.001, 0.01), "MidColor": (0.035, 0.008, 0.07),
                                                                   "CrestColor": (0.16, 0.05, 0.3), "FoamColor": (0.42, 0.28, 0.55)}, {"EmissiveStrength": 0.12})):
        source = next(p for p in found if p.endswith("/" + base))
        path = source.rsplit("/", 1)[0] + "/" + new
        instance = unreal.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source, path)
        for key, value in colours.items():
            library.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
        for key, value in scalars.items():
            library.set_material_instance_scalar_parameter_value(instance, key, value)
        assets.save_loaded_asset(instance, False)
        made[new] = instance
    source = unreal.load_asset(target) if assets.does_asset_exist(target) else assets.duplicate_asset(water + "/Sources/DA_ElementSource_Water_Taublatt", target)
    for key, value in {"source_name": "Faulwasser (Faulblatt)", "foul": True, "foul_damage_per_second": 5.0, "foul_pool_water": 2.5, "foul_dry_per_second": 0.4,
                       "material": made["MI_Water_Faulblatt"], "wave_material": made["MI_Water_Wave_Faulblatt"],
                       "glow_color": unreal.LinearColor(0.2, 0.05, 0.4, 1.0), "particle_color": unreal.LinearColor(0.2, 0.08, 0.34, 0.9),
                       "viscosity": 0.6}.items():
        source.set_editor_property(key, value)
    assets.save_loaded_asset(source, False)
    return source


def new_arm(spec):
    """An arm that has no asset yet: a copy of another one with its own plant, its own way to fight and its plate"""
    light = spec["light"]
    path = "{}/DA_Pflanzenarm_{}".format(FOLDER, light)
    names = spec["plant"]
    plant_path = "{}/DA_Pflanze_{}".format(FOLDER.replace("Pflanzenarm", "Pflanzen"), light)
    if not assets.does_asset_exist(plant_path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        plant = tools.create_asset("DA_Pflanze_" + light, plant_path.rsplit("/", 1)[0], unreal.VaelPlantData, factory)
        plant.set_editor_property("plant_id", light)
        plant.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/{}/SM_{}".format(names[4], light)))
        plant.set_editor_property("material", unreal.load_asset("/Game/Vael/Requisiten/{}/MI_{}".format(names[4], light)))
    plant = unreal.load_asset(plant_path)
    plant.set_editor_property("light_name", names[0])
    plant.set_editor_property("shadow_name", names[1])
    plant.set_editor_property("light_only", False)
    for key, code in (("color", names[2]), ("shadow_color", names[3])):
        c = hexa(code)
        plant.set_editor_property(key, unreal.LinearColor(c[0], c[1], c[2], 1.0))
    assets.save_loaded_asset(plant, False)
    arm = unreal.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset("{}/DA_Pflanzenarm_{}".format(FOLDER, spec["new"]), path)
    arm.set_editor_property("plant", plant)
    for field in ("wheel_picture", "wheel_shadow_picture", "shadow_texture"):
        arm.set_editor_property(field, None)
    arm.set_editor_property("special", getattr(unreal.VaelArmSpecial, spec["special"]))
    latin, figures = spec["plate"]
    arm.set_editor_property("latin_name", latin)
    plate = []
    for title, note in figures:
        figure = unreal.VaelPlateFigure()
        figure.set_editor_property("title", title)
        figure.set_editor_property("note", note)
        plate.append(figure)
    arm.set_editor_property("figures", plate)


def make_arm(name, spec, master):
    if "new" in spec:
        new_arm(spec)
    material = make_material(name, spec, master)
    parts = {}
    for value in spec["meshes"].values():
        for part in (value if isinstance(value, list) else [value]):
            if part is not None and part not in parts:
                mesh = bring(name, part)
                mesh.set_material(0, material)
                assets.save_loaded_asset(mesh, False)
                box = mesh.get_bounding_box()
                log("{} {} triangles, {:.1f} x {:.1f} x {:.1f} cm".format(mesh.get_name(), mesh.get_num_triangles(0), box.max.x - box.min.x,
                                                                        box.max.y - box.min.y, box.max.z - box.min.z))
                parts[part] = mesh
    light_path = "{}/DA_Pflanzenarm_{}".format(FOLDER, spec["light"])
    light = unreal.load_asset(light_path)
    if not spec.get("also_light"):
        light.set_editor_property("shadow_look", None)
        path = "{}/DA_Schattenarm_{}".format(FOLDER, name)
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        look = assets.duplicate_asset(light_path, path)
    else:
        look = light
    look.set_editor_property("material", material)
    if light.get_editor_property("special") != unreal.VaelArmSpecial.NONE:
        look.set_editor_property("part_material", material)     # arms with a way of their own show this one on the fingertips
    for field, value in spec["meshes"].items():
        look.set_editor_property(field, [parts[p] for p in value] if isinstance(value, list) else (parts[value] if value is not None else None))
    for key, value in spec["data"].items():
        look.set_editor_property(key, value)
    if spec.get("foul_water"):
        look.set_editor_property("water_source", foul_water())
    assets.save_loaded_asset(look, False)
    if look != light:
        for key, value in spec.get("rules", {}).items():
            light.set_editor_property(key, value)
        light.set_editor_property("shadow_look", look)
        assets.save_loaded_asset(light, False)
    log(name + " done")


def main():
    only = os.environ.get("VAEL_ARM")
    master = add_glow_mask()
    for name, spec in ARMS.items():
        if only is None or name in only.split(","):
            try:
                make_arm(name, spec, master)
            except Exception as error:
                log("ERROR {}: {}".format(name, error))


main()
