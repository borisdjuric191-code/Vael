"""Neue Haut für eine Kreatur der Kreaturenfabrik (Boris 2026-12-03: "die neue Methode für alle Tripo-Modelle, dass
das Reißen nicht mehr passiert").

Die Orden-Methode (Tools/Nachtwesen/orden_huelle.py) für die Fabrik-Kreaturen: das Tripo-Modell besteht aus vielen
losen Stücken (die Distelspinne aus über 300: Rumpf, Beine, Dornen). Jedes Stück hängt an anderen Knochen, beim
Biegen klaffen sie auseinander. Statt dessen:
  1. das Original (Ruhepose) als eine geschlossene Voxel-Hülle, auf das Polygonbudget des Steckbriefs vereinfacht,
     neu abgewickelt
  2. Farbe, Normal und Rauheit vom Original auf die Hülle gebacken (Cycles), nach 03_blender/haut/
  3. die Hülle ersetzt das Mesh von SK_<Name> (gleiches Objekt, gleiches Skelett, Slots M_<Name> und M_Mark)
  4. gewichtet mit den Regeln des Steckbriefs (bein_bereich / bein_radius / beine_starr wie beim Binden), dann eine
     leichte Glättung über die Kanten: eine geschlossene Haut kann sich dehnen, aber nicht mehr reißen
  5. Export 04_export/SK_<Name>.fbx wie beim Binden

Das Original bleibt in 03_blender/<Name>_original.blend; jeder Lauf beginnt wieder von dort.
In Unreal danach wie gewohnt vael_kreatur_import.py <Ordner> (nimmt die Karten aus 03_blender/haut).

    blender -b --factory-startup -P vael_neue_haut.py -- <Kreatur-Ordner> [voxel=0.005] [wand=0.008] [dreiecke=20000] [groesse=2048] [von=<Ordner einer Kreatur mit neuer Haut>]  (voxel und wand für 1 m Höhe)
"""
import json
import os
import shutil
import sys

import bpy
import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HIER)
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(HIER)), "Nachtwesen"))
import bau  # noqa: E402
import orden_gewichte as og  # noqa: E402
import orden_huelle as oh  # noqa: E402
import vael_kreatur_aufbereiten as fabrik  # noqa: E402

# Wand (m) für die einseitigen Blätter von Tripo: ohne Dicke zerfällt die Voxel-Hülle in tausende Fetzen
WAND = 0.008
# Stücke der Hülle unter diesem Anteil des größten fallen weg (Krümel, Hohlräume); abstehende Beine bleiben
REST = 0.01
# Glättungsrunden über die Kanten nach der Gewichtung (weicher Übergang statt harter Stufe zwischen Bein und Rumpf)
GLAETTEN = 3


