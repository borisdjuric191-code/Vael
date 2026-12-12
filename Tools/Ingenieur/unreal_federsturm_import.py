"""12.12.2026: imports the parts of vael_federsturm.py (feather cocoon and wind funnels of the Drehtanz, Aschenjaeger II) to
/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm and makes their materials:
  M_AJ2_Feder   masked, two-sided, instanced; per-instance data 0 = red, 1 = white (collar), 2 = own brightness
  M_AJ2_Huelle  the dark core under the feathers
  M_AJ2_Wind    translucent ash: Farbe, Dichte, Tempo, Streifen (how the streaks tile)
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Tools/Ingenieur/unreal_federsturm_import.py
"""
import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Effekte/Federsturm"
ZIEL = "/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
P = unreal.MaterialProperty


def task(datei, name, optionen=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", QUELLE + "/" + datei)
    t.set_editor_property("destination_path", ZIEL)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    if optionen:
        t.set_editor_property("options", optionen)
    at.import_asset_tasks([t])
    return unreal.load_asset(ZIEL + "/" + name)


def textur(name):
    tex = task(name + ".png", name)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    eal.save_loaded_asset(tex)
    return tex


class Bau:
    def __init__(self, name):
        pfad = ZIEL + "/" + name
        # emptying an existing material crashes the editor (5.8), so it is made anew; the meshes get it set again below
        if eal.does_asset_exist(pfad):
            eal.delete_asset(pfad)
        self.m = at.create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew())
        self.y = 0

    def neu(self, klasse, **eig):
        self.y += 110
        e = mel.create_material_expression(self.m, klasse, -1000, self.y)
        for k, v in eig.items():
            e.set_editor_property(k, v)
        return e

    def skalar(self, name, wert): return self.neu(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=wert)
    def farbe(self, name, rgb): return self.neu(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*rgb, 1.0))
    def konst(self, w): return self.neu(unreal.MaterialExpressionConstant, r=w)
    def konst3(self, rgb): return self.neu(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(*rgb, 1.0))

    def op(self, klasse, a, b, pa="", pb=""):
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, "A")
        mel.connect_material_expressions(b, pb, e, "B")
        return e

    def mal(self, a, b, pa="", pb=""): return self.op(unreal.MaterialExpressionMultiply, a, b, pa, pb)
    def plus(self, a, b, pa="", pb=""): return self.op(unreal.MaterialExpressionAdd, a, b, pa, pb)

    def lerp(self, a, b, alpha, palpha=""):
        e = self.op(unreal.MaterialExpressionLinearInterpolate, a, b)
        mel.connect_material_expressions(alpha, palpha, e, "Alpha")
        return e

    def eins(self, klasse, a, pa=""):
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, "")
        return e

    def maske(self, a, kanal):
        e = self.eins(unreal.MaterialExpressionComponentMask, a)
        for k in "rgba":
            e.set_editor_property(k, k == kanal)
        return e

    def bild(self, tex, uv=None):
        e = self.neu(unreal.MaterialExpressionTextureSample, texture=tex, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        if uv:
            mel.connect_material_expressions(uv, "", e, "UVs")
        return e

    def fertig(self, verbinden):
        for prop, (e, aus) in verbinden.items():
            if not mel.connect_material_property(e, aus, prop):
                unreal.log_error("[Federsturm] %s: %s nicht verbunden" % (self.m.get_name(), prop))
        mel.recompile_material(self.m)
        eal.save_loaded_asset(self.m)
        return self.m


def feder(tex):
    b = Bau("M_AJ2_Feder")
    b.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    b.m.set_editor_property("two_sided", True)
    mel.set_material_usage(b.m, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    t = b.bild(tex)
    daten = [b.neu(unreal.MaterialExpressionPerInstanceCustomData, data_index=i, const_default_value=w) for i, w in enumerate((0.0, 0.0, 1.0))]
    schwarz = b.farbe("Schwarz", (0.030, 0.032, 0.038))
    rot = b.farbe("Rot", (0.21, 0.026, 0.012))
    weiss = b.farbe("Weiss", (0.50, 0.48, 0.45))
    grund = b.lerp(schwarz, rot, b.mal(t, daten[0], "G"))
    grund = b.lerp(grund, weiss, daten[1])
    hell = b.mal(b.mal(b.plus(b.mal(t, b.konst(1.9), "R"), b.konst(0.10)), grund), daten[2])
    return b.fertig({P.MP_BASE_COLOR: (hell, ""), P.MP_OPACITY_MASK: (t, "A"), P.MP_ROUGHNESS: (b.skalar("Rauheit", 0.52), ""), P.MP_SPECULAR: (b.konst(0.35), "")})


def huelle(tex):
    b = Bau("M_AJ2_Huelle")
    t = b.bild(tex)
    return b.fertig({P.MP_BASE_COLOR: (b.mal(b.farbe("Farbe", (0.030, 0.024, 0.022)), b.plus(t, b.konst(0.35), "R")), ""), P.MP_ROUGHNESS: (b.konst(0.85), "")})


def wind(tex, name, u_kacheln, v_kacheln, rand_v):
    b = Bau(name)
    b.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    b.m.set_editor_property("two_sided", True)
    b.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    uv = b.neu(unreal.MaterialExpressionTextureCoordinate)
    u, v = b.maske(uv, "r"), b.maske(uv, "g")
    zeit = b.mal(b.neu(unreal.MaterialExpressionTime), b.skalar("Tempo", 1.0))
    def lage(ku, kv, du, dv):
        return b.op(unreal.MaterialExpressionAppendVector, b.plus(b.mal(u, b.konst(ku)), b.mal(zeit, b.konst(du))), b.plus(b.mal(v, b.konst(kv)), b.mal(zeit, b.konst(dv))))
    eins = b.bild(tex, lage(u_kacheln, v_kacheln, -0.9, 0.05))
    zwei = b.bild(tex, lage(u_kacheln * 0.5, v_kacheln * 1.7, -0.55, -0.12))
    streifen = b.mal(b.plus(eins, b.konst(0.15), "R"), b.plus(zwei, b.konst(0.25), "R"))
    # soft at the rims: 4x(1-x)
    def bauch(x): return b.mal(b.mal(x, b.eins(unreal.MaterialExpressionOneMinus, x)), b.konst(4.0))
    if rand_v:
        weich = b.mal(bauch(u), bauch(v))
    else:
        weich = b.mal(bauch(v), b.konst(1.0))
    # seen edge-on the bands thin away: no hard outline of the funnel
    schau = b.op(unreal.MaterialExpressionDotProduct, b.neu(unreal.MaterialExpressionVertexNormalWS), b.neu(unreal.MaterialExpressionCameraVectorWS))
    schau = b.eins(unreal.MaterialExpressionSaturate, b.mal(b.eins(unreal.MaterialExpressionAbs, schau), b.konst(1.7)))
    weich = b.mal(weich, b.mal(schau, schau))
    dichte = b.eins(unreal.MaterialExpressionSaturate, b.mal(b.mal(streifen, weich), b.skalar("Dichte", 0.8)))
    nah = b.neu(unreal.MaterialExpressionDepthFade, fade_distance_default=25.0)
    if not mel.connect_material_expressions(dichte, "", nah, "Opacity"):
        unreal.log_error("[Federsturm] DepthFade: Eingaenge " + str(mel.get_material_expression_input_names(nah)))
    return b.fertig({P.MP_BASE_COLOR: (b.farbe("Farbe", (0.34, 0.31, 0.29)), ""), P.MP_OPACITY: (nah, ""),
                     P.MP_EMISSIVE_COLOR: (b.mal(b.farbe("Schimmer", (0.10, 0.095, 0.09)), b.skalar("Leuchten", 0.35)), "")})


tf, tw = textur("T_AJ2_Feder"), textur("T_AJ2_Wind")
mats = {"SM_AJ2_Feder": [feder(tf)], "SM_AJ2_Huelle": [huelle(tw)],
        "SM_AJ2_Wirbel": [wind(tw, "M_AJ2_WindBand", 1.0, 0.12, True), wind(tw, "M_AJ2_WindSchleier", 2.0, 0.35, False)]}
for name, slots in mats.items():
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    sm.set_editor_property("combine_meshes", True)
    mesh = task(name + ".fbx", name, ui)
    for i, m in enumerate(slots):
        mesh.set_material(i, m)
    eal.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    unreal.log_warning("[Federsturm] {} x {:.0f}..{:.0f} y {:.0f}..{:.0f} z {:.0f}..{:.0f}, Slots {}".format(name, box.min.x, box.max.x, box.min.y, box.max.y, box.min.z, box.max.z,
        [str(s.material_slot_name) + "=" + s.material_interface.get_name() for s in mesh.static_materials]))
