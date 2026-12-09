# Beach ground for the coasts (Boris 09.12.2026: "Sturmzinnen eher Klippen, beim Maul steinige Strände, Aschenmark
# Aschenstrände wie die schwarzen Strände an Vulkanen"). Adds a beach layer on top of each landscape's ground material:
# the masks T_Strand_<Region> (Tools/Welt/strand_masken.py, texel = landscape vertex) say which beach, the material keeps it
# to the low, flat strip by the water (height and slope) and darkens the wet edge.
#   R black ash sand (Aschenmark)   G gravel (the Maul)   B mud flat with moss (Wurzelforst)   A grey shingle (Sturmzinnen coves)
# Existing textures plus one made here: T_Strand_Kiesel (Tools/Welt/kiesel_textur.py), rounded pebbles. The landscape grass
# of the material (LandscapeGrassOutput) is kept off ash, gravel and shingle beaches. Run after any rebuild of a ground
# material (it marks itself with the asset tag VaelStrand and does nothing twice; an older version needs the material as it
# was before the beach, e.g. from git):
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/StrandBoden.py
import json
import os

import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
VERSION = 1.3      # 1.2: own pebble texture (Tools/Welt/kiesel_textur.py), landscape grass kept off the beaches
                   # 1.3: pebbles in three sizes with a normal map and real relief (Nanite displacement)
PEBBLE_TILES = (240.0, 410.0)     # cm per tile of T_Strand_Kiesel, two scales against repetition
PEBBLE_RELIEF_CM = 6.0            # as RELIEF_CM in Tools/Welt/kiesel_textur.py
MASKS = "C:/Projekte/Vael/Saved/Gelaende/strand"
META = "C:/Projekte/Vael/Saved/Gelaende/Gelaende.json"
FOLDER = "/Game/Vael/Welt/Strand"
TEX = {
    "sand": "/Game/MS/Surfaces/Dry_Sandy_Mud_wdunfjf/T_Dry_Sandy_Mud_wdunfjf_D",
    "fels": "/Game/Vael/Welt/Bodendetail/Sturmzinnen/T_SZ_Fels_BaseColor",
    "fels_h": "/Game/Vael/Welt/Bodendetail/Sturmzinnen/T_SZ_Fels_Displacement",
}
MOSS_DIR = "/Game/Fab/Megascans/Surfaces/Nordic_Forest_Ground_Root_Moss_Coarse_xiekec0"
LANDSCAPES = {"Aschenmark": "Aschenmark Gelaende", "Wurzelforst": "Wurzelforst Gelaende", "Sturmzinnen": "Sturmzinnen Gelaende"}


def log(text):
    unreal.log_warning("[Strand] " + text)


def import_mask(region):
    path = FOLDER + "/T_Strand_" + region
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}/T_Strand_{}.png".format(MASKS, region))
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", "T_Strand_" + region)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(path)
    t.set_editor_property("srgb", False)
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_TERRAIN_WEIGHTMAP)
    assets.save_loaded_asset(t, False)
    return t


def pebble_texture(name="T_Strand_Kiesel", normal=False):
    path = FOLDER + "/" + name
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", MASKS + "/" + name + ".png")
    task.set_editor_property("destination_path", FOLDER)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(path)
    t.set_editor_property("srgb", not normal)
    t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if normal
                          else unreal.TextureCompressionSettings.TC_DEFAULT)
    assets.save_loaded_asset(t, False)
    return t


def moss_texture():
    for p in assets.list_assets(MOSS_DIR, recursive=True, include_folder=False):
        if p.split(".")[0].endswith(("_D", "_B")) or "BaseColor" in p:
            return unreal.load_asset(p.split(".")[0])
    return None


