"""Part definitions for the chupacabra, per LOD.

Upright rest pose; the joints inside it are in chupa_rig.py.
The menace comes from the shapes: gaunt ribs and hip bones, a ridge of tall
swept-back spines, sunken eye sockets, over-long arms with finger claws that
reach below the knee, a long narrow skull with an open jaw full of teeth, a
whip tail and spurred, high-heeled feet.
"""
import math
from mathutils import Vector, Matrix
from chupa_lib import (Builder, R, TIP, loft, fan_piece, disc, surface, frames,
                       ring_point, D2R)

# ---------------------------------------------------------------- rings
TORSO = [  # half rings, ref +Y: rp = front (belly), rn = back
    R((0, 0.000, 0.860), .062, .050, .060, g="pzadek"),   # 0 crotch
    R((0, -0.010, 0.930), .140, .074, .094, g="pzadek"),  # 1 hips
    R((0, -0.015, 1.005), .130, .062, .086, g="pzadek"),  # 2 iliac crest
    R((0, -0.010, 1.100), .082, .046, .068, g="bricho"),  # 3 wasp waist, sucked-in belly
    R((0, 0.000, 1.165), .096, .070, .073, g="zebra"),    # 4 bends at the waist
    R((0, 0.012, 1.235), .118, .104, .082, g="zebra"),    # 5 rib flare
    R((0, 0.016, 1.285), .124, .116, .088, g="zebra", pinch=.20),
    R((0, 0.016, 1.335), .140, .128, .100, g="zebra"),    # 7 rib ridge
    R((0, 0.010, 1.380), .134, .122, .106, g="hrudnik", pinch=.17),
    R((0, 0.000, 1.425), .142, .116, .118, g="hrudnik"),  # 9
    R((0, -0.018, 1.478), .118, .094, .124, g="hrudnik"), # 10 sloped shoulders, high back
    R((0, -0.034, 1.535), .070, .056, .088, g="hrudnik"), # 11
]
NECK = [
    R((0, -0.040, 1.48), .056, .060, .060, g="krk"),
    R((0, -0.022, 1.55), .044, .050, .048, g="krk"),
    R((0, 0.004, 1.61), .041, .050, .044, g="krk"),
    R((0, 0.022, 1.665), .040, .045, .040, g="krk"),
]
HEAD = [  # ref +Z: rp = top, rn = bottom
    R((0, -0.052, 1.700), .034, .034, .034, g="hlava"),
    R((0, 0.000, 1.718), .074, .063, .055, g="hlava"),
    R((0, 0.064, 1.712), .070, .054, .047, g="hlava"),   # eye sockets (dent)
    R((0, 0.130, 1.692), .045, .036, .032, g="hlava"),
    R((0, 0.198, 1.672), .035, .030, .024, g="hlava"),
    R((0, 0.262, 1.652), .026, .024, .019, g="hlava"),
    R((0, 0.322, 1.637), .017, .019, .015, g="hlava"),
]
JAW = [  # closed position; rotated open around JAW_HINGE
    R((0, -0.015, 1.664), .050, .020, .032, g="hlava"),
    R((0, 0.050, 1.654), .042, .014, .032, g="hlava"),
    R((0, 0.140, 1.640), .031, .012, .026, g="hlava"),
    R((0, 0.222, 1.626), .023, .010, .020, g="hlava"),
    R((0, 0.282, 1.616), .015, .008, .014, g="hlava"),
]
JAW_HINGE = Vector((0, -0.010, 1.668))
JAW_OPEN_DEG = 24.0

ARM = [  # full rings, ref +Y: rp = front, rn = back
    R((0.122, 0.000, 1.500), .036, .042, .042, g="pbiceps"),
    R((0.146, 0.006, 1.425), .048, .048, .048, g="pbiceps"),
    R((0.153, 0.000, 1.265), .036, .040, .040, g="pbiceps"),
    R((0.155, -0.006, 1.140), .034, .036, .040, g="pbiceps"),
    R((0.157, -0.009, 1.095), .034, .036, .046, g="ploket"),   # 4 bony elbow
    R((0.162, -0.007, 1.050), .034, .038, .040, g="ploket"),
    R((0.172, -0.004, 0.995), .034, .040, .035, g="ploket"),
    R((0.190, -0.007, 0.885), .022, .026, .024, g="ploket"),
    R((0.196, -0.008, 0.835), .020, .029, .027, g="pruka"),    # 8 wrist
    R((0.202, 0.000, 0.765), .019, .046, .038, g="pruka"),     # long flat palm
    R((0.205, 0.006, 0.712), .016, .046, .034, g="pruka"),     # knuckles
]
FINGERS = [  # knuckle, mid, claw tip
    ((0.205, 0.040, 0.722), (0.208, 0.052, 0.630), (0.200, 0.080, 0.495)),
    ((0.207, 0.010, 0.717), (0.211, 0.016, 0.615), (0.203, 0.044, 0.450)),
    ((0.205, -0.020, 0.722), (0.208, -0.024, 0.635), (0.200, -0.004, 0.505)),
]
THUMB = ((0.187, 0.024, 0.785), (0.167, 0.050, 0.690))

