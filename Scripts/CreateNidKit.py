# Nid-Adern: the materials of the veins of the Nid (AVaelNidVeins), the base for the veins of every region.
# Boris 2026-10-22: a thick, dark red-violet liquid, thicker than water, dangerous, natural and never too perfect; foam here
# and there, bubbles, poisonous mist rising from them; a faint violet glow from the liquid itself (no lights).
#
# The vein mesh has UV0 u across the vein (0..1) and v along its way from the spring in metres, UV1 its width in metres and
# a random number per vein.
# - M_Nid_Ader: the open liquid. Large, slow, lazy waves on a glossy skin, like oil or blood; deep red-violet, darker where
#   it is thick, redder streaks drifting along; a dark crust at its edges; foam gathers in patches and along the edges and
#   drifts with it; the liquid glows faintly violet from inside, breathing slowly. Parameters: Fliessen (m/s, set by the
#   game), Leuchten, Schaum, Farbe/Tief/Kruste/Schaumfarbe/Glut.
# - M_Nid_Wulst: where a vein runs under the ground: the ground swells, dark and earthy, a faint violet pulse running along it.
# - M_Nid_Blase: the skin of a bubble swelling out of the liquid (per instance: how far through its life, set by the game).
# - M_Nid_Nebel: the poisonous mist out of a burst bubble, soft, sickly violet-grey, thinning away (per instance: life).
# Creates what is missing; a material is rebuilt when it is older than KIT_VERSION.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateNidKit.py"

import unreal

FOLDER = "/Game/Vael/Nid"
NOISE = "/Game/Vael/Effects/Feuer/T_Feuer_Rauschen"
WAVES = "/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n.water_n"
KIT_VERSION = 1.9

library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
made = []
notes = []


def log(message):
    unreal.log_warning("[CreateNidKit] " + message)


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
            notes.append("link failed: {}.{} -> {}.{}".format(source.get_name(), source_output, target.get_name(), target_input))

    def scalar(self, name, value, column):
        return self.node(unreal.MaterialExpressionScalarParameter, column, parameter_name=name, default_value=value)

    def const(self, value, column):
        return self.node(unreal.MaterialExpressionConstant, column, r=value)

    def vector(self, name, rgb, column):
        parameter = self.node(unreal.MaterialExpressionVectorParameter, column, parameter_name=name, default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        return self.mask(parameter, column - 1, "RGB")

    def mask(self, source, column, channels, source_output=""):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, r="R" in channels, g="G" in channels, b="B" in channels, a="A" in channels)
        self.link(source, expression, "", source_output)
        return expression

    def op(self, expression_class, column, a, b):
        expression = self.node(expression_class, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression

    def mul(self, c, a, b): return self.op(unreal.MaterialExpressionMultiply, c, a, b)
    def add(self, c, a, b): return self.op(unreal.MaterialExpressionAdd, c, a, b)
    def sub(self, c, a, b): return self.op(unreal.MaterialExpressionSubtract, c, a, b)
    def append(self, c, a, b): return self.op(unreal.MaterialExpressionAppendVector, c, a, b)

    def one(self, expression_class, c, a, **properties):
        expression = self.node(expression_class, c, **properties)
        self.link(a, expression)
        return expression

    def sat(self, c, a): return self.one(unreal.MaterialExpressionSaturate, c, a)
    def abs(self, c, a): return self.one(unreal.MaterialExpressionAbs, c, a)
    def sin(self, c, a): return self.one(unreal.MaterialExpressionSine, c, a, period=6.283185)

    def ramp(self, c, x, low, high):
        return self.sat(c, self.mul(c + 1, self.sub(c + 2, x, self.const(low, c + 3)), self.const(1.0 / (high - low), c + 2)))

    def lerp(self, c, a, b, alpha):
        expression = self.node(unreal.MaterialExpressionLinearInterpolate, c)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        self.link(alpha, expression, "Alpha")
        return expression

    def sample(self, texture, uv, c, channel, normal=False):
        expression = self.node(unreal.MaterialExpressionTextureSample, c, texture=texture,
                               sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        self.link(uv, expression, "UVs")
        return expression if normal else self.mask(expression, c - 1, channel)


def new_material(name):
    path = FOLDER + "/" + name
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        if "KitVersion" in [str(p) for p in library.get_scalar_parameter_names(material)] and \
                library.get_material_default_scalar_parameter_value(material, "KitVersion") >= KIT_VERSION - 0.001:
            return None
        library.delete_all_material_expressions(material)
        # Nodes of older graphs survive that in the commandlet; with two parameters of one name the older default wins
        for expression in list(unreal.ObjectIterator(unreal.MaterialExpression)):
            if expression.get_outer() == material:
                library.delete_material_expression(material, expression)
        made.append(path + " (graph rebuilt)")
        return material
    made.append(path)
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def finish(material, slots):
    """Connects every slot explicitly (a slot left out keeps pointing at a node of the graph this one replaced)"""
    for prop, node in slots.items():
        library.connect_material_property(node, "", prop)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)


def vein_coordinates(g):
    """u across, v along in metres, the width in metres, the random number of the vein, and the time"""
    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 24)
    second = g.node(unreal.MaterialExpressionTextureCoordinate, 24, coordinate_index=1)
    u = g.mask(uv, 23, "R")
    v = g.mask(uv, 23, "G")
    width = g.mask(second, 23, "R")
    vein = g.mask(second, 23, "G")
    time = g.node(unreal.MaterialExpressionTime, 24)
    return u, v, width, vein, time


