# Region 5, das Herz (Boris + Partnerin 16.12.2026): der große Herzraum der Urdrachin und die Aorta als Weg hinab.
# "Den großen Raum mit den Fäden, die Frau im Schleier in der Flüssigkeit ... überall Kerzen ... Rot- und Nid-Stimmung ...
# wirklich gruselig und sehr episch." Moodboard Pinterest "herz" H1..H25 (Fadenvorhänge, roter Teich, Lichtschacht, Kerzen,
# Spiegel auf Stufen, Tuchbahnen, Verhüllte, Hände hinter der Haut).
#
# - die Teile baut Tools/Herz/herz_teile.py (Blender), Import und Materialien Scripts/BuildHerzTeile.py
# - Plan in Metern, Ursprung = Mitte des Kammerbodens, +X Norden; die Kamera schaut von Südwesten: dort bleibt alles niedrig
# - die Aorta kommt von Südwesten herab (330 m, 26 m Gefälle); ihr oberes Ende liegt unter dem Abgrund im Tiefsten Schacht
#   (Eisenschlund), der Eingang dort ist verschlossen, bis die Flagge Herz.Aorta steht (nach dem Endgegner des Eisenschlunds)
# - vorbereitet für die verhüllte Seele: AVaelSeelenplatz in der Mitte des Nid-Teichs (FigureMesh setzen, fertig),
#   der Spiegel (Tag VaelHerzPortal) öffnet sich über AVaelSeelenplatz::SetPortal; TargetPoints VaelHerzSeele, VaelHerzEier,
#   VaelHerzPortal, VaelHerzGegner (entlang der Aorta)
# - AVaelHerzschlag lässt Adern, Fäden, Haut, Nid und die Lichter mit Tag VaelHerzPuls im Herzschlag pochen
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildHerz.py" -AllowCommandletRendering -unattended -nosplash
import json
import math
import os
import random
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vael_einbau  # noqa: E402

PLAN = "C:/Projekte/Vael_Quellen/Herz/04_export/Herz_Plan.json"
TEILE = "/Game/Vael/Welt/Herz/Teile/SM_HZ_"
TAG = "VaelHerz"
ORDNER = "Herz"
M = 100.0
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
KAMERA = (-math.sqrt(0.5), -math.sqrt(0.5))

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng = random.Random(1612)
counts = {}
fehl = [0, 0]

plan = json.load(open(PLAN, encoding="utf-8"))
RX, RY, BECKEN_R, POOL_R = plan["rx"], plan["ry"], plan["becken_r"], plan["pool_r"]
MUND = math.radians(plan["mund_grad"])
AORTA = plan["aorta"]


def log(message):
    unreal.log_warning("[BuildHerz] " + str(message))


def P(x, y, z):
    return unreal.Vector(x * M, y * M, z * M)


