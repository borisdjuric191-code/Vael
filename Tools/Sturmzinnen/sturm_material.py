"""Sturmzinnen creatures (2026-12-03), material pass: one parent material for all seven and their settings.

M_Sturm_Kreatur (lit) and M_Sturm_Kreatur_Haut (subsurface: the Schleiermahr's rosy see-through skin) take the same
four textures as M_Kreatur_Master (BaseColor, Normal, Roughness, Metallic), so MI_<Name> keeps its textures, and add:

  Entsaettigen, Tint            pull the baked colour toward grey, then tint it (the Grollhetzer was far too blue)
  RauMal, RauPlus, MetallMal    roughness * RauMal + RauPlus, metal * MetallMal
  FrostStaerke, FrostFarbe      upward faces whiten (frost growing on the Grabhirsch)
  Key1Farbe, Key1Weite          mask 1: texels near this colour (distance in RGB below Weite) ...
  Key1Leucht, Key1Ruhe          ... glow Key1Leucht * (Key1Ruhe + GlutStaerke); GlutStaerke is the night creature's
                                own glow (GlowRest, GlowPulse, GlowAttack in the data): seams flare when it attacks
  Key1Rau, Key1RauAn            ... and take roughness Key1Rau (wet blood, polished prism)
  Key2Farbe, Key2Weite          mask 2: the same for a second colour ...
  Key2Leucht, Key2LeuchtB,      ... glowing in a slow wave between two colours running over the body (aurora)
  Key2Ruhe, Key2Tempo
  Key2Rau, Key2RauAn
  MarkStaerke, MarkFarbe        the violet mark rim of the creature master (set by the game)
  HautFarbe, HautDurch          (Haut only) subsurface colour and strength

Run in the editor (05_unreal_import calls einrichten(name) for every Sturmzinnen creature after its import):
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Sturmzinnen/sturm_material.py [Name ...]"
Without names it rebuilds both parents and sets up all seven.
"""
import sys

import unreal

PFAD = "/Game/Vael/Materialien"
ELTERN = "M_Sturm_Kreatur"
ELTERN_HAUT = "M_Sturm_Kreatur_Haut"
KREATUREN = "/Game/Vael/Kreaturen/Sturmzinnen"
WEIT_WEG = (9.0, 9.0, 9.0)

# The settings per creature. Colours read off the baked textures (k-means of their saturated texels).
EINSTELLUNG = {
    # the blacksmith ram: dark plate; the rust-red seams glow like a forge, flaring as it rears to stomp
    "Donnerbock": dict(
        Key1Farbe=(0.26, 0.12, 0.10), Key1Weite=0.11, Key1Leucht=(4.0, 1.1, 0.25), Key1Ruhe=0.35,
        RauMal=1.0, MetallMal=1.0),
    # cloud wool and bare bones: the baked colour pulled to storm grey, the pale bones glow turquoise, the eyes white
    "Grollhetzer": dict(
        Entsaettigen=1.0, Tint=(0.62, 0.64, 0.68), RauMal=1.6, RauPlus=0.15, MetallMal=0.0,
        Key1Farbe=(0.51, 0.76, 0.86), Key1Weite=0.14, Key1Leucht=(0.15, 2.4, 2.0), Key1Ruhe=0.8,
        Key2Farbe=(0.62, 0.9, 0.99), Key2Weite=0.07, Key2Leucht=(3.0, 3.0, 3.2), Key2LeuchtB=(2.4, 2.6, 3.2),
        Key2Ruhe=1.0, Key2Tempo=0.5),
    # the white lightning stripes and fork tips carry charge: a cold blue flicker, brighter as the triangle closes
    "Donnerwiesel": dict(
        Key1Farbe=(0.84, 0.87, 0.9), Key1Weite=0.2, Key1Leucht=(0.6, 1.6, 4.0), Key1Ruhe=0.4,
        RauMal=1.0),
    # blood antler wet and dark-glowing, frost growing on its back
    "Grabhirsch": dict(
        Key1Farbe=(0.38, 0.05, 0.06), Key1Weite=0.2, Key1Leucht=(1.6, 0.04, 0.04), Key1Ruhe=0.1,
        Key1Rau=0.12, Key1RauAn=1.0,
        FrostStaerke=0.55, FrostFarbe=(0.82, 0.9, 1.0)),
    # the amber bands round the tusks glow like runes
    "Mnemoth": dict(
        Key1Farbe=(0.53, 0.44, 0.31), Key1Weite=0.1, Key1Leucht=(2.2, 1.2, 0.35), Key1Ruhe=0.6),
    # rosy see-through skin; only the pink eyes glow (keyed to the ~400 eye texels; no faces: nothing is painted in)
    "Schleiermahr": dict(
        haut=True, Tint=(1.0, 0.94, 0.93), Entsaettigen=0.0, RauMal=1.1, MetallMal=0.0,
        HautFarbe=(0.75, 0.38, 0.38), HautDurch=0.35,
        Key1Farbe=(0.87, 0.62, 0.74), Key1Weite=0.13, Key1Leucht=(4.0, 0.8, 1.8), Key1Ruhe=1.0),
    # prisms: polished, an aurora running through them (variant A green; B pink-gold-white is chosen in the game)
    "Scherbenuhu": dict(
        Key2Farbe=(0.71, 0.9, 0.87), Key2Weite=0.2, Key2Leucht=(0.15, 1.8, 0.7), Key2LeuchtB=(0.2, 0.9, 1.6),
        Key2Ruhe=0.9, Key2Tempo=0.7, Key2Rau=0.08, Key2RauAn=1.0,
        Key1Farbe=(0.88, 0.83, 0.78), Key1Weite=0.08, Key1Leucht=(1.2, 0.8, 1.0), Key1Ruhe=0.25,
        Key1Rau=0.1, Key1RauAn=1.0),
}

