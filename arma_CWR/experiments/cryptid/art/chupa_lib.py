"""Low-poly mesh builder for the Uslu dur! chupacabra.

Everything here is plain Python + mathutils so the geometry is reproducible
from code. The creature is built as the RIGHT half (+X, the engine's 'p' side)
and mirrored; midline vertices are shared, left/right UVs overlap on purpose
(mirrored texture halves).

Coordinates: Blender X = creature's right, +Y = forward, Z = up, feet at Z=0.
"""
import math
from mathutils import Vector, Matrix

from chupa_rig import JOINTS, LEFT as MIRROR

CENTER = {"bricho", "zebra", "hrudnik", "krk", "hlava"}

D2R = math.pi / 180.0


def R(c, rx, rp, rn=None, g=None, pinch=0.0, tip=False):
    """Ring definition. rp = radius toward +v (ref side), rn = toward -v."""
    return {"c": Vector(c), "rx": rx, "rp": rp, "rn": rp if rn is None else rn,
            "g": g, "pinch": pinch, "tip": tip}


def TIP(c, g=None):
    return {"c": Vector(c), "rx": 0.0, "rp": 0.0, "rn": 0.0, "g": g,
            "pinch": 0.0, "tip": True}


def newell(pts):
    n = Vector((0, 0, 0))
    for i in range(len(pts)):
        a, b = pts[i], pts[(i + 1) % len(pts)]
        n.x += (a.y - b.y) * (a.z + b.z)
        n.y += (a.z - b.z) * (a.x + b.x)
        n.z += (a.x - b.x) * (a.y + b.y)
    return n


class Builder:
    def __init__(self):
        self.co = []        # Vector
        self.grp = []       # bone name
        self.flags = []     # set of str
        self.part = []      # (part name, deciding point or None for the vertex itself)
        self.now = ("", None)
        self.closed = {}    # vertex index -> closed-mouth position (jaw)
        self.faces = []     # dict(v, uv=[(island, lu, lv)], region, smooth)
        self.islands = {}   # name -> (w, h) in metres * texel scale

    def v(self, co, grp, flags=()):
        assert grp is not None
        self.co.append(Vector(co))
        self.grp.append(grp)
        self.flags.append(set(flags))
        self.part.append(self.now)
        return len(self.co) - 1

    def island(self, name, w, h):
        if name not in self.islands:
            self.islands[name] = (max(w, 1e-4), max(h, 1e-4))

    def f(self, vs, uvs, region, smooth=True, out=None, ref_pt=None, flip=None):
        pts = [self.co[i] for i in vs]
        if flip is None:
            n = newell(pts)
            cen = sum(pts, Vector()) / len(pts)
            if out is not None:
                flip = n.dot(Vector(out)) < 0
            elif ref_pt is not None:
                flip = n.dot(cen - Vector(ref_pt)) < 0
            else:
                flip = False
        if flip:
            vs = list(reversed(vs))
            uvs = list(reversed(uvs))
        self.faces.append({"v": list(vs), "uv": list(uvs), "region": region,
                           "smooth": smooth})
        return len(self.faces) - 1

    def tri_count(self):
        return sum(len(f["v"]) - 2 for f in self.faces)


# --------------------------------------------------------------------------
# Loft frames and surface sampling
# --------------------------------------------------------------------------
def frames(rings, ref):
    cs = [r["c"] for r in rings]
    out = []
    for i in range(len(cs)):
        a = cs[max(i - 1, 0)]
        b = cs[min(i + 1, len(cs) - 1)]
        t = (b - a).normalized()
        rv = Vector(ref)
        v = (rv - rv.dot(t) * t).normalized()
        u = t.cross(v).normalized()
        if u.x < 0:
            u = -u
        out.append((t, u, v))
    return out


def ring_point(r, fr, a, scale=1.0):
    t, u, v = fr
    ca, sa = math.cos(a), math.sin(a)
    rv = r["rp"] if sa >= 0 else r["rn"]
    pf = 1.0 - r["pinch"] * ca * ca
    return r["c"] + u * (r["rx"] * ca * pf * scale) + v * (rv * sa * pf * scale)


