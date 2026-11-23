"""Garagon's separate hard parts (numpy only): dorsal fins, brow ridges, tusks, teeth, cheek spikes,
head horn, eyes and claws. Each part is a closed triangle mesh with its bone and its kind.

Build space: x = his left, y = back (he faces -y), z = up, metres.
"""
import math

import numpy as np

import garagon_design as D
import garagon_field as G


def _norm(v):
    v = np.asarray(v, dtype=np.float64)
    return v / max(np.linalg.norm(v), 1e-12)


class Part:
    def __init__(self, name, verts, tris, bone, kind, band=0, uvs=None):
        self.name, self.verts, self.tris, self.bone, self.kind, self.band = name, np.asarray(verts), np.asarray(tris), bone, kind, band

    def __repr__(self):
        return "Part(%s, %d v, %d t, %s, %s, band %d)" % (self.name, len(self.verts), len(self.tris), self.bone, self.kind, self.band)


def orient_out(verts, tris, centre):
    """Wind every triangle so its normal points away from `centre` (closed convex-ish pieces)."""
    v = verts
    t = tris.copy()
    n = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    c = v[t].mean(axis=1) - centre
    flip = np.einsum("ij,ij->i", n, c) < 0
    t[flip] = t[flip][:, ::-1]
    return t


# ------------------------------------------------------------------------------------------------
# tubes: claws, tusks, teeth, spikes, horn
# ------------------------------------------------------------------------------------------------
def tube(path, radii, sides=6, twist=0.0, flat=1.0):
    """A tapering tube along `path` (k points). A radius of 0 at the end makes a point. The start is
    capped. `flat` < 1 squashes the section across the first frame axis (a blade)."""
    path = [np.asarray(p, dtype=np.float64) for p in path]
    k = len(path)
    verts, tris = [], []
    up = np.array([0.0, 0.0, 1.0])
    rings = []
    prev_u = None
    for i in range(k):
        t = _norm(path[min(i + 1, k - 1)] - path[max(i - 1, 0)])
        ref = up if abs(t @ up) < 0.9 else np.array([1.0, 0.0, 0.0])
        if prev_u is None:
            u = _norm(np.cross(t, ref))
        else:
            u = _norm(prev_u - (prev_u @ t) * t)
        prev_u = u
        w = np.cross(t, u)
        r = radii[i]
        if r <= 1e-6:
            rings.append([len(verts)])
            verts.append(path[i])
            continue
        ring = []
        for s in range(sides):
            a = 2.0 * math.pi * s / sides + twist
            ring.append(len(verts))
            verts.append(path[i] + r * (math.cos(a) * u * flat + math.sin(a) * w))
        rings.append(ring)
    for i in range(k - 1):
        a, b = rings[i], rings[i + 1]
        if len(b) == 1:
            for s in range(len(a)):
                tris.append((a[s], a[(s + 1) % len(a)], b[0]))
        else:
            for s in range(len(a)):
                s1 = (s + 1) % len(a)
                tris.append((a[s], a[s1], b[s1]))
                tris.append((a[s], b[s1], b[s]))
    # base cap
    base = rings[0]
    if len(base) > 2:
        c = len(verts)
        verts.append(path[0] - 0.05 * _norm(path[1] - path[0]))
        for s in range(len(base)):
            tris.append((base[(s + 1) % len(base)], base[s], c))
    verts = np.array(verts)
    tris = np.array(tris, dtype=np.int64)
    # wind outward from the local axis
    out = []
    for tri in tris:
        p = verts[tri]
        n = np.cross(p[1] - p[0], p[2] - p[0])
        cen = p.mean(axis=0)
        # nearest axis point
        best = min(path, key=lambda q: np.linalg.norm(q - cen))
        out.append(tri if n @ (cen - best) >= 0 else tri[::-1])
    return verts, np.array(out, dtype=np.int64)


