"""Glutei der Glutkrone (Schwarzglut II), 2026-12-11: eigenes Modell statt der Platzhalterkugel, in Blender gebaut,
damit es sich als Angriff frei animieren lässt (pulsieren, zucken, platzen) und auch am Frauenpanzer passt.

Lederartige Schlackenschale aus unregelmäßigen, leicht gewölbten Platten; in den Fugen glüht die Brut. Das Ei ist unten
breiter, oben spitzer, 40 x 40 x 52 cm, Ursprung in der Mitte (wie die alte Kugel, der Code setzt es dort hin).

- hohes Netz: Kugel, ~130k Flächen, Platten per Geometry Nodes herausgedrückt (Voronoi „Abstand zur Kante“)
- niedriges Netz: ~3k Dreiecke, UV per Kugelprojektion
- gebacken (Cycles): Normal vom hohen Netz; Farbe, Maske (R Glut in den Fugen, G Rauheit, B Höhlung) aus demselben Muster

Aufruf: blender -b --factory-startup -P vael_glutei.py -- <Ausgabeordner>
Ausgabe: SM_Ing_Glutei.fbx, T_Ing_Glutei_Farbe.png, T_Ing_Glutei_Normal.png, T_Ing_Glutei_Maske.png, Glutei.blend, vorschau.png
"""
import math
import os
import sys

import bpy
import bmesh

AUS = sys.argv[sys.argv.index("--") + 1]
os.makedirs(AUS, exist_ok=True)
BREITE = 0.40
HOEHE = 0.52
PLATTEN = 7.0       # Voronoi-Maßstab auf Objektkoordinaten (m): etwa 18 Platten rundum
FUGE = 0.03         # Breite der glühenden Fuge im Muster
VERZUG = 0.035      # wie stark das Plattenmuster verzogen wird (organisch statt Wabe)
AUFLOESUNG = 1024


def log(*a):
    print("GLUTEI", *a)


bpy.ops.wm.read_factory_settings(use_empty=True)
szene = bpy.context.scene
szene.render.engine = "CYCLES"
szene.cycles.samples = 16
szene.cycles.device = "CPU"


def ei_form(obj):
    """Kugel zum Ei: unten voll, oben spitzer"""
    for v in obj.data.vertices:
        x, y, z = v.co
        t = z  # -1 .. 1
        breite = 1.0 - 0.17 * (t + 1.0) * 0.5 - 0.05 * max(t, 0.0) ** 2
        v.co = (x * breite * BREITE * 0.5, y * breite * BREITE * 0.5, z * HOEHE * 0.5)


def kugel(name, segmente, ringe):
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segmente, v_segments=ringe, radius=1.0)
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(name, me)
    szene.collection.objects.link(obj)
    ei_form(obj)
    for p in me.polygons:
        p.use_smooth = True
    return obj




# ---------------------------------------------------------------- hohes Netz mit Geometry Nodes
hoch = kugel("Glutei_hoch", 96, 48)
mod = hoch.modifiers.new("Unterteilen", "SUBSURF")
mod.levels = mod.render_levels = 2
baum = bpy.data.node_groups.new("Glutei_Platten", "GeometryNodeTree")
baum.interface.new_socket("Geometry", in_out="INPUT", socket_type="NodeSocketGeometry")
baum.interface.new_socket("Geometry", in_out="OUTPUT", socket_type="NodeSocketGeometry")
n = baum.nodes
l = baum.links
ein = n.new("NodeGroupInput")
aus = n.new("NodeGroupOutput")
pos = n.new("GeometryNodeInputPosition")
nor = n.new("GeometryNodeInputNormal")
zug = n.new("ShaderNodeTexNoise")
zug.inputs["Scale"].default_value = 5.0
zug.inputs["Detail"].default_value = 3.0
l.new(pos.outputs[0], zug.inputs["Vector"])
zug_m = n.new("ShaderNodeVectorMath")
zug_m.operation = "MULTIPLY_ADD"
zug_m.inputs[1].default_value = (VERZUG, VERZUG, VERZUG)
l.new(zug.outputs["Color"], zug_m.inputs[0])
l.new(pos.outputs[0], zug_m.inputs[2])
vor = n.new("ShaderNodeTexVoronoi")
vor.feature = "DISTANCE_TO_EDGE"
vor.inputs["Scale"].default_value = PLATTEN
l.new(zug_m.outputs[0], vor.inputs["Vector"])
# Plattenhöhe: in der Fuge 0, zur Mitte der Platte hin gewölbt (glatt bis 0.12)
glatt = n.new("ShaderNodeMapRange")
glatt.interpolation_type = "SMOOTHERSTEP"
glatt.inputs["From Min"].default_value = 0.0
glatt.inputs["From Max"].default_value = 0.16
glatt.inputs["To Min"].default_value = 0.0
glatt.inputs["To Max"].default_value = 0.02
l.new(vor.outputs["Distance"], glatt.inputs["Value"])
leder = n.new("ShaderNodeTexNoise")
leder.inputs["Scale"].default_value = 60.0
leder.inputs["Detail"].default_value = 6.0
leder.inputs["Roughness"].default_value = 0.6
l.new(pos.outputs[0], leder.inputs["Vector"])
leder_h = n.new("ShaderNodeMath")
leder_h.operation = "MULTIPLY_ADD"
leder_h.inputs[1].default_value = 0.007
leder_h.inputs[2].default_value = -0.0035
l.new(leder.outputs["Fac"], leder_h.inputs[0])
summe = n.new("ShaderNodeMath")
summe.operation = "ADD"
l.new(glatt.outputs["Result"], summe.inputs[0])
l.new(leder_h.outputs[0], summe.inputs[1])
schub = n.new("ShaderNodeVectorMath")
schub.operation = "SCALE"
l.new(nor.outputs[0], schub.inputs[0])
l.new(summe.outputs[0], schub.inputs["Scale"])
setz = n.new("GeometryNodeSetPosition")
l.new(ein.outputs[0], setz.inputs["Geometry"])
l.new(schub.outputs[0], setz.inputs["Offset"])
l.new(setz.outputs[0], aus.inputs[0])
gn = hoch.modifiers.new("Platten", "NODES")
gn.node_group = baum

