"""A clean skin for an Orden figure (Boris 2026-11-30: "die Tripo-Modelle sind steife Figuren, die bei der kleinsten
Bewegung zerbrechen" - first the Wachsmund).

What games do with scanned or generated models: lay a new, closed skin over them (retopology) and bake the look of
the original onto it. The Tripo body is hundreds of loose, overlapping pieces (robe over body, sleeve over arm); a
skin made of one closed surface bends like one piece instead.

  1. the original, rest pose, voxel-remeshed into one closed skin (fine grid, keeps the shape)
  2. simplified to a game size (collapse decimation, about DREIECKE triangles)
  3. unwrapped anew (smart UV project)
  4. baked from the original onto it with Cycles: colour, normal map (the fine detail the simplification lost)
     and roughness; the violet cloth darkened like orden_texturen.py does
  5. the new skin replaces the mesh of the figure in arbeit/03_animationen.blend (same object, same skeleton);
     the original stays in arbeit/03_original.blend

Afterwards orden_waerme.py (bone heat works straight on a closed skin), orden_clips.py (grip), 04_export.py, and in
Unreal the mesh plus the textures (orden_reimport.py ... texturen).
    blender -b --factory-startup -P Tools/Nachtwesen/orden_huelle.py -- O_<Rang> [voxel=0.005] [dreiecke=40000]
"""
import os
import shutil
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402

GROESSE = 2048
# Wall thickness (m) for open bodies, 0 = none (set with wand=0.004)
WAND = 0.0
LOECHER = False


def neue_haut(obj, voxel, dreiecke):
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
    if LOECHER:
        # holes closed first (the cut crest of the Narbenschwester let the volume run out)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.remove_doubles(threshold=0.0005)
        bpy.ops.mesh.fill_holes(sides=0)
        bpy.ops.mesh.normals_make_consistent(inside=False)
        bpy.ops.object.mode_set(mode="OBJECT")
    if WAND:
        # an open body (holes from cutting, cloth without thickness: Narbenschwester) has no volume to fill: a thin
        # wall first gives it one
        so = haut.modifiers.new("Wand", "SOLIDIFY")
        so.thickness = WAND
        so.offset = 0.0
        bpy.ops.object.modifier_apply(modifier=so.name)
    rm = haut.modifiers.new("Voxel", "REMESH")
    rm.mode = "VOXEL"
    rm.voxel_size = voxel
    rm.adaptivity = 0.0
    bpy.ops.object.modifier_apply(modifier=rm.name)
    if WAND:
        # a wall leaves a hollow inside (the inner side of the wall): only the outer skin stays, the biggest piece
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="DESELECT")
        bpy.ops.object.mode_set(mode="OBJECT")
        insel = bau.inseln(haut)
        groesste = np.bincount(insel).argmax()
        for v in haut.data.vertices:
            v.select = bool(insel[v.index] != groesste)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.delete(type="VERT")
        bpy.ops.object.mode_set(mode="OBJECT")
        gemein.log(obj.name, "Wand: nur die aeussere Haut, %d Punkte" % len(haut.data.vertices))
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
    gemein.log(obj.name, "Neue Haut: Voxel %.1f mm, %d -> %d Flaechen" % (voxel * 1000, roh, len(haut.data.polygons)))
    return haut


