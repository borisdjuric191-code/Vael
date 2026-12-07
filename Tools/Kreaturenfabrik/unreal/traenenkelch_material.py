"""Tränenkelch (2026-12-07): own materials for the parts that the Blender step "teile" split off.
Boris: whatever should be see-through always came out milky or solid. Why: Tripo bakes light into a near-white base
colour and gives one opaque material. So here:
  Bluete, Schleier  translucent, two-sided, the base colour DARKENED (the colour comes from the light, not the paint),
                    thin in the middle and denser at the edges (Fresnel), lit from inside by the heart (emissive falling
                    off with the distance to the heart, pulsing with it); the veils sway under the flower
  Herz              the teardrop inside: glows and pulses (the dancing light)
  Stiel             jade glass look; its pale threads carry light upward (the plant drinking light)
  Blatt, Wurzel     stay on MI_Traenenkelch (the creature master)
Run after vael_kreatur_import.py (which puts MI_Traenenkelch on every slot):
  UnrealEditor-Cmd Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/traenenkelch_material.py"
"""
import unreal

ZIEL = "/Game/Vael/Requisiten/Aschenmark/Traenenkelch"
NAME = "Traenenkelch"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
# the heart inside the flower, in the model's own space (cm; Blender export: Unreal y = -Blender y)
HERZ = (8.8, -26.4, 180.0)
HERZ_FARBE = (0.45, 0.8, 1.0)
# lowest point of the flower, where the drops swell (export measured 07.12.: heart part reaches down to 143 cm)
TROPFSPITZE = (8.8, -26.4, 140.0)


def log(t):
    unreal.log("[Vael] " + t)


def farbtextur():
    for p in eal.list_assets(ZIEL, recursive=False):
        a = eal.load_asset(p)
        n = p.split(".")[-1].lower()
        if isinstance(a, unreal.Texture2D) and ("color" in n) and "normal" not in n:
            return a
    raise RuntimeError("Farbtextur fehlt in " + ZIEL)


class Bau:
    """Small helper to wire a material graph"""
    def __init__(self, name):
        pfad = "%s/%s" % (ZIEL, name)
        if eal.does_asset_exist(pfad):
            eal.delete_asset(pfad)
        self.m = at.create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew())
        self.y = 0

    def neu(self, klasse, **eig):
        self.y += 120
        e = mel.create_material_expression(self.m, klasse, -900, self.y)
        for k, v in eig.items():
            e.set_editor_property(k, v)
        return e

    def skalar(self, name, wert):
        return self.neu(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=wert)

    def farbe(self, name, rgb):
        return self.neu(unreal.MaterialExpressionVectorParameter, parameter_name=name,
                        default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))

    def konst(self, wert):
        return self.neu(unreal.MaterialExpressionConstant, r=wert)

    def op(self, klasse, a, b=None, pa="", pb=""):
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, "A")
        if b is not None:
            mel.connect_material_expressions(b, pb, e, "B")
        return e

    def mal(self, a, b, pa="", pb=""):
        return self.op(unreal.MaterialExpressionMultiply, a, b, pa, pb)

    def plus(self, a, b, pa="", pb=""):
        return self.op(unreal.MaterialExpressionAdd, a, b, pa, pb)

    def lerp(self, a, b, alpha, pa="", pb=""):
        e = self.op(unreal.MaterialExpressionLinearInterpolate, a, b, pa, pb)
        mel.connect_material_expressions(alpha, "", e, "Alpha")
        return e

    def eins(self, klasse, a, pa="", eingang=""):    # single-input nodes: the input is named ""
        e = self.neu(klasse)
        mel.connect_material_expressions(a, pa, e, eingang)
        return e

    def maske(self, a, kanal, pa=""):
        e = self.eins(unreal.MaterialExpressionComponentMask, a, pa)
        for k in "rgba":
            e.set_editor_property(k, k == kanal)
        return e

    def textur(self, tex):
        return self.neu(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name="BaseColor", texture=tex)

    def puls(self):
        """0.75..1 with the heartbeat: sin(time * PulsTempo)"""
        t = self.neu(unreal.MaterialExpressionTime)
        s = self.eins(unreal.MaterialExpressionSine, self.mal(t, self.skalar("PulsTempo", 1.6)))
        s.set_editor_property("period", 6.2831853)
        return self.plus(self.mal(s, self.konst(0.25)), self.konst(0.75))

    def welle(self, t, tempo, versatz):
        s = self.eins(unreal.MaterialExpressionSine, self.plus(self.mal(t, self.konst(tempo)), self.konst(versatz)))
        s.set_editor_property("period", 6.2831853)
        return s

    def tanz(self):
        """Where the heart has wandered (model space, cm). Must match UVaelTearDripComponent::DanceOffset, which moves
        the heart's light the same way: (A sin 1.3t, A sin(0.9t+1), 1.3A sin(1.7t+0.5)), t = time + TanzPhase"""
        t = self.plus(self.neu(unreal.MaterialExpressionTime), self.skalar("TanzPhase", 0.0))
        a = self.skalar("TanzWeite", 2.5)
        x = self.mal(self.welle(t, 1.3, 0.0), a)
        y = self.mal(self.welle(t, 0.9, 1.0), a)
        z = self.mal(self.mal(self.welle(t, 1.7, 0.5), a), self.konst(1.3))
        return self.op(unreal.MaterialExpressionAppendVector, self.op(unreal.MaterialExpressionAppendVector, x, y), z)

    def herzlicht(self):
        """heart colour x strength x pulse x (1 - distance to the dancing heart / radius)^2"""
        lp = self.neu(unreal.MaterialExpressionLocalPosition)
        herz = self.plus(self.farbe("HerzOrt", HERZ), self.tanz())
        d = self.op(unreal.MaterialExpressionDistance, lp, herz)
        nah = self.eins(unreal.MaterialExpressionSaturate,
                        self.eins(unreal.MaterialExpressionOneMinus, self.op(unreal.MaterialExpressionDivide, d,
                                                                             self.skalar("HerzRadius", 45.0))))
        nah2 = self.mal(nah, nah)
        return self.mal(self.mal(self.mal(self.farbe("HerzFarbe", HERZ_FARBE), nah2),
                                 self.skalar("HerzStaerke", 6.0)), self.puls())

    def fertig(self, verbinden):
        for prop, (e, aus) in verbinden.items():
            mel.connect_material_property(e, aus, prop)
        mel.layout_material_expressions(self.m)
        mel.recompile_material(self.m)
        eal.save_asset(self.m.get_path_name())
        log("Material gebaut: " + self.m.get_name())
        return self.m