def bezier(p0, p1, p2, n):
    p0, p1, p2 = (np.asarray(p, dtype=np.float64) for p in (p0, p1, p2))
    return [(1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t * t * p2 for t in np.linspace(0.0, 1.0, n)]


# ------------------------------------------------------------------------------------------------
# slabs: fins and brow ridges
# ------------------------------------------------------------------------------------------------
def fin_outline(L, Hf, rng, jag=0.12, base_depth=1.2, lean=0.15, second=True):
    """Outline in (u, v): u along the spine (+u = toward the tail), v outward. Jagged stepped edges."""
    peak_u = (lean + rng.uniform(-0.06, 0.08)) * L
    pts = [(-0.5 * L, -base_depth), (-0.5 * L, 0.0)]
    # front edge: base front corner to the peak, a sawtooth of 3 teeth
    n_front = 2
    a = np.array([-0.5 * L, 0.0])
    b = np.array([peak_u, Hf])
    e = b - a
    nrm = _norm(np.array([-e[1], e[0]]))          # left of the edge = outward for the front edge
    for i in range(1, n_front * 2):
        t = i / (n_front * 2.0)
        off = (jag * Hf * rng.uniform(0.6, 1.2)) if i % 2 else (-0.25 * jag * Hf)
        p = a + t * e + off * nrm
        pts.append(tuple(p))
    pts.append(tuple(b))
    # back edge: peak to the back base corner, with a secondary point
    c = np.array([0.5 * L, 0.0])
    e = c - b
    nrm = _norm(np.array([-e[1], e[0]]))
    n_back = 2
    for i in range(1, n_back * 2):
        t = i / (n_back * 2.0)
        off = (jag * Hf * rng.uniform(0.8, 1.4)) if i % 2 else (-0.2 * jag * Hf)
        if second and i == 1 and rng.uniform() < 0.4:
            off += 0.1 * Hf
        p = b + t * e + off * nrm
        pts.append(tuple(p))
    pts.append((0.5 * L, 0.0))
    pts.append((0.5 * L, -base_depth))
    return np.array(pts)


def slab(outline, thick, inner=0.5, ridge_lift=1.15):
    """A faceted stone slab from a 2D outline (u, v): outer ring at w = 0, an inner ring shrunk toward
    the centre at w = +-thick (tapering upward), and a cap fan on each side."""
    n = len(outline)
    vmin, vmax = outline[:, 1].min(), outline[:, 1].max()
    cen = np.array([np.mean(outline[:, 0]) * 0.6, vmin + 0.32 * (vmax - vmin)])
    verts = [(u, v, 0.0) for u, v in outline]
    tris = []
    for side in (1.0, -1.0):
        ring = []
        for u, v in outline:
            p = cen + inner * (np.array([u, v]) - cen)
            taper = 1.0 - 0.65 * max(0.0, (p[1] - vmin) / max(vmax - vmin, 1e-6))
            ring.append(len(verts))
            verts.append((p[0], p[1], side * thick * taper))
        c = len(verts)
        taper_c = 1.0 - 0.65 * max(0.0, (cen[1] - vmin) / max(vmax - vmin, 1e-6))
        verts.append((cen[0], cen[1], side * thick * taper_c * ridge_lift))
        for i in range(n):
            j = (i + 1) % n
            q = [i, j, ring[j], ring[i]]
            if side < 0:
                q = q[::-1]
            tris.append((q[0], q[1], q[2]))
            tris.append((q[0], q[2], q[3]))
            t3 = (ring[i], ring[j], c)
            tris.append(t3 if side > 0 else t3[::-1])
    verts = np.array(verts, dtype=np.float64)
    tris = np.array(tris, dtype=np.int64)
    # wind so each face points to its side (w) or outward in the plane
    out = []
    for tri in tris:
        p = verts[tri]
        nn = np.cross(p[1] - p[0], p[2] - p[0])
        cw = p[:, 2].mean()
        if abs(cw) > 1e-6:
            ok = nn[2] * cw >= 0
        else:
            ok = (p[:, :2].mean(axis=0) - cen) @ nn[:2] >= 0
        out.append(tri if ok else tri[::-1])
    return verts, np.array(out, dtype=np.int64)


def place(local, origin, u, v, w):
    """Local (u, v, w) points into build space."""
    return origin + local[:, 0:1] * u + local[:, 1:2] * v + local[:, 2:3] * w


# ------------------------------------------------------------------------------------------------
# the dorsal line
# ------------------------------------------------------------------------------------------------
def spine_samples(n=200):
    SP = D.spine()
    P = np.array([e[0] for e in SP], dtype=np.float64)
    Dr = np.array([_norm(e[1]) for e in SP])
    Gp = np.array([e[2] for e in SP], dtype=np.float64)
    seg = np.linalg.norm(np.diff(P, axis=0), axis=1)
    s_at = np.concatenate([[0.0], np.cumsum(seg)]) / seg.sum()
    s = np.linspace(0.0, 1.0, n)
    pts = np.stack([np.interp(s, s_at, P[:, a]) for a in range(3)], axis=1)
    dirs = np.stack([np.interp(s, s_at, Dr[:, a]) for a in range(3)], axis=1)
    dirs /= np.linalg.norm(dirs, axis=1)[:, None]
    gaps = np.interp(s, s_at, Gp)
    return s, pts, dirs, seg.sum(), gaps


def dorsal_surface(log=print):
    """Surface points of the dorsal line: (s, point, outward, tangent)."""
    s, pts, dirs, length, gaps = spine_samples(120)
    surf = G.trace_many(pts + 14.0 * dirs, -dirs, max_t=20.0)
    bad = np.isnan(surf[:, 0])
    surf[bad] = pts[bad]
    tang = np.gradient(surf, axis=0)
    tang /= np.maximum(np.linalg.norm(tang, axis=1), 1e-9)[:, None]
    log("dorsal line %.1f m (interior path)" % length)
    return s, surf, dirs, tang, gaps


def fins(log=print):
    rng = np.random.default_rng(5)
    s, surf, dirs, tang, gaps = dorsal_surface(log)
    arc = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(surf, axis=0), axis=1))])
    total = arc[-1]
    out = []
    n = D.FINS_PER_ROW
    for row, side in enumerate((1.0, -1.0)):
        for i in range(n):
            f = (i + 0.5 + (0.0 if side > 0 else 0.5)) / (n + 0.5)
            f = min(f, 0.985)
            a = f * total
            k = int(np.searchsorted(arc, a).clip(1, len(arc) - 1))
            t0 = (a - arc[k - 1]) / max(arc[k] - arc[k - 1], 1e-9)
            p = surf[k - 1] + t0 * (surf[k] - surf[k - 1])
            sv = s[k - 1] + t0 * (s[k] - s[k - 1])
            tv = _norm(tang[k])
            outv = _norm(dirs[k] - (dirs[k] @ tv) * tv)
            wv = _norm(np.cross(tv, outv))       # points to his left or right
            # the two rows stand a little apart and lean out
            gap = gaps[k - 1] + t0 * (gaps[k] - gaps[k - 1])
            tilt = math.radians(5.0 + 3.0 * gap) * side
            outv2 = _norm(math.cos(tilt) * outv + math.sin(tilt) * wv)
            wv2 = _norm(np.cross(tv, outv2))
            hgt = D.fin_height(sv) * rng.uniform(0.92, 1.08) * (1.0 if side > 0 else 0.9)
            L = max(1.2, total / n * rng.uniform(1.0, 1.15))
            L = min(L, 0.5 * hgt + 0.9)
            outline = fin_outline(L, hgt, rng, jag=0.07, base_depth=1.0 + 0.14 * hgt, lean=0.3)
            loc, tri = slab(outline, thick=0.06 * L + 0.02 * hgt + 0.12, inner=0.55, ridge_lift=1.1)
            # sink the base into the body where the back falls away under the row
            origin = p + side * gap * wv - (0.3 + 0.08 * gap * gap) * outv
            world = place(loc, origin, tv, outv2, wv2)
            out.append(Part("fin_%s%02d" % ("l" if side > 0 else "r", i), world, tri, None, "fin"))
            out[-1].s = sv
            out[-1].origin = origin - 0.8 * outv
    # bands by order along the line: kj_glow7 at the neck, kj_glow1 at the tail end
    order = sorted(range(len(out)), key=lambda j: out[j].s)
    for rank, j in enumerate(order):
        out[j].band = D.N_BANDS - int(rank * D.N_BANDS / len(out))
    labs = G.bone_labels(np.array([p.origin for p in out]))
    for p, b in zip(out, labs):
        # fins over the shoulders ride with the chest, not the neck
        p.bone = "hrudnik" if (b == "krk" and p.s > 0.12) else b
    return out


