"""
Pflanzenarm, shadow forms: cuts the real parts of the new shadow models (Vael_Quellen/<Name>/04_export) for the Floromant's plant
arms (Boris 2026-12-13: the arm carries the own model of the shadow form, not a recoloured light form).

The models are one welded piece each, but fine enough (60k faces) to cut the parts out of them instead of building them anew, so
every blossom, leaf and thorn is the one of the model and keeps its picture. Nothing of the sources is written.

Kinds of parts:
- kopf: a blossom, leaf, capsule or cup. Everything on the far side of a foot point along a direction, inside a radius; only the
  largest connected piece stays. The direction becomes +Z, "innen" (the side that faces the middle of the hand) becomes -X.
  10 cm high or across, pivot at the foot. Ramp 0.97 (the material treats it as the tip).
- halm: a stem. The way between two points is found along the surface, its middle line is laid straight onto +Z, one metre long,
  with the thorns and leaves that sit on it. Ramp 0 at the base to 1 at the tip.
- belaubt: a halm already made with copies of a kopf along it.
- ranke: several copies of a straightened stem twisted round each other like a rope, for the overgrown arm. Ramp like a stem.

Run:
  blender -b -P schattenteile.py -- <Vael_Quellen> <output folder> <plant, like Blutrose> [more plants]
Writes <output>/<plant>/SM_<plant>_<part>.fbx and a preview <output>/<plant>_teile.png.
"""
import bpy, bmesh, sys, os, math, heapq, json
from mathutils import Vector, Matrix
from mathutils.kdtree import KDTree

args = sys.argv[sys.argv.index("--") + 1:]
SOURCES, OUT = args[0], os.path.abspath(args[1])
HEAD_M = 0.10

# Where the parts sit, in metres of the model (x to the right seen from the front, y away from the viewer, z up)
PARTS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "schattenteile.json"), encoding="utf-8"))


def log(text):
    print("TEILE " + text, flush=True)


def load_model(plant, source):
    folder = os.path.join(SOURCES, source)
    fbx = [f for f in os.listdir(folder) if f.endswith(".fbx")][0]
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(folder, fbx))
    model = [o for o in bpy.data.objects if o not in before and o.type == "MESH"][0]
    bpy.ops.object.select_all(action="DESELECT")
    model.select_set(True)
    bpy.context.view_layer.objects.active = model
    if model.parent is not None:
        bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    material = bpy.data.materials.new("MI_" + plant)
    material.use_nodes = True
    picture = material.node_tree.nodes.new("ShaderNodeTexImage")
    colour = os.path.join(folder, fbx[3:-4].join(("T_", "_basecolor.png")))
    if not os.path.exists(colour):
        # the older light forms have their pictures beside the FBX, as Tripo named them
        beside = os.path.join(folder, fbx[:-4] + ".fbm")
        colour = os.path.join(beside, next(f for f in os.listdir(beside) if "basecolor" in f.lower()))
    picture.image = bpy.data.images.load(colour)
    material.node_tree.links.new(picture.outputs[0], material.node_tree.nodes["Principled BSDF"].inputs[0])
    material.node_tree.nodes.active = picture
    model.data.materials.clear()
    model.data.materials.append(material)
    for polygon in model.data.polygons:
        polygon.material_index = 0
    return model


