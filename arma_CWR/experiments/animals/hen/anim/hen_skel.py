"""The hen's skeleton: joints, parents, weight segments and memory points (pure Python, no bpy).

One source of truth for the model build (art/build_hen.py) and the clip generator (anim/gen_hen_anim.py).

Build space (Blender): metres, x = the hen's left, y = back (she faces -y), z = up, origin on the ground
between the feet. File space (P3D and RTM): (x, z, y), so X = her left, Y up, Z back (she faces -Z).
The rest pose is the standing pose: an identity RTM matrix leaves every bone where the model has it.

Bones: the 25 stock man names (the engine asks for zbran, roura, lruka, pruka and hlava by name) plus four of
the hen's own. l = her left, p = her right (the stock prefix).
"""

STOCK = (
    "pchodidlo", "lchodidlo", "pprsty", "lprsty", "lholen", "pholen", "pstehno", "lstehno",
    "pzadek", "lzadek", "bricho", "zebra", "hrudnik", "krk", "prameno", "lrameno", "hlava",
    "pbiceps", "lbiceps", "ploket", "lloket", "roura", "zbran", "pruka", "lruka",
)
OWN = ("hen_neck2", "hen_beak", "hen_wattle", "hen_tail")
BONES = STOCK + OWN

PARENTS = {
    "bricho": None, "zebra": "bricho", "hrudnik": "zebra", "krk": "hrudnik", "hen_neck2": "krk",
    "hlava": "hen_neck2", "hen_beak": "hlava", "hen_wattle": "hlava",
    "lrameno": "hrudnik", "prameno": "hrudnik", "lbiceps": "lrameno", "pbiceps": "prameno",
    "lloket": "lbiceps", "ploket": "pbiceps", "lruka": "lloket", "pruka": "ploket",
    "lzadek": "bricho", "pzadek": "bricho", "lstehno": "lzadek", "pstehno": "pzadek",
    "lholen": "lstehno", "pholen": "pstehno", "lchodidlo": "lholen", "pchodidlo": "pholen",
    "lprsty": "lchodidlo", "pprsty": "pchodidlo", "zbran": "pruka", "roura": "hrudnik",
    "hen_tail": "bricho",
}

# Joint pivots in build space, left side; the right side is mirrored (x -> -x).
PIV_C = {
    "bricho": (0.0, 0.015, 0.200),      # root: hip centre
    "zebra": (0.0, -0.005, 0.225),
    "hrudnik": (0.0, -0.040, 0.235),
    "krk": (0.0, -0.045, 0.245),        # neck base, deep in the shoulders (the real neck is long)
    "hen_neck2": (0.0, -0.088, 0.300),  # mid neck
    "hlava": (0.0, -0.113, 0.347),      # head joint (top of the neck)
    "hen_beak": (0.0, -0.136, 0.351),   # lower mandible hinge
    "hen_wattle": (0.0, -0.137, 0.344),
    "hen_tail": (0.0, 0.112, 0.262),
    "roura": (0.0, 0.060, 0.290),
}
PIV_L = {
    "lrameno": (0.058, -0.056, 0.262),  # wing root
    "lbiceps": (0.060, -0.052, 0.260),
    "lloket": (0.068, 0.012, 0.252),
    "lruka": (0.064, 0.066, 0.252),
    "lzadek": (0.036, 0.000, 0.180),
    "lstehno": (0.040, -0.005, 0.165),  # knee (inside the plumage); the drumstick hangs from it
    "lholen": (0.040, 0.025, 0.093),    # hock (the backward "knee")
    "lchodidlo": (0.040, -0.008, 0.012),  # foot joint, just over the ground
    "lprsty": (0.040, -0.014, 0.010),   # toe curl pivot
}

# Toes: tips in build space (left foot), from the foot joint. On the ground.
TOES_L = {
    "mid": (0.043, -0.064, 0.0042),
    "inner": (0.023, -0.049, 0.0042),
    "outer": (0.064, -0.051, 0.0042),
    "hind": (0.035, 0.019, 0.0045),
}
TOE_R0 = 0.0040   # toe radius at the base
TOE_R1 = 0.0024   # at the tip


def mirror(p):
    return (-p[0], p[1], p[2])


def mirror_name(n):
    return "p" + n[1:] if n[0] == "l" else n


PIVOTS = dict(PIV_C)
for _n, _p in PIV_L.items():
    PIVOTS[_n] = _p
    PIVOTS[mirror_name(_n)] = mirror(_p)
PIVOTS["zbran"] = (-0.064, 0.066, 0.252)   # rides on the right wing tip

