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
        finger_zucken(s, (phase / TAU) % 1.0, -15, 12)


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




def glatt(stuetz, n=20):
    """Catmull-Rom through the support points (without the first): n points per span, no kinks"""
    q = [stuetz[0] * 2 - stuetz[1]] + list(stuetz) + [stuetz[-1] * 2 - stuetz[-2]]
    out = []
    for i in range(1, len(q) - 2):
        p0, p1, p2, p3 = q[i - 1], q[i], q[i + 1], q[i + 2]
        for k in range(1, n + 1):
            s = k / n
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * s + (2 * p0 - 5 * p1 + 4 * p2 - p3) * s * s + (-p0 + 3 * p1 - 3 * p2 + p3) * s ** 3))
    return out


def kette_kurve(knochen, punkte, start=None):
    """aim a bone chain along a polyline from the posed head of its first bone (equal arc steps = bone lengths)"""
    pts = [start if start is not None else kopf(knochen[0])] + [Vector(p) for p in punkte]
    seg, pos = 0, pts[0]
    for n in knochen:
        rest = P[n].bone.length
        ziel = None
        while ziel is None:
            if seg + 1 >= len(pts):
                ziel = pos + (pts[-1] - pts[-2]).normalized() * rest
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


FINGER = {g: [f"wing_finger{g}_0{k}" for k in (1, 2, 3)] for g in range(1, 5)}


def finger_laenge(g, s="l"):
    return sum(P[f"{n}_{s}"].bone.length for n in FINGER[g])


def ellipse(mitte, rx, ry, s, theta, z, dicke=0.0):
    """point on an upright elliptic cylinder round the body; theta 0 = straight ahead (-Y), positive = toward side s"""
    sg = 1 if s == "l" else -1
    return Vector((mitte.x + sg * (rx + dicke) * math.sin(theta), mitte.y - (ry + dicke) * math.cos(theta), z))


def fluegel_huelle(s, mitte, rx, ry, handgelenk, theta_hand, enden, dicke=0.0, zucken=0.0, boden=14.0):
    """Close a wing round the body like a cloak (Qual, Verhuellen, Knaeuel): the forearm runs from the shoulder past the
    head to the wrist in front of the face (two-bone IK), the four finger rays hang from the wrist down round the body on
    an elliptic cylinder (mitte, rx, ry, plus 'dicke' for the outer wing), each ending at its angle in 'enden' (radians,
    finger 1..4); each ray goes down as far as its length allows after that sweep (never below .boden.). The membrane between the rays then lies on the
    cylinder instead of cutting through the body or the other wing."""
    sg = 1 if s == "l" else -1
    schulter = kopf(f"wing_01_{s}")
    pol = schulter + Vector((sg * 80, 30, 60))
    zwei_glieder(f"wing_01_{s}", f"wing_02_{s}", handgelenk, pol)
    ziele(f"wing_03_{s}", handgelenk + Vector((0, -20, 30)))
    wurzel = spitze(f"wing_02_{s}")
    for g in range(1, 5):
        L = finger_laenge(g, s)
        te = enden[g - 1] + zucken * 0.04 * ((g % 2) * 2 - 1)
        ring = [ellipse(mitte, rx, ry, s, theta_hand + (te - theta_hand) * (k / 60) ** 0.8, 0.0, dicke) for k in range(61)]
        bogen = sum((ring[k + 1] - ring[k]).length for k in range(60)) + (ring[0] - Vector((wurzel.x, wurzel.y, 0))).length
        fall = min(math.sqrt(max(0.0, L * L - bogen * bogen)), wurzel.z - boden)
        pts = []
        for k in range(1, 61):
            u = k / 60
            th = theta_hand + (te - theta_hand) * u ** 0.8
            z = wurzel.z - fall * u
            p = ellipse(mitte, rx, ry, s, th, z, dicke + 6 * math.sin(math.pi * u) * (g == 4))
            pts.append(wurzel.lerp(p, min(1.0, u * 6)) if u < 1 / 6 else p)
        pts.append(pts[-1] + (pts[-1] - pts[-2]) * 50)
        kette_kurve([f"{n}_{s}" for n in FINGER[g]], pts, start=wurzel)


