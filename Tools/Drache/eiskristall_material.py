"""The ice of the Frostdrache (Boris 2026-12-18), two materials of our own:

M_Vael_Eiskristall: the shapes of our stones turned to ice. Not clear glass: dense, milky ice with cloudy white veins
inside (noise), clear and blue only in places, glossy where it is bare and rough white frost on every face that looks up,
denser and faintly glowing at the edges.

M_Vael_Frostfilm: a decal of hoarfrost laid on the ground where the frost breath touches it, white with a cold blue
tint, ragged at the edge and broken up by two layers of noise like frost flowers; its parameter Deckung fades it.

Run with the editor closed:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="<this file>" -DisablePlugin=Fab
"""
import unreal

ZIEL = "/Game/Vael/Effects/Eis"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def ausdruck(material, klasse, x, y):
    return mel.create_material_expression(material, klasse, x, y)


def konstante(material, wert, x, y):
    k = ausdruck(material, unreal.MaterialExpressionConstant, x, y)
    k.set_editor_property("r", wert)
    return k


def farbe(material, rgb, x, y):
    k = ausdruck(material, unreal.MaterialExpressionConstant3Vector, x, y)
    k.set_editor_property("constant", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
    return k


def rauschen(material, groesse, x, y, stufen=4):
    n = ausdruck(material, unreal.MaterialExpressionNoise, x, y)
    n.set_editor_property("scale", groesse)
    n.set_editor_property("levels", stufen)
    n.set_editor_property("output_min", 0.0)
    n.set_editor_property("output_max", 1.0)
    return n


def mische(material, a, b, alpha, x, y):
    m = ausdruck(material, unreal.MaterialExpressionLinearInterpolate, x, y)
    mel.connect_material_expressions(a, "", m, "A")
    mel.connect_material_expressions(b, "", m, "B")
    mel.connect_material_expressions(alpha, "", m, "Alpha")
    return m


def mal(material, a, b, x, y):
    m = ausdruck(material, unreal.MaterialExpressionMultiply, x, y)
    mel.connect_material_expressions(a, "", m, "A")
    mel.connect_material_expressions(b, "", m, "B")
    return m


def neu(name):
    pfad = "{}/{}".format(ZIEL, name)
    if eal.does_asset_exist(pfad):
        material = eal.load_asset(pfad)
        mel.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ZIEL, unreal.Material, unreal.MaterialFactoryNew())
    return pfad, material