def smooth(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


_mesh = {}


def mesh(name):
    if name not in _mesh:
        _mesh[name] = unreal.load_asset(TEILE + name)
        if _mesh[name] is None:
            raise RuntimeError("Teil fehlt: " + name + " (zuerst BuildHerzTeile.py)")
    return _mesh[name]


def spawn(cls, location, folder, label, yaw=0.0, pitch=0.0, roll=0.0):
    actor = editor.spawn_actor_from_class(cls, location, unreal.Rotator(roll, pitch, yaw))
    actor.set_folder_path(folder)
    actor.set_actor_label(label)
    counts[folder] = counts.get(folder, 0) + 1
    return actor


def teil(name, x, y, z, folder, yaw=0.0, scale=(1.0, 1.0, 1.0), pitch=0.0, collision=False, label=None):
    actor = spawn(unreal.StaticMeshActor, P(x, y, z), folder, label or name, yaw, pitch)
    c = actor.static_mesh_component
    c.set_static_mesh(mesh(name))
    actor.set_actor_scale3d(unreal.Vector(*scale))
    if not collision:
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    c.set_editor_property("cast_shadow", collision or name in ("Papillarmuskel", "Verhuellte_A", "Verhuellte_B", "Spiegel", "Tuchbahn",
                                                                            "Verhuellte_Liegend", "Kerzenstaender", "Kerzenaltar"))
    return actor


BODEN = plan["boden"]


def boden_hoehe(x, y):
    """The chamber floor from the plan's grid (bilinear); the commandlet's blank map answers no line traces"""
    g, v0, d, n = BODEN["z"], BODEN["von"], BODEN["schritt"], BODEN["n"]
    fx = min(max((x - v0) / d, 0.0), n - 1.001)
    fy = min(max((y - v0) / d, 0.0), n - 1.001)
    i, j = int(fx), int(fy)
    tx, ty = fx - i, fy - j
    return (g[i][j] * (1 - tx) * (1 - ty) + g[i + 1][j] * tx * (1 - ty) + g[i][j + 1] * (1 - tx) * ty + g[i + 1][j + 1] * tx * ty)


TEICH = plan["teich"]


def teich_r(a):
    """Rim of the Nid pool at angle a (radians), from the plan (every 5 degrees, linear between)"""
    g = (math.degrees(a) % 360.0) / 5.0
    i = int(g)
    t = g - i
    return TEICH[i % 72] * (1 - t) + TEICH[(i + 1) % 72] * t


def unsichtbar(actor):
    """A blocker nobody sees: drawn neither in the game nor in the editor, so vael_einbau leaves it a single actor (it instances
    whatever is visible, and an instance would show)"""
    actor.set_actor_hidden_in_game(True)
    actor.static_mesh_component.set_visibility(False, False)
    actor.static_mesh_component.set_editor_property("cast_shadow", False)


def ground(x, y, fallback, versatz=None):
    """Height to set things on: the stepped hollow by its rings, the floor by the grid"""
    r = math.hypot(x, y)
    if r < BECKEN_R:
        for rr, z in ((21.15, -0.45), (18.15, -0.9), (15.15, -1.35), (12.15, -1.8)):
            if r > rr:
                return z
        return fallback
    fehl[0] += 1
    return boden_hoehe(x, y) - 0.05


def wand_hoehe(a):
    facing = math.cos(a) * KAMERA[0] + math.sin(a) * KAMERA[1]
    return 4.0 + 36.0 * (1.0 - smooth(-0.15, 0.55, facing))


def wand_oben(a):
    """Top of the wall ring at angle a: it leans 7 m into the room at the top"""
    h = wand_hoehe(a)
    k = 1.03 - 7.0 * (h / 40.0) / math.hypot(math.cos(a) * RX, math.sin(a) * RY) - 0.03
    return (math.cos(a) * RX * k, math.sin(a) * RY * k, h - 1.5)


def light(x, y, z, folder, label, colour, intensity, radius, puls=False, shadows=False):
    actor = spawn(unreal.PointLight, P(x, y, z), folder, label)
    c = actor.light_component
    c.set_editor_property("intensity", intensity)
    c.set_light_color(unreal.LinearColor(colour[0], colour[1], colour[2], 1.0))
    c.set_editor_property("attenuation_radius", radius * M)
    c.set_editor_property("cast_shadows", shadows)
    c.set_editor_property("volumetric_scattering_intensity", 2.0)
    if puls:
        actor.set_editor_property("tags", [unreal.Name("VaelHerzPuls")])
    return actor


def kerzenlicht(x, y, z, folder, staerke=1.0):
    """A flickering candle glow (AVaelFireLight), never shadowed (there are a hundred of them)"""
    actor = spawn(unreal.VaelFireLight, P(x, y, z), folder, "Kerzenschein")
    actor.set_editor_property("base_intensity", 70.0 * staerke)
    actor.set_editor_property("flicker_strength", 0.25)
    actor.set_editor_property("flicker_speed", 2.2)
    c = actor.get_component_by_class(unreal.PointLightComponent)
    c.set_light_color(unreal.LinearColor(1.0, 0.42, 0.2, 1.0))
    c.set_editor_property("attenuation_radius", 900.0 * max(1.0, staerke ** 0.5))
    c.set_editor_property("cast_shadows", False)
    c.set_editor_property("volumetric_scattering_intensity", 3.0)
    return actor


# the Tripo candles (16.12.2026) in place of the old built ones: the old size names choose among them; height = model height (m)
KERZEN_WAHL = {
    "Kerzen_A": ("Kerzengruppe_Klein", "Kerze_Halb", "Kerze_Stumpf"),
    "Kerzen_B": ("Kerzengruppe_Klein", "Kerzengruppe_Klein", "Kerze_Halb"),
    "Kerzen_C": ("Kerzengruppe_Gross",),
}
KERZEN_HOEHE = {"Kerzengruppe_Klein": 1.3, "Kerzengruppe_Gross": 2.25, "Kerze_Halb": 0.75, "Kerze_Stumpf": 0.35, "Kerze_Hoch": 1.8}
KERZEN_LICHT = {"Kerzengruppe_Klein": 1.0, "Kerzengruppe_Gross": 1.5, "Kerze_Halb": 0.6, "Kerze_Stumpf": 0.45, "Kerze_Hoch": 0.7}


def kerzen(x, y, z, folder, groesse=None, licht=True, staerke=1.0):
    alt = groesse or rng.choice(("Kerzen_A", "Kerzen_A", "Kerzen_B", "Kerzen_B", "Kerzen_C"))
    name = rng.choice(KERZEN_WAHL.get(alt, (alt,)))
    s = rng.uniform(0.85, 1.2)
    teil(name, x, y, z, folder, yaw=rng.uniform(0, 360), scale=(s, s, s * rng.uniform(0.92, 1.1)))
    if licht:
        kerzenlicht(x, y, z + (KERZEN_HOEHE[name] + 0.3) * s, folder, staerke * KERZEN_LICHT[name])
    return name


def faden_spanne(a, b, folder, dicke=18.0):
    """Heart strings from a to b (metres): SM_HZ_Sehnenfaeden is 1 m along +X"""
    dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, math.hypot(dx, dy)))
    teil("Sehnenfaeden", a[0], a[1], a[2], folder, yaw=yaw, pitch=pitch, scale=(length, dicke, dicke))


def aorta_rahmen():
    """Each point of the Aorta path with its walking direction, its left side, the half width and which side is the high wall"""
    out = []
    lengths = [0.0]
    for p, q in zip(AORTA, AORTA[1:]):
        lengths.append(lengths[-1] + math.dist(p, q))
    for j, p in enumerate(AORTA):
        a, b = AORTA[max(j - 1, 0)], AORTA[min(j + 1, len(AORTA) - 1)]
        tx, ty = b[0] - a[0], b[1] - a[1]
        n = math.hypot(tx, ty)
        tx, ty = tx / n, ty / n
        side = (-ty, tx)
        s = lengths[j]
        half = 6.5 + 2.8 * math.sin(s * 0.045 + 1.0)
        # the high wall is the side facing away from the camera
        hoch = 1 if side[0] * KAMERA[0] + side[1] * KAMERA[1] < 0 else -1
        out.append({"p": p, "t": (tx, ty), "side": side, "half": half, "s": s, "hoch": hoch})
    return out


