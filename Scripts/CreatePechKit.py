# The pitch of the Pechdrache (Boris 2026-12-19): a liquid, flexible material made of the look of the Harzkolben's cob. The
# texture is the cob with its orange resin cut out of the Harzkolben's Tripo atlas (Vael_Quellen/Pech/T_Pech_Harz.png, mirrored
# so it tiles). M_Vael_Pech flows slowly along V (Fluss), is warped by itself so it never looks stiff, glossy like tar; its
# orange resin glows (Glut, Glutfarbe) and its surface wobbles (Wackeln, cm) so a lump or a runnel stays soft.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreatePechKit.py"

import os
import unreal

FOLDER = "/Game/Vael/Effects/Pech"
SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Vael_Quellen", "Pech", "T_Pech_Harz.png")

library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
notes = []


def log(message):
    unreal.log_warning("[CreatePechKit] " + message)


class Graph:
    def __init__(self, material):
        self.material = material
        self.rows = {}

    def node(self, expression_class, column, **properties):
        row = self.rows.get(column, 0)
        self.rows[column] = row + 1
        expression = library.create_material_expression(self.material, expression_class, -300 * column, 140 * row)
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def link(self, source, target, target_input="", source_output=""):
        if not library.connect_material_expressions(source, source_output, target, target_input):
            notes.append("link failed: {} -> {}.{}".format(source.get_name(), target.get_name(), target_input))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def vector(self, name, rgb, column):
        parameter = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name,
                              default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(parameter, column - 1)

    def op(self, expression_class, column, a, b):
        expression = self.node(expression_class, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression

    def one(self, expression_class, column, a, output=""):
        expression = self.node(expression_class, column)
        self.link(a, expression, "", output)
        return expression

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(self, column, a, b):
        return self.op(unreal.MaterialExpressionSubtract, column, a, b)

    def mask(self, source, column, r=True, g=True, b=True, a=False, output=""):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=a)
        self.link(source, expression, "", output)
        return expression

    def saturate(self, source, column):
        return self.one(unreal.MaterialExpressionSaturate, column, source)

    def append(self, a, b, column):
        expression = self.node(unreal.MaterialExpressionAppendVector, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression


def import_texture():
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", SOURCE)
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", "T_Pech_Harz")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    texture = unreal.load_asset(FOLDER + "/T_Pech_Harz")
    if texture is None:
        notes.append("import failed: T_Pech_Harz")
        return None
    assets.save_loaded_asset(texture, False)
    return texture


def build_material(texture):
    path = FOLDER + "/M_Vael_Pech"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Vael_Pech", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    g = Graph(material)

    # UV: tiled, flowing slowly along V, warped by a second, slower look at itself
    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 9)
    tiles = g.scalar("Kachel", 1.5, 9)
    time = g.node(unreal.MaterialExpressionTime, 9)
    flow = g.scalar("Fluss", 0.12, 9)
    tiled = g.mul(8, uv, tiles)
    drift = g.mul(8, time, flow)
    pan = g.append(g.const(0.0, 8), drift, 7)
    flowing = g.add(6, tiled, pan)
    warp_uv = g.add(6, g.mul(7, tiled, g.const(0.37, 8)), g.mul(7, pan, g.const(0.5, 8)))
    warp_sample = g.node(unreal.MaterialExpressionTextureSample, 5, texture=texture)
    g.link(warp_uv, warp_sample, "UVs")
    warp = g.mul(4, g.mask(warp_sample, 4, True, True, False), g.scalar("Verzerrung", 0.12, 5))
    final_uv = g.add(3, flowing, warp)
    sample = g.node(unreal.MaterialExpressionTextureSample, 2, texture=texture)
    g.link(final_uv, sample, "UVs")
    rgb = g.mask(sample, 2)

    # Colour: the cob darkened to tar
    base = g.mul(1, rgb, g.vector("Pechton", (0.45, 0.38, 0.32), 2))
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # The orange resin glows: where red is high above blue
    red = g.mask(sample, 2, True, False, False)
    blue = g.mask(sample, 2, False, False, True)
    orange = g.saturate(g.mul(2, g.sub(2, g.sub(3, red, blue), g.const(0.25, 3)), g.const(3.0, 3)), 1)
    pulse = g.add(2, g.const(0.8, 3), g.mul(3, g.const(0.2, 4), g.one(unreal.MaterialExpressionSine, 4, g.mul(5, time, g.const(0.5, 6)))))
    glow = g.mul(1, g.mul(1, orange, g.mul(2, g.scalar("Glut", 2.0, 3), pulse)), g.vector("Glutfarbe", (1.0, 0.38, 0.05), 2))
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    library.connect_material_property(g.scalar("Rauheit", 0.12, 1), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(g.const(0.8, 1), "", unreal.MaterialProperty.MP_SPECULAR)

    # Soft: the surface wobbles along its normal, waves running over it
    world = g.node(unreal.MaterialExpressionWorldPosition, 6)
    phase = g.op(unreal.MaterialExpressionDotProduct, 5, world, g.node(unreal.MaterialExpressionConstant3Vector, 6, constant=unreal.LinearColor(0.09, 0.13, 0.07, 1.0)))
    wave = g.one(unreal.MaterialExpressionSine, 3, g.add(4, phase, g.mul(4, time, g.scalar("WackelTempo", 3.0, 5))))
    normal = g.node(unreal.MaterialExpressionVertexNormalWS, 3)
    offset = g.mul(1, g.mul(2, normal, wave), g.scalar("Wackeln", 0.0, 2))
    library.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    material.set_editor_property("used_with_spline_meshes", True)
    material.set_editor_property("used_with_static_lighting", False)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    log("built " + path)


texture = import_texture()
if texture is not None:
    build_material(texture)
for note in notes:
    log("NOTE " + note)
log("done")
