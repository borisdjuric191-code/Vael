"""09.12.2026: writes the heights of every landscape of L_Vael to Saved/Gelaende/<name>.r16 + Gelaende.json (extent in quads,
actor location and scale), for Tools/Welt/gelaende_umriss.py. Reads only, saves nothing.
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/GelaendeExport.py -unattended -nosplash -AllowCommandletRendering
"""
import json
import os

import unreal

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Gelaende")
os.makedirs(OUT, exist_ok=True)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Vael/Maps/L_Vael")
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
info = {}
for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if type(a) is not unreal.Landscape:
        continue
    name = a.get_actor_label().replace(" ", "_")
    raw = os.path.join(OUT, name + ".r16")
    r = unreal.VaelWorldBuilder.export_landscape_heights(a, raw)
    ok, (mx, my, sx, sy) = (True, r) if len(r) == 4 else (r[0], r[1:])
    loc, sc = a.get_actor_location(), a.get_actor_scale3d()
    info[name] = dict(label=a.get_actor_label(), ok=ok, min=[mx, my], size=[sx, sy], location=[loc.x, loc.y, loc.z], scale=[sc.x, sc.y, sc.z])
    unreal.log_warning("[Gelaende] {} {}".format(name, info[name]))
json.dump(info, open(os.path.join(OUT, "Gelaende.json"), "w"), indent=1)