# ================================================================ the chamber

def baue_schalen():
    f = "Herz/Raum"
    for name in ("Kammerboden", "Kammerwand", "Becken", "Aorta"):
        teil(name, 0, 0, 0, f, collision=True)
    teil("Nidspiegel", 0, 0, 0, f)
    # nobody wades into the Nid where she lies: invisible posts along its irregular rim (the lip of the hollow)
    for i in range(0, 72):
        a = math.radians(i * 5.0)
        r = teich_r(a) + 0.5
        sperre = spawn(unreal.StaticMeshActor, P(math.cos(a) * r, math.sin(a) * r, -4.0), f, "Nid (Sperre)")
        sperre.static_mesh_component.set_static_mesh(CYLINDER)
        sperre.set_actor_scale3d(unreal.Vector(1.6, 1.6, 7.0))
        unsichtbar(sperre)
    # below and around everything a dark floor of flesh, so past the low walls one looks into red dark, not the world's sky
    tiefe = spawn(unreal.StaticMeshActor, P(-100.0, -100.0, -9.0), f, "Tiefe")
    tiefe.static_mesh_component.set_static_mesh(CUBE)
    tiefe.static_mesh_component.set_material(0, unreal.load_asset("/Game/Vael/Welt/Herz/Materialien/MI_HZ_Tiefe"))
    tiefe.static_mesh_component.set_collision_profile_name("NoCollision")
    tiefe.set_actor_scale3d(unreal.Vector(600.0, 600.0, 1.0))


def baue_muskeln():
    """Papillary muscles: columns near the high wall, the heart strings fanning from their knots up to the vault"""
    f = "Herz/Muskeln"
    knoten = []
    for i, grad in enumerate((-32, 4, 38, 70, 102, 134)):
        a = math.radians(grad + rng.uniform(-5, 5))
        e = rng.uniform(0.72, 0.82)
        x, y = math.cos(a) * RX * e, math.sin(a) * RY * e
        s = rng.uniform(0.9, 1.15)
        z = ground(x, y, boden_hoehe(x, y)) - 0.3
        teil("Papillarmuskel", x, y, z, f, yaw=rng.uniform(0, 360), scale=(s, s, s), label="Papillarmuskel {}".format(i + 1))
        knoten.append((x, y, z + 21.4 * s, a))
    # strings from each knot to the vault above (wall top) and from knot to knot
    for x, y, z, a in knoten:
        for k in range(4):
            w = a + math.radians(rng.uniform(-30, 30))
            faden_spanne((x, y, z), wand_oben(w), f, dicke=rng.uniform(14, 22))
    for (x0, y0, z0, _), (x1, y1, z1, _) in zip(knoten, knoten[1:]):
        for k in range(2):
            faden_spanne((x0, y0, z0 + rng.uniform(-1, 1)), (x1, y1, z1 + rng.uniform(-1, 1)), f, dicke=rng.uniform(12, 18))
    # long strings across the room high above the pool, from the vault on one side to the other (seen against the dark)
    for k in range(10):
        a0 = math.radians(rng.uniform(-40, 140))
        a1 = a0 + math.radians(rng.uniform(120, 200))
        p0, p1 = wand_oben(a0), wand_oben(a1)
        p1 = (p1[0], p1[1], max(p1[2], 30.0) - rng.uniform(0, 4))
        faden_spanne(p0, p1, f, dicke=rng.uniform(10, 16))
    return knoten


def baue_vorhaenge():
    """H7-H9: curtains of beaded threads hanging from far above in an arc behind the pool, a second arc over the steps"""
    f = "Herz/Faeden"
    for ring, r, grade, unten in ((0, 30.0, range(-20, 121, 20), 0.6), (1, 14.5, range(-5, 101, 26), -1.0)):
        for grad in grade:
            a = math.radians(grad + rng.uniform(-6, 6))
            x, y = math.cos(a) * r, math.sin(a) * r
            zb = ground(x, y, boden_hoehe(x, y) if ring == 0 else -1.35) + unten + rng.uniform(0.0, 1.2)
            sz = rng.uniform(0.95, 1.1)
            teil("Fadenvorhang", x, y, zb + 25.45 * sz, f, yaw=math.degrees(a) + rng.uniform(-8, 8),
                 scale=(1.0, rng.uniform(0.8, 1.1), sz))


