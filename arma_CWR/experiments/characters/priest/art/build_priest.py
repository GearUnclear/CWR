# Builds UDPriest from the stock "mc civil2stary.p3d" (headless Blender 4.3, model space).
#
#   blender --background --factory-startup --python build_priest.py -- [--no-export]
#
# Output (binaries, never in the repo; the mesh is derived from Bohemia's model):
#   kaiju-notes\priest\model\udpriest.blend, udpriest.p3d, udpriest_build.json
#
# Blender model space (keep_model_space import): forward +X, left +Y, up +Z, the soles at z = -1.10,
# the origin about hip height. Engine order is handled by the exporter (winding fix in place).
#
# What it does per visual LOD (0.15, 0.35, 1.0, 5.0; LOD 5.1156 is rebuilt from the 5.0 result):
#   - deletes the trousers and the glasses; keeps head, hands and boots with their stock textures;
#   - re-textures the jacket (torso and arms) as the cassock and pushes it out a few millimetres;
#   - adds the ankle-length A-line skirt, wide bell sleeves, the kamilavka, a long grey beard, hair at the back
#     of the head, a pectoral cross and its chain, each weighted to the stock bones;
#   - open cloth (skirt, sleeves) gets an inner surface, because the engine draws front faces only.
# The Memory LOD gets the priest_* points of CONTRACT.md. The 1100 (first person) LOD stays stock.
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import priest_common as pc  # noqa: E402
import bpy  # noqa: E402
import bmesh  # noqa: E402
from mathutils import Vector  # noqa: E402

pc.register()
from io_import_p3d import export_p3d  # noqa: E402

ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DO_EXPORT = "--no-export" not in ARGV
TEX = "udpriest\\priest_co.paa"
GROUND = -1.10

# Stock joint pivots in Blender model space. They come from the stock RTM rest pose, so they are Bohemia
# data and stay in the local notes folder: {"hlava": [x, y, z], ...} for the 11 joints used below.
with open(os.path.join(pc.NOTES, "stock_joints.json"), encoding="utf-8") as _f:
    J = {name: Vector(xyz) for name, xyz in json.load(_f).items()}

# Atlas regions (u0, v0, u1, v1) in Blender UV space (v up). The painter (paint_priest_texture.py) uses the same.
R_CLOTH = (0.0, 0.0, 0.75, 1.0)
R_LINING = (0.75, 0.0, 0.875, 0.5)
R_BEARD = (0.875, 0.0, 1.0, 0.5)
R_HAT = (0.75, 0.5, 1.0, 0.75)
R_SILVER = (0.75, 0.75, 0.875, 1.0)
R_HAIR = (0.875, 0.75, 1.0, 1.0)


def reg(r, u, v):
    u = min(max(u, 0.0), 1.0)
    v = min(max(v, 0.0), 1.0)
    return (r[0] + (r[2] - r[0]) * (0.02 + 0.96 * u), r[1] + (r[3] - r[1]) * (0.02 + 0.96 * v))


