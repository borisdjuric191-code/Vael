# The Glutrinde of the Floromant (defence of the fire limb, Boris 2026-12-13): imports the two sealed bark armours of
# Tools/Glutrinde/glutrinde_bauen.py onto the skeleton of the humans and builds their two materials.
#   M_Glutrinde        the plates of scanned bark, charred at their rims, embers where they grow
#   M_Glutrinde_Glut   the charred layer below with embers wandering through it, and the two slits of the eyes
# Parameters of both: Halt (1 whole .. 0 gone: what carries a higher vertex colour R is broken off), Wuchs (0..1 grows from the
# hands and feet to the face, vertex colour A), Hitze (glow), Treffer (a blow flares it up), Glutfarbe
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateGlutrinde.py" -AllowCommandletRendering

import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
exec(compile(open(os.path.join(HERE, "CreateWurzelholzKit.py"), encoding="utf-8").read().split("def import_mesh(name)")[0], "kit", "exec"))

FOLDER = "/Game/Vael/Characters/Floromant/Glutrinde"
SOURCES = "C:/Projekte/Vael_Quellen/Glutrinde"
SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
BARKS = ["Pine_Bark_Piece_wjtsdevs", "Pine_Bark_Piece_wjtuebms"]
FIRE = "/Game/Vael/Effects/Feuer/"
E = unreal


def log(message):
    unreal.log_warning("[CreateGlutrinde] " + message)


def copy(source, name):
    path = FOLDER + "/" + name
    if not assets.does_asset_exist(path):
        assets.duplicate_asset(source, path)
        assets.save_asset(path)
    return unreal.load_asset(path)


def sampler(texture, kind):
    """The sampler type that fits the texture, which may be a virtual one"""
    virtual = texture.get_editor_property("virtual_texture_streaming")
    names = {"color": "COLOR", "normal": "NORMAL", "masks": "MASKS", "linear": "LINEAR_COLOR"}
    return getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + ("VIRTUAL_" if virtual else "") + names[kind])


def sample(g, name, texture, column, uv=None):
    compression = str(texture.get_editor_property("compression_settings"))
    kind = "normal" if "NORMALMAP" in compression else "masks" if "MASKS" in compression else "color" if texture.get_editor_property("srgb") else "linear"
    node = g.node(E.MaterialExpressionTextureSampleParameter2D, column, parameter_name=name, texture=texture, sampler_type=sampler(texture, kind))
    if uv is not None:
        g.link(uv, node, "UVs")
    return node


def start(name):
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("opacity_mask_clip_value", 0.5)
    material.set_editor_property("used_with_skeletal_mesh", True)
    return material, Graph(material)


def common(g, material):
    """Vertex colour, what is still there, and the glowing front while it grows"""
    vertex = g.node(E.MaterialExpressionVertexColor, 14)
    hold, grow = g.scalar("Halt", 1.0, 14), g.scalar("Wuchs", 1.0, 14)
    r = g.mask(vertex, 13, r=True, g=False, b=False)
    a = g.mask(vertex, 13, r=False, g=False, b=False, a=True, output="A")
    there = g.saturate(g.mul(11, g.add(12, g.sub(12, hold, r), g.const(0.003, 13)), g.const(400.0, 12)), 10)
    ahead = g.sub(12, g.mul(12, grow, g.const(1.02, 13)), a)
    grown = g.saturate(g.mul(11, ahead, g.const(300.0, 12)), 10)
    library.connect_material_property(g.mul(2, there, grown), "", unreal.MaterialProperty.MP_OPACITY_MASK)
    front = g.saturate(g.sub(10, g.const(1.0, 11), g.mul(11, ahead, g.const(9.0, 12))), 9)
    growing = g.saturate(g.mul(10, g.sub(11, g.const(1.0, 12), grow), g.const(8.0, 11)), 9)
    return vertex, g.mul(8, front, growing)


