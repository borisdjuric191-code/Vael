# Setzt einen Innenraum in die offene Welt L_Vael, neben das Land (Boris 09.12.2026: "nur noch eine Karte, an der wir alles
# bearbeiten"). Wie die Höhlen des Eisenschlunds (PortHoehlenToWelt.py) und die Halle im Urbaum (BuildUrbaumRefugium.py):
#
# - der Raum liegt südlich des Landes (das Land beginnt bei X 0), 100 m hoch; World Partition streamt nach X/Y, darum nicht darunter
# - keine eigene Sonne, kein eigener Himmel, kein eigener Nebel: die Nachbearbeitung gilt nur im Raum (mit Vorrang vor der der Welt),
#   ein dunkles Dach hoch über dem Boden hält Sonne und Himmel draußen (über der Kamera, also nie zu sehen)
# - der Innenraum-Marker wird eine Box um den Raum (bWholeLevel aus) mit dem Namen des Ortes, immer geladen; ebenso die Regionen
# - Türen innerhalb des Raums (Treppen von Etage zu Etage) springen um den Versatz mit
# - der Spielerstart wird zum Ankunftspunkt (TargetPoint, Tag VaelAnkunft_<Ort>): dorthin führen Eingang und Cheat
#
# Alles, was hereinkommt, trägt den Tag des Ortes; ein neuer Lauf entfernt erst alles mit diesem Tag.
# Wo die Räume liegen: Scripts/Data/Welt/Innenraeume.json (Mitte unten des Raums, in Metern).
import json
import os

import unreal

WELT = "/Game/Vael/Maps/L_Vael"
BATCH = 300
DACH_HOEHE = 4500.0
SKIP = (unreal.Landscape, unreal.LandscapeProxy, unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere,
        unreal.ExponentialHeightFog, unreal.VolumetricCloud)
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ORTE = os.path.join(PROJECT, "Scripts", "Data", "Welt", "Innenraeume.json")

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(message):
    unreal.log_warning("[Einbau] " + str(message))


def welt():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def ort(name):
    with open(ORTE, encoding="utf-8") as f:
        return json.load(f)["orte"][name]


def lade_welt():
    if not levels.load_level(WELT):
        raise RuntimeError("konnte " + WELT + " nicht öffnen")
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("konnte nicht alle Actors laden: {}".format(error))
    return welt()


def boden(world, x, y, top=60000.0, bottom=-20000.0):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, top), unreal.Vector(x, y, bottom),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[4].z if hit is not None else None


