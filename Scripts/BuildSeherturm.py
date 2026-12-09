# Baut den Seherturm der alten Akademie (Sturmzinnen, im Auge) in L_Vael, neben dem Land: sieben Etagen nach oben bis zum
# Relikt (Boris 03.12.2026: wie Dungeons in Diablo, eine Etage nach der anderen; erst Grundrisse und Platzhalter, ausgefüllt wird
# später). Plan: Docs/Akademie_Seherturm_Plan.md.
#
# - Grundrisse: Scripts/Data/Seherturm/Etage_<0..6>.json, 4 m je Zelle, oben ist Norden (+X), Legende in jeder Datei
# - alle sieben Etagen 400 m nebeneinander, südlich des Landes (Ort: Scripts/Data/Welt/Innenraeume.json, Einbau: vael_einbau.py,
#   seit 09.12.2026; vorher das eigene Level L_Seherturm mit Ladebild): Turmtor, Treppen und Ausgang springen ohne Laden
#   (AVaelCaveEntrance mit bInLevel, wie die Höhlen des Eisenschlunds)
# - Platzhalter aus Grundformen und Blockout-Materialien: Boden, Mauern (zur Kamera hin niedrig), Säulen, Regale, Kanzeln,
#   Altar, Beichtstühle, Tore, Schutt, Breschen, Feuerbecken mit Licht, das Relikt; Gegnerplätze als TargetPoints
#   (Tag VaelSeherturmGegner, Boss: VaelSeherturmBoss)
# - je Etage eine Region (Name oben rechts), Innenraum (AVaelIndoorLevel: keine Sonne, kein Wetter), Ankunft am Tor
# - der Eingang am Turmtor in der Welt (Ort aus Scripts/Data/Welt/SZ_Orte.json); alles trägt den Tag VaelSeherturm
#
# Mit geschlossenem Editor:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildSeherturm.py" -AllowCommandletRendering -unattended -nosplash

import json
import math
import os
import random

import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vael_einbau  # noqa: E402

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA = os.path.join(PROJECT, "Scripts", "Data", "Seherturm")
WELT = os.path.join(PROJECT, "Scripts", "Data", "Welt")
LEVEL_NAME = "L_Seherturm"     # Tag der Regionen (AVaelIndoorLevel::PlaceKeyAt)
WORLD = "/Game/Vael/Maps/L_Vael"
BLOCKOUT = "/Game/Vael/Maps/Blockout"
TAG = "VaelSeherturm"
M = 100.0
S = 400.0                   # Zelle (cm)
ABSTAND = 40000.0           # Etagen liegen 400 m nebeneinander nach Norden
WAND_HOCH, WAND_NIEDRIG = 600.0, 120.0

CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
CYLINDER = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
CONE = unreal.load_asset("/Engine/BasicShapes/Cone.Cone")
SPHERE = unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
rng = random.Random(2312)
counts = {}


def log(message):
    unreal.log_warning("[BuildSeherturm] " + message)


def mat(name):
    return unreal.load_asset("{}/MI_Blockout_{}".format(BLOCKOUT, name))


def spawn(cls, location, folder, label, yaw=0.0, pitch=0.0):
    actor = editor.spawn_actor_from_class(cls, location, unreal.Rotator(0.0, pitch, yaw))
    actor.set_folder_path(folder)
    actor.set_actor_label(label)
    key = folder.split("/")[-1]
    counts[key] = counts.get(key, 0) + 1
    return actor


def box(mesh, material, x, y, z, size, folder, label, yaw=0.0, collision=True, pitch=0.0):
    """Grundform, Größe in cm, z = Unterkante"""
    actor = spawn(unreal.StaticMeshActor, unreal.Vector(x, y, z + size[2] * 0.5), folder, label, yaw, pitch)
    c = actor.static_mesh_component
    c.set_static_mesh(mesh)
    if material is not None:
        c.set_material(0, material)
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    if not collision:
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return actor


def light(x, y, z, folder, label, colour, intensity, radius, shadows=False):
    actor = spawn(unreal.PointLight, unreal.Vector(x, y, z), folder, label)
    c = actor.light_component
    c.set_editor_property("intensity", intensity)
    c.set_light_color(unreal.LinearColor(colour[0], colour[1], colour[2], 1.0))
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("cast_shadows", shadows)
    return actor


