"""
Reste der alten Akademie in der ganzen Sturmzinnen-Region (Boris 04.12.2026 mittags: "die Steinoptik ... können wir gerne ausbauen,
vielleicht können wir aus dieser Steinoptik die gesamte Region bauen"). Meine Idee dazu: Die Akademie war einmal größer als der
Turm am Auge. Überall in den Bergen stehen ihre Außenposten, Kapellen und Wegschreine, heute eingestürzt und verschneit. Alles aus
denselben Teilen: die vier Tripo-Stücke der zweiten Runde, die Bausteine aus der zerlegten Kuppel und der Gotik-Baukasten.

  Sturmglocken      die Glockenkapelle (Tripo-Fassade mit Rosette)
  Wetterwarte       ein Turmgeschoss mit Schuppenhelm (Tripo-Turmhelm) auf einem Sockel
  Ordenswache       Arkadenrest mit Eckpfeiler (Kuppel-Bausteine), daneben eine abgebrochene Fensterwand
  Frostspat-Bruch   Kapellenruine (Tripo)
  Doppeluhu-Horste  Kapellenruine (Tripo), höher und vereister
  Zahnreihe         Eckpfeiler mit Fiale und Trümmer
  Archiv im Fels    Arkade vor dem Fels
  Lager             je ein Wegschrein (Fiale auf Sockel) mit Mauerrest
  Hauptweg          alle ~280 m ein Wegschrein neben dem Weg

Je Ort sucht das Skript eine flache Stelle 32-70 m vom Ortsmittelpunkt (außerhalb des freien Platzes), weg von Wegen,
und dreht die Front zum Ort. Tag VaelSZReste, Ordner Sturmzinnen/Akademie-Reste; ein neuer Lauf ersetzt nur das.
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/PlaceAkademieReste.py
"""
import array
import json
import math
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
PARTS = "/Game/Vael/Welt/Akademie/Teile/SM_GA_"
MATS = "/Game/Vael/Welt/Akademie/Materialien/"
TAG = "VaelSZReste"
FOLDER = "Sturmzinnen/Akademie-Reste"
M = 100.0

D = json.load(open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8"))
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
heights = array.array("H")
heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
rng = random.Random(1204)
counts = {}
_meshes = {}
PATH_PTS = [(p[0], p[1]) for w in D["wege"] for p in w["points"]]


def log(text):
    unreal.log_warning("[AkademieReste] " + text)


def ground(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def rough(x, y, r):
    """größter Höhenunterschied im Umkreis r: so flach muss der Bauplatz sein"""
    hs = [ground(x + math.cos(a) * rr, y + math.sin(a) * rr) for a in [i * math.pi / 4 for i in range(8)] for rr in (r * 0.5, r)]
    hs.append(ground(x, y))
    return max(hs) - min(hs), min(hs)


def path_dist(x, y):
    return min(math.hypot(x - px, y - py) for px, py in PATH_PTS)


def mesh(name):
    if name not in _meshes:
        _meshes[name] = unreal.load_asset(PARTS + name)
        if _meshes[name] is None:
            log("fehlt: SM_GA_" + name)
    return _meshes[name]


def unit():
    box = mesh("Wand").get_bounding_box()
    return (box.max.x - box.min.x) / 4.0


def part(name, x, y, z, face_deg, group, label, scale=1.0, tilt=(0.0, 0.0)):
    """face_deg: Richtung (Weltgrad), in die die Front (-Y der Teile) schaut"""
    m = mesh(name)
    if m is None:
        return None
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z * M),
                                          unreal.Rotator(tilt[1], tilt[0], face_deg + 90.0))
    actor.static_mesh_component.set_static_mesh(m)
    k = M / UNIT * scale
    actor.set_actor_scale3d(unreal.Vector(k, k, k))
    actor.set_folder_path(FOLDER + "/" + group)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    counts[group] = counts.get(group, 0) + 1
    return actor


def sockel(x, y, z, size, face_deg, group):
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, (z - size[2] / 2) * M),
                                          unreal.Rotator(0, 0, face_deg + 90.0))
    actor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube.Cube"))
    actor.static_mesh_component.set_material(0, unreal.load_asset(MATS + "MI_GA_Stein"))
    actor.set_actor_scale3d(unreal.Vector(*size))
    actor.set_folder_path(FOLDER + "/" + group)
    actor.set_actor_label("Sockel")
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    return actor


def spot(cx, cy, r0, r1, size, max_rough):
    """flache Stelle im Ring r0..r1 um (cx, cy), weg von Wegen; gibt (x, y, z, Blick zum Mittelpunkt) oder None"""
    best = None
    for i in range(160):
        a = rng.uniform(0, 2 * math.pi)
        r = rng.uniform(r0, r1)
        x, y = cx + math.cos(a) * r, cy + math.sin(a) * r
        if not (X0 + 30 < x < X0 + (NX - 1) * STEP - 30 and Y0 + 30 < y < Y0 + (NY - 1) * STEP - 30):
            continue
        if ground(x, y) < 5.0 or path_dist(x, y) < size * 0.6 + 8.0:
            continue
        d, low = rough(x, y, size * 0.6)
        if d > max_rough:
            continue
        if best is None or d < best[0]:
            best = (d, x, y, low)
    if best is None:
        return None
    _, x, y, low = best
    return x, y, low, math.degrees(math.atan2(cy - y, cx - x))


