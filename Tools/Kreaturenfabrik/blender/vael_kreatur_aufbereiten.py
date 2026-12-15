"""
Vael – Kreaturenfabrik, Station 4 + 5 (Blender)
================================================

Bereitet ein Tripo-Modell einheitlich für Vael auf und gibt ihm das Skelett seiner Körperfamilie.

Zwei Schritte, jeweils ein Aufruf:

  1) vorbereiten  – importiert das Tripo-Modell, reinigt es, setzt Maßstab/Ausrichtung/Namen,
                    reduziert auf das Polygonbudget und legt das Vorlage-Skelett der Familie an
                    (falls Tripo kein brauchbares Rig mitliefert). Speichert eine .blend-Datei.
                    → Danach in Blender kurz prüfen und die Knochen bei Bedarf zurechtrücken.

  2) binden       – bindet das Mesh mit automatischer Gewichtung an das Skelett und exportiert
                    SK_<Name>.fbx für Unreal.

Aufruf (Windows, im Ordner der Kreatur):
  blender -b -P vael_kreatur_aufbereiten.py -- vorbereiten "D:\\Vael_Quellen\\Spannhornkaefer"
  blender -b -P vael_kreatur_aufbereiten.py -- binden     "D:\\Vael_Quellen\\Spannhornkaefer"

Der Kreatur-Ordner enthält:
  kreatur.json      Steckbrief-Daten (Name, Familie, Klasse, Länge …)
  02_tripo\\        der Tripo-Export (.fbx oder .glb)
Das Skript legt an:
  03_blender\\<Name>.blend
  04_export\\SK_<Name>.fbx

Getestet mit Blender 5.1 (Python-API ist seit 4.x gleich geblieben für alles, was hier benutzt wird).
"""
import bpy, bmesh, json, math, os, re, sys
import numpy as np
from mathutils import Vector, Matrix

# ---------------------------------------------------------------- Fabrikregeln
BUDGET = {"normal": 15000, "elite": 30000, "boss": 60000}   # max. Dreiecke

# Vorlage-Skelett Vielbeiner, normiert auf die Bounding Box des Modells:
#   x: -1 … +1  = halbe Breite (links/rechts)
#   y:  0 … 1   = von der vordersten Spitze (Hörner) bis ganz hinten
#   z:  0 … 1   = vom Boden bis zur höchsten Stelle
# Werte abgeleitet von der Bestiarium-Zeichnung des Spannhornkäfers.
VIELBEINER = {
    "body":   [(0, .40, .55), (0, .86, .55)],
    "head":   [(0, .36, .55), (0, .27, .55)],
    "horn_M": [(0, .29, .62), (0, .08, .70)],
    # Die Kreatur schaut in Blender nach -Y: ihre linke Seite ist +X
    "horn_L": [(.12, .27, .60), (.75, .02, .80)],
    "horn_R": [(-.12, .27, .60), (-.75, .02, .80)],
    # je Bein: Hüfte, Knie, Fußgelenk, Fußspitze
    "legs": {
        "1": [(.37, .41, .45), (.65, .38, .75), (.78, .29, .30), (.82, .23, 0)],
        "2": [(.51, .58, .45), (.83, .60, .75), (.93, .70, .30), (1.0, .76, 0)],
        "3": [(.46, .75, .45), (.76, .83, .75), (.79, .94, .30), (.85, 1.0, 0)],
    },
}
# Vorlage-Skelett Puppe (Sichelpuppe): steht auf einem Rock statt auf Beinen, Arme zur Seite gestreckt.
# Körper senkrecht vom Boden bis zu den Schultern, Kopf darüber, je Arm zwei Knochen: Arm und Sichel.
PUPPE = {
    "body": [(0, .5, .03), (0, .5, .66)],
    "head": [(0, .5, .72), (0, .5, .98)],
    # je Arm: Schulter, Hand, Spitze der Sichel
    "arms": [(.14, .5, .70), (.62, .5, .70), (1.0, .5, .72)],
}
# Vorlage-Skelett Starr: nur Körper und Kopf. Für Kreaturen, deren Glieder das Skript (noch) nicht findet,
# z. B. den kauernden Schleieraffen: das Modell bleibt in seiner Haltung, Unreal bewegt es als Ganzes (Hüpfen, Neigen).
STARR = {
    "body": [(0, .55, .05), (0, .55, .55)],
    "head": [(0, .30, .60), (0, .15, .75)],
}
# Vorlage-Skelett Zweibeiner (Schleieraffe): steht aufrecht in A-Pose, Arme und Beine frei.
# Körper, Kopf, je Arm Ober- und Unterarm, je Bein Ober- und Unterschenkel. "ketten": je Glied die Punkte der Gelenke.
ZWEIBEINER = {
    "body": [(0, .5, .42), (0, .5, .68)],
    "head": [(0, .5, .72), (0, .5, .98)],
    "ketten": {
        "arm": [(.16, .5, .68), (.55, .5, .52), (1.0, .5, .36)],
        "leg": [(.12, .5, .42), (.16, .45, .22), (.18, .5, .0)],
    },
}
# Vorlage-Skelett Flügler (Aschharpyie): hängt aufrecht in der Luft, Flügel zur Seite gebreitet, Beine frei nach unten,
# Kopf nach vorn, Schwanzfächer nach hinten unten. Je Flügel Arm und Hand, je Bein Ober- und Unterschenkel, ein Schwanzknochen.
FLUEGLER = {
    "body": [(0, .5, .50), (0, .5, .80)],
    "head": [(0, .35, .74), (0, .06, .62)],
    "tail": [(0, .62, .48), (0, .95, .22)],
    "ketten": {
        "wing": [(.13, .5, .72), (.56, .5, .78), (1.0, .5, .75)],
        "leg":  [(.10, .5, .48), (.11, .45, .26), (.12, .5, .03)],
    },
}
# Vorlage-Skelett Falter (Nosferalter, Taufalter): hängt aufrecht, Blick nach -Y, vier Flügel flach zur Seite gebreitet.
# Je Seite ein Flügelknochen-Paar (innen, außen) für Vorder- und Hinterflügel zusammen; die Beine sind zu klein für Knochen.
FALTER = {
    "body": [(0, .5, .25), (0, .5, .62)],
    "head": [(0, .5, .64), (0, .5, .82)],
    "ketten": {"wing": [(.07, .5, .55), (.5, .5, .55), (1.0, .5, .55)]},
}
# Vorlage-Skelett Raupe (Draculaupe): liegt der Länge nach, Kopf bei -Y. Eine Kette von Rückenknochen von hinten nach vorn:
# body (Hinterende), seg_2 … seg_5, head. "spine" wird aus dem Mesh gelesen.
RAUPE = {
    "body": [(0, 1.0, .3), (0, .84, .3)],
    "head": [(0, .16, .3), (0, 0, .3)],
    "spine": 6,
}
# Vorlage-Skelett Spinne (Distelspinne): acht Beine, die strahlenförmig von der Brust hinter dem Kopf ausgehen.
# Die Beine findet passe_spinne_an im Mesh; die Vorlage gibt nur Körper und Kopf, falls das nicht gelingt.
SPINNE = {
    "body": [(0, .35, .45), (0, .90, .55)],
    "head": [(0, .20, .30), (0, .02, .25)],
    "legs": {},
}
# Vorlage-Skelett Fee (Schatzfeen, 15.12.2026): steht aufrecht, Arme hängen neben dem Körper, ein Flügelpaar hinter dem
# Rücken zur Seite gebreitet, Blick nach -Y. Je Arm, Bein und Flügel zwei Knochen. passe_fee_an liest alles aus dem Mesh;
# die Vorlage gilt nur, wenn das nicht gelingt.
FEE = {
    "body": [(0, .5, .48), (0, .5, .78)],
    "head": [(0, .5, .80), (0, .5, .97)],
    "ketten": {
        "arm":  [(.10, .5, .78), (.12, .52, .62), (.14, .5, .46)],
        "leg":  [(.05, .5, .48), (.06, .45, .25), (.07, .5, .03)],
        "wing": [(.04, .7, .72), (.5, .8, .78), (1.0, .85, .80)],
    },
}
FEE_PUNKTE = None
FAMILIEN_SKELETT = {"Spinne": SPINNE, "Vielbeiner": VIELBEINER, "Puppe": PUPPE, "Starr": STARR, "Zweibeiner": ZWEIBEINER, "Fluegler": FLUEGLER, "Falter": FALTER, "Raupe": RAUPE, "Fee": FEE}

# ---------------------------------------------------------------- Hilfen
def log(*a): print("[Vael]", *a)

def lade_steckbrief(ordner):
    with open(os.path.join(ordner, "kreatur.json"), encoding="utf-8") as f:
        return json.load(f)

def finde_tripo_datei(ordner):
    # Steckbrief "tripo_datei": eine bestimmte Datei, z. B. das Modell mit gespiegelten Beinen
    # (vael_beine_spiegeln.py) oder das einer anderen Kreatur (der Distelsämling nimmt das der Distelspinne)
    steckbrief = os.path.join(ordner, "kreatur.json")
    if os.path.exists(steckbrief):
        with open(steckbrief, encoding="utf-8") as f:
            datei = json.load(f).get("tripo_datei")
        if datei:
            return datei if os.path.isabs(datei) else os.path.join(ordner, "02_tripo", datei)
    q = os.path.join(ordner, "02_tripo")
    for n in sorted(os.listdir(q)):
        if n.lower().endswith((".fbx", ".glb", ".gltf")):
            return os.path.join(q, n)
    raise FileNotFoundError(f"Keine .fbx/.glb in {q}")

def leere_szene():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def importiere(pfad):
    if pfad.lower().endswith(".fbx"):
        bpy.ops.import_scene.fbx(filepath=pfad)
    else:
        bpy.ops.import_scene.gltf(filepath=pfad)

def meshes():   return [o for o in bpy.data.objects if o.type == "MESH"]
def armaturen(): return [o for o in bpy.data.objects if o.type == "ARMATURE"]

def aktiv(obj, auch=()):
    bpy.ops.object.select_all(action="DESELECT")
    for o in (obj, *auch):
        o.select_set(True)
    bpy.context.view_layer.objects.active = obj

def dreiecke(obj):
    obj.data.calc_loop_triangles()
    return len(obj.data.loop_triangles)

def bbox_welt(obj):
    pts = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi

