"""Vergleich der Pfuhlnatter: jetziges HD-Modell vs. Tripo-Retopologie vs. neues Tripo-Smart-Mesh.

Alle drei bekommen dieselbe prozedurale Kriechwelle (Drehung um die Hochachse entlang der
laengsten Knochenkette) und werden nebeneinander gerendert.

blender -b --factory-startup --python vergleich_tripo.py -- <ausgabeordner> <weg1.fbx> <weg2.fbx>
"""
import bpy, sys, math, os
from mathutils import Vector, Matrix, Quaternion

args = sys.argv[sys.argv.index('--') + 1:]
AUS, WEG1, WEG2 = args[0], args[1], args[2]
HD_BLEND = r"C:\Projekte\Vael_Quellen\Pfuhlnatter\arbeit\04_animationen.blend"
LAENGE = 4.2          # alle auf dieselbe Laenge (m)
FRAMES = 48
AMP = 0.42            # Wellenhoehe (rad) des Kurswinkels
WELLEN = 1.6          # Wellen auf der Koerperlaenge

os.makedirs(AUS, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def neue_objekte(vorher):
    return [o for o in bpy.data.objects if o.name not in vorher]


def lade_hd():
    vorher = {o.name for o in bpy.data.objects}
    with bpy.data.libraries.load(HD_BLEND, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n in ('Pfuhlnatter', 'Pfuhlnatter_Skelett')]
    for o in dst.objects:
        sc.collection.objects.link(o)
    neu = neue_objekte(vorher)
    for o in neu:
        if o.animation_data:
            o.animation_data.action = None
    return neu


def lade_fbx(p):
    vorher = {o.name for o in bpy.data.objects}
    bpy.ops.import_scene.fbx(filepath=p)
    neu = neue_objekte(vorher)
    for o in neu:
        if o.animation_data:
            o.animation_data.action = None
    return neu


def welt_bbox(meshes):
    dg = bpy.context.evaluated_depsgraph_get()
    pts = []
    for m in meshes:
        ev = m.evaluated_get(dg)
        pts += [ev.matrix_world @ Vector(c) for c in ev.bound_box]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    return lo, hi


def wurzel_von(objs):
    return [o for o in objs if o.parent is None or o.parent not in objs]


def kette(arm):
    """Laengster Weg durch den Knochenbaum (nach Knochenlaenge)."""
    bones = arm.data.bones
    nachbarn = {b.name: [] for b in bones}
    for b in bones:
        if b.parent:
            nachbarn[b.name].append(b.parent.name)
            nachbarn[b.parent.name].append(b.name)

    def weitester(start):
        dist = {start: bones[start].length}
        vor = {start: None}
        stapel = [start]
        while stapel:
            n = stapel.pop()
            for m in nachbarn[n]:
                if m not in dist:
                    dist[m] = dist[n] + bones[m].length
                    vor[m] = n
                    stapel.append(m)
        ende = max(dist, key=dist.get)
        weg = []
        while ende:
            weg.append(ende)
            ende = vor[ende]
        return weg

    a = weitester(bones[0].name)[0]
    return weitester(a)  # von einem Ende zum anderen


def ist_kopf(name):
    n = name.lower()
    return 'head' in n or 'kopf' in n or 'krone' in n


def richte_ein(objs, y_versatz):
    """Kette Schwanz->Kopf nach +X, auf LAENGE skalieren, Mitte nach (0, y)."""
    arms = [o for o in objs if o.type == 'ARMATURE']
    meshes = [o for o in objs if o.type == 'MESH']
    arm = arms[0]
    bpy.context.view_layer.update()
    weg = kette(arm)
    k = len(weg)
    if sum(ist_kopf(n) for n in weg[:k // 3]) > sum(ist_kopf(n) for n in weg[-k // 3:]):
        weg = weg[::-1]
    b0, b1 = arm.data.bones[weg[0]], arm.data.bones[weg[-1]]
    p0 = arm.matrix_world @ b0.head_local
    p1 = arm.matrix_world @ b1.tail_local
    richtung = Vector((p1.x - p0.x, p1.y - p0.y))
    leer = bpy.data.objects.new('Halter', None)
    sc.collection.objects.link(leer)
    lo, hi = welt_bbox(meshes)
    leer.location = Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))
    bpy.context.view_layer.update()
    for o in wurzel_von(objs):
        mw = o.matrix_world.copy()
        o.parent = leer
        o.matrix_world = mw
    leer.rotation_euler = (0, 0, -math.atan2(richtung.y, richtung.x))
    bpy.context.view_layer.update()
    lo, hi = welt_bbox(meshes)
    s = LAENGE / (hi.x - lo.x)
    leer.scale = (s, s, s)
    bpy.context.view_layer.update()
    lo, hi = welt_bbox(meshes)
    leer.location -= Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2 - y_versatz, lo.z))
    bpy.context.view_layer.update()
    return arm, meshes


