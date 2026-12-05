"""
Akademie am Auge, außen (Nachtziel C2, 04.12.2026): der Seherturm aus dem Gotik-Baukasten statt des Platzhalters.

  Turm      16 x 16 m Kern auf der Pupillenkuppe, Front zum Lager "Akademie am Auge": Tor, Fensterrose, 48 m Mauerwerk,
            Ecktürmchen und großer blauer Helm mit Goldspitze (später die Tripo-Krone)
  Flügel    links heil (Fenster warm, blaues Schieferdach), rechts eingestürzt (Bruchwände, offenes Dach, Trümmer)
  Kreuzgang hinter dem Turm, zum Teil eingestürzt
  Vorhof    Platten, Brüstungen, Statuenbrunnen und Eisentor (Tripo, C3) mit Laternen über der Treppe
  Damm      Treppen hinunter zum Turmweg, Laternen mit warmem Licht bis zum Lager, Brüstung über dem Graben
  Kraterrand Ruinen der alten Akademie (statt der Platzhaltertürme)
Eigener Tag "VaelAkademie": BuildSturmzinnen räumt das nicht weg und umgekehrt. Danach BuildSeherturm (Eingang am Tor).

  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/BuildAkademieAussen.py
"""
import array
import json
import math
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
TAG = "VaelAkademie"
FOLDER = "Sturmzinnen/Akademie"
PARTS = "/Game/Vael/Welt/Akademie/Teile/"
MATS = "/Game/Vael/Welt/Akademie/Materialien/"
M = 100.0

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
rng = random.Random(77)
counts = {}

D = json.load(open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8"))
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
heights = array.array("H")
heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())

TURM = D["orte"]["Seherturm"]
LAGER = D["lager"]["Akademie am Auge"]
EYE = D["auge"]
CX, CY, CZ = TURM["x"], TURM["y"], TURM["z"]
A = math.atan2(LAGER["y"] - CY, LAGER["x"] - CX)          # Front des Turms zeigt zum Lager
U = (math.cos(A), math.sin(A))                             # vorwärts
V = (-math.sin(A), math.cos(A))                            # links
HALF = 8.0                                                 # halbe Kernbreite


def log(text):
    unreal.log_warning("[AkademieAussen] " + text)