LEG = [  # full rings, ref +Y
    R((0.080, -0.008, 0.985), .055, .074, .080, g="pstehno"),
    R((0.090, 0.012, 0.890), .064, .085, .078, g="pstehno"),
    R((0.110, 0.008, 0.745), .051, .058, .055, g="pstehno"),
    R((0.120, 0.000, 0.650), .044, .051, .046, g="pstehno"),
    R((0.127, -0.006, 0.595), .042, .051, .042, g="pholen"),   # 4 knee
    R((0.136, -0.020, 0.540), .038, .045, .042, g="pholen"),
    R((0.160, -0.044, 0.420), .030, .031, .044, g="pholen"),
    R((0.190, -0.054, 0.290), .022, .024, .030, g="pholen"),
    R((0.206, -0.050, 0.205), .023, .026, .030, g="pchodidlo"),
    R((0.217, -0.022, 0.150), .025, .029, .030, g="pchodidlo"),
]
FOOT_REF = (0.0, 0.6, 0.8)
FOOT = [
    R((0.215, -0.040, 0.200), .025, .030, .030, g="pchodidlo"),
    R((0.222, 0.000, 0.115), .023, .026, .026, g="pchodidlo"),
    R((0.228, 0.065, 0.045), .028, .022, .030, g="pchodidlo"),
    R((0.232, 0.115, 0.036), .030, .018, .020, g="pchodidlo"),
]
TOES = [-0.024, 0.0, 0.024]

TAIL = [
    R((0, -0.075, 0.980), .030, .030, .028, g="bricho"),
    R((0, -0.150, 0.880), .024, .024, .022, g="bricho"),
    R((0, -0.200, 0.720), .017, .017, .016, g="bricho"),
    R((0, -0.220, 0.550), .011, .011, .011, g="bricho"),
    TIP((0, -0.205, 0.390), g="bricho"),
]
TAIL_REF = (0, -1, 0)

# dorsal spine heights by torso ring (back point), tallest across the shoulders
TORSO_SPINES = {1: .040, 2: .050, 3: .060, 5: .085, 6: .105, 7: .125,
                8: .145, 9: .165, 10: .160, 11: .120}
UP_TEETH = [(3.2, .016), (3.75, .046), (4.3, .017), (4.9, .013)]
LO_TEETH = [(1.5, .014), (2.05, .016), (2.55, .034), (3.2, .012)]

LOD = {
    0: dict(torso=(None, 5), neck=(None, 3), head=(None, 6), jaw=(None, 4),
            arm=(None, 6), leg=(None, 6), foot=(None, 6), tail=(None, 2),
            spines=list(TORSO_SPINES), neck_spines=[1, 2], head_spines=[0, 1],
            eye_sides=6, fingers="full", toes="cone", up_teeth=[0, 1, 2, 3],
            lo_teeth=[0, 1, 2, 3], brow=True, cheek=True, ear=True,
            spur=True, knobs=True, foot_cap=True, thumb=True),
    1: dict(torso=([0, 2, 3, 5, 9, 11], 3), neck=([0, 3], 2),
            head=([0, 2, 4, 6], 3), jaw=([0, 4], 2),
            arm=([0, 2, 4, 8, 10], 4), leg=([0, 2, 4, 7, 9], 4),
            foot=([0, 3], 4), tail=([0, 4], 2),
            spines=[6, 8, 10], neck_spines=[1], head_spines=[],
            eye_sides=4, fingers="cone", toes="none", up_teeth=[1],
            lo_teeth=[2], brow=False, cheek=False, ear=True,
            spur=False, knobs=False, foot_cap=True, thumb=False),
    2: dict(torso=([0, 3, 6, 11], 2), neck=([0, 3], 2), head=([0, 2, 6], 2),
            jaw=([0, 4], 2), arm=([0, 2, 4], 3), leg=([0, 4, 9], 3),
            foot=([0, 3], 3), tail=None, spines=[9], neck_spines=[],
            head_spines=[], eye_sides=4, fingers="none", toes="none",
            up_teeth=[], lo_teeth=[], brow=False, cheek=False, ear=False,
            spur=False, knobs=False, foot_cap=False, thumb=False),
}


