"""Sturmzinnen creatures (2026-12-03), step 1: prepares a Tripo model like the night creatures (budget, facing +X,
size, origin on the ground) and renders measuring views (front, side, top, game camera; orthographic). The joints
of tier_skelett.py are read off these pictures: the printed centre and width map picture pixels to metres.

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_vorbereiten.py -- <Name>

Testtier = the Rankenluchs mesh exported from Unreal, only to try the tools before the Tripo exports are there.
"""
import os
import sys

import bpy

sys.path.append(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Nachtwesen"))
import gemein  # noqa: E402

# name: triangles of the working mesh (the skin of tier_huelle is baked down to its own budget later), turn round Z
# so it looks to +X, height in metres (readability rule: big enough for the iso camera)
WESEN = {
    "Testtier": dict(dreiecke=60000, drehung_z=0.0, hoehe=1.3),
    "Donnerbock": dict(dreiecke=80000, drehung_z=180.0, hoehe=1.9),
    # the cloud floating over its back goes: its wool is living cloud cards in the game (VaelWolkenwolle)
    "Grollhetzer": dict(dreiecke=80000, drehung_z=180.0, hoehe=1.3, entfernen=[((-0.08, -0.35, 1.06), (0.2, 0.35, 1.25))]),
    "Donnerwiesel": dict(dreiecke=80000, drehung_z=180.0, hoehe=1.1),
    "Grabhirsch": dict(dreiecke=80000, drehung_z=180.0, hoehe=2.9),
    "Mnemoth": dict(dreiecke=80000, drehung_z=90.0, hoehe=5.0),
    "Schleiermahr": dict(dreiecke=80000, drehung_z=0.0, hoehe=3.0),
    "Scherbenuhu": dict(dreiecke=80000, drehung_z=90.0, hoehe=1.2),
    # 2026-12-04: the three new ones (Bannkatze six-legged serpent cat, Lawinenschrat 4 m knuckle walker, Sturmhulda)
    "Bannkatze": dict(dreiecke=80000, drehung_z=180.0, hoehe=1.3),
    "Lawinenschrat": dict(dreiecke=80000, drehung_z=90.0, hoehe=3.4),
    "Sturmhulda": dict(dreiecke=80000, drehung_z=180.0, hoehe=1.9),
    # 2026-12-06 night: Aschenmark ideas with finished Tripo models, and the Grottenulm's four stages (Eisenschlund);
    # turn first guessed, corrected after the first measuring pictures
    "Dornmoloch": dict(dreiecke=80000, drehung_z=133.0, laenge=3.5),
    "Malachitstier": dict(dreiecke=80000, drehung_z=153.0, hoehe=1.7),
    "Dreirachen": dict(dreiecke=80000, drehung_z=27.0, hoehe=1.9),
    "Zunderfuchs": dict(dreiecke=80000, drehung_z=160.0, hoehe=0.8),
    "Grottenulm_Baby": dict(dreiecke=60000, drehung_z=43.0, laenge=0.9),
    "Grottenulm_Jugend": dict(dreiecke=80000, drehung_z=16.0, laenge=1.9),
    "Grottenulm_Schatten": dict(dreiecke=80000, drehung_z=36.0, laenge=4.5),
    "Grottenulm_Licht": dict(dreiecke=80000, drehung_z=180.0, laenge=4.5),
    # 2026-12-07: leader of the Rankenluchse (Wurzelforst), v7 with the pitcher-plant collar mane, ~1.4 m at the shoulder
    "Rudelfuehrer": dict(dreiecke=80000, drehung_z=90.0, hoehe=1.7),
    # 2026-12-07: the first Rudelfuehrer 3D (made by mistake) becomes a larger Rankenluchs; built at the basic lynx's
    # model size (1.0 m to the ear tips), the game scales it a little above the basic one
    "Rankenluchs_Gross": dict(dreiecke=80000, drehung_z=90.0, hoehe=1.05),
}


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    opt = dict(WESEN[name])
    entfernen = opt.pop("entfernen", [])
    for a in args[1:]:
        if a.startswith("drehung="):
            opt["drehung_z"] = float(a.split("=")[1])
    obj = gemein.laden(name, **opt)
    # a rigged file (the Testtier comes out of Unreal with its old skeleton): only the mesh stays
    for m in list(obj.modifiers):
        obj.modifiers.remove(m)
    obj.vertex_groups.clear()
    # pieces that are not to be part of the body (boxes in metres after turning and scaling): their points go
    if entfernen:
        import bmesh
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        weg = [v for v in bm.verts if any(all(lo[i] <= v.co[i] <= hi[i] for i in range(3)) for lo, hi in entfernen)]
        bmesh.ops.delete(bm, geom=weg, context="VERTS")
        bm.to_mesh(obj.data)
        bm.free()
        gemein.log(name, "entfernt: %d Punkte" % len(weg))
    lo, hi = gemein.grenzen(obj)
    g = hi - lo
    gemein.speichern(name, "01_vorbereitet.blend")
    weit = max(g) * 1.1
    mitte = (0.0, 0.0, g.z / 2)
    gemein.log(name, "Grenzen x %.3f..%.3f  y %.3f..%.3f  z %.3f..%.3f" % (lo.x, hi.x, lo.y, hi.y, lo.z, hi.z))
    gemein.log(name, "Messbilder: Mitte %s, Breite %.3f m" % (mitte, weit))
    gemein.ansichten(name, "01", mitte, weit, ("vorne", "seite", "oben", "spiel"), 800)


main()
