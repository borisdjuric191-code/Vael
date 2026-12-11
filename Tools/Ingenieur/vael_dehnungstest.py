"""Dehnungstest (11.12.2026): misst, wie stark die Rüstungsteile des Aschenjäger II in drei Testposen reißen, je Gewichtungsart.
Aufruf: blender -b --factory-startup -P vael_dehnungstest.py -- <jetzt|glatt|insel|transfer|transfer_glatt|transfer_glatt_insel>
Eine Kante gilt als gerissen, wenn sie länger als das 1,5-fache oder kürzer als das 0,6-fache wird."""
import bpy, bmesh, math, sys
from mathutils import Matrix, Vector
D="C:/Projekte/Vael_Quellen/Ingenieur/Aschenjaeger/05_rig_stufe2"
BODY="C:/Projekte/Vael_Quellen/Ingenieur/Grundkoerper/Mann/04_export/SK_IngenieurMann_Koerper.fbx"
VAR=sys.argv[sys.argv.index("--")+1]
bpy.ops.wm.read_factory_settings(use_empty=True)
def imp(fp):
    before=set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=fp)
    return [o for o in bpy.data.objects if o not in before]
rig=None; meshes=[]
for p in ("Brust","Arme","Beine"):
    new=imp("%s/SKM_Ing_AJ2_%s.fbx"%(D,p))
    a=[o for o in new if o.type=="ARMATURE"][0]
    if rig is None: rig=a
    for m in new:
        if m.type=="MESH":
            for mod in m.modifiers:
                if mod.type=="ARMATURE": mod.object=rig
            meshes.append(m)
bones=set(rig.data.bones.keys())
def is_free(g): return g.startswith("mantel_")
if VAR in ("transfer","transfer_glatt","transfer_glatt_insel"):
    body=[o for o in imp(BODY) if o.type=="MESH"][0]; barm=body.parent
    # body groups the armour skeleton lacks (twist, fingers) go to the nearest ancestor it has
    def owner(n):
        b=barm.data.bones.get(n)
        while b is not None and b.name not in bones: b=b.parent
        return b.name if b else None
    for m in meshes:
        # keep the mantle chains of the AJ2 as they are; everything else from the body
        keep={}
        mi={g.index:g.name for g in m.vertex_groups}
        for v in m.data.vertices:
            w=sum(g.weight for g in v.groups if is_free(mi[g.group]))
            keep[v.index]=w
        tmp=body.copy(); tmp.data=body.data.copy(); bpy.context.scene.collection.objects.link(tmp)
        for g in list(tmp.vertex_groups):
            o=owner(g.name)
            if o is None: tmp.vertex_groups.remove(g)
        # merge groups with the same owner
        groups={}
        for g in tmp.vertex_groups: groups.setdefault(owner(g.name),[]).append(g.name)
        merged={}
        for v in tmp.data.vertices:
            for ge in v.groups:
                o=owner(tmp.vertex_groups[ge.group].name); merged.setdefault(o,{}); merged[o][v.index]=merged[o].get(v.index,0)+ge.weight
        for g in list(tmp.vertex_groups): tmp.vertex_groups.remove(g)
        for o,ws in merged.items():
            vg=tmp.vertex_groups.new(name=o)
            for i,w in ws.items(): vg.add([i],w,"REPLACE")
        for o in merged:
            if o not in m.vertex_groups: m.vertex_groups.new(name=o)
        saved={g.name:{} for g in m.vertex_groups if is_free(g.name)}
        for v in m.data.vertices:
            for ge in v.groups:
                n=mi[ge.group]
                if is_free(n): saved[n][v.index]=ge.weight
        for g in m.vertex_groups:
            if not is_free(g.name): m.vertex_groups.remove(g) if False else None
        for g in [g for g in m.vertex_groups if not is_free(g.name)]: m.vertex_groups.remove(g)
        for o in merged: m.vertex_groups.new(name=o)
        dt=m.modifiers.new("DT","DATA_TRANSFER"); dt.object=tmp; dt.use_vert_data=True
        dt.data_types_verts={"VGROUP_WEIGHTS"}; dt.vert_mapping="POLYINTERP_NEAREST"
        dt.layers_vgroup_select_src="ALL"; dt.layers_vgroup_select_dst="NAME"
        bpy.context.view_layer.objects.active=m
        bpy.ops.object.modifier_move_to_index(modifier="DT", index=0)
        bpy.ops.object.modifier_apply(modifier="DT")
        # mantle share stays, body weights fill the rest
        for v in m.data.vertices:
            k=keep[v.index]
            if k>0:
                for ge in v.groups:
                    if not is_free(m.vertex_groups[ge.group].name): ge.weight*= (1-k)
        bpy.data.objects.remove(tmp)