def band_region(sa, front="belly"):
    if sa > 0.7:
        return front
    if sa < -0.75:
        return "back"
    return "skin"


def torso_region(i, k, amid):
    sa = math.sin(amid * D2R)
    if i < 3 and sa > 0.7:
        return "skin"
    return band_region(sa)


def head_region(i, k, amid):
    sa = math.sin(amid * D2R)
    if i >= 2 and sa < -0.8:
        return "mouth"
    if sa > 0.8:
        return "back"
    return "skin"


def jaw_region(i, k, amid):
    sa = math.sin(amid * D2R)
    if sa > 0.8:
        return "mouth"
    if sa < -0.8:
        return "belly"
    return "skin"


def half_spine(B, name, base, n, d, h, grp, iscale=1.0, on=None):
    """Tall swept dorsal spine on the midline; right half only (2 tris)."""
    base = Vector(base)
    base.x = 0.0
    n = Vector((0, n.y, n.z)).normalized()
    d = Vector((0, d.y, d.z)).normalized()
    L = max(0.028, min(0.075, 0.45 * h))
    w = max(0.010, min(0.026, 0.17 * h))
    p1 = base - d * (L * 0.5) - n * 0.004
    p2 = base + d * (L * 0.5) - n * 0.004
    side = base + Vector((w, 0, 0)) - n * 0.008
    apex = base + n * h + d * (h * 0.35)
    p1.x = p2.x = apex.x = 0.0
    ref = (apex + p1 + p2 + side + Vector((-side.x, side.y, side.z))) / 5.0
    fan_piece(B, name, apex, [p1, side, p2], grp, "spine", closed=False,
              iscale=iscale, ref_pt=ref, flags=("nofire", "spine"), on=on)


def cone(B, name, base_c, tip, r, sides, grp, region, *, ref=(0, 1, 0), rx=None,
         iscale=1.2, flags=(), on=None):
    """Closed-fan cone without a base (claws, spurs, knobs)."""
    base_c = Vector(base_c)
    tip = Vector(tip)
    t = (tip - base_c).normalized()
    rv = Vector(ref)
    v = (rv - rv.dot(t) * t)
    if v.length < 1e-6:
        v = Vector((0, 0, 1)) - t * t.z
    v.normalize()
    u = t.cross(v).normalized()
    rx = r if rx is None else rx
    base = [base_c + u * (rx * math.cos(2 * math.pi * k / sides + 0.3)) +
            v * (r * math.sin(2 * math.pi * k / sides + 0.3)) for k in range(sides)]
    return fan_piece(B, name, tip, base, grp, region, closed=True, iscale=iscale,
                     flags=flags, on=on)


