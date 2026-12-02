# Die Schleimzapfen der Höhlen als lebendiger Gallert (Nachtziel 02.12.2026, Boris: "fast schon wie ein lebendiges Wasser,
# vielleicht wie Götterspeise, aber nicht so durchsichtig", detailliert statt einfarbig).
#
# - M_Gallert: undurchsichtig, aber Licht dringt ein (Subsurface): dunkler Kern in der Farbe des Stamms, darin Adern, die
#   langsam nach unten wandern, Bläschen, die aufsteigen und aufblitzen, ein heller Rand, wo man flach darauf schaut, sehr
#   glatt und nass; der Gallert atmet und schwabbelt träge (WPO entlang der Normalen, nach unten stärker).
#   Parameter Farbe, Leuchten. Auch für Instanzen (die Tropfen von AVaelCaveDrips nehmen ihn, sobald sie leuchten).
# - MI_Gallert_<Farbe> für jede Schleimfarbe der Höhlen (Scripts/BuildHoehle.py SCHLEIM und LACHEN).
# - In L_Vael bekommen alle Schleimzapfen (Beschriftung "Schleimzapfen <Farbe>") im Slot "Schleim" ihren Gallert.
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildGallert.py" -AllowCommandletRendering -unattended -nosplash

import unreal

FOLDER = "/Game/Vael/Welt/Hoehlen/Gallert"
LEVEL = "/Game/Vael/Maps/L_Vael"
COLOURS = {"Gruen": (0.35, 1.0, 0.2), "Violett": (0.6, 0.2, 1.0), "Rot": (1.0, 0.12, 0.08), "Bernstein": (1.0, 0.6, 0.1),
           "Tuerkis": (0.1, 0.9, 0.8), "Glut": (1.0, 0.35, 0.05), "Gift": (0.45, 0.9, 0.1)}
library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(message):
    unreal.log_warning("[Gallert] " + message)


class Graph:
    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, cls, column, **props):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        e = library.create_material_expression(self.material, cls, -300 * column, 140 * row)
        for key, value in props.items():
            e.set_editor_property(key, value)
        return e

    def link(self, a, b, inp=""):
        library.connect_material_expressions(a, "", b, inp)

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

    def vec(self, v, column):
        return self.node(unreal.MaterialExpressionConstant3Vector, column, constant=unreal.LinearColor(v[0], v[1], v[2], 1.0))

    def sat(self, a, column):
        e = self.node(unreal.MaterialExpressionSaturate, column)
        self.link(a, e)
        return e

    def noise(self, position, scale, levels, column, turbulence=False):
        e = self.node(unreal.MaterialExpressionNoise, column, scale=scale, levels=levels, turbulence=turbulence, output_min=0.0, output_max=1.0,
                      quality=1, noise_function=unreal.NoiseFunction.NOISEFUNCTION_GRADIENT_ALU)
        if not library.connect_material_expressions(position, "", e, "Position"):
            # some engine versions name the pin differently: try the first input, else the noise reads the world position itself
            if not library.connect_material_expressions(position, "", e, ""):
                log("noise position not linked")
        return e


