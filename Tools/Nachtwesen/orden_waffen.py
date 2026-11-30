"""Weapons and devices of the Orden der Narbe (Tripo 2026-11-29): straightened, sized, origin at the grip, the agreed fixes,
cut into moving parts where the game opens them, exported as static meshes for Unreal.

Tripo delivers every piece 1 m high, Z up. Here the long axis goes to +Z with the grip at the origin, so the game can
hang it on the hand bone. Fixes (Boris 2026-11-29):
  Brandeisen       the slit-eye head bent 90 degrees into a stamp face
  Siegelkreisstab  the bone shaft made longer
  Turmschild       the two iron eyelids as parts of their own (they open when the warden seals), a Nid eye behind them
  Predigtbuch      the front cover as a part of its own (it opens when the preacher casts)

    blender -b --factory-startup -P Tools/Nachtwesen/orden_waffen.py -- [Name ...]
Writes Vael_Quellen/Orden/Waffen/<Name>/export/SM_Orden_<Name>[_<Teil>].fbx, T_Orden_<Name>_*.png and check pictures.
"""
import math
import os
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import gemein  # noqa: E402

QUELLE = os.path.join(gemein.QUELLEN, "Orden", "Waffen")

# unten/oben: two points on the long axis (Tripo metres) that go to -Z/+Z; griff: share of the length from 'unten' where
# the hand holds it; laenge: real length in metres
WAFFEN = {
    "Siegelstab": dict(unten=(-0.31, 0.0, 0.03), oben=(0.3, 0.0, 0.95), griff=0.12, laenge=0.95, dreiecke=14000),
    "Weihrauchfass": dict(unten=(0.0, 0.0, 0.0), oben=(0.0, 0.0, 1.0), griff=0.98, laenge=0.85, dreiecke=14000),
    "Turmschild": dict(unten=(0.0, 0.0, 0.0), oben=(0.0, 0.0, 1.0), griff=0.5, laenge=1.5, dreiecke=16000),
    "Ritualsichel": dict(unten=(0.0, 0.0, 0.0), oben=(0.0, 0.0, 1.0), griff=0.14, laenge=0.5, dreiecke=10000),
    "Brandeisen": dict(unten=(0.3, 0.0, 0.97), oben=(-0.27, 0.0, 0.02), griff=0.1, laenge=0.7, dreiecke=10000),
    "Predigtbuch": dict(unten=(0.0, 0.0, 0.0), oben=(0.0, 0.0, 1.0), griff=0.5, laenge=0.4, dreiecke=12000),
    "Siegelkreisstab": dict(unten=(0.0, 0.0, 0.0), oben=(0.0, 0.0, 1.0), griff=0.42, laenge=1.6, dreiecke=14000),
}


def ordner(name, *teile):
    return os.path.join(QUELLE, name, *teile)


def laden(name, cfg):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=ordner(name, "02_tripo", name + ".glb"))
    ms = [o for o in bpy.data.objects if o.type == "MESH"]
    for o in bpy.data.objects:
        o.select_set(o in ms)
    bpy.context.view_layer.objects.active = ms[0]
    if len(ms) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.parent = None
    for o in [o for o in bpy.data.objects if o.type != "MESH"]:
        bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    texturen(name)
    n = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    if n > cfg["dreiecke"]:
        mod = obj.modifiers.new("Budget", "DECIMATE")
        mod.ratio = cfg["dreiecke"] / n
        bpy.ops.object.modifier_apply(modifier=mod.name)
    # Long axis to +Z, grip to the origin, real size
    u, o = Vector(cfg["unten"]), Vector(cfg["oben"])
    achse = (o - u).normalized()
    obj.data.transform(Matrix.Translation(-u))
    obj.data.transform(achse.rotation_difference(Vector((0.0, 0.0, 1.0))).to_matrix().to_4x4())
    s = cfg["laenge"] / (o - u).length
    obj.data.transform(Matrix.Scale(s, 4))
    obj.data.transform(Matrix.Translation(Vector((0.0, 0.0, -cfg["griff"] * cfg["laenge"]))))
    # centre it round the axis (x/y) at the grip height
    P = gemein.punkte(obj)
    nah = np.abs(P[:, 2]) < 0.04 * cfg["laenge"]
    if nah.any():
        m = P[nah].mean(axis=0)
        obj.data.transform(Matrix.Translation(Vector((-m[0], -m[1], 0.0))))
    for p in obj.data.polygons:
        p.use_smooth = True
    obj.name = obj.data.name = "SM_Orden_" + name
    return obj


