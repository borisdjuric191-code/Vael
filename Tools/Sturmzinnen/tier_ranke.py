"""Rudelfuehrer (Boris 2026-12-07): its vines must come out of the mane, in the dark green of the mane's own vines and
leaves, built as richly as the Floromant's vines and plant dragon (twisted strands, thorns, curling tendrils), not as
bright green tubes. Builds export/SM_<Name>_Ranke.fbx:

  - three strands wound round each other along +Z (100 cm, pivot at the base), tapering to the tip
  - thorns, curling tendrils and small leaves along it
  - every face takes its texture coordinates from a small patch inside a dark green triangle of the mane on the game
    skin (baked basecolor export/haut/T_<Name>_basecolor.png), so the vine wears the mane's own colours and grain and
    uses the creature's own material (MI_<Name>)
  - vertex colour "Bewegung" (0, 0, 0, 1): no sloshing, no quiver, no pitcher pulse in M_Sturm_Kreatur

The game lays it along USplineMeshComponents (AVaelRudelfuehrer::DrawVines).

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_ranke.py -- <Name>
"""
import math
import os
import random
import sys

import bpy
import bmesh
import numpy as np
from mathutils import Vector

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
import gemein  # noqa: E402

# where the mane is on the skin (metres), as in tier_kannen
MAEHNE = {"Rudelfuehrer": dict(x=(0.25, 1.25), z=(0.55, 1.9))}

LAENGE = 1.0
STRAENGE = 3
STRANG_RADIUS = 0.026
BUENDEL_RADIUS = 0.028
WINDUNGEN = 2.0
RINGE = 40
SEITEN = 8
DORNEN = 22
RANKEN = 4
BLAETTER = 18


