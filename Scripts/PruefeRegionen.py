"""11.12.2026 (Boris: "viele Kreaturen in falschen Regionen"): lists every enemy group, placed creature and NPC animal
group of L_Vael with the region it stands in now (the AVaelRegion boxes, as AVaelRegion::GetRegionAt decides it in the
game) and the folder it was placed in. Tools/Welt/regionen_pruefen.py reads the list and finds the strays.
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PruefeRegionen.py" -unattended -nosplash
Writes Saved/Regionen/bestand.json. Also traces down at each one: the landscape under it and the ground height. Changes nothing.
"""
import json
import os

import unreal

WELT = "/Game/Vael/Maps/L_Vael"
AUS = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Regionen", "bestand.json")


def log(text):
    unreal.log_warning("[Regionen] " + text)


def boden(world, x, y):
    """Which landscape lies under a place and its height (cm); None where there is none"""
    hits = unreal.SystemLibrary.line_trace_multi(world, unreal.Vector(x, y, 400000.0), unreal.Vector(x, y, -100000.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    for hit in hits or []:
        t = hit.to_tuple()
        if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
            proxy = t[9]
            try:
                parent = proxy.get_landscape_actor() if isinstance(proxy, unreal.LandscapeStreamingProxy) else proxy
            except Exception:  # noqa: BLE001
                parent = None
            return (parent or proxy).get_actor_label(), round(t[4].z)
    return None, None


def main():
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(WELT):
        log("konnte L_Vael nicht laden")
        return
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    out = {"regionen": [], "spawner": [], "tiere": [], "wesen": [], "andere": []}
    for a in actors:
        t = a.get_actor_location()
        where = [round(t.x), round(t.y), round(t.z)]
        folder = str(a.get_folder_path())
        tags = [str(x) for x in a.tags]
        wanted = isinstance(a, (unreal.VaelCreatureSpawner, unreal.VaelWildlife, unreal.Pawn)) or a.get_class().get_name().startswith("Vael")
        land, hoehe = boden(world, t.x, t.y) if wanted and not isinstance(a, unreal.VaelRegion) else (None, None)
        if isinstance(a, unreal.VaelRegion):
            o, e = a.get_actor_bounds(False)
            out["regionen"].append({"name": str(a.get_editor_property("region_name")), "ganz": bool(a.get_editor_property("covers_whole_level")),
                                    "box": [o.x - e.x, o.y - e.y, o.x + e.x, o.y + e.y], "label": a.get_actor_label(),
                                    "prio": a.get_editor_property("priority"),
                                    "teil_von": (a.get_editor_property("corruption_from").get_actor_label() if a.get_editor_property("corruption_from") else "")})
        elif isinstance(a, unreal.VaelCreatureSpawner):
            kind = a.get_editor_property("creature_kind")
            out["spawner"].append({"art": kind.get_name() if kind else "", "ort": where, "ordner": folder, "label": a.get_actor_label(),
                                   "tags": tags, "anzahl": a.get_editor_property("count"), "land": land, "boden": hoehe})
        elif isinstance(a, unreal.VaelWildlife):
            mesh = a.get_editor_property("animal_mesh")
            out["tiere"].append({"mesh": mesh.get_path_name() if mesh else "", "ort": where, "ordner": folder, "label": a.get_actor_label(), "tags": tags, "land": land, "boden": hoehe})
        elif isinstance(a, unreal.VaelEncounterDirector):
            table = a.get_editor_property("table")
            packs = []
            for p in (table.get_editor_property("packs") if table else []):
                data, kind = p.get_editor_property("creature_data"), p.get_editor_property("creature_kind")
                packs.append(data.get_name() if data else (kind.get_name() if kind else "?"))
            out["andere"].append({"klasse": "VaelEncounterDirector", "ort": where, "ordner": folder, "label": a.get_actor_label(), "land": land,
                                  "boden": hoehe, "tabelle": table.get_path_name() if table else "", "packs": packs})
        elif a.get_class().get_name().startswith("Vael"):
            out["andere"].append({"klasse": a.get_class().get_name(), "ort": where, "ordner": folder, "label": a.get_actor_label(), "land": land, "boden": hoehe})
        elif isinstance(a, unreal.Pawn):
            out["wesen"].append({"klasse": a.get_class().get_name(), "ort": where, "ordner": folder, "label": a.get_actor_label(), "tags": tags, "land": land, "boden": hoehe})
    os.makedirs(os.path.dirname(AUS), exist_ok=True)
    json.dump(out, open(AUS, "w", encoding="utf-8"), indent=0, ensure_ascii=False)
    log("Regionen {} Spawner {} Tiere {} Wesen {} -> {}".format(len(out["regionen"]), len(out["spawner"]), len(out["tiere"]), len(out["wesen"]), AUS))


main()
