# Das Auge des Dampfauges (Wachbeere + Glimmklee, Boris 14.12.2026): /Game/Vael/Characters/Floromant/Dampf/M_Dampfauge
# Eine Kugel der Engine, die entlang ihrer +X-Achse blickt: gold-tuerkise Iris mit Fasern, schmale Pupille (Pupille 0..1),
# dunkler Rand, rauchiges Augenweiss mit Adern, nass glaenzend. Alles gerechnet, keine Textur.
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreateDampfauge.py" -unattended -nosplash

import unreal

FOLDER = "/Game/Vael/Characters/Floromant/Dampf"
NAME = "M_Dampfauge"
library = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

CODE = """
float3 n = normalize(N);
float r = acos(clamp(n.x, -1.0, 1.0)) / 0.82;
float a = atan2(n.z, n.y);
// Fasern der Iris, in zwei Feinheiten, nicht gleichmaessig
float f1 = sin(a * 43.0 + 3.0 * sin(a * 7.0) + 2.5 * r);
float f2 = sin(a * 97.0 + 4.0 * sin(a * 13.0) - 5.0 * r);
float fibre = 0.5 + 0.32 * f1 + 0.18 * f2;
float wave = 0.06 * sin(a * 9.0 + 1.3) + 0.04 * sin(a * 23.0);
float mixer = smoothstep(0.28, 0.82, r + wave + 0.16 * (fibre - 0.5));
float3 iris = lerp(Innen, Aussen, mixer) * (0.35 + 0.95 * fibre);
// heller Kranz um die Pupille, dunkler Rand
iris += Innen * 0.6 * exp(-pow((r - 0.36) * 8.0, 2.0)) * fibre;
iris *= 1.0 - 0.9 * smoothstep(0.82, 1.0, r);
// Pupille: ein stehender Schlitz, der sich weitet
float2 p = float2(n.y / max(0.36 * Pupille, 0.01), n.z / 0.56);
float slit = smoothstep(0.82, 1.06, length(p));
// Augenweiss: rauchig, mit Adern zum Rand
float vein = pow(saturate(0.5 + 0.5 * sin(a * 17.0 + 5.0 * sin(r * 5.0 + a * 3.0))), 14.0) * smoothstep(1.05, 1.7, r);
float3 white = lerp(float3(0.42, 0.4, 0.36), float3(0.2, 0.17, 0.16), smoothstep(1.0, 2.0, r));
white = lerp(white, float3(0.35, 0.06, 0.04), vein * 0.6);
float inside = 1.0 - smoothstep(0.97, 1.03, r);
float3 colour = lerp(white, iris * slit, inside);
Glut = iris * slit * inside;
return colour;
"""


def main():
    path = FOLDER + "/" + NAME
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def node(cls, x, y, **values):
        expression = library.create_material_expression(material, cls, x, y)
        for key, value in values.items():
            expression.set_editor_property(key, value)
        return expression

    normal = node(unreal.MaterialExpressionVertexNormalWS, -1400, 0)
    local = node(unreal.MaterialExpressionTransform, -1200, 0, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                 transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    ok = library.connect_material_expressions(normal, "", local, "")
    inner = node(unreal.MaterialExpressionVectorParameter, -1200, 200, parameter_name="Innen", default_value=unreal.LinearColor(1.0, 0.5, 0.08, 1.0))
    outer = node(unreal.MaterialExpressionVectorParameter, -1200, 420, parameter_name="Aussen", default_value=unreal.LinearColor(0.02, 0.3, 0.32, 1.0))
    pupil = node(unreal.MaterialExpressionScalarParameter, -1200, 640, parameter_name="Pupille", default_value=0.2)
    glow = node(unreal.MaterialExpressionScalarParameter, -600, 500, parameter_name="Leuchten", default_value=0.6)

    eye = node(unreal.MaterialExpressionCustom, -800, 100, code=CODE, description="Dampfauge", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for name in ("N", "Innen", "Aussen", "Pupille"):
        one = unreal.CustomInput()
        one.set_editor_property("input_name", name)
        inputs.append(one)
    eye.set_editor_property("inputs", inputs)
    extra = unreal.CustomOutput()
    extra.set_editor_property("output_name", "Glut")
    extra.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    eye.set_editor_property("additional_outputs", [extra])
    for source, name, output in ((local, "N", ""), (inner, "Innen", ""), (outer, "Aussen", ""), (pupil, "Pupille", "")):
        ok = library.connect_material_expressions(source, output, eye, name) and ok

    shine = node(unreal.MaterialExpressionMultiply, -400, 400)
    ok = library.connect_material_expressions(eye, "Glut", shine, "A") and ok
    ok = library.connect_material_expressions(glow, "", shine, "B") and ok
    rough = node(unreal.MaterialExpressionConstant, -400, 250, r=0.09)
    ok = library.connect_material_property(eye, "", unreal.MaterialProperty.MP_BASE_COLOR) and ok
    ok = library.connect_material_property(shine, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR) and ok
    ok = library.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS) and ok
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    unreal.log_warning("[Dampfauge] {} connected: {}".format(path, ok))


main()
