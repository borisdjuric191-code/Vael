# Imports the maggot of the Eisenschlund (Tools/Maden/made_modell.py -> Vael_Quellen/Made/04_export/SM_Made.fbx) and builds
# its materials:
# - M_Made: pale cream, wet and glossy, darker grooves between the rings; it wriggles: a wave runs along the body from
#   the tail to the head (vertex colour R = place along the body), every maggot in its own rhythm (object place or, in a
#   heap, the random number of the instance).
# - M_Made_Kopf: the dark head with the mouth hooks.
# The game sticks maggots on players and the Madenwirt and lets heaps crawl (Source/Vael/Creatures/VaelMaden.*).
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildMaden.py" -unattended -nosplash

import unreal

FBX = "C:/Projekte/Vael_Quellen/Made/04_export/SM_Made.fbx"
FOLDER = "/Game/Vael/Kreaturen/Eisenschlund/Maden"
library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
notes = []


def log(message):
    unreal.log_warning("[BuildMaden] " + message)


class Graph:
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

    def link(self, a, b, inp=""):
        if not library.connect_material_expressions(a, "", b, inp):
            notes.append("link failed {} -> {}.{}".format(a.get_name(), b.get_name(), inp))

    def op(self, cls, column, a, b):
        e = self.node(cls, column)
        self.link(a, e, "A")
        self.link(b, e, "B")
        return e

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def colour(self, name, rgb, column):
        return self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name,
                         default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def mask(self, source, column, r=False, g=False, b=False):
        e = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=False)
        self.link(source, e)
        return e

    def one(self, cls, column, a):
        e = self.node(cls, column)
        self.link(a, e)
        return e


def fresh(name):
    path = "{}/{}".format(FOLDER, name)
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    # crawling heaps are instanced meshes
    material.set_editor_property("used_with_instanced_static_meshes", True)
    return material


