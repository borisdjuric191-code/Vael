# Echtes Wasser für das Meer (Boris 05.12.2026 spät: unter der Hängebrücke lag eine gemusterte Fläche statt Wasser; "mit diesem
# realistischen Wasser, was wir für die Seen verwendet haben").
#
# Das Meer ist eine einzige riesige Ebene ("Meer", BuildVaelWelt.py) mit MI_Water_Meer, dem Teichwasser der Aschenmark. Sie
# endete vor den Sturmzinnen: in Fjorden und Meerenge lag nur der nackte Meeresgrund (die gemusterte Fläche). Neu: das Meer
# reicht bis über die Sturmzinnen und trägt MI_Vael_Meerwasser, eine Instanz von M_GA_Grabenwasser (Wasser des Kratersees,
# Single Layer Water, Wellen in Weltkoordinaten, Schaum an jeder Küste und Felswand), getönt als kaltes, tiefes Meer:
# dunkles Blaugrün, rot wird schnell verschluckt, breiterer Schaumsaum.
# Ein Meer für alle Karten: es gilt auch vor der Aschenmark.
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildMeerwasser.py"
import json
import os

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
PARENT = "/Game/Vael/Welt/Akademie/Materialien/M_GA_Grabenwasser"
PATH = "/Game/VFX/Water/Materials/MI_Vael_Meerwasser"

_SZ = json.load(open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt",
                            "SZ_Orte.json"), encoding="utf-8"))["landschaft"]
SZ_NORTH = _SZ["ursprung_m"][0] + (_SZ["punkte"][0] - 1) * _SZ["schritt_m"]
SZ_EAST = _SZ["ursprung_m"][1] + (_SZ["punkte"][1] - 1) * _SZ["schritt_m"]
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary


def log(text):
    unreal.log_warning("[Meerwasser] " + text)


def material():
    parent = unreal.load_asset(PARENT)
    if parent is None:
        log("M_GA_Grabenwasser fehlt (erst BuildGrabenwasser.py)")
        return None
    folder, name = PATH.rsplit("/", 1)
    mi = unreal.load_asset(PATH) if assets.does_asset_exist(PATH) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(mi, parent)
    for param, c in (("Oberflaeche", (0.012, 0.03, 0.04)), ("Absorption", (0.55, 0.16, 0.1)), ("Streuung", (0.001, 0.005, 0.007))):
        library.set_material_instance_vector_parameter_value(mi, param, unreal.LinearColor(c[0], c[1], c[2], 1.0))
    for param, v in (("Wellen", 1.0), ("Kraeuseln", 1.0), ("SchaumBreite", 110.0), ("Schaum", 0.75), ("Glaette", 0.07)):
        library.set_material_instance_scalar_parameter_value(mi, param, v)
    library.update_material_instance(mi)
    assets.save_loaded_asset(mi, False)
    return mi


def main():
    mi = material()
    if mi is None:
        return
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
        log("konnte " + LEVEL + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs if str(d.get_editor_property("label")) == "Meer"])
    n = 0
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if actor.get_actor_label() == "Meer" and isinstance(actor, unreal.StaticMeshActor):
            actor.modify()
            actor.static_mesh_component.modify()
            actor.static_mesh_component.set_material(0, mi)
            # Ein Meer für alle Karten: es reicht bis über die Sturmzinnen (am 05.12. endete es vor ihnen, unter der Hängebrücke
            # lag darum nur der nackte Meeresgrund). Wächst nur, wird nie kleiner.
            l, sc = actor.get_actor_location(), actor.get_actor_scale3d()
            south, north = min(l.x - sc.x * 50.0, -60000.0), max(l.x + sc.x * 50.0, (SZ_NORTH + 600.0) * 100.0)
            west, east = min(l.y - sc.y * 50.0, -60000.0), max(l.y + sc.y * 50.0, (SZ_EAST + 600.0) * 100.0)
            actor.set_actor_location(unreal.Vector((south + north) * 0.5, (west + east) * 0.5, l.z), False, True)
            actor.set_actor_scale3d(unreal.Vector((north - south) / 100.0, (east - west) / 100.0, 1.0))
            log("Meer reicht jetzt {:.0f}..{:.0f} m / {:.0f}..{:.0f} m".format(south / 100, north / 100, west / 100, east / 100))
            n += 1
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("Meer: {} Fläche(n) mit MI_Vael_Meerwasser".format(n))


main()