# ------------------------------------------------------------------------------------------------
# head pieces
# ------------------------------------------------------------------------------------------------
def head_parts(log=print):
    out = []
    rng = np.random.default_rng(9)
    for side in (1.0, -1.0):
        sx = "l" if side > 0 else "r"
        # tusk: from the outer front of the lower jaw, up past the upper lip, tip curling in
        base = np.array(D.P((3.0 * side, -13.7, 30.3)))
        path = bezier(base, D.P((3.75 * side, -15.4, 32.8)), D.P((3.25 * side, -15.2, 35.4)), 7)
        v, t = tube(path, [0.82, 0.78, 0.7, 0.58, 0.44, 0.26, 0.0], sides=8)
        out.append(Part("tusk_" + sx, v, t, "ded_jaw", "bone"))
        # brow ridge: an angled pale slab over each eye, rising to the temple
        hits = G.trace_many(np.array([D.P((0.9 * side, -22.0, 36.55)), D.P((3.4 * side, -22.0, 36.9))]), np.array([[0, 1.0, 0], [0, 1.0, 0]]), 16.0)
        if np.isnan(hits).any():
            raise RuntimeError("brow trace missed the forehead: %s" % hits)
        a, b = hits[0], hits[1]
        b = b + np.array([0.0, -0.2, 0.4])
        L = np.linalg.norm(b - a)
        u = _norm(b - a)
        # its outward direction: forward and up, square to its length
        fwd = _norm(np.array([0.0, -0.95, 0.25]))
        outv = _norm(fwd - (fwd @ u) * u)
        w = _norm(np.cross(u, outv))
        outline = np.array([(-0.55 * L, -0.7), (-0.55 * L, 0.35), (-0.25 * L, 0.85), (0.2 * L, 1.0), (0.55 * L, 0.8),
                            (0.68 * L, 0.2), (0.55 * L, -0.7)])
        loc, tri = slab(outline, thick=0.62, inner=0.5, ridge_lift=1.05)
        out.append(Part("brow_" + sx, place(loc, 0.5 * (a + b) + 0.05 * outv, u, outv, w), tri, "hlava", "bone"))
        # cheek spike fan: five spikes pointing back and out from the cheek
        for k, (up, ln, back) in enumerate(((1.1, 3.0, 0.45), (0.55, 4.0, 0.65), (0.02, 4.6, 0.8), (-0.5, 4.1, 0.7), (-1.0, 3.1, 0.5))):
            d0 = _norm(np.array([side * 1.0, back, up]))
            start = np.array(D.P((2.0 * side, -9.4, 33.3 + 0.15 * up)))
            hit = G.trace_to_surface(start + 8.0 * d0, -d0, max_t=10.0)
            if hit is None:
                hit = start + 2.5 * d0
            dirv = _norm(np.array([side * 0.85, back + 0.45, up * 0.85]))
            base = hit - 0.35 * dirv
            tip = hit + ln * dirv
            mid = 0.5 * (base + tip) + np.array([0, 0, 0.12 * ln])
            v, t = tube([base, mid, tip], [0.5 + 0.05 * ln, 0.34, 0.0], sides=5, flat=0.85)
            out.append(Part("cheekspike_%s%d" % (sx, k), v, t, "hlava", "bone"))
        # eyeball
        c, r = G.EYE_L
        c = np.array([c[0] * side, c[1], c[2]])
        v, t = uv_sphere(c, r, 10, 7)
        out.append(Part("eye_" + sx, v, t, "hlava", "eye"))
    # head horn: a small pale nub on the crown
    v, t = tube(bezier(D.P((0.0, -9.4, 38.5)), D.P((0.0, -9.1, 39.5)), D.P((0.0, -8.4, 40.1)), 4), [0.75, 0.55, 0.32, 0.0], sides=6)
    out.append(Part("horn", v, t, "hlava", "bone"))
    out += teeth(log)
    return out


