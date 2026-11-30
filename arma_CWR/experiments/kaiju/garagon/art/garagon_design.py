"""Garagon's shape as numbers: the sculpt table the build reads (no Blender here).

Build space, metres: he faces -y, his left is +x, up is +z, the origin is on the ground between the
feet (SKELETON.md section 1, built in this orientation directly: no yaw turn is needed).

Edit the tables here to change the shape; build_garagon.py turns them into the mesh. Left side
entries are mirrored to the right (bone prefix l -> p) by `body_entries()`.
"""
import math

import numpy as np

H_TARGET = 40.0          # top of the head

# ------------------------------------------------------------------------------------------------
# joints (pivots), left side; the right side is mirrored. The body primitives hang off these.
# ------------------------------------------------------------------------------------------------
TOE_OUT = 14.0           # degrees the feet turn out
FOOT_C = (9.8, -1.0)     # sole centre of the left foot (x, y)


def _foot_frame(cx, cy, toe_out_deg):
    a = math.radians(toe_out_deg)
    fwd = np.array([math.sin(a), -math.cos(a), 0.0])
    side = np.array([math.cos(a), math.sin(a), 0.0])
    return np.array([cx, cy, 0.0]), fwd, side


def foot_local(dx, dfwd, z):
    """A point in the left foot's frame: dx to his left of the foot line, dfwd forward, z up."""
    c, fwd, side = _foot_frame(FOOT_C[0], FOOT_C[1], TOE_OUT)
    p = c + dfwd * fwd + dx * side
    return (float(p[0]), float(p[1]), float(z))


J = {
    "bricho": (0.0, 3.0, 13.6),
    "zebra": (0.0, 2.4, 17.4),
    "hrudnik": (0.0, 1.2, 22.8),
    "krk": (0.0, -1.2, 29.0),
    "hlava": (0.0, -6.2, 33.0),
    "ded_jaw": (0.0, -8.0, 32.3),
    "lrameno": (3.8, -0.4, 28.6),
    "lbiceps": (9.6, -2.0, 27.2),
    "lloket": (12.6, -6.8, 19.8),
    "lruka": (9.9, -11.6, 14.4),
    "lstehno": (6.0, 2.2, 13.2),
    "lholen": (9.4, -3.0, 8.0),
    "lchodidlo": foot_local(0.0, -1.5, 2.6),
    "lprsty": foot_local(0.0, 3.5, 1.1),
    "ded_tail1": (0.0, 8.0, 12.2),
    "ded_tail2": (0.0, 12.8, 10.0),
    "ded_tail3": (-0.3, 17.0, 7.2),
}
TAIL_TIP = (-0.8, 20.6, 4.0)
PIVOTS_L = J


def mirror_name(n):
    if n.startswith("l") and n[1:] in ("rameno", "biceps", "loket", "ruka", "stehno", "holen", "chodidlo", "prsty"):
        return "p" + n[1:]
    return n


HEAD_BONES = ("hlava", "ded_jaw")


def pivots():
    out = {}
    for k, v in PIVOTS_L.items():
        v = PH(v) if k in HEAD_BONES else P(v)
        out[k] = np.array(v, dtype=np.float64)
        m = mirror_name(k)
        if m != k:
            out[m] = np.array((-v[0], v[1], v[2]), dtype=np.float64)
    return out


# Everything above the waist is lifted by LIFT (head and shoulders up, the chest stretched), so the
# proportions can be tuned without retyping every number. P() applies it to a point.
LIFT = 1.1


def lift(z):
    t = min(max((z - 21.0) / 8.0, 0.0), 1.0)
    return LIFT * t * t * (3.0 - 2.0 * t)


def P(p):
    return (float(p[0]), float(p[1]), float(p[2] + lift(p[2])))


def lerp(a, b, t):
    return tuple(float(a[i] + t * (b[i] - a[i])) for i in range(3))


