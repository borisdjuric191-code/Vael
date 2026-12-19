# Creates the plant arms of the Floromant (Pflanzenarm): the single stalk meshes, the material M_Halm and DA_Pflanzenarm_<Id>.
#
# - Stalks: FBX from Tools/Pflanzenarm/halme_zerlegen.py (cut out of the Tripo model, which stays untouched), standing on +Z with
#   the pivot at the base and a vertex colour ramp R from 0 at the base to 1 at the tip. Imported with vertex colours, no
#   collision, no Nanite (they are bent as spline meshes).
# - M_Halm: masked, two-sided. Silvery tone over the picture of the plant with a light glow; Wind sways the stalk more towards the
#   tip, Spin twirls the tips around the arm axis (ArmPunkt, ArmAchse, set by the game), Wuchs (0-1) shows the stalk from the
#   base to the tip, Schatten turns it into the violet shadow form (Flüsterhalm), Aufleuchten flashes the tip when it fires.
# - Only creates what is missing; M_Halm gets its graph rebuilt when it is older than KIT_VERSION. After such a rebuild run
#   Scripts/BuildSchattenarme.py, which adds the glow mask of the shadow forms to it again (and sets the shadow looks and the new
#   Schlotwinde).
# - Everything lives under /Game/Vael/Characters/Floromant/Pflanzenarm.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/CreatePflanzenarmKit.py"

import os
import unreal

FOLDER = "/Game/Vael/Characters/Floromant/Pflanzenarm"
SOURCES = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Vael_Quellen")
PLANT_FOLDER = "/Game/Vael/Characters/Floromant/Pflanzen"
PROPS = "/Game/Vael/Requisiten/Aschenmark"

library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
created = []
notes = []

KIT_VERSION = 1.4
# The veil material has its own version, so rebuilding it leaves M_Halm alone
VEIL_VERSION = 2.1
EYE_VERSION = 1.3

WATER = "/Game/VFX/Water"
PITCH_SOURCE = WATER + "/Sources/DA_ElementSource_Pitch"

FLAT_NORMAL = "/Engine/EngineMaterials/FlatNormal.FlatNormal"
GREY = "/Engine/ArtTools/RenderToTexture/Textures/127grey.127grey"

