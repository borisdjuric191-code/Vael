"""
Vael – Kreaturenfabrik, Endgegner: Bewegungen (Blender)
=======================================================

Legt die Clips des Endgegners als Aktionen am Skelett an (03_blender\\Endgegner_ketten.blend -> Endgegner_anim.blend):
  Lauern        Ruhe: tief gebeugt, hängende Arme pendeln, Flügel halb gefaltet, Schwanz kreist schlängelnd um die Füße
  Gang          schwerer Häftlingsgang mit Buckel: kurze Schritte, Einsacken bei jedem Tritt, Arme baumeln, Schwanz schleift
  Flug          Flügelschlag mit Buckel, Beine hängen, Schwanz peitscht in der Luft
  Qual          Selbstumarmung (Hände an den Schultern), Flügel um den Körper, Schwanz um die Beine gewickelt, zittert
  Verhuellen    Flügel vor dem Gesicht wie ein Mantel, Schwanz liegt im Kreis um ihn, Spitze zuckt
  Schwanzhieb   Angriff: der Schwanz holt aus und peitscht von der Wurzel bis zur Spitze nach vorn
Der Schwanz wird jedes Bild entlang einer gewünschten Kurve ausgerichtet (gleiche Glied-Abstände), also schlängelt er
sich wirklich von der Wurzel bis zur Spitze. Die Ketten bewegt in Unreal die Physik; hier hängen sie nur mit.

Aufruf: blender -b --factory-startup -P vael_endgegner_animation.py -- <ordner> [vorschau]
"""
import bpy, math, os, sys, random
from mathutils import Vector, Matrix, Quaternion

args = sys.argv[sys.argv.index("--") + 1:]
ORDNER = args[0]
VORSCHAU = "vorschau" in args[1:]
FPS = 30
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))


def log(*a): print("[Anim]", *a)


bpy.ops.wm.open_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_ketten.blend"))
sc = bpy.context.scene
sc.render.fps = FPS
arm = bpy.data.objects["SK_Endgegner_Skelett"]
P = arm.pose.bones
REST = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in arm.data.bones}
TAIL = [f"tail_{i:02d}" for i in range(1, 27)]
TAIL_LEN = [(REST[n][1] - REST[n][0]).length for n in TAIL]
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
for o in meshes:
    for m in o.modifiers:
        if m.type == "ARMATURE":
            m.show_viewport = False          # posing without skinning: fast updates
for pb in P:
    pb.rotation_mode = "QUATERNION"


def upd():
    bpy.context.view_layer.update()


def reset():
    for pb in P:
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.location = (0, 0, 0)
        pb.scale = (1, 1, 1)
    upd()


def drehe(name, achse, grad, seite=None):
    """rotate a bone about a WORLD axis through its posed head; seite='r' mirrors left-side values"""
    if seite == "r" and achse is not X:
        grad = -grad
    pb = P[name]
    M = pb.matrix.copy()
    h = M.translation.copy()
    pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(grad), 4, achse) @ Matrix.Translation(-h) @ M
    pb.scale = (1, 1, 1)
    upd()


def schiebe(name, v):
    pb = P[name]
    pb.matrix = Matrix.Translation(Vector(v)) @ pb.matrix
    pb.scale = (1, 1, 1)
    upd()


def kopf(name):
    return P[name].matrix.translation.copy()


def spitze(name):
    return (P[name].matrix @ Matrix.Translation((0, P[name].bone.length, 0))).translation


def ziele(name, punkt):
    """turn a bone (about its head) so it points at 'punkt'"""
    pb = P[name]
    M = pb.matrix.copy()
    h = M.translation.copy()
    cur = (M.to_3x3() @ Y).normalized()
    want = (Vector(punkt) - h)
    if want.length < 1e-4:
        return
    q = cur.rotation_difference(want.normalized())
    pb.matrix = Matrix.Translation(h) @ q.to_matrix().to_4x4() @ Matrix.Translation(-h) @ M
    pb.scale = (1, 1, 1)
    upd()