def einbauen(name, tag, ordner, belichtung=0.7, instanzen=False):
    """Bringt den gerade offenen Raum (gebaut oder geladen) nach L_Vael an seinen Ort. Gibt (Welt, Versatz, Ankunft, Actors) zurück;
    gespeichert wird mit speichern(). instanzen: die einzelnen Teile werden Instanzen, ein Actor je 64-m-Feld (wie die Höhlen: jedes
    Teil als eigener Actor ließ World Partition ruckeln); was im Spiel versteckt ist (unsichtbare Sperren), bleibt einzeln."""
    quelle = welt()
    alle = [a for a in editor.get_all_level_actors() if not isinstance(a, SKIP) and a.get_attach_parent_actor() is None]
    starts = [a for a in alle if isinstance(a, unreal.PlayerStart)]
    alle = [a for a in alle if not isinstance(a, unreal.PlayerStart)]
    lo, hi = [1e18] * 3, [-1e18] * 3
    for a in alle:
        if isinstance(a, (unreal.PostProcessVolume, unreal.VaelIndoorLevel, unreal.VaelRegion)):
            continue
        o, e = a.get_actor_bounds(False)
        if e.x > 50000 or e.y > 50000:
            continue
        for i, (c, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
            lo[i], hi[i] = min(lo[i], c - x), max(hi[i], c + x)
    start = starts[0].get_actor_location() if starts else unreal.Vector((lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, 0.0)
    log("{}: {} Actors, {:.0f} x {:.0f} m".format(name, len(alle), (hi[0] - lo[0]) / 100, (hi[1] - lo[1]) / 100))
    texte = [unreal.VaelWorldBuilder.copy_actors_as_text(quelle, alle[i:i + BATCH]) for i in range(0, len(alle), BATCH)]

    world = lade_welt()
    alt = [a for a in editor.get_all_level_actors() if unreal.Name(tag) in a.get_editor_property("tags")]
    for a in alt:
        editor.destroy_actor(a)
    log("{} Actors des letzten Laufs entfernt".format(len(alt)))

    o = ort(name)
    # der Ort nennt die Mitte unten des Raums
    versatz = unreal.Vector(o["x"] * 100.0 - (lo[0] + hi[0]) / 2, o["y"] * 100.0 - (lo[1] + hi[1]) / 2, o["z"] * 100.0)
    mitte = unreal.Vector(o["x"] * 100.0, o["y"] * 100.0, o["z"] * 100.0)
    gx, gy = (hi[0] - lo[0]) / 2, (hi[1] - lo[1]) / 2
    schieb = lambda v: unreal.Vector(v.x + versatz.x, v.y + versatz.y, v.z + versatz.z)

    neu = []
    for text in texte:
        for actor in unreal.VaelWorldBuilder.paste_actors_from_text(world, text):
            if actor.get_attach_parent_actor() is None:
                actor.set_actor_location(schieb(actor.get_actor_location()), False, True)
            f = str(actor.get_folder_path())
            actor.set_folder_path("{}/{}".format(ordner, f if f and f != "None" else "Sonstiges"))
            actor.set_editor_property("tags", list(actor.get_editor_property("tags")) + [unreal.Name(tag)])
            if isinstance(actor, unreal.PostProcessVolume):
                actor.set_editor_property("unbound", False)
                actor.set_actor_location(unreal.Vector(mitte.x, mitte.y, mitte.z + 1000.0), False, True)
                actor.set_actor_scale3d(unreal.Vector(gx / 100.0 + 20.0, gy / 100.0 + 20.0, 120.0))
                actor.set_editor_property("blend_radius", 2000.0)
                actor.set_editor_property("priority", 50.0)
                s = actor.get_editor_property("settings")
                s.set_editor_property("override_auto_exposure_method", True)
                s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM)
                s.set_editor_property("override_auto_exposure_bias", True)
                s.set_editor_property("auto_exposure_bias", s.get_editor_property("auto_exposure_bias") + belichtung)
                actor.set_editor_property("settings", s)
            elif isinstance(actor, unreal.VaelIndoorLevel):
                actor.set_editor_property("bWholeLevel", False)
                actor.set_actor_location(unreal.Vector(mitte.x, mitte.y, mitte.z + 1000.0), False, True)
                actor.set_editor_property("extent", unreal.Vector(gx + 2000.0, gy + 2000.0, 6000.0))
                if not str(actor.get_editor_property("place_name")):
                    actor.set_editor_property("place_name", unreal.Text(name))
                actor.set_editor_property("is_spatially_loaded", False)
            elif isinstance(actor, unreal.VaelRegion):
                actor.set_editor_property("is_spatially_loaded", False)
            elif isinstance(actor, unreal.VaelCaveEntrance) and actor.get_editor_property("bInLevel"):
                actor.set_editor_property("destination", schieb(actor.get_editor_property("destination")))
            neu.append(actor)
    log("{} Actors eingefügt, Versatz {:.0f} / {:.0f} / {:.0f} m".format(len(neu), versatz.x / 100, versatz.y / 100, versatz.z / 100))

    if instanzen:
        teile = [a for a in neu if isinstance(a, unreal.StaticMeshActor) and not a.is_hidden_ed()
                 and a.static_mesh_component.is_visible()]
        n = unreal.VaelWorldBuilder.instance_static_mesh_actors(world, teile, 6400.0, unreal.Name(tag), ordner + "/Instanzen")
        log("{} von {} Teilen sind jetzt Instanzen".format(n, len(teile)))
        neu = [a for a in neu if a is not None and unreal.SystemLibrary.is_valid(a)]

    ankunft = schieb(start)
    punkt = editor.spawn_actor_from_class(unreal.TargetPoint, ankunft, unreal.Rotator(0, 0, 0))
    punkt.set_actor_label("Ankunft " + name)
    punkt.set_folder_path(ordner)
    punkt.set_editor_property("tags", [unreal.Name(tag), unreal.Name("VaelAnkunft_" + name)])
    punkt.set_editor_property("is_spatially_loaded", False)       # der Cheat sucht ihn von überall

    # das Dach: hält Sonne, Mond und Himmel draußen
    dach = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(mitte.x, mitte.y, mitte.z + DACH_HOEHE + 100.0),
                                         unreal.Rotator(0, 0, 0))
    dach.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube.Cube"))
    dunkel = unreal.load_asset("/Game/Vael/Maps/Blockout/MI_Blockout_Dunkel")
    if dunkel is not None:
        dach.static_mesh_component.set_material(0, dunkel)
    dach.set_actor_scale3d(unreal.Vector(gx / 50.0 + 120.0, gy / 50.0 + 120.0, 2.0))
    dach.static_mesh_component.set_collision_profile_name("NoCollision")
    dach.set_actor_label("Dach " + name)
    dach.set_folder_path(ordner)
    dach.set_editor_property("tags", [unreal.Name(tag)])
    dach.set_editor_property("is_spatially_loaded", False)
    return world, versatz, ankunft, neu


def speichern(world):
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