def build_liquid(noise, waves):
    material = new_material("M_Nid_Ader")
    if material is None:
        return
    # Masked: its edges are ragged, no vein has a clean outline
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 26)
    u, v, width, vein, time = vein_coordinates(g)

    # The liquid creeps along the vein; coordinates in metres, the same size of detail on thick and thin veins
    flow = g.sub(21, v, g.mul(22, time, g.scalar("Fliessen", 0.12, 23)))
    across = g.mul(21, g.sub(22, u, g.const(0.5, 23)), width)
    flowing = g.append(20, g.add(21, across, g.mul(22, vein, g.const(17.0, 23))), flow)

    # Large lazy waves on a glossy skin: two layers of waves, the slower one larger, laid flat (thick, not splashing)
    slow = g.sample(waves, g.mul(18, flowing, g.const(0.18, 19)), 17, "", normal=True)
    lazy = g.sample(waves, g.add(18, g.mul(19, flowing, g.const(0.33, 20)), g.mul(19, time, g.const(0.01, 20))), 17, "", normal=True)
    flat = g.node(unreal.MaterialExpressionConstant3Vector, 15, constant=unreal.LinearColor(0, 0, 1, 1))
    mixed = g.mul(15, g.add(16, g.mask(slow, 17, "RGB"), g.mask(lazy, 17, "RGB")), g.const(0.5, 16))
    waves_normal = g.one(unreal.MaterialExpressionNormalize, 13, g.lerp(14, flat, mixed, g.scalar("Wellen", 0.35, 15)))

    # Streaks of redder liquid drift along; where it is thick it is darker
    streak = g.sample(noise, g.mul(18, flowing, g.const(0.12, 19)), 17, "R")
    centre = g.sub(16, g.const(1.0, 17), g.abs(17, g.mul(18, g.sub(19, u, g.const(0.5, 20)), g.const(2.0, 20))))
    deep = g.mul(14, centre, g.ramp(15, width, 0.2, 1.4))
    body = g.lerp(12, g.lerp(13, g.vector("Farbe", (0.09, 0.008, 0.014), 14), g.vector("Tief", (0.04, 0.004, 0.012), 14), deep), g.vector("Rot", (0.16, 0.014, 0.012), 13), g.mul(13, g.ramp(14, streak, 0.6, 0.9), g.const(0.6, 14)))

    # A dark crust where it touches the ground
    crust = g.sub(14, g.const(1.0, 15), g.ramp(15, centre, 0.05, 0.3))

    # Foam: gathers in patches and along the edges, drifts with the liquid and comes and goes
    patches = g.sample(noise, g.add(18, g.mul(19, flowing, g.const(0.3, 20)), g.mul(19, time, g.const(0.004, 20))), 17, "G")
    fine = g.sample(noise, g.mul(18, flowing, g.const(1.4, 19)), 17, "B")
    edge_band = g.mul(14, g.ramp(15, centre, 0.15, 0.3), g.sub(15, g.const(1.0, 16), g.ramp(16, centre, 0.35, 0.55)))
    froth = g.add(13, g.mul(14, patches, fine), g.mul(14, edge_band, g.const(0.25, 15)))
    foam = g.mul(10, g.sat(11, g.mul(12, g.sub(13, froth, g.const(0.32, 14)), g.const(6.0, 14))), g.scalar("Schaum", 1.0, 11))

    # Ragged edges: a noise along the vein eats into its outline, more into the thin veins
    nibble = g.sample(noise, g.mul(18, flowing, g.const(0.5, 19)), 17, "R")
    ragged = g.sub(9, g.add(10, centre, g.mul(11, g.sub(12, nibble, g.const(0.5, 13)), g.const(0.5, 12))), g.const(0.12, 10))

    colour = g.lerp(8, g.lerp(9, body, g.vector("Kruste", (0.025, 0.01, 0.018), 10), crust), g.vector("Schaumfarbe", (0.3, 0.2, 0.19), 10), foam)
    roughness = g.lerp(8, g.lerp(9, g.const(0.38, 10), g.const(0.85, 10), crust), g.const(0.6, 10), foam)
    normal = g.lerp(8, waves_normal, g.node(unreal.MaterialExpressionConstant3Vector, 10, constant=unreal.LinearColor(0, 0, 1, 1)), g.sat(9, g.add(10, crust, foam)))

    # It glows faintly violet from inside, breathing slowly; foam and crust do not glow
    breath = g.add(12, g.const(0.7, 13), g.mul(13, g.sin(14, g.add(15, g.mul(16, time, g.const(0.25, 17)), g.mul(16, v, g.const(0.03, 17)))), g.const(0.3, 14)))
    glow = g.mul(6, g.mul(7, g.vector("Glut", (0.28, 0.015, 0.22), 8), g.scalar("Leuchten", 0.08, 8)),
                 g.mul(7, g.mul(8, centre, breath), g.sub(8, g.const(1.0, 9), g.sat(9, g.add(10, foam, crust)))))

    finish(material, {
        unreal.MaterialProperty.MP_BASE_COLOR: colour,
        unreal.MaterialProperty.MP_ROUGHNESS: roughness,
        unreal.MaterialProperty.MP_SPECULAR: g.const(0.08, 3),
        unreal.MaterialProperty.MP_NORMAL: normal,
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: glow,
        unreal.MaterialProperty.MP_OPACITY_MASK: ragged,
    })