def zwei_glieder(oben, unten, ziel, pol):
    """analytic two-bone IK: aim 'oben' and 'unten' so the tip of 'unten' reaches 'ziel', bending toward 'pol'"""
    h = kopf(oben)
    a, b = P[oben].bone.length, P[unten].bone.length
    d_vec = Vector(ziel) - h
    d = min(d_vec.length, (a + b) * 0.995)
    u = d_vec.normalized()
    cosA = max(-1, min(1, (a * a + d * d - b * b) / (2 * a * d)))
    w = (Vector(pol) - u * Vector(pol).dot(u)).normalized()
    knie = h + u * (a * cosA) + w * (a * math.sqrt(1 - cosA * cosA))
    ziele(oben, knie)
    ziele(unten, h + u * d)


def fuss_flach(name, kipp=0.0, seite="l"):
    """foot back to its rest direction in world space, then pitch by 'kipp' degrees (toes down positive)"""
    rest_dir = (REST[name][1] - REST[name][0]).normalized()
    ziele(name, kopf(name) + rest_dir)
    if kipp:
        drehe(name, X, kipp)


def schwanz_kurve(punkte):
    """aim all tail links along a polyline starting at the posed tail root (equal arc steps)"""
    pts = [kopf(TAIL[0])] + [Vector(p) for p in punkte]
    # resample: walk along polyline by each link length
    seg, i, pos = 0, 0, pts[0]
    for n, L in zip(TAIL, TAIL_LEN):
        rest = L
        ziel = None
        while ziel is None:
            if seg + 1 >= len(pts):
                d = (pts[-1] - pts[-2]).normalized()
                ziel = pos + d * rest
                break
            a, b = pos, pts[seg + 1]
            l = (b - a).length
            if l >= rest:
                ziel = a + (b - a).normalized() * rest
            else:
                rest -= l
                pos = b
                seg += 1
        pos = ziel
        ziele(n, ziel)


def kurve(f, s_max, n=140):
    return [f(s_max * k / n) for k in range(1, n + 1)]


def buckel(staerke=1.0, nicken=0.0):
    for n, g in (("spine_01", 4), ("spine_02", 6), ("spine_03", 7), ("spine_04", 8), ("spine_05", 6)):
        drehe(n, X, g * staerke)
    drehe("neck_01", X, -8 * staerke + nicken * 0.4)
    drehe("head", X, -12 * staerke + nicken)


def fluegel_halb(seite, atem=0.0, zucken=0.0):
    """Wings at rest like the drawing (hanging like a cape at the sides), only a little back, breathing; the finger rays
    lifted a little outward so the tips stay off the ground and out of the tail's way (Boris 16.12.: no passing through)"""
    s = seite
    for f in range(1, 5):
        drehe(f"wing_finger{f}_01_{s}", Y, -10 - 3 * f + zucken * (f % 2), s)
    drehe(f"wing_01_{s}", Z, 6, s)
    drehe(f"wing_01_{s}", Y, 4 + atem, s)


def arme_pendel(phase, amp=1.0):
    for s, ph in (("l", 0.0), ("r", math.pi)):
        drehe(f"upperarm_{s}", X, -6 * amp * math.sin(phase + ph))
        drehe(f"lowerarm_{s}", X, -(8 + 5 * amp * math.sin(phase + ph - 0.7)))
        drehe(f"fingers_{s}", X, -15)


def taste(rahmen, knochen=None):
    for pb in P:
        if knochen is None or pb.name in knochen:
            pb.keyframe_insert("rotation_quaternion", frame=rahmen)
            pb.keyframe_insert("location", frame=rahmen)


def clip(name, frames, pose, schritt=2):
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = act
    for f in list(range(0, frames, schritt)) + [frames]:
        reset()
        pose((f % frames) / frames, f)
        taste(f)
    for fc in act.fcurves if hasattr(act, "fcurves") else []:
        for k in fc.keyframe_points:
            k.interpolation = "BEZIER"
    act.frame_range = (0, frames)
    log(f"clip {name}: {frames} frames")
    return act


