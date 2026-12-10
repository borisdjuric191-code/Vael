"""
Vael – Kreaturenfabrik, Menschen mit Tripo-Rig (Blender)
========================================================

Wie vael_mensch_aufbereiten.py, aber für ein Tripo-Modell, das Tripo schon mit seinem Menschen-Rig (Mixamo-Skelett,
65 Knochen, mit Fingern) gewichtet hat. Statt neu automatisch zu gewichten, übernimmt dieses Skript Tripos Gewichte
samt Fingern und hängt das Modell an das Unreal-Skelett (SK_Mannequin), damit die Zaubergesten der Spielfigur
(FVaelAnimProxy::Apply*) seine Finger bewegen.

Ablauf:
  1) Unreal-Skelett laden (C:\\Projekte\\Vael_Quellen\\_Skelett\\SKM_Manny_Simple.fbx), Finger bleiben Hautknochen.
  2) Tripo-Rig-FBX laden (02_tripo\\*_rig.fbx), auf die Kopfhöhe des Skeletts skalieren, zum Skelett drehen.
  3) Die Gewichtsgruppen bekommen die Namen der Unreal-Knochen (MIXAMO_ZU_UE).
  4) Eine Kopie des Unreal-Skeletts wird Gelenk für Gelenk in die Pose des Tripo-Skeletts gebracht, das Modell mit
     den übernommenen Gewichten daran gehängt und mit ihr in die Ruhepose des echten Skeletts gebogen.
  5) Am Hals geteilt wie bei vael_mensch_aufbereiten.py: 04_export/SK_<Name>_Koerper.fbx und SK_<Name>_Kopf.fbx.

Aufruf:
  blender -b -P vael_mensch_tripo_rig.py -- "C:\\Projekte\\Vael_Quellen\\MagierProbe"

mensch.json wie bei vael_mensch_aufbereiten.py (name, optional hals_z_cm, kopf_farbtest), dazu optional
hals_breite (z. B. 1.3: den Hals zwischen Kragen und Kinn waagrecht weiten) und hals_radius_cm (Standard 6).
"""
import bpy, json, math, os, sys
from mathutils import Vector, Matrix

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import vael_mensch_aufbereiten as va

CM = va.CM

FINGER = ("Index", "Middle", "Ring", "Pinky", "Thumb")
MIXAMO_ZU_UE = {
    "Hips": "pelvis", "Spine": "spine_01", "Spine1": "spine_03", "Spine2": "spine_05", "Neck": "neck_01", "Head": "head",
}
for _s, _u in (("Left", "l"), ("Right", "r")):
    MIXAMO_ZU_UE.update({
        f"{_s}Shoulder": f"clavicle_{_u}", f"{_s}Arm": f"upperarm_{_u}", f"{_s}ForeArm": f"lowerarm_{_u}", f"{_s}Hand": f"hand_{_u}",
        f"{_s}UpLeg": f"thigh_{_u}", f"{_s}Leg": f"calf_{_u}", f"{_s}Foot": f"foot_{_u}", f"{_s}ToeBase": f"ball_{_u}",
    })
    for _f in FINGER:
        for _i in (1, 2, 3):
            MIXAMO_ZU_UE[f"{_s}Hand{_f}{_i}"] = f"{_f.lower()}_0{_i}_{_u}"

# Wohin ein Knochen zeigt: zum Anfang dieses Knochens (in beiden Skeletten gemessen). Fehlt er, erbt er die Drehung.
ENDE = {"pelvis": "neck_01", "spine_01": "spine_03", "spine_03": "spine_05", "spine_05": "neck_01", "neck_01": "head"}
for _u in ("l", "r"):
    ENDE.update({f"clavicle_{_u}": f"upperarm_{_u}", f"upperarm_{_u}": f"lowerarm_{_u}", f"lowerarm_{_u}": f"hand_{_u}",
                 f"hand_{_u}": f"middle_01_{_u}", f"thigh_{_u}": f"calf_{_u}", f"calf_{_u}": f"foot_{_u}", f"foot_{_u}": f"ball_{_u}"})
    for _f in FINGER:
        ENDE[f"{_f.lower()}_01_{_u}"] = f"{_f.lower()}_02_{_u}"
        ENDE[f"{_f.lower()}_02_{_u}"] = f"{_f.lower()}_03_{_u}"
