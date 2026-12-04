# Importiert den Gotik-Baukasten der alten Akademie (Tools/Welt/akademie_baukasten.py, Texturen aus
# Tools/Welt/akademie_texturen.py) nach /Game/Vael/Welt/Akademie und baut sein Material (Nachtziel 04.12.2026).
#
# Look (Boris 04.12.2026): gotisch und düster, aber nicht schwarz: heller Stein, Sturmblau, altes Gold, darüber Verfall
# (Ruß in Flecken und Bahnen, Moos unten, Schnee auf allem, was nach oben zeigt), Orden-Umbauten dunkel. Fenster leuchten warm.
#
# Steine, Platten und Schiefer sind echte Tripo-Steine (Tools/Welt/akademie_steine.py), darum Farbe bei Stein fast weiß.
# M_Akademie: Textur x Farbe, Normalmap, Rauheit/Metall, Leuchten; "Russ", "Moos", "Schnee" (0..1) nach Weltlage.
# Je Slot eine Instanz MI_GA_<Slot>, dazu Sonderfassungen (Glas blau innen, Wachs, Einband, Siegel).
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildAkademieKit.py" -AllowCommandletRendering -unattended -nosplash

import glob
import os

import unreal

SOURCE = "C:/Projekte/Vael_Quellen/Akademie/export"
TEX_SOURCE = "C:/Projekte/Vael_Quellen/Akademie/texturen"
ROOT = "/Game/Vael/Welt/Akademie"
PARTS = ROOT + "/Teile"
TEX = ROOT + "/Texturen"
MATS = ROOT + "/Materialien"

tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[BuildAkademieKit] " + message)


class Graph:
    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, cls, column, **props):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        e = library.create_material_expression(self.material, cls, -300 * column, 140 * row)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(self, a, b, inp="", out=""):
        if not library.connect_material_expressions(a, out, b, inp):
            log("link failed: {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(self, cls, column, a, b):
        e = self.node(cls, column)
        self.link(a, e, "A")
        self.link(b, e, "B")
        return e

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(self, column, a, b):
        return self.op(unreal.MaterialExpressionSubtract, column, a, b)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def color(self, name, rgb, column):
        p = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name, default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(p, column - 1, r=True, g=True, b=True)

    def mask(self, source, column, r=False, g=False, b=False, a=False):
        e = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=a)
        self.link(source, e)
        return e

    def lerp(self, a, b, alpha, column):
        e = self.node(unreal.MaterialExpressionLinearInterpolate, column)
        self.link(a, e, "A")
        self.link(b, e, "B")
        self.link(alpha, e, "Alpha")
        return e

    def saturate(self, source, column):
        e = self.node(unreal.MaterialExpressionSaturate, column)
        self.link(source, e)
        return e


