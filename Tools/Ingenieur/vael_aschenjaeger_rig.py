"""
The Aschenjaeger set (26.11., Boris: "runterladen und bauen") as its own body, like the Glutpanzer (vael_glutpanzer_rig.py).

Tripo made ONE textured mesh (task 9970026a, H3.5, from four views), not parts. It is set on the ground, cut down, scaled to the
engineer and given a skeleton with the bone names of the body at its own joints (read from 03_blender/raster_*.png, made by
vael_aschenjaeger_raster.py). Its limbs are turned into the rest pose of the MetaHuman, so the game carries the rotations of the
body over one to one (UVaelPoseFollowerAnimInstance).

The mesh is cut by place into four pieces on one skeleton, like the Glutpanzer, so the game can hide the MetaHuman under each:
  Kopf    hood, bandage mask and the round eye glasses
  Brust   the straw-bound chest, the scarf and the feather collar over the shoulders
  Arme    the bandaged arms with their feather rows and the clawed hands
  Beine   the twine belt, the straw skirt and the wrapped legs with the talon boots
A face goes to the piece of its middle; every vertex is weighted to the bones its piece may use by its distance to their
segments (1/d^4, the closest three), the sets of bones overlap at the seams.

Out: C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/05_rig/SKM_Ing_AJ_<Teil>.fbx and Texturen/T_Ing_AJ_{Farbe,Normal,ORM}.png
  blender -b --factory-startup -P vael_aschenjaeger_rig.py
"""
import bpy, bmesh, json, math, os
from mathutils import Matrix, Vector

SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/02_tripo/Aschenjaeger.glb"
BONES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "MH_Ingenieur_Knochen.json")
OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/05_rig"
TEX = os.path.join(OUT, "Texturen")
TEX_SIZE = 2048
# the engineer's head bone stands at 1.70 m, the Aschenjaeger's at 0.87 of his 1.0
SCALE = 1.95
TRIS = int(os.environ.get("AJ_TRIS", "70000"))


def J(x, y, z):
    return Vector((x, y, z))


# Joints of the Tripo figure (its own metres after setting it on the ground: +X its left, -Y its front)
JOINTS = {
    "root": J(0, 0, 0.0), "pelvis": J(0, 0.0, 0.493), "spine_01": J(0, 0.0, 0.517), "spine_02": J(0, 0.0, 0.558),
    "spine_03": J(0, 0.0, 0.60), "spine_04": J(0, 0.0, 0.65), "spine_05": J(0, 0.0, 0.716), "neck_01": J(0, -0.005, 0.80),
    "neck_02": J(0, -0.01, 0.835), "head": J(0, -0.015, 0.87),
}
TIPS = {"head": J(0, -0.015, 0.97)}
for s, sx in (("l", 1.0), ("r", -1.0)):
    JOINTS.update({
        "clavicle_" + s: J(0.01 * sx, 0.0, 0.735), "upperarm_" + s: J(0.105 * sx, 0.0, 0.745), "lowerarm_" + s: J(0.155 * sx, 0.0, 0.635),
        "hand_" + s: J(0.178 * sx, 0.0, 0.525), "thigh_" + s: J(0.06 * sx, 0.0, 0.49), "calf_" + s: J(0.08 * sx, 0.0, 0.272),
        "foot_" + s: J(0.085 * sx, 0.01, 0.07), "ball_" + s: J(0.09 * sx, -0.06, 0.02),
    })
    TIPS["hand_" + s] = J(0.185 * sx, -0.005, 0.44)
    TIPS["ball_" + s] = J(0.095 * sx, -0.10, 0.01)
PARENT = {"pelvis": "root", "spine_01": "pelvis", "spine_02": "spine_01", "spine_03": "spine_02", "spine_04": "spine_03",
          "spine_05": "spine_04", "neck_01": "spine_05", "neck_02": "neck_01", "head": "neck_02"}
for s in ("l", "r"):
    PARENT.update({"clavicle_" + s: "spine_05", "upperarm_" + s: "clavicle_" + s, "lowerarm_" + s: "upperarm_" + s, "hand_" + s: "lowerarm_" + s,
                   "thigh_" + s: "pelvis", "calf_" + s: "thigh_" + s, "foot_" + s: "calf_" + s, "ball_" + s: "foot_" + s})
CHILD = {"root": "pelvis", "pelvis": "spine_01", "spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "spine_04", "spine_04": "spine_05",
         "spine_05": "neck_01", "neck_01": "neck_02", "neck_02": "head"}
for s in ("l", "r"):
    CHILD.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s,
                  "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s, "foot_" + s: "ball_" + s})


# ---- profiles (26.11.): the same rig for the Aschenjaeger II (Harpyien-Aelteste) and the Glutkrone (Schwarzglut II, Glutkoenigin);
# RIG_PROFILE=AJ1|AJ2|GK|LF|GPF. Joints read from their 03_blender*/raster_*.png like the first.
PROFILE = os.environ.get("RIG_PROFILE", "AJ1")
PREFIX = "AJ"
# classification: head above HEAD_Z within HEAD_X of the middle; arms below ARM_Z; legs below LEGS_Z; MANTLE: points beyond
# MANTLE_X from the middle above MANTLE_Z are chest (the elder's feather mantle, the queen's sting)
CENTRE_X = 0.0
HEAD_Z, HEAD_X, ARM_Z, LEGS_Z = 0.80, 0.085, 0.715, 0.585
MANTLE_X, MANTLE_Z = 9.0, 9.0
if PROFILE == "AJ2":
    SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/02_tripo/Aschenjaeger_Stufe2.glb"
    OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/05_rig_stufe2"
    PREFIX = "AJ2"
    # the same hunter, smaller in the box under the tall quill crown: everything at 0.876, then scaled to the engineer
    K = 0.876
    for d in (JOINTS, TIPS):
        for n in d:
            d[n] = d[n] * K
    SCALE = 1.95 / K
    HEAD_Z, HEAD_X, ARM_Z, LEGS_Z = 0.80 * K, 0.085 * K, 0.715 * K, 0.585 * K
    MANTLE_X, MANTLE_Z = 0.21, 0.25
    # The feather mantle swings (Boris 11.12.2026: "die Federsplitter entfernen und den Mantel schön schwingen lassen"):
    # chains mantel_<column>_<segment> hang from spine_05 round the back and sides, the game swings them by the hero's movement
    # (UVaelPoseFollowerAnimInstance). Columns every 45 degrees from the front left (-45, +X is his left) round the back
    # (+90) to the front right (225); each chain from the shoulders to the hem
    MANTLE_CHAINS = True
    MANTLE_COLUMNS = [-45.0, 0.0, 45.0, 90.0, 135.0, 180.0, 225.0]
    MANTLE_Z_LEVELS = [0.64, 0.46, 0.27, 0.06]
    MANTLE_R_LEVELS = [0.10, 0.15, 0.20, 0.24]
    for c, deg in enumerate(MANTLE_COLUMNS):
        a = math.radians(deg)
        for k in range(len(MANTLE_Z_LEVELS) - 1):
            name = "mantel_{}_{}".format(c, k)
            JOINTS[name] = J(MANTLE_R_LEVELS[k] * math.cos(a), MANTLE_R_LEVELS[k] * math.sin(a), MANTLE_Z_LEVELS[k])
            PARENT[name] = "spine_05" if k == 0 else "mantel_{}_{}".format(c, k - 1)
            if k + 1 < len(MANTLE_Z_LEVELS) - 1:
                CHILD[name] = "mantel_{}_{}".format(c, k + 1)
            else:
                TIPS[name] = J(MANTLE_R_LEVELS[k + 1] * math.cos(a), MANTLE_R_LEVELS[k + 1] * math.sin(a), MANTLE_Z_LEVELS[k + 1])