def welle(arm):
    weg = kette(arm)
    bones = arm.data.bones
    # Bogenlaenge (Mitte jedes Knochens) entlang des Wegs, in Armature-Einheiten
    s, pos = 0.0, {}
    for n in weg:
        pos[n] = s + bones[n].length / 2
        s += bones[n].length
    L = s
    auf_arm = (arm.matrix_world.to_3x3().inverted() @ Vector((0, 0, 1))).normalized()
    for f in range(FRAMES * 2 + 1):
        t = f / FRAMES
        for n in weg:
            b = bones[n]
            pb = arm.pose.bones[n]

            def kurs(name):
                return AMP * math.sin(2 * math.pi * (WELLEN * pos[name] / L - t)) if name in pos else 0.0
            eltern = b.parent.name if b.parent else None
            winkel = kurs(n) - kurs(eltern) if eltern in pos else kurs(n)
            achse = (b.matrix_local.to_3x3().inverted() @ auf_arm).normalized()
            pb.rotation_mode = 'QUATERNION'
            pb.rotation_quaternion = Quaternion(achse, winkel)
            pb.keyframe_insert('rotation_quaternion', frame=f + 1)
    return len(weg), L


def text(t, ort, groesse=0.32):
    cu = bpy.data.curves.new('T', 'FONT')
    cu.body = t
    cu.size = groesse
    ob = bpy.data.objects.new('T', cu)
    sc.collection.objects.link(ob)
    ob.location = ort
    ob.rotation_euler = (math.radians(55), 0, 0)
    m = bpy.data.materials.new('Schrift')
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    e = nt.nodes.new('ShaderNodeEmission')
    e.inputs['Strength'].default_value = 2.0
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    nt.links.new(e.outputs[0], o.inputs[0])
    cu.materials.append(m)


modelle = [
    ('Jetzt im Spiel (HD-Modell)', lade_hd()),
    ('Weg 1: HD + Tripo-Retopologie', lade_fbx(WEG1)),
    ('Weg 2: Smart Mesh neu aus Zeichnung', lade_fbx(WEG2)),
]
info = []
ABSTAND = 30.0
for i, (name, objs) in enumerate(modelle):
    y = i * ABSTAND
    arm, meshes = richte_ein(objs, y)
    nk, L = welle(arm)
    tris = sum(sum(len(p.vertices) - 2 for p in m.data.polygons) for m in meshes)
    info.append(f"{name}: {tris} Dreiecke, {len(arm.data.bones)} Knochen, Wellenkette {nk} Knochen")
print('INFO', *info, sep='\n')
with open(os.path.join(AUS, 'werte.txt'), 'w', encoding='utf-8') as fh:
    fh.write('\n'.join(info))

# Boden, Licht, Kamera
bpy.ops.mesh.primitive_plane_add(size=200, location=(0, ABSTAND, 0))
boden = bpy.context.object
mb = bpy.data.materials.new('Boden')
mb.use_nodes = True
mb.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.08, 0.09, 0.08, 1)
boden.data.materials.append(mb)
sonne = bpy.data.lights.new('Sonne', 'SUN')
sonne.energy = 3.5
so = bpy.data.objects.new('Sonne', sonne)
sc.collection.objects.link(so)
so.rotation_euler = (math.radians(40), math.radians(10), math.radians(30))
w = bpy.data.worlds.new('W')
w.use_nodes = True
w.node_tree.nodes['Background'].inputs['Color'].default_value = (0.35, 0.37, 0.4, 1)
w.node_tree.nodes['Background'].inputs['Strength'].default_value = 0.8
sc.world = w


def kamera(name, ort, ziel, linse=35):
    cd = bpy.data.cameras.new(name)
    cd.lens = linse
    co = bpy.data.objects.new(name, cd)
    sc.collection.objects.link(co)
    co.location = ort
    richt = (Vector(ziel) - Vector(ort)).to_track_quat('-Z', 'Y')
    co.rotation_euler = richt.to_euler()
    return co


ganz = [kamera(f'Ganz{i}', (-0.6, i * ABSTAND - 5.6, 4.4), (0, i * ABSTAND, 0.35), 32) for i in range(3)]
naeher = [kamera(f'Nah{i}', (3.6, i * ABSTAND - 3.9, 2.4), (1.1, i * ABSTAND, 0.9), 35) for i in range(3)]

try:
    sc.render.engine = 'BLENDER_EEVEE_NEXT'
except TypeError:
    sc.render.engine = 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 1280, 800
sc.render.fps = 24
sc.frame_start, sc.frame_end = 1, FRAMES
sc.view_settings.view_transform = 'Standard'

# Standbilder: Ruhe (Frame 1) und Biegung (Frame 13), ganz und nah
for f in (1, 13):
    sc.frame_set(f)
    for i in range(3):
        for art, c in (('ganz', ganz[i]), ('nah', naeher[i])):
            sc.camera = c
            sc.render.filepath = os.path.join(AUS, f'{art}_{i}_f{f:02d}.png')
            bpy.ops.render.render(write_still=True)

# Filme der Welle (2 Durchlaeufe), je Modell ganz und nah
sc.frame_end = FRAMES * 2
sc.render.resolution_x, sc.render.resolution_y = 960, 600
try:
    sc.render.image_settings.media_type = 'VIDEO'
except Exception:
    pass
sc.render.image_settings.file_format = 'FFMPEG'
sc.render.ffmpeg.format = 'MPEG4'
sc.render.ffmpeg.codec = 'H264'
sc.render.ffmpeg.constant_rate_factor = 'HIGH'
for i in range(3):
    for art, c in (('ganz', ganz[i]), ('nah', naeher[i])):
        sc.camera = c
        sc.render.filepath = os.path.join(AUS, f'film_{art}_{i}.mp4')
        bpy.ops.render.render(animation=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AUS, 'vergleich.blend'))
print('FERTIG')