if VAR in ("glatt","transfer_glatt","transfer_glatt_insel"):
    for m in meshes:
        bpy.context.view_layer.objects.active=m; m.select_set(True)
        bpy.ops.object.mode_set(mode="WEIGHT_PAINT")
        bpy.ops.object.vertex_group_smooth(group_select_mode="ALL", factor=0.5, repeat=8, expand=0.0)
        bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
        bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
        bpy.ops.object.mode_set(mode="OBJECT"); m.select_set(False)
if VAR in ("insel","transfer_glatt_insel"):
    for m in meshes:
        bm=bmesh.new(); bm.from_mesh(m.data); bm.verts.ensure_lookup_table()
        seen=set()
        for v0 in bm.verts:
            if v0.index in seen: continue
            isl=[];st=[v0];seen.add(v0.index)
            while st:
                c=st.pop();isl.append(c.index)
                for e in c.link_edges:
                    o=e.other_vert(c)
                    if o.index not in seen: seen.add(o.index);st.append(o)
            if len(isl)>1500: continue
            acc={}
            for i in isl:
                for ge in m.data.vertices[i].groups: acc[ge.group]=acc.get(ge.group,0)+ge.weight/len(isl)
            for i in isl:
                for gi,w in acc.items(): m.vertex_groups[gi].add([i],w,"REPLACE")
        bm.free()
rest={m.name:[e.vertices[:] for e in m.data.edges] for m in meshes}
def lengths(m, ev):
    dg=bpy.context.evaluated_depsgraph_get(); me=m.evaluated_get(dg).to_mesh()
    co=[v.co.copy() for v in me.vertices]; m.evaluated_get(dg).to_mesh_clear()
    return [(co[a]-co[b]).length for a,b in ev]
base={m.name:lengths(m,rest[m.name]) for m in meshes}
POSES={
 "Lauf":[("thigh_l",(1,0,0),-60),("calf_l",(1,0,0),75),("thigh_r",(1,0,0),35),("calf_r",(1,0,0),20)],
 "Arme":[("upperarm_l",(1,0,0),-75),("lowerarm_l",(1,0,0),-80),("upperarm_r",(1,0,0),45),("upperarm_r",(0,1,0),-40)],
 "Drehen":[("spine_03",(0,0,1),25),("spine_05",(0,0,1),20),("pelvis",(1,0,0),-15)],
}
bpy.context.view_layer.objects.active=rig; bpy.ops.object.mode_set(mode="POSE")
out=[]
for pname,rots in POSES.items():
    for pb in rig.pose.bones: pb.matrix_basis=Matrix()
    bpy.context.view_layer.update()
    for b,ax,deg in rots:
        pb=rig.pose.bones[b]; h=pb.head.copy()
        R=Matrix.Translation(h)@Matrix.Rotation(math.radians(deg),4,Vector(ax))@Matrix.Translation(-h)
        pb.matrix=R@pb.matrix; bpy.context.view_layer.update()
    tot=bad=0; worst=1
    for m in meshes:
        L=lengths(m,rest[m.name])
        for l0,l1 in zip(base[m.name],L):
            if l0<1e-5: continue
            r=l1/l0; tot+=1; worst=max(worst,r,1/max(r,1e-6))
            if r>1.5 or r<0.6: bad+=1
    out.append("%s: %.2f %% Kanten gerissen, schlimmste x%.1f"%(pname,100*bad/tot,worst))
print("ERGEBNIS",VAR," | ".join(out))
