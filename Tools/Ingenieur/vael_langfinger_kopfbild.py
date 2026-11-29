"""The toolbox picture of the Spürkapuze (Langfinger-Kluft, 29.11.): the set has no Kopf mesh (the face is the MetaHuman's), so
the picture is the head of the Tripo model itself, with the goggles on the brow and the hood behind, three-quarter from the front.
  blender -b --factory-startup -P vael_langfinger_kopfbild.py
Out: Vael_Quellen/Ingenieur/Langfinger/08_bilder/T_Ruestung_Langfinger_Helm.png (512, transparent)"""
import bpy, bmesh, math
from mathutils import Vector

SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Langfinger/02_tripo/Langfinger.glb"
OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Langfinger/08_bilder/T_Ruestung_Langfinger_Helm.png"

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
o = [m for m in bpy.data.objects if m.type == "MESH"][0]
o.data.transform(o.matrix_world)
o.matrix_world.identity()
pts = [v.co for v in o.data.vertices]
lo_z = min(p.z for p in pts)
cx = (min(p.x for p in pts) + max(p.x for p in pts)) / 2
cy = (min(p.y for p in pts) + max(p.y for p in pts)) / 2
H = max(p.z for p in pts) - lo_z
# keep the head and the hood: everything above the chin line
bm = bmesh.new()
bm.from_mesh(o.data)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if (v.co.z - lo_z) / H < 0.80], context="VERTS")
bm.to_mesh(o.data)
bm.free()
pts = [v.co for v in o.data.vertices]
lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
centre = (lo + hi) / 2
size = max(hi - lo)

s = bpy.context.scene
s.render.engine = "BLENDER_EEVEE_NEXT" if "BLENDER_EEVEE_NEXT" in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties["engine"].enum_items] else "BLENDER_EEVEE"
s.render.film_transparent = True
s.render.resolution_x = s.render.resolution_y = 512
s.view_settings.view_transform = "Standard"
cam_data = bpy.data.cameras.new("C")
cam_data.type = "ORTHO"
cam_data.ortho_scale = size * 1.15
cam = bpy.data.objects.new("C", cam_data)
s.collection.objects.link(cam)
s.camera = cam
# glTF: -Y is the figure's front after import (Blender Z up); look from front-left, a little above
look = Vector((0.55, -1.0, 0.25)).normalized()
cam.location = centre + look * size * 4
cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
for name, off, energy in (("Key", Vector((1.0, -1.5, 1.5)), 260.0), ("Fill", Vector((-1.5, -1.0, 0.5)), 70.0), ("Rim", Vector((0.0, 1.5, 1.0)), 160.0)):
    ld = bpy.data.lights.new(name, "AREA")
    ld.energy = energy * size * size * 4
    ld.size = size
    lo_ = bpy.data.objects.new(name, ld)
    s.collection.objects.link(lo_)
    lo_.location = centre + off * size * 2
    lo_.rotation_euler = (centre - lo_.location).to_track_quat("-Z", "Y").to_euler()
s.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("KOPFBILD done", OUT)
