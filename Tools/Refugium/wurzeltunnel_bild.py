"""Vael - the loading picture of Albruns Wurzelpfade: a tunnel of roots with warm light at its far end (Blender, no Tripo).

Many roots wind along the walls of a tunnel that bends a little, thin hair roots hang from the top, glowing spores drift
in the air, and the way ahead ends in amber light. The HUD (UI/VaelHUDTunnel.cpp) lays it over the screen while the group
travels, drawing slowly nearer.

    blender -b --factory-startup -P Tools/Refugium/wurzeltunnel_bild.py -- <ziel.png>
"""
import math
import random
import sys

import bpy
from mathutils import Vector

LENGTH = 40.0     # m of tunnel
RADIUS = 2.2      # m
SEED = 23
rnd = random.Random(SEED)


def material(name, color, rough=0.8, emission=None, strength=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1.0)
    p.inputs["Roughness"].default_value = rough
    if emission is not None:
        p.inputs["Emission Color"].default_value = (*emission, 1.0)
        p.inputs["Emission Strength"].default_value = strength
    return m


def bark_material():
    """Dark root bark: long grain along the root (wave bands) broken by noise, mossy in places"""
    m = bpy.data.materials.new("Wurzelrinde")
    m.use_nodes = True
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    coord = nt.nodes.new("ShaderNodeTexCoord")
    wave = nt.nodes.new("ShaderNodeTexWave")
    wave.inputs["Scale"].default_value = 9.0
    wave.inputs["Distortion"].default_value = 9.0
    wave.inputs["Detail"].default_value = 6.0
    nt.links.new(coord.outputs["Object"], wave.inputs["Vector"])
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 2.5
    noise.inputs["Detail"].default_value = 4.0
    nt.links.new(coord.outputs["Object"], noise.inputs["Vector"])
    mix = nt.nodes.new("ShaderNodeMath")
    mix.operation = "MULTIPLY"
    nt.links.new(wave.outputs["Fac"], mix.inputs[0])
    nt.links.new(noise.outputs["Fac"], mix.inputs[1])
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    els = ramp.color_ramp.elements
    els[0].position, els[0].color = 0.05, (0.018, 0.011, 0.007, 1)
    els[1].position, els[1].color = 0.45, (0.13, 0.075, 0.04, 1)
    extra = els.new(0.75)
    extra.color = (0.075, 0.085, 0.03, 1)
    nt.links.new(mix.outputs[0], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], p.inputs["Base Color"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.9
    nt.links.new(wave.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
    p.inputs["Roughness"].default_value = 0.8
    return m


def centre(t):
    """The tunnel's axis at length t (0..1): it bends gently to the right and up"""
    y = t * LENGTH
    return Vector((math.sin(t * 2.3) * 2.5 + t * t * 4.0, y, math.sin(t * 3.1 + 0.5) * 0.8 + t * 1.5))


def root(points, radius, mat):
    curve = bpy.data.curves.new("Wurzel", "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius
    curve.bevel_resolution = 3
    curve.use_fill_caps = True
    spline = curve.splines.new("NURBS")
    spline.points.add(len(points) - 1)
    for i, p in enumerate(points):
        # thinner towards the end
        spline.points[i].co = (*p, 1.0)
        spline.points[i].radius = 1.0 - 0.75 * i / max(len(points) - 1, 1)
    spline.use_endpoint_u = True
    spline.order_u = 4
    obj = bpy.data.objects.new("Wurzel", curve)
    obj.data.materials.append(mat)
    bpy.context.collection.objects.link(obj)
    return obj


def main(target):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    for engine in ("BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"):
        try:
            scene.render.engine = engine
            break
        except TypeError:
            pass
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    world = bpy.data.worlds.new("Welt")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.002, 0.003, 0.002, 1)
    try:
        scene.eevee.use_bloom = True
    except AttributeError:
        pass

    bark = bark_material()
    hair = material("Haarwurzel", (0.12, 0.09, 0.06), 0.9)
    glow = material("Ende", (1.0, 0.7, 0.35), 0.5, (1.0, 0.62, 0.28), 30.0)
    spore = material("Spore", (0.6, 1.0, 0.8), 0.5, (0.55, 1.0, 0.75), 12.0)
    spore_warm = material("SporeWarm", (1.0, 0.8, 0.5), 0.5, (1.0, 0.75, 0.4), 10.0)

    # Wall roots: long roots winding along the wall around the axis
    for k in range(70):
        angle = rnd.uniform(0, math.tau)
        turn = rnd.uniform(-1.6, 1.6)
        start = rnd.uniform(-0.25, 0.75)
        span = rnd.uniform(0.25, 0.7)
        wall = RADIUS * rnd.uniform(0.85, 1.15)
        points = []
        for i in range(9):
            t = start + span * i / 8
            a = angle + turn * i / 8 + rnd.uniform(-0.12, 0.12)
            c = centre(min(max(t, 0.0), 1.0))
            r = wall * (1.0 + 0.1 * math.sin(i * 1.7 + k))
            points.append(c + Vector((math.cos(a) * r, 0.0, math.sin(a) * r)) + Vector((0, (t - min(max(t, 0), 1)) * LENGTH, 0)))
        root(points, rnd.uniform(0.06, 0.26), bark)

    # Thick ribs closing the tunnel like arches every few metres
    for k in range(16):
        t = 0.03 + k * 0.06 + rnd.uniform(-0.01, 0.01)
        c = centre(t)
        points = []
        a0 = rnd.uniform(-0.4, 0.3)
        for i in range(10):
            a = math.pi * (a0 + (1.0 + 0.6) * i / 9) - 0.25
            r = RADIUS * rnd.uniform(0.92, 1.05)
            points.append(c + Vector((math.cos(a) * r, rnd.uniform(-0.25, 0.25), math.sin(a) * r)))
        root(points, rnd.uniform(0.18, 0.34), bark)

    # Hair roots hanging from the ceiling
    for k in range(140):
        t = rnd.uniform(0.0, 0.9)
        c = centre(t)
        a = math.pi / 2 + rnd.uniform(-0.9, 0.9)
        top = c + Vector((math.cos(a) * RADIUS * 0.95, rnd.uniform(-0.3, 0.3), math.sin(a) * RADIUS * 0.95))
        length = rnd.uniform(0.4, 1.6)
        points = [top + Vector((rnd.uniform(-0.05, 0.05) * i, 0, -length * i / 4)) for i in range(5)]
        root(points, rnd.uniform(0.008, 0.025), hair)

    # Floor of packed earth
    bpy.ops.mesh.primitive_plane_add(size=1)
    floor = bpy.context.active_object
    floor.scale = (12, LENGTH + 10, 1)
    floor.location = (2, LENGTH / 2, -RADIUS * 0.8)
    floor.data.materials.append(material("Erde", (0.03, 0.02, 0.012), 0.95))

    # The light at the far end
    end = centre(1.0)
    bpy.ops.mesh.primitive_uv_sphere_add(radius=1.6, location=end + Vector((0, 3, 0)))
    bpy.context.active_object.data.materials.append(glow)
    light = bpy.data.lights.new("Ende", "POINT")
    light.energy = 9000
    light.color = (1.0, 0.68, 0.36)
    light.shadow_soft_size = 2.0
    obj = bpy.data.objects.new("EndeLicht", light)
    obj.location = end + Vector((0, 1, 0))
    bpy.context.collection.objects.link(obj)
    # a faint cool light along the way, so the near roots read
    for t in (0.15, 0.4, 0.7):
        cool = bpy.data.lights.new("Kuehl", "POINT")
        cool.energy = 120 if t < 0.2 else 260
        cool.color = (0.55, 0.85, 0.7) if t < 0.6 else (1.0, 0.7, 0.4)
        o = bpy.data.objects.new("Kuehl", cool)
        o.location = centre(t) + Vector((0, 0, 0.6))
        bpy.context.collection.objects.link(o)

    # Spores drifting in the air
    for k in range(140):
        t = rnd.uniform(0.05, 0.95)
        c = centre(t) + Vector((rnd.uniform(-1.6, 1.6), rnd.uniform(-0.5, 0.5), rnd.uniform(-1.2, 1.4)))
        bpy.ops.mesh.primitive_ico_sphere_add(radius=rnd.uniform(0.004, 0.012), subdivisions=2, location=c)
        bpy.context.active_object.data.materials.append(spore if rnd.random() < 0.6 else spore_warm)

    # Fog in the tunnel
    vol = bpy.data.materials.new("Nebel")
    vol.use_nodes = True
    nt = vol.node_tree
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    scatter = nt.nodes.new("ShaderNodeVolumePrincipled")
    scatter.inputs["Density"].default_value = 0.035
    scatter.inputs["Color"].default_value = (0.8, 0.75, 0.65, 1)
    nt.links.new(scatter.outputs[0], nt.nodes["Material Output"].inputs["Volume"])
    bpy.ops.mesh.primitive_cube_add(size=1, location=(2, LENGTH / 2, 0.5))
    box = bpy.context.active_object
    box.scale = (14, LENGTH + 12, 8)
    box.data.materials.append(vol)

    # Camera a little way in, looking down the tunnel
    cam = bpy.data.cameras.new("Kamera")
    cam.lens = 20
    cam_obj = bpy.data.objects.new("Kamera", cam)
    bpy.context.collection.objects.link(cam_obj)
    cam_obj.location = centre(0.02) + Vector((-0.2, 0, -0.2))
    look = centre(0.6) - cam_obj.location
    cam_obj.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam_obj

    scene.render.filepath = target
    scene.render.image_settings.file_format = "PNG"
    bpy.ops.render.render(write_still=True)
    print("[wurzeltunnel] written", target)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1:][0])
