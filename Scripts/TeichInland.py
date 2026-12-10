"""10.12.2026: moves the pond of the Kesselgrund inland (Boris: "Dann machen wir es so wie du empfiehlst").

Since the rebuilt ground of 09.12 (GelaendeImport.py) a sea arm runs where the pond stood: its spot is a small hump on the
shore and the whole ensemble (water, reed, shrine, stones, dead wood) hung ~50 m in the air. The pond goes to the flat west
edge of the plateau, into a gentle hollow carved for it, every piece set on the new ground.

Three phases (VAEL_TEICH_PHASE), each a commandlet run:
    bericht  reports the chosen spot, the ensemble and what stands there; changes nothing
    mulde    carves the hollow into the base edit layer (things standing in it move with the ground) and saves;
             then run Scripts/LandschaftNanite.py in the editor so the game and the traces see the new ground
    umzug    moves the ensemble, sets every piece on the ground, drops floating things near the old spot, saves;
             and points the water masks at the new place; AM_Orte.json gets the new place, then
             PlaceAschenmarkNidAdern.py / PlaceAschenmarkKulisse.py run again
    wasser   only points the water masks (MaskOrigin) at where the water stands
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/TeichInland.py -unattended -nosplash -AllowCommandletRendering
"""
import array
import json
import math
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WELT = "/Game/Vael/Maps/L_Vael"
PHASE = os.environ.get("VAEL_TEICH_PHASE", "bericht")
RAW = os.path.join(ROOT, "Saved", "Gelaende", "Teich_Aschenmark.r16")
STATE = os.path.join(ROOT, "Saved", "Gelaende", "Teich.json")
ORTE_FILE = os.path.join(ROOT, "Scripts", "Data", "Welt", "AM_Orte.json")
ENSEMBLE = "Kesselgrund (aus L_Aschenmark)"
SEARCH = (695.0, 690.0, 30.0)          # where to look for the flattest spot (m): centre and half size
DEPTH = 0.45                           # water depth in the middle (m)
BANK = 6.0                             # bank from the water edge up to the old ground (m)
BLEND = 10.0                           # then blend back into the old ground (m)
SINK = 0.5                             # water this far below the ground round it (m)
REMOVABLE = ("Streu", "Fuell", "Füll", "Pflanz", "Gestruepp", "Fels", "Baum", "Totholz", "Gras", "Bodendetail", "Deko")
SKIP_CLASSES = ("Landscape", "VaelRegion", "Light", "Sky", "Fog", "Cloud", "PostProcess", "WorldDataLayers", "MiniMap",
                "Volume", "Brush", "WorldSettings", "LevelBounds", "VaelIndoorLevel", "VaelNidVeins", "Instanced")
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(text):
    unreal.log_warning("[Teich] " + text)


def place(actor, location, sweep=False, teleport=False):
    """Moves an actor so that saving keeps it: without modify() the package is not marked dirty and the move is lost"""
    actor.modify()
    actor.set_actor_location(location, sweep, teleport)


def smooth(e0, e1, x):
    t = min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


class Heights:
    """The base edit layer of one landscape as raw 16 bit, read and written in world metres"""

    def __init__(self, landscape):
        self.landscape = landscape
        r = unreal.VaelWorldBuilder.export_landscape_heights(landscape, RAW)
        ok, (self.mx, self.my, self.sx, self.sy) = (True, r) if len(r) == 4 else (r[0], r[1:])
        if not ok:
            raise RuntimeError("Export fehlgeschlagen")
        self.loc, self.scale = landscape.get_actor_location(), landscape.get_actor_scale3d()
        self.data = array.array("H")
        self.data.frombytes(open(RAW, "rb").read())

    def index(self, xm, ym):
        return (xm * 100.0 - self.loc.x) / self.scale.x - self.mx, (ym * 100.0 - self.loc.y) / self.scale.y - self.my

    def world(self, i, j):
        return (self.loc.x + (i + self.mx) * self.scale.x) / 100.0, (self.loc.y + (j + self.my) * self.scale.y) / 100.0

    def to_m(self, v):
        return (self.loc.z + (v - 32768.0) / 128.0 * self.scale.z) / 100.0

    def to_raw(self, zm):
        return int(round(min(max((zm * 100.0 - self.loc.z) / self.scale.z * 128.0 + 32768.0, 0), 65535)))

    def at(self, xm, ym):
        i, j = self.index(xm, ym)
        i0, j0 = int(i), int(j)
        fi, fj = i - i0, j - j0
        d, sx = self.data, self.sx
        a, b = d[j0 * sx + i0], d[j0 * sx + i0 + 1]
        c, e = d[(j0 + 1) * sx + i0], d[(j0 + 1) * sx + i0 + 1]
        return self.to_m((a * (1 - fi) + b * fi) * (1 - fj) + (c * (1 - fi) + e * fi) * fj)


