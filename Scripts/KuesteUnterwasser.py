# Removes single copies of instanced scenery (grass, ground detail, plants) that now stand under the sea (09.12.2026).
# GelaendeImport.py moves copies with the ground only where the old ground was above water, so copies it had lowered to a
# few cm under the water in an earlier run stayed: their tips poked through the surface and the sea drew foam rings round
# them. The coast scenery (tag VaelKuesteKulisse, rocks meant to stand in the water) and the jaw's teeth stay.
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/KuesteUnterwasser.py"
#   VAEL_DRY=1 only counts.
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.environ["VAEL_GELAENDE_NUR_LADEN"] = "1"
import GelaendeImport as G  # noqa: E402  (its main() only runs as the script itself)

DRY = os.environ.get("VAEL_DRY") == "1"
LIMIT = -10.0       # cm: ground lower than this is under the sea
KEEP_TAGS = ("VaelKuesteKulisse",)
# trees, stumps, roots, rocks and the Moderglocke may stand in swamp water on purpose: only grass and plants go
KEEP_MESHES = ("Cypress", "Tree", "Stump", "Roots", "Moderglocke", "Tundra", "Fels", "Rock", "Stein")


def log(text):
    unreal.log_warning("[Unterwasser] " + text)


def main():
    import json
    meta = json.load(open(os.path.join(G.DIR, "Gelaende.json")))
    ground = G.Ground(meta)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(G.WELT)
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    gone, by = 0, {}
    for actor in editor.get_all_level_actors():
        if actor is None or any(unreal.Name(t) in actor.tags for t in KEEP_TAGS):
            continue
        where = str(actor.get_folder_path()) + " " + actor.get_actor_label()
        if any(w in where for w in G.UNDER_WATER_OK) or "brücke" in where.lower() or "bruecke" in where.lower():
            continue
        for comp in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            if comp.static_mesh is None or any(m.lower() in comp.static_mesh.get_name().lower() for m in KEEP_MESHES):
                continue
            remove = []
            for k in range(comp.get_instance_count()):
                t = comp.get_instance_transform(k, True)
                hs = ground.heights(t.translation.x, t.translation.y)
                if hs is not None and hs[1] < LIMIT and t.translation.z < 30.0:
                    remove.append(k)
            if remove:
                gone += len(remove)
                mesh = comp.static_mesh.get_name() if comp.static_mesh else "?"
                key = str(actor.get_folder_path()).split("/")[0] + " " + mesh
                by[key] = by.get(key, 0) + len(remove)
                if not DRY:
                    comp.remove_instances(remove)
    log("{} Kopien unter Wasser {}".format(gone, "(nur gezählt)" if DRY else "entfernt"))
    for key, n in sorted(by.items(), key=lambda kv: -kv[1])[:25]:
        log("  {}: {}".format(key, n))
    if not DRY and gone:
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


main()
