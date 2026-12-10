"""
Vael – Kreaturenfabrik, Menschen: ein sprechender Mund (Blender)
================================================================

Tripo-Köpfe haben einen geschlossenen, nur gemalten Mund. Dieses Skript schneidet ihn auf und gibt dem Kopf
Formziele (in Unreal: Morph Targets), mit denen er sprechen kann, ohne neue Knochen im Unreal-Skelett:
  Kiefer      Unterkiefer, Unterlippe und Kinn drehen sich um eine Achse vor dem Ohr nach unten
  Mund_O      Mundwinkel zusammen, Lippen vor (o, u, w)
  Mund_Breit  Mundwinkel auseinander (e, i)
Hinter den Lippen liegt eine dunkle Mundhöhle (Zähne vorbereitet, aber aus: ZAEHNE).

Läuft nach vael_mensch_tripo_rig.py (oder vael_mensch_aufbereiten.py) auf 03_blender/<Name>.blend und schreibt
04_export/SK_<Name>_Kopf.fbx neu.

mensch.json braucht "mund": {"x": Mitte in cm, "z": Höhe der Lippenfuge in cm, "halbe_breite": cm}; die Werte liest
man an der Textur ab (die Lippenfuge ist der Übergang von der dunklen Ober- zur helleren Unterlippe).

Aufruf:
  blender -b -P vael_mensch_mund.py -- "C:\\Projekte\\Vael_Quellen\\MagierProbe"
"""
import bpy, bmesh, json, math, os, sys
from mathutils import Vector, Matrix

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import vael_mensch_aufbereiten as va

log = va.log

KIEFER_GRAD = 13.0          # so weit öffnet Kiefer = 1 den Mund
MUNDHOEHLE_TIEFE = 1.8      # cm hinter den Lippen
ZAHN_HOEHE = 0.55
# Zähne brauchen eine helle Stelle in der Textur; Tripo-Köpfe haben keine (die hellste farblose Stelle ist Haut),
# darum bleiben sie aus, bis es eine eigene Zahntextur gibt
ZAEHNE = False