def hauch(tex):
    """translucent sheet: petals and veils"""
    b = Bau("M_%s_Hauch" % NAME)
    b.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    b.m.set_editor_property("two_sided", True)
    b.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    t = b.textur(tex)
    # darken and tint the baked white: the milky look comes from a bright base colour on a see-through surface
    grau = b.eins(unreal.MaterialExpressionDesaturation, t, "RGB")
    grau.set_editor_property("luminance_factors", unreal.LinearColor(0.3, 0.59, 0.11, 0))
    mel.connect_material_expressions(b.skalar("Entsaettigen", 0.5), "", grau, "Fraction")
    basis = b.mal(b.mal(grau, b.farbe("Tint", (0.55, 0.75, 0.95))), b.skalar("Helligkeit", 0.35))
    fr = b.neu(unreal.MaterialExpressionFresnel, exponent=2.5, base_reflect_fraction=0.0)
    opaz = b.lerp(b.skalar("OpazMitte", 0.3), b.skalar("OpazRand", 0.8), fr)
    # a whisper of its own light along the veins (bright texels) plus the heart's light from inside
    adern = b.mal(b.mal(t, b.skalar("Eigenleuchten", 0.15), "RGB"), b.farbe("AdernFarbe", (0.5, 0.75, 1.0)))
    leuchten = b.plus(adern, b.herzlicht())
    # sway: the lower, the more (veils); amplitude 0 = still (petals)
    lp = b.neu(unreal.MaterialExpressionLocalPosition)
    lx, lz = b.maske(lp, "r"), b.maske(lp, "b")
    zeit = b.neu(unreal.MaterialExpressionTime)
    phase = b.plus(b.mal(zeit, b.skalar("WehTempo", 0.9)), b.mal(b.plus(lx, lz), b.konst(0.04)))
    s = b.eins(unreal.MaterialExpressionSine, phase)
    s.set_editor_property("period", 6.2831853)
    # 0 at the flower's rim (WehAb, cm above the ground), 1 from 80 cm below it
    tiefe = b.eins(unreal.MaterialExpressionSaturate,
                   b.op(unreal.MaterialExpressionDivide,
                        b.op(unreal.MaterialExpressionSubtract, b.skalar("WehAb", 150.0), lz), b.konst(80.0)))
    weh = b.mal(b.mal(s, tiefe), b.skalar("WehWeite", 0.0))
    wpo = b.mal(weh, b.farbe("WehRichtung", (1.0, 0.6, 0.0)))
    b.m.set_editor_property("two_sided", True)
    return b, {unreal.MaterialProperty.MP_BASE_COLOR: (basis, ""), unreal.MaterialProperty.MP_OPACITY: (opaz, ""),
               unreal.MaterialProperty.MP_EMISSIVE_COLOR: (leuchten, ""),
               unreal.MaterialProperty.MP_ROUGHNESS: (b.skalar("Rauheit", 0.3), ""),
               unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET: (wpo, "")}


