"""09.12.2026: puts the ground of Tools/Welt/gelaende_umriss.py (outline v9, Saved/Gelaende/*_neu.r16 + Umbau.json) into L_Vael.

- the three landscapes get their new heights (base edit layer, in place: everything standing stays)
- coast walls (label Kuestenwand) inside the rebuilt area go, the new coast gets new ones (tag VaelKuesteUmriss)
- what stood on land that went down: still above water -> moved down with the ground; now under water -> scatter,
  plants, animals and enemies are removed, anything else is only listed (nothing important should be there: camps and
  places were kept on land by the outline tool). The same for single instances of instanced scenery.
VAEL_DRY=1 changes nothing and only reports.
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/GelaendeImport.py -unattended -nosplash -AllowCommandletRendering
"""
import array
import json
import math
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(ROOT, "Saved", "Gelaende")
WELT = "/Game/Vael/Maps/L_Vael"
DRY = os.environ.get("VAEL_DRY") == "1"
N = 1024
WORLD_MIN = (-110000.0, -48000.0)
WORLD_SIZE = 710000.0
WALL_TAG = "VaelKuesteUmriss"
# under water these go; their folders or labels say they are scenery, plants, animals, enemies, ores
REMOVABLE = ("Streu", "Fuell", "Füll", "Kulisse", "Pflanz", "NPC-Tiere", "Gegner", "Kreatur", "Erz", "Bodendetail", "Deko",
             "Spawner", "Fels", "Baum", "Busch", "Gras", "Instanz", "Zellen", "Abdruecke", "Spuren", "Natur")
# under water on purpose: the lower teeth stand in the jaw's water
UNDER_WATER_OK = ("Zahnreihe",)
SKIP_CLASSES = ("Landscape", "VaelRegion", "Light", "Sky", "Fog", "Cloud", "PostProcess", "WorldDataLayers", "MiniMap",
                "Volume", "Brush", "WorldSettings", "LevelBounds", "VaelIndoorLevel", "VaelWurzelpfad")
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(text):
    unreal.log_warning("[Gelaende] " + text)


def to_px(xcm, ycm):
    return (ycm - WORLD_MIN[1]) / WORLD_SIZE * N, N - (xcm - WORLD_MIN[0]) / WORLD_SIZE * N


class Ground:
    def __init__(self, meta):
        self.parts = []
        for name in ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende"):
            info = meta[name]
            old, new = array.array("H"), array.array("H")
            old.frombytes(open(os.path.join(DIR, name + ".r16"), "rb").read())
            new.frombytes(open(os.path.join(DIR, name + "_neu.r16"), "rb").read())
            self.parts.append((name, info, old, new))
        bits = open(os.path.join(DIR, "Umbau_aktiv.bin"), "rb").read()
        self.active = bits

    def is_active(self, x, y):
        col, row = to_px(x, y)
        c, r = int(col), int(row)
        if not (0 <= c < N and 0 <= r < N):
            return False
        k = r * N + c
        return bool(self.active[k >> 3] & (0x80 >> (k & 7)))

    def heights(self, x, y):
        """(old, new) ground in cm at a world place, or None outside the rebuilt landscapes"""
        for name, info, old, new in self.parts:
            s = info["scale"][0]
            i = (x - info["location"][0]) / s
            j = (y - info["location"][1]) / s
            sx, sy = info["size"]
            if 0 <= i < sx - 1 and 0 <= j < sy - 1:
                i0, j0 = int(i), int(j)
                fi, fj = i - i0, j - j0

                def at(arr):
                    a = arr[j0 * sx + i0]
                    b = arr[j0 * sx + i0 + 1]
                    c = arr[(j0 + 1) * sx + i0]
                    d = arr[(j0 + 1) * sx + i0 + 1]
                    v = (a * (1 - fi) + b * fi) * (1 - fj) + (c * (1 - fi) + d * fi) * fj
                    return (v - 32768.0) / 128.0 * 100.0
                return at(old), at(new)
        return None


def removable(actor):
    text = (str(actor.get_folder_path()) + " " + actor.get_actor_label() + " " + actor.get_class().get_name())
    if unreal.Name("VaelNpcTiere") in actor.tags or unreal.Name("VaelNpcTiereFlaeche") in actor.tags:
        return True
    if isinstance(actor, (unreal.VaelWildlife, unreal.VaelCreatureSpawner)):
        return True
    return any(word.lower() in text.lower() for word in REMOVABLE)


def skip(actor):
    cls = actor.get_class().get_name()
    label = actor.get_actor_label()
    return any(s in cls for s in SKIP_CLASSES) or label.startswith(("Meer", "Randwand", "Kuestenwand"))


