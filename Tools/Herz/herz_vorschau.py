"""Preview renders of the Herz pieces (workbench, two views each) to check the shapes before Unreal.
  blender -b --factory-startup -P herz_vorschau.py -- <fbx folder> <out folder> [Name,Name]
"""
import bpy, sys, os, math
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = args[0], args[1]
NUR = args[2].split(",") if len(args) > 2 else None
os.makedirs(OUT, exist_ok=True)

for f in sorted(os.listdir(SRC)):
    if not f.endswith(".fbx"):
        continue
    name = f[:-4]
    if NUR and name not in NUR:
        continue
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(SRC, f))
    objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    lo = Vector((1e9, 1e9, 1e9)); hi = -lo
    for o in objs:
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            lo = Vector(map(min, lo, w)); hi = Vector(map(max, hi, w))
    centre, size = (lo + hi) / 2, (hi - lo).length
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "MATCAP"
    scene.display.shading.color_type = "VERTEX"
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = 640, 480
    scene.world = bpy.data.worlds.new("w")
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.lens = 40
    for k, d in enumerate((Vector((-1, -1, 1.15)), Vector((1.0, -0.15, 0.25)))):
        cam.location = centre + d.normalized() * size * 1.05
        cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(OUT, f"{name}_{k}.png")
        bpy.ops.render.render(write_still=True)
    print("VORSCHAU", name, flush=True)