def verdrahten(mat):
    """The baked maps wired as a proper material (colour active, so previews show the colour)"""
    nt = mat.node_tree
    bsdf = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None) or nt.nodes.new("ShaderNodeBsdfPrincipled")
    aus = next((n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"), None) or nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(bsdf.outputs["BSDF"], aus.inputs["Surface"])
    nt.links.new(nt.nodes["basecolor"].outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(nt.nodes["roughness"].outputs["Color"], bsdf.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(nt.nodes["normal"].outputs["Color"], nm.inputs["Color"])
    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
    nt.nodes.active = nt.nodes["basecolor"]


def ziel_material(haut, bilder):
    mat = bpy.data.materials.new(haut.name + "_Bake")
    mat.use_nodes = True
    nt = mat.node_tree
    knoten = {}
    for art, bild in bilder.items():
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bild
        n.name = art
        knoten[art] = n
    haut.data.materials.clear()
    haut.data.materials.append(mat)
    return mat, knoten


def backen(original, haut, knoten, art, typ, abstand):
    nt = haut.data.materials[0].node_tree
    for n in nt.nodes:
        n.select = False
    nt.nodes.active = knoten[art]
    knoten[art].select = True
    for o in bpy.context.scene.objects:
        o.select_set(o in (original, haut))
    bpy.context.view_layer.objects.active = haut
    b = bpy.context.scene.render.bake
    b.use_selected_to_active = True
    b.cage_extrusion = abstand
    b.max_ray_distance = 2 * abstand
    b.margin = 6
    if typ == "DIFFUSE":
        b.use_pass_direct = False
        b.use_pass_indirect = False
        b.use_pass_color = True
        bpy.ops.object.bake(type="DIFFUSE", pass_filter={"COLOR"})
    else:
        bpy.ops.object.bake(type=typ)


def violett_abdunkeln(bild):
    """As orden_texturen.py: lilac and violet cloth darker and a little greyer (violet must never look cheap)"""
    w, h = bild.size
    px = np.array(bild.pixels[:], dtype=np.float32).reshape(h, w, 4)
    r, g, b = px[:, :, 0], px[:, :, 1], px[:, :, 2]
    hell = np.maximum(np.maximum(r, g), b)
    m = (b > g * 1.25) & (b > r * 0.7) & (r > g * 1.05) & (hell > 0.18)
    grau = (r + g + b) / 3.0
    for c in range(3):
        k = px[:, :, c]
        k[m] = (0.8 * k[m] + 0.2 * grau[m]) * 0.5
    bild.pixels = px.ravel()
    return int(m.sum())


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    voxel = float(next((a.split("=")[1] for a in args if a.startswith("voxel=")), "0.005"))
    dreiecke = int(next((a.split("=")[1] for a in args if a.startswith("dreiecke=")), "40000"))
    global WAND
    WAND = float(next((a.split("=")[1] for a in args if a.startswith("wand=")), "0"))
    global LOECHER
    LOECHER = "loecher" in args
    original_datei = gemein.ordner(name, "arbeit", "03_original.blend")
    if not os.path.exists(original_datei):
        shutil.copyfile(gemein.ordner(name, "arbeit", "03_animationen.blend"), original_datei)
    obj, arm = gemein.oeffnen(name, "03_original.blend")
    bau.ruhe(arm)
    bpy.context.view_layer.update()
    # the original as a plain object in rest pose (the armature modifier stays, the skeleton is at rest)
    haut = neue_haut(obj, voxel, dreiecke)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 4
    bilder = {art: bpy.data.images.new("T_%s_%s" % (name, art), GROESSE, GROESSE, alpha=False,
                                       float_buffer=(art == "normal"))
              for art in ("basecolor", "normal", "roughness")}
    for art in ("normal", "roughness"):
        bilder[art].colorspace_settings.name = "Non-Color"
    _, knoten = ziel_material(haut, bilder)
    # the skin lies within a voxel of the original: short rays, or they hit the vest touching the arm; with a wall
    # (open cloth) it lies half a wall further out
    abstand = 0.008 + WAND
    backen(obj, haut, knoten, "basecolor", "DIFFUSE", abstand)
    backen(obj, haut, knoten, "normal", "NORMAL", abstand)
    backen(obj, haut, knoten, "roughness", "ROUGHNESS", abstand)
    # only the Orden robes (the Sturmzinnen creatures use this script too: pink and aurora colours stay)
    if name.startswith("O_"):
        gemein.log(name, "Violett abgedunkelt: %d Pixel" % violett_abdunkeln(bilder["basecolor"]))
    for art, bild in bilder.items():
        # own folder: 04_export copies the original Tripo maps into export/ and would overwrite these
        pfad = gemein.ordner(name, "export", "haut", "T_%s_%s.png" % (name, art))
        os.makedirs(os.path.dirname(pfad), exist_ok=True)
        bild.filepath_raw = pfad
        bild.file_format = "PNG"
        bild.save()
    metall = bpy.data.images.new("T_%s_metallic" % name, 64, 64, alpha=False)
    metall.pixels = [0.0, 0.0, 0.0, 1.0] * 64 * 64
    metall.filepath_raw = gemein.ordner(name, "export", "haut", "T_%s_metallic.png" % name)
    metall.file_format = "PNG"
    metall.save()
    verdrahten(haut.data.materials[0])
    # the new skin takes the place of the old mesh: same object (name, parent, armature modifier, clips)
    for b in bilder.values():
        b.pack()
    alt = obj.data
    obj.data = haut.data
    obj.vertex_groups.clear()
    bpy.data.objects.remove(haut)
    bpy.data.meshes.remove(alt)
    sc.render.engine = "BLENDER_WORKBENCH"
    bpy.ops.wm.save_as_mainfile(filepath=gemein.ordner(name, "arbeit", "03_animationen.blend"))
    gemein.log(name, "Haut eingesetzt: %d Punkte, %d Flaechen" % (len(obj.data.vertices), len(obj.data.polygons)))


if __name__ == "__main__":
    main()