def baue_tuecher():
    """H16/H25: red cloths falling from the vault and flowing over the floor towards the pool; heaps; mourners round the pool"""
    f = "Herz/Tuecher"
    for grad in (12, 58, 104):
        a = math.radians(grad + rng.uniform(-6, 6))
        x, y = math.cos(a) * RX * 0.86, math.sin(a) * RY * 0.86
        teil("Tuchbahn", x, y, ground(x, y, boden_hoehe(x, y)) - 0.1, f, yaw=math.degrees(a) + 180.0 + rng.uniform(-10, 10),
             scale=(rng.uniform(0.9, 1.1), rng.uniform(0.8, 1.0), rng.uniform(1.0, 1.4)))
    for k in range(7):
        a = math.radians(rng.uniform(-60, 160))
        r = rng.uniform(28, 55)
        x, y = math.cos(a) * r * RX / 75.0, math.sin(a) * r * RY / 75.0
        s = rng.uniform(0.7, 1.3)
        teil("Tuchhaufen", x, y, ground(x, y, boden_hoehe(x, y)) - 0.15, f, yaw=rng.uniform(0, 360), scale=(s, s, s))
    # mourners: veiled shapes on the steps, turned to the pool; the ones with raised arms behind her (north-east)
    for k, grad in enumerate(range(-150, 210, 24)):
        a = math.radians(grad + rng.uniform(-6, 6))
        facing = math.cos(a) * KAMERA[0] + math.sin(a) * KAMERA[1]
        r = rng.choice((22.8, 19.6, 16.6))
        z = {22.8: -0.45, 19.6: -0.9, 16.6: -1.35}[r]
        x, y = math.cos(a) * r, math.sin(a) * r
        art = "Verhuellte_B" if facing < -0.4 else "Verhuellte_A"
        s = rng.uniform(0.95, 1.15)
        teil(art, x, y, ground(x, y, z) - 0.05, f, yaw=math.degrees(a) + 180.0 + rng.uniform(-15, 15), scale=(s, s, s))


def baue_kerzen_kammer():
    f = "Herz/Kerzen"
    # the steps down to the pool: rings of candles, a light every third
    n = 0
    for r, z in ((22.8, -0.45), (19.6, -0.9), (16.6, -1.35), (13.6, -1.8)):
        count = int(2 * math.pi * r / 3.6)
        for i in range(count):
            if rng.random() < 0.2:
                continue
            a = 2 * math.pi * (i + rng.uniform(-0.25, 0.25)) / count
            x, y = math.cos(a) * (r + rng.uniform(-0.6, 0.6)), math.sin(a) * (r + rng.uniform(-0.6, 0.6))
            kerzen(x, y, ground(x, y, z), f, licht=(n % 3 == 0))
            n += 1
    # tall candles round the lip of the hollow, a crown about her
    for i in range(16):
        a = 2 * math.pi * i / 16
        rr = min(teich_r(a) + 1.6, 11.6)
        x, y = math.cos(a) * rr, math.sin(a) * rr
        s = rng.uniform(0.8, 1.3)
        z = ground(x, y, -1.9)
        teil("Kerze_Hoch", x, y, z, f, yaw=rng.uniform(0, 360), scale=(s, s, s))
        if i % 2 == 0:
            kerzenlicht(x, y, z + 2.1 * s, f, 0.8)
    # the floor of the chamber: clusters everywhere, more towards the walls; and at the foot of the wall a band of them
    placed = []
    for k in range(90):
        for _ in range(20):
            a = rng.uniform(0, 2 * math.pi)
            e = math.sqrt(rng.uniform((BECKEN_R + 3) ** 2 / RX ** 2, 0.88 ** 2))
            x, y = math.cos(a) * RX * e, math.sin(a) * RY * e
            if all(math.hypot(x - px, y - py) > 4.0 for px, py in placed):
                break
        placed.append((x, y))
        kerzen(x, y, ground(x, y, boden_hoehe(x, y)), f, licht=(k % 2 == 0))
    for i in range(70):
        a = 2 * math.pi * i / 70
        if abs(math.atan2(math.sin(a - MUND), math.cos(a - MUND))) < math.radians(17):
            continue
        x, y = math.cos(a) * RX * 0.93, math.sin(a) * RY * 0.93
        kerzen(x, y, ground(x, y, boden_hoehe(x, y)), f, groesse=rng.choice(("Kerzen_B", "Kerzen_C")), licht=(i % 2 == 0), staerke=1.2)
    baue_wachskanten(f)
    baue_altaere(f)


def baue_wachskanten(f):
    """Tripo wax edges on the edges of the steps (front with the runs of wax turned to the pool): the stone kerb sits in the upper
    step, its wax runs down the riser onto the lower one"""
    for k, stufe in enumerate(plan["stufen"]):
        rs = stufe["r"]
        n = 7 + 2 * k
        for i in range(n):
            a = 2 * math.pi * (i + rng.uniform(-0.3, 0.3)) / n + k * 0.4
            g = (math.degrees(a) % 360.0) / 5.0
            j = int(g)
            t = g - j
            r = rs[j % 72] * (1 - t) + rs[(j + 1) % 72] * t
            r += 0.66 - 0.12           # the front 12 cm proud of the edge
            x, y = math.cos(a) * r, math.sin(a) * r
            teil("Wachskante", x, y, stufe["oben"] - 0.55, f, yaw=math.degrees(a) + 180.0 + rng.uniform(-3, 3),
                 scale=(1.0, rng.uniform(0.85, 1.15), 1.0))
            if i % 2 == 0:
                kerzenlicht(x - math.cos(a) * 0.4, y - math.sin(a) * 0.4, stufe["oben"] + 0.6, f, 0.5)