def welded(model):
    """A bmesh of the model whose seams are welded, so connected means connected; the picture sits in the loops and stays"""
    bm = bmesh.new()
    bm.from_mesh(model.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.verts.ensure_lookup_table()
    bm.verts.index_update()
    return bm


def keep_largest(bm, near=None, pieces=1):
    """Deletes all but the largest connected piece (or the one nearest to a point)"""
    left = set(bm.verts)
    islands = []
    while left:
        start = left.pop()
        island, stack = [start], [start]
        while stack:
            for edge in stack.pop().link_edges:
                for other in edge.verts:
                    if other in left:
                        left.discard(other)
                        island.append(other)
                        stack.append(other)
        islands.append(island)
    if not islands:
        raise RuntimeError("nothing left of the part")
    if near is not None:
        big = [i for i in islands if len(i) > 40] or islands
        big.sort(key=lambda island: min((v.co - near).length for v in island))
        islands = big + [i for i in islands if i not in big]
    else:
        islands.sort(key=len, reverse=True)
    bmesh.ops.delete(bm, geom=[v for island in islands[pieces:] for v in island], context="VERTS")


def finish(bm, plant, part, material, triangles, ramp):
    mesh = bpy.data.meshes.new(f"SM_{plant}_{part}")
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material)
    for polygon in mesh.polygons:
        polygon.use_smooth = True
        polygon.material_index = 0
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    count = sum(len(p.vertices) - 2 for p in mesh.polygons)
    if count > triangles:
        mod = obj.modifiers.new("Reduce", "DECIMATE")
        mod.ratio = triangles / count
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=mod.name)
        mesh = obj.data
    while len(mesh.uv_layers) > 1:
        mesh.uv_layers.remove(mesh.uv_layers[-1])
    while mesh.color_attributes:
        mesh.color_attributes.remove(mesh.color_attributes[0])
    height = max(v.co.z for v in mesh.vertices) or 1.0
    colours = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    ramp_uv = mesh.uv_layers.new(name="Verlauf")
    for loop in mesh.loops:
        t = ramp if ramp is not None else max(0.0, min(1.0, mesh.vertices[loop.vertex_index].co.z / height))
        colours.data[loop.index].color = (t, t, t, 1.0)
        ramp_uv.data[loop.index].uv = (t, t)
    size = [round(max(v.co[i] for v in mesh.vertices) - min(v.co[i] for v in mesh.vertices), 3) for i in range(3)]
    log(f"{obj.name}: {sum(len(p.vertices) - 2 for p in mesh.polygons)} triangles of {count}, size {size}")
    return obj


def frame(up, inside):
    """Rotation that turns up onto +Z and inside (as far as it stands across up) onto -X"""
    z = Vector(up).normalized()
    x = -Vector(inside)
    x = (x - z * x.dot(z))
    x = x.normalized() if x.length > 1e-4 else z.orthogonal().normalized()
    y = z.cross(x)
    return Matrix((x, y, z))


def cut_head(model, plant, part, spec, material):
    foot, up = Vector(spec["fuss"]), Vector(spec["oben"]).normalized()
    bm = welded(model)
    middle = Vector(spec.get("mitte", foot))
    doomed = [v for v in bm.verts if (v.co - foot).dot(up) < spec.get("ab", 0.0) or (v.co - middle).length > spec["radius"]]
    # Further planes: [point, direction], only what lies on the side of the direction stays
    for point, direction in spec.get("ebenen", []):
        p, d = Vector(point), Vector(direction)
        doomed += [v for v in bm.verts if (v.co - p).dot(d) < 0.0]
    bmesh.ops.delete(bm, geom=list(set(doomed)), context="VERTS")
    keep_largest(bm, Vector(spec["nahe"]) if "nahe" in spec else None)
    turn = frame(up, spec.get("innen", (0.0, -1.0, 0.0)))
    for v in bm.verts:
        v.co = turn @ (v.co - foot)
    low = min(v.co.z for v in bm.verts)
    ring = [v.co for v in bm.verts if v.co.z < low + 0.12 * (max(w.co.z for w in bm.verts) - low)]
    mid = Vector((sum(p.x for p in ring) / len(ring), sum(p.y for p in ring) / len(ring), low))
    if spec.get("mittig"):
        xs, ys = [v.co.x for v in bm.verts], [v.co.y for v in bm.verts]
        mid = Vector(((min(xs) + max(xs)) * 0.5, (min(ys) + max(ys)) * 0.5, low))
    size = max(v.co.z for v in bm.verts) - low
    if spec.get("mass") == "breite":
        size = max(max(v.co[i] for v in bm.verts) - min(v.co[i] for v in bm.verts) for i in (0, 1))
    for v in bm.verts:
        v.co = (v.co - mid) * (HEAD_M / size)
    return finish(bm, plant, part, material, spec.get("dreiecke", 1600), 0.97)


