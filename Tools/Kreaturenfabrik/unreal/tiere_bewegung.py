"""Kreaturenfabrik 2, 11.12.2026 (Boris: "Flügelschlag für alle NPC-Tiere"): the NPC animals (AVaelWildlife, static Tripo
meshes) get moving legs, beating wings and swaying tentacles in the material, without a skeleton.

Builds /Game/Vael/Tiere/M_Vael_Tier: the Tripo textures as real PBR (base colour, normal, the roughness map as
roughness instead of the old FBX Phong "shininess") and a world position offset driven by custom primitive data
0 (beat, radians) and 1 (strength) that AVaelWildlife hands each animal. Every M_<Name> of the animals is re-parented
to it and gets its motion from the table below (body plan) and the mesh bounds (axes, sizes).

    Modus 0 four legs (diagonal pairs), 1 two legs (birds), 2 hop (all together), 3 wings, 4 still, 5 tentacles

    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Tools/Kreaturenfabrik/unreal/tiere_bewegung.py
"""
import json
import os
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPTS = os.path.join(HERE, "..", "..", "..", "Scripts")
os.environ["VAEL_TIERE_NUR_LADEN"] = "1"
sys.path.insert(0, os.path.abspath(SCRIPTS))
import PlaceNpcTiere as base  # noqa: E402

MASTER = "/Game/Vael/Tiere/M_Vael_Tier"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

# body plan: modus, leg height (share of the height), stride (share of the length), wing/tentacle swing (radians)
PLAN = {
    "Bluetenkitz": (0, 0.5, 0.16, 0), "Moosgeweihhirsch": (0, 0.5, 0.16, 0), "Bluetenreh": (0, 0.5, 0.17, 0),
    "Aschenbock": (0, 0.5, 0.16, 0), "Feldschaf": (0, 0.42, 0.13, 0), "Firnochse": (0, 0.42, 0.13, 0),
    "Erzbock": (0, 0.5, 0.16, 0), "Haldenschliefer": (0, 0.33, 0.12, 0), "Schachtratte": (0, 0.3, 0.12, 0),
    "Strohmaus": (0, 0.3, 0.12, 0), "Foliantenratte": (0, 0.3, 0.12, 0), "Pfeifmurmel": (0, 0.3, 0.11, 0),
    "Zunderigel": (0, 0.28, 0.1, 0), "Silberhoernchen": (2, 0.35, 0.12, 0), "Kohlenechse": (0, 0.5, 0.12, 0),
    "Schlackeneidechse": (0, 0.5, 0.12, 0), "Schlackenkaefer": (0, 0.55, 0.1, 0), "Glimmerspinne": (0, 0.7, 0.1, 0),
    "Farnhase": (2, 0.38, 0.14, 0), "Aschenhase": (2, 0.38, 0.14, 0), "Rostkroete": (2, 0.38, 0.12, 0),
    "Tauschnaepper": (1, 0.32, 0.12, 0), "Nebelreiher": (1, 0.55, 0.14, 0), "Schmelzhuhn": (1, 0.4, 0.14, 0),
    "Brandungsrobbe": (4, 0, 0, 0), "Spiralschnecke": (4, 0, 0, 0), "Kerzenschnecke": (4, 0, 0, 0),
    "Funkenmuecken": (4, 0, 0, 0), "Schneeglimmer": (4, 0, 0, 0),
    "Gewitterqualle": (5, 0.6, 0, 0.6),
    # wings: swing in radians; big soarers beat slow and shallow, small birds, bats and moths deep
    "Flechtenkauz_Flug": (3, 0, 0, 0.55), "Tauschnaepper_Flug": (3, 0, 0, 0.75), "Nebelreiher_Flug": (3, 0, 0, 0.5),
    "Glutmotte": (3, 0, 0, 0.9), "Russkraehe_Flug": (3, 0, 0, 0.6), "Funkenfink_Flug": (3, 0, 0, 0.75),
    "Glockeneule_Flug": (3, 0, 0, 0.55), "Raureifhuhn": (3, 0, 0, 0.7), "Gratsegler": (3, 0, 0, 0.3),
    "Kiefernhaeher": (3, 0, 0, 0.65), "Blitzschwalbe": (3, 0, 0, 0.7), "Zinnenflatter": (3, 0, 0, 0.85),
    "Speiertaube": (3, 0, 0, 0.65), "Funkenschmaetzer": (3, 0, 0, 0.75), "Kanarienfink": (3, 0, 0, 0.75),
    "Stollenflatter": (3, 0, 0, 0.85), "Kernerzfalter": (3, 0, 0, 0.9),
}