def baue_altaere(f):
    """Tripo candle altars against the walls and bone candelabra at the way in and here and there"""
    for grad in (75, 150, 255, 330):
        a = math.radians(grad + rng.uniform(-8, 8))
        x, y = math.cos(a) * RX * 0.8, math.sin(a) * RY * 0.8
        z = ground(x, y, boden_hoehe(x, y))
        teil("Kerzenaltar", x, y, z - 0.05, f, yaw=math.degrees(a) + 180.0, scale=(1.3, 1.3, 1.3), collision=True)
        kerzenlicht(x, y, z + 2.4, f, 1.6)
    stellen = [MUND + math.radians(d) for d in (-21, 21)] + [math.radians(d) for d in (100, 200, 300, 20)]
    for a in stellen:
        e = 0.84 if a in stellen[:2] else 0.75
        x, y = math.cos(a) * RX * e, math.sin(a) * RY * e
        z = ground(x, y, boden_hoehe(x, y))
        teil("Kerzenstaender", x, y, z - 0.03, f, yaw=rng.uniform(0, 360), scale=(1.25, 1.25, 1.25), collision=True)
        kerzenlicht(x, y, z + 3.6, f, 1.3)


def baue_licht():
    """Red and Nid: a dim red ambience from above that swells with the heartbeat, violet glow low at the walls and in the pool,
    the single pale shaft of light on her"""
    f = "Herz/Licht"
    for i, (x, y) in enumerate(((0, 0), (32, 20), (-20, 30), (25, -28), (-35, -20), (45, 45))):
        light(x, y, 30.0, f, "Herzglut {}".format(i + 1), (1.0, 0.04, 0.05), 2500.0, 70.0, puls=True)
    for i in range(18):
        a = 2 * math.pi * i / 18
        facing = math.cos(a) * KAMERA[0] + math.sin(a) * KAMERA[1]
        if facing > 0.6:
            continue
        x, y = math.cos(a) * RX * 0.9, math.sin(a) * RY * 0.9
        light(x, y, 2.5, f, "Adernglut", (0.75, 0.04, 0.45), 260.0, 16.0, puls=True)
    light(0, 0, -1.0, f, "Nidglut im Teich", (0.85, 0.05, 0.5), 500.0, 18.0, puls=True)
    teil("Lichtkegel", 0, 0, 38.0, f, scale=(0.75, 0.75, 1.0))
    seele = spawn(unreal.VaelSeelenplatz, P(0, 0, -2.0), "Herz/Seele", "Seelenplatz")
    # the veiled one as she is found (Boris 16.12.): curled up on her side under the red cloth, half sunk in the Nid, her side
    # turned to the camera
    teil("Verhuellte_Liegend", 0.0, 0.0, -2.3, "Herz/Seele", yaw=math.degrees(math.atan2(KAMERA[1], KAMERA[0])),
         scale=(1.15, 1.15, 1.15), label="Die Verhüllte")
    herz = spawn(unreal.VaelHerzschlag, P(0, 0, 10.0), "Herz/Seele", "Herzschlag")
    herz.set_editor_property("is_spatially_loaded", False)
    for kind, count, radius, height, z, bright in ((unreal.VaelCaveMote.DUST, 220, 650.0, 3600.0, -2.0, 1.4),
                                                   (unreal.VaelCaveMote.EMBER, 60, 900.0, 900.0, -2.0, 0.8)):
        motes = spawn(unreal.VaelCaveMotes, P(0, 0, z), f, "Staub im Lichtschacht" if kind == unreal.VaelCaveMote.DUST else "Nidfunken")
        motes.set_editor_property("kind", kind)
        motes.set_editor_property("count", count)
        motes.set_editor_property("radius", radius)
        motes.set_editor_property("height", height)
        motes.set_editor_property("brightness", bright)
    # points for what comes later
    for tag, x, y, z in (("VaelHerzSeele", 0, 0, -2.0), ("VaelHerzEier", 0, 0, -1.8)):
        t = spawn(unreal.TargetPoint, P(x, y, z), "Herz/Spiel", tag)
        t.set_editor_property("tags", [unreal.Name(tag)])
    return seele, herz


def baue_luft():
    """Dust, sparks and the grading of the picture (the world's own fog stays outside, see vael_einbau)"""
    f = "Herz/Licht"
    # no local fog volumes: in this room they turned opaque and took the sky light's blue (tried 16.12.); instead dust hangs in
    # the Aorta and Nid sparks rise from the floor, and the volumetric scattering of the lights does the rest
    for j in range(12, len(AORTA) - 6, 24):
        x, y, z = AORTA[j]
        motes = spawn(unreal.VaelCaveMotes, P(x, y, z), f, "Staub in der Aorta")
        motes.set_editor_property("kind", unreal.VaelCaveMote.DUST)
        motes.set_editor_property("count", 70)
        motes.set_editor_property("radius", 900.0)
        motes.set_editor_property("height", 1400.0)
        motes.set_editor_property("brightness", 0.9)
    for k in range(6):
        a = math.radians(rng.uniform(0, 360))
        r = rng.uniform(28, 55)
        x, y = math.cos(a) * r * RX / 75.0, math.sin(a) * r * RY / 75.0
        motes = spawn(unreal.VaelCaveMotes, P(x, y, ground(x, y, boden_hoehe(x, y))), f, "Nidfunken")
        motes.set_editor_property("kind", unreal.VaelCaveMote.EMBER)
        motes.set_editor_property("count", 40)
        motes.set_editor_property("radius", 1200.0)
        motes.set_editor_property("height", 1500.0)
        motes.set_editor_property("brightness", 0.7)
    post = spawn(unreal.PostProcessVolume, P(0, 0, 0), f, "Nachbearbeitung")
    post.set_editor_property("unbound", True)
    s = post.get_editor_property("settings")
    for key, value in (("auto_exposure_min_brightness", 0.0), ("auto_exposure_max_brightness", 0.0), ("auto_exposure_bias", 1.6),
                       ("bloom_intensity", 1.4), ("vignette_intensity", 0.85), ("film_grain_intensity", 0.3),
                       ("scene_fringe_intensity", 0.8),
                       ("scene_color_tint", unreal.LinearColor(1.0, 0.78, 0.84, 1.0)),
                       ("color_saturation", unreal.Vector4(1.15, 1.0, 1.05, 1.1)),
                       ("color_contrast", unreal.Vector4(1.0, 1.0, 1.0, 1.12))):
        try:
            s.set_editor_property("override_" + key, True)
            s.set_editor_property(key, value)
        except Exception as error:  # noqa: BLE001
            log("Nachbearbeitung {}: {}".format(key, error))
    post.set_editor_property("settings", s)


