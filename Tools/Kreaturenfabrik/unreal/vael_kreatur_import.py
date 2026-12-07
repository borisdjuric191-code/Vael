"""
Vael – Kreaturenfabrik, Station 7 (Unreal-Import)
=================================================

Importiert eine aufbereitete Kreatur (SK_<Name>.fbx aus Station 5) einheitlich ins Projekt:
  /Game/Vael/Kreaturen/<Region>/<Name>/
    SK_<Name>           Skelett-Mesh (+ Skelett, Physik-Asset)
    T_<Name>_*          Texturen aus dem FBX
    MI_<Name>           Material-Instanz vom gemeinsamen Kreatur-Master-Material (falls vorhanden)

Ausführen im Unreal-Editor:
  Werkzeuge → Python-Skript ausführen … → diese Datei wählen
  (oder im Ausgabe-Log, Python-Modus:  py "D:/Vael_Tools/vael_kreatur_import.py" "D:/Vael_Quellen/Spannhornkaefer")
Ohne Pfadangabe öffnet sich ein Ordnerdialog.

Voraussetzung: Plugin „Python Editor Script Plugin“ ist aktiv (Bearbeiten → Plugins).
Noch nicht im Skript (folgt, sobald die C++-Klassen stehen): Datensatz DA_<Name> und Blueprint BP_<Name>.
"""
import json, os, sys
import unreal

MASTER_MATERIAL = "/Game/Vael/Materialien/M_Kreatur_Master"   # legt vael_kreatur_master.py an; fehlt es, bleibt das Tripo-Material

def log(msg): unreal.log(f"[Vael] {msg}")

def ordner_waehlen():
    if len(sys.argv) > 1:
        return sys.argv[1]
    try:
        import tkinter, tkinter.filedialog
        root = tkinter.Tk(); root.withdraw()
        return tkinter.filedialog.askdirectory(title="Kreatur-Ordner wählen (enthält kreatur.json)")
    except Exception:
        raise RuntimeError("Bitte den Kreatur-Ordner als Argument angeben.")

def importiere(ordner):
    with open(os.path.join(ordner, "kreatur.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name, region = sb["name_datei"], sb["region"]
    fbx = os.path.join(ordner, "04_export", f"SK_{name}.fbx")
    if not os.path.exists(fbx):
        raise FileNotFoundError(f"{fbx} fehlt – zuerst das Blender-Skript ('binden') ausführen.")
    ziel = f"/Game/Vael/Kreaturen/{region}/{name}"

    # Nur bei einem neuen Modell für eine vorhandene Kreatur werden die Texturen danach eigens aufgefrischt
    schon_da = unreal.EditorAssetLibrary.does_asset_exist(f"{ziel}/SK_{name}")

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", True)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", True)
    ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
    ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", f"SK_{name}")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    pfade = list(task.get_editor_property("imported_object_paths"))
    log(f"importiert: {pfade}")

    eal = unreal.EditorAssetLibrary
    # Texturen und Materialien nach Fabrikregeln umbenennen
    for p in eal.list_assets(ziel, recursive=False):
        a = eal.load_asset(p)
        kurz = p.split(".")[-1]
        if isinstance(a, unreal.Texture2D) and not kurz.startswith("T_"):
            # Tripo-Namen wie "Spannhornkaefer_v3_basecolor" werden zu "T_Spannhornkaefer_basecolor"
            rest = kurz[len(name):].lstrip("_") if kurz.startswith(name) else kurz
            # Tripo benennt nach dem Bildtitel ("armored_dinosaur_3d_model_basecolor"): nur die Art der Textur bleibt
            art = next((a for a in ("basecolor", "normal", "roughness", "metallic") if rest.lower().endswith(a)), None)
            if art is not None:
                rest = art
            kopf, _, schwanz = rest.partition("_")
            if schwanz and kopf[:1] == "v" and kopf[1:].isdigit():
                rest = schwanz
            eal.rename_asset(p, f"{ziel}/T_{name}_{rest}")

    hat_texturen = any(p.split(".")[-1].startswith(f"T_{name}_") for p in eal.list_assets(ziel, recursive=False))
    if schon_da or not hat_texturen:
        texturen_auffrischen(ordner, ziel, name)

    skm = eal.load_asset(f"{ziel}/SK_{name}")
    if skm is None:
        raise RuntimeError("Skelett-Mesh wurde nicht angelegt – Ausgabe-Log prüfen.")

    # Interchange (Standard in UE 5.8) übergeht create_physics_asset der FbxImportUI – daher hier selbst anlegen
    if skm.get_editor_property("physics_asset") is None:
        unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).create_physics_asset(skm)
        log(f"Physik-Asset angelegt: {skm.get_editor_property('physics_asset')}")

    material_anlegen(ziel, name, skm)

    eal.save_directory(ziel)
    log(f"Fertig: {sb['name']} liegt in {ziel}")


