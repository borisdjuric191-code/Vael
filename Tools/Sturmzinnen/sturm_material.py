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
  Hitze, Key1Heiss              (game) heat: key 1 glows towards Key1Heiss (the Donnerbock's seams red-hot)
  Zeichen, ZeichenFarben        the signs on the Mnemoth's tusks (UV 1): the band texture, and a 16 x 1 texture the
                                game fills with each sign's colour (rgb) and depth (a)
  Schwapp, Wind, WindRichtung,  World Position Offset from the vertex colour of tier_bewegung.py: R swings after the
  WindTempo, WindWelle,         body (Schwapp, a world offset from the game) and flutters (Wind cm), G trembles
  Beben, BebenWelle             (Beben cm)

Run in the editor (05_unreal_import calls einrichten(name) for every Sturmzinnen creature after its import):
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Sturmzinnen/sturm_material.py [Name ...]"
Without names it rebuilds both parents and sets up all seven.
"""
import sys

import unreal

PFAD = "/Game/Vael/Materialien"
ELTERN = "M_Sturm_Kreatur"
ELTERN_HAUT = "M_Sturm_Kreatur_Haut"
KREATUREN_WURZEL = "/Game/Vael/Kreaturen"
# 2026-12-06 night: creatures from other regions built with the same tools
REGION = {"Dornmoloch": "Aschenmark", "Malachitstier": "Aschenmark", "Dreirachen": "Aschenmark", "Zunderfuchs": "Aschenmark",
          "Grottenulm_Baby": "Eisenschlund", "Grottenulm_Jugend": "Eisenschlund", "Grottenulm_Schatten": "Eisenschlund",
          "Grottenulm_Licht": "Eisenschlund", "Rudelfuehrer": "Wurzelforst", "Rankenluchs_Gross": "Wurzelforst"}


def kreaturen(name):
    return "%s/%s" % (KREATUREN_WURZEL, REGION.get(name, "Sturmzinnen"))


KREATUREN = kreaturen("")
WEIT_WEG = (9.0, 9.0, 9.0)

# The settings per creature. Colours read off the baked textures (k-means of their saturated texels).
EINSTELLUNG = {
    # the blacksmith ram: dark plate; the rust-red seams glow like a forge, flaring as it rears to stomp
    "Donnerbock": dict(
        Key1Farbe=(0.26, 0.12, 0.10), Key1Weite=0.11, Key1Leucht=(4.0, 1.1, 0.25), Key1Ruhe=0.35,
        Key1Heiss=(6.0, 0.35, 0.06), RauMal=1.0, MetallMal=1.0),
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
    # 2026-12-04, Schneefamilie: frost on the pale fur of the serpent cat and on the avalanche brute's pelt
    "Bannkatze": dict(FrostStaerke=0.35, FrostFarbe=(0.85, 0.93, 1.0)),
    "Lawinenschrat": dict(FrostStaerke=0.45, FrostFarbe=(0.82, 0.9, 1.0), Entsaettigen=0.15),
    # thunder elite: the pale blue-white lightning burns and membrane veins glow, flaring when she strikes
    "Sturmhulda": dict(Key1Farbe=(0.70, 0.82, 0.92), Key1Weite=0.12, Key1Leucht=(1.2, 1.8, 3.0), Key1Ruhe=0.3),
    # 2026-12-06 night (colours guessed off the Tripo previews; check in the game): ash-dusted thorny devil
    "Dornmoloch": dict(RauMal=1.1, MetallMal=0.0),
    # polished malachite plates
    "Malachitstier": dict(Key1Farbe=(0.25, 0.55, 0.45), Key1Weite=0.15, Key1Rau=0.22, Key1RauAn=1.0, MetallMal=0.0),
    "Dreirachen": dict(MetallMal=0.0),
    # the teal stripes in the ember fur smoulder
    "Zunderfuchs": dict(Key1Farbe=(0.25, 0.5, 0.45), Key1Weite=0.12, Key1Leucht=(0.3, 1.6, 1.2), Key1Ruhe=0.3, MetallMal=0.0),
    # Grottenulm: the young keep their baked pink; half of them turn white-blue in the game (variant B: Entsaettigen,
    # Tint); the Schatten adult's red veins glow faintly, the Licht adult's blue plankton glows
    "Grottenulm_Baby": dict(RauMal=0.8, MetallMal=0.0),
    "Grottenulm_Jugend": dict(RauMal=0.8, MetallMal=0.0),
    "Grottenulm_Schatten": dict(Key1Farbe=(0.5, 0.1, 0.12), Key1Weite=0.15, Key1Leucht=(1.2, 0.1, 0.15), Key1Ruhe=0.2,
                                MetallMal=0.0),
    "Grottenulm_Licht": dict(Key1Farbe=(0.3, 0.45, 0.65), Key1Weite=0.12, Key1Leucht=(0.4, 1.2, 3.0), Key1Ruhe=0.5,
                             MetallMal=0.0),
    # Rankenluchs family (2026-12-07): bark and moss, matt like the basic lynx (Boris: "glaenzt viel zu viel")
    "Rankenluchs_Gross": dict(RauMal=1.3, RauPlus=0.2, MetallMal=0.0),
    # its pitchers swell and glow one after the other (tier_kannen.py), a slow beat in amber red
    "Rudelfuehrer": dict(RauMal=1.25, RauPlus=0.15, MetallMal=0.0, KannenPuls=1.0, KannenSchwell=1.4, KannenLeucht=2.5,
                         KannenTempo=0.3, KannenFarbe=(1.0, 0.38, 0.12)),
}

STANDARD = dict(Entsaettigen=0.0, Tint=(1.0, 1.0, 1.0), RauMal=1.0, RauPlus=0.0, MetallMal=1.0,
                FrostStaerke=0.0, FrostFarbe=(0.85, 0.92, 1.0),
                Key1Farbe=WEIT_WEG, Key1Weite=0.1, Key1Leucht=(0.0, 0.0, 0.0), Key1Ruhe=0.0, Key1Rau=0.5, Key1RauAn=0.0,
                Key2Farbe=WEIT_WEG, Key2Weite=0.1, Key2Leucht=(0.0, 0.0, 0.0), Key2LeuchtB=(0.0, 0.0, 0.0),
                Key2Ruhe=0.0, Key2Tempo=0.5, Key2Rau=0.5, Key2RauAn=0.0,
                HautFarbe=(0.9, 0.35, 0.35), HautDurch=0.5, Key1Heiss=(0.0, 0.0, 0.0),
                WindTempo=5.0, WindRichtung=(0.3, 1.0, 0.25), WindWelle=(0.035, 0.025, 0.06))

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
    # shadow form (2026-12-07, Rankenluchs family): the creature code drives "Verderbnis" 0..1 on all its materials;
    # 1 turns the body to a dark violet ash grey (0 leaves every other creature as it was)
    asche = mal(lum, farbe("SchattenFarbe", (0.5, 0.4, 0.65)), "", "RGB")
    grund = lerp(grund, asche, skalar("Verderbnis", 0.0), "", "RGB")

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

    # heat (Donnerbock, set by the game): the seams turn from forge-orange to red-hot and glow harder
    hitze = skalar("Hitze", 0.0)
    # the red-hot seams: key 1 and the gaps between the plates (vertex colour B of tier_bewegung.py)
    # (squared: only the deep middle of a gap glows; heat squared: dark at rest, red-hot when it shudders)
    vc_naht = neu(unreal.MaterialExpressionVertexColor)
    naht = plus(m1, mal(vc_naht, vc_naht, "B", "B"))
    leucht = plus(leucht, mal(mal(satt(naht), farbe("Key1Heiss", (0.0, 0.0, 0.0)), "", "RGB"), mal(mal(hitze, hitze), konst(1.6))))

    # the signs scratched into the Mnemoth's tusks: UV map 1 runs along them (u) and round them (v), -1 elsewhere.
    # Slot = column (8 along a band of the sign texture) + 8 * row (2 round the tusk); a 16 x 1 texture from the game
    # holds per slot the colour of the spell it saw (rgb, brighter while it flashes) and how deep it is cut (a)
    uv1 = neu(unreal.MaterialExpressionTextureCoordinate)
    uv1.set_editor_property("coordinate_index", 1)
    zu = op(unreal.MaterialExpressionComponentMask, uv1, ea="")
    for k, an in (("r", True), ("g", False), ("b", False), ("a", False)):
        zu.set_editor_property(k, an)
    zv = op(unreal.MaterialExpressionComponentMask, uv1, ea="")
    for k, an in (("r", False), ("g", True), ("b", False), ("a", False)):
        zv.set_editor_property(k, an)
    auf_zahn = satt(mal(plus(zv, konst(0.5)), konst(100.0)))
    # both sampled as sRGB colour: the engine's Black default is sRGB (a linear sampler would not compile with it)
    zeichen = textur("Zeichen", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "/Engine/EngineResources/Black")
    mel.connect_material_expressions(uv1, "", zeichen, "UVs")
    spalte = op(unreal.MaterialExpressionFloor, mal(op(unreal.MaterialExpressionFrac, zu, ea=""), konst(8.0)), ea="")
    reihe = op(unreal.MaterialExpressionFloor, mal(zv, konst(2.0)), ea="")
    platz = plus(spalte, mal(reihe, konst(8.0)))
    slot_u = mal(plus(platz, konst(0.5)), konst(1.0 / 16.0))
    slot_uv = op(unreal.MaterialExpressionAppendVector, slot_u, konst(0.5))
    farben = textur("ZeichenFarben", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "/Engine/EngineResources/Black")
    mel.connect_material_expressions(slot_uv, "", farben, "UVs")
    tief = mal(mal(farben, auf_zahn, "A"), zeichen, "", "R")
    # cut in: the stroke darkens the tusk; lit: its colour shines from the stroke and softly round it
    grund = mal(grund, plus(konst(1.0), mal(tief, konst(-0.65))))
    strich = mal(zeichen, konst(1.0), "R")
    zeichen_licht = mal(mal(farben, mal(plus(strich, mal(zeichen, konst(0.5), "G")), auf_zahn), "RGB"),
                        plus(konst(1.0), glut))
    zeichen_licht = mal(zeichen_licht, skalar("ZeichenLeucht", 6.0))
    leucht = plus(leucht, zeichen_licht)

    # movement on the skin (Tools/Sturmzinnen/tier_bewegung.py): vertex colour R = loose mass, G = stiff points
    vc = neu(unreal.MaterialExpressionVertexColor)
    welt_wpo = neu(unreal.MaterialExpressionWorldPosition)
    # R swings after the body (Schwapp: a world offset in cm the game springs after the body's jolts) ...
    schwapp = mal(farbe("Schwapp", (0.0, 0.0, 0.0)), vc, "RGB", "R")
    # ... and flutters in the wind: a ripple running over it, along WindRichtung, Wind cm strong
    w_phase = plus(mal(zeit, skalar("WindTempo", 5.0)),
                   op(unreal.MaterialExpressionDotProduct, welt_wpo, farbe("WindWelle", (0.035, 0.025, 0.06)), "", "RGB"))
    flattern = mal(mal(farbe("WindRichtung", (0.3, 1.0, 0.25)), mal(_sinus(neu, mel, w_phase), skalar("Wind", 0.0)), "RGB"),
                   vc, "", "R")
    # G rings: a fast tremble, Beben cm at the tips
    b_phase_x = plus(mal(zeit, konst(61.0)), mal(op(unreal.MaterialExpressionDotProduct, welt_wpo, farbe("BebenWelle", (0.13, 0.07, 0.02)), "", "RGB"), konst(1.0)))
    b_phase_y = plus(mal(zeit, konst(53.0)), konst(1.7))
    zitter = op(unreal.MaterialExpressionAppendVector,
                op(unreal.MaterialExpressionAppendVector, _sinus(neu, mel, b_phase_x), _sinus(neu, mel, b_phase_y)),
                mal(_sinus(neu, mel, plus(b_phase_x, konst(2.3))), konst(0.3)))
    beben = mal(mal(zitter, skalar("Beben", 0.0)), vc, "", "G")
    wpo = plus(plus(schwapp, flattern), beben)

    # the Rudelfuehrer's pitchers (Tools/Sturmzinnen/tier_kannen.py, Boris 2026-12-07): vertex colour A below 0.95 is
    # a pitcher, A / 0.9 its own beat; with KannenPuls > 0 each swells (KannenSchwell cm along its normal) and glows
    # on its beat, one after the other. A is 1 everywhere else and on meshes without the colour, so nothing else pulses
    kanne = mal(satt(mal(plus(konst(0.95), mal(vc, konst(-1.0), "A")), konst(100.0))), skalar("KannenPuls", 0.0))
    k_phase = plus(mal(zeit, skalar("KannenTempo", 0.35)), mal(vc, konst(1.0 / 0.9), "A"))
    # a short swell once per beat: sin over the fractional beat, raised to a power so it rests between
    k_welle = satt(_sinus(neu, mel, mal(op(unreal.MaterialExpressionFrac, k_phase, ea=""), konst(6.2832))))
    k_puls = mal(mal(k_welle, k_welle), mal(k_welle, kanne))
    normale_wpo = neu(unreal.MaterialExpressionVertexNormalWS)
    wpo = plus(wpo, mal(normale_wpo, mal(k_puls, skalar("KannenSchwell", 1.5))))
    leucht = plus(leucht, mal(farbe("KannenFarbe", (1.0, 0.35, 0.12)), mal(k_puls, skalar("KannenLeucht", 3.0)), "RGB"))

    mel.connect_material_property(grund, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rau, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metall, "", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(leucht, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if haut:
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
        mel.connect_material_property(farbe("HautFarbe", (0.9, 0.35, 0.35)), "RGB", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
        mel.connect_material_property(skalar("HautDurch", 0.5), "", unreal.MaterialProperty.MP_OPACITY)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    # the Rudelfuehrer's vines (tier_ranke) wear the creature's own material along spline meshes
    mat.set_editor_property("used_with_spline_meshes", True)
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
    mi = eal.load_asset("%s/%s/MI_%s" % (kreaturen(name), name, name))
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
        tex = eal.load_asset("%s/%s/T_%s_%s" % (kreaturen(name), name, name, art))
        if tex:
            mel.set_material_instance_texture_parameter_value(mi, param, tex)
        else:
            log("T_%s_%s fehlt" % (name, art))
    # the Mnemoth's tusks carry the band of signs (the game cuts them in one by one)
    pfad = "%s/%s/T_%s_Zahnzeichen" % (kreaturen(name), name, name)
    zeichen = eal.load_asset(pfad) if eal.does_asset_exist(pfad) else None
    if zeichen:
        # sampled as sRGB colour (see Zeichen above)
        if not zeichen.get_editor_property("srgb"):
            zeichen.set_editor_property("srgb", True)
            eal.save_loaded_asset(zeichen)
        mel.set_material_instance_texture_parameter_value(mi, "Zeichen", zeichen)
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