PARTS = "/Game/Vael/Welt/Akademie/Teile/SM_GA_"
MATS = "/Game/Vael/Welt/Akademie/Materialien/"
_teile = {}
_einheit = []
_innen = {}


def teil_mesh(name):
    if name not in _teile:
        _teile[name] = unreal.load_asset(PARTS + name)
        if _teile[name] is None:
            log("Baukastenteil fehlt: " + name)
    return _teile[name]


def einheit():
    """Maßstab der Baukastenteile (die Wand ist 4 m breit)"""
    if not _einheit:
        b = teil_mesh("Wand").get_bounding_box()
        _einheit.append((b.max.x - b.min.x) / 4.0)
    return _einheit[0]


def teil(name, x, y, z, yaw, folder, label=None, scale=(1.0, 1.0, 1.0), collision=True, slots=None, pitch=0.0):
    """Teil des Gotik-Baukastens (Nachtziel D, 04.12.2026): x/y/z in cm, Vorderseite des Teils zeigt nach yaw - 90"""
    actor = spawn(unreal.StaticMeshActor, unreal.Vector(x, y, z), folder, label or name, yaw, pitch)
    c = actor.static_mesh_component
    c.set_static_mesh(teil_mesh(name))
    k = 100.0 / einheit()
    actor.set_actor_scale3d(unreal.Vector(scale[0] * k, scale[1] * k, scale[2] * k))
    # innen kein Schnee: je Slot die Innen-Fassung des Materials, wenn es eine gibt
    for index, static_material in enumerate(teil_mesh(name).get_editor_property("static_materials")):
        slot = str(static_material.get_editor_property("material_slot_name")).split(".")[0]
        if slots and slot in slots:
            c.set_material(index, unreal.load_asset(MATS + slots[slot]))
            continue
        current = static_material.get_editor_property("material_interface")
        if current is not None:
            innen = MATS + current.get_name() + "_Innen"
            if innen not in _innen:
                _innen[innen] = unreal.load_asset(innen) if assets.does_asset_exist(innen) else None
            if _innen[innen] is not None:
                c.set_material(index, _innen[innen])
    if not collision:
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return actor


def lichtstrahl(x, y, z, yaw, folder):
    """Kühles Licht fällt schräg durch ein hohes Fenster in die Halle (sichtbar im Volumennebel)"""
    actor = spawn(unreal.SpotLight, unreal.Vector(x, y, z), folder, "Lichtstrahl", yaw, -48.0)
    c = actor.light_component
    c.set_editor_property("intensity", 1400.0)
    c.set_light_color(unreal.LinearColor(0.72, 0.82, 1.0, 1.0))
    c.set_editor_property("attenuation_radius", 1500.0)
    c.set_editor_property("inner_cone_angle", 6.0)
    c.set_editor_property("outer_cone_angle", 16.0)
    c.set_editor_property("cast_shadows", False)
    c.set_editor_property("volumetric_scattering_intensity", 6.0)
    return actor


def lade_etagen():
    etagen = []
    i = 0
    while os.path.exists(os.path.join(DATA, "Etage_{}.json".format(i))):
        etagen.append(json.load(open(os.path.join(DATA, "Etage_{}.json".format(i)), encoding="utf-8")))
        i += 1
    return etagen


class Etage:
    def __init__(self, d):
        self.d = d
        self.n = d["etage"]
        self.g = d["grundriss"]
        self.h, self.w = len(self.g), len(self.g[0])
        self.ox = self.n * ABSTAND

    def ch(self, r, c):
        return self.g[r][c] if 0 <= r < self.h and 0 <= c < self.w else "#"

    def begehbar(self, r, c):
        return self.ch(r, c) not in "#W*"

    def pos(self, r, c):
        return self.ox + (self.h - 1 - r) * S, c * S

    def finde(self, zeichen):
        return [(r, c) for r in range(self.h) for c in range(self.w) if self.g[r][c] == zeichen]

    def ankunft(self, r, c):
        """Ein begehbarer Platz zwei Zellen von einer Treppe weg, zur Mitte hin (sonst nähme der Mund gleich wieder mit)"""
        mr, mc = self.h // 2, self.w // 2
        best = None
        for dr in range(-3, 4):
            for dc in range(-3, 4):
                rr, cc = r + dr, c + dc
                if abs(dr) + abs(dc) < 2 or not self.begehbar(rr, cc) or self.ch(rr, cc) in "UDET":
                    continue
                score = abs(abs(dr) + abs(dc) - 2) * 10 + math.hypot(rr - mr, cc - mc) * 0.1
                if best is None or score < best[0]:
                    best = (score, rr, cc)
        x, y = self.pos(best[1], best[2])
        return x, y


