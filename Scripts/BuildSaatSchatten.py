# Baut die acht Schattenformen der Aschenmark-Saatpflanzen und die neue Schlotwinde ins Spiel (Tripo-Modelle vom 13.12.2026,
# nachgebessert von Tools/Pflanzenarm/schattenmodelle.py, dort 04_export).
#
# - /Game/Vael/Requisiten/Aschenmark/<Lichtform>/: SM_<Schatten>, T_<Schatten>_{basecolor,normal,roughness,glut}, MI_<Schatten>.
#   Der Garten (UVaelGardenSettings, ShadowMesh) findet das Modell am Namen.
# - Schlotwinde: SM_Schlotwinde wird durch das neue Modell ersetzt, seine Texturen heißen T_SchlotwindeNeu_*. Die alten
#   T_Schlotwinde_* bleiben, der Pflanzenarm (MI_Halm_Schlotwinde) braucht sie.
# - M_AM_Saatpflanze: Textur, Leuchtmaske (Glutkarte) in einer Farbe, die langsam atmet, und ein leichtes Wiegen.
# - M_Floromant_Pflanze bekommt dieselbe Leuchtmaske dazu (schwarz, wo keine gesetzt ist), dazu MI_Floromant_<Schatten>;
#   DA_Pflanze_<Lichtform> zeigt auf das Schattenmodell.
#
# Mit geschlossenem Editor, nach einem Build:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSaatSchatten.py" -AllowCommandletRendering -unattended -nosplash
#   VAEL_NUR_MATERIAL=1   ohne Import
# Danach die Fernmodelle, im vollen Editor (im Commandlet geht das nicht):
#   VAEL_LOD=1  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Scripts/BuildSaatSchatten.py" -unattended

import os

import unreal

QUELLEN = "C:/Projekte/Vael_Quellen/"
ZIEL = "/Game/Vael/Requisiten/Aschenmark"
MASTER = ZIEL + "/M_AM_Saatpflanze"
KIT = "/Game/Vael/Characters/Floromant"
NUR_MATERIAL = os.environ.get("VAEL_NUR_MATERIAL") == "1"

# light form, source folder and model name, export folder, texture name, glow colour, strength in the garden, in the fight, sway in cm
PLANTS = [
    ("Glimmklee", "Schwelklee", "04_export", "Schwelklee", "ff4a14", 1.6, 1.0),
    ("Funkenmohn", "Schwarzmohn", "04_export", "Schwarzmohn", "a860e0", 1.6, 1.6),
    ("Taublatt", "Faulblatt", "04_export", "Faulblatt", "7a4ad0", 1.4, 0.6),
    ("Windhalm", "Fluesterhalm", "04_export", "Fluesterhalm", "c01838", 2.0, 2.5),
    ("Russrose", "Blutrose", "04_export", "Blutrose", "ff1428", 1.6, 1.4),
    ("Milchstern", "Gallstern", "04_export", "Gallstern", "e8a020", 1.6, 1.4),
    ("Hainschoessling", "Wundtrieb", "04_export", "Wundtrieb", "d81430", 1.8, 0.8),
    ("Schlotwinde", "Wuergwinde", "04_export", "Wuergwinde", "ff1030", 2.0, 0.4),
    ("Schlotwinde", "Schlotwinde", "04_export_v2", "SchlotwindeNeu", "ff6a10", 1.6, 0.6),
]

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
S = unreal.MaterialSamplerType
P = unreal.MaterialProperty
BLACK = "/Engine/EngineResources/Black"
notes = []


def log(text):
    unreal.log_warning("[SaatSchatten] " + text)


def lin(code):
    def one(c):
        v = int(c, 16) / 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return unreal.LinearColor(one(code[0:2]), one(code[2:4]), one(code[4:6]), 1.0)


def bring(path, folder, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", folder), ("destination_name", name), ("replace_existing", True),
                       ("automated", True), ("save", True)):
        task.set_editor_property(key, value)
    if options is not None:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    asset = unreal.load_asset(folder + "/" + name)
    if asset is None:
        notes.append("import failed: " + path)
    return asset


def import_all():
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(key, value)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    for light, name, export, look, _, _, _ in PLANTS:
        source, folder = QUELLEN + name + "/" + export + "/", ZIEL + "/" + light
        for kind, ending in (("basecolor", "png"), ("glut", "png"), ("normal", "jpg"), ("roughness", "jpg")):
            picture = bring("{}T_{}_{}.{}".format(source, name, kind, ending), folder, "T_{}_{}".format(look, kind))
            if picture is None:
                continue
            if kind == "normal":
                picture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            elif kind != "basecolor":
                picture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            picture.set_editor_property("srgb", kind == "basecolor")
            picture.set_editor_property("max_texture_size", 1024 if kind == "glut" else 2048)
            assets.save_loaded_asset(picture, False)
        mesh = bring("{}SM_{}.fbx".format(source, name), folder, "SM_" + name, ui)