# ================================================================ the Aorta

def baue_aorta(rahmen):
    f = "Herz/Aorta"
    # arrival near the top, the way back up just behind it, closed by a skin of hands
    top = rahmen[0]
    start = rahmen[9]
    x, y, z = start["p"]
    spawn(unreal.PlayerStart, P(x, y, z + 1.2), "Herz/Spiel", "Ankunft", yaw=math.degrees(math.atan2(start["t"][1], start["t"][0])))
    tx, ty = top["t"]
    x0, y0, z0 = top["p"]
    teil("Haendewand", x0 - tx * 1.5, y0 - ty * 1.5, z0 - 0.3, f, yaw=math.degrees(math.atan2(ty, tx)),
         scale=(1.2, top["half"] * 2.6 / 10.0, 1.4), label="Haut am oberen Ende")
    sperre = spawn(unreal.StaticMeshActor, P(x0 - tx * 3.0, y0 - ty * 3.0, z0 - 1.0), f, "Oberes Ende (Sperre)",
                   yaw=math.degrees(math.atan2(ty, tx)))
    sperre.static_mesh_component.set_static_mesh(CUBE)
    sperre.set_actor_scale3d(unreal.Vector(2.0, top["half"] * 2.0 / 1.0 + 6.0, 12.0))
    unsichtbar(sperre)

    for j, r in enumerate(rahmen):
        x, y, z = r["p"]
        sx, sy = r["side"]
        # candles on both edges, staggered, every ~7 m
        if j % 4 == 0 and 6 < j < len(rahmen) - 2:
            for side in (1, -1):
                if (j // 4 + (side > 0)) % 2:
                    continue
                d = r["half"] - rng.uniform(1.2, 2.2)
                cx, cy = x + sx * side * d, y + sy * side * d
                kerzen(cx, cy, ground(cx, cy, z), f, licht=True, staerke=1.1)
        # the skin of hands on the high wall
        if j % 22 == 11:
            side = r["hoch"]
            d = r["half"] + 0.4
            hx, hy = x + sx * side * d, y + sy * side * d
            teil("Haendewand", hx, hy, z - 0.2, f, yaw=math.degrees(math.atan2(-sy * side, -sx * side)), scale=(1.0, 1.0, 1.2))
            light(x + sx * side * (d - 2.0), y + sy * side * (d - 2.0), z + 3.5, f, "Glut hinter der Haut", (1.0, 0.1, 0.06), 220.0, 9.0,
                  puls=True)
        # curtains of threads across the way, so one walks through them
        if j % 34 == 20 and j < len(rahmen) - 30:
            yaw = math.degrees(math.atan2(r["t"][1], r["t"][0]))
            teil("Fadenvorhang", x, y, z + 18.5, f, yaw=yaw, scale=(1.0, r["half"] * 2.2 / 16.0, 0.72))
        # torn valve cusps hanging at the high wall where the way opens into the chamber (never between camera and players)
        if j in (len(rahmen) - 14, len(rahmen) - 5):
            side = r["hoch"]
            d = r["half"] - 1.0
            teil("Klappe", x + sx * side * d, y + sy * side * d, z + 1.5, f,
                 yaw=math.degrees(math.atan2(-sy * side, -sx * side)) + rng.uniform(-10, 10), scale=(0.6, 0.55, 0.75))
        # places for enemies on the way down (dark demons and shapes, not decided yet)
        if j % 18 == 16 and j < len(rahmen) - 10:
            t = spawn(unreal.TargetPoint, P(x, y, z + 0.5), "Herz/Spiel", "Gegnerplatz")
            t.set_editor_property("tags", [unreal.Name("VaelHerzGegner")])
        # a red glow along the vessel, beating
        if j % 14 == 7:
            light(x, y, z + 9.0, f, "Aortaglut", (1.0, 0.03, 0.06), 1200.0, 26.0, puls=True)


def baue_regionen():
    f = "Herz/Spiel"
    indoor = spawn(unreal.VaelIndoorLevel, P(0, 0, 5), f, "Innenraum")
    indoor.set_editor_property("place_name", unreal.Text("Das Herz"))
    xs = [p[0] for p in AORTA]
    ys = [p[1] for p in AORTA]
    for name, cx, cy, ex, ey, corruption, prio in (
            ("Das Herz", 0.0, 0.0, RX + 8, RY + 8, 1.0, 2),
            ("Der Abstieg", (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, (max(xs) - min(xs)) / 2 + 15, (max(ys) - min(ys)) / 2 + 15,
             0.85, 1)):
        region = spawn(unreal.VaelRegion, P(cx, cy, 0.0), f, "Region " + name)
        region.set_editor_property("region_name", unreal.Text(name))
        region.set_editor_property("start_weather", unreal.VaelWeather.CLEAR)
        region.set_editor_property("available_weathers", [unreal.VaelWeather.CLEAR])
        region.set_editor_property("changing_weather", False)
        region.set_editor_property("start_corruption", corruption)
        region.set_editor_property("priority", prio)
        region.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector(ex * M, ey * M, 6000.0))


# ================================================================ into L_Vael

def spiegel(world, versatz):
    """The mirror portal (H10), north-east of the pool, facing her; set after the instancing so it stays one actor with its tag"""
    f = "Herz/Spiegel"
    a = math.radians(45.0)
    x, y = math.cos(a) * 33.0, math.sin(a) * 33.0
    z = ground(x, y, boden_hoehe(x, y), versatz)
    loc = unreal.Vector(x * M + versatz.x, y * M + versatz.y, z * M + versatz.z - 10.0)
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(0, 0, 225.0))
    actor.static_mesh_component.set_static_mesh(mesh("Spiegel_mit_Stufen"))
    actor.set_actor_scale3d(unreal.Vector(1.2, 1.2, 1.2))
    actor.set_actor_label("Spiegel (Tor in ihre Erinnerung)")
    actor.set_folder_path(ORDNER + "/" + f)
    actor.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelHerzPortal")])
    licht = editor.spawn_actor_from_class(unreal.PointLight, unreal.Vector(loc.x - 450.0, loc.y - 450.0, loc.z + 450.0), unreal.Rotator(0, 0, 0))
    licht.light_component.set_editor_property("intensity", 500.0)
    licht.light_component.set_light_color(unreal.LinearColor(1.0, 0.3, 0.2, 1.0))
    licht.light_component.set_editor_property("attenuation_radius", 1400.0)
    licht.light_component.set_editor_property("cast_shadows", False)
    licht.set_actor_label("Licht auf dem Spiegel")
    licht.set_folder_path(ORDNER + "/" + f)
    licht.set_editor_property("tags", [unreal.Name(TAG)])
    punkt = editor.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(loc.x - 600.0, loc.y - 600.0, loc.z + 100.0), unreal.Rotator(0, 0, 0))
    punkt.set_actor_label("VaelHerzPortal")
    punkt.set_folder_path(ORDNER + "/" + f)
    punkt.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("VaelHerzPortal")])
    # a crowd of candles about it, as in H10 (in the world as single actors; few)
    for k in range(14):
        b = a + math.radians(rng.uniform(-35, 35))
        r = rng.uniform(26.0, 31.0) if k < 8 else rng.uniform(34.0, 38.0)
        cx, cy = math.cos(b) * r, math.sin(b) * r
        cz = ground(cx, cy, boden_hoehe(cx, cy), versatz)
        name = rng.choice(KERZEN_WAHL[rng.choice(("Kerzen_B", "Kerzen_C"))])
        c = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx * M + versatz.x, cy * M + versatz.y, cz * M + versatz.z),
                                          unreal.Rotator(0, 0, rng.uniform(0, 360)))
        c.static_mesh_component.set_static_mesh(mesh(name))
        c.static_mesh_component.set_collision_profile_name("NoCollision")
        c.set_actor_label("Spiegelkerzen")
        c.set_folder_path(ORDNER + "/" + f)
        c.set_editor_property("tags", [unreal.Name(TAG)])
        if k % 2 == 0:
            l = editor.spawn_actor_from_class(unreal.VaelFireLight, unreal.Vector(cx * M + versatz.x, cy * M + versatz.y,
                                                                                cz * M + versatz.z + (KERZEN_HOEHE[name] + 0.3) * M),
                                              unreal.Rotator(0, 0, 0))
            l.set_editor_property("base_intensity", 110.0)
            pl = l.get_component_by_class(unreal.PointLightComponent)
            pl.set_light_color(unreal.LinearColor(1.0, 0.42, 0.2, 1.0))
            pl.set_editor_property("attenuation_radius", 1100.0)
            pl.set_editor_property("cast_shadows", False)
            l.set_actor_label("Kerzenschein")
            l.set_folder_path(ORDNER + "/" + f)
            l.set_editor_property("tags", [unreal.Name(TAG)])


