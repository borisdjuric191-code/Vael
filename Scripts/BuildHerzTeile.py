# Region 5, das Herz: importiert die Teile aus Tools/Herz/herz_teile.py (Vael_Quellen/Herz/04_export) und baut ihre Materialien.
# Rot und Nid (Boris 16.12.2026): Fleisch dunkelrot und nass, Adern glühen Nid-violett im Herzschlag, Fäden mit Glitzerperlen,
# rote Wachskerzen mit flackernden Flammen, rotes Satintuch, eine Haut, hinter der Hände glühen, ein dunkler Spiegel.
# Der Herzschlag: MPC_Herzschlag.Schlag (0..1), gesetzt von AVaelHerzschlag; Adern, Fäden, Haut und Nid pulsieren mit.
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildHerzTeile.py" -AllowCommandletRendering -unattended -nosplash
import os

import unreal

SOURCE = "C:/Projekte/Vael_Quellen/Herz/04_export"
TEILE = "/Game/Vael/Welt/Herz/Teile"
MATS = "/Game/Vael/Welt/Herz/Materialien"
MPC_PATH = "/Game/Vael/Welt/Herz/MPC_Herzschlag"
MUD_NORMAL = "/Game/Megascans/Surfaces/HeavyMud/T_HeavyMud_N"

# Teil: (Materialien je Slot, Nanite, Kollision am Mesh)
PIECES = {
    "SM_HZ_Kammerboden": (["M_HZ_Fleisch"], False, True),
    "SM_HZ_Kammerwand": (["M_HZ_Fleisch"], True, True),
    "SM_HZ_Becken": (["M_HZ_Fleisch"], False, True),
    "SM_HZ_Nidspiegel": (["M_HZ_Nid"], False, False),
    "SM_HZ_Aorta": (["M_HZ_Fleisch"], False, True),
    "SM_HZ_Papillarmuskel": (["MI_HZ_Muskel", "M_HZ_Faden"], True, False),
    "SM_HZ_Sehnenfaeden": (["M_HZ_Faden", "M_HZ_Perle"], False, False),
    "SM_HZ_Fadenvorhang": (["M_HZ_Faden", "M_HZ_Perle"], True, False),
    "SM_HZ_Kerzen_A": (["M_HZ_Wachs", "M_HZ_Docht", "M_HZ_Flamme"], False, False),
    "SM_HZ_Kerzen_B": (["M_HZ_Wachs", "M_HZ_Docht", "M_HZ_Flamme"], False, False),
    "SM_HZ_Kerzen_C": (["M_HZ_Wachs", "M_HZ_Docht", "M_HZ_Flamme"], False, False),
    "SM_HZ_Kerze": (["M_HZ_Wachs", "M_HZ_Docht", "M_HZ_Flamme"], False, False),
    "SM_HZ_Tuchbahn": (["M_HZ_Tuch"], False, False),
    "SM_HZ_Tuchhaufen": (["M_HZ_Tuch"], False, False),
    "SM_HZ_Verhuellte_A": (["M_HZ_Tuch"], False, False),
    "SM_HZ_Verhuellte_B": (["M_HZ_Tuch"], False, False),
    "SM_HZ_Haendewand": (["M_HZ_Haut"], True, False),
    "SM_HZ_Klappe": (["MI_HZ_Klappe"], False, False),
    "SM_HZ_Spiegel": (["M_HZ_Rahmen", "M_HZ_Spiegel", "M_HZ_Stufe"], False, True),
    "SM_HZ_Lichtkegel": (["M_HZ_Licht"], False, False),
}

# The Tripo models (16.12.2026, prepared by Tools/Herz/herz_tripo.py): Nanite, own textures, slot 1 = flame or the mirror glass,
# complex collision where one walks or bumps into them
TRIPO = {
    "Kerze_Hoch": ("M_HZ_Flamme", False),
    "Kerze_Halb": ("M_HZ_Flamme", False),
    "Kerze_Stumpf": ("M_HZ_Flamme", False),
    "Kerzengruppe_Klein": ("M_HZ_Flamme", False),
    "Kerzengruppe_Gross": ("M_HZ_Flamme", False),
    "Kerzenaltar": ("M_HZ_Flamme", True),
    "Kerzenstaender": ("M_HZ_Flamme", True),
    "Wachskante": ("M_HZ_Flamme", False),
    "Spiegel_mit_Stufen": ("M_HZ_Spiegel", True),
    "Verhuellte_Liegend": ("M_HZ_Flamme", False),
}
TEX = TEILE + "/Tripo"
KARTEN = ("basecolor", "normal", "roughness", "metallic")

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
notes = []