# Kameraseite: die Spielkamera schaut von Südwesten; Mauern nach Süden (Reihe + 1) und Westen (Spalte - 1) bleiben niedrig
KANTEN = {(1, 0): ("sued", True), (-1, 0): ("nord", False), (0, -1): ("west", True), (0, 1): ("ost", False)}


def baue_etage(e, alle, welt_tor):
    folder = "Etage {} {}".format(e.n, e.d["titel"])
    stone, akademie, holz, order, nid, wasser, dunkel, dach = (mat("Stone"), mat("Akademie"), mat("Holz"), mat("Order"), mat("Nid"),
                                                                 mat("Water"), mat("Dunkel"), mat("Dach_Blau"))
    # Sockel unter der ganzen Etage: nichts fällt durch eine Lücke ins Leere
    box(CUBE, dunkel, e.ox + (e.h - 1) * S / 2, (e.w - 1) * S / 2, -260.0, ((e.h + 2) * S, (e.w + 2) * S, 200.0), folder + "/Boden", "Sockel")
    region = spawn(unreal.VaelRegion, unreal.Vector(e.ox + (e.h - 1) * S / 2, (e.w - 1) * S / 2, 0.0), folder, "Region " + e.d["titel"])
    region.set_editor_property("region_name", unreal.Text("Seherturm · " + e.d["titel"]))
    region.set_editor_property("start_weather", unreal.VaelWeather.CLEAR)
    region.set_editor_property("available_weathers", [unreal.VaelWeather.CLEAR])
    region.set_editor_property("changing_weather", False)
    region.set_editor_property("tags", [unreal.Name(LEVEL_NAME), unreal.Name("Etage_{}".format(e.n))])
    region.get_component_by_class(unreal.BoxComponent).set_box_extent(unreal.Vector((e.h + 2) * S / 2, (e.w + 2) * S / 2, 5000.0))

    for r in range(e.h):
        for c in range(e.w):
            ch = e.g[r][c]
            if not e.begehbar(r, c):
                continue
            x, y = e.pos(r, c)
            if ch == "~":
                box(CUBE, wasser, x, y, -60.0, (S, S, 40.0), folder + "/Boden", "Grabenwasser")
            else:
                teil("Boden", x, y, 0.0, 0.0, folder + "/Boden", "Boden", slots={"Dunkel": "MI_GA_Platten_Dunkel_Innen"})
            # Mauern an jeder Kante zu Mauer, außen oder Bresche
            for (dr, dc), (seite, kamera) in KANTEN.items():
                nb = e.ch(r + dr, c + dc)
                if nb not in "#W*":
                    continue
                hoch = WAND_NIEDRIG if kamera else WAND_HOCH
                wx, wy = x - dr * S / 2, y + dc * S / 2
                size = (40.0, S + 40.0, hoch) if dr else (S + 40.0, 40.0, hoch)
                if nb == "*":
                    # Bresche: keine Mauer, nur eine unsichtbare Sperre; kaltes Sturmlicht fällt herein
                    sperre = box(CUBE, None, wx, wy, 0.0, (size[0], size[1], 300.0), folder + "/Mauern", "Bresche (Sperre)")
                    sperre.static_mesh_component.set_editor_property("visible", False)
                    sperre.set_actor_hidden_in_game(True)
                    light(wx, wy, 350.0, folder + "/Licht", "Sturmlicht", (0.7, 0.8, 1.0), 900.0, 1600.0)
                    continue
                # Front des Teils zeigt in den Raum (weg vom Nachbarn): Nachbar Norden (+X) -> Raum nach -X
                innen = math.degrees(math.atan2(-dc, dr))
                if kamera:
                    teil("Wand_Niedrig", wx, wy, 0.0, innen + 90.0, folder + "/Mauern", "Mauer " + seite + " (niedrig)")
                elif nb == "#" and (r + c) % 2 == 0:
                    teil("Wand_Fenster", wx, wy, 0.0, innen + 90.0, folder + "/Mauern", "Fenstermauer " + seite, scale=(1.0, 1.0, 0.75),
                         slots={"Glas": "MI_GA_Glas_Blau"})
                    if (r * 7 + c * 3) % 4 == 0:
                        a = math.radians(innen)
                        lichtstrahl(wx + math.cos(a) * 40.0, wy + math.sin(a) * 40.0, 480.0, innen, folder + "/Licht")
                else:
                    teil("Wand", wx, wy, 0.0, innen + 90.0, folder + "/Mauern", "Mauer " + seite, scale=(1.0, 1.0, 0.75))
                    if nb == "#" and (r * 5 + c) % 5 == 0:
                        a = math.radians(innen)
                        teil("Banner", wx + math.cos(a) * 70.0, wy + math.sin(a) * 70.0, 540.0, innen + 90.0, folder + "/Einrichtung",
                             "Banner", collision=False)

            if ch == "P":
                teil("Saeule", x, y, 0.0, 0.0, folder + "/Bau", "Säule", scale=(1.15, 1.15, 0.75))
                if (r + c) % 2 == 0:
                    teil("Kerzenstaender", x + 130.0, y + 60.0, 0.0, 0.0, folder + "/Einrichtung", "Kerzenständer", collision=False)
                    light(x + 130.0, y + 60.0, 210.0, folder + "/Licht", "Kerzenschein", (1.0, 0.66, 0.36), 70.0, 700.0)
            elif ch == "X":
                for k in range(2):
                    teil(rng.choice(("Truemmer_A", "Truemmer_B")), x + rng.uniform(-80, 80), y + rng.uniform(-80, 80), -20.0, rng.uniform(0, 360),
                         folder + "/Bau", "Schutt", scale=(rng.uniform(0.9, 1.3),) * 3)
            elif ch == "S":
                # Regal: Reihen nebeneinander stehen quer, sonst längs; frei stehend Rücken an Rücken
                quer = e.ch(r, c - 1) == "S" or e.ch(r, c + 1) == "S"
                yaw = 90.0 if quer else 0.0
                a = math.radians(yaw + 90.0)
                for seite_ in (1, -1):
                    teil("Regal", x + math.cos(a) * 32.0 * seite_, y + math.sin(a) * 32.0 * seite_, 0.0, yaw + (0.0 if seite_ > 0 else 180.0),
                         folder + "/Einrichtung", "Bücherregal", scale=(1.05, 1.0, 0.95))
                if rng.random() < 0.35:
                    teil("Buecherstapel", x + rng.uniform(-150, 150), y + rng.uniform(-150, 150), 0.0, rng.uniform(0, 360),
                         folder + "/Einrichtung", "Bücherstapel", collision=False)
            elif ch == "K":
                teil("Kanzel", x, y, 0.0, 270.0, folder + "/Einrichtung", "Kanzel")
                for dy in (-220.0, 220.0):
                    teil("Lesepult", x - 160.0, y + dy, 0.0, 270.0, folder + "/Einrichtung", "Lesepult")
                for dy in (-150.0, 150.0):
                    teil("Kerzenstaender", x + 120.0, y + dy, 0.0, 0.0, folder + "/Einrichtung", "Kerzenständer", collision=False)
                light(x, y, 380.0, folder + "/Licht", "Kanzellicht", (1.0, 0.7, 0.4), 160.0, 1100.0, shadows=True)
            elif ch == "L":
                if e.n == 0:
                    box(CYLINDER, mat("Metall"), x, y, 0.0, (100.0, 100.0, 90.0), folder + "/Einrichtung", "Feuerbecken")
                    light(x, y, 220.0, folder + "/Licht", "Feuerschein", (1.0, 0.6, 0.3), 160.0, 1300.0, shadows=True)
                else:
                    for k in range(3):
                        a = k * 2.0 * math.pi / 3.0
                        teil("Kerzenstaender", x + math.cos(a) * 90.0, y + math.sin(a) * 90.0, 0.0, 0.0, folder + "/Einrichtung",
                             "Kerzenständer", collision=False)
                    light(x, y, 240.0, folder + "/Licht", "Kerzenschein", (1.0, 0.66, 0.36), 140.0, 1200.0, shadows=True)
            elif ch == "A":
                box(CUBE, order, x, y, 0.0, (300.0, 160.0, 110.0), folder + "/Einrichtung", "Altar")
                box(CYLINDER, nid, x, y, 110.0, (60.0, 60.0, 10.0), folder + "/Einrichtung", "Opferschale", collision=False)
                light(x, y, 180.0, folder + "/Licht", "Nidschein", (0.65, 0.3, 1.0), 150.0, 900.0)
            elif ch == "C":
                box(CUBE, holz, x, y, 0.0, (220.0, 220.0, 260.0), folder + "/Einrichtung", "Beichtstuhl")
            elif ch == "T":
                # Tor im Siegelring: zwei Pfosten und eine Siegelplatte (Platzhalter, keine Sperre)
                quer = e.begehbar(r - 1, c) and e.begehbar(r + 1, c)
                for s_ in (-1, 1):
                    px, py = (x, y + s_ * 170.0) if quer else (x + s_ * 170.0, y)
                    box(CUBE, akademie, px, py, 0.0, (60.0, 60.0, 400.0), folder + "/Bau", "Torpfosten")
                box(CUBE, nid, x, y, 0.0, (20.0, 280.0, 300.0) if quer else (280.0, 20.0, 300.0), folder + "/Bau", "Siegel (Platzhalter)",
                    collision=False)
            elif ch == "G":
                p = spawn(unreal.TargetPoint, unreal.Vector(x, y, 100.0), folder + "/Gegner", "Gegnerplatz ({})".format(e.d["orden"]))
                p.set_editor_property("tags", [unreal.Name("VaelSeherturmGegner"), unreal.Name("Etage_{}".format(e.n))])
            elif ch == "B":
                p = spawn(unreal.TargetPoint, unreal.Vector(x, y, 100.0), folder + "/Gegner", "Boss ({})".format(e.d["orden"]))
                p.set_editor_property("tags", [unreal.Name("VaelSeherturmBoss"), unreal.Name("Etage_{}".format(e.n))])
                for k in range(8):
                    a = k * math.pi / 4
                    box(CUBE, order, x + math.cos(a) * 600.0, y + math.sin(a) * 600.0, 0.0, (60.0, 60.0, 40.0), folder + "/Bau", "Bosskreis",
                        collision=False)
            elif ch == "R":
                box(CYLINDER, akademie, x, y, 0.0, (220.0, 220.0, 120.0), folder + "/Einrichtung", "Sockel des Relikts")
                # C3: das Relikt (Tripo-Augenlinse, 1,5 m) auf dem Sockel, die Linse zur Tür
                teil("Prunk_Relikt", x, y, 120.0, 0.0, folder + "/Einrichtung", "Relikt (Augenlinse)", collision=False)
                light(x, y, 260.0, folder + "/Licht", "Reliktschein", (0.6, 0.85, 1.0), 600.0, 2000.0, shadows=True)
            elif ch in "UD":
                ziel_n = e.n + (1 if ch == "U" else -1)
                ziel = next((z for z in alle if z.n == ziel_n), None)
                if ch == "U":
                    teil("Wendeltreppe", x, y, 0.0, 0.0, folder + "/Bau", "Wendeltreppe hinauf", scale=(0.9, 0.9, 0.75), collision=False)
                else:
                    box(CUBE, dunkel, x, y, -35.0, (300.0, 300.0, 40.0), folder + "/Bau", "Treppenschacht hinab", collision=False)
                if ziel is None:
                    continue
                gegen = ziel.finde("D" if ch == "U" else "U")
                if not gegen:
                    continue
                ax, ay = ziel.ankunft(*gegen[0])
                mund = spawn(unreal.VaelCaveEntrance, unreal.Vector(x, y, 120.0), folder + "/Spiel",
                             "Treppe {} ({})".format("hinauf" if ch == "U" else "hinab", ziel.d["titel"]))
                mund.set_editor_property("bInLevel", True)
                mund.set_editor_property("destination", unreal.Vector(ax, ay, 0.0))
                mund.set_editor_property("message", unreal.Text("Etage {} · {}".format(ziel.n, ziel.d["titel"])))
                mund.set_editor_property("mouth_radius", 160.0)
                mund.set_editor_property("hint_radius", 520.0)
                mund.set_editor_property("hint", unreal.Text("{}: {}".format("Hinauf" if ch == "U" else "Hinab", ziel.d["titel"])))
            elif ch == "E":
                teil("Tor", x - S / 2 + 30.0, y, 0.0, 90.0, folder + "/Bau", "Turmtor (innen)", scale=(0.62, 0.62, 0.62), collision=False)
                mund = spawn(unreal.VaelCaveEntrance, unreal.Vector(x - 150.0, y, 120.0), folder + "/Spiel", "Ausgang auf den Damm")
                mund.set_editor_property("return_place",
                                         unreal.Vector2D(welt_tor["draussen"][0] * M, welt_tor["draussen"][1] * M))
                mund.set_editor_property("message", unreal.Text("Das Auge"))
                mund.set_editor_property("hint_radius", 520.0)
                mund.set_editor_property("hint", unreal.Text("Hinaus auf den Damm"))
                sx, sy = e.ankunft(r, c)
                spawn(unreal.PlayerStart, unreal.Vector(sx, sy, 120.0), folder + "/Spiel", "Spielerstart")
                light(x + 200.0, y, 400.0, folder + "/Licht", "Tageslicht am Tor", (0.85, 0.9, 1.0), 500.0, 1800.0)

    # Teppichläufer vom Eingang (Tor oder Treppe hinab) zur Mitte, sturmblau mit Goldborte, zerschlissen
    for start in e.finde("E") + e.finde("D"):
        r, c = start
        r -= 1
        laenge = 0
        while e.ch(r, c) in ".GL~" and laenge < 14:
            if e.ch(r, c) != "~":
                x, y = e.pos(r, c)
                teil("Teppich", x, y, 2.0, 0.0, folder + "/Einrichtung", "Teppichläufer", scale=(1.0, 1.0, 1.0), collision=False)
            r -= 1
            laenge += 1
    # Bibliothek (Etage 1): drei Tripo-Regalwände mit Galerie, Wendeltreppe und Leiter an der Nordmauer (04.12. mittags);
    # Rücken an die Mauer (Norden = +X), Front nach Süden
    if e.n == 1:
        for r, c in ((1, 12), (2, 8), (2, 16)):
            x, y = e.pos(r, c)
            teil("Prunk_Bibliothek", x + S / 2 - 178.0, y, 0.0, 270.0, folder + "/Einrichtung", "Bibliothekswand (Tripo)")
    # Galerien an der Nordmauer (höher als die Bibliothek, die hat ihre eigene): schmale Holzböden mit Brüstung über den Regalen
    if e.n >= 2:
        n = 0
        for r in range(e.h):
            for c in range(e.w):
                if n >= 6 or e.ch(r, c) not in ".S" or e.ch(r - 1, c) != "#" or (c % 3) != 0:
                    continue
                x, y = e.pos(r, c)
                teil("Galerie", x + 55.0, y, 0.0, 270.0, folder + "/Einrichtung", "Galerie", scale=(1.0, 0.5, 0.75), collision=False)
                n += 1