TAU = 2 * math.pi
rnd = random.Random(7)
ZITTER = [rnd.uniform(-1, 1) for _ in range(512)]


def rauschen(t, k=0):
    """smooth looping noise, t in 0..1"""
    x = t * 64
    i = int(x)
    f = x - i
    a, b = ZITTER[(i + k * 37) % 64 + k * 64 % 448], ZITTER[((i + 1) % 64 + k * 37) % 64 + k * 64 % 448]
    return a + (b - a) * (3 * f * f - 2 * f * f * f)


# ---------------------------------------------------------------- clips
def pose_lauern(t, f):
    atem = math.sin(TAU * t * 2)
    schiebe("pelvis", (0, 0, -3 - 1.5 * atem))
    buckel(0.55 + 0.05 * atem, nicken=4 * math.sin(TAU * t))
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0], kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")
    arme_pendel(TAU * t, 0.6)
    for s in "lr":
        fluegel_halb(s, atem=3 * atem, zucken=4 * rauschen(t, 3 if s == "l" else 4))
    # tail: slow coil around the feet, the whole loop slides; the tip lifts and flicks
    w = TAU * t

    def c(s):
        if s < 90:   # from the root down to the ground behind
            k = s / 90
            return kopf(TAIL[0]) + Vector((8 * math.sin(w) * k, 55 * k, -130 * k * k))
        u = (s - 90) / 430                      # around the feet
        ang = math.radians(-60) + u * math.radians(300) + 0.25 * math.sin(w + u * 6)
        r = 85 - 25 * u + 8 * math.sin(w * 2 + u * 9)
        z = 7 + (max(0, u - 0.85) / 0.15) ** 2 * (35 + 20 * math.sin(w * 3))
        return Vector((r * math.sin(ang), -12 + r * math.cos(ang) * 0.9 + 40 * (1 - u) ** 3, z))
    schwanz_kurve(kurve(c, 540))


def ease(k):
    k = max(0.0, min(1.0, k))
    return 0.5 - 0.5 * math.cos(math.pi * k)


GANG_SCHUB = 110.0          # cm a planted foot glides back while it carries (stance)
GANG_STAND = 0.72           # share of the cycle a foot stands: long double support = the heavy pause between steps


def pose_gang(t, f):
    """Boris 16.12.: few, big, heavy steps; one step, then the other foot is dragged after it. Cycle 3.6 s, two steps.
    A foot stands 72 % of the cycle (sliding back GANG_SCHUB), then is dragged forward low over the ground, toes down,
    and set down far ahead. The body drops hard on every impact and recovers slowly."""
    D = GANG_SCHUB
    for s, ph in (("l", 0.0), ("r", 0.5)):
        u = (t - ph) % 1.0                        # u = 0: this foot lands
        base = REST[f"foot_{s}"][0].copy()
        if u < GANG_STAND:
            y = -D / 2 + D * (u / GANG_STAND)
            z, kipp = 0.0, 0.0
        else:
            k = (u - GANG_STAND) / (1 - GANG_STAND)
            y = D / 2 - D * ease(k)
            z = 1.5 + 9.0 * math.sin(math.pi * k) ** 3     # dragged: barely off the ground, a little lift to set it down
            kipp = 28.0 * math.sin(math.pi * min(1.0, k * 1.2))   # toes scrape the ground
        globals()[f"_fuss_{s}"] = (base + Vector((0, y, z)), kipp)
    s2 = (2 * t) % 1.0                            # 0 = impact of either foot
    drop = 13.0 * (s2 / 0.1) if s2 < 0.1 else 13.0 * (1 - (s2 - 0.1) / 0.9) ** 2.2
    seit = 8 * math.sin(TAU * t)                  # weight over the standing leg
    schiebe("pelvis", (seit, 0, -6 - drop))
    drehe("pelvis", Y, 5 * math.sin(TAU * t))
    drehe("pelvis", Z, 6 * math.sin(TAU * t))
    buckel(0.75, nicken=4 * drop / 13.0)
    drehe("spine_02", X, 4 * drop / 13.0)        # the torso lurches forward on each impact
    drehe("spine_03", Y, -5 * math.sin(TAU * t))
    for s in "lr":
        ziel, kipp = globals()[f"_fuss_{s}"]
        zwei_glieder(f"thigh_{s}", f"calf_{s}", ziel, kopf(f"thigh_{s}") + Vector((0, -100, -20)))
        fuss_flach(f"foot_{s}", kipp)
    arme_pendel(TAU * t + 1.1, 1.3)
    for s in "lr":
        drehe(f"lowerarm_{s}", X, -6 * drop / 13.0)   # hanging arms swing on with the jolt
        fluegel_halb(s, atem=2 * drop / 13.0, zucken=5 * drop / 13.0)
    w = TAU * t * 2                                # the tail keeps its slithering pace

    def c(s):
        if s < 80:
            k = s / 80
            return kopf(TAIL[0]) + Vector((0, 60 * k, -125 * k * k))
        u = (s - 80) / 440
        return Vector((70 * math.sin(w - u * 9.5) * (0.4 + 0.6 * u), kopf(TAIL[0]).y + 60 + u * 400, 7))
    schwanz_kurve(kurve(c, 540))