def smooth(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- part builder
class Part:
    """Collects verts (with weights) and faces (vertex index lists, uv per corner) for one mesh part."""

    def __init__(self, name):
        self.name = name
        self.v = []
        self.w = []
        self.f = []
        self.uv = []

    def add_v(self, co, weights):
        self.v.append(Vector(co))
        tot = sum(weights.values())
        self.w.append({k: x / tot for k, x in weights.items() if x / tot > 0.004})
        return len(self.v) - 1

    def add_f(self, idx, uvs):
        self.f.append(list(idx))
        self.uv.append(list(uvs))

    def flip_copy(self, inset_fn, uv_fn):
        """Inner surface: a copy of every face, reversed, moved by inset_fn(co)."""
        base = len(self.v)
        for co, w in zip(list(self.v), list(self.w)):
            self.v.append(inset_fn(co))
            self.w.append(dict(w))
        for idx, uvs in list(zip(self.f, self.uv)):
            self.f.append([base + i for i in reversed(idx)])
            self.uv.append([uv_fn(uv) for uv in reversed(uvs)])

    def to_object(self, mat):
        me = bpy.data.meshes.new(self.name)
        me.from_pydata([tuple(c) for c in self.v], [], self.f)
        me.update()
        uvl = me.uv_layers.new(name="UVMap")
        for poly, uvs in zip(me.polygons, self.uv):
            for li, uv in zip(poly.loop_indices, uvs):
                uvl.data[li].uv = uv
        me.materials.append(mat)
        for p in me.polygons:
            p.use_smooth = True
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        groups = {}
        for i, w in enumerate(self.w):
            for g, x in w.items():
                if g not in groups:
                    groups[g] = ob.vertex_groups.new(name=g)
                groups[g].add([i], x, "REPLACE")
        return ob


def ring_loft(part, rings, nseg, weight_fn, uv_region, closed_bottom=False, closed_top=False, u_wrap=1.0):
    """rings: list of (list of nseg points). Quads between consecutive rings, outward if each ring runs
    counter-clockwise seen from the first ring's side toward later rings... orientation is fixed afterwards."""
    idx = []
    for ri, ring in enumerate(rings):
        row = []
        for si, co in enumerate(ring):
            row.append(part.add_v(co, weight_fn(Vector(co), ri, si)))
        idx.append(row)
    nr = len(rings)
    for ri in range(nr - 1):
        for si in range(nseg):
            s2 = (si + 1) % nseg
            a, b, c, d = idx[ri][si], idx[ri][s2], idx[ri + 1][s2], idx[ri + 1][si]
            u0, u1 = si / nseg * u_wrap, (si + 1) / nseg * u_wrap
            v0, v1 = 1 - ri / (nr - 1), 1 - (ri + 1) / (nr - 1)
            part.add_f([a, b, c, d], [reg(uv_region, u0, v0), reg(uv_region, u1, v0), reg(uv_region, u1, v1),
                                      reg(uv_region, u0, v1)])
    for flag, ri in ((closed_top, 0), (closed_bottom, nr - 1)):
        if flag:
            ring = rings[ri]
            cen = sum((Vector(c) for c in ring), Vector()) / len(ring)
            ci = part.add_v(cen, weight_fn(cen, ri, -1))
            for si in range(nseg):
                s2 = (si + 1) % nseg
                ang0 = 2 * math.pi * si / nseg
                ang1 = 2 * math.pi * s2 / nseg
                uvs = [reg(uv_region, 0.5 + 0.45 * math.cos(ang0), 0.5 + 0.45 * math.sin(ang0)),
                       reg(uv_region, 0.5 + 0.45 * math.cos(ang1), 0.5 + 0.45 * math.sin(ang1)),
                       reg(uv_region, 0.5, 0.5)]
                part.add_f([idx[ri][si], idx[ri][s2], ci], uvs)
    return idx


def recalc_closed(ob):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.update()
    return 0


def orient_outward(ob, center_fn):
    """Make every face's normal point away from center_fn(face centre) (a point on the part's axis)."""
    me = ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    flip = [f for f in bm.faces if f.normal.dot(f.calc_center_median() - center_fn(f.calc_center_median())) < 0]
    bmesh.ops.reverse_faces(bm, faces=flip)
    bm.to_mesh(me)
    bm.free()
    me.update()
    return len(flip)


# ---------------------------------------------------------------- body measurements from the stock LOD 0
def chest_front_profile(ob):
    """Max x of the torso surface near the centre line (|y| < 0.06) per 1 cm of height."""
    prof = {}
    for v in ob.data.vertices:
        co = v.co
        if abs(co.y) < 0.06 and -0.3 < co.z < 0.6:
            k = round(co.z, 2)
            prof[k] = max(prof.get(k, -1), co.x)
    return prof


def front_at(prof, z):
    best = None
    for dz in [i * 0.01 for i in range(0, 8)]:
        for k in (round(z - dz, 2), round(z + dz, 2)):
            if k in prof:
                best = prof[k] if best is None else max(best, prof[k])
        if best is not None:
            return best
    return 0.12


def head_extent(ob, z0, z1):
    hl = ob.vertex_groups.get("hlava")
    xs, ys = [], []
    for v in ob.data.vertices:
        if z0 <= v.co.z <= z1 and any(g.group == hl.index and g.weight > 0.5 for g in v.groups):
            xs.append(v.co.x)
            ys.append(v.co.y)
    return min(xs), max(xs), min(ys), max(ys)


# ---------------------------------------------------------------- the parts
def skirt_weights(co, *_):
    # The skirt hangs between the pelvis and the FEET: bricho at the waist, a straight blend down to the feet
    # (sided) at the hem. Not the thighs (a thigh-weighted skirt bulges with the stand pose's hip angle) and not
    # the shins (the stand pose tilts them, which sank the front hem 4 cm and lifted the back 16 cm in game).
    # The feet are planted flat in every priest clip, so the hem stays level just above the ground.
    z = co.z
    k = smooth(-0.12, -1.0, z)  # 0 at the waist, 1 at the hem
    s = smooth(-0.09, 0.09, co.y)  # 1 = left
    out = {}
    if k < 1:
        out["bricho"] = 1 - k
    if k > 0:
        if s > 0:
            out["lchodidlo"] = k * s
        if s < 1:
            out["pchodidlo"] = k * (1 - s)
    return out


def build_skirt(nseg, nring):
    p = Part("priest_skirt")
    # profile: (z, half depth front, half depth back, half width); the top ring sits inside the jacket's waist
    prof = [(0.08, 0.120, 0.114, 0.150), (-0.03, 0.150, 0.146, 0.188), (-0.20, 0.168, 0.160, 0.205),
            (-0.45, 0.198, 0.180, 0.240), (-0.75, 0.248, 0.218, 0.300), (-1.06, 0.300, 0.262, 0.360)]
    z_hem_f, z_hem_b = -1.072, -1.083

    def at(z):
        for (za, *pa), (zb, *pb) in zip(prof, prof[1:]):
            if zb <= z <= za:
                t = (za - z) / (za - zb)
                return [x * (1 - t) + y * t for x, y in zip(pa, pb)]
        return prof[0][1:] if z > prof[0][0] else prof[-1][1:]

    rings = []
    z_top = prof[0][0]
    for ri in range(nring):
        t = ri / (nring - 1)
        ring = []
        for si in range(nseg):
            th = 2 * math.pi * si / nseg  # 0 = front (+X), pi/2 = left
            fb = 0.5 + 0.5 * math.cos(th)  # 1 front, 0 back
            z = z_top + (z_hem_b + (z_hem_f - z_hem_b) * fb - z_top) * t
            ax_f, ax_b, ay = at(z)
            cx = 0.006 + 0.010 * t
            fold = 1.0 + (0.006 + 0.05 * t * t) * math.sin(9 * th + 0.7) + 0.02 * t * math.sin(5 * th + 2.1)
            ax = ax_f if math.cos(th) >= 0 else ax_b
            ring.append((cx + ax * math.cos(th) * fold, ay * math.sin(th) * fold, z))
        rings.append(ring)
    ring_loft(p, rings, nseg, skirt_weights, R_CLOTH, u_wrap=1.0)
    n_outer = len(p.f)

    def inset(co):
        d = Vector((co.x - 0.01, co.y, 0.0))
        return co - d.normalized() * 0.004 if d.length > 1e-6 else co

    p.flip_copy(inset, lambda uv: (R_LINING[0] + (uv[0] - R_CLOTH[0]) / 0.75 * 0.125, R_LINING[1] + uv[1] * 0.5))
    return p, n_outer


def build_sleeve(side, nseg, nring):
    """Bell sleeve around the forearm, elbow to just past the wrist; opening wider and longer at the back."""
    el, wr = J[side + "loket"], J[side + "ruka"]
    axis = (wr - el)
    length = axis.length
    a = axis.normalized()
    ref = Vector((1, 0, 0))
    e1 = (ref - a * ref.dot(a)).normalized()   # forward
    e2 = a.cross(e1).normalized()
    p = Part("priest_sleeve_" + side)
    bic = side + "biceps"
    lok = side + "loket"
    rings = []
    s_start, s_end = -0.035, length + 0.015
    for ri in range(nring):
        t = ri / (nring - 1)
        s = s_start + (s_end - s_start) * t
        r = 0.066 + (0.116 - 0.066) * (t ** 1.3)
        ring = []
        for si in range(nseg):
            th = 2 * math.pi * si / nseg
            back = max(0.0, -math.cos(th))  # 1 at the back (-X)
            extra = 0.05 * back * (t ** 2)   # the back of the opening hangs longer
            rr = r * (1.0 + 0.06 * math.sin(4 * th + 1.0) * t)
            co = el + a * (s + extra) + (e1 * math.cos(th) + e2 * math.sin(th)) * rr
            ring.append(tuple(co))
        rings.append(ring)

    # The opening keeps part of the upper arm's weight: on a raised forearm the wide cuff then falls back toward
    # the elbow and hangs off the arm instead of standing up like a funnel; at rest both bones agree.
    def w(co, ri, si):
        t = ri / (nring - 1)
        b = 0.5 * (1 - t) ** 2 + 0.42 * smooth(0.25, 1.0, t)
        return {bic: b, lok: 1 - b}

    ring_loft(p, rings, nseg, w, R_CLOTH, u_wrap=0.5)

    def inset(co):
        v = co - el
        rad = v - a * v.dot(a)
        return co - rad.normalized() * 0.004 if rad.length > 1e-6 else co

    p.flip_copy(inset, lambda uv: (R_LINING[0] + (uv[0] - R_CLOTH[0]) / 0.75 * 0.125, R_LINING[1] + uv[1] * 0.5))
    return p, el, a


def build_hat(head, nseg):
    x0, x1, y0, y1 = head
    cx, cy = (x0 + x1) / 2 - 0.004, (y0 + y1) / 2
    rx, ry = (x1 - x0) / 2 + 0.010, (y1 - y0) / 2 + 0.010
    zb_f, zb_b = 0.668, 0.640
    h = 0.150
    p = Part("priest_hat")
    rings = []
    ztop = (zb_f + zb_b) / 2 + h
    for t, flare in ((0.0, 1.0), (0.08, 1.0), (0.85, 1.07), (1.0, 1.10)):
        ring = []
        for si in range(nseg):
            th = 2 * math.pi * si / nseg
            fb = 0.5 + 0.5 * math.cos(th)
            zb = zb_b + (zb_f - zb_b) * fb
            z = zb * (1 - t) + ztop * t
            ring.append((cx + rx * flare * math.cos(th), cy + ry * flare * math.sin(th), z))
        rings.append(ring)
    # a flat top: an inset ring then the centre
    top = rings[-1]
    zt = top[0][2]
    rings.append([(cx + (c[0] - cx) * 0.92, cy + (c[1] - cy) * 0.92, zt + 0.002) for c in top])
    idx = ring_loft(p, rings, nseg, lambda *_: {"hlava": 1.0}, R_HAT, closed_top=False)
    cen = p.add_v((cx, cy, zt + 0.003), {"hlava": 1.0})
    last = idx[-1]
    for si in range(nseg):
        s2 = (si + 1) % nseg
        p.add_f([last[si], last[s2], cen], [reg(R_HAT, 0.5, 0.95), reg(R_HAT, 0.55, 0.95), reg(R_HAT, 0.52, 0.99)])
    # underside (closes the bottom so the hat never shows as a shell)
    bot = idx[0]
    cb = p.add_v((cx, cy, (zb_f + zb_b) / 2 + 0.01), {"hlava": 1.0})
    for si in range(nseg):
        s2 = (si + 1) % nseg
        p.add_f([bot[s2], bot[si], cb], [reg(R_HAT, 0.1, 0.05)] * 3)
    return p, (cx, cy, zt + 0.003), (cx, cy, (zb_f + zb_b) / 2 + h * 0.5)


def build_beard(prof, nseg):
    """Long grey beard: rings from the mouth to the tip, resting on the chest; lower part partly on hrudnik."""
    secs = [  # z, half depth (x), half width (y), how far it may sit inside the face (top rings)
        (0.560, 0.044, 0.064), (0.525, 0.054, 0.070), (0.485, 0.058, 0.074), (0.440, 0.052, 0.072),
        (0.395, 0.045, 0.071), (0.350, 0.036, 0.058), (0.315, 0.024, 0.040), (0.292, 0.010, 0.016)]
    face_cx = {0.560: 0.058, 0.525: 0.064}
    p = Part("priest_beard")
    rings = []
    centres = []
    for z, hx, hy in secs:
        if z in face_cx:
            cx = face_cx[z]
        else:
            cx = max(front_at(prof, z) + 0.012 + hx * 0.75, 0.075)
            if z >= 0.48:
                cx = max(cx, 0.066)
        centres.append((cx, z))
        ring = []
        for si in range(nseg):
            th = 2 * math.pi * si / nseg
            wav = 1.0 + 0.06 * math.sin(6 * th + z * 40)
            ring.append((cx + hx * math.cos(th) * wav, hy * math.sin(th) * wav, z))
        rings.append(ring)

    def w(co, ri, si):
        t = (0.56 - co.z) / (0.56 - 0.29)
        hr = 0.55 * smooth(0.25, 1.0, t)
        return {"hlava": 1 - hr, "hrudnik": hr} if hr > 0 else {"hlava": 1.0}

    ring_loft(p, rings, nseg, w, R_BEARD, closed_top=True, closed_bottom=True)
    tip = Vector((centres[-1][0], 0.0, secs[-1][0] - 0.004))
    return p, centres, tip


def build_hair(nseg):
    """Hair hanging at the back of the head from under the hat to the collar."""
    p = Part("priest_hair")
    secs = [(0.650, -0.112, 0.024, 0.064), (0.590, -0.118, 0.024, 0.062), (0.530, -0.110, 0.022, 0.056),
            (0.475, -0.094, 0.017, 0.048), (0.445, -0.086, 0.008, 0.036)]
    rings = []
    for z, cx, hx, hy in secs:
        rings.append([(cx + hx * math.cos(2 * math.pi * si / nseg), hy * math.sin(2 * math.pi * si / nseg), z)
                      for si in range(nseg)])

    def w(co, ri, si):
        k = smooth(0.56, 0.45, co.z) * 0.6
        return {"hlava": 1 - k, "krk": k} if k > 0 else {"hlava": 1.0}

    ring_loft(p, rings, nseg, w, R_HAIR, closed_top=True, closed_bottom=True)
    return p


def build_cross(prof):
    """Pectoral cross (silver), 13 cm tall, plus its chain as a thin tube to the neck."""
    p = Part("priest_cross")
    zc = 0.205
    fx = front_at(prof, zc) + 0.016
    t = 0.006

    def box(x0, x1, y0, y1, z0, z1):
        cs = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        ids = [p.add_v(c, {"hrudnik": 1.0}) for c in cs]
        quads = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 2, 6, 4), (1, 5, 7, 3), (0, 4, 5, 1), (2, 3, 7, 6)]
        for q in quads:
            p.add_f([ids[i] for i in q], [reg(R_SILVER, 0.2, 0.2), reg(R_SILVER, 0.8, 0.2),
                                         reg(R_SILVER, 0.8, 0.8), reg(R_SILVER, 0.2, 0.8)])

    box(fx - t, fx + t, -0.009, 0.009, zc - 0.068, zc + 0.062)      # upright
    box(fx - t, fx + t, -0.042, 0.042, zc + 0.018, zc + 0.036)       # cross bar
    box(fx - t, fx + t, -0.016, 0.016, zc + 0.062, zc + 0.074)       # top piece
    chain = Part("priest_chain")
    tops = zc + 0.074
    for sgn in (1, -1):
        path = [(fx, 0.0, tops), (fx - 0.004, 0.030 * sgn, tops + 0.050), (None, 0.055 * sgn, 0.360),
                (None, 0.072 * sgn, 0.420), (0.030, 0.080 * sgn, 0.462), (-0.040, 0.075 * sgn, 0.468),
                (-0.085, 0.0, 0.462)]
        pts = []
        for x, y, z in path:
            if x is None:
                x = front_at(prof, z) + 0.010
            pts.append(Vector((x, y, z)))
        rr = 0.0035
        prev = None
        for i, c in enumerate(pts):
            k = smooth(0.40, 0.46, c.z)
            w = {"hrudnik": 1 - k, "krk": k} if k > 0 else {"hrudnik": 1.0}
            ring = [chain.add_v(c + Vector((0, 0, rr)) * math.cos(a) + Vector((rr, 0, 0)) * math.sin(a), w)
                    for a in (0, math.pi / 2, math.pi, 3 * math.pi / 2)]
            if prev:
                for j in range(4):
                    j2 = (j + 1) % 4
                    chain.add_f([prev[j], prev[j2], ring[j2], ring[j]],
                                [reg(R_SILVER, 0.5, 0.5)] * 4)
            prev = ring
    return p, chain, Vector((fx + t, 0.0, zc))