def surface(rings, ref, s, a_deg, scale=1.0):
    """Point on a loft surface at fractional ring index s and angle a."""
    fr = frames(rings, ref)
    i = max(0, min(int(math.floor(s)), len(rings) - 2))
    f = s - i
    r0, r1 = rings[i], rings[i + 1]
    t = (fr[i][0] * (1 - f) + fr[i + 1][0] * f).normalized()
    u = (fr[i][1] * (1 - f) + fr[i + 1][1] * f).normalized()
    v = (fr[i][2] * (1 - f) + fr[i + 1][2] * f).normalized()
    r = {"c": r0["c"] * (1 - f) + r1["c"] * f,
         "rx": r0["rx"] * (1 - f) + r1["rx"] * f,
         "rp": r0["rp"] * (1 - f) + r1["rp"] * f,
         "rn": r0["rn"] * (1 - f) + r1["rn"] * f, "pinch": 0.0}
    return ring_point(r, (t, u, v), a_deg * D2R, scale), r["c"], (t, u, v)


def perimeter(r, fr, half):
    n = 48
    if half:
        angs = [(-90 + 180 * k / n) * D2R for k in range(n + 1)]
    else:
        angs = [(360 * k / n) * D2R for k in range(n + 1)]
    pts = [ring_point(r, fr, a) for a in angs]
    return sum((pts[k + 1] - pts[k]).length for k in range(len(pts) - 1))


def midgroup(g):
    """A vertex on the x=0 plane must belong to a centre bone."""
    return g if g in CENTER else "bricho"


# --------------------------------------------------------------------------
# Loft
# --------------------------------------------------------------------------
def loft(B, name, rings, *, half, sides, sel=None, ref=(0, 1, 0), a0=225.0,
         cap_start=False, cap_end=False, dome_start=0.0, dome_end=0.0,
         region="skin", region_fn=None, iscale=1.0, flip_v=False,
         dents=None, dent_region="socket", flags=(), smooth=True,
         extra_tip=None, cap_region=None, extra_tip_group=None):
    sel = list(range(len(rings))) if sel is None else list(sel)
    B.now = (name, None)
    F = frames(rings, ref)
    # UV island sizes from the full ring list (LOD independent)
    L = [0.0]
    for i in range(len(rings) - 1):
        L.append(L[-1] + (rings[i + 1]["c"] - rings[i]["c"]).length)
    total = L[-1]
    vfrac = [l / total for l in L]
    body = [r for r in rings if not r["tip"]]
    bodyF = [F[i] for i, r in enumerate(rings) if not r["tip"]]
    per = sum(perimeter(r, fr, half) for r, fr in zip(body, bodyF)) / len(body)
    B.island(name, per * iscale, total * iscale)

    N = sides
    if half:
        angs = [(-90.0 + 180.0 * k / N) for k in range(N + 1)]
    else:
        angs = [(a0 + 360.0 * k / N) % 360.0 for k in range(N)]
    ucol = [k / N for k in range(N + 1)]

    dents = dents or {}
    dent_verts = set()
    grid = []
    for i in sel:
        r = rings[i]
        if r["tip"]:
            grid.append(("tip", B.v(r["c"], r["g"] if not half else midgroup(r["g"]) if abs(r["c"].x) < 1e-9 else r["g"], tuple(flags) + ("apex",))))
            continue
        col = []
        for k, ad in enumerate(angs):
            sc = 1.0
            for (di, dang), dsc in dents.items():
                if di == i and abs(((ad - dang + 180) % 360) - 180) < 0.5:
                    sc = dsc
            p = ring_point(r, F[i], ad * D2R, sc)
            g = r["g"]
            if half and k in (0, N):
                p.x = 0.0
                g = midgroup(g)
            vi = B.v(p, g, flags)
            if sc != 1.0:
                dent_verts.add(vi)
            col.append(vi)
        grid.append(("ring", col))
    if extra_tip is not None:
        g = extra_tip_group or rings[sel[-1]]["g"]
        grid.append(("tip", B.v(extra_tip, g, tuple(flags) + ("apex",))))
        vfrac_extra = 1.0
    # winding: decide once from a reference quad on the first two body rings
    i0, i1 = 0, 1
    r0, r1 = rings[i0], rings[i1]
    a_ref = angs[0] * D2R
    a_ref2 = angs[1] * D2R
    q = [ring_point(r0, F[i0], a_ref), ring_point(r0, F[i0], a_ref2),
         ring_point(r1, F[i1], a_ref2) if not r1["tip"] else r1["c"],
         ring_point(r1, F[i1], a_ref) if not r1["tip"] else r1["c"]]
    if r1["tip"]:
        q = q[:3]
    nrm = newell(q)
    axis = (r0["c"] + r1["c"]) * 0.5
    cen = sum(q, Vector()) / len(q)
    flip = nrm.dot(cen - axis) < 0

    def vv(i_sel_pos):
        if i_sel_pos >= len(sel):
            val = 1.0
        else:
            val = vfrac[sel[i_sel_pos]]
        return 1.0 - val if flip_v else val

    nseg = N
    for j in range(len(grid) - 1):
        kindA, A = grid[j]
        kindB, Bc = grid[j + 1]
        va, vb = vv(j), vv(j + 1)
        for k in range(nseg):
            k1 = k + 1
            if half:
                ka, kb = k, k1
                amid = (angs[k] + angs[k1]) * 0.5
            else:
                ka, kb = k, k1 % N
                amid = angs[k] + 180.0 / N
            reg = region_fn(sel[j], k, amid) if region_fn else region
            uA = (ucol[k], ucol[k1])
            if kindA == "ring" and kindB == "ring":
                vs = [A[ka], A[kb], Bc[kb], Bc[ka]]
                uv = [(name, uA[0], va), (name, uA[1], va), (name, uA[1], vb), (name, uA[0], vb)]
            elif kindA == "ring" and kindB == "tip":
                vs = [A[ka], A[kb], Bc]
                uv = [(name, uA[0], va), (name, uA[1], va), (name, (uA[0] + uA[1]) * 0.5, vb)]
            else:
                continue
            if dent_verts & set(vs):
                reg = dent_region
            B.f(vs, uv, reg, smooth=smooth, flip=flip)

    cap_reg = cap_region or region

    def cap(pos, kind, col, ring, fr, dome, sign):
        cname = name + ("_cs" if sign < 0 else "_ce")
        rm = max(ring["rx"], ring["rp"], ring["rn"])
        if half:
            B.island(cname, rm * iscale, 2 * rm * iscale)
        else:
            B.island(cname, 2 * rm * iscale, 2 * rm * iscale)
        t = fr[0]
        cpos = ring["c"] + t * (sign * dome * rm)
        g = ring["g"]
        if half:
            cpos.x = 0.0
            g = midgroup(g)
        ci = B.v(cpos, g, flags)
        cuv = (cname, 0.0, 0.5) if half else (cname, 0.5, 0.5)
        n = len(col)
        segs = n - 1 if half else n
        for k in range(segs):
            ka, kb = k, (k + 1) % n
            pa, pb = angs[ka] * D2R, angs[kb] * D2R

            def luv(a):
                ca, sa = math.cos(a), math.sin(a)
                rv = ring["rp"] if sa >= 0 else ring["rn"]
                if half:
                    return (cname, ca * ring["rx"] / rm, 0.5 + 0.5 * sa * rv / rm)
                return (cname, 0.5 + 0.5 * ca * ring["rx"] / rm, 0.5 + 0.5 * sa * rv / rm)
            B.f([ci, col[ka], col[kb]], [cuv, luv(pa), luv(pb)], cap_reg,
                smooth=smooth, out=t * sign)

    if cap_start and grid[0][0] == "ring":
        cap(0, "s", grid[0][1], rings[sel[0]], F[sel[0]], dome_start, -1)
    if cap_end and grid[-1][0] == "ring":
        cap(-1, "e", grid[-1][1], rings[sel[-1]], F[sel[-1]], dome_end, +1)
    return grid