def way_between(bm, points):
    """The way along the surface through the points as a list of vertices (Dijkstra over the edges)"""
    tree = KDTree(len(bm.verts))
    for i, v in enumerate(bm.verts):
        tree.insert(v.co, i)
    tree.balance()
    marks = [tree.find(Vector(p))[1] for p in points]
    way = []
    for start, goal in zip(marks, marks[1:]):
        best, came, queue, done = {start: 0.0}, {}, [(0.0, start)], set()
        while queue:
            length, here = heapq.heappop(queue)
            if here in done:
                continue
            done.add(here)
            if here == goal:
                break
            for edge in bm.verts[here].link_edges:
                other = edge.other_vert(bm.verts[here]).index
                reach = length + edge.calc_length()
                if reach < best.get(other, 1e9):
                    best[other], came[other] = reach, here
                    heapq.heappush(queue, (reach, other))
        if goal not in done:
            raise RuntimeError("the points of the stem are not connected")
        leg = [goal]
        while leg[-1] != start:
            leg.append(came[leg[-1]])
        way += leg[::-1]
    return [bm.verts[i].co.copy() for i in way]


def middle_line(bm, way, thick, steps):
    """The way along the surface pulled into the middle of the stem, evenly divided and smoothed"""
    lengths = [0.0]
    for a, b in zip(way, way[1:]):
        lengths.append(lengths[-1] + (b - a).length)
    line, k = [], 0
    for i in range(steps + 1):
        at = lengths[-1] * i / steps
        while k < len(lengths) - 2 and lengths[k + 1] < at:
            k += 1
        share = (at - lengths[k]) / max(lengths[k + 1] - lengths[k], 1e-9)
        line.append(way[k].lerp(way[k + 1], max(0.0, min(1.0, share))))
    tree = KDTree(len(bm.verts))
    for i, v in enumerate(bm.verts):
        tree.insert(v.co, i)
    tree.balance()
    for _ in range(3):
        pulled = []
        for i, p in enumerate(line):
            ahead = (line[min(i + 1, steps)] - line[max(i - 1, 0)]).normalized()
            near = [co for co, _, _ in tree.find_range(p, thick * 2.2) if abs((co - p).dot(ahead)) < thick]
            # The middle between the outermost points across, not the mean: the thorns and dense spots would pull it
            pulled.append(sum(near, Vector()) / len(near) if near else p)
        line = [(pulled[max(i - 1, 0)] + pulled[i] * 2.0 + pulled[min(i + 1, steps)]) * 0.25 for i in range(steps + 1)]
    return line


