# Echtes Wasser für den Burggraben der Akademie (Boris 04.12.2026 nachts: "das Wasser im Burggraben zu echtem Wasser machen").
#
# Bisher lag dort eine flache Ebene mit einem einfarbigen Material. Neu: M_GA_Grabenwasser mit Unreals Wasser-Shading
# (Single Layer Water): das Licht wird gebrochen und mit der Tiefe verschluckt (rot zuerst, darum grünblau), man sieht den
# Grabengrund durch, der Himmel spiegelt sich; zwei langsam ziehende Wellenschichten und eine feine Kräuselung im Wind;
# weißer Schaum, wo das Wasser an Ufer, Mauerfuß, Brückenpfeiler und Brocken stößt. Das Auge ist die Feuchte im Auge der
# Urdrachin: kaltes, klares Bergwasser, in der Tiefe dunkel smaragdgrün.
#
# Tauscht das Material der Ebenen "Graben" und "Tränenrinne" in L_Vael (BuildSturmzinnen.py nimmt es beim nächsten Lauf selbst).
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildGrabenwasser.py"
import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
FOLDER = "/Game/Vael/Welt/Akademie/Materialien"
NAME = "M_GA_Grabenwasser"
WAVE_NORMAL = "/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n.water_n"
FLAECHEN = ("Graben", "Tränenrinne")

library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
notes = []


def log(text):
    unreal.log_warning("[Grabenwasser] " + text)


class Graph:
    """Legt Materialknoten in Spalten an und prüft jede Verbindung (wie BuildMoorWasser.py)"""

    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, cls, column, **props):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = library.create_material_expression(self.material, cls, -300 * column, 140 * row)
        for key, value in props.items():
            expression.set_editor_property(key, value)
        return expression

    def link(self, source, target, target_input="", source_output=""):
        if not library.connect_material_expressions(source, source_output, target, target_input):
            notes.append("Verbindung fehlgeschlagen: {} -> {}.{}".format(source.get_name(), target.get_name(), target_input))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def color(self, name, rgb, column):
        p = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name,
                      default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(p, column - 1)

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

    def mask(self, source, column, r=True, g=True, b=True, a=False):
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