def importiere_requisite(ordner):
    """Pflanze, Pilz, Gestein oder andere Requisite (requisite.json, 04_export/SM_<Name>.fbx aus dem Blender-Modus 'requisite'):
    festes Modell nach /Game/Vael/Requisiten/<Region>/<Name>/, Material-Instanz vom Master, und – falls angegeben –
    im Ernte-Datensatz (harvest_asset) als Modell eingetragen."""
    with open(os.path.join(ordner, "requisite.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name, region = sb["name"], sb["region"]
    fbx = os.path.join(ordner, "04_export", f"SM_{name}.fbx")
    if not os.path.exists(fbx):
        raise FileNotFoundError(f"{fbx} fehlt – zuerst das Blender-Skript ('requisite') ausführen.")
    ziel = f"/Game/Vael/Requisiten/{region}/{name}"

    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", True)
    ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
    ui.static_mesh_import_data.set_editor_property("auto_generate_collision", True)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", f"SM_{name}")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    eal = unreal.EditorAssetLibrary
    for p in eal.list_assets(ziel, recursive=False):
        kurz = p.split(".")[-1]
        if isinstance(eal.load_asset(p), unreal.Texture2D) and not kurz.startswith("T_"):
            rest = kurz[len(name):].lstrip("_") if kurz.startswith(name) else kurz
            art = next((a for a in ("basecolor", "normal", "roughness", "metallic") if rest.lower().endswith(a)), None)
            if art is not None:
                rest = art
            eal.rename_asset(p, f"{ziel}/T_{name}_{rest}")
    texturen_auffrischen(ordner, ziel, name)

    sm = eal.load_asset(f"{ziel}/SM_{name}")
    if sm is None:
        raise RuntimeError("Modell wurde nicht angelegt – Ausgabe-Log prüfen.")
    material_anlegen(ziel, name, sm)
    # the glint (UVaelSparkleComponent) reads places off the model's corners, also in a packaged game
    sm.set_editor_property("allow_cpu_access", True)
    eal.save_asset(sm.get_path_name(), only_if_is_dirty=False)

    # Blender "fels_schnitt_cm": the whole model with its rock base comes along as SM_<Name>_Fels (cliff decoration)
    fels = os.path.join(ordner, "04_export", f"SM_{name}_Fels.fbx")
    if sb.get("fels_schnitt_cm") and os.path.exists(fels):
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", fels)
        task.set_editor_property("destination_path", ziel)
        task.set_editor_property("destination_name", f"SM_{name}_Fels")
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        sm_fels = eal.load_asset(f"{ziel}/SM_{name}_Fels")
        if sm_fels is not None:
            mats = list(sm_fels.get_editor_property("static_materials"))
            for slot in mats:
                slot.set_editor_property("material_interface", eal.load_asset(f"{ziel}/MI_{name}"))
            sm_fels.set_editor_property("static_materials", mats)
            eal.save_asset(sm_fels.get_path_name(), only_if_is_dirty=False)
            log(f"Fels-Fassung SM_{name}_Fels importiert")

    if sb.get("harvest_asset"):
        daten = eal.load_asset(f"/Game/Vael/Nature/{sb['harvest_asset']}")
        if daten is not None:
            daten.set_editor_property("mesh", sm)
            # "daten" of requisite.json: more values of the harvest data (mesh_glow, sparkle_with_purity, sparkle = the glint)
            for schluessel, wert in sb.get("daten", {}).items():
                if isinstance(wert, dict):
                    teil = daten.get_editor_property(schluessel)
                    for k, v in wert.items():
                        teil.set_editor_property(k, unreal.LinearColor(v[0], v[1], v[2], 1.0) if isinstance(v, list) else v)
                    daten.set_editor_property(schluessel, teil)
                else:
                    daten.set_editor_property(schluessel, wert)
            eal.save_asset(daten.get_path_name(), only_if_is_dirty=False)
            log(f"Modell im Datensatz {sb['harvest_asset']} eingetragen")
    eal.save_directory(ziel)
    log(f"Fertig: {name} liegt in {ziel}")


def texturen_auffrischen(ordner, ziel, name):
    """Bei einem neuen Modell für eine vorhandene Kreatur lässt der FBX-Import die alten T_<Name>_*-Texturen stehen.
    Darum die Tripo-Texturen aus 02_tripo/*.fbm direkt über sie importieren (oder neu anlegen, falls sie fehlen).
    Aus einem GLB schreibt das Blender-Skript sie nach 03_blender/texturen (Distelspinne): von dort ebenso."""
    ordner_liste = []
    # Neue Haut (vael_neue_haut.py, 2026-12-03): die gebackenen Karten der Hülle gelten allein, die Tripo-Karten passen
    # nicht mehr zu ihrer Abwicklung
    haut = os.path.join(ordner, "03_blender", "haut")
    if os.path.isdir(haut):
        ordner_liste = [haut]
    quelle = os.path.join(ordner, "02_tripo")
    if ordner_liste:
        quelle = ""
    if os.path.isdir(quelle):
        ordner_liste += [os.path.join(quelle, u) for u in sorted(os.listdir(quelle)) if u.lower().endswith(".fbm")]
    if not os.path.isdir(haut) and os.path.isdir(os.path.join(ordner, "03_blender", "texturen")):
        ordner_liste.append(os.path.join(ordner, "03_blender", "texturen"))
    tasks = []
    for verzeichnis in ordner_liste:
        for datei in sorted(os.listdir(verzeichnis)):
            stamm = os.path.splitext(datei)[0].lower()
            art = next((a for a in ("basecolor", "normal", "roughness", "metallic") if stamm.endswith(a)), None)
            if art is None:
                continue
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", os.path.join(verzeichnis, datei))
            task.set_editor_property("destination_path", ziel)
            task.set_editor_property("destination_name", f"T_{name}_{art}")
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", True)
            tasks.append((art, task))
    if not tasks:
        return
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t for _, t in tasks])
    eal = unreal.EditorAssetLibrary
    for art, _ in tasks:
        textur = eal.load_asset(f"{ziel}/T_{name}_{art}")
        if textur is None:
            continue
        if art == "normal":
            textur.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            # Blender backt OpenGL-Normalen (Grün nach oben), Unreal liest DirectX: nur die gebackenen umdrehen
            textur.set_editor_property("flip_green_channel", os.path.isdir(haut))
        if art != "basecolor":
            textur.set_editor_property("srgb", False)
        eal.save_asset(textur.get_path_name(), only_if_is_dirty=False)
        log(f"Textur aufgefrischt: T_{name}_{art}")


