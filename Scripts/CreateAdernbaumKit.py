# The pictures of the Adernbaum page of the Floromant (Boris 2026-12-13) and the black fire of its fire limb:
#   /Game/Vael/UI/Adernbaum/T_Ast_*                          from Scripts/Data/HUD/Adernbaum; T_Ast_Feuer is drawn by
#                                                           Vael_Quellen/Skilltree/Werkzeug/spiel_ast.html, the plants by pflanzenbilder.py
#   /Game/Vael/Effects/Nebel/M_Vael_Drachenfeuerkarte        its fire: as M_Vael_Feuerkarte, orange rims, close to the camera too
#   /Game/Vael/Effects/Nebel/M_Vael_Schwarzfeuerkarte        the cards of M_Vael_Feuerkarte as a dark flame with a violet edge
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateAdernbaumKit.py" -AllowCommandletRendering

import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "Data", "HUD", "Adernbaum")
UI = "/Game/Vael/UI/Adernbaum"

for file in sorted(os.listdir(SOURCE)):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE, file))
    task.set_editor_property("destination_path", UI)
    task.set_editor_property("destination_name", file[:-4])
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(UI + "/" + file[:-4])
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    unreal.log_warning("[Adernbaum] " + file)

# The tools of the card materials, without building them
with open(os.path.join(HERE, "CreateMistSandKit.py"), encoding="utf-8") as kit:
    exec(compile(kit.read().split("\nbuild_air_cards()\n")[0], "CreateMistSandKit.py", "exec"))


def build_fire(name, black):
    # always anew: the version of the mist kit says nothing about these two
    if assets.does_asset_exist(FOLDER + "/" + name):
        assets.remove_metadata_tag(unreal.load_asset(FOLDER + "/" + name), "VaelKit")
    material = fresh_material(name)
    if material is None:
        return
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE if black else unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    try_set(material, "used_with_instanced_static_meshes", True)
    g = Graph(material)

    def custom(index):
        return g.node(unreal.MaterialExpressionPerInstanceCustomData, 7, data_index=index, const_default_value=[0.0, 1.0, 1.0][index])

    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 7)
    time = g.node(unreal.MaterialExpressionTime, 7)
    frame = g.op(unreal.MaterialExpressionFmod, 5, g.op(unreal.MaterialExpressionFloor, 5, g.add(5, g.mul(5, time, g.scalar("Tempo", 18.0)), custom(0)), a_input=""), g.const(16.0))
    column = g.op(unreal.MaterialExpressionFmod, 4, frame, g.const(4.0))
    row = g.op(unreal.MaterialExpressionFloor, 4, g.mul(4, frame, g.const(0.25)), a_input="")
    fire = g.node(unreal.MaterialExpressionTextureSample, 2, texture=unreal.load_asset(FIRE_ATLAS))
    g.link(g.mul(3, g.add(3, uv, g.append(3, column, row)), g.const(0.25)), fire, "UVs")
    # red carries the body of the flame, green only its hot heart
    body = g.node(unreal.MaterialExpressionComponentMask, 2, r=True, g=False, b=False, a=False)
    g.link(fire, body, "", "RGB")
    heart = g.node(unreal.MaterialExpressionComponentMask, 2, r=False, g=True, b=False, a=False)
    g.link(fire, heart, "", "RGB")
    centre = g.node(unreal.MaterialExpressionConstant2Vector, 3, r=0.5, g=0.5)
    round_mask = g.saturate(1, g.mul(1, g.sub(1, g.const(0.5), g.op(unreal.MaterialExpressionDistance, 2, uv, centre)), g.const(2.5)))
    near = g.saturate(1, g.mul(1, g.sub(1, g.node(unreal.MaterialExpressionPixelDepth, 2), g.const(60.0)), g.const(1.0 / 140.0)))
    amount = g.mul(1, g.mul(1, custom(1), round_mask), near)
    if not black:
        # the thin rims of the flipbook are pure red: dimmer there, and a little green from the red makes them orange
        colour = g.node(unreal.MaterialExpressionComponentMask, 2, r=True, g=True, b=True, a=False)
        g.link(fire, colour, "", "RGB")
        warm = g.add(1, colour, g.mul(1, body, g.color("Saum", unreal.LinearColor(0.0, 0.17, 0.015, 1.0))))
        shown = g.mul(1, g.mul(1, warm, g.saturate(1, g.mul(1, body, g.const(1.15)))), g.color("Farbe", unreal.LinearColor(1.0, 0.62, 0.3, 1.0)))
        library.connect_material_property(g.mul(0, g.mul(0, shown, g.scalar("Leuchten", 1.7)), g.mul(1, amount, custom(2))), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        finish(material, name)
        return
    solid = g.saturate(1, g.mul(1, g.mul(1, body, amount), g.scalar("Dichte", 2.0)))
    # the edge, where the body is and the heart is not, glows violet; the heart itself stays nearly black
    rim = g.saturate(1, g.sub(1, body, g.mul(1, heart, g.const(3.0))))
    square = g.mul(1, rim, rim)
    edge = g.mul(1, g.mul(1, square, square), rim)
    glow = g.mul(1, g.mul(1, edge, g.color("Farbe", unreal.LinearColor(0.2, 0.035, 0.55, 1.0))), g.mul(1, g.scalar("Leuchten", 0.22), custom(2)))
    library.connect_material_property(g.mul(0, g.add(0, glow, g.const(0.004)), solid), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.connect_material_property(solid, "", unreal.MaterialProperty.MP_OPACITY)
    finish(material, name)


build_fire("M_Vael_Drachenfeuerkarte", False)
build_fire("M_Vael_Schwarzfeuerkarte", True)
unreal.log_warning("[Adernbaum] DONE")
