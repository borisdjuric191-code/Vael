# Inventur vor dem Zusammenlegen (09.12.2026): welche Eingänge in L_Vael führen in andere Level, was steht in den Innenleveln
import json
import os

import unreal

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "karten_inventur.json")
result = {}


def describe(path, load_wp):
    if not levels.load_level(path):
        return {"fehler": "nicht geladen"}
    if load_wp:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    info = {"eingaenge": [], "klassen": {}, "beete": 0}
    lo, hi = [1e18] * 3, [-1e18] * 3
    for a in editor.get_all_level_actors():
        cls = a.get_class().get_name()
        info["klassen"][cls] = info["klassen"].get(cls, 0) + 1
        if "Garden" in cls or "Bed" in cls or "Clutch" in cls:
            info["beete"] += 1
        if isinstance(a, unreal.VaelCaveEntrance):
            l = a.get_actor_location()
            info["eingaenge"].append({"label": a.get_actor_label(), "ziel": str(a.get_editor_property("target_level")),
                                      "in_level": a.get_editor_property("bInLevel"), "ort_m": [round(l.x / 100), round(l.y / 100), round(l.z / 100)],
                                      "rueckkehr": [a.get_editor_property("return_place").x, a.get_editor_property("return_place").y],
                                      "tags": [str(t) for t in a.get_editor_property("tags")]})
        if not load_wp and not isinstance(a, (unreal.DirectionalLight, unreal.SkyLight, unreal.ExponentialHeightFog, unreal.PostProcessVolume, unreal.SkyAtmosphere)):
            o, e = a.get_actor_bounds(False)
            if e.x < 50000:
                for i, (c, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
                    lo[i] = min(lo[i], c - x)
                    hi[i] = max(hi[i], c + x)
    if not load_wp:
        info["groesse_cm"] = [lo, hi]
    if load_wp:
        info["klassen"] = {k: v for k, v in info["klassen"].items() if k.startswith("Vael") or k.startswith("BP_")}
    return info


result["L_Glutkammer"] = describe("/Game/Vael/Maps/Refugium/L_Glutkammer", False)
result["L_Seherturm"] = describe("/Game/Vael/Maps/Seherturm/L_Seherturm", False)
result["L_Urbaum"] = describe("/Game/Vael/Maps/Refugium/L_Urbaum", False)
result["L_Vael"] = describe("/Game/Vael/Maps/L_Vael", True)
with open(OUT, "w", encoding="utf-8") as f:
    json.dump(result, f, indent=1, ensure_ascii=False)
unreal.log_warning("[Inventur] fertig: " + OUT)