# ---------------------------------------------------------------- niedriges Netz
tief = kugel("SM_Ing_Glutei", 40, 22)
# leicht nach außen, damit es die Platten umschließt (der Bake-Käfig nimmt den Rest)
for v in tief.data.vertices:
    v.co = v.co * 1.006
bpy.context.view_layer.objects.active = tief
tief.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.01)
bpy.ops.object.mode_set(mode="OBJECT")
tief.select_set(False)
log("niedrig", len(tief.data.polygons), "Flächen")


# ---------------------------------------------------------------- Material zum Backen (gleiches Muster)
def bild(name, farbraum):
    b = bpy.data.images.new(name, AUFLOESUNG, AUFLOESUNG, alpha=False, float_buffer=False)
    b.colorspace_settings.name = farbraum
    return b


mat = bpy.data.materials.new("M_Glutei_Backen")
mat.use_nodes = True
mn = mat.node_tree.nodes
ml = mat.node_tree.links
mn.clear()
ausgabe = mn.new("ShaderNodeOutputMaterial")
emit = mn.new("ShaderNodeEmission")
ml.new(emit.outputs[0], ausgabe.inputs["Surface"])
koord = mn.new("ShaderNodeTexCoord")
szug = mn.new("ShaderNodeTexNoise")
szug.inputs["Scale"].default_value = 5.0
szug.inputs["Detail"].default_value = 3.0
ml.new(koord.outputs["Object"], szug.inputs["Vector"])
szug_m = mn.new("ShaderNodeVectorMath")
szug_m.operation = "MULTIPLY_ADD"
szug_m.inputs[1].default_value = (VERZUG, VERZUG, VERZUG)
ml.new(szug.outputs["Color"], szug_m.inputs[0])
ml.new(koord.outputs["Object"], szug_m.inputs[2])
sv = mn.new("ShaderNodeTexVoronoi")
sv.feature = "DISTANCE_TO_EDGE"
sv.inputs["Scale"].default_value = PLATTEN
ml.new(szug_m.outputs[0], sv.inputs["Vector"])
fuge = mn.new("ShaderNodeMapRange")  # 1 in der Fuge, 0 auf der Platte
fuge.interpolation_type = "SMOOTHSTEP"
fuge.inputs["From Min"].default_value = 0.0
fuge.inputs["From Max"].default_value = FUGE
fuge.inputs["To Min"].default_value = 1.0
fuge.inputs["To Max"].default_value = 0.0
ml.new(sv.outputs["Distance"], fuge.inputs["Value"])
rausch = mn.new("ShaderNodeTexNoise")
rausch.inputs["Scale"].default_value = 18.0
rausch.inputs["Detail"].default_value = 8.0
ml.new(koord.outputs["Object"], rausch.inputs["Vector"])
fein = mn.new("ShaderNodeTexNoise")
fein.inputs["Scale"].default_value = 70.0
fein.inputs["Detail"].default_value = 4.0
ml.new(koord.outputs["Object"], fein.inputs["Vector"])
# feine Adern über die Platten (Glut scheint durch dünne Stellen): ein zweites, feines Voronoi
adern = mn.new("ShaderNodeTexVoronoi")
adern.feature = "DISTANCE_TO_EDGE"
adern.inputs["Scale"].default_value = PLATTEN * 3.2
ml.new(szug_m.outputs[0], adern.inputs["Vector"])
flecken = mn.new("ShaderNodeTexNoise")
flecken.inputs["Scale"].default_value = 6.0
ml.new(koord.outputs["Object"], flecken.inputs["Vector"])
flecken_m = mn.new("ShaderNodeMapRange")
flecken_m.inputs["From Min"].default_value = 0.5
flecken_m.inputs["From Max"].default_value = 0.65
adern_m = mn.new("ShaderNodeMapRange")
adern_m.inputs["From Min"].default_value = 0.0
adern_m.inputs["From Max"].default_value = 0.012
adern_m.inputs["To Min"].default_value = 0.22
adern_m.inputs["To Max"].default_value = 0.0
ml.new(adern.outputs["Distance"], adern_m.inputs["Value"])
ml.new(flecken.outputs["Fac"], flecken_m.inputs["Value"])
adern_f = mn.new("ShaderNodeMath")
adern_f.operation = "MULTIPLY"
ml.new(adern_m.outputs["Result"], adern_f.inputs[0])
ml.new(flecken_m.outputs["Result"], adern_f.inputs[1])
# Fugen glühen ungleich: manche hell, manche fast erloschen
breit = mn.new("ShaderNodeTexNoise")
breit.inputs["Scale"].default_value = 3.5
ml.new(koord.outputs["Object"], breit.inputs["Vector"])
breit_m = mn.new("ShaderNodeMapRange")
breit_m.inputs["From Min"].default_value = 0.35
breit_m.inputs["From Max"].default_value = 0.65
breit_m.inputs["To Min"].default_value = 0.25
breit_m.inputs["To Max"].default_value = 1.0
ml.new(breit.outputs["Fac"], breit_m.inputs["Value"])
fuge_g = mn.new("ShaderNodeMath")
fuge_g.operation = "MULTIPLY"
ml.new(fuge.outputs["Result"], fuge_g.inputs[0])
ml.new(breit_m.outputs["Result"], fuge_g.inputs[1])
glut = mn.new("ShaderNodeMath")
glut.operation = "MAXIMUM"
glut.use_clamp = True
ml.new(fuge_g.outputs[0], glut.inputs[0])
ml.new(adern_f.outputs[0], glut.inputs[1])