elif PROFILE == "GK":
    SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/02_tripo/Glutkrone.glb"
    OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/05_rig"
    PREFIX = "GK"
    SCALE = 2.05
    # the body stands off the middle of the box (the sting reaches out on its left and behind)
    CENTRE_X, CY = -0.072, -0.06
    JOINTS = {
        "root": J(0, 0, 0.0), "pelvis": J(0, 0, 0.47), "spine_01": J(0, 0, 0.50), "spine_02": J(0, 0, 0.54),
        "spine_03": J(0, 0, 0.58), "spine_04": J(0, 0, 0.62), "spine_05": J(0, 0, 0.66), "neck_01": J(0, -0.005, 0.71),
        "neck_02": J(0, -0.01, 0.735), "head": J(0, -0.015, 0.76),
    }
    TIPS = {"head": J(0, -0.015, 0.88)}
    for s, sx in (("l", 1.0), ("r", -1.0)):
        JOINTS.update({
            "clavicle_" + s: J(0.02 * sx, 0.0, 0.66), "upperarm_" + s: J(0.14 * sx, 0.0, 0.68), "lowerarm_" + s: J(0.20 * sx, 0.0, 0.575),
            "hand_" + s: J(0.225 * sx, 0.0, 0.43), "thigh_" + s: J(0.11 * sx, 0.0, 0.47), "calf_" + s: J(0.12 * sx, 0.0, 0.26),
            "foot_" + s: J(0.13 * sx, 0.01, 0.07), "ball_" + s: J(0.13 * sx, -0.07, 0.02),
        })
        TIPS["hand_" + s] = J(0.23 * sx, -0.005, 0.34)
        TIPS["ball_" + s] = J(0.13 * sx, -0.12, 0.01)
    HEAD_Z, HEAD_X, ARM_Z, LEGS_Z = 0.72, 0.10, 0.60, 0.50
    MANTLE_X, MANTLE_Z = 0.29, 0.25
    # the sting is its own piece with its own chain of bones, moved by the game (26.11.: it strikes into the ground)
    WEIGHT_BONES_EXTRA = True
elif PROFILE == "LF":
    # The Langfinger-Kluft (29.11., task 5d9f50da, H3.5 from four views): the first armour, the face stays free. Joints from
    # Langfinger/03_blender/raster_*.png; scaled so its head bone meets the engineer's (169.8 cm). The Tripo head (face, hair,
    # goggles) is thrown away, the MetaHuman's face is seen instead; the pushed-back hood behind the neck stays with the chest.
    SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Langfinger/02_tripo/Langfinger.glb"
    OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Langfinger/05_rig"
    PREFIX = "LF"
    SCALE = 1.698 / 0.86
    JOINTS = {
        "root": J(0, 0, 0.0), "pelvis": J(0, -0.015, 0.49), "spine_01": J(0, -0.018, 0.515), "spine_02": J(0, -0.02, 0.56),
        "spine_03": J(0, -0.022, 0.60), "spine_04": J(0, -0.025, 0.65), "spine_05": J(0, -0.028, 0.707), "neck_01": J(0, -0.035, 0.80),
        "neck_02": J(0, -0.04, 0.83), "head": J(0, -0.045, 0.86),
    }
    TIPS = {"head": J(0, -0.045, 0.97)}
    for s, sx in (("l", 1.0), ("r", -1.0)):
        JOINTS.update({
            "clavicle_" + s: J(0.015 * sx, -0.03, 0.74), "upperarm_" + s: J(0.12 * sx, -0.03, 0.755), "lowerarm_" + s: J(0.17 * sx, -0.045, 0.63),
            "hand_" + s: J(0.183 * sx, -0.06, 0.51), "thigh_" + s: J(0.072 * sx, -0.012, 0.48), "calf_" + s: J(0.085 * sx, -0.015, 0.23),
            "foot_" + s: J(0.09 * sx, -0.01, 0.06), "ball_" + s: J(0.092 * sx, -0.08, 0.014),
        })
        TIPS["hand_" + s] = J(0.19 * sx, -0.065, 0.44)
        TIPS["ball_" + s] = J(0.094 * sx, -0.12, 0.01)
    # below the chin all is armour; the arms hang from 0.715 down, the legs from the belt pouches at 0.48 down
    HEAD_Z, HEAD_X, ARM_Z, LEGS_Z = 0.845, 0.20, 0.715, 0.47