def build_ridge(noise):
    material = new_material("M_Nid_Wulst")
    if material is None:
        return
    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 26)
    u, v, width, vein, time = vein_coordinates(g)
    centre = g.sub(16, g.const(1.0, 17), g.abs(17, g.mul(18, g.sub(19, u, g.const(0.5, 20)), g.const(2.0, 20))))
    dirt = g.sample(noise, g.mul(18, g.append(19, g.mul(20, u, width), v), g.const(0.4, 19)), 17, "B")
    colour = g.lerp(10, g.vector("Erde", (0.05, 0.035, 0.03), 11), g.vector("Ader", (0.05, 0.015, 0.035), 11), g.mul(11, centre, g.add(12, g.const(0.5, 13), g.mul(13, dirt, g.const(0.5, 14)))))
    # A faint violet pulse runs along the vein under the ground, away from the spring like its liquid
    pulse = g.sat(10, g.mul(11, g.sin(12, g.sub(13, g.mul(14, v, g.const(0.15, 15)), g.mul(14, time, g.scalar("Fliessen", 0.12, 15)))), g.const(1.5, 12)))
    glow = g.mul(6, g.mul(7, g.vector("Glut", (0.35, 0.02, 0.4), 8), g.scalar("Leuchten", 0.05, 8)), g.mul(7, g.mul(8, centre, centre), pulse))
    finish(material, {
        unreal.MaterialProperty.MP_BASE_COLOR: colour,
        unreal.MaterialProperty.MP_ROUGHNESS: g.const(0.9, 3),
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: glow,
    })