def texturen(name):
    """The packed GLB images as T_Orden_<Name>_basecolor/roughness/metallic next to the export"""
    ziel = ordner(name, "export")
    os.makedirs(ziel, exist_ok=True)
    alt = gemein.ordner

    def umleiten(n, *teile):
        return os.path.join(ziel, *teile[1:]) if teile and teile[0] == "02_tripo" else alt(n, *teile)
    # glb_texturen writes to ordner(name, "02_tripo", name + ".fbm"); send that to export/ with our names
    gemein.ordner = lambda n, *t: ziel if t[:1] == ("02_tripo",) else alt(n, *t)
    try:
        gemein.glb_texturen("T_Orden_" + name)
    finally:
        gemein.ordner = alt


def teil_abtrennen(obj, maske, name):
    """Splits the faces whose points all lie in the mask into an object of their own"""
    bpy.context.view_layer.objects.active = obj
    P = gemein.punkte(obj)
    m = maske(P)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    raus = [f for f in bm.faces if all(m[v.index] for v in f.verts)]
    neu = obj.copy()
    neu.data = obj.data.copy()
    neu.name = neu.data.name = name
    bpy.context.scene.collection.objects.link(neu)
    behalten = set(f.index for f in raus)
    # in the new object keep only those faces, in the old one drop them
    for ziel, weg in ((neu, lambda i: i not in behalten), (obj, lambda i: i in behalten)):
        b2 = bmesh.new()
        b2.from_mesh(ziel.data)
        b2.faces.ensure_lookup_table()
        bmesh.ops.delete(b2, geom=[f for f in b2.faces if weg(f.index)], context="FACES")
        bmesh.ops.delete(b2, geom=[v for v in b2.verts if not v.link_faces], context="VERTS")
        b2.to_mesh(ziel.data)
        b2.free()
    bm.free()
    gemein.log(name, "%d Flaechen abgetrennt" % len(raus))
    return neu


def ursprung(obj, punkt):
    """Moves the object's origin to a point (its pivot in Unreal): the mesh shifts, the object goes there"""
    obj.data.transform(Matrix.Translation(-Vector(punkt)))
    obj.location = Vector(punkt)


def brandeisen(obj):
    """The slit-eye head bent 90 degrees about X: its face now looks forward (+Y), a stamp"""
    P = gemein.punkte(obj)
    kopf_unten = P[:, 2].max() - 0.12
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    drehpunkt = Vector((0.0, 0.0, kopf_unten))
    rot = Matrix.Rotation(math.radians(-90.0), 3, "X")
    for v in bm.verts:
        if v.co.z > kopf_unten:
            v.co = rot @ (v.co - drehpunkt) + drehpunkt
    bm.to_mesh(obj.data)
    bm.free()


def siegelkreisstab(obj):
    """Longer shaft: the bones between the foot spike and the ring stretched; the ring stays its size"""
    P = gemein.punkte(obj)
    z0, z1 = P[:, 2].min(), P[:, 2].max()
    lang = z1 - z0
    a, b = z0 + 0.12 * lang, z0 + 0.72 * lang
    f = 1.7
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    for v in bm.verts:
        z = v.co.z
        if z > b:
            v.co.z = z + (b - a) * (f - 1.0)
        elif z > a:
            v.co.z = a + (z - a) * f
    bm.to_mesh(obj.data)
    bm.free()