UE_ZU_MIXAMO = {u: m for m, u in MIXAMO_ZU_UE.items()}

log = va.log


def lade_tripo(ordner):
    q = os.path.join(ordner, "02_tripo")
    datei = next(os.path.join(q, n) for n in sorted(os.listdir(q)) if n.lower().endswith("_rig.fbx"))
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=datei)
    neu = [o for o in bpy.data.objects if o not in vorher]
    rig = next(o for o in neu if o.type == "ARMATURE")
    ms = [o for o in neu if o.type == "MESH"]
    va.aktiv(ms[0], ms[1:])
    if len(ms) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    welt = obj.matrix_world.copy()
    obj.parent = None
    obj.matrix_world = welt
    for mod in list(obj.modifiers):
        obj.modifiers.remove(mod)
    va.aktiv(obj)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    # Gelenke des Tripo-Skeletts in Weltkoordinaten (Name ohne "mixamorig:")
    gelenke = {b.name.split(":")[-1]: rig.matrix_world @ b.head_local for b in rig.data.bones}
    bpy.data.objects.remove(rig, do_unlink=True)
    return obj, gelenke


def ausrichten(obj, gelenke, arm):
    """Dreht das Modell so, dass es wie das Skelett schaut (linker Arm auf der Seite von upperarm_l), skaliert es auf
    die Kopfhöhe des Skeletts und stellt das Becken über das Becken des Skeletts."""
    ue = {b.name: b.head_local for b in arm.data.bones}
    quer_t = gelenke["LeftArm"] - gelenke["RightArm"]
    quer_u = ue["upperarm_l"] - ue["upperarm_r"]
    winkel = math.atan2(quer_u.y, quer_u.x) - math.atan2(quer_t.y, quer_t.x)
    faktor = (ue["head"].z - 0.0) / (gelenke["Head"].z - min(p.z for p in va.punkte(obj)))
    boden = min(p.z for p in va.punkte(obj))
    m = Matrix.Rotation(winkel, 4, "Z") @ Matrix.Scale(faktor, 4) @ Matrix.Translation(Vector((0, 0, -boden)))
    hueft = m @ gelenke["Hips"]
    m = Matrix.Translation(Vector((ue["pelvis"].x - hueft.x, ue["pelvis"].y - hueft.y, 0))) @ m
    obj.data.transform(m)
    for k in gelenke:
        gelenke[k] = m @ gelenke[k]
    log(f"ausgerichtet: Drehung {math.degrees(winkel):.0f} Grad, Faktor {faktor:.3f}, "
        f"Größe {(max(p.z for p in va.punkte(obj))) / CM:.2f} m")


def gruppen_umbenennen(obj):
    alt = 0
    for g in list(obj.vertex_groups):
        kurz = g.name.split(":")[-1]
        if kurz in MIXAMO_ZU_UE:
            g.name = MIXAMO_ZU_UE[kurz]
        else:
            alt += 1
    log(f"Gewichtsgruppen umbenannt: {len(obj.vertex_groups) - alt}, ohne Unreal-Knochen: {alt}")


def abstand_zur_kette(p, kette):
    best = 1e9
    for a, b in zip(kette, kette[1:]):
        ab = b - a
        t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
        best = min(best, (a + ab * t - p).length)
    return best