STANDARD = dict(Entsaettigen=0.0, Tint=(1.0, 1.0, 1.0), RauMal=1.0, RauPlus=0.0, MetallMal=1.0,
                FrostStaerke=0.0, FrostFarbe=(0.85, 0.92, 1.0),
                Key1Farbe=WEIT_WEG, Key1Weite=0.1, Key1Leucht=(0.0, 0.0, 0.0), Key1Ruhe=0.0, Key1Rau=0.5, Key1RauAn=0.0,
                Key2Farbe=WEIT_WEG, Key2Weite=0.1, Key2Leucht=(0.0, 0.0, 0.0), Key2LeuchtB=(0.0, 0.0, 0.0),
                Key2Ruhe=0.0, Key2Tempo=0.5, Key2Rau=0.5, Key2RauAn=0.0,
                HautFarbe=(0.9, 0.35, 0.35), HautDurch=0.5)

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def log(text):
    unreal.log_warning("[Sturmmaterial] " + text)


def eltern_bauen(name, haut):
    pfad = "%s/%s" % (PFAD, name)
    if eal.does_asset_exist(pfad):
        mat = eal.load_asset(pfad)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PFAD, unreal.Material, unreal.MaterialFactoryNew())
    y = [0]

    def neu(klasse, x=-900):
        y[0] += 90
        return mel.create_material_expression(mat, klasse, x, y[0])

    def skalar(param, wert):
        n = neu(unreal.MaterialExpressionScalarParameter, -1400)
        n.set_editor_property("parameter_name", param)
        n.set_editor_property("default_value", wert)
        return n

    def farbe(param, wert):
        n = neu(unreal.MaterialExpressionVectorParameter, -1400)
        n.set_editor_property("parameter_name", param)
        n.set_editor_property("default_value", unreal.LinearColor(wert[0], wert[1], wert[2], 1.0))
        return n

    def konst(wert):
        n = neu(unreal.MaterialExpressionConstant)
        n.set_editor_property("r", wert)
        return n

    def op(klasse, a, b=None, pa="", pb="", ea="A", eb="B"):
        n = neu(klasse)
        mel.connect_material_expressions(a, pa, n, ea)
        if b is not None:
            mel.connect_material_expressions(b, pb, n, eb)
        return n

    def mal(a, b, pa="", pb=""):
        return op(unreal.MaterialExpressionMultiply, a, b, pa, pb)

    def plus(a, b, pa="", pb=""):
        return op(unreal.MaterialExpressionAdd, a, b, pa, pb)

    def lerp(a, b, alpha, pa="", pb="", palpha=""):
        n = neu(unreal.MaterialExpressionLinearInterpolate)
        mel.connect_material_expressions(a, pa, n, "A")
        mel.connect_material_expressions(b, pb, n, "B")
        mel.connect_material_expressions(alpha, palpha, n, "Alpha")
        return n

    def satt(a, pa=""):
        n = neu(unreal.MaterialExpressionSaturate)
        mel.connect_material_expressions(a, pa, n, "")
        return n

    def textur(param, sampler, standard):
        n = neu(unreal.MaterialExpressionTextureSampleParameter2D, -1700)
        n.set_editor_property("parameter_name", param)
        n.set_editor_property("sampler_type", sampler)
        tex = unreal.load_asset(standard)
        if tex:
            n.set_editor_property("texture", tex)
        return n

    tf = textur("BaseColor", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "/Engine/EngineResources/DefaultTexture")
    tn = textur("Normal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, "/Engine/EngineMaterials/FlatNormal")
    tr = textur("Roughness", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, "/Engine/ArtTools/RenderToTexture/Textures/127grey")
    tm = textur("Metallic", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, "/Engine/ArtTools/RenderToTexture/Textures/127grey")

    # colour: toward grey, tinted, frost on faces looking up
    lum_gewicht = neu(unreal.MaterialExpressionConstant3Vector)
    lum_gewicht.set_editor_property("constant", unreal.LinearColor(0.3, 0.59, 0.11, 1.0))
    lum = op(unreal.MaterialExpressionDotProduct, tf, lum_gewicht, "RGB", "")
    grau = lerp(tf, lum, skalar("Entsaettigen", 0.0), "RGB")
    getoent = mal(grau, farbe("Tint", (1.0, 1.0, 1.0)), "", "RGB")
    normale = neu(unreal.MaterialExpressionVertexNormalWS)
    oben = op(unreal.MaterialExpressionComponentMask, normale, ea="")
    oben.set_editor_property("r", False)
    oben.set_editor_property("g", False)
    oben.set_editor_property("b", True)
    oben.set_editor_property("a", False)
    frost = mal(satt(mal(plus(oben, konst(-0.35)), konst(2.5))), skalar("FrostStaerke", 0.0))
    grund = lerp(getoent, farbe("FrostFarbe", (0.85, 0.92, 1.0)), frost, "", "RGB")

    def maske(nr):
        abstand = op(unreal.MaterialExpressionDistance, tf, farbe("Key%dFarbe" % nr, WEIT_WEG), "RGB", "RGB")
        weite = op(unreal.MaterialExpressionMax, skalar("Key%dWeite" % nr, 0.1), konst(0.001))
        # 1 at the key colour, 0 at Weite away, squared for a soft edge
        m = satt(plus(konst(1.0), mal(op(unreal.MaterialExpressionDivide, abstand, weite), konst(-1.0))))
        return mal(m, m)

    m1, m2 = maske(1), maske(2)

    # roughness and metal
    rau = plus(mal(tr, skalar("RauMal", 1.0), "R"), skalar("RauPlus", 0.0))
    rau = lerp(rau, skalar("Key1Rau", 0.5), mal(m1, skalar("Key1RauAn", 0.0)))
    rau = satt(lerp(rau, skalar("Key2Rau", 0.5), mal(m2, skalar("Key2RauAn", 0.0))))
    metall = mal(tm, skalar("MetallMal", 1.0), "R")

    # glow 1: rests, flares with the creature's GlutStaerke
    glut = skalar("GlutStaerke", 0.0)
    leucht1 = mal(mal(m1, farbe("Key1Leucht", (0.0, 0.0, 0.0)), "", "RGB"), plus(skalar("Key1Ruhe", 0.0), glut))
    # glow 2: a slow wave of two colours running over the body (world position, so it flows as it moves)
    zeit = neu(unreal.MaterialExpressionTime)
    welt = neu(unreal.MaterialExpressionWorldPosition)
    wz = op(unreal.MaterialExpressionComponentMask, welt, ea="")
    wz.set_editor_property("r", True)
    wz.set_editor_property("g", False)
    wz.set_editor_property("b", True)
    wz.set_editor_property("a", False)
    # phase = x * 0.017 + z * 0.012 (per cm) + time * tempo; wave 0..1
    phase = plus(op(unreal.MaterialExpressionDotProduct, wz, _vec2(neu, 0.017, 0.012)), mal(zeit, skalar("Key2Tempo", 0.5)))
    welle = mal(plus(_sinus(neu, mel, phase), konst(1.0)), konst(0.5))
    farbe2 = lerp(farbe("Key2Leucht", (0.0, 0.0, 0.0)), farbe("Key2LeuchtB", (0.0, 0.0, 0.0)), welle, "RGB", "RGB")
    leucht2 = mal(mal(m2, farbe2), mal(skalar("Key2Ruhe", 0.0), plus(mal(welle, konst(0.5)), konst(0.6))))
    # the creature master's mark rim
    fres = neu(unreal.MaterialExpressionFresnel)
    fres.set_editor_property("exponent", 3.0)
    mark = mal(mal(skalar("MarkStaerke", 0.0), farbe("MarkFarbe", (0.55, 0.12, 1.0)), "", "RGB"), fres)
    leucht = plus(plus(leucht1, leucht2), mark)

    mel.connect_material_property(grund, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rau, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metall, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(leucht, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if haut:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
        mel.connect_material_property(farbe("HautFarbe", (0.9, 0.35, 0.35)), "RGB", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
        mel.connect_material_property(skalar("HautDurch", 0.5), "", unreal.MaterialProperty.MP_OPACITY)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mel.recompile_material(mat)
    eal.save_asset(pfad)
    log("%s gebaut" % name)
    return mat


def _vec2(neu, a, b):
    n = neu(unreal.MaterialExpressionConstant2Vector)
    n.set_editor_property("r", a)
    n.set_editor_property("g", b)
    return n


def _sinus(neu, mel_, eingang):
    n = neu(unreal.MaterialExpressionSine)
    mel_.connect_material_expressions(eingang, "", n, "")
    return n


def einrichten(name):
    """MI_<name> onto the Sturm parent, with its settings (textures stay)"""
    e = EINSTELLUNG.get(name)
    if e is None:
        return
    mi = eal.load_asset("%s/%s/MI_%s" % (KREATUREN, name, name))
    if mi is None:
        log("MI_%s fehlt" % name)
        return
    if not eal.does_asset_exist("%s/%s" % (PFAD, ELTERN)):
        eltern_bauen(ELTERN, False)
        eltern_bauen(ELTERN_HAUT, True)
    eltern = eal.load_asset("%s/%s" % (PFAD, ELTERN_HAUT if e.get("haut") else ELTERN))
    mel.set_material_instance_parent(mi, eltern)
    # a new parent drops the texture overrides: set them again by name
    for art, param in (("basecolor", "BaseColor"), ("normal", "Normal"), ("roughness", "Roughness"), ("metallic", "Metallic")):
        tex = eal.load_asset("%s/%s/T_%s_%s" % (KREATUREN, name, name, art))
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, param, tex)
        else:
            log("T_%s_%s fehlt" % (name, art))
    werte = dict(STANDARD)
    werte.update({k: v for k, v in e.items() if k != "haut"})
    for k, v in werte.items():
        if isinstance(v, tuple):
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(v[0], v[1], v[2], 1.0))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, float(v))
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    log("MI_%s eingerichtet (%s)" % (name, ELTERN_HAUT if e.get("haut") else ELTERN))


def main():
    namen = [a for a in sys.argv[1:] if not a.startswith("-")]
    if not namen:
        eltern_bauen(ELTERN, False)
        eltern_bauen(ELTERN_HAUT, True)
        namen = list(EINSTELLUNG)
    elif not eal.does_asset_exist("%s/%s" % (PFAD, ELTERN)):
        eltern_bauen(ELTERN, False)
        eltern_bauen(ELTERN_HAUT, True)
    for n in namen:
        einrichten(n)


if __name__ == "__main__":
    main()