# Round 4 (upright suit stance): the head is moved as one piece, back over the chest and a little up,
# and shortened front to back (the snout read long). PH() applies it to a head point after P(). Every
# head number below (head primitives, cuts, eyes, tusks, teeth, brows, cheek spikes, the mouth points)
# goes through PH, so the head stays one piece.
# Round 5 (fix round 2): the head is bigger and heavier (HEAD_SCALE about the moved head joint), shorter
# front to back (HEAD_YSC, so the snout is short), and further back over the chest (HEAD_SHIFT), so it
# no longer sits forward in profile.
HEAD_SHIFT = (0.0, 4.2, 0.5)     # metres (x, y = back, z = up); round 4 (0, 2.2, 0)
HEAD_YSC = 0.80                   # front-to-back scale of the head about HEAD_PIVOT_Y; round 4 0.90
HEAD_PIVOT_Y = -9.8
HEAD_SCALE = 1.20                 # round 5: the whole head bigger about its joint; round 4 1.0


HEAD_PITCH = 13.0                 # degrees nose down about the moved head joint (the face looked up)


def _ph_move(p, w):
    q = P(p)
    y = HEAD_PIVOT_Y + (q[1] - HEAD_PIVOT_Y) * HEAD_YSC
    return (float(q[0] + w * HEAD_SHIFT[0]), float(q[1] + w * (y - q[1] + HEAD_SHIFT[1])), float(q[2] + w * HEAD_SHIFT[2]))


def head_scale(w=1.0):
    return 1.0 + w * (HEAD_SCALE - 1.0)


def PH(p, w=1.0):
    """A head point (design numbers) into build space: P(), then the head move, scale and pitch, weight w (0..1)."""
    q = _ph_move(p, w)
    piv = _ph_move((0.0, -6.2, 33.0), 1.0)          # the hlava joint, moved
    sc = head_scale(w)
    q = (piv[0] + sc * (q[0] - piv[0]), piv[1] + sc * (q[1] - piv[1]), piv[2] + sc * (q[2] - piv[2]))
    a = math.radians(HEAD_PITCH * w)
    dy, dz = q[1] - piv[1], q[2] - piv[2]
    return (q[0], float(piv[1] + dy * math.cos(a) - dz * math.sin(a)), float(piv[2] + dy * math.sin(a) + dz * math.cos(a)))