def pose_studie(t, f):
    """not a game clip: wing range study, one still pose per 10 frames"""
    k = int(f // 10)
    if k == 1:
        for s in "lr":
            fluegel_halb(s)
    elif k in (2, 3):
        for s in "lr":
            fluegel_spreiz(s, 0.5 * (k - 1))
    elif k == 4:
        for s in "lr":
            fluegel_spreiz(s, 1.0)
            drehe(f"wing_01_{s}", Y, -30, s)
    elif k == 5:   # tighter than rest: rays pressed back along the body
        for s in "lr":
            for g in range(1, 5):
                drehe(f"wing_finger{g}_01_{s}", Z, 10 + 3 * g, s)
            drehe(f"wing_01_{s}", Z, 14, s)
    elif k == 6:   # one wing stretched out forward
        fluegel_spreiz("l", 1.1)
        drehe("wing_01_l", Z, -35, "l")
        drehe("wing_01_l", Y, -10, "l")
        fluegel_halb("r")
    elif k >= 7:
        pose_qual(0.0, 0)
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


def schwanz_spirale(t, mitte, rx, ry_vorn, ry_hinten, z0, z1, windung, zittern=0.0, start_winkel=math.pi):
    """tail from the root down behind and then wound round the outside of the closed wings (theta 0 = front, counter-
    clockwise seen from above), rising from z0 to z1 over 'windung' turns; the last 20 % lift off and tremble"""
    wurzel = kopf(TAIL[0])
    hinten = Vector((0, mitte.y + ry_hinten, z0))

    def c(s):
        if s < 60:
            k = s / 60
            return wurzel.lerp(hinten, k) + Vector((0, 0, 10 * math.sin(math.pi * k)))
        u = (s - 60) / 480
        th = start_winkel + u * windung * TAU
        ry = ry_vorn if math.cos(th) > 0 else ry_hinten
        frei = max(0.0, u - 0.8) / 0.2
        r_zu = 1 + 0.25 * frei
        j = zittern * (rauschen((t * 3 + u) % 1, 8) * u)
        return Vector((mitte.x + (rx * r_zu + j) * math.sin(th), mitte.y - (ry * r_zu + j) * math.cos(th),
                       z0 + (z1 - z0) * u + frei * frei * (40 + 15 * zittern * rauschen(t, 9))))
    schwanz_kurve(kurve(c, 540))


QUAL_ENDEN = (1.95, 1.25, 0.6, -0.15)


def kokon(t, zit, tief=0.0, dicht=0.0):
    """the wings closed round body and face like a cocoon; the horns stay out on top (Qual, Verhuellen, Knaeuel)"""
    kinn = spitze("jaw")
    oben = kopf("head").z
    mitte = Vector((0, kopf("spine_03").y - 18, 0))
    for s, dicke in (("l", 0.0), ("r", 13.0)):           # the right wing closes outside the left one
        sg = 1 if s == "l" else -1
        hand = Vector((sg * (12 - 8 * dicht), kinn.y - 34 - dicke, oben + 9 - tief))
        fluegel_huelle(s, mitte, 82 - 6 * dicht, mitte.y - kinn.y + 36,
                       hand, 0.12, QUAL_ENDEN, dicke=dicke, zucken=zit)
    return mitte


def pose_qual(t, f):
    """Agony: hunched deep, hugging itself (hands on the opposite shoulders), the wings closed round body and face so only
    the horns stick out above, the tail wound round the outside of the wings, trembling and twitching"""
    zit = rauschen(t, 1)
    schiebe("pelvis", (0, 0, -16 + 2 * zit))
    buckel(1.1, nicken=8 + 5 * rauschen(t, 2))
    drehe("spine_04", Z, 4 * rauschen(t, 6))
    drehe("head", Y, 7 * rauschen(t, 3))
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0] + Vector((0, 4, 0)), kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")
    for s in "lr":
        drehe(f"clavicle_{s}", Z, -20, s)     # shoulders pulled forward: room for the crossed arms
        drehe(f"clavicle_{s}", Y, -6, s)
    for s, o in (("l", "r"), ("r", "l")):
        aus = 1 if o == "l" else -1
        sch = kopf(f"upperarm_{o}") + Vector((aus * 3, -25, 13))
        zwei_glieder(f"upperarm_{s}", f"lowerarm_{s}", sch, kopf("spine_03") + Vector((0, -110, -30)))
        ziele(f"hand_{s}", kopf(f"upperarm_{o}") + Vector((aus * 8, 4, 30)))
        finger_zucken(s, t, -35 - 10 * zit, 14)
    mitte = kokon(t, zit)
    schwanz_spirale(t, mitte, 102, mitte.y - spitze("jaw").y + 56, 56, 35, 175, 1.0, zittern=1.0)