def uv_sphere(c, r, nu, nv):
    verts = [np.array(c) + np.array([0, 0, r])]
    for i in range(1, nv):
        th = math.pi * i / nv
        for j in range(nu):
            ph = 2 * math.pi * j / nu
            verts.append(np.array(c) + r * np.array([math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th)]))
    verts.append(np.array(c) - np.array([0, 0, r]))
    tris = []
    for j in range(nu):
        tris.append((0, 1 + j, 1 + (j + 1) % nu))
    for i in range(nv - 2):
        for j in range(nu):
            a = 1 + i * nu + j
            b = 1 + i * nu + (j + 1) % nu
            c2 = a + nu
            d = b + nu
            tris.append((a, c2, d))
            tris.append((a, d, b))
    last = len(verts) - 1
    for j in range(nu):
        a = 1 + (nv - 2) * nu + j
        b = 1 + (nv - 2) * nu + (j + 1) % nu
        tris.append((a, last, b))
    verts = np.array(verts)
    return verts, orient_out(verts, np.array(tris), np.array(c))


def teeth(log=print):
    """Rows of teeth on the inner lips, found by probing out of the mouth into the jaws."""
    out = []
    mouth_c = np.array([0.0, -11.8, 0.0])
    rows = [("up", 33.15, -1.0, "hlava", np.linspace(-78, 78, 12), (0.6, 1.0)),
            ("lo", 31.05, 1.0, "ded_jaw", np.linspace(-70, 70, 10), (0.5, 0.85))]
    for tag, z, pointing, bone, angles, (lmin, lmax) in rows:
        for k, ang in enumerate(angles):
            a = math.radians(ang)
            d = np.array([math.sin(a), -math.cos(a), 0.0])
            start = np.array(D.P((mouth_c[0], mouth_c[1], z)))
            hit = G.trace_to_surface(start, d, max_t=6.0)
            if hit is None:
                continue
            canine = tag == "up" and abs(abs(ang) - 50) < 8
            ln = 1.45 if canine else lmin + (lmax - lmin) * (0.5 + 0.5 * math.cos(a))
            r = 0.34 if canine else 0.22 + 0.06 * math.cos(a)
            base = hit + 0.3 * d + np.array([0, 0, -pointing * 0.15])
            tip = hit - 0.1 * d + np.array([0, 0, pointing * ln])
            v, t = tube([base, tip], [r, 0.0], sides=5)
            out.append(Part("tooth_%s%02d" % (tag, k), v, t, bone, "bone"))
    log("teeth: %d" % len(out))
    return out