def huelle(obj, voxel, dreiecke, wand):
    """Wie orden_huelle.neue_haut, aber jedes größere Stück bleibt: ein Bein, das im Modell den Rumpf nicht berührt,
    ist ein eigenes Stück der Hülle und darf nicht wegfallen"""
    haut = obj.copy()
    haut.data = obj.data.copy()
    haut.name = obj.name + "_Haut"
    bpy.context.scene.collection.objects.link(haut)
    for m in list(haut.modifiers):
        haut.modifiers.remove(m)
    haut.vertex_groups.clear()
    haut.parent = None
    haut.matrix_world = obj.matrix_world.copy()
    bpy.context.view_layer.objects.active = haut
    for o in bpy.context.scene.objects:
        o.select_set(o == haut)
    if wand:
        so = haut.modifiers.new("Wand", "SOLIDIFY")
        so.thickness = wand
        so.offset = 0.0
        bpy.ops.object.modifier_apply(modifier=so.name)
    rm = haut.modifiers.new("Voxel", "REMESH")
    rm.mode = "VOXEL"
    rm.voxel_size = voxel
    rm.adaptivity = 0.0
    bpy.ops.object.modifier_apply(modifier=rm.name)
    insel = bau.inseln(haut)
    zahl = np.bincount(insel)
    weg = zahl[insel] < REST * zahl.max()
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")
    for v in haut.data.vertices:
        v.select = bool(weg[v.index])
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.delete(type="VERT")
    bpy.ops.object.mode_set(mode="OBJECT")
    roh = len(haut.data.polygons)
    dm = haut.modifiers.new("Spiel", "DECIMATE")
    dm.decimate_type = "COLLAPSE"
    dm.ratio = min(1.0, dreiecke / max(2.0 * roh, 1.0))
    bpy.ops.object.modifier_apply(modifier=dm.name)
    bpy.ops.object.shade_smooth()
    while haut.data.uv_layers:
        haut.data.uv_layers.remove(haut.data.uv_layers[0])
    haut.data.uv_layers.new(name="UVMap")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris()
    bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")
    stuecke = np.bincount(bau.inseln(haut))
    fabrik.log(f"Hülle: Voxel {voxel * 1000:.1f} mm, Wand {wand * 1000:.0f} mm, {roh} -> {len(haut.data.polygons)} "
               f"Flächen, {int((stuecke > 0).sum())} Stücke, {int(weg.sum())} Krümelpunkte entfernt")
    return haut


def gebacken(obj, voxel, dreiecke, wand, groesse, name, ziel):
    """Die Hülle aus dem Original, Karten vom Original gebacken"""
    haut = huelle(obj, voxel, dreiecke, wand)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 4
    bilder = {art: bpy.data.images.new(f"T_{name}_{art}", groesse, groesse, alpha=False,
                                       float_buffer=(art == "normal"))
              for art in ("basecolor", "normal", "roughness")}
    for art in ("normal", "roughness"):
        bilder[art].colorspace_settings.name = "Non-Color"
    mat, knoten = oh.ziel_material(haut, bilder)
    # die Haut liegt eine halbe Wand und bis zu einem Voxel außerhalb des Originals
    abstand = 1.5 * voxel + 0.5 * wand
    # gebacken wird von einer Kopie mit Wand: die Blätter von Tripo sind einseitig, von hinten getroffen kippt die
    # Normale (gelbe Flecken auf den Beinen der Distelspinne); eine Platte hat auf beiden Seiten Normalen nach außen
    quelle = obj
    if wand:
        quelle = obj.copy()
        quelle.data = obj.data.copy()
        bpy.context.scene.collection.objects.link(quelle)
        so = quelle.modifiers.new("Wand", "SOLIDIFY")
        so.thickness = wand
        so.offset = 0.0
        bpy.context.view_layer.objects.active = quelle
        for o in bpy.context.scene.objects:
            o.select_set(o == quelle)
        while quelle.modifiers[0].name != so.name:
            bpy.ops.object.modifier_move_up(modifier=so.name)
    for art, typ in (("basecolor", "DIFFUSE"), ("normal", "NORMAL"), ("roughness", "ROUGHNESS")):
        oh.backen(quelle, haut, knoten, art, typ, abstand)
    if quelle is not obj:
        bpy.data.objects.remove(quelle)
    for art, bild in bilder.items():
        bild.filepath_raw = os.path.join(ziel, f"T_{name}_{art}.png")
        bild.file_format = "PNG"
        bild.save()
    oh.verdrahten(mat)
    return haut, mat, bilder