elif PROFILE == "GPF":
    # The Glutpanzer of the engineer woman (17.11., H3.0 from concept Frau B, 40 credits; rigged 11.12.2026 on Boris' "weiter
    # mit den Rüstungen"). Tripo gave loose plates; vael_glutpanzer_frau_teile.py sorted them into Kopf, Brust, Arme, Beine and
    # Schild (the back shell, her shield) in 03_teile/Glutpanzer_Frau_Teile.blend: every face goes to the piece nearest to it
    # there. Joints from Ruestung_Frau/03_blender/raster_*.png (vael: 1545 px a metre); a little smaller than his (head 1.66 m).
    SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Ruestung_Frau/02_tripo/Glutpanzer_Frau.glb"
    OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Ruestung_Frau/05_rig"
    SORTED = "C:/Projekte/Vael_Quellen/Ingenieur/Ruestung_Frau/03_teile/Glutpanzer_Frau_Teile.blend"
    PREFIX = "GPF"
    SCALE = 1.95
    JOINTS = {
        "root": J(0, 0, 0.0), "pelvis": J(0, -0.02, 0.53), "spine_01": J(0, -0.02, 0.555), "spine_02": J(0, -0.022, 0.60),
        "spine_03": J(0, -0.024, 0.645), "spine_04": J(0, -0.025, 0.69), "spine_05": J(0, -0.025, 0.74), "neck_01": J(0, -0.025, 0.79),
        "neck_02": J(0, -0.022, 0.82), "head": J(0, -0.02, 0.85),
    }
    TIPS = {"head": J(0, -0.02, 0.97)}
    for s, sx in (("l", 1.0), ("r", -1.0)):
        JOINTS.update({
            "clavicle_" + s: J(0.015 * sx, -0.015, 0.765), "upperarm_" + s: J(0.115 * sx, -0.008, 0.75), "lowerarm_" + s: J(0.162 * sx, -0.008, 0.603),
            "hand_" + s: J(0.168 * sx, -0.018, 0.493), "thigh_" + s: J(0.07 * sx, -0.02, 0.53), "calf_" + s: J(0.06 * sx, -0.03, 0.305),
            "foot_" + s: J(0.065 * sx, 0.005, 0.06), "ball_" + s: J(0.065 * sx, -0.07, 0.015),
        })
        TIPS["hand_" + s] = J(0.17 * sx, -0.02, 0.41)
        TIPS["ball_" + s] = J(0.065 * sx, -0.12, 0.01)
MANTLE_CHAINS = globals().get("MANTLE_CHAINS", False)
# AJ2: below this (Tripo metres) the mantle hangs from its chains alone, above it blends into the spine
MANTLE_FREE_Z = 0.56
# LF: the Tripo man carries his neck ~8 cm further ahead than the MetaHuman; the face is the MetaHuman's, so the collar must lie
# round ITS neck. After cutting, the upper body is straightened back by UPRIGHT (Tripo metres) from spine_03 to the neck, the arms
# moved with their shoulders
UPRIGHT = 0.042 if PROFILE == "LF" else 0.0


def upright(z):
    t = max(0.0, min(1.0, (z - 0.60) / (0.83 - 0.60)))
    return UPRIGHT * t * t * (3.0 - 2.0 * t)


TEX = os.path.join(OUT, "Texturen")
FOOT_BONES = ("foot_l", "ball_l", "foot_r", "ball_r")
FOOT_Z, FOOT_R = 0.075, 0.12
# AJ2: what lies before this (Tripo metres) and between the sleeves is skirt and leg, never mantle
FRONT_Y, FRONT_X = -0.022, 0.135
# AJ2: the box of the clawed hands (|x|, y, z) and how bright their skin is at least; the feathers between are dark or red
HAND_BOX = ((0.115, 0.215), (-0.15, 0.03), (0.34, 0.50))
HAND_PALE = 0.17
HAND_INNER = 0.138
LEG_BONES = {"thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r"}
ARM_BONES = {"upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r"}
WEIGHT_BONES = {
    "Kopf": ["head", "neck_02", "neck_01"],
    "Brust": ["spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"],
    "Arme": ["upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r", "clavicle_l", "clavicle_r"],
    "Beine": ["pelvis", "spine_01", "spine_02", "thigh_l", "calf_l", "foot_l", "ball_l", "thigh_r", "calf_r", "foot_r", "ball_r"],
}
if PROFILE == "GK":
    WEIGHT_BONES["Stachel"] = []
if PROFILE == "GPF":
    # like his Glutpanzer (vael_glutpanzer_rig.py): the helmet on the head alone, the shell a shield of its own
    WEIGHT_BONES["Kopf"] = ["head"]
    WEIGHT_BONES["Brust"] = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "clavicle_l", "clavicle_r",
                             "upperarm_l", "upperarm_r"]
    WEIGHT_BONES["Beine"] = ["pelvis", "spine_01", "spine_02", "thigh_l", "calf_l", "foot_l", "ball_l", "thigh_r", "calf_r", "foot_r", "ball_r"]
    WEIGHT_BONES["Schild"] = []
    WEIGHT_BONES["UnterarmL"] = ["upperarm_l", "lowerarm_l", "hand_l"]
SORTED_TREE = None
# GPF: the forearm between wrist and elbow (Tripo metres)
FOREARM_Z = (0.535, 0.61)
# GPF: faces kept per piece (the shell more than the rest: decimated hard its thin plates frayed, Boris 11.12.2026)
GPF_TRIS = {"Kopf": 9000, "Brust": 30000, "Arme": 18000, "UnterarmL": 5000, "Beine": 28000, "Schild": 22000}
# GPF: the back Tripo left open under the shell. The chest's front between BACK_Z is mirrored behind about the spine (BACK_Y),
# its depth pressed to BACK_DEPTH so it stays under the shell, like his (vael_glutpanzer_rig.py BACK_MIRRORS)
GPF_MIRROR_BACK = False
GPF_BACK_Z = (0.48, 0.90)
# what Tripo left behind there (dark, half-textured filler) goes: within this of the middle
GPF_BACK_X = 0.13
GPF_BACK_Y = -0.025
GPF_BACK_DEPTH = 0.55
# GPF: the shell a little larger, so it stands out round her like his round him (Boris 11.12.2026: "von vorne nicht sichtbar")
GPF_SHELL_GROW = 1.2
if PROFILE == "LF":
    # no Kopf piece: what place_of calls Kopf is dropped (the Tripo face, hair and goggles); the hood goes with the chest
    del WEIGHT_BONES["Kopf"]
    WEIGHT_BONES["Brust"] = WEIGHT_BONES["Brust"] + ["neck_02"]
MATCH = []
for s in ("l", "r"):
    MATCH += [("upperarm_" + s, "lowerarm_" + s), ("lowerarm_" + s, "hand_" + s), ("hand_" + s, "middle_03_" + s),
              ("thigh_" + s, "calf_" + s), ("calf_" + s, "foot_" + s), ("foot_" + s, "ball_" + s)]


