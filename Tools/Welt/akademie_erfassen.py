"""Orthographische Erfassung eines Tripo-Modells für die Steinbibliothek (Tools/Welt/akademie_steine.py): unbeleuchtete Farbe
(Albedo) und Tiefe (16 bit, näher = heller) je Ansicht, 200 Pixel je echtem Meter.
    blender -b --factory-startup -P Tools/Welt/akademie_erfassen.py -- <fbx> <out_prefix> <echte Höhe m> [Ansichten: -Y,+X,+Y,-X,+Z]"""
import sys, math, bpy
from mathutils import Vector

a = sys.argv[sys.argv.index("--") + 1:]
fbx, out, hreal = a[0], a[1], float(a[2])
views = a[3].split(",") if len(a) > 3 else ["-Y", "+X", "+Y", "-X"]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=fbx)
objs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
mn = Vector((1e9,) * 3); mx = Vector((-1e9,) * 3)
for o in objs:
    for c in o.bound_box:
        w = o.matrix_world @ Vector(c); mn = Vector(map(min, mn, w)); mx = Vector(map(max, mx, w))
ctr = (mn + mx) / 2
ppm = 200.0 * hreal / (mx[2] - mn[2])   # 200 Pixel je echtem Meter
print("BOX", tuple(round(v, 2) for v in mn), tuple(round(v, 2) for v in mx))

# Materialien: Emission = Basisfarbe (Albedo); zweite Fassung: Emission = Tiefe entlang der Blickachse
albedo_mats, depth_mats = {}, {}
axis_node_val = {}
for o in objs:
    for slot in o.material_slots:
        m = slot.material
        if not m or m.name in albedo_mats:
            continue
        nt = m.node_tree
        tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE" and "basecolor" in (n.image.name.lower() if n.image else "")), None)
        if tex is None:
            tex = next((n for n in nt.nodes if n.type == "TEX_IMAGE"), None)
        albedo_mats[m.name] = (m, tex)

sc = bpy.context.scene
sc.render.engine = "BLENDER_EEVEE"
sc.view_settings.view_transform = "Standard"
sc.render.film_transparent = True

w = bpy.data.worlds.new("W"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[1].default_value = 0.0
cam = bpy.data.objects.new("C", bpy.data.cameras.new("C")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = "ORTHO"; cam.data.clip_end = 1000


def set_shader(mode, axis, lo, hi):
    for name, (m, tex) in albedo_mats.items():
        nt = m.node_tree
        for n in [n for n in nt.nodes if n.name.startswith("ERF_")]:
            nt.nodes.remove(n)
        outn = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
        em = nt.nodes.new("ShaderNodeEmission"); em.name = "ERF_em"
        if mode == "albedo":
            if tex:
                nt.links.new(tex.outputs["Color"], em.inputs["Color"])
        else:
            geo = nt.nodes.new("ShaderNodeNewGeometry"); geo.name = "ERF_geo"
            sep = nt.nodes.new("ShaderNodeSeparateXYZ"); sep.name = "ERF_sep"
            nt.links.new(geo.outputs["Position"], sep.inputs[0])
            mr = nt.nodes.new("ShaderNodeMapRange"); mr.name = "ERF_mr"
            comp = {"X": 0, "Y": 1, "Z": 2}[axis[1]]
            nt.links.new(sep.outputs[comp], mr.inputs["Value"])
            # näher an der Kamera = heller
            if axis[0] == "-":
                mr.inputs["From Min"].default_value, mr.inputs["From Max"].default_value = hi, lo
            else:
                mr.inputs["From Min"].default_value, mr.inputs["From Max"].default_value = lo, hi
            nt.links.new(mr.outputs["Result"], em.inputs["Color"])
        nt.links.new(em.outputs["Emission"], outn.inputs["Surface"])


for v in views:
    comp = {"X": 0, "Y": 1, "Z": 2}[v[1]]
    sign = -1 if v[0] == "-" else 1
    d = Vector((0, 0, 0)); d[comp] = sign
    cam.location = ctr + d * 100
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y" if comp != 2 else "X").to_euler()
    # Bildausschnitt: die beiden anderen Achsen
    others = [i for i in range(3) if i != comp]
    wdt, hgt = mx[others[0]] - mn[others[0]], mx[others[1]] - mn[others[1]]
    if comp == 2:
        wdt, hgt = mx[0] - mn[0], mx[1] - mn[1]
    else:
        wdt, hgt = (mx[others[0]] - mn[others[0]]), (mx[2] - mn[2])
    cam.data.ortho_scale = max(wdt, hgt)
    sc.render.resolution_x = int(wdt * ppm); sc.render.resolution_y = int(hgt * ppm)
    for mode in ("albedo", "hoehe"):
        set_shader(mode, v, mn[comp], mx[comp])
        st = sc.render.image_settings
        st.color_mode, st.color_depth = ("RGBA", "8") if mode == "albedo" else ("BW", "16")
        sc.render.filepath = "%s_%s_%s.png" % (out, v.replace("+", "p").replace("-", "m"), mode)
        bpy.ops.render.render(write_still=True)
    print("VIEW", v, sc.render.resolution_x, sc.render.resolution_y, "range", round(mn[comp], 2), round(mx[comp], 2))
