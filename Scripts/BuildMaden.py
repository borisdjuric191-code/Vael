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
    vertex = g.node(unreal.MaterialExpressionVertexColor, 9)
    along = g.mask(vertex, 8, r=True)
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


def import_mesh():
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
    task.set_editor_property("filename", FBX)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", "SM_Made")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return unreal.load_asset(FOLDER + "/SM_Made")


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
    for note in notes:
        log("NOTE " + note)


main()