# Rest pose: the wing hangs like a cape (wrist up at the horns, finger rays hanging down to the ground). To fly it must
# first be SPREAD: forearm lowered to the side, the finger rays swung out and fanned back. Children first, in the rest
# frame; the body pose and the beat on wing_01 then carry the spread wing along.
SPREIZ = [(-100, 8), (-80, 24), (-58, 40), (-36, 56)]     # per finger ray: swing out (about Y), fan back (about Z)


def fluegel_spreiz(s, menge):
    drehe(f"wing_02_{s}", Y, 48 * menge, s)
    for g, (aus, zurueck) in enumerate(SPREIZ, 1):
        drehe(f"wing_finger{g}_01_{s}", Y, aus * menge, s)
        drehe(f"wing_finger{g}_01_{s}", Z, zurueck * menge, s)


FLUG_AB = 0.42      # share of the cycle for the downstroke


def schlag_werte(t):
    """(elevation, forward sweep, spread) of the beat: heavy downstroke forward and down, wing half folded on the way up"""
    if t < FLUG_AB:
        k = ease(t / FLUG_AB)
        return 32 - 68 * k, 14 - 34 * k, 1.0
    k = (t - FLUG_AB) / (1 - FLUG_AB)
    return -36 + 68 * ease(k), -20 + 34 * ease(k), 1.0 - 0.45 * math.sin(math.pi * k) ** 1.2


def pose_flug(t, f):
    """Forward flight, cycle 2 s: slow, heavy wing beats with a wide sweep; body tipped forward with the hump, legs
    trailing, arms pulled in against the chest (out of the wings' way), the tail streams and whips behind"""
    hoch, vor, menge = schlag_werte(t)
    for s in "lr":
        fluegel_spreiz(s, menge)
    unten = t < FLUG_AB
    hub = 16 * math.sin(math.pi * t / FLUG_AB) if unten else -9 * math.sin(math.pi * (t - FLUG_AB) / (1 - FLUG_AB))
    schiebe("pelvis", (0, 0, 30 + hub))
    drehe("pelvis", X, 30)
    buckel(0.5, nicken=-6 * math.sin(TAU * t))
    drehe("neck_01", X, -16)
    drehe("head", X, -14)
    for s in "lr":
        hueft = kopf(f"thigh_{s}")
        zwei_glieder(f"thigh_{s}", f"calf_{s}", hueft + Vector((0, 95, -75)), hueft + Vector((0, -80, -30)))
        fuss_flach(f"foot_{s}", 55)
        sch = kopf(f"upperarm_{s}")
        innen = -14 if s == "l" else 14
        zwei_glieder(f"upperarm_{s}", f"lowerarm_{s}", sch + Vector((innen, -35, -45)), sch + Vector((-2 * innen, 20, -40)))
        drehe(f"fingers_{s}", X, -40)
        drehe(f"wing_01_{s}", Y, -hoch, s)
        drehe(f"wing_01_{s}", Z, vor, s)
    w = TAU * t

    def c(s):
        u = s / 540
        return kopf(TAIL[0]) + Vector((55 * math.sin(w - u * 7) * u, 30 + u * 420, -40 - 90 * u + 35 * math.sin(w - u * 6) * u))
    schwanz_kurve(kurve(c, 540))