def build_half(lod):
    P = LOD[lod]
    B = Builder()

    # ---------------- torso
    sel, S = P["torso"]
    loft(B, "torso", TORSO, half=True, sides=S, sel=sel, ref=(0, 1, 0),
         cap_start=True, cap_end=True, dome_start=0.3, dome_end=0.35,
         region_fn=torso_region, cap_region="skin")
    tf = frames(TORSO, (0, 1, 0))
    for i in P["spines"]:
        r = TORSO[i]
        b = ring_point(r, tf[i], -90 * D2R)
        n = (b - r["c"]).normalized()
        n = (n + Vector((0, 0, 0.75))).normalized()
        d = -tf[i][0]
        g = r["g"] if r["g"] in ("bricho", "zebra", "hrudnik") else "bricho"
        half_spine(B, f"spine_t{i:02d}", b, n, d, TORSO_SPINES[i], g, on="torso")

    # ---------------- neck
    sel, S = P["neck"]
    loft(B, "neck", NECK, half=True, sides=S, sel=sel, ref=(0, 1, 0),
         region_fn=torso_region)
    nf = frames(NECK, (0, 1, 0))
    for i, h in zip([1, 2], [.075, .06]):
        if i in P["neck_spines"]:
            r = NECK[i]
            b = ring_point(r, nf[i], -90 * D2R)
            n = (b - r["c"]).normalized()
            n = (n + Vector((0, 0, 0.6))).normalized()
            half_spine(B, f"spine_n{i}", b, n, -nf[i][0], h, "krk", on="neck")

    # ---------------- head (skull + upper jaw)
    sel, S = P["head"]
    loft(B, "head", HEAD, half=True, sides=S, sel=sel, ref=(0, 0, 1),
         cap_start=True, cap_end=True, dome_start=0.5, dome_end=0.25,
         region_fn=head_region, iscale=1.7, dents={(2, 30.0): 0.70},
         cap_region="skin")
    hf = frames(HEAD, (0, 0, 1))

    def SF(s, a, sc=1.0):
        return surface(HEAD, (0, 0, 1), s, a, sc)[0]

    # eye: own island, sunk into the dented socket
    has_dent = (sel is None or 2 in sel) and any(abs(-90 + 180 * k / S - 30) < 0.5 for k in range(S + 1))
    r2 = HEAD[2]
    P2 = ring_point(r2, hf[2], 30 * D2R)
    dirv = (P2 - r2["c"])
    depth = 0.86 if has_dent else 1.0
    ec = r2["c"] + dirv * depth
    t = hf[2][0]
    n_e = (dirv.normalized() + t * 0.30).normalized()
    e1 = (t - t.dot(n_e) * n_e).normalized()
    e2 = n_e.cross(e1).normalized()
    th = 16 * D2R
    e1s = (e1 * math.cos(th) - e2 * math.sin(th)).normalized()
    disc(B, "eye", ec + n_e * 0.002, n_e, e1s, 0.024, 0.012, P["eye_sides"],
         "hlava", "eye", bulge=0.005, iscale=4.0, flags=("eye",),
         with_center=(lod < 2))

    if P["brow"]:
        # brow ridge overhanging the socket
        fan_piece(B, "brow", SF(2.35, 40, 1.22), [SF(1.5, 64), SF(2.75, 50), SF(2.1, 82)],
                  "hlava", "skin", closed=True, iscale=1.7)
    if P["ear"]:
        # swept-back pointed ears pinned to the skull
        base = [SF(0.75, 52), SF(1.4, 62), SF(1.05, 80)]
        apex = SF(1.0, 64) + Vector((0.030, -0.090, 0.062))
        fan_piece(B, "ear", apex, base, "hlava", "skin", closed=True, iscale=1.7)
    if P["cheek"]:
        # cheekbone under the eye: keeps the eye sunk between bone
        fan_piece(B, "cheek", SF(2.3, 6, 1.13), [SF(1.6, -12), SF(2.85, -6), SF(2.2, -36)],
                  "hlava", "skin", closed=True, iscale=1.7)
    for i, h in zip([0, 1], [.032, .05]):
        if i in P["head_spines"]:
            b = ring_point(HEAD[i], hf[i], 90 * D2R)
            n = (b - HEAD[i]["c"]).normalized()
            half_spine(B, f"spine_h{i}", b, n, -hf[i][0], h, "hlava")

    def tooth(name, base_pts, inner, direction, L, flags=()):
        f, b = base_pts
        mid = (f + b) * 0.5
        f = mid + (f - mid) * 0.8
        b = mid + (b - mid) * 0.8
        inner = mid + (inner - mid) * 0.8
        apex = mid + direction.normalized() * L
        fan_piece(B, name, apex, [f, b, inner], "hlava", "tooth", closed=True,
                  iscale=2.0, flags=("nofire",) + tuple(flags))

    for k, (s, L) in enumerate(UP_TEETH):
        if k in P["up_teeth"]:
            tooth(f"tooth_u{k}", (SF(s + 0.16, -48), SF(s - 0.16, -48)), SF(s, -72),
                  Vector((0.15, 0.10, -1.0)), L)

    # ---------------- lower jaw (built closed, then opened)
    sel, S = P["jaw"]
    nv0 = len(B.co)
    loft(B, "jaw", JAW, half=True, sides=S, sel=sel, ref=(0, 0, 1),
         cap_start=True, cap_end=True, dome_start=0.3, dome_end=0.3,
         region_fn=jaw_region, iscale=1.7, flags=("jaw",), cap_region="skin")

    def JF(s, a, sc=1.0):
        return surface(JAW, (0, 0, 1), s, a, sc)[0]

    for k, (s, L) in enumerate(LO_TEETH):
        if k in P["lo_teeth"]:
            tooth(f"tooth_l{k}", (JF(s + 0.16, 46), JF(s - 0.16, 46)), JF(s, 74),
                  Vector((0.12, 0.08, 1.0)), L, flags=("jaw",))
    rot = Matrix.Rotation(-JAW_OPEN_DEG * D2R, 3, "X")
    for vi in range(nv0, len(B.co)):
        B.flags[vi].add("jaw")
        B.closed[vi] = B.co[vi].copy()
        B.co[vi] = rot @ (B.co[vi] - JAW_HINGE) + JAW_HINGE
        if abs(B.closed[vi].x) < 1e-9:
            B.co[vi].x = 0.0

    # ---------------- tail
    if P["tail"]:
        sel, S = P["tail"]
        loft(B, "tail", TAIL, half=True, sides=S, sel=sel, ref=TAIL_REF,
             region="back", flags=("nofire",))

    # ---------------- arm (shoulder to knuckles in one loft)
    sel, N = P["arm"]
    extra = None
    if P["fingers"] == "none":
        extra = Vector((0.204, 0.022, 0.510))
    loft(B, "arm", ARM, half=False, sides=N, sel=sel, ref=(0, 1, 0), a0=225,
         cap_start=True, cap_end=(extra is None), dome_start=0.6, dome_end=0.2,
         extra_tip=extra, extra_tip_group="pruka", flip_v=True)
    for k, (K, M, T) in enumerate(FINGERS):
        if P["fingers"] == "full":
            fr = [R(K, .011, .012, .012, g="pruka"), R(M, .0085, .0095, .0095, g="pruka"),
                  TIP(T, g="pruka")]
            loft(B, f"finger{k}", fr, half=False, sides=3, ref=(0, 1, 0), a0=90,
                 region_fn=lambda i, kk, a: "claw" if i >= 1 else "skin",
                 iscale=1.6, flip_v=True)
        elif P["fingers"] == "cone":
            # same islands as the LOD0 fingers, so the painted claws carry over
            loft(B, f"finger{k}", [R(K, .011, .012, .012, g="pruka"), TIP(T, g="pruka")],
                 half=False, sides=3, ref=(0, 1, 0), a0=90, region="claw",
                 iscale=1.6, flip_v=True)
    if P["thumb"]:
        cone(B, "thumb", THUMB[0], THUMB[1], .009, 3, "pruka", "claw", iscale=1.6)
    if P["spur"]:
        cone(B, "elbow_spur", (0.157, -0.043, 1.097), (0.161, -0.110, 1.042), .013, 3,
             "ploket", "bone", iscale=1.4, flags=("nofire",))
        cone(B, "heel_spur", (0.215, -0.062, 0.190), (0.212, -0.125, 0.255), .012, 3,
             "pchodidlo", "bone", iscale=1.4, flags=("nofire",))
    if P["knobs"]:
        # jutting hip bones and shoulder blades
        cone(B, "hip_bone", (0.108, 0.030, 1.000), (0.150, 0.062, 1.045), .020, 3,
             "pzadek", "bone", iscale=1.4, on="torso")
        cone(B, "scapula", (0.068, -0.108, 1.420), (0.092, -0.168, 1.478), .016, 4,
             "hrudnik", "bone", rx=.034, ref=(1, 0, 0), iscale=1.4, on="torso")

    # ---------------- leg + foot + toes
    sel, N = P["leg"]
    loft(B, "leg", LEG, half=False, sides=N, sel=sel, ref=(0, 1, 0), a0=225,
         cap_start=True, dome_start=0.3, flip_v=True)
    sel, N = P["foot"]
    loft(B, "foot", FOOT, half=False, sides=N, sel=sel, ref=FOOT_REF, a0=225,
         cap_end=P["foot_cap"], dome_end=0.25, flip_v=True)
    if P["toes"] == "cone":
        for k, dx in enumerate(TOES):
            K = Vector((0.232 + dx, 0.120, 0.036))
            T = Vector((0.232 + 1.55 * dx, 0.212, 0.002))
            loft(B, f"toe{k}", [R(K, .013, .012, .012, g="pprsty"), TIP(T, g="pprsty")],
                 half=False, sides=3, ref=(0, 0, 1), a0=90, region="claw",
                 iscale=1.4, flip_v=False)
    return B