def ground_at(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def world(f, s):
    """Turmrahmen (vor, links) in Metern nach Welt x/y"""
    return CX + U[0] * f + V[0] * s, CY + U[1] * f + V[1] * s


def yaw_out(direction_deg):
    """Baukastenteile zeigen nach -Y; so gedreht zeigen sie in die Weltrichtung direction_deg"""
    return direction_deg + 90.0


FRONT = math.degrees(A)
BACK, LEFT, RIGHT = FRONT + 180.0, FRONT + 90.0, FRONT - 90.0

_meshes = {}
_unit = None


def mesh(name):
    if name not in _meshes:
        _meshes[name] = unreal.load_asset(PARTS + "SM_GA_" + name)
        if _meshes[name] is None:
            log("fehlt: SM_GA_" + name)
    return _meshes[name]


def unit():
    """Maßstab der Teile: die Wand ist 4 m breit"""
    global _unit
    if _unit is None:
        box = mesh("Wand").get_bounding_box()
        _unit = (box.max.x - box.min.x) / 4.0
        log("Teile: 1 m = {:.1f} Einheiten".format(_unit))
    return _unit


def spawn(cls, x, y, z, folder, label, yaw=0.0):
    actor = editor.spawn_actor_from_class(cls, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0.0, 0.0, yaw))
    actor.set_folder_path(FOLDER + "/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    counts[folder.split("/")[0]] = counts.get(folder.split("/")[0], 0) + 1
    return actor


def part(name, x, y, z, yaw, folder, scale=(1.0, 1.0, 1.0), pitch=0.0, roll=0.0, collision=True, label=None):
    actor = spawn(unreal.StaticMeshActor, x, y, z, folder, label or name)
    actor.set_actor_rotation(unreal.Rotator(roll, pitch, yaw), False)
    c = actor.static_mesh_component
    c.set_static_mesh(mesh(name))
    k = M / unit()
    actor.set_actor_scale3d(unreal.Vector(scale[0] * k, scale[1] * k, scale[2] * k))
    if not collision:
        c.set_collision_profile_name("NoCollision")
    return actor


def local(name, f, s, z, direction, folder, **kw):
    x, y = world(f, s)
    return part(name, x, y, CZ + z, yaw_out(direction), folder, **kw)


CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
PLANE = unreal.load_asset("/Engine/BasicShapes/Plane.Plane")


def block(f, s, z, size, yaw, material, folder, label, shape=None, collision=True):
    """Grundform im Turmrahmen; size in Metern, z = Unterkante über der Kuppe"""
    x, y = world(f, s)
    actor = spawn(unreal.StaticMeshActor, x, y, CZ + z + size[2] * 0.5, folder, label, yaw)
    actor.static_mesh_component.set_static_mesh(shape or CUBE)
    actor.static_mesh_component.set_material(0, unreal.load_asset(MATS + material))
    actor.set_actor_scale3d(unreal.Vector(*size))
    if not collision:
        actor.static_mesh_component.set_collision_profile_name("NoCollision")
    return actor


def light(x, y, z, folder, label, colour, intensity, radius, shadows=False):
    actor = spawn(unreal.PointLight, x, y, z, folder, label)
    c = actor.light_component
    c.set_editor_property("intensity", intensity)
    c.set_light_color(unreal.LinearColor(colour[0], colour[1], colour[2], 1.0))
    c.set_editor_property("attenuation_radius", radius * M)
    c.set_editor_property("cast_shadows", shadows)
    return actor


WARM = (1.0, 0.62, 0.32)


def lantern(x, y, z, yaw, folder, label="Laterne", glow=380.0):
    glow *= 0.35
    """Laterne auf dem Boden bei x/y/z, Arm zeigt in Richtung yaw (Grad, Welt)"""
    part("Laterne", x, y, z, yaw, folder, label=label)
    arm = math.radians(yaw)
    light(x + math.cos(arm) * 0.5, y + math.sin(arm) * 0.5, z + 2.5, folder, label + " Licht", WARM, glow, 11.0)


def blitzziel(f, s, z, label):
    x, y = world(f, s)
    point = spawn(unreal.TargetPoint, x, y, CZ + z, "Blitzziele", label)
    point.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelBlitzziel")])


# ---------------------------------------------------------------- Turm

def face_walls(direction, offset_f, offset_s, rows, folder, skip=()):
    """Eine Turmseite: rows = [(z, Teilname je Segment oder ein Name)], Segmente bei -6, -2, 2, 6 entlang der Seite"""
    d = math.radians(direction - FRONT)
    nf, ns = math.cos(d), math.sin(d)                   # Außenrichtung im Turmrahmen
    tf, ts = -ns, nf                                    # entlang der Seite
    depth = HALF - 0.45
    for z, names in rows:
        for i, along in enumerate((-6.0, -2.0, 2.0, 6.0)):
            if (z, i) in skip:
                continue
            name = names[i] if isinstance(names, (list, tuple)) else names
            if name is None:
                continue
            f = offset_f + nf * depth + tf * along
            s = offset_s + ns * depth + ts * along
            if name == "Wand12":                                # glatte Wand im 12-m-Geschoss
                local("Wand", f, s, z, direction, folder, scale=(1.0, 1.0, 1.5))
            else:
                local(name, f, s, z, direction, folder)


def tower():
    folder = "Seherturm"
    # Sockel: etwas breiter, dunkler Stein, damit der Turm nicht auf der Kuppe schwebt
    block(0, 0, -1.5, (17.6, 17.6, 2.0), FRONT, "MI_GA_Stein", folder, "Turmsockel")
    # 04.12. abends: keine gleichmäßigen Viererreihen hoher Fenster mehr (wirkte wie ein Kirchturm), sondern unregelmäßig
    # verteilte Fenster wie an einem Burgturm, je Seite anders
    rnd = random.Random(41)
    def reihe(hoch):
        while True:
            r = [rnd.choice(("Wand_Fenster_Hoch", "Wand12", "Wand12") if hoch else ("Wand_Fenster", "Wand", "Wand")) for _ in range(4)]
            if 1 <= sum(n.startswith("Wand_Fenster") for n in r) <= 2:
                return r
    for direction in (FRONT, BACK, LEFT, RIGHT):
        rows = [(0.0, reihe(True)), (12.0, reihe(True)), (24.0, reihe(False)), (32.0, reihe(False)), (40.0, reihe(False))]
        skip = ()
        if direction == FRONT:
            skip = ((0.0, 1), (0.0, 2))
        face_walls(direction, 0, 0, rows, folder, skip)
    # Front: Portal (auf 8 m Breite und 12 m Höhe gestreckt). 04.12. abends: keine Fensterrose und keine Strebepfeiler mehr
    # ("keine Kirche"), der Turm ist jetzt der Bergfried der Akademie mit Wehrgang und Pechnasen
    local("Tor", HALF - 0.2, 0, 0, FRONT, folder, scale=(8.0 / 7.0, 1.0, 1.25), label="Turmtor")
    # Wehrgang mit Pechnasen und Zinnen oben
    for direction in (FRONT, BACK, LEFT, RIGHT):
        face_walls(direction, 0, 0, [(48.0, "Maschikuli")], folder + "/Krone")
    block(0, 0, 47.6, (15.2, 15.2, 0.5), FRONT, "MI_GA_Platten", folder + "/Krone", "Turmdach (Plattform)")
    # Ecktürmchen und Helm
    for sf, ss in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        local("Ecktuermchen", sf * (HALF - 1.2), ss * (HALF - 1.2), 48.0, FRONT, folder + "/Krone", label="Ecktürmchen")
        blitzziel(sf * (HALF - 1.2), ss * (HALF - 1.2), 67.4, "Blitzziel Ecktürmchen")
    # C3: die Tripo-Krone (Sternwarten-Kuppel, 16 x 16 m Fuß, 22 m hoch) statt des Kit-Helms
    local("Prunk_Kuppel", 0, 0, 48.0, FRONT, folder + "/Krone", label="Turmkrone (Tripo)")
    blitzziel(0, 0, 48.0 + 22.0, "Blitzziel Turmspitze")
    # Banner der alten Akademie neben dem Tor
    for s in (-5.6, 5.6):
        local("Banner", HALF + 0.7, s, 6.0, FRONT, folder, collision=False, label="Akademiebanner")
    # Orden: dunkle Klammern am Mauerwerk (die Umbauten des Ordens)
    for direction, along, z in ((FRONT, -6.0, 26.0), (BACK, 2.0, 30.0), (LEFT, -2.0, 36.0)):
        d = math.radians(direction - FRONT)
        local("Orden_Klammer", math.cos(d) * (HALF + 0.1) - math.sin(d) * along, math.sin(d) * (HALF + 0.1) + math.cos(d) * along, z,
              direction, folder + "/Orden", collision=False, label="Ordensklammer")


# ---------------------------------------------------------------- Rundtürme (04.12. abends)
# "mehr wie eine Akademie mit mehreren Türmen" (Moodboard Akademie): verschieden hohe Rundtürme mit spitzen Schieferhelmen um
# den Bergfried, nicht symmetrisch. Geschosse 8 m, jedes verdreht, damit die Fenster nicht übereinander stehen.

TUERME = {}          # Name: (f, s, Oberkante über der Kuppe, Abstand Mitte bis Wand)
BRUCH = []           # Bruchstellen für den Schutt: (f, s, Gewicht, Reichweite m)


def rundturm(f, s, geschosse, folder, label, helm=True, stumpf=False, phase=0.0, z0=None, erker=(), kranz_bruch=False, helm_bruch=False):
    """Rundturm aus 8-m-Geschossen. z0 = Fuß über der Kuppe (None: auf der Kuppe, Sockel bis in den Hang); erker = Liste von
    (Richtung im Turmrahmen in Grad, Höhe unter der Oberkante) für Erkertürmchen, die aus dem Turm wachsen"""
    rnd = random.Random(int(f * 7 + s * 13))
    x, y = world(f, s)
    boden = ground_at(x, y)
    if z0 is None:
        z0 = 0.0
        if boden < CZ - 0.5:                                     # Sockel bis in den Hang
            block(f, s, boden - CZ - 1.5, (8.4, 8.4, CZ - boden + 1.6), FRONT, "MI_GA_Stein", folder, label + " Sockel", shape=CYLINDER)
    if stumpf:
        BRUCH.append((f, s, 3.0, 11.0))
        local("Rundturm_Stumpf", f, s, z0, FRONT + phase, folder, label=label + " (eingestürzt)")
        for _ in range(4):
            px, py = world(f + rnd.uniform(-7, 7), s + rnd.uniform(-7, 7))
            part(rnd.choice(("Truemmer_A", "Truemmer_B")), px, py, ground_at(px, py) - 0.2, rnd.uniform(0, 360), folder + "/Trümmer",
                 scale=(rnd.uniform(0.8, 1.4),) * 3)
        return z0
    for g in range(geschosse):
        local("Rundturm_Fuss" if g == 0 else "Rundturm", f, s, z0 + g * 8.0, FRONT + phase + g * rnd.uniform(70, 140), folder, label=label)
    top = z0 + geschosse * 8.0
    local("Rundturm_Kranz_Bruch" if kranz_bruch else "Rundturm_Kranz", f, s, top, FRONT + phase, folder, label=label + " Kranz")
    if helm:
        local("Kegelhelm_Bruch" if helm_bruch else "Kegelhelm", f, s, top + 0.9, FRONT + phase + 90.0, folder, label=label + " Helm")
        blitzziel(f, s, top + 0.9 + 16.0, "Blitzziel " + label)
    for richtung, unter in erker:
        d = math.radians(richtung)
        local("Erker", f + math.cos(d) * (3.2 - 0.25), s + math.sin(d) * (3.2 - 0.25), top - unter, FRONT + richtung, folder,
              label=label + " Erker")
    if kranz_bruch or helm_bruch:
        BRUCH.append((f, s, 1.4, 7.0))
    for _ in range(rnd.randint(1, 3)):                           # heruntergefallene Steine am Fuß
        a = rnd.uniform(0, 2 * math.pi)
        px, py = world(f + math.cos(a) * rnd.uniform(4.5, 6.5), s + math.sin(a) * rnd.uniform(4.5, 6.5))
        part(rnd.choice(("Truemmer_A", "Truemmer_B")), px, py, ground_at(px, py) - 0.3, rnd.uniform(0, 360), folder + "/Schutt",
             scale=(rnd.uniform(0.4, 0.8),) * 3)
    TUERME[label] = (f, s, top, 2.9)
    return top


def viereckturm(f, s, geschosse, folder, label, krone="helm", phase=0.0):
    """Eckiger Turm 8 x 8 m aus den Wandteilen, Fenster unregelmäßig, oben Wehrgang mit Pechnasen; Krone: Turmhelm oder vier
    Ecktürmchen"""
    rnd = random.Random(int(f * 11 - s * 5))
    x, y = world(f, s)
    boden = ground_at(x, y)
    if boden < CZ - 0.5:
        block(f, s, boden - CZ - 1.5, (8.6, 8.6, CZ - boden + 1.6), FRONT + phase, "MI_GA_Stein", folder, label + " Sockel")
    for k in range(4):
        direction = FRONT + phase + k * 90.0
        d = math.radians(direction - FRONT)
        nf, ns, tf, ts = math.cos(d), math.sin(d), -math.sin(d), math.cos(d)
        for along in (-2.0, 2.0):
            pf, ps = f + nf * 3.55 + tf * along, s + ns * 3.55 + ts * along
            for g in range(geschosse):
                local("Wand_Fenster" if rnd.random() < (0.3 if g == 0 else 0.45) else "Wand", pf, ps, g * 8.0, direction, folder, label=label)
            local("Maschikuli", pf, ps, geschosse * 8.0, direction, folder + "/Krone", label=label + " Wehrgang")
    top = geschosse * 8.0
    block(f, s, top - 0.4, (7.4, 7.4, 0.5), FRONT + phase, "MI_GA_Platten", folder + "/Krone", label + " Plattform")
    if krone == "helm":
        local("Turmhelm", f, s, top, FRONT + phase, folder + "/Krone", scale=(0.72, 0.72, 0.8), label=label + " Helm")
        blitzziel(f, s, top + 18.0, "Blitzziel " + label)
    else:
        for sf, ss in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
            d = math.radians(phase)
            cf, cs = sf * 3.5, ss * 3.5
            local("Ecktuermchen", f + cf * math.cos(d) - cs * math.sin(d), s + cf * math.sin(d) + cs * math.cos(d), top, FRONT + phase,
                  folder + "/Krone", scale=(0.62, 0.62, 0.7), label=label + " Ecktürmchen")
    TUERME[label] = (f, s, top, 3.6)
    return top


def tuerme():
    """die Türme um den Bergfried: Flügelturm, Sternturm hinter dem Flügel, zwei Türme am Kreuzgang, Turmstumpf am Bruch"""
    rundturm(6.6, 11.0, 3, "Rundtürme/Flügelturm", "Flügelturm")
    rundturm(-6.8, 24.5, 5, "Rundtürme/Sternturm", "Sternturm", phase=30.0, erker=((150.0, 9.0),))
    rundturm(-36.0, 14.0, 2, "Rundtürme/Kreuzgangturm", "Kreuzgangturm", phase=60.0)
    rundturm(-36.0, -14.0, 4, "Rundtürme/Archivturm", "Archivturm", phase=200.0, erker=((-60.0, 7.0), (200.0, 15.0)))
    rundturm(8.5, -21.0, 0, "Rundtürme/Bruchturm", "Bruchturm", stumpf=True, phase=20.0)


# ---------------------------------------------------------------- Die ganze Insel bis zum Graben (04.12. abends)
# Boris: "nutze die ganze kleine Insel bis zum Burggraben … eine Befestigung ans Wasser und eine Brücke … verzweige einzelne
# Türme oder verbinde Türme mit kleinen Brückchen". Die Kuppe ist bis 45 m flach, bei 55 m steht man am Wasser, der Graben
# reicht bis 112 m, dahinter der Kraterrand (34-46 m).

RING = 55.0                    # Ringmauer am Wasser
BRESCHEN = (100.0, 188.0, 257.0)   # eingestürzte Mauerstücke (Winkel im Turmrahmen)
TREPPEN = (57.0, 145.0, 222.0, 297.0)   # Aufgänge zum Wehrgang
MAUER_OBEN = 5.0               # Mauerkrone über der Kuppe
BRUECKE_WINKEL = -40.0         # Brücke zum Archivweg (Turmrahmen, Grad)
BRUECKE_DECK = 0.5


def im_rahmen(winkel, r, quer=0.0):
    a = math.radians(winkel)
    return r * math.cos(a) - quer * math.sin(a), r * math.sin(a) + quer * math.cos(a)


def fuss(f, s):
    """Fußhöhe über der Kuppe für Bauten am Wasser"""
    x, y = world(f, s)
    return ground_at(x, y) - CZ - 1.5


def ringmauer():
    folder = "Ringmauer"
    rnd = random.Random(55)
    n = 86
    schritt = 360.0 / n
    breite = 2 * RING * math.sin(math.radians(schritt / 2)) / 4.0
    gesetzt = 0
    for i in range(n):
        w = i * schritt
        rel = (w + 180.0) % 360.0 - 180.0
        if abs(rel) < 8.0 or abs(rel - BRUECKE_WINKEL) < 7.5:      # Tore
            continue
        f, s = im_rahmen(w, RING)
        f2, s2 = im_rahmen(w, RING + 1.0)
        z0 = min(fuss(f, s), fuss(f2, s2))
        hoehe = MAUER_OBEN - z0
        if hoehe < 2.0:
            continue
        sz = hoehe / 16.0
        # 04.12. abends ("abgebröckelte Teile"): drei Breschen, daneben abgestürzte Wehrgänge, sonst ab und zu ein Bruch
        bresche = min(abs((w - b + 180.0) % 360.0 - 180.0) for b in BRESCHEN)
        oben = "Wand_Bruch" if bresche < 2.5 else ("Wand_Fenster" if rnd.random() < 0.12 else "Wand")
        local("Wand", f, s, z0, FRONT + w, folder, scale=(breite, 1.0, sz), label="Ringmauer")
        local(oben, f, s, z0 + 8.0 * sz, FRONT + w, folder, scale=(breite, 1.0, sz), label="Ringmauer" if bresche >= 2.5 else "Bresche")
        if bresche >= 2.5:
            gebrochen = bresche < 7.0 or rnd.random() < 0.18
            if gebrochen:
                BRUCH.append((f, s, 0.8, 5.0))
            # 04.12. nachts nachgemessen: so gedreht stand die Zinnenbrüstung auf der Hofseite und versperrte die Treppen; um 180°
            # gedreht stehen Brüstung und Pechnasen zum Graben, der Gang auf der Mauerkrone ist von innen offen
            local("Maschikuli_Bruch" if gebrochen else "Maschikuli", f, s, MAUER_OBEN, FRONT + w + 180.0, folder + "/Wehrgang",
                  scale=(breite * (1 if rnd.random() < 0.5 else -1), 1.0, 1.0), label="Wehrgang")
        else:                                                    # Schutt der Bresche, innen und außen bis ins Wasser
            BRUCH.append((f, s, 3.0, 12.0))
            for r in (RING - 3.0, RING + 2.5, RING + 5.0):
                for _ in range(2):
                    bf, bs = im_rahmen(w + rnd.uniform(-2.5, 2.5), r)
                    bx, by = world(bf, bs)
                    part(rnd.choice(("Truemmer_A", "Truemmer_B")), bx, by, ground_at(bx, by) - 0.4, rnd.uniform(0, 360), folder + "/Schutt",
                         scale=(rnd.uniform(0.8, 1.5),) * 3)
        if rnd.random() < 0.3:                                   # einzelne Steine im Wasser vor der Mauer
            bf, bs = im_rahmen(w + rnd.uniform(-2, 2), RING + rnd.uniform(2.5, 7.0))
            bx, by = world(bf, bs)
            part(rnd.choice(("Truemmer_A", "Truemmer_B")), bx, by, ground_at(bx, by) - 0.3, rnd.uniform(0, 360), folder + "/Schutt",
                 scale=(rnd.uniform(0.4, 0.9),) * 3)
        if rnd.random() < 0.06:
            local("Orden_Klammer", *im_rahmen(w, RING + 0.5), z0 + 8.0 * sz + 2.0, FRONT + w, folder + "/Orden", collision=False,
                  label="Ordensklammer")
        gesetzt += 1
    # Mauertürme: (Winkel, Geschosse, Helm, Erker)
    for w, g, helm, erker in ((35, 4, True, True), (80, 3, False, False), (125, 5, True, True), (165, 3, True, False),
                              (205, 4, True, True), (240, 2, False, False), (275, 0, False, False)):
        f, s = im_rahmen(w, RING)
        label = "Mauerturm {}".format(w)
        rundturm(f, s, g, folder + "/Türme", label, helm=helm, stumpf=(g == 0), phase=w * 1.7, z0=fuss(f, s),
                 erker=((float(w) + 35.0, 7.0),) if erker else (), kranz_bruch=w in (80, 240, 205), helm_bruch=w in (165, 205))
    log("Ringmauer: {} Felder".format(gesetzt))


def drachenspeier():
    """Boris 05.12.2026: keine Gargoyles, sondern eigene Drachenspeier (Tripo, Ouroboros um die Konsole, Urdrachin). Die
    Konsole sitzt mit der Rückseite an der Wand, der Kopf schaut hinaus: an den vier Ecken des Bergfrieds unter dem Wehrgang,
    unter den Kränzen der Rundtürme und an der Ringmauer zum Graben hin (sie speien in das Auge)."""
    folder = "Drachenspeier"
    if mesh("Drachenspeier") is None:
        return
    rnd = random.Random(1205)
    n = 0
    for sf, ss in ((1, 1), (1, -1), (-1, 1), (-1, -1)):          # Bergfried: diagonal aus den Ecken
        d = math.atan2(ss, sf)
        r = HALF * math.sqrt(2.0) - 0.45
        local("Drachenspeier", math.cos(d) * r, math.sin(d) * r, 45.6, FRONT + math.degrees(d), folder + "/Bergfried",
              label="Drachenspeier Bergfried")
        n += 1
    for label, (f, s, top, wand) in TUERME.items():              # Rundtürme: ein bis zwei unter dem Kranz
        if wand > 3.0:
            continue
        a0 = rnd.uniform(0, 360)
        for k in range(rnd.choice((1, 2, 2))):
            a = math.radians(a0 + k * rnd.uniform(110, 200))
            local("Drachenspeier", f + math.cos(a) * 3.15, s + math.sin(a) * 3.15, top - 1.7, FRONT + math.degrees(a),
                  folder + "/Türme", label="Drachenspeier " + label)
            n += 1
    for i in range(43):                                          # Ringmauer: zum Graben, nicht an Toren, Breschen, Türmen
        w = i * 360.0 / 43 + 3.0
        rel = (w + 180.0) % 360.0 - 180.0
        if abs(rel) < 14.0 or abs(rel - BRUECKE_WINKEL) < 12.0 or rnd.random() < 0.45:
            continue
        if min(abs((w - b + 180.0) % 360.0 - 180.0) for b in BRESCHEN) < 9.0:
            continue
        f, s = im_rahmen(w, RING + 0.4)
        if any(math.hypot(f - tf, s - ts) < 6.0 for tf, ts, _, _ in TUERME.values()):
            continue
        local("Drachenspeier", f, s, MAUER_OBEN - 1.9, FRONT + w, folder + "/Ringmauer", scale=(0.8, 0.8, 0.8),
              label="Drachenspeier Ringmauer")
        n += 1
    log("Drachenspeier: {}".format(n))


def tore():
    """Haupttor über der Treppe und Brückentor zum Archivweg: je zwei Rundtürme, dazwischen ein hoher Spitzbogen mit Wehrgang"""
    folder = "Tore"
    for quer in (-8.5, 8.5):
        f, s = im_rahmen(0.0, RING, quer)
        rundturm(f, s, 3, folder + "/Haupttor", "Torturm {}".format("links" if quer > 0 else "rechts"), phase=quer * 9, z0=fuss(f, s),
                 erker=((quer * 10.6, 6.0),))
    f, s = im_rahmen(0.0, RING)
    local("Bogen", f, s, -8.5, FRONT, folder + "/Haupttor", scale=(2.0, 1.4, 1.83), label="Haupttor")
    local("Maschikuli", f, s, MAUER_OBEN, FRONT + 180.0, folder + "/Haupttor", scale=(2.4, 1.0, 1.0), label="Haupttor Wehrgang")
    for quer in (-5.6, 5.6):                                     # Banner der Akademie, eins zerrissen (zur Hälfte gestaucht)
        bf, bs = im_rahmen(0.0, RING + 1.0, quer)
        local("Banner", bf, bs, -1.0, FRONT, folder + "/Haupttor", collision=False, scale=(1.0, 1.0, 1.0 if quer > 0 else 0.6),
              label="Torbanner")
    for quer in (-6.5, 6.5):
        f, s = im_rahmen(BRUECKE_WINKEL, RING, quer)
        rundturm(f, s, 3, folder + "/Brückentor", "Brückentor {}".format("links" if quer > 0 else "rechts"), helm=quer > 0,
                 phase=quer * 13, z0=fuss(f, s), kranz_bruch=quer < 0)
    f, s = im_rahmen(BRUECKE_WINKEL, RING)
    local("Bogen", f, s, BRUECKE_DECK, FRONT + BRUECKE_WINKEL, folder + "/Brückentor", scale=(1.3, 1.4, 1.0), label="Brückentor")
    local("Maschikuli", f, s, BRUECKE_DECK + 7.4, FRONT + BRUECKE_WINKEL + 180.0, folder + "/Brückentor", scale=(1.6, 1.0, 1.0),
          label="Brückentor Wehrgang")


def wehrgangtreppen():
    """Aufgänge von der Kuppe auf den Wehrgang (Boris: "verschiedene Treppenaufgänge … dass man ebenenversetzt kämpfen kann"):
    drei Läufe hinaus zur Mauer, gemauerter Unterbau bis in den Hang, Brüstung an der offenen Seite"""
    folder = "Wehrgangtreppen"
    laeufe = 3
    steig = MAUER_OBEN / laeufe
    r0 = RING - 0.45 - 4.0 * laeufe
    for w in TREPPEN:
        for i in range(laeufe):
            r = r0 + 2.0 + 4.0 * i
            f, s = im_rahmen(w, r)
            x, y = world(f, s)
            z = i * steig
            part("Treppe", x, y, CZ + z, FRONT + w, folder, scale=(1.0, 0.85, steig / 2.0), label="Wehrgangtreppe")
            unter = ground_at(x, y) - CZ
            if unter < z - 0.2:
                block(f, s, unter - 1.0, (4.0, 3.2, z - unter + 1.0), FRONT + w, "MI_GA_Stein", folder, "Treppenunterbau")
            bf, bs = im_rahmen(w, r, 1.75)
            bx, by = world(bf, bs)
            part("Bruestung", bx, by, CZ + z + steig / 2.0 - 0.1, FRONT + w, folder, pitch=math.degrees(math.atan2(steig, 4.0)),
                 label="Treppenbrüstung")
        # Podest am Fuß, damit der Lauf nicht in der Luft beginnt
        f, s = im_rahmen(w, r0 - 1.0)
        x, y = world(f, s)
        unter = ground_at(x, y) - CZ
        block(f, s, unter - 1.0, (2.2, 3.4, -unter + 1.0 + 0.05), FRONT + w, "MI_GA_Platten", folder, "Treppenpodest")
    log("Wehrgangtreppen: {}".format(len(TREPPEN)))


def grabenbruecke():
    """Steinbrücke über den Graben zum Kraterrand (Archivweg): 8-m-Bogenfelder auf Pfeilern mit Eisbrechern, Laternen"""
    folder = "Grabenbrücke"
    heading = FRONT + BRUECKE_WINKEL
    felder = pfeiler = 0
    r = 46.0
    seite = 1
    while r < 140.0:
        f, s = im_rahmen(BRUECKE_WINKEL, r + 4.0)
        x, y = world(f, s)
        if ground_at(x, y) > CZ + BRUECKE_DECK + 0.5 and r > 100.0:
            break                                                # am Kraterrand angekommen
        part("Bruecke", x, y, CZ + BRUECKE_DECK, heading, folder, label="Grabenbrücke")
        felder += 1
        pf, ps = im_rahmen(BRUECKE_WINKEL, r + 8.0)
        px, py = world(pf, ps)
        if ground_at(px, py) < CZ + BRUECKE_DECK - 9.0:
            part("Brueckenpfeiler", px, py, CZ + BRUECKE_DECK - 9.0, heading, folder, label="Brückenpfeiler")
            pfeiler += 1
        if felder % 2 == 0 and RING + 4 < r < 125:
            lf, ls = im_rahmen(BRUECKE_WINKEL, r + 4.0, 2.3 * seite)
            lx, ly = world(lf, ls)
            lantern(lx, ly, CZ + BRUECKE_DECK + 1.22, heading + (90 if seite > 0 else -90), folder, "Brückenlaterne")
            seite = -seite
        r += 8.0
    log("Grabenbrücke: {} Felder, {} Pfeiler, bis {:.0f} m".format(felder, pfeiler, r))


def inselbauten():
    """Vierecktürme auf der Kuppe, einer davon als Brückenkopf"""
    folder = "Inseltürme"
    viereckturm(30.0, 28.0, 3, folder + "/Schülerturm", "Schülerturm", "helm", phase=12.0)
    viereckturm(-20.0, 36.0, 4, folder + "/Glockenhaus", "Wächterturm", "ecken", phase=-20.0)
    bf, bs = im_rahmen(BRUECKE_WINKEL, 37.0, -8.0)
    viereckturm(bf, bs, 2, folder + "/Brückenkopf", "Brückenkopf", "helm", phase=BRUECKE_WINKEL)
    viereckturm(-44.0, 0.0, 3, folder + "/Hinterturm", "Hinterturm", "ecken")


def schutt():
    """Brocken überall auf der Insel (Boris 04.12. abends: "verteile unregelmäßig Brocken überall … am stärksten dort, wo etwas
    rausgebrochen ist"): eine dünne Grundschicht auf der ganzen Insel und um jede Bruchstelle (Breschen, abgestürzte Wehrgänge,
    Bruchkränze, Turmstumpf, eingestürzter Flügel, Kapellenruine, Kreuzgang) immer dichter bis zu Haufen. Hauptweg, Treppen
    und Brücke bleiben frei begehbar (dort nur kleine Steine ohne Kollision)."""
    folder = "Schutt"
    rnd = random.Random(808)
    quellen = list(BRUCH)
    for along in (14.0, 18.0, 22.0, 26.0, 30.0):                 # eingestürzter Flügel und Kapellenruine
        quellen.append((0.0, -along, 2.2, 9.0))
    quellen.append((1.0, -30.0, 2.0, 10.0))
    quellen += [(-34.0, 2.0, 1.0, 6.0), (-24.0, -12.0, 1.0, 6.0), (-24.0, 12.0, 0.8, 6.0)]   # Kreuzgang, fehlende Bögen
    treppen = [(w, RING - 0.45 - 12.0 - 1.5, RING) for w in TREPPEN]
    def frei_weg(f, s):
        r = math.hypot(f, s)
        if 8.0 < f < 64.0 and abs(s) < 4.8:                      # Vorhof-Achse, Treppe, Haupttor
            return True
        a = math.degrees(math.atan2(s, f))
        for w, r0, r1 in treppen + [(BRUECKE_WINKEL, 40.0, 140.0)]:
            if r0 < r < r1 and abs(((a - w + 180) % 360) - 180) * math.pi / 180 * r < 3.2:
                return True
        return False
    def drin(f, s):
        if abs(f) < 8.6 and abs(s) < 8.6:                        # Bergfried
            return True
        if abs(f) < 6.0 and 8.0 < s < 24.0:                      # heiler Flügel (Halle)
            return True
        for tf, ts, _, rad in TUERME.values():
            if math.hypot(f - tf, s - ts) < rad + 0.8:
                return True
        return False
    zahl = {"haufen": 0, "streu": 0, "einzeln": 0}
    schritt = 1.6
    n = int(64.0 / schritt)
    for i in range(-n, n + 1):
        for j in range(-n, n + 1):
            f = i * schritt + rnd.uniform(-0.7, 0.7)
            s = j * schritt + rnd.uniform(-0.7, 0.7)
            r = math.hypot(f, s)
            if r > 63.0 or drin(f, s):
                continue
            x, y = world(f, s)
            boden = ground_at(x, y)
            if boden < EYE["spiegel"] - 1.2:                     # zu tief im Wasser
                continue
            wert = sum(g * math.exp(-((f - qf) ** 2 + (s - qs) ** 2) / (rw * rw)) for qf, qs, g, rw in quellen)
            if rnd.random() > 0.07 + 0.4 * min(wert, 1.6):
                continue
            weg = frei_weg(f, s)
            z = boden
            if abs(f) < 42.0 and abs(s) < 13.0 and f > 8.6:      # Vorhofpflaster
                z = max(z, CZ + 0.1)
            if not weg and wert > 1.0 and rnd.random() < 0.2:
                part("Schutthaufen_%d" % rnd.randint(1, 3), x, y, z - 0.25, rnd.uniform(0, 360), folder + "/Haufen",
                     scale=(rnd.uniform(0.6, 1.3), rnd.uniform(0.6, 1.3), rnd.uniform(0.55, 1.1)), label="Schutthaufen")
                zahl["haufen"] += 1
            elif wert > 0.25 and rnd.random() < 0.55:
                part("Schuttstreu_%d" % rnd.randint(1, 3), x, y, z - 0.05, rnd.uniform(0, 360), folder + "/Streu",
                     scale=(rnd.uniform(0.7, 1.3),) * 2 + (rnd.uniform(0.8, 1.2),), collision=False, label="Schuttstreu")
                zahl["streu"] += 1
            else:
                g = rnd.uniform(0.5, 1.0) if weg else rnd.uniform(0.6, 2.0)
                part("Brocken_%d" % rnd.randint(1, 4), x, y, z - 0.12 * g, rnd.uniform(0, 360), folder + "/Brocken",
                     scale=(g, g * rnd.uniform(0.8, 1.2), g * rnd.uniform(0.7, 1.1)), collision=(g > 1.4 and not weg), label="Brocken")
                zahl["einzeln"] += 1
    # Brocken auf den Wehrgängen und Stegen (dort, wo die Brüstung abgestürzt ist)
    for f, s, g, rw in BRUCH:
        if g < 1.0 and math.hypot(f, s) > RING - 1:
            bx, by = world(f * (RING - 0.4) / RING, s * (RING - 0.4) / RING)
            part("Brocken_%d" % rnd.randint(1, 4), bx, by, CZ + MAUER_OBEN + 0.22, rnd.uniform(0, 360), folder + "/Wehrgang",
                 scale=(0.6,) * 3, collision=False, label="Brocken")
    log("Schutt: {} aus {} Bruchstellen".format(zahl, len(quellen)))


def wegnetz():
    """Wegpunkte über Treppen und Wehrgang für die Gegner (AVaelWalkNet; Boris 04.12. abends: Gegner sollen die Treppen finden).
    Unten reicht der Treppenfuß (von überall auf der Kuppe geradeaus erreichbar); oben ein Punkt je Mauerfeld, unterbrochen von
    Türmen, Toren und Breschen. Ein Gegner, dessen Ziel auf dem Wehrgang steht, läuft so über den nächsten Aufgang hinauf."""
    n = 86
    schritt = 360.0 / n
    tuerme = [35.0, 80.0, 125.0, 165.0, 205.0, 240.0, 275.0]
    tuerme += [math.degrees(math.atan2(q, RING)) for q in (-8.5, 8.5)]
    tuerme += [BRUECKE_WINKEL + math.degrees(math.atan2(q, RING)) for q in (-6.5, 6.5)]
    def nah(w, liste, grenze):
        return any(abs((w - t + 180.0) % 360.0 - 180.0) < grenze for t in liste)
    punkte, boden, kanten = [], [], []
    def punkt(f, s, z, unten=False):
        x, y = world(f, s)
        punkte.append(unreal.Vector(x * M, y * M, z * M))
        boden.append(unten)
        return len(punkte) - 1
    oben = {}
    for i in range(n):
        w = i * schritt
        rel = (w + 180.0) % 360.0 - 180.0
        if abs(rel) < 8.0 or abs(rel - BRUECKE_WINKEL) < 7.5 or nah(w, BRESCHEN, 2.5) or nah(w, tuerme, 4.6):
            continue
        f, s = im_rahmen(w, RING)
        f2, s2 = im_rahmen(w, RING + 1.0)
        if MAUER_OBEN - min(fuss(f, s), fuss(f2, s2)) < 2.0:
            continue
        oben[i] = punkt(*im_rahmen(w, RING - 0.1), CZ + MAUER_OBEN + 0.05)
    # Mitte der Mauerkrone (0,9 m breit, innen 54,55 m), dazu ein Punkt zwischen je zwei Feldern: alle 2 m einer
    winkel = {}
    for i in list(oben):
        winkel[oben[i]] = i * schritt
        j = (i + 1) % n
        if j in oben:
            mitte = punkt(*im_rahmen((i + 0.5) * schritt, RING - 0.1), CZ + MAUER_OBEN + 0.05)
            winkel[mitte] = (i + 0.5) * schritt
            kanten += [(oben[i], mitte), (mitte, oben[j])]
    r0 = RING - 0.45 - 12.0
    for w in TREPPEN:
        f, s = im_rahmen(w, r0 - 1.0)
        x, y = world(f, s)
        kette = [punkt(f, s, max(ground_at(x, y), CZ) + 0.05, unten=True)]
        for k in range(9):                                       # alle 1,5 m auf der Treppenachse
            r = r0 + 0.25 + 1.5 * k
            kette.append(punkt(*im_rahmen(w, r), CZ + (r - r0) / 12.0 * MAUER_OBEN + 0.05))
        kette.append(punkt(*im_rahmen(w, RING - 0.1), CZ + MAUER_OBEN + 0.05))   # ganz auf die Mauerkrone, erst dann abbiegen
        kanten += list(zip(kette, kette[1:]))
        anschluss = [k for k, a in winkel.items() if abs(((a - w) + 180.0) % 360.0 - 180.0) < schritt * 0.51]
        kanten += [(kette[-1], k) for k in anschluss]
        log("Wegnetz: Treppe {} an {} Wehrgangpunkte".format(int(w), len(anschluss)))
    netz = spawn(unreal.VaelWalkNet, CX, CY, CZ, "Wegnetz", "Wegnetz Treppen und Wehrgang")
    netz.set_editor_property("points", punkte)
    netz.set_editor_property("links", [unreal.IntPoint(a, b) for a, b in kanten])
    netz.set_editor_property("ground", boden)
    netz.set_editor_property("radius", 9000.0)
    log("Wegnetz: {} Punkte, {} Verbindungen".format(len(punkte), len(kanten)))


def stege():
    """kleine Brücken zwischen den Türmen, unter der Krone des niedrigeren Turms"""
    folder = "Stege"
    paare = (("Schülerturm", "Mauerturm 35"), ("Wächterturm", "Mauerturm 125"), ("Kreuzgangturm", "Mauerturm 165"),
             ("Archivturm", "Mauerturm 205"), ("Sternturm", "Wächterturm"), ("Hinterturm", "Kreuzgangturm"),
             ("Hinterturm", "Archivturm"), ("Brückenkopf", "Brückentor rechts"))
    n = 0
    for a, b in paare:
        if a not in TUERME or b not in TUERME:
            log("Steg fehlt: {} - {}".format(a, b))
            continue
        fa, sa, ta, ia = TUERME[a]
        fb, sb, tb, ib = TUERME[b]
        d = math.hypot(fb - fa, sb - sa)
        span = d - ia - ib + 1.0
        if span < 2.0:
            continue
        z = min(ta, tb) - 2.2
        ux, uy = (fb - fa) / d, (sb - sa) / d
        mf, ms = fa + ux * (ia + span / 2 - 0.5), sa + uy * (ia + span / 2 - 0.5)
        x, y = world(mf, ms)
        richtung = FRONT + math.degrees(math.atan2(uy, ux))
        part("Steg", x, y, CZ + z, richtung, folder, scale=(span / 8.0, 1.0, 1.0), label="Steg {} - {}".format(a, b))
        n += 1
    log("Stege: {}".format(n))


# ---------------------------------------------------------------- Flügel

def wing(sgn, ruined):
    folder = "Fluegel " + ("eingestürzt" if ruined else "heil")
    side_dir = LEFT if sgn > 0 else RIGHT
    rnd = random.Random(5 if ruined else 6)
    # Längswände vorn und hinten (f = ±6), Segmente bei s = 10..22
    for fdir, fsign in ((FRONT, 1), (BACK, -1)):
        for i, along in enumerate((10.0, 14.0, 18.0, 22.0)):
            name = "Wand_Fenster_Hoch"
            if ruined and (i >= 2 or (fsign < 0 and i == 1)):
                name = "Wand_Bruch"
            elif ruined and i == 1:
                name = "Wand_Fenster_Bruch"                    # 04.12.: abgebrochene Ecke, halbes Maßwerk
            local(name, fsign * (6.0 - 0.45), sgn * along, 0, fdir, folder)
            if name == "Wand_Bruch":
                local("Wand_Niedrig", fsign * (6.0 - 0.45), sgn * along, 0, fdir, folder, scale=(1.0, 1.0, 1.4))
    # Stirnwand mit Giebel
    for along_f in (-4.0, 0.0, 4.0):
        name = "Wand_Bruch" if ruined and along_f != -4.0 else "Wand_Fenster_Hoch"
        local(name, along_f, sgn * (24.0 - 0.45), 0, side_dir, folder)
    if not ruined:
        local("Giebel", 0, sgn * (24.0 - 0.45), 12.0, side_dir, folder)
    # Dach: First entlang des Flügels
    for i, along in enumerate((10.0, 14.0, 18.0, 22.0)):
        name = "Dach"
        if ruined:
            if i >= 2:
                continue
            name = "Dach_Bruch"
        x, y = world(0, sgn * along)
        part(name, x, y, CZ + 12.0, FRONT + 90.0, folder, label="Dach")
    # Ruine: Trümmer im Flügel und davor
    if ruined:
        for i in range(7):
            f = rnd.uniform(-9.0, 9.0)
            s = sgn * rnd.uniform(14.0, 30.0)
            x, y = world(f, s)
            part(rnd.choice(("Truemmer_A", "Truemmer_B")), x, y, ground_at(x, y) - 0.2, rnd.uniform(0, 360), folder + "/Trümmer",
                 scale=(rnd.uniform(0.9, 1.6),) * 3)
        # das Gewölbe innen sieht man durch das offene Dach: Säulenreste und Platten
        block(0, sgn * 17.0, -0.3, (11.0, 14.0, 0.4), FRONT, "MI_GA_Platten", folder, "Boden")
        for along in (12.0, 20.0):
            local("Saeule", 0, sgn * along, 0, FRONT, folder, scale=(1.0, 1.0, 0.55 if along > 15 else 1.2))
        # Kapellenruine (Tripo) schließt den eingestürzten Flügel ab
        local("Prunk_Ruine", 1.0, sgn * 30.0, 0, side_dir, folder, label="Kapellenruine (Tripo)")
    else:
        block(0, sgn * 16.0, 11.6, (11.6, 15.6, 0.4), FRONT, "MI_GA_Stein", folder, "Decke", collision=False)
        # 04.12. mittags: Bausteine aus der zerlegten Tripo-Kuppel auf der Traufe (Balustrade 8 m, Fialen auf den Strebepfeilern)
        for fdir, fsign in ((FRONT, 1), (BACK, -1)):
            for along in ((20.0,) if fsign > 0 else (12.0, 20.0)):          # vorn bei 8..14 steht der Flügelturm
                local("PM_Balustrade", fsign * 5.55, sgn * along, 12.0, fdir, folder + "/Tripo-Bausteine", label="Traufbalustrade (Tripo)")
        # Treppenturm am Flügelende: vier hohe Fensterwände je Seite zwei, oben das Tripo-Turmgeschoss mit Schuppenhelm
        tf, ts = 0.0, sgn * 28.0
        block(tf, ts, -6.0, (8.6, 8.6, 6.1), FRONT, "MI_GA_Stein", folder + "/Treppenturm", "Treppenturm-Sockel")
        for direction in (FRONT, BACK, side_dir):
            d = math.radians(direction - FRONT)
            nf, ns = math.cos(d), math.sin(d)
            for along in (-2.0, 2.0):
                local("Wand_Fenster_Hoch", tf + nf * 3.55 - ns * along, ts + ns * 3.55 + nf * along, 0, direction, folder + "/Treppenturm")
        local("Prunk_Turmhelm", tf, ts, 12.0, side_dir, folder + "/Treppenturm", label="Treppenturm-Helm (Tripo)")
        blitzziel(tf, ts, 12.0 + 17.0, "Blitzziel Treppenturm")


# ---------------------------------------------------------------- Kreuzgang hinter dem Turm

def cloister():
    folder = "Kreuzgang"
    rnd = random.Random(11)
    f0, f1, s0, s1 = -14.0, -34.0, -12.0, 12.0
    block((f0 + f1) / 2, 0, -0.25, (abs(f1 - f0) + 4, s1 - s0 + 4, 0.35), FRONT, "MI_GA_Platten", folder, "Hofpflaster")
    missing = {3, 7, 12}
    n = 0
    for along in (-10.0, -6.0, -2.0, 2.0, 6.0, 10.0):          # Seiten entlang s (hinten)
        for f, direction in ((f1, BACK),):
            n += 1
            if n not in missing:
                local("Bogen", f, along, 0, direction, folder)
    for along in (-16.0, -20.0, -24.0, -28.0, -32.0):           # Seiten entlang f
        for s, direction in ((s0, RIGHT), (s1, LEFT)):
            n += 1
            if n in missing:
                x, y = world(along, s)
                part("Truemmer_B", x, y, ground_at(x, y) - 0.2, rnd.uniform(0, 360), folder)
                continue
            local("Bogen", along, s, 0, direction, folder)
    for f, s in ((f1, s0), (f1, s1)):
        local("Saeule", f, s, 0, FRONT, folder, scale=(1.0, 1.0, 0.95))
    # Mitte: ein alter Lesestein mit Pult, Schnee drauf
    local("Lesepult", (f0 + f1) / 2, 0, 0, FRONT, folder)
    x, y = world((f0 + f1) / 2 + 1.5, 0)
    lantern(x, y, CZ, FRONT, folder, "Hoflaterne", 260.0)


# ---------------------------------------------------------------- Vorhof, Brunnen, Treppe, Damm

def forecourt():
    folder = "Vorhof"
    f0, f1 = HALF + 1.0, 42.0
    block((f0 + f1) / 2, 0, -0.25, (f1 - f0, 26.0, 0.35), FRONT, "MI_GA_Platten", folder, "Vorhofpflaster")
    # Brüstungen an den Seiten und vorn (mit Lücke für die Treppe)
    for f in (12.0, 16.0, 20.0, 24.0, 28.0, 32.0, 36.0, 40.0):
        for s, direction in ((13.0, LEFT), (-13.0, RIGHT)):
            local("Bruestung", f, s, 0, direction, folder)
    for s in (-11.0, -7.0, 7.0, 11.0):
        local("Bruestung", f1, s, 0, FRONT, folder)
    # Statuenbrunnen (C3: Tripo, 7 m Becken mit Statue) und vier Laternen
    fc = 25.0
    local("Prunk_Brunnen", fc, 0, 0, FRONT, folder + "/Brunnen", label="Statuenbrunnen (Tripo)")
    for sf, ss in ((1, 1), (1, -1), (-1, 1), (-1, -1)):
        x, y = world(fc + sf * 5.0, ss * 5.0)
        lantern(x, y, CZ, FRONT + (0 if sf > 0 else 180), folder + "/Brunnen", "Brunnenlaterne", 300.0)
    # Eisentor über der Treppe (C3: Tripo, 8 m breit zwischen zwei Kalksteinpfeilern) mit zwei Laternen
    local("Prunk_Tor", f1, 0, 0, FRONT, folder, label="Vorhoftor (Tripo-Eisentor)")
    for s in (-5.2, 5.2):
        x, y = world(f1 + 0.6, s)
        lantern(x, y, CZ, FRONT, folder, "Torlaterne", 450.0)
    # Laternen vor dem Turmtor
    for s in (-3.2, 3.2):
        x, y = world(HALF + 3.0, s)
        lantern(x, y, CZ, FRONT, folder, "Turmtorlaterne", 420.0)
    return f1


def stairs(f_top):
    """Treppenläufe vom Vorhof hinunter, bis der Turmweg erreicht ist"""
    folder = "Treppe"
    z = 0.0
    f = f_top + 0.4
    flights = 0
    while flights < 6:
        x_end, y_end = world(f + 4.0, 0)
        g = ground_at(x_end, y_end) - CZ
        if g > z - 1.0:
            break
        x, y = world(f + 2.0, 0)
        # Treppe steigt nach +X: hinauf zum Turm = Richtung BACK
        part("Treppe", x, y, CZ + z - 2.0, BACK, folder, scale=(1.0, 2.0, 1.0), label="Treppenlauf")
        under = ground_at(x, y) - CZ
        if under < z - 2.5:
            block(f + 2.0, 0, under - 1.0, (4.0, 8.0, (z - 2.0) - under + 1.0), FRONT, "MI_GA_Stein", folder, "Treppenunterbau")
        for s, direction in ((4.3, LEFT), (-4.3, RIGHT)):
            xs, ys = world(f + 2.0, s)
            part("Bruestung", xs, ys, CZ + z - 1.0, yaw_out(direction), folder, pitch=26.6 if direction == LEFT else -26.6,
                 label="Treppenbrüstung")
        z -= 2.0
        f += 4.0
        flights += 1
    log("Treppe: {} Läufe bis {:.1f} m vor dem Turm, {:.1f} m".format(flights, f, CZ + z))
    return f


def causeway(f_start):
    """Laternen entlang des Turmwegs bis zum Lager; Brüstung, wo der Weg über dem Graben liegt"""
    folder = "Damm"
    points = next(w for w in D["wege"] if w["name"] == "Turmweg")["points"]
    # vom Lager zum Turm; feiner aufteilen
    fine = []
    for (ax, ay, az), (bx, by, bz) in zip(points, points[1:]):
        n = max(1, int(math.hypot(bx - ax, by - ay) / 2.0))
        for i in range(n):
            t = i / n
            fine.append((ax + (bx - ax) * t, ay + (by - ay) * t))
    fine.append(points[-1][:2])
    walked = 0.0
    side = 1
    lit = 0
    rail = 0.0
    spans = []
    for (ax, ay), (bx, by) in zip(fine, fine[1:]):
        seg = math.hypot(bx - ax, by - ay)
        heading = math.atan2(by - ay, bx - ax)
        nx, ny = -math.sin(heading), math.cos(heading)
        # wie weit vor dem Turm (Turmrahmen)
        f_here = (ax - CX) * U[0] + (ay - CY) * U[1]
        if f_here < f_start + 1.0:
            break
        walked += seg
        rail += seg
        if walked >= 11.0:
            walked = 0.0
            on_bridge = ground_at(ax, ay) < EYE["spiegel"] + 3.5
            off = 2.3 if on_bridge else 3.4
            x, y = ax + nx * off * side, ay + ny * off * side
            z = ground_at(ax, ay) + 0.3 + 1.22 if on_bridge else ground_at(x, y) - 0.1
            lantern(x, y, z, math.degrees(heading) + (270 if side > 0 else 90), folder, "Dammlaterne")
            side = -side
            lit += 1
        if rail >= 8.0:
            rail = 0.0
            mx, my = (ax + bx) / 2, (ay + by) / 2
            if ground_at(mx, my) < EYE["spiegel"] + 3.5:
                # Bogenbrücke über den Graben (Baukasten, 8 m je Feld): Fahrbahn knapp über dem Damm
                part("Bruecke", mx, my, ground_at(mx, my) + 0.3, math.degrees(heading), folder, label="Bogenbrücke")
                spans.append((mx, my))
    log("Damm: {} Laternen, {} Brückenfelder".format(lit, len(spans)))


# ---------------------------------------------------------------- Kraterrand: Ruinen

def rim_ruins():
    folder = "Ruinen am Kraterrand"
    rnd = random.Random(23)
    camp_a = math.atan2(LAGER["y"] - CY, LAGER["x"] - CX)
    placed = 0
    for i in range(9):
        a = math.radians(150 + i * 22) + rnd.uniform(-0.08, 0.08)
        if abs(math.atan2(math.sin(a - camp_a), math.cos(a - camp_a))) < 0.25:
            continue                                            # das Lager frei lassen
        r = EYE["radius"] + rnd.uniform(40, 55)
        x, y = CX + math.cos(a) * r, CY + math.sin(a) * r
        z = ground_at(x, y)
        inward = math.degrees(a) + 180.0
        if i % 3 == 0:
            part("Ecktuermchen", x, y, z - 1.0, rnd.uniform(0, 360), folder, scale=(1.3, 1.3, rnd.uniform(0.7, 1.0)), label="Turmruine")
        for k in range(rnd.randint(2, 3)):
            off = (k - 1) * 4.0
            px, py = x + math.cos(a + math.pi / 2) * off, y + math.sin(a + math.pi / 2) * off
            name = rnd.choice(("Wand_Bruch", "Wand_Bruch", "Wand_Fenster"))
            part(name, px, py, ground_at(px, py) - 0.6, yaw_out(inward), folder, label="Mauerrest",
                 scale=(1.0, 1.0, 1.0 if name == "Wand_Bruch" else 0.7))
        part(rnd.choice(("Truemmer_A", "Truemmer_B")), x + rnd.uniform(-5, 5), y + rnd.uniform(-5, 5), z - 0.3, rnd.uniform(0, 360), folder)
        placed += 1
    log("Kraterrand: {} Ruinen".format(placed))


def main():
    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world_ = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))
    old = [a for a in editor.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        editor.destroy_actor(actor)
    log("{} alte Actors entfernt; Turm bei {:.0f}/{:.0f}, {:.1f} m, Front {:.0f} Grad".format(len(old), CX, CY, CZ, FRONT))
    unit()
    tower()
    wing(1, False)
    wing(-1, True)
    tuerme()
    cloister()
    ringmauer()
    wehrgangtreppen()
    tore()
    grabenbruecke()
    inselbauten()
    stege()
    drachenspeier()
    schutt()
    wegnetz()
    f_top = forecourt()
    f_end = stairs(f_top)
    causeway(f_end)
    rim_ruins()
    unreal.EditorLoadingAndSavingUtils.save_map(world_, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {}".format(counts))


main()