def textur_parameter(pfad):
    """Parameter des Master-Materials für eine Tripo-Textur, None für Texturen, die der Master nicht braucht"""
    n = pfad.split(".")[-1].lower()
    if n.endswith("_rm") or "_rm_" in n:
        return None   # Roughness+Metallic in einer Textur – der Master nimmt die einzelnen Karten
    if "normal" in n:
        return "Normal"
    if "rough" in n:
        return "Roughness"
    if "metal" in n:
        return "Metallic"
    # the prop route (Blender export) names it T_<Name>_Color_<id>: missed until 07.12., props had no colour map
    if any(k in n for k in ("basecolor", "base_color", "diffuse", "albedo", "_color")):
        return "BaseColor"
    return None


def material_anlegen(ziel, name, skm):
    """Material-Instanz vom gemeinsamen Master (Mark-Leuchten, später Adern und Glutkanten) – nur wenn der Master existiert"""
    eal = unreal.EditorAssetLibrary
    if not eal.does_asset_exist(MASTER_MATERIAL):
        log("Master-Material fehlt noch – vael_kreatur_master.py ausführen. Tripo-Material bleibt vorerst.")
        return

    mi_pfad = f"{ziel}/MI_{name}"
    mi = eal.load_asset(mi_pfad) if eal.does_asset_exist(mi_pfad) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        f"MI_{name}", ziel, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi, eal.load_asset(MASTER_MATERIAL))
    # Liegt eine Textur doppelt vor, gewinnt die mit dem Fabriknamen T_<Name>_<Art>: sie kommt zuletzt an die Reihe
    fabrikname = lambda p: p.split(".")[-1] in [f"T_{name}_{a}" for a in ("basecolor", "normal", "roughness", "metallic")]
    for p in sorted(eal.list_assets(ziel, recursive=False), key=fabrikname):
        t = eal.load_asset(p)
        param = textur_parameter(p) if isinstance(t, unreal.Texture2D) else None
        if param is not None:
            # Roughness und Metallic sind Messwerte, keine Farben: linear lesen
            if param in ("Roughness", "Metallic") and t.get_editor_property("srgb"):
                t.set_editor_property("srgb", False)
                eal.save_asset(t.get_path_name(), only_if_is_dirty=False)
            unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, param, t)
            log(f"{param} = {p}")
    eal.save_asset(mi_pfad)

    # Jeder Slot außer dem leeren Mark-Slot bekommt die Instanz
    eigenschaft = "static_materials" if isinstance(skm, unreal.StaticMesh) else "materials"
    mats = list(skm.get_editor_property(eigenschaft))
    for index, slot in enumerate(mats):
        if "mark" not in str(slot.get_editor_property("material_slot_name")).lower():
            slot.set_editor_property("material_interface", mi)
            mats[index] = slot
    skm.modify()
    skm.set_editor_property(eigenschaft, mats)
    eal.save_asset(skm.get_path_name(), only_if_is_dirty=False)
    belegt = [m.get_editor_property("material_interface").get_name() for m in skm.get_editor_property(eigenschaft)]
    log(f"Slots: {belegt}")
    log(f"Material-Instanz angelegt: {mi_pfad}")


if __name__ == "__main__":
    if "--nur-material" in sys.argv:
        sys.argv.remove("--nur-material")
        ordner = ordner_waehlen()
        with open(os.path.join(ordner, "kreatur.json"), encoding="utf-8") as f:
            sb = json.load(f)
        ziel = f"/Game/Vael/Kreaturen/{sb['region']}/{sb['name_datei']}"
        material_anlegen(ziel, sb["name_datei"], unreal.EditorAssetLibrary.load_asset(f"{ziel}/SK_{sb['name_datei']}"))
    else:
        ordner = ordner_waehlen()
        if os.path.exists(os.path.join(ordner, "requisite.json")):
            importiere_requisite(ordner)
        else:
            importiere(ordner)