# ------------------------------------------------------------------------------------------------
# the body field: smooth unions of primitives
#   ("ell", centre, radii, euler_deg or None)   ellipsoid
#   ("cone", a, b, r1, r2)                      round cone (capsule with two radii)
# Each entry: (name, prim, blend k (m), bone, side); side "L" = left entry to be mirrored, "C" = centre.
# ------------------------------------------------------------------------------------------------
BODY = [
    # ---- trunk: a pear, deep at the hips, the chest pushed forward
    ("pelvis", ("ell", (0.0, 2.8, 14.0), (7.4, 6.4, 5.2), None), 3.0, "bricho", "C"),
    ("glutes", ("ell", (0.0, 6.2, 13.0), (6.2, 4.4, 4.8), None), 2.5, "bricho", "C"),
    ("belly", ("ell", (0.0, 0.8, 18.4), (7.4, 5.8, 6.8), None), 3.0, "zebra", "C"),
    ("lowback", ("ell", (0.0, 5.0, 19.6), (6.4, 4.4, 7.0), (-24.0, 0.0, 0.0)), 3.0, "zebra", "C"),
    ("chest", ("ell", (0.0, 0.0, 24.6), (8.4, 6.2, 6.2), None), 3.0, "hrudnik", "C"),
    # round 4: the hump lower and further back (it rose behind the head and read as a 45 degree hunch);
    # gorilla shoulders: a big trapezius mass sloping from the neck to the shoulder, broad deltoids
    ("hump", ("ell", (0.0, 3.2, 27.6), (7.8, 4.8, 5.0), (-22.0, 0.0, 0.0)), 3.0, "hrudnik", "C"),
    ("trap", ("ell", (5.6, 0.4, 30.4), (5.0, 4.6, 3.6), (0.0, -26.0, 0.0)), 2.5, "hrudnik", "L"),
    # ---- neck and head: a thick neck as wide as the head but low at the back, so the head sits on top
    ("neck", ("ell", (0.0, -1.5, 30.0), (7.2, 5.2, 4.0), None), 2.5, "krk", "C"),
    ("neckhead", ("cone", (0.0, -3.0, 31.4), (0.0, -5.6, 33.2), 5.0, 3.6), 2.0, "krk", "C"),
    ("throat", ("cone", (0.0, -4.0, 26.4), (0.0, -7.6, 29.4), 5.2, 3.3), 2.0, "krk", "C"),
    ("cranium", ("ell", (0.0, -9.8, 35.6), (4.3, 3.9, 3.1), None), 1.6, "hlava", "C"),
    ("browshelf", ("ell", (0.0, -12.5, 36.7), (4.2, 1.6, 1.25), None), 0.7, "hlava", "C"),
    ("nose", ("ell", (0.0, -14.4, 34.7), (2.0, 1.3, 1.15), None), 0.7, "hlava", "C"),
    ("snout", ("ell", (0.0, -12.1, 33.8), (4.0, 2.6, 2.1), None), 1.2, "hlava", "C"),
    ("bridge", ("cone", (0.0, -12.0, 36.4), (0.0, -14.2, 35.0), 1.4, 1.3), 0.8, "hlava", "C"),
    ("cheek", ("ell", (4.1, -9.8, 33.2), (2.2, 2.8, 2.2), None), 1.0, "hlava", "L"),
    ("masseter", ("ell", (3.7, -7.8, 32.0), (1.8, 2.4, 2.3), None), 1.0, "hlava", "L"),
    ("jaw", ("ell", (0.0, -11.0, 30.5), (4.6, 4.6, 1.9), (17.0, 0.0, 0.0)), 1.0, "ded_jaw", "C"),
    ("chin", ("ell", (0.0, -13.6, 29.5), (2.9, 1.9, 1.4), (17.0, 0.0, 0.0)), 0.8, "ded_jaw", "C"),
    # ---- arms (left; mirrored): high round shoulders, huge forearms, hands forward at hip height
    ("deltoid", ("ell", (9.6, -1.6, 28.2), (4.4, 4.4, 4.1), None), 2.5, "lbiceps", "L"),
    ("upperarm", ("cone", J["lbiceps"], J["lloket"], 3.0, 2.8), 1.5, "lbiceps", "L"),
    ("forearm", ("cone", J["lloket"], J["lruka"], 3.4, 2.6), 1.5, "lloket", "L"),
    ("forebulge", ("ell", lerp(J["lloket"], J["lruka"], 0.35), (3.9, 3.6, 4.4), (42.0, 0.0, -12.0)), 1.6, "lloket", "L"),
    ("palm", ("ell", (9.6, -13.3, 13.3), (2.9, 2.6, 2.3), None), 1.0, "lruka", "L"),
    # ---- legs (left; mirrored): short, thick, knees bent and out
    ("thigh", ("ell", (7.7, 0.0, 11.0), (5.7, 5.9, 6.0), (0.0, -18.0, 0.0)), 2.5, "lstehno", "L"),
    ("thighcone", ("cone", J["lstehno"], J["lholen"], 4.6, 4.0), 2.0, "lstehno", "L"),
    ("shin", ("cone", J["lholen"], J["lchodidlo"], 3.9, 3.2), 1.5, "lholen", "L"),
    ("calf", ("ell", lerp(J["lholen"], J["lchodidlo"], 0.4), (3.8, 3.8, 3.3), None), 1.5, "lholen", "L"),
    ("foot", ("ell", foot_local(0.0, 0.0, 1.25), (3.9, 5.6, 2.0), (0.0, 0.0, TOE_OUT)), 1.2, "lchodidlo", "L"),
    ("heel", ("ell", foot_local(0.0, -3.8, 1.7), (2.9, 2.6, 1.9), None), 1.0, "lchodidlo", "L"),
    # ---- tail: short, thick, dragging, the end swung to his right so it stays inside 20 m
    ("tail1", ("cone", J["ded_tail1"], J["ded_tail2"], 5.6, 4.0), 2.5, "ded_tail1", "C"),
    ("tail2", ("cone", J["ded_tail2"], J["ded_tail3"], 4.0, 2.7), 1.5, "ded_tail2", "C"),
    ("tail3", ("cone", J["ded_tail3"], TAIL_TIP, 2.7, 0.7), 1.0, "ded_tail3", "C"),
]