def import_textures():
    out = {}
    for path in sorted(glob.glob(os.path.join(TEX_SOURCE, "T_GA_*.png"))):
        name = os.path.splitext(os.path.basename(path))[0]
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", TEX)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        tools.import_asset_tasks([task])
        tex = unreal.load_asset("{}/{}".format(TEX, name))
        if tex is None:
            log("Textur fehlt: " + name)
            continue
        if name.endswith("_N"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", True)
        assets.save_loaded_asset(tex, False)
        out[name] = tex
    log("{} Texturen".format(len(out)))
    return out


MPC_PATH = "/Game/Vael/Welt/MPC_Vael_Welt"


def welt_parameter():
    """MPC_Vael_Welt: 'Nacht' (0 Tag .. 1 Nacht) setzt UVaelTimeOfDay jeden Frame; Materialien lesen es für Tag/Nacht"""
    if assets.does_asset_exist(MPC_PATH):
        mpc = unreal.load_asset(MPC_PATH)
    else:
        mpc = tools.create_asset("MPC_Vael_Welt", "/Game/Vael/Welt", unreal.MaterialParameterCollection,
                                 unreal.MaterialParameterCollectionFactoryNew())
    p = unreal.CollectionScalarParameter()
    p.set_editor_property("parameter_name", "Nacht")
    p.set_editor_property("default_value", 0.0)
    mpc.set_editor_property("scalar_parameters", [p])
    assets.save_loaded_asset(mpc, False)
    return mpc


def master_material(tex):
    path = MATS + "/M_Akademie"
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset("M_Akademie", MATS, unreal.Material, unreal.MaterialFactoryNew())
    g = Graph(material)
    uv = g.mul(12, g.node(unreal.MaterialExpressionTextureCoordinate, 13), g.scalar("Kachel", 1.0, 13))
    base_tex = g.node(unreal.MaterialExpressionTextureSampleParameter2D, 11, parameter_name="Textur", texture=tex["T_GA_Quader_D"])
    g.link(uv, base_tex, "UVs")
    normal_tex = g.node(unreal.MaterialExpressionTextureSampleParameter2D, 11, parameter_name="Normal", texture=tex["T_GA_Quader_N"],
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    g.link(uv, normal_tex, "UVs")
    base = g.mul(9, g.mask(base_tex, 10, r=True, g=True, b=True), g.color("Farbe", (0.78, 0.76, 0.72), 10))

    position = g.node(unreal.MaterialExpressionWorldPosition, 14)
    # Wechsel (04.12. nachmittags, gegen Wiederholung): große Tonflecken über die Welt, heller/dunkler und wärmer/kühler,
    # damit keine zwei Wandstücke gleich aussehen (die Kachel selbst ist 4 m groß)
    macro_noise = g.node(unreal.MaterialExpressionNoise, 10, scale=0.0016, levels=3, output_min=0.0, output_max=1.0, quality=1)
    g.link(position, macro_noise, "Position")
    macro_tone = g.lerp(g.node(unreal.MaterialExpressionConstant3Vector, 10, constant=unreal.LinearColor(0.86, 0.86, 0.89, 1.0)),
                        g.node(unreal.MaterialExpressionConstant3Vector, 10, constant=unreal.LinearColor(1.08, 1.06, 1.02, 1.0)), macro_noise, 9)
    base = g.lerp(base, g.mul(8, base, macro_tone), g.scalar("Wechsel", 0.0, 9), 8)
    normal_z = g.mask(g.node(unreal.MaterialExpressionVertexNormalWS, 13), 12, b=True)
    vcol = g.node(unreal.MaterialExpressionVertexColor, 13)
    part_height = g.mask(vcol, 12, r=True)

    # Ruß: große Flecken, dunkler in Bahnen nach unten (Rauschen in die Höhe gestreckt)
    soot_noise = g.node(unreal.MaterialExpressionNoise, 10, scale=0.004, levels=4, output_min=0.0, output_max=1.0, quality=1)
    g.link(g.mul(11, position, g.node(unreal.MaterialExpressionConstant3Vector, 12, constant=unreal.LinearColor(1.0, 1.0, 0.25, 1.0))), soot_noise, "Position")
    soot = g.saturate(g.mul(8, g.sub(9, soot_noise, g.const(0.55, 10)), g.mul(9, g.scalar("Russ", 0.5, 10), g.const(2.5, 10))), 7)
    color = g.lerp(base, g.mul(7, base, g.const(0.45, 8)), soot, 6)
    # Moos: unten an den Teilen, fleckig
    moss_noise = g.node(unreal.MaterialExpressionNoise, 10, scale=0.05, levels=3, output_min=0.0, output_max=1.0, quality=1)
    low = g.saturate(g.mul(8, g.sub(9, g.const(0.12, 10), part_height), g.const(8.0, 9)), 7)
    moss = g.saturate(g.mul(6, g.mul(7, low, moss_noise), g.mul(7, g.scalar("Moos", 0.4, 8), g.const(2.0, 8))), 5)
    color = g.lerp(color, g.color("MoosFarbe", (0.12, 0.17, 0.08), 6), moss, 5)
    # Schnee auf allem, was nach oben zeigt
    snow_noise = g.node(unreal.MaterialExpressionNoise, 8, scale=0.01, levels=2, output_min=0.0, output_max=1.0, quality=1)
    up = g.saturate(g.mul(6, g.sub(7, normal_z, g.const(0.55, 8)), g.const(5.0, 7)), 5)
    snow = g.saturate(g.mul(4, g.mul(5, up, g.scalar("Schnee", 0.8, 6)), g.add(5, g.const(0.6, 6), snow_noise)), 4)
    color = g.lerp(color, g.color("SchneeFarbe", (0.9, 0.93, 1.0), 4), snow, 3)
    library.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)

    flat = g.node(unreal.MaterialExpressionConstant3Vector, 8, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    normal = g.lerp(normal_tex, flat, g.saturate(g.add(4, snow, g.scalar("NormalFlach", 0.0, 5)), 4), 3)
    library.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)
    rough = g.lerp(g.scalar("Rauheit", 0.85, 4), g.const(0.6, 4), snow, 3)
    library.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    metal = g.mul(3, g.scalar("Metall", 0.0, 4), g.sub(4, g.const(1.0, 5), snow))
    library.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    # Leuchten (Glas, Flammen): langsames Flackern
    flicker_t = g.mul(6, g.node(unreal.MaterialExpressionTime, 7), g.scalar("FlackerTempo", 0.0, 7))
    sine = g.node(unreal.MaterialExpressionSine, 5)
    g.link(flicker_t, sine)
    flicker = g.add(4, g.const(0.85, 5), g.mul(5, sine, g.const(0.15, 5)))
    glow = g.mul(2, g.mul(3, g.color("Leuchten", (0.0, 0.0, 0.0), 4), g.scalar("LeuchtStaerke", 0.0, 4)), flicker)
    # Bleiglas (04.12.): mit LeuchtTextur 1 leuchtet die Textur selbst (Mosaikfarben), die Bleiruten bleiben dunkel
    tex_glow = g.lerp(g.const(1.0, 3), g.mul(3, g.mask(base_tex, 4, r=True, g=True, b=True), g.const(2.0, 4)), g.scalar("LeuchtTextur", 0.0, 4), 2)
    glow = g.mul(1, glow, tex_glow)
    # Tag und Nacht (04.12. nachmittags): Außenfenster sind tags dunkles, spiegelndes Glas und leuchten nachts von innen;
    # Innenfenster leuchten tags (Tageslicht dahinter) und nachts nur schwach (Mond)
    nacht = g.node(unreal.MaterialExpressionCollectionParameter, 3, collection=welt_parameter(), parameter_name="Nacht")
    tageszeit = g.lerp(g.scalar("TagLeuchten", 1.0, 3), g.scalar("NachtLeuchten", 1.0, 3), nacht, 2)
    glow = g.mul(1, glow, tageszeit)
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def instance(name, parent, tex, texture="T_GA_Quader", kachel=None, farbe=(0.78, 0.76, 0.72), rauheit=0.85, metall=0.0,
             russ=0.5, moos=0.4, schnee=0.8, leuchten=(0.0, 0.0, 0.0), staerke=0.0, flacker=0.0, flach=0.0, leuchttextur=0.0, wechsel=None,
             tag=1.0, nachts=1.0):
    # Bruchstein und Platten sind 4-m-Kacheln (Kachel 0,5) und bekommen die großen Tonflecken
    stein = texture in ("T_GA_Quader", "T_GA_Platten")
    if kachel is None:
        kachel = 0.5 if stein else 1.0
    if wechsel is None:
        wechsel = 1.0 if stein or texture == "T_GA_Schiefer" else 0.0
    path = "{}/{}".format(MATS, name)
    mi = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, MATS, unreal.MaterialInstanceConstant,
                                                                                          unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, parent)
    if texture:
        library.set_material_instance_texture_parameter_value(mi, "Textur", tex[texture + "_D"])
        library.set_material_instance_texture_parameter_value(mi, "Normal", tex[texture + "_N"])
    else:
        library.set_material_instance_texture_parameter_value(mi, "Textur", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
        flach = 1.0
    for k, v in (("Kachel", kachel), ("Rauheit", rauheit), ("Metall", metall), ("Russ", russ), ("Moos", moos), ("Schnee", schnee),
                 ("LeuchtStaerke", staerke), ("FlackerTempo", flacker), ("NormalFlach", flach), ("LeuchtTextur", leuchttextur), ("Wechsel", wechsel),
                 ("TagLeuchten", tag), ("NachtLeuchten", nachts)):
        library.set_material_instance_scalar_parameter_value(mi, k, v)
    library.set_material_instance_vector_parameter_value(mi, "Farbe", unreal.LinearColor(farbe[0], farbe[1], farbe[2], 1.0))
    library.set_material_instance_vector_parameter_value(mi, "Leuchten", unreal.LinearColor(leuchten[0], leuchten[1], leuchten[2], 1.0))
    assets.save_loaded_asset(mi, False)
    return mi


def main():
    for folder in (ROOT, PARTS, TEX, MATS):
        assets.make_directory(folder)
    tex = import_textures()
    master = master_material(tex)
    mi = {
        "Stein": instance("MI_GA_Stein", master, tex, farbe=(1.0, 1.0, 1.0), russ=0.35, moos=0.3),
        "Dunkel": instance("MI_GA_Dunkel", master, tex, texture=None, farbe=(0.05, 0.05, 0.06), rauheit=0.5, metall=0.7, russ=0.2, moos=0.0, schnee=0.6),
        "Gold": instance("MI_GA_Gold", master, tex, texture=None, farbe=(0.75, 0.55, 0.22), rauheit=0.38, metall=1.0, russ=0.35, moos=0.0, schnee=0.5),
        # Bleiglas-Mosaik (Boris 04.12.: Fenster zu einfach, Mosaikfenster): warmes Licht hinter farbigem Glas
        # Fenster wie die Tripo-Fenster: tiefblaue Scheiben mit Messingsprossen; tags dunkel spiegelnd, nachts von innen warm
        "Glas": instance("MI_GA_Glas", master, tex, texture="T_GA_Fensterglas", kachel=1.0, farbe=(1.0, 1.0, 1.0), rauheit=0.1, russ=0.0,
                         moos=0.0, schnee=0.0, leuchten=(1.0, 0.86, 0.66), staerke=1.1, flacker=1.0, leuchttextur=1.0, tag=0.03, nachts=1.0),
        "Dach": instance("MI_GA_Dach", master, tex, texture="T_GA_Schiefer", farbe=(1.0, 1.0, 1.0), rauheit=0.45, russ=0.15, moos=0.1, schnee=0.22),
        "Holz": instance("MI_GA_Holz", master, tex, texture="T_GA_Holz", farbe=(0.55, 0.5, 0.48), rauheit=0.75, russ=0.3, moos=0.1, schnee=0.6),
        "Stoff": instance("MI_GA_Stoff", master, tex, texture=None, farbe=(0.06, 0.13, 0.32), rauheit=0.95, russ=0.35, moos=0.0, schnee=0.3),
        "Glut": instance("MI_GA_Glut", master, tex, texture=None, farbe=(0.1, 0.05, 0.0), rauheit=0.9, russ=0.0, moos=0.0, schnee=0.0,
                         leuchten=(1.0, 0.55, 0.18), staerke=25.0, flacker=7.0),
    }
    special = {
        # Mosaik in Tripo-Farben (Rosette der Fassade) für die Innenfenster: tags vom Tageslicht durchleuchtet, nachts nur Mondschimmer
        "Glas_Blau": instance("MI_GA_Glas_Blau", master, tex, texture="T_GA_Mosaik", kachel=0.6, farbe=(1.0, 1.0, 1.0), rauheit=0.1, russ=0.0,
                              moos=0.0, schnee=0.0, leuchten=(1.0, 0.97, 0.92), staerke=1.3, flacker=0.0, leuchttextur=1.0, tag=1.0, nachts=0.18),
        "Wachs": instance("MI_GA_Wachs", master, tex, texture=None, farbe=(0.85, 0.8, 0.68), rauheit=0.6, russ=0.1, moos=0.0, schnee=0.0),
        "Einband": instance("MI_GA_Einband", master, tex, texture="T_GA_Holz", kachel=3.0, farbe=(0.5, 0.16, 0.1), rauheit=0.7, russ=0.3, moos=0.0, schnee=0.0),
        "Siegel": instance("MI_GA_Siegel", master, tex, texture=None, farbe=(0.35, 0.02, 0.02), rauheit=0.4, russ=0.0, moos=0.0, schnee=0.0,
                           leuchten=(0.6, 0.05, 0.02), staerke=0.6),
        "Platten": instance("MI_GA_Platten", master, tex, texture="T_GA_Platten", farbe=(0.9, 0.9, 0.9), russ=0.4, moos=0.2, schnee=0.6),
    }
    # Innen (Seherturm): kein Schnee, weniger Moos, etwas wärmer; BuildSeherturm nimmt MI_..._Innen, wo es eine gibt
    for slot, kw in (("Stein", dict(farbe=(1.0, 0.98, 0.96), russ=0.3, moos=0.08)), ("Platten", dict(texture="T_GA_Platten", farbe=(0.82, 0.8, 0.78), russ=0.35, moos=0.05)),
                     ("Platten_Dunkel", dict(texture="T_GA_Platten", farbe=(0.46, 0.48, 0.53), russ=0.35, moos=0.05)),
                     ("Holz", dict(texture="T_GA_Holz", farbe=(0.5, 0.44, 0.4), rauheit=0.75, russ=0.2, moos=0.0)),
                     ("Dunkel", dict(texture=None, farbe=(0.05, 0.05, 0.06), rauheit=0.5, metall=0.7, russ=0.2, moos=0.0)),
                     ("Gold", dict(texture=None, farbe=(0.75, 0.55, 0.22), rauheit=0.38, metall=1.0, russ=0.3, moos=0.0)),
                     ("Stoff", dict(texture=None, farbe=(0.06, 0.13, 0.32), rauheit=0.95, russ=0.25, moos=0.0)),
                     ("Einband", dict(texture="T_GA_Holz", kachel=3.0, farbe=(0.5, 0.16, 0.1), rauheit=0.7, russ=0.2, moos=0.0))):
        instance("MI_GA_{}_Innen".format(slot), master, tex, schnee=0.0, **kw)
    overrides = {
        "SM_GA_Kerzenstaender": {"Stoff": special["Wachs"]}, "SM_GA_Kronleuchter": {"Stoff": special["Wachs"]},
        "SM_GA_Regal": {"Stoff": special["Einband"]}, "SM_GA_Buecherstapel": {"Stoff": special["Einband"]},
        "SM_GA_Lesepult": {"Stoff": special["Wachs"]}, "SM_GA_Orden_Klammer": {"Glut": special["Siegel"]},
        "SM_GA_Boden": {"Stein": special["Platten"]},
    }
    count = 0
    if os.environ.get("VAEL_NUR_MATERIAL"):
        log("nur Materialien")
        return
    for path in sorted(glob.glob(os.path.join(SOURCE, "SM_GA_*.fbx"))):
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
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", PARTS)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        task.set_editor_property("options", ui)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset("{}/{}".format(PARTS, name))
        if mesh is None:
            log("nicht importiert: " + name)
            continue
        for index, static_material in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(static_material.get_editor_property("material_slot_name"))
            chosen = overrides.get(name, {}).get(slot) or mi.get(slot.split(".")[0]) or mi["Stein"]
            mesh.set_material(index, chosen)
        # Kollision: die Form selbst (die Teile sind schlicht genug), Teppiche/Banner/Kerzen ohne
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assets.save_loaded_asset(mesh, False)
        count += 1
    log("fertig: {} Teile".format(count))


main()