def gruene_dreiecke(name):
    """UV triangles of the mane on the game skin whose baked colour is a dark leaf or vine green"""
    obj, _ = gemein.oeffnen(name, "03_animationen.blend")
    pfad = gemein.ordner(name, "export", "haut", "T_%s_basecolor.png" % name)
    bild = bpy.data.images.load(pfad)
    w, h = bild.size
    px = np.array(bild.pixels[:], dtype=np.float32).reshape(h, w, 4)
    regel = MAEHNE[name]
    me = obj.data
    me.calc_loop_triangles()
    uv = me.uv_layers.active.data
    M = obj.matrix_world
    kandidaten = []
    for tri in me.loop_triangles:
        mitte = sum((M @ me.vertices[i].co for i in tri.vertices), Vector()) / 3
        if not (regel["x"][0] <= mitte.x <= regel["x"][1] and regel["z"][0] <= mitte.z <= regel["z"][1]):
            continue
        uvs = [uv[l].uv.copy() for l in tri.loops]
        c = sum(uvs, Vector((0, 0))) / 3
        farbe = px[int((c.y % 1) * (h - 1)), int((c.x % 1) * (w - 1)), :3]
        r, g, b = farbe
        if g > r * 1.08 and g > b * 1.25:
            kandidaten.append((float(r + g + b), uvs, farbe))
    # the darker half of the greens: vines and leaves in shade, not the sunlit moss
    kandidaten.sort(key=lambda k: k[0])
    dunkel = kandidaten[: max(len(kandidaten) // 2, 1)]
    mittel = np.mean([k[2] for k in dunkel], axis=0)
    gemein.log(name, "Maehnengruen: %d gruene Dreiecke, %d dunkle genommen, Mittel %s" % (
        len(kandidaten), len(dunkel), np.round(mittel, 3)))
    return [k[1] for k in dunkel]


class Flecken:
    """Hands out small texture patches inside the green triangles: corners of a quad by barycentric weights"""
    ECKEN = [(0.62, 0.19, 0.19), (0.19, 0.62, 0.19), (0.19, 0.19, 0.62), (0.4, 0.4, 0.2)]

    def __init__(self, dreiecke):
        self.dreiecke = dreiecke

    def nimm(self):
        return random.choice(self.dreiecke)

    @staticmethod
    def punkt(dreieck, k):
        a, b, c = Flecken.ECKEN[k % 4]
        return dreieck[0] * a + dreieck[1] * b + dreieck[2] * c


def flaeche(bm, verts, uv, dreieck):
    try:
        f = bm.faces.new(verts)
    except ValueError:
        return None
    for k, loop in enumerate(f.loops):
        loop[uv].uv = Flecken.punkt(dreieck, k)
    return f


def roehre(bm, uv, flecken, pfad, radien, band=4):
    ringe = []
    for i, p in enumerate(pfad):
        vor = (pfad[min(i + 1, len(pfad) - 1)] - pfad[max(i - 1, 0)]).normalized()
        seite = vor.cross(Vector((0.3, 0.7, 0.1))).normalized()
        oben = vor.cross(seite).normalized()
        ringe.append([bm.verts.new(p + (seite * math.cos(s / SEITEN * 2 * math.pi) + oben * math.sin(s / SEITEN * 2 * math.pi))
                                   * radien[i]) for s in range(SEITEN)])
    # one texture patch per band of rings and side, so the grain holds together over a few rings
    flecken_band = {}
    for i in range(len(ringe) - 1):
        for s in range(SEITEN):
            schluessel = (i // band, s // 2)
            if schluessel not in flecken_band:
                flecken_band[schluessel] = flecken.nimm()
            flaeche(bm, (ringe[i][s], ringe[i][(s + 1) % SEITEN], ringe[i + 1][(s + 1) % SEITEN], ringe[i + 1][s]), uv,
                    flecken_band[schluessel])
    spitze = bm.verts.new(pfad[-1] + (pfad[-1] - pfad[-2]).normalized() * radien[-1])
    d = flecken.nimm()
    for s in range(SEITEN):
        flaeche(bm, (ringe[-1][s], ringe[-1][(s + 1) % SEITEN], spitze), uv, d)


def blatt(bm, uv, flecken, basis, richtung, laenge, breite):
    """A small pointed leaf with a slight fold, both sides closed (two layers facing apart)"""
    richtung = richtung.normalized()
    quer = richtung.cross(Vector((0, 0, 1)))
    if quer.length < 0.1:
        quer = richtung.cross(Vector((1, 0, 0)))
    quer.normalize()
    oben = quer.cross(richtung).normalized()
    punkte = [basis,
              basis + richtung * laenge * 0.35 + quer * breite + oben * breite * 0.3,
              basis + richtung * laenge,
              basis + richtung * laenge * 0.35 - quer * breite + oben * breite * 0.3]
    d = flecken.nimm()
    for dicke in (0.0015, -0.0015):
        vs = [bm.verts.new(p + oben * dicke) for p in punkte]
        flaeche(bm, vs if dicke > 0 else list(reversed(vs)), uv, d)


def bauen(name, dreiecke):
    random.seed(11)
    flecken = Flecken(dreiecke)
    mesh = bpy.data.meshes.new("SM_%s_Ranke" % name)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")

    for strang in range(STRAENGE):
        phase = strang / STRAENGE * 2 * math.pi
        pfad, radien = [], []
        for i in range(RINGE + 1):
            t = i / RINGE
            winkel = phase + t * WINDUNGEN * 2 * math.pi
            r = BUENDEL_RADIUS * (1 - 0.45 * t) + 0.005 * math.sin(t * 19 + strang * 2)
            pfad.append(Vector((math.cos(winkel) * r, math.sin(winkel) * r, t * LAENGE)))
            # knotty: a little thicker here and there
            knoten = 1 + 0.18 * max(0.0, math.sin(t * 31 + strang * 1.7)) ** 6
            radien.append(STRANG_RADIUS * (1 - 0.6 * t) * (0.8 + 0.2 * strang / STRAENGE) * knoten)
        roehre(bm, uv, flecken, pfad, radien)

    for _ in range(DORNEN):
        t = random.uniform(0.04, 0.92)
        w = random.uniform(0, 2 * math.pi)
        raus = Vector((math.cos(w), math.sin(w), random.uniform(0.3, 0.9))).normalized()
        basis = Vector((0, 0, t * LAENGE)) + Vector((math.cos(w), math.sin(w), 0)) * (BUENDEL_RADIUS + STRANG_RADIUS * 0.8) * (1 - 0.5 * t)
        l = random.uniform(0.025, 0.06) * (1 - 0.4 * t)
        roehre(bm, uv, flecken, [basis, basis + raus * l * 0.5, basis + raus * l], [0.007, 0.0035, 0.0008], band=8)

    for _ in range(RANKEN):
        t = random.uniform(0.15, 0.85)
        w = random.uniform(0, 2 * math.pi)
        pfad, radien = [], []
        for i in range(14):
            k = i / 13
            kringel = w + k * 4.5
            r = 0.03 + 0.06 * k
            pfad.append(Vector((math.cos(kringel) * r, math.sin(kringel) * r, t * LAENGE + k * 0.1)))
            radien.append(0.0065 * (1 - 0.8 * k))
        roehre(bm, uv, flecken, pfad, radien, band=14)

    for _ in range(BLAETTER):
        t = random.uniform(0.05, 0.9)
        w = random.uniform(0, 2 * math.pi)
        basis = Vector((math.cos(w), math.sin(w), 0)) * (BUENDEL_RADIUS + STRANG_RADIUS * 0.6) + Vector((0, 0, t * LAENGE))
        richtung = Vector((math.cos(w), math.sin(w), random.uniform(0.4, 1.2)))
        blatt(bm, uv, flecken, basis, richtung, random.uniform(0.07, 0.12), random.uniform(0.025, 0.04))

    for f in bm.faces:
        f.smooth = True
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    farbe = mesh.color_attributes.new("Bewegung", "FLOAT_COLOR", "POINT")
    werte = np.zeros((len(mesh.vertices), 4), np.float32)
    werte[:, 3] = 1.0
    farbe.data.foreach_set("color", werte.ravel())
    mesh.color_attributes.active_color = farbe
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    gemein.log(name, "%s: %d Flaechen" % (obj.name, len(mesh.polygons)))
    return obj


def vorschau(name, obj):
    """The vine with the baked mane texture, for a look before the game"""
    mat = bpy.data.materials.new("Ranke_Bild")
    mat.use_nodes = True
    tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(gemein.ordner(name, "export", "haut", "T_%s_basecolor.png" % name), check_existing=True)
    mat.node_tree.links.new(tex.outputs["Color"], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    obj.data.materials.append(mat)
    szene = bpy.context.scene
    kamera = bpy.data.objects.new("Kamera", bpy.data.cameras.new("Kamera"))
    szene.collection.objects.link(kamera)
    kamera.location = (0, -0.75, 0.5)
    kamera.rotation_euler = (math.radians(90), 0, 0)
    kamera.data.type = "ORTHO"
    kamera.data.ortho_scale = 1.1
    szene.camera = kamera
    szene.render.engine = "BLENDER_WORKBENCH"
    szene.display.shading.color_type = "TEXTURE"
    szene.display.shading.light = "STUDIO"
    szene.render.resolution_x, szene.render.resolution_y = 500, 1000
    szene.render.filepath = gemein.ordner(name, "export", "SM_%s_Ranke.png" % name)
    bpy.ops.render.render(write_still=True)
    obj.data.materials.clear()


def exportieren(name, obj):
    for o in list(bpy.context.scene.objects):
        o.select_set(o == obj)
    bpy.context.view_layer.objects.active = obj
    pfad = gemein.ordner(name, "export", "SM_%s_Ranke.fbx" % name)
    bpy.ops.export_scene.fbx(filepath=pfad, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE", colors_type="LINEAR",
                             add_leaf_bones=False, bake_anim=False)
    gemein.log(name, "exportiert:", pfad)


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    dreiecke = gruene_dreiecke(name)
    # an empty scene for the vine alone
    bpy.ops.wm.read_factory_settings(use_empty=True)
    obj = bauen(name, dreiecke)
    vorschau(name, obj)
    exportieren(name, obj)


if __name__ == "__main__":
    main()