def log(text):
    print("AJRIG " + text, flush=True)


def body_bone(bones, name):
    x, y, z = bones[name]["loc"]
    return Vector((x, -y, z)) / 100.0


def seg_dist(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (a + ab * t - p).length


def segment(name):
    head = JOINTS[name]
    tail = JOINTS[CHILD[name]] if name in CHILD else TIPS.get(name, head + Vector((0, 0, 0.03)))
    return head, tail


def is_tail(p):
    """The Glutkrone's sting (26.11., Boris: "nicht sauber eine Einheit"): behind the back from the hip and out past the left
    shoulder; one piece of the chest, hung on the spine alone"""
    return PROFILE == "GK" and (p.x > 0.28 or (p.x > 0.2 and p.y > 0.04) or (p.y > 0.12 and p.x > 0.04 and p.z < 0.62))


def arm_distance(p):
    return min(seg_dist(p, *segment(n)) for n in ARM_BONES)


def place_of(p):
    """Which piece a point of the Tripo figure (unscaled) belongs to"""
    if is_tail(p):
        return "Stachel"
    if SORTED_TREE is not None:
        piece = SORTED_TREE.find(p)[1]
        # her left forearm plates, which the Panzerschleuder's bracer replaces while she carries it, like his UnterarmL
        if piece == "Arme" and p.x > 0.1 and FOREARM_Z[0] < p.z < FOREARM_Z[1]:
            return "UnterarmL"
        return piece
    if PROFILE == "LF":
        # the hood pushed back behind the neck stays (chest); the head itself is dropped
        if p.z > HEAD_Z and abs(p.x) < HEAD_X:
            return "Brust" if p.y > 0.045 and p.z < 0.93 else "Kopf"
        # the fur cape down the back hangs from the shoulders, not from the arms
        if p.y > 0.04 and p.z > 0.40 and abs(p.x) < 0.17:
            return "Brust"
    if p.z > HEAD_Z and abs(p.x - CENTRE_X) < HEAD_X:
        return "Kopf"
    # AJ2: the talon feet stand wider than the legs' radius below: toes and instep went to the mantle and hung there, the boots
    # had holes (Boris 12.12.2026: "die Füße ... falsch zusammengesetzt")
    if MANTLE_CHAINS and p.z < FOOT_Z and min(seg_dist(p, *segment(n)) for n in FOOT_BONES) < FOOT_R:
        return "Beine"
    # the same for the kneecaps, the wrapped thighs and the front of the straw skirt: before the mantle, between the sleeves
    if MANTLE_CHAINS and p.z < LEGS_Z and p.y < FRONT_Y and abs(p.x) < FRONT_X:
        return "Beine"
    # AJ2: the feathers hanging round the legs and behind them are mantle (chest), not trousers: on the thighs they were torn
    # apart with every step
    if MANTLE_CHAINS and p.z < 0.60 and min(seg_dist(p, *segment(n)) for n in LEG_BONES) > 0.075:
        near = min((n for n in JOINTS if n != "root" and not n.startswith("mantel_")), key=lambda n: seg_dist(p, *segment(n)))
        if near not in ARM_BONES:
            return "Brust"
    # the mantle away from the arms is chest; the feathers on the arms go with the arms (else they hang in the air before him)
    if abs(p.x - CENTRE_X) > MANTLE_X and p.z > MANTLE_Z and arm_distance(p) > 0.07:
        return "Brust"
    near = min(JOINTS, key=lambda n: seg_dist(p, *segment(n)) if n != "root" and not n.startswith("mantel_") else 9.0)
    # AJ2: the long feathers hanging off the sleeves are mantle too: on the swinging forearm they stuck out like sticks
    if MANTLE_CHAINS and near in ARM_BONES and arm_distance(p) > 0.055:
        return "Brust"
    # LF: the hip pouches hang close beside the hands; only what wraps the arm itself is arm
    # (outside the line of the hands there is nothing of the body: the hooks and tools hanging off the wrists stay arm)
    if PROFILE == "LF" and near in ARM_BONES and arm_distance(p) > 0.045 and abs(p.x) < 0.168:
        return "Beine" if p.z < LEGS_Z else "Brust"
    # AJ2: the side of the skirt close beside the hands (inside of them there is no arm)
    if MANTLE_CHAINS and near in ARM_BONES and abs(p.x) < 0.125 and p.z < 0.45:
        return "Beine"
    if near in ARM_BONES and p.z < ARM_Z:
        return "Arme"
    if p.z < LEGS_Z:
        return "Beine"
    return "Brust"


def save_textures(mat):
    """The base colour, normal and the packed occlusion/roughness/metal maps of the glTF material, at TEX_SIZE"""
    os.makedirs(TEX, exist_ok=True)
    found = {}
    for node in mat.node_tree.nodes:
        if node.type != "TEX_IMAGE" or node.image is None:
            continue
        for link in node.outputs["Color"].links:
            to = link.to_socket.name
            target = link.to_node
            if to == "Base Color":
                found["Farbe"] = node.image
            elif target.type == "NORMAL_MAP":
                found["Normal"] = node.image
            elif target.type in ("SEPARATE_COLOR", "SEPRGB", "SEPARATE_RGB"):
                found["ORM"] = node.image
    for key, img in found.items():
        img.scale(TEX_SIZE, TEX_SIZE)
        img.filepath_raw = os.path.join(TEX, "T_Ing_{}_{}.png".format(PREFIX, key))
        img.file_format = "PNG"
        img.save()
        log("texture {} {}x{}".format(key, *img.size))
    return found


STING_BONES = 6


def export_sting(o):
    """The Glutkrone's sting as SKM_Ing_GK_Stachel on a chain of its own (stachel_root, Stachel_0..5 from the back to the tip),
    in the coordinates of the armour like the Glutpanzer's shell shield; each vertex on the two links nearest along the sting"""
    import heapq
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    # the root of the sting: the vertex nearest the lower back (spine_02 of the body, scaled)
    base_at = JOINTS["spine_02"] * SCALE + Vector((0.0, 0.25, 0.0))
    start = min(bm.verts, key=lambda v: (v.co - base_at).length)
    # the decimated mesh falls apart in islands: neighbours by distance, not by edges
    from mathutils.kdtree import KDTree
    tree = KDTree(len(bm.verts))
    for v in bm.verts:
        tree.insert(v.co, v.index)
    tree.balance()
    dist = {start.index: 0.0}
    heap = [(0.0, start.index)]
    while heap:
        d, i = heapq.heappop(heap)
        if d > dist.get(i, 1e9):
            continue
        for (co_j, j, gap) in tree.find_range(bm.verts[i].co, 0.07):
            nd = d + gap
            if nd < dist.get(j, 1e9):
                dist[j] = nd
                heapq.heappush(heap, (nd, j))
    far = max(dist.values()) if dist else 1.0
    # loose bits the edges do not reach go by their straight distance
    for v in bm.verts:
        if v.index not in dist:
            dist[v.index] = (v.co - start.co).length
    joints = []
    for k in range(STING_BONES + 1):
        lo, hi = far * (k - 0.5) / STING_BONES, far * (k + 0.5) / STING_BONES
        near = [v.co for v in bm.verts if lo <= dist[v.index] <= hi] or [start.co]
        joints.append(sum(near, Vector()) / len(near))
    bm.free()
    log("Stachel {:.2f} m along, joints {}".format(far, [[round(c, 2) for c in j] for j in joints]))
    arm_data = bpy.data.armatures.new("GK_Stachel_Skelett")
    rig = bpy.data.objects.new("GK_Stachel_Skelett", arm_data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm_data.edit_bones.new("stachel_root")
    root.head, root.tail = Vector((0, 0, 0)), Vector((0, 0, 0.1))
    parent = root
    for k in range(STING_BONES):
        eb = arm_data.edit_bones.new("Stachel_{}".format(k))
        eb.head, eb.tail = joints[k], joints[k + 1]
        eb.parent = parent
        eb.use_connect = k > 0
        parent = eb
    bpy.ops.object.mode_set(mode="OBJECT")
    groups = [o.vertex_groups.new(name="Stachel_{}".format(k)) for k in range(STING_BONES)]
    for v in o.data.vertices:
        t = min(max(dist[v.index] / far * STING_BONES - 0.5, 0.0), STING_BONES - 1.0)
        a = int(t)
        b = min(a + 1, STING_BONES - 1)
        f = t - a
        groups[a].add([v.index], 1.0 - f, "REPLACE")
        if b != a and f > 0.02:
            groups[b].add([v.index], f, "REPLACE")
    o.name = o.data.name = "SKM_Ing_GK_Stachel"
    o.parent = rig
    am = o.modifiers.new("Skelett", "ARMATURE")
    am.object = rig
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    o.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
    log("Stachel {} tris".format(sum(len(p.vertices) - 2 for p in o.data.polygons)))


def pale_hands(src, own):
    """AJ2: the clawed hands stand out wider than the sleeves, half of them went to the mantle and hung there (12.12.2026). By
    place they cannot be told from the feathers beside them, by colour they can: pale skin is hand"""
    import numpy as np
    img = next(n.image for n in src.material_slots[0].material.node_tree.nodes if n.type == "TEX_IMAGE"
               and any(l.to_socket.name == "Base Color" for l in n.outputs["Color"].links))
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
    uv = src.data.uv_layers.active.data
    done = 0
    for f in src.data.polygons:
        c = f.center
        if not all(lo < v < hi for v, (lo, hi) in zip((abs(c.x), c.y, c.z), HAND_BOX)):
            continue
        us = [uv[i].uv for i in f.loop_indices]
        u, v = sum(a.x for a in us) / len(us), sum(a.y for a in us) / len(us)
        red, green, blue = px[int(v * h) % h, int(u * w) % w][:3]
        if own[f.index] != "Beine" and min(red, green, blue) > HAND_PALE and red < green * 1.7:
            # the straw and the white feathers at the rim of the skirt, right beside the hand
            own[f.index] = "Arme" if abs(c.x) > HAND_INNER and (c.y < -0.035 or c.z > 0.44) else "Beine"
            done += 1
    log("hands: {} pale faces to the arms".format(done))


def island_labels(src):
    """AJ2: per face its piece, the same for every face of a loose part (the majority of its faces); loose crumbs of fewer
    than CRUMB faces are dropped (label None)"""
    CRUMB = 8
    ISLAND_WHOLE_MAX = 600
    bm = bmesh.new()
    bm.from_mesh(src.data)
    bm.faces.ensure_lookup_table()
    own = [place_of(f.calc_center_median()) for f in bm.faces]
    pale_hands(src, own)
    out = [None] * len(bm.faces)
    seen = bytearray(len(bm.faces))
    moved = dropped = parts = 0
    for f in bm.faces:
        if seen[f.index]:
            continue
        stack, isl = [f], []
        seen[f.index] = 1
        while stack:
            cur = stack.pop()
            isl.append(cur.index)
            for e in cur.edges:
                for g in e.link_faces:
                    if not seen[g.index]:
                        seen[g.index] = 1
                        stack.append(g)
        parts += 1
        if len(isl) < CRUMB:
            dropped += len(isl)
            continue
        count = {}
        for i in isl:
            count[own[i]] = count.get(own[i], 0) + 1
        best = max(count, key=count.get)
        # only single feathers and small loose parts are made whole: bigger islands (body, sleeves joined to the mantle) keep
        # each face where it lies
        if len(isl) > ISLAND_WHOLE_MAX:
            for i in isl:
                out[i] = own[i]
            continue
        for i in isl:
            moved += own[i] != best
            out[i] = best
    bm.free()
    log("islands {}: {} faces moved to their part's piece, {} crumb faces dropped".format(parts, moved, dropped))
    return out


def mantle_weights(co):
    """AJ2: the mantle chain weights of a point (scaled metres): the two columns round it by angle, the two segments by height"""
    p = co / SCALE
    deg = math.degrees(math.atan2(p.y, p.x))
    if deg < -90.0:
        deg += 360.0
    cols = MANTLE_COLUMNS
    deg = max(cols[0], min(cols[-1], deg))
    c0 = max(i for i in range(len(cols)) if cols[i] <= deg)
    c1 = min(c0 + 1, len(cols) - 1)
    fc = 0.0 if c1 == c0 else (deg - cols[c0]) / (cols[c1] - cols[c0])
    zs = MANTLE_Z_LEVELS
    mids = [(zs[k] + zs[k + 1]) * 0.5 for k in range(len(zs) - 1)]
    z = max(mids[-1], min(mids[0], p.z))
    k0 = max(k for k in range(len(mids)) if mids[k] >= z)
    k1 = min(k0 + 1, len(mids) - 1)
    fk = 0.0 if k1 == k0 else (mids[k0] - z) / (mids[k0] - mids[k1])
    out = {}
    for c, wc in ((c0, 1.0 - fc), (c1, fc)):
        for k, wk in ((k0, 1.0 - fk), (k1, fk)):
            name = "mantel_{}_{}".format(c, k)
            out[name] = out.get(name, 0.0) + wc * wk
    return out


def is_mantle(co):
    """AJ2: a point of the chest piece that hangs free as mantle: low enough, or far enough out from the spine"""
    p = co / SCALE
    if p.y < FRONT_Y and abs(p.x) < 0.10:
        # belt, knot and breast straps in front sit on him
        return False
    return p.z < MANTLE_Z_LEVELS[0] and (p.z < 0.48 or math.hypot(p.x, p.y) > 0.12)


def cut_then_decimate(src):
    """GPF: every face to its piece once, then each piece decimated to its own budget"""
    import time
    t = time.time()
    labels = [place_of(f.center) for f in src.data.polygons]
    log("labelled {} faces in {:.0f} s".format(len(labels), time.time() - t))
    pieces = {}
    for piece in WEIGHT_BONES:
        o = src.copy()
        o.data = src.data.copy()
        o.name = o.data.name = "SKM_Ing_{}_{}".format(PREFIX, piece)
        bpy.context.scene.collection.objects.link(o)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if labels[f.index] != piece], context="FACES")
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        bm.to_mesh(o.data)
        bm.free()
        n = len(o.data.polygons)
        mod = o.modifiers.new("Weniger", "DECIMATE")
        mod.ratio = min(1.0, GPF_TRIS[piece] / max(n, 1))
        bpy.ops.object.select_all(action="DESELECT")
        bpy.context.view_layer.objects.active = o
        o.select_set(True)
        bpy.ops.object.modifier_apply(modifier=mod.name)
        log("{} {} -> {} faces".format(piece, n, len(o.data.polygons)))
        pieces[piece] = o
    return pieces