def von_anderer(obj, von, dreiecke, groesse, name, ziel):
    """Die neue Haut einer anderen Kreatur, die dasselbe Modell ist (Distelsämling = kleine Distelspinne): verkleinert
    auf dieses Original, auf das Budget vereinfacht, ihre gebackenen Karten in der eigenen Größe. Bei 2500 Dreiecken
    zerfällt eine eigene Voxel-Hülle: die dünnen Beine werden zu losen Stacheln"""
    from mathutils import Matrix, Vector
    vname = fabrik.lade_steckbrief(von)["name_datei"]
    with bpy.data.libraries.load(os.path.join(von, "03_blender", f"{vname}.blend")) as (_, dst):
        dst.objects = [f"SK_{vname}"]
    fremd = dst.objects[0]
    bpy.context.scene.collection.objects.link(fremd)
    bpy.context.view_layer.update()
    lo, hi = fabrik.bbox_welt(obj)
    flo, fhi = fabrik.bbox_welt(fremd)
    mass = (hi.z - lo.z) / max(fhi.z - flo.z, 1e-6)
    mitte = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))
    fmitte = Vector(((flo.x + fhi.x) / 2, (flo.y + fhi.y) / 2, flo.z))
    haut = bpy.data.objects.new(obj.name + "_Haut", fremd.data.copy())
    bpy.context.scene.collection.objects.link(haut)
    haut.data.transform(obj.matrix_world.inverted() @ Matrix.Translation(mitte) @ Matrix.Scale(mass, 4)
                        @ Matrix.Translation(-fmitte) @ fremd.matrix_world)
    haut.matrix_world = obj.matrix_world.copy()
    haut.vertex_groups.clear()
    for o in [fremd] + ([fremd.parent] if fremd.parent else []):
        bpy.data.objects.remove(o)
    bpy.context.view_layer.objects.active = haut
    for o in bpy.context.scene.objects:
        o.select_set(o == haut)
    roh = len(haut.data.polygons)
    dm = haut.modifiers.new("Spiel", "DECIMATE")
    dm.decimate_type = "COLLAPSE"
    dm.ratio = min(1.0, dreiecke / max(roh, 1))
    bpy.ops.object.modifier_apply(modifier=dm.name)
    bilder = {}
    for art in ("basecolor", "normal", "roughness"):
        bild = bpy.data.images.load(os.path.join(von, "03_blender", "haut", f"T_{vname}_{art}.png"))
        bild.name = f"T_{name}_{art}"
        if art != "basecolor":
            bild.colorspace_settings.name = "Non-Color"
        bild.scale(groesse, groesse)
        bild.filepath_raw = os.path.join(ziel, f"T_{name}_{art}.png")
        bild.file_format = "PNG"
        bild.save()
        bilder[art] = bild
    mat, _ = oh.ziel_material(haut, bilder)
    oh.verdrahten(mat)
    fabrik.log(f"Haut von {vname}: Maß {mass:.3f}, {roh} -> {len(haut.data.polygons)} Flächen, Karten {groesse}")
    return haut, mat, bilder