# ---------------------------------------------------------------- stock LOD edits
LEG_BONES = {"lstehno", "pstehno", "lholen", "pholen"}
ARM_HAND = {"lruka", "pruka"}


def edit_stock_lod(ob, mat):
    me = ob.data
    names = {vg.index: vg.name for vg in ob.vertex_groups}
    bone_names = {"bricho", "zebra", "hrudnik", "krk", "hlava", "lrameno", "prameno", "lbiceps", "pbiceps",
                  "lloket", "ploket", "lruka", "pruka", "lzadek", "pzadek", "lstehno", "pstehno", "lholen",
                  "pholen", "lchodidlo", "pchodidlo", "lprsty", "pprsty"}

    def dom(v):
        best, bw = None, 0
        for g in v.groups:
            n = names.get(g.group)
            if n in bone_names and g.weight > bw:
                best, bw = n, g.weight
        return best

    vdom = [dom(v) for v in me.vertices]
    matname = [m.name if m else "" for m in me.materials]
    if mat.name not in matname:
        me.materials.append(mat)
        matname.append(mat.name)
    mi_new = matname.index(mat.name)
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    uvl = bm.loops.layers.uv.active or bm.loops.layers.uv.new("UVMap")
    kill, jacket = [], []
    for f in bm.faces:
        mn = matname[f.material_index].lower() if f.material_index < len(matname) else ""
        doms = [vdom[v.index] for v in f.verts]
        if mn.startswith("civilista_bryle") or mn.startswith("jirka"):
            kill.append(f)
            continue
        if "bota" in mn or mn.startswith("xicht") or mn.startswith("blck"):
            continue
        if all(d in LEG_BONES for d in doms):
            kill.append(f)
            continue
        if mn.startswith("karel") or mn.startswith("lod_civil"):
            jacket.append(f)
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    jset = set(jacket)
    for f in jacket:
        f.material_index = mi_new
        for loop in f.loops:
            co = loop.vert.co
            ang = math.atan2(co.y, co.x)
            u = (ang / (2 * math.pi)) % 1.0
            if vdom[loop.vert.index] in ("lbiceps", "lloket", "pbiceps", "ploket", "lrameno", "prameno"):
                u = (u * 0.5 + 0.5)
            loop[uvl].uv = reg(R_CLOTH, u, (co.z + 0.3) / 0.85)
    # push the jacket out where a vertex belongs to jacket faces only
    # split seams share a position: push every copy along the same (averaged) normal, or the seams crack open
    moved = 0
    acc = {}
    for v in bm.verts:
        k = (round(v.co.x, 4), round(v.co.y, 4), round(v.co.z, 4))
        acc.setdefault(k, []).append(v)
    for k, vs in acc.items():
        if not all(v.link_faces and all(f in jset for f in v.link_faces) for v in vs):
            continue
        n = sum((f.normal for v in vs for f in v.link_faces), Vector())
        if n.length < 1e-6:
            continue
        n.normalize()
        for v in vs:
            v.co += n * 0.007
            moved += 1
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(me)
    bm.free()
    me.update()
    return {"deleted_faces": len(kill), "jacket_faces": len(jacket), "pushed_verts": moved,
            "loose_removed": len(loose)}