# ---------------------------------------------------------------- Schritt 1
def vorbereiten(ordner):
    sb = lade_steckbrief(ordner)
    name = sb["name_datei"]
    leere_szene()
    importiere(finde_tripo_datei(ordner))
    log("importiert:", [o.name for o in bpy.data.objects])

    # Tripo-Rig behalten oder verwerfen
    tripo_rig = armaturen()
    behalte_rig = sb.get("tripo_rig_verwenden", False) and tripo_rig
    for a in tripo_rig:
        if not behalte_rig:
            for m in meshes():
                for mod in [x for x in m.modifiers if x.type == "ARMATURE"]:
                    m.modifiers.remove(mod)
                if m.parent == a:
                    mw = m.matrix_world.copy(); m.parent = None; m.matrix_world = mw
            bpy.data.objects.remove(a, do_unlink=True)
    for o in [o for o in bpy.data.objects if o.type not in ("MESH", "ARMATURE")]:
        bpy.data.objects.remove(o, do_unlink=True)

    # alle Mesh-Teile zu einem Objekt vereinen
    ms = meshes()
    aktiv(ms[0], ms[1:])
    if len(ms) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = f"SK_{name}"
    if not behalte_rig:
        obj.vertex_groups.clear()

    # Transformationen anwenden, Drehung aus dem Steckbrief (falls Tripo anders ausrichtet)
    obj.rotation_euler.z += math.radians(sb.get("drehung_z_grad", 0))
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    # Maßstab: Gesamtlänge (vordere Spitze bis hinten, entlang Y) = laenge_cm
    lo, hi = bbox_welt(obj)
    laenge_bu = hi.y - lo.y
    faktor = (sb["laenge_cm"] / 100.0) / laenge_bu       # Blender-Einheit = 1 m
    if sb.get("hoehe_cm"):                                # aufrechte Kreaturen (Puppe): die Höhe zählt
        faktor = (sb["hoehe_cm"] / 100.0) / (hi.z - lo.z)
    if sb.get("spannweite_cm"):                           # Flügler: die Spannweite zählt
        faktor = (sb["spannweite_cm"] / 100.0) / (hi.x - lo.x)
    obj.scale = (faktor,) * 3
    bpy.ops.object.transform_apply(scale=True)

    # Ursprung unten mittig, Kreatur steht auf dem Boden
    lo, hi = bbox_welt(obj)
    unten_mitte = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))
    obj.data.transform(Matrix.Translation(-unten_mitte))
    obj.location = (0, 0, 0)

    # Polygonbudget
    ziel = sb.get("budget_dreiecke", BUDGET[sb.get("klasse", "normal")])
    n = dreiecke(obj)
    if n > ziel:
        mod = obj.modifiers.new("Budget", "DECIMATE")
        mod.ratio = ziel / n
        bpy.ops.object.modifier_apply(modifier=mod.name)
        log(f"reduziert: {n} → {dreiecke(obj)} Dreiecke (Budget {ziel})")
    else:
        log(f"Dreiecke: {n} (Budget {ziel}) – passt")
    # Punkte ohne Fläche (bleiben beim Reduzieren übrig) kosten nur Speicher und Gewichtungszeit
    bm = bmesh.new(); bm.from_mesh(obj.data)
    lose = [v for v in bm.verts if not v.link_faces]
    if lose:
        bmesh.ops.delete(bm, geom=lose, context="VERTS")
        bm.to_mesh(obj.data); obj.data.update()
        log(f"{len(lose)} lose Punkte entfernt.")
    bm.free()

    # Materialnamen vereinheitlichen; Mark-Slot für das gemeinsame Mark-Material anlegen
    for i, slot in enumerate(obj.material_slots):
        if slot.material:
            slot.material.name = f"M_{name}" if i == 0 else f"M_{name}_{i}"
    if "M_Mark" not in [s.material.name for s in obj.material_slots if s.material]:
        mark = bpy.data.materials.get("M_Mark") or bpy.data.materials.new("M_Mark")
        obj.data.materials.append(mark)   # leer zugewiesen: Mark-Adern werden in Unreal per Maske gesetzt

    # Skelett
    if behalte_rig:
        log("Tripo-Rig wird behalten – Knochen bitte in Blender auf die Familiennamen prüfen.")
    else:
        familie = sb["familie"]
        global BEINSEITE, FUSS_ABSTAND, FEE_PUNKTE
        FEE_PUNKTE = sb.get("fee_punkte")
        BEINSEITE = sb.get("beine_seite", "+x")
        FUSS_ABSTAND = sb.get("fuss_abstand", .15)
        if familie not in FAMILIEN_SKELETT:
            log(f"Für die Familie '{familie}' gibt es noch kein Vorlage-Skelett. Mesh ist trotzdem aufbereitet.")
        else:
            baue_vorlage_skelett(obj, name, FAMILIEN_SKELETT[familie], sb.get("hoerner", True))

    os.makedirs(os.path.join(ordner, "03_blender"), exist_ok=True)
    ziel_blend = os.path.join(ordner, "03_blender", f"{name}.blend")
    bpy.ops.wm.save_as_mainfile(filepath=ziel_blend)
    log("gespeichert:", ziel_blend)
    log("Nächster Schritt: Datei in Blender öffnen, Knochen prüfen/zurechtrücken, dann 'binden' ausführen.")