# Segments for skin weights (build space): bone -> (a, b). A vertex is weighted by its distance to these.
SEG_C = {
    "bricho": ((0.0, 0.110, 0.250), (0.0, 0.035, 0.226)),
    "zebra": ((0.0, 0.035, 0.226), (0.0, -0.025, 0.228)),
    "hrudnik": ((0.0, -0.025, 0.228), (0.0, -0.072, 0.252)),
    "krk": ((0.0, -0.062, 0.268), (0.0, -0.090, 0.303)),
    "hen_neck2": ((0.0, -0.090, 0.303), (0.0, -0.110, 0.340)),
    "hlava": ((0.0, -0.116, 0.354), (0.0, -0.140, 0.356)),
    "hen_tail": ((0.0, 0.120, 0.272), (0.0, 0.170, 0.335)),
}
SEG_L = {
    "lstehno": ((0.040, -0.005, 0.165), (0.040, 0.025, 0.093)),
    "lholen": ((0.040, 0.025, 0.093), (0.040, -0.008, 0.012)),
}
SEGS = dict(SEG_C)
for _n, (_a, _b) in SEG_L.items():
    SEGS[_n] = (_a, _b)
    SEGS[mirror_name(_n)] = (mirror(_a), mirror(_b))

# Memory points (build space): name -> (position, [selections it is in]).
MEM = {
    "hen_foot_l": ((0.040, -0.010, 0.0), ["lchodidlo"]),
    "hen_foot_r": ((-0.040, -0.010, 0.0), ["pchodidlo"]),
    "hen_toe_l": ((0.043, -0.064, 0.0), ["lprsty"]),
    "hen_toe_r": ((-0.043, -0.064, 0.0), ["pprsty"]),
    "hen_heel_l": ((0.035, 0.019, 0.0), ["lchodidlo"]),
    "hen_heel_r": ((-0.035, 0.019, 0.0), ["pchodidlo"]),
    "hen_beak": ((0.0, -0.166, 0.347), ["hlava"]),
    "hen_head": ((0.0, -0.122, 0.356), ["hlava"]),
    "hen_eye_l": ((0.0165, -0.129, 0.361), ["hlava"]),
    "hen_eye_r": ((-0.0165, -0.129, 0.361), ["hlava"]),
    "hen_comb": ((0.0, -0.122, 0.396), ["hlava"]),
    "hen_body": ((0.0, 0.010, 0.232), ["zebra"]),
    "hen_tail": ((0.0, 0.180, 0.345), ["hen_tail"]),
    # stock names the engine reads (ManType::InitShape), placed for this body
    "zamerny": ((0.0, -0.060, 0.250), ["hrudnik"]),
    "osa mireni": ((0.0, 0.0, 0.225), ["bricho"]),
    "osa otaceni": ((0.0, -0.045, 0.245), ["hrudnik"]),
    "pilot": ((0.0, -0.129, 0.361), ["hlava"]),
    "granat": ((-0.064, 0.066, 0.252), ["pruka"]),
    "granat2": ((0.064, 0.066, 0.252), ["lruka"]),
    "doplnovani": ((0.0, -0.090, 0.230), ["hrudnik"]),
    "doplnovani2": ((0.0, -0.090, 0.220), ["hrudnik"]),
}
# two-point bones the engine wants (weapon and launcher bones)
MEM_PAIRS = {
    "zbran": [((-0.064, 0.066, 0.252), ["zbran"]), ((-0.064, 0.046, 0.252), ["zbran"])],
    "roura": [((0.0, 0.060, 0.290), ["roura"]), ((0.0, 0.060, 0.300), ["roura"])],
}
# one point per trunk and leg bone (the engine's lean and hit code looks bones up through their points)
MEM_BONEPTS = ["bricho", "zebra", "hrudnik", "krk", "hen_neck2", "hlava", "hen_tail",
               "lstehno", "pstehno", "lholen", "pholen", "lchodidlo", "pchodidlo",
               "lbiceps", "pbiceps", "lloket", "ploket", "lruka", "pruka"]


def to_file(p):
    """Build space (x, y, z) -> file space (x, z, y)."""
    return (p[0], p[2], p[1])


def rest_json(height):
    return {
        "format": "ud-rtm-rest/1",
        "space": "RTM file space: X (her left), Y up, Z (back); the rest pose IS the standing pose",
        "note": "UDHen joints, written from hen_skel.py; not derived from any stock file",
        "height_m": height,
        "root": [round(c, 5) for c in to_file(PIVOTS["bricho"])],
        "pivots": {b: [round(c, 5) for c in to_file(p)] for b, p in PIVOTS.items()},
        "parents": PARENTS,
        "points": {k: [round(c, 5) for c in to_file(v[0])] for k, v in MEM.items()},
    }