def show_all():
    def walk(lc):
        lc.exclude = False
        lc.hide_viewport = False
        for ch in lc.children:
            walk(ch)
    walk(bpy.context.view_layer.layer_collection)
    for o in bpy.data.objects:
        o.hide_viewport = False
        try:
            o.hide_set(False)
        except RuntimeError:
            pass


def join_into(target, parts_objs):
    show_all()
    bpy.ops.object.select_all(action="DESELECT")
    for o in parts_objs:
        o.select_set(True)
    target.select_set(True)
    bpy.context.view_layer.objects.active = target
    bpy.ops.object.join()


# ---------------------------------------------------------------- main
def main():
    root = pc.import_ref()
    lods = pc.lod_objects(root)
    by_res = {round(r, 4): o for r, o in lods.items()}
    lod0 = by_res[0.15]
    prof = chest_front_profile(lod0)
    head = head_extent(lod0, 0.64, 0.70)

    mat = bpy.data.materials.new("priest_co")
    mat["p3d_texture"] = TEX
    mat.use_nodes = True
    img_path = os.path.join(pc.TEX_DIR, "priest_co.png")
    if os.path.exists(img_path):
        img = bpy.data.images.load(img_path)
        tn = mat.node_tree.nodes.new("ShaderNodeTexImage")
        tn.image = img
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        mat.node_tree.links.new(tn.outputs["Color"], bsdf.inputs["Base Color"])

    report = {"lods": {}, "head_extent": head}
    detail = {0.15: (28, 13, 16, 6, 20, 14, 10, True),
              0.35: (22, 9, 12, 5, 16, 10, 8, True),
              1.0: (16, 7, 10, 4, 12, 8, 6, True),
              5.0: (12, 5, 8, 3, 8, 6, 6, False)}
    points = {}
    for res, (sk_seg, sk_ring, sl_seg, sl_ring, hat_seg, beard_seg, hair_seg, fine) in detail.items():
        ob = by_res[res]
        info = edit_stock_lod(ob, mat)
        objs = []
        skirt, n_outer = build_skirt(sk_seg, sk_ring)
        so = skirt.to_object(mat)
        objs.append(so)
        for side in ("l", "p"):
            sl, el, a = build_sleeve(side, sl_seg, sl_ring)
            objs.append(sl.to_object(mat))
        hat, hat_top, hat_c = build_hat(head, hat_seg)
        ho = hat.to_object(mat)
        info["hat_flipped"] = recalc_closed(ho)
        objs.append(ho)
        beard, centres, tip = build_beard(prof, beard_seg)
        bo = beard.to_object(mat)

        def beard_axis(c, centres=centres):
            best = min(centres, key=lambda t: abs(t[1] - c.z))
            return Vector((best[0], 0.0, c.z))

        info["beard_flipped"] = recalc_closed(bo)
        objs.append(bo)
        # No back hair: panel round 1 read the grey hair panel under the hat as a veil or a slab.
        if fine or res == 5.0:
            cross, chain, cross_c = build_cross(prof)
            co = cross.to_object(mat)
            # boxes: outward from each face's own box is what bmesh recalc gives for closed parts
            bm = bmesh.new()
            bm.from_mesh(co.data)
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            bm.to_mesh(co.data)
            bm.free()
            objs.append(co)
            if fine:
                objs.append(chain.to_object(mat))
        # skirt and sleeves: outer faces away from their axis, inner copies toward it (built that way; verify)
        info["skirt_flipped"] = 0
        bm = bmesh.new()
        bm.from_mesh(so.data)
        bm.faces.ensure_lookup_table()
        bad = 0
        for i, f in enumerate(bm.faces):
            c = f.calc_center_median()
            out = Vector((c.x - 0.01, c.y, 0)).normalized()
            want = 1 if i < n_outer else -1
            if f.normal.dot(out) * want < 0:
                bad += 1
        if bad > len(bm.faces) // 2:
            bmesh.ops.reverse_faces(bm, faces=bm.faces)
            info["skirt_flipped"] = len(bm.faces)
        bm.to_mesh(so.data)
        bm.free()
        for o in objs:
            if o.name.startswith("priest_sleeve"):
                side = o.name[-1]
                el, wr = J[side + "loket"], J[side + "ruka"]
                a = (wr - el).normalized()
                bm = bmesh.new()
                bm.from_mesh(o.data)
                bm.faces.ensure_lookup_table()
                half = len(bm.faces) // 2
                bad = 0
                for i, f in enumerate(bm.faces):
                    c = f.calc_center_median()
                    v = c - el
                    rad = (v - a * v.dot(a)).normalized()
                    want = 1 if i < half else -1
                    if f.normal.dot(rad) * want < 0:
                        bad += 1
                if bad > half:
                    bmesh.ops.reverse_faces(bm, faces=bm.faces)
                    info["sleeve_flipped_" + side] = True
                bm.to_mesh(o.data)
                bm.free()
        join_into(ob, objs)
        # Recompute every normal from the (fixed) winding. The imported stock normals come out of the add-on
        # pointing INTO the body (check: 820 of 824 stock faces disagreed with their winding in the first export,
        # the round-trip stand-in 1388 of 1402); in game the stock jacket then lit up grey at dusk while the new
        # cloth stayed black.
        with bpy.context.temp_override(object=ob, active_object=ob, selected_objects=[ob],
                                       selected_editable_objects=[ob]):
            bpy.ops.mesh.customdata_custom_splitnormals_clear()
        for poly in ob.data.polygons:
            poly.use_smooth = True
        ob.data.set_sharp_from_angle(angle=math.radians(80))
        ob.data.update()
        info["faces_after"] = len(ob.data.polygons)
        info["verts_after"] = len(ob.data.vertices)
        report["lods"][str(res)] = info
        if res == 0.15:
            points = {"hat_top": hat_top, "beard_tip": tuple(tip), "cross": tuple(cross_c)}

    # LOD 5.1156: the far LOD, rebuilt from the 5.0 result and decimated
    far = by_res[5.1156]
    src = by_res[5.0]
    me_far = src.data.copy()
    old = far.data
    far.data = me_far
    bpy.data.meshes.remove(old)
    show_all()
    bpy.context.view_layer.objects.active = far
    mod = far.modifiers.new("dec", "DECIMATE")
    mod.ratio = 0.45
    bpy.ops.object.select_all(action="DESELECT")
    far.select_set(True)
    bpy.ops.object.modifier_apply(modifier="dec")
    report["lods"]["5.1156"] = {"faces_after": len(far.data.polygons), "verts_after": len(far.data.vertices)}

    # Memory points
    mem = by_res[1e15] if 1e15 in by_res else [o for r, o in lods.items() if r > 9e14 and r < 1.1e15][0]
    pts = {
        "priest_foot_l": ((0.065, 0.247, GROUND), "lchodidlo"),
        "priest_foot_r": ((0.065, -0.238, GROUND), "pchodidlo"),
        "priest_hand_l": ((-0.006, 0.226, -0.272), "lruka"),
        "priest_hand_r": ((0.002, -0.214, -0.272), "pruka"),
        "priest_head": ((-0.020, 0.0, 0.610), "hlava"),
        "priest_hat_top": (points["hat_top"], "hlava"),
        "priest_beard_tip": (points["beard_tip"], {"hlava": 0.45, "hrudnik": 0.55}),
        "priest_cross": (points["cross"], "hrudnik"),
        "priest_hem_f": ((0.318, 0.0, -1.072 + 0.003), None),
        "priest_hem_b": ((-0.265, 0.0, -1.083 + 0.003), None),
    }
    me = mem.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    base = len(bm.verts)
    order = list(pts)
    for name in order:
        bm.verts.new(pts[name][0])
    bm.to_mesh(me)
    bm.free()
    for i, name in enumerate(order):
        co, bone = pts[name]
        vi = base + i
        g = mem.vertex_groups.get(name) or mem.vertex_groups.new(name=name)
        g.add([vi], 1.0, "REPLACE")
        if bone is None:
            bone = skirt_weights(Vector(co))
        if isinstance(bone, str):
            bone = {bone: 1.0}
        for bn, wt in bone.items():
            bg = mem.vertex_groups.get(bn) or mem.vertex_groups.new(name=bn)
            bg.add([vi], wt, "REPLACE")
    report["memory_points"] = {k: [round(c, 4) for c in v[0]] for k, v in pts.items()}

    os.makedirs(pc.MODEL_DIR, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(pc.MODEL_DIR, "udpriest.blend"))
    if DO_EXPORT:
        summary = export_p3d.export_p3d(os.path.join(pc.MODEL_DIR, "udpriest.p3d"), root)
        report["export"] = {k: v for k, v in summary.items() if k in ("warnings", "textures", "lods")}
    with open(os.path.join(pc.MODEL_DIR, "udpriest_build.json"), "w") as f:
        json.dump(report, f, indent=1, default=str)
    print("BUILD-DONE")


main()
