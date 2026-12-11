"""09.12.2026 (Boris: "füllen wir Vael nun mit unseren Tieren"): spreads the NPC animals (AVaelWildlife, the kinds of
PlaceNpcTiere.py) over the whole land of Aschenmark, Wurzelforst and Sturmzinnen, not only at the named places.

A loose grid (SPACING, jittered) over each region; every point that lies on the landscape, is not too steep and is away
from settlements, camps, the Urbaum climb, the Wurzelpfade and the hand-placed groups gets one group. Which kind is drawn
from what the place is like:
    Wurzelforst  moor (low and wet), the Ewiger Hain round the Urbaum, the high Kamm, else the forest
    Aschenmark   fields (Ascheäcker), Glutfelder, Schlackenhänge, Kesselgrund, Aschenpass; Glutmotten only near fire
    Sturmzinnen  open sea (Gewitterquallen, sparse), coast (Brandungsrobben, from the shore line of SZ_Orte.json),
                 low, middle and high slopes (by height rank inside the region)
    Eisenschlund (11.12.2026) smelters and the slag river, the Grubenstadt and pithead, the galleries, the wallows and
                 water, the giant ribs, high ground, else the slag heaps (places of ES_Orte.json); only on the
                 Eisenschlund landscapes
The hand-placed groups of PlaceNpcTiere.py stay as they are.
Tag VaelNpcTiereFlaeche, folder <Region>/NPC-Tiere/Flaeche; a rerun replaces only these.
VAEL_TIERE_REGIONEN=Eisenschlund (comma list) fills and replaces only those regions, the others stay untouched.
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/FillNpcTiere.py" -unattended -nosplash
"""
import json
import math
import os
import random
import sys

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
os.environ["VAEL_TIERE_NUR_LADEN"] = "1"
sys.path.insert(0, HERE)
import PlaceNpcTiere as base  # noqa: E402

TAG = "VaelNpcTiereFlaeche"
WELT = "/Game/Vael/Maps/L_Vael"
M = 100.0
SPACING = 140.0          # metres between grid points
JITTER = 45.0            # metres
MAX_SLOPE = 0.65         # rise per run for walking animals
KEEP_OFF = 45.0          # metres from settlements and camps
GAP = 55.0               # metres to any other group
rng = random.Random(912)
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WORLD = [None]
AM = base.AM
SZ = base.SZ

# weights per habitat; fliers lighter so the sky does not swarm
WURZELFORST = {
    "moor": {"Nebelreiher": 3, "Spiralschnecke": 2, "Nebelreiher_Flug": 1, "Tauschnaepper": 1},
    "hain": {"Bluetenreh": 3, "Moosgeweihhirsch": 2, "Silberhoernchen": 2, "Tauschnaepper": 2, "Flechtenkauz_Flug": 1,
             "Spiralschnecke": 1},
    "kamm": {"Farnhase": 3, "Zunderigel": 2, "Flechtenkauz_Flug": 1, "Moosgeweihhirsch": 1},
    "wald": {"Farnhase": 3, "Silberhoernchen": 3, "Zunderigel": 2, "Bluetenreh": 2, "Tauschnaepper": 2, "Moosgeweihhirsch": 1,
             "Tauschnaepper_Flug": 1, "Spiralschnecke": 1},
}
ASCHENMARK = {
    "acker": {"Feldschaf": 4, "Strohmaus": 3, "Russkraehe_Flug": 1},
    "Glutfelder": {"Kohlenechse": 3, "Aschenhase": 2, "Funkenfink_Flug": 2, "Schlackenkaefer": 1},
    "Schlackenhänge": {"Schlackenkaefer": 3, "Kohlenechse": 2, "Aschenbock": 2, "Russkraehe_Flug": 1},
    "Kesselgrund": {"Aschenhase": 3, "Feldschaf": 1, "Strohmaus": 1, "Russkraehe_Flug": 1, "Glockeneule_Flug": 0.5},
    "Aschenpass": {"Aschenbock": 3, "Aschenhase": 2, "Russkraehe_Flug": 1},
    "ruine": {"Kerzenschnecke": 3, "Strohmaus": 1, "Glockeneule_Flug": 1},
    "feuer": {"Glutmotte": 3, "Funkenfink_Flug": 1, "Kohlenechse": 1},
}
EISENSCHLUND = {
    "huette": {"Schlackeneidechse": 3, "Funkenschmaetzer": 2, "Kernerzfalter": 1, "Schmelzhuhn": 1},
    "grube": {"Schmelzhuhn": 3, "Schachtratte": 3, "Kanarienfink": 2},
    "stollen": {"Stollenflatter": 3, "Kernerzfalter": 3, "Schachtratte": 2, "Glimmerspinne": 1},
    "suhle": {"Rostkroete": 4, "Kanarienfink": 1, "Schlackeneidechse": 1},
    "rippen": {"Glimmerspinne": 3, "Haldenschliefer": 2, "Stollenflatter": 1, "Erzbock": 1},
    "hoch": {"Erzbock": 3, "Haldenschliefer": 2, "Stollenflatter": 1, "Funkenschmaetzer": 1},
    "halde": {"Haldenschliefer": 3, "Erzbock": 2, "Schlackeneidechse": 2, "Schachtratte": 2, "Funkenschmaetzer": 1,
              "Kanarienfink": 1, "Rostkroete": 1, "Glimmerspinne": 1, "Schmelzhuhn": 1},
}
ES = json.load(open(os.path.join(HERE, "Data", "Welt", "ES_Orte.json"), encoding="utf-8"))
NUR = [r for r in os.environ.get("VAEL_TIERE_REGIONEN", "").split(",") if r]
STURMZINNEN = {
    "meer": {"Gewitterqualle": 1},
    "kueste": {"Brandungsrobbe": 4, "Raureifhuhn": 1},
    "tief": {"Firnochse": 3, "Pfeifmurmel": 2, "Raureifhuhn": 2, "Kiefernhaeher": 2, "Blitzschwalbe": 1},
    "mitte": {"Pfeifmurmel": 3, "Raureifhuhn": 2, "Firnochse": 1, "Zinnenflatter": 1, "Gratsegler": 1},
    "hoch": {"Schneeglimmer": 2, "Gratsegler": 2, "Pfeifmurmel": 1},
}