def finger_zucken(s, t, grund, staerke=10.0):
    """claws: a resting curl plus sudden twitches (sharp spikes, not a smooth wave)"""
    r = rauschen((t * 2.3 + (0.37 if s == "r" else 0)) % 1, 21 if s == "l" else 22)
    spitze_ = max(0.0, abs(r) - 0.55) / 0.45
    drehe(f"fingers_{s}", X, grund - staerke * spitze_ * (1 if r > 0 else -0.6))


def umarmung(zit, t, tief=0.0):
    """hands on the opposite shoulders, shoulders pulled forward to make room for the crossed arms"""
    for s in "lr":
        drehe(f"clavicle_{s}", Z, -20, s)
        drehe(f"clavicle_{s}", Y, -6, s)
    for s, o in (("l", "r"), ("r", "l")):
        aus = 1 if o == "l" else -1
        sch = kopf(f"upperarm_{o}") + Vector((aus * 3, -25, 13))
        zwei_glieder(f"upperarm_{s}", f"lowerarm_{s}", sch, kopf("spine_03") + Vector((0, -110, -30)))
        ziele(f"hand_{s}", kopf(f"upperarm_{o}") + Vector((aus * 8, 4, 30)))
        finger_zucken(s, t, -35 - 10 * zit, 14)


def hocke(tiefe, vor=0.0, breit=0.0):
    """crouch with the feet where they stand: pelvis down, knees forward and a little apart"""
    schiebe("pelvis", (0, -vor, -tiefe))
    for s in "lr":
        sg = 1 if s == "l" else -1
        fuss = REST[f"foot_{s}"][0] + Vector((sg * breit, 0, 0))
        zwei_glieder(f"thigh_{s}", f"calf_{s}", fuss, kopf(f"thigh_{s}") + Vector((sg * 25, -100, 0)))
        fuss_flach(f"foot_{s}")


def pose_verhuellen(t, f):
    """The cocoon before a teleport (Boris 16.12., 'like Nightcrawler'): it sinks into a deep crouch, hugs itself, the
    wings close completely round it with only the horns showing, the tail winds tight round the wings. Tense and still,
    only a held tremor - the next moment it is gone."""
    zit = 0.5 * rauschen(t, 11)
    hocke(48 + 2 * zit, vor=6, breit=6)
    buckel(1.1, nicken=2)
    umarmung(zit, t)
    mitte = kokon(t, zit, tief=0.0, dicht=0.0)
    schwanz_spirale(t, mitte, 106, mitte.y - spitze("jaw").y + 60, 58, 25, 150, 1.0, zittern=0.4)