class G:
    def __init__(self, material):
        self.m = material
        self.x = -2600

    def node(self, cls, **props):
        e = lib.create_material_expression(self.m, cls, self.x, 0)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def link(self, a, b, pin="", out=""):
        lib.connect_material_expressions(a, out, b, pin)

    def const(self, v):
        return self.node(unreal.MaterialExpressionConstant, r=v)

    def color(self, c):
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(c[0], c[1], c[2], 1.0))

    def op(self, cls, a, b):
        e = self.node(cls)
        self.link(a, e, "A")
        self.link(b, e, "B")
        return e

    def mul(self, a, b):
        return self.op(unreal.MaterialExpressionMultiply, a, b)

    def add(self, a, b):
        return self.op(unreal.MaterialExpressionAdd, a, b)

    def sub(self, a, b):
        return self.op(unreal.MaterialExpressionSubtract, a, b)

    def div(self, a, b):
        return self.op(unreal.MaterialExpressionDivide, a, b)

    def sat(self, a):
        e = self.node(unreal.MaterialExpressionSaturate)
        self.link(a, e)
        return e

    def mask(self, e, r=False, g=False, b=False, a=False, out=""):
        m = self.node(unreal.MaterialExpressionComponentMask, r=r, g=g, b=b, a=a)
        self.link(e, m, "", out)
        return m

    def lerp(self, a, b, alpha):
        e = self.node(unreal.MaterialExpressionLinearInterpolate)
        self.link(a, e, "A")
        self.link(b, e, "B")
        self.link(alpha, e, "Alpha")
        return e

    def tex(self, texture, uv, kind=None):
        # the sampler type must fit the texture, or the whole material fails to compile
        T = unreal.MaterialSamplerType
        c = texture.get_editor_property("compression_settings")
        C = unreal.TextureCompressionSettings
        if c == C.TC_NORMALMAP:
            kind = T.SAMPLERTYPE_NORMAL
        elif c == C.TC_MASKS:
            kind = T.SAMPLERTYPE_MASKS
        elif c == C.TC_GRAYSCALE:
            kind = T.SAMPLERTYPE_GRAYSCALE if texture.get_editor_property("srgb") else T.SAMPLERTYPE_LINEAR_GRAYSCALE
        elif c == C.TC_ALPHA:
            kind = T.SAMPLERTYPE_ALPHA
        else:
            kind = T.SAMPLERTYPE_COLOR if texture.get_editor_property("srgb") else T.SAMPLERTYPE_LINEAR_COLOR
        e = self.node(unreal.MaterialExpressionTextureSample, texture=texture, sampler_type=kind,
                      sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        self.link(uv, e, "UVs")
        return e

    def node_abs(self, a):
        e = self.node(unreal.MaterialExpressionAbs)
        self.link(a, e)
        return e

    def gray(self, e):
        return self.mask(e, r=True)


def add_beach(material, region, info):
    # marked twice: the parameter (not every material lists unconnected parameters) and an asset tag
    tag = assets.get_metadata_tag(material, "VaelStrand")
    if tag or "StrandVersion" in [str(n) for n in lib.get_scalar_parameter_names(material)]:
        import_mask(region)        # only the mask anew (after kuesten_form.py and strand_masken.py ran again)
        if tag != str(VERSION):
            log("{}: Strand {} drin, nicht {}: erst das Material ohne Strand zurückholen (git)".format(material.get_name(), tag, VERSION))
        else:
            log("{}: schon drin, Maske neu eingelesen".format(material.get_name()))
        return False
    base_node = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_BASE_COLOR)
    base_out = lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_BASE_COLOR)
    rough_node = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_ROUGHNESS)
    rough_out = lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_ROUGHNESS)
    if base_node is None:
        log("{}: keine Grundfarbe, übersprungen".format(material.get_name()))
        return False
    log("{}: Grundfarbe aus {} [{}], Rauheit aus {} [{}]".format(material.get_name(), base_node.get_name(), base_out,
        rough_node.get_name() if rough_node else None, rough_out))
    g = G(material)
    g.node(unreal.MaterialExpressionScalarParameter, parameter_name="StrandVersion", default_value=VERSION)
    world = g.node(unreal.MaterialExpressionWorldPosition)
    sx, sy = info["size"]
    loc, scale = info["location"], info["scale"][0]
    # mask UV: u along world X, v along world Y, over the landscape
    u = g.div(g.sub(g.mask(world, r=True), g.const(loc[0])), g.const((sx - 1) * scale))
    v = g.div(g.sub(g.mask(world, g=True), g.const(loc[1])), g.const((sy - 1) * scale))
    uv = g.node(unreal.MaterialExpressionAppendVector)
    g.link(u, uv, "A")
    g.link(v, uv, "B")
    m = g.tex(import_mask(region), uv, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    plane = g.mask(world, r=True, g=True)
    height = g.div(g.mask(world, b=True), g.const(100.0))
    up = g.mask(g.node(unreal.MaterialExpressionVertexNormalWS), b=True)

    tex = {k: unreal.load_asset(p) for k, p in TEX.items()}
    sand = g.mask(g.tex(tex["sand"], g.div(plane, g.const(350.0))), r=True, g=True, b=True)
    sand_gray = g.gray(sand)
    pebbles = g.mask(g.tex(tex["fels"], g.div(plane, g.const(140.0))), r=True, g=True, b=True)
    pebbles_h = g.gray(g.tex(tex["fels_h"], g.div(plane, g.const(140.0)), unreal.MaterialSamplerType.SAMPLERTYPE_MASKS))
    breakup = g.gray(g.tex(tex["fels_h"], g.div(plane, g.const(2300.0)), unreal.MaterialSamplerType.SAMPLERTYPE_MASKS))

    # the four beaches
    ash = g.mul(g.add(g.mul(sand_gray, g.const(0.6)), g.const(0.4)), g.color((0.014, 0.0135, 0.015)))     # the ash ground is dark already: this must be clearly darker
    # rounded pebbles at two sizes (1.6 m and 2.7 m per tile), blended by a slow breakup so the tiles do not repeat
    kiesel = pebble_texture()
    kiesel_n = pebble_texture("T_Strand_Kiesel_N", normal=True)
    uv1, uv2 = g.div(plane, g.const(PEBBLE_TILES[0])), g.div(plane, g.const(PEBBLE_TILES[1]))
    k1 = g.tex(kiesel, uv1)
    k2 = g.tex(kiesel, uv2)
    kmix = g.sat(g.mul(g.sub(breakup, g.const(0.5)), g.const(3.0)))
    gravel = g.lerp(g.mask(k1, r=True, g=True, b=True), g.mask(k2, r=True, g=True, b=True), kmix)
    gravel_h = g.lerp(g.mask(k1, r=True, out="A"), g.mask(k2, r=True, out="A"), kmix)
    gravel_n = g.lerp(g.mask(g.tex(kiesel_n, uv1), r=True, g=True, b=True), g.mask(g.tex(kiesel_n, uv2), r=True, g=True, b=True), kmix)
    mud = g.mul(g.add(g.mul(sand_gray, g.const(0.7)), g.const(0.3)), g.color((0.17, 0.155, 0.13)))      # grey-brown, not orange
    moss = moss_texture()
    log("Moos: {}".format(moss.get_path_name() if moss else None))
    if moss is not None:
        moss_c = g.mul(g.mask(g.tex(moss, g.div(plane, g.const(300.0))), r=True, g=True, b=True), g.color((0.75, 0.8, 0.6)))
        mud = g.lerp(mud, moss_c, g.sat(g.mul(g.sub(breakup, g.const(0.55)), g.const(4.0))))
    shingle = g.lerp(g.mul(sand, g.color((0.3, 0.31, 0.33))), g.mul(gravel, g.color((0.9, 0.95, 1.05))), g.const(0.7))

    # the sample's own channel pins (its first pin is RGB only, without alpha)
    w_r, w_g, w_b, w_a = (g.mask(m, r=True, out="R"), g.mask(m, r=True, out="G"), g.mask(m, r=True, out="B"), g.mask(m, r=True, out="A"))
    beach = g.lerp(g.lerp(g.lerp(ash, gravel, w_g), mud, w_b), shingle, w_a)
    kind = g.sat(g.add(g.add(g.add(w_r, w_g), w_b), w_a))

    # where: low (under ~2.6 m, mud flats ~1.8 m, a wavy edge), flat (no rock walls)
    top = g.add(g.add(g.const(2.6), g.mul(w_b, g.const(-0.8))), g.mul(g.sub(breakup, g.const(0.5)), g.const(1.6)))
    low = g.sat(g.div(g.sub(top, height), g.const(0.9)))
    flat = g.sat(g.mul(g.sub(up, g.const(0.8)), g.const(8.0)))
    amount = g.mul(g.mul(kind, low), flat)
    # only on this landscape: the base material may serve other places too
    def inside(c):
        edge = g.sub(g.const(0.5), g.node_abs(g.sub(c, g.const(0.5))))
        return g.sat(g.mul(edge, g.const(10000.0)))
    amount = g.mul(amount, g.mul(inside(u), inside(v)))

    # wet edge: darker, glossy, within ~0.5 m above the sea
    wet = g.sat(g.div(g.sub(g.const(0.6), height), g.const(0.5)))
    beach = g.mul(beach, g.lerp(g.const(1.0), g.const(0.55), wet))

    if os.environ.get("VAEL_STRAND_DEBUG") == "1":      # shows the factors: red mask, green low enough, blue flat enough
        rg = g.node(unreal.MaterialExpressionAppendVector)
        g.link(kind, rg, "A")
        g.link(low, rg, "B")
        rgb = g.node(unreal.MaterialExpressionAppendVector)
        g.link(rg, rgb, "A")
        g.link(flat, rgb, "B")
        beach = rgb
        amount = g.mul(inside(u), inside(v))
    result = g.node(unreal.MaterialExpressionLinearInterpolate)
    g.link(base_node, result, "A", base_out)
    g.link(beach, result, "B")
    g.link(amount, result, "Alpha")
    lib.connect_material_property(result, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # black sand has a faint sheen even when dry
    beach_rough = g.lerp(g.sub(g.const(0.88), g.mul(w_r, g.const(0.25))), g.const(0.3), wet)
    if rough_node is not None:
        r = g.node(unreal.MaterialExpressionLinearInterpolate)
        g.link(rough_node, r, "A", rough_out)
        g.link(beach_rough, r, "B")
        g.link(amount, r, "Alpha")
        lib.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # the pebbles' own light and relief: normal map and Nanite displacement where gravel or shingle lies
    stone = g.mul(amount, g.sat(g.add(w_g, g.mul(w_a, g.const(0.7)))))
    normal_node = lib.get_material_property_input_node(material, unreal.MaterialProperty.MP_NORMAL)
    normal_out = lib.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_NORMAL)
    if normal_node is not None:
        nrm = g.node(unreal.MaterialExpressionLinearInterpolate)
        g.link(normal_node, nrm, "A", normal_out)
        g.link(gravel_n, nrm, "B")
        g.link(stone, nrm, "Alpha")
        lib.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    else:
        nrm = g.node(unreal.MaterialExpressionLinearInterpolate)
        g.link(g.color((0.0, 0.0, 1.0)), nrm, "A")
        g.link(gravel_n, nrm, "B")
        g.link(stone, nrm, "Alpha")
        lib.connect_material_property(nrm, "", unreal.MaterialProperty.MP_NORMAL)
    if not material.get_editor_property("enable_tessellation"):
        # no relief yet: tessellation with 10 cm (landscape scale 100), all at the centre except the pebbles
        unreal.VaelWorldBuilder.connect_displacement(material, g.const(0.5), "", 0.1, 0.5)
    scaling = material.get_editor_property("displacement_scaling")
    span_cm = scaling.magnitude * 100.0        # displacement is scaled by the landscape scale (100)
    disp = g.add(g.const(scaling.center), g.mul(g.sub(gravel_h, g.const(0.3)), g.const(PEBBLE_RELIEF_CM / span_cm)))
    log("{}: Kieselrelief {} (Verschiebung {:.0f} cm um {})".format(material.get_name(),
        unreal.VaelWorldBuilder.blend_displacement(material, disp, stone), span_cm, scaling.center))
    # landscape grass: none on ash, gravel and shingle beaches (the mud flats keep theirs)
    hard = g.sat(g.add(g.add(w_r, w_g), w_a))
    gate = g.sub(g.const(1.0), g.sat(g.mul(g.mul(g.mul(g.mul(hard, low), flat), g.mul(inside(u), inside(v))), g.const(1.6))))
    log("{}: Gras gesperrt an {} Eingängen".format(material.get_name(), unreal.VaelWorldBuilder.gate_landscape_grass(material, gate, "")))
    lib.recompile_material(material)
    stats = lib.get_statistics(material)
    log("{}: {} Pixel-Anweisungen, {} Sampler (0 Anweisungen heißt: Fehler)".format(
        material.get_name(), stats.num_pixel_shader_instructions, stats.num_samplers))
    assets.set_metadata_tag(material, "VaelStrand", str(VERSION))
    assets.save_loaded_asset(material, False)
    log("{}: Strand eingefügt ({})".format(material.get_name(), region))
    return True


def main():
    meta = json.load(open(META))
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Vael/Maps/L_Vael")
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    done = set()
    for region, label in LANDSCAPES.items():
        if os.environ.get("VAEL_STRAND_NUR") and region != os.environ.get("VAEL_STRAND_NUR"):
            continue
        land = [a for a in actors if isinstance(a, unreal.LandscapeProxy) and a.get_actor_label().replace("_", " ") == label]
        if not land:
            log("kein Landscape {}".format(label))
            continue
        mat = land[0].get_editor_property("landscape_material")
        base = mat if isinstance(mat, unreal.Material) else mat.get_base_material()
        log("{}: {} ({})".format(label, mat.get_path_name(), base.get_path_name()))
        if os.environ.get("VAEL_DRY") == "1":
            continue
        if base.get_path_name() in done:
            log("{}: Material teilt sich {} mit einer anderen Region, Strand nur nach der ersten Maske!".format(label, base.get_name()))
            continue
        add_beach(base, region, meta[label.replace(" ", "_")])
        done.add(base.get_path_name())


main()
