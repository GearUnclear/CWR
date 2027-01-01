"""Dedushka, candidate A: "The Starved Bear". Iteration round 3 (finishing).

One re-runnable script. Builds the whole model, its textures, the joint file
and the named points from nothing and saves dedushka_a.blend beside this file.

    blender -b --factory-startup -P build.py

Environment:
  DEDU_SCALE=0.25      quick look: every sheet a quarter of its side
  DEDU_BAKE=4          trace the light on every 4th texel (default: side / 512)
  DEDU_ONLY=a,b        repaint only those sheets (the others must be on disk)
  DEDU_GEO=1           geometry only: triangle counts by part and a grey .blend
  DEDU_AREAS=1         print where the texels go and stop
  DEDU_POSE={json}     override entries of POSE (tools/cutouts.py tries many)
The first full run traces light for every sheet and keeps the result in
cache/, keyed on the geometry; a repaint with the same geometry reuses it.

Space: X = creature's right, +Y = forward, +Z = up, origin on the ground
between the feet, 1 unit = 1 m. (The skeleton wants him facing -Y: turn the
object 180 degrees about Z before rigging. dedushka_rest.json is already in
the engine's file space.)

Textures: dedushka_a_<sheet>.png, the sheets of TEXTURE-BUDGET.md: torso
(with the rib gates), armshead, legs_r, legs_l, and furnace: the cavity, the
heart, membranes, backlit skin and the ember edges of the holes. Faces on the
furnace sheet are meant to be drawn fullbright in the engine (face attribute
p3d_face_flags = FACE_NOLIGHT 0x1, point attribute p3d_point_flags =
POINT_NOLIGHT 0x10, the names the cryptid exporter reads); they share no
vertex with lit faces. Vertex groups carry the bone names of SKELETON.md.
"""
import bpy, math, os, sys, random, zlib, json, time, hashlib
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
D2R = math.pi / 180.0
T0 = time.time()
HIDE, FURN, HIDE2 = 0, 1, 2          # build-time hints; assign_sheets() decides the real sheet
# The sheets follow features/texres/TEXTURE-BUDGET.md (final, 2026-11-11):
# four 4096 hide sheets and one 2048 fullbright furnace sheet, PAA DXT1 opaque
# when converted. Name, fullbright, side in texels, island name prefixes.
# Islands built on the furnace sheet stay there whatever their name.
# All painting is done in metres on the surface, so the same script paints
# any size:  set DEDU_SCALE=0.25  for a quick look (1024 hide, 512 furnace).
SCALE = float(os.environ.get("DEDU_SCALE", "1.0"))
SHEETS = [
    ("torso", False, 4096, ("chest_out", "yoke", "hump", "scap_", "spine", "rib_", "stile_", "arch_", "web_", "sinew",
                            "strand", "drip", "tatter")),
    ("furnace", True, 2048, ()),
    ("armshead", False, 4096, ("arm", "foreflap", "digit_", "claw_", "skull", "jaw", "neck", "ear_", "nose", "tag", "fang",
                               "tooth", "tongue", "chin", "cheek", "cord", "jowl", "eye_", "lid_")),
    ("legs_r", False, 4096, ("leg_r", "foot_r", "toe_r", "toeclaw_r", "legflap_r")),
    ("legs_l", False, 4096, ("leg_l", "foot_l", "toe_l", "toeclaw_l", "legflap_l")),
]
# Texels per metre wanted on each part (the budget's table: 192 on the feet,
# 128 on the shins, 96 on thighs, forearms, belly and face, 64 on the torso,
# 32 on what faces the sky; the hands are kept at 128, inside its 1.5 times).
# First prefix that matches. The head parts are built 1.15 times smaller than
# they end up, hence their numbers.
TARGET = [("foot", 192), ("toeclaw", 192), ("toe", 192), ("leg_r_shin", 128), ("leg_l_shin", 128), ("leg_r_sock", 192),
          ("leg_r_pole", 160), ("leg_r_arm", 160), ("leg_r_wire", 160), ("leg_l_iron", 160), ("leg_l_link", 160),
          ("legflap", 72), ("leg", 96),
          ("arm_r_hand", 128), ("arm_l_hand", 128), ("digit", 128), ("claw", 128), ("arm_r_fore", 96), ("arm_l_fore", 96),
          ("armflap", 56), ("foreflap", 72), ("arm", 64),
          ("eye", 165), ("lid", 165), ("skull", 110), ("jaw", 110), ("jowl", 110), ("nose", 120), ("tooth", 135),
          ("fang", 135), ("tongue", 105), ("tag", 135), ("ear", 100), ("cheek", 100), ("chin", 84), ("cord", 84),
          ("neck", 68),
          ("spine_up", 56), ("spine", 96), ("chest_out", 64), ("yoke", 40), ("hump", 32), ("scap", 40), ("rib_", 64),
          ("stile", 64), ("arch", 64), ("web", 56), ("tatter", 56), ("sinew", 56), ("strand", 48), ("drip", 48)]
OVER = 1.3          # never denser than this times the target: a sheet that is too dense shimmers sooner at range


def sheet_size(mat):
    return max(64, int(SHEETS[mat][2] * SCALE))


CHEST_UV = {}


def crc(s):
    return zlib.crc32(s.encode())


# ---------------------------------------------------------------------------
# Builder
# ---------------------------------------------------------------------------
class Builder:
    def __init__(self):
        self.co, self.grp, self.faces = [], [], []
        self.islands = {}
        self.M = Matrix.Identity(4)
        self.mx = False
        self.joints = {}          # named points in world space (joint centres, soles, the furnace point...)

    def joint(self, name, p):
        self.joints[name] = self.xf(p)

    def xf(self, p):
        q = self.M @ Vector(p)
        if self.mx:
            q.x = -q.x
        return q

    def xdir(self, d):
        q = self.M.to_3x3() @ Vector(d)
        if self.mx:
            q.x = -q.x
        return q

    def v(self, p, g):
        assert g is not None
        self.co.append(self.xf(p))
        self.grp.append(g)
        return len(self.co) - 1

    def island(self, name, w, h, mat, weight=1.0):
        self.islands[name] = [max(w, 0.05), max(h, 0.05), mat, weight]

    def f(self, vs, uvs, kind, mat=HIDE, smooth=True, away=None, toward=None,
          out_dir=None, bias=0.0, thin=False, puv=None, pdim=None):
        vs, uvs = list(vs), list(uvs)
        puv = list(puv) if puv else None
        geo = away is not None or toward is not None or out_dir is not None
        if geo:
            pts = [self.co[i] for i in vs]
            n = Vector((0, 0, 0))
            for i in range(len(pts)):
                a, b = pts[i], pts[(i + 1) % len(pts)]
                n.x += (a.y - b.y) * (a.z + b.z)
                n.y += (a.z - b.z) * (a.x + b.x)
                n.z += (a.x - b.x) * (a.y + b.y)
            cen = sum(pts, Vector()) / len(pts)
            if out_dir is not None:
                want = self.xdir(out_dir)
            elif away is not None:
                want = cen - self.xf(away)
            else:
                want = self.xf(toward) - cen
            if n.dot(want) < 0:
                vs.reverse(); uvs.reverse()
                if puv:
                    puv.reverse()
        elif self.mx:
            vs.reverse(); uvs.reverse()
            if puv:
                puv.reverse()
        self.faces.append(dict(v=vs, uv=uvs, kind=kind, mat=mat, smooth=smooth, bias=bias, thin=thin,
                               puv=puv, pdim=pdim))

    def tris(self):
        return sum(len(f["v"]) - 2 for f in self.faces)


def R(c, rx, rp=None, rn=None, g=None):
    rp = rx if rp is None else rp
    return dict(c=Vector(c), rx=rx, rp=rp, rn=rp if rn is None else rn, g=g)


def frames(cs, ref):
    out, n = [], len(cs)
    for i in range(n):
        a, b = cs[max(i - 1, 0)], cs[min(i + 1, n - 1)]
        t = (b - a).normalized()
        v = Vector(ref)
        v = v - v.dot(t) * t
        v.normalize()
        u = v.cross(t).normalized()
        out.append((t, u, v))
    return out


def tube(B, name, rings, sides, kind, g=None, mat=HIDE, a0=0.0, ref=(0, 1, 0),
         cap0=False, cap1=False, dome0=0.35, dome1=0.35, smooth=True, weight=1.0,
         noise=0.0, kind_fn=None, bias=0.0, cap_kind=None, prof=None, parts=None, blend=False):
    """Loft a closed tube through rings. A ring with rx == 0 is a single tip.
    blend: where the bone changes from one ring to the next, the first ring of
    the new bone is the joint loop and is weighted half and half, and the
    loops either side 80/20 (what SKELETON.md asks for)."""
    rnd = random.Random(crc(name))
    cs = [r["c"] for r in rings]
    F = frames(cs, ref)
    L = [0.0]
    for i in range(len(cs) - 1):
        L.append(L[-1] + (cs[i + 1] - cs[i]).length)
    total = max(L[-1], 1e-6)
    body = [r for r in rings if r["rx"] > 1e-6]
    per = sum(2 * math.pi * math.sqrt((r["rx"] ** 2 + ((r["rp"] + r["rn"]) / 2) ** 2) / 2)
              for r in body) / len(body)
    seg = None
    if parts:
        # parts: [(first ring, island name, density factor)]. The tube is cut
        # into islands along its length so each stretch gets its own texel
        # density; the painter still sees one unbroken (u, v) for the whole tube.
        ends = [q[0] for q in parts[1:]] + [len(rings) - 1]
        seg = []
        for (i0, pn, pw), i1 in zip(parts, ends):
            rr_ = [r for r in rings[i0:i1 + 1] if r["rx"] > 1e-6]
            pper = sum(2 * math.pi * math.sqrt((r["rx"] ** 2 + ((r["rp"] + r["rn"]) / 2) ** 2) / 2)
                       for r in rr_) / len(rr_)
            B.island(pn, pper, L[i1] - L[i0], mat, weight * pw)
            seg += [(pn, L[i0], max(L[i1] - L[i0], 1e-6))] * (i1 - i0)
    else:
        B.island(name, per, total, mat, weight)
    grid = []
    gs = [r["g"] or g for r in rings]
    wts = list(gs)
    if blend:
        for i in range(1, len(rings)):
            a, b = gs[i - 1], gs[i]
            if a != b:
                wts[i] = {a: 0.5, b: 0.5}
                if isinstance(wts[i - 1], str):
                    wts[i - 1] = {a: 0.8, b: 0.2}
                if i + 1 < len(rings) and gs[i + 1] == b:
                    wts[i + 1] = {b: 0.8, a: 0.2}
    for i, r in enumerate(rings):
        gg = wts[i]
        if r["rx"] <= 1e-6:
            grid.append([B.v(r["c"], gg)])
            continue
        t, u, v = F[i]
        col = []
        for k in range(sides):
            a = a0 + 2 * math.pi * k / sides
            ca, sa = math.cos(a), math.sin(a)
            rv = r["rp"] if sa >= 0 else r["rn"]
            j = 1.0 + noise * (rnd.random() * 2 - 1)
            if prof:
                j *= prof(i, k, a)
            col.append(B.v(r["c"] + u * (r["rx"] * ca * j) + v * (rv * sa * j), gg))
        grid.append(col)
    for i in range(len(rings) - 1):
        A, C = grid[i], grid[i + 1]
        va, vb = L[i] / total, L[i + 1] / total
        for k in range(sides):
            k1 = (k + 1) % sides
            u0, u1 = k / sides, (k + 1) / sides
            kd = kind_fn(i, k, sides) if kind_fn else kind
            nm, la, lb = name, va, vb
            if seg:
                nm, l0, pl = seg[i]
                la, lb = (L[i] - l0) / pl, (L[i + 1] - l0) / pl
            um = (u0 + u1) / 2
            if len(A) > 1 and len(C) > 1:
                vs_, us_ = [A[k], A[k1], C[k1], C[k]], [(u0, 0), (u1, 0), (u1, 1), (u0, 1)]
            elif len(A) > 1:
                vs_, us_ = [A[k], A[k1], C[0]], [(u0, 0), (u1, 0), (um, 1)]
            elif len(C) > 1:
                vs_, us_ = [A[0], C[k1], C[k]], [(um, 0), (u1, 1), (u0, 1)]
            else:
                continue
            B.f(vs_, [(nm, u, lb if e else la) for u, e in us_], kd, mat, smooth, bias=bias,
                puv=[(u, vb if e else va) for u, e in us_] if seg else None, pdim=(per, total) if seg else None)

    def cap(idx, sign, dome):
        r, col = rings[idx], grid[idx]
        if len(col) < 2:
            return
        t, u, v = F[idx]
        rm = max(r["rx"], r["rp"], r["rn"])
        cn = name + ("_c0" if sign < 0 else "_c1")
        B.island(cn, 2 * rm, 2 * rm, mat, weight)
        ci = B.v(r["c"] + t * (sign * dome * rm), r["g"] or g)
        ck = cap_kind or kind
        for k in range(sides):
            k1 = (k + 1) % sides

            def luv(kk):
                a = a0 + 2 * math.pi * kk / sides
                sa = math.sin(a)
                rv = r["rp"] if sa >= 0 else r["rn"]
                return (cn, 0.5 + 0.5 * math.cos(a) * r["rx"] / rm, 0.5 + 0.5 * sa * rv / rm)
            if sign < 0:
                B.f([ci, col[k1], col[k]], [(cn, .5, .5), luv(k1), luv(k)], ck, mat, smooth, bias=bias)
            else:
                B.f([ci, col[k], col[k1]], [(cn, .5, .5), luv(k), luv(k1)], ck, mat, smooth, bias=bias)
    if cap0:
        cap(0, -1, dome0)
    if cap1:
        cap(len(rings) - 1, +1, dome1)
    return grid


def fringe(B, name, tops, drops, g, kind="flap", mat=HIDE, weight=1.0):
    """Ragged hanging sheet, drawn from both sides."""
    n = len(tops)
    tops = [Vector(p) for p in tops]
    drops = [Vector(d) for d in drops]
    w = sum((tops[i + 1] - tops[i]).length for i in range(n - 1))
    h = max(d.length for d in drops)
    B.island(name, w, h, mat, weight)
    acc = [0.0]
    for i in range(n - 1):
        acc.append(acc[-1] + (tops[i + 1] - tops[i]).length)
    for side in (0, 1):
        vt = [B.v(p, g) for p in tops]
        vb = [B.v(p + d, g) for p, d in zip(tops, drops)]
        for i in range(n - 1):
            u0, u1 = acc[i] / w, acc[i + 1] / w
            v0, v1 = 1 - drops[i].length / h, 1 - drops[i + 1].length / h
            vs = [vt[i], vt[i + 1], vb[i + 1], vb[i]]
            uv = [(name, u0, 1), (name, u1, 1), (name, u1, v1), (name, u0, v0)]
            if side:
                vs.reverse(); uv.reverse()
            B.faces.append(dict(v=vs, uv=uv, kind=kind, mat=mat, smooth=False, bias=0.0))


def ragged(n, rnd, lo, hi):
    """Hem lengths for a torn sheet: runs of long tatters with tears between."""
    out, cur = [], rnd.uniform(lo, hi)
    for i in range(n):
        r = rnd.random()
        if r < 0.22:
            cur = rnd.uniform(0.05, 0.35)
        elif r < 0.6:
            cur = rnd.uniform(lo, hi)
        else:
            cur *= rnd.uniform(0.8, 1.15)
        out.append(cur)
    out[0] = min(out[0], 0.4)
    out[-1] = min(out[-1], 0.4)
    return out


SLITS = []      # (s, lu0, lu1) burnt-through gaps between ribs, for the painter


def cone(B, name, base, tip, r, sides, g, kind, ref=(0, 0, 1), weight=1.0, rz=None):
    base, tip = Vector(base), Vector(tip)
    rr = rz if rz is not None else r
    if abs((tip - base).normalized().dot(Vector(ref))) > 0.9:
        ref = (0, 1, 0)
    tube(B, name, [R(base, r, rr, g=g), R(base * 0.45 + tip * 0.55, r * 0.6, rr * 0.6, g=g),
                   R(tip, 0, g=g)], sides, kind, ref=ref, smooth=False, weight=weight)

def sheet(B, name, tops, drops, g, kind="flap", mat=HIDE, weight=1.0, segs=2, billow=0.3, taper=0.4, fine=True):
    """Hanging hide with body: a few quads deep, folded like a curtain, drawn
    from both sides. fine: a column is added between every two, as long as the
    longer of its neighbours, so the hem is strips with squared ends and
    narrow slits between them, and not a row of paper teeth."""
    rnd = random.Random(crc(name))
    tops = [Vector(p) for p in tops]
    drops = [Vector(d) for d in drops]
    if fine:
        t2, d2 = [], []
        for i in range(len(tops) - 1):
            a, b = drops[i], drops[i + 1]
            t2 += [tops[i], tops[i].lerp(tops[i + 1], 0.5 + rnd.uniform(-0.12, 0.12))]
            d2 += [a, (a if a.length >= b.length else b) * rnd.uniform(0.9, 1.0)]
        tops, drops = t2 + [tops[-1]], d2 + [drops[-1]]
        taper *= 0.5
    n = len(tops)
    w = sum((tops[i + 1] - tops[i]).length for i in range(n - 1))
    h = max(d.length for d in drops)
    B.island(name, w, h, mat, weight)
    acc = [0.0]
    for i in range(n - 1):
        acc.append(acc[-1] + (tops[i + 1] - tops[i]).length)
    ph0 = rnd.uniform(0, 6.28)
    mid = sum(tops, Vector()) / n
    cols = []
    for i in range(n):
        ta = tops[min(i + 1, n - 1)] - tops[max(i - 1, 0)]
        nr = ta.cross(drops[i])
        if nr.length > 1e-9:
            nr.normalize()
        col = []
        for r in range(segs + 1):
            f = r / segs
            fold = math.sin(i * (1.05 if fine else 2.1) + ph0) * f * (1.0 - 0.35 * f)
            curl = -0.5 * f * f
            pinch = (mid - tops[i]) * (taper * f * f)          # the sheet narrows toward its hem
            col.append(tops[i] + drops[i] * f + pinch + nr * (billow * drops[i].length * 0.4 * (fold + curl)))
        cols.append(col)
    for side in (0, 1):
        ids = [[B.v(p, g) for p in col] for col in cols]
        for i in range(n - 1):
            for r in range(segs):
                f0, f1 = r / segs, (r + 1) / segs
                vs = [ids[i][r], ids[i + 1][r], ids[i + 1][r + 1], ids[i][r + 1]]
                uv = [(name, acc[i] / w, 1 - f0 * drops[i].length / h),
                      (name, acc[i + 1] / w, 1 - f0 * drops[i + 1].length / h),
                      (name, acc[i + 1] / w, 1 - f1 * drops[i + 1].length / h),
                      (name, acc[i] / w, 1 - f1 * drops[i].length / h)]
                if side:
                    vs.reverse(); uv.reverse()
                B.faces.append(dict(v=vs, uv=uv, kind=kind, mat=mat, smooth=True, bias=0.0))


def spike(B, name, pts, radii, sides, g, kind, mat=HIDE, ref=(0, 0, 1), weight=1.0, flat=1.0, smooth=True,
          wear=0.0):
    """A curved, tapering horn: claw, tooth or bone spur. Last radius 0 = a point.
    wear > 0 makes it uneven: shorter or longer by chance, and sometimes missing."""
    if wear > 0:
        rnd = random.Random(crc(name))
        if rnd.random() < wear * 0.5:
            return
        sc = rnd.uniform(1.0 - wear, 1.0 + 0.25 * wear)
        p0 = Vector(pts[0])
        lean = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), 0)) * 0.12 * wear
        pts = [p0 + (Vector(q) - p0) * sc + lean * i for i, q in enumerate(pts)]
        radii = [r * (0.8 + 0.2 * sc) for r in radii]
    rings = [R(p, r, r * flat, g=g) for p, r in zip(pts, radii)]
    tube(B, name, rings, sides, kind, g=g, mat=mat, ref=ref, smooth=smooth, weight=weight)


# ---------------------------------------------------------------------------
# The creature
# ---------------------------------------------------------------------------
BETA = 13.0                                    # forward lean of the ribcage
M_CHEST = Matrix.Translation((0, -1.5, 22.5)) @ Matrix.Rotation(-BETA * D2R, 4, "X")
# The pose of the head and shoulders is a table so that many carriages can be
# tried as black cutouts before one is chosen (tools/cutouts.py).
POSE = dict(
    head_pivot=(-0.9, 9.8, 37.2), head_yaw=13.0, head_pitch=-38.0, head_roll=-15.0, head_scale=1.15,
    neck_base=(0.0, 3.2, 36.0), neck_lift=-0.7,
    sh_roll=0.0,              # degrees the shoulder girdle is rolled: > 0 lowers his left shoulder
    sh_drop=0.0,              # metres both shoulder points are lowered (a bear's shoulders slope)
    delt=1.0,                 # scale of the top of the upper arm
    hump_x=0.0, hump_dz=0.0,
)
if os.environ.get("DEDU_POSE"):
    POSE.update(json.loads(os.environ["DEDU_POSE"]))
JAW_HINGE = Vector((0, 1.0, -1.35))
HEAD_PIVOT = HEAD_SCALE = M_HEAD = M_JAW = None


def set_pose(**kw):
    """(Re)compute the head and jaw matrices from POSE."""
    global HEAD_PIVOT, HEAD_SCALE, M_HEAD, M_JAW
    POSE.update(kw)
    HEAD_PIVOT = Vector(POSE["head_pivot"])
    HEAD_SCALE = POSE["head_scale"]
    M_HEAD = (Matrix.Translation(HEAD_PIVOT) @ Matrix.Rotation(POSE["head_yaw"] * D2R, 4, "Z")
              @ Matrix.Rotation(POSE["head_pitch"] * D2R, 4, "X") @ Matrix.Rotation(POSE["head_roll"] * D2R, 4, "Y")
              @ Matrix.Scale(HEAD_SCALE, 4))
    # the jaw is broken off its right hinge: it has dropped, slid to the left and
    # rolled. It hangs slack; it is not held open.
    M_JAW = (M_HEAD @ Matrix.Translation(JAW_HINGE + Vector((-0.75, 0.1, -0.3))) @ Matrix.Rotation(-11 * D2R, 4, "Z")
             @ Matrix.Rotation(-13 * D2R, 4, "X") @ Matrix.Rotation(25 * D2R, 4, "Y"))


set_pose()


def sh_dz(x, z=40.0):
    """How far the rolled shoulder girdle moves a point at x (fading out below the armpit)."""
    f = min(max((z - 12.0) / 16.0, 0.0), 1.0)
    return (x * math.tan(POSE["sh_roll"] * D2R) - POSE["sh_drop"] * min(abs(x) / 8.0, 1.0)) * f


JOINTS = {}         # named joints and points in world space, filled by build_all()
LM = {}             # landmarks in head space, for the painter

# ribcage rows in chest space: s (along the leaning axis), half width, front
# depth, back depth, half angle of the front opening (degrees)
CHEST_ROWS = [
    (0.0, 7.0, 4.4, 3.6, 62), (1.5, 8.2, 5.4, 4.4, 64), (3.5, 8.9, 6.1, 5.0, 64),
    (5.6, 9.1, 6.4, 5.4, 62), (7.8, 8.9, 6.3, 5.6, 58), (9.8, 8.3, 5.9, 5.6, 52),
    (11.5, 7.4, 5.3, 5.5, 44), (13.0, 6.3, 4.6, 5.2, 34), (14.4, 5.0, 3.8, 4.7, 22),
    (15.6, 3.9, 3.0, 4.0, 10), (16.6, 2.8, 2.2, 3.1, 0.0), (17.4, 1.6, 1.3, 2.0, 0.0),
]
NCOL = 30           # columns round the closed part of the barrel
NRIB = 8            # rib pairs
RIB_SP = 1.55       # spacing along the spine
RIB_V0 = 4.9        # the lowest rib where it meets the spine
RIB_V = [RIB_V0 + i * RIB_SP for i in range(NRIB)]
RIB_HW = 0.35       # half width of a rib
RIB_SL = 0.20       # width of the slope from rib to hollow
SLH = 4.2           # how far a rib has dropped by the time it reaches the hinge line
VTOP_EXTRA = 2.4
FURNACE_LIGHTS = [(M_CHEST @ Vector((0, 1.2, 4.2))), (M_CHEST @ Vector((0, 1.6, 9.0)))]
EYES = []           # world positions, filled by head()
SLITS = []          # (v, u0, u1) burnt-through gaps between ribs, for the painter


