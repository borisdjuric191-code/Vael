"""Mesh fixes of the Orden figures before rigging (on arbeit/01_vorbereitet.blend), Boris 2026-11-29/30:
  O_Narbenschwester  the bone crest hung free over the hood like a braid: the hanging part behind the neck is cut
                     away, the crest stays on the skull and the neck

    blender -b --factory-startup -P Tools/Nachtwesen/orden_korrektur.py -- O_Narbenschwester
Then kobold_skelett, kobold_clips, kobold_lebend_clips, orden_clips, 04_export again.
"""
import os
import sys

import bmesh
import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import gemein  # noqa: E402


def helligkeit(obj):
    """Brightness of the base colour at every vertex (through its first UV): the bone crest is light, the hood dark"""
    img = None
    for mat in obj.data.materials:
        for n in mat.node_tree.nodes if mat and mat.use_nodes else []:
            if n.type == "TEX_IMAGE" and n.image is not None:
                img = n.image
                break
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, img.channels)
    hell = np.zeros(len(obj.data.vertices))
    uv = obj.data.uv_layers.active.data
    for loop in obj.data.loops:
        u, v = uv[loop.index].uv
        hell[loop.vertex_index] = px[min(h - 1, int(v * h)), min(w - 1, int(u * w)), :3].mean()
    return hell


def narbenschwester(obj):
    P = gemein.punkte(obj)
    hell = helligkeit(obj)
    # The braid: light points behind the neck and the shoulders, below where the skull begins
    zopf = (P[:, 0] < -0.06) & (P[:, 2] > 1.1) & (P[:, 2] < 1.66) & (hell > 0.3)
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.verts.ensure_lookup_table()
    weg = [f for f in bm.faces if sum(zopf[v.index] for v in f.verts) >= 2]
    bmesh.ops.delete(bm, geom=weg, context="FACES")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    gemein.log(obj.name, "Zopf entfernt: %d Flaechen (%d Punkte)" % (len(weg), int(zopf.sum())))


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, _ = gemein.oeffnen(name, "01_vorbereitet.blend")
    if name == "O_Narbenschwester":
        narbenschwester(obj)
    gemein.speichern(name, "01_vorbereitet.blend")
    lo, hi = gemein.grenzen(obj)
    gemein.ansichten(name, "01k", (0.0, 0.0, (hi.z - lo.z) / 2), max(hi - lo) * 1.1, ("seite", "hinten", "spiel"), 500)


main()