def straight_stem(model, spec):
    """The stem along its points as a bmesh, laid straight onto +Z, one metre long"""
    bm = welded(model)
    steps = spec.get("schritte", 40)
    way = way_between(bm, spec["punkte"])
    line = middle_line(bm, way, spec["dick"], steps)
    along = [0.0]
    for a, b in zip(line, line[1:]):
        along.append(along[-1] + (b - a).length)
    total = along[-1]

    # A frame that turns as little as possible along the line
    tangents = [(line[min(i + 1, steps)] - line[max(i - 1, 0)]).normalized() for i in range(steps + 1)]
    sides = [tangents[0].orthogonal().normalized()]
    for i in range(1, steps + 1):
        side = tangents[i - 1].rotation_difference(tangents[i]) @ sides[-1]
        sides.append((side - tangents[i] * side.dot(tangents[i])).normalized())

    reach = spec.get("reichweite", spec["dick"] * 2.5)
    places, doomed = {}, []
    for v in bm.verts:
        best = None
        for i in range(steps):
            a, d = line[i], line[i + 1] - line[i]
            t = (v.co - a).dot(d) / max(d.length_squared, 1e-12)
            # The ends stay open a little, so the cut lies square
            if (i > 0 and t < 0.0) or (i < steps - 1 and t > 1.0):
                t = max(0.0, min(1.0, t))
            away = (v.co - a - d * max(0.0, min(1.0, t))).length
            if best is None or away < best[0]:
                best = (away, i, t)
        away, i, t = best
        if away > reach or (i == 0 and t < 0.0) or (i == steps - 1 and t > 1.0 and not spec.get("ende")):
            doomed.append(v)
            continue
        share = max(0.0, min(1.0, t))
        side = sides[i].lerp(sides[i + 1], share).normalized()
        tangent = tangents[i].lerp(tangents[i + 1], share).normalized()
        offset = v.co - line[i].lerp(line[i + 1], share)
        places[v] = Vector((offset.dot(side), offset.dot(tangent.cross(side)), along[i] + (along[i + 1] - along[i]) * t))
    for v, place in places.items():
        v.co = place
    bmesh.ops.delete(bm, geom=doomed, context="VERTS")
    keep_largest(bm)
    # As thick as "weite" says (metres, for most of it; thorns and leaves stand out farther), drawn to a point at the tip from
    # "spitz" on, the cut edge would show there
    wide = sorted(Vector((v.co.x, v.co.y)).length for v in bm.verts)
    across = spec.get("weite", 0.03) * 0.5 / wide[int(len(wide) * 0.6)]
    low = min(v.co.z for v in bm.verts)
    high = max(v.co.z for v in bm.verts)
    for v in bm.verts:
        t = (v.co.z - low) / (high - low)
        thin = 1.0 - max(0.0, (t - spec.get("spitz", 0.85)) / (1.0 - spec.get("spitz", 0.85))) ** 1.5 * 0.96
        v.co = Vector((v.co.x * across * thin, v.co.y * across * thin, t))
    # Enough rings to bend along the arm
    for _ in range(3):
        long = [e for e in bm.edges if abs(e.verts[0].co.z - e.verts[1].co.z) > 0.05]
        if long and len(bm.faces) < spec.get("dreiecke", 1000):
            bmesh.ops.subdivide_edges(bm, edges=long, cuts=1)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
    return bm


def cut_stem(model, plant, part, spec, material):
    return finish(straight_stem(model, spec), plant, part, material, spec.get("dreiecke", 1000), None)


def twist_vine(model, plant, part, spec, material):
    """Copies of a straight stem wound round each other, thinner towards the tip"""
    strand = straight_stem(model, spec)
    if spec.get("strangdreiecke"):
        mesh = bpy.data.meshes.new("Strang")
        strand.to_mesh(mesh)
        obj = bpy.data.objects.new("Strang", mesh)
        bpy.context.scene.collection.objects.link(obj)
        count = sum(len(p.vertices) - 2 for p in mesh.polygons)
        mod = obj.modifiers.new("Reduce", "DECIMATE")
        mod.ratio = min(1.0, spec["strangdreiecke"] / count)
        strand = bmesh.new()
        strand.from_object(obj, bpy.context.evaluated_depsgraph_get())
        bpy.data.objects.remove(obj)
    mesh = bpy.data.meshes.new("Strang")
    strand.to_mesh(mesh)
    strand.free()
    bm = bmesh.new()
    count, turns, wide = spec.get("straenge", 3), spec.get("windungen", 2.5), spec.get("abstand", 0.022)
    for index in range(count):
        before = set(bm.verts)
        bm.from_mesh(mesh)
        phase = index / count * 2.0 * math.pi
        for v in (v for v in bm.verts if v not in before):
            # Each strand starts elsewhere on the stem, so the thorns don't line up, and every second one runs upside down
            t = v.co.z
            angle = phase + t * turns * 2.0 * math.pi
            thin = 1.0 - 0.55 * t
            roll = index * 2.1 + t * 3.0
            x = (v.co.x * math.cos(roll) - v.co.y * math.sin(roll)) * thin
            y = (v.co.x * math.sin(roll) + v.co.y * math.cos(roll)) * thin
            v.co = Vector((math.cos(angle) * wide * thin + x, math.sin(angle) * wide * thin + y, t))
    return finish(bm, plant, part, material, spec.get("dreiecke", 2600), None)


