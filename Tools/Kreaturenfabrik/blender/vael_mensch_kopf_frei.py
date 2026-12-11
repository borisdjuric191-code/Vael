"""
The head of a Tripo human without its shirt collar (Boris 11.12.2026, the engineer in the Langfinger set: "der Kragen ist noch
zu sehen"): from the saved blend of vael_mensch_tripo_rig.py, below the chin the wings of the collar that stand away from the
neck are cut off, and what is left of the cloth there takes the dark colour of the hair, like a neckcloth under the fur.

  blender -b <Ordner>/03_blender/<Name>.blend -P vael_mensch_kopf_frei.py -- <Ordner>/04_export/SK_<Name>_KopfFrei.fbx 160 7.5 156
  (z up to which it looks, cm; radius from the neck beyond which the collar goes; height below which it does)
then Tools/Kreaturenfabrik/unreal/vael_mensch_kopf_frei_import.py <Ordner>. A png path instead of the fbx renders views to check.
"""
import bpy, bmesh, sys, numpy as np
from mathutils import Vector
args=sys.argv[sys.argv.index("--")+1:]; out=args[0]; zkeep=float(args[1]); R0=float(args[2]); zwing=float(args[3])
head=[o for o in bpy.data.objects if o.name.endswith('_Kopf')][0]
me=head.data; mw=head.matrix_world
img=next(n.image for m in me.materials for n in m.node_tree.nodes if n.type=='TEX_IMAGE' and n.image)
W,H=img.size; px=np.array(img.pixels[:],dtype=np.float32).reshape(H,W,4)
uvl=me.uv_layers.active.data
def samp(u,v): return px[min(H-1,max(0,int(v*H))),min(W-1,max(0,int(u*W))),:3]
def fcol(p):
    us=[uvl[li].uv.copy() for li in p.loop_indices]; c0=sum(us,us[0]*0)/len(us)
    return np.array([samp(u.x,u.y) for u in [c0]+[c0*0.5+u*0.5 for u in us]])
# a dark hair texel: the top of the head
top=max(me.polygons,key=lambda p:(mw@p.center).z)
tuv=sum((uvl[li].uv for li in top.loop_indices),Vector((0,0)))/len(top.loop_indices)
print("hair", samp(tuv.x,tuv.y).round(2))
weg=[]; stoff=[]
for p in me.polygons:
    c=mw@p.center; z=c.z
    if z>=zkeep: continue
    rad=(c.x**2+(c.y-1.0)**2)**0.5
    if z<zwing and rad>R0: weg.append(p.index); continue
    cols=fcol(p); r,g,b=cols[:,0],cols[:,1],cols[:,2]
    sat=(r-b)/np.maximum(r,1e-3)
    cloth=((cols.max(1)>0.42)&(sat<0.3)).mean()>=0.5
    if cloth: stoff.append(p.index)
print("weg",len(weg),"stoff",len(stoff))
for i in stoff:
    for li in me.polygons[i].loop_indices: uvl[li].uv=tuv
bm=bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[bm.faces[i] for i in weg], context='FACES'); bm.to_mesh(me); bm.free()
if out.endswith('.fbx'):
    import os; sys.path.append(os.path.dirname(os.path.abspath(__file__))); import vael_mensch_aufbereiten as va
    arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]
    va.exportiere(arm, head, out); sys.exit(0)
for o in bpy.data.objects:
    if o.type=='ARMATURE' or (o.type=='MESH' and o is not head): o.hide_render=True
sc=bpy.context.scene; sc.render.engine='BLENDER_WORKBENCH'; sc.display.shading.color_type='TEXTURE'; sc.display.shading.light='STUDIO'
sc.render.resolution_x=500; sc.render.resolution_y=500
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera=cam; cam.data.type='ORTHO'; cam.data.ortho_scale=30
tgt=Vector((0,-2,162))
for name,d in (('f',Vector((0,-1,0.15))),('s',Vector((1,0,0.1))),('b',Vector((0,1,0.2))),('u',Vector((0.3,-1,-0.6)))):
    cam.location=tgt+d.normalized()*60; cam.rotation_euler=(tgt-cam.location).to_track_quat('-Z','Y').to_euler()
    sc.render.filepath=out+'_%s.png'%name; bpy.ops.render.render(write_still=True)