# Plant id: stalks of the fingers and the arm (numbers of SM_<Id>_Halm_<n>), a head on the fingertips (SM_<Id>_Kopf),
# values of the material instance (scalars, and colours as tuples) and of the data asset (only set when it is created)
ARMS = {
    "Windhalm": {
        "finger": [1, 2],
        "arm": [3],
        "head": False,
        "values": {},
        "data": {},
    },
    # Long thin thorny stems ending in the glowing heads; the heads fire seeds that burst in flames, like the plant in the garden
    "Glutdistel": {
        "finger": [1, 3],
        "arm": [1, 3],
        "head": True,
        "values": {"Silber": 0.3, "Grundton": (0.13, 0.11, 0.11), "Leuchten": 0.04, "Glut": 5.0, "Leuchtfarbe": (1.0, 0.33, 0.06),
                   "Metall": 0.1, "Rauheit": 0.6},
        "data": {"shot_element": "FIRE", "fire_interval": 0.2, "shot_damage": 5.0, "shot_speed": 1500.0, "shot_radius": 10.0,
                 "burst_radius": 90.0, "burst_damage": 3.0, "finger_length": 45.0, "finger_thickness": 0.2, "tip_size": 14.0,
                 "arm_thickness": 0.35,
                 "rest_wind": 0.2},
    },
    # Boris 2026-10-24: funnel leaves loose along the arm, the cup facing the hand; while aiming they lie against the arm, a pump
    # wave runs down and the finger funnels nest into a barrel. Tap = Tauperle, hold = jet that pushes back. Turquoise plant
    # water that heals no one and waters plants. Stalks and funnel come from Tools/Pflanzenarm/taublatt_trichter.py
    "Taublatt": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": "Trichter",
        "leaf": "Trichter",
        # Boris 2026-10-26: no funnels on long stalks at the hand, but a rose of large petals that folds shut around a hole
        "petal": "Bluetenblatt",
        "values": {"Silber": 0.08, "Leuchten": 0.18, "Leuchtfarbe": (0.3, 1.0, 0.85), "Metall": 0.05, "Rauheit": 0.25},
        "data": {"shot_element": "WATER", "fire_interval": 0.3, "shot_damage": 6.0, "shot_speed": 1400.0, "shot_radius": 11.0,
                 "shot_range": 1000.0, "shot_spread": 1.0, "saft_per_shot": 1.0, "bar_size": 30,
                 "finger_length": 28.0, "finger_thickness": 0.4, "tip_size": 13.0, "fan_angle": 0.0,
                 "arm_thickness": 0.45, "rest_wind": 0.25, "wild_count": 2,
                 "leaf_count": 6, "leaf_size": 13.0, "leaf_open_angle": 55.0, "fingers_form_barrel": True, "barrel_spacing": 6.0,
                 "pump_wave_time": 0.22, "pump_swell": 0.35,
                 "water_source": "/Game/VFX/Water/Sources/DA_ElementSource_Water_Taublatt",
                 "shot_status": "WET", "shot_status_duration": 4.0, "water_radius": 180.0, "water_per_shot": 1.0,
                 "jet_hold_time": 0.3},
    },
    # Boris 2026-11-01: the Pechschuss. The hand works like the Taublatt: a hood of petals folds around the hole, tap = a clot of
    # glowing pitch, hold = a slow tough stream. Pitch is no fire and no water: it slows (status Pitched), its puddles stick,
    # and any fire on it burns twice as hard. Stems from taublatt_trichter.py; the real hood, spadix and leaf of the model from
    # Tools/Pflanzenarm/harzkolben_teile.py: three hoods fold around the hand, the spadices stack into the barrel
    "Harzkolben": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": "Kolben",
        "leaf": "Blatt",
        "petal": "Kapuze",
        "core": "Kolben",
        "props": "/Game/Vael/Requisiten/Wurzelforst",
        # The real picture with its glowing resin, as on the plant in the moor
        "values": {"Silber": 0.05, "Leuchten": 0.1, "Leuchtfarbe": (1.0, 0.4, 0.08), "Metall": 0.05, "Rauheit": 0.35},
        "data": {"shot_element": "EARTH", "fire_interval": 0.55, "shot_damage": 5.0, "shot_speed": 1150.0, "shot_radius": 13.0,
                 "shot_range": 900.0, "shot_spread": 2.0, "saft_per_shot": 1.2, "bar_size": 20,
                 "finger_length": 28.0, "finger_thickness": 0.4, "tip_size": 15.0, "fan_angle": 0.0,
                 "arm_thickness": 0.45, "rest_wind": 0.2, "wild_count": 2,
                 "leaf_count": 0, "core_length": 32.0, "fingers_form_barrel": True, "barrel_spacing": 9.0,
                 "pump_wave_time": 0.3, "pump_swell": 0.2,
                 "inner_petals": 0, "outer_petals": 2, "petal_size": 26.0, "rose_open_angle": 25.0, "rose_closed_angle": 8.0,
                 "rose_hole_radius": 0.5, "part_material": "/Game/Vael/Requisiten/Wurzelforst/Harzkolben/M_WF_Harzkolben",
                 "water_source": PITCH_SOURCE,
                 "shot_status": "PITCHED", "shot_status_duration": 5.0, "water_per_shot": 1.5,
                 "jet_hold_time": 0.35, "jet_damage_per_second": 4.0, "jet_range": 650.0, "jet_push": 80.0,
                 "jet_shots_per_second": 3.0},
    },
    # Boris 2026-11-02: the hand of the Feenragwurz shoots nothing: blossoms from the real model (feenragwurz_teile.py) sit on the
    # hand and along the arm, and real fairies, the same as in the Hain, follow their scent
    "Feenragwurz": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": False,
        "leaf": "Bluete",
        "petal": "Bluete",
        "props": "/Game/Vael/Requisiten/Wurzelforst",
        "values": {"Silber": 0.05, "Leuchten": 0.08, "Leuchtfarbe": (0.5, 0.95, 0.75), "Metall": 0.05, "Rauheit": 0.4},
        "data": {"fairies": True, "fairy_mesh": "/Game/Vael/Requisiten/Wurzelforst/Ragwurzfee/SM_Ragwurzfee",
                 "fairy_material": "/Game/Vael/Requisiten/Wurzelforst/Ragwurzfee/M_WF_Ragwurzfee",
                 "part_material": FOLDER + "/Feenragwurz/M_Feenragwurz_Bluete",
                 "finger_length": 12.0, "finger_thickness": 0.3, "fan_angle": 0.0, "arm_thickness": 0.4, "rest_wind": 0.25, "wild_count": 2,
                 "leaf_count": 3, "leaf_size": 22.0, "leaf_open_angle": 60.0,
                 "inner_petals": 0, "outer_petals": 3, "petal_size": 24.0, "rose_open_angle": 50.0, "rose_closed_angle": 10.0,
                 "rose_hole_radius": 0.5},
    },
    # Boris 2026-10-26: the shield hand. No shots; held, the forearm comes up before the face and clover overgrows the arm, a
    # glass dome rises around her. Golden stalks with flame buds from halme_zerlegen.py (kopf), the clover leaf from
    # Tools/Pflanzenarm/glimmklee_blatt.py, the vine from ranke_bauen.py
    "Glimmklee": {
        "finger": [1, 2],
        "arm": [1, 2],
        # Boris 2026-10-26: no long stalks, many glowing clover leaves (the fingertips end in a leaf, see TuneGlimmklee.py)
        "head": "Blatt",
        "leaf": "Blatt",
        "values": {"Silber": 0.0, "Leuchten": 0.3, "Leuchtfarbe": (0.35, 1.0, 0.15), "Glut": 2.0, "Metall": 0.05, "Rauheit": 0.5},
        "data": {"shield": True, "finger_length": 7.0, "finger_thickness": 0.18, "tip_size": 12.0, "fan_angle": 0.0,
                 "arm_thickness": 0.3, "rest_wind": 0.3, "wild_count": 0, "overgrowth_wild_count": 0, "vine_count": 2,
                 "vine_thickness": 0.6, "leaf_count": 18, "leaf_size": 12.0, "leaf_open_angle": 30.0},
    },
    # Boris 2026-10-26 (inspired by Hanami): a big rose on the shoulder, the whole arm whipping thorn vines that take hold of an
    # ally and heal (Blutrose: drain an enemy). The blossom from Tools/Pflanzenarm/russrose_bluete.py, the vine from ranke_bauen.py
    "Russrose": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": False,
        "shoulder": "Bluete",
        "values": {"Silber": 0.0, "Leuchten": 0.03, "Grundton": (1.0, 1.0, 1.0), "Leuchtfarbe": (0.25, 1.0, 0.5), "Metall": 0.1, "Rauheit": 0.45},
        "data": {"vine_arm": True, "arm_vine_count": 7, "arm_vine_length": 80.0, "arm_vine_thickness": 0.75, "shoulder_rose_size": 40.0,
                 "rest_wind": 0.2},
    },
    # Boris 2026-10-26: the whole hand is a shut poppy bud; held, the arm is a mortar aiming up that draws back the longer it charges
    # and throws a glowing seed capsule in an arc (Schwarzmohn: sleep pollen). Petal and capsule from
    # Tools/Pflanzenarm/funkenmohn_knospe.py, stalks from halme_zerlegen.py, the vine from ranke_bauen.py
    "Funkenmohn": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": False,
        "petal": "Bluetenblatt",
        "capsule": "Kapsel",
        "values": {"Silber": 0.0, "Leuchten": 0.05, "Glut": 0.9, "Leuchtfarbe": (1.0, 0.42, 0.08), "Metall": 0.05, "Rauheit": 0.5},
        "data": {"mortar": True, "shot_element": "FIRE", "fire_interval": 0.7, "shot_range": 1300.0, "saft_per_shot": 2.0, "bar_size": 24,
                 "finger_length": 10.0, "finger_thickness": 0.3, "fan_angle": 0.0, "arm_thickness": 0.4, "wild_count": 2,
                 "rest_wind": 0.25, "inner_petals": 4, "outer_petals": 5, "petal_size": 15.0, "rose_open_angle": 70.0,
                 "rose_closed_angle": 22.0, "rose_hole_radius": 0.5},
    },
    # Boris 2026-10-27: the hand stays, bindweed winds from the wrist to the shoulder with golden trumpets that turn forward like
    # horns while aiming, and three long tendrils hang from the fingers: tapped they lash a fan, held one shoots out as a lasso.
    # Stems, trumpet and heart leaf from Tools/Pflanzenarm/schlotwinde_trichter.py (the Tripo bush is too tangled to cut), the
    # vine from ranke_bauen.py
    "Schlotwinde": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": "Blatt",
        "leaf": "Trichter",
        "values": {"Silber": 0.0, "Leuchten": 0.06, "Leuchtfarbe": (1.0, 0.75, 0.2), "Metall": 0.05, "Rauheit": 0.5},
        "data": {"lasso": True, "shot_element": "EARTH", "fire_interval": 0.45, "saft_per_shot": 2.0, "bar_size": 40, "shot_range": 900.0,
                 "finger_length": 14.0, "finger_thickness": 1.0, "tip_size": 9.0, "fan_angle": 10.0, "arm_thickness": 1.3,
                 "wrap_count": 4, "wrap_turns": 1.2, "wild_count": 2, "rest_wind": 0.3,
                 "leaf_count": 7, "leaf_size": 11.0, "leaf_open_angle": 60.0},
    },
    # Boris 2026-11-02: the Mondtraufe arm, cuff and drop vine (B+C). A ruffled collar of sepals at the wrist, wine outside and
    # pearl inside, its fringe of threads with Mondtropfen hanging over the hand, the palm glowing; a vine up the forearm with
    # three Mondtropfen as the charges. It raises a veil of light (AVaelMoonVeil) instead of shooting. Stalks and stalk piece from
    # Tools/Pflanzenarm/mondtraufe_teile.py, the sepal from Tools/Loot/vael_loot_baukasten.py, the vine from ranke_bauen.py
    "Mondtraufe": {
        "finger": [1, 2],
        "arm": [1, 2],
        "head": False,
        "petal": "Kelchblatt",
        "props": "/Game/Vael/Requisiten/Wurzelforst",
        "values": {"Silber": 0.8, "Grundton": (0.42, 0.25, 0.3), "Leuchten": 0.04, "Leuchtfarbe": (1.0, 0.6, 0.82), "Metall": 0.05, "Rauheit": 0.55},
        "data": {"veil": True, "veil_width": 450.0, "veil_height": 300.0, "veil_distance": 220.0, "veil_seconds": 8.0, "veil_arch": 0.4,
                 "veil_enemy_scale": 0.0, "veil_allied_scale": 1.3, "veil_drops": 10, "veil_color": (1.0, 0.42, 0.7),
                 "drop_mesh": "/Game/Vael/Items/Loot/Modelle/SM_Mondtropfen",
                 "drop_material": "/Game/Vael/Items/Loot/Materialien/MI_Loot_Mondtropfen",
                 "veil_material": FOLDER + "/M_Mondtraufe_Schleier",
                 "thread_material": "/Game/Vael/Requisiten/Wurzelforst/Mondtraufe/M_Mondtraufe_Faden",
                 "part_material": "/Game/Vael/Requisiten/Wurzelforst/Mondtraufe/M_Mondtraufe_Blatt",
                 "fringe_count": 6, "fringe_length": (6.0, 14.0), "arm_drop_scale": 0.45,
                 "bar_size": 3, "bar_refill_per_second": 0.25, "bar_refill_delay": 1.0, "fire_interval": 1.0, "saft_per_shot": 6.0,
                 "inner_petals": 4, "outer_petals": 6, "petal_size": 9.0, "rose_open_angle": 48.0, "rose_closed_angle": 20.0,
                 "rose_hole_radius": 3.5, "rest_wind": 0.2, "wild_count": 1, "arm_thickness": 0.6},
    },
    # Boris 2026-11-03 (Beerenwurf): petrol stalks of the shrub with an eye berry on every fingertip; a shot throws the berry in
    # an arc, on the ground it opens as a blinking eye that confuses a share of the enemies around (AVaelEyeBerry), shadow:
    # Lauerbeere paralyses. Stalks from halme_zerlegen.py (SM_Wachbeere), berry from Tools/Pflanzenarm/wachbeere_beere.py
    "Wachbeere": {
        "finger": [1, 2, 3],
        "arm": [1, 2, 3],
        "head": True,
        "props": "/Game/Vael/Requisiten/Wurzelforst",
        "values": {"Silber": 0.1, "Leuchten": 0.05, "Leuchtfarbe": (0.3, 0.95, 0.9), "Metall": 0.05, "Rauheit": 0.5},
        "data": {"eye_berry": True, "part_material": FOLDER + "/M_Wachbeere_Beere", "eye_ring_material": FOLDER + "/M_Wachbeere_Ring",
                 "eye_radius": 450.0, "eye_seconds": 5.0, "eye_pulse": 1.5, "eye_confuse_seconds": 3.0, "eye_stare_seconds": 1.2,
                 "eye_throw_range": 900.0, "eye_ground_scale": 4.0, "fire_interval": 0.9, "bar_size": 10, "saft_per_shot": 4.0,
                 "tip_size": 8.0, "finger_length": 30.0, "finger_thickness": 0.35, "fan_angle": 12.0, "arm_thickness": 0.5,
                 "wild_count": 1, "rest_wind": 0.25},
    },
    # Boris 2026-11-19: the hand becomes a snapping maw like a flytrap; tapped it snaps, held it shoots out on a vine and drags
    # the enemy to her. Stalks and bud (tower crown) from halme_zerlegen.py (kopf), the maw lobe (both halves, built without
    # Tripo) from Tools/Pflanzenarm/schnappwurz_maul.py, the vine from ranke_bauen.py; the picture is the creature's
    # (Kreaturen/Wurzelforst)
    "Schnappwurz": {
        "finger": [1, 3],
        "arm": [1, 2],
        "head": True,
        "extra": ["Maul"],
        "props": "/Game/Vael/Kreaturen/Wurzelforst",
        "values": {"Silber": 0.0, "Leuchten": 0.04, "Leuchtfarbe": (0.9, 0.25, 0.2), "Metall": 0.05, "Rauheit": 0.55},
        "data": {"jaw": True, "jaw_upper_mesh": FOLDER + "/Schnappwurz/SM_Schnappwurz_Maul",
                 "jaw_lower_mesh": FOLDER + "/Schnappwurz/SM_Schnappwurz_Maul", "jaw_size": 32.0,
                 "shot_element": "EARTH", "fire_interval": 0.55, "saft_per_shot": 3.0, "bar_size": 20, "shot_range": 450.0,
                 "finger_length": 20.0, "finger_thickness": 0.6, "tip_size": 12.0, "fan_angle": 8.0, "arm_thickness": 1.0,
                 "wild_count": 2, "rest_wind": 0.2},
    },
}