# fingers: four per hand, base / bend / tip and radii; bone lruka
FINGERS_L = []
for k, dx in enumerate((-1.95, -0.65, 0.65, 1.95)):
    spread = dx * 0.28
    FINGERS_L.append(((9.6 + dx, -14.9, 13.3), (9.6 + dx * 1.1 + spread, -16.0, 11.8), (9.6 + dx * 1.15 + spread, -16.0, 10.1),
                      1.05 - 0.06 * abs(dx), 0.72))
# toes: three per foot (in the foot frame)
TOES_L = []
for dx, fan in ((-2.1, -11.0), (0.0, 0.0), (2.1, 11.0)):
    base = foot_local(dx, 3.4, 1.4)
    a = math.radians(TOE_OUT + fan)
    fwd = np.array([math.sin(a), -math.cos(a), 0.0])
    b = np.array(base)
    tip = b + 3.4 * fwd + np.array([0, 0, -0.45])
    TOES_L.append((tuple(base), tuple(float(c) for c in tip), 1.55, 1.15))

# limb gap (round 3b): half width of the slab carved between the arm and the leg groups (m), and the
# distances from both groups where it is full and where it has faded out (m). 0 half width = no gap.
LIMB_GAP = (0.55, 1.6, 3.0)

MOUTH_CZ = 32.7          # mouth cut centre height (design m); round 4 32.1
MOUTH_HZ = 0.85          # mouth cut half height (design m); round 4 1.45
TEETH_LO_Z = 31.6        # lower teeth row probe height (design m); round 4 31.05

# subtractions: (name, prim, k)
CUTS = [
    # round 5: a smaller gape at rest (the upper lip where it was, the lower lip 1.2 m higher), so the jaw
    # closes with a small turn in walk and idle (round 4: centre z 32.1, half height 1.45)
    ("mouth", ("ell", (0.0, -12.9, MOUTH_CZ), (3.3, 4.1, MOUTH_HZ), (9.0, 0.0, 0.0)), 0.4),
    ("eye_l", ("ell", (2.45, -12.25, 36.0), (0.8, 0.72, 0.66), None), 0.3),
    ("eye_r", ("ell", (-2.45, -12.25, 36.0), (0.8, 0.72, 0.66), None), 0.3),
    ("nostril_l", ("ell", (0.8, -15.6, 34.6), (0.38, 0.45, 0.32), None), 0.12),
    ("nostril_r", ("ell", (-0.8, -15.6, 34.6), (0.38, 0.45, 0.32), None), 0.12),
]

# surface relief: lumps (fbm) amplitude and scale; the belly gets soft transverse grooves instead
LUMPS = [(3.2, 0.36), (1.3, 0.14)]          # (scale m, amplitude m)
BELLY_GROOVE = (1.7, 0.09)                  # (spacing m, depth m)

# paint volumes (ellipsoids): a surface point inside is that region, softened over `soft` metres
PAINT = {
    # (centre, radii, rotation, soft m, head weight: how far the volume follows the head move)
    # round 4: wider and down to the groin, so the tan belly reads from the throat to the groin
    "belly": [((0.0, -2.6, 17.4), (6.6, 6.4, 9.0), None, 1.4, 0.0),
              ((0.0, -2.0, 10.6), (4.4, 6.4, 3.2), None, 1.0, 0.0),
              ((0.0, -5.0, 25.4), (6.0, 5.6, 4.6), None, 1.3, 0.0),
              ((0.0, -8.6, 28.2), (4.2, 4.2, 2.6), None, 0.9, 0.6),
              ((0.0, -11.6, 28.9), (3.2, 3.6, 1.6), (17.0, 0.0, 0.0), 0.6, 1.0)],
}
EYES_L = [((2.45, -12.0, 35.95), 0.5)]       # eyeball centre, radius

