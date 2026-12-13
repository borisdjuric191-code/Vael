# The Schnappwurz as a still plant for the beds (rest pose of the creature, arbeit/01_vorbereitet.blend) -> 04_export/SM_Schnappwurz.fbx
#   blender -b C:/Projekte/Vael_Quellen/Schnappwurz/arbeit/01_vorbereitet.blend -P schnappwurz_standmodell.py
# Scripts/BuildSchnappwurzModell.py brings it into the project.
import bpy,os
z='C:/Projekte/Vael_Quellen/Schnappwurz/04_export'; os.makedirs(z,exist_ok=True)
o=bpy.data.objects['Schnappwurz']
from mathutils import Vector
low=min((o.matrix_world@v.co).z for v in o.data.vertices); print('LOW',low)
o.location.z-=low
bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active=o
bpy.ops.object.transform_apply()
o.data.materials[0].name='Schnappwurz'
bpy.ops.export_scene.fbx(filepath=z+'/SM_Schnappwurz.fbx',use_selection=True,object_types={'MESH'},mesh_smooth_type='FACE',path_mode='STRIP',bake_anim=False)