def abgrund_im_schacht(world):
    """The edge of the abyss in the cave Tiefster Schacht (Eisenschlund), read from its plan (Scripts/Data/Hoehlen): the abyss cell
    nearest the cave's way in, with floor beside it. The cave's region box is centred on its grid (BuildHoehle: cell (r, c) at
    ((H-1-r) * 4 m, c * 4 m)); the invisible abyss blockers there became instances, so they cannot be found by name"""
    region = None
    for a in editor.get_all_level_actors():
        if isinstance(a, unreal.VaelRegion) and a.get_actor_label() == "Region Tiefster Schacht":
            region = a
            break
    if region is None:
        return None
    d = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Hoehlen", "TiefsterSchacht.json"), encoding="utf-8"))
    g = d["grundriss"]
    S = d["zelle_m"] * M
    H, W = len(g), len(g[0])
    c = region.get_actor_location()
    ox, oy = c.x - (H - 1) * S / 2.0, c.y - (W - 1) * S / 2.0
    pos = lambda r, k: unreal.Vector(ox + (H - 1 - r) * S, oy + k * S, c.z)
    best = None
    for r in range(H):
        for k in range(W):
            if g[r][k] != "X" or r + 1 >= H or g[r + 1][k] not in ".RZGC":
                continue
            if best is None or r > best[0] or (r == best[0] and abs(k - W / 2) < abs(best[1] - W / 2)):
                best = (r, k)
    if best is None:
        return None
    r, k = best
    log("Tiefster Schacht: Abgrundrand bei Zelle {} / {}".format(r, k))
    return pos(r, k), pos(r + 1, k)