# --------------------------------------------------------------------------
# Small pieces: open/closed fans around an apex (spines, claws, teeth, ears)
# --------------------------------------------------------------------------
def fan_unfold(apex, base, closed):
    seq = list(base) + ([base[0]] if closed else [])
    pts2 = [(0.0, 0.0)]
    ang = 0.0
    prev = None
    for p in seq:
        d = p - apex
        if prev is not None:
            ang += prev.angle(d)
        pts2.append((d.length * math.cos(ang), d.length * math.sin(ang)))
        prev = d
    # rotate the flat fan to its smallest bounding box (tighter packing)
    bestr = None
    for step in range(36):
        th = math.pi * step / 36
        c, s_ = math.cos(th), math.sin(th)
        rp = [(x * c - y * s_, x * s_ + y * c) for x, y in pts2]
        xs_ = [p[0] for p in rp]
        ys_ = [p[1] for p in rp]
        area = (max(xs_) - min(xs_)) * (max(ys_) - min(ys_))
        if bestr is None or area < bestr[0]:
            bestr = (area, rp)
    pts2 = bestr[1]
    xs = [p[0] for p in pts2]
    ys = [p[1] for p in pts2]
    w, h = max(xs) - min(xs), max(ys) - min(ys)
    loc = [((x - min(xs)) / max(w, 1e-6), (y - min(ys)) / max(h, 1e-6)) for x, y in pts2]
    return loc, w, h


