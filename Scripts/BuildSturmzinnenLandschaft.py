"""
Landschaft der Sturmzinnen nach dem Moodboard "Region 3" (Nachtziel B2-B5, 04.12.2026), ohne Fab-Pakete:

  B2 Felsnadeln an steilen Hängen, Steintreppen, wo Wege steil sind (Schluchten), Felsbrocken am Wegrand
  B3 Eisbögen in der Höhe (einer über dem Eispfad), gefrorener Wasserfall mit Eishöhle an der höchsten Wand nahe einem Weg,
     Eiszapfen an Abbruchkanten über 60 m
  B4 dunkler Schneewald in den Tälern (Gruppen), Felsbrocken und Schneewehen
  B5 zwei Landmarken: Brustkörbe aus riesigen gefrorenen Rippen mit Monolithen (leuchtende Runen)

Teile: Tools/Welt/sturmzinnen_felsen.py (Blender) -> Vael_Quellen/Sturmzinnen_Landschaft/export, Felstextur aus
Tools/Welt/sturmzinnen_texturen.py. Material: M_Akademie (Schnee oben, Moos unten) mit eigenen Instanzen.
Kleinzeug (Wald, Brocken, Wehen, Zapfen) als Instanzen in 128-m-Zellen, große Stücke als einzelne Actors.
Alles trägt den Tag "VaelSZLandschaft"; ein neuer Lauf ersetzt nur das.

  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/BuildSturmzinnenLandschaft.py
  VAEL_NUR_IMPORT=1  importiert nur Teile und Materialien
"""
import array
import glob
import json
import math
import os
import random

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA = os.path.join(PROJECT, "Scripts", "Data", "Welt")
SOURCE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft"
ROOT = "/Game/Vael/Welt/SturmzinnenLandschaft"
PARTS, TEX, MATS = ROOT + "/Teile", ROOT + "/Texturen", ROOT + "/Materialien"
MASTER = "/Game/Vael/Welt/Akademie/Materialien/M_Akademie"
TAG = "VaelSZLandschaft"
FOLDER = "Sturmzinnen/Landschaft"
M = 100.0
CELL = 128.0

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rng = random.Random(4242)
counts = {}

D = json.load(open(os.path.join(DATA, "SZ_Orte.json"), encoding="utf-8"))
LAND = D["landschaft"]
X0, Y0 = LAND["ursprung_m"]
NX, NY = LAND["punkte"]
STEP = LAND["schritt_m"]
X1, Y1 = X0 + (NX - 1) * STEP, Y0 + (NY - 1) * STEP
heights = array.array("H")
heights.frombytes(open(os.path.join(DATA, "SZ_Hoehen.r16"), "rb").read())
EYE = D["auge"]


def log(text):
    unreal.log_warning("[SZLandschaft] " + text)