def truemmer(x, y, n, group):
    for _ in range(n):
        tx, ty = x + rng.uniform(-7, 7), y + rng.uniform(-7, 7)
        part(rng.choice(("Truemmer_A", "Truemmer_B")), tx, ty, ground(tx, ty) - 0.3, rng.uniform(0, 360), group, "Trümmer",
             scale=rng.uniform(0.35, 0.6))


def schrein(x, y, z, face, group):
    """Wegschrein: Fiale (Kuppel-Baustein) auf einem Sockel, daneben ein Mauerrest"""
    sockel(x, y, z + 0.6, (1.6, 1.6, 1.6), face, group)
    part("PM_Fiale", x, y, z + 0.6, face, group, "Wegschrein (Fiale)")
    rx, ry = x + math.cos(math.radians(face + 90)) * 3.5, y + math.sin(math.radians(face + 90)) * 3.5
    part("Wand_Bruch", rx, ry, ground(rx, ry) - 0.5, face, group, "Mauerrest", scale=0.6)


def orte():
    o = D["orte"]
    plan = [
        ("Sturmglocken", "Prunk_Fassade", 14.0, "Glockenkapelle (Tripo)"),
        ("Wetterwarte", "Prunk_Turmhelm", 9.0, "Wetterwarte (Tripo-Turmhelm)"),
        ("Frostspat-Bruch", "Prunk_Ruine", 11.0, "Kapellenruine (Tripo)"),
        ("Doppeluhu-Horste", "Prunk_Ruine", 11.0, "Kapellenruine oben (Tripo)"),
        ("Ordenswache", "PM_Arkade", 9.0, "Arkadenrest (Kuppel-Baustein)"),
        ("Archiv im Fels", "PM_Arkade", 9.0, "Arkade vor dem Archiv (Kuppel-Baustein)"),
        ("Zahnreihe", "PM_Ecke", 5.0, "Eckpfeiler mit Fiale (Kuppel-Baustein)"),
    ]
    for ort, name, size, label in plan:
        p = o.get(ort)
        if not p:
            log("Ort fehlt: " + ort)
            continue
        s = spot(p["x"], p["y"], 32.0, 70.0, size, 3.5) or spot(p["x"], p["y"], 30.0, 90.0, size, 6.0)
        if s is None:
            log("kein Platz bei " + ort)
            continue
        x, y, z, face = s
        group = ort
        if name == "Prunk_Turmhelm":                  # Turmgeschoss auf einen 5-m-Sockel aus Baukastenwänden
            sockel(x, y, z + 5.0, (8.2, 8.2, 6.0), face, group)
            part(name, x, y, z + 5.0, face, group, label)
        else:
            part(name, x, y, z - 0.4, face, group, label)
        if name == "PM_Arkade":
            ex, ey = x + math.cos(math.radians(face - 90)) * 5.8, y + math.sin(math.radians(face - 90)) * 5.8
            part("PM_Ecke", ex, ey, ground(ex, ey) - 0.4, face, group, "Eckpfeiler (Kuppel-Baustein)")
            if ort == "Ordenswache":
                wx, wy = x + math.cos(math.radians(face + 90)) * 6.0, y + math.sin(math.radians(face + 90)) * 6.0
                part("Wand_Fenster_Bruch", wx, wy, ground(wx, wy) - 0.4, face, group, "Abgebrochene Fensterwand")
        truemmer(x, y, 3, group)
        log("{}: {} bei {:.0f}/{:.0f}, {:.1f} m".format(ort, name, x, y, z))


def lager():
    for name, p in D["lager"].items():
        if "Akademie" in name:
            continue
        s = spot(p["x"], p["y"], 44.0, 70.0, 4.0, 2.0)
        if s:
            schrein(s[0], s[1], s[2], s[3], "Wegschreine")


def hauptweg():
    for w in D["wege"]:
        if w.get("kind") != "haupt":
            continue
        pts = w["points"]
        run = 0.0
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            seg = math.hypot(bx - ax, by - ay)
            run += seg
            if run < 280.0 or seg < 0.1:
                continue
            run = 0.0
            side = rng.choice((-1, 1))
            nx, ny = -(by - ay) / seg * side, (bx - ax) / seg * side
            x, y = bx + nx * 9.0, by + ny * 9.0
            d, low = rough(x, y, 2.0)
            if d > 2.0 or ground(x, y) < 5.0:
                continue
            schrein(x, y, low, math.degrees(math.atan2(-ny, -nx)), "Wegschreine")


def main():
    global UNIT
    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))
    old = [a for a in editor.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        editor.destroy_actor(actor)
    UNIT = unit()
    orte()
    lager()
    hauptweg()
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {} ({} alte entfernt)".format(counts, len(old)))


UNIT = 100.0
main()