def eiskristall():
    pfad, material = neu("M_Vael_Eiskristall")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    # Cloudy veins inside the ice, and the frost on the faces that look up
    trueb = rauschen(material, 0.035, -1400, -300)
    fein = rauschen(material, 0.2, -1400, -100, 2)
    oben = ausdruck(material, unreal.MaterialExpressionVertexNormalWS, -1400, 100)
    oben_b = ausdruck(material, unreal.MaterialExpressionComponentMask, -1200, 100)
    oben_b.set_editor_property("r", False)
    oben_b.set_editor_property("g", False)
    oben_b.set_editor_property("b", True)
    mel.connect_material_expressions(oben, "", oben_b, "")
    reif_grenze = ausdruck(material, unreal.MaterialExpressionSmoothStep, -1000, 100)
    mel.connect_material_expressions(oben_b, "", reif_grenze, "Value")
    mel.connect_material_expressions(konstante(material, 0.25, -1200, 180), "", reif_grenze, "Min")
    mel.connect_material_expressions(konstante(material, 0.75, -1200, 240), "", reif_grenze, "Max")
    reif = mal(material, reif_grenze, mische(material, konstante(material, 0.6, -1200, 300), konstante(material, 1.0, -1200, 340), fein, -1000, 300), -800, 150)

    # Colour: clear ice blue, milky white in the veins, white where frost lies
    eis = mische(material, farbe(material, (0.42, 0.66, 0.88), -1000, -420), farbe(material, (0.86, 0.93, 1.0), -1000, -340), trueb, -800, -380)
    basis = mische(material, eis, farbe(material, (0.95, 0.98, 1.0), -800, -260), reif, -550, -300)
    mel.connect_material_property(basis, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Glossy bare ice, rough frost
    rau = mische(material, mische(material, konstante(material, 0.04, -1000, -160), konstante(material, 0.22, -1000, -120), fein, -800, -140), konstante(material, 0.6, -800, -80), reif, -550, -120)
    mel.connect_material_property(rau, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(konstante(material, 0.8, -550, -40), "", unreal.MaterialProperty.MP_SPECULAR)

    # Dense: see-through only in the clear patches, near solid at the edges and under frost
    rand = ausdruck(material, unreal.MaterialExpressionFresnel, -1000, 420)
    rand.set_editor_property("exponent", 2.0)
    rand.set_editor_property("base_reflect_fraction", 0.1)
    dicht = mische(material, konstante(material, 0.55, -1000, 500), konstante(material, 0.88, -1000, 540), trueb, -800, 500)
    mit_rand = ausdruck(material, unreal.MaterialExpressionMax, -600, 460)
    mel.connect_material_expressions(dicht, "", mit_rand, "A")
    mel.connect_material_expressions(rand, "", mit_rand, "B")
    deckung = ausdruck(material, unreal.MaterialExpressionMax, -400, 460)
    mel.connect_material_expressions(mit_rand, "", deckung, "A")
    mel.connect_material_expressions(reif, "", deckung, "B")
    mel.connect_material_property(deckung, "", unreal.MaterialProperty.MP_OPACITY)

    # A cold glow along the edges, so it reads as ice in the shade too
    mel.connect_material_property(mal(material, rand, farbe(material, (0.08, 0.2, 0.34), -800, 640), -550, 620), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(konstante(material, 1.31, -550, 720), "", unreal.MaterialProperty.MP_REFRACTION)

    mel.recompile_material(material)
    eal.save_asset(pfad, only_if_is_dirty=False)
    unreal.log_warning("[Drache] {} angelegt".format(pfad))


def frostfilm():
    pfad, material = neu("M_Vael_Frostfilm")
    material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    # Round, but ragged at the edge: the distance from the middle of the decal, pushed about by noise
    uv = ausdruck(material, unreal.MaterialExpressionTextureCoordinate, -1400, -100)
    mitte = ausdruck(material, unreal.MaterialExpressionConstant2Vector, -1400, 0)
    mitte.set_editor_property("r", 0.5)
    mitte.set_editor_property("g", 0.5)
    abstand = ausdruck(material, unreal.MaterialExpressionDistance, -1200, -60)
    mel.connect_material_expressions(uv, "", abstand, "A")
    mel.connect_material_expressions(mitte, "", abstand, "B")
    grob = rauschen(material, 0.012, -1400, 150)
    zerfranst = ausdruck(material, unreal.MaterialExpressionAdd, -1000, 0)
    mel.connect_material_expressions(abstand, "", zerfranst, "A")
    mel.connect_material_expressions(mal(material, grob, konstante(material, 0.22, -1200, 220), -1100, 180), "", zerfranst, "B")
    kante = ausdruck(material, unreal.MaterialExpressionSmoothStep, -800, 0)
    mel.connect_material_expressions(zerfranst, "", kante, "Value")
    mel.connect_material_expressions(konstante(material, 0.62, -1000, 120), "", kante, "Min")
    mel.connect_material_expressions(konstante(material, 0.38, -1000, 160), "", kante, "Max")

    # Frost flowers: fine noise breaks the film into crystals
    blumen = rauschen(material, 0.08, -1400, 360, 3)
    funkeln = rauschen(material, 0.4, -1400, 520, 1)
    dichte = ausdruck(material, unreal.MaterialExpressionSmoothStep, -1000, 380)
    mel.connect_material_expressions(blumen, "", dichte, "Value")
    mel.connect_material_expressions(konstante(material, 0.25, -1200, 420), "", dichte, "Min")
    mel.connect_material_expressions(konstante(material, 0.6, -1200, 460), "", dichte, "Max")
    deckung_param = ausdruck(material, unreal.MaterialExpressionScalarParameter, -800, 560)
    deckung_param.set_editor_property("parameter_name", "Deckung")
    deckung_param.set_editor_property("default_value", 1.0)
    deckung = mal(material, mal(material, kante, mische(material, konstante(material, 0.45, -800, 300), konstante(material, 0.95, -800, 340), dichte, -650, 320), -500, 100), deckung_param, -300, 200)
    mel.connect_material_property(deckung, "", unreal.MaterialProperty.MP_OPACITY)

    weiss = mische(material, farbe(material, (0.62, 0.8, 0.95), -650, -320), farbe(material, (0.95, 0.98, 1.0), -650, -240), dichte, -450, -280)
    mel.connect_material_property(weiss, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(mische(material, konstante(material, 0.75, -650, -140), konstante(material, 0.2, -650, -100), funkeln, -450, -120), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(mal(material, mal(material, funkeln, funkeln, -650, 640), farbe(material, (0.15, 0.25, 0.35), -650, 720), -450, 680), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(material)
    eal.save_asset(pfad, only_if_is_dirty=False)
    unreal.log_warning("[Drache] {} angelegt".format(pfad))


eiskristall()
frostfilm()