def material():
    path = FOLDER + "/" + NAME
    # jedes Mal neu: delete_all_material_expressions lässt den Wasser-Ausgang stehen, dann gäbe es zwei und das Material
    # fiele auf das graue Standardmaterial zurück (die Flächen bekommen es unten ohnehin neu zugewiesen)
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    g = Graph(m)

    world = g.node(unreal.MaterialExpressionWorldPosition, 12)
    xy = g.mask(world, 11, r=True, g=True, b=False)
    time = g.node(unreal.MaterialExpressionTime, 11)
    wave = unreal.load_asset(WAVE_NORMAL)

    # Wellen: zwei große, langsam ziehende Schichten und eine feine Kräuselung, im Wind etwas schneller
    layers = []
    for size, drift, column in ((900.0, (0.010, 0.004), 9), (520.0, (-0.006, 0.011), 9), (140.0, (0.03, -0.02), 9)):
        uv = g.mul(column + 1, xy, g.const(1.0 / size, column + 2))
        move = g.mul(column + 1, time, g.node(unreal.MaterialExpressionConstant2Vector, column + 2, r=drift[0], g=drift[1]))
        sample = g.node(unreal.MaterialExpressionTextureSample, column - 1, texture=wave,
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        g.link(g.add(column, uv, move), sample, "UVs")
        layers.append(sample)
    big = g.add(7, layers[0], layers[1])
    fine = g.mul(7, layers[2], g.scalar("Kraeuseln", 0.9, 8))
    flat = g.node(unreal.MaterialExpressionConstant3Vector, 6, constant=unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    waves = g.lerp(flat, g.add(6, big, fine), g.scalar("Wellen", 0.8, 7), 5)
    normal = g.node(unreal.MaterialExpressionNormalize, 4)
    g.link(waves, normal)

    # Schaum, wo das Wasser auf etwas trifft: Abstand der Oberfläche zum Grund dahinter
    behind = g.node(unreal.MaterialExpressionSceneDepthWithoutWater, 9)
    here = g.node(unreal.MaterialExpressionPixelDepth, 9)
    gap = g.sub(8, behind, here)
    edge_div = g.op(unreal.MaterialExpressionDivide, 7, gap, g.scalar("SchaumBreite", 45.0, 8))
    edge = g.saturate(g.sub(6, g.const(1.0, 7), edge_div), 5)
    # in Flocken aufgelöst: Rauschen, das mit den Wellen zieht
    noise = g.node(unreal.MaterialExpressionNoise, 8, scale=0.012, levels=3, output_min=0.0, output_max=1.0,
                   noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_TEX)
    g.link(g.add(9, world, g.mul(10, time, g.node(unreal.MaterialExpressionConstant3Vector, 11,
                                                    constant=unreal.LinearColor(18.0, 9.0, 0.0, 0.0)))), noise)
    flakes = g.saturate(g.mul(5, g.sub(6, g.add(7, edge, g.mul(8, noise, g.const(0.7, 9))), g.const(0.75, 8)),
                              g.const(3.0, 7)), 4)
    foam = g.mul(3, flakes, g.scalar("Schaum", 0.85, 4))

    base = g.lerp(g.color("Oberflaeche", (0.02, 0.05, 0.05), 5), g.color("SchaumFarbe", (0.8, 0.85, 0.85), 5), foam, 2)
    rough = g.lerp(g.scalar("Glaette", 0.09, 3), g.const(0.6, 3), foam, 2)
    for expression, target in ((base, unreal.MaterialProperty.MP_BASE_COLOR), (normal, unreal.MaterialProperty.MP_NORMAL),
                               (rough, unreal.MaterialProperty.MP_ROUGHNESS), (foam, unreal.MaterialProperty.MP_OPACITY),
                               (g.scalar("Spiegelung", 0.3, 3), unreal.MaterialProperty.MP_SPECULAR)):
        if not library.connect_material_property(expression, "", target):
            notes.append("Ausgang nicht verbunden: {}".format(target))

    # Wasserkörper: Absorption je cm (rot verschwindet zuerst), etwas Trübung als Streuung
    out = g.node(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 1)
    absorb = g.mul(2, g.color("Absorption", (0.7, 0.2, 0.14), 4), g.const(0.01, 3))
    scatter = g.mul(2, g.color("Streuung", (0.002, 0.009, 0.007), 4), g.const(0.01, 3))
    g.link(absorb, out, "AbsorptionCoefficients")
    g.link(scatter, out, "ScatteringCoefficients")
    g.link(g.scalar("Vorwaertsstreuung", 0.2, 2), out, "PhaseG")

    library.layout_material_expressions(m)
    library.recompile_material(m)
    assets.save_loaded_asset(m, False)
    return m


def main():
    m = material()
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        notes.append("Akteure laden: {}".format(error))
    getauscht = 0
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if isinstance(actor, unreal.StaticMeshActor) and actor.get_actor_label() in FLAECHEN:
            c = actor.static_mesh_component
            # über die Eigenschaft, damit das Akteurspaket als geändert gilt und gespeichert wird (set_material allein nicht)
            c.set_editor_property("override_materials", [m])
            c.set_editor_property("cast_shadow", False)
            getauscht += 1
        elif isinstance(actor, unreal.VaelGroundArea) and actor.get_actor_label() == "Graben (Wasser)":
            # die Spielfläche (nass werden, Wasser schöpfen) bleibt, nur ihre blaue Platzhalterscheibe lag über dem Wasser
            disc = actor.get_component_by_class(unreal.StaticMeshComponent)
            if disc is not None:
                disc.set_editor_property("visible", False)
                notes.append("Platzhalterscheibe ausgeblendet")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("{} Flächen getauscht; {}".format(getauscht, "; ".join(notes) if notes else "keine Fehler"))


main()