def herz(tex):
    b = Bau("M_%s_Herz" % NAME)
    t = b.textur(tex)
    hell = b.eins(unreal.MaterialExpressionDesaturation, t, "RGB")
    hell.set_editor_property("luminance_factors", unreal.LinearColor(0.3, 0.59, 0.11, 0))
    mel.connect_material_expressions(b.konst(1.0), "", hell, "Fraction")
    licht = b.mal(b.mal(b.mal(b.farbe("HerzFarbe", HERZ_FARBE), b.plus(b.mal(hell, b.konst(0.4)), b.konst(0.6))),
                        b.skalar("HerzStaerke", 25.0)), b.puls())
    # the heart itself wanders: its dance (model space) turned into the world
    weg = b.eins(unreal.MaterialExpressionTransform, b.tanz())
    weg.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    weg.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    return b, {unreal.MaterialProperty.MP_BASE_COLOR: (b.farbe("Grund", (0.05, 0.1, 0.15)), ""),
               unreal.MaterialProperty.MP_EMISSIVE_COLOR: (licht, ""),
               unreal.MaterialProperty.MP_ROUGHNESS: (b.konst(0.15), ""),
               unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET: (weg, "")}


def ring(tex):
    """ring of light where a drop lands (UVaelTearDripComponent, on the engine plane): per instance custom data 0
    = how bright it still is; additive, so it only ever adds light"""
    b = Bau("M_%s_Ring" % NAME)
    b.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    b.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    b.m.set_editor_property("two_sided", True)
    b.m.set_editor_property("used_with_instanced_static_meshes", True)
    uv = b.neu(unreal.MaterialExpressionTextureCoordinate)
    d = b.mal(b.op(unreal.MaterialExpressionDistance, uv, b.neu(unreal.MaterialExpressionConstant2Vector, r=0.5, g=0.5)),
              b.konst(2.0))
    abstand = b.eins(unreal.MaterialExpressionAbs, b.op(unreal.MaterialExpressionSubtract, d, b.skalar("RingRadius", 0.86)))
    linie = b.eins(unreal.MaterialExpressionSaturate,
                   b.eins(unreal.MaterialExpressionOneMinus,
                          b.op(unreal.MaterialExpressionDivide, abstand, b.skalar("RingBreite", 0.1))))
    innen = b.mal(b.eins(unreal.MaterialExpressionSaturate, b.eins(unreal.MaterialExpressionOneMinus, d)), b.konst(0.08))
    hell = b.neu(unreal.MaterialExpressionPerInstanceCustomData, data_index=0)
    licht = b.mal(b.mal(b.farbe("Farbe", HERZ_FARBE), b.plus(b.mal(linie, linie), innen)), hell)
    return b, {unreal.MaterialProperty.MP_EMISSIVE_COLOR: (licht, "")}