def fan_piece(B, name, apex, base, grp, region, *, closed=True, iscale=1.0,
              flags=(), ref_pt=None, apex_group=None, base_groups=None,
              region_fn=None, on=None):
    """on: the loft this piece sits on; it then takes the weights of that loft at the piece's base."""
    apex = Vector(apex)
    base = [Vector(b) for b in base]
    B.now = (on or name, sum(base, Vector()) / len(base))
    loc, w, h = fan_unfold(apex, base, closed)
    B.island(name, w * iscale, h * iscale)
    ai = B.v(apex, apex_group or grp, tuple(flags) + ("apex",))
    bis = [B.v(b, (base_groups[i] if base_groups else grp), flags) for i, b in enumerate(base)]
    if ref_pt is None:
        ref_pt = (apex + sum(base, Vector())) / (len(base) + 1)
    n = len(base)
    segs = n if closed else n - 1
    for k in range(segs):
        kb = (k + 1) % n
        uv = [(name,) + loc[0], (name,) + loc[1 + k], (name,) + loc[2 + k]]
        reg = region_fn(k) if region_fn else region
        B.f([ai, bis[k], bis[kb]], uv, reg, smooth=False, ref_pt=ref_pt)
    return ai, bis


def disc(B, name, center, n_out, e1, rx, ry, sides, grp, region, *, bulge=0.004,
         iscale=1.0, flags=(), with_center=True):
    """Convex almond disc (eyes). UV analytic so every LOD maps the same island."""
    B.now = (name, None)
    B.island(name, 2 * rx * iscale, 2 * ry * iscale)
    n_out = Vector(n_out).normalized()
    e1 = Vector(e1).normalized()
    e2 = n_out.cross(e1).normalized()
    ring = []
    uvs = []
    for k in range(sides):
        a = 2 * math.pi * k / sides
        p = Vector(center) + e1 * (rx * math.cos(a)) + e2 * (ry * math.sin(a))
        ring.append(B.v(p, grp, flags))
        uvs.append((name, 0.5 + 0.5 * math.cos(a), 0.5 + 0.5 * math.sin(a)))
    if with_center:
        ci = B.v(Vector(center) + n_out * bulge, grp, tuple(flags) + ("apex",))
        for k in range(sides):
            kb = (k + 1) % sides
            B.f([ci, ring[k], ring[kb]], [(name, 0.5, 0.5), uvs[k], uvs[kb]], region,
                smooth=True, out=n_out)
    else:
        B.f(ring, uvs, region, smooth=True, out=n_out)


# --------------------------------------------------------------------------
# Mirror right half to a full body
# --------------------------------------------------------------------------
def mirrored(B):
    M = Builder()
    M.islands = dict(B.islands)
    M.co = [c.copy() for c in B.co]
    M.grp = list(B.grp)
    M.flags = [set(f) for f in B.flags]
    M.closed = dict(B.closed)
    M.w = [skin_weights(p, g, q or c) for (p, q), g, c in zip(B.part, B.grp, B.co)]
    for i, c in enumerate(B.co):        # the middle line belongs to both sides alike
        if abs(c.x) < 1e-6:
            M.w[i] = {}
            for b, v in skin_weights(B.part[i][0], B.grp[i], B.part[i][1] or c).items():
                b = b if b in CENTER else "bricho"
                M.w[i][b] = min(1.0, M.w[i].get(b, 0.0) + v)
    remap = {}
    for i, c in enumerate(B.co):
        assert c.x > -1e-6, ("right half has a vertex at x<0", i, c, B.grp[i])
        if abs(c.x) < 1e-6:
            assert B.grp[i] in CENTER, ("midline vertex on sided bone", B.grp[i], c)
            remap[i] = i
        else:
            j = len(M.co)
            M.co.append(Vector((-c.x, c.y, c.z)))
            M.grp.append(MIRROR.get(B.grp[i], B.grp[i]))
            M.flags.append(set(B.flags[i]) | {"left"})
            M.w.append({MIRROR.get(b, b): v for b, v in M.w[i].items()})
            if i in B.closed:
                cc = B.closed[i]
                M.closed[j] = Vector((-cc.x, cc.y, cc.z))
            remap[i] = j
    M.faces = [dict(f) for f in B.faces]
    for f in B.faces:
        M.faces.append({"v": [remap[i] for i in reversed(f["v"])],
                        "uv": list(reversed(f["uv"])),
                        "region": f["region"], "smooth": f["smooth"]})
    return M


# --------------------------------------------------------------------------
# Skin weights: a linear ramp across every joint, at most two bones on most vertices
# --------------------------------------------------------------------------
RAMP = {"waist": .060, "ribs": .050, "neck_base": .040, "skull": .020, "elbow": .045, "wrist": .035,
        "knee": .050, "hock": .045, "toe": .030}