def build_material():
    path = FOLDER + "/M_Gallert"
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_Gallert", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SUBSURFACE)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("two_sided", False)
    g = Graph(material)
    colour = g.node(unreal.MaterialExpressionVectorParameter, 10, parameter_name="Farbe", default_value=unreal.LinearColor(0.35, 1.0, 0.2, 1.0))
    glow = g.node(unreal.MaterialExpressionScalarParameter, 10, parameter_name="Leuchten", default_value=1.5)
    time = g.node(unreal.MaterialExpressionTime, 10)
    world = g.node(unreal.MaterialExpressionWorldPosition, 10)

    # Veins that wander down inside, turbulent; thin bright lines where the noise crosses its middle
    down = g.add(9, world, g.mul(9, time, g.vec((3.0, -2.0, 14.0), 10)))
    veins_raw = g.noise(down, 0.045, 4, 8, turbulence=True)
    abs_node = g.node(unreal.MaterialExpressionAbs, 7)
    g.link(g.sub(8, veins_raw, g.const(0.45, 9)), abs_node)
    vein_line = g.sat(g.mul(6, g.sub(7, g.const(0.08, 8), abs_node), g.const(14.0, 8)), 5)

    # Bubbles: small, rising, bright when they pass
    up = g.add(9, world, g.mul(9, time, g.vec((0.0, 1.0, -8.0), 10)))
    bubble_raw = g.noise(up, 0.35, 2, 8)
    bubbles = g.sat(g.mul(6, g.sub(7, bubble_raw, g.const(0.72, 8)), g.const(8.0, 8)), 5)

    # Slow big clouds of darker and lighter jelly
    clouds = g.noise(g.add(9, world, g.mul(9, time, g.vec((1.0, 1.5, 4.0), 10))), 0.012, 2, 8)

    fresnel = g.node(unreal.MaterialExpressionFresnel, 6, exponent=2.5)

    # Colour: a dark heart of its strain, lighter in the clouds; it is not see-through
    base = g.mul(4, colour, g.add(5, g.const(0.04, 6), g.mul(6, clouds, g.const(0.14, 7))))
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.mul(4, colour, g.const(0.3, 5)), "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    library.connect_material_property(g.const(0.85, 4), "", unreal.MaterialProperty.MP_OPACITY)
    library.connect_material_property(g.const(0.05, 4), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(g.const(0.9, 4), "", unreal.MaterialProperty.MP_SPECULAR)
    light = g.add(4, g.add(5, g.mul(6, vein_line, g.const(1.0, 7)), g.mul(6, bubbles, g.const(1.6, 7))),
                  g.add(5, g.mul(6, fresnel, g.const(0.12, 7)), g.mul(6, clouds, g.const(0.02, 7))))
    library.connect_material_property(g.mul(2, g.mul(3, colour, light), glow), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # It breathes and wobbles: a slow swell along the normal, travelling down the icicle
    normal = g.node(unreal.MaterialExpressionVertexNormalWS, 5)
    mask = g.node(unreal.MaterialExpressionComponentMask, 7, r=False, g=False, b=True, a=False)
    g.link(world, mask)
    wave2 = g.node(unreal.MaterialExpressionSine, 4)
    g.link(g.add(5, g.mul(6, time, g.const(0.35, 7)), g.mul(6, mask, g.const(0.004, 7))), wave2)
    library.connect_material_property(g.mul(2, normal, g.mul(3, wave2, g.const(1.2, 4))), "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def instances(material):
    made = {}
    for name, rgb in COLOURS.items():
        path = "{}/MI_Gallert_{}".format(FOLDER, name)
        mi = unreal.load_asset(path) if assets.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_Gallert_" + name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(mi, material)
        library.set_material_instance_vector_parameter_value(mi, "Farbe", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        # the cave light is strong (exposure +1.9): bright strains glow less
        library.set_material_instance_scalar_parameter_value(mi, "Leuchten", 0.2 if name in ("Glut", "Gift") else 0.3)
        assets.save_loaded_asset(mi, False)
        made[name] = mi
    return made


def apply(made):
    if not levels.load_level(LEVEL):
        log("could not open " + LEVEL)
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("could not load all actors: {}".format(error))
    count = 0
    for actor in actors.get_all_level_actors():
        label = actor.get_actor_label()
        if not label.startswith("Schleimzapfen ") or not isinstance(actor, unreal.StaticMeshActor):
            continue
        name = label.split(" ")[1]
        mi = made.get(name)
        if mi is None:
            continue
        actor.static_mesh_component.set_material_by_name("Schleim", mi)
        count += 1
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("{} Schleimzapfen are jelly now".format(count))


assets.make_directory(FOLDER)
apply(instances(build_material()))
