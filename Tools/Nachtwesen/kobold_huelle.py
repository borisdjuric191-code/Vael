"""Neue Haut für die Kobolde K_<Körper>_<n> (Prioritätenliste P1: "Neue Haut für die Figuren: Magier, Floromanten und
Kobolde").

Wie orden_huelle.py, aber die Ausrüstung bleibt: die Stücke mit den Slots Ausruestung / Peitsche_* (Vertex-Farben,
M_Kobold_Ausruestung, starr an ihren Knochen) werden vorher abgetrennt und hinterher wieder angefügt. Nur der
Tripo-Körper wird
  1. eine geschlossene Voxel-Hülle (orden_huelle.neue_haut), vereinfacht, neu abgewickelt
  2. Farbe, Normal und Rauheit vom Original gebacken, nach export/haut/T_<Name>_*.png
  3. mit den Gewichten des Originals (nächste Fläche, interpoliert, über die Kanten geglättet, höchstens vier Knochen)
Die Clips bleiben am Skelett. Das Original bleibt in arbeit/03_original.blend; jeder Lauf beginnt wieder von dort.
Danach 04_export.py <Name> und in Unreal kobold_reimport.py <Name> ...

    blender -b --factory-startup -P Tools/Nachtwesen/kobold_huelle.py -- K_Hortwaechter_0 [voxel=0.005] [dreiecke=20000]
"""
import os
import shutil
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402
import orden_gewichte as og  # noqa: E402
import orden_huelle as oh  # noqa: E402

GERAET = ("Ausruestung", "Peitsche_Huefte", "Peitsche_Hand")
GROESSE = 2048


def arg(args, name, standard):
    return next((a.split("=", 1)[1] for a in args if a.startswith(name + "=")), standard)


def nur(obj):
    bpy.context.view_layer.objects.active = obj
    for o in bpy.context.scene.objects:
        o.select_set(o == obj)


