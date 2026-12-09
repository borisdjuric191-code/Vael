"""09.12.2026: Albruns Wurzelpfad as a gate arch (AVaelWurzelpfad). Imports the Tripo model
Vael_Quellen/Wurzelpfad/02_tripo/Wurzelpfad_Torbogen.fbx as /Game/Vael/Welt/Wurzelpfad/Torbogen/SM_Wurzelpfad_Torbogen with its textures,
the glow mask of its amber veins (Wurzelpfad_Torbogen_Adern.png, baked from the base colour: the orange streaks) and builds
    M_Wurzelpfad_Bogen     the arch: Tripo textures, the veins glow with "Wach" (0 asleep .. 1 awake) and "Aufflammen" (flare on waking)
    M_Wurzelpfad_Schleier  the veil in the opening: a slow swirl into a root tunnel, only a glimmer while asleep
Writes the size of the model to Scripts/Data/Welt/Wurzelpfad.json (PlaceWurzelpfade.py reads it).
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/ImportWurzelpfad.py" -unattended -nosplash
VAEL_NUR_MATERIAL=1 rebuilds only the two materials.
"""
import json
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen/Wurzelpfad/02_tripo"
FOLDER = "/Game/Vael/Welt/Wurzelpfad"
MESH_FOLDER = FOLDER + "/Torbogen"
MESH = MESH_FOLDER + "/SM_Wurzelpfad_Torbogen"
DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Welt", "Wurzelpfad.json")

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
notes = []

# The veins: an ember seen through wood, breathing slowly, bright only once the arch is awake
VEINS = """float Breath = 0.78 + 0.22 * sin(Zeit * 1.1 + (WP.x + WP.y) * 0.004);
float Glow = lerp(0.12, Leuchten, Wach) * Breath + Aufflammen * Leuchten * 0.6;
return float3(1.0, 0.50, 0.14) * Maske * Glow;"""

# The veil: the opening is a round-topped arch in the UV of the plane (U across, V down), a swirl of strands drawing inward
SHAPE = """float X = abs(UV.x - 0.5) * 2.0;
float Y = 1.0 - UV.y;
float Spring = 0.82;
float W = Y < Spring ? 1.0 : sqrt(saturate(1.0 - pow((Y - Spring) / (1.0 - Spring), 2.0)));
float Shape = saturate((W - X) / 0.16) * saturate(Y / 0.07);
float2 P = float2((UV.x - 0.5) * 0.55, Y - 0.5);
float R = length(P) + 0.0001;
float A = atan2(P.y, P.x);
float Swirl = 0.5 + 0.5 * sin(A * 4.0 + log(R) * 6.0 - Zeit * 1.2);
float Swirl2 = 0.5 + 0.5 * sin(A * 7.0 - log(R) * 9.0 + Zeit * 0.8);
float Strands = pow(Swirl, 4.0) * 0.7 + pow(Swirl2, 6.0) * 0.5;
float Rings = frac(log(R) * 1.6 + Zeit * 0.45);
Rings = smoothstep(0.0, 0.2, Rings) * smoothstep(1.0, 0.6, Rings);
float Core = exp(-R * R * 18.0);
"""

VEIL_COLOR = SHAPE + """float3 Amber = float3(1.0, 0.52, 0.15);
float3 Green = float3(0.22, 0.60, 0.32);
float3 Gold = float3(1.0, 0.85, 0.50);
float3 Awake = lerp(Green, Amber, saturate(Core * 1.6 + Strands * 0.4)) * (0.25 + Strands) + Gold * Core * 0.5 + Amber * Rings * 0.2;
float3 Sleep = float3(0.35, 0.60, 0.45) * (0.2 + 0.8 * pow(Swirl, 6.0));
return lerp(Sleep * 0.6, Awake * Leuchten, Wach) * (1.0 + Aufflammen * 0.4) * Shape;"""

VEIL_OPACITY = SHAPE + """return Shape * saturate(lerp(0.04 + 0.10 * pow(Swirl, 6.0), 0.10 + 0.22 * Core + 0.28 * Strands, Wach) + Aufflammen * 0.05);"""


def log(text):
    unreal.log_warning("[Wurzelpfad] " + text)


def import_mesh():
    if eal.does_directory_exist(MESH_FOLDER):
        eal.delete_directory(MESH_FOLDER)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", QUELLE + "/Wurzelpfad_Torbogen.fbx")
    task.set_editor_property("destination_path", MESH_FOLDER)
    task.set_editor_property("destination_name", "SM_Wurzelpfad_Torbogen")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)

    mask = unreal.AssetImportTask()
    mask.set_editor_property("filename", QUELLE + "/Wurzelpfad_Torbogen_Adern.png")
    mask.set_editor_property("destination_path", MESH_FOLDER)
    mask.set_editor_property("destination_name", "T_Wurzelpfad_Adern")
    mask.set_editor_property("automated", True)
    mask.set_editor_property("replace_existing", True)
    mask.set_editor_property("save", True)
    tools.import_asset_tasks([task, mask])

    texture = eal.load_asset(MESH_FOLDER + "/T_Wurzelpfad_Adern")
    if texture:
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
        eal.save_loaded_asset(texture)
    mesh = eal.load_asset(MESH)
    if mesh is None:
        notes.append("kein Mesh")
        return None
    nan = mesh.get_editor_property("nanite_settings")
    nan.set_editor_property("enabled", True)
    mesh.set_editor_property("nanite_settings", nan)
    eal.save_loaded_asset(mesh)
    return mesh