def ground(x, y):
    fx = min(max((x - X0) / STEP, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / STEP, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy

    def h(i, j):
        return (heights[j * NX + i] - 32768) / 128.0
    return (h(ix, iy) * (1 - tx) + h(ix + 1, iy) * tx) * (1 - ty) + (h(ix, iy + 1) * (1 - tx) + h(ix + 1, iy + 1) * tx) * ty


def slope(x, y, d=3.0):
    gx = (ground(x + d, y) - ground(x - d, y)) / (2 * d)
    gy = (ground(x, y + d) - ground(x, y - d)) / (2 * d)
    return math.hypot(gx, gy), math.atan2(-gy, -gx)          # Steigung, Richtung bergab


# ---------------------------------------------------------------- freie Flächen: Wege, Lager, Kampfplätze, Auge, Orte

BLOCK = 4.0
blocked = {}


def mark(x, y, radius, level=1):
    r = int(radius / BLOCK) + 1
    cx, cy = int(x / BLOCK), int(y / BLOCK)
    for i in range(cx - r, cx + r + 1):
        for j in range(cy - r, cy + r + 1):
            if (i * BLOCK - x) ** 2 + (j * BLOCK - y) ** 2 <= radius * radius:
                blocked[(i, j)] = max(blocked.get((i, j), 0), level)


def free(x, y):
    return blocked.get((int(x / BLOCK), int(y / BLOCK)), 0) == 0


def build_blocked():
    for w in D["wege"]:
        pts = w["points"]
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            n = max(1, int(math.hypot(bx - ax, by - ay) / 3.0))
            for i in range(n + 1):
                t = i / n
                mark(ax + (bx - ax) * t, ay + (by - ay) * t, 9.0)
    for p in D["lager"].values():
        mark(p["x"], p["y"], 40.0)
    for p in D["kampf"]:
        mark(p["x"], p["y"], 32.0)
    for name, p in D["orte"].items():
        mark(p["x"], p["y"], 30.0)
    mark(EYE["x"], EYE["y"], 175.0)
    hb = D.get("haengebruecke")
    if hb:
        for p in (hb["von"], hb["nach"]):
            mark(p["x"], p["y"], 14.0)


def land(x, y):
    return X0 + 20 < x < X1 - 20 and Y0 + 20 < y < Y1 - 20 and ground(x, y) > 4.0


# ---------------------------------------------------------------- Import und Materialien

def import_all():
    for folder in (ROOT, PARTS, TEX, MATS):
        assets.make_directory(folder)
    tex = {}
    for path in sorted(glob.glob(os.path.join(SOURCE, "texturen", "*.png"))):
        name = os.path.splitext(os.path.basename(path))[0]
        task = unreal.AssetImportTask()
        for k, v in (("filename", path), ("destination_path", TEX), ("destination_name", name), ("replace_existing", True),
                     ("automated", True), ("save", False)):
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
        t = unreal.load_asset(TEX + "/" + name)
        if name.endswith("_N"):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            t.set_editor_property("srgb", False)
            t.set_editor_property("flip_green_channel", True)
        assets.save_loaded_asset(t, False)
        tex[name] = t
    holz = unreal.load_asset("/Game/Vael/Welt/Akademie/Texturen/T_GA_Holz_D"), unreal.load_asset("/Game/Vael/Welt/Akademie/Texturen/T_GA_Holz_N")
    master = unreal.load_asset(MASTER)
    white = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")

    def mi(name, textures=None, kachel=1.0, farbe=(0.5, 0.5, 0.5), rauheit=0.85, russ=0.2, moos=0.15, schnee=0.9, leuchten=(0, 0, 0),
           staerke=0.0, flacker=0.0, metall=0.0):
        path = MATS + "/" + name
        m = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name, MATS, unreal.MaterialInstanceConstant,
                                                                                            unreal.MaterialInstanceConstantFactoryNew())
        library.set_material_instance_parent(m, master)
        library.set_material_instance_texture_parameter_value(m, "Textur", textures[0] if textures else white)
        if textures:
            library.set_material_instance_texture_parameter_value(m, "Normal", textures[1])
        for k, v in (("Kachel", kachel), ("Rauheit", rauheit), ("Metall", metall), ("Russ", russ), ("Moos", moos), ("Schnee", schnee),
                     ("LeuchtStaerke", staerke), ("FlackerTempo", flacker), ("NormalFlach", 0.0 if textures else 1.0)):
            library.set_material_instance_scalar_parameter_value(m, k, v)
        library.set_material_instance_vector_parameter_value(m, "Farbe", unreal.LinearColor(farbe[0], farbe[1], farbe[2], 1.0))
        library.set_material_instance_vector_parameter_value(m, "Leuchten", unreal.LinearColor(leuchten[0], leuchten[1], leuchten[2], 1.0))
        assets.save_loaded_asset(m, False)
        return m

    fels = (tex["T_SZ_Fels_D"], tex["T_SZ_Fels_N"])
    mats = {
        "Fels": mi("MI_SZ_Fels", fels, farbe=(0.40, 0.42, 0.47), russ=0.25, moos=0.2, schnee=0.95),
        "Eis": mi("MI_SZ_Eis", None, farbe=(0.45, 0.66, 0.85), rauheit=0.12, russ=0.0, moos=0.0, schnee=0.35, leuchten=(0.25, 0.55, 1.0),
                  staerke=0.35, flacker=0.3, metall=0.2),
        "Knochen": mi("MI_SZ_Knochen", fels, kachel=0.6, farbe=(0.82, 0.79, 0.70), russ=0.2, moos=0.0, schnee=0.8),
        "Rune": mi("MI_SZ_Rune", None, farbe=(0.02, 0.03, 0.06), rauheit=0.4, russ=0.0, moos=0.0, schnee=0.0, leuchten=(0.3, 0.6, 1.0),
                   staerke=6.0, flacker=0.8),
        "Rinde": mi("MI_SZ_Rinde", holz, kachel=0.5, farbe=(0.2, 0.15, 0.12), russ=0.1, moos=0.3, schnee=0.4),
        "Nadeln": mi("MI_SZ_Nadeln", None, farbe=(0.035, 0.07, 0.055), rauheit=0.9, russ=0.0, moos=0.0, schnee=1.1),
        "Schnee": mi("MI_SZ_Schnee", None, farbe=(0.86, 0.89, 0.95), rauheit=0.7, russ=0.0, moos=0.0, schnee=1.0),
    }
    meshes = {}
    for path in sorted(glob.glob(os.path.join(SOURCE, "export", "SM_SZ_*.fbx"))):
        name = os.path.splitext(os.path.basename(path))[0]
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
        ui.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
        task = unreal.AssetImportTask()
        for k, v in (("filename", path), ("destination_path", PARTS), ("destination_name", name), ("replace_existing", True),
                     ("automated", True), ("save", False), ("options", ui)):
            task.set_editor_property(k, v)
        tools.import_asset_tasks([task])
        mesh = unreal.load_asset(PARTS + "/" + name)
        if mesh is None:
            log("nicht importiert: " + name)
            continue
        for index, sm in enumerate(mesh.get_editor_property("static_materials")):
            slot = str(sm.get_editor_property("material_slot_name")).split(".")[0]
            mesh.set_material(index, mats.get(slot, mats["Fels"]))
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        assets.save_loaded_asset(mesh, False)
        meshes[name[6:]] = mesh
    log("importiert: {} Teile".format(len(meshes)))
    return meshes


# ---------------------------------------------------------------- setzen

def spawn_mesh(mesh, x, y, z, yaw, folder, label, scale=1.0, pitch=0.0, roll=0.0, collision=True):
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(roll, pitch, yaw))
    actor.set_folder_path(FOLDER + "/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    actor.static_mesh_component.set_static_mesh(mesh)
    s = scale if isinstance(scale, (tuple, list)) else (scale, scale, scale)
    actor.set_actor_scale3d(unreal.Vector(*s))
    if not collision:
        actor.static_mesh_component.set_collision_profile_name("NoCollision")
    counts[folder] = counts.get(folder, 0) + 1
    return actor


cells = {}


def instance(mesh, x, y, z, yaw, scale, collision, pitch=0.0, roll=0.0, kind=""):
    key = (int((x - X0) // CELL), int((y - Y0) // CELL))
    group = cells.setdefault(key, {})
    t = unreal.Transform(unreal.Vector(x * M, y * M, z * M), unreal.Rotator(roll, pitch, yaw),
                         unreal.Vector(*(scale if isinstance(scale, (tuple, list)) else (scale,) * 3)))
    group.setdefault((mesh.get_name(), collision), (mesh, collision, []))[2].append(t)
    counts[kind] = counts.get(kind, 0) + 1


def flush_cells(world):
    for (cx, cy), group in cells.items():
        batches = []
        for mesh, collision, transforms in group.values():
            b = unreal.VaelInstanceBatch()
            b.set_editor_property("mesh", mesh)
            b.set_editor_property("transforms", transforms)
            b.set_editor_property("collision", collision)
            batches.append(b)
        origin = unreal.Vector((X0 + (cx + 0.5) * CELL) * M, (Y0 + (cy + 0.5) * CELL) * M, 0.0)
        unreal.VaelWorldBuilder.spawn_instance_cell(world, origin, batches, unreal.Name(TAG), FOLDER + "/Zellen", "Zelle {}_{}".format(cx, cy))
    log("{} Zellen".format(len(cells)))


def scan(step):
    """Gitter mit Zittern über das ganze Land"""
    x = X0 + 30
    while x < X1 - 30:
        y = Y0 + 30
        while y < Y1 - 30:
            yield x + rng.uniform(-step * 0.4, step * 0.4), y + rng.uniform(-step * 0.4, step * 0.4)
            y += step
        x += step


def far_from(points, x, y, d):
    return all((x - px) ** 2 + (y - py) ** 2 >= d * d for px, py in points)


# B2 Felsnadeln
def felsnadeln(meshes):
    placed = []
    cands = []
    for x, y in scan(24.0):
        if not land(x, y) or not free(x, y):
            continue
        s, down = slope(x, y, 6.0)
        h = ground(x, y)
        if s > 0.32 and 25.0 < h < 215.0:
            cands.append((s + rng.uniform(0, 0.3), x, y, h, down))
    cands.sort(reverse=True)
    for s, x, y, h, down in cands:
        if len(placed) >= 34:
            break
        if not far_from(placed, x, y, 55.0):
            continue
        # in kleinen Gruppen: eine große, ein bis zwei kleinere daneben
        name = rng.choice(("Felsnadel_A", "Felsnadel_A", "Felsnadel_B", "Felsnadel_C"))
        k = rng.uniform(0.6, 1.1) if name != "Felsnadel_C" else rng.uniform(0.55, 0.85)
        spawn_mesh(meshes[name], x, y, ground(x, y) - 3.0, rng.uniform(0, 360), "Felsnadeln", "Felsnadel", k)
        placed.append((x, y))
        for _ in range(rng.randint(0, 2)):
            a = rng.uniform(0, 6.28)
            qx, qy = x + math.cos(a) * rng.uniform(10, 18), y + math.sin(a) * rng.uniform(10, 18)
            if land(qx, qy) and free(qx, qy):
                spawn_mesh(meshes["Felsnadel_B"], qx, qy, ground(qx, qy) - 2.0, rng.uniform(0, 360), "Felsnadeln", "Felsnadel klein",
                           rng.uniform(0.35, 0.6))
        mark(x, y, 12.0)
    log("Felsnadeln: {}".format(len(placed)))


# B2 Steintreppen, wo Wege steil sind
def treppen(meshes):
    n = 0
    for w in D["wege"]:
        if w["name"] in ("Turmweg",):
            continue
        pts = w["points"]
        fine = []
        for (ax, ay, _), (bx, by, _) in zip(pts, pts[1:]):
            k = max(1, int(math.hypot(bx - ax, by - ay) / 1.0))
            for i in range(k):
                fine.append((ax + (bx - ax) * i / k, ay + (by - ay) * i / k))
        i = 0
        run = 0
        while i + 4 < len(fine):
            (ax, ay), (bx, by) = fine[i], fine[i + 4]
            L = math.hypot(bx - ax, by - ay)
            if L < 2.5:
                i += 4
                continue
            za, zb = ground(ax, ay), ground(bx, by)
            grade = abs(zb - za) / L
            if 0.22 < grade < 0.9:
                lo, hi = ((ax, ay, za), (bx, by, zb)) if za < zb else ((bx, by, zb), (ax, ay, za))
                yaw = math.degrees(math.atan2(hi[1] - lo[1], hi[0] - lo[0]))
                mx, my = (ax + bx) / 2, (ay + by) / 2
                rise = hi[2] - lo[2]
                instance(meshes["Felstreppe"], mx, my, lo[2] - 0.05, yaw, (L / 4.0, 1.0, max(0.3, rise / 2.0)), True, kind="Treppen")
                n += 1
                run += 1
                # Schluchtwände: Felsbrocken links und rechts
                if run % 2 == 0:
                    for side in (-1, 1):
                        a = math.radians(yaw + 90 * side)
                        qx, qy = mx + math.cos(a) * rng.uniform(4.5, 6.5), my + math.sin(a) * rng.uniform(4.5, 6.5)
                        instance(meshes[rng.choice(("Felsbrocken_A", "Felsbrocken_B"))], qx, qy, ground(qx, qy) - 0.8, rng.uniform(0, 360),
                                 rng.uniform(0.7, 1.3), True, kind="Schluchtfels")
            else:
                run = 0
            i += 4
    log("Steintreppen: {} Läufe".format(n))


# B3 Eis
def eis(meshes):
    # Eisbogen über dem Eispfad: eine Stelle, wo das Gelände quer zum Weg flach ist
    eispfad = next(w for w in D["wege"] if w["name"] == "Eispfad")["points"]
    best = None
    for (ax, ay, _), (bx, by, _) in zip(eispfad, eispfad[1:]):
        mx, my = (ax + bx) / 2, (ay + by) / 2
        heading = math.atan2(by - ay, bx - ax)
        nx, ny = -math.sin(heading), math.cos(heading)
        h1, h2, hm = ground(mx + nx * 11, my + ny * 11), ground(mx - nx * 11, my - ny * 11), ground(mx, my)
        score = abs(h1 - h2) + abs((h1 + h2) / 2 - hm) * 0.5 - hm * 0.01
        if hm > 90 and (best is None or score < best[0]):
            best = (score, mx, my, heading, min(h1, h2))
    arches = []
    if best:
        _, mx, my, heading, z = best
        spawn_mesh(meshes["Eisbogen"], mx, my, z, math.degrees(heading) + 90.0, "Eis", "Eisbogen über dem Eispfad", 1.0)
        arches.append((mx, my))
    for x, y in scan(40.0):
        if len(arches) >= 5:
            break
        h = ground(x, y)
        if h > 110 and land(x, y) and free(x, y) and slope(x, y, 8.0)[0] < 0.3 and far_from(arches, x, y, 140.0) and rng.random() < 0.3:
            yaw = rng.uniform(0, 360)
            a = math.radians(yaw)
            z = min(ground(x + math.cos(a) * 11, y + math.sin(a) * 11), ground(x - math.cos(a) * 11, y - math.sin(a) * 11))
            spawn_mesh(meshes["Eisbogen"], x, y, z, yaw, "Eis", "Eisbogen", rng.uniform(0.7, 1.1))
            arches.append((x, y))
            mark(x, y, 16.0)
    log("Eisbögen: {}".format(len(arches)))

    # Gefrorener Wasserfall: die höchste Wand (Abbruch über 14 m auf 12 m), 15-70 m von einem Weg, nicht im Auge
    best = None
    for x, y in scan(10.0):
        if not land(x, y):
            continue
        s, down = slope(x, y, 6.0)
        h = ground(x, y)
        if s < 0.9 or h < 40:
            continue
        top = ground(x - math.cos(down) * 6, y - math.sin(down) * 6)
        foot = ground(x + math.cos(down) * 8, y + math.sin(down) * 8)
        drop = top - foot
        if drop < 12 or drop > 45 or foot < 8.0 or not land(x + math.cos(down) * 8, y + math.sin(down) * 8):
            continue
        near_path = not free(x + math.cos(down) * 16, y + math.sin(down) * 16) or not free(x + math.cos(down) * 30, y + math.sin(down) * 30)
        score = drop + (60 if near_path else 0)
        if best is None or score > best[0]:
            best = (score, x, y, down, drop)
    if best:
        _, x, y, down, drop = best
        fx, fy = x + math.cos(down) * 7.0, y + math.sin(down) * 7.0           # Fuß vor der Wand
        # Vorderseite -Y soll bergab zeigen: yaw = Richtung + 90
        spawn_mesh(meshes["Eisfall"], fx, fy, ground(fx, fy) - 0.2, math.degrees(down) + 90.0, "Eis", "Gefrorener Wasserfall mit Eishöhle",
                   (1.0, 1.0, max(0.8, min(1.4, (drop + 6) / 22.0))))
        log("Eisfall bei {:.0f}/{:.0f}, Wand {:.0f} m".format(fx, fy, drop))
        light = editor.spawn_actor_from_class(unreal.PointLight, unreal.Vector(fx * M - math.cos(down) * 500, fy * M - math.sin(down) * 500,
                                                                                (ground(fx, fy) + 2.5) * M), unreal.Rotator(0, 0, 0))
        light.set_folder_path(FOLDER + "/Eis")
        light.set_actor_label("Eishöhle Schein")
        light.set_editor_property("tags", [unreal.Name(TAG)])
        light.light_component.set_editor_property("intensity", 120.0)
        light.light_component.set_light_color(unreal.LinearColor(0.4, 0.7, 1.0, 1.0))
        light.light_component.set_editor_property("attenuation_radius", 900.0)
        mark(fx, fy, 14.0)

    # Eiszapfen an Abbruchkanten über 60 m
    n = 0
    for x, y in scan(14.0):
        if n >= 140:
            break
        h = ground(x, y)
        if h < 60 or not land(x, y):
            continue
        s, down = slope(x, y, 2.0)
        ahead = ground(x + math.cos(down) * 3.0, y + math.sin(down) * 3.0)
        if h - ahead > 2.2 and slope(x - math.cos(down) * 3, y - math.sin(down) * 3, 2.0)[0] < 0.6:
            ex, ey = x + math.cos(down) * 0.6, y + math.sin(down) * 0.6
            instance(meshes["Eiszapfen"], ex, ey, h + 0.05, math.degrees(down) + 90.0, rng.uniform(0.8, 1.5), False, kind="Eiszapfen")
            n += 1


# B4 Schneewald, Brocken, Wehen
def wald(meshes):
    trees = 0
    for x, y in scan(9.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        s, _ = slope(x, y, 4.0)
        if not (8.0 < h < 75.0) or s > 0.35:
            continue
        dens = 0.5 + 0.5 * math.sin(x * 0.013 + math.sin(y * 0.009) * 2.0) * math.cos(y * 0.011 + math.sin(x * 0.007))
        if dens < 0.62 or rng.random() > (dens - 0.55) * 1.6:
            continue
        name = rng.choice(("Tanne_A", "Tanne_A", "Tanne_B", "Tanne_C", "Tanne_C"))
        k = rng.uniform(0.7, 1.05) * (0.7 if name == "Tanne_B" else 1.0)
        instance(meshes[name], x, y, ground(x, y) - 0.3, rng.uniform(0, 360), k, True, pitch=rng.uniform(-3, 3), kind="Tannen")
        trees += 1
    rocks = 0
    for x, y in scan(16.0):
        if not land(x, y) or not free(x, y):
            continue
        s, _ = slope(x, y, 4.0)
        if s > 0.7 or rng.random() > 0.12:
            continue
        name = rng.choice(("Felsbrocken_A", "Felsbrocken_B", "Felsbrocken_C", "Felsbrocken_C"))
        instance(meshes[name], x, y, ground(x, y) - 0.6, rng.uniform(0, 360), rng.uniform(0.7, 1.4), True, pitch=rng.uniform(-10, 10),
                 kind="Felsbrocken")
        rocks += 1
    drifts = 0
    wind = 35.0                                                       # Wind aus Südwest: Wehen quer dazu
    for x, y in scan(22.0):
        if not land(x, y):
            continue
        h = ground(x, y)
        s, _ = slope(x, y, 5.0)
        if h < 20 or s > 0.25 or rng.random() > 0.3:
            continue
        if not free(x, y) and rng.random() < 0.7:
            continue
        instance(meshes[rng.choice(("Schneewehe_A", "Schneewehe_B"))], x, y, ground(x, y) - 0.25, wind + rng.uniform(-20, 20),
                 (rng.uniform(0.7, 1.3), rng.uniform(0.8, 1.2), rng.uniform(0.6, 1.0)), False, kind="Schneewehen")
        drifts += 1
    log("Wald: {} Tannen, {} Brocken, {} Wehen".format(trees, rocks, drifts))


# B5 Rippen und Monolithen
def landmarken(meshes):
    sites = []
    cands = []
    for x, y in scan(30.0):
        if not land(x, y) or not free(x, y):
            continue
        h = ground(x, y)
        ok = all(free(x + dx, y + dy) and abs(ground(x + dx, y + dy) - h) < 4.0 for dx in (-24, 0, 24) for dy in (-24, 0, 24))
        if ok and 15.0 < h < 160.0:
            cands.append((rng.random(), x, y, h))
    cands.sort()
    for _, x, y, h in cands:
        if len(sites) >= 2:
            break
        if not far_from(sites, x, y, 600.0):
            continue
        sites.append((x, y))
        axis = rng.uniform(0, 180)
        a = math.radians(axis)
        ux, uy = math.cos(a), math.sin(a)                       # quer (die Rippen stehen sich gegenüber)
        vx, vy = -uy, ux                                        # entlang des Brustkorbs
        for i, k in enumerate((0.8, 1.0, 0.95, 0.8, 0.6)):
            along = (i - 2) * 9.0
            for side in (-1, 1):
                px, py = x + vx * along + ux * side * 18.0 * k, y + vy * along + uy * side * 18.0 * k
                yaw = axis + (180.0 if side > 0 else 0.0)
                spawn_mesh(meshes["Rippe"], px, py, ground(px, py) - 1.0, yaw, "Landmarken", "Gefrorene Rippe", k, roll=rng.uniform(-4, 4))
        for j in range(3):
            b = math.radians(axis + 90 + rng.uniform(-40, 40))
            r = rng.uniform(30, 42)
            mx, my = x + math.cos(b) * r * (1 if j % 2 else -1), y + math.sin(b) * r * (1 if j % 2 else -1)
            spawn_mesh(meshes[rng.choice(("Monolith_A", "Monolith_B"))], mx, my, ground(mx, my) - 0.5,
                       math.degrees(math.atan2(y - my, x - mx)) + 90.0, "Landmarken", "Monolith", rng.uniform(0.8, 1.2),
                       pitch=rng.uniform(-6, 6))
        # bläulicher Runenschein in der Mitte
        light = editor.spawn_actor_from_class(unreal.PointLight, unreal.Vector(x * M, y * M, (h + 6.0) * M), unreal.Rotator(0, 0, 0))
        light.set_folder_path(FOLDER + "/Landmarken")
        light.set_actor_label("Runenschein")
        light.set_editor_property("tags", [unreal.Name(TAG)])
        light.light_component.set_editor_property("intensity", 300.0)
        light.light_component.set_light_color(unreal.LinearColor(0.35, 0.6, 1.0, 1.0))
        light.light_component.set_editor_property("attenuation_radius", 4500.0)
        mark(x, y, 50.0)
        log("Landmarke (Rippen) bei {:.0f}/{:.0f}, {:.0f} m".format(x, y, h))


def main():
    meshes = import_all()
    if os.environ.get("VAEL_NUR_IMPORT"):
        return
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
    log("{} alte Actors entfernt".format(len(old)))
    build_blocked()
    landmarken(meshes)
    eis(meshes)
    felsnadeln(meshes)
    treppen(meshes)
    wald(meshes)
    flush_cells(world)
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {}".format(counts))


main()