def build_bubble():
    material = new_material("M_Nid_Blase")
    if material is None:
        return
    material.set_editor_property("used_with_instanced_static_meshes", True)
    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 26)
    life = g.node(unreal.MaterialExpressionPerInstanceCustomData, 20, data_index=0)
    fresnel = g.node(unreal.MaterialExpressionFresnel, 20, exponent=2.0)
    # The skin thins as the bubble swells: lighter, more violet before it bursts
    thin = g.ramp(15, life, 0.4, 1.0)
    colour = g.lerp(10, g.vector("Farbe", (0.12, 0.01, 0.045), 11), g.vector("Duenn", (0.3, 0.08, 0.16), 11), thin)
    glow = g.mul(6, g.vector("Glut", (0.45, 0.04, 0.42), 7), g.mul(7, g.add(8, g.mul(9, fresnel, g.const(0.6, 10)), g.mul(9, thin, g.const(0.4, 10))), g.scalar("Leuchten", 0.5, 8)))
    finish(material, {
        unreal.MaterialProperty.MP_BASE_COLOR: colour,
        unreal.MaterialProperty.MP_ROUGHNESS: g.const(0.08, 3),
        unreal.MaterialProperty.MP_SPECULAR: g.const(0.7, 3),
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: glow,
    })


def build_mist(noise):
    material = new_material("M_Nid_Nebel")
    if material is None:
        return
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 26)
    life = g.node(unreal.MaterialExpressionPerInstanceCustomData, 20, data_index=0)
    phase = g.node(unreal.MaterialExpressionPerInstanceRandom, 20)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 20)
    time = g.node(unreal.MaterialExpressionTime, 20)
    # Soft at its outline, torn by a slowly turning noise, coming up quickly and thinning away
    fresnel = g.node(unreal.MaterialExpressionFresnel, 18, exponent=1.5)
    soft = g.sub(16, g.const(1.0, 17), fresnel)
    wisps = g.sample(noise, g.add(17, g.mul(18, uv, g.const(1.5, 19)), g.add(18, g.mul(19, time, g.const(0.03, 20)), phase)), 16, "R")
    coming = g.mul(13, g.sat(14, g.mul(15, life, g.const(6.0, 16))), g.sub(14, g.const(1.0, 15), life))
    opacity = g.mul(10, g.mul(11, g.mul(12, soft, soft), g.ramp(12, wisps, 0.25, 0.8)), g.mul(11, coming, g.scalar("Dichte", 0.5, 12)))
    colour = g.mul(8, g.vector("Farbe", (0.3, 0.14, 0.34), 9), g.scalar("Leuchten", 0.6, 9))
    finish(material, {
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: colour,
        unreal.MaterialProperty.MP_OPACITY: opacity,
    })