def leafy_stem(made, plant, part, spec, material):
    """A stem already made with copies of a leaf (or a blossom) already made along it"""
    stem = next(o for o in made if o.name == f"SM_{plant}_{spec['halm']}")
    leaf = next(o for o in made if o.name == f"SM_{plant}_{spec['blatt']}")
    bm = bmesh.new()
    bm.from_mesh(stem.data)
    for index in range(spec.get("anzahl", 5)):
        before = set(bm.verts)
        bm.from_mesh(leaf.data)
        t = 0.12 + 0.76 * index / max(spec.get("anzahl", 5) - 1, 1)
        turn = Matrix.Rotation(index * 2.4, 3, "Z") @ Matrix.Rotation(math.radians(spec.get("winkel", 55.0)), 3, "Y")
        size = spec.get("groesse", 0.06) / HEAD_M * (1.0 - 0.35 * t)
        for v in (v for v in bm.verts if v not in before):
            v.co = turn @ (v.co * size) + Vector((0.0, 0.0, t))
    return finish(bm, plant, part, material, spec.get("dreiecke", 1600), None)


def export(obj, folder):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(folder, obj.name + ".fbx"), use_selection=True, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", mesh_smooth_type="FACE", colors_type="LINEAR", path_mode="COPY",
                             embed_textures=False, add_leaf_bones=False)


def preview(plant, objects):
    """Heads above from the side and from the mouth, stems below, side by side"""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "TEXTURE"
    scene.display.shading.show_cavity = True
    scene.view_settings.view_transform = "Standard"
    scene.world = scene.world or bpy.data.worlds.new("World")
    scene.world.color = (0.5, 0.5, 0.5)
    x, shown = 0.0, []
    for obj in objects:
        stem = obj.dimensions.z > 0.5
        for turn in ((0.0,) if stem else (0.0, 90.0, -1.0)):
            copy = obj.copy()
            scene.collection.objects.link(copy)
            if stem:
                copy.scale = (1.0, 1.0, 0.8)
                copy.location = (x + 0.12, 0.0, 0.0)
                x += 0.26
            else:
                copy.scale = (3.0, 3.0, 3.0)
                copy.location = (x + 0.2, 0.0, 0.2)
                # Seen from the front, from the side the inner face looks to, and from above
                copy.rotation_euler = (math.radians(90), 0, 0) if turn < 0.0 else (0, 0, math.radians(turn))
                x += 0.42
            shown.append(copy)
        obj.hide_render = True
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = max(x, 0.9)
    cam.location = (x * 0.5, -10.0, 0.4)
    cam.rotation_euler = (math.radians(90), 0, 0)
    scene.camera = cam
    scene.render.resolution_x = 2000
    scene.render.resolution_y = int(2000 * 0.9 / max(x, 0.9))
    scene.render.filepath = os.path.join(OUT, plant + "_teile.png")
    bpy.ops.render.render(write_still=True)


for plant in args[2:]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    table = PARTS[plant]
    model = load_model(plant, table.get("quelle", plant + "/04_export"))
    material = model.data.materials[0]
    folder = os.path.join(OUT, plant)
    os.makedirs(folder, exist_ok=True)
    made = []
    for part, spec in table["teile"].items():
        try:
            if spec["art"] == "belaubt":
                made.append(leafy_stem(made, plant, part, spec, material))
                continue
            made.append({"kopf": cut_head, "halm": cut_stem, "ranke": twist_vine}[spec["art"]](model, plant, part, spec, material))
        except Exception as error:
            log(f"FEHLER {plant} {part}: {error}")
    model.hide_render = True
    for obj in made:
        export(obj, folder)
    preview(plant, made)
log("done")