HLSL = r"""
float lat = (AX < 0.5 ? P.x : P.y) - CL;
float fwd = (AX < 0.5 ? P.y : P.x) - CF;
float z = P.z - ZMIN;
float3 o = float3(0, 0, 0);
if (MODE > 2.5 && MODE < 3.5)
{
    // wings hinge where they leave the body; the tips trail the beat a little
    float r = max(abs(lat) - B, 0.0);
    float th = K * AMP * sin(G - r / max(HL, 1.0) * 0.9) + K * AMP * 0.15;
    float dl = sign(lat) * r * (cos(th) - 1.0);
    o.z = r * sin(th);
    if (AX < 0.5) o.x = dl; else o.y = dl;
}
else if (MODE < 2.5)
{
    // legs: what lies low and off the middle line swings along the body, the lifted foot comes up
    float w = saturate((LH - z) / max(LH, 1.0));
    w = w * w;
    float m = smoothstep(0.03 * HL, 0.14 * HL, abs(lat));
    float side = lat >= 0 ? 1.0 : -1.0;
    float front = fwd >= 0 ? 1.0 : -1.0;
    float ph = G;
    if (MODE < 0.5) ph += side * front > 0 ? 0.0 : 3.14159;
    else if (MODE < 1.5) ph += side > 0 ? 0.0 : 3.14159;
    float swing = sin(ph) * STRIDE * w * m * K;
    o.z = max(0.0, cos(ph)) * STRIDE * 0.35 * w * m * K;
    if (AX < 0.5) o.y = swing; else o.x = swing;
}
else if (MODE > 4.5)
{
    // tentacles: everything below the bell sways, more towards the tips
    float w = saturate((LH - z) / max(LH, 1.0));
    w = w * w;
    o.x = sin(G + z * 0.06) * w * AMP * 0.15 * HL * K;
    o.y = cos(G * 0.8 + z * 0.05) * w * AMP * 0.15 * HL * K;
}
return o;
"""

NAMES = ["MODE", "AX", "CL", "CF", "HL", "HF", "ZMIN", "LH", "STRIDE", "AMP", "B"]


def log(text):
    unreal.log_warning("[TierBewegung] " + text)