def drop_crumbs(bm, least):
    """Deletes the loose islands of fewer than least faces (decimation leaves torn-off splinters)"""
    seen = set()
    gone = []
    for f in bm.faces:
        if f.index in seen:
            continue
        stack, isl = [f], []
        seen.add(f.index)
        while stack:
            cur = stack.pop()
            isl.append(cur)
            for e in cur.edges:
                for g in e.link_faces:
                    if g.index not in seen:
                        seen.add(g.index)
                        stack.append(g)
        if len(isl) < least:
            gone += isl
    bmesh.ops.delete(bm, geom=gone, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    return len(gone)


def close_back(o):
    """GPF: the chest's front mirrored behind, the back under the shell closed (seen when the shield is held before her)"""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.faces.ensure_lookup_table()
    filler = [f for f in bm.faces if f.calc_center_median().y > GPF_BACK_Y + 0.005 and abs(f.calc_center_median().x) < GPF_BACK_X
              and GPF_BACK_Z[0] < f.calc_center_median().z < GPF_BACK_Z[1]]
    bmesh.ops.delete(bm, geom=filler, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    log("Ruecken: {} filler faces dropped".format(len(filler)))
    bm.faces.ensure_lookup_table()
    front = [f for f in bm.faces if f.calc_center_median().y < GPF_BACK_Y - 0.01 and GPF_BACK_Z[0] < f.calc_center_median().z < GPF_BACK_Z[1]]
    copy = bmesh.ops.duplicate(bm, geom=front)
    new_verts = [g for g in copy["geom"] if isinstance(g, bmesh.types.BMVert)]
    new_faces = [g for g in copy["geom"] if isinstance(g, bmesh.types.BMFace)]
    for v in new_verts:
        v.co.y = GPF_BACK_Y + (GPF_BACK_Y - v.co.y) * GPF_BACK_DEPTH
    bmesh.ops.reverse_faces(bm, faces=new_faces)
    bm.to_mesh(o.data)
    bm.free()
    log("Ruecken: {} faces mirrored behind".format(len(new_faces)))


def tidy_shell(o):
    """GPF: the shell without splinters, grown, and with an inner side (Tripo made it as a single skin, open from within)"""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.faces.ensure_lookup_table()
    dropped = drop_crumbs(bm, 40)
    pts = [v.co for v in bm.verts]
    mid = Vector(((min(p.x for p in pts) + max(p.x for p in pts)) / 2, min(p.y for p in pts), (min(p.z for p in pts) + max(p.z for p in pts)) / 2))
    for v in bm.verts:
        v.co = mid + (v.co - mid) * GPF_SHELL_GROW
    bm.normal_update()
    copy = bmesh.ops.duplicate(bm, geom=list(bm.faces))
    inner = [g for g in copy["geom"] if isinstance(g, bmesh.types.BMFace)]
    for v in [g for g in copy["geom"] if isinstance(g, bmesh.types.BMVert)]:
        v.co -= v.normal * 0.004
    bmesh.ops.reverse_faces(bm, faces=inner)
    bm.to_mesh(o.data)
    bm.free()
    log("Schild: {} splinter faces dropped, grown x{}, inner side {} faces".format(dropped, GPF_SHELL_GROW, len(inner)))


class _Sorted:
    """The pieces of the sorted plates: which piece the nearest sorted vertex belongs to"""
    def __init__(self, tree, names):
        self.tree, self.names = tree, names

    def find(self, p):
        co, i, d = self.tree.find(p)
        return co, self.names[i]


def load_sorted():
    global SORTED_TREE
    from mathutils.kdtree import KDTree
    with bpy.data.libraries.load(SORTED) as (src, dst):
        dst.objects = [n for n in src.objects if n.startswith("GP_Frau_")]
    pts, names = [], []
    for o in dst.objects:
        piece = o.name.split("GP_Frau_")[1].split(".")[0]
        m = o.matrix_world
        for k, v in enumerate(o.data.vertices):
            if k % 3:
                continue
            pts.append(m @ v.co)
            names.append(piece)
    tree = KDTree(len(pts))
    for i, p in enumerate(pts):
        tree.insert(p, i)
    tree.balance()
    SORTED_TREE = _Sorted(tree, names)
    for o in dst.objects:
        bpy.data.objects.remove(o)
    log("sorted pieces: {} points".format(len(pts)))


SHELL_BANDS = 5


def export_shell(o):
    """Her back shell as SKM_Ing_GPF_Schild, like his (vael_glutpanzer_rig.py build_shell): in the coordinates of the armour, a
    root at the origin, a chain Schild_0..4 down the middle of the shell along its bands (the game curls it into a ball by them)
    and two unweighted helpers Schild_Seite and Schild_Innen from which the game reads the shell's axes"""
    verts = [v.co.copy() for v in o.data.vertices]
    top = max(v.z for v in verts)
    bottom = min(v.z for v in verts)
    joints = []
    for i in range(SHELL_BANDS + 1):
        z = top - (top - bottom) * i / SHELL_BANDS
        near = [v for v in verts if abs(v.x) < 0.08 and abs(v.z - z) < 0.06] or [v for v in verts if abs(v.z - z) < 0.06]
        y = (min(v.y for v in near) + max(v.y for v in near)) * 0.5
        joints.append(Vector((0.0, y, z)))
    log("Schild {:.3f}..{:.3f} m, joints {}".format(bottom, top, [[round(c, 3) for c in j] for j in joints]))
    arm_data = bpy.data.armatures.new("GPF_Schild_Skelett")
    rig = bpy.data.objects.new("GPF_Schild_Skelett", arm_data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm_data.edit_bones.new("schild_root")
    root.head, root.tail = Vector((0, 0, 0)), Vector((0, 0, 0.1))
    parent = root
    for i in range(SHELL_BANDS):
        eb = arm_data.edit_bones.new("Schild_{}".format(i))
        eb.head, eb.tail = joints[i], joints[i + 1]
        eb.parent = parent
        parent = eb
    for name, off in (("Schild_Seite", Vector((0.1, 0, 0))), ("Schild_Innen", Vector((0, -0.1, 0)))):
        eb = arm_data.edit_bones.new(name)
        eb.head, eb.tail = joints[0] + off, joints[0] + off + Vector((0, 0, -0.05))
        eb.parent = arm_data.edit_bones["Schild_0"]
    bpy.ops.object.mode_set(mode="OBJECT")
    groups = {i: o.vertex_groups.new(name="Schild_{}".format(i)) for i in range(SHELL_BANDS)}
    for v in o.data.vertices:
        ds = sorted((seg_dist(v.co, joints[i], joints[i + 1]), i) for i in range(SHELL_BANDS))[:2]
        ws = [(1.0 / (d ** 4 + 1e-6), i) for d, i in ds]
        total = sum(w for w, _ in ws)
        for w, i in ws:
            if w / total > 0.02:
                groups[i].add([v.index], w / total, "REPLACE")
    o.parent = rig
    am = o.modifiers.new("Skelett", "ARMATURE")
    am.object = rig
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    o.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
    log("Schild {} tris".format(sum(len(p.vertices) - 2 for p in o.data.polygons)))


def main():
    os.makedirs(OUT, exist_ok=True)
    body = json.load(open(BONES))["bones"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=SRC)
    src = [o for o in bpy.data.objects if o.type == "MESH"][0]
    src.data.transform(src.matrix_world)
    src.matrix_world = Matrix.Identity(4)
    pts = [v.co for v in src.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    src.data.transform(Matrix.Translation(Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z))))
    # the body (not the box with the sting) to the middle
    global CENTRE_X
    if PROFILE == "GK":
        src.data.transform(Matrix.Translation(Vector((-CENTRE_X, -CY, 0.0))))
        CENTRE_X = 0.0
    mat = src.material_slots[0].material
    save_textures(mat)
    mat.name = "MI_Ing_Langfinger" if PROFILE == "LF" else "MI_Ing_GlutpanzerFrau" if PROFILE == "GPF" else "MI_Ing_Aschenjaeger"
    if PROFILE == "GPF":
        load_sorted()
    faces = len(src.data.polygons)
    if PROFILE == "GPF":
        pieces = cut_then_decimate(src)
    else:
        mod = src.modifiers.new("Weniger", "DECIMATE")
        mod.ratio = min(1.0, TRIS / max(faces, 1))
        bpy.context.view_layer.objects.active = src
        src.select_set(True)
        bpy.ops.object.modifier_apply(modifier=mod.name)
        log("decimated {} -> {} faces".format(faces, len(src.data.polygons)))
        pieces = {}

    # AJ2: every loose feather goes whole to one piece (by its faces' majority): cut through, a feather was torn between the
    # arms and the chest and stretched into splinters in the game (Boris 11.12.2026)
    labels = island_labels(src) if MANTLE_CHAINS else None
    # cut into the four pieces by the middle of each face
    for piece in ([] if PROFILE == "GPF" else WEIGHT_BONES):
        o = src.copy()
        o.data = src.data.copy()
        o.name = o.data.name = "SKM_Ing_{}_{}".format(PREFIX, piece)
        bpy.context.scene.collection.objects.link(o)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bm.faces.ensure_lookup_table()
        if labels is not None:
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if labels[f.index] != piece], context="FACES")
        else:
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if place_of(f.calc_center_median()) != piece], context="FACES")
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        bm.to_mesh(o.data)
        bm.free()
        pieces[piece] = o
    bpy.data.objects.remove(src)
    if PROFILE == "GPF":
        # the mirrored back (close_back) is off: Boris 11.12.2026 "das Spiegeln der vorderen Seite funktioniert nicht"; her
        # Glutpanzer stays open under the shell until a new armour without a shield is made
        if GPF_MIRROR_BACK:
            close_back(pieces["Brust"])
        tidy_shell(pieces["Schild"])

    if UPRIGHT:
        arm_shift = upright(0.735)
        for piece, o in pieces.items():
            for v in o.data.vertices:
                v.co.y += arm_shift if piece == "Arme" else upright(v.co.z)
        for d in (JOINTS, TIPS):
            for n in d:
                arm = any(n.startswith(k) for k in ("clavicle", "upperarm", "lowerarm", "hand"))
                if arm or not any(n.startswith(k) for k in ("thigh", "calf", "foot", "ball")):
                    d[n] = d[n] + Vector((0.0, arm_shift if arm else upright(d[n].z), 0.0))
        log("upright: neck +{:.3f}, arms +{:.3f}".format(upright(0.80), arm_shift))

    sting = pieces.pop("Stachel", None)
    shell = pieces.pop("Schild", None)
    if shell is not None:
        shell.data.transform(Matrix.Scale(SCALE, 4))
    if sting is not None:
        sting.data.transform(Matrix.Scale(SCALE, 4))
    # the armature at the joints, then everything scaled to the engineer
    arm_data = bpy.data.armatures.new("AJ_Skelett")
    rig = bpy.data.objects.new("AJ_Skelett", arm_data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name in JOINTS:
        eb = arm_data.edit_bones.new(name)
        head, tail = segment(name)
        head, tail = head * SCALE, tail * SCALE
        if (tail - head).length < 0.01:
            tail = head + Vector((0, 0, 0.05))
        eb.head, eb.tail = head, tail
    for name, parent in PARENT.items():
        arm_data.edit_bones[name].parent = arm_data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")

    for piece, mesh in pieces.items():
        mesh.data.transform(Matrix.Scale(SCALE, 4))
        segs = {b: (arm_data.bones[b].head_local.copy(), arm_data.bones[b].tail_local.copy()) for b in WEIGHT_BONES[piece]}
        groups = {b: mesh.vertex_groups.new(name=b) for b in segs}
        if MANTLE_CHAINS and piece == "Brust":
            for name in JOINTS:
                if name.startswith("mantel_"):
                    groups[name] = mesh.vertex_groups.new(name=name)
        tail_segs = {b: segs[b] for b in segs if b.startswith("spine")}
        for v in mesh.data.vertices:
            if MANTLE_CHAINS and piece == "Brust" and is_mantle(v.co):
                # from the shoulders down it hangs from the chains alone; near the top it blends into the spine
                top = MANTLE_Z_LEVELS[0]
                t = max(0.0, min(1.0, (top - v.co.z / SCALE) / (top - MANTLE_FREE_Z)))
                ws = {b: w * t for b, w in mantle_weights(v.co).items()}
                if t < 1.0:
                    ws["spine_05"] = ws.get("spine_05", 0.0) + (1.0 - t)
                for b, w in ws.items():
                    if w > 0.02:
                        groups[b].add([v.index], w, "REPLACE")
                continue
            use = tail_segs if piece == "Brust" and tail_segs and is_tail(v.co / SCALE) else segs
            # LF: the pouches low on the chest piece hang from the spine, not from the swinging upper arms
            if PROFILE == "LF" and piece == "Brust" and v.co.z / SCALE < 0.68:
                use = {b: segs[b] for b in segs if not b.startswith(("upperarm", "clavicle"))}
            # GPF: the belt and the hip plates round it hang from the pelvis, else turning the thighs into the rest pose splays
            # them out like a skirt
            if PROFILE == "GPF" and piece == "Beine" and v.co.z / SCALE > 0.49:
                use = {b: segs[b] for b in ("pelvis", "spine_01", "spine_02")}
            # GPF: the hip plates the sorting gave the chest hang beside the hands; on the swinging upper arms they flared out
            # and its lower rim meets the legs' belt at the back: there both hang from the same bones, else a seam opened
            if PROFILE == "GPF" and piece == "Brust" and v.co.z / SCALE < 0.66:
                use = {b: segs[b] for b in ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04")}
            ds = sorted(((seg_dist(v.co, a, c), b) for b, (a, c) in use.items()))[:3]
            ws = [(1.0 / (d ** 4 + 1e-6), b) for d, b in ds]
            total = sum(w for w, _ in ws)
            for w, b in ws:
                if w / total > 0.02:
                    groups[b].add([v.index], w / total, "REPLACE")
        mesh.parent = rig
        am = mesh.modifiers.new("Skelett", "ARMATURE")
        am.object = rig
        log("{:<6} {:>6} tris".format(piece, sum(len(p.vertices) - 2 for p in mesh.data.polygons)))

    # the limbs turned into the rest pose of the MetaHuman, then that pose made the rest
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    for bone, toward in MATCH:
        bpy.context.view_layer.update()
        pb = rig.pose.bones[bone]
        now_head = rig.matrix_world @ pb.head
        now_dir = ((rig.matrix_world @ pb.tail) - now_head).normalized()
        want = (body_bone(body, toward) - body_bone(body, bone)).normalized()
        turn = now_dir.rotation_difference(want)
        m = pb.matrix.to_quaternion()
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = (m.inverted() @ turn @ m) @ pb.rotation_quaternion
    bpy.context.view_layer.update()
    bpy.ops.object.mode_set(mode="OBJECT")
    for mesh in pieces.values():
        bpy.ops.object.select_all(action="DESELECT")
        mesh.select_set(True)
        bpy.context.view_layer.objects.active = mesh
        bpy.ops.object.modifier_apply(modifier="Skelett")
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    bpy.ops.pose.select_all(action="SELECT")
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    for mesh in pieces.values():
        am = mesh.modifiers.new("Skelett", "ARMATURE")
        am.object = rig
    for b in ("hand_l", "pelvis", "head", "foot_l"):
        log("rest {:<8} {} body {}".format(b, [round(c, 3) for c in rig.data.bones[b].head_local], [round(c, 3) for c in body_bone(body, b)]))

    for piece, mesh in pieces.items():
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        mesh.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, mesh.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                                 apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                                 use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")

    # preview in the rest pose, each piece tinted
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "TEXTURE"
    scene.render.resolution_x, scene.render.resolution_y = 900, 1100
    cam_data = bpy.data.cameras.new("C"); cam_data.type = "ORTHO"; cam_data.ortho_scale = 2.3
    cam = bpy.data.objects.new("C", cam_data); scene.collection.objects.link(cam); scene.camera = cam
    for view, loc, rot in (("vorne", (0, -4.0, 1.0), (math.radians(90), 0, 0)), ("seite", (4.0, 0, 1.0), (math.radians(90), 0, math.radians(90)))):
        cam.location = loc; cam.rotation_euler = rot
        scene.render.filepath = os.path.join(OUT, "rig_" + view + ".png")
        bpy.ops.render.render(write_still=True)
    if sting is not None:
        export_sting(sting)
    if shell is not None:
        export_shell(shell)
    log("done")


main()