def rock_von_armen_loesen(obj, gelenke):
    """Tripo hängt Teile des langen Rocks an Hände und Unterarme (in seiner Pose liegen sie nah beieinander); bewegt
    sich der Arm, fliegt dann der Rock mit. Unter der Hüfte bekommt jeder Punkt, der näher an Becken und Beinen liegt
    als am Arm, die Gewichte des nächsten Rockpunkts ohne Arm."""
    from mathutils import kdtree
    arme = {g.index for g in obj.vertex_groups if g.name.split("_")[0] in
            ("clavicle", "upperarm", "lowerarm", "hand", "index", "middle", "ring", "pinky", "thumb")}
    ketten = [[gelenke[f"{s}Shoulder"], gelenke[f"{s}Arm"], gelenke[f"{s}ForeArm"], gelenke[f"{s}Hand"],
               gelenke[f"{s}HandMiddle4"]] for s in ("Left", "Right")]
    beine = [[gelenke["Spine"], gelenke["Hips"], gelenke[f"{s}UpLeg"], gelenke[f"{s}Leg"], gelenke[f"{s}Foot"]]
             for s in ("Left", "Right")]
    grenze = gelenke["Spine"].z
    falsch, sauber = [], []
    for v in obj.data.vertices:
        if v.co.z > grenze:
            continue
        arm_gewicht = sum(g.weight for g in v.groups if g.group in arme)
        if arm_gewicht <= 0.0:
            sauber.append(v.index)
        elif min(abstand_zur_kette(v.co, k) for k in beine) < min(abstand_zur_kette(v.co, k) for k in ketten):
            falsch.append(v.index)
    baum = kdtree.KDTree(len(sauber))
    for i in sauber:
        baum.insert(obj.data.vertices[i].co, i)
    baum.balance()
    vorlage = {}
    for i in falsch:
        _, j, _ = baum.find(obj.data.vertices[i].co)
        vorlage[i] = [(g.group, g.weight) for g in obj.data.vertices[j].groups]
    for i, gewichte in vorlage.items():
        for g in list(obj.data.vertices[i].groups):
            obj.vertex_groups[g.group].remove([i])
        for gi, w in gewichte:
            obj.vertex_groups[gi].add([i], w, "REPLACE")
    log(f"Rock von den Armen gelöst: {len(falsch)} Punkte")


def hals_weiten(obj, arm, faktor, radius_cm=6.0):
    """Tripo macht den Hals oft zu dünn, der Kopf wirkt dann wie zugeschnürt. Weitet alles, was nah an der Halsachse
    liegt, waagrecht um `faktor`; nach außen (Kinn, Bart, Kragen) und nach oben/unten läuft es weich aus."""
    if not faktor or abs(faktor - 1.0) < 1e-3:
        return
    unten = arm.matrix_world @ arm.data.bones["neck_01"].head_local
    oben = arm.matrix_world @ arm.data.bones["neck_02"].head_local
    z0, z1 = unten.z - 3.0 / 100 * CM, unten.z + 3.5 / 100 * CM   # vom Kragen bis unters Kinn
    r0, band = radius_cm / 100 * CM, 3.0 / 100 * CM
    inv = obj.matrix_world.inverted()
    n = 0
    for v in obj.data.vertices:
        p = obj.matrix_world @ v.co
        if not (z0 < p.z < z1):
            continue
        t = (p.z - z0) / (z1 - z0)
        wz = math.sin(math.pi * t) ** 0.5            # Mitte des Halses voll, Enden weich
        mitte = unten.lerp(oben, (p.z - unten.z) / (oben.z - unten.z))
        d = Vector((p.x - mitte.x, p.y - mitte.y, 0.0))
        r = d.length
        if r >= r0 + band:
            continue
        wr = 1.0 if r <= r0 else 0.5 + 0.5 * math.cos(math.pi * (r - r0) / band)
        p2 = p + d * (faktor - 1.0) * wz * wr
        v.co = inv @ p2
        n += 1
    obj.data.update()
    log(f"Hals geweitet: Faktor {faktor}, {n} Punkte")