def log(message):
    unreal.log_warning("[BuildHerzTeile] " + str(message))


# ---------------------------------------------------------------- Import

def import_pieces(pieces=None):
    for name, (_, nanite, _) in (pieces or PIECES).items():
        fbx = os.path.join(SOURCE, name + ".fbx")
        if not os.path.exists(fbx):
            raise FileNotFoundError(fbx + " fehlt - zuerst Tools/Herz/herz_teile.py in Blender laufen lassen")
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
        data.set_editor_property("build_nanite", nanite)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", fbx)
        task.set_editor_property("destination_path", TEILE)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset("{}/{}".format(TEILE, name))
        if mesh is None:
            raise RuntimeError(name + " wurde nicht importiert")
        box = mesh.get_bounding_box()
        log("{}: {:.0f} x {:.0f} x {:.0f} cm".format(name, box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z))
    log("Teile importiert")


def import_tripo():
    for name in TRIPO:
        tasks = []
        for karte in KARTEN:
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", os.path.join(SOURCE, "Tripo", "T_HZ_{}_{}.jpg".format(name, karte)))
            task.set_editor_property("destination_path", TEX)
            task.set_editor_property("destination_name", "T_HZ_{}_{}".format(name, karte))
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            tasks.append(task)
        tools.import_asset_tasks(tasks)
        for karte in KARTEN:
            tex = unreal.load_asset("{}/T_HZ_{}_{}".format(TEX, name, karte))
            if tex is None:
                raise RuntimeError("Textur fehlt: {} {}".format(name, karte))
            if karte != "basecolor":
                tex.set_editor_property("srgb", False)
            if karte == "normal":
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            elif karte != "basecolor":
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            assets.save_loaded_asset(tex, False)
        PIECES["SM_HZ_" + name] = ([None, TRIPO[name][0]], True, TRIPO[name][1])
    # the meshes go the same way as the others (Nanite on)
    global_pieces = dict(PIECES)
    for key in [k for k in global_pieces if k[6:] not in TRIPO]:
        del global_pieces[key]
    import_pieces(global_pieces)
    log("Tripo-Teile importiert")