def pose_schweifspeer(t, f):
    """Attack (Boris 16.12.): it drops into a crouch and lowers its head, the tail rises over the back and curls above the
    skull like a scorpion's, then shoots forward between the horns like a spear and is drawn back.
    0..0.42 wind-up, 0.42..0.55 thrust (the tip lands at ~0.52), 0.55..1 hold and pull back."""
    auf = ease(t / 0.42) if t < 0.42 else 1.0
    zurueck = ease((t - 0.62) / 0.38) if t > 0.62 else 0.0
    hocke(36 * auf * (1 - 0.6 * zurueck), vor=10 * auf)
    buckel(0.6 + 0.5 * auf - 0.3 * zurueck, nicken=26 * auf * (1 - zurueck))
    for s in "lr":
        fluegel_halb(s, atem=-6 * auf, zucken=6 * auf)
        drehe(f"upperarm_{s}", X, -34 * auf)
        drehe(f"upperarm_{s}", Y, 30 * auf, s)
        drehe(f"lowerarm_{s}", X, -30 * auf)
        finger_zucken(s, t, -10 - 25 * auf, 18)
    stoss = 0.0 if t < 0.42 else ease((t - 0.42) / 0.13) * (1 - zurueck)
    wurzel = kopf(TAIL[0])
    scheitel = spitze("head")
    ueber = Vector((0, scheitel.y + 10, scheitel.z + 38))       # the point above the skull between the horns
    ruecken = Vector((0, kopf("spine_05").y + 70, kopf("spine_05").z + 55))
    richtung = Vector((0, -1, -0.32)).normalized()

    # arc root -> up behind the back -> over the skull, then coiled above the head (wind-up) or a straight spear (thrust)
    stuetz = [wurzel, wurzel + Vector((0, 55, 25)), ruecken + Vector((0, 15, -40)), ruecken, ueber + Vector((0, 45, 22)), ueber]
    oben = glatt(stuetz, 20)
    L = sum((oben[i + 1] - oben[i]).length for i in range(len(oben) - 1)) + (oben[0] - wurzel).length
    rest = max(60.0, 540 - L)
    for k in range(1, 101):
        u = k / 100
        d = rest * u
        r = 42 - 18 * u
        a = d / 34.0
        mitte = ueber + Vector((0, 0, 42))
        spirale = mitte + Vector((0, -r * math.sin(a), -r * math.cos(a)))
        speer = ueber + richtung * d
        w = min(1.0, stoss * (1.3 - 0.3 * u))          # the root straightens first, the tip follows like a whip
        oben.append(spirale.lerp(speer, ease(w)))
    # before the wind-up the tail trails behind on the ground; it rises root first
    unten = []
    for k in range(1, len(oben) + 1):
        d = 540 * k / len(oben)
        unten.append(wurzel + Vector((10 * math.sin(d / 90), 40 + d * 0.8, -min(125, d * 1.2))))
    punkte = [unten[i].lerp(oben[i], ease(min(1.0, auf * 1.6 - 0.6 * i / len(oben)))) for i in range(len(oben))]
    schwanz_kurve(punkte)



# ---------------------------------------------------------------- new moves (Boris 16.12.): fear made flesh
def kopf_punkt(lokal):
    """a point fixed to the skull (given in rest space) where it is now"""
    pb = P["head"]
    rest = arm.data.bones["head"].matrix_local
    return pb.matrix @ rest.inverted() @ Vector(lokal)


HORN = {"l": (40, -50, 288), "r": (-40, -50, 288)}        # grip on the horn root, rest space
WANGE = {"l": (31, -78, 252), "r": (-31, -78, 252)}       # beside the jaw


def stand(tief=4.0):
    schiebe("pelvis", (0, 0, -tief))
    for s in "lr":
        zwei_glieder(f"thigh_{s}", f"calf_{s}", REST[f"foot_{s}"][0], kopf(f"thigh_{s}") + Vector((0, -100, 0)))
        fuss_flach(f"foot_{s}")


def lauer_schwanz(t, hub=0.0):
    w = TAU * t

    def c(s):
        if s < 90:
            k = s / 90
            return kopf(TAIL[0]) + Vector((8 * math.sin(w) * k, 55 * k, -130 * k * k + hub * k))
        u = (s - 90) / 430
        ang = math.radians(-60) + u * math.radians(300) + 0.25 * math.sin(w + u * 6)
        r = 85 - 25 * u + 8 * math.sin(w * 2 + u * 9)
        z = 7 + (max(0, u - 0.85) / 0.15) ** 2 * (35 + 20 * math.sin(w * 3))
        return Vector((r * math.sin(ang), -12 + r * math.cos(ang) * 0.9 + 40 * (1 - u) ** 3, z))
    schwanz_kurve(kurve(c, 540))