def stiel(tex):
    """jade glass: the pale threads light up in bands that climb the stem"""
    b = Bau("M_%s_Stiel" % NAME)
    t = b.textur(tex)
    basis = b.mal(t, b.farbe("Tint", (0.6, 0.85, 0.8)), "RGB")
    hell = b.eins(unreal.MaterialExpressionDesaturation, t, "RGB")
    hell.set_editor_property("luminance_factors", unreal.LinearColor(0.3, 0.59, 0.11, 0))
    mel.connect_material_expressions(b.konst(1.0), "", hell, "Fraction")
    # threads = the brightest texels: (lum - Schwelle) * 6, clamped
    faden_r = b.eins(unreal.MaterialExpressionSaturate,
                     b.mal(b.op(unreal.MaterialExpressionSubtract, b.maske(hell, "r"),
                                b.skalar("FadenSchwelle", 0.55)), b.konst(6.0)))
    z = b.maske(b.neu(unreal.MaterialExpressionLocalPosition), "b")
    zeit = b.neu(unreal.MaterialExpressionTime)
    welle = b.eins(unreal.MaterialExpressionSine,
                   b.op(unreal.MaterialExpressionSubtract, b.mal(z, b.skalar("BandDichte", 0.025)),
                        b.mal(zeit, b.skalar("BandTempo", 0.5))))
    welle.set_editor_property("period", 1.0)
    band = b.neu(unreal.MaterialExpressionPower, const_exponent=4.0)
    mel.connect_material_expressions(b.plus(b.mal(welle, b.konst(0.5)), b.konst(0.5)), "", band, "Base")
    licht = b.mal(b.mal(b.mal(faden_r, b.plus(band, b.konst(0.25))), b.farbe("LichtFarbe", HERZ_FARBE)),
                  b.skalar("LichtStaerke", 3.0))
    return b, {unreal.MaterialProperty.MP_BASE_COLOR: (basis, ""),
               unreal.MaterialProperty.MP_EMISSIVE_COLOR: (licht, ""),
               unreal.MaterialProperty.MP_ROUGHNESS: (b.skalar("Rauheit", 0.22), ""),
               unreal.MaterialProperty.MP_SPECULAR: (b.konst(0.7), "")}


def instanz(name, eltern, werte):
    pfad = "%s/%s" % (ZIEL, name)
    mi = eal.load_asset(pfad) if eal.does_asset_exist(pfad) else at.create_asset(
        name, ZIEL, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, eltern)
    for k, v in werte.items():
        if isinstance(v, tuple):
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, v)
    eal.save_asset(pfad)
    return mi


def main():
    tex = farbtextur()
    gebaut = {}
    for fn in (hauch, herz, stiel, ring):
        b, verb = fn(tex)
        gebaut[fn.__name__] = b.fertig(verb)
    mis = {
        "Bluete": instanz("MI_%s_Bluete" % NAME, gebaut["hauch"], {"OpazMitte": 0.3, "OpazRand": 0.8, "Helligkeit": 0.45, "HerzStaerke": 2.2, "HerzRadius": 40.0}),
        "Schleier": instanz("MI_%s_Schleier" % NAME, gebaut["hauch"],
                            {"OpazMitte": 0.1, "OpazRand": 0.45, "Helligkeit": 0.3, "WehWeite": 4.0,
                             "HerzStaerke": 1.2, "HerzRadius": 80.0, "Eigenleuchten": 0.3}),
        "Herz": instanz("MI_%s_Herz" % NAME, gebaut["herz"], {}),
        "Stiel": instanz("MI_%s_Stiel" % NAME, gebaut["stiel"], {"FadenSchwelle": 0.4, "LichtStaerke": 6.0}),
    }
    sm = eal.load_asset("%s/SM_%s" % (ZIEL, NAME))
    mats = list(sm.get_editor_property("static_materials"))
    for slot in mats:
        sname = str(slot.get_editor_property("material_slot_name"))
        for teil, mi in mis.items():
            if sname.endswith(teil):
                slot.set_editor_property("material_interface", mi)
    sm.modify()
    sm.set_editor_property("static_materials", mats)
    eal.save_asset(sm.get_path_name(), only_if_is_dirty=False)
    log("Slots: " + ", ".join("%s=%s" % (s.get_editor_property("material_slot_name"),
                                          s.get_editor_property("material_interface").get_name())
                              for s in sm.get_editor_property("static_materials")))


    # the weeping heart of the plant (Source/Vael/Nature/VaelTearDripComponent.h): light and drops in model space
    daten = eal.load_asset("/Game/Vael/Nature/DA_Harvest_Traenenkelch")
    if daten is not None and hasattr(daten, "tear_drip"):
        td = daten.get_editor_property("tear_drip")
        td.set_editor_property("enabled", True)
        td.set_editor_property("heart_point", unreal.Vector(*HERZ))
        td.set_editor_property("drip_point", unreal.Vector(*TROPFSPITZE))
        # the concept shows a whole chain of drops under the flower (first try 0.9/s: only one or two in the air)
        td.set_editor_property("drops_per_second", 2.2)
        td.set_editor_property("drop_size", 2.6)
        daten.set_editor_property("tear_drip", td)
        eal.save_asset(daten.get_path_name(), only_if_is_dirty=False)
        log("DA_Harvest_Traenenkelch: TearDrip an, Herz %s, Spitze %s" % (HERZ, TROPFSPITZE))
    else:
        log("TearDrip fehlt in den Erntedaten (Spiel neu bauen?)")


main()