def find_texture(suffix):
    for path in eal.list_assets(MESH_FOLDER, recursive=False):
        name = path.split("/")[-1].split(".")[0]
        if name.lower().endswith(suffix):
            return eal.load_asset(path)
    notes.append("Textur fehlt: " + suffix)
    return None


def fresh_material(name):
    path = FOLDER + "/" + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def builder(material):
    row = [0]

    def node(expression_class, x=-600, **properties):
        row[0] += 1
        expression = mel.create_material_expression(material, expression_class, x, 140 * row[0])
        for key, value in properties.items():
            expression.set_editor_property(key, value)
        return expression

    def custom(code, output_type, sources):
        expression = node(unreal.MaterialExpressionCustom, -250, code=code, output_type=output_type)
        inputs = []
        for name, _ in sources:
            entry = unreal.CustomInput()
            entry.set_editor_property("input_name", name)
            inputs.append(entry)
        expression.set_editor_property("inputs", inputs)
        for name, source in sources:
            if not mel.connect_material_expressions(source, "", expression, name):
                notes.append("link failed: " + name)
        return expression

    return node, custom


def build_arch_material():
    material = fresh_material("M_Wurzelpfad_Bogen")
    material.set_editor_property("used_with_nanite", True)
    node, custom = builder(material)

    def sample(texture, sampler, prop, output=""):
        if texture is None:
            return None
        expression = node(unreal.MaterialExpressionTextureSample, -900, texture=texture, sampler_type=sampler)
        if prop is not None:
            mel.connect_material_property(expression, output, prop)
        return expression

    sample(find_texture("_basecolor"), unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, unreal.MaterialProperty.MP_BASE_COLOR, "RGB")
    sample(find_texture("_normal"), unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, unreal.MaterialProperty.MP_NORMAL, "RGB")
    for suffix in ("_basecolor", "_normal", "_roughness", "_metallic"):
        texture = find_texture(suffix)
        if texture is None:
            continue
        # 2K is plenty for a 5 m arch and keeps the streaming pool small (four arches share them)
        texture.set_editor_property("max_texture_size", 2048)
        if suffix in ("_roughness", "_metallic"):
            texture.set_editor_property("srgb", False)
        eal.save_loaded_asset(texture)
    sample(find_texture("_roughness"), unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, unreal.MaterialProperty.MP_ROUGHNESS, "R")
    sample(find_texture("_metallic"), unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, unreal.MaterialProperty.MP_METALLIC, "R")
    mask = sample(eal.load_asset(MESH_FOLDER + "/T_Wurzelpfad_Adern"), unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, None)

    wach = node(unreal.MaterialExpressionScalarParameter, parameter_name="Wach", default_value=1.0)
    flare = node(unreal.MaterialExpressionScalarParameter, parameter_name="Aufflammen", default_value=0.0)
    glow = node(unreal.MaterialExpressionScalarParameter, parameter_name="Leuchten", default_value=3.0)
    time = node(unreal.MaterialExpressionTime)
    world = node(unreal.MaterialExpressionWorldPosition)
    sources = [("Wach", wach), ("Aufflammen", flare), ("Leuchten", glow), ("Zeit", time), ("WP", world)]
    if mask is not None:
        sources.append(("Maske", mask))
    else:
        sources.append(("Maske", node(unreal.MaterialExpressionConstant, r=0.0)))
    veins = custom(VEINS, unreal.CustomMaterialOutputType.CMOT_FLOAT3, sources)
    mel.connect_material_property(veins, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("M_Wurzelpfad_Bogen fertig")


def build_veil_material():
    material = fresh_material("M_Wurzelpfad_Schleier")
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    node, custom = builder(material)
    uv = node(unreal.MaterialExpressionTextureCoordinate)
    time = node(unreal.MaterialExpressionTime)
    wach = node(unreal.MaterialExpressionScalarParameter, parameter_name="Wach", default_value=1.0)
    flare = node(unreal.MaterialExpressionScalarParameter, parameter_name="Aufflammen", default_value=0.0)
    glow = node(unreal.MaterialExpressionScalarParameter, parameter_name="Leuchten", default_value=0.55)
    sources = [("UV", uv), ("Zeit", time), ("Wach", wach), ("Aufflammen", flare), ("Leuchten", glow)]
    color = custom(VEIL_COLOR, unreal.CustomMaterialOutputType.CMOT_FLOAT3, sources)
    opacity = custom(VEIL_OPACITY, unreal.CustomMaterialOutputType.CMOT_FLOAT1, [s for s in sources if s[0] != "Leuchten"])
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(material)
    eal.save_loaded_asset(material)
    log("M_Wurzelpfad_Schleier fertig")


def main():
    eal.make_directory(FOLDER)
    if os.environ.get("VAEL_NUR_MATERIAL") != "1":
        mesh = import_mesh()
    else:
        mesh = eal.load_asset(MESH)
    build_arch_material()
    build_veil_material()
    if mesh is not None:
        box = mesh.get_bounding_box()
        data = {"mesh": MESH, "min": [box.min.x, box.min.y, box.min.z], "max": [box.max.x, box.max.y, box.max.z]}
        os.makedirs(os.path.dirname(DATA), exist_ok=True)
        with open(DATA, "w", encoding="utf-8") as handle:
            json.dump(data, handle, indent=1)
        log("Mesh %.0f x %.0f x %.0f cm" % (box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    for note in notes:
        log("NOTE " + note)
    log("fertig, %d Hinweise" % len(notes))


main()