def material_tripo():
    """One PBR material for all Tripo pieces, the maps as parameters (MI_HZ_<Name>)"""
    m = new_material("M_HZ_Tripo")
    first = next(iter(TRIPO))
    nodes = {}
    for k, (karte, sampler) in enumerate((("basecolor", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                                          ("normal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                                          ("roughness", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
                                          ("metallic", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS))):
        t = library.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, k * 300)
        t.set_editor_property("parameter_name", karte)
        t.set_editor_property("texture", unreal.load_asset("{}/T_HZ_{}_{}".format(TEX, first, karte)))
        t.set_editor_property("sampler_type", sampler)
        nodes[karte] = t
    hell = library.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 0)
    k = library.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, -150)
    k.set_editor_property("parameter_name", "Helligkeit")
    k.set_editor_property("default_value", 1.0)
    library.connect_material_expressions(nodes["basecolor"], "RGB", hell, "A")
    library.connect_material_expressions(k, "", hell, "B")
    library.connect_material_property(hell, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(nodes["normal"], "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(nodes["roughness"], "R", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(nodes["metallic"], "R", unreal.MaterialProperty.MP_METALLIC)
    finish(m)
    for name in TRIPO:
        path = "{}/MI_HZ_{}".format(MATS, name)
        mi = unreal.load_asset(path) if assets.does_asset_exist(path) else \
            tools.create_asset("MI_HZ_" + name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", m)
        for karte in KARTEN:
            library.set_material_instance_texture_parameter_value(mi, karte, unreal.load_asset("{}/T_HZ_{}_{}".format(TEX, name, karte)))
        assets.save_loaded_asset(mi, False)
        PIECES["SM_HZ_" + name][0][0] = "MI_HZ_" + name
    return m


# ---------------------------------------------------------------- Materials

class Graph:
    """Places material nodes in columns and checks every link"""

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
            notes.append("link failed: {} -> {}.{} ({})".format(source.get_name(), target.get_name(), target_input, self.material.get_name()))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def color(self, name, rgb, column):
        parameter = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name,
                              default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(parameter, column - 1)

    def op(self, expression_class, column, a, b):
        expression = self.node(expression_class, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(self, column, a, b):
        return self.op(unreal.MaterialExpressionSubtract, column, a, b)

    def power(self, column, a, exponent):
        expression = self.node(unreal.MaterialExpressionPower, column)
        self.link(a, expression, "Base")
        self.link(exponent, expression, "Exp")
        return expression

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
        expression = self.node(unreal.MaterialExpressionSaturate, column)
        self.link(source, expression)
        return expression

    def uv1(self, column, channel="r"):
        """The masks of the Blender script: U of UV channel 1 = R, V = G"""
        tc = self.node(unreal.MaterialExpressionTextureCoordinate, column + 1, coordinate_index=1)
        return self.mask(tc, column, r=channel == "r", g=channel == "g", b=False)

    def uv(self, tiling, column):
        return self.node(unreal.MaterialExpressionTextureCoordinate, column, u_tiling=tiling, v_tiling=tiling)

    def sample(self, texture, uv, column, normal=False):
        virtual = texture is not None and texture.get_editor_property("virtual_texture_streaming")
        if normal:
            sampler = unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_NORMAL if virtual else unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        else:
            sampler = unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_COLOR if virtual else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        expression = self.node(unreal.MaterialExpressionTextureSample, column, texture=texture, sampler_type=sampler)
        self.link(uv, expression, "UVs")
        return expression

    def noise(self, scale, column, levels=3, lo=0.0, hi=1.0, position=None, function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU):
        expression = self.node(unreal.MaterialExpressionNoise, column, scale=scale, levels=levels, output_min=lo, output_max=hi,
                               noise_function=function)
        self.link(position or self.node(unreal.MaterialExpressionWorldPosition, column + 1), expression)
        return expression

    def schlag(self, column):
        """The heartbeat (0..1), set by AVaelHerzschlag"""
        return self.node(unreal.MaterialExpressionCollectionParameter, column, collection=herzschlag(), parameter_name="Schlag")

    def time_pos(self, speed, column, scale=1.0):
        """World position drifting slowly upwards with time (for moving noise)"""
        t = self.mul(column + 1, self.node(unreal.MaterialExpressionTime, column + 2), self.const(speed, column + 2))
        tv = self.node(unreal.MaterialExpressionAppendVector, column + 1)
        self.link(self.const(0.0, column + 2), tv, "A")
        tv2 = self.node(unreal.MaterialExpressionAppendVector, column + 1)
        self.link(tv, tv2, "A")
        self.link(t, tv2, "B")
        # (0, 0, t) per vector
        pos = self.node(unreal.MaterialExpressionWorldPosition, column + 2)
        tz = self.node(unreal.MaterialExpressionAppendVector, column + 1)
        self.link(self.const(0.0, column + 2), tz, "A")
        self.link(self.const(0.0, column + 2), tz, "B")
        offset = self.node(unreal.MaterialExpressionAppendVector, column + 1)
        self.link(tz, offset, "A")
        self.link(t, offset, "B")
        return self.add(column, pos, offset)


_mpc = []


def herzschlag():
    if not _mpc:
        if assets.does_asset_exist(MPC_PATH):
            mpc = unreal.load_asset(MPC_PATH)
        else:
            mpc = tools.create_asset("MPC_Herzschlag", "/Game/Vael/Welt/Herz", unreal.MaterialParameterCollection,
                                     unreal.MaterialParameterCollectionFactoryNew())
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", "Schlag")
        p.set_editor_property("default_value", 0.3)
        mpc.set_editor_property("scalar_parameters", [p])
        assets.save_loaded_asset(mpc, False)
        _mpc.append(mpc)
    return _mpc[0]


def new_material(name, two_sided=False, blend=None, shading=None):
    path = "{}/{}".format(MATS, name)
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(name, MATS, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", two_sided)
    material.set_editor_property("blend_mode", blend or unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", shading or unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    return material


def finish(material):
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def out(value, prop):
    library.connect_material_property(value, "", prop)


def material_fleisch():
    """Wet, dark red muscle; veins (mask R) glow Nid-violet-red, brighter on every beat; a little brighter low on the walls"""
    m = new_material("M_HZ_Fleisch")
    g = Graph(m)
    mottle = g.noise(0.0035, 5, levels=4)
    base = g.lerp(g.color("Dunkel", (0.035, 0.003, 0.006), 5), g.color("Rot", (0.2, 0.012, 0.02), 5), mottle, 3)
    fine = g.noise(0.03, 5, levels=2)
    base = g.mul(2, base, g.add(3, g.mul(4, fine, g.const(0.5, 5)), g.const(0.75, 5)))
    out(g.mul(1, base, g.scalar("Helligkeit", 1.0, 2)), unreal.MaterialProperty.MP_BASE_COLOR)
    normal = g.sample(unreal.load_asset(MUD_NORMAL), g.uv(1.5, 4), 2, normal=True)
    flat = g.node(unreal.MaterialExpressionConstant3Vector, 3, constant=unreal.LinearColor(0, 0, 1, 1))
    out(g.lerp(flat, g.mask(normal, 2), g.scalar("Relief", 0.7, 3), 1), unreal.MaterialProperty.MP_NORMAL)
    out(g.lerp(g.const(0.18, 3), g.const(0.55, 3), fine, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.const(0.6, 2), unreal.MaterialProperty.MP_SPECULAR)
    veins = g.power(3, g.uv1(4, "r"), g.const(1.4, 4))
    beat = g.add(3, g.const(0.45, 4), g.mul(4, g.schlag(5), g.const(1.4, 5)))
    glow = g.mul(1, g.mul(2, veins, g.color("AderFarbe", (0.95, 0.04, 0.28), 3)), g.mul(2, beat, g.scalar("Glut", 2.4, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_faden():
    m = new_material("M_HZ_Faden", two_sided=True)
    g = Graph(m)
    out(g.color("Farbe", (0.09, 0.004, 0.012), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.5, 2), unreal.MaterialProperty.MP_METALLIC)
    out(g.const(0.28, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    beat = g.add(3, g.const(0.6, 4), g.schlag(4))
    glow = g.mul(1, g.mul(2, g.uv1(4, "r"), g.color("Glanz", (0.7, 0.03, 0.09), 3)), g.mul(2, beat, g.scalar("Glut", 0.8, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_perle():
    """Glass beads that catch the candle light: a few sparkle at any moment"""
    m = new_material("M_HZ_Perle")
    g = Graph(m)
    out(g.color("Farbe", (0.35, 0.02, 0.025), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.05, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.const(1.0, 2), unreal.MaterialProperty.MP_SPECULAR)
    sparkle = g.saturate(g.mul(3, g.sub(4, g.noise(0.08, 5, levels=1, position=g.time_pos(40.0, 6)), g.const(0.72, 5)), g.const(6.0, 5)), 2)
    glow = g.mul(1, g.add(2, sparkle, g.const(0.12, 3)), g.mul(2, g.color("Glitzer", (1.0, 0.25, 0.15), 3), g.scalar("Glut", 5.0, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_nid():
    """The thick Nid in the hollow: black-red, mirror-glossy, slow violet swirls inside, brighter in the middle and on the beat"""
    m = new_material("M_HZ_Nid")
    g = Graph(m)
    out(g.color("Farbe", (0.02, 0.0, 0.008), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.03, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.const(1.0, 2), unreal.MaterialProperty.MP_SPECULAR)
    swirl = g.noise(0.004, 4, levels=3, position=g.time_pos(18.0, 5))
    swirl = g.power(3, swirl, g.const(2.5, 4))
    centre = g.uv1(4, "r")       # 0 at the rim .. 1 in the middle
    beat = g.add(3, g.const(0.5, 4), g.schlag(4))
    glow = g.mul(1, g.add(2, g.mul(3, swirl, g.color("Wirbel", (0.6, 0.02, 0.35), 4)), g.mul(3, g.power(4, centre, g.const(3.0, 5)),
                                                                                          g.color("Mitte", (0.5, 0.02, 0.12), 4))),
                 g.mul(2, beat, g.scalar("Glut", 1.4, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_wachs():
    m = new_material("M_HZ_Wachs", shading=unreal.MaterialShadingModel.MSM_SUBSURFACE)
    g = Graph(m)
    colour = g.color("Farbe", (0.36, 0.012, 0.018), 3)
    out(colour, unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.32, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.color("Durchschein", (0.8, 0.05, 0.02), 3), unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    out(g.const(0.6, 2), unreal.MaterialProperty.MP_OPACITY)
    # the wax glows just under the flame
    top = g.power(3, g.uv1(4, "r"), g.const(10.0, 4))
    out(g.mul(1, top, g.mul(2, g.color("Glut", (1.0, 0.22, 0.05), 3), g.scalar("Glutstaerke", 1.8, 3))), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_docht():
    m = new_material("M_HZ_Docht")
    g = Graph(m)
    out(g.color("Farbe", (0.01, 0.008, 0.008), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.9, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    return finish(m)


def material_flamme():
    """Unlit flame: white-yellow at the root, deep orange-red at the tip, flickering (each flame by its own place)"""
    m = new_material("M_HZ_Flamme", shading=unreal.MaterialShadingModel.MSM_UNLIT)
    g = Graph(m)
    root = g.uv1(5, "r")         # 1 at the root .. 0 at the tip
    colour = g.lerp(g.color("Spitze", (1.0, 0.18, 0.03), 4), g.color("Kern", (1.0, 0.55, 0.2), 4), g.power(4, root, g.const(1.5, 5)), 3)
    flicker = g.noise(0.5, 4, levels=1, lo=0.7, hi=1.2, position=g.time_pos(220.0, 5))
    out(g.mul(1, g.mul(2, colour, flicker), g.scalar("Staerke", 3.0, 2)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_tuch():
    """Red satin: dark in the folds, a soft sheen on the ridges (H16, H25)"""
    m = new_material("M_HZ_Tuch", two_sided=True)
    g = Graph(m)
    fold = g.uv1(4, "r")
    out(g.lerp(g.color("Tief", (0.06, 0.002, 0.005), 4), g.color("Rot", (0.32, 0.006, 0.014), 4), fold, 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.lerp(g.const(0.38, 3), g.const(0.16, 3), fold, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.const(0.7, 2), unreal.MaterialProperty.MP_SPECULAR)
    out(g.mul(2, g.color("Schimmer", (0.08, 0.0, 0.005), 3), fold), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_haut():
    """The skin of hands (H24): dark, and glowing red-orange from behind where hands and faces stretch it thin, on every beat"""
    m = new_material("M_HZ_Haut", two_sided=True)
    g = Graph(m)
    out(g.color("Farbe", (0.1, 0.006, 0.01), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(0.3, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    stretch = g.power(3, g.uv1(4, "r"), g.const(1.3, 4))
    beat = g.add(3, g.const(0.55, 4), g.mul(4, g.schlag(5), g.const(1.2, 5)))
    veins = g.mul(3, g.uv1(5, "g"), g.const(0.35, 4))
    glow = g.mul(1, g.mul(2, g.add(3, stretch, veins), g.color("Glut", (1.0, 0.08, 0.04), 3)), g.mul(2, beat, g.scalar("Staerke", 3.5, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_plain(name, rgb, roughness, metallic=0.0, emissive=None):
    m = new_material(name)
    g = Graph(m)
    out(g.color("Farbe", rgb, 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(roughness, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    out(g.const(metallic, 2), unreal.MaterialProperty.MP_METALLIC)
    if emissive:
        out(g.mul(1, g.color("Leuchten", emissive, 3), g.scalar("Staerke", 1.0, 3)), unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_spiegel():
    """A black mirror; 'Portal' (0 = closed) lets a red-violet swirl rise in it when the soul opens the way into her memory"""
    m = new_material("M_HZ_Spiegel")
    g = Graph(m)
    out(g.color("Farbe", (0.005, 0.002, 0.003), 2), unreal.MaterialProperty.MP_BASE_COLOR)
    out(g.const(1.0, 2), unreal.MaterialProperty.MP_METALLIC)
    out(g.const(0.04, 2), unreal.MaterialProperty.MP_ROUGHNESS)
    swirl = g.noise(0.012, 4, levels=4, position=g.time_pos(30.0, 5))
    depth = g.uv1(4, "r")      # 0 at the frame .. 1 in the middle
    glow = g.mul(1, g.mul(2, g.add(3, g.mul(4, swirl, depth), g.mul(4, depth, g.const(0.3, 5))), g.color("Wirbel", (1.0, 0.05, 0.3), 3)),
                 g.add(2, g.mul(3, g.scalar("Portal", 0.0, 4), g.const(12.0, 4)), g.const(0.25, 3)))
    out(glow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def material_licht():
    """The shaft of light onto the hollow (H11): additive, fading towards the floor"""
    m = new_material("M_HZ_Licht", two_sided=True, blend=unreal.BlendMode.BLEND_ADDITIVE, shading=unreal.MaterialShadingModel.MSM_UNLIT)
    g = Graph(m)
    down = g.uv1(4, "g")
    fade = g.sub(3, g.const(1.0, 4), g.mul(4, down, g.const(0.7, 5)))
    fresnel = g.node(unreal.MaterialExpressionFresnel, 4, exponent=1.5)
    soft = g.sub(3, g.const(1.0, 4), fresnel)
    out(g.mul(1, g.mul(2, g.mul(3, fade, soft), g.color("Farbe", (1.0, 0.4, 0.45), 3)), g.scalar("Staerke", 0.06, 3)),
        unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    return finish(m)


def instance(name, parent, scalars=None, colours=None):
    path = "{}/{}".format(MATS, name)
    mi = unreal.load_asset(path) if assets.does_asset_exist(path) else \
        tools.create_asset(name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    for key, value in (scalars or {}).items():
        library.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, rgb in (colours or {}).items():
        library.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    assets.save_loaded_asset(mi, False)
    return mi


def build_materials():
    fleisch = material_fleisch()
    instance("MI_HZ_Muskel", fleisch, {"Helligkeit": 1.4, "Glut": 2.2}, {"Rot": (0.26, 0.018, 0.024)})
    instance("MI_HZ_Tiefe", fleisch, {"Helligkeit": 0.35, "Glut": 0.7})
    instance("MI_HZ_Klappe", fleisch, {"Helligkeit": 2.2, "Glut": 1.2}, {"Rot": (0.36, 0.08, 0.07), "Dunkel": (0.1, 0.02, 0.02)})
    material_faden()
    material_perle()
    material_nid()
    material_wachs()
    material_docht()
    material_flamme()
    material_tuch()
    material_haut()
    material_plain("M_HZ_Rahmen", (0.025, 0.012, 0.012), 0.35, metallic=1.0)
    material_plain("M_HZ_Stufe", (0.05, 0.02, 0.022), 0.6)
    material_spiegel()
    material_licht()
    material_tripo()
    for name in ("M_HZ_Tripo", "M_HZ_Flamme", "M_HZ_Spiegel"):       # on the Nanite Tripo pieces
        m = unreal.load_asset("{}/{}".format(MATS, name))
        m.set_editor_property("used_with_nanite", True)
        finish(m)
    log("Materialien gebaut")


def assign():
    for name, (slots, _, collision) in PIECES.items():
        mesh = unreal.load_asset("{}/{}".format(TEILE, name))
        for index, mat_name in enumerate(slots):
            mat = unreal.load_asset("{}/{}".format(MATS, mat_name))
            if mat is None:
                notes.append("Material fehlt: " + mat_name)
                continue
            mesh.set_material(index, mat)
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if collision
                                     else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
        assets.save_loaded_asset(mesh, False)
    log("Materialien zugewiesen")


if os.environ.get("VAEL_NUR_TRIPO"):
    import_tripo()
    for key in [k for k in PIECES if k[6:] not in TRIPO]:
        del PIECES[key]
elif not os.environ.get("VAEL_NUR_MATERIAL"):
    import_pieces()
    import_tripo()
else:
    for name in TRIPO:
        PIECES["SM_HZ_" + name] = ([None, TRIPO[name][0]], True, TRIPO[name][1])
build_materials()
assign()
for n in notes:
    log("HINWEIS " + n)
log("fertig, {} Hinweise".format(len(notes)))