def log(message):
    unreal.log_warning("[CreatePflanzenarmKit] " + message)


class Graph:
    """Places material nodes in columns and checks every link (as in BuildRiesenpilze.py)"""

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

    def one(self, expression_class, column, a):
        expression = self.node(expression_class, column)
        self.link(a, expression)
        return expression

    def mul(self, column, a, b):
        return self.op(unreal.MaterialExpressionMultiply, column, a, b)

    def add(self, column, a, b):
        return self.op(unreal.MaterialExpressionAdd, column, a, b)

    def sub(self, column, a, b):
        return self.op(unreal.MaterialExpressionSubtract, column, a, b)

    def mask(self, source, column, r=True, g=True, b=True, a=False):
        expression = self.node(unreal.MaterialExpressionComponentMask, column, r=r, g=g, b=b, a=a)
        self.link(source, expression)
        return expression

    def lerp(self, a, b, alpha, column):
        expression = self.node(unreal.MaterialExpressionLinearInterpolate, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        self.link(alpha, expression, "Alpha")
        return expression

    def saturate(self, source, column):
        return self.one(unreal.MaterialExpressionSaturate, column, source)

    def grey(self, source, column):
        expression = self.node(unreal.MaterialExpressionDesaturation, column)
        self.link(source, expression)
        self.link(self.const(1.0, column + 1), expression, "Fraction")
        return expression

    def append(self, a, b, column):
        expression = self.node(unreal.MaterialExpressionAppendVector, column)
        self.link(a, expression, "A")
        self.link(b, expression, "B")
        return expression


# ---------------------------------------------------------------- Stalk meshes

def import_stalk(plant, index):
    return import_mesh(plant, "SM_{}_Halm_{}".format(plant, index), 50.0)


def import_mesh(plant, name, min_height):
    path = "{}/{}/{}".format(FOLDER, plant, name)
    if assets.does_asset_exist(path):
        existing = unreal.load_asset(path)
        # Stalks are 100 cm long, heads 10 cm; the first export came out a hundred times too small
        if existing.get_bounding_box().max.z > min_height:
            return existing
        notes.append(name + " was imported at the wrong scale, imported again")
        assets.delete_asset(path)

    fbx = os.path.join(SOURCES, plant, "05_pflanzenarm", name + ".fbx")
    if not os.path.exists(fbx):
        notes.append("missing " + fbx + " (run Tools/Pflanzenarm/halme_zerlegen.py first)")
        return None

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
    # UV channel 1 holds the ramp from base to tip; a lightmap UV must not be written over it
    data.set_editor_property("generate_lightmap_u_vs", False)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", "{}/{}".format(FOLDER, plant))
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    tools.import_asset_tasks([task])

    mesh = unreal.load_asset(path)
    if mesh is None:
        notes.append("import failed: " + name)
        return None

    # Bent along splines, so no Nanite; nothing collides with them
    nanite = mesh.get_editor_property("nanite_settings")
    if nanite.get_editor_property("enabled"):
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
    # (EditorStaticMeshLibrary reports 0 UV channels and no vertex colours for every mesh in the commandlet, so they are not checked here)
    unreal.EditorStaticMeshLibrary.remove_collisions(mesh)
    unreal.EditorStaticMeshLibrary.set_generate_lightmap_uv(mesh, False)

    # Interchange may bring a material along; the arm sets its own
    for material_path in assets.list_assets("{}/{}".format(FOLDER, plant), recursive=False):
        loaded = unreal.load_asset(material_path)
        if isinstance(loaded, (unreal.Material, unreal.MaterialInstance, unreal.Texture)) and loaded.get_name() not in ("MI_Halm_" + plant,):
            notes.append("imported along (unused): " + material_path)
    assets.save_loaded_asset(mesh, False)
    created.append(path)
    return mesh


# ---------------------------------------------------------------- M_Halm

def new_material(name, version=KIT_VERSION):
    path = "{}/{}".format(FOLDER, name)
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        if "KitVersion" in [str(parameter) for parameter in library.get_scalar_parameter_names(material)]:
            if library.get_material_default_scalar_parameter_value(material, "KitVersion") >= version - 0.001:
                return None
        library.delete_all_material_expressions(material)
        # Nodes of older graphs survive that in the commandlet; with two parameters of one name the older default wins
        for expression in list(unreal.ObjectIterator(unreal.MaterialExpression)):
            if expression.get_outer() == material:
                library.delete_material_expression(material, expression)
        created.append(path + " (graph rebuilt)")
        return material
    created.append(path)
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def build_stalk_material():
    material = new_material("M_Halm")
    if material is None:
        return unreal.load_asset(FOLDER + "/M_Halm")

    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("opacity_mask_clip_value", 0.5)
    material.set_editor_property("used_with_spline_meshes", True)
    # Stalks bent every frame write no motion vectors: TSR would drag smears behind them (Boris 2026-12-18)
    material.set_editor_property("has_pixel_animation", True)

    g = Graph(material)
    g.scalar("KitVersion", KIT_VERSION, 12)

    # The ramp from 0 at the base to 1 at the tip: UV channel 1 (the meshes carry it as vertex colour R too, which not every importer keeps)
    ramp_uv = g.node(unreal.MaterialExpressionTextureCoordinate, 11, coordinate_index=1)
    ramp = g.mask(ramp_uv, 10, r=True, g=False, b=False)
    ramp2 = g.mul(9, ramp, ramp)

    # Colour: the picture of the plant, pulled towards a silvery tone; the shadow form is violet
    picture = g.node(unreal.MaterialExpressionTextureSampleParameter2D, 10, parameter_name="Textur",
                     texture=unreal.load_asset(PROPS + "/Windhalm/T_Windhalm_basecolor"))
    picture_rgb = g.mask(picture, 9)
    grey = g.grey(picture_rgb, 8)
    silver = g.mul(7, g.mul(8, grey, g.vector("Grundton", (0.80, 0.90, 0.95), 9)), g.const(1.35, 8))
    light = g.lerp(picture_rgb, silver, g.scalar("Silber", 0.35, 8), 6)
    shadow_tone = g.mul(6, grey, g.vector("Schattenton", (0.48, 0.28, 0.70), 7))
    shadow = g.scalar("Schatten", 0.0, 6)
    albedo = g.lerp(light, g.mul(5, shadow_tone, g.const(1.4, 6)), shadow, 4)

    # Glow: faint along the stalk, more towards the tip; the firing tip flashes
    glow_color = g.lerp(g.vector("Leuchtfarbe", (0.55, 0.95, 1.0), 8), g.vector("Schattenleuchten", (0.70, 0.35, 1.0), 8), shadow, 6)
    along = g.add(7, g.const(0.3, 8), g.mul(8, ramp, g.const(0.7, 9)))
    resting = g.mul(5, g.mul(6, glow_color, along), g.scalar("Leuchten", 0.12, 6))
    tip = g.mul(7, ramp2, ramp2)
    flash = g.mul(5, g.mul(6, glow_color, tip), g.mul(6, g.scalar("Aufleuchten", 0.0, 7), g.const(8.0, 7)))
    # Glut: the reddish parts of the picture shine in their own colour (the embers of the Glutdistel); 0 for other plants
    red = g.mask(picture, 8, r=True, g=False, b=False)
    green = g.mask(picture, 8, r=False, g=True, b=False)
    ember = g.saturate(g.mul(6, g.sub(7, g.sub(8, red, green), g.const(0.18, 8)), g.const(4.0, 7)), 5)
    embers = g.mul(4, g.mul(5, picture_rgb, ember), g.scalar("Glut", 0.0, 5))
    emissive = g.add(3, g.add(4, resting, flash), embers)

    # Growing from the base to the tip
    grow = g.mul(5, g.scalar("Wuchs", 1.0, 6), g.const(1.06, 6))
    opacity = g.saturate(g.mul(3, g.sub(4, grow, ramp), g.const(40.0, 4)), 2)

    # Sway: more towards the tip, each stalk in its own time
    world = g.node(unreal.MaterialExpressionWorldPosition, 11)
    world_xy = g.mask(world, 10, r=True, g=True, b=False)
    dot = g.node(unreal.MaterialExpressionDotProduct, 9)
    g.link(world_xy, dot, "A")
    g.link(g.node(unreal.MaterialExpressionConstant2Vector, 10, r=1.0, g=1.0), dot, "B")
    place = g.mul(8, dot, g.const(0.004, 9))
    time = g.node(unreal.MaterialExpressionTime, 10)
    phase = g.add(7, g.add(8, g.mul(9, time, g.scalar("WindTempo", 1.6, 10)), g.scalar("Zeitversatz", 0.0, 9)), place)
    sway_x = g.one(unreal.MaterialExpressionSine, 6, phase)
    sway_y = g.mul(5, g.one(unreal.MaterialExpressionCosine, 6, g.mul(7, phase, g.const(0.8, 8))), g.const(0.6, 6))
    sway = g.append(g.append(sway_x, sway_y, 5), g.const(0.0, 5), 4)
    sway_amount = g.mul(4, g.mul(5, g.scalar("Wind", 0.35, 6), g.scalar("Schwingweite", 7.0, 6)), ramp2)
    sway_offset = g.mul(3, sway, sway_amount)

    # Spin: the tips twirl around the arm axis, more the farther out they are
    rotate = g.node(unreal.MaterialExpressionRotateAboutAxis, 4)
    g.link(g.vector("ArmAchse", (0.0, 0.0, 1.0), 6), rotate, "NormalizedRotationAxis")
    g.link(g.mul(5, g.scalar("Spin", 0.0, 6), ramp), rotate, "RotationAngle")
    g.link(g.vector("ArmPunkt", (0.0, 0.0, 0.0), 6), rotate, "PivotPoint")
    g.link(world, rotate, "Position")
    offset = g.add(2, sway_offset, rotate)

    normal_map = g.node(unreal.MaterialExpressionTextureSampleParameter2D, 4, parameter_name="Normalkarte",
                        texture=unreal.load_asset(PROPS + "/Windhalm/T_Windhalm_normal") or unreal.load_asset(FLAT_NORMAL),
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)

    library.connect_material_property(albedo, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(normal_map, "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(g.scalar("Metall", 0.35, 2), "", unreal.MaterialProperty.MP_METALLIC)
    library.connect_material_property(g.scalar("Rauheit", 0.4, 2), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    library.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def make_instance(parent, plant, values, props=PROPS):
    name = "MI_Halm_" + plant
    path = "{}/{}".format(FOLDER, name)
    # VAEL_NUR_ARM=<Id> writes the values into an existing instance again
    if assets.does_asset_exist(path) and os.environ.get("VAEL_NUR_ARM") != plant:
        return unreal.load_asset(path)
    if assets.does_asset_exist(path):
        instance = unreal.load_asset(path)
        for key, value in values.items():
            if isinstance(value, tuple):
                library.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
            else:
                library.set_material_instance_scalar_parameter_value(instance, key, value)
        assets.save_loaded_asset(instance, False)
        return instance
    instance = tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, parent)
    for key, value in values.items():
        if isinstance(value, tuple):
            library.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
        else:
            library.set_material_instance_scalar_parameter_value(instance, key, value)
    picture = unreal.load_asset("{}/{}/T_{}_basecolor".format(props, plant, plant))
    if picture is not None:
        library.set_material_instance_texture_parameter_value(instance, "Textur", picture)
    normal = unreal.load_asset("{}/{}/T_{}_normal".format(props, plant, plant))
    if normal is not None:
        library.set_material_instance_texture_parameter_value(instance, "Normalkarte", normal)
    assets.save_loaded_asset(instance, False)
    created.append(path)
    return instance


# ---------------------------------------------------------------- DA_Pflanzenarm_<Id>

def data_value(key, value):
    """A value of the data asset as Unreal wants it: enums by name, assets by path"""
    if key == "shot_element":
        return getattr(unreal.VaelElement, value)
    if key == "shot_status":
        return getattr(unreal.VaelStatus, value)
    if isinstance(value, tuple) and len(value) == 3:
        return unreal.LinearColor(value[0], value[1], value[2], 1.0)
    if isinstance(value, tuple) and len(value) == 2:
        return unreal.Vector2D(value[0], value[1])
    if isinstance(value, str) and value.startswith("/Game/"):
        loaded = unreal.load_asset(value)
        if loaded is None:
            notes.append("missing " + value)
        return loaded
    return value


def make_arm(plant, finger_meshes, arm_meshes, head, vine, material, values, leaf=None, petal=None):
    path = "{}/DA_Pflanzenarm_{}".format(FOLDER, plant)
    # VAEL_NUR_ARM=<Id> also writes all meshes and values of that arm into an existing asset
    rewrite = os.environ.get("VAEL_NUR_ARM") == plant
    if assets.does_asset_exist(path) and not rewrite:
        # Fields that came later are filled in while they are still empty
        data = unreal.load_asset(path)
        if vine is not None and len(data.get_editor_property("vine_meshes")) == 0:
            data.set_editor_property("vine_meshes", [vine])
            assets.save_loaded_asset(data, False)
            created.append(path + " (vines)")
        if petal is not None and data.get_editor_property("petal_mesh") is None:
            data.set_editor_property("petal_mesh", petal)
            assets.save_loaded_asset(data, False)
            created.append(path + " (rose)")
        return
    if assets.does_asset_exist(path):
        data = unreal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantArmData)
        data = tools.create_asset("DA_Pflanzenarm_" + plant, FOLDER, unreal.VaelPlantArmData, factory)
    plant_data = unreal.load_asset("{}/DA_Pflanze_{}".format(PLANT_FOLDER, plant))
    if plant_data is not None:
        data.set_editor_property("plant", plant_data)
    data.set_editor_property("finger_meshes", [m for m in finger_meshes if m is not None])
    data.set_editor_property("arm_meshes", [m for m in arm_meshes if m is not None])
    data.set_editor_property("material", material)
    if head is not None:
        data.set_editor_property("tip_mesh", head)
    if vine is not None:
        data.set_editor_property("vine_meshes", [vine])
    if leaf is not None:
        data.set_editor_property("leaf_mesh", leaf)
    if petal is not None:
        data.set_editor_property("petal_mesh", petal)
    for key, value in values.items():
        data.set_editor_property(key, data_value(key, value))
    assets.save_loaded_asset(data, False)
    created.append(path)


def make_blossom_material():
    """The blossoms of the Feenragwurz on the arm: the picture of the model is pale, here it glows like the drawing, saturated,
    the rims pink, the middles turquoise"""
    path = FOLDER + "/Feenragwurz/M_Feenragwurz_Bluete"
    if assets.does_asset_exist(path):
        material = unreal.load_asset(path)
        library.delete_all_material_expressions(material)
    else:
        material = tools.create_asset("M_Feenragwurz_Bluete", FOLDER + "/Feenragwurz", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", True)
    props = "/Game/Vael/Requisiten/Wurzelforst/Feenragwurz/T_Feenragwurz_"
    g = Graph(material)
    picture = g.node(unreal.MaterialExpressionTextureSample, 9, texture=unreal.load_asset(props + "basecolor"))
    rgb = g.mask(picture, 8)
    saturated = g.lerp(g.grey(rgb, 7), rgb, g.scalar("Sattheit", 1.45, 7), 6)
    red = g.mask(picture, 8, r=True, g=False, b=False)
    green = g.mask(picture, 8, r=False, g=True, b=False)
    # Pink where the red of the rims wins, jewel turquoise everywhere else
    rim = g.saturate(g.mul(6, g.add(7, g.sub(8, red, green), g.const(0.03, 8)), g.const(9.0, 7)), 5)
    colour = g.lerp(g.mul(5, saturated, g.vector("Mitte", (0.45, 0.9, 1.0), 6)),
                    g.mul(5, saturated, g.vector("Rand", (1.6, 0.55, 0.95), 6)), rim, 4)
    library.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.connect_material_property(g.mul(3, colour, g.scalar("Leuchten", 0.12, 4)), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    normal_map = g.node(unreal.MaterialExpressionTextureSample, 4, texture=unreal.load_asset(props + "normal"),
                        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    library.connect_material_property(normal_map, "RGB", unreal.MaterialProperty.MP_NORMAL)
    library.connect_material_property(g.const(0.45, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)


def make_eye_berry_materials():
    """The eye berries of the Wachbeere arm (Tools/Pflanzenarm/wachbeere_beere.py, UV v from the stalk end 0 to the eye 1):
    M_Wachbeere_Beere ombre turquoise -> magenta -> raspberry with a glowing pale turquoise iris that opens with Offen (0-1);
    Schatten turns it into the Lauerbeere, dark wine to black with a red pupil. M_Wachbeere_Ring: the ring of its gaze on the
    ground (additive, Farbe, Staerke)"""
    def ramp(g, source, low, high, column):
        return g.saturate(g.mul(column, g.sub(column + 1, source, g.const(low, column + 2)), g.const(1.0 / (high - low), column + 1)), column - 1)

    material = new_material("M_Wachbeere_Beere", EYE_VERSION)
    if material is not None:
        g = Graph(material)
        g.scalar("KitVersion", EYE_VERSION, 14)
        # The FBX import flips V: 1 - v runs from the stalk end (0) to the eye (1) again
        v = g.sub(11, g.const(1.0, 12), g.mask(g.node(unreal.MaterialExpressionTextureCoordinate, 13), 12, r=False, g=True, b=False))
        shadow = g.scalar("Schatten", 0.0, 6)
        lower = g.lerp(g.vector("Stielton", (0.05, 0.45, 0.45), 10), g.vector("Mitte", (0.62, 0.06, 0.42), 10), ramp(g, v, 0.05, 0.45, 9), 7)
        body = g.lerp(lower, g.vector("Spitze", (0.55, 0.03, 0.14), 8), ramp(g, v, 0.45, 0.8, 7), 6)
        dark = g.lerp(g.vector("SchattenMitte", (0.18, 0.01, 0.04), 8), g.vector("SchattenSpitze", (0.03, 0.005, 0.01), 8), ramp(g, v, 0.3, 0.8, 7), 6)
        body = g.lerp(body, dark, shadow, 5)
        # The eye opens from its middle like a lid drawn back: Offen 1 shows the last 30 % towards the tip
        edge = g.sub(9, g.const(1.0, 10), g.mul(10, g.scalar("Offen", 1.0, 11), g.const(0.2, 11)))
        eye = g.saturate(g.mul(7, g.sub(8, v, edge), g.const(60.0, 8)), 6)
        pupil = ramp(g, v, 0.93, 0.95, 7)
        iris_colour = g.lerp(g.vector("Iris", (0.08, 0.8, 0.75), 7), g.vector("SchattenIris", (0.12, 0.0, 0.02), 7), shadow, 5)
        pupil_colour = g.lerp(g.vector("Pupille", (0.02, 0.05, 0.08), 7), g.vector("SchattenPupille", (1.0, 0.05, 0.03), 7), shadow, 5)
        eye_colour = g.lerp(iris_colour, pupil_colour, pupil, 4)
        colour = g.lerp(body, eye_colour, eye, 3)
        # Light: the iris glows; in the shadow only the pupil burns red
        glow_mask = g.lerp(g.mul(5, eye, g.sub(6, g.const(1.0, 7), pupil)), g.mul(5, eye, pupil), shadow, 4)
        glow = g.mul(2, g.mul(3, eye_colour, glow_mask), g.mul(3, g.scalar("Leuchten", 1.0, 4), g.const(1.6, 4)))
        library.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
        library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        library.connect_material_property(g.lerp(g.const(0.35, 4), g.const(0.12, 4), eye, 3), "", unreal.MaterialProperty.MP_ROUGHNESS)
        library.recompile_material(material)
        assets.save_loaded_asset(material, False)

    material = new_material("M_Wachbeere_Ring", EYE_VERSION)
    if material is not None:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        g = Graph(material)
        g.scalar("KitVersion", EYE_VERSION, 14)
        uv = g.node(unreal.MaterialExpressionTextureCoordinate, 13)
        centre = g.sub(12, uv, g.node(unreal.MaterialExpressionConstant2Vector, 13, r=0.5, g=0.5))
        distance = g.mul(10, g.one(unreal.MaterialExpressionLength, 11, centre), g.const(2.0, 11))
        # A thin bright rim at the edge of the gaze and a faint glow inside, breathing
        rim = g.saturate(g.sub(8, g.const(1.0, 9), g.mul(9, g.one(unreal.MaterialExpressionAbs, 10, g.sub(11, distance, g.const(0.95, 12))), g.const(35.0, 10))), 7)
        inside = g.mul(7, g.saturate(g.sub(8, g.const(1.0, 9), distance), 8), g.const(0.05, 8))
        shape = g.add(5, rim, inside)
        glow = g.mul(3, g.mul(4, g.vector("Farbe", (0.25, 0.95, 0.9), 5), shape), g.mul(4, g.scalar("Staerke", 1.0, 5), g.const(2.0, 5)))
        library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        library.recompile_material(material)
        assets.save_loaded_asset(material, False)


def make_veil_material():
    """The veil of the Mondtraufe arm (AVaelMoonVeil): additive light, a faint rose sheet with brighter streaks running down,
    soft at all edges; a hit sends a ring of light out from its point in the world (WellenOrt, WellenRadius in cm, Welle 0-1)"""
    material = new_material("M_Mondtraufe_Schleier", VEIL_VERSION)
    if material is None:
        return
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    g = Graph(material)
    g.scalar("KitVersion", VEIL_VERSION, 14)

    def sample(uv, column):
        node = g.node(unreal.MaterialExpressionTextureSample, column, texture=unreal.load_asset("/Game/Vael/Effects/Feuer/T_Feuer_Rauschen"),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        g.link(uv, node, "UVs")
        return g.mask(node, column - 1, r=True, g=False, b=False)

    def power(base, exponent, column):
        node = g.node(unreal.MaterialExpressionPower, column, const_exponent=exponent)
        g.link(base, node, "Base")
        return node

    def sine(source, column):
        return g.one(unreal.MaterialExpressionSine, column, source)

    uv = g.node(unreal.MaterialExpressionTextureCoordinate, 13)
    u = g.mask(uv, 12, r=True, g=False, b=False)
    v = g.mask(uv, 12, r=False, g=True, b=False)
    drift = g.mul(11, g.node(unreal.MaterialExpressionTime, 12), g.scalar("Fliessen", 0.3, 12))

    # Streaks: thin across, long along the fall, two layers drifting down at different speeds
    first = g.append(g.mul(10, u, g.const(9.0, 11)), g.add(10, g.mul(11, v, g.const(0.6, 12)), drift), 9)
    second = g.append(g.mul(10, u, g.const(17.0, 11)), g.add(10, g.mul(11, v, g.const(1.1, 12)), g.mul(11, drift, g.const(1.6, 12))), 9)
    streaks = power(g.mul(7, g.mul(8, sample(first, 9), sample(second, 9)), g.const(2.4, 8)), 2.2, 6)

    # The ring of a hit, in world space so it doesn't care how the plane lies
    distance = g.node(unreal.MaterialExpressionDistance, 9)
    g.link(g.node(unreal.MaterialExpressionWorldPosition, 10), distance, "A")
    g.link(g.vector("WellenOrt", (0.0, 0.0, -100000.0), 10), distance, "B")
    off_ring = g.one(unreal.MaterialExpressionAbs, 7, g.sub(8, distance, g.scalar("WellenRadius", 0.0, 9)))
    ring = g.mul(5, g.saturate(g.sub(6, g.const(1.0, 7), g.mul(7, off_ring, g.const(0.05, 8))), 6), g.scalar("Welle", 0.0, 6))

    # Soft at its sides and both ends
    sides = power(sine(g.mul(9, u, g.const(0.5, 10)), 8), 1.3, 7)
    ends = power(sine(g.mul(9, v, g.const(0.5, 10)), 8), 0.6, 7)
    fill = g.add(4, g.add(5, g.scalar("Flaeche", 0.22, 6), streaks), g.mul(5, ring, g.const(2.0, 6)))
    # The top edge is a round arch: falls by BogenTiefe (cm) at the sides; Hoehe is the height the curtain has open now (cm).
    # LocalPosition of the engine plane runs -50..50, +X across, -Y up (as the curtain stands)
    local = g.node(unreal.MaterialExpressionLocalPosition, 12)
    across = g.mul(10, g.mask(local, 11, r=True, g=False, b=False), g.const(0.02, 11))
    below_top = g.mul(9, g.mul(10, g.add(11, g.const(50.0, 12), g.mask(local, 12, r=False, g=True, b=False)), g.const(0.01, 11)), g.scalar("Hoehe", 300.0, 10))
    circle = g.one(unreal.MaterialExpressionSquareRoot, 8, g.saturate(g.sub(9, g.const(1.0, 10), g.mul(10, across, across)), 9))
    arch_drop = g.mul(7, g.scalar("BogenTiefe", 0.0, 8), g.sub(8, g.const(1.0, 9), circle))
    arch = g.saturate(g.mul(5, g.sub(6, below_top, arch_drop), g.const(1.0 / 35.0, 6)), 4)
    shape = g.mul(3, fill, g.mul(4, g.mul(5, sides, ends), arch))
    glow = g.mul(2, g.mul(3, g.vector("Farbe", (1.0, 0.45, 0.72), 4), shape), g.mul(3, g.scalar("Staerke", 1.0, 4), g.const(1.2, 4)))
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)


def make_pitch():
    """The pitch of the Harzkolben: the plant water of the Taublatt, thick and amber, and its plant data"""
    looks = {
        "MI_Water_Harz": ({"DeepColor": (0.16, 0.04, 0.004), "ShallowColor": (1.0, 0.42, 0.04)},
                          {"Murkiness": 0.65, "EmissiveStrength": 1.6, "WobbleStrength": 1.2, "Refraction": 0.05}),
        "MI_Water_Wave_Harz": ({"DeepColor": (0.05, 0.008, 0.001), "MidColor": (0.35, 0.07, 0.004), "CrestColor": (1.0, 0.4, 0.03),
                                "FoamColor": (1.0, 0.72, 0.25)}, {"EmissiveStrength": 0.6}),
    }
    materials = {}
    for name, base in (("MI_Water_Harz", "MI_Water_Taublatt"), ("MI_Water_Wave_Harz", "MI_Water_Wave_Taublatt")):
        colours, scalars = looks[name]
        found = [p.split(".")[0] for p in assets.list_assets(WATER, recursive=True) if p.split(".")[0].endswith("/" + base)]
        if not found:
            notes.append("missing " + base)
            continue
        path = found[0].rsplit("/", 1)[0] + "/" + name
        if not assets.does_asset_exist(path):
            assets.duplicate_asset(found[0], path)
            created.append(path)
        instance = unreal.load_asset(path)
        for key, value in colours.items():
            library.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
        for key, value in scalars.items():
            library.set_material_instance_scalar_parameter_value(instance, key, value)
        assets.save_loaded_asset(instance, False)
        materials[name] = instance

    if not assets.does_asset_exist(PITCH_SOURCE):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelElementSource)
        folder, name = PITCH_SOURCE.rsplit("/", 1)
        source = tools.create_asset(name, folder, unreal.VaelElementSource, factory)
        source.set_editor_property("source_name", unreal.Text("Pech (Harzkolben)"))
        source.set_editor_property("element", unreal.VaelElement.WATER)
        source.set_editor_property("pitch", True)
        source.set_editor_property("material", materials.get("MI_Water_Harz"))
        source.set_editor_property("wave_material", materials.get("MI_Water_Wave_Harz"))
        source.set_editor_property("glow_color", unreal.LinearColor(1.0, 0.4, 0.06, 1.0))
        source.set_editor_property("particle_color", unreal.LinearColor(1.0, 0.45, 0.08, 0.9))
        source.set_editor_property("viscosity", 0.85)
        assets.save_loaded_asset(source, False)
        created.append(PITCH_SOURCE)

    path = "{}/DA_Pflanze_Feenragwurz".format(PLANT_FOLDER)
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        data = tools.create_asset("DA_Pflanze_Feenragwurz", PLANT_FOLDER, unreal.VaelPlantData, factory)
        data.set_editor_property("plant_id", "Feenragwurz")
        data.set_editor_property("light_name", unreal.Text("Feenragwurz"))
        data.set_editor_property("shadow_name", unreal.Text("Stichragwurz"))
        data.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Feenragwurz/SM_Feenragwurz"))
        data.set_editor_property("color", unreal.LinearColor(0.45, 0.9, 0.7, 1.0))
        data.set_editor_property("shadow_color", unreal.LinearColor(0.35, 0.05, 0.12, 1.0))
        assets.save_loaded_asset(data, False)
        created.append(path)

    path = "{}/DA_Pflanze_Mondtraufe".format(PLANT_FOLDER)
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        data = tools.create_asset("DA_Pflanze_Mondtraufe", PLANT_FOLDER, unreal.VaelPlantData, factory)
        data.set_editor_property("plant_id", "Mondtraufe")
        data.set_editor_property("light_name", unreal.Text("Mondtraufe"))
        data.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Mondtraufe/SM_Mondtraufe"))
        data.set_editor_property("color", unreal.LinearColor(1.0, 0.6, 0.82, 1.0))
        data.set_editor_property("shadow_color", unreal.LinearColor(0.3, 0.05, 0.2, 1.0))
        assets.save_loaded_asset(data, False)
        created.append(path)

    path = "{}/DA_Pflanze_Wachbeere".format(PLANT_FOLDER)
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        data = tools.create_asset("DA_Pflanze_Wachbeere", PLANT_FOLDER, unreal.VaelPlantData, factory)
        data.set_editor_property("plant_id", "Wachbeere")
        data.set_editor_property("light_name", unreal.Text("Wachbeere"))
        data.set_editor_property("shadow_name", unreal.Text("Lauerbeere"))
        data.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Wachbeere/SM_Wachbeere"))
        data.set_editor_property("color", unreal.LinearColor(0.3, 0.95, 0.9, 1.0))
        data.set_editor_property("shadow_color", unreal.LinearColor(0.45, 0.02, 0.06, 1.0))
        assets.save_loaded_asset(data, False)
        created.append(path)

    # Only the light form (Boris 2026-11-03): no shadow name, the shadow path leaves it light
    data = unreal.load_asset("{}/DA_Pflanze_Mondtraufe".format(PLANT_FOLDER))
    if data is not None and not data.get_editor_property("light_only"):
        data.set_editor_property("light_only", True)
        data.set_editor_property("shadow_name", unreal.Text(""))
        assets.save_loaded_asset(data, False)
        created.append("DA_Pflanze_Mondtraufe (light only)")

    path = "{}/DA_Pflanze_Harzkolben".format(PLANT_FOLDER)
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        data = tools.create_asset("DA_Pflanze_Harzkolben", PLANT_FOLDER, unreal.VaelPlantData, factory)
        data.set_editor_property("plant_id", "Harzkolben")
        data.set_editor_property("light_name", unreal.Text("Harzkolben"))
        data.set_editor_property("shadow_name", unreal.Text("Pechkolben"))
        data.set_editor_property("mesh", unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Harzkolben/SM_Harzkolben"))
        data.set_editor_property("color", unreal.LinearColor(1.0, 0.45, 0.1, 1.0))
        data.set_editor_property("shadow_color", unreal.LinearColor(0.2, 0.06, 0.05, 1.0))
        assets.save_loaded_asset(data, False)
        created.append(path)

    # Schnappwurz (Boris 2026-11-19): the snapping maw; its shadow form Wuergmaul bites and drains life
    path = "{}/DA_Pflanze_Schnappwurz".format(PLANT_FOLDER)
    if not assets.does_asset_exist(path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.VaelPlantData)
        data = tools.create_asset("DA_Pflanze_Schnappwurz", PLANT_FOLDER, unreal.VaelPlantData, factory)
        data.set_editor_property("plant_id", "Schnappwurz")
        data.set_editor_property("light_name", unreal.Text("Schnappwurz"))
        data.set_editor_property("shadow_name", unreal.Text("Würgmaul"))
        data.set_editor_property("mesh", unreal.load_asset(FOLDER + "/Schnappwurz/SM_Schnappwurz_Kopf"))
        data.set_editor_property("color", unreal.LinearColor(0.85, 0.3, 0.2, 1.0))
        data.set_editor_property("shadow_color", unreal.LinearColor(0.3, 0.02, 0.05, 1.0))
        assets.save_loaded_asset(data, False)
        created.append(path)


def import_wheel_pictures():
    """The ink pictures of Tools/HUD/vael_pflanzen_tusche.py for the plant wheel: imported as UI textures (always anew, so a
    repaint shows) and set on DA_Pflanzenarm_<Id> as WheelPicture / WheelShadowPicture. Only the data assets are touched."""
    source = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "HUD", "Pflanzen")
    destination = FOLDER + "/Bilder"
    if not os.path.isdir(source):
        return
    for file in sorted(os.listdir(source)):
        if not file.startswith("T_Pflanze_") or not file.endswith(".png"):
            continue
        name = os.path.splitext(file)[0]
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(source, file))
        task.set_editor_property("destination_path", destination)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        tools.import_asset_tasks([task])
        texture = unreal.load_asset(destination + "/" + name)
        if texture is None:
            notes.append("could not import " + file)
            continue
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("srgb", True)
        assets.save_loaded_asset(texture, False)
        plant = name[len("T_Pflanze_"):]
        shadow = plant.endswith("_Schatten")
        plant = plant[:-len("_Schatten")] if shadow else plant
        data = unreal.load_asset("{}/DA_Pflanzenarm_{}".format(FOLDER, plant))
        if data is None:
            notes.append("no DA_Pflanzenarm_" + plant + " for " + name)
            continue
        data.set_editor_property("wheel_shadow_picture" if shadow else "wheel_picture", texture)
        assets.save_loaded_asset(data, False)
        created.append(destination + "/" + name)


def main():
    if os.environ.get("VAEL_NUR_BILDER"):
        # VAEL_NUR_BILDER=1 only brings the wheel pictures in
        import_wheel_pictures()
        for line in created:
            log("created " + line)
        for line in notes:
            log("NOTE " + line)
        log("done")
        return
    stalk_material = build_stalk_material()
    make_blossom_material()
    make_pitch()
    make_veil_material()
    make_eye_berry_materials()
    import_wheel_pictures()
    # VAEL_NUR_ARM=<Id> builds only that arm, so the other meshes are not saved again
    only = os.environ.get("VAEL_NUR_ARM")
    for plant, arm in ARMS.items():
        if only and plant != only:
            continue
        fingers = [import_stalk(plant, i) for i in arm["finger"]]
        others = [import_stalk(plant, i) for i in arm["arm"]]
        # The head on the fingertips: SM_<Id>_Kopf, or a piece of its own name (the Taublatt's funnel)
        head_name = arm["head"] if isinstance(arm["head"], str) else "Kopf"
        head = import_mesh(plant, "SM_{}_{}".format(plant, head_name), 1.0) if arm["head"] else None
        leaf = head if arm.get("leaf") == head_name else (import_mesh(plant, "SM_{}_{}".format(plant, arm["leaf"]), 1.0) if arm.get("leaf") else None)
        # The vine for the overgrowth while aiming, from Tools/Pflanzenarm/ranke_bauen.py
        vine = import_mesh(plant, "SM_{}_Ranke".format(plant), 50.0)
        petal = import_mesh(plant, "SM_{}_{}".format(plant, arm["petal"]), 5.0) if arm.get("petal") else None
        shoulder = import_mesh(plant, "SM_{}_{}".format(plant, arm["shoulder"]), 5.0) if arm.get("shoulder") else None
        capsule = import_mesh(plant, "SM_{}_{}".format(plant, arm["capsule"]), 5.0) if arm.get("capsule") else None
        core = import_mesh(plant, "SM_{}_{}".format(plant, arm["core"]), 5.0) if arm.get("core") else None
        instance = make_instance(stalk_material, plant, arm["values"], arm.get("props", PROPS))
        for mesh in fingers + others + [head, vine, leaf, petal, capsule, core]:
            if mesh is not None:
                mesh.set_material(0, instance)
                assets.save_loaded_asset(mesh, False)
        # The blossom keeps the colours of its own picture with the glowing heart, through the plant's stalk material
        if shoulder is not None:
            shoulder.set_material(0, instance)
            assets.save_loaded_asset(shoulder, False)
        # Further pieces of the plant the data refers to by path (the halves of the Schnappwurz maw)
        for extra in arm.get("extra", []):
            piece = import_mesh(plant, "SM_{}_{}".format(plant, extra), 5.0)
            if piece is not None:
                piece.set_material(0, instance)
                assets.save_loaded_asset(piece, False)
        make_arm(plant, fingers, others, head, vine, instance, arm["data"], leaf, petal)
        if shoulder is not None:
            data = unreal.load_asset("{}/DA_Pflanzenarm_{}".format(FOLDER, plant))
            if data is not None and data.get_editor_property("shoulder_mesh") is None:
                data.set_editor_property("shoulder_mesh", shoulder)
                assets.save_loaded_asset(data, False)
        if core is not None:
            data = unreal.load_asset("{}/DA_Pflanzenarm_{}".format(FOLDER, plant))
            data.set_editor_property("core_mesh", core)
            assets.save_loaded_asset(data, False)
        if capsule is not None:
            data = unreal.load_asset("{}/DA_Pflanzenarm_{}".format(FOLDER, plant))
            if data is not None and data.get_editor_property("capsule_mesh") is None:
                data.set_editor_property("capsule_mesh", capsule)
                assets.save_loaded_asset(data, False)

    for line in created:
        log("created " + line)
    for line in notes:
        log("NOTE " + line)
    log("done")


main()