def hand_an(s, ziel, ellbogen, blick=None):
    zwei_glieder(f"upperarm_{s}", f"lowerarm_{s}", ziel, ellbogen)
    if blick is not None:
        ziele(f"hand_{s}", blick)


def pose_schrei(t, f):
    """Fear scream (stuns the players for a moment): it straightens up, claws its own face with both hands beside the jaw,
    the jaw tears open, the wings snap half open in shock and quiver; then it sinks back.
    0..0.3 hands rise, 0.3..0.75 scream, 0.75..1 back"""
    auf = ease(t / 0.3) if t < 0.3 else (1.0 if t < 0.75 else 1 - ease((t - 0.75) / 0.25))
    schrei = 0.0 if t < 0.25 else (ease((t - 0.25) / 0.1) if t < 0.75 else 1 - ease((t - 0.75) / 0.2))
    zit = rauschen(t, 31) * schrei
    stand(4 + 6 * auf)
    buckel(0.6 - 0.45 * schrei, nicken=-14 * schrei + 3 * zit)
    drehe("head", X, -8 * schrei)
    drehe("jaw", X, 34 * schrei + 3 * zit)
    for s in "lr":
        sg = 1 if s == "l" else -1
        wange = kopf_punkt(WANGE[s]) + Vector((sg * 9, -6, -4))
        unten = kopf(f"upperarm_{s}") + Vector((sg * 13, -27, -92))
        ziel = unten.lerp(wange, auf)
        hand_an(s, ziel, kopf(f"upperarm_{s}") + Vector((sg * 90, -20, -60)), kopf_punkt((sg * 22, -70, 285)) if auf > 0.2 else None)
        finger_zucken(s, t * 3, -20 - 25 * auf, 20 * schrei + 6)
        fluegel_spreiz(s, 0.55 * schrei + 0.05 * zit)
        drehe(f"wing_01_{s}", Y, -8 * schrei, s)
    lauer_schwanz(t, hub=40 * schrei)


def pose_hoernerreissen(t, f):
    """It grips its own horns and wrenches its head down twice as if to tear it off, the body convulsing; then it flings
    the arms out and releases what it pressed out of itself (a Nid burst in the game at ~0.78).
    0..0.2 grip, 0.2..0.7 two wrenches, 0.7..0.8 fling, 0.8..1 back"""
    griff = ease(t / 0.2) if t < 0.7 else 0.0
    reiss = 0.0
    for m in (0.33, 0.55):
        reiss = max(reiss, math.exp(-((t - m) / 0.05) ** 2))
    los = ease((t - 0.7) / 0.1) * (1 - ease((t - 0.82) / 0.18)) if t >= 0.7 else 0.0
    zit = rauschen(t, 41)
    stand(8 + 14 * reiss)
    buckel(0.8 + 0.5 * reiss - 0.5 * los, nicken=30 * reiss + 6 * griff - 25 * los)
    drehe("spine_03", Z, 8 * reiss * zit)
    drehe("jaw", X, 20 * reiss + 28 * los)
    for s in "lr":
        sg = 1 if s == "l" else -1
        horn = kopf_punkt(HORN[s]) + Vector((sg * 8, 0, 4))
        weg = kopf(f"upperarm_{s}") + Vector((sg * 150, -60, 40))
        haengen = kopf(f"upperarm_{s}") + Vector((sg * 13, -27, -92))
        if t < 0.7:
            ziel = haengen.lerp(horn, griff)
        else:
            ziel = horn.lerp(weg, los) if t < 0.82 else weg.lerp(haengen, ease((t - 0.82) / 0.18))
        hand_an(s, ziel, kopf(f"upperarm_{s}") + Vector((sg * 100, 0, 20)), horn + Vector((sg * -10, 0, 20)) if t < 0.7 else None)
        finger_zucken(s, t * 3, -55 * griff - 5, 12)
        # the wings lift out and back so the raised arms pass in front of them
        fluegel_spreiz(s, 0.3 * griff + 0.7 * los + 0.05 * reiss * zit)
        drehe(f"wing_01_{s}", Z, 26 * griff, s)
        drehe(f"wing_01_{s}", Y, -10 * griff, s)
    lauer_schwanz(t, hub=30 * reiss + 50 * los)