def pose_qual(t, f):
    w = TAU * t
    zit = rauschen(t, 1)
    schiebe("pelvis", (0, 0, -16 + 2 * zit))
    buckel(1.15, nicken=14 + 6 * rauschen(t, 2))
    drehe("spine_04", Z, 4 * rauschen(t, 6))
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0] + Vector((0, 4, 0)), kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")
    # self-embrace: each hand on the opposite shoulder, elbows down in front
    for s, o in (("l", "r"), ("r", "l")):
        sch = kopf(f"upperarm_{o}") + Vector((0, -10, 4))
        zwei_glieder(f"upperarm_{s}", f"lowerarm_{s}", sch, kopf(f"spine_03") + Vector((0, -80, -40)))
        ziele(f"hand_{s}", kopf(f"upperarm_{o}") + Vector((0, 8, 10)))
        drehe(f"fingers_{s}", X, -35 - 10 * zit)
    # wings wrap around the body
    for s, aussen in (("l", 0.0), ("r", 1.0)):        # the right wing wraps outside the left one
        for g in range(1, 5):
            drehe(f"wing_finger{g}_01_{s}", Y, -22 - 12 * aussen, s)
            drehe(f"wing_finger{g}_01_{s}", Z, -10 - 2 * g + 3 * rauschen(t, 10 + g), s)
        drehe(f"wing_02_{s}", Z, -16 - 4 * aussen, s)
        drehe(f"wing_01_{s}", Y, 14 - 4 * aussen, s)
        drehe(f"wing_01_{s}", Z, -50 - 6 * aussen, s)
    drehe("head", Y, 7 * rauschen(t, 3))

    # tail wound around the legs, trembling and twitching
    def c(s):
        u = s / 540
        ang = math.radians(150) + u * math.radians(820)
        r = 34 + 22 * u
        z = max(8, 120 * (1 - u) ** 1.4) + 4 * rauschen((t + u) % 1, 7) * u
        j = 6 * rauschen((t * 3 + u) % 1, 8) * u
        return Vector(((r + j) * math.sin(ang), kopf("pelvis").y + (r + j) * math.cos(ang), z))
    schwanz_kurve(kurve(c, 540))


def pose_verhuellen(t, f):
    w = TAU * t
    zit = rauschen(t, 11)
    schiebe("pelvis", (0, 0, -10))
    buckel(0.9, nicken=20)
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0], kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")
        drehe(f"upperarm_{s}", X, -8)
        drehe(f"lowerarm_{s}", X, -14)
        drehe(f"fingers_{s}", X, -40)
    # wings lifted out, then forward and up like a cloak before the face; the right one closes outside the left
    for s, aussen in (("l", 0.0), ("r", 1.0)):
        for g in range(1, 5):
            drehe(f"wing_finger{g}_01_{s}", Y, -26 - 12 * aussen, s)
            drehe(f"wing_finger{g}_01_{s}", Z, -12 - 2 * g + 2 * zit, s)
        drehe(f"wing_02_{s}", Z, -18 - 4 * aussen, s)
        drehe(f"wing_01_{s}", Y, -6 - 4 * aussen, s)
        drehe(f"wing_01_{s}", Z, -62 - 6 * aussen, s)
        drehe(f"wing_01_{s}", X, 10)

    def c(s):
        if s < 70:
            k = s / 70
            return kopf(TAIL[0]) + Vector((0, 40 * k, -130 * k * k))
        u = (s - 70) / 470
        ang = math.radians(10) + u * math.radians(340)
        r = 75
        z = 7 + (max(0, u - 0.8) / 0.2) ** 2 * (45 + 25 * math.sin(w * 4) + 10 * zit)
        return Vector((r * math.sin(ang), kopf("pelvis").y + r * math.cos(ang), z))
    schwanz_kurve(kurve(c, 540))


