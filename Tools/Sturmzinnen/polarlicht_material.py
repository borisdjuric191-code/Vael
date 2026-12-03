"""
M_Sturm_Polarlicht: the aurora curtain the Scherbenuhu calls down round its prey (Boris 2026-12-03).

Unlit, additive, two-sided, for the ring of tall panels AVaelPolarlicht builds (ProceduralMeshComponent).
UV: u runs round the ring (one unit per metre), v from the ground (0) to the top (1).
  - colour: FarbeA at the foot, FarbeB at the top (aurora A green-blue, B pink-gold of the owl's variant)
  - bright hem just above the ground, fading slowly upwards, like the lower edge of a real aurora
  - folds: bright and dark streaks running sideways along the curtain, slowly
  - Staerke: the game fades the curtain in and out with it

Run: UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="Tools/Sturmzinnen/polarlicht_material.py"
"""
import unreal

PFAD = "/Game/Vael/Kreaturen/Sturmzinnen"
NAME = "M_Sturm_Polarlicht"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[Polarlicht] " + text)


def bauen():
    pfad = "%s/%s" % (PFAD, NAME)
    if eal.does_asset_exist(pfad):
        mat = eal.load_asset(pfad)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PFAD, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("two_sided", True)
    y = [0]

    def neu(klasse, x=-700):
        y[0] += 90
        return mel.create_material_expression(mat, klasse, x, y[0])

    def skalar(param, wert):
        n = neu(unreal.MaterialExpressionScalarParameter, -1200)
        n.set_editor_property("parameter_name", param)
        n.set_editor_property("default_value", wert)
        return n

    def farbe(param, wert):
        n = neu(unreal.MaterialExpressionVectorParameter, -1200)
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

    def eins(klasse, a, pa=""):
        n = neu(klasse)
        mel.connect_material_expressions(a, pa, n, "")
        return n

    def maske(a, kanal):
        n = neu(unreal.MaterialExpressionComponentMask)
        mel.connect_material_expressions(a, "", n, "")
        for k in ("r", "g", "b", "a"):
            n.set_editor_property(k, k == kanal)
        return n

    uv = neu(unreal.MaterialExpressionTextureCoordinate)
    u = maske(uv, "r")
    v = maske(uv, "g")
    zeit = neu(unreal.MaterialExpressionTime)

    # colour from foot to top
    hoch = op(unreal.MaterialExpressionPower, eins(unreal.MaterialExpressionSaturate, v), konst(0.7), ea="Base", eb="Exponent")
    lerp = neu(unreal.MaterialExpressionLinearInterpolate)
    mel.connect_material_expressions(farbe("FarbeA", (0.15, 1.6, 0.7)), "", lerp, "A")
    mel.connect_material_expressions(farbe("FarbeB", (0.35, 0.45, 1.8)), "", lerp, "B")
    mel.connect_material_expressions(hoch, "", lerp, "Alpha")

    # the hem: sharp rise at the foot, long fade up
    fuss = eins(unreal.MaterialExpressionSaturate, mal(v, konst(9.0)))
    oben = op(unreal.MaterialExpressionPower, eins(unreal.MaterialExpressionSaturate, plus(konst(1.0), mal(v, konst(-1.0)))),
              konst(1.6), ea="Base", eb="Exponent")
    saum = plus(mal(fuss, oben), mal(mal(fuss, eins(unreal.MaterialExpressionSaturate, plus(konst(1.0), mal(v, konst(-6.0))))), konst(0.8)))

    # folds running sideways, a slow wave bending them
    biege = mal(eins(unreal.MaterialExpressionSine, plus(mal(u, konst(1.7)), mal(zeit, konst(-0.6)))), konst(2.2))
    falte = eins(unreal.MaterialExpressionSine, plus(plus(mal(u, konst(6.5)), mal(zeit, konst(1.1))), biege))
    falte2 = eins(unreal.MaterialExpressionSine, plus(mal(u, konst(15.0)), mal(zeit, konst(-1.9))))
    streifen = plus(konst(0.55), plus(mal(falte, konst(0.3)), mal(falte2, konst(0.15))))
    # fine vertical rays
    strahl = plus(konst(0.8), mal(eins(unreal.MaterialExpressionSine, plus(mal(u, konst(41.0)), mal(v, konst(3.0)))), konst(0.2)))

    licht = mal(mal(mal(mal(lerp, saum), streifen), strahl), skalar("Staerke", 1.0))
    mel.connect_material_property(licht, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log("%s gebaut" % NAME)


bauen()