# Farbe: Platten schwarzbraun mit fleckiger Schlacke, Fugen dunkel glutrot (das Leuchten kommt im Spiel dazu)
platte = mn.new("ShaderNodeValToRGB")
platte.color_ramp.elements[0].position = 0.3
platte.color_ramp.elements[0].color = (0.018, 0.014, 0.012, 1.0)
platte.color_ramp.elements[1].position = 0.75
platte.color_ramp.elements[1].color = (0.07, 0.045, 0.032, 1.0)
ml.new(rausch.outputs["Fac"], platte.inputs["Fac"])
farbe = mn.new("ShaderNodeMix")
farbe.data_type = "RGBA"
farbe.inputs["B"].default_value = (0.42, 0.09, 0.015, 1.0)
ml.new(glut.outputs[0], farbe.inputs["Factor"])
ml.new(platte.outputs["Color"], farbe.inputs["A"])

# Maske: R Glut, G Rauheit (Platten rau, Fugen feucht-glatter), B Höhlung (Fuge dunkel)
rau = mn.new("ShaderNodeMapRange")
rau.inputs["To Min"].default_value = 0.72
rau.inputs["To Max"].default_value = 0.92
ml.new(fein.outputs["Fac"], rau.inputs["Value"])
rau_fuge = mn.new("ShaderNodeMix")
rau_fuge.data_type = "FLOAT"
rau_fuge.inputs["B"].default_value = 0.45
ml.new(fuge.outputs["Result"], rau_fuge.inputs["Factor"])
ml.new(rau.outputs["Result"], rau_fuge.inputs["A"])
hoehl = mn.new("ShaderNodeMath")
hoehl.operation = "SUBTRACT"
hoehl.inputs[0].default_value = 1.0
ml.new(fuge.outputs["Result"], hoehl.inputs[1])
maske = mn.new("ShaderNodeCombineColor")
ml.new(glut.outputs[0], maske.inputs[0])
ml.new(rau_fuge.outputs["Result"], maske.inputs[1])
ml.new(hoehl.outputs[0], maske.inputs[2])

ziel = mn.new("ShaderNodeTexImage")
tief.data.materials.append(mat)
hoch.data.materials.append(mat)