def geraet_abtrennen(obj):
    """Die Ausrüstung als eigenes Objekt (behält Gewichte, Farben, Slots); None ohne Ausrüstung"""
    slots = {i for i, m in enumerate(obj.data.materials) if m is not None and m.name.split(".")[0] in GERAET}
    if not slots or not any(p.material_index in slots for p in obj.data.polygons):
        return None
    nur(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")
    for p in obj.data.polygons:
        p.select = p.material_index in slots
    vorher = set(bpy.data.objects)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.separate(type="SELECTED")
    bpy.ops.object.mode_set(mode="OBJECT")
    return next(o for o in bpy.data.objects if o not in vorher)


def gewichte_uebertragen(haut, obj):
    haut.vertex_groups.clear()
    for g in obj.vertex_groups:
        haut.vertex_groups.new(name=g.name)
    dt = haut.modifiers.new("Gewichte", "DATA_TRANSFER")
    dt.object = obj
    dt.use_vert_data = True
    dt.data_types_verts = {"VGROUP_WEIGHTS"}
    dt.vert_mapping = "POLYINTERP_NEAREST"
    dt.layers_vgroup_select_src = "ALL"
    dt.layers_vgroup_select_dst = "NAME"
    nur(haut)
    bpy.ops.object.modifier_apply(modifier=dt.name)
    w = np.zeros((len(haut.data.vertices), len(haut.vertex_groups)))
    for v in haut.data.vertices:
        for g in v.groups:
            w[v.index, g.group] = g.weight
    w = og.glaetten(w, bau.kanten(haut), 2)
    if w.shape[1] > 4:
        np.put_along_axis(w, np.argsort(w, axis=1)[:, :-4], 0.0, axis=1)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    for g in haut.vertex_groups:
        g.remove(list(range(len(haut.data.vertices))))
    for i, g in enumerate(haut.vertex_groups):
        for vi in np.nonzero(w[:, i] > 1e-4)[0]:
            g.add([int(vi)], float(w[vi, i]), "REPLACE")
    return int((w.max(axis=0) > 1e-4).sum())


def metall_aus(obj):
    """Metallic auf 0 fürs Backen der Farbe: Cycles nimmt sonst nur (1 - Metallic) der Grundfarbe (die Rüstung wurde
    fast schwarz). Gibt je Material (BSDF, Quelle der Metallic-Karte oder Zahl) zurück"""
    quellen = []
    for m in obj.data.materials:
        if m is None or not m.use_nodes:
            continue
        nt = m.node_tree
        bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if bsdf is None:
            continue
        ein = bsdf.inputs["Metallic"]
        quelle = ein.links[0].from_socket if ein.links else ein.default_value
        for l in list(ein.links):
            nt.links.remove(l)
        ein.default_value = 0.0
        quellen.append((nt, bsdf, quelle))
    return quellen


def metall_als_leuchten(quellen):
    """Die Metallic-Karte als Leuchten, damit EMIT sie auf die Hülle backt"""
    for nt, bsdf, quelle in quellen:
        if isinstance(quelle, float):
            bsdf.inputs["Emission Color"].default_value = (quelle, quelle, quelle, 1.0)
        else:
            nt.links.new(quelle, bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = 1.0


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    voxel = float(arg(args, "voxel", "0.005"))
    dreiecke = int(arg(args, "dreiecke", "20000"))
    original = gemein.ordner(name, "arbeit", "03_original.blend")
    if not os.path.exists(original):
        shutil.copyfile(gemein.ordner(name, "arbeit", "03_animationen.blend"), original)
    obj, arm = gemein.oeffnen(name, "03_original.blend")
    bau.ruhe(arm)
    bpy.context.view_layer.update()
    geraet = geraet_abtrennen(obj)
    koerper_mat = next((m for m in obj.data.materials if m is not None and m.name.split(".")[0] not in GERAET), None)

    haut = oh.neue_haut(obj, voxel, dreiecke)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 4
    bilder = {art: bpy.data.images.new("T_%s_%s" % (name, art), GROESSE, GROESSE, alpha=False,
                                       float_buffer=(art == "normal"))
              for art in ("basecolor", "normal", "roughness", "metallic")}
    for art in ("normal", "roughness", "metallic"):
        bilder[art].colorspace_settings.name = "Non-Color"
    mat, knoten = oh.ziel_material(haut, bilder)
    abstand = 0.008
    metall_quellen = metall_aus(obj)
    for art, typ in (("basecolor", "DIFFUSE"), ("normal", "NORMAL"), ("roughness", "ROUGHNESS")):
        oh.backen(obj, haut, knoten, art, typ, abstand)
    metall_als_leuchten(metall_quellen)
    oh.backen(obj, haut, knoten, "metallic", "EMIT", abstand)
    for art, bild in bilder.items():
        pfad = gemein.ordner(name, "export", "haut", "T_%s_%s.png" % (name, art))
        os.makedirs(os.path.dirname(pfad), exist_ok=True)
        bild.filepath_raw = pfad
        bild.file_format = "PNG"
        bild.save()
    oh.verdrahten(mat)
    sc.render.engine = "BLENDER_WORKBENCH"
    knochen = gewichte_uebertragen(haut, obj)

    # die Hülle tritt an die Stelle des Körpers: gleicher Name, gleiches Material (Slotname), am Skelett
    if koerper_mat is not None:
        alt_name = koerper_mat.name
        koerper_mat.name = alt_name + "_tripo"
        mat.name = alt_name
    for b in bilder.values():
        b.pack()
    alt_mesh = obj.data
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(alt_mesh)
    haut.name = haut.data.name = name
    haut.parent = arm
    haut.matrix_parent_inverse = arm.matrix_world.inverted()
    mod = haut.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    if geraet is not None:
        nur(haut)
        geraet.select_set(True)
        bpy.ops.object.join()
    nur(haut)
    bpy.ops.object.material_slot_remove_unused()
    sc.render.engine = "BLENDER_WORKBENCH"
    bpy.ops.wm.save_as_mainfile(filepath=gemein.ordner(name, "arbeit", "03_animationen.blend"))
    gemein.log(name, "Haut eingesetzt: %d Punkte, %d Flaechen, %d Knochen mit Haut, Slots %s" % (
        len(haut.data.vertices), len(haut.data.polygons), knochen, [m.name for m in haut.data.materials]))


if __name__ == "__main__":
    main()