def ramp(v, joint, axis=2):
    """0 below the joint, 1 above it, straight in between."""
    h = RAMP[joint]
    return max(0.0, min(1.0, (v - JOINTS[joint][axis] + h) / (2 * h)))


def skin_weights(part, grp, co):
    """{bone: weight} of one vertex of the right half. ``part`` is the loft or fan it belongs to, ``co``
    the point that decides (the base of a spine, so spines and spurs stay stiff)."""
    z = co.z
    if part == "torso":
        low = grp if grp in ("pzadek", "bricho") else ("bricho" if co.x < 1e-6 else "pzadek")
        a, b = ramp(z, "waist"), ramp(z, "ribs")
        w = {low: 1 - a, "zebra": a * (1 - b), "hrudnik": a * b}
        # the flesh round the shoulder follows the shoulder blade
        s = 0.5 * max(0.0, min(1.0, (co.x - 0.04) / 0.06)) * max(0.0, min(1.0, (z - 1.40) / 0.08))
        w["hrudnik"] -= s * w["hrudnik"]
        w["prameno"] = s * a * b
        # a little of the thigh at the hip, so the groin does not tear
        t = 0.3 * max(0.0, min(1.0, (co.x - 0.05) / 0.05)) * max(0.0, min(1.0, (1.0 - z) / 0.06))
        w[low] -= t
        w["pstehno"] = t
    elif part == "neck":
        a, b = ramp(z, "neck_base"), ramp(z, "skull")
        w = {"hrudnik": 1 - a, "krk": a * (1 - b), "hlava": a * b}
    elif part == "arm":
        a, b = ramp(z, "elbow"), ramp(z, "wrist")
        w = {"pbiceps": a, "ploket": (1 - a) * b, "pruka": (1 - a) * (1 - b)}
    elif part == "leg":
        a, b = ramp(z, "knee"), ramp(z, "hock")
        w = {"pstehno": a, "pholen": (1 - a) * b, "pchodidlo": (1 - a) * (1 - b)}
        t = 0.3 * max(0.0, min(1.0, (z - 0.93) / 0.05))
        w["pstehno"] -= t
        w["pzadek"] = t
    elif part == "foot":
        a, b = ramp(z, "hock"), ramp(co.y, "toe", 1)
        w = {"pholen": a, "pchodidlo": (1 - a) * (1 - b), "pprsty": (1 - a) * b}
    else:
        w = {grp: 1.0}
    # steps of 1/128, the finest the engine keeps
    k = {b: round(v * 128) for b, v in w.items()}
    k = {b: v for b, v in k.items() if v >= 4}
    top = max(k, key=k.get)
    k[top] += 128 - sum(k.values())
    return {b: math.ceil(v * 255 / 128) / 255 for b, v in k.items()}


# --------------------------------------------------------------------------
# UV packing (shelf packer, no rotation)
# --------------------------------------------------------------------------
def pack(islands, size=512, pad_px=5, weights=None):
    pad = pad_px / size
    items = sorted(islands.items(), key=lambda kv: (-kv[1][1], kv[0]))

    def attempt(s):
        # skyline bottom-left packer: each island goes where its top is lowest
        sky = [(0.0, 1.0, pad)]  # segments (x0, x1, height)
        rects = {}
        for name, (w, h) in items:
            W, H = w * s + pad, h * s + pad
            if W + pad > 1.0:
                return None
            best = None
            xs = sorted({seg[0] for seg in sky} | {seg[1] - W for seg in sky})
            for x in xs:
                if x < 0 or x + W > 1.0 - pad + 1e-9:
                    continue
                y = max(hh for (a, b, hh) in sky if b > x + 1e-9 and a < x + W - 1e-9)
                if y + H > 1.0 + 1e-9:
                    continue
                key = (y + H, x)
                if best is None or key < best[0]:
                    best = (key, x, y)
            if best is None:
                return None
            _, x, y = best
            rects[name] = (x + pad, y, W - pad, H - pad)
            new = []
            for (a, b, hh) in sky:
                if b <= x or a >= x + W:
                    new.append((a, b, hh))
                else:
                    if a < x:
                        new.append((a, x, hh))
                    if b > x + W:
                        new.append((x + W, b, hh))
            new.append((x, x + W, y + H))
            sky = sorted(new)
        return rects

    lo, hi = 0.01, 50.0
    best = None
    for _ in range(60):
        mid = (lo + hi) * 0.5
        r = attempt(mid)
        if r is None:
            hi = mid
        else:
            lo, best = mid, r
    return best, lo


def apply_uv(rects, island, lu, lv):
    x, y, w, h = rects[island]
    return (x + lu * w, y + lv * h)