def arg(args, name, standard):
    return next((a.split("=", 1)[1] for a in args if a.startswith(name + "=")), standard)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    ordner = args[0]
    sb = fabrik.lade_steckbrief(ordner)
    name = sb["name_datei"]
    blend = os.path.join(ordner, "03_blender", f"{name}.blend")
    original = os.path.join(ordner, "03_blender", f"{name}_original.blend")
    if not os.path.exists(original):
        shutil.copyfile(blend, original)
    bpy.ops.wm.open_mainfile(filepath=original)
    obj = bpy.data.objects[f"SK_{name}"]
    arm = fabrik.armaturen()[0]
    hoehe = obj.dimensions.z
    # ein Voxel um 0,5 % der Höhe (Distelspinne 1 m: 5 mm), mit der Wand schließen sich die Spalten, Beine und Dornen bleiben
    voxel = float(arg(args, "voxel", max(0.0015, 0.005 * hoehe)))
    wand = float(arg(args, "wand", WAND * hoehe))
    dreiecke = int(arg(args, "dreiecke", sb.get("budget_dreiecke", 20000)))
    groesse = int(arg(args, "groesse", 4096 if dreiecke >= 15000 else 2048 if dreiecke >= 8000 else 1024))
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()

    ziel = os.path.join(ordner, "03_blender", "haut")
    os.makedirs(ziel, exist_ok=True)
    von = arg(args, "von", "")
    if von:
        haut, mat, bilder = von_anderer(obj, von, dreiecke, groesse, name, ziel)
    else:
        haut, mat, bilder = gebacken(obj, voxel, dreiecke, wand, groesse, name, ziel)
    sc = bpy.context.scene
    metall = bpy.data.images.new(f"T_{name}_metallic", 64, 64, alpha=False)
    metall.pixels = [0.0, 0.0, 0.0, 1.0] * 64 * 64
    metall.filepath_raw = os.path.join(ziel, f"T_{name}_metallic.png")
    metall.file_format = "PNG"
    metall.save()

    # die Hülle nimmt den Platz des alten Meshes ein; Slotnamen wie vorher (M_<Name>, M_Mark), damit Unreal sie zuordnet
    alte_slots = [m for m in obj.data.materials]
    for m in alte_slots:
        if m is not None and m.name == f"M_{name}":
            m.name = f"M_{name}_tripo"
    mat.name = f"M_{name}"
    mark = next((m for m in alte_slots if m is not None and "mark" in m.name.lower()), None)
    if mark is not None:
        haut.data.materials.append(mark)
    alt = obj.data
    obj.data = haut.data
    obj.vertex_groups.clear()
    bpy.data.objects.remove(haut)
    bpy.data.meshes.remove(alt)
    for b in bilder.values():
        b.pack()
    sc.render.engine = "BLENDER_WORKBENCH"

    # Gewichte: erst die robuste Abstands-Gewichtung, dann die Regeln des Steckbriefs wie beim Binden
    fabrik.abstands_gewichtung(obj, arm)
    if sb.get("bein_bereich"):
        fabrik.beine_nach_bereich(obj, arm, sb["bein_bereich"])
    elif sb.get("bein_radius"):
        lo, hi = fabrik.bbox_welt(obj)
        fabrik.beine_begrenzen(obj, arm, sb["bein_radius"] * (hi.y - lo.y))
    if sb.get("beine_starr"):
        fabrik.beine_starr(obj, [str(nr) for nr in sb["beine_starr"]])
    namen = [b.name for b in arm.data.bones]
    for n in namen:
        if obj.vertex_groups.get(n) is None:
            obj.vertex_groups.new(name=n)
    w = np.zeros((len(obj.data.vertices), len(namen)))
    spalte = {obj.vertex_groups[n].index: i for i, n in enumerate(namen)}
    for v in obj.data.vertices:
        for g in v.groups:
            if g.group in spalte:
                w[v.index, spalte[g.group]] = g.weight
    w = og.glaetten(w, bau.kanten(obj), GLAETTEN)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    # je Punkt höchstens vier Knochen (Unreal), der Rest neu verteilt
    if w.shape[1] > 4:
        schwach = np.argsort(w, axis=1)[:, :-4]
        np.put_along_axis(w, schwach, 0.0, axis=1)
        w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    for n in namen:
        obj.vertex_groups[n].remove(list(range(len(obj.data.vertices))))
    for i, n in enumerate(namen):
        gruppe = obj.vertex_groups[n]
        for vi in np.nonzero(w[:, i] > 1e-4)[0]:
            gruppe.add([int(vi)], float(w[vi, i]), "REPLACE")
    bpy.ops.wm.save_as_mainfile(filepath=blend)
    fabrik.log(f"{name}: neue Haut {len(obj.data.vertices)} Punkte, {len(obj.data.polygons)} Flächen, "
               f"Voxel {voxel * 1000:.1f} mm, Karten {groesse}")

    os.makedirs(os.path.join(ordner, "04_export"), exist_ok=True)
    fbx = os.path.join(ordner, "04_export", f"SK_{name}.fbx")
    fabrik.aktiv(arm, (obj,))
    bpy.ops.export_scene.fbx(
        filepath=fbx, use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        add_leaf_bones=False, bake_anim=False, path_mode="COPY", embed_textures=True,
        mesh_smooth_type="FACE",
    )
    fabrik.log("exportiert:", fbx)


if __name__ == "__main__":
    main()