# round 4 head parts (garagon_parts.head_parts)
TUSK_SCALE = 0.76        # tusk length / round 3
TUSK_R = 0.82            # tusk radii / round 3
TUSK_X = (3.9, 4.6, 4.2)  # round 5: tusk base, bend and tip x (design m), out at the jaw corners
BROW_IN = (0.6, 36.35)  # inner end of the brow plate (x, z), traced onto the face from the front
BROW_OUT = (3.1, 36.85)   # outer end (x, z)
BROW_LIFT = 0.3         # the outer end lifted off the trace (m): the scowl angle
BROW_H = 1.30            # plate height scale (m); round 4 0.85 (round 5: heavier brows)
BROW_THICK = 0.75        # half thickness (m); round 4 0.6
BROW_OUT_M = 0.45         # how far the plate stands off the face (m); round 4 0.35
# cheek spikes: (up, length m, back), roots in a short row down the cheek
CHEEK_SPIKES = ((1.6, 3.4, 0.3), (1.2, 4.4, 0.42), (0.8, 5.3, 0.55), (0.4, 5.9, 0.66), (0.0, 6.0, 0.72),
                (-0.35, 5.5, 0.7), (-0.65, 4.6, 0.6), (-0.9, 3.6, 0.5))

# ------------------------------------------------------------------------------------------------
# the dorsal line for the fins: interior path points, the outward direction, and how far apart the
# two rows stand there
# ------------------------------------------------------------------------------------------------
SPINE = [
    # (interior point, outward direction, half gap between the rows m)
    ((0.0, -3.4, 33.4), (0.0, 0.45, 1.0), 1.0),
    ((0.0, -0.8, 31.6), (0.0, 0.6, 1.0), 1.6),
    ((0.0, 1.8, 29.4), (0.0, 0.8, 0.9), 1.8),
    ((0.0, 4.2, 25.6), (0.0, 1.0, 0.75), 1.6),
    ((0.0, 6.4, 20.6), (0.0, 1.0, 0.55), 1.2),
    ((0.0, 8.6, 16.0), (0.0, 0.9, 0.6), 1.0),
    ((0.0, 11.2, 12.4), (0.0, 0.45, 0.9), 0.8),
    ((0.0, 14.2, 9.6), (0.0, 0.35, 0.95), 0.6),
    ((-0.3, 17.2, 7.2), (0.0, 0.35, 0.95), 0.45),
    ((-0.7, 19.9, 4.6), (0.0, 0.35, 0.95), 0.3),
]


def fin_height(s):
    """Fin height (m) along the dorsal line, s = 0 at the neck, 1 at the tail tip. Round 4: one clean
    saw-tooth row on the midline, biggest over the shoulders, tapering to the tail."""
    pts = [(0.0, 4.8), (0.1, 8.8), (0.2, 10.4), (0.3, 9.6), (0.42, 7.5), (0.55, 5.6), (0.68, 4.3), (0.8, 3.1), (0.92, 2.2), (1.0, 1.5)]
    xs, ys = zip(*pts)
    return float(np.interp(s, xs, ys))


FIN_COUNT = 13           # main row, on the midline
FIN_BASE = 1.15          # base length / spacing (over 1 overlaps the bases; round 4 0.95)
FIN_FLANK = (1, 2)    # main fins (by order from the neck) that get a smaller fin each side
FIN_FLANK_H = 0.78      # flank fin height / its main fin
FIN_UP_S = (0.0, 0.12, 0.28, 0.45, 0.62, 1.0)   # where along the line, and how far (degrees) a tooth
FIN_UP_DEG = (0.0, 8.0, 32.0, 30.0, 12.0, 0.0)  # turns up toward the head off square to the back
FIN_FLANK_TILT = 28.0    # degrees each flank fin leans out from the midline
FIN_FLANK_OUT = 2.4      # metres each flank fin stands off the midline
N_BANDS = 7
# round 5: jagged rock slabs instead of round 4's thick tapering teeth (they read as smooth cones in game)
FIN_JAG = 0.06           # ledge size on the front edge / slab height
FIN_JAG2 = 0.07          # how far the second, lower peak on the back edge stands out / slab height
FIN_THICK = (0.10, 0.03, 0.30)   # half thickness = a * base length + b * height + c (round 4 0.2, 0.05, 0.2)
FIN_INNER = 0.78         # inner ring scale: the flat side faces (round 4 0.6: a pyramid)
FIN_TAPER = 0.4          # thickness lost toward the tip (round 4 0.65)
FIN_JITTER = 0.2         # unevenness of the facets (round 4 0.12)
# the crown (garagon_parts.crown_spikes): (design y on the skull, height m, base length m), front to back
CROWN = ((-10.6, 2.1, 2.3), (-9.3, 3.0, 2.9), (-7.9, 4.0, 3.4))   # v2: taller (v1 1.5 / 2.2 / 3.0 read small beside the cheek fans)