def pose_wuergen(t, f):
    """It strangles itself with its own tail (in the game it gathers Nid from its own agony): the tail rises up the back,
    winds round the neck, pulls tight, the head is wrenched back, the claws scrabble at the coils; then it lets go.
    0..0.3 wind on, 0.3..0.75 tight (two jerks), 0.75..1 unwind"""
    an = ease(t / 0.3) if t < 0.75 else 1 - ease((t - 0.75) / 0.25)
    zug = 0.0 if t < 0.3 else max(math.exp(-((t - 0.42) / 0.06) ** 2), math.exp(-((t - 0.62) / 0.06) ** 2), 0.4 * an)
    zit = rauschen(t, 51) * an
    stand(6 + 6 * zug)
    buckel(0.7 - 0.5 * zug * an, nicken=-22 * zug + 4 * zit)
    drehe("jaw", X, 22 * zug)
    hals_unten, hals_oben = kopf("neck_01"), spitze("neck_02")
    achse = (hals_oben - hals_unten).normalized()
    quer1 = achse.cross(Vector((1, 0, 0))).normalized()
    quer2 = achse.cross(quer1).normalized()
    for s in "lr":
        sg = 1 if s == "l" else -1
        ring = hals_unten.lerp(hals_oben, 0.6) + quer2 * (sg * -44) + quer1 * 30
        haengen = kopf(f"upperarm_{s}") + Vector((sg * 13, -27, -92))
        hand_an(s, haengen.lerp(ring, an), kopf(f"upperarm_{s}") + Vector((sg * 90, -10, -70)))
        finger_zucken(s, t * 4, -40 * an - 10, 25 * an + 5)
        fluegel_halb(s, atem=-8 * zug, zucken=8 * zug)
    # tail: root -> up the back -> round the neck (up to 1.4 turns) -> the rest hangs off the coil, outside, twitching.
    # It first rises up the back, then the coil grows round the neck tip-first, so no link ever cuts through the body.
    wurzel = kopf(TAIL[0])
    ruecken = kopf("spine_05") + Vector((0, 82, 4))
    r = 30 - 4 * zug
    steig = ease(min(1.0, an * 2.2))
    wickel = ease(max(0.0, (an - 0.35) / 0.65))
    windung = []
    n_w = max(2, int(80 * max(wickel, 0.03)))
    for k in range(0, n_w + 1):
        a = math.pi + k / 80 * 1.4 * TAU
        h = hals_unten.lerp(hals_oben, 0.45 + 0.6 * k / 80)
        windung.append(h + (quer1 * math.cos(a) + quer2 * math.sin(a)) * -r)
    oben = glatt([wurzel, wurzel + Vector((0, 50, 20)), ruecken + Vector((0, 22, -55)), ruecken, windung[0] + Vector((0, 46, 30))], 16) + windung
    L = sum((oben[i + 1] - oben[i]).length for i in range(len(oben) - 1))
    rest = max(40.0, 540 - L)
    ende, vor = windung[-1], (windung[-1] - windung[-2]).normalized()
    raus = (ende - hals_unten.lerp(hals_oben, 0.7))
    raus = (raus - achse * raus.dot(achse)).normalized()
    for k in range(1, 41):
        d = rest * k / 40
        oben.append(ende + vor * min(d, 25) * 0.6 + raus * min(d, 60) * 0.7 + Vector((8 * math.sin(d / 25 + TAU * t * 3), 0, -max(0.0, d - 20) * 0.9)))
    unten = []
    for k in range(1, len(oben) + 1):
        d = 540 * k / len(oben)
        unten.append(wurzel + Vector((10 * math.sin(d / 90), 40 + d * 0.8, -min(125, d * 1.2))))
    schwanz_kurve([unten[i].lerp(oben[i], ease(min(1.0, steig * 1.5 - 0.5 * i / len(oben)))) for i in range(len(oben))])