def eingaenge(world, versatz, ankunft):
    rand = abgrund_im_schacht(world)
    if rand is None:
        log("HINWEIS: Abgrund im Tiefsten Schacht nicht gefunden, kein Eingang gesetzt")
        return
    abgrund, kante = rand
    mouth = editor.spawn_actor_from_class(unreal.VaelCaveEntrance, unreal.Vector(abgrund.x, abgrund.y, kante.z + 120.0), unreal.Rotator(0, 0, 0))
    mouth.set_actor_label("Abstieg ins Herz")
    mouth.set_folder_path(ORDNER + "/Herz/Eingang")
    mouth.set_editor_property("tags", [unreal.Name(TAG)])
    mouth.set_editor_property("bInLevel", True)
    mouth.set_editor_property("destination", ankunft)
    mouth.set_editor_property("mouth_radius", 300.0)
    mouth.set_editor_property("message", unreal.Text("Unter dem Abgrund schlägt etwas."))
    mouth.set_editor_property("hint_radius", 900.0)
    mouth.set_editor_property("hint", unreal.Text("Hinabsteigen"))
    mouth.set_editor_property("required_flag", unreal.Name("Herz.Aorta"))
    mouth.set_editor_property("locked_hint", unreal.Text("Tief unten pocht es. Noch trägt dich nichts hinab."))
    # the way back up: at the top of the Aorta, in front of the skin
    tx, ty = AORTA[1][0] - AORTA[0][0], AORTA[1][1] - AORTA[0][1]
    n = math.hypot(tx, ty)
    x, y, z = AORTA[2]
    back = editor.spawn_actor_from_class(unreal.VaelCaveEntrance,
                                         unreal.Vector(x * M + versatz.x, y * M + versatz.y, z * M + versatz.z + 120.0), unreal.Rotator(0, 0, 0))
    back.set_actor_label("Aufstieg in den Tiefsten Schacht")
    back.set_folder_path(ORDNER + "/Herz/Eingang")
    back.set_editor_property("tags", [unreal.Name(TAG)])
    back.set_editor_property("bInLevel", True)
    back.set_editor_property("destination", unreal.Vector(kante.x, kante.y, kante.z + 100.0))
    back.set_editor_property("message", unreal.Text("Tiefster Schacht"))
    back.set_editor_property("hint_radius", 700.0)
    back.set_editor_property("hint", unreal.Text("Hinaufsteigen"))
    log("Eingang am Abgrund {:.0f} / {:.0f} / {:.0f} m, Rand {:.0f} / {:.0f} / {:.0f} m".format(
        abgrund.x / M, abgrund.y / M, kante.z / M, kante.x / M, kante.y / M, kante.z / M))


def dach_hoeher(versatz):
    """vael_einbau sets the roof 45 m above the place; the Aorta climbs 26 m and the camera stands up to 32 m above the players,
    so the roof goes up to 100 m above the chamber floor"""
    for a in editor.get_all_level_actors():
        if a.get_actor_label() == "Dach Herz":
            loc = a.get_actor_location()
            a.set_actor_location(unreal.Vector(loc.x, loc.y, versatz.z + 10000.0), False, True)
            s = a.get_actor_scale3d()
            a.set_actor_scale3d(unreal.Vector(s.x * 2.0, s.y * 2.0, s.z))


def nachbarn_pruefen(world, versatz):
    """Nothing else may stand where the heart goes"""
    lo = (versatz.x - 30000.0, versatz.y - 30000.0)
    hi = (versatz.x + 10000.0, versatz.y + 10000.0)
    n = 0
    for a in editor.get_all_level_actors():
        if unreal.Name(TAG) in a.get_editor_property("tags") or isinstance(a, (unreal.Landscape, unreal.LandscapeProxy)):
            continue
        p = a.get_actor_location()
        if lo[0] < p.x < hi[0] and lo[1] < p.y < hi[1] and versatz.z - 3000.0 < p.z < versatz.z + 8000.0:
            n += 1
            if n <= 5:
                log("HINWEIS fremder Actor im Herz: {} bei {:.0f} / {:.0f} / {:.0f} m".format(a.get_actor_label(), p.x / M, p.y / M, p.z / M))
    log("{} fremde Actors im Platz des Herzens".format(n))


def main():
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    baue_schalen()
    rahmen = aorta_rahmen()
    baue_regionen()
    baue_muskeln()
    baue_vorhaenge()
    baue_tuecher()
    baue_kerzen_kammer()
    baue_aorta(rahmen)
    baue_licht()
    baue_luft()
    log("Platzhöhen per Strahl: {} getroffen, {} geschätzt".format(fehl[0], fehl[1]))
    log("gebaut: {}".format(counts))
    world, versatz, ankunft, neu = vael_einbau.einbauen("Herz", TAG, ORDNER, belichtung=0.0, instanzen=True)
    dach_hoeher(versatz)
    spiegel(world, versatz)
    eingaenge(world, versatz, ankunft)
    nachbarn_pruefen(world, versatz)
    vael_einbau.speichern(world)
    log("fertig")


main()