def glatt(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def uv_suchen(obj, dunkel):
    """UV-Stelle der dunkelsten (Haar) oder hellsten, farblosen (Augenweiß) Farbe, die der Kopf benutzt."""
    # Gemessen wird die Mitte einer Fläche, deren Ecken alle so aussehen: ein einzelnes Pixel am Rand einer
    # UV-Insel würde beim Filtern die Nachbarfarbe mitnehmen
    farbe = va.farbe_lesen(obj)
    uvs = obj.data.uv_layers.active.data
    best, wert = None, None
    for p in obj.data.polygons:
        punkte = [uvs[i].uv for i in p.loop_indices]
        mitte = sum(punkte, Vector((0, 0))) / len(punkte)
        if max((u - mitte).length for u in punkte) < .004:
            continue    # zu kleine Flächen (Pupille, Lidfalte): die Farbe drumherum blutet beim Filtern hinein
        werte = []
        gitter = [mitte + Vector((i, j)) * .0015 for i in (-2, -1, 0, 1, 2) for j in (-2, -1, 0, 1, 2)]
        for q in punkte + gitter:
            r, g, b = farbe(q)
            werte.append(-(r + g + b) if dunkel else (r + g + b) - 3 * (max(r, g, b) - min(r, g, b)))
        w = min(werte)
        if wert is None or w > wert:
            best, wert = mitte.copy(), w
    return best


def main(ordner):
    with open(os.path.join(ordner, "mensch.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name = sb["name"]
    m = sb["mund"]
    cx, lz, hw = m["x"], m["z"], m["halbe_breite"]

    bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    kopf = bpy.data.objects[f"SK_{name}_Kopf"]
    if kopf.data.shape_keys:
        raise RuntimeError("Der Kopf hat schon Formziele – zuerst das Rig-Skript neu laufen lassen.")
    dunkel_uv = uv_suchen(kopf, True)
    hell_uv = uv_suchen(kopf, False) if ZAEHNE else None

    va.aktiv(kopf)
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(kopf.data)
    uv = bm.loops.layers.uv.active
    dl = bm.verts.layers.deform.active
    vorn = min(v.co.y for v in bm.verts)

    # 1) Um den Mund feiner unterteilen, damit der Schnitt der Lippenfuge folgen kann
    def im_mund(p, rand):
        return abs(p.x - cx) < hw + rand and abs(p.z - lz) < 2.0 + rand and p.y < vorn + 6.0
    kanten = {e for f in bm.faces if im_mund(f.calc_center_median(), 1.5) for e in f.edges}
    bmesh.ops.subdivide_edges(bm, edges=list(kanten), cuts=2, use_grid_fill=True)

    # 2) Waagrecht auf Höhe der Lippenfuge schneiden, nur vorn im Mundbereich
    flaechen = [f for f in bm.faces if im_mund(f.calc_center_median(), 1.0)]
    geom = flaechen + list({e for f in flaechen for e in f.edges}) + list({v for f in flaechen for v in f.verts})
    schnitt = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, 0, lz), plane_no=(0, 0, 1), dist=1e-4)
    fuge = [e for e in schnitt["geom_cut"] if isinstance(e, bmesh.types.BMEdge)
            and all(abs(v.co.z - lz) < 1e-3 and abs(v.co.x - cx) < hw for v in e.verts)]
    # Die Mundwinkel bleiben geschlossen: ein Endpunkt mit nur einer getrennten Kante bleibt ein Punkt
    bmesh.ops.split_edges(bm, edges=fuge)
    bm.verts.ensure_lookup_table()

    # Ober- und Unterlippenrand: die Punkte der Fuge gehören zu den Flächen über oder unter ihr
    rand = [v for v in bm.verts if abs(v.co.z - lz) < 1e-3 and abs(v.co.x - cx) < hw and v.is_boundary]
    oben = sorted([v for v in rand if sum(f.calc_center_median().z for f in v.link_faces) / max(1, len(v.link_faces)) > lz],
                  key=lambda v: v.co.x)
    unten = sorted([v for v in rand if v not in oben], key=lambda v: v.co.x)
    links = min((v for e in fuge for v in e.verts), key=lambda v: v.co.x)
    rechts = max((v for e in fuge for v in e.verts), key=lambda v: v.co.x)
    oben = [v for v in oben if v not in (links, rechts)]
    unten = [v for v in unten if v not in (links, rechts)]
    log(f"Mund aufgeschnitten: {len(oben)} Punkte Oberlippe, {len(unten)} Unterlippe")

    # 3) Mundhöhle: hinter jedem Randpunkt ein Punkt in der Tiefe, Wände zwischen beiden, hinten zu
    def neu(p, quelle):
        v = bm.verts.new(p)
        v[dl].clear()
        for k, w in quelle[dl].items():
            v[dl][k] = w
        return v

    def tiefer(v):
        p = v.co.copy()
        p.y += MUNDHOEHLE_TIEFE
        p.z = lz + (p.z - lz) * .6 + (0.5 if v in oben else -0.5) * .3
        p.x = cx + (p.x - cx) * .85
        return neu(p, v)

    innen_oben = [tiefer(v) for v in oben]
    innen_unten = [tiefer(v) for v in unten]
    neue_flaechen = []
    for rand_kette, innen in ((oben, innen_oben), (unten, innen_unten)):
        kette = [links] + rand_kette + [rechts]
        ik = [None] + innen + [None]
        for i in range(len(kette) - 1):
            vs = [kette[i], kette[i + 1]] + [v for v in (ik[i + 1], ik[i]) if v is not None]
            neue_flaechen.append(bm.faces.new(vs if rand_kette is unten else list(reversed(vs))))
    hinten = innen_oben + list(reversed(innen_unten))
    neue_flaechen.append(bm.faces.new(hinten))

    # Obere Zahnreihe knapp hinter der Oberlippe
    zahn = []
    for v in [] if not ZAEHNE else oben[1:-1] if len(oben) > 4 else oben:
        a = neu(v.co + Vector((0, .45, .05)), v)
        b = neu(v.co + Vector((0, .55, -ZAHN_HOEHE)), v)
        zahn.append((a, b))
    zahn_flaechen = [bm.faces.new((zahn[i][0], zahn[i + 1][0], zahn[i + 1][1], zahn[i][1])) for i in range(len(zahn) - 1)]

    # Jede Fläche bekommt ein winziges Stück Textur um die gewählte Stelle: ganz ohne Ausdehnung hätte sie keine
    # Tangenten, und die Normal-Karte färbt sie falsch
    for flaechen, ort in ((neue_flaechen, dunkel_uv), (zahn_flaechen, hell_uv)):
        for f in flaechen:
            for i, l in enumerate(f.loops):
                a = 2 * math.pi * i / len(f.loops)
                l[uv].uv = ort + Vector((math.cos(a), math.sin(a))) * .002
    bm.normal_update()
    # Die Wände der Mundhöhle schauen in die Höhle, Rückwand und Zähne nach vorn
    for f in neue_flaechen + zahn_flaechen:
        soll = Vector((0, -1, 0))
        if f is not neue_flaechen[-1] and f not in zahn_flaechen:
            soll = Vector((0, 0, -1)) if any(v in oben or v in innen_oben for v in f.verts) else Vector((0, 0, 1))
        if f.normal.dot(soll) < 0:
            f.normal_flip()
    bm.normal_update()
    bm.verts.index_update()
    oben_ids = {v.index for v in oben + innen_oben} | {v.index for p in zahn for v in p}
    naht = [v.co.copy() for v in bm.verts if v.is_boundary and (v.co - Vector((cx, v.co.y, lz))).length > hw + 2.0]   # Schnitt zum Körper (nicht Fuge, nicht Zähne)
    bmesh.update_edit_mesh(kopf.data)
    bpy.ops.object.mode_set(mode="OBJECT")

    # 4) Formziele
    from mathutils import kdtree
    baum = kdtree.KDTree(len(naht))
    for i, p in enumerate(naht):
        baum.insert(p, i)
    baum.balance()
    drehpunkt = Vector((cx, vorn + 11.0, lz + 3.5))
    kopf.shape_key_add(name="Basis")
    kiefer = kopf.shape_key_add(name="Kiefer", from_mix=False)
    mund_o = kopf.shape_key_add(name="Mund_O", from_mix=False)
    breit = kopf.shape_key_add(name="Mund_Breit", from_mix=False)
    dreh = Matrix.Rotation(math.radians(KIEFER_GRAD), 3, "X")
    for v in kopf.data.vertices:
        p = v.co
        # Kiefer: alles unter der Fuge, vorn stärker als hinten, nicht am Schnitt zum Körper
        if v.index in oben_ids:
            w = 0.0
        elif abs(p.x - cx) <= hw:
            # Die Oberlippe samt Innenseite bleibt ganz stehen; zu den Winkeln hin öffnet sich der Mund weniger (rund statt eckig)
            w = .3 + .7 * glatt(hw, .3 * hw, abs(p.x - cx)) if p.z < lz + 1e-3 else 0.0
        else:
            w = glatt(lz + 1.0, lz - 1.5, p.z)
        w *= glatt(drehpunkt.y + 2.0, drehpunkt.y - 3.0, p.y)
        w *= glatt(1.0, 4.0, baum.find(p)[2])
        if w > 0:
            # Drehung nach unten-hinten: das Kinn geht runter, nicht nach vorn
            kiefer.data[v.index].co = drehpunkt + (dreh @ (p - drehpunkt) - (p - drehpunkt)) * w + (p - drehpunkt)
        e = math.hypot((p.x - cx) / (hw + 1.2), (p.z - lz) / 2.2)
        f = (1 - e * e) ** 2 if e < 1 and p.y < vorn + 5.0 else 0.0
        if f > 0:
            mund_o.data[v.index].co = Vector((cx + (p.x - cx) * (1 - .32 * f), p.y - .35 * f, p.z))
            breit.data[v.index].co = Vector((cx + (p.x - cx) * (1 + .14 * f), p.y + .15 * f, p.z))
    log(f"Formziele: {[k.name for k in kopf.data.shape_keys.key_blocks]}, {len(kopf.data.vertices)} Punkte")

    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
    va.exportiere(arm, kopf, os.path.join(ordner, "04_export", f"SK_{name}_Kopf.fbx"))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1])