def plates(letter, colour, normal):
    material, g = start("M_Glutrinde_" + letter)
    vertex, front = common(g, material)
    bark = sample(g, "Rinde", colour, 10)
    rim = g.mask(vertex, 9, r=False, g=True, b=False)
    base = g.mul(8, g.mask(bark, 9), g.vector("Rindenton", (0.8, 0.66, 0.56), 10))
    library.connect_material_property(g.lerp(base, g.vector("Kohle", (0.012, 0.009, 0.008), 8), g.mul(7, rim, g.const(0.92, 8)), 4), "", unreal.MaterialProperty.MP_BASE_COLOR)
    bump = sample(g, "Relief", normal, 6)
    library.connect_material_property(bump, "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(g.const(0.88, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(g.const(0.25, 3), "", unreal.MaterialProperty.MP_SPECULAR)
    # a faint ember at the outermost rim, everything glows while it grows and when a blow lands
    ember = g.node(E.MaterialExpressionPower, 7)
    g.link(rim, ember, "Base")
    g.link(g.const(6.0, 8), ember, "Exp")
    noise = sample(g, "Rauschen", unreal.load_asset(FIRE + "T_Feuer_Rauschen"), 8, g.mul(9, g.node(E.MaterialExpressionTextureCoordinate, 10), g.const(1.7, 10)))
    glow = g.add(5, g.mul(6, g.mul(7, ember, g.mask(noise, 7, r=True, g=False, b=False)), g.add(6, g.mul(7, g.scalar("Hitze", 1.0, 8), g.const(0.35, 8)), g.mul(7, g.scalar("Treffer", 0.0, 8), g.const(3.0, 8)))),
                 g.mul(6, g.mul(7, front, g.const(2.2, 8)), g.mask(noise, 7, r=True, g=False, b=False)))
    library.connect_material_property(g.mul(3, glow, g.vector("Glutfarbe", (1.0, 0.2, 0.02), 5)), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def broken(letter, colour, normal):
    """The bark of a piece that lies on the ground or flies: no growing, embers in its furrows"""
    name = "M_Glutrinde_Stueck_" + letter
    if assets.does_asset_exist(FOLDER + "/" + name):
        assets.delete_asset(FOLDER + "/" + name)
    material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("used_with_instanced_static_meshes", True)
    g = Graph(material)
    bark = g.mask(sample(g, "Rinde", colour, 8), 7)
    library.connect_material_property(g.mul(4, bark, g.vector("Rindenton", (0.45, 0.36, 0.3), 6)), "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(sample(g, "Relief", normal, 5), "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(g.const(0.9, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    noise = g.mask(sample(g, "Rauschen", unreal.load_asset(FIRE + "T_Feuer_Rauschen"), 7, g.mul(8, g.node(E.MaterialExpressionTextureCoordinate, 9), g.const(1.4, 9))), 6, r=True, g=False, b=False)
    heat = g.saturate(g.mul(5, g.sub(6, noise, g.const(0.5, 7)), g.const(4.0, 6)), 4)
    library.connect_material_property(g.mul(2, heat, g.mul(3, g.vector("Glutfarbe", (1.0, 0.2, 0.02), 5), g.scalar("Leuchten", 3.0, 4))), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def embers():
    material, g = start("M_Glutrinde_Glut")
    vertex, front = common(g, material)
    library.connect_material_property(g.vector("Kohle", (0.012, 0.008, 0.006), 3), "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.const(0.95, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    uv = g.node(E.MaterialExpressionTextureCoordinate, 13)
    noise_texture = unreal.load_asset(FIRE + "T_Feuer_Rauschen")

    def moving(scale, x, y):
        pan = g.node(E.MaterialExpressionPanner, 11, speed_x=x, speed_y=y)
        g.link(g.mul(12, uv, g.const(scale, 13)), pan, "Coordinate")
        return g.mask(sample(g, "Rauschen", noise_texture, 10, pan), 9, r=True, g=False, b=False)

    both = g.mul(8, moving(2.9, 0.016, 0.03), moving(6.3, -0.03, 0.017))
    heat = g.saturate(g.mul(7, g.sub(8, both, g.scalar("Glutschwelle", 0.17, 9)), g.const(3.4, 8)), 6)
    hot = g.lerp(g.vector("Glutrand", (0.35, 0.012, 0.0), 7), g.vector("Glutfarbe", (1.0, 0.2, 0.02), 7), heat, 5)
    face = g.sub(7, g.const(1.0, 8), g.mul(8, g.mask(vertex, 9, r=False, g=True, b=False), g.const(0.85, 9)))
    strength = g.mul(5, g.mul(6, heat, face), g.mul(6, g.add(7, g.scalar("Hitze", 1.0, 8), g.mul(8, g.scalar("Treffer", 0.0, 9), g.const(0.9, 9))), g.scalar("Leuchten", 1.9, 8)))
    glow = g.mul(4, hot, g.add(4, strength, g.mul(5, g.mul(6, front, g.const(5.0, 7)), g.mul(6, heat, heat))))
    slit = g.mask(vertex, 8, r=False, g=False, b=True)
    sharp = g.node(E.MaterialExpressionPower, 7)
    g.link(slit, sharp, "Base")
    g.link(g.const(1.6, 8), sharp, "Exp")
    eyes = g.mul(5, g.mul(6, sharp, g.scalar("Augenglut", 26.0, 7)), g.vector("Augenfarbe", (1.0, 0.27, 0.03), 7))
    library.connect_material_property(g.add(2, glow, eyes), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def armour(who, materials):
    name = "SK_Glutrinde_" + who
    ui = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", True), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH),
                       ("skeleton", unreal.load_asset(SKELETON)), ("import_materials", False), ("import_textures", False), ("import_animations", False), ("create_physics_asset", False)):
        ui.set_editor_property(key, value)
    ui.skeletal_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    task = unreal.AssetImportTask()
    for key, value in (("filename", SOURCES + "/" + name + ".fbx"), ("destination_path", FOLDER), ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", True), ("options", ui)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    mesh = unreal.load_asset(FOLDER + "/" + name)
    slots = list(mesh.get_editor_property("materials"))
    log("{}: slots {}, skeleton {}".format(name, [str(s.get_editor_property("material_slot_name")) for s in slots], mesh.get_editor_property("skeleton").get_name()))
    for i, slot in enumerate(slots):
        slot_name = str(slot.get_editor_property("material_slot_name"))
        slot.set_editor_property("material_interface", materials["Glut" if slot_name.startswith("Glut") else slot_name[-1]])
        slots[i] = slot
    mesh.modify()
    mesh.set_editor_property("materials", slots)
    assets.save_loaded_asset(mesh, False)
    box = mesh.get_bounds()
    log("{}: height {:.0f} cm".format(name, box.box_extent.z * 2))


def chunk(stem, letter, material):
    """One loose piece of the bark for what breaks off"""
    mesh = copy("/Game/NiagaraExamples/StaticMesh/S_" + stem, "SM_Glutrinde_Stueck_" + letter)
    mesh.set_material(0, material)
    assets.save_loaded_asset(mesh, False)


done = {"Glut": embers()}
for stem, letter in zip(BARKS, "AB"):
    colour = copy("/Game/NiagaraExamples/StaticMesh/" + stem + "/T_" + stem + "_2K_D", "T_Glutrinde_" + letter + "_D")
    normal = copy("/Game/NiagaraExamples/StaticMesh/" + stem + "/T_" + stem + "_2K_N", "T_Glutrinde_" + letter + "_N")
    for texture in (colour, normal):
        if texture.get_editor_property("max_texture_size") != 1024:
            texture.set_editor_property("max_texture_size", 1024)
            assets.save_loaded_asset(texture, False)
    done[letter] = plates(letter, colour, normal)
    chunk(stem, letter, broken(letter, colour, normal))
for who in ("Frau", "Mann"):
    armour(who, done)
for note in notes:
    log("NOTE " + note)
log("DONE")
