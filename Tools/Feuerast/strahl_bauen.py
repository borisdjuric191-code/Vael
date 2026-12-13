# The jet of the dragon heads of the fire limb: an open cone, 1 m long along +X, thin at the nozzle (X = 0), U round it, V along it.
# Two skins, so it has depth. Writes Scripts/Data/Feuerast/SM_Duesenstrahl.fbx for Scripts/CreateAdernbaumKit.py
#   blender -b -P Tools/Feuerast/strahl_bauen.py
import math
import os
import bpy

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Scripts", "Data", "Feuerast", "SM_Duesenstrahl.fbx")
ROUND, LONG = 28, 26
bpy.ops.wm.read_factory_settings(use_empty=True)
places, faces, uvs = [], [], []
for skin, wide in enumerate((1.0, 0.55)):
    base = len(places)
    for j in range(LONG + 1):
        v = (j / LONG) ** 1.3
        r = wide * (0.0035 + 0.16 * v ** 1.22)
        for i in range(ROUND + 1):
            a = i / ROUND * math.tau
            places.append((v, r * math.cos(a), r * math.sin(a)))
    for j in range(LONG):
        for i in range(ROUND):
            k = base + j * (ROUND + 1) + i
            faces.append((k, k + 1, k + ROUND + 2, k + ROUND + 1))
            for c, d in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)):
                uvs.append((c / ROUND + skin * 0.37, 1.0 - (d / LONG) ** 1.3))  # Unreal counts V from the other end
mesh = bpy.data.meshes.new("SM_Duesenstrahl")
mesh.from_pydata(places, [], faces)
layer = mesh.uv_layers.new(name="UVMap")
for k, uv in enumerate(uvs):
    layer.data[k].uv = uv
mesh.shade_smooth()
thing = bpy.data.objects.new("SM_Duesenstrahl", mesh)
bpy.context.scene.collection.objects.link(thing)
bpy.context.view_layer.objects.active = thing
thing.select_set(True)
bpy.context.scene.unit_settings.scale_length = 1.0
bpy.ops.export_scene.fbx(filepath=os.path.abspath(OUT), use_selection=True, object_types={"MESH"}, mesh_smooth_type="FACE", axis_forward="X", axis_up="Z", add_leaf_bones=False, bake_anim=False)