def claws(log=print):
    out = []
    for side in (1.0, -1.0):
        sx = "l" if side > 0 else "r"
        hand = "lruka" if side > 0 else "pruka"
        toe = "lprsty" if side > 0 else "pprsty"
        for i, (a, b, c, r1, r2) in enumerate(D.FINGERS_L):
            b = np.array([b[0] * side, b[1], b[2]])
            c = np.array([c[0] * side, c[1], c[2]])
            d = _norm(c - b)
            base = c - 0.35 * d
            mid = c + 1.0 * _norm(d + np.array([0, -0.2, -0.3]))
            tip = mid + 1.35 * _norm(np.array([0.0, 0.25, -1.0]))
            v, t = tube(bezier(base, mid, tip, 5), [0.55, 0.47, 0.36, 0.2, 0.0], sides=6, flat=0.8)
            out.append(Part("claw_hand_%s%d" % (sx, i), v, t, hand, "bone"))
        for i, (a, b, r1, r2) in enumerate(D.TOES_L):
            a = np.array([a[0] * side, a[1], a[2]])
            b = np.array([b[0] * side, b[1], b[2]])
            d = _norm(b - a)
            base = b - 0.5 * d + np.array([0, 0, 0.1])
            mid = b + 1.1 * d + np.array([0, 0, 0.1])
            tip = mid + 1.2 * _norm(d + np.array([0, 0, -0.85]))
            tip[2] = max(tip[2], 0.08)
            v, t = tube(bezier(base, mid, tip, 5), [0.95, 0.82, 0.62, 0.34, 0.0], sides=6, flat=0.85)
            out.append(Part("claw_toe_%s%d" % (sx, i), v, t, toe, "bone"))
    return out


def all_parts(log=print):
    parts = fins(log) + head_parts(log) + claws(log)
    log("parts: %d (fins %d)" % (len(parts), sum(1 for p in parts if p.kind == "fin")))
    return parts