GREIF = [Vector((-60, -330, 70)), Vector((-60, -330, 80)), Vector((-20, -190, 360)), Vector((230, -120, 260)), Vector((420, -60, 140))]


def pose_packen(t, f):
    """Grab and fling (in the game a player is held at the tail tip, socket tail_22): the tail lashes forward low,
    coils round the victim, lifts it high over the head and flings it far to the side, then swings back.
    0..0.25 strike out, 0.25..0.4 coil and hold, 0.4..0.75 lift and swing, 0.75 release, then back"""
    stand(10)
    buckel(0.7, nicken=6)
    drehe("spine_02", Z, -16 * math.sin(math.pi * min(1.0, t / 0.8)))
    arme_pendel(TAU * t, 0.5)
    for s in "lr":
        finger_zucken(s, t * 3, -20, 15)
        fluegel_halb(s, atem=-4, zucken=4)
    if t < 0.25:
        g, halt = GREIF[0], ease(t / 0.25)
    elif t < 0.4:
        g, halt = GREIF[0].lerp(GREIF[1], (t - 0.25) / 0.15), 1.0
    elif t < 0.75:
        k = ease((t - 0.4) / 0.35)
        pts = glatt(GREIF[1:], 20)
        g, halt = pts[min(len(pts) - 1, int(k * (len(pts) - 1)))], 1.0
    else:
        g, halt = GREIF[-1], 1 - ease((t - 0.75) / 0.25)
    wurzel = kopf(TAIL[0])
    coil = 1.0 if 0.25 <= t < 0.76 else (ease(t / 0.25) * 0.3 if t < 0.25 else 0.0)
    hin = g - wurzel
    seite = hin.cross(Vector((0, 0, 1))).normalized()
    # body of the tail: a sagging arc from the root to just before the victim
    # round the right hip, never between the legs (Boris 16.12.)
    flanke = Vector((-125, 30, 150)) if g.y < 40 else wurzel + Vector((0, 60, 40))
    stuetz = [wurzel, wurzel + Vector((-30, 45, 15)), flanke, flanke.lerp(g, 0.5) + Vector((0, 0, 50)), g - hin.normalized() * 45]
    bahn = glatt(stuetz, 24)
    # the last part coils round the victim (a standing cylinder, radius 34)
    for k in range(1, 61):
        a = k / 60 * 1.6 * TAU * coil
        rr = 34
        p = g + (seite * math.cos(a) * -rr + hin.normalized() * math.sin(a) * rr) + Vector((0, 0, 12 * k / 60 * coil))
        bahn.append(p if coil > 0.05 else g + hin.normalized() * (k * 4))
    ruhe = []
    for k in range(1, len(bahn) + 1):
        d = 540 * k / len(bahn)
        ruhe.append(wurzel + Vector((10 * math.sin(d / 90), 40 + d * 0.8, -min(125, d * 1.2))))
    schwanz_kurve([ruhe[i].lerp(bahn[i], ease(min(1.0, halt * 1.4 - 0.4 * i / len(bahn)))) for i in range(len(bahn))])


def pose_fluegelstrecken(t, f):
    """Idle (Boris 16.12.): stretches one wing slowly to its full span, the membrane quivering, folds it back; then the
    other. Fingers twitch, the tail coils."""
    pose_lauern_koerper(t)
    for s, mitte in (("l", 0.25), ("r", 0.75)):
        k = max(0.0, 1 - abs(t - mitte) / 0.22)
        k = ease(k)
        zit = rauschen(t, 61 if s == "l" else 62) * k
        fluegel_spreiz(s, 1.1 * k + 0.04 * zit)
        drehe(f"wing_01_{s}", Y, -22 * k, s)
        drehe(f"wing_01_{s}", Z, -18 * k, s)
        if k < 0.02:
            fluegel_halb(s, atem=3 * math.sin(TAU * t * 2))
    lauer_schwanz(t)