def log(text):
    unreal.log_warning("[TiereFlaeche] " + text)


def ground(x, y, land=None):
    """Landscape height at a place in cm, or None (only the landscape, never what stands on it; with land only a
    landscape whose label contains it)"""
    hits = unreal.SystemLibrary.line_trace_multi(WORLD[0], unreal.Vector(x, y, 400000.0), unreal.Vector(x, y, -100000.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    for hit in hits or []:
        t = hit.to_tuple()
        if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
            if land is not None:
                owner = t[9].get_landscape_actor() if isinstance(t[9], unreal.LandscapeStreamingProxy) else t[9]
                if owner is None or land not in owner.get_actor_label():
                    return None
            return t[4].z
    return None


def slope(x, y, z):
    worst = 0.0
    for dx, dy in ((400.0, 0.0), (-400.0, 0.0), (0.0, 400.0), (0.0, -400.0)):
        other = ground(x + dx, y + dy)
        if other is not None:
            worst = max(worst, abs(other - z) / 400.0)
    return worst


def near_sea(x, y, reach=6000.0):
    for k in range(8):
        a = k * math.pi / 4.0
        z = ground(x + math.cos(a) * reach, y + math.sin(a) * reach)
        if z is not None and z < -100.0:
            return True
    return False


def pick(weights):
    total = sum(weights.values())
    r = rng.uniform(0.0, total)
    for name, w in weights.items():
        r -= w
        if r <= 0.0:
            return name
    return list(weights)[-1]


def dist(ax, ay, bx, by):
    return math.hypot(ax - bx, ay - by)


def main():
    if not levels.load_level(WELT):
        log("NOTE konnte " + WELT + " nicht öffnen")
        return
    WORLD[0] = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    every = editor.get_all_level_actors()
    old = [a for a in every if unreal.Name(TAG) in a.tags and (not NUR or str(a.get_folder_path()).split("/")[0] in NUR)]
    for a in old:
        editor.destroy_actor(a)
    every = [a for a in editor.get_all_level_actors()]
    masse = json.load(open(base.MASSE, encoding="utf-8"))

    boxes = {}
    for a in every:
        if isinstance(a, unreal.VaelRegion):
            o, e = a.get_actor_bounds(False)
            boxes[str(a.get_editor_property("region_name"))] = (o.x - e.x, o.y - e.y, o.x + e.x, o.y + e.y)
    for need in ("Wurzelforst", "Sturmzinnen", "Eisenschlund"):
        if need not in boxes:
            log("NOTE keine Region " + need)
            return

    # what stays free (metres)
    free = []
    for p in list(AM["camps"].values()):
        free.append((p["x"], p["y"], KEEP_OFF + 20.0))
    for name in ("Kathedrale des Ordens", "Gildenspeicher", "Predigerlager", "Schlackentor", "Nid-Quelle", "Harpyienfelsen"):
        p = AM["places"][name]
        free.append((p["x"], p["y"], KEEP_OFF))
    crater = AM["places"]["Krater der Glutkönigin"]
    free.append((crater["x"], crater["y"], 100.0))
    for p in list(SZ["lager"].values()):
        free.append((p["x"], p["y"], KEEP_OFF))
    for name in ("Wetterwarte", "Ordenswache", "Archiv im Fels", "Sturmglocken", "Das Auge", "Tränenkanal"):
        p = SZ["orte"][name]
        free.append((p["x"], p["y"], KEEP_OFF))
    for p in list(ES["lager"].values()):
        free.append((p["x"], p["y"], KEEP_OFF + 15.0))
    for name in ("Schmelzhütten", "Förderturm", "Knochenhalle", "Wachturm der Gilde", "Tiefster Schacht"):
        p = ES["orte"][name]
        free.append((p["x"], p["y"], KEEP_OFF))
    free.append((ES["stollen"]["eisenschlund"]["x"], ES["stollen"]["eisenschlund"]["y"], 30.0))
    hain = None
    for a in every:
        label = a.get_actor_label()
        if label == "Urstamm" and isinstance(a, unreal.StaticMeshActor):
            t = a.get_actor_location()
            hain = (t.x / M, t.y / M)
            free.append((hain[0], hain[1], 45.0))
        if isinstance(a, unreal.VaelWurzelpfad):
            t = a.get_actor_location()
            free.append((t.x / M, t.y / M, 25.0))
    taken = [(a.get_actor_location().x / M, a.get_actor_location().y / M) for a in every if isinstance(a, unreal.VaelWildlife)]

    fields = AM["places"]["Ascheäcker"]
    ruins = [AM["places"][n] for n in ("Ruinen von Kesselgrund", "Kathedrale des Ordens")]
    fires = AM["sources"]["Feuer"]
    zones = AM["zones"]
    am_w, am_h = AM["size_m"] if isinstance(AM["size_m"], list) else (2017.0, 2521.0)

    def region_of(x, y):
        def inside(name):
            b = boxes[name]
            return b[0] / M <= x <= b[2] / M and b[1] / M <= y <= b[3] / M
        if inside("Sturmzinnen"):
            return "Sturmzinnen"
        if inside("Wurzelforst"):
            return "Wurzelforst"
        if inside("Eisenschlund"):
            return "Eisenschlund"
        if 0.0 <= x <= am_w and 0.0 <= y <= am_h:
            return "Aschenmark"
        return None

    def habitat(region, x, y, zm, sea_near, rank):
        if region == "Wurzelforst":
            if hain is not None and dist(x, y, *hain) < 380.0:
                return WURZELFORST["hain"]
            if rank < 0.15:
                return WURZELFORST["moor"]
            if rank > 0.85:
                return WURZELFORST["kamm"]
            return WURZELFORST["wald"]
        if region == "Aschenmark":
            if dist(x, y, fields["x"], fields["y"]) < 260.0:
                return ASCHENMARK["acker"]
            if any(dist(x, y, f["x"], f["y"]) < 120.0 for f in fires):
                return ASCHENMARK["feuer"]
            if any(dist(x, y, r["x"], r["y"]) < 150.0 for r in ruins):
                return ASCHENMARK["ruine"]
            zone = min(zones, key=lambda n: dist(x, y, zones[n]["x"], zones[n]["y"]))
            return ASCHENMARK.get(zone, ASCHENMARK["Kesselgrund"])
        if region == "Eisenschlund":
            o = ES["orte"]
            near = lambda names, r: any(dist(x, y, o[n]["x"], o[n]["y"]) < r for n in names)
            if near(("Schmelzhütten",), 170.0) or any(dist(x, y, f["x"], f["y"]) < 110.0 for f in ES["quellen"]["Feuer"] + ES["schlackenfluss"]):
                return EISENSCHLUND["huette"]
            if near(("Förderturm", "Grubenlaternen"), 180.0) or any(dist(x, y, p["x"], p["y"]) < 220.0 for p in (ES["lager"]["Grubenstadt der Gilde"], ES["lager"]["Schlackentor-Posten"])):
                return EISENSCHLUND["grube"]
            if near(("Geflutete Stollen", "Kernerz-Stollen", "Funkenerz-Adern", "Tiefster Schacht", "Rostschwamm-Höhle"), 170.0):
                return EISENSCHLUND["stollen"]
            if near(("Salvenschwein-Suhlen",), 170.0) or any(dist(x, y, w["x"], w["y"]) < 130.0 for w in ES["quellen"]["Wasser"]):
                return EISENSCHLUND["suhle"]
            if near(("Knochenhalle", "Windschlucht", "Rippenbrücke"), 200.0) or any(dist(x, y, p["x"], p["y"]) < 120.0 for rib in ES["rippen"] for p in rib):
                return EISENSCHLUND["rippen"]
            if rank > 0.75:
                return EISENSCHLUND["hoch"]
            return EISENSCHLUND["halde"]
        if zm < -2.0:
            return STURMZINNEN["meer"]
        if sea_near:
            return STURMZINNEN["kueste"]
        if rank < 0.45:
            return STURMZINNEN["tief"]
        if rank < 0.8:
            return STURMZINNEN["mitte"]
        return STURMZINNEN["hoch"]

    spans = {
        "Aschenmark": (0.0, 0.0, am_w, am_h),
        "Wurzelforst": tuple(v / M for v in boxes["Wurzelforst"]),
        "Sturmzinnen": tuple(v / M for v in boxes["Sturmzinnen"]),
        "Eisenschlund": tuple(v / M for v in boxes["Eisenschlund"]),
    }
    if NUR:
        spans = {k: v for k, v in spans.items() if k in NUR}
    # the Sturmzinnen coast falls as a cliff: take its known shore line (land side) instead of looking for water
    shore = [(p["x"], p["y"]) for ring in SZ["kueste"] for p in ring if p["z"] > 2.0]
    counts = {}
    kinds = {}
    skipped = {}

    def skip(region, why):
        skipped.setdefault(region, {})
        skipped[region][why] = skipped[region].get(why, 0) + 1

    for region, (x0, y0, x1, y1) in spans.items():
        points = []
        # the walkable Eisenschlund is only the narrow western strip (the broad east is the Rumpf, no terrain yet)
        step = SPACING * (0.75 if region in ("Wurzelforst", "Eisenschlund") else 1.0)
        nx, ny = int((x1 - x0) / step), int((y1 - y0) / step)
        for i in range(nx + 1):
            for j in range(ny + 1):
                x = x0 + i * step + rng.uniform(-JITTER, JITTER)
                y = y0 + j * step + rng.uniform(-JITTER, JITTER)
                if region_of(x, y) != region:
                    skip(region, "andere Region")
                    continue
                if any(dist(x, y, fx, fy) < r for fx, fy, r in free):
                    skip(region, "frei halten")
                    continue
                z = ground(x * M, y * M, "Eisenschlund" if region == "Eisenschlund" else None)
                if z is None or (region != "Sturmzinnen" and z / M < 0.3):
                    skip(region, "kein Land")
                    continue
                points.append((x, y, z))
        heights = sorted(p[2] for p in points if p[2] >= -200.0)
        for x, y, z in points:
            if any(dist(x, y, tx, ty) < GAP for tx, ty in taken):
                skip(region, "zu nah")
                continue
            zm = z / M
            rank = sum(1 for h in heights if h < z) / max(1, len(heights))
            sea_near = region == "Sturmzinnen" and zm < 40.0 and any(dist(x, y, cx, cy) < 70.0 for cx, cy in shore)
            weights = habitat(region, x, y, zm, sea_near, rank)
            if "Gewitterqualle" in weights and rng.random() > 0.12:
                skip(region, "Meer leer")
                continue
            name = pick(weights)
            walker = base.ART[name]["move"] in (base.G, base.C)
            if walker and zm >= -2.0 and slope(x * M, y * M, z) > MAX_SLOPE:
                skip(region, "steil")
                continue
            at = (x * M, y * M, max(z, 0.0) + 50.0)
            number = kinds.get(name, 0) + 1
            actor = base.spawn(name, at, region, 100 + number, masse)
            actor.set_actor_rotation(unreal.Rotator(roll=0.0, pitch=0.0, yaw=rng.uniform(0.0, 360.0)), False)
            actor.set_folder_path("{}/NPC-Tiere/Flaeche".format(region))
            actor.set_editor_property("tags", [unreal.Name(TAG)])
            if name == "Bluetenreh":
                kid = base.spawn("Bluetenkitz", (at[0] + 400.0, at[1] - 300.0, at[2]), region, 100 + number, masse)
                kid.set_folder_path("{}/NPC-Tiere/Flaeche".format(region))
                kid.set_editor_property("tags", [unreal.Name(TAG)])
                kinds["Bluetenkitz"] = kinds.get("Bluetenkitz", 0) + 1
            kinds[name] = number
            taken.append((x, y))
            counts[region] = counts.get(region, 0) + 1
        if heights:
            log("{}: {} Bodenpunkte, Höhe {:.0f} bis {:.0f} m".format(region, len(points), heights[0] / M, heights[-1] / M))

    unreal.EditorLoadingAndSavingUtils.save_map(WORLD[0], WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("Gruppen: {} ({} alte entfernt)".format(counts, len(old)))
    log("Arten: {}".format(dict(sorted(kinds.items()))))
    log("ausgelassen: {}".format(skipped))


main()