CEIL_S0 = 11.5


def bend(s):
    """The spine curls forward toward the shoulders."""
    return 0.010 * s * s


def chest_row(s):
    rows = CHEST_ROWS
    if s <= rows[0][0]:
        return rows[0]
    for a, b in zip(rows, rows[1:]):
        if a[0] <= s <= b[0]:
            f = (s - a[0]) / (b[0] - a[0])
            return tuple(a[i] * (1 - f) + b[i] * f for i in range(5))
    return rows[-1]


def cpt(s, th, shrink=0.0):
    """Point on the ribcage wall at height s, angle th from straight ahead."""
    _, rx, ryf, ryb, _ = chest_row(s)
    ry = ryf if math.cos(th) >= 0 else ryb
    return Vector(((rx - shrink) * math.sin(th), (ry - shrink) * math.cos(th) + bend(s), s))


def cp(x, y, s):
    return Vector((x, y + bend(s), s))


CEIL_APEX = cp(0, 1.0, 14.3)


def in_cavity(pw, margin=0.25):
    """True if a world point is inside the hollow of the chest."""
    q = M_CHEST.inverted() @ Vector(pw)
    s = q.z
    if s < 0.3 or s > 14.3:
        return False
    _, rx, ryf, ryb, _ = chest_row(s)
    y = q.y - bend(s)
    ry = ryf if y >= 0 else ryb
    k = 1.0
    if s > CEIL_S0:
        k = max(1.0 - ((s - CEIL_S0) / (14.3 - CEIL_S0)) ** 1.6, 0.0)
    a, b = (rx - 1.2 - margin) * k, (ry - 1.2 - margin) * k
    if a <= 0 or b <= 0:
        return False
    return (q.x / a) ** 2 + (y / b) ** 2 < 1.0


def drop(u):
    """Ribs leave the spine level and slope down toward the flank."""
    return SLH * abs(2 * u - 1) ** 1.5


def s_end(u):
    return 16.6 - 2.0 * abs(2 * u - 1) ** 1.5


def shell_pt(u, s, shrink):
    ph = chest_row(s)[4] * D2R
    return cpt(s, ph + (2 * math.pi - 2 * ph) * u, shrink)