# The cell look (Boris 2026-12-09, after a picture he liked; inspiration only): along the middle of an open vein a chain of
# glowing cells, their walls dark; around it a dark, fibrous margin running along the vein with small ember-coloured
# granules in it; outside that a pale, cracked crust, fine dark capillary cracks branching into it, the outline lobed and
# ragged. One function shared by both outputs of the material, all in metres (the same size of detail on thick and thin
# veins). Colours per region come from the material instances MI_Nid_Zellader_<Region>.
CELL_HLSL_CORE = r"""
float2 p = float2((U - 0.5) * W, V - T * Flow);
float2 seed = float2(Seed * 37.0, Seed * 11.0);
float d = abs(U - 0.5) * 2.0;
// value noise, two octaves, for lobed zone borders
float2 q = p * float2(2.6, 1.3) + seed;
float n = 0.0; float amp = 0.6;
for (int o = 0; o < 2; o++) {
    float2 i0 = floor(q); float2 f0 = frac(q); f0 = f0 * f0 * (3.0 - 2.0 * f0);
    float a = frac(sin(dot(i0, float2(127.1, 311.7))) * 43758.5453);
    float b = frac(sin(dot(i0 + float2(1, 0), float2(127.1, 311.7))) * 43758.5453);
    float c = frac(sin(dot(i0 + float2(0, 1), float2(127.1, 311.7))) * 43758.5453);
    float e = frac(sin(dot(i0 + float2(1, 1), float2(127.1, 311.7))) * 43758.5453);
    n += amp * lerp(lerp(a, b, f0.x), lerp(c, e, f0.x), f0.y);
    q = q * 2.7 + 5.3; amp *= 0.4;
}
// the edges of the liquid strip sink into the ground, so the zones sit in its inner part; a hidden stretch (Verdeckt 1)
// shows only the crust, swelling over the vein
float dz = lerp(d + (n - 0.42) * 0.22, 0.46 + d * 0.32 + (n - 0.42) * 0.2, Verdeckt);
// cells along the middle
float cs = clamp(W * 0.12, 0.06, 0.3);
float2 cp = p / cs + seed; float2 ci = floor(cp); float2 cf = frac(cp);
float F1 = 8.0; float F2 = 8.0; float cid = 0.0;
for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
    float2 g = float2(i, j); float2 h = ci + g;
    float2 r0 = frac(sin(float2(dot(h, float2(127.1, 311.7)), dot(h, float2(269.5, 183.3)))) * 43758.5453);
    float2 r = g + 0.15 + r0 * 0.7 - cf; float dd = dot(r, r);
    if (dd < F1) { F2 = F1; F1 = dd; cid = r0.x; } else if (dd < F2) { F2 = dd; }
}
float wall = sqrt(F2) - sqrt(F1);
// cracks of the crust: larger plates, and capillaries finer near the margin
float2 kp = p / 0.16 + seed * 1.7 + n * 0.8; float2 ki = floor(kp); float2 kf = frac(kp);
float K1 = 8.0; float K2 = 8.0;
for (int j2 = -1; j2 <= 1; j2++) for (int i2 = -1; i2 <= 1; i2++) {
    float2 g = float2(i2, j2); float2 h = ki + g;
    float2 r0 = frac(sin(float2(dot(h, float2(41.3, 289.1)), dot(h, float2(173.9, 61.7)))) * 43758.5453);
    float2 r = g + r0 - kf; float dd = dot(r, r);
    if (dd < K1) { K2 = K1; K1 = dd; } else if (dd < K2) { K2 = dd; }
}
float crackEdge = sqrt(K2) - sqrt(K1);
float2 lp = p / 0.05 + seed * 3.1 + n * 1.5; float2 li = floor(lp); float2 lf = frac(lp);
float L1 = 8.0; float L2 = 8.0;
for (int j3 = -1; j3 <= 1; j3++) for (int i3 = -1; i3 <= 1; i3++) {
    float2 g = float2(i3, j3); float2 h = li + g;
    float2 r0 = frac(sin(float2(dot(h, float2(93.7, 17.3)), dot(h, float2(51.1, 241.9)))) * 43758.5453);
    float2 r = g + r0 - lf; float dd = dot(r, r);
    if (dd < L1) { L2 = L1; L1 = dd; } else if (dd < L2) { L2 = dd; }
}
float capEdge = sqrt(L2) - sqrt(L1);
// granules in the margin
float2 gp = p / 0.035 + seed * 5.7; float2 gi = floor(gp); float2 gf = frac(gp);
float2 gr = frac(sin(float2(dot(gi, float2(12.9, 78.2)), dot(gi, float2(39.3, 11.1)))) * 43758.5453);
float gran = (1.0 - smoothstep(0.12, 0.26, length(gf - 0.2 - gr * 0.6))) * step(0.55, frac(gr.x * 7.13 + gr.y));
// zones
float core = 1.0 - smoothstep(0.14, 0.22, dz);
float crust = smoothstep(0.36, 0.44, dz);
float margin = saturate(1.0 - core - crust);
float fibre = 0.0;
{ float2 fq = p * float2(38.0, 2.2) + seed + n * 2.0; float2 i0 = floor(fq); float2 f0 = frac(fq); f0 = f0 * f0 * (3.0 - 2.0 * f0);
  float a = frac(sin(dot(i0, float2(127.1, 311.7))) * 43758.5453); float b = frac(sin(dot(i0 + float2(1, 0), float2(127.1, 311.7))) * 43758.5453);
  float c = frac(sin(dot(i0 + float2(0, 1), float2(127.1, 311.7))) * 43758.5453); float e = frac(sin(dot(i0 + float2(1, 1), float2(127.1, 311.7))) * 43758.5453);
  fibre = lerp(lerp(a, b, f0.x), lerp(c, e, f0.x), f0.y); }
float cellIn = smoothstep(0.08, 0.3, wall);
float breath = 0.8 + 0.2 * sin(T * Puls + cid * 6.283 + V * 0.35);
float crack = 1.0 - smoothstep(0.0, 0.035, crackEdge);
float cap = (1.0 - smoothstep(0.0, 0.05, capEdge)) * (1.0 - smoothstep(0.44, 0.7, dz));
float cracked = saturate(crack + cap * 0.9);
float shape = saturate(1.0 - sqrt(F1) * 1.5);
float3 cellCol = lerp(Wand, Zelle * (0.25 + 0.55 * shape) * (0.7 + 0.5 * cid), cellIn);
float3 marginCol = Saum * (0.45 + 1.1 * fibre);
marginCol = lerp(marginCol, Korn, gran * (0.4 + 0.6 * margin));
float3 crustCol = lerp(Kruste * (0.8 + 0.4 * n), Riss, cracked);
float3 col = core * cellCol + margin * marginCol + crust * crustCol;
float rough = core * lerp(0.6, 0.22, cellIn) + margin * 0.75 + crust * lerp(0.92, 0.7, cracked);
float3 glow = Glut * Leuchten * (core * cellIn * shape * shape * breath * (0.4 + 0.6 * cid) + margin * gran * 0.08 + crust * cap * 0.015);
float mask = 1.0 - smoothstep(0.66, 0.76, dz + cracked * 0.05);
"""
CELL_INPUTS = ["U", "V", "W", "Seed", "T", "Flow", "Puls", "Leuchten", "Verdeckt", "Zelle", "Wand", "Saum", "Korn", "Kruste", "Riss", "Glut"]
# Colours per region: (Zelle, Wand, Saum, Korn, Kruste, Riss, Glut, Leuchten)
CELL_REGIONS = {
    # Aschenmark: hot magenta cells, a dark teal margin with ember granules, a pale ash crust
    "Aschenmark": ((0.42, 0.03, 0.24), (0.01, 0.025, 0.03), (0.012, 0.045, 0.05), (0.55, 0.16, 0.02), (0.25, 0.22, 0.19), (0.03, 0.025, 0.03), (1.0, 0.08, 0.55), 3.0),
    # Wurzelforst: violet cells, a moss-dark margin with amber granules, a pale lichen crust
    "Wurzelforst": ((0.26, 0.05, 0.45), (0.01, 0.025, 0.018), (0.015, 0.05, 0.035), (0.5, 0.3, 0.05), (0.24, 0.26, 0.2), (0.025, 0.03, 0.02), (0.55, 0.12, 1.0), 3.5),
}