def turmschild(obj):
    """Lids: the bulging front plates either side of the slit (the rim stays on the body); a Nid eye behind them"""
    P = gemein.punkte(obj)
    breit = P[:, 0].max()
    hoch_lo, hoch_hi = P[:, 2].min(), P[:, 2].max()
    mitte_z = (hoch_lo + hoch_hi) / 2
    halb = (hoch_hi - hoch_lo) / 2
    vorne = np.percentile(P[:, 1], 30)

    def innen(P):
        # inside the oval of the rim and on the front side
        return ((P[:, 0] / (0.8 * breit)) ** 2 + ((P[:, 2] - mitte_z) / (0.86 * halb)) ** 2 < 1.0) & (P[:, 1] < vorne + 0.01)
    links = teil_abtrennen(obj, lambda P: innen(P) & (P[:, 0] < 0.0), "SM_Orden_Turmschild_LidL")
    rechts = teil_abtrennen(obj, lambda P: innen(P) & (P[:, 0] >= 0.0), "SM_Orden_Turmschild_LidR")
    # pivots on the outer edge of each lid (they swing outwards like doors)
    ursprung(links, (-0.8 * breit, vorne, mitte_z))
    ursprung(rechts, (0.8 * breit, vorne, mitte_z))
    # The eye behind: a flattened sphere, slit pupil from the material in the game
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1.0, location=(0.0, vorne + 0.06, mitte_z))
    auge = bpy.context.active_object
    auge.scale = (0.55 * breit, 0.06, 0.62 * halb)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    auge.name = auge.data.name = "SM_Orden_Turmschild_Auge"
    ursprung(auge, (0.0, vorne + 0.06, mitte_z))
    return [links, rechts, auge]


def predigtbuch(obj):
    """Front cover as a part of its own, hinged at the spine"""
    P = gemein.punkte(obj)
    y0, y1 = P[:, 1].min(), P[:, 1].max()
    x0, x1 = P[:, 0].min(), P[:, 0].max()
    dicke = y1 - y0
    deckel = teil_abtrennen(obj, lambda P: P[:, 1] < y0 + 0.16 * dicke, "SM_Orden_Predigtbuch_Deckel")
    # the spine is the side with the smaller x (the hinge)
    ursprung(deckel, (x0, y0, 0.0))
    # Loose pages were tried (2026-11-30) and dropped: a plain plane has no page texture; the glow between the pages
    # comes from the material in the game
    return [deckel]


def exportieren(name, objekte):
    ziel = ordner(name, "export")
    os.makedirs(ziel, exist_ok=True)
    for o in objekte:
        for x in bpy.context.scene.objects:
            x.select_set(x == o)
        bpy.context.view_layer.objects.active = o
        alt = o.location.copy()
        o.location = (0.0, 0.0, 0.0)
        bpy.ops.export_scene.fbx(filepath=os.path.join(ziel, o.name + ".fbx"), use_selection=True, object_types={"MESH"},
                                 apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE",
                                 path_mode="STRIP", embed_textures=False, bake_anim=False)
        o.location = alt
        gemein.log(name, "exportiert %s, Pivot %s" % (o.name, tuple(round(c, 3) for c in alt)))


def pruefbild(name):
    alle = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    lo = Vector((min(gemein.grenzen(o)[0][i] + o.location[i] for o in alle) for i in range(3)))
    hi = Vector((max(gemein.grenzen(o)[1][i] + o.location[i] for o in alle) for i in range(3)))
    mitte = (lo + hi) / 2
    g = max(hi - lo) * 1.15
    for a in ("vorne", "seite"):
        gemein.rendern(ordner(name, "vorschau", "pruef_%s.png" % a), gemein.ANSICHTEN[a], mitte, g, 360)


def main():
    namen = sys.argv[sys.argv.index("--") + 1:] or list(WAFFEN)
    for name in namen:
        obj = laden(name, WAFFEN[name])
        teile = [obj]
        if name == "Brandeisen":
            brandeisen(obj)
        elif name == "Siegelkreisstab":
            siegelkreisstab(obj)
        elif name == "Turmschild":
            teile += turmschild(obj)
        elif name == "Predigtbuch":
            teile += predigtbuch(obj)
        lo, hi = gemein.grenzen(obj)
        gemein.log(name, "Groesse %.2f x %.2f x %.2f m" % tuple(hi - lo))
        pruefbild(name)
        exportieren(name, teile)


main()