def lighter_from_afar():
    """Three LODs per model; the reduction only answers in the full editor, not in a commandlet"""
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for light, name, _, _, _, _, _ in PLANTS:
        mesh = unreal.load_asset("{}/{}/SM_{}".format(ZIEL, light, name))
        settings = []
        for percent, screen in ((1.0, 1.0), (0.35, 0.3), (0.1, 0.1)):
            setting = unreal.StaticMeshReductionSettings()
            setting.set_editor_property("percent_triangles", percent)
            setting.set_editor_property("screen_size", screen)
            settings.append(setting)
        options = unreal.StaticMeshReductionOptions()
        options.set_editor_property("auto_compute_lod_screen_size", False)
        options.set_editor_property("reduction_settings", settings)
        subsystem.set_lods(mesh, options)
        assets.save_loaded_asset(mesh, False)
        log("{}: triangles {}".format(name, [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]))


class Graph:
    def __init__(self, material, left=0, top=0):
        self.material, self.rows, self.left, self.top = material, {}, left, top

    def node(self, kind, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = library.create_material_expression(self.material, kind, self.left - 300 * column, self.top + 150 * row)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def link(self, source, target, pin="", out=""):
        if not library.connect_material_expressions(source, out, target, pin):
            notes.append("link failed: {} -> {}.{}".format(source.get_name(), target.get_name(), pin))

    def op(self, kind, column, a, b):
        expression = self.node(kind, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def one(self, kind, column, a):
        expression = self.node(kind, column)
        self.link(a, expression)
        return expression

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def mask(self, source, column, **channels):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, **dict({"r": False, "g": False, "b": False, "a": False}, **channels))
        self.link(source, expression)
        return expression

    def texture(self, name, column, sampler, default):
        return self.node(unreal.MaterialExpressionTextureSampleParameter2D, column, parameter_name=name, sampler_type=sampler,
                         texture=unreal.load_asset(default))

    def glow(self, seed=None):
        """Mask x colour x strength, breathing slowly, every plant in its own rhythm"""
        karte = self.texture("Glutkarte", 7, S.SAMPLERTYPE_COLOR, BLACK)
        place = self.node(unreal.MaterialExpressionObjectPositionWS, 8)
        seed = self.mul(6, self.add(7, self.mask(place, 7, r=True), self.mask(place, 7, g=True)), self.const(0.0013, 7))
        time = self.node(unreal.MaterialExpressionTime, 8)
        phase = self.add(5, self.mul(6, time, self.scalar("PulsTempo", 0.13, 7)), seed)
        pulse = self.add(3, self.const(1.0, 4), self.mul(4, self.one(unreal.MaterialExpressionSine, 5, phase), self.scalar("PulsAnteil", 0.3, 5)))
        colour = self.node(unreal.MaterialExpressionVectorParameter, 6, parameter_name="Glutfarbe", default_value=unreal.LinearColor(1, 1, 1, 1))
        lit = self.mul(4, self.mask(karte, 6, r=True), self.mask(colour, 5, r=True, g=True, b=True))
        return self.mul(2, self.mul(3, lit, self.mul(4, self.scalar("Glut", 0.0, 5), self.scalar("GlutStaerke", 1.0, 5))), pulse), seed, time


def build_master():
    if assets.does_asset_exist(MASTER):
        material = unreal.load_asset(MASTER)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset("M_AM_Saatpflanze", ZIEL, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", True)
    g = Graph(material)
    glow, seed, time = g.glow()
    library.connect_material_property(g.texture("BaseColor", 2, S.SAMPLERTYPE_COLOR, "/Engine/EngineResources/DefaultTexture"), "RGB", P.MP_BASE_COLOR)
    library.connect_material_property(g.texture("Normal", 2, S.SAMPLERTYPE_NORMAL, "/Engine/EngineMaterials/DefaultNormal"), "RGB", P.MP_NORMAL)
    # Tripo leaves some parts as wet as varnish: never smoother than "GlanzGrenze"
    rough = g.op(unreal.MaterialExpressionMax, 2, g.mask(g.texture("Roughness", 4, S.SAMPLERTYPE_MASKS, "/Engine/EngineResources/Black"), 3, r=True),
                 g.scalar("GlanzGrenze", 0.38, 3))
    library.connect_material_property(rough, "", P.MP_ROUGHNESS)
    library.connect_material_property(glow, "", P.MP_EMISSIVE_COLOR)
    # Sway: more the higher up, two slow sines
    local = g.node(unreal.MaterialExpressionLocalPosition, 6)
    share = g.one(unreal.MaterialExpressionSaturate, 4, g.op(unreal.MaterialExpressionDivide, 5, g.mask(local, 5, b=True), g.scalar("Hoehe", 100.0, 6)))
    amount = g.mul(2, g.mul(3, share, share), g.scalar("Schwanken", 1.0, 3))
    swing = g.add(4, g.mul(5, time, g.scalar("SchwankTempo", 0.3, 6)), seed)
    sway = g.op(unreal.MaterialExpressionAppendVector, 2, g.op(unreal.MaterialExpressionAppendVector, 3, g.one(unreal.MaterialExpressionSine, 3, swing),
                g.one(unreal.MaterialExpressionSine, 3, g.mul(4, swing, g.const(0.7, 5)))), g.const(0.0, 3))
    library.connect_material_property(g.mul(1, sway, amount), "", P.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def add_glow_to_kit():
    """The plants the Floromant sows in a fight: the glow mask on top of seam and flash, black for all that have none"""
    material = unreal.load_asset(KIT + "/Materialien/M_Floromant_Pflanze")
    if material is None:
        notes.append("M_Floromant_Pflanze missing")
        return None
    if "Glut" not in [str(n) for n in library.get_scalar_parameter_names(material)]:
        before = library.get_material_property_input_node(material, P.MP_EMISSIVE_COLOR)
        out = library.get_material_property_input_node_output_name(material, P.MP_EMISSIVE_COLOR)
        g = Graph(material, -300, 2600)
        glow, _, _ = g.glow()
        total = g.node(unreal.MaterialExpressionAdd, 1)
        g.link(before, total, "A", out)
        g.link(glow, total, "B")
        library.connect_material_property(total, "", P.MP_EMISSIVE_COLOR)
        library.recompile_material(material)
        assets.save_loaded_asset(material, False)
        log("glow mask added to M_Floromant_Pflanze")
    return material


def instance(path, master, textures, scalars, colour):
    folder, name = path.rsplit("/", 1)
    mi = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, master)
    for key, value in textures.items():
        if value is None:
            notes.append("{}: no texture for {}".format(name, key))
        else:
            library.set_material_instance_texture_parameter_value(mi, key, value)
    for key, value in scalars.items():
        library.set_material_instance_scalar_parameter_value(mi, key, value)
    library.set_material_instance_vector_parameter_value(mi, "Glutfarbe", lin(colour))
    library.update_material_instance(mi)
    assets.save_loaded_asset(mi, False)
    return mi


def main():
    if not NUR_MATERIAL:
        import_all()
    master, kit = build_master(), add_glow_to_kit()
    for light, name, _, look, colour, glow, sway in PLANTS:
        folder = ZIEL + "/" + light
        mesh = unreal.load_asset("{}/SM_{}".format(folder, name))
        if mesh is None:
            notes.append("SM_{} missing".format(name))
            continue
        box = mesh.get_bounding_box()
        picture = {k: unreal.load_asset("{}/T_{}_{}".format(folder, look, k)) for k in ("basecolor", "normal", "roughness", "glut")}
        mi = instance("{}/MI_{}".format(folder, name), master,
                      {"BaseColor": picture["basecolor"], "Normal": picture["normal"], "Roughness": picture["roughness"], "Glutkarte": picture["glut"]},
                      {"Glut": glow, "Hoehe": box.max.z, "Schwanken": sway}, colour)
        slots = list(mesh.get_editor_property("static_materials"))
        for slot in slots:
            slot.set_editor_property("material_interface", mi)
        mesh.set_editor_property("static_materials", slots)
        assets.save_loaded_asset(mesh, False)

        fight = instance("{}/Materialien/MI_Floromant_{}".format(KIT, name), kit,
                         {"BaseColorMap": picture["basecolor"], "NormalMap": picture["normal"], "Glutkarte": picture["glut"]},
                         {"Glut": glow, "WindStrength": 2.0}, colour)
        data = unreal.load_asset("{}/Pflanzen/DA_Pflanze_{}".format(KIT, light))
        if data is None:
            log("{}: no DA_Pflanze, only in the garden".format(light))
        elif name != light:
            data.set_editor_property("shadow_mesh", mesh)
            data.set_editor_property("shadow_material", fight)
            assets.save_loaded_asset(data, False)
        log("{}: z {:.1f} to {:.1f} cm, {} slots, {} LODs".format(name, box.min.z, box.max.z, len(slots), mesh.get_num_lods()))
    # models whose foot lies below their origin now stand with it in the earth: which ones are that?
    for path in assets.list_assets(KIT + "/Pflanzen", recursive=False):
        data = unreal.load_asset(path)
        if isinstance(data, unreal.VaelPlantData) and data.get_editor_property("mesh") is not None:
            box = data.get_editor_property("mesh").get_bounding_box()
            log("foot of {}: {:.1f} of {:.0f} cm".format(data.get_name(), box.min.z, box.max.z))
    for note in notes:
        log("NOTE " + note)
    log("done")


if os.environ.get("VAEL_LOD") == "1":
    lighter_from_afar()
    unreal.SystemLibrary.quit_editor()
else:
    main()
