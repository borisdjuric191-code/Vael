"""
Die sieben Sturmtiere in den Gebieten der Sturmzinnen (Nachtziel E1, 04.12.2026). Meine Zuordnung nach Wesen und Lore:

  Donnerbock    Flanken der Hörner und der Sattel (Kletterer, Stampfen auf Fels)
  Grollhetzer   die Pässe: Lückenpass und Nackenweg (Wind, jagt im Rudel)
  Donnerwiesel  Blitzfeld und Hänge darum (immer zu dritt: Blitzdreieck)
  Grabhirsch    dunkler Schneewald in den Tälern (Nadelschauer, Frost)
  Mnemoth       Horngletscher und Eisfeld (groß, langsam, allein)
  Schleiermahr  Kraterrand ums Auge und die Akademie (nachts)
  Scherbenuhu   Doppeluhu-Horste und das Archiv im Fels
  Bannkatze     die Ruinen um die Akademie (verwilderte Akademie-Vertraute, zu zweit)
  Lawinenschrat Schneehänge unter den Hörnern (allein, Elite)
  Sturmhulda    führt die Wilde Jagd: bei einem Grollhetzer-Rudel und beim Blitzfeld (Elite)

Je Platz ein AVaelCreatureSpawner (Tag VaelSZTiere, Ordner Sturmzinnen/Tiere); ein neuer Lauf ersetzt nur das.
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/PlaceSturmtiere.py
"""
import array
import json
import math
import os

import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
TAG = "VaelSZTiere"
FOLDER = "Sturmzinnen/Tiere"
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


def ground(x, y):
    ix = int(min(max(round((x - X0) / STEP), 0), NX - 1))
    iy = int(min(max(round((y - Y0) / STEP), 0), NY - 1))
    return (heights[iy * NX + ix] - 32768) / 128.0


def log(text):
    unreal.log_warning("[Sturmtiere] " + text)


# (Art, Datenklasse, Plätze (x, y), Anzahl je Platz, Streuung m)
PLAETZE = [
    ("Donnerbock", unreal.VaelDonnerbockData, [(4520, 5380), (4700, 5520), (4380, 5600)], 2, 6.0),
    ("Grollhetzer", unreal.VaelGrollhetzerData, [(3760, 4020), (3880, 3940), (3150, 5800), (3420, 5760)], 3, 5.0),
    ("Donnerwiesel", unreal.VaelDonnerwieselData, [(3230, 5040), (3150, 5160)], 3, 4.0),
    ("Grabhirsch", unreal.VaelGrabhirschData, [(3790, 4230), (3330, 4700), (3560, 5420)], 1, 3.0),
    ("Mnemoth", unreal.VaelMnemothData, [(4860, 5470), (5150, 5660)], 1, 0.0),
    ("Schleiermahr", unreal.VaelSchleiermahrData, [(4100, 4900), (3830, 4900), (4040, 5180)], 1, 0.0),
    ("Scherbenuhu", unreal.VaelScherbenuhuData, [(4470, 6000), (3810, 5480)], 2, 5.0),
    ("Bannkatze", unreal.VaelBannkatzeData, [(3980, 4760), (3870, 5060)], 2, 4.0),
    ("Lawinenschrat", unreal.VaelLawinenschratData, [(4300, 5750), (4640, 5250)], 1, 0.0),
    ("Sturmhulda", unreal.VaelSturmhuldaData, [(3180, 5830), (3260, 5090)], 1, 0.0),
]


def main():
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
    n = 0
    for name, kind, spots, count, spread in PLAETZE:
        for i, (x, y) in enumerate(spots):
            spawner = editor.spawn_actor_from_class(unreal.VaelCreatureSpawner, unreal.Vector(x * M, y * M, (ground(x, y) + 1.5) * M),
                                                    unreal.Rotator(0, 0, 0))
            spawner.set_editor_property("creature_kind", kind.static_class())
            spawner.set_editor_property("count", count)
            spawner.set_editor_property("spread", spread * M)
            spawner.set_actor_label("{} {}".format(name, i + 1))
            spawner.set_folder_path(FOLDER)
            spawner.set_editor_property("tags", [unreal.Name(TAG)])
            n += 1
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {} Spawner ({} alte entfernt)".format(n, len(old)))


main()
