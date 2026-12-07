"""Prepares the Hain fairies (Feenwesen) for their movement without a skeleton, like the Ragwurzfee.

Run it after the 'requisite' step of vael_kreatur_aufbereiten.py. It reads <Ordner>/04_export/SM_<Name>.fbx (origin
bottom centre, metres, the fairy looks along -Y, wings behind her back) and exports it again with a second UV map "Takt":
    U = wing (0 at the root, 1 a few cm out), V = leg (0 at the hip, 1 towards the foot)
and writes <Ordner>/03_analyse/takt.json with the hinge values for the material instance (cm, Unreal space: Y mirrored):
    fluegel_wurzel = [|x|, y] of the upright wing hinge, fluegel_teilung = height between upper and lower wings,
    huefte = [y, z] of the leg axis.

Unlike the Ragwurzfee, whose numbers were read off by hand, the wings are found on their own: the outer wing tips lie
far beside the body, a flat band y = a + k|x| is fitted through them, and every vertex close to that band and outside the
shoulder blades is wing. Values in <Ordner>/requisite.json "takt" override the fit (same names as below, in metres).

    blender -b --factory-startup -P vael_feen_takt.py -- <Ordner>
"""
import json
import os
import sys

import bpy
import numpy as np


def laden(ordner):
    with open(os.path.join(ordner, "requisite.json"), encoding="utf-8") as f:
        sb = json.load(f)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(ordner, "04_export", "SM_{}.fbx".format(sb["name"])))
    obj = next(o for o in bpy.data.objects if o.type == "MESH")
    return sb, obj, np.array([obj.matrix_world @ v.co for v in obj.data.vertices])


def speichern(ordner, name, obj, u, v):
    mesh = obj.data
    takt = mesh.uv_layers.get("Takt") or mesh.uv_layers.new(name="Takt")
    for schleife in mesh.loops:
        takt.data[schleife.index].uv = (u[schleife.vertex_index], v[schleife.vertex_index])
    mesh.uv_layers.active_index = 0
    for ebene in mesh.uv_layers:
        ebene.active_render = ebene.name != "Takt"
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=os.path.join(ordner, "04_export", "SM_{}.fbx".format(name)), use_selection=True, object_types={"MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        bake_anim=False, path_mode="COPY", embed_textures=True, mesh_smooth_type="FACE",
    )


def main(ordner):
    sb, obj, p = laden(ordner)
    name = sb["name"]
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    h = float(z.max())
    aussen = np.abs(x)
    breite = float(aussen.max())
    w = dict(sb.get("takt", {}))

    # Wing tips: the outer quarter of the span (only wings reach that far)
    spitzen = aussen > w.get("spitzen_ab", 0.72) * breite
    k, a = np.polyfit(aussen[spitzen], y[spitzen], 1)
    k = w.get("neigung", float(k))
    a = w.get("ebene_y", float(a))
    dicke = w.get("dicke", 0.035 * h)
    # the wings curl towards their tips: the band grows outwards
    woelbung = np.clip(aussen / breite, 0.0, 1.0) * w.get("woelbung", 0.05 * h)
    # Height of the wings: everything on the band from 40 % of the span outwards (arms and a lantern hang in front)
    zs = z[(np.abs(y - (a + k * aussen)) < dicke + woelbung) & (aussen > 0.4 * breite)]
    z_unten = w.get("z_unten", float(np.percentile(zs, 0.5)) - 0.02 * h)
    z_oben = w.get("z_oben", float(np.percentile(zs, 99.5)) + 0.03 * h)

    # Shoulder blades: half the width of the chest at the height of the wing roots
    brust = (z > z_unten) & (z < z_oben) & (y < a - dicke)
    innen = w.get("innen", float(np.percentile(aussen[brust], 60)) * 0.45 if brust.any() else 0.08 * breite)
    weich = w.get("weich", 0.06 * h)

    auf_band = np.abs(y - (a + k * aussen)) < dicke + woelbung
    fluegel = auf_band & (aussen > innen) & (z > z_unten) & (z < z_oben)
    # hair and head close to the middle stay out
    kopf = w.get("kopf_z")
    if kopf is not None:
        fluegel &= ~((z > kopf) & (aussen < w.get("kopf_breite", 0.1 * h)))
    u = np.where(fluegel, np.clip((aussen - innen) / weich, 0.0, 1.0), 0.0)

    # Legs: from the hip down, only inside the width the legs take in the lower thigh band
    huefte_z = w.get("huefte_z", 0.46 * h)
    band = (z > 0.08 * h) & (z < 0.30 * h)
    bein_breite = w.get("bein_breite", float(np.percentile(aussen[band], 97)) if band.any() else 0.1 * h)
    bein = (aussen < bein_breite) & (z < huefte_z) & ~fluegel
    v = np.where(bein, np.clip((huefte_z - z) / (0.35 * huefte_z), 0.0, 1.0), 0.0)
    huefte_y = float(np.median(y[(z > huefte_z - 0.03 * h) & (z < huefte_z + 0.03 * h) & (aussen < bein_breite)]))

    # Upper and lower wings: split at the narrowest height of the wing band, between the two lobes
    zw = z[fluegel & (aussen > 0.5 * breite)]
    teilung = w.get("teilung")
    if teilung is None:
        stufen = np.linspace(z_unten + 0.2 * (z_oben - z_unten), z_oben - 0.2 * (z_oben - z_unten), 24)
        dichte = [np.sum(np.abs(zw - s) < 0.02 * h) for s in stufen]
        teilung = float(stufen[int(np.argmin(dichte))])

    speichern(ordner, name, obj, u, v)
    os.makedirs(os.path.join(ordner, "03_analyse"), exist_ok=True)
    werte = {
        "hoehe_cm": round(h * 100, 1),
        "spannweite_cm": round(breite * 200, 1),
        "fluegel_wurzel": [round(innen * 100, 2), round(-(a + k * innen) * 100, 2)],
        "fluegel_teilung": round(teilung * 100, 2),
        "huefte": [round(-huefte_y * 100, 2), round(huefte_z * 100, 2)],
        "band": {"ebene_y": round(a, 4), "neigung": round(float(k), 3), "dicke": round(dicke, 4), "z": [round(z_unten, 3), round(z_oben, 3)]},
        "punkte": {"fluegel": int(fluegel.sum()), "bein": int(bein.sum()), "alle": len(p)},
    }
    with open(os.path.join(ordner, "03_analyse", "takt.json"), "w", encoding="utf-8") as f:
        json.dump(werte, f, indent=1)
    print("[feen_takt] {}: {}".format(name, json.dumps(werte)))


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:][0])