def sm01(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


def gap_pattern(rnd):
    """Which hollows between the ribs still have skin, which are down to a
    membrane the fire shines through, and which have burnt right through."""
    N = NCOL
    st = [["skin"] * N for _ in range(NRIB - 1)]
    mid = (N // 2 - 1, N // 2)
    for i in range(NRIB - 1):
        o = 1.0 - i / (NRIB - 1)
        for side in (0, 1):
            nh = int(round(rnd.uniform(0.6, 1.8) + 2.2 * o))
            nm = rnd.randint(1, 3)
            for q in range(nh + nm):
                st[i][q if side == 0 else N - 1 - q] = "hole" if q < nh else "mem"
        k = 6 + rnd.randint(0, 1)
        while k < N - 7:
            ln = rnd.randint(2, 5)
            if rnd.random() < 0.80 + 0.2 * o:
                for q in range(k, min(k + ln, N - 7)):
                    if q not in mid:
                        st[i][q] = "mem"
                if ln >= 3 and i < 6 and rnd.random() < 0.6:
                    for m in (k + ln // 2 - 1, k + ln // 2):
                        if m not in mid and m < N - 7:
                            st[i][m] = "hole"
            k += ln + rnd.randint(1, 3)
        k = 0
        while k < N:
            if st[i][k] == "hole":
                k0 = k
                while k < N and st[i][k] == "hole":
                    k += 1
                if k0 > 0:
                    st[i][k0] = "wedgeL"
                if k < N and k - 1 > k0:
                    st[i][k - 1] = "wedgeR"
            else:
                k += 1
    return st


def chest(B):
    B.M, B.mx = M_CHEST, False
    N = NCOL
    rnd = random.Random(11)
    rows = []
    for i in range(NRIB):
        rows.append(("c", RIB_V[i] - RIB_HW, 0.0))
        rows.append(("c", RIB_V[i] + RIB_HW, 0.0))
        if i < NRIB - 1:
            rows.append(("t", RIB_V[i] + RIB_HW + RIB_SL, 0.0))
            rows.append(("t", RIB_V[i + 1] - RIB_HW - RIB_SL, 0.0))
    vtop = RIB_V[-1] + RIB_HW
    for f in (0.5, 1.0):
        rows.append(("x", vtop + VTOP_EXTRA * f, f))
    nrow = len(rows)
    rowv = [r[1] for r in rows]
    vmin, vspan = rowv[0], rowv[-1] - rowv[0]
    CHEST_UV["vmin"], CHEST_UV["vspan"] = vmin, vspan

    def s_of(j, u):
        kind, v, f = rows[j]
        if kind == "x":
            st = vtop - drop(u)
            return st + (s_end(u) - st) * f
        return v - drop(u)

    def shr(j, inner):
        kind = rows[j][0]
        if inner:
            return {"c": 1.15, "t": 0.67, "x": 0.95}[kind]
        return 0.42 if kind == "t" else 0.0

    PO = [[shell_pt(k / N, s_of(j, k / N), shr(j, False)) for k in range(N + 1)] for j in range(nrow)]
    def inner_pt(j, u):
        s = s_of(j, u)
        f = min(max((s - CEIL_S0) / (16.6 - CEIL_S0), 0.0), 1.0)
        p = shell_pt(u, CEIL_S0 + (s - CEIL_S0) * 0.45 if s > CEIL_S0 else s, shr(j, True))
        return p.lerp(CEIL_APEX, f ** 1.6 * 0.92)
    PI = [[inner_pt(j, k / N) for k in range(N + 1)] for j in range(nrow)]
    go = [[B.v(p, "chest") for p in r] for r in PO]
    gi = [[B.v(p, "chest") for p in r] for r in PI]
    arc = sum((PO[10][k + 1] - PO[10][k]).length for k in range(N))
    B.island("chest_out", arc, vspan, HIDE, 1.0)
    B.island("cavity", arc * 0.9, vspan, FURN, 1.0)
    B.island("rim", 1.2, 1.0, FURN, 1.0)
    state = gap_pattern(rnd)

    def gap_of(j):
        return j // 4 if (j % 4) in (1, 2, 3) and j // 4 < NRIB - 1 else None

    def lv(j):
        return (rowv[j] - vmin) / vspan

    def cell_state(j, k):
        g = gap_of(j)
        return "skin" if g is None else state[g][k]

    # membrane runs get their own little islands on the furnace sheet
    mem_isl = {}
    for g in range(NRIB - 1):
        k = 0
        q = 0
        while k < N:
            if state[g][k] == "mem":
                k0 = k
                while k < N and state[g][k] == "mem":
                    k += 1
                nm = "mem_%d_%d" % (g, q)
                q += 1
                j0 = 4 * g + 1
                w = sum((PO[j0 + 1][c + 1] - PO[j0 + 1][c]).length for c in range(k0, k))
                B.island(nm, w, 2 * RIB_SL + (RIB_SP - 2 * RIB_HW - 2 * RIB_SL), FURN, 1.0)
                for c in range(k0, k):
                    mem_isl[(g, c)] = (nm, (c - k0) / (k - k0), (c + 1 - k0) / (k - k0))
            else:
                k += 1
        # runs of anything open, for the scorch halo on the hide
        k = 0
        while k < N:
            if state[g][k] != "skin":
                k0 = k
                while k < N and state[g][k] != "skin":
                    k += 1
                SLITS.append(((RIB_V[g] + RIB_V[g + 1]) / 2, k0 / N, k / N))
            else:
                k += 1
    gap_h = RIB_SP - 2 * RIB_HW
    band_lv = {1: (0.0, RIB_SL / gap_h), 2: (RIB_SL / gap_h, 1 - RIB_SL / gap_h), 3: (1 - RIB_SL / gap_h, 1.0)}

    ruv = [("rim", 0, 0), ("rim", 1, 0), ("rim", 1, 1), ("rim", 0, 1)]

    def uvp(nm, r, c):
        return (nm, c / N, lv(r))

    def rim(a, b, cen):
        B.f([go[a[0]][a[1]], go[b[0]][b[1]], gi[b[0]][b[1]], gi[a[0]][a[1]]], ruv, "lip", FURN, toward=cen)

    def wall(cells, ax):
        B.f([go[r][c] for r, c in cells], [uvp("chest_out", r, c) for r, c in cells], "ribskin", HIDE,
            away=ax, bias=0.27)
        B.f([gi[r][c] for r, c in cells], [uvp("cavity", r, c) for r, c in cells], "cavity", FURN, toward=ax)

    for j in range(nrow - 1):
        g = gap_of(j)
        band = j % 4                       # inside a gap: 1 slope, 2 hollow, 3 slope
        for k in range(N):
            stt = "skin" if g is None else state[g][k]
            ax = cp(0, 0, (PO[j][k].z + PO[j + 1][k + 1].z) / 2)
            quad = [(j, k), (j, k + 1), (j + 1, k + 1), (j + 1, k)]
            cen = (PO[j][k] + PO[j + 1][k + 1] + PI[j][k] + PI[j + 1][k + 1]) / 4
            if stt == "hole":
                lf = state[g][k - 1] if k > 0 else "edge"
                rt = state[g][k + 1] if k < N - 1 else "edge"
                if lf != "hole" and not (lf == "wedgeL" and band == 2):
                    rim((j, k), (j + 1, k), cen)
                if rt != "hole" and not (rt == "wedgeR" and band == 2):
                    rim((j, k + 1), (j + 1, k + 1), cen)
                if band == 1:
                    rim((j, k), (j, k + 1), cen)
                if band == 3:
                    rim((j + 1, k), (j + 1, k + 1), cen)
                continue
            if stt in ("wedgeL", "wedgeR") and band == 2:
                # the end of a tear: it runs out to a point at one corner
                hi = (g * 7 + k) % 2 == 0
                if stt == "wedgeL":
                    apex, other = ((j, k), (j + 1, k)) if hi else ((j + 1, k), (j, k))
                    far = [(j, k + 1), (j + 1, k + 1)]
                    nb = state[g][k + 1] if k < N - 1 else "edge"
                    open_nb = nb in ("hole", "wedgeR")
                else:
                    apex, other = ((j, k + 1), (j + 1, k + 1)) if hi else ((j + 1, k + 1), (j, k + 1))
                    far = [(j, k), (j + 1, k)]
                    nb = state[g][k - 1] if k > 0 else "edge"
                    open_nb = nb in ("hole", "wedgeL")
                far_o = far[1] if other[0] == j + 1 else far[0]      # far corner on the closed side
                far_a = far[0] if other[0] == j + 1 else far[1]      # far corner on the row of the apex
                wall([apex, far_o, other], ax)
                c2 = (PO[apex[0]][apex[1]] + PO[far[0][0]][far[0][1]] + PO[far[1][0]][far[1][1]]
                      + PI[apex[0]][apex[1]] + PI[far[0][0]][far[0][1]] + PI[far[1][0]][far[1][1]]) / 6
                rim(apex, far_o, c2)
                rim(apex, far_a, c2)
                if not open_nb:
                    rim(far[0], far[1], c2)
                continue
            if stt == "mem":
                nm, u0, u1 = mem_isl[(g, k)]
                a, b = band_lv[band]
                B.f([go[r][c] for r, c in quad], [(nm, u0, a), (nm, u1, a), (nm, u1, b), (nm, u0, b)], "membrane",
                    FURN, away=ax, thin=True)
                B.f([gi[r][c] for r, c in quad], [uvp("cavity", r, c) for r, c in quad], "cavity", FURN, toward=ax, thin=True)
            else:
                wall(quad, ax)
    # close the shell at the top (hidden under the hump outside, the vault of
    # the furnace inside)
    ao = B.v(cp(0, 0.6, 17.5), "chest")
    ai = B.v(CEIL_APEX + Vector((0, 0, 0.25)), "chest")
    J = nrow - 1
    for k in list(range(N)) + [N]:
        a, b = (k, k + 1) if k < N else (N, 0)
        ua, ub = a / N, (b / N if k < N else 1.0)
        B.f([go[J][a], go[J][b], ao], [("chest_out", ua, 1.0), ("chest_out", ub, 1.0), ("chest_out", (ua + ub) / 2, 1.0)],
            "ribskin", HIDE, away=cp(0, 0, 15.0), bias=0.27)
        B.f([gi[J][a], gi[J][b], ai], [("cavity", ua, 1.0), ("cavity", ub, 1.0), ("cavity", (ua + ub) / 2, 1.0)],
            "cavity", FURN, toward=cp(0, 1.0, 13.0))
    B.f([go[J][0], go[J][N], gi[J][N], gi[J][0]], [("rim", 0, 0), ("rim", 1, 0), ("rim", 1, 1), ("rim", 0, 1)],
        "lip", FURN, out_dir=(0, 0.4, -1))
    # charred lips of the opening, and the costal rim underneath
    for nm, k in (("lip_r", 0), ("lip_l", N)):
        B.island(nm, 0.9, vspan, FURN, 1.0)
        for j in range(nrow - 1):
            if cell_state(j, 0 if k == 0 else N - 1) not in ("skin", "mem"):
                continue
            inside = shell_pt(0.04 if k == 0 else 0.96, s_of(j, 0.04), 0.5)
            B.f([go[j][k], gi[j][k], gi[j + 1][k], go[j + 1][k]],
                [(nm, 0, lv(j)), (nm, 1, lv(j)), (nm, 1, lv(j + 1)), (nm, 0, lv(j + 1))], "lipu", FURN,
                away=inside)
    B.island("lip_b", arc, 1.15, FURN, 0.8)
    for k in range(N):
        B.f([go[0][k], go[0][k + 1], gi[0][k + 1], gi[0][k]],
            [("lip_b", k / N, 0), ("lip_b", (k + 1) / N, 0), ("lip_b", (k + 1) / N, 1), ("lip_b", k / N, 1)],
            "lip", FURN, out_dir=(0, 0, -1))
    # what is left of the diaphragm: thick torn sheets hanging from the costal
    # rim at the back and sides (the front stays open so the view up from the
    # feet goes straight into the furnace)
    down = M_CHEST.to_3x3().inverted() @ Vector((0, 0, -1))
    for nm, k0, k1, lo, hi in (("dia_r", 3, 11, 2.0, 4.6), ("dia_b", 12, 18, 1.2, 3.0), ("dia_l", 20, 27, 2.4, 5.4)):
        tops, drops = [], []
        ks = [k0 + 0.9 * q for q in range(int((k1 - k0) / 0.9) + 1)]
        lens = ragged(len(ks), rnd, lo, hi)
        for kk, ln in zip(ks, lens):
            u = kk / N
            p = shell_pt(u, s_of(0, u), 0.5)
            inw = Vector((-p.x, -(p.y - bend(p.z)), 0)).normalized() * (0.25 * ln)
            tops.append(p)
            drops.append(down * ln + inw)
        sheet(B, nm, tops, drops, "hang1", kind="glowskin", mat=FURN, segs=3, billow=0.35)
    B.joint("hang1", cp(0, -3.0, 0.4))
    B.joint("furnace", cp(0, 5.2, 6.2))
    B.joint("furnace_dir", cp(0, 6.2, 6.2))
    B.joint("hrudnik", cp(0, -(chest_row(4.2)[3] - 0.75), 4.2))
    # a rope of gut that has come down out of the cavity and hangs to the hip
    gp = [cp(-3.0, 2.6, 0.9), cp(-3.5, 3.4, -1.4), cp(-3.0, 3.9, -3.6), cp(-3.6, 3.6, -5.6), cp(-3.1, 3.8, -6.9),
          cp(-2.4, 3.3, -6.2), cp(-2.7, 3.0, -4.0), cp(-2.2, 2.7, -1.8), cp(-2.5, 2.3, 0.6)]
    tube(B, "sinew_gut", [R(p, r, r * 0.8, g="hang1") for p, r in zip(gp, (0.5, 0.75, 0.6, 0.85, 0.8, 0.7, 0.55, 0.7, 0.45))],
         5, "sinew", ref=(0, 1, 0), smooth=True, mat=HIDE2, weight=1.0, noise=0.12)
    # sinew: what the core hangs from
    cc = cp(0.1, 1.2, 6.0)
    for q, (u, sz, sh) in enumerate([(0.30, 10.5, 0.0), (0.72, 9.6, 0.0), (0.42, 5.2, 0.3), (0.60, 4.6, 0.2),
                                      (0.16, 6.4, 0.2), (0.86, 7.2, 0.3), (0.5, 11.2, 0.0)]):
        e = shell_pt(u, sz, 0.9)
        mid = (cc + e) / 2 + Vector((0, 0, -0.9 - sh))
        st = cc + (e - cc).normalized() * 1.5
        tube(B, "sinew%d" % q, [R(st, 0.30, g="chest"), R(mid, 0.15, g="chest"), R(e, 0.28, g="chest")], 4,
             "spine", ref=(0.3, 0.2, 1), smooth=True, weight=0.6, mat=HIDE2)
    # the core: the bear's own heart, gone to clinker and burning. Apex down,
    # a furrow down its front, the stumps of the great vessels on top, and the
    # cord of the aorta it hangs by.
    core = [R(cp(-0.5, 1.5, 2.4), 0, g="chest"), R(cp(-0.4, 1.45, 3.0), 1.0, 0.9), R(cp(-0.2, 1.35, 3.9), 1.9, 1.6),
            R(cp(0.0, 1.25, 5.0), 2.6, 2.2), R(cp(0.15, 1.2, 6.1), 2.95, 2.45), R(cp(0.2, 1.1, 7.1), 2.75, 2.3),
            R(cp(0.15, 1.0, 7.9), 2.05, 1.8), R(cp(0.1, 0.7, 8.6), 1.1, 1.0), R(cp(0, 0.2, 9.8), 0.62, 0.62),
            R(cp(0, -0.9, 12.2), 0.34, 0.34)]

    def heart(i, k, a):
        if 2 <= i <= 6:
            return {3: 0.90, 4: 0.80, 5: 0.93, 9: 0.92, 10: 0.86, 0: 1.06, 7: 1.05}.get(k, 1.0)
        return 1.0
    tube(B, "core", core, 12, "core", g="chest", mat=FURN, noise=0.07, cap1=True, weight=1.5, prof=heart)
    for q, (a, b, r) in enumerate([(cp(-1.0, 1.7, 7.5), cp(-2.0, 2.1, 9.5), 0.78), (cp(1.3, 0.7, 7.5), cp(1.9, 0.2, 9.3), 0.66)]):
        tube(B, "vessel%d" % q, [R(a, r * 1.15, g="chest"), R((a + b) / 2, r, g="chest"), R(b, r * 0.9, g="chest")], 6,
             "core", g="chest", mat=FURN, ref=(0, 1, 0), cap1=True, dome1=-0.6, weight=1.2)
    # tongues of fire standing off it
    for q, (ang, r0, hgt) in enumerate([(20, 2.3, 4.0), (100, 2.0, 5.0), (235, 1.9, 4.4), (305, 2.1, 3.7)]):
        a = ang * D2R
        base = cp(0.15 + r0 * math.cos(a), 1.1 + 0.8 * r0 * math.sin(a), 6.6)
        pts = [base]
        for z in range(1, 5):
            f = z / 4
            pts.append(base + Vector((0.6 * math.sin(q * 1.3 + f * 4.0) * f - 0.3 * r0 * math.cos(a) * f,
                                      0.5 * math.cos(q * 2.1 + f * 3.0) * f - 0.25 * r0 * math.sin(a) * f, hgt * f)))
        tube(B, "flame%d" % q, [R(p, r, r * 0.4, g="chest") for p, r in zip(pts, (0.7, 0.9, 0.62, 0.34, 0.0))], 5,
             "flame", g="chest", mat=FURN, ref=(-math.sin(a), math.cos(a), 0.01), smooth=True, weight=1.0)


LEAF_TEND = [0.34, 0.52, 0.74, 1.0, 1.0, 1.0, 1.0, 1.0]     # floating rib, two false ribs, five true ribs
LEAF_TS = (0.0, 0.18, 0.38, 0.58, 0.78, 1.0)


def leaf(side):
    """Centre lines of one gate leaf in chest space with x > 0 (the left leaf
    is mirrored when it is built). Each rib keeps its barrel curve and swings
    out about the point where it leaves the flank; the lower ribs, which only
    hang from cartilage, have swung furthest."""
    rnd = random.Random(5 if side == "r" else 9)
    w_top, w_bot = (27.0, 62.0) if side == "r" else (15.0, 45.0)
    out = {}
    for i in range(NRIB):
        sh = RIB_V[i] - SLH
        ph = chest_row(sh)[4] * D2R
        H = cpt(sh, ph, 0.55)
        f = (NRIB - 1 - i) / (NRIB - 1)
        om = (w_top + (w_bot - w_top) * f ** 0.8 + rnd.uniform(-3, 3)) * D2R
        tend = LEAF_TEND[i]
        if side == "l" and i == 5:
            tend = 0.44                       # snapped off short
        if side == "r" and i == 0:
            tend = 0.55                       # a long spur
        ts = [t for t in LEAF_TS if t < tend - 0.06] + [tend]
        sag = 0.5 * f
        pts = []
        for t in ts:
            th = ph * (1 - t) + 5 * D2R * t
            s = sh - 1.7 * t + 2.0 * sm01(0.5, 1.0, t) - sag * t * t
            p = cpt(s, th, 0.55)
            dx, dy = p.x - H.x, p.y - H.y
            ca, sa = math.cos(-om), math.sin(-om)
            pts.append(Vector((H.x + dx * ca - dy * sa, H.y + dx * sa + dy * ca, p.z)))
        out[i] = dict(ts=ts, pts=pts, sh=sh, ph=ph, whole=(tend >= 0.999), tend=tend)
        if LEAF_TEND[i] >= 0.999:
            p = cpt(sh - 1.7 + 2.0 - sag, 5 * D2R, 0.55)
            dx, dy = p.x - H.x, p.y - H.y
            out[i]["tip"] = Vector((H.x + dx * ca - dy * sa, H.y + dx * sa + dy * ca, p.z))
    return out


def gate(B, side):
    """One leaf of the split ribcage: the ribs in front of the flank, with the
    half of the breastbone they are still joined to and the cartilage arch
    below it."""
    B.M, B.mx = M_CHEST, (side == "l")
    g = "gate_" + side
    L = leaf(side)
    hinge = sum((cpt(L[i]["sh"], L[i]["ph"], 0.55) for i in range(NRIB)), Vector()) / NRIB
    B.joint("rib_" + side, hinge)
    for i in range(NRIB):
        d = L[i]
        sh, ph = d["sh"], d["ph"]
        pts = [cpt(sh + 0.30, ph + 0.34, 0.6), cpt(sh + 0.12, ph + 0.13, 0.58)] + d["pts"]
        n = len(pts)
        rings = []
        rr = random.Random(crc("ribshape%s%d" % (side, i)))
        for q, p in enumerate(pts):
            f = q / (n - 1)
            j = rr.uniform(0.82, 1.22)
            knob = 1.45 if (d["whole"] and q == n - 2) else 1.0          # where bone meets cartilage
            p = p + Vector((0, 0, rr.uniform(-0.16, 0.16) * (q > 1)))    # no two ribs hang alike
            rings.append(R(p, (0.30 - 0.08 * f) * knob * (2 - j), (0.56 - 0.17 * f) * j * knob,
                           g=("chest" if q < 2 else g)))
        free = not d["whole"] and i not in (1, 2)
        tube(B, "rib_%s%d" % (side, i), rings, 6, "bone", g=g, ref=(0, 0, 1), smooth=True, mat=HIDE2,
             cap1=True, dome1=2.2 if free else 0.3, weight=1.0)
    # the half breastbone: knobbed where each rib joins it
    tips = [L[i]["tip"] for i in range(NRIB - 1, 2, -1)]          # top rib first
    up = (tips[0] - tips[1]).normalized()
    path = [(tips[0] + up * 1.5 + Vector((-0.5, -0.3, 0)), 0.30, 0.24)]
    for q, t in enumerate(tips):
        path.append((t, 0.66, 0.42))
        if q < len(tips) - 1:
            path.append(((t + tips[q + 1]) / 2 + Vector((0.0, 0.08, 0)), 0.50, 0.34))
    dn = (tips[-1] - tips[-2]).normalized()
    path.append((tips[-1] + dn * 1.0 + Vector((0.1, 0.1, 0)), 0.44, 0.3))
    path.append((tips[-1] + dn * 2.3 + Vector((0.5, 0.5, 0)), 0.2, 0.16))
    tube(B, "stile_" + side, [R(p, a, b, g=g) for p, a, b in path], 6, "bone", g=g, ref=(0, 1, 0), smooth=True,
         mat=HIDE2, cap0=True, cap1=True, dome0=1.2, dome1=2.0, noise=0.13)
    # the cartilage arch that carried the false ribs
    e2, e1 = L[2]["pts"][-1], L[1]["pts"][-1]
    a0 = tips[-1] + dn * 0.5
    path = [(a0, 0.40), ((a0 + e2) / 2 + Vector((-0.25, 0.1, -0.35)), 0.36), (e2, 0.40),
            ((e2 + e1) / 2 + Vector((-0.2, 0.1, -0.3)), 0.30), (e1, 0.34),
            (e1 + (e1 - e2).normalized() * 1.3 + Vector((0, 0, -0.4)), 0.14)]
    tube(B, "arch_" + side, [R(p, r, r * 0.8, g=g) for p, r in path], 5, "bone", g=g, ref=(0, 1, 0), smooth=True,
         mat=HIDE2, cap1=True, dome1=2.0, noise=0.05)
    # dried skin still webbed between the ribs near the flank
    webs = ((6, 3), (5, 2), (3, 2), (1, 1)) if side == "r" else ((6, 4), (4, 1), (3, 3), (2, 2), (0, 1))
    for i, qn in webs:
        a, b = L[i]["pts"], L[i + 1]["pts"]
        qn = min(qn, len(a) - 1, len(b) - 1)
        nm = "web_%s%d" % (side, i)
        ln = sum((a[q + 1] - a[q]).length for q in range(qn))
        B.island(nm, ln, RIB_SP, HIDE2, 1.0)
        for sd in (0, 1):
            va = [B.v(p + Vector((0, 0, 0.05)), g) for p in a[:qn + 1]]
            vb = [B.v(p - Vector((0, 0, 0.05)), g) for p in b[:qn + 1]]
            for q in range(qn):
                u0, u1 = q / qn, (q + 1) / qn
                if q < qn - 1:
                    vs = [va[q], va[q + 1], vb[q + 1], vb[q]]
                    uv = [(nm, u0, 0), (nm, u1, 0), (nm, u1, 1), (nm, u0, 1)]
                else:                               # torn end
                    vs = [va[q], va[q + 1], vb[q]] if (i % 2) else [va[q], vb[q + 1], vb[q]]
                    uv = [(nm, u0, 0), (nm, u1, 0 if (i % 2) else 1), (nm, u0, 1)]
                if sd:
                    vs = vs[::-1]; uv = uv[::-1]
                B.faces.append(dict(v=vs, uv=uv, kind="flap", mat=HIDE2, smooth=False, bias=0.0))
    # torn hide still hanging from the ribs
    down = M_CHEST.to_3x3().inverted() @ Vector((0, 0, -1))
    rt = random.Random(70 + (side == "l"))
    spec = ((6, 0, 3, 2.6), (4, 1, 4, 3.6), (2, 0, 3, 2.4), (0, 0, 2, 1.8)) if side == "r" else \
           ((7, 0, 3, 2.0), (5, 0, 2, 3.0), (3, 1, 4, 3.8), (1, 0, 3, 2.6))
    for i, q0, q1, ln in spec:
        pp = L[i]["pts"]
        q1 = min(q1, len(pp) - 1)
        tops, drops = [], []
        for q in range(q0, q1):
            for h in (0.0, 0.5):
                tops.append(pp[q].lerp(pp[q + 1], h) + down * 0.3)
        tops.append(pp[q1] + down * 0.3)
        for z, hl in enumerate(ragged(len(tops), rt, 0.5 * ln, ln)):
            drops.append(down * hl + Vector((rt.uniform(-.15, .15), rt.uniform(-.1, .3), 0)) * hl)
        sheet(B, "tatter_%s%d" % (side, i), tops, drops, g, mat=HIDE2, segs=2, billow=0.4, taper=0.25)
    return L


def strands(B, Lr, Ll):
    """Flesh that has not let go yet, strung between the two halves of the
    breastbone, and a few lengths that have."""
    B.M, B.mx = M_CHEST, False
    down = M_CHEST.to_3x3().inverted() @ Vector((0, 0, -1))

    def tip(L, i, left):
        p = L[i]["tip"].copy()
        if left:
            p.x = -p.x
        return p
    for q, (ir, il, sag, r) in enumerate([(7, 7, 0.7, 0.16), (7, 6, 1.3, 0.12), (6, 6, 1.6, 0.14), (5, 6, 2.6, 0.10)]):
        a, b = tip(Lr, ir, False), tip(Ll, il, True)
        if q == 1:
            a = (a + tip(Lr, 6, False)) / 2
        pts = [a, a * 0.75 + b * 0.25 + down * sag * 0.7, (a + b) / 2 + down * sag,
               a * 0.25 + b * 0.75 + down * sag * 0.7, b]
        tube(B, "strand%d" % q, [R(p, r * (1.7 if z in (0, 4) else 1.0), g="chest") for z, p in enumerate(pts)], 4,
             "sinew", g="chest", ref=(0, 1, 0), smooth=True, mat=HIDE2, weight=0.8)
    for q, (L, i, left, ln) in enumerate([(Lr, 4, False, 3.4), (Ll, 3, True, 4.4), (Lr, 3, False, 2.2)]):
        a = tip(L, i, left)
        pts = [a, a + down * ln * 0.5 + Vector((0.15, 0.1, 0)), a + down * ln]
        tube(B, "drip%d" % q, [R(p, r, g="chest") for p, r in zip(pts, (0.2, 0.11, 0.0))], 4, "sinew",
             g="gate_l" if left else "gate_r", ref=(0, 1, 0), smooth=True, mat=HIDE2, weight=0.8)


def spine(B):
    B.M, B.mx = Matrix.Identity(4), False
    rings = [R((0, -2.6, 12.9), 0, g="pelvis"),
             R((0, -2.6, 13.8), 3.0, 2.0, 2.2, g="pelvis"),
             R((0, -2.6, 15.2), 4.7, 2.3, 2.8, g="pelvis"),
             R((0, -2.7, 16.8), 5.3, 1.9, 3.0, g="pelvis"),
             R((0, -2.9, 18.2), 6.1, 1.3, 2.6, g="pelvis"),      # the wings of the hip
             R((0, -3.0, 18.9), 3.4, 1.2, 2.3, g="pelvis"),
             R((0, -3.0, 19.5), 2.5, 1.5, 2.1, g="spine"),
             R((0, -3.0, 20.1), 2.2, 1.5, 2.7, g="spine"),
             R((0, -3.05, 20.8), 2.05, 1.4, 2.0, g="spine"),
             R((0, -3.1, 21.5), 2.0, 1.35, 2.6, g="spine"),
             R((0, -3.15, 22.2), 1.9, 1.3, 1.9, g="spine")]
    n_low = len(rings)
    s, big = 0.5, True
    while s < 15.2:
        f = min(s / 5.0, 1.0)
        r = (1.9 - 0.55 * f) if big else (1.35 - 0.5 * f)
        ryb = chest_row(s)[3]
        rings.append(R(M_CHEST @ cp(0, -(ryb - 0.75), s), r * 1.1, r * 0.9, r, g="spine" if s < 4.2 else "chest"))
        s += 0.6 if big else 0.8
        big = not big
    rings.append(R(M_CHEST @ cp(0, -2.6, 15.8), 0, g="chest"))

    def kf(i, k, n):
        a = math.pi / 10 + 2 * math.pi * (k + 0.5) / n
        if i < n_low - 1 or math.sin(a) < -0.25:
            return "fur"
        return "spine"
    tube(B, "spine", rings, 10, "fur", ref=(0, 1, 0), a0=math.pi / 10, kind_fn=kf, noise=0.04,
         bias=0.16, blend=True, parts=[(0, "spine", 1.0), (n_low - 1, "spine_up", 1.0)])
    B.joint("bricho", (0, -2.8, 17.4))
    B.joint("zebra", (0, -3.0, 19.5))


def yoke(B):
    """Shoulders and hump. A bear has no collar bones: the shoulders slope
    steeply from a narrow hump to the shoulder points, and the shoulder blades
    lie on the back either side of the spine."""
    B.M, B.mx = Matrix.Identity(4), False
    rows = [(10.4, 2.9, 31.3, 1.5, 1.5, 1.5), (9.5, 2.8, 32.5, 2.2, 2.0, 2.2),
            (7.6, 2.3, 34.0, 2.6, 2.1, 2.4), (5.2, 1.6, 35.4, 3.0, 2.2, 2.2),
            (2.6, 1.0, 36.4, 3.4, 2.4, 1.9)]
    def gy(q, sd):
        return "scap_" + sd if q < 2 else "chest"
    rings = [R((-x, y, z - 0.5 + sh_dz(-x)), a, b, c, g=gy(q, "l")) for q, (x, y, z, a, b, c) in enumerate(rows)]
    rings.append(R((-0.2, 0.8, 36.8), 3.6, 2.5, 1.7, g="chest"))
    rings += [R((x, y, z + sh_dz(x)), a, b, c, g=gy(q, "r")) for q, (x, y, z, a, b, c) in reversed(list(enumerate(rows)))]
    tube(B, "yoke", rings, 16, "fur", ref=(0, 0, 1), a0=math.pi / 16 - math.pi / 2,
         cap0=True, cap1=True, noise=0.04, bias=0.04, blend=True)
    for sd, sx in (("l", -1), ("r", 1)):
        B.joint("rameno_" + sd, (sx * 6.4, 1.9, 34.2 + sh_dz(sx * 6.4)))
    hump = [((0, -4.3, 29.6), 1.2, 0.5, 0.5), ((0, -3.9, 31.6), 2.6, 1.2, 0.7), ((0, -3.0, 33.8), 3.6, 2.0, 0.8),
            ((-0.2, -1.5, 35.9), 4.1, 2.5, 0.9), ((-0.2, 0.3, 37.3), 3.9, 2.4, 1.0), ((-0.1, 2.0, 37.9), 3.4, 2.0, 1.2),
            ((0, 3.4, 37.8), 3.0, 1.6, 1.4)]
    hx, hz = POSE["hump_x"], POSE["hump_dz"]
    hump = [((c[0] + hx * min(q / 3.0, 1.0), c[1], c[2] + hz * min(q / 3.0, 1.0)), a, b, d)
            for q, (c, a, b, d) in enumerate(hump)]
    tube(B, "hump", [R(c, a, b, d, g="chest") for c, a, b, d in hump], 12, "fur", ref=(0, -1, 1),
         a0=math.pi / 12, cap0=True, cap1=True, dome0=0.8, dome1=0.3, noise=0.05, bias=-0.04)
    for sx, nm, dz in ((1, "scap_r", 0.0), (-1, "scap_l", -0.6)):
        pts = [((4.6, -5.2, 28.4 + dz), 0.4, 0.45, 0.3), ((5.5, -4.9, 30.2 + dz), 1.5, 0.6, 0.5),
               ((6.5, -3.7, 32.3 + dz), 2.4, 0.7, 0.6), ((7.4, -1.9, 33.9 + dz), 2.3, 0.7, 0.6),
               ((8.1, -0.2, 34.6 + dz), 1.4, 0.55, 0.5)]
        tube(B, nm, [R((sx * x, y, z + sh_dz(sx * x)), a, b, c, g=nm) for (x, y, z), a, b, c in pts], 8, "fur",
             ref=(0, -1, 0.25), cap0=True, cap1=True, dome0=1.2, dome1=0.6, noise=0.03, bias=0.16)


def neck(B):
    B.M, B.mx = Matrix.Identity(4), False
    hp = HEAD_PIVOT
    nb = Vector(POSE["neck_base"])
    back = (M_HEAD.to_3x3() @ Vector((0, -1, 0))).normalized()
    ctl = (nb + hp) / 2 + Vector((0, 0, 0.6 + POSE["neck_lift"])) + back * 0.8
    rad = [(3.9, 3.0, 2.6), (3.6, 2.9, 2.9), (3.2, 2.7, 2.9), (2.9, 2.5, 2.7), (2.65, 2.35, 2.45)]

    def at(t):
        p = nb * (1 - t) ** 2 + ctl * 2 * t * (1 - t) + hp * t * t
        f = t * 4
        i = min(int(f), 3)
        a, b = rad[i], rad[i + 1]
        return p, tuple(a[j] + (b[j] - a[j]) * (f - i) for j in range(3))
    rings = []
    for q in range(7):
        p, (a, b, c) = at(q / 6)
        rings.append(R(p, a, b, c, g="neck" if q < 6 else "head"))
    tube(B, "neck", rings, 14, "fur", ref=(0, 0, 1), a0=-math.pi / 2, noise=0.03, bias=0.06, mat=HIDE2,
         weight=1.0, blend=True)
    B.joint("krk", tuple(nb))
    B.joint("hang2", tuple(at(0.3)[0] - Vector((0, 0, 2.6))))
    # the dewlap: slack skin hanging under the neck, lit from behind by the furnace
    rnd = random.Random(21)
    tops, drops = [], []
    for q in range(8):
        p, (a, b, c) = at(0.12 + 0.8 * q / 7)
        tops.append(p - Vector((0, 0, c * 0.8)) + Vector((0.1 * math.sin(q * 1.7), 0, 0)))
        ln = [0.6, 2.0, 2.8, 3.2, 2.6, 2.9, 1.8, 0.5][q] * rnd.uniform(0.9, 1.1)
        drops.append(Vector((rnd.uniform(-.2, .2), rnd.uniform(-.2, .3), -ln)))
    sheet(B, "beard", tops, drops, "hang2", kind="glowskin", weight=1.2, mat=FURN, segs=3, billow=0.5, fine=False)


# The skull: base rings (y along the head, height of the centre, half width,
# radius up, radius down), then the landmarks of a bear's skull as bumps and
# hollows on top of that: (y, spread in y, angle up from under the jaw in
# degrees, spread, amount, which side).
SK_BASE = [(-2.7, 0.35, 1.3, 1.5, 1.1), (-1.8, 0.50, 2.2, 2.3, 1.5), (-0.6, 0.60, 2.75, 2.7, 1.65),
           (0.6, 0.55, 3.0, 2.75, 1.65), (1.6, 0.40, 3.0, 2.5, 1.55), (2.5, 0.12, 2.55, 2.1, 1.42),
           (3.3, -0.14, 2.0, 1.68, 1.32), (4.2, -0.30, 1.80, 1.50, 1.24), (5.1, -0.42, 1.74, 1.42, 1.17),
           (6.0, -0.52, 1.68, 1.32, 1.1), (6.6, -0.60, 1.52, 1.14, 0.98)]
SK_Y = [-2.7, -2.0, -1.2, -0.4, 0.35, 1.0, 1.6, 2.1, 2.55, 2.95, 3.4, 3.95, 4.55, 5.15, 5.7, 6.2, 6.6]
SK_FEAT = [
    (-0.2, 1.6, 90, 15, 0.10, "b"),       # the crest down the top of the skull
    (0.5, 0.9, 50, 17, -0.12, "b"),       # temples sunk: the jaw muscles have wasted
    (1.55, 0.8, 4, 14, 0.13, "b"),        # cheek arches
    (2.5, 0.38, 56, 14, 0.15, "b"),       # brow
    (3.25, 0.45, 90, 26, -0.10, "b"),     # the dish between the eyes
    (3.2, 0.6, -8, 17, -0.11, "b"),       # hollow cheeks under the arch
    (4.7, 1.2, 90, 20, 0.05, "b"),        # the bridge of the nose
    (5.3, 0.9, -30, 13, 0.07, "l"),       # the upper lip, where there still is one
    (2.3, 0.7, -14, 12, -0.10, "r"),      # right: the cheek muscle has rotted out from under the arch
    (1.1, 0.7, 42, 14, -0.07, "r"),       # and the temple behind the eye
]
HEAD_NS = 20


def sk_base(y):
    t = SK_BASE
    if y <= t[0][0]:
        return t[0][1:]
    for a, b in zip(t, t[1:]):
        if a[0] <= y <= b[0]:
            f = (y - a[0]) / (b[0] - a[0])
            return tuple(a[i] * (1 - f) + b[i] * f for i in range(1, 5))
    return t[-1][1:]


def rot_base(hl):
    """Where the hide has gone from the right of the face (> 0 inside), in head
    space, before the ragged edge is added. The modeller sinks the surface by
    the thickness of the hide here and the painter shows bone."""
    hl = np.asarray(hl, np.float32).reshape(-1, 3)
    la = 1 - np.linalg.norm((hl - np.array([1.85, 2.15, 0.5], np.float32)) * np.array([1.0, 0.72, 0.8], np.float32),
                            axis=1) / 1.3
    a, b = np.array([1.85, 3.0, -1.05], np.float32), np.array([1.3, 6.2, -1.45], np.float32)
    ab = b - a
    t = np.clip(((hl - a) @ ab) / (ab @ ab), 0, 1)
    db = np.linalg.norm(hl - (a + t[:, None] * ab), axis=1)
    lb = 1 - db / (0.78 - 0.25 * t)
    return np.where(hl[:, 0] > 0.2, np.maximum(la, lb), -1.0)


def row_x(y):
    """Half width of the upper tooth row at y."""
    return 1.42 + 0.2 * max(5.0 - y, 0.0)


def row_z(y):
    return -1.38 - 0.08 * (y - 3.3)


def molar(B, name, base, tip, r, flat, g, sides=4):
    """A cheek tooth: a worn block, not a cone."""
    base, tip = Vector(base), Vector(tip)
    rnd = random.Random(crc(name))
    if rnd.random() < 0.14:
        return                                   # lost
    tip = base + (tip - base) * rnd.uniform(0.7, 1.1)
    pts = [base, base.lerp(tip, 0.55), base.lerp(tip, 0.9), tip]
    rr = [r * 0.92, r * 1.08, r * 0.74, 0.0]
    tube(B, name, [R(p, q, q * flat, g=g) for p, q in zip(pts, rr)], sides, "tooth", g=g, mat=HIDE2,
         ref=(1, 0, 0), smooth=True, weight=1.3, a0=math.pi / 4)


def head(B):
    """A real bear's skull under mangy hide: narrow braincase with a crest,
    wide cheek arches, small eyes set deep under the brow, a long heavy muzzle.
    The ears are wrecked (one lies back, torn; the other is a stump). On its
    right the hide has gone: the surface is sunk to the bone, the socket is a
    hole, the cheek arch stands clear. The lower jaw is off its hinge."""
    B.M, B.mx = M_HEAD, False
    NS = HEAD_NS
    skull = []
    for y in SK_Y:
        zc, rx, rp, rn = sk_base(y)
        skull.append(R((0, y, zc), rx, rp, rn))

    def phi_side(a):
        d = math.degrees(a)
        return (d, "l") if d <= 90 else (180 - d, "r")

    def prof(i, k, a):
        ph, sd = phi_side(a)
        y = SK_Y[i]
        m = 1.0
        for (y0, sy, p0, sp, amp, who) in SK_FEAT:
            if who != "b" and who != sd:
                continue
            m += amp * math.exp(-0.5 * ((y - y0) / sy) ** 2 - 0.5 * ((ph - p0) / sp) ** 2)
        return m

    i_mouth = next(i for i, y in enumerate(SK_Y) if y >= 1.5)

    def kf(i, k, n):
        a = -math.pi / 2 + 2 * math.pi * (k + 0.5) / n
        return "mouth" if (i >= i_mouth and math.sin(a) < -0.55) else "fur"
    grid = tube(B, "skull", skull, NS, "fur", g="head", ref=(0, 0, 1), a0=-math.pi / 2, cap0=True,
                cap1=True, dome0=0.45, dome1=0.3, kind_fn=kf, weight=1.6, noise=0.0, bias=0.05, mat=HIDE2,
                prof=prof)
    Minv = M_HEAD.inverted()

    def push(i, depth):
        hl = Minv @ B.co[i]
        c = Vector((0, hl.y, sk_base(hl.y)[0]))
        B.co[i] = M_HEAD @ (hl + (c - hl).normalized() * depth)
    # right: sink the surface to the bone where the hide has gone
    for row in grid:
        for i in row:
            hl = Minv @ B.co[i]
            rb = float(rot_base(hl)[0])
            if rb > 0.0:
                push(i, 0.24 * min(rb / 0.3, 1.0))
    # the orbits: the left a shallow pit with the eye in it, the right an empty hole
    i_eye = SK_Y.index(2.95)
    kL, kR = 7, NS - 7
    push(grid[i_eye][kL], 0.20)
    push(grid[i_eye][kR], 0.62)
    push(grid[i_eye][kR + 1], 0.16)
    push(grid[i_eye + 1][kR], 0.12)
    tube(B, "nose", [R((0, 6.45, -0.14), 1.06, 0.56, 0.62), R((0, 6.85, -0.16), 1.1, 0.62, 0.72),
                     R((0, 7.2, -0.24), 1.04, 0.58, 0.76), R((0, 7.46, -0.44), 0.76, 0.4, 0.58)], 10, "nose", g="head",
         ref=(0, 0, 1), a0=-math.pi / 2, cap1=True, dome1=0.3, mat=HIDE2, weight=1.6,
         prof=lambda i, k, a: (0.86 if (i >= 2 and k in (0, 5)) else 1.0))
    # eyes: small, an animal's, on the lit head sheet. Nothing here glows but
    # the furnace. The left is clouded and rolled, under a swollen upper lid,
    # with the lower lid slipped. The right has collapsed at the bottom of its hole.
    for sx, k in ((-1, kL), (1, kR)):
        pit = Minv @ B.co[grid[i_eye][k]]
        n = Vector((sx * 0.66, 0.6, 0.38)).normalized()
        e1 = Vector((0, 0, 1)).cross(n).normalized()
        e2 = n.cross(e1)
        nm = "eye_" + ("r" if sx > 0 else "l")
        rad = 0.25 if sx < 0 else 0.30
        c = pit + n * (0.05 if sx < 0 else 0.10)
        LM["E_R" if sx > 0 else "E_L"] = np.array(c, np.float32)
        B.island(nm, 0.8, 0.8, HIDE2, 4.0)
        bulge = 0.13 if sx < 0 else -0.05
        ci = B.v(c + n * (0.02 + bulge), "head")
        r1 = [B.v(c + n * (0.02 + bulge * 0.72) + (e1 * math.cos(q * math.pi / 4) + e2 * math.sin(q * math.pi / 4)) * rad * 0.55,
                  "head") for q in range(8)]
        r2 = [B.v(c + n * 0.0 + (e1 * math.cos(q * math.pi / 4) + e2 * math.sin(q * math.pi / 4)) * rad * 1.15,
                  "head") for q in range(8)]

        def euv(q, r):
            return (nm, .5 + .5 * r * math.cos(q * math.pi / 4), .5 + .5 * r * math.sin(q * math.pi / 4))
        for q in range(8):
            q1 = (q + 1) % 8
            B.f([ci, r1[q], r1[q1]], [(nm, .5, .5), euv(q, .5), euv(q1, .5)], "eyeball", HIDE2, out_dir=n)
            B.f([r1[q], r2[q], r2[q1], r1[q1]], [euv(q, .5), euv(q, 1), euv(q1, 1), euv(q1, .5)], "eyeball", HIDE2,
                out_dir=n)
        EYES.append(M_HEAD @ c)
        if sx < 0:
            # lids as folds of skin: (name, arc in degrees, how far the free edge
            # stands off, how far it droops)
            for ln, a0_, a1_, lift, droop in (("lid_lu", 8, 172, 0.15, -0.10), ("lid_ll", 196, 344, 0.10, 0.20)):
                B.island(ln, 0.9, 0.3, HIDE2, 3.0)
                oo, ii = [], []
                for q in range(6):
                    t = (a0_ + (a1_ - a0_) * q / 5) * D2R
                    d = e1 * math.cos(t) + e2 * math.sin(t)
                    edge = math.sin(math.pi * q / 5)
                    oo.append(B.v(c + d * rad * 1.75 - n * 0.06, "head"))
                    ii.append(B.v(c + d * rad * (1.0 - 0.25 * edge) + n * lift * (0.4 + 0.6 * edge)
                                  - e2 * droop * edge, "head"))
                for q in range(5):
                    B.f([oo[q], oo[q + 1], ii[q + 1], ii[q]],
                        [(ln, q / 5, 1), (ln, (q + 1) / 5, 1), (ln, (q + 1) / 5, 0), (ln, q / 5, 0)], "lid", HIDE2,
                        out_dir=n)
    # ears. Left: torn, lying flat back against the skull. Right: a stump.
    c = Vector((-2.0, -0.7, 2.25))
    d = Vector((-0.5, -0.82, 0.22)).normalized()
    tube(B, "ear_l", [R(c - d * 0.35, 0.72, 0.24), R(c + d * 0.45, 0.86, 0.15), R(c + d * 1.0, 0.62, 0.11),
                      R(c + d * 1.35 + Vector((0, 0, 0.2)), 0.25, 0.08)], 8, "ear", g="head", ref=(-0.75, 0.3, 0.6),
         cap1=True, dome1=0.4, weight=1.5, noise=0.16, mat=HIDE2)
    c2 = Vector((1.95, -0.7, 2.3))
    up = Vector((0.6, -0.3, 0.75)).normalized()
    tube(B, "ear_r", [R(c2 - up * 0.3, 0.55, 0.3), R(c2 + up * 0.03, 0.42, 0.16), R(c2 + up * 0.16, 0.2, 0.06)], 7,
         "ear", g="head", ref=(0.45, 1, 0), cap1=True, dome1=0.3, weight=1.5, noise=0.32, mat=HIDE2)
    # ear tag from the station, through what is left of the left ear
    ct = c + d * 0.75 + Vector((-0.25, 0.1, -0.1))
    B.island("tag", 1.0, 1.5, HIDE2, 2.0)
    pts = [ct + Vector((-0.2, -0.38, 0.05)), ct + Vector((0.12, 0.42, 0.0)),
           ct + Vector((-0.2, 0.5, -1.4)), ct + Vector((-0.55, -0.3, -1.3))]
    for side in (0, 1):
        ids = [B.v(p, "head") for p in pts]
        uv = [("tag", 0, 1), ("tag", 1, 1), ("tag", 1, 0), ("tag", 0, 0)]
        if side:
            ids.reverse(); uv.reverse()
        else:
            uv = [(n_, 1 - a, b) for n_, a, b in uv]
        B.faces.append(dict(v=ids, uv=uv, kind="tag", mat=HIDE2, smooth=False, bias=0))
    # throat: the furnace light coming up the gullet, deep in
    B.island("throat", 2.2, 1.5, FURN, 1.0)
    tc = Vector((0, 0.9, -1.15))
    ci = B.v(tc + Vector((0, -0.7, 0.1)), "head")
    ids = [B.v(tc + Vector((1.35 * math.cos(a), 0, 0.6 * math.sin(a) - 0.1)), "head")
           for a in [2 * math.pi * q / 8 for q in range(8)]]
    for q in range(8):
        q1 = (q + 1) % 8
        a, b = 2 * math.pi * q / 8, 2 * math.pi * q1 / 8
        B.f([ci, ids[q], ids[q1]],
            [("throat", .5, .5), ("throat", .5 + .5 * math.cos(a), .5 + .5 * math.sin(a)),
             ("throat", .5 + .5 * math.cos(b), .5 + .5 * math.sin(b))], "throat", FURN,
            out_dir=(0, 1, -0.3))
    # upper teeth as a bear has them: stout curved canines, small incisors, a
    # gap, small premolars, the carnassial, broad low molars. The cheek teeth
    # are worn blocks.
    cheek = [(5.0, 0.14, 0.24, 1.0), (4.55, 0.16, 0.28, 1.0), (4.0, 0.30, 0.50, 0.5), (3.4, 0.31, 0.36, 0.65),
             (2.8, 0.27, 0.28, 0.65)]
    for sx in (1, -1):
        sd = "r" if sx > 0 else "l"
        x = sx * 1.22
        fl_ = 1.12 if sx > 0 else 1.0              # the bared one shows its root
        spike(B, "fang_u" + sd, [(x, 6.05, -1.38), (x + sx * 0.05, 6.15, -1.95 * fl_), (x + sx * 0.05, 6.1, -2.4 * fl_),
                                  (x + sx * 0.02, 5.92, -2.78 * fl_)], [0.37, 0.32, 0.20, 0.0], 6, "head", "tooth",
              mat=HIDE2, ref=(0, 1, 0), weight=1.6)
        for q, (y, r, h, fl) in enumerate(cheek):
            xx, zz = sx * (row_x(y) + 0.02), row_z(y)
            molar(B, "tooth_u%s%d" % (sd, q), (xx, y, zz + 0.22), (xx - sx * 0.03, y + 0.03, zz - h), r, fl, "head")
    for q in range(6):
        x = -0.7 + 0.28 * q
        yy = 6.66 - 0.35 * abs(x)
        spike(B, "tooth_uf%d" % q, [(x, yy, -1.58), (x, yy + 0.06, -2.0)], [0.15, 0.0], 4,
              "head", "tooth", mat=HIDE2, ref=(0, 1, 0), weight=1.2, wear=0.5)
    # the lips: thick black rolls of flesh. On the left the upper lip still
    # hangs over the teeth, slack; on the right it has rotted back to a rag by
    # the nose.
    def lip(nm, sx, ys, hang, g="head", zfn=None, xfn=None, thick=0.22):
        rings = []
        n = len(ys)
        for q, (y, h) in enumerate(zip(ys, hang)):
            x = xfn(y) if xfn else sx * (row_x(y) + 0.24)
            ztop = (zfn(y) if zfn else row_z(y) + 0.48)
            e = 0.55 if q in (0, n - 1) else 1.0
            rings.append(R((x, y, ztop - h / 2), thick * e, h / 2, h / 2, g=g))
        tube(B, nm, rings, 6, "fur", g=g, ref=(0, 0, 1), a0=-math.pi / 2, cap0=True, cap1=True, dome0=0.5, dome1=0.5,
             mat=HIDE2, weight=1.4, bias=0.5)
    lip("jowl_l", -1, (2.5, 3.2, 3.9, 4.6, 5.3, 6.0, 6.55), (0.55, 1.1, 1.45, 1.3, 1.05, 0.8, 0.45))
    lip("jowl_r", 1, (5.45, 5.9, 6.3, 6.6), (0.3, 0.8, 0.62, 0.36))
    # the slack lower jaw: two branches with a hollow between them underneath
    B.M = M_JAW
    jaw = [R((0, -0.6, 0.25), 2.2, 0.95, 0.7), R((0, 0.6, 0.0), 2.25, 0.6, 0.95),
           R((0, 1.8, -0.05), 2.0, 0.46, 0.88), R((0, 3.0, 0.0), 1.78, 0.42, 0.78),
           R((0, 4.1, 0.05), 1.56, 0.4, 0.66), R((0, 4.7, 0.08), 1.44, 0.4, 0.60),
           R((0, 5.2, 0.12), 1.3, 0.38, 0.52), R((0, 5.6, 0.18), 0.98, 0.32, 0.42)]

    def kj(i, k, n):
        a = -math.pi / 2 + 2 * math.pi * (k + 0.5) / n
        return "mouth" if math.sin(a) > 0.45 else "fur"

    def pj(i, k, a):
        if i <= 4:
            return 0.62 if k == 0 else (1.12 if k in (1, 13) else 1.0)
        return 1.0
    tube(B, "jaw", jaw, 14, "fur", g="jaw", ref=(0, 0, 1), a0=-math.pi / 2, cap0=True, cap1=True,
         kind_fn=kj, weight=1.5, bias=0.0, mat=HIDE2, prof=pj)
    lcheek = [(4.1, 0.14, 0.24, 1.0), (3.6, 0.16, 0.28, 1.0), (3.0, 0.29, 0.46, 0.5), (2.35, 0.30, 0.32, 0.65),
              (1.7, 0.26, 0.26, 0.65)]
    for sx in (1, -1):
        sd = "r" if sx > 0 else "l"
        x = sx * 1.0
        spike(B, "fang_l" + sd, [(x, 5.0, 0.2), (x + sx * 0.05, 5.05, 0.7), (x + sx * 0.05, 4.96, 1.08),
                                  (x, 4.8, 1.34)], [0.32, 0.27, 0.17, 0.0], 6, "jaw", "tooth", mat=HIDE2,
              ref=(0, 1, 0), weight=1.6)
        for q, (y, r, h, fl) in enumerate(lcheek):
            xx = sx * (1.8 - 0.2 * (y - 1.6))
            molar(B, "tooth_l%s%d" % (sd, q), (xx, y, 0.10), (xx - sx * 0.03, y + 0.03, 0.2 + h), r, fl, "jaw")
    for q in range(6):
        x = -0.6 + 0.24 * q
        yy = 5.52 - 0.3 * abs(x)
        spike(B, "tooth_lf%d" % q, [(x, yy, 0.3), (x, yy + 0.05, 0.66)], [0.12, 0.0], 4,
              "jaw", "tooth", mat=HIDE2, ref=(0, 1, 0), weight=1.2, wear=0.5)
    # the tongue lolls out over the low side
    tpath = [((0.0, 0.5, 0.42), 0.8), ((0.2, 2.0, 0.50), 0.8), ((0.6, 3.3, 0.5), 0.72),
             ((1.15, 4.2, 0.3), 0.62), ((1.6, 4.6, -0.6), 0.5), ((1.62, 4.62, -1.2), 0.44), ((1.6, 4.6, -1.8), 0.34),
             ((1.55, 4.5, -2.4), 0.0)]
    tube(B, "tongue", [R(p, r, r * 0.33, g="jaw") for p, r in tpath], 6, "tongue", g="jaw", ref=(0, 0, 1),
         smooth=True, mat=HIDE2, weight=1.3)
    # slack lower lip on the left, and tatters under the chin
    lip("jowl_j", -1, (1.3, 2.0, 2.75, 3.5, 4.25, 4.9), (0.35, 0.75, 0.95, 0.85, 0.6, 0.32), g="jaw",
        zfn=lambda y: 0.36, xfn=lambda y: -(2.02 - 0.2 * (y - 1.3)), thick=0.2)
    rnd = random.Random(33)
    tops = [Vector((0, 0.3 + 0.75 * q, -0.75 + 0.05 * q)) for q in range(6)]
    drops = [Vector((rnd.uniform(-.2, .2), 0.0, -[1.2, 1.9, 1.0, 1.6, 0.9, 0.5][q])) for q in range(6)]
    sheet(B, "chin", tops, drops, "jaw", weight=1.1, mat=HIDE2, segs=2, billow=0.4)
    # the left cheek still holds the jaw on: skin stretched from the upper
    # tooth row to the lower. On the right it has torn through to a few cords.
    B.M = Matrix.Identity(4)
    up_l = [M_HEAD @ Vector(p) for p in ((-2.0, 1.0, -1.0), (-1.92, 1.8, -1.0), (-1.75, 2.6, -1.05), (-1.6, 3.3, -1.2))]
    lo_l = [M_JAW @ Vector(p) for p in ((-2.1, -0.3, 0.45), (-2.02, 0.6, 0.32), (-1.9, 1.4, 0.28), (-1.76, 2.1, 0.28))]
    outw = (M_HEAD.to_3x3() @ Vector((-1, 0, 0))).normalized()
    B.island("cheek", 3.0, 3.0, HIDE2, 1.3)
    for sd in (0, 1):
        r0 = [B.v(p, "head") for p in up_l]
        r1 = [B.v((a + b) / 2 + outw * (0.3 - 0.12 * q), {"head": 0.5, "jaw": 0.5}) for q, (a, b) in enumerate(zip(up_l, lo_l))]
        r2 = [B.v(p, "jaw") for p in lo_l]
        for ra, rb, v0, v1 in ((r0, r1, 1.0, 0.5), (r1, r2, 0.5, 0.0)):
            for q in range(3):
                vs = [ra[q], ra[q + 1], rb[q + 1], rb[q]]
                uv = [("cheek", q / 3, v0), ("cheek", (q + 1) / 3, v0), ("cheek", (q + 1) / 3, v1), ("cheek", q / 3, v1)]
                if sd:
                    vs.reverse(); uv.reverse()
                B.faces.append(dict(v=vs, uv=uv, kind="flap", mat=HIDE2, smooth=True, bias=0.0))
    for q, (pu, pl, r) in enumerate([((2.0, 1.0, -1.0), (2.1, -0.2, 0.45), 0.13), ((1.9, 1.8, -1.0), (2.0, 0.9, 0.3), 0.09),
                                      ((1.7, 2.9, -1.1), (1.85, 1.6, 0.28), 0.07)]):
        a, b = M_HEAD @ Vector(pu), M_JAW @ Vector(pl)
        mid = (a + b) / 2 + Vector((0.0, -0.15, -0.25))
        tube(B, "cord%d" % q, [R(a, r * 1.6, g="head"), R(mid, r, g={"head": 0.5, "jaw": 0.5}), R(b, r * 1.6, g="jaw")],
             4, "sinew", ref=(0, 1, 0), smooth=True, mat=HIDE2, weight=0.9)
    # named points for the hand-over
    B.M = M_HEAD
    B.joint("hlava", (0, 0, 0))
    B.joint("mouth", (0, 5.6, -1.9))
    B.joint("pilot", tuple(float(v) for v in (LM["E_L"] * 0.5 + LM["E_R"] * 0.5)))
    B.joint("head_top", (0, 0.3, 3.3))
    B.joint("ded_jaw", tuple(JAW_HINGE))


def lobes(k, table):
    return table.get(k, 1.0)


# Cross-sections of the limbs. Side k of 14 sits at 15 + 25.7 k degrees:
# 0 and 13 medial, 3 front, 6 and 7 lateral, 10 back.
ARM_CUT = (5, 12)
LEG_CUT = 5


def ARM_PROF(i, k, a):
    if i in (2, 3, 4):                     # wasted upper arm: hollow in front, the cord of the triceps behind
        return lobes(k, {3: 0.93, 2: 0.96, 4: 0.96, 10: 1.07, 9: 0.95, 11: 0.95})
    if i == 5:                             # the knobs either side of the elbow
        return lobes(k, {13: 1.14, 0: 1.12, 6: 1.14, 7: 1.12, 3: 0.92})
    if i == 6:                             # the point of the elbow
        return lobes(k, {10: 1.12, 9: 0.88, 11: 0.88, 8: 0.92, 12: 0.92})
    if 8 <= i <= 11:                       # two bones in the forearm with a furrow between them, front and back
        return lobes(k, {3: 0.84, 10: 0.82, 1: 1.05, 5: 1.06, 8: 1.06, 12: 1.05})
    if i == 12:                            # the knobs of the wrist
        return lobes(k, {6: 1.3, 7: 1.15, 13: 1.28, 0: 1.12, 3: 0.9, 10: 0.9})
    if i in (14, 15):                      # the bones of the hand stand up under the skin of its back
        return lobes(k, {9: 1.1, 10: 0.86, 11: 1.1, 8: 0.9, 12: 0.9})
    return 1.0


def LEG_PROF(i, k, a):
    if i in (2, 3, 4):                     # wasted thigh: the cords of the hamstrings behind, hollow in front
        return lobes(k, {9: 1.07, 11: 1.07, 10: 0.88, 3: 0.94, 6: 0.95, 13: 0.95})
    if i in (5, 7):                        # the knuckles of the knee
        return lobes(k, {0: 1.05, 13: 1.07, 6: 1.07, 7: 1.05, 10: 0.92})
    if i == 6:                             # the kneecap
        return lobes(k, {3: 1.1, 2: 0.93, 4: 0.93, 10: 0.88})
    if 8 <= i <= 11:                       # the shin: its sharp front edge, and the heel cord standing off behind
        return lobes(k, {3: 1.1, 2: 0.94, 4: 0.94, 9: 0.6, 11: 0.6, 8: 0.86, 12: 0.86})
    if i == 12:                            # ankle knobs and the heel bone
        return lobes(k, {0: 1.2, 13: 1.22, 6: 1.22, 7: 1.2, 9: 0.8, 11: 0.8, 10: 1.08})
    return 1.0


def arm(B, side):
    B.M, B.mx = Matrix.Identity(4), (side == "l")
    ua, fa, ha = "upperarm_" + side, "forearm_" + side, "hand_" + side

    def P(x, y, z):
        # the left arm hangs a little lower and further forward
        x -= 0.9 - 0.25 * min(max((33.0 - z) / 12.0, 0.0), 1.0)
        if side == "l":
            f = min(max((33.0 - z) / 26.0, 0.0), 1.0)
            return Vector((x, y + 0.8 * f, max(z - 0.9 * f + sh_dz(-x, z), 0.12)))
        return Vector((x, y, max(z + sh_dz(x, z), 0.12)))
    dl = POSE["delt"]
    rings = [R(P(9.9, 2.8, 33.2), 2.0 * dl, 2.2 * dl, g=ua),
             R(P(10.8, 2.6, 31.8), 2.0 * dl, 2.2 * dl, 2.1 * dl, g=ua),
             R(P(11.7, 2.2, 29.8), 1.3, 1.5, 1.45, g=ua),
             R(P(12.4, 1.8, 26.2), 1.0, 1.1, 1.15, g=ua),
             R(P(12.9, 1.4, 23.4), 1.0, 1.05, 1.3, g=ua),
             R(P(13.15, 1.1, 22.0), 1.5, 1.25, 2.0, g=fa),      # the knobs of the elbow
             R(P(13.2, 1.0, 21.1), 1.65, 1.45, 2.8, g=fa),      # its point
             R(P(13.2, 1.5, 20.0), 1.5, 1.55, 1.75, g=fa),
             R(P(13.15, 2.1, 18.6), 1.5, 1.6, 1.45, g=fa),
             R(P(13.0, 3.4, 16.4), 1.25, 1.3, 1.1, g=fa),
             R(P(12.75, 5.0, 13.8), 0.94, 0.9, 0.8, g=fa),
             R(P(12.55, 6.0, 12.2), 0.8, 0.74, 0.72, g=fa),
             R(P(12.4, 6.6, 11.3), 0.95, 0.84, 0.92, g=ha),     # wrist
             R(P(12.3, 7.1, 10.2), 1.6, 1.0, 1.35, g=ha),
             R(P(12.1, 7.35, 8.7), 2.35, 0.95, 1.1, g=ha),
             R(P(12.0, 7.3, 7.6), 2.55, 0.85, 0.9, g=ha)]
    for nm, q in (("biceps_", 0), ("loket_", 6), ("ruka_", 12), ("hand_", 14)):
        B.joint(nm + side, rings[q]["c"])
    tube(B, "arm_" + side, rings, 14, "fur", ref=(0, 1, 0), a0=math.pi / 12, cap0=True, cap1=True, blend=True,
         dome1=0.4, noise=0.04, bias=0.03 if side == "r" else 0.09, prof=ARM_PROF,
         parts=[(0, "arm_" + side, 1.0), (ARM_CUT[0], "arm_%s_fore" % side, 1.0), (ARM_CUT[1], "arm_%s_hand" % side, 1.0)])
    # five digits, each ending in a hooked claw as long as a telegraph pole
    rnd = random.Random(40 + (side == "l"))
    for q, off in enumerate([-2.05, -1.02, 0.0, 1.02, 2.05]):
        x = 12.0 + off
        sp = off * 0.33
        mid = 1.0 - (off / 2.05) ** 2
        ln = rnd.uniform(0.84, 1.0) * (1.0 - 0.07 * abs(off))
        broken = (side == "r" and q == 3)
        d = [P(x, 7.3, 8.0), P(x + sp * 0.2, 7.5, 7.1 - 0.25 * mid), P(x + sp * 0.4, 7.7, 6.3 - 0.45 * mid)]
        d = [d[0], d[0].lerp(d[1], 0.6) + Vector((0, 0.2, 0)), d[1].lerp(d[2], 0.35), d[2]]      # a swollen knuckle
        tube(B, "digit_%s%d" % (side, q), [R(p, r, r * 0.9, g=ha) for p, r in zip(d, (0.6, 0.8, 0.56, 0.5))], 6,
             "fur", g=ha, ref=(0, 1, 0), mat=HIDE2, cap1=True, dome1=0.5, bias=0.3, weight=0.9)
        z0 = 6.7 - 0.45 * mid
        pts = [P(x + sp * 0.3, 7.65, z0), P(x + sp, 8.1, z0 - 1.6 * ln), P(x + sp * 1.7, 8.1, z0 - 3.1 * ln),
               P(x + sp * 2.15, 7.4, z0 - 4.4 * ln), P(x + sp * 2.3, 6.2, z0 - 5.2 * ln)]
        rr = [0.56, 0.5, 0.4, 0.26, 0.0]
        if broken:
            pts, rr = pts[:3], [0.56, 0.5, 0.32]
        rings = [R(p, r, g=ha) for p, r in zip(pts, rr)]
        tube(B, "claw_%s%d" % (side, q), rings, 6, "claw", g=ha, ref=(1, 0, 0), smooth=True, mat=HIDE2,
             cap1=broken, dome1=0.3, weight=1.0)
    # slack skin under the upper arm and the forearm
    rnd = random.Random(50 + (side == "l"))
    tops, drops = [], []
    for q in range(7):
        f = q / 6
        tops.append(P(11.6 + 1.5 * f, 1.3 - 0.9 * f, 30.6 - 8.6 * f))
        ln = [0.4, 2.6, 3.6, 1.0, 3.3, 1.9, 0.3][q] * rnd.uniform(0.85, 1.1)
        drops.append(Vector((-0.4 * ln, -0.5 * ln, -0.75 * ln)))
    sheet(B, "armflap_" + side, tops, drops, ua, segs=2, billow=0.5)
    tops, drops = [], []
    for q in range(6):
        f = q / 5
        tops.append(P(13.3 - 0.8 * f, 1.2 + 4.6 * f, 18.6 - 6.6 * f))
        ln = [0.3, 2.6, 0.8, 2.9, 1.7, 0.3][q] * rnd.uniform(0.85, 1.1)
        drops.append(Vector((-0.1 * ln, -0.35 * ln, -0.95 * ln)))
    sheet(B, "foreflap_" + side, tops, drops, fa, segs=2, billow=0.5)


def leg(B, side):
    B.M, B.mx = Matrix.Identity(4), (side == "l")
    th, sh, ft, tz = "thigh_" + side, "shin_" + side, "foot_" + side, "toes_" + side
    # the weight is on the right leg; the left is set back and turned out
    dy, dx = (0.55, 0.0) if side == "r" else (-1.5, 0.5)

    def S(p):
        f = min(max((17.4 - p[2]) / 8.0, 0.0), 1.0)
        return Vector((p[0] + dx * f, p[1] + dy * f, p[2]))
    rows = [((3.8, -2.8, 17.4), 2.2, 2.3, 2.3, th), ((4.5, -2.5, 15.6), 2.3, 2.6, 2.5, th),
            ((5.4, -0.8, 13.2), 1.7, 2.0, 1.9, th), ((6.1, 1.2, 10.9), 1.3, 1.45, 1.4, th),
            ((6.45, 2.3, 9.7), 1.3, 1.4, 1.3, th),
            ((6.65, 2.85, 9.0), 1.85, 1.9, 1.5, sh),         # the knuckles of the knee
            ((6.7, 3.0, 8.4), 1.95, 2.55, 1.55, sh),         # kneecap
            ((6.65, 2.75, 7.6), 1.6, 1.85, 1.45, sh),
            ((6.5, 2.2, 6.8), 1.25, 1.3, 1.5, sh),
            ((6.3, 1.3, 5.6), 1.0, 0.95, 1.7, sh),
            ((6.1, 0.5, 4.5), 0.86, 0.85, 1.55, sh),
            ((6.0, 0.0, 3.7), 0.8, 0.8, 1.55, sh),
            ((5.9, -0.5, 2.7), 1.25, 1.2, 2.25, ft),         # ankle, with the heel cord standing off it
            ((5.9, -0.6, 1.3), 1.5, 1.6, 2.2, ft)]
    rings = [R(S(c), a, b, d, g=g) for c, a, b, d, g in rows]
    for nm, q in (("stehno_", 0), ("holen_", 6), ("chodidlo_", 12)):
        B.joint(nm + side, rings[q]["c"])
    tube(B, "leg_" + side, rings, 14, "fur", ref=(0, 1, 0), a0=math.pi / 12, cap0=True, noise=0.04, blend=True,
         bias=0.0 if side == "r" else 0.06, prof=LEG_PROF,
         parts=[(0, "leg_" + side, 1.0), (LEG_CUT, "leg_%s_shin" % side, 1.0)])
    foot = [R(S((5.9, -3.7, 1.0)), 1.3, 1.0, 0.92, g=ft), R(S((5.9, -2.3, 1.15)), 1.8, 1.6, 1.08, g=ft),
            R(S((6.0, 0.1, 1.1)), 2.1, 1.75, 1.04, g=ft), R(S((6.2, 2.3, 0.9)), 2.6, 1.25, 0.86, g=ft),
            R(S((6.4, 4.1, 0.75)), 3.05, 0.9, 0.72, g=tz), R(S((6.45, 5.0, 0.68)), 2.9, 0.7, 0.65, g=tz)]
    tube(B, "foot_" + side, foot, 12, "fur", ref=(0, 0, 1), a0=-math.pi / 2, cap0=True, cap1=True,
         dome1=0.2, noise=0.03, bias=-0.06, mat=HIDE2, blend=True)
    ball, heel = S((6.4, 4.1, 0.0)), S((5.9, -4.6, 0.0))
    ank = S((5.9, -0.5, 0.0))
    B.joint("prsty_" + side, S((6.4, 4.1, 0.75)))
    B.joint("foot_" + side, (ank + ball) / 2)
    B.joint("heel_" + side, heel)
    for q, off in enumerate([-2.3, -1.15, 0.0, 1.15, 2.3]):
        x = 6.45 + off
        back = 0.35 * abs(off)
        d = [Vector(p) for p in ((x, 4.5 - back, 0.68), (x + off * 0.07, 5.7 - back, 0.66), (x + off * 0.12, 6.6 - back, 0.56))]
        d = [d[0], d[0].lerp(d[1], 0.55) + Vector((0, 0, 0.16)), d[1].lerp(d[2], 0.3), d[2]]
        tube(B, "toe_%s%d" % (side, q), [R(S(p), r, r * 0.85, g=tz) for p, r in zip(d, (0.62, 0.8, 0.58, 0.5))], 6,
             "fur", g=tz, ref=(0, 0, 1), mat=HIDE2, cap1=True, dome1=0.4, bias=0.2, weight=0.9)
        pts = [(x + off * 0.1, 6.3 - back, 0.62), (x + off * 0.16, 7.4 - back, 0.78), (x + off * 0.22, 8.4 - back, 0.08)]
        spike(B, "toeclaw_%s%d" % (side, q), [S(p) for p in pts], [0.44, 0.33, 0.0], 5, tz, "claw", mat=HIDE2,
              ref=(0, 0, 1), weight=0.9)
    # slack skin behind the knee
    rnd = random.Random(60 + (side == "l"))
    tops, drops = [], []
    for q in range(6):
        f = q / 5
        tops.append(S((5.4 + 1.0 * f, -2.6 + 3.0 * f, 13.2 - 5.0 * f)))
        ln = [0.3, 2.2, 2.9, 0.7, 1.9, 0.3][q] * rnd.uniform(0.85, 1.15)
        drops.append(Vector((0.0, -0.6 * ln, -0.8 * ln)))
    sheet(B, "legflap_" + side, tops, drops, th, segs=2, billow=0.45)

    def loop(name, pts, rx, rp, sides, kind, g, ref=(0, 0, 1), lump=0.0, weight=1.0):
        rr = random.Random(crc(name))
        js = [1.0 + lump * rr.uniform(-1, 1) for _ in pts]
        rings = [R(p, rx * j, rp * j, g=g) for p, j in zip(pts, js)]
        rings.append(R(pts[0], rx * js[0], rp * js[0], g=g))
        tube(B, name, rings, sides, kind, g=g, ref=ref, smooth=True, weight=weight)
    c = Vector(S((6.02, 0.1, 3.5)))
    if side == "r":
        # the hide of the shin has slipped down round the ankle like a sock.
        # The roll of it lies on the foot; the painter strips the shin above.
        pts = []
        for q in range(14):
            a = 2 * math.pi * q / 14
            sa = math.sin(a)
            pts.append(c + Vector((1.62 * math.cos(a), (1.6 if sa > 0 else 2.5) * sa - 0.1,
                                   -0.95 + 0.25 * math.sin(a * 2 + 1) + 0.12 * math.sin(a * 5) - 0.35 * max(sa, 0))))
        loop("leg_r_sock", pts, 0.52, 0.72, 6, "fur", sh, lump=0.13, weight=1.2)
        rnd2 = random.Random(77)
        tops = [Vector(S((6.3 + 1.2 * math.cos(a), 1.75 + 1.5 * math.sin(a), 6.75 + 0.3 * math.sin(3 * a)))) for a in (-0.4, 0.2, 0.8, 1.4, 2.0, 2.6)]
        drops = [Vector((0.25 * rnd2.uniform(-1, 1), 0.3, -ln)) for ln in (0.3, 1.1, 0.5, 1.5, 0.9, 0.3)]
        sheet(B, "legflap_r_cuff", tops, drops, sh, segs=2, billow=0.5, taper=0.1)
        # a telegraph pole, snapped off and jammed between two toes, wires and all
        p0, p1 = Vector(S((5.86, 4.6, 0.55))), Vector(S((5.1, 11.4, 2.9)))
        ax = (p1 - p0).normalized()
        tube(B, "leg_r_pole", [R(p0 - ax * 1.6, 0.17, g=tz), R(p0.lerp(p1, 0.5), 0.16, g=tz), R(p1, 0.14, g=tz),
                               R(p1 + ax * 0.5 + Vector((0.12, 0, 0.1)), 0.03, g=tz)], 5, "wood", g=tz, ref=(0, 0, 1),
             smooth=True, weight=1.4)
        cr = p0.lerp(p1, 0.86)
        sdv = ax.cross(Vector((0, 0, 1))).normalized()
        tube(B, "leg_r_arm", [R(cr - sdv * 1.1, 0.08, 0.07, g=tz), R(cr + sdv * 1.1, 0.08, 0.07, g=tz)], 4, "wood", g=tz,
             ref=(0, 0, 1), smooth=False, cap0=True, cap1=True, dome0=0.1, dome1=0.1, weight=1.4)
        for q, sg in enumerate((-1, 1)):
            w0 = cr + sdv * sg * 1.0
            w1 = Vector((w0.x + sg * 0.8, w0.y - 2.6, 0.5))
            w2 = Vector((w0.x + sg * 1.5, w0.y - 5.5, 0.06))
            tube(B, "leg_r_wire%d" % q, [R(w0, 0.035, g=tz), R(w1, 0.035, g=tz), R(w2, 0.035, g=tz),
                                         R(w2 + Vector((sg * 0.6, -2.2, 0.0)), 0.035, g=tz)], 3, "iron", g=tz,
                 ref=(0, 0, 1), smooth=True, weight=1.0)
    else:
        # the station's shackle, still on. The leg has grown round it.
        pts = []
        for q in range(10):
            a = 2 * math.pi * q / 10
            sa = math.sin(a)
            pts.append(c + Vector((1.02 * math.cos(a), (1.0 if sa > 0 else 1.68) * sa, 0.2 + 0.16 * math.cos(a))))
        loop("leg_l_iron", pts, 0.2, 0.5, 4, "iron", sh, weight=1.5)
        # a few links of the chain, the last one torn open
        cpts = [c + Vector((1.18, -0.3, -0.05)), c + Vector((1.3, -0.35, -1.0)), c + Vector((1.38, -0.42, -1.95)),
                c + Vector((1.46, -0.7, -2.9)), c + Vector((1.6, -1.6, -3.34))]
        for q in range(len(cpts) - 1):
            a, b = cpts[q], cpts[q + 1]
            t = (b - a).normalized()
            n1 = t.cross(Vector((1, 0, 0)) if q % 2 else Vector((0, 1, 0))).normalized()
            mid = (a + b) / 2
            hl_ = (b - a).length * 0.72
            ring = [mid + t * (hl_ * math.cos(2 * math.pi * z / 6)) + n1 * (0.38 * math.sin(2 * math.pi * z / 6)) for z in range(6)]
            if q == len(cpts) - 2:
                tube(B, "leg_l_link%d" % q, [R(p, 0.13, g=sh) for p in ring[:5]], 3, "iron", g=sh,
                     ref=tuple(n1.cross(t)), smooth=True, weight=1.5)
            else:
                loop("leg_l_link%d" % q, ring, 0.13, 0.13, 3, "iron", sh, ref=tuple(n1.cross(t)), weight=1.5)


def assign_sheets(B):
    """Move every island to the sheet for its body region and give it the
    texel density the budget asks for (the weight of a hide island is its
    target in texels per metre; the packer then says what fraction of the
    targets the sheet can hold)."""
    for n, isl in B.islands.items():
        if isl[2] != FURN:
            hit = [i for i, q in enumerate(SHEETS) if q[3] and n.startswith(q[3])]
            if not hit:
                print("[sheets] no sheet for island", n)
            isl[2] = hit[0] if hit else 0
            tg = next((t for pre, t in TARGET if n.startswith(pre)), None)
            if tg is None:
                print("[sheets] no target for island", n)
            isl[3] = float(tg or 64)
    for f in B.faces:
        f["mat"] = B.islands[f["uv"][0][0]][2]


def cull_hidden(B, prefixes=("yoke", "neck", "arm_", "scap_", "hump")):
    keep = []
    for f in B.faces:
        nm = f["uv"][0][0]
        if nm.startswith(prefixes) and all(in_cavity(B.co[i]) for i in f["v"]):
            continue
        keep.append(f)
    n = len(B.faces) - len(keep)
    B.faces = keep
    return n


def build_all():
    del SLITS[:], EYES[:]
    LM.clear(); CHEST_UV.clear()
    B = Builder()
    spine(B)
    chest(B)
    Lr = gate(B, "r")
    Ll = gate(B, "l")
    strands(B, Lr, Ll)
    yoke(B)
    neck(B)
    head(B)
    for s in ("r", "l"):
        arm(B, s)
        leg(B, s)
    print("[cull] %d hidden faces removed" % cull_hidden(B))
    assign_sheets(B)
    lit_used = {i for f in B.faces if f["mat"] != FURN for i in f["v"]}
    twin = {}
    for f in B.faces:
        if f["mat"] == FURN:
            for j, i in enumerate(f["v"]):
                if i in lit_used:
                    if i not in twin:
                        twin[i] = len(B.co)
                        B.co.append(B.co[i].copy())
                        B.grp.append(B.grp[i])
                    f["v"][j] = twin[i]
    used = sorted({i for f in B.faces for i in f["v"]})
    remap = {o: n for n, o in enumerate(used)}
    B.co = [B.co[i] for i in used]
    B.grp = [B.grp[i] for i in used]
    for f in B.faces:
        f["v"] = [remap[i] for i in f["v"]]
    for c in B.co:
        c.z = max(c.z, 0.02)
    B.faces.sort(key=lambda f: f["mat"])
    JOINTS.clear(); JOINTS.update(B.joints)
    return B



# ---------------------------------------------------------------------------
# UV packing: shelf packer per texture, island area scaled by weight
# ---------------------------------------------------------------------------
def pack(islands, mat, size, pad_px=None, cap=None):
    """Skyline packer: each island goes where its top edge ends up lowest."""
    items = [(n, w * wt, h * wt) for n, (w, h, m, wt) in islands.items() if m == mat]
    items.sort(key=lambda t: (-t[2], -t[1], t[0]))
    pad = (pad_px or max(3, size // 340, int(math.ceil(0.0056 * size)))) / size

    def attempt(s):
        sky, rects = [(0.0, 1.0, 0.0)], {}
        for n, w, h in items:
            W, H = w * s + pad, h * s + pad
            if W > 1.0:
                return None
            best = None
            for (x, _, _) in sky:
                if x + W > 1.0 + 1e-9:
                    continue
                y = max(hh for (a, b, hh) in sky if b > x + 1e-9 and a < x + W - 1e-9)
                if y + H > 1.0 + 1e-9:
                    continue
                if best is None or (y + H, x) < best[0]:
                    best = ((y + H, x), x, y)
            if best is None:
                return None
            _, x, y = best
            rects[n] = (x + pad / 2, y + pad / 2, W - pad, H - pad)
            new = []
            for (a, b, hh) in sky:
                if b <= x + 1e-12 or a >= x + W - 1e-12:
                    new.append((a, b, hh))
                else:
                    if a < x:
                        new.append((a, x, hh))
                    if b > x + W:
                        new.append((x + W, b, hh))
            new.append((x, x + W, y + H))
            sky = sorted(new)
        return rects
    hi = 1.0 / max(max(w, h) for _, w, h in items)
    lo, best = hi / 16, None
    for _ in range(16):
        mid = (lo + hi) / 2
        r = attempt(mid)
        if r is None:
            hi = mid
        else:
            lo, best = mid, r
    if cap and lo * size > cap:
        lo = cap / size
        best = attempt(lo)
    return best, lo


# ---------------------------------------------------------------------------
# Noise
# ---------------------------------------------------------------------------
def _hash(ix, iy, iz, seed):
    h = (ix.astype(np.int64) * 73856093) ^ (iy.astype(np.int64) * 19349663) \
        ^ (iz.astype(np.int64) * 83492791) ^ np.int64(seed * 2654435761 & 0xFFFFFFFF)
    h &= 0xFFFFFFFF
    h = ((h ^ (h >> 15)) * 2246822519) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 3266489917) & 0xFFFFFFFF
    h ^= h >> 16
    return (h & 0xFFFFFF).astype(np.float32) / 16777216.0


def vnoise(P, seed=0):
    i = np.floor(P).astype(np.int64)
    f = (P - i).astype(np.float32)
    f = f * f * (3 - 2 * f)
    out = np.zeros(len(P), np.float32)
    for dx in (0, 1):
        wx = f[:, 0] if dx else 1 - f[:, 0]
        for dy in (0, 1):
            wy = f[:, 1] if dy else 1 - f[:, 1]
            for dz in (0, 1):
                wz = f[:, 2] if dz else 1 - f[:, 2]
                out += wx * wy * wz * _hash(i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz, seed)
    return out


def fbm(P, octaves=4, seed=0, gain=0.5):
    out = np.zeros(len(P), np.float32)
    amp, tot, fr = 1.0, 0.0, 1.0
    for o in range(octaves):
        out += amp * vnoise(P * fr, seed + o * 17)
        tot += amp
        amp *= gain
        fr *= 2.03
    return out / tot


def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t[:, None]


def C(*rgb):
    return np.array(rgb, np.float32)[None, :]


# ---------------------------------------------------------------------------
# Rasterise the UV layout to per-texel surface data, then paint it in 3D
# ---------------------------------------------------------------------------
KINDS = ["fur", "ribskin", "bone", "claw", "tooth", "mouth", "tongue", "flap", "spine", "tag",
         "lip", "ear", "cavity", "core", "throat", "eye", "slit", "membrane", "sinew", "nose",
         "lipu", "glowskin", "flame", "eyeball", "lid", "iron", "wood", "raw"]


def vertex_normals(B):
    acc = [Vector((0, 0, 0)) for _ in B.co]
    fn = []
    for f in B.faces:
        p = [B.co[i] for i in f["v"]]
        n = (p[1] - p[0]).cross(p[2] - p[0])
        if len(p) == 4:
            n += (p[2] - p[0]).cross(p[3] - p[0])
        fn.append(n.normalized() if n.length > 1e-12 else Vector((0, 0, 1)))
        for i in f["v"]:
            acc[i] += n
    return [a.normalized() if a.length > 1e-12 else Vector((0, 0, 1)) for a in acc], fn


def rasterise(B, rects, mat, S):
    vn, fn = vertex_normals(B)
    pos = np.zeros((S, S, 3), np.float32)
    nrm = np.zeros((S, S, 3), np.float32)
    luv = np.zeros((S, S, 2), np.float32)
    dim = np.zeros((S, S, 2), np.float32)
    kid = -np.ones((S, S), np.int32)
    bias = np.zeros((S, S), np.float32)
    iid = -np.ones((S, S), np.int32)
    gnr = np.zeros((S, S, 3), np.float32)
    pid = {n: i for i, n in enumerate(sorted(B.islands))}
    for fi, f in enumerate(B.faces):
        if f["mat"] != mat:
            continue
        k = KINDS.index(f["kind"])
        nv = len(f["v"])
        P = [np.array(B.co[i], np.float32) for i in f["v"]]
        Nn = [np.array(vn[i] if f["smooth"] else fn[fi], np.float32) for i in f["v"]]
        UV, LUV = [], []
        for (isl, lu, lv) in f["uv"]:
            x, y, w, h = rects[isl]
            UV.append(((x + lu * w) * S, (y + lv * h) * S))
            LUV.append((lu, lv))
        iw, ih = B.islands[f["uv"][0][0]][:2]
        if f.get("puv"):
            LUV, (iw, ih) = f["puv"], f["pdim"]
        for t in range(nv - 2):
            ids = (0, t + 1, t + 2)
            (x0, y0), (x1, y1), (x2, y2) = [UV[i] for i in ids]
            xa, xb = int(math.floor(min(x0, x1, x2))) - 1, int(math.ceil(max(x0, x1, x2))) + 1
            ya, yb = int(math.floor(min(y0, y1, y2))) - 1, int(math.ceil(max(y0, y1, y2))) + 1
            xa, ya, xb, yb = max(xa, 0), max(ya, 0), min(xb, S - 1), min(yb, S - 1)
            if xb < xa or yb < ya:
                continue
            d = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(d) < 1e-9:
                continue
            X, Y = np.meshgrid(np.arange(xa, xb + 1) + 0.5, np.arange(ya, yb + 1) + 0.5)
            w0 = ((y1 - y2) * (X - x2) + (x2 - x1) * (Y - y2)) / d
            w1 = ((y2 - y0) * (X - x2) + (x0 - x2) * (Y - y2)) / d
            w2 = 1 - w0 - w1
            # a little overscan so island borders are filled; inner texels win
            inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
            near = (w0 >= -0.6) & (w1 >= -0.6) & (w2 >= -0.6) if (xb - xa) < 6 or (yb - ya) < 6 else \
                   (w0 >= -0.08) & (w1 >= -0.08) & (w2 >= -0.08)
            sub = kid[ya:yb + 1, xa:xb + 1]
            m = inside | (near & (sub < 0))
            if not m.any():
                continue
            w0c, w1c, w2c = w0[m], w1[m], w2[m]
            a, b, c = ids
            pos[ya:yb + 1, xa:xb + 1][m] = w0c[:, None] * P[a] + w1c[:, None] * P[b] + w2c[:, None] * P[c]
            nrm[ya:yb + 1, xa:xb + 1][m] = w0c[:, None] * Nn[a] + w1c[:, None] * Nn[b] + w2c[:, None] * Nn[c]
            luv[ya:yb + 1, xa:xb + 1][m] = (w0c[:, None] * np.array(LUV[a], np.float32)
                                            + w1c[:, None] * np.array(LUV[b], np.float32)
                                            + w2c[:, None] * np.array(LUV[c], np.float32))
            dim[ya:yb + 1, xa:xb + 1][m] = (iw, ih)
            sub[m] = k
            bias[ya:yb + 1, xa:xb + 1][m] = f["bias"]
            iid[ya:yb + 1, xa:xb + 1][m] = pid[f["uv"][0][0]]
            gnr[ya:yb + 1, xa:xb + 1][m] = np.array(fn[fi], np.float32)
    return pos, nrm, luv, dim, kid, bias, iid, gnr


def to_local(Mx, p):
    inv = np.array(Mx.inverted(), np.float32)
    return p @ inv[:3, :3].T + inv[:3, 3]


# ---------------------------------------------------------------------------
# Baked light. The engine lights this model with one flat vertex term and has
# no glow, so the depth has to be in the paint: per texel we trace the ambient
# shadow, and the light of the furnace with the shadows the ribs throw.
# ---------------------------------------------------------------------------
BAKE_STEP = 4                        # trace every n-th texel each way, then spread; set per sheet in paint()
AO_RAYS = 14
AO_R = 6.0


def light_points():
    core = [M_CHEST @ cp(0.1, 1.2, 5.2), M_CHEST @ cp(0.0, 1.1, 7.6)]
    slit = [M_CHEST @ cp(0, 4.4, 3.0), M_CHEST @ cp(0, 5.0, 6.4), M_CHEST @ cp(0, 4.6, 9.8),
            M_CHEST @ cp(0, 3.4, 12.8)]
    return [(q, 0.55) for q in core] + [(q, 0.34) for q in slit]


def make_bvh(B):
    co = [tuple(c) for c in B.co]
    glow = ("core", "flame")
    thin = ("membrane", "glowskin")
    def tris(fs):
        # the same fan the rasteriser uses, so a twisted quad is the same
        # surface for the rays as for the texels
        return [(v[0], v[t + 1], v[t + 2]) for v in fs for t in range(len(v) - 2)]
    solid = tris(f["v"] for f in B.faces if f["kind"] not in glow)
    opn = tris(f["v"] for f in B.faces if f["kind"] not in glow + thin and not f.get("thin"))
    h = hashlib.md5(np.array(co, np.float32).tobytes())
    h.update(repr(solid).encode())
    h.update(repr(len(opn)).encode())
    return BVHTree.FromPolygons(co, solid), BVHTree.FromPolygons(co, opn), h.hexdigest()


def spread(vals, ys, xs, cov, S, default):
    num = np.zeros((S, S), np.float32)
    den = np.zeros((S, S), np.float32)
    num[ys, xs] = vals
    den[ys, xs] = 1.0
    for _ in range(BAKE_STEP + 1):
        n2 = np.zeros_like(num)
        d2 = np.zeros_like(den)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                n2 += np.roll(np.roll(num, dy, 0), dx, 1)
                d2 += np.roll(np.roll(den, dy, 0), dx, 1)
        num, den = n2, d2
    out = np.where(den > 0, num / np.maximum(den, 1e-6), default)
    return out[cov]


def bake(bvh, pos, nrm, gnr, cov, mat, S):
    """Returns per covered texel: ambient shadow (1 = open), furnace light with
    cosine and shadows, and how much of the furnace the texel can see."""
    solid, opn, geo = bvh
    sub = np.zeros_like(cov)
    sub[::BAKE_STEP, ::BAKE_STEP] = True
    ys, xs = np.nonzero(cov & sub)
    P = pos[ys, xs].astype(np.float64)
    N = nrm[ys, xs].astype(np.float64)
    N /= (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)
    G = gnr[ys, xs].astype(np.float64)                 # the flat normal of the face the texel is on
    Nh = N + G
    Nh /= (np.linalg.norm(Nh, axis=1, keepdims=True) + 1e-9)
    lights = [(tuple(q), w) for q, w in light_points()]
    hh = hashlib.md5(P.tobytes() + N.tobytes() + G.tobytes())
    hh.update((geo + repr((BAKE_STEP, AO_RAYS, AO_R, mat, lights))).encode())
    path = os.path.join(HERE, "cache", "bake_%d_%s.npz" % (mat, hh.hexdigest()[:16]))
    if os.path.exists(path):
        vals = np.load(path)["v"]
    else:
        vals = np.zeros((len(P), 3), np.float32)
        Kr = AO_RAYS
        u1 = (np.arange(Kr) + 0.5) / Kr
        u2 = (np.arange(Kr) * 0.61803398875) % 1.0
        rr = np.sqrt(u1)
        hx, hy, hz = rr * np.cos(2 * np.pi * u2), rr * np.sin(2 * np.pi * u2), np.sqrt(1 - u1)
        ref = np.where(np.abs(Nh[:, 2:3]) < 0.9, np.array([[0, 0, 1.0]]), np.array([[1.0, 0, 0]]))
        T1 = np.cross(ref, Nh)
        T1 /= (np.linalg.norm(T1, axis=1, keepdims=True) + 1e-9)
        T2 = np.cross(Nh, T1)
        rot = np.random.RandomState(3).uniform(0, 2 * np.pi, len(P))
        A = T1 * np.cos(rot)[:, None] + T2 * np.sin(rot)[:, None]
        Bv = T2 * np.cos(rot)[:, None] - T1 * np.sin(rot)[:, None]
        O = P + G * 0.07
        do_ao = mat != FURN
        rc, rco = solid.ray_cast, opn.ray_cast
        sq = math.sqrt
        for c0 in range(0, len(P), 20000):
            sl = slice(c0, c0 + 20000)
            Ol, Nl = O[sl].tolist(), N[sl].tolist()
            if do_ao:
                Dl = (A[sl][:, None, :] * hx[None, :, None] + Bv[sl][:, None, :] * hy[None, :, None]
                      + Nh[sl][:, None, :] * hz[None, :, None]).tolist()
            for i in range(len(Ol)):
                o = Ol[i]
                a = 1.0
                if do_ao:
                    occ = 0.0
                    for d in Dl[i]:
                        h = rc(o, d, AO_R)
                        if h[0] is not None:
                            occ += 1.0 - h[3] / AO_R
                    a = 1.0 - occ / Kr
                nx, ny, nz = Nl[i]
                lc = fx = 0.0
                for L, w in lights:
                    dx, dy, dz = L[0] - o[0], L[1] - o[1], L[2] - o[2]
                    dist = sq(dx * dx + dy * dy + dz * dz)
                    if dist < 1e-3 or dist > 36.0:
                        continue
                    d = (dx / dist, dy / dist, dz / dist)
                    if rc(o, d, dist)[0] is None:
                        v = 1.0
                    elif rco(o, d, dist)[0] is None:
                        v = 0.45
                    else:
                        continue
                    fall = min(70.0 / (dist * dist + 25.0), 1.6) * w * v
                    fx += fall
                    ndl = nx * d[0] + ny * d[1] + nz * d[2]
                    if ndl > -0.18:
                        lc += fall * min(ndl * 0.85 + 0.15, 1.0)
                vals[c0 + i] = (a, lc, fx)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        np.savez_compressed(path, v=vals)
    return (spread(vals[:, 0], ys, xs, cov, S, 1.0), spread(vals[:, 1], ys, xs, cov, S, 0.0),
            spread(vals[:, 2], ys, xs, cov, S, 0.0))


def ridged(Pq, octaves, seed):
    """1 along thin wandering lines, falling off either side."""
    return 1 - np.abs(fbm(Pq, octaves, seed) - 0.5) * 2


def worley(Pq, seed):
    """Round spots: distance to the nearest point of a jittered grid, a random
    number for that point, and how far above it we are."""
    i = np.floor(Pq).astype(np.int64)
    f = (Pq - i).astype(np.float32)
    best = np.full(len(Pq), 9.0, np.float32)
    rid = np.zeros(len(Pq), np.float32)
    bz = np.zeros(len(Pq), np.float32)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                cx, cy, cz = i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz
                ox = dx + _hash(cx, cy, cz, seed) - f[:, 0]
                oy = dy + _hash(cx, cy, cz, seed + 1) - f[:, 1]
                oz = dz + _hash(cx, cy, cz, seed + 2) - f[:, 2]
                d = np.sqrt(ox * ox + oy * oy + oz * oz)
                mm = d < best
                best = np.where(mm, d, best)
                rid = np.where(mm, _hash(cx, cy, cz, seed + 3), rid)
                bz = np.where(mm, -oz, bz)
    return best, rid, bz


def emboss(hf, p, n, eps=0.14):
    """Painted relief: how much a height field slopes toward a light above."""
    L = np.array([0.20, 0.25, 0.95], np.float32)
    t = L[None, :] - (n @ L)[:, None] * n
    ln = np.linalg.norm(t, axis=1)
    t = t / np.maximum(ln, 1e-3)[:, None]
    return (hf(p + t * eps) - hf(p - t * eps)) * np.clip(ln * 1.6, 0, 1)


def seg_dist(q, a, b):
    a = np.array(a, np.float32)
    b = np.array(b, np.float32)
    ab = b - a
    t = np.clip(((q - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(q - (a + t[:, None] * ab), axis=1), t


def draw_number(lu, lv):
    """A stencilled '47' for the ear tag (seven-segment strokes)."""
    seg = {"a": (0.15, 0.85, 0.85, 1.0), "b": (0.7, 0.5, 0.85, 1.0), "c": (0.7, 0.0, 0.85, 0.5),
           "d": (0.15, 0.0, 0.85, 0.15), "e": (0.15, 0.0, 0.3, 0.5), "f": (0.15, 0.5, 0.3, 1.0),
           "g": (0.15, 0.42, 0.85, 0.58)}
    digits = {"4": "fgbc", "7": "abc"}
    ink = np.zeros(len(lu), bool)
    for n, ch in enumerate("47"):
        x0 = 0.12 + n * 0.40
        gx = (lu - x0) / 0.36
        gy = (lv - 0.22) / 0.46
        for s in digits[ch]:
            a, b, c, d = seg[s]
            ink |= (gx > a) & (gx < c) & (gy > b) & (gy < d)
    return ink


def h_fold(q):
    """Slack skin: swags that hang across the limb."""
    w = 0.5 * vnoise(q * 0.3, 402)
    return fbm(np.stack([q[:, 0] * 0.45, q[:, 1] * 0.45, (q[:, 2] + w) * 2.4], 1), 3, 401)


def h_clump(q):
    """Matted fur: clumps that hang down."""
    return fbm(np.stack([q[:, 0] * 1.7, q[:, 1] * 1.7, q[:, 2] * 0.42], 1), 3, 411)


def bone_colour(p, a_o, seed=300):
    c = mix(C(0.72, 0.66, 0.52), C(0.56, 0.49, 0.36), fbm(p * 0.8, 3, seed + 3))
    c = mix(c, C(0.42, 0.30, 0.20), (1 - sstep(0.35, 0.9, a_o)) * 0.7)                    # brown in the hollows
    c = mix(c, C(0.36, 0.17, 0.11), sstep(0.62, 0.80, fbm(p * 0.7, 3, seed + 5)) * 0.5)   # old blood
    c *= (1 - 0.20 * sstep(0.70, 0.86, vnoise(p * 11.0, seed + 9)))[:, None]             # pits
    c *= (1 - 0.55 * sstep(0.955, 0.99, ridged(p * 0.55, 2, seed + 7)))[:, None]          # a few hairline cracks
    return c


def paint_hide(P, N, lu, lv, W, H, k, bias, ao, lit, fx, part, pid, tpm):
    K = {n: i for i, n in enumerate(KINDS)}
    col = np.zeros((len(P), 3), np.float32)

    def isl(*pre):
        return np.isin(part, [i for i, nm in enumerate(pid) if nm.startswith(pre)])
    HL = to_local(M_HEAD, P)
    JL = to_local(M_JAW, P)
    on_head = isl("skull", "ear_", "cheek", "jowl_l", "jowl_r", "lid_")

    def cyl(mm, fu, fv):
        """Coordinates that wrap round a tube, so its seam does not show: fu
        cells per metre round it, fv per metre along it."""
        a = 2 * math.pi * lu[mm]
        r = W[mm] * fu / (2 * math.pi)
        return np.stack([np.cos(a) * r, np.sin(a) * r, lv[mm] * H[mm] * fv], 1).astype(np.float32)

    def wrap(mm, r, fv):
        a = 2 * math.pi * lu[mm]
        return np.stack([np.cos(a) * r, np.sin(a) * r, lv[mm] * H[mm] * fv], 1).astype(np.float32)
    on_jaw = isl("jaw", "chin", "jowl_j")
    E_L, E_R = LM["E_L"], LM["E_R"]

    def fade_of(tp):
        def fade(lam):          # a detail of wavelength lam metres, only where the sheet can hold it
            return np.clip((tp * lam - 1.6) / 1.6, 0, 1)
        return fade

    # ---------------- hide: matted fur over the back, starved skin under it
    m = np.isin(k, [K["fur"], K["ribskin"], K["ear"], K["flap"], K["lid"]])
    if m.any():
        p, n_, km, a_o = P[m], N[m], k[m], ao[m]
        hl, jl, oh, oj = HL[m], JL[m], on_head[m], on_jaw[m]
        flap, rk, ear = km == K["flap"], km == K["ribskin"], km == K["ear"]
        dorsal = np.clip(-0.75 * n_[:, 1] + 0.55 * n_[:, 2], -1, 1)
        b = fbm(p * 0.15, 4, 3)
        b2 = fbm(p * 0.8, 3, 9)
        streak = 0.6 * vnoise(cyl(m, 3.4, 0.42), 5) + 0.4 * vnoise(cyl(m, 7.8, 0.67), 6)
        slip = isl("leg_r_sock")[m]
        bb_slip = np.where(slip, 0.6, 0.0)
        bb = bias[m].copy()
        bb[flap] = 0.5
        bb[ear] = 0.12
        bb += bb_slip
        # mange on the left of the face, the muzzle and round the eye
        d_el = np.linalg.norm(hl - E_L, axis=1)
        bb += np.where(oh, 0.16 * sstep(0.2, -1.6, hl[:, 0]) * sstep(0.4, 2.0, hl[:, 1])
                       + 0.35 * (1 - sstep(0.5, 1.5, d_el)), 0)
        bald = sstep(0.47, 0.58, b + bb + 0.14 * (b2 - 0.5) - 0.07 - 0.09 * dorsal + 0.10 * (streak - 0.5))
        # fur
        fur = mix(C(0.070, 0.052, 0.040), C(0.30, 0.225, 0.15), streak ** 1.6)
        fur *= (0.72 + 0.5 * fbm(p * 0.5, 3, 21))[:, None]
        fur *= (1 + 2.6 * np.clip(emboss(h_clump, p, n_), -0.16, 0.2))[:, None]
        fade = fade_of(tpm[m])
        zr = np.zeros(m.sum(), np.float32)
        hair = vnoise(cyl(m, 26, 1.5), 509)                                               # single locks
        fur *= (1 + 0.6 * (hair - 0.5) * fade(0.04))[:, None]
        tip = sstep(0.80, 0.95, vnoise(cyl(m, 44, 3.2), 511)) * fade(0.024)
        fur = mix(fur, C(0.44, 0.35, 0.25), tip * 0.5)                                    # dry pale tips
        grey = sstep(0.55, 0.75, fbm(p * 0.22, 3, 31))
        fur = mix(fur, fur * 0.6 + C(0.21, 0.20, 0.18), grey * 0.5)
        # skin: pallid, waxy over the bone, livid where the blood has pooled
        skin = mix(C(0.50, 0.44, 0.40), C(0.52, 0.48, 0.37), fbm(p * 0.3, 3, 41))
        liv = sstep(0.50, 0.70, fbm(p * 0.22, 3, 51))
        skin = mix(skin, C(0.34, 0.24, 0.31), liv * 0.7)
        skin = mix(skin, C(0.46, 0.31, 0.29), sstep(0.60, 0.85, fbm(p * 0.6, 3, 53)) * 0.25)
        vein = sstep(0.87, 0.96, ridged(p * 0.5 + 0.8 * fbm(p * 0.25, 2, 56)[:, None], 3, 55))
        skin = mix(skin, C(0.22, 0.19, 0.30), vein * (0.30 + 0.35 * flap))
        skin *= (0.90 + 0.20 * fbm(p * 2.2, 3, 61))[:, None]
        sag = sstep(0.42, 0.62, fbm(p * 0.17, 2, 403))                                 # slack skin comes in patches
        dj = np.full(len(p), 99.0, np.float32)                                         # and gathers at the joints
        for jn_ in ("biceps_", "loket_", "ruka_", "stehno_", "holen_", "chodidlo_"):
            for sd_ in "lr":
                dj = np.minimum(dj, np.linalg.norm(p - np.array(JOINTS[jn_ + sd_], np.float32), axis=1))
        jn = 1 - sstep(1.2, 4.5, dj)
        sag = np.maximum(sag * 0.55, jn)
        hfv = h_fold(p)
        skin *= (1 + 1.5 * sag * np.clip(emboss(h_fold, p, n_), -0.18, 0.16))[:, None]
        skin *= (1 - 0.12 * sag * (1 - sstep(0.30, 0.46, hfv)))[:, None]              # the bottom of each fold
        # what a man at its feet sees: hide cracked into plates a hand wide, deeper creases, pores and hair roots
        # (strongest low down and in patches: an even net of cracks reads as a tile)
        reg = (0.22 + 0.78 * sstep(0.40, 0.62, fbm(p * 0.33, 2, 521))) * (0.5 + 0.5 * (1 - sstep(5.0, 20.0, p[:, 2])))
        crk = sstep(0.84, 0.97, ridged(p * 6.5 + 1.5 * fbm(p * 0.8, 2, 523)[:, None], 2, 501)) * fade(0.15) * reg
        crk2 = sstep(0.82, 0.96, ridged(p * 1.9, 2, 503)) * (0.4 + 0.6 * reg)
        skin *= (1 - 0.30 * crk - 0.07 * crk2)[:, None]
        skin *= (1 + 0.22 * reg * np.clip(emboss(lambda q: ridged(q * 6.5, 2, 501), p, n_, 0.03), -0.3, 0.3) * fade(0.15))[:, None]
        pore = sstep(0.74, 0.86, vnoise(p * 34.0, 505)) * fade(0.03)
        skin *= (1 - 0.32 * pore)[:, None]
        skin *= (1 + 0.18 * (vnoise(p * 15.0, 507) - 0.5) * fade(0.07))[:, None]
        stray = sstep(0.90, 0.97, vnoise(cyl(m, 30, 2.0), 513)) * fade(0.033)
        skin = mix(skin, C(0.10, 0.08, 0.06), stray * 0.45)                           # the last hairs
        # ribs under the skin of the back
        v_ax = CHEST_UV["vmin"] + lv[m] * CHEST_UV["vspan"]
        phs = (v_ax - RIB_V[0]) / RIB_SP
        cs = np.cos(2 * math.pi * phs)
        ribz = rk & (v_ax < RIB_V[-1] + 0.6)
        ridge = np.where(ribz, sstep(0.25, 0.95, cs), 0)
        gap = np.where(ribz, sstep(0.0, 0.9, -cs), 0)
        bald = np.clip(bald + 0.5 * ridge, 0, 1)
        c_ = mix(fur, skin, bald)
        c_ *= (1 + 0.26 * ridge - 0.40 * gap)[:, None]
        c_ = mix(c_, c_ * C(0.72, 0.60, 0.76), gap * 0.5)
        hi_edge = np.where(ribz, sstep(0.55, 0.9, cs) * ((phs - np.floor(phs)) < 0.5), 0)   # top of each rib catches light
        c_ = mix(c_, c_ * 1.25 + C(0.05, 0.05, 0.04), hi_edge * 0.5 * bald)
        # the edge of the bald patches is inflamed, with fur going in strands
        edge = bald * (1 - bald) * 4
        c_ = mix(c_, C(0.44, 0.22, 0.19), edge * 0.4)
        # sores: a raw pit, a crust round it, a red halo
        d1, rid, dz = worley(p * 0.5, 81)
        rad = 0.10 + 0.20 * rid
        q = d1 / rad * (1 + 0.5 * (fbm(p * 2.2, 2, 82) - 0.5))                # no two the same shape
        has = (rid > 0.52) * sstep(0.42, 0.55, fbm(p * 0.12, 2, 85)) * (0.25 + 0.75 * bald) * (~flap)
        qz = np.clip(dz / rad, -1, 1)
        halo = (1 - sstep(1.0, 2.3, q)) * has
        crust = sstep(0.5, 0.75, q) * (1 - sstep(0.95, 1.25, q)) * has
        pit = (1 - sstep(0.5, 0.78, q)) * has
        c_ = mix(c_, c_ * 0.55 + C(0.26, 0.06, 0.05), halo * 0.65)
        c_ = mix(c_, C(0.56, 0.48, 0.33) * (1 + 0.3 * qz)[:, None], crust * 0.6 * (0.4 + 0.6 * fbm(p * 3.0, 2, 84))[:, None][:, 0])
        c_ = mix(c_, C(0.22, 0.035, 0.03) * ((0.75 + 0.5 * vnoise(p * 4.0, 83)) * (1 - 0.4 * qz))[:, None], pit)
        c_ = mix(c_, C(0.85, 0.66, 0.55), pit * sstep(0.45, 0.2, np.abs(q - 0.3)) * (qz < -0.25) * 0.55)   # wet
        c_ *= (1 + 0.5 * pit * (vnoise(p * 16.0, 515) - 0.5) * fade(0.06))[:, None]                          # raw flesh, close
        hz = np.sqrt(np.clip(d1 * d1 - dz * dz, 0, None)) / rad
        dn_ = np.clip(-dz / rad, 0, None)                                              # how far below the sore
        drip = has * (1 - sstep(0.10, 0.34, hz * (1 + 0.5 * dn_))) * sstep(0.3, 1.0, dn_) * (1 - sstep(1.2, 2.3, dn_))
        c_ = mix(c_, c_ * 0.55 + C(0.06, 0.02, 0.015), drip * 0.5 * (1 - pit))                                # what runs from it
        # the few big wounds: dried black meat, fat and a lip of dead skin
        wf = fbm(p * 0.11, 3, 87) + 0.10 * (fbm(p * 0.9, 2, 88) - 0.5)
        wound = sstep(0.715, 0.745, wf) * (~flap)
        wrim = sstep(0.675, 0.715, wf) * (1 - wound) * (~flap)
        meat = mix(C(0.13, 0.035, 0.03), C(0.28, 0.09, 0.06), fbm(p * 1.6, 3, 89))
        meat = mix(meat, C(0.62, 0.55, 0.38), sstep(0.72, 0.84, vnoise(p * 1.1, 90)) * 0.7)
        meat = mix(meat, C(0.07, 0.03, 0.03), sstep(0.55, 0.75, fbm(p * 0.7, 2, 92)) * 0.8)
        c_ = mix(c_, C(0.66, 0.54, 0.40), wrim * 0.8)
        c_ = mix(c_, meat, wound)
        # hanging skin: thin, veined, darker and dirtier toward the torn hem
        hem = np.where(flap, sstep(0.25, 1.0, 1 - lv[m]), 0)
        c_ = mix(c_, C(0.26, 0.11, 0.09), hem * 0.65)
        c_ = mix(c_, C(0.36, 0.22, 0.22), np.where(ear, 0.5 * sstep(0.2, 0.9, lv[m]), 0))
        # ---------------- the right shin: the hide has slipped off it like a sock and lies in a roll on the foot
        shin = isl("leg_r")[m] & ~flap & ~slip
        if shin.any():
            zz = p[:, 2] + 0.55 * (fbm(p * 0.9, 3, 531) - 0.5) + 0.22 * (fbm(p * 3.0, 2, 532) - 0.5)
            rawm = np.where(shin, sstep(1.9, 2.3, p[:, 2]) * (1 - sstep(6.55, 6.70, zz)), 0)
            fib = vnoise(cyl(m, 9.0, 0.12), 533)                                      # the fibres run down the leg
            rawc = mix(C(0.15, 0.03, 0.03), C(0.40, 0.10, 0.075), fib ** 1.4)
            rawc = mix(rawc, C(0.34, 0.20, 0.15), sstep(0.45, 0.75, fbm(p * 0.5, 3, 539)) * 0.6)               # gone grey-brown where it has dried
            rawc = mix(rawc, C(0.66, 0.60, 0.47), sstep(0.62, 0.80, vnoise(cyl(m, 2.2, 0.09), 534)) * 0.8)     # tendon and its sheath
            rawc = mix(rawc, C(0.55, 0.47, 0.22), sstep(0.74, 0.88, fbm(p * 2.4, 2, 535)) * 0.5)               # fat
            rawc = mix(rawc, C(0.055, 0.02, 0.02), sstep(0.50, 0.74, fbm(p * 0.8, 3, 536)) * 0.8)              # dried black
            rawc *= (1 + 0.5 * (vnoise(p * 14.0, 537) - 0.5) * fade(0.07))[:, None]
            rawc = mix(rawc, C(0.80, 0.66, 0.60), sstep(0.86, 0.95, vnoise(p * 9.0, 538)) * 0.3 * fade(0.1))   # wet
            rawc *= (1 - 0.6 * sstep(6.25, 6.55, zz))[:, None]                          # under the lip of what is left
            c_ = mix(c_, rawc, rawm)
            c_ = mix(c_, C(0.64, 0.57, 0.46), np.where(shin, sstep(6.55, 6.70, zz) * (1 - sstep(6.80, 7.15, zz)), 0) * 0.75)
        if slip.any():
            crease = sstep(0.70, 0.93, ridged(wrap(m, 0.9, 3.4), 2, 541))
            c_ = mix(c_, mix(C(0.50, 0.43, 0.37), C(0.40, 0.30, 0.30), fbm(p * 1.4, 2, 543)), slip * 0.75)
            c_ *= (1 - 0.55 * slip * crease)[:, None]
            c_ = mix(c_, C(0.46, 0.10, 0.09) * (0.8 + 0.4 * fbm(p * 3.0, 2, 542))[:, None],
                     slip * sstep(0.35, 0.9, n_[:, 2]) * 0.5)                           # the wet inside of it, turned out
        # ---------------- the left shin: the station's shackle. The leg has swollen round it and it weeps rust.
        shk = isl("leg_l")[m] & ~flap
        if shk.any():
            dz_ = p[:, 2] - 3.72
            band = np.where(shk, 1 - sstep(0.30, 0.95, np.abs(dz_)), 0)
            c_ = mix(c_, mix(C(0.34, 0.09, 0.11), C(0.52, 0.30, 0.30), fbm(p * 2.0, 2, 545)), band * 0.85)
            c_ = mix(c_, C(0.16, 0.03, 0.03), np.where(shk, 1 - sstep(0.16, 0.42, np.abs(dz_)), 0) * 0.8)
            run = np.where(shk, sstep(-2.6, -0.4, dz_) * (dz_ < -0.3), 0) * sstep(0.45, 0.7, vnoise(cyl(m, 2.6, 0.12), 546))
            c_ = mix(c_, C(0.40, 0.19, 0.07), run * 0.6)
        # ---------------- the face
        if oh.any() or oj.any():
            x, y, z = hl[:, 0], hl[:, 1], hl[:, 2]
            fn = fbm(p * 0.7, 3, 301)
            fn2 = fbm(p * 2.1, 2, 302)
            fn3 = fbm(p * 6.0, 2, 304)
            zt = -1.38 - 0.08 * (y - 3.3)                       # the line of the upper teeth
            jowl = isl("jowl")[m]
            # an old bear: the muzzle has gone grey
            mz = oh & (z > zt + 0.3) & ~jowl
            gr = np.where(mz, sstep(3.6, 5.6, y), 0) * (0.45 + 0.55 * fbm(p * 1.4, 2, 77))
            c_ = mix(c_, C(0.47, 0.45, 0.41) * (0.55 + 0.6 * streak)[:, None], gr * 0.65 * (1 - 0.5 * bald))
            # black wet lips, and the loose jowls that hang from them
            lipz = np.where(oh & (y > 2.4), 1 - sstep(zt + 0.25, zt + 0.6, z), 0)
            lipz = np.maximum(lipz, np.where(oh, sstep(6.1, 6.6, y) * (z < -0.25), 0))
            lipz = np.maximum(lipz, jowl * 1.0)
            lipz = np.maximum(lipz, np.where(oj & (jl[:, 1] > 1.0), sstep(-0.1, 0.2, jl[:, 2]), 0))
            lipc = mix(C(0.045, 0.035, 0.035), C(0.13, 0.10, 0.10), fbm(p * 3.0, 3, 78))
            lipc = mix(lipc, C(0.36, 0.14, 0.15), sstep(0.6, 0.85, fbm(p * 1.3, 3, 76)) * 0.6)      # where the pigment has gone
            lipc = mix(lipc, C(0.45, 0.43, 0.40), sstep(0.78, 0.92, fn3) * 0.45)                    # wet
            c_ = mix(c_, lipc, np.clip(lipz, 0, 1) * 0.95)
            # LEFT: swollen lids, the red of a slipped lower lid, the track of what runs from the eye
            lidk = (km == K["lid"])
            sock = np.where(oh, 1 - sstep(0.38, 1.15, d_el), 0)
            c_ = mix(c_, c_ * C(0.62, 0.42, 0.45), sock * 0.75)
            c_ = mix(c_, mix(C(0.40, 0.20, 0.24), C(0.56, 0.36, 0.36), fn2), lidk * 0.85)                # swollen lids
            c_ = mix(c_, C(0.07, 0.045, 0.045), np.where(oh, 1 - sstep(0.24, 0.36, d_el), 0) * 0.95)
            c_ = mix(c_, C(0.07, 0.045, 0.045), lidk * (1 - sstep(0.0, 0.3, lv[m])) * 0.9)                # the lid margin
            low = np.where(oh, 1 - sstep(0.30, 0.48, np.linalg.norm((hl - E_L - np.array([0.0, 0.08, -0.24], np.float32))
                                                                  * np.array([0.8, 0.8, 1.7], np.float32), axis=1)), 0)
            c_ = mix(c_, C(0.40, 0.05, 0.05) * (0.7 + 0.6 * fbm(p * 5.0, 2, 311))[:, None], low * sstep(-0.08, -0.18, z - E_L[2]) * 0.9)
            dt, tt = seg_dist(hl, E_L + np.array([0.10, 0.26, -0.36], np.float32), (-1.75, 5.2, -0.8))
            dt = dt + 0.07 * (fn2 - 0.5) - 0.05 * (1 - tt)
            trk = np.where(oh, 1 - sstep(0.10, 0.19, dt), 0)
            c_ = mix(c_, C(0.60, 0.53, 0.35), np.where(oh, 1 - sstep(0.17, 0.30, dt), 0) * (1 - trk) * 0.55)
            c_ = mix(c_, C(0.09, 0.055, 0.045), trk * 0.9)
            # the cut the station made: shaved, stitched, never healed
            top = oh & (z > 0.9) & (x < 0.3)
            dq, tq = seg_dist(hl[:, :2], (-0.7, 2.0), (-1.7, -0.6))
            shave = np.where(top, 1 - sstep(0.42, 0.58, dq + 0.06 * (fn2 - 0.5)), 0)
            c_ = mix(c_, C(0.47, 0.41, 0.40) * (0.9 + 0.2 * fn2)[:, None], shave * 0.9)
            c_ = mix(c_, C(0.60, 0.34, 0.32), np.where(top, 1 - sstep(0.07, 0.17, dq), 0) * 0.85)
            c_ = mix(c_, C(0.15, 0.03, 0.03), np.where(top, 1 - sstep(0.025, 0.06, dq), 0))
            tick = (np.abs((tq * 7.0) % 1.0 - 0.5) < 0.11) & (dq < 0.27) & top & (tq > 0.03) & (tq < 0.97)
            c_[tick] = (0.035, 0.03, 0.03)
            # RIGHT: rot. The hide has gone from the brow and cheek round the dead eye, and the lip
            # from the teeth. What shows is stained bone under dried meat, not a clean skull.
            d_er = np.linalg.norm(hl - E_R, axis=1)
            la = rot_base(hl)                                   # the same shape the modeller sank into the skull
            F = np.where(oh & (x > 0.2) & ~jowl & ~lidk, la + 0.5 * (fn - 0.5) + 0.3 * (fn2 - 0.5) + 0.15 * (fn3 - 0.5) - 0.02, -1.0)
            dj, _ = seg_dist(jl, (2.0, -0.1, -0.1), (1.35, 3.4, -0.1))
            Fj = np.where(oj & ~jowl & (jl[:, 0] > 0.6) & (jl[:, 2] < 0.3), 1 - dj / 0.6 + 0.6 * (fn - 0.5) - 0.1, -1.0)
            F = np.maximum(F, Fj)
            bone = bone_colour(p, a_o) * C(0.86, 0.80, 0.70)
            strand = fbm(np.stack([x * 1.0 + z * 2.6, y * 4.0 - z * 1.2, z * 0.5], 1), 3, 315)
            jerky = sstep(0.44, 0.60, fbm(p * 1.0, 3, 317) + 0.3 * (strand - 0.5) + 0.2 * sstep(0.3, 1.0, la)
                          + 0.55 * (0.72 - np.clip(a_o, 0, 1)))
            bone = bone * 0.9
            bone = mix(bone, mix(C(0.13, 0.04, 0.035), C(0.34, 0.13, 0.09), strand), jerky * 0.93)
            bone *= (0.16 + 0.84 * sstep(0.30, 0.80, d_er))[:, None]                      # the socket
            rootz = sstep(zt + 0.02, zt + 0.2, z) * (1 - sstep(zt + 0.6, zt + 1.05, z)) * (y > 2.4) * oh
            rb = np.zeros(len(y), np.float32)
            for ty, tw in ((6.05, 0.30), (5.0, 0.13), (4.55, 0.15), (4.0, 0.24), (3.4, 0.25), (2.8, 0.22)):
                rb = np.maximum(rb, np.exp(-((y - ty) / tw) ** 2))
            bone = mix(bone, C(0.66, 0.59, 0.43) * (0.72 + 0.4 * rb)[:, None], rootz * 0.85)  # the roots of the teeth, each under its tooth
            bone *= (1 - 0.35 * rootz * (1 - rb) * (y < 6.5))[:, None]
            gum = (1 - sstep(zt + 0.10, zt + 0.30, z)) * (y > 2.4) * oh
            bone = mix(bone, C(0.33, 0.07, 0.08) * (0.7 + 0.6 * vnoise(p * 3.5, 79))[:, None], gum * 0.9)
            bone = mix(C(0.10, 0.035, 0.03) * (0.7 + 0.6 * strand)[:, None], bone,
                       0.2 + 0.8 * sstep(0.55, 0.88, np.clip(a_o, 0, 1) + 0.22 * (fn2 - 0.5)))
            ring = sstep(0.50, 0.66, d_er) * (1 - sstep(0.72, 1.0, d_er)) * sstep(-0.1, 0.25, z - E_R[2])
            bone = mix(bone, C(0.62, 0.56, 0.43), ring * 0.65)                           # the rim of the socket, above
            bone = mix(bone, C(0.018, 0.012, 0.012), (1 - sstep(0.30, 0.60, d_er)) * 0.97)  # and the hole
            c_ = mix(c_, mix(C(0.55, 0.34, 0.31), C(0.42, 0.20, 0.18), fn2), sstep(-0.45, -0.05, F) * 0.85)
            ek = sstep(0.38, 0.62, fbm(p * 1.3, 2, 321))               # where the edge is a lifted lip of hide, and where it only thins away
            c_ = mix(c_, C(0.11, 0.06, 0.05), sstep(-0.06, 0.02, F) * (0.35 + 0.65 * ek))
            c_ = mix(c_, C(0.50, 0.38, 0.29), sstep(-0.07, -0.03, F) * (1 - sstep(-0.01, 0.03, F)) * 0.6 * ek)
            shadow = sstep(0.06, 0.10, F) * (1 - sstep(0.10, 0.30, F))
            wet = sstep(0.06, 0.12, F) * (1 - sstep(0.16, 0.42, F))
            bone = mix(bone, C(0.30, 0.055, 0.045), wet * 0.8)
            bone *= (1 - 0.55 * shadow)[:, None]
            c_ = mix(c_, bone, sstep(0.05 - 0.22 * (1 - ek), 0.09, F))
            # the brow shadows the eyes
            for E in (E_L, E_R):
                de = np.linalg.norm(hl - E, axis=1)
                c_ *= np.where(oh, 0.6 + 0.4 * sstep(0.22, 0.8, de + 0.5 * np.clip(E[2] - z, 0, 1)), 1.0)[:, None]
            # ears: scabbed, the inside dark
            c_ = mix(c_, C(0.20, 0.07, 0.06), np.where(ear, sstep(0.45, 0.75, fbm(p * 2.0, 3, 319)), 0) * 0.8)
            c_ = mix(c_, C(0.10, 0.05, 0.05), np.where(ear, sstep(0.55, 1.0, lv[m]), 0) * 0.8)
        col[m] = c_
    # ---------------- the bone of the rib gates
    m = (k == K["bone"])
    if m.any():
        p = P[m]
        st = vnoise(wrap(m, 1.75, 0.5), 103)
        fade = fade_of(tpm[m])
        isrib = isl("rib_")[m]
        c_ = mix(C(0.60, 0.55, 0.43), C(0.40, 0.34, 0.25), fbm(p * 0.8, 3, 101))
        c_ *= (0.82 + 0.26 * st)[:, None]
        cart = np.where(isrib, sstep(0.70, 0.80, lv[m]), 0) + (~isrib) * isl("arch_")[m]      # cartilage at the front ends
        c_ = mix(c_, C(0.66, 0.55, 0.30) * (0.8 + 0.4 * fbm(p * 2.0, 2, 102))[:, None], np.clip(cart, 0, 1) * 0.75)
        crack = sstep(0.90, 0.98, ridged(wrap(m, 0.5, 0.22), 2, 107))
        c_ *= (1 - 0.6 * crack)[:, None]
        c_ *= (1 - 0.30 * sstep(0.70, 0.86, vnoise(p * 9.0, 109)) * fade(0.11))[:, None]      # porous
        c_ = mix(c_, C(0.36, 0.26, 0.15), sstep(0.40, 0.70, fbm(p * 0.45, 3, 104)) * 0.6)     # stain
        root = np.where(isrib, 1 - sstep(0.05, 0.34, lv[m]), 0)
        tis = sstep(0.42, 0.60, fbm(p * 0.9, 3, 105) + 0.5 * root)
        c_ = mix(c_, mix(C(0.12, 0.04, 0.035), C(0.30, 0.10, 0.065), st), tis * 0.92)          # dried meat
        soot = sstep(0.15, 0.9, fx[m]) * (0.55 + 0.45 * fbm(p * 1.1, 3, 111))
        c_ = mix(c_, C(0.055, 0.045, 0.04), soot * 0.9)
        col[m] = c_
    m = (k == K["eyeball"])
    if m.any():
        p = P[m]
        left = HL[m][:, 0] < 0
        r = np.sqrt((lu[m] - 0.5) ** 2 + (lv[m] - 0.5) ** 2) * 2
        d2 = np.sqrt((lu[m] - 0.68) ** 2 + (lv[m] - 0.74) ** 2) * 2                    # rolled up and out
        scl = mix(C(0.60, 0.54, 0.44), C(0.46, 0.17, 0.14), sstep(0.35, 1.0, r))        # yellowed, bloodshot
        scl *= (1 - 0.45 * sstep(0.86, 0.96, ridged(p * 5.0, 2, 253)))[:, None]
        iris = mix(C(0.40, 0.45, 0.47), C(0.13, 0.12, 0.10), sstep(0.26, 0.50, d2))     # a cataract over a dark iris
        c_ = mix(iris, scl, sstep(0.48, 0.58, d2))
        c_ = mix(c_, C(0.92, 0.92, 0.88), (1 - sstep(0.05, 0.11, np.sqrt((lu[m] - 0.38) ** 2 + (lv[m] - 0.60) ** 2))) * 0.85)
        ruin = mix(C(0.045, 0.02, 0.02), C(0.24, 0.06, 0.05), fbm(p * 5.0, 3, 255))     # the other has collapsed
        ruin = mix(ruin, C(0.50, 0.45, 0.32), sstep(0.62, 0.8, fbm(p * 3.0, 2, 257)) * 0.5 * sstep(0.3, 0.9, r))
        c_[~left] = ruin[~left]
        col[m] = c_
    m = (k == K["spine"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.05, 0.035, 0.03), C(0.15, 0.09, 0.06), fbm(p * 1.5, 3, 111))
        col[m] = mix(c_, C(0.75, 0.25, 0.03), sstep(0.55, 0.8, fbm(p * 1.1, 3, 113)) * 0.4)
    m = (k == K["claw"])
    if m.any():
        p = P[m]
        st = vnoise(wrap(m, 1.4, 0.4) + p[:, :1] * 0.3, 131)
        c_ = mix(C(0.085, 0.07, 0.06), C(0.50, 0.44, 0.33), sstep(0.45, 1.0, lv[m]) * 0.9)
        c_ *= (0.72 + 0.5 * st)[:, None]
        rings = 0.5 + 0.5 * np.cos(lv[m] * H[m] * 7.0 + 2.0 * st)
        c_ *= (1 - 0.18 * sstep(0.6, 0.95, rings))[:, None]
        fade = fade_of(tpm[m])
        c_ *= (1 + 0.5 * (vnoise(wrap(m, 7.3, 0.8), 135) - 0.5) * fade(0.03))[:, None]
        c_ *= (1 - 0.5 * sstep(0.90, 0.98, ridged(wrap(m, 0.8, 0.5), 2, 137)))[:, None]
        c_ = mix(c_, C(0.20, 0.07, 0.05), (1 - sstep(0.0, 0.3, lv[m])) * 0.22
                 + sstep(0.62, 0.8, fbm(p * 0.8, 3, 133)) * 0.4)
        # the quick: the horn has lifted from the bed and it is raw where they meet
        qk = (1 - sstep(0.02, 0.11, lv[m] + 0.06 * (vnoise(wrap(m, 1.2, 2.0), 141) - 0.5))) * sstep(0.40, 0.62, vnoise(p * 1.1, 144))
        c_ = mix(c_, C(0.27, 0.045, 0.04) * (0.7 + 0.6 * vnoise(p * 8.0, 138))[:, None], qk * 0.85)
        # one in three is split down its length, the split packed with dirt and dried blood
        split = np.isin(part[m], [i for i, nm in enumerate(pid) if nm.startswith(("claw_", "toeclaw_")) and crc(nm) % 3 == 0])
        du = np.abs(((lu[m] - 0.30 + 0.5) % 1.0) - 0.5) + 0.012 * (vnoise(wrap(m, 0.5, 2.0), 139) - 0.5)
        along = sstep(0.04, 0.16, lv[m]) * (1 - sstep(0.62, 0.86, lv[m]))
        c_ = mix(c_, C(0.30, 0.05, 0.04), split * along * (1 - sstep(0.02, 0.07, du)) * 0.7)
        c_ = mix(c_, C(0.035, 0.02, 0.02), split * along * (1 - sstep(0.006, 0.022, du)))
        # and what he has walked through has dried on the points
        gore = sstep(0.50, 0.85, lv[m] + 0.35 * (fbm(p * 1.3, 3, 140) - 0.5)) * (p[:, 2] > 0.9)
        c_ = mix(c_, mix(C(0.13, 0.03, 0.025), C(0.26, 0.07, 0.05), vnoise(p * 6.0, 142)), gore * 0.72)
        col[m] = c_
    m = (k == K["tooth"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.20, 0.11, 0.06), C(0.72, 0.65, 0.46), sstep(0.05, 0.75, lv[m]))
        c_ *= (0.82 + 0.3 * vnoise(p * 4, 141))[:, None]
        c_ *= (1 - 0.5 * sstep(0.93, 0.985, ridged(wrap(m, 0.4, 0.6), 2, 143)))[:, None]
        c_ = mix(c_, C(0.30, 0.20, 0.10), sstep(0.5, 0.8, fbm(p * 2.5, 2, 145)) * 0.45)                   # tartar
        c_ = mix(c_, C(0.40, 0.07, 0.08), (1 - sstep(0.0, 0.16, lv[m])) * 0.8)                           # the gum line
        col[m] = c_
    m = (k == K["mouth"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.045, 0.012, 0.018), C(0.22, 0.06, 0.07), fbm(p * 1.6, 3, 151))
        c_ *= (0.8 + 0.4 * (0.5 + 0.5 * np.cos(HL[m][:, 1] * 2 * math.pi / 0.42)))[:, None]     # ridges of the palate
        col[m] = c_
    m = (k == K["nose"])
    if m.any():
        p, hl = P[m], HL[m]
        c_ = mix(C(0.03, 0.026, 0.026), C(0.10, 0.085, 0.08), fbm(p * 3.0, 3, 163))
        c_ *= (1 - 0.6 * sstep(0.90, 0.97, ridged(p * 2.6, 2, 164)))[:, None]                    # dry and cracked
        c_ = mix(c_, C(0.30, 0.29, 0.28), sstep(0.5, 0.95, N[m][:, 2]) * 0.35)                   # worn grey on top
        for sx in (-1, 1):
            dn = np.linalg.norm((hl - np.array([sx * 0.46, 7.38, -0.5], np.float32)) * np.array([1, 0.6, 1.3], np.float32), axis=1)
            c_ *= (0.05 + 0.95 * sstep(0.14, 0.26, dn))[:, None]
        c_ = mix(c_, C(0.30, 0.05, 0.05), (1 - sstep(0.2, 0.5, np.linalg.norm(hl - np.array([0.85, 7.0, -0.2], np.float32), axis=1))) * 0.8)
        col[m] = c_
    m = (k == K["sinew"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.24, 0.055, 0.045), C(0.60, 0.38, 0.27), fbm(p * 2.2, 3, 165))
        c_ = c_ * (0.72 + 0.45 * vnoise(wrap(m, 0.5, 1.5), 166))[:, None]
        gut = isl("sinew_gut")[m]
        if gut.any():
            g_ = mix(C(0.27, 0.15, 0.17), C(0.13, 0.05, 0.07), fbm(p * 1.2, 3, 167))
            g_ = mix(g_, C(0.05, 0.035, 0.035), sstep(0.5, 0.75, fbm(p * 0.6, 3, 168)) * 0.85)           # gone black
            g_ *= (0.75 + 0.5 * (0.5 + 0.5 * np.cos(lv[m] * H[m] * 5.0 + 3.0 * vnoise(p * 1.5, 169))))[:, None]   # its bands
            c_[gut] = g_[gut]
        col[m] = c_
    m = (k == K["iron"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.085, 0.065, 0.055), C(0.33, 0.15, 0.06), fbm(p * 2.5, 3, 601))
        c_ = mix(c_, C(0.52, 0.27, 0.09), sstep(0.62, 0.80, vnoise(p * 9.0, 602)) * 0.55)                 # scale
        c_ *= (1 - 0.45 * sstep(0.70, 0.90, vnoise(p * 23.0, 603)))[:, None]                             # pitting
        col[m] = c_
    m = (k == K["wood"])
    if m.any():
        p = P[m]
        gr = vnoise(wrap(m, 3.0, 0.22), 611)
        c_ = mix(C(0.13, 0.105, 0.085), C(0.33, 0.28, 0.22), gr)
        c_ *= (1 - 0.5 * sstep(0.88, 0.97, ridged(wrap(m, 1.2, 0.12), 2, 613)))[:, None]                 # checks along the grain
        c_ = mix(c_, C(0.66, 0.55, 0.36) * (0.7 + 0.6 * gr)[:, None], sstep(0.80, 0.93, lv[m]) * isl("leg_r_pole")[m])   # the fresh break
        col[m] = c_
    m = (k == K["tongue"])
    if m.any():
        p = P[m]
        c_ = mix(C(0.30, 0.17, 0.21), C(0.14, 0.085, 0.12), fbm(p * 2.0, 3, 161))
        c_ *= (0.62 + 0.38 * sstep(0.0, 0.3, np.abs(lu[m] - 0.25)))[:, None]                     # the groove
        c_ = mix(c_, C(0.05, 0.035, 0.04), sstep(0.62, 1.0, lv[m]) * 0.85)                       # the tip has died
        col[m] = c_
    m = (k == K["tag"])
    if m.any():
        c_ = np.repeat(C(0.80, 0.60, 0.10), m.sum(), 0)
        c_ *= (0.75 + 0.35 * fbm(P[m] * 3.0, 3, 171))[:, None]
        c_ = mix(c_, C(0.25, 0.16, 0.08), sstep(0.5, 0.75, fbm(P[m] * 1.6, 3, 173)) * 0.6)       # grime
        edge = (lu[m] < 0.06) | (lu[m] > 0.94) | (lv[m] < 0.05) | (lv[m] > 0.95)
        ink = draw_number(lu[m], lv[m]) | edge
        hole = ((lu[m] - 0.5) ** 2 + ((lv[m] - 0.88) * 1.5) ** 2) < 0.006
        c_[ink | hole] = (0.07, 0.06, 0.05)
        col[m] = c_

    # ---------------- everything: scorch, shadow, sky, mud, then the light of the furnace
    hidek = np.isin(k, [K["fur"], K["ribskin"], K["ear"], K["flap"], K["lid"]])
    rkm = (k == K["ribskin"])
    e = np.minimum(lu, 1 - lu)
    nz_ = fbm(P * 1.2, 2, 181)
    char = np.where(rkm, 1 - sstep(0.012, 0.085, e + 0.035 * (nz_ - 0.5)), 0)
    blister = np.where(rkm, 1 - sstep(0.06, 0.16, e + 0.05 * (nz_ - 0.5)), 0) * (1 - char)
    sx_ = CHEST_UV["vmin"] + lv * CHEST_UV["vspan"]
    halo = np.zeros(len(P), np.float32)
    for (sg, u0, u1) in SLITS:
        du = np.maximum(np.maximum(u0 - lu, lu - u1), 0) * 40.0
        # soot climbs: the stain reaches further above a hole than below it
        dv = (sx_ - sg)
        dv = np.where(dv > 0, dv / 1.25, -dv / 0.55)
        dd = np.sqrt(dv ** 2 + (du / 0.6) ** 2)
        halo = np.maximum(halo, np.where(rkm, 1 - sstep(0.55, 1.7, dd), 0))
    soot_x = np.where(hidek & ~rkm, sstep(0.30, 1.2, fx) * (0.5 + 0.5 * nz_), 0)                 # whatever the fire can see
    col = mix(col, mix(C(0.56, 0.25, 0.20), C(0.70, 0.52, 0.40), sstep(0.5, 0.8, vnoise(P * 2.6, 183))), blister * 0.8)
    crk = sstep(0.80, 0.95, ridged(P * 1.6, 2, 185))
    black = C(0.05, 0.04, 0.035) * (1 + 1.2 * crk)[:, None]
    col = mix(col, black, np.clip(char + 0.85 * halo + 0.8 * soot_x, 0, 1) * 0.92)
    # ambient shadow, with grime where it is sheltered; sky on what faces up, ash settled there
    a2 = np.clip(ao, 0, 1) ** 1.25
    col *= (0.34 + 0.66 * a2)[:, None]
    col = mix(col, col * C(0.62, 0.50, 0.44), (1 - a2) * 0.6)
    upf = np.clip(N[:, 2], -1, 1)
    col *= (0.80 + 0.14 * upf + 0.10 * np.clip(upf, 0, 1) ** 2)[:, None]
    ash = np.clip(upf, 0, 1) ** 2.0 * sstep(0.35, 0.7, fbm(P * 0.35, 3, 187)) * hidek * sstep(14.0, 24.0, P[:, 2])
    col = mix(col, C(0.40, 0.385, 0.36), ash * 0.30)
    fade = fade_of(tpm)
    mud = (1 - sstep(0.5, 8.5, P[:, 2])) * (0.40 + 0.60 * fbm(P * 0.9, 3, 91)) * (k != K["tag"])
    mud = np.clip(mud + 0.5 * sstep(0.62, 0.72, fbm(P * 0.5, 3, 94)) * (1 - sstep(3.0, 12.0, P[:, 2])), 0, 0.9)   # splashes
    mudc = C(0.19, 0.16, 0.12) * (0.75 + 0.5 * fbm(P * 2.5, 2, 93))[:, None]
    mudc = mudc * (1 - 0.2 * sstep(0.86, 0.97, ridged(P * 4.2 + 1.2 * fbm(P * 0.7, 2, 98)[:, None], 2, 95)) * fade(0.2)
                   * sstep(0.35, 0.6, fbm(P * 0.45, 2, 99)))[:, None]                                    # dried and cracked, in places
    mudc = mudc * (1 + 0.3 * (fbm(P * 7.0, 3, 97) - 0.5) * fade(0.1))[:, None]                           # clods
    mudc = mudc * (1 + 0.3 * (vnoise(P * 21.0, 96) - 0.5) * fade(0.05))[:, None]                         # grit
    wetm = (1 - sstep(0.3, 1.6, P[:, 2]))
    mudc = mix(mudc, C(0.09, 0.075, 0.06), wetm * 0.6)                                                   # still wet at the sole
    col = mix(col, mudc, sstep(0.25, 0.6, mud) * 0.92 * np.where(isl("leg_r_sock"), 0.35, 1.0))
    # the furnace on everything that can see it. Weak light is red, strong light is yellow.
    Lf = lit.copy()
    tc = np.array(M_HEAD @ Vector((0, 1.0, -1.1)), np.float32)       # and the glow that comes up the gullet
    dth = P - tc
    dl = np.linalg.norm(dth, axis=1) + 1e-3
    inm = np.isin(k, [K["mouth"], K["tongue"], K["tooth"]]) | ((on_head | on_jaw) & (np.minimum(HL[:, 2] + 1.45, 0.35 - JL[:, 2]) < 0))
    ndl = np.clip(-(N * dth).sum(1) / dl * 0.8 + 0.2, 0, 1)
    Lf += np.where(inm, ndl * np.clip(4.0 / (dl * dl + 2.5), 0, 1.0), 0)
    Lf = np.clip(Lf * (0.55 + 0.55 * np.clip(0.5 - N[:, 2], 0, 1)), 0, 1.6)        # strongest on what faces down
    # By day the sun drowns a weak glow, and a weak red glow on brown hide is
    # rust. So: nothing below a threshold, nothing on what the sky can see,
    # and what is left is orange to yellow light with a soft edge, never red.
    Lf *= sstep(0.16, 0.50, Lf)
    Lf *= np.where(isl("sinew_gut"), 0.15, 1.0)
    Lf *= 1 - 0.85 * sstep(0.55, 0.9, np.clip(ao, 0, 1)) * sstep(-0.1, 0.6, N[:, 2])
    lcol = mix(C(1.0, 0.44, 0.07), C(1.0, 0.80, 0.34), sstep(0.25, 1.2, Lf))
    alb = 0.45 + 0.55 * np.clip(col * 2.6, 0, 1)
    col = col * (1 - 0.7 * np.clip(Lf, 0, 1))[:, None] + lcol * alb * np.clip(Lf * 1.15, 0, 1.5)[:, None]
    # the lip of the opening and of every hole glows on its very edge
    hotline = np.where(rkm, 1 - sstep(0.0, 0.012, e), 0)
    col = mix(col, C(1.0, 0.5, 0.08), hotline * 0.85)
    col = mix(col, C(0.95, 0.38, 0.05), sstep(0.78, 1.0, halo) * 0.6)
    return col


RAMP_X = np.array([0.0, 0.14, 0.30, 0.48, 0.64, 0.80, 0.92, 1.0], np.float32)
RAMP_C = np.array([(0.035, 0.008, 0.004), (0.22, 0.02, 0.0), (0.62, 0.09, 0.005), (0.95, 0.28, 0.015),
                   (1.0, 0.50, 0.04), (1.0, 0.72, 0.18), (1.0, 0.90, 0.52), (1.0, 0.98, 0.86)], np.float32)


def ramp(h):
    h = np.clip(h, 0, 1)
    return np.stack([np.interp(h, RAMP_X, RAMP_C[:, i]) for i in range(3)], 1).astype(np.float32)


def paint_furnace(P, N, lu, lv, W, H, k, lit, fx, part, pid):
    K = {n: i for i, n in enumerate(KINDS)}
    col = np.zeros((len(P), 3), np.float32)
    core_c = np.array(M_CHEST @ cp(0.1, 1.2, 5.4), np.float32)
    m = (k == K["cavity"])
    if m.any():
        p = P[m]
        lp = to_local(M_CHEST, p)
        v_ax = CHEST_UV["vmin"] + lv[m] * CHEST_UV["vspan"]
        dc = np.linalg.norm(p - core_c, axis=1)
        near = 1 - sstep(3.0, 12.0, dc)
        heat = 0.40 + 0.26 * near + 0.24 * np.clip(lit[m], 0, 1.3)
        cell = ridged(p * 0.85, 3, 203)                                   # a bed of embers: crust with bright seams
        heat += 0.17 * sstep(0.70, 0.93, cell) - 0.09 * (1 - sstep(0.2, 0.5, cell))
        fl = fbm(np.stack([lp[:, 0] * 0.6 + 0.7 * vnoise(lp * 0.35, 208), lp[:, 1] * 0.6, lp[:, 2] * 0.17], 1), 3, 209)
        rise = sstep(3.5, 6.5, lp[:, 2]) * (1 - sstep(10.5, 15.0, lp[:, 2]))
        heat += 0.36 * sstep(0.50, 0.70, fl) * rise                       # flames climbing the wall
        ph = (v_ax - RIB_V[0]) / RIB_SP
        cs = np.cos(2 * math.pi * ph)
        inr = (v_ax < RIB_V[-1] + 0.6)
        bar = sstep(0.62, 0.94, cs) * inr
        heat = heat * (1 - 0.72 * bar) + 0.06 * bar                        # the ribs: charred bars, thin against the fire
        lowside = ((ph - np.floor(ph)) > 0.5)
        edge = sstep(0.05, 0.30, cs) * (1 - sstep(0.30, 0.62, cs)) * inr
        heat += 0.30 * edge * lowside * (0.35 + 0.65 * near)               # their under edges catch the fire
        col[m] = ramp(heat)
    m = (k == K["core"])
    if m.any():
        p = P[m]
        lp = to_local(M_CHEST, p)
        crust = sstep(0.46, 0.60, fbm(p * 0.75, 3, 213))
        seam = sstep(0.80, 0.94, ridged(p * 0.9, 3, 215))
        heat = 0.80 + 0.16 * (fbm(p * 1.6, 3, 211) - 0.5) - 0.34 * crust + 0.5 * seam
        groove = 1 - sstep(0.04, 0.13, np.abs(lu[m] - 0.30 - 0.10 * (lv[m] - 0.4)))       # the furrow down the heart
        heat -= 0.38 * groove * sstep(0.08, 0.2, lv[m]) * (1 - sstep(0.62, 0.75, lv[m]))
        hot = 1 - sstep(0.4, 2.6, np.linalg.norm(lp - np.array([0.2, 3.4, 4.6], np.float32), axis=1))
        heat += 0.42 * hot
        heat -= 0.55 * sstep(0.60, 0.95, lv[m])                                           # the stalk it hangs by
        col[m] = ramp(heat)
    m = (k == K["flame"])
    if m.any():
        heat = 0.98 - 0.80 * lv[m] ** 0.8 + 0.12 * (fbm(P[m] * 1.4, 2, 217) - 0.5)
        col[m] = ramp(heat)
    m = (k == K["throat"])
    if m.any():
        r = np.sqrt((lu[m] - 0.5) ** 2 + (lv[m] - 0.5) ** 2) * 2
        col[m] = ramp(0.60 - 0.60 * r ** 0.8 + 0.2 * (fbm(P[m] * 3, 2, 221) - 0.5))
    for kind in ("membrane", "glowskin"):
        m = (k == K[kind])
        if not m.any():
            continue
        p = P[m]
        see = np.clip(fx[m] * 1.3, 0, 1)
        if kind == "membrane":
            across = np.clip(1 - np.abs(lv[m] - 0.5) * 2, 0, 1) ** 0.6
            heat = 0.40 + 0.42 * across + 0.22 * (fbm(p * 0.9, 3, 235) - 0.5)
        else:
            hang = np.clip(lv[m], 0, 1)                                    # 1 at the root, 0 at the hem
            fold = fbm(np.stack([lu[m] * W[m] * 1.5, lv[m] * H[m] * 0.25, p[:, 0] * 0.2], 1), 3, 241)
            heat = 0.16 + 0.52 * sstep(0.0, 0.5, hang) * (0.55 + 0.45 * see) + 0.30 * (fold - 0.5)
            heat -= 0.25 * (1 - sstep(0.0, 0.18, hang))                    # the torn hem is thick and black
        vein = sstep(0.82, 0.94, ridged(p * 0.85 + 0.6 * fbm(p * 0.4, 2, 238)[:, None], 3, 237))
        heat = heat * (1 - 0.55 * vein)
        heat = np.clip(heat, 0, 0.84)                                      # blood red to amber, never white
        col[m] = ramp(heat) * (0.82 + 0.3 * fbm(p * 3.0, 2, 239))[:, None]
    for kind, inward in (("lip", lv), ("lipu", lu)):
        m = (k == K[kind])
        if not m.any():
            continue
        p = P[m]
        seam = sstep(0.72, 0.93, ridged(p * 1.5, 3, 245))
        w = np.clip(inward[m], 0, 1)
        heat = 0.05 + 0.10 * w + 0.56 * seam * (0.2 + 0.8 * w) + 0.40 * sstep(0.88, 1.0, w)
        col[m] = ramp(heat * (0.6 + 0.6 * fbm(p * 0.7, 2, 247)))
    m = (k == K["eye"])
    if m.any():
        r = np.sqrt((lu[m] - 0.5) ** 2 + (lv[m] - 0.5) ** 2) * 2
        c_ = ramp(1.0 - 0.95 * sstep(0.12, 0.85, r))                       # an ember deep in the bare socket
        d2 = np.sqrt((lu[m] - 0.62) ** 2 + (lv[m] - 0.40) ** 2) * 2        # the dead eye has drifted
        dead = mix(C(0.34, 0.39, 0.40), C(0.20, 0.22, 0.23), sstep(0.15, 0.55, d2))
        dead = mix(dead, C(0.30, 0.06, 0.05), sstep(0.62, 0.95, r))        # blood in the white
        dead *= (0.85 + 0.3 * fbm(P[m] * 6.0, 2, 251))[:, None]
        left = to_local(M_HEAD, P[m])[:, 0] < 0
        c_[left] = dead[left]
        col[m] = c_
    return col


def paint(B, rects, mat, S, bvh, scale):
    global BAKE_STEP
    BAKE_STEP = int(os.environ.get("DEDU_BAKE", max(2, S // 512)))
    pos, nrm, luv, dim, kid, bias2, iid, gnr = rasterise(B, rects, mat, S)
    cov = kid >= 0
    ao, lit, fx = bake(bvh, pos, nrm, gnr, cov, mat, S)
    if os.environ.get("DEDU_DEBUG"):
        dbg = np.zeros((S, S, 3), np.float32)
        dbg[cov] = np.stack([ao, np.clip(lit, 0, 1), np.clip(fx, 0, 1)], 1)
        save_png(dbg, os.path.join(HERE, "wip", "_dbg_%s.png" % SHEETS[mat][0]))
    P = pos[cov]
    N = nrm[cov]
    N /= (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)
    lu, lv = luv[cov][:, 0], luv[cov][:, 1]
    W, H = dim[cov][:, 0], dim[cov][:, 1]
    pid = sorted(B.islands)
    args = (P, N, lu, lv, W, H, kid[cov])
    part = iid[cov]
    if mat != FURN:
        tpm = np.array([scale * B.islands[n][3] for n in pid], np.float32)[part]
        args += (bias2[cov], ao, lit, fx, part)
    else:
        args += (lit, fx, part)
    out = []
    for c0 in range(0, len(P), 1200000):            # in chunks: a 4096 sheet is ten million texels
        sl = slice(c0, c0 + 1200000)
        a_ = tuple(a[sl] for a in args)
        out.append(paint_hide(*a_, pid, tpm[sl]) if mat != FURN else paint_furnace(*a_, pid))
    col = np.concatenate(out) if out else np.zeros((0, 3), np.float32)
    img = np.zeros((S, S, 3), np.float32)
    img[cov] = np.clip(col, 0, 1)
    # pad the islands outward so mips and DXT blocks do not bleed background
    filled = cov.copy()
    for _ in range(min(12, max(8, S // 128))):
        acc = np.zeros_like(img)
        cnt = np.zeros((S, S), np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            acc += np.roll(np.roll(img * filled[..., None], dy, 0), dx, 1)
            cnt += np.roll(np.roll(filled.astype(np.float32), dy, 0), dx, 1)
        new = (~filled) & (cnt > 0)
        img[new] = acc[new] / cnt[new][:, None]
        filled |= new
    if mat != FURN:
        img[~filled] = (0.25, 0.19, 0.16)
    else:
        img[~filled] = (0.5, 0.12, 0.01)
    return img, float(cov.mean())


def save_png(img, path):
    S = img.shape[0]
    name = os.path.basename(path)
    old = bpy.data.images.get(name)
    if old:
        bpy.data.images.remove(old)
    im = bpy.data.images.new(name, S, S, alpha=False)
    rgba = np.ones((S, S, 4), np.float32)
    rgba[..., :3] = img
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw = path
    im.file_format = "PNG"
    im.save()
    bpy.data.images.remove(im)
    return bpy.data.images.load(path)


# ---------------------------------------------------------------------------
# Blender scene
# ---------------------------------------------------------------------------
def material(name, image, emit):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.use_backface_culling = True
    nt = m.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = image
    tex.interpolation = "Linear"
    if emit:
        sh = nt.nodes.new("ShaderNodeEmission")
        sh.name = "FurnaceEmission"
        sh.inputs["Strength"].default_value = 1.0
        nt.links.new(tex.outputs["Color"], sh.inputs["Color"])
        nt.links.new(sh.outputs[0], out.inputs["Surface"])
    else:
        sh = nt.nodes.new("ShaderNodeBsdfDiffuse")
        sh.inputs["Roughness"].default_value = 1.0
        nt.links.new(tex.outputs["Color"], sh.inputs["Color"])
        nt.links.new(sh.outputs[0], out.inputs["Surface"])
    return m


# The skeleton contract (features/anim/SKELETON.md): the engine binds weights
# by selection name. Build names on the left, bone names on the right
# (l = his left, p = his right).
BONES = {"pelvis": "bricho", "spine": "zebra", "chest": "hrudnik", "neck": "krk", "head": "hlava", "jaw": "ded_jaw",
         "hang1": "ded_hang1", "hang2": "ded_hang2"}
for _b, _l in (("upperarm", "biceps"), ("forearm", "loket"), ("hand", "ruka"), ("thigh", "stehno"), ("shin", "holen"),
               ("foot", "chodidlo"), ("toes", "prsty"), ("scap", "rameno")):
    BONES[_b + "_l"], BONES[_b + "_r"] = "l" + _l, "p" + _l
BONES["gate_l"], BONES["gate_r"] = "ded_rib_l", "ded_rib_r"


def hand_over(ob, height):
    """The joint file (format ud-rtm-rest/1, file space: x = his left, y = up,
    z = back, metres) and named empties for every joint and memory point."""
    J = JOINTS

    def fs(p):
        return [round(-p.x, 3), round(p.z, 3), round(p.y * -1.0, 3)]
    piv = {"zebra": J["zebra"], "hrudnik": J["hrudnik"], "krk": J["krk"], "hlava": J["hlava"], "ded_jaw": J["ded_jaw"],
           "ded_rib_l": J["rib_l"], "ded_rib_r": J["rib_r"], "ded_hang1": J["hang1"], "ded_hang2": J["hang2"]}
    for sd, pre in (("l", "l"), ("r", "p")):
        for nm in ("rameno", "biceps", "loket", "ruka", "stehno", "holen", "chodidlo", "prsty"):
            piv[pre + nm] = J[nm + "_" + sd]
    pts = {"foot_l": J["foot_l"], "foot_r": J["foot_r"], "heel_l": J["heel_l"], "heel_r": J["heel_r"],
           "hand_l": J["hand_l"], "hand_r": J["hand_r"], "furnace": J["furnace"], "mouth": J["mouth"],
           "head_top": J["head_top"]}
    rest = {"format": "ud-rtm-rest/1",
            "note": "Dedushka candidate A iteration 3, measured from the model by build.py. File space: x = his left, "
                    "y = up, z = back. The .blend is built facing +Y with +X his right (turn it 180 degrees to rig).",
            "height_m": round(height, 2), "root": fs(J["bricho"]),
            "pivots": {k: fs(v) for k, v in piv.items()}, "points": {k: fs(v) for k, v in pts.items()},
            "anim": {"hunch": 0}}
    json.dump(rest, open(os.path.join(HERE, "dedushka_rest.json"), "w"), indent=1)
    col = bpy.data.collections.new("dedushka_a_points")
    bpy.context.scene.collection.children.link(col)
    col["ud_rest_json"] = json.dumps(rest)
    ob["ud_rest_json"] = json.dumps(rest)
    mem = {"zamerny": J["furnace"], "pilot": J["pilot"], "stopaL": J["foot_l"], "stopaP": J["foot_r"],
           "granat": J["hand_r"], "granat2": J["hand_l"], "ded_furnace": J["furnace"], "ded_furnace_dir": J["furnace_dir"],
           "ded_mouth": J["mouth"], "heel_l": J["heel_l"], "heel_r": J["heel_r"], "head_top": J["head_top"],
           "joint_bricho": J["bricho"]}
    mem.update({"joint_" + k: v for k, v in piv.items()})
    for nm, p in sorted(mem.items()):
        e = bpy.data.objects.new(nm, None)
        e.empty_display_type = "PLAIN_AXES"
        e.empty_display_size = 0.6
        e.location = p
        col.objects.link(e)
    return rest


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    B = build_all()
    print("[build] verts %d faces %d tris %d (%.1fs)" % (len(B.co), len(B.faces), B.tris(), time.time() - T0))
    if os.environ.get("DEDU_GEO"):
        # geometry only: where the triangles are, and a .blend with flat grey for a quick look
        acc = {}
        for f in B.faces:
            key = f["uv"][0][0].rstrip("0123456789").rstrip("_")
            key = key[:-2] if key.endswith(("_c", "_r", "_l")) else key
            acc[key] = acc.get(key, 0) + len(f["v"]) - 2
        print("[tris] " + "  ".join("%s %d" % kv for kv in sorted(acc.items(), key=lambda t: -t[1])))
        me = bpy.data.meshes.new("dedushka_a_geo")
        me.from_pydata([tuple(c) for c in B.co], [], [f["v"] for f in B.faces])
        me.polygons.foreach_set("use_smooth", [f["smooth"] for f in B.faces])
        kinds = sorted({f["kind"] for f in B.faces})
        pal = {"fur": (0.42, 0.36, 0.30), "bone": (0.75, 0.70, 0.58), "tooth": (0.85, 0.8, 0.65), "claw": (0.2, 0.18, 0.16),
               "mouth": (0.3, 0.08, 0.1), "tongue": (0.45, 0.25, 0.3), "eyeball": (0.9, 0.9, 0.8), "nose": (0.08, 0.08, 0.08),
               "flap": (0.5, 0.35, 0.33), "ribskin": (0.45, 0.38, 0.34), "iron": (0.25, 0.2, 0.18), "raw": (0.5, 0.1, 0.1)}
        for kd in kinds:
            m = bpy.data.materials.new("k_" + kd)
            m.use_nodes = True
            bs = m.node_tree.nodes["Principled BSDF"]
            c = pal.get(kd, (1.0, 0.45, 0.1) if kd in ("cavity", "core", "membrane", "glowskin", "flame", "lip", "lipu", "throat") else (0.4, 0.3, 0.3))
            bs.inputs["Base Color"].default_value = (*c, 1)
            bs.inputs["Roughness"].default_value = 0.9
            me.materials.append(m)
        me.polygons.foreach_set("material_index", [kinds.index(f["kind"]) for f in B.faces])
        ob = bpy.data.objects.new("dedushka_a", me)
        bpy.context.scene.collection.objects.link(ob)
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "dedushka_a_geo.blend"))
        print("[geo] saved (%.1fs)" % (time.time() - T0))
        return

    NS = len(SHEETS)
    rects, scales = {}, {}
    for mat in range(NS):
        r, sc = pack(B.islands, mat, sheet_size(mat), cap=None if mat == FURN else OVER * SCALE)
        rects.update(r)
        scales[mat] = sc * sheet_size(mat)
    dens = {n: round(scales[m] * wt, 1) for n, (w, h, m, wt) in B.islands.items()}
    print("[uv] fraction of the texel targets each sheet holds: " + "  ".join(
        "%s %.2f" % (SHEETS[m][0], scales[m] * SCALE ** -1 if m != FURN else 0) for m in range(NS))
        + "   furnace %.0f texels per metre at weight 1" % scales[FURN])
    if os.environ.get("DEDU_AREAS"):
        for mat in range(NS):
            acc = {}
            for n, (w, h, m, wt) in B.islands.items():
                if m == mat:
                    key = n.rstrip("0123456789")
                    acc[key] = acc.get(key, 0) + w * h * wt * wt
            tot = sum(acc.values())
            print("[areas]", SHEETS[mat][0], " ".join("%s:%.0f%%(%.0f/m)" % (k2, 100 * v / tot, dens.get(k2, dens.get(k2 + "0", 0)))
                                                    for k2, v in sorted(acc.items(), key=lambda t: -t[1])[:12]))
        sys.exit(0)
    bvh = make_bvh(B)
    images = {}
    for mat in range(NS):
        path = os.path.join(HERE, "dedushka_a_%s.png" % SHEETS[mat][0])
        only = os.environ.get("DEDU_ONLY")           # repaint only these sheets (a working aid; needs the others on disk)
        if only and SHEETS[mat][0] not in only.split(",") and os.path.exists(path):
            images[mat] = bpy.data.images.load(path)
            continue
        img, cover = paint(B, rects, mat, sheet_size(mat), bvh, scales[mat])
        images[mat] = save_png(img, path)
        print("[paint] %s coverage %.0f%% (%.1fs)" % (os.path.basename(path), cover * 100, time.time() - T0), flush=True)

    me = bpy.data.meshes.new("dedushka_a_lod0")
    tris, uv, tmat, tsm = [], [], [], []
    for f in B.faces:
        for t in range(len(f["v"]) - 2):
            ids = (0, t + 1, t + 2)
            tris.append([f["v"][i] for i in ids])
            for i in ids:
                isl, lu, lv = f["uv"][i]
                x, y, w, h = rects[isl]
                uv += [x + lu * w, y + lv * h]
            tmat.append(f["mat"])
            tsm.append(f["smooth"])
    me.from_pydata([tuple(c) for c in B.co], [], tris)
    me.update()
    uvl = me.uv_layers.new(name="UVMap")
    uvl.data.foreach_set("uv", uv)
    me.polygons.foreach_set("material_index", tmat)
    me.polygons.foreach_set("use_smooth", tsm)
    for mat in range(NS):
        me.materials.append(material("dedushka_" + SHEETS[mat][0], images[mat], SHEETS[mat][1]))
    ff = me.attributes.new("p3d_face_flags", "INT", "FACE")
    ff.data.foreach_set("value", [0x1 if m_ == FURN else 0 for m_ in tmat])
    lit = set()
    for f in B.faces:
        if f["mat"] == FURN:
            lit.update(f["v"])
    pf = me.attributes.new("p3d_point_flags", "INT", "POINT")
    pf.data.foreach_set("value", [0x10 if i in lit else 0 for i in range(len(B.co))])
    ob = bpy.data.objects.new("dedushka_a", me)
    ob["cwr_lod_index"] = 0
    bpy.context.scene.collection.objects.link(ob)
    groups = {}
    for i, g in enumerate(B.grp):
        for nm, w in ({g: 1.0} if isinstance(g, str) else g).items():
            groups.setdefault(BONES[nm], {}).setdefault(round(w, 3), []).append(i)
    for g in sorted(groups):
        vg = ob.vertex_groups.new(name=g)
        for w, ids in groups[g].items():
            vg.add(ids, w, "REPLACE")
    rest = hand_over(ob, max(c.z for c in B.co))

    xs = [c.x for c in B.co]; ys = [c.y for c in B.co]; zs = [c.z for c in B.co]
    rad = max(math.hypot(c.x, c.y) for c in B.co)
    stats = dict(triangles=B.tris(), vertices=len(B.co), faces=len(B.faces),
                 furnace_triangles=sum(len(f["v"]) - 2 for f in B.faces if f["mat"] == FURN),
                 height=round(max(zs), 2), min_z=round(min(zs), 2),
                 x=[round(min(xs), 2), round(max(xs), 2)], y=[round(min(ys), 2), round(max(ys), 2)],
                 plan_radius=round(rad, 2), bones=sorted(groups),
                 sections=1 + sum(1 for a, b in zip(B.faces, B.faces[1:]) if a["mat"] != b["mat"]),
                 two_bone_vertices=sum(1 for g in B.grp if not isinstance(g, str)),
                 joints=sorted(rest["pivots"]), points=sorted(rest["points"]),
                 sheets={q[0]: sheet_size(i) for i, q in enumerate(SHEETS)},
                 texels_per_metre={q: dens[q] for q in ("foot_r", "toe_r2", "leg_r_shin", "leg_r", "arm_r_hand", "claw_r2",
                                                         "arm_r_fore", "arm_r", "spine", "spine_up", "chest_out", "yoke",
                                                         "hump", "skull", "jaw", "neck", "rib_r3", "tatter_r4",
                                                         "cavity", "core") if q in dens})
    json.dump(stats, open(os.path.join(HERE, "stats.json"), "w"), indent=1)
    print("[stats]", json.dumps(stats))
    assert 6000 <= stats["triangles"] <= 16000, "LOD0 triangle budget"
    assert stats["vertices"] < 32767
    assert stats["plan_radius"] <= 20.0, "plan radius over 20 m"
    assert 35.0 <= stats["height"] <= 45.0, "height out of range"
    for im in images.values():
        im.pack()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "dedushka_a.blend"))
    print("[done] %.1fs" % (time.time() - T0))


if __name__ == "__main__":
    main()