def in_tripo_pose(kopie, gelenke):
    """Bringt jeden Knochen der Kopie mit seinem Anfang auf das Tripo-Gelenk und dreht ihn in dessen Richtung."""
    va.aktiv(kopie)
    bpy.ops.object.mode_set(mode="POSE")
    pb = kopie.pose.bones

    def kopf(n):
        bpy.context.view_layer.update()
        return pb[n].matrix.to_translation()

    def setze(knochen):
        name = knochen.name
        mx = UE_ZU_MIXAMO.get(name)
        if mx is not None:
            p = pb[name]
            m = p.matrix.copy()
            p.matrix = Matrix.Translation(gelenke[mx] - m.to_translation()) @ m
            bpy.context.view_layer.update()
            ende = ENDE.get(name)
            if ende is not None:
                va.drehe(p, kopf(ende) - kopf(name), gelenke[UE_ZU_MIXAMO[ende]] - gelenke[mx])
            if name.startswith("hand_"):
                # Die Hand um ihre Achse drehen, bis der Daumen dorthin zeigt wie bei Tripo
                s = name[-1]
                achse = (gelenke[UE_ZU_MIXAMO[f"middle_01_{s}"]] - gelenke[mx]).normalized()
                ist = kopf(f"thumb_01_{s}") - kopf(name)
                soll = gelenke[UE_ZU_MIXAMO[f"thumb_01_{s}"]] - gelenke[mx]
                ist -= achse * ist.dot(achse)
                soll -= achse * soll.dot(achse)
                if ist.length > 1e-4 and soll.length > 1e-4:
                    va.drehe(p, ist, soll)
        for kind in knochen.children:
            setze(kind)

    for wurzel in [b for b in kopie.data.bones if b.parent is None]:
        setze(wurzel)
    fehler = max((kopf(u) - gelenke[m]).length for m, u in MIXAMO_ZU_UE.items())
    log(f"Kopie in Tripo-Pose, größte Gelenkabweichung {fehler:.2f} cm")
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode="OBJECT")


def main(ordner):
    with open(os.path.join(ordner, "mensch.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name = sb["name"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 1.0 / CM

    arm = va.lade_skelett()
    for b in arm.data.bones:   # die Finger tragen diesmal Haut: Tripo hat sie gewichtet
        if any(b.name.startswith(k) for k in ("index_0", "middle_0", "ring_0", "pinky_0", "thumb_0")):
            b.use_deform = True
    obj, gelenke = lade_tripo(ordner)
    ausrichten(obj, gelenke, arm)
    gruppen_umbenennen(obj)
    rock_von_armen_loesen(obj, gelenke)

    va.aktiv(arm)
    bpy.ops.object.duplicate()
    kopie = bpy.context.view_layer.objects.active
    in_tripo_pose(kopie, gelenke)

    obj.parent = kopie
    mod = obj.modifiers.new("Armature", "ARMATURE")
    mod.object = kopie
    va.zurueck_in_ruhepose(kopie, arm)
    va.aktiv(obj)
    bpy.ops.object.modifier_apply(modifier=mod.name)
    welt = obj.matrix_world.copy()
    obj.parent = None
    obj.matrix_world = welt
    bpy.data.objects.remove(kopie, do_unlink=True)

    # Gruppen ohne Unreal-Knochen (Fingerspitzen, Kopfende) entfernen, damit das FBX keine fremden Knochen verlangt
    for g in list(obj.vertex_groups):
        if arm.data.bones.get(g.name) is None:
            obj.vertex_groups.remove(g)
    obj.parent = arm
    mod = obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    for i, slot in enumerate(obj.material_slots):
        if slot.material:
            slot.material.name = f"M_{name}" if i == 0 else f"M_{name}_{i}"

    hals_weiten(obj, arm, sb.get("hals_breite"), sb.get("hals_radius_cm", 6.0))
    hals = va.finde_hals(obj, arm, sb)
    koerper, kopf = va.teile(obj, hals, name, sb.get("kopf_farbtest", True))

    os.makedirs(os.path.join(ordner, "03_blender"), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
    os.makedirs(os.path.join(ordner, "04_export"), exist_ok=True)
    va.exportiere(arm, koerper, os.path.join(ordner, "04_export", f"SK_{name}_Koerper.fbx"))
    va.exportiere(arm, kopf, os.path.join(ordner, "04_export", f"SK_{name}_Kopf.fbx"))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1])