def welt_tor():
    """Wo das Turmtor in L_Vael ist (wie BuildSturmzinnen: vom Turm zum Lager), und ein Platz davor auf dem Damm"""
    d = json.load(open(os.path.join(WELT, "SZ_Orte.json"), encoding="utf-8"))
    turm, lager, auge = d["orte"]["Seherturm"], d["lager"]["Akademie am Auge"], d["auge"]
    a = math.atan2(lager["y"] - turm["y"], lager["x"] - turm["x"])
    tr = auge["turm_radius"]
    tor = (turm["x"] + math.cos(a) * (tr + 2.5), turm["y"] + math.sin(a) * (tr + 2.5), turm["z"])
    draussen = (turm["x"] + math.cos(a) * (tr + 12.0), turm["y"] + math.sin(a) * (tr + 12.0))
    return {"tor": tor, "draussen": draussen}


def build_level(etagen, tor):
    # gebaut wird in einer leeren, ungespeicherten Karte; vael_einbau setzt das Ergebnis nach L_Vael
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    indoor = spawn(unreal.VaelIndoorLevel, unreal.Vector(0, 0, 500), "Spiel", "Innenraum")
    indoor.set_editor_property("place_name", unreal.Text("Seherturm"))
    alle = [Etage(d) for d in etagen]
    for e in alle:
        baue_etage(e, alle, tor)
    # Licht und Luft: ein kühles Grundlicht schräg von oben, dünner Nebel, Belichtung wie in den Höhlen
    moon = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 3000.0), "Licht", "Grundlicht von oben")
    moon.set_actor_rotation(unreal.Rotator(0.0, -62.0, 35.0), False)
    mc = moon.light_component
    mc.set_editor_property("intensity", 1.1)
    mc.set_editor_property("volumetric_scattering_intensity", 0.15)
    mc.set_light_color(unreal.LinearColor(0.75, 0.8, 0.95, 1.0))
    mc.set_editor_property("cast_shadows", True)
    moon.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0.0), "Licht", "Turmluft")
    f = fog.component
    f.set_editor_property("fog_density", 0.01)
    f.set_editor_property("enable_volumetric_fog", True)
    f.set_editor_property("volumetric_fog_scattering_distribution", 0.7)
    f.set_editor_property("volumetric_fog_extinction_scale", 0.6)
    f.set_editor_property("fog_height_falloff", 0.35)
    f.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.05, 0.055, 0.07, 1.0))
    post = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0.0), "Licht", "Nachbearbeitung")
    post.set_editor_property("unbound", True)
    settings = post.get_editor_property("settings")
    for key, value in (("auto_exposure_min_brightness", 0.0), ("auto_exposure_max_brightness", 0.0), ("auto_exposure_bias", 0.4),
                       ("bloom_intensity", 0.9), ("vignette_intensity", 0.5)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    post.set_editor_property("settings", settings)


def build_world_entrance(world, tor, ankunft, neu):
    """Der Eingang am Turmtor springt zur Ankunft in der Torhalle, der Ausgang der Torhalle zurück auf den Damm"""
    x, y, z = tor["tor"]
    mouth = editor.spawn_actor_from_class(unreal.VaelCaveEntrance, unreal.Vector(x * M, y * M, z * M + 120.0), unreal.Rotator(0, 0, 0))
    mouth.set_actor_label("Eingang Seherturm")
    mouth.set_folder_path("Sturmzinnen/Orte/Seherturm")
    mouth.set_editor_property("tags", [unreal.Name(TAG)])
    mouth.set_editor_property("bInLevel", True)
    mouth.set_editor_property("destination", ankunft)
    mouth.set_editor_property("message", unreal.Text("Seherturm · Torhalle"))
    mouth.set_editor_property("hint_radius", 700.0)
    mouth.set_editor_property("hint", unreal.Text("Seherturm betreten"))
    for actor in neu:
        if isinstance(actor, unreal.VaelCaveEntrance) and not actor.get_editor_property("bInLevel"):
            place = actor.get_editor_property("return_place")
            ground = vael_einbau.boden(world, place.x, place.y)
            actor.set_editor_property("bInLevel", True)
            actor.set_editor_property("destination", unreal.Vector(place.x, place.y, ground if ground is not None else z * M))
            actor.set_editor_property("target_level", unreal.Name("None"))
            log("Ausgang -> Damm {:.0f} / {:.0f} m, Boden {}".format(place.x / M, place.y / M, ground))
    log("Eingang in L_Vael bei {:.0f} / {:.0f} m, {:.1f} m".format(x, y, z))


def main():
    etagen = lade_etagen()
    tor = welt_tor()
    build_level(etagen, tor)
    world, versatz, ankunft, neu = vael_einbau.einbauen("Seherturm", TAG, "Sturmzinnen/Seherturm (innen)", instanzen=True)
    build_world_entrance(world, tor, ankunft, neu)
    vael_einbau.speichern(world)
    log("fertig: {} Etagen, {}".format(len(etagen), counts))


main()