def wriggle(g):
    """A wave along the body (vertex colour R) sideways in the model's own frame, scaled with the model"""
    # place along the body from its UV (U = 0 tail .. 1 head)
    along = g.mask(g.node(unreal.MaterialExpressionTextureCoordinate, 9), 8, r=True)
    time = g.node(unreal.MaterialExpressionTime, 9)
    place = g.node(unreal.MaterialExpressionObjectPositionWS, 9)
    seed = g.op(unreal.MaterialExpressionAdd, 7, g.op(unreal.MaterialExpressionMultiply, 8, g.mask(place, 8, r=True), g.const(0.07, 8)),
                g.op(unreal.MaterialExpressionMultiply, 8, g.node(unreal.MaterialExpressionPerInstanceRandom, 9), g.const(6.0, 8)))
    phase = g.op(unreal.MaterialExpressionAdd, 6, g.op(unreal.MaterialExpressionSubtract, 7, g.op(unreal.MaterialExpressionMultiply, 8, along, g.const(1.3, 8)),
                                                       g.op(unreal.MaterialExpressionMultiply, 8, time, g.scalar("Tempo", 1.1, 8))), seed)
    wave = g.op(unreal.MaterialExpressionMultiply, 4, g.one(unreal.MaterialExpressionSine, 5, phase), g.scalar("Schlaengeln", 1.2, 5))
    sideways = g.op(unreal.MaterialExpressionAppendVector, 3, g.op(unreal.MaterialExpressionAppendVector, 4, g.const(0.0, 5), wave), g.const(0.0, 4))
    world = g.node(unreal.MaterialExpressionTransform, 2, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.link(sideways, world)
    library.connect_material_property(world, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)


def body_material():
    material = fresh("M_Made")
    g = Graph(material)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 9)
    u = g.mask(uv, 8, r=True)
    # Grooves between the 9 rings: darker and a little rougher
    rings = g.one(unreal.MaterialExpressionSine, 6, g.op(unreal.MaterialExpressionMultiply, 7, u, g.const(9.0, 7)))
    groove = g.one(unreal.MaterialExpressionSaturate, 4, g.op(unreal.MaterialExpressionMultiply, 5, rings, rings))
    cream = g.colour("Farbe", (0.78, 0.66, 0.46), 5)
    dark = g.colour("Rillen", (0.42, 0.32, 0.2), 5)
    base = g.node(unreal.MaterialExpressionLinearInterpolate, 3)
    g.link(dark, base, "A")
    g.link(cream, base, "B")
    g.link(groove, base, "Alpha")
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = g.node(unreal.MaterialExpressionLinearInterpolate, 3)
    g.link(g.const(0.55, 4), rough, "A")
    g.link(g.scalar("Nass", 0.22, 4), rough, "B")
    g.link(groove, rough, "Alpha")
    library.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(g.scalar("Glanz", 0.6, 3), "", unreal.MaterialProperty.MP_SPECULAR)
    wriggle(g)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def head_material():
    material = fresh("M_Made_Kopf")
    g = Graph(material)
    library.connect_material_property(g.colour("Farbe", (0.08, 0.05, 0.035), 3), "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.const(0.3, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    wriggle(g)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def import_mesh(fbx=FBX, name="SM_Made"):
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
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return unreal.load_asset(FOLDER + "/" + name)


# ---- The engulfing mass (night goal 02.12.2026, after the reference picture: a dark writhing worm mass covers a body
# completely, flows like a liquid, red glowing tips and eyes)

def mass_material():
    """M_Madenmasse: one strand of the mass. Dark wine-black and wet, the tips glow red (vertex colour G); it writhes in
    two directions and slides back and forth along itself, every strand in its own rhythm"""
    material = fresh("M_Madenmasse")
    material.set_editor_property("used_with_skeletal_mesh", True)
    g = Graph(material)
    # place along the strand from its UV (U = 0 tail .. 1 head); the tips are the last 12 % at both ends
    strand_uv = g.node(unreal.MaterialExpressionTextureCoordinate, 11)
    along = g.mask(strand_uv, 10, r=True)
    tip = g.one(unreal.MaterialExpressionSaturate, 8, g.op(unreal.MaterialExpressionSubtract, 9, g.const(1.0, 10), g.op(unreal.MaterialExpressionDivide, 9,
          g.op(unreal.MaterialExpressionMin, 10, along, g.op(unreal.MaterialExpressionSubtract, 10, g.const(1.0, 11), along)), g.const(0.12, 10))))
    time = g.node(unreal.MaterialExpressionTime, 10)
    rnd = g.op(unreal.MaterialExpressionMultiply, 9, g.node(unreal.MaterialExpressionPerInstanceRandom, 10), g.const(7.0, 10))
    place = g.node(unreal.MaterialExpressionObjectPositionWS, 10)
    seed = g.op(unreal.MaterialExpressionAdd, 8, rnd, g.op(unreal.MaterialExpressionMultiply, 9, g.mask(place, 9, r=True), g.const(0.031, 9)))
    # colour: almost black wine, a little lighter on the ridges of its rings, deep red at the tips
    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 10)
    rings = g.one(unreal.MaterialExpressionSine, 7, g.op(unreal.MaterialExpressionMultiply, 8, g.mask(uv, 9, r=True), g.const(17.0, 9)))
    ridge = g.one(unreal.MaterialExpressionSaturate, 6, rings)
    dark = g.colour("Farbe", (0.012, 0.0035, 0.005), 7)
    light = g.colour("Grat", (0.05, 0.011, 0.013), 7)
    base = g.node(unreal.MaterialExpressionLinearInterpolate, 5)
    g.link(dark, base, "A")
    g.link(light, base, "B")
    g.link(ridge, base, "Alpha")
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.scalar("Nass", 0.45, 4), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(g.const(0.3, 4), "", unreal.MaterialProperty.MP_SPECULAR)
    flicker = g.op(unreal.MaterialExpressionAdd, 5, g.const(0.6, 6), g.op(unreal.MaterialExpressionMultiply, 6, g.one(unreal.MaterialExpressionSine, 7,
                   g.op(unreal.MaterialExpressionAdd, 8, g.op(unreal.MaterialExpressionMultiply, 9, time, g.const(0.7, 9)), seed)), g.const(0.4, 7)))
    # only about every fifth strand has a smouldering tip (the mass stays dark, the red shows here and there)
    chosen = g.one(unreal.MaterialExpressionSaturate, 6, g.op(unreal.MaterialExpressionMultiply, 7, g.op(unreal.MaterialExpressionSubtract, 8,
             g.node(unreal.MaterialExpressionPerInstanceRandom, 9), g.scalar("Anteil", 0.8, 9)), g.const(40.0, 8)))
    glow = g.op(unreal.MaterialExpressionMultiply, 3, g.op(unreal.MaterialExpressionMultiply, 4, g.colour("Glutfarbe", (1.0, 0.04, 0.02), 5),
                g.op(unreal.MaterialExpressionMultiply, 5, g.op(unreal.MaterialExpressionMultiply, 6, tip, tip), chosen)),
                g.op(unreal.MaterialExpressionMultiply, 4, flicker, g.scalar("Glut", 0.9, 5)))
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # writhing: a wave sideways (Y) and up (Z) along the strand, plus a slow slide along it (X): the mass flows
    phase = g.op(unreal.MaterialExpressionAdd, 7, g.op(unreal.MaterialExpressionSubtract, 8, g.op(unreal.MaterialExpressionMultiply, 9, along, g.const(1.6, 9)),
                 g.op(unreal.MaterialExpressionMultiply, 9, time, g.scalar("Tempo", 0.8, 9))), seed)
    side = g.op(unreal.MaterialExpressionMultiply, 5, g.one(unreal.MaterialExpressionSine, 6, phase), g.scalar("Winden", 1.6, 6))
    up = g.op(unreal.MaterialExpressionMultiply, 5, g.one(unreal.MaterialExpressionCosine, 6, g.op(unreal.MaterialExpressionMultiply, 7, phase, g.const(1.3, 7))),
              g.op(unreal.MaterialExpressionMultiply, 6, g.scalar("Winden", 1.6, 7), g.const(0.6, 7)))
    slide = g.op(unreal.MaterialExpressionMultiply, 5, g.one(unreal.MaterialExpressionSine, 6, g.op(unreal.MaterialExpressionAdd, 7,
                 g.op(unreal.MaterialExpressionMultiply, 8, time, g.const(0.23, 8)), seed)), g.scalar("Gleiten", 4.0, 6))
    offset = g.op(unreal.MaterialExpressionAppendVector, 3, g.op(unreal.MaterialExpressionAppendVector, 4, slide, side), up)
    world = g.node(unreal.MaterialExpressionTransform, 2, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    g.link(offset, world)
    library.connect_material_property(world, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def hull_material():
    """M_Madenhuelle: overlay over the whole body of an engulfed creature. A thick crust of worms that crawl over it in
    bands (masked between them), standing off the skin, red glints in the furrows; Sichtbar (0-1) grows it and washes it off"""
    material = fresh("M_Madenhuelle")
    material.set_editor_property("used_with_skeletal_mesh", True)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g = Graph(material)
    time = g.node(unreal.MaterialExpressionTime, 12)
    world = g.node(unreal.MaterialExpressionWorldPosition, 12)
    actor = g.node(unreal.MaterialExpressionActorPositionWS, 12)
    rel = g.op(unreal.MaterialExpressionSubtract, 11, world, actor)
    drift = g.op(unreal.MaterialExpressionAppendVector, 10, g.op(unreal.MaterialExpressionAppendVector, 11, g.const(0.0, 12),
                 g.op(unreal.MaterialExpressionMultiply, 12, time, g.scalar("Kriechen", 5.0, 12))), g.op(unreal.MaterialExpressionMultiply, 11, time, g.const(-3.0, 12)))
    flowing = g.op(unreal.MaterialExpressionAdd, 9, rel, drift)
    warp = g.node(unreal.MaterialExpressionNoise, 8, scale=0.035, levels=2, output_min=-1.0, output_max=1.0, quality=1)
    coord = g.op(unreal.MaterialExpressionAdd, 7, g.op(unreal.MaterialExpressionMultiply, 8, g.op(unreal.MaterialExpressionAdd, 9,
                 g.mask(flowing, 9, r=True), g.mask(flowing, 9, b=True)), g.const(0.55, 9)), g.op(unreal.MaterialExpressionMultiply, 8, warp, g.const(9.0, 9)))
    worms = g.one(unreal.MaterialExpressionSine, 6, coord)
    worms01 = g.op(unreal.MaterialExpressionAdd, 5, g.op(unreal.MaterialExpressionMultiply, 6, worms, g.const(0.5, 6)), g.const(0.5, 6))
    breakup = g.node(unreal.MaterialExpressionNoise, 6, scale=0.09, levels=2, output_min=0.0, output_max=1.0, quality=1)
    shown = g.scalar("Sichtbar", 1.0, 5)
    mask = g.op(unreal.MaterialExpressionSubtract, 3, g.op(unreal.MaterialExpressionAdd, 4, worms01, g.op(unreal.MaterialExpressionMultiply, 5, breakup, g.const(0.45, 5))),
                g.op(unreal.MaterialExpressionSubtract, 4, g.const(1.25, 5), shown))
    library.connect_material_property(mask, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    dark = g.colour("Farbe", (0.01, 0.003, 0.004), 5)
    light = g.colour("Grat", (0.045, 0.01, 0.012), 5)
    base = g.node(unreal.MaterialExpressionLinearInterpolate, 3)
    g.link(dark, base, "A")
    g.link(light, base, "B")
    g.link(worms01, base, "Alpha")
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.const(0.2, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    furrow = g.one(unreal.MaterialExpressionSaturate, 4, g.op(unreal.MaterialExpressionSubtract, 5, g.const(0.35, 6), worms01))
    library.connect_material_property(g.op(unreal.MaterialExpressionMultiply, 2, g.colour("Glutfarbe", (0.9, 0.03, 0.02), 3),
                                           g.op(unreal.MaterialExpressionMultiply, 3, furrow, g.scalar("Glut", 0.25, 4))), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    normal = g.node(unreal.MaterialExpressionVertexNormalWS, 4)
    lift = g.op(unreal.MaterialExpressionMultiply, 2, normal, g.op(unreal.MaterialExpressionMultiply, 3, g.op(unreal.MaterialExpressionAdd, 4,
                g.op(unreal.MaterialExpressionMultiply, 5, worms01, g.const(1.5, 5)), g.const(1.0, 5)), g.scalar("Dicke", 2.2, 4)))
    library.connect_material_property(lift, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material



def main():
    assets.make_directory(FOLDER)
    mesh = import_mesh()
    if mesh is None:
        log("SM_Made not imported")
        return
    body, head = body_material(), head_material()
    slots = list(mesh.get_editor_property("static_materials"))
    for slot in slots:
        name = str(slot.get_editor_property("material_slot_name"))
        slot.set_editor_property("material_interface", head if "Kopf" in name else body)
    mesh.set_editor_property("static_materials", slots)
    assets.save_loaded_asset(mesh, False)
    log("SM_Made with {} slots: {}".format(len(slots), [str(s.get_editor_property("material_slot_name")) for s in slots]))
    strand = import_mesh("C:/Projekte/Vael_Quellen/Made/04_export/SM_Madenstrang.fbx", "SM_Madenstrang")
    mass = mass_material()
    hull_material()
    if strand is not None:
        slots = list(strand.get_editor_property("static_materials"))
        for slot in slots:
            slot.set_editor_property("material_interface", mass)
        strand.set_editor_property("static_materials", slots)
        assets.save_loaded_asset(strand, False)
        log("SM_Madenstrang with M_Madenmasse")
    # the severed ant head of the maggot nest wears the ant's own material (same UVs)
    head = import_mesh("C:/Projekte/Vael_Quellen/Ameisenkopf/04_export/SM_Ameisenkopf.fbx", "SM_Ameisenkopf")
    ant = unreal.load_asset("/Game/Vael/Kreaturen/Eisenschlund/Schuerfameise/MI_Schuerfameise")
    if head is not None and ant is not None:
        slots = list(head.get_editor_property("static_materials"))
        for slot in slots:
            slot.set_editor_property("material_interface", ant)
        head.set_editor_property("static_materials", slots)
        assets.save_loaded_asset(head, False)
        log("SM_Ameisenkopf with MI_Schuerfameise")
    for note in notes:
        log("NOTE " + note)


main()