szene.render.bake.margin = 8


def backen(name, quelle, farbraum):
    b = bild(name, farbraum)
    ziel.image = b
    mn.active = ziel
    ml.new(quelle, emit.inputs["Color"])
    bpy.ops.object.select_all(action="DESELECT")
    tief.select_set(True)
    bpy.context.view_layer.objects.active = tief
    bpy.ops.object.bake(type="EMIT")
    b.filepath_raw = os.path.join(AUS, name + ".png")
    b.file_format = "PNG"
    b.save()
    log("gebacken", name)


backen("T_Ing_Glutei_Farbe", farbe.outputs["Result"], "sRGB")
backen("T_Ing_Glutei_Maske", maske.outputs["Color"], "Non-Color")

# Normal vom hohen Netz
nb = bild("T_Ing_Glutei_Normal", "Non-Color")
ziel.image = nb
mn.active = ziel
szene.render.bake.use_selected_to_active = True
szene.render.bake.cage_extrusion = 0.02
szene.render.bake.max_ray_distance = 0.05
bpy.ops.object.select_all(action="DESELECT")
hoch.select_set(True)
tief.select_set(True)
bpy.context.view_layer.objects.active = tief
bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT")
nb.filepath_raw = os.path.join(AUS, "T_Ing_Glutei_Normal.png")
nb.file_format = "PNG"
nb.save()
log("gebacken Normal")

# ---------------------------------------------------------------- Vorschau-Material, Export, Bild
tief.data.materials.clear()
vm = bpy.data.materials.new("M_Ing_Glutei")
vm.use_nodes = True
bsdf = vm.node_tree.nodes["Principled BSDF"]
vt = vm.node_tree.nodes.new("ShaderNodeTexImage")
vt.image = bpy.data.images["T_Ing_Glutei_Farbe"]
vm.node_tree.links.new(vt.outputs[0], bsdf.inputs["Base Color"])
vn = vm.node_tree.nodes.new("ShaderNodeTexImage")
vn.image = nb
nm = vm.node_tree.nodes.new("ShaderNodeNormalMap")
vm.node_tree.links.new(vn.outputs[0], nm.inputs["Color"])
vm.node_tree.links.new(nm.outputs[0], bsdf.inputs["Normal"])
vk = vm.node_tree.nodes.new("ShaderNodeTexImage")
vk.image = bpy.data.images["T_Ing_Glutei_Maske"]
sep = vm.node_tree.nodes.new("ShaderNodeSeparateColor")
vm.node_tree.links.new(vk.outputs[0], sep.inputs[0])
vm.node_tree.links.new(sep.outputs[1], bsdf.inputs["Roughness"])
em = vm.node_tree.nodes.new("ShaderNodeMath")
em.operation = "MULTIPLY"
em.inputs[1].default_value = 2.5
vm.node_tree.links.new(sep.outputs[0], em.inputs[0])
bsdf.inputs["Emission Color"].default_value = (1.0, 0.35, 0.06, 1.0)
vm.node_tree.links.new(em.outputs[0], bsdf.inputs["Emission Strength"])
tief.data.materials.append(vm)

bpy.data.objects.remove(hoch)
bpy.ops.object.select_all(action="DESELECT")
tief.select_set(True)
bpy.context.view_layer.objects.active = tief
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
bpy.ops.export_scene.fbx(filepath=os.path.join(AUS, "SM_Ing_Glutei.fbx"), use_selection=True, object_types={"MESH"},
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE",
                         use_tspace=True, path_mode="STRIP", axis_forward="-Y", axis_up="Z")
log("exportiert", len(tief.data.polygons), "Flächen")

# Vorschau für mich: drei Ansichten nebeneinander
kam = bpy.data.objects.new("Kamera", bpy.data.cameras.new("Kamera"))
szene.collection.objects.link(kam)
szene.camera = kam
kam.location = (1.15, -0.95, 0.35)
kam.rotation_euler = (math.radians(78), 0, math.radians(50))
kam.data.lens = 85
licht = bpy.data.objects.new("Licht", bpy.data.lights.new("Licht", "AREA"))
licht.data.energy = 120
licht.data.size = 1.5
licht.location = (0.8, -1.2, 1.4)
licht.rotation_euler = (math.radians(45), 0, math.radians(35))
szene.collection.objects.link(licht)
welt = bpy.data.worlds.new("Welt")
welt.color = (0.05, 0.05, 0.055)
szene.world = welt
szene.render.resolution_x = 700
szene.render.resolution_y = 700
szene.cycles.samples = 48
szene.render.filepath = os.path.join(AUS, "vorschau.png")
bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AUS, "Glutei.blend"))
log("fertig")
