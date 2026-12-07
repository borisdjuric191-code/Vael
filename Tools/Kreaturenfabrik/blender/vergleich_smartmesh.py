"""Vergleich altes Tripo-Modell (links) vs. Tripo-Smart-Mesh (rechts), gleiche Hoehe.

blender -b --factory-startup --python vergleich_smartmesh.py -- <alt> <neu> <ausgabeordner>
"""
import bpy, sys, os, math
from mathutils import Vector

_a = sys.argv[sys.argv.index("--") + 1:]
ALT, NEU, AUS = _a[:3]
DREH_NEU = math.radians(float(_a[3])) if len(_a) > 3 else 0.0
os.makedirs(AUS, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def lade(p):
    vorher = set(bpy.data.objects)
    if p.lower().endswith('.fbx'):
        bpy.ops.import_scene.fbx(filepath=p)
    else:
        bpy.ops.import_scene.gltf(filepath=p)
    return [o for o in bpy.data.objects if o not in vorher]


def bbox(objs):
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ Vector(c) for o in objs if o.type == 'MESH' for c in o.bound_box]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    return lo, hi


info = []
for i, p in enumerate((ALT, NEU)):
    objs = lade(p)
    halter = bpy.data.objects.new('H', None)
    sc.collection.objects.link(halter)
    lo, hi = bbox(objs)
    halter.location = ((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z)
    bpy.context.view_layer.update()
    for o in objs:
        if o.parent is None:
            mw = o.matrix_world.copy()
            o.parent = halter
            o.matrix_world = mw
    s = 2.0 / (hi.z - lo.z)
    halter.scale = (s, s, s)
    halter.rotation_euler = (0, 0, DREH_NEU if i == 1 else 0.0)
    halter.location = (0, 0, 0)
    bpy.context.view_layer.update()
    lo, hi = bbox(objs)
    halter.location = (-(lo.x + hi.x) / 2 + (i - 0.5) * 1.6, -(lo.y + hi.y) / 2, -lo.z)
    tris = sum(sum(len(f.vertices) - 2 for f in o.data.polygons) for o in objs if o.type == 'MESH')
    imgs = sorted({n.image.name + ' ' + 'x'.join(map(str, n.image.size)) for o in objs if o.type == 'MESH'
                   for m in o.data.materials if m and m.use_nodes for n in m.node_tree.nodes
                   if n.type == 'TEX_IMAGE' and n.image})
    info.append(f"{os.path.basename(p)}: {tris} Dreiecke; Texturen: {', '.join(imgs)}")
print('INFO', *info, sep='\n')
open(os.path.join(AUS, 'werte.txt'), 'w', encoding='utf-8').write('\n'.join(info))

w = bpy.data.worlds.new('W')
w.use_nodes = True
w.node_tree.nodes['Background'].inputs['Color'].default_value = (0.32, 0.33, 0.35, 1)
w.node_tree.nodes['Background'].inputs['Strength'].default_value = 1.0
sc.world = w
for rot, e in (((50, 0, 30), 3.0), ((60, 0, 200), 1.2)):
    l = bpy.data.objects.new('L', bpy.data.lights.new('L', 'SUN'))
    sc.collection.objects.link(l)
    l.data.energy = e
    l.rotation_euler = [math.radians(a) for a in rot]
cam = bpy.data.objects.new('C', bpy.data.cameras.new('C'))
sc.collection.objects.link(cam)
sc.camera = cam
sc.render.engine = 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 1400, 1000
sc.view_settings.view_transform = 'Standard'

# Tripo-Figuren schauen nach -Y (vorn)
for name, ort, ziel, linse in (
        ("vorn", (0, -6.2, 1.1), (0, 0, 1.0), 40),
        ("schraeg", (3.6, -4.8, 1.6), (0, 0, 1.0), 40),
        ("hinten", (0, 6.2, 1.1), (0, 0, 1.0), 40),
        ("haende_alt", (-0.8, -2.6, 1.0), (-0.8, 0, 0.95), 45),
        ("haende_neu", (0.8, -2.6, 1.0), (0.8, 0, 0.95), 45),
        ("kopf_alt", (-0.8, -2.0, 1.75), (-0.8, 0, 1.7), 55),
        ("kopf_neu", (0.8, -2.0, 1.75), (0.8, 0, 1.7), 55)):
    cam.location = ort
    cam.data.lens = linse
    cam.rotation_euler = (Vector(ziel) - Vector(ort)).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(AUS, f'{name}.png')
    bpy.ops.render.render(write_still=True)
print('FERTIG')