def pose_lauern_koerper(t):
    atem = math.sin(TAU * t * 2)
    stand(3 + 1.5 * atem)
    buckel(0.55 + 0.05 * atem, nicken=4 * math.sin(TAU * t))
    arme_pendel(TAU * t, 0.6)
    for s in "lr":
        finger_zucken(s, t * 2, -15, 14)


def pose_nidgeschoss(t, f):
    """Nid bolt: hunched, both hands come together before the chest and knead a ball of Nid (in the game the light
    grows between the palms), then both arms thrust forward and fire at ~0.58; recoil, back.
    0..0.5 gather, 0.5..0.6 thrust, 0.6..1 recoil and back"""
    sammeln = ease(t / 0.35) if t < 0.5 else 0.0
    stoss = 0.0 if t < 0.5 else (ease((t - 0.5) / 0.08) if t < 0.62 else 1 - ease((t - 0.62) / 0.38))
    zit = rauschen(t, 71)
    stand(10 + 6 * sammeln)
    buckel(0.9 - 0.3 * stoss, nicken=8 * sammeln - 6 * stoss)
    drehe("spine_03", X, -10 * stoss)
    drehe("jaw", X, 10 * sammeln + 18 * stoss)
    brust = kopf("spine_04") + Vector((0, -55, -10))
    for s in "lr":
        sg = 1 if s == "l" else -1
        haengen = kopf(f"upperarm_{s}") + Vector((sg * 13, -27, -92))
        ball = brust + Vector((sg * (16 + 3 * zit), -6 * math.sin(TAU * t * 3), 4 * math.sin(TAU * t * 3 + sg)))
        vorn = kopf(f"upperarm_{s}") + Vector((-sg * 12, -105, -15))
        if t < 0.5:
            ziel = haengen.lerp(ball, sammeln)
        else:
            ziel = ball.lerp(vorn, stoss) if t < 0.62 else haengen.lerp(vorn, stoss)
        hand_an(s, ziel, kopf(f"upperarm_{s}") + Vector((sg * 80, 10, -50)), ziel + Vector((-sg * 20, -10, 0)) if sammeln > 0.3 else None)
        finger_zucken(s, t * 3, -30 + 25 * stoss, 18)
        fluegel_halb(s, atem=-6 * stoss)
        fluegel_spreiz(s, 0.35 * stoss)
    lauer_schwanz(t, hub=25 * stoss)


CLIPS = [("Lauern", 120, pose_lauern, 3), ("Gang", 108, pose_gang, 2), ("Flug", 60, pose_flug, 2),
         ("Qual", 90, pose_qual, 2), ("Verhuellen", 60, pose_verhuellen, 3), ("Schweifspeer", 50, pose_schweifspeer, 1),
         ("Schrei", 75, pose_schrei, 2), ("Hoernerreissen", 90, pose_hoernerreissen, 2), ("Wuergen", 90, pose_wuergen, 2),
         ("Packen", 70, pose_packen, 2), ("Fluegelstrecken", 150, pose_fluegelstrecken, 3), ("Nidgeschoss", 60, pose_nidgeschoss, 2),
         ("Studie", 80, pose_studie, 10)]
NUR = next((a[4:].split(",") for a in args[1:] if a.startswith("nur=")), None)
CLIPS = [c for c in CLIPS if (c[0] in NUR if NUR else c[0] != "Studie")]
acts = []
for name, n, fn, st in CLIPS:
    acts.append(clip(name, n, fn, st))
reset()
arm.animation_data.action = None
for o in meshes:
    for m in o.modifiers:
        if m.type == "ARMATURE":
            m.show_viewport = True
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_anim_test.blend" if NUR else "Endgegner_anim.blend"))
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