def custom(g, code, inputs, column):
    slots = []
    for name in inputs:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", name)
        slots.append(slot)
    return g.node(unreal.MaterialExpressionCustom, column, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4, inputs=slots)


def build_cells():
    material = new_material("M_Nid_Zellader")
    if material is None:
        return
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 26)
    u, v, width, vein, time = vein_coordinates(g)
    first = CELL_REGIONS["Aschenmark"]
    sources = {"U": u, "V": v, "W": width, "Seed": vein, "T": time, "Flow": g.scalar("Fliessen", 0.12, 22),
               "Puls": g.scalar("Puls", 0.8, 22), "Leuchten": g.scalar("Leuchten", first[7], 22), "Verdeckt": g.scalar("Verdeckt", 0.0, 22)}
    for index, name in enumerate(["Zelle", "Wand", "Saum", "Korn", "Kruste", "Riss", "Glut"]):
        sources[name] = g.vector(name, first[index], 22)
    surface = custom(g, CELL_HLSL_CORE + "return float4(col, rough);", CELL_INPUTS, 12)
    light = custom(g, CELL_HLSL_CORE + "return float4(glow, mask);", CELL_INPUTS, 12)
    for node in (surface, light):
        for name in CELL_INPUTS:
            g.link(sources[name], node, name)
    finish(material, {
        unreal.MaterialProperty.MP_BASE_COLOR: g.mask(surface, 8, "RGB"),
        unreal.MaterialProperty.MP_ROUGHNESS: g.mask(surface, 8, "A"),
        unreal.MaterialProperty.MP_SPECULAR: g.const(0.25, 8),
        unreal.MaterialProperty.MP_EMISSIVE_COLOR: g.mask(light, 8, "RGB"),
        unreal.MaterialProperty.MP_OPACITY_MASK: g.mask(light, 8, "A"),
    })


