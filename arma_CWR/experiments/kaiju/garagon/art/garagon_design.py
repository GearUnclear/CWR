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


def pivots():
    out = {}
    for k, v in PIVOTS_L.items():
        v = P(v)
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
    ("hump", ("ell", (0.0, 1.8, 29.6), (7.8, 4.8, 5.0), (-32.0, 0.0, 0.0)), 3.0, "hrudnik", "C"),
    ("trap", ("ell", (5.0, -0.8, 31.4), (4.4, 4.0, 3.4), (0.0, -22.0, 0.0)), 2.5, "hrudnik", "L"),
    # ---- neck and head: the neck as wide as the head, the head low and forward
    ("neck", ("cone", (0.0, -0.4, 29.2), (0.0, -6.0, 32.8), 7.2, 5.2), 2.5, "krk", "C"),
    ("throat", ("cone", (0.0, -4.0, 26.4), (0.0, -9.6, 29.4), 5.2, 3.1), 2.0, "krk", "C"),
    ("cranium", ("ell", (0.0, -9.8, 35.6), (4.3, 3.9, 3.1), None), 1.6, "hlava", "C"),
    ("browshelf", ("ell", (0.0, -12.5, 36.7), (3.9, 1.3, 0.95), None), 0.7, "hlava", "C"),
    ("nose", ("ell", (0.0, -14.4, 34.7), (2.0, 1.3, 1.15), None), 0.7, "hlava", "C"),
    ("snout", ("ell", (0.0, -12.1, 33.8), (4.0, 2.6, 2.1), None), 1.2, "hlava", "C"),
    ("bridge", ("cone", (0.0, -12.0, 36.4), (0.0, -14.2, 35.0), 1.4, 1.3), 0.8, "hlava", "C"),
    ("cheek", ("ell", (4.1, -9.8, 33.2), (2.2, 2.8, 2.2), None), 1.0, "hlava", "L"),
    ("masseter", ("ell", (3.7, -7.8, 32.0), (1.8, 2.4, 2.3), None), 1.0, "hlava", "L"),
    ("jaw", ("ell", (0.0, -11.0, 30.5), (4.6, 4.6, 1.9), (17.0, 0.0, 0.0)), 1.0, "ded_jaw", "C"),
    ("chin", ("ell", (0.0, -13.6, 29.5), (2.9, 1.9, 1.4), (17.0, 0.0, 0.0)), 0.8, "ded_jaw", "C"),
    # ---- arms (left; mirrored): high round shoulders, huge forearms, hands forward at hip height
    ("deltoid", ("ell", (9.2, -1.8, 28.4), (4.0, 4.1, 3.8), None), 2.5, "lbiceps", "L"),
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

# subtractions: (name, prim, k)
CUTS = [
    ("mouth", ("ell", (0.0, -12.9, 32.1), (3.3, 4.1, 1.45), (9.0, 0.0, 0.0)), 0.4),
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
    "belly": [((0.0, -2.6, 18.2), (6.0, 6.4, 9.4), None, 1.4),
              ((0.0, -5.0, 25.4), (5.4, 5.6, 4.4), None, 1.3),
              ((0.0, -8.6, 28.2), (3.9, 4.2, 2.4), None, 0.9),
              ((0.0, -11.6, 28.9), (3.2, 3.6, 1.6), (17.0, 0.0, 0.0), 0.6)],
}
EYES_L = [((2.45, -12.0, 35.95), 0.5)]       # eyeball centre, radius

# ------------------------------------------------------------------------------------------------
# the dorsal line for the fins: interior path points, the outward direction, and how far apart the
# two rows stand there
# ------------------------------------------------------------------------------------------------
SPINE = [
    # (interior point, outward direction, half gap between the rows m)
    ((0.0, -3.8, 33.2), (0.0, 0.3, 1.0), 1.0),
    ((0.0, -1.0, 31.8), (0.0, 0.4, 1.0), 1.6),
    ((0.0, 1.6, 30.0), (0.0, 0.6, 1.0), 1.8),
    ((0.0, 4.0, 26.0), (0.0, 0.9, 0.85), 1.6),
    ((0.0, 6.4, 20.6), (0.0, 1.0, 0.55), 1.2),
    ((0.0, 8.6, 16.0), (0.0, 0.9, 0.6), 1.0),
    ((0.0, 11.2, 12.4), (0.0, 0.45, 0.9), 0.8),
    ((0.0, 14.2, 9.6), (0.0, 0.35, 0.95), 0.6),
    ((-0.3, 17.2, 7.2), (0.0, 0.35, 0.95), 0.45),
    ((-0.7, 19.9, 4.6), (0.0, 0.35, 0.95), 0.3),
]


def fin_height(s):
    """Fin height (m) along the dorsal line, s = 0 at the neck, 1 at the tail tip."""
    pts = [(0.0, 4.6), (0.07, 8.4), (0.15, 11.0), (0.27, 9.6), (0.42, 7.2), (0.58, 5.0), (0.74, 3.4), (0.90, 2.2), (1.0, 1.4)]
    xs, ys = zip(*pts)
    return float(np.interp(s, xs, ys))


FINS_PER_ROW = 9
N_BANDS = 7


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


def _lift_prim(prim):
    if prim[0] == "ell":
        return ("ell", P(prim[1]), prim[2], prim[3])
    return ("cone", P(prim[1]), P(prim[2]), prim[3], prim[4])


def cuts():
    return [(n, _lift_prim(p), k) for n, p, k in CUTS]


def paint_volumes(name):
    return [(P(c), r, rot, soft) for c, r, rot, soft in PAINT[name]]


def eyes_l():
    return [(P(c), r) for c, r in EYES_L]


def spine():
    return [(P(p), d, g) for p, d, g in SPINE]


def body_entries():
    out = []
    for name, prim, k, bone, side in BODY:
        prim = _lift_prim(prim)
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