# ------------------------------------------------------------------------------------------------
# expand: the full primitive list with the left side mirrored
# ------------------------------------------------------------------------------------------------
def _mirror_prim(prim):
    kind = prim[0]
    if kind == "ell":
        _, c, r, rot = prim
        c = (-c[0], c[1], c[2])
        if rot is not None:
            rot = (rot[0], -rot[1], -rot[2])
        return ("ell", c, r, rot)
    if kind == "cone":
        _, a, b, r1, r2 = prim
        return ("cone", (-a[0], a[1], a[2]), (-b[0], b[1], b[2]), r1, r2)
    raise ValueError(kind)


def _lift_prim(prim, head=False):
    if not head:
        if prim[0] == "ell":
            return ("ell", P(prim[1]), prim[2], prim[3])
        return ("cone", P(prim[1]), P(prim[2]), prim[3], prim[4])
    if prim[0] == "ell":
        r = prim[2]
        rot = prim[3] if prim[3] is not None else (0.0, 0.0, 0.0)
        S = HEAD_SCALE
        return ("ell", PH(prim[1]), (r[0] * S, r[1] * HEAD_YSC * S, r[2] * S), (rot[0] + HEAD_PITCH, rot[1], rot[2]))
    return ("cone", PH(prim[1]), PH(prim[2]), prim[3] * HEAD_SCALE, prim[4] * HEAD_SCALE)


def cuts():
    return [(n, _lift_prim(p, head=True), k) for n, p, k in CUTS]


def paint_volumes(name):
    return [(PH(c, hw), r, rot, soft) for c, r, rot, soft, hw in PAINT[name]]


def eyes_l():
    return [(PH(c), r * HEAD_SCALE) for c, r in EYES_L]


def spine():
    return [(P(p), d, g) for p, d, g in SPINE]


def body_entries():
    out = []
    for name, prim, k, bone, side in BODY:
        prim = _lift_prim(prim, head=bone in HEAD_BONES)
        out.append((name + ("_l" if side == "L" else ""), prim, k, bone))
        if side == "L":
            out.append((name + "_r", _mirror_prim(prim), k, mirror_name(bone)))
    for i, (a, b, c, r1, r2) in enumerate(FINGERS_L):
        rm = 0.5 * (r1 + r2)
        out.append(("finger%d_l" % i, ("cone", a, b, r1, rm), 0.45, "lruka"))
        out.append(("fingertip%d_l" % i, ("cone", b, c, rm, r2), 0.3, "lruka"))
        for nm, p, q, ra, rb in (("finger%d_r" % i, a, b, r1, rm), ("fingertip%d_r" % i, b, c, rm, r2)):
            out.append((nm, ("cone", (-p[0], p[1], p[2]), (-q[0], q[1], q[2]), ra, rb), 0.45 if "tip" not in nm else 0.3, "pruka"))
    for i, (a, b, r1, r2) in enumerate(TOES_L):
        out.append(("toe%d_l" % i, ("cone", a, b, r1, r2), 0.7, "lprsty"))
        out.append(("toe%d_r" % i, ("cone", (-a[0], a[1], a[2]), (-b[0], b[1], b[2]), r1, r2), 0.7, "pprsty"))
    return out