def region_instances():
    """MI_Nid_Zellader_<Region> (open liquid) and MI_Nid_Wulst_<Region> (a hidden stretch: the same look, crust only), always
    set again from CELL_REGIONS"""
    cells = unreal.load_asset(FOLDER + "/M_Nid_Zellader")
    if cells is None:
        return
    for region, (zelle, wand, saum, korn, kruste, riss, glut, leuchten) in CELL_REGIONS.items():
        for name, hidden in (("MI_Nid_Zellader_" + region, 0.0), ("MI_Nid_Wulst_" + region, 1.0)):
            path = FOLDER + "/" + name
            mi = unreal.load_asset(path) if assets.does_asset_exist(path) else                 tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mi.set_editor_property("parent", cells)
            library.clear_all_material_instance_parameters(mi)
            for key, rgb in (("Zelle", zelle), ("Wand", wand), ("Saum", saum), ("Korn", korn), ("Kruste", kruste), ("Riss", riss), ("Glut", glut)):
                library.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
            library.set_material_instance_scalar_parameter_value(mi, "Leuchten", leuchten)
            library.set_material_instance_scalar_parameter_value(mi, "Verdeckt", hidden)
            assets.save_loaded_asset(mi, False)
            made.append(path)


def main():
    noise = unreal.load_asset(NOISE)
    waves = unreal.load_asset(WAVES)
    if noise is None or waves is None:
        notes.append("missing noise or wave texture")
    else:
        build_liquid(noise, waves)
        build_ridge(noise)
        build_bubble()
        build_mist(noise)
        build_cells()
        region_instances()
    for line in made:
        log("made " + line)
    for line in notes:
        log("NOTE " + line)
    log("done")


main()