def master():
    if eal.does_asset_exist(MASTER):
        eal.delete_asset(MASTER)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Vael_Tier", "/Game/Vael/Tiere", unreal.Material, unreal.MaterialFactoryNew())
    y = [0]

    def node(cls, x=-900):
        y[0] += 160
        return mel.create_material_expression(mat, cls, x, y[0])

    # a sampler parameter needs a texture of its kind, else the material does not compile: the Erzbock's as default
    defaults = {"DiffuseColorMap": "Erzbock_basecolor", "NormalMap": "Erzbock_normal", "ShininessMap": "Erzbock_roughness"}

    def texture(name, kind):
        t = node(unreal.MaterialExpressionTextureSampleParameter2D)
        t.set_editor_property("parameter_name", name)
        t.set_editor_property("texture", unreal.load_asset("/Game/Vael/Tiere/Eisenschlund/Erzbock/" + defaults[name]))
        t.set_editor_property("sampler_type", kind)
        return t

    base_col = texture("DiffuseColorMap", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    normal = texture("NormalMap", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    rough = texture("ShininessMap", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_property(base_col, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "R", unreal.MaterialProperty.MP_ROUGHNESS)

    custom = node(unreal.MaterialExpressionCustom, -500)
    custom.set_editor_property("code", HLSL)
    custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    custom.set_editor_property("description", "VaelTierBewegung")
    inputs = []
    for n in ["P", "G", "K"] + NAMES:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", n)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)

    local = node(unreal.MaterialExpressionLocalPosition)
    mel.connect_material_expressions(local, "", custom, "P")
    for index, name in ((0, "Gang"), (1, "Kraft")):
        p = node(unreal.MaterialExpressionScalarParameter)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("use_custom_primitive_data", True)
        p.set_editor_property("primitive_data_index", index)
        mel.connect_material_expressions(p, "", custom, "G" if index == 0 else "K")
    for n in NAMES:
        p = node(unreal.MaterialExpressionScalarParameter)
        p.set_editor_property("parameter_name", "Tier" + n)
        p.set_editor_property("default_value", 4.0 if n == "MODE" else 0.0)
        mel.connect_material_expressions(p, "", custom, n)

    to_world = node(unreal.MaterialExpressionTransform, -250)
    to_world.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    to_world.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    mel.connect_material_expressions(custom, "", to_world, "")
    mel.connect_material_property(to_world, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    for prop, value in (("used_with_nanite", True), ("max_world_position_offset_displacement", 150.0)):
        try:
            mat.set_editor_property(prop, value)
        except Exception as error:  # noqa: BLE001
            log("NOTE {}: {}".format(prop, error))
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def fix_textures(mi):
    for v in mi.get_editor_property("texture_parameter_values"):
        tex = v.parameter_value
        name = str(v.parameter_info.name)
        if tex is None:
            continue
        changed = False
        if name == "ShininessMap" and tex.get_editor_property("srgb"):
            tex.set_editor_property("srgb", False)
            changed = True
        if name == "NormalMap" and tex.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_NORMALMAP:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            changed = True
        if changed:
            eal.save_loaded_asset(tex)


def main():
    masse = json.load(open(base.MASSE, encoding="utf-8"))
    fix_textures(unreal.load_asset(masse["Erzbock"]["mesh"]).get_material(0))
    mat = master()
    done = 0
    for name, (modus, legs, stride, swing) in PLAN.items():
        if name not in masse:
            log("NOTE kein Modell " + name)
            continue
        mesh = unreal.load_asset(masse[name]["mesh"])
        mi = mesh.get_material(0)
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            log("NOTE kein Instanz-Material bei " + name)
            continue
        fix_textures(mi)
        mel.set_material_instance_parent(mi, mat)
        lo, hi = masse[name]["min"], masse[name]["max"]
        # the forward axis follows FrontYaw: 0 / 180 look along local X, +-90 along local Y
        yaw = base.front_yaw(name) if name in base.BLICK else -90.0
        forward_x = abs(((yaw + 360.0) % 180.0)) < 45.0 or abs(((yaw + 360.0) % 180.0) - 180.0) < 45.0
        ax = 1.0 if forward_x else 0.0      # lateral axis: X when the animal looks along Y
        lat_i, fwd_i = (1, 0) if forward_x else (0, 1)
        half_lat = (hi[lat_i] - lo[lat_i]) * 0.5
        half_fwd = (hi[fwd_i] - lo[fwd_i]) * 0.5
        height = hi[2] - lo[2]
        values = {
            "MODE": float(modus), "AX": ax,
            "CL": (hi[lat_i] + lo[lat_i]) * 0.5, "CF": (hi[fwd_i] + lo[fwd_i]) * 0.5,
            "HL": half_lat, "HF": half_fwd, "ZMIN": lo[2],
            "LH": legs * height, "STRIDE": stride * half_fwd * 2.0, "AMP": float(swing),
            "B": 0.11 * half_lat,
        }
        for key, value in values.items():
            mel.set_material_instance_scalar_parameter_value(mi, "Tier" + key, value)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi)
        # the wings and legs reach out of the still mesh's bounds: widen them so nothing is culled too early
        reach = unreal.Vector(half_lat * 0.3, half_lat * 0.3, half_lat * (1.0 if modus == 3 else 0.3))
        mesh.set_editor_property("positive_bounds_extension", reach)
        mesh.set_editor_property("negative_bounds_extension", reach)
        eal.save_loaded_asset(mesh)
        done += 1
        log("{}: Modus {} {}".format(name, modus, {k: round(v, 1) for k, v in values.items()}))
    log("fertig: {} Tiere".format(done))


main()