def pose_schwanzhieb(t, f):
    # 0..0.35 wind-up to the right, 0.35..0.6 lash across the front, then settle
    pose_lauern(0.0, 0) if False else None
    schiebe("pelvis", (0, 0, -6))
    buckel(0.6)
    drehe("spine_02", Z, 18 * math.sin(math.pi * min(1, t / 0.6)) - 10)
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0], kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")
        fluegel_halb(s)
    arme_pendel(0, 0.5)
    if t < 0.35:
        a = -100 * (t / 0.35)
    elif t < 0.6:
        a = -100 + 330 * ((t - 0.35) / 0.25)
    else:
        a = 230 - 230 * ((t - 0.6) / 0.4) ** 0.7

    def c(s):
        u = s / 540
        lag = a - 120 * u * (1 if 0.35 <= t < 0.7 else 0.3)          # the tip trails the root: a whip wave
        ang = math.radians(180 + lag * (0.4 + 0.6 * u))
        r = 30 + 300 * u
        return Vector((r * math.sin(ang), kopf("pelvis").y + r * math.cos(ang) * -1 * -1, 120 * (1 - u) + 25 * math.sin(math.pi * u)))
    schwanz_kurve(kurve(c, 540))


CLIPS = [("Lauern", 120, pose_lauern, 3), ("Gang", 108, pose_gang, 2), ("Flug", 60, pose_flug, 2),
         ("Qual", 90, pose_qual, 2), ("Verhuellen", 90, pose_verhuellen, 3), ("Schwanzhieb", 40, pose_schwanzhieb, 1)]
acts = []
for name, n, fn, st in CLIPS:
    acts.append(clip(name, n, fn, st))
reset()
arm.animation_data.action = None
for o in meshes:
    for m in o.modifiers:
        if m.type == "ARMATURE":
            m.show_viewport = True
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_anim.blend"))
log("saved")

# ---------------------------------------------------------------- preview sheets: 4 frames per clip side by side
if VORSCHAU:
    import numpy as np
    sc.render.engine = "BLENDER_EEVEE"
    w = bpy.data.worlds.new("W"); sc.world = w; w.color = (0.25, 0.25, 0.25)
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN")); sc.collection.objects.link(sun)
    sun.data.energy = 3; sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = 480; cam.data.clip_end = 5000
    a = math.radians(25)
    cam.location = Vector((math.sin(a) * 1500, -math.cos(a) * 1500, 150 + 600)); cam.rotation_euler = (math.radians(68), 0, a)
    sc.render.resolution_x, sc.render.resolution_y = 420, 480
    tmp = os.path.join(ORDNER, "03_blender", "_vorschau")
    os.makedirs(tmp, exist_ok=True)
    for act, (name, n, _, _) in zip(acts, CLIPS):
        arm.animation_data.action = act
        bilder = []
        for k in range(4):
            sc.frame_set(int(n * k / 4))
            p = os.path.join(tmp, f"{name}_{k}.png")
            sc.render.filepath = p
            bpy.ops.render.render(write_still=True)
            im = bpy.data.images.load(p)
            bilder.append(np.array(im.pixels[:]).reshape(480, 420, 4))
            bpy.data.images.remove(im)
        blatt = np.concatenate(bilder, axis=1)
        out = bpy.data.images.new(name, 1680, 480)
        out.pixels[:] = blatt.ravel()
        out.filepath_raw = os.path.join(ORDNER, "03_blender", f"anim_{name}.png"); out.file_format = "PNG"; out.save()
    log("previews done")