def load_world():
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(WELT)
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    return world, [a for a in editor.get_all_level_actors() if a is not None]


def aschenmark_landscape(actors):
    for a in actors:
        if type(a) is unreal.Landscape and a.get_actor_label().replace(" ", "_") == "Aschenmark_Gelaende":
            return a
    raise RuntimeError("Aschenmark-Landschaft fehlt")


def ensemble(actors, old):
    """The pond and what belongs to it: everything of the old pond level within 25 m of the water, the shrine replacement
    and the animals placed at the pond"""
    out = []
    for a in actors:
        f, p = str(a.get_folder_path()), a.get_actor_location()
        d = math.hypot(p.x / 100.0 - old[0], p.y / 100.0 - old[1])
        if f.startswith(ENSEMBLE) and d < 25.0:
            out.append(a)
        elif f == "Aschenmark/Kulisse/Platzhalter-Ersatz" and d < 15.0:
            out.append(a)
        elif f == "Aschenmark/NPC-Tiere" and d < 40.0:
            out.append(a)
        elif f == "Fuellung/Nebel" and d < 45.0:
            out.append(a)
    return out


def water_actor(actors):
    for a in actors:
        if str(a.get_folder_path()) == ENSEMBLE + "/Teich/Kulisse/Wasser" and a.get_actor_label().startswith("Teichwasser"):
            return a
    raise RuntimeError("Teichwasser fehlt")


def water_radius(actors):
    r = 0.0
    for a in actors:
        if str(a.get_folder_path()) == ENSEMBLE + "/Teich/Kulisse/Wasser":
            origin, ext = a.get_actor_bounds(False)
            r = max(r, ext.x / 100.0, ext.y / 100.0)
            log("Wasser {}: Mitte ({:.1f}, {:.1f}) Ausdehnung {:.1f} x {:.1f} m".format(a.get_actor_label(), origin.x / 100, origin.y / 100, ext.x / 50, ext.y / 50))
    return r


def choose_spot(h, rw):
    """The spot in SEARCH whose ground within the pond and its bank varies least"""
    cx, cy, half = SEARCH
    best = None
    reach = rw + BANK
    for gx in range(int(-half), int(half) + 1, 2):
        for gy in range(int(-half), int(half) + 1, 2):
            x, y = cx + gx, cy + gy
            vals = [h.at(x + dx, y + dy) for dx in range(-int(reach), int(reach) + 1, 3) for dy in range(-int(reach), int(reach) + 1, 3)
                    if math.hypot(dx, dy) <= reach]
            spread = max(vals) - min(vals)
            if best is None or spread < best[0]:
                best = (spread, x, y)
    return best


def profile(r, rw, wz, ground):
    """New ground at distance r from the middle: a shallow bowl under the water, a bank up to the old ground, then the old ground"""
    if r <= rw:
        return wz - 0.05 - DEPTH * (1.0 - (r / rw) ** 2)
    bank = wz - 0.05 + (ground - (wz - 0.05)) * smooth(rw, rw + BANK, r)
    return bank + (ground - bank) * smooth(rw + BANK * 0.5, rw + BANK + BLEND, r)