def passe_vielbeiner_an(obj, tpl, hoerner=True):
    """Sucht Füße, Knie, Horn-Spitzen und Kopf direkt im Mesh und schreibt die Vorlage darauf um.
    Funktioniert für jeden Sechsbeiner, der auf dem Boden steht und nach -Y schaut."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    n = lambda p: ((p.x) / hw, (p.y - lo.y) / L, (p.z - lo.z) / H)   # Welt → normiert
    t = copy.deepcopy(tpl)

    # 1) Füße: Punkte nahe am Boden, je Seite in drei Gruppen entlang Y
    boden = [p for p in V if p.z < lo.z + .05 * H and abs(p.x) > .15 * hw]
    beine = {}
    for s, seite in ((-1, "L"), (1, "R")):
        ys = sorted((p for p in boden if p.x * s > 0), key=lambda p: p.y)
        if len(ys) < 6:
            log("Füße nicht sicher gefunden – nehme die Vorlage."); return tpl
        # Gruppen dort trennen, wo entlang Y eine deutliche Lücke ist (Füße liegen auseinander)
        gruppen, akt = [], [ys[0]]
        for a_, b_ in zip(ys, ys[1:]):
            if b_.y - a_.y > .1 * L:
                gruppen.append(akt); akt = []
            akt.append(b_)
        gruppen.append(akt)
        gruppen = sorted(gruppen, key=len, reverse=True)[:3]
        gruppen.sort(key=lambda g: g[0].y)
        beine[seite] = [Vector((sum(q.x for q in g) / len(g), sum(q.y for q in g) / len(g), lo.z)) for g in gruppen]

    anzahl = min(len(beine["L"]), len(beine["R"]))
    nummern = {3: ("1", "2", "3"), 2: ("1", "3"), 1: ("2",)}[anzahl]
    if anzahl < 3:
        log(f"WARNUNG: nur {anzahl * 2} Beine am Boden gefunden statt 6. "
            f"Skelett bekommt nur die Beine {', '.join(nummern)} – Modell ggf. neu erzeugen.")
    t["legs"] = {}

    # 2) Hüfte am Körperrand, Knie = höchster Punkt des Beins zwischen Hüfte und Fuß,
    #    aber unterhalb der Körperoberkante (sonst landen wir in Hörnern/Geweih)
    for i, nr in enumerate(nummern):
        fuss = beine["R"][i]
        huefte = Vector((max(fuss.x * .6, hw * .2), fuss.y * .8 + (lo.y + L * .5) * .2, lo.z + .40 * H))
        mitte = (huefte + fuss) / 2
        kand = [p for p in V if huefte.x * .9 < p.x < fuss.x * 1.35 and abs(p.y - mitte.y) < .12 * L
                and lo.z + .15 * H < p.z < lo.z + .6 * H]
        knie = max(kand, key=lambda p: p.z + .3 * p.x) if kand else Vector((fuss.x * 1.05, mitte.y, lo.z + .5 * H))
        gelenk = knie.lerp(fuss, .6); gelenk.z = max(lo.z + .12 * H, min(gelenk.z, lo.z + .3 * H))
        t["legs"][nr] = [n(huefte), n(knie), n(gelenk), n(fuss)]

    # 3) Geweih-Hörner: äußerste hohe Punkte links/rechts; Ansatz an der Körperflanke
    for s, k in (() if not hoerner else ((1, "horn_L"), (-1, "horn_R"))):
        hoch = [p for p in V if p.z > lo.z + .45 * H and p.x * s > .4 * hw]
        if hoch:
            spitze = max(hoch, key=lambda p: abs(p.x) + .6 * (p.z - lo.z))
            ansatz = Vector((s * .33 * hw, spitze.y, lo.z + .62 * H))
            t[k] = [n(ansatz), n(spitze)]
    # 4) Mittelhorn: höchster Punkt nahe der Mitte in der vorderen Hälfte
    mitte_v = [p for p in V if abs(p.x) < .12 * hw and p.y < lo.y + .55 * L]
    if mitte_v and hoerner:
        sp = max(mitte_v, key=lambda p: p.z)
        t["horn_M"] = [n(Vector((0, sp.y + .08 * L, lo.z + .62 * H))), n(sp)]
    # 5) Kopf: vorderster Punkt in der Mitte
    vorn = [p for p in V if abs(p.x) < .15 * hw]
    if vorn:
        kp = min(vorn, key=lambda p: p.y)
        t["head"] = [n(Vector((0, kp.y + .22 * L, kp.z))), n(kp)]
        t["body"] = [n(Vector((0, kp.y + .24 * L, lo.z + .5 * H))), n(Vector((0, hi.y - .08 * L, lo.z + .5 * H)))]
    log("Skelett an das Mesh angepasst (Füße, Knie, Hörner, Kopf gefunden).")
    return t

# Seite, deren Beine passe_spinne_an liest ("+x" oder "-x", Steckbrief "beine_seite"): bei der Kettenkrabbe steht auf
# +X ein Bein in der Luft, auf -X stehen alle vier am Boden. Gelesen wird gespiegelt, das Skelett liegt wie immer auf +X.
BEINSEITE = "+x"
# So weit außen (Anteil der halben Breite) muss ein Fuß stehen (Steckbrief "fuss_abstand"): die große Schere der
# Kettenkrabbe liegt mit der Spitze am Boden, nah an der Mitte, und darf nicht als Fuß gelten.
FUSS_ABSTAND = .15

def passe_spinne_an(obj, tpl):
    """Spinne: sucht die vier Füße einer Seite (+X) im Mesh, nach vorn bis hinten geordnet, und folgt jedem Bein von
    der Brust hinter dem Kopf bis zum Fuß: Hüfte, Knie (höchster Punkt) und Fußgelenk liegen auf seiner Mittellinie.
    Das Modell muss symmetrische Beine haben (vael_beine_spiegeln.py) und nach -Y schauen."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    if BEINSEITE == "-x":
        V = [Vector((-p.x, p.y, p.z)) for p in V]
    n = lambda p: ((p.x) / hw, (p.y - lo.y) / L, (p.z - lo.z) / H)
    t = copy.deepcopy(tpl)

    def seite(V):
        """Füße und Beinlinien der +X-Seite von V; gibt die Beine und die y ihrer Füße zurück."""
        # Füße: Punkte am Boden auf der +X-Seite, nach Abstand gruppiert
        boden = [p for p in V if p.z < lo.z + .05 * H and p.x > FUSS_ABSTAND * hw]
        gruppen = []
        for q in boden:
            for g in gruppen:
                if (Vector((q.x, q.y)) - g["m"]).length < .1 * max(2 * hw, L):
                    g["n"] += 1; g["s"] += Vector((q.x, q.y)); g["m"] = g["s"] / g["n"]
                    break
            else:
                gruppen.append({"m": Vector((q.x, q.y)), "s": Vector((q.x, q.y)), "n": 1})
        gruppen = sorted(gruppen, key=lambda g: g["n"], reverse=True)[:4]
        gruppen.sort(key=lambda g: g["m"].y)
        if len(gruppen) < 4:
            log(f"WARNUNG: nur {len(gruppen)} Füße je Seite gefunden statt 4.")

        # Kopf vorn in der Mitte, die Brust ein Stück dahinter
        vorn = [p for p in V if abs(p.x) < .15 * hw]
        kp = min(vorn, key=lambda p: p.y)
        brust = Vector((0, kp.y + .20 * L, lo.z + .30 * H))
        t["head"] = [n(Vector((0, kp.y + .14 * L, kp.z))), n(kp)]
        t["body"] = [n(Vector((0, brust.y, lo.z + .40 * H))), n(Vector((0, hi.y - .08 * L, lo.z + .55 * H)))]

        # Jedes Bein liegt in seinem eigenen Winkelbereich um die Brust. Darin wird seine Mittellinie Scheibe für Scheibe
        # vom Fuß bis zum Körper gesucht (Median der Punkte, damit einzelne Dornen sie nicht verziehen); Knie = höchster
        # Punkt der Linie, Hüfte = wo sie im Körper verschwindet. Vorher saßen Knie und Hüfte geschätzt, die Oberschenkel
        # lagen neben ihren Knochen und verzerrten beim Laufen (Distelspinne, 28. Oktober 2026).
        def median(werte):
            werte = sorted(werte); return werte[len(werte) // 2]

        t["legs"] = {}
        for i, g in enumerate(gruppen):
            fuss = Vector((g["m"].x, g["m"].y, lo.z))
            winkel = math.atan2(fuss.y - brust.y, fuss.x - brust.x)
            r_fuss = math.hypot(fuss.x - brust.x, fuss.y - brust.y)
            sektor = []
            for q in V:
                d = (math.atan2(q.y - brust.y, q.x - brust.x) - winkel + math.pi) % (2 * math.pi) - math.pi
                if abs(d) < math.radians(9) and q.x > .1 * hw and q.z < lo.z + .7 * H:
                    sektor.append((math.hypot(q.x - brust.x, q.y - brust.y), q))
            linie = []
            scheiben = 14
            for k in range(scheiben):
                r0, r1 = r_fuss * k / scheiben, r_fuss * (k + 1) / scheiben
                lage = [q for r, q in sektor if r0 <= r < r1]
                if len(lage) >= 3:
                    # Die Unterkante der Scheibe: das Bein, nicht die Dornen und Schuppen darüber
                    tief = sorted(lage, key=lambda q: q.z)[:max(3, len(lage) // 3)]
                    linie.append(Vector((median([q.x for q in tief]), median([q.y for q in tief]), median([q.z for q in tief]))))
            aussen = [p for p in linie if math.hypot(p.x - brust.x, p.y - brust.y) > .25 * r_fuss]
            if len(aussen) < 4:
                log(f"Bein {i + 1}: Mittellinie nicht gefunden – nehme die Schätzung.")
                richtung = Vector((fuss.x, fuss.y - brust.y, 0)).normalized()
                huefte = brust + richtung * (.22 * hw); huefte.z = lo.z + .30 * H
                knie = huefte.lerp(fuss, .4) + Vector((0, 0, .3 * H))
            else:
                huefte = aussen[0]
                knie = max(aussen, key=lambda p: p.z)
            nach_knie = [p for p in aussen if math.hypot(p.x - brust.x, p.y - brust.y) > math.hypot(knie.x - brust.x, knie.y - brust.y)]
            gelenk = nach_knie[len(nach_knie) // 2] if nach_knie else knie.lerp(fuss, .55)
            t["legs"][str(i + 1)] = [n(huefte), n(knie), n(gelenk), n(fuss)]
        return dict(t["legs"]), [g["m"].y for g in gruppen]

    beine, fuss_y = seite(V)
    if BEINSEITE == "beide":
        # Unsymmetrische Kreatur (Kettenkrabbe): jede Seite für sich vermessen. Fehlt einer Seite ein Fuß am Boden
        # (ein Bein in der Luft), nimmt sie dafür das gespiegelte Bein der anderen Seite mit dem nächsten Fuß.
        kopf_rumpf = (t["head"], t["body"])
        beine_r, fuss_y_r = seite([Vector((-p.x, p.y, p.z)) for p in V])
        t["head"], t["body"] = kopf_rumpf
        def auffuellen(kurz, ky, voll, vy):
            if len(kurz) >= len(voll): return kurz
            frei = list(range(len(ky))); neu = {}
            for i, y in enumerate(vy):
                j = min(frei, key=lambda j: abs(ky[j] - y), default=None)
                if j is not None and abs(ky[j] - y) < .1 * L:
                    neu[str(i + 1)] = kurz[str(j + 1)]; frei.remove(j)
                else:
                    neu[str(i + 1)] = voll[str(i + 1)]; log(f"Bein {i + 1}: auf dieser Seite kein Fuß am Boden – gespiegelt.")
            return neu
        beine, beine_r = auffuellen(beine, fuss_y, beine_r, fuss_y_r), auffuellen(beine_r, fuss_y_r, beine, fuss_y)
        t["legs_R"] = beine_r
    t["legs"] = beine
    log(f"Spinnen-Skelett angepasst: {len(t['legs'])} Beinpaare{' (je Seite eigene)' if 'legs_R' in t else ''}.")
    return t

def passe_puppe_an(obj, tpl):
    """Sucht die Höhe der ausgestreckten Arme und die Hände im Mesh und schreibt die Vorlage darauf um."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    t = copy.deepcopy(tpl)
    # Arme: alles, was weit seitlich und oberhalb des Rocks liegt
    seitlich = sorted(p.z for p in V if abs(p.x) > .45 * hw and p.z > lo.z + .45 * H)
    if len(seitlich) < 10:
        log("Arme nicht sicher gefunden – nehme die Vorlage."); return tpl
    arm_z = (seitlich[len(seitlich) // 2] - lo.z) / H
    # Mitte des Körpers in der Tiefe: Schwerpunkt der Punkte nahe der Achse
    achse = [p.y for p in V if abs(p.x) < .2 * hw]
    cy = ((sum(achse) / len(achse)) - lo.y) / L if achse else .5
    # Hand: dort, wo der Arm endet und die Sichel beginnt – der Arm ist dünn, die Sichel reicht hoch und tief
    t["body"] = [(0, cy, .03), (0, cy, arm_z - .04)]
    t["head"] = [(0, cy, arm_z + .03), (0, cy, .98)]
    t["arms"] = [(.14, cy, arm_z), (.60, cy, arm_z), (1.0, cy, arm_z + .02)]
    log(f"Skelett an die Puppe angepasst (Armhöhe {arm_z:.2f}, Körpermitte {cy:.2f}).")
    return t

def passe_zweibeiner_an(obj, tpl):
    """Sucht Hände und Füße im Mesh (A-Pose, Blick nach -Y) und legt Schultern, Ellbogen, Hüften und Knie dazwischen."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    n = lambda p: (abs(p.x) / hw, (p.y - lo.y) / L, (p.z - lo.z) / H)   # Welt → normiert, auf die linke Seite (+X) gespiegelt
    t = copy.deepcopy(tpl)
    mittel = lambda ps: Vector((sum(abs(p.x) for p in ps) / len(ps), sum(p.y for p in ps) / len(ps), sum(p.z for p in ps) / len(ps)))

    # Hände: die äußersten Punkte links und rechts; Füße: die tiefsten Punkte abseits der Mitte (ohne Schwanz)
    haende = [p for p in V if abs(p.x) > .88 * hw]
    fuesse = [p for p in V if p.z < lo.z + .04 * H and abs(p.x) > .06 * hw and abs(p.x) < .6 * hw]
    if len(haende) < 6 or len(fuesse) < 6:
        log("Hände oder Füße nicht sicher gefunden – nehme die Vorlage."); return tpl
    hand, fuss = mittel(haende), mittel(fuesse)

    # Körpermitte in der Tiefe und die Höhe der Schultern: dort, wo der Rumpf unter dem Kopf am breitesten ist
    achse = [p.y for p in V if abs(p.x) < .1 * hw and p.z > lo.z + .3 * H]
    cy = sum(achse) / len(achse) if achse else (lo.y + hi.y) / 2
    schulter_z = hand.z + (hand.x - .16 * hw) * .75            # A-Pose: der Arm fällt nach außen ab
    schulter_z = max(lo.z + .55 * H, min(schulter_z, lo.z + .74 * H))
    schulter = Vector((.16 * hw, cy, schulter_z))
    ellbogen = (schulter + hand) / 2
    huefte = Vector((max(fuss.x * .7, .08 * hw), cy, lo.z + .42 * H))
    knie = (huefte + Vector((fuss.x, cy, lo.z))) / 2; knie.y -= .04 * L   # Knie zeigen nach vorn
    fussgelenk = Vector((fuss.x, cy, lo.z))

    cyn = (cy - lo.y) / L
    t["body"] = [(0, cyn, .42), (0, cyn, (schulter_z - lo.z) / H)]
    t["head"] = [(0, cyn, (schulter_z - lo.z) / H + .04), (0, cyn, .98)]
    t["ketten"] = {"arm": [n(schulter), n(ellbogen), n(hand)], "leg": [n(huefte), n(knie), n(fussgelenk)]}
    log(f"Skelett an den Zweibeiner angepasst (Schulterhöhe {(schulter_z - lo.z) / H:.2f}, Hand bei {hand.x / hw:.2f}/{(hand.z - lo.z) / H:.2f}, Fuß bei {fuss.x / hw:.2f}).")
    return t

def passe_fluegler_an(obj, tpl):
    """Sucht Flügelspitzen, Füße, Schnabel und Schwanz im Mesh (Flügel gebreitet, Blick nach -Y) und legt die Gelenke
    dazwischen. Jede Seite für sich: Tripo-Modelle sind selten genau spiegelgleich. Die Punkte kommen als Weltkoordinaten zurück."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    mittel = lambda ps: sum(ps, Vector()) / len(ps)
    t = copy.deepcopy(tpl)

    # Rumpf: Punkte nahe der Achse oberhalb der Beine; Beine: alles Tiefe, das nicht zum Schwanz hinten gehört
    rumpf = [p for p in V if abs(p.x) < .12 * hw and p.z > lo.z + .5 * H]
    cy = mittel(rumpf).y if rumpf else 0
    # Beine: unter dem Rumpf, nahe der Achse, nicht hinten beim Schwanz (hängende Schwungfedern und der Schwanz reichen oft tiefer als die Füße)
    unten = [p for p in V if p.z < lo.z + .42 * H and abs(p.x) < .3 * hw and p.y < cy + .2 * L]
    if len(rumpf) < 10 or len(unten) < 10:
        log("Rumpf oder Füße nicht sicher gefunden – nehme die Vorlage."); return tpl
    cy = mittel(rumpf).y
    xm = mittel(unten).x                                   # Mitte zwischen den Füßen
    huefte_z = lo.z + .5 * H
    schnabel = mittel(sorted(V, key=lambda p: p.y)[:30])
    hinten = [p for p in V if p.y > lo.y + .88 * L and p.z < lo.z + .5 * H]
    schwanz = mittel(hinten) if len(hinten) >= 6 else Vector((0, hi.y, lo.z + .25 * H))
    schwanz_ab = cy + .35 * (schwanz.y - cy)               # hinter dieser Linie beginnt der Schwanz

    wing, leg = {}, {}
    for seite, s in (("L", 1), ("R", -1)):
        spitze = [p for p in V if p.x * s > .9 * hw]
        hand = [p for p in V if .5 * hw < p.x * s < .62 * hw]
        hand.sort(key=lambda p: -p.z); hand = hand[:max(6, len(hand) // 3)]   # der Knochen läuft an der Oberkante des Flügels
        ansatz = [p for p in V if .12 * hw < p.x * s < .24 * hw and p.z > lo.z + .5 * H]
        bein = [p for p in unten if (p.x - xm) * s > 0]
        if min(len(spitze), len(hand), len(ansatz), len(bein)) < 6:
            log(f"Flügel oder Bein {seite} nicht sicher gefunden – nehme die Vorlage."); return tpl
        a = mittel(ansatz)
        wing[seite] = [Vector((s * .13 * hw, a.y, a.z)), mittel(hand), mittel(spitze)]
        bein.sort(key=lambda p: p.z)
        fuss = mittel(bein[:max(6, len(bein) // 10)])
        knie_z = (fuss.z + huefte_z) / 2
        knie_pts = [p for p in bein if abs(p.z - knie_z) < .05 * H]
        knie = mittel(knie_pts) if len(knie_pts) >= 4 else (fuss + Vector((fuss.x, cy, huefte_z))) / 2
        leg[seite] = [Vector((knie.x, cy, huefte_z)), knie, fuss]

    schulter_z = (wing["L"][0].z + wing["R"][0].z) / 2
    t["body"] = [Vector((0, cy, huefte_z)), Vector((0, cy, schulter_z + .05 * H))]
    t["head"] = [Vector((0, cy - .25 * (cy - schnabel.y), schnabel.z + .12 * H)), schnabel]
    t["tail"] = [Vector((xm, schwanz_ab, huefte_z)), schwanz]
    t["ketten"] = {"wing": wing, "leg": leg}
    log(f"Skelett an den Flügler angepasst (Schulterhöhe {(schulter_z - lo.z) / H:.2f}, Flügelspitzen bei "
        f"{wing['L'][2].x:.2f}/{wing['R'][2].x:.2f} m, Füße bei {leg['L'][2].x:.2f}/{leg['R'][2].x:.2f} m, Schnabel {(schnabel.y - lo.y) / L:.2f}).")
    return t

def fee_flaechen(V):
    """Feen (Blick nach -Y, Flügel hinter dem Rücken): welche Punkte zum Flügel gehören, wie bei vael_feen_takt.py.
    Die äußeren Flügelspitzen liegen weit neben dem Körper; durch sie wird ein flaches Band y = a + k|x| gelegt, und jeder
    Punkt nahe diesem Band außerhalb der Schulterblätter ist Flügel. Gibt Maske und Kennwerte zurück."""
    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    H = float(z.max() - z.min())
    aussen = np.abs(x)
    breite = float(aussen.max())
    spitzen = aussen > .72 * breite
    k, a = np.polyfit(aussen[spitzen], y[spitzen], 1)
    dicke = .035 * H
    woelbung = np.clip(aussen / breite, 0, 1) * .05 * H
    auf_band = np.abs(y - (a + k * aussen)) < dicke + woelbung
    zs = z[auf_band & (aussen > .4 * breite)]
    z_unten, z_oben = float(np.percentile(zs, .5)) - .02 * H, float(np.percentile(zs, 99.5)) + .03 * H
    brust = (z > z_unten) & (z < z_oben) & (y < a - dicke)
    innen = float(np.percentile(aussen[brust], 60)) * .45 if brust.any() else .08 * breite
    fluegel = auf_band & (aussen > innen) & (z > z_unten) & (z < z_oben)
    return fluegel, dict(a=float(a), k=float(k), innen=innen, breite=breite, H=H)


def passe_fee_an(obj, tpl):
    """Sucht Flügel, Hände, Füße, Hals und Hüfte im Mesh einer Fee (Blick nach -Y, Arme hängend, Flügel hinten).
    Jede Seite für sich. Die Punkte kommen als Weltkoordinaten zurück."""
    import copy
    V = np.array([obj.matrix_world @ v.co for v in obj.data.vertices])
    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    z0 = float(z.min()); H = float(z.max()) - z0
    fl, w = fee_flaechen(V)
    kern = ~fl
    rumpf = kern & (np.abs(x) < .05 * H) & (z > z0 + .45 * H) & (z < z0 + .7 * H)
    if rumpf.sum() < 20 or fl.sum() < 50:
        log("Rumpf oder Flügel nicht sicher gefunden – nehme die Vorlage."); return tpl
    cy = float(np.median(y[rumpf]))
    nah = kern & (np.abs(y - cy) < .15 * H)

    def breite_bei(h, dh=.012):
        s = nah & (np.abs(z - (z0 + h * H)) < dh * H)
        return float(np.percentile(np.abs(x[s]), 97)) if s.sum() > 10 else 9.0

    # Hals: die schmalste Stelle zwischen Schultern und Kopf
    stufen = np.arange(.66, .92, .01)
    hals_h = float(stufen[int(np.argmin([breite_bei(h) for h in stufen]))])
    schulter_h = hals_h - .035
    schulter_x = .78 * breite_bei(hals_h - .06, .02)
    huefte_h = .58 * hals_h
    huefte_x = max(.45 * breite_bei(huefte_h, .02), .035 * H)
    kopf_oben = float(np.percentile(z[kern & (np.abs(x) < .08 * H) & (z > z0 + hals_h * H)], 98))
    kopf_y = float(np.median(y[kern & (z > z0 + (hals_h + .05) * H) & (np.abs(x) < .06 * H)]))

    arm, leg, wing = {}, {}, {}
    for seite, s in (("L", 1), ("R", -1)):
        sx = s * x
        # Hand: die äußersten Punkte neben der Hüfte (die Arme hängen), davon die tiefsten
        # nur vorne am Körper (die Federn hängender Flügel liegen dahinter) und nicht weiter außen als ein Arm reicht
        band = (kern & (sx > 0) & (sx < .3 * H) & (z > z0 + .28 * H) & (z < z0 + (schulter_h - .12) * H)
                & (y > cy - .1 * H) & (y < cy + .04 * H))
        if band.sum() < 20:
            log(f"Arm {seite} nicht sicher gefunden – nehme die Vorlage."); return tpl
        rand = float(np.percentile(sx[band], 99.5))
        hp = V[band & (sx > rand - .035 * H)]
        hp = hp[np.argsort(hp[:, 2])][:max(5, len(hp) // 3)]
        hand = Vector(hp.mean(0))
        schulter = Vector((s * schulter_x, cy, z0 + schulter_h * H))
        ellbogen = (schulter + hand) / 2; ellbogen.y += .015 * H
        arm[seite] = [schulter, ellbogen, hand]
        # Fuß: die tiefsten Punkte dieser Seite
        fp = V[kern & (sx > .005 * H) & (sx < .2 * H) & (np.abs(y - cy) < .12 * H) & (z < z0 + .03 * H)]   # ohne Schwanz am Boden
        if len(fp) < 5:
            log(f"Fuß {seite} nicht sicher gefunden – nehme die Vorlage."); return tpl
        fuss = Vector((fp[:, 0].mean(), fp[:, 1].mean(), z0 + .045 * H))
        huefte = Vector((s * huefte_x, cy, z0 + huefte_h * H))
        knie_z = (huefte.z + fuss.z) / 2
        kp = V[kern & (sx > 0) & (np.abs(z - knie_z) < .02 * H) & (np.abs(y - cy) < .12 * H) & (sx < huefte_x * 2.5)]
        knie = Vector(kp.mean(0)) if len(kp) > 5 else (huefte + fuss) / 2
        knie.y -= .01 * H
        leg[seite] = [huefte, knie, fuss]
        # Flügel: Ansatz am Rücken, Spitze ganz außen, Mitte dazwischen
        f = fl & (sx > 0)
        if f.sum() < 20:
            log(f"Flügel {seite} nicht sicher gefunden – nehme die Vorlage."); return tpl
        spitze = Vector(V[f & (sx > np.percentile(sx[f], 98))].mean(0))
        ansatz_p = V[f & (sx < w["innen"] + .05 * H)]
        ansatz = Vector(ansatz_p.mean(0)) if len(ansatz_p) > 5 else Vector((s * w["innen"], w["a"] + w["k"] * w["innen"], spitze.z))
        ansatz.x = s * w["innen"] * .5
        mitte_x = (abs(ansatz.x) + abs(spitze.x)) / 2
        mp = V[f & (np.abs(sx - mitte_x) < .03 * H)]
        mitte = Vector(mp.mean(0)) if len(mp) > 5 else (ansatz + spitze) / 2
        wing[seite] = [ansatz, mitte, spitze]

    # Steckbrief "fee_punkte": Gelenke von Hand, aus der Vorderansicht abgelesen, für Haltungen, die die Suche nicht
    # versteht (Elster auf einem Bein mit erhobener Münze). Je Kette drei Punkte [x, z] in Metern (Ursprung unten mittig);
    # die Tiefe y kommt aus dem Mesh an dieser Stelle. Dazu "hals_z" in Metern.
    vp = FEE_PUNKTE or {}
    def mit_tiefe(xz, maske):
        px, pz = xz
        nah_p = maske & ((x - px) ** 2 + (z - z0 - pz) ** 2 < .03 ** 2)
        return Vector((px, float(np.median(y[nah_p])) if nah_p.sum() > 3 else cy, z0 + pz))
    for kette, ziel in (("arm", arm), ("leg", leg), ("wing", wing)):
        for seite in ("L", "R"):
            if f"{kette}_{seite}" in vp:
                ziel[seite] = [mit_tiefe(q, fl if kette == "wing" else kern) for q in vp[f"{kette}_{seite}"]]
    if "hals_z" in vp:
        hals_h = vp["hals_z"] / H
    if vp:
        huefte_h = ((leg["L"][0].z + leg["R"][0].z) / 2 - z0) / H
        schulter_h = ((arm["L"][0].z + arm["R"][0].z) / 2 - z0) / H
        log(f"Gelenke aus dem Steckbrief: {sorted(vp)}")

    t = copy.deepcopy(tpl)
    t["body"] = [Vector((0, cy, z0 + huefte_h * H)), Vector((0, cy, z0 + schulter_h * H))]
    t["head"] = [Vector((0, cy, z0 + hals_h * H)), Vector((0, kopf_y, kopf_oben))]
    t["ketten"] = {"arm": arm, "leg": leg, "wing": wing}
    log(f"Skelett an die Fee angepasst: Hals {hals_h:.2f}, Schulter {schulter_x / H:.3f}, Hände "
        f"{arm['L'][2].x:.2f}/{arm['R'][2].x:.2f} m auf {(arm['L'][2].z - z0) / H:.2f}, Füße {leg['L'][2].x:.2f}/{leg['R'][2].x:.2f} m, "
        f"Flügelspitzen {wing['L'][2].x:.2f}/{wing['R'][2].x:.2f} m, {int(fl.sum())} Flügelpunkte.")
    return t


def fee_gewichtung(obj, arm):
    """Gewichte einer Fee: Flügelpunkte nur an die Flügelknochen ihrer Seite (und den Körper), alle anderen nie an einen
    Flügel. Sonst wie abstands_gewichtung: die nächsten Knochen, weich überblendet. vael_kreatur_gewichte.py glättet danach."""
    mw, owm = arm.matrix_world, obj.matrix_world
    segs = [(b.name, np.array(mw @ b.head_local), np.array(mw @ b.tail_local)) for b in arm.data.bones if b.name != "root"]
    P = np.array([owm @ v.co for v in obj.data.vertices])
    D = np.empty((len(P), len(segs)))
    for j, (_, a, b) in enumerate(segs):
        ab = b - a
        t = np.clip(((P - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
        D[:, j] = np.linalg.norm(P - (a + t[:, None] * ab), axis=1)
    # Das flache Band allein reicht nicht (15.12.2026, Elster/Würger/Laube): lange Federn hängen bis zum Boden, Waffen
    # stecken im Rucksack zwischen den Flügeln, der Elsterschwanz liegt zwischen den Beinen. Darum nach Lage im Raum:
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    z0 = float(z.min()); H = float(z.max()) - z0
    ax = np.abs(x)
    k = {n: (a, b) for n, a, b in segs}
    glied = [j for j, (n, _, _) in enumerate(segs) if n.startswith(("arm_", "leg_"))]
    am_glied = D[:, glied].min(1) < .04 * H                       # eng an Arm oder Bein: bleibt dort
    kern = (ax < .05 * H) & (z > z0 + .45 * H) & (z < z0 + .7 * H)
    ruecken = float(np.percentile(y[kern], 90)) if kern.sum() > 20 else float(np.median(y))
    hinten = y > ruecken + .01 * H
    huefte_z = k["body"][0][2]
    reichweite = max(abs(p[0]) for j in glied for p in k[segs[j][0]]) + .05 * H
    # zwischen den Beinen oder weit hinten (Elsterschwanz am Boden): hängt am Becken
    schwanz = hinten & (z < huefte_z) & ((ax < .15 * H) | (y > ruecken + .12 * H)) & ~am_glied
    fl = np.zeros(len(P), bool)
    ueber = np.zeros(len(P), bool)
    for s in (1, -1):
        seite = x * s > 0
        wurzel, gelenk = k["wing_L_upper" if s > 0 else "wing_R_upper"]
        rx, rz, wx, wz = abs(wurzel[0]), wurzel[2], abs(gelenk[0]), gelenk[2]
        linie = rz + (np.clip(ax, rx, wx) - rx) / max(wx - rx, 1e-6) * (wz - rz)
        ueber |= seite & hinten & (z > linie + .02 * H) & (ax < wx)     # über der Flügeloberkante: Rucksack, Waffen
        fl |= seite & ~am_glied & ((hinten & (ax > max(.08 * H, rx + .03 * H))) | (ax > reichweite))
    fl &= ~ueber & ~schwanz
    nur_koerper = (ueber | schwanz) & ~fl
    # Tripo verschweißt herabhängende Flügelfedern mit Schwanz, Rock und Armen; beim Schlagen zögen sie die Haut zu langen
    # Bahnen. Flächen zwischen Flügel und Körper werden darum getrennt, wo sie tief unter dem Flügelansatz liegen.
    ansatz_z = min(k["wing_L_upper"][0][2], k["wing_R_upper"][0][2]) - .12 * H
    bm = bmesh.new(); bm.from_mesh(obj.data); bm.verts.ensure_lookup_table()
    weg = [f for f in bm.faces if len({bool(fl[v.index]) for v in f.verts}) > 1
           and sum(P[v.index][2] for v in f.verts) / len(f.verts) < ansatz_z]
    if weg:
        bmesh.ops.delete(bm, geom=weg, context="FACES_ONLY")
        bm.to_mesh(obj.data); obj.data.update()
    bm.free()
    for j, (n, _, _) in enumerate(segs):
        if n.startswith("wing_"):
            seite = 1 if "_L_" in n else -1
            D[~fl | (x * seite <= 0), j] = np.inf
        elif n != "body":
            D[fl, j] = np.inf
            if n != "head":
                D[nur_koerper, j] = np.inf
    obj.vertex_groups.clear()
    gruppen = [obj.vertex_groups.new(name=n) for n, _, _ in segs]
    obj.vertex_groups.new(name="root")
    ordnung = np.argsort(D, axis=1)[:, :3]
    dn = np.take_along_axis(D, ordnung, 1)
    gilt = dn <= dn[:, :1] * 1.4 + 1e-4
    ws = np.where(gilt, 1.0 / (dn * dn + 1e-6), 0.0)
    ws /= ws.sum(1, keepdims=True)
    for i in range(len(P)):
        for j in range(3):
            if ws[i, j] > 1e-3:
                gruppen[ordnung[i, j]].add([i], float(ws[i, j]), "REPLACE")
    log(f"Fee-Gewichtung fertig: {len(P)} Punkte, davon {int(fl.sum())} Flügel, auf {len(segs)} Knochen; "
        f"{len(weg)} Flächen zwischen Flügel und Körper getrennt.")


def passe_falter_an(obj, tpl):
    """Legt Körper und Flügelknochen in die Ebene der Flügel (Blick nach -Y)."""
    import copy
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    aussen = [p for p in V if abs(p.x) > .4 * hw]
    rumpf = [p for p in V if abs(p.x) < .1 * hw]
    if len(aussen) < 10 or len(rumpf) < 10:
        log("Flügel nicht sicher gefunden – nehme die Vorlage."); return tpl
    fy = (sum(p.y for p in aussen) / len(aussen) - lo.y) / L          # Tiefe der Flügelebene
    fz = (sum(p.z for p in aussen) / len(aussen) - lo.z) / H          # mittlere Höhe der Flügel
    ry = (sum(p.y for p in rumpf) / len(rumpf) - lo.y) / L            # Tiefe der Körpermitte
    t = copy.deepcopy(tpl)
    t["body"] = [(0, ry, .25), (0, ry, .62)]
    t["head"] = [(0, ry, .64), (0, ry, .82)]
    t["ketten"] = {"wing": [(.07, fy, fz), (.5, fy, fz), (1.0, fy, fz)]}
    log(f"Skelett an den Falter angepasst (Flügelebene {fy:.2f}, Flügelhöhe {fz:.2f}, Körpermitte {ry:.2f}).")
    return t

def passe_raupe_an(obj, tpl):
    """Schneidet die Raupe der Länge nach in Scheiben und legt die Rückenknochen durch deren Mitten (als Weltpunkte, hinten → vorn)."""
    import copy
    lo, hi = bbox_welt(obj)
    L = hi.y - lo.y
    V = [obj.matrix_world @ v.co for v in obj.data.vertices]
    n = tpl["spine"]
    punkte = []
    for k in range(n + 1):
        y = hi.y - L * (.03 + .94 * k / n)
        scheibe = [p for p in V if abs(p.y - y) < L * .09]
        if len(scheibe) < 3:
            log("Raupe nicht sicher gefunden – nehme die Vorlage."); return tpl
        punkte.append(Vector((sum(p.x for p in scheibe) / len(scheibe), y, sum(p.z for p in scheibe) / len(scheibe))))
    t = copy.deepcopy(tpl)
    t["body"] = [punkte[0], punkte[1]]
    t["head"] = [punkte[n - 1], punkte[n]]
    t["spine"] = punkte[2:n]            # Gelenke zwischen body und head
    log(f"Skelett an die Raupe angepasst ({n} Rückenknochen, Kopfhöhe {(punkte[n].z - lo.z) / (hi.z - lo.z):.2f}).")
    return t

def baue_vorlage_skelett(obj, name, tpl, hoerner=True):
    if tpl is FALTER:
        tpl = passe_falter_an(obj, tpl)
        hoerner = False
    if tpl is RAUPE:
        tpl = passe_raupe_an(obj, tpl)
        hoerner = False
    if tpl is FLUEGLER:
        tpl = passe_fluegler_an(obj, tpl)
        hoerner = False
    if tpl is ZWEIBEINER:
        tpl = passe_zweibeiner_an(obj, tpl)
        hoerner = False
    if tpl is VIELBEINER:
        tpl = passe_vielbeiner_an(obj, tpl, hoerner)
    if tpl is SPINNE:
        tpl = passe_spinne_an(obj, tpl)
        hoerner = False
    if tpl is PUPPE:
        tpl = passe_puppe_an(obj, tpl)
        hoerner = False
    if tpl is FEE:
        tpl = passe_fee_an(obj, tpl)
        hoerner = False
    if tpl is STARR:
        hoerner = False
    lo, hi = bbox_welt(obj)
    hw, L, H = (hi.x - lo.x) / 2, hi.y - lo.y, hi.z - lo.z
    vorne = lo.y   # Blender: Kreatur schaut nach -Y (Blender-Vorderansicht)

    def p(n):  # normiert → Welt; Weltpunkte (Vector) bleiben, wie sie sind
        if isinstance(n, Vector): return n.copy()
        x, y, z = n
        return Vector((x * hw, vorne + y * L, z * H))

    arm_data = bpy.data.armatures.new(f"SKEL_{name}")
    arm = bpy.data.objects.new(f"SKEL_{name}", arm_data)
    bpy.context.collection.objects.link(arm)
    aktiv(arm)
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm_data.edit_bones

    def knochen(nm, a, b, eltern=None, verbunden=False):
        k = eb.new(nm); k.head = a; k.tail = b
        if eltern: k.parent = eltern; k.use_connect = verbunden
        return k

    root = knochen("root", Vector((0, 0, 0)), Vector((0, 0, H * .2)))
    body = knochen("body", p(tpl["body"][0]), p(tpl["body"][1]), root)
    # Raupe: Rückenknochen zwischen Körper (hinten) und Kopf, als Kette
    vor_kopf = body
    if isinstance(tpl.get("spine"), list):
        gelenke = [p(tpl["body"][1])] + [p(g) for g in tpl["spine"]]
        for i in range(len(gelenke) - 1):
            vor_kopf = knochen(f"seg_{i + 2}", gelenke[i], gelenke[i + 1], vor_kopf, True)
    head = knochen("head", p(tpl["head"][0]), p(tpl["head"][1]), vor_kopf)
    for h in ("horn_M", "horn_L", "horn_R") if hoerner else ():
        knochen(h, p(tpl[h][0]), p(tpl[h][1]), head)
    for nr in tpl.get("legs", {}):
        # Blick nach -Y: links ist +X. "legs_R" (Spinne, beine_seite "beide"): eigene Beine der rechten Seite, auf +X gespiegelt
        for seite, s in (("L", 1), ("R", -1)):
            huefte, knie, gelenk, spitze = (tpl.get("legs_R") or tpl["legs"]).get(nr, tpl["legs"][nr]) if seite == "R" else tpl["legs"][nr]
            m = lambda v: (v[0] * s, v[1], v[2])
            ansatz = p((m(huefte)[0] * .55, huefte[1], huefte[2]))
            c = knochen(f"leg_{seite}{nr}_coxa", ansatz, p(m(huefte)), body)
            f = knochen(f"leg_{seite}{nr}_femur", p(m(huefte)), p(m(knie)), c, True)
            t = knochen(f"leg_{seite}{nr}_tibia", p(m(knie)), p(m(gelenk)), f, True)
            knochen(f"leg_{seite}{nr}_foot", p(m(gelenk)), p(m(spitze)), t, True)
    for glied, punkte in tpl.get("ketten", {}).items():
        # Blick nach -Y: links ist +X. Knochen heißen arm_L_upper, arm_L_lower, leg_R_upper …
        for seite, s in (("L", 1), ("R", -1)):
            if isinstance(punkte, dict):   # je Seite eigene Weltpunkte (Flügler)
                pk = punkte[seite]
            else:
                pk = [(v[0] * s, v[1], v[2]) for v in punkte]
            oben = knochen(f"{glied}_{seite}_upper", p(pk[0]), p(pk[1]), body)
            knochen(f"{glied}_{seite}_lower", p(pk[1]), p(pk[2]), oben, True)
    if "tail" in tpl:
        knochen("tail", p(tpl["tail"][0]), p(tpl["tail"][1]), body)
    if "arms" in tpl:
        schulter, hand, spitze = tpl["arms"]
        for seite, s in (("L", 1), ("R", -1)):
            m = lambda v: (v[0] * s, v[1], v[2])
            a = knochen(f"arm_{seite}_upper", p(m(schulter)), p(m(hand)), body)
            knochen(f"arm_{seite}_sickle", p(m(hand)), p(m(spitze)), a, True)
    bpy.ops.object.mode_set(mode="OBJECT")
    log(f"Vorlage-Skelett angelegt: {len(arm_data.bones)} Knochen")

def abstands_gewichtung(obj, arm):
    """Jeder Punkt gehört zu den nächstgelegenen Knochen (Abstand zur Knochenstrecke), weich überblendet.
    Robust für jedes Mesh, egal wie sauber es ist."""
    mw = arm.matrix_world
    segs = [(b.name, mw @ b.head_local, mw @ b.tail_local) for b in arm.data.bones if b.name != "root"]
    obj.vertex_groups.clear()
    gruppen = {n: obj.vertex_groups.new(name=n) for n, _, _ in segs}
    obj.vertex_groups.new(name="root")

    def abstand(p, a, b):
        ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
        return (p - (a + ab * t)).length

    owm = obj.matrix_world
    for v in obj.data.vertices:
        p = owm @ v.co
        d = sorted((abstand(p, a, b), n) for n, a, b in segs)
        nah = [(dist, n) for dist, n in d[:3] if dist <= d[0][0] * 1.6 + 1e-4]
        ws = [1.0 / (dist * dist + 1e-6) for dist, _ in nah]; s = sum(ws)
        for (dist, n), w in zip(nah, ws):
            gruppen[n].add([v.index], w / s, "REPLACE")
    log("Abstands-Gewichtung fertig:", len(obj.data.vertices), "Punkte auf", len(segs), "Knochen verteilt.")

def beine_begrenzen(obj, arm, radius):
    """Beinknochen dürfen nur Punkte bewegen, die wirklich am Bein liegen (näher als der Bein-Radius).
    Alles weiter weg gehört zum Körper. Sonst hängt ein großer Hinterleib an den Hinterbeinen und
    flattert bei jedem Schritt mit (Glutkönigin, 10. Oktober 2026)."""
    mw, owm = arm.matrix_world, obj.matrix_world
    segs = {b.name: (mw @ b.head_local, mw @ b.tail_local) for b in arm.data.bones if b.name.startswith("leg_")}
    namen = {g.index: g.name for g in obj.vertex_groups}
    body = obj.vertex_groups.get("body") or obj.vertex_groups.new(name="body")
    geaendert = 0
    for v in obj.data.vertices:
        p = owm @ v.co
        frei = 0.0
        for g in list(v.groups):
            n = namen[g.group]
            if n not in segs or g.weight <= 0.0:
                continue
            a, b = segs[n]
            ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
            dist = (p - (a + ab * t)).length
            # Die Hüfte (coxa) liegt im Körper: dort enger, damit die Körperschale nicht mitdreht
            r = radius * (.6 if n.endswith("_coxa") else 1.0)
            halten = max(0.0, min(1.0, (1.5 * r - dist) / (.5 * r)))
            if halten < 1.0:
                frei += g.weight * (1.0 - halten)
                obj.vertex_groups[g.group].add([v.index], g.weight * halten, "REPLACE")
        if frei > 0.0:
            body.add([v.index], frei, "ADD"); geaendert += 1
    log(f"Beine begrenzt (Radius {radius:.2f} m): {geaendert} Punkte vom Bein an den Körper gegeben.")

def beine_nach_bereich(obj, arm, bereich):
    """Gewichtung nach dem Beinbereich statt nach dem bloßen Abstand (Distelspinne, 28. Oktober 2026: beim Laufen zog
    jedes Bein Schuppen des Rumpfs mit, die Kreatur verzerrte sich). bereich = [mitte, unter_koerper, koerper_radius,
    knie]: Anteile der halben Breite bzw. der Höhe wie in vael_beine_spiegeln.py. Ein Punkt gehört zu den Beinen, wenn
    |x| > mitte und z < knie und (z < unter_koerper oder Abstand zur Hochachse > koerper_radius). Beinpunkte gehören nur
    den Knochen eines Beins ihrer Seite, alle anderen nur Körper und Kopf."""
    mitte, unter, radius, knie = bereich[:4]
    # Optional 5.: so nah (Anteil der halben Breite) muss ein Punkt an einem Beinknochen liegen, um zum Bein zu gehören.
    # Die Krallendornen der Distelspinne stehen so weit und so hoch ab wie die Knie, gehören aber zum Rumpf.
    bein_dicke = bereich[4] if len(bereich) > 4 else None
    lo, hi = bbox_welt(obj)
    hw, H = (hi.x - lo.x) / 2, hi.z - lo.z
    cx, cy = (lo.x + hi.x) / 2, (lo.y + hi.y) / 2
    mw, owm = arm.matrix_world, obj.matrix_world
    segs = {b.name: (mw @ b.head_local, mw @ b.tail_local) for b in arm.data.bones if b.name != "root"}
    rumpf = {n: s for n, s in segs.items() if not n.startswith("leg_")}

    def abstand(p, a, b):
        ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
        return (p - (a + ab * t)).length

    # Pinke/rote Stellen der Textur (die Dornspitzen) gehören nie zum Bein: die Beine sind grüne Stängel
    rot = set()
    bild = next((n.image for s in obj.material_slots if s.material and s.material.node_tree
                 for n in s.material.node_tree.nodes if n.type == "TEX_IMAGE" and n.image and "basecolor" in n.image.name.lower()), None)
    uv = obj.data.uv_layers.active
    if bild is not None and uv is not None:
        import numpy as np
        bw, bh = bild.size
        pixel = np.empty(bw * bh * 4, dtype=np.float32)
        bild.pixels.foreach_get(pixel)
        pixel = pixel.reshape(bh, bw, 4)
        for schleife in obj.data.loops:
            u, w = uv.data[schleife.index].uv
            r, g, b = pixel[min(max(int(w * bh), 0), bh - 1), min(max(int(u * bw), 0), bw - 1), :3]
            if r > g + .12 and r > b:
                rot.add(schleife.vertex_index)

    obj.vertex_groups.clear()
    gruppen = {n: obj.vertex_groups.new(name=n) for n in segs}
    obj.vertex_groups.new(name="root")
    beinpunkte = 0
    for v in obj.data.vertices:
        p = owm @ v.co
        x, z = p.x - cx, p.z - lo.z
        if bein_dicke is not None:
            # Die Beinknochen liegen auf der Mittellinie der Beine (passe_spinne_an): was nah an Oberschenkel,
            # Unterschenkel oder Fuß liegt, ist Bein, auch der Oberschenkel zwischen Rumpf und Knie
            seite = "L" if x > 0 else "R"
            # ... aber nichts, was im Rumpf selbst liegt (über seiner Unterkante, innerhalb von 80 % seines Radius):
            # dort liegen die Flanken mit ihren Dornen dicht an den Oberschenkeln der Hinterbeine
            im_rumpf = z > unter * H and math.hypot(x, p.y - cy) < .8 * radius * hw
            am_bein = abs(x) > mitte * hw and z < knie * H and not im_rumpf and v.index not in rot and min(
                abstand(p, a, b) for n, (a, b) in segs.items() if n.startswith(f"leg_{seite}") and not n.endswith("_coxa")) < bein_dicke * hw
        else:
            am_bein = abs(x) > mitte * hw and z < knie * H and (z < unter * H or math.hypot(x, p.y - cy) > radius * hw)
        if am_bein:
            seite = "L" if x > 0 else "R"   # Blick nach -Y: links ist +X
            kandidaten = {n: s for n, s in segs.items() if n.startswith(f"leg_{seite}")}
            beinpunkte += 1
        else:
            kandidaten = rumpf
        d = sorted((abstand(p, a, b), n) for n, (a, b) in kandidaten.items())
        if am_bein:
            # Nur Knochen desselben Beins dürfen mischen (weiche Gelenke, aber kein Nachbarbein)
            bein = d[0][1].rsplit("_", 1)[0]
            d = [e for e in d if e[1].startswith(bein)]
        nah = [(dist, n) for dist, n in d[:2] if dist <= d[0][0] * 1.4 + 1e-4]
        ws = [1.0 / (dist * dist + 1e-6) for dist, _ in nah]; s = sum(ws)
        for (dist, n), w in zip(nah, ws):
            gruppen[n].add([v.index], w / s, "REPLACE")
    log(f"Gewichtung nach Beinbereich: {beinpunkte} Bein-Punkte, {len(obj.data.vertices) - beinpunkte} am Körper.")

def beine_starr(obj, nummern):
    """Beinpaare, die im Modell mit dem Körper verschmolzen sind, bewegen sich nicht mehr mit ihren Knochen:
    ihr ganzes Gewicht geht an den Körper. Sonst zieht jeder Schritt die Haut des Körpers mit, an der das Bein klebt
    (Hinterbeine der Glutkönigin am Hinterleib, 11. Oktober 2026)."""
    body = obj.vertex_groups.get("body") or obj.vertex_groups.new(name="body")
    starr = {g.index for g in obj.vertex_groups if any(g.name.startswith(f"leg_{s}{nr}_") for s in "LR" for nr in nummern)}
    geaendert = 0
    for v in obj.data.vertices:
        frei = sum(g.weight for g in v.groups if g.group in starr)
        if frei > 0.0:
            for g in [g for g in v.groups if g.group in starr]:
                obj.vertex_groups[g.group].remove([v.index])
            body.add([v.index], frei, "ADD"); geaendert += 1
    log(f"Beinpaare {', '.join(nummern)} starr: {geaendert} Punkte an den Körper gegeben.")

# ---------------------------------------------------------------- Schritt 2
def binden(ordner):
    sb = lade_steckbrief(ordner)
    name = sb["name_datei"]
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
    obj = bpy.data.objects[f"SK_{name}"]
    arm = armaturen()[0]
    if sb.get("familie") == "Fee" and not any(m.type == "ARMATURE" for m in obj.modifiers):
        # Wärme-Gewichtung dauert an 100k-Feen ewig und verschmiert Flügel mit Armen: eigene Gewichtung
        aktiv(arm, (obj,))
        bpy.ops.object.parent_set(type="ARMATURE_NAME")
        fee_gewichtung(obj, arm)
    if not any(m.type == "ARMATURE" for m in obj.modifiers):
        aktiv(arm, (obj,))
        bpy.ops.object.parent_set(type="ARMATURE_AUTO")
        benutzt = {g.group for v in obj.data.vertices for g in v.groups if g.weight > 0.01}
        leer = [g.name for g in obj.vertex_groups if g.index not in benutzt and g.name != "root"]
        if len(leer) > len(obj.vertex_groups) * .3:
            # Blenders Wärme-Gewichtung scheitert oft an KI-Meshes (überlappende, offene Teile).
            log(f"Automatische Gewichtung unvollständig ({len(leer)} Knochen leer) – nehme Abstands-Gewichtung.")
            abstands_gewichtung(obj, arm)
        else:
            log("automatisch gewichtet.", f"Knochen ohne Gewicht: {leer}" if leer else "Alle Knochen haben Gewicht.")
    # Steckbrief "bein_bereich" (Spinne): Beine und Rumpf sauber getrennt gewichten, ersetzt bein_radius
    if sb.get("bein_bereich"):
        beine_nach_bereich(obj, arm, sb["bein_bereich"])
    # Nur auf Wunsch (Steckbrief "bein_radius", Anteil der Körperlänge): abgenommene Kreaturen bleiben, wie sie sind
    elif sb.get("bein_radius"):
        lo, hi = bbox_welt(obj)
        beine_begrenzen(obj, arm, sb["bein_radius"] * (hi.y - lo.y))
    # Ebenfalls nur auf Wunsch (Steckbrief "beine_starr", z. B. ["3"]): mit dem Körper verschmolzene Beinpaare
    if sb.get("beine_starr"):
        beine_starr(obj, [str(nr) for nr in sb["beine_starr"]])
    bpy.ops.wm.save_mainfile()

    texturen_schreiben(ordner)

    os.makedirs(os.path.join(ordner, "04_export"), exist_ok=True)
    ziel = os.path.join(ordner, "04_export", f"SK_{name}.fbx")
    aktiv(arm, (obj,))
    bpy.ops.export_scene.fbx(
        filepath=ziel, use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        add_leaf_bones=False, bake_anim=False, path_mode="COPY", embed_textures=True,
        mesh_smooth_type="FACE",
    )
    log("exportiert:", ziel)

def texturen_schreiben(ordner):
    # Aus einem GLB kommen die Texturen nur gepackt, ohne Datei: der FBX-Export nimmt sie dann nicht mit
    # (Distelspinne: einfarbig in Unreal). Also vorher als PNG neben die .blend schreiben.
    texturen = os.path.join(ordner, "03_blender", "texturen")
    for im in list(bpy.data.images):
        if im.packed_file is not None and not im.filepath:
            os.makedirs(texturen, exist_ok=True)
            stamm = re.sub(r"\.(jpe?g|png)$", "", im.name, flags=re.I)
            if stamm.lower().endswith("_rm"):
                rm_teilen(im, texturen, stamm[:-3])
                continue
            im.filepath_raw = os.path.join(texturen, f"{stamm}.png")
            im.file_format = "PNG"
            im.save()
            log("Textur geschrieben:", im.filepath_raw)

def rm_teilen(im, texturen, stamm):
    # Tripo packt Roughness (grün) und Metallic (blau) in eine Textur, der Master liest einzelne Karten
    b, h = im.size
    px = np.empty(b * h * 4, dtype=np.float32)
    im.pixels.foreach_get(px)
    for art, kanal in (("roughness", 1), ("metallic", 2)):
        neu = px.copy()
        for i in range(3):
            neu[i::4] = px[kanal::4]
        karte = bpy.data.images.new(f"{stamm}_{art}", b, h)
        karte.pixels.foreach_set(neu)
        karte.filepath_raw = os.path.join(texturen, f"{stamm}_{art}.png")
        karte.file_format = "PNG"
        karte.save()
        log("Textur geschrieben:", karte.filepath_raw)

def fransen(obj, cfg):
    """Haarstreifen: cfg = {anzahl, laenge_cm [min, max], breite_cm, ab_hoehe (Anteil), hell_min, blau_max, seed}"""
    import random
    rnd = random.Random(cfg.get("seed", 7))
    me = obj.data
    bilder = [i for i in bpy.data.images if i.size[0] > 0 and "basecolor" in i.name.lower()] or [i for i in bpy.data.images if i.size[0] > 0]
    if not bilder or not me.uv_layers:
        log("Fransen: keine Textur oder UVs, übersprungen")
        return
    bild = bilder[0]
    w, h = bild.size
    px = np.empty(w * h * 4, dtype=np.float32)
    bild.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    uv = np.empty(len(me.loops) * 2, dtype=np.float32)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    vi = np.empty(len(me.loops), dtype=np.int64)
    me.loops.foreach_get("vertex_index", vi)
    vert_uv = np.zeros((len(me.vertices), 2), dtype=np.float32)
    vert_uv[vi] = uv
    xs = np.clip((vert_uv[:, 0] % 1) * (w - 1), 0, w - 1).astype(int)
    ys = np.clip((vert_uv[:, 1] % 1) * (h - 1), 0, h - 1).astype(int)
    farbe = px[ys, xs, :3]
    co = np.empty(len(me.vertices) * 3, dtype=np.float32)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    hoehe = co[:, 2].max()
    hell = farbe.mean(1)
    wahl = np.where((co[:, 2] > cfg.get("ab_hoehe", 0.3) * hoehe) & (hell > cfg.get("hell_min", 0.3))
                    & ((farbe[:, 2] - farbe[:, 0]) < cfg.get("blau_max", 0.12)))[0]
    if len(wahl) == 0:
        log("Fransen: keine passenden Stellen")
        return
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    alte = list(bm.verts)
    uvl = bm.loops.layers.uv.active
    mitte = Vector((0.0, 0.0, hoehe * 0.4))
    breite = cfg.get("breite_cm", 0.5) / 100.0
    lmin, lmax = cfg.get("laenge_cm", [3, 8])
    anzahl = 0
    for _ in range(cfg.get("anzahl", 1500)):
        i = int(wahl[rnd.randrange(len(wahl))])
        v = alte[i]
        fuss = v.co.copy()
        raus = (fuss - mitte)
        raus.z = 0
        richtung = (v.normal * 0.5 + raus.normalized() * 0.3 + Vector((0, 0, 0.8))
                    + Vector((rnd.uniform(-.3, .3), rnd.uniform(-.3, .3), rnd.uniform(-.1, .2)))).normalized()
        laenge = rnd.uniform(lmin, lmax) / 100.0
        quer = richtung.cross(Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))).normalized())
        if quer.length < 1e-4:
            continue
        quer = quer.normalized() * breite * 0.5
        spitze = fuss + richtung * laenge + Vector((rnd.uniform(-.2, .2), rnd.uniform(-.2, .2), 0)) * laenge
        punkte = [bm.verts.new(p) for p in (fuss - quer, fuss + quer, spitze + quer * 0.3, spitze - quer * 0.3)]
        try:
            f = bm.faces.new(punkte)
        except ValueError:
            continue
        for loop in f.loops:
            loop[uvl].uv = tuple(vert_uv[i])
        anzahl += 1
    bm.to_mesh(me)
    bm.free()
    me.update()
    log(f"Fransen: {anzahl} Streifen auf {len(wahl)} möglichen Stellen")


def teile_zuordnen(obj, ordner, name, cfg):
    """Splits a fused Tripo plant into parts with their own material slots M_<Name>_<Teil>, so that Unreal can give
    each its own material (Tränenkelch 2026-12-07: see-through petals and veils, glowing heart, glass stem; one opaque
    Tripo material makes everything milky).
    cfg = {"regeln": file in 03_blender defining klasse(c) -> part name, with c measured from the model's lowest
           corner in metres (after scaling),
           "duenn": {part: [x, y]}  thick Tripo slabs become one sheet: faces facing toward the vertical axis
           through (x, y) are removed (the material draws the sheet two-sided)}"""
    ns = {}
    with open(os.path.join(ordner, "03_blender", cfg["regeln"]), encoding="utf-8") as f:
        exec(f.read(), ns)
    klasse = ns["klasse"]
    me = obj.data
    # from the points: bound_box is stale right after obj.data.transform
    lo = Vector((min(v.co.x for v in me.vertices), min(v.co.y for v in me.vertices), min(v.co.z for v in me.vertices)))
    vorlage = obj.material_slots[0].material if obj.material_slots else None
    namen, zahl, wahl = [], {}, []
    for p in me.polygons:
        k = klasse(p.center - lo)
        if k not in namen:
            namen.append(k)
        wahl.append(namen.index(k))
        zahl[k] = zahl.get(k, 0) + 1
    me.materials.clear()     # (this also puts every face back on slot 0, so the indices are set afterwards)
    for k in namen:
        m = vorlage.copy() if vorlage else bpy.data.materials.new("x")
        m.name = f"M_{name}_{k}"
        me.materials.append(m)
    me.polygons.foreach_set("material_index", wahl)
    me.update()
    log("Teile:", zahl)

    duenn = cfg.get("duenn", {})
    if duenn:
        bm = bmesh.new()
        bm.from_mesh(me)
        bm.normal_update()
        weg = []
        for f in bm.faces:
            k = namen[f.material_index]
            if k in duenn:
                c = f.calc_center_median() - lo
                ax, ay = duenn[k]
                raus = Vector((c.x - ax, c.y - ay, 0.0))
                if raus.length > 1e-4 and f.normal.dot(raus) < 0:
                    weg.append(f)
        bmesh.ops.delete(bm, geom=weg, context="FACES")
        bm.to_mesh(me)
        bm.free()
        me.update()
        log(f"duenn: {len(weg)} innere Flaechen entfernt ({', '.join(duenn)})")


def requisite(ordner):
    """Pflanzen, Pilze, Gesteine und andere Requisiten: ohne Skelett, in einem Schritt.
    Liest requisite.json (name, hoehe_cm), vereint die Teile, skaliert auf die Höhe, Ursprung unten mittig,
    exportiert 04_export/SM_<Name>.fbx."""
    with open(os.path.join(ordner, "requisite.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name = sb["name"]
    leere_szene()
    importiere(finde_tripo_datei(ordner))
    for a in armaturen():
        bpy.data.objects.remove(a, do_unlink=True)
    for o in [o for o in bpy.data.objects if o.type != "MESH"]:
        bpy.data.objects.remove(o, do_unlink=True)

    ms = meshes()
    aktiv(ms[0], ms[1:])
    if len(ms) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = f"SM_{name}"
    obj.rotation_euler.z += math.radians(sb.get("drehung_z_grad", 0))
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

    # Maßstab: Höhe vom Boden bis zur höchsten Stelle = hoehe_cm
    lo, hi = bbox_welt(obj)
    obj.scale = ((sb["hoehe_cm"] / 100.0) / (hi.z - lo.z),) * 3
    bpy.ops.object.transform_apply(scale=True)
    lo, hi = bbox_welt(obj)
    obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))))
    obj.location = (0, 0, 0)

    if sb.get("teile"):
        teile_zuordnen(obj, ordner, name, sb["teile"])

    ziel = sb.get("budget_dreiecke", 15000)
    n = dreiecke(obj)
    if n > ziel:
        mod = obj.modifiers.new("Budget", "DECIMATE")
        mod.ratio = ziel / n
        bpy.ops.object.modifier_apply(modifier=mod.name)
    log(f"{name}: {dreiecke(obj)} Dreiecke, {sb['hoehe_cm']} cm hoch")
    if not sb.get("teile"):
        for i, slot in enumerate(obj.material_slots):
            if slot.material:
                slot.material.name = f"M_{name}" if i == 0 else f"M_{name}_{i}"

    texturen_schreiben(ordner)

    os.makedirs(os.path.join(ordner, "04_export"), exist_ok=True)

    def exportieren(dateiname):
        ziel_fbx = os.path.join(ordner, "04_export", dateiname)
        aktiv(obj)
        bpy.ops.export_scene.fbx(
            filepath=ziel_fbx, use_selection=True, object_types={"MESH"},
            apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
            bake_anim=False, path_mode="COPY", embed_textures=True, mesh_smooth_type="FACE",
        )
        log("exportiert:", ziel_fbx)

    # Feine Fasern, die Tripo zu Klumpen verschmilzt (Blitzbart-Flechte): "fransen" setzt dünne Streifen auf helle,
    # nicht blaue Stellen oberhalb einer Höhe, nach außen und oben gerichtet, in der Farbe der Textur an ihrem Fuß
    # Tripo-Pflanzen mit Felssockel (Sturmzinnen, Boris 2026-12-01: Pflanzen ohne Fels, damit sie überall stehen können):
    # "fels_schnitt_cm" schneidet alles unterhalb dieser Höhe ab. Die ganze Fassung bleibt als SM_<Name>_Fels für Klippen.
    schnitt = sb.get("fels_schnitt_cm")
    if schnitt:
        ganz = obj
        if sb.get("fransen"):
            # the fringes go on a copy for the rock version; the cut below would take tiny pieces like them away
            obj = ganz.copy()
            obj.data = ganz.data.copy()
            bpy.context.collection.objects.link(obj)
            fransen(obj, sb["fransen"])
        exportieren(f"SM_{name}_Fels.fbx")
        if obj is not ganz:
            bpy.data.objects.remove(obj, do_unlink=True)
            obj = ganz
        obj.name = obj.data.name = f"SM_{name}"
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        z = schnitt / 100.0
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, z), plane_no=(0, 0, 1),
                               clear_inner=True)
        # lose Splitter, die nach dem Schnitt übrig sind (Flechtenreste am Fels), fallen weg: nur Teile mit Anschluss an
        # die größte zusammenhängende Gruppe bleiben, solange sie unter 2 % der Punkte haben
        # Tripo-Meshes sind an UV-Nähten aufgetrennt: Punkte an derselben Stelle zählen für die Gruppen als verbunden
        bm.verts.ensure_lookup_table()
        gleiche = {}
        for v in bm.verts:
            gleiche.setdefault(tuple(round(c, 4) for c in v.co), []).append(v)
        gruppe = {}
        teile = []
        for v in bm.verts:
            if v in gruppe:
                continue
            stapel, teil = [v], []
            gruppe[v] = len(teile)
            while stapel:
                a = stapel.pop()
                teil.append(a)
                nachbarn = [e.other_vert(a) for e in a.link_edges] + gleiche[tuple(round(c, 4) for c in a.co)]
                for b in nachbarn:
                    if b not in gruppe:
                        gruppe[b] = len(teile)
                        stapel.append(b)
            teile.append(teil)
        winzig = [v for t in teile if len(t) < 30 for v in t]
        bmesh.ops.delete(bm, geom=winzig, context="VERTS")
        bm.to_mesh(obj.data)
        bm.free()
        obj.data.transform(Matrix.Translation((0, 0, -z)))
        obj.data.update()
        bpy.context.view_layer.update()
        lo, hi = bbox_welt(obj)
        obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))))
        log(f"{name}: Fels unter {schnitt} cm abgeschnitten, {len(teile)} Teile, {len(winzig)} Splitterpunkte entfernt, "
            f"jetzt {round((hi.z - lo.z) * 100)} cm hoch, {dreiecke(obj)} Dreiecke")
    if sb.get("fransen"):
        fransen(obj, sb["fransen"])
    # "einsinken_cm": the model sits this deep in the ground (Fleischkelch, Boris 2026-12-07: root fingers half in the
    # earth); the origin stays at ground level, so placing it on the terrain sinks it by itself
    tiefe = sb.get("einsinken_cm")
    if tiefe:
        obj.data.transform(Matrix.Translation((0, 0, -tiefe / 100.0)))
        obj.data.update()
        log(f"{name}: {tiefe} cm in den Boden gesetzt")
    exportieren(f"SM_{name}.fbx")

# ---------------------------------------------------------------- Einstieg
if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if len(args) != 2 or args[0] not in ("vorbereiten", "binden", "requisite"):
        print(__doc__); sys.exit(1)
    {"vorbereiten": vorbereiten, "binden": binden, "requisite": requisite}[args[0]](args[1])