def main():
    meta = json.load(open(os.path.join(DIR, "Gelaende.json")))
    umbau = json.load(open(os.path.join(DIR, "Umbau.json")))
    ground = Ground(meta)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(WELT)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    actors = editor.get_all_level_actors()

    moved, gone, listed, inst_moved, inst_gone = 0, 0, {}, 0, 0
    gone_by = {}
    protect = []
    bridges = []
    walls_old = 0
    for actor in actors:
        if actor is None:
            continue
        p = actor.get_actor_location()
        if not ground.is_active(p.x, p.y):
            continue
        label = actor.get_actor_label()
        if label.startswith("Kuestenwand") or unreal.Name(WALL_TAG) in actor.tags:
            walls_old += 1
            if not DRY:
                editor.destroy_actor(actor)
            continue
        if skip(actor):
            continue
        # bridges span the water and are never moved; their ground is kept by the shaping tools (Schutz.json)
        where = (str(actor.get_folder_path()) + " " + label).lower()
        if "brücke" in where or "bruecke" in where:
            bridges.append([round(p.x, 1), round(p.y, 1), label])
            continue
        # instanced scenery: each copy by itself
        isms = actor.get_components_by_class(unreal.InstancedStaticMeshComponent)
        if isms:
            for comp in isms:
                remove = []
                for k in range(comp.get_instance_count()):
                    t = comp.get_instance_transform(k, True)
                    hs = ground.heights(t.translation.x, t.translation.y)
                    if hs is None or abs(hs[1] - hs[0]) < 20.0 or hs[0] < 0.0:
                        continue
                    if hs[1] < -30.0:
                        remove.append(k)
                    else:
                        t.translation = unreal.Vector(t.translation.x, t.translation.y, t.translation.z + hs[1] - hs[0])
                        inst_moved += 1
                        if not DRY:
                            comp.update_instance_transform(k, t, True, False, True)
                if remove:
                    inst_gone += len(remove)
                    if not DRY:
                        comp.remove_instances(remove)
            continue
        hs = ground.heights(p.x, p.y)
        if hs is None or abs(hs[1] - hs[0]) < 20.0 or hs[0] < 0.0:
            continue
        if hs[1] < -30.0:
            if removable(actor):
                gone += 1
                key = str(actor.get_folder_path()).split("/")[0] + "/" + str(actor.get_folder_path()).split("/")[-1]
                gone_by[key] = gone_by.get(key, 0) + 1
                if not DRY:
                    editor.destroy_actor(actor)
            else:
                key = "{} [{}]".format(str(actor.get_folder_path()), actor.get_class().get_name())
                listed.setdefault(key, []).append(label)
                if not any(w in key for w in UNDER_WATER_OK):
                    protect.append([round(p.x, 1), round(p.y, 1), label])
            continue
        moved += 1
        if not DRY:
            actor.set_actor_location(unreal.Vector(p.x, p.y, p.z + hs[1] - hs[0]), False, False)

    log("Kuestenwaende alt im Umbaugebiet: {}, neu: {}".format(walls_old, len(umbau["walls"])))
    log("Actors abgesenkt: {}, unter Wasser entfernt: {}, Instanzen abgesenkt: {}, Instanzen entfernt: {}".format(
        moved, gone, inst_moved, inst_gone))
    log("entfernt nach Ordner: {}".format(dict(sorted(gone_by.items(), key=lambda kv: -kv[1])[:25])))
    for key, labels in sorted(listed.items()):
        log("UNTER WASSER, bleibt: {} x{}: {}".format(key, len(labels), ", ".join(labels[:6])))
    if DRY:
        # things that must stay on land: Tools/Welt/gelaende_umriss.py keeps land round them on its next run
        old = json.load(open(os.path.join(DIR, "Schutz.json"))) if os.path.exists(os.path.join(DIR, "Schutz.json")) else []
        seen = {(round(a[0]), round(a[1])) for a in old}
        old += [a for a in protect + bridges if (round(a[0]), round(a[1])) not in seen]
        json.dump(old, open(os.path.join(DIR, "Schutz.json"), "w"), indent=0)
        log("Schutz.json: {} Stellen".format(len(old)))
        return
    if protect:
        log("NOTE {} Dinge, die bleiben sollen, stehen unter Wasser (erst VAEL_DRY=1 und gelaende_umriss.py neu)".format(len(protect)))

    for name in ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende"):
        landscape = [a for a in actors if a is not None and type(a) is unreal.Landscape and a.get_actor_label().replace(" ", "_") == name]
        ok = landscape and unreal.VaelWorldBuilder.import_landscape_heights(landscape[0], os.path.join(DIR, name + "_neu.r16"))
        log("{}: {}".format(name, "neu" if ok else "NOTE nicht eingespielt"))

    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    for x1, y1, x2, y2 in umbau["walls"]:
        length = math.hypot(x2 - x1, y2 - y1)
        if length < 0.5:
            continue
        yaw = math.degrees(math.atan2(y2 - y1, x2 - x1))
        mid = ((x1 + x2) * 50.0, (y1 + y2) * 50.0)
        hs = ground.heights(mid[0], mid[1])
        z = (hs[1] if hs else 0.0) - 400.0
        wall = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(mid[0], mid[1], z + 900.0),
                                             unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        wall.static_mesh_component.set_static_mesh(cube)
        wall.static_mesh_component.set_editor_property("visible", False)
        wall.set_actor_hidden_in_game(True)
        wall.set_actor_scale3d(unreal.Vector(length + 2.0, 3.0, 18.0))
        wall.set_actor_label("Kuestenwand")
        wall.set_folder_path("Grenzen/Kueste")
        wall.set_editor_property("tags", [unreal.Name(WALL_TAG)])
    # Nanite is not built here: in a commandlet the build hung for hours. Afterwards run Scripts/LandschaftNanite.py in the
    # full editor without a window (it merges the edit layers with ticking frames, builds Nanite and saves) (09.12.2026)
    log("danach Scripts/LandschaftNanite.py im Editor ausführen (Nanite)")
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig")


if os.environ.get("VAEL_GELAENDE_NUR_LADEN") != "1":     # KuesteUnterwasser.py only borrows Ground
    main()