def main():
    world, actors = load_world()
    teich_ort = json.load(open(ORTE_FILE, encoding="utf-8"))["places"]["Teich"]
    land = aschenmark_landscape(actors)
    h = Heights(land)
    log("Landschaft: Raster {:.0f} cm, {} x {} ab ({}, {})".format(land.get_actor_scale3d().x, h.sx, h.sy, h.mx, h.my))
    water = water_actor(actors)
    wl = water.get_actor_location()
    old = (wl.x / 100.0, wl.y / 100.0, wl.z / 100.0)
    rw = water_radius(actors)
    state = json.load(open(STATE)) if os.path.exists(STATE) else {}
    if PHASE in ("bericht", "mulde") and "neu" not in state:
        spread, nx, ny = choose_spot(h, rw)
        ring = sorted(h.at(nx + math.cos(a / 16.0 * math.pi * 2) * (rw + BANK + 2), ny + math.sin(a / 16.0 * math.pi * 2) * (rw + BANK + 2)) for a in range(16))
        base = ring[len(ring) // 2]
        state = {"alt": list(old), "neu": [nx, ny], "wasser": base - SINK, "radius": rw, "boden": base}
        log("Stelle ({:.0f}, {:.0f}): Boden {:.2f} m, Spanne {:.2f} m, Wasser {:.2f} m, Radius {:.1f} m".format(nx, ny, base, spread, base - SINK, rw))
    nx, ny = state["neu"]
    wz, rw = state["wasser"], state["radius"]
    group = ensemble(actors, old) if PHASE != "umzug" or "umgezogen" not in state else []
    log("Ensemble: {} Teile, alter Teich ({:.1f}, {:.1f}, {:.2f}), Ort in AM_Orte ({}, {})".format(len(group), old[0], old[1], old[2], teich_ort["x"], teich_ort["y"]))
    reach = rw + BANK + BLEND
    near = []
    for a in actors:
        p = a.get_actor_location()
        d = math.hypot(p.x / 100.0 - nx, p.y / 100.0 - ny)
        if d < reach and a not in group and type(a) is not unreal.Landscape and not any(s in a.get_class().get_name() for s in SKIP_CLASSES):
            near.append((d, a))
    for d, a in sorted(near, key=lambda t: t[0])[:40]:
        log("am neuen Platz {:.0f} m: {} | {} | {}".format(d, a.get_actor_label(), a.get_folder_path(), a.get_class().get_name()))

    if PHASE == "bericht":
        return
    if PHASE == "mulde":
        carve(world, h, land, state, near)
    elif PHASE == "umzug":
        move(world, actors, group, state)
        water_masks(actors)
    elif PHASE == "wasser":
        water_masks(actors)


def carve(world, h, land, state, near):
    nx, ny = state["neu"]
    wz, rw = state["wasser"], state["radius"]
    reach = rw + BANK + BLEND
    delta = {}
    i0, j0 = h.index(nx - reach - 2, ny - reach - 2)
    i1, j1 = h.index(nx + reach + 2, ny + reach + 2)
    changed = 0
    for j in range(max(int(j0), 0), min(int(j1) + 2, h.sy)):
        for i in range(max(int(i0), 0), min(int(i1) + 2, h.sx)):
            x, y = h.world(i, j)
            r = math.hypot(x - nx, y - ny)
            if r > reach:
                continue
            k = j * h.sx + i
            g = h.to_m(h.data[k])
            z = profile(r, rw, wz, g)
            if abs(z - g) > 0.005:
                h.data[k] = h.to_raw(z)
                changed += 1
    open(RAW, "wb").write(h.data.tobytes())
    if not unreal.VaelWorldBuilder.import_landscape_heights(land, RAW):
        raise RuntimeError("Import fehlgeschlagen")
    log("Mulde: {} Höhenpunkte geändert".format(changed))
    gone = moved = 0
    for d, a in near:
        p = a.get_actor_location()
        x, y = p.x / 100.0, p.y / 100.0
        text = str(a.get_folder_path()) + " " + a.get_actor_label()
        g_old = state.get("boden", wz + SINK)
        dz = profile(d, rw, wz, g_old) - g_old
        if d < rw + 1.5 and any(w.lower() in text.lower() for w in REMOVABLE):
            editor.destroy_actor(a)
            gone += 1
        elif d < rw + 2.0 and isinstance(a, (unreal.VaelWildlife, unreal.VaelCreatureSpawner)):
            # animals and spawners standing where the water comes go out onto the bank
            k = (rw + BANK) / max(d, 0.5)
            ax, ay = nx + (x - nx) * k, ny + (y - ny) * k
            place(a, unreal.Vector(ax * 100.0, ay * 100.0, p.z), False, False)
            log("ans Ufer gesetzt: {} ({})".format(a.get_actor_label(), a.get_folder_path()))
            moved += 1
        elif abs(dz) > 0.02:
            place(a, unreal.Vector(p.x, p.y, p.z + dz * 100.0), False, False)
            moved += 1
    log("am neuen Platz: {} entfernt (im Wasser), {} mit dem Boden gesenkt".format(gone, moved))
    json.dump(state, open(STATE, "w"), indent=1)
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("Mulde fertig, jetzt LandschaftNanite.py im Editor")


def water_masks(actors):
    """The pond water (M_Water_Puddle) draws its round outline from MaskOrigin, a world place (the corner of the plane), set
    when the pond was ported: it has to follow the water, or the water is invisible at its new place"""
    mel = unreal.MaterialEditingLibrary
    for a in actors:
        if str(a.get_folder_path()) != ENSEMBLE + "/Teich/Kulisse/Wasser":
            continue
        m = a.static_mesh_component.get_material(0)
        if not isinstance(m, unreal.MaterialInstanceConstant):
            continue
        size = mel.get_material_instance_scalar_parameter_value(m, "MaskSize")
        p = a.get_actor_location()
        mel.set_material_instance_vector_parameter_value(m, "MaskOrigin", unreal.LinearColor(p.x - size * 0.5, p.y - size * 0.5, 0.0, 0.0))
        mel.update_material_instance(m)
        unreal.EditorAssetLibrary.save_loaded_asset(m, False)
        log("Wassermaske {} -> ({:.0f}, {:.0f})".format(m.get_name(), p.x - size * 0.5, p.y - size * 0.5))


def ground(world, x, y):
    """Landscape height at a world place in cm (traces skip everything else), None if there is none"""
    ignore = []
    for _ in range(8):
        hits = unreal.SystemLibrary.line_trace_multi(world, unreal.Vector(x, y, 400000.0), unreal.Vector(x, y, -100000.0),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
        blocker = None
        for hit in hits or []:
            t = hit.to_tuple()
            if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
                return t[4].z
            blocker = t[9]
        if blocker is None:
            return None
        ignore.append(blocker)
    return None


def move(world, actors, group, state):
    if state.get("umgezogen"):
        log("schon umgezogen")
        return
    ox, oy, oz = state["alt"]
    nx, ny = state["neu"]
    wz = state["wasser"]
    dx, dy = (nx - ox) * 100.0, (ny - oy) * 100.0
    base = oz * 100.0 - 10.0            # the old flat ground the pond was built on: the water stood 10 cm above it
    rigid_water = (ENSEMBLE + "/Teich/Kulisse/Wasser", )
    shrine = [a for a in group if "Schrein" in str(a.get_folder_path()) or "Schrein" in a.get_actor_label()]
    # the shrine moves as one: its lowest corner on the ground
    sz = None
    for a in shrine:
        p = a.get_actor_location()
        g = ground(world, p.x + dx, p.y + dy)
        if g is not None:
            sz = g if sz is None else min(sz, g)
    shrine_dz = (sz - base) if sz is not None else (wz * 100.0 - base)
    counts = {}
    for a in group:
        p = a.get_actor_location()
        f = str(a.get_folder_path())
        x, y = p.x + dx, p.y + dy
        if f in rigid_water or f == ENSEMBLE + "/Teich":
            z = p.z - oz * 100.0 + wz * 100.0
            kind = "Wasser"
        elif a in shrine:
            z = p.z + shrine_dz
            kind = "Schrein"
        elif f == "Fuellung/Nebel":
            z = p.z - oz * 100.0 + wz * 100.0
            kind = "Nebel"
        else:
            g = ground(world, x, y)
            above = p.z - base
            if f == "Aschenmark/NPC-Tiere":
                old_g = ground(world, p.x, p.y)
                above = p.z - (old_g if old_g is not None and p.z - old_g < 300.0 else base)
            z = (g if g is not None else wz * 100.0) + max(above, -60.0)
            kind = "Boden"
        place(a, unreal.Vector(x, y, z), False, False)
        counts[kind] = counts.get(kind, 0) + 1
    log("umgezogen: {}".format(counts))
    # whatever still hangs in the air round the old spot (left by the new coast) goes down onto the ground, or is listed
    dropped, gone, lowered, listed = 0, 0, 0, []
    rw = state["radius"]
    for a in actors:
        if a in group or type(a) is unreal.Landscape or any(s in a.get_class().get_name() for s in SKIP_CLASSES) \
                or a.get_actor_label().startswith(("Kuestenwand", "Randwand", "Meer")):
            continue
        p = a.get_actor_location()
        # animals and spawners where the new water is go out onto the bank
        d_new = math.hypot(p.x / 100.0 - nx, p.y / 100.0 - ny)
        if d_new < rw + 2.0 and isinstance(a, (unreal.VaelWildlife, unreal.VaelCreatureSpawner)):
            k = (rw + BANK) / max(d_new, 0.5)
            bx, by = (nx + (p.x / 100.0 - nx) * k) * 100.0, (ny + (p.y / 100.0 - ny) * k) * 100.0
            g = ground(world, bx, by)
            place(a, unreal.Vector(bx, by, (g if g is not None else p.z) + 20.0))
            log("ans Ufer gesetzt: {} ({})".format(a.get_actor_label(), a.get_folder_path()))
            continue
        if d_new < rw + BANK + BLEND:
            # standing round the hollow: down with the ground (the move in phase mulde was not kept)
            dz = profile(d_new, rw, wz, state["boden"]) - state["boden"]
            if abs(dz) > 0.02:
                place(a, unreal.Vector(p.x, p.y, p.z + dz * 100.0))
                lowered += 1
            continue
        if math.hypot(p.x / 100.0 - ox, p.y / 100.0 - oy) > 150.0 or abs(p.z) < 1.0:
            continue
        g = ground(world, p.x, p.y)
        if g is None or p.z - g < 500.0:
            continue
        text = str(a.get_folder_path()) + " " + a.get_actor_label()
        if g > 150.0:
            place(a, unreal.Vector(p.x, p.y, g + 20.0), False, False)
            dropped += 1
        elif any(w.lower() in text.lower() for w in REMOVABLE + ("Abdruecke",)):
            editor.destroy_actor(a)        # scenery hanging over the new sea
            gone += 1
        else:
            listed.append("{} ({})".format(a.get_actor_label(), a.get_folder_path()))
    log("{} am neuen Platz mit dem Boden gesenkt".format(lowered))
    log("schwebend am alten Platz: {} auf den Boden gesetzt, {} Streu über dem Meer entfernt, {} über Wasser gelassen: {}".format(
        dropped, gone, len(listed), ", ".join(listed[:20])))
    orte = json.load(open(ORTE_FILE, encoding="utf-8"))
    orte["places"]["Teich"] = {"x": round(nx, 1), "y": round(ny, 1), "z": round(wz, 2)}
    json.dump(orte, open(ORTE_FILE, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    state["umgezogen"] = True
    json.dump(state, open(STATE, "w"), indent=1)
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig")


main()
