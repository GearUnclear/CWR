"""Garagon's body as a signed distance field (numpy only): evaluation on points and on a grid,
the mesh by surface nets, region masks and bone labels for the build.

Build space (see garagon_design.py): x = his left, y = back, z = up, metres.
"""
import numpy as np

import garagon_design as D
import gsdf

NOISE = gsdf.Noise(seed=11)


def prim_eval(prim, p):
    kind = prim[0]
    if kind == "ell":
        return gsdf.sd_ellipsoid(p, prim[1], prim[2], prim[3])
    if kind == "cone":
        return gsdf.sd_round_cone(p, prim[1], prim[2], prim[3], prim[4])
    raise ValueError(kind)


def prim_bounds(prim, pad):
    kind = prim[0]
    if kind == "ell":
        c = np.array(prim[1])
        r = max(prim[2]) + pad
        return c - r, c + r
    a, b = np.array(prim[1]), np.array(prim[2])
    r = max(prim[3], prim[4]) + pad
    return np.minimum(a, b) - r, np.maximum(a, b) + r


ENTRIES = D.body_entries()
CUTS = [c for c in D.cuts() if not c[0].startswith("eye")]
EYE_L = None            # left eyeball centre and radius, set below from the sculpted surface


def paint_belly(p, soft_scale=1.0):
    """0..1: how much a point lies in the pale belly and throat."""
    m = np.zeros(len(p))
    for c, r, rot, soft in D.paint_volumes("belly"):
        d = gsdf.sd_ellipsoid(p, c, r, rot)
        m = np.maximum(m, 1.0 - gsdf.smoothstep(-soft * soft_scale, soft * soft_scale, d))
    return m


def relief(p, base):
    """Surface relief added to the distance: lumps everywhere, transverse grooves on the belly."""
    lump = 0.0
    for scale, amp in D.LUMPS:
        lump = lump + amp * NOISE.fbm(p, scale, octaves=2)
    belly = paint_belly(p)
    spacing, depth = D.BELLY_GROOVE
    # grooves run across the belly; wobble them a little so they are not ruled lines
    zz = p[:, 2] + 0.35 * NOISE.value(p / 2.5 + 5.0)
    groove = gsdf.smoothstep(0.55, 1.0, np.cos(2.0 * np.pi * zz / spacing))
    return base - lump * (1.0 - 0.75 * belly) + depth * groove * belly


# ---------------------------------------------------------------------------------------------------
# limb gap (round 3b): the forearm hangs against the thigh in the rest pose, and the smooth union (plus
# the lumps) joined the two skins into one surface. Skinned, that bridge stretched into a strand from
# forearm to thigh as soon as the arm lifted. The gap carves a slab along the middle surface between
# the arm group and the leg group wherever both are near, so the two skins stay apart.
# ---------------------------------------------------------------------------------------------------
ARM_BONES = ("lbiceps", "pbiceps", "lloket", "ploket", "lruka", "pruka")
LEG_BONES = ("lstehno", "pstehno", "lholen", "pholen", "lchodidlo", "pchodidlo", "lprsty", "pprsty")
ARM_PRIMS = [e[1] for e in ENTRIES if e[3] in ARM_BONES and not e[0].startswith("deltoid")]
LEG_PRIMS = [e[1] for e in ENTRIES if e[3] in LEG_BONES]
GAP = D.LIMB_GAP                          # (half width m, full where both are within m, fades out by m)


def _group_dist(prims, p):
    d = np.full(len(p), 1e3)
    for prim in prims:
        d = np.minimum(d, prim_eval(prim, p))
    return d


def limb_gap(p, d):
    """d with the slab between the arm and the leg groups carved out (outside)."""
    half, r0, r1 = GAP
    if half <= 0:
        return d
    lo = np.min([prim_bounds(pr, r1)[0] for pr in ARM_PRIMS], axis=0)
    hi = np.max([prim_bounds(pr, r1)[1] for pr in ARM_PRIMS], axis=0)
    sel = np.all((p >= lo) & (p <= hi), axis=1) & (d < r1)
    if not sel.any():
        return d
    q = p[sel]
    da = _group_dist(ARM_PRIMS, q)
    dl = _group_dist(LEG_PRIMS, q)
    m = 1.0 - gsdf.smoothstep(r0, r1, np.maximum(da, dl))
    c = half - np.abs(da - dl)            # > 0 near the middle surface between the groups
    out = d.copy()
    carved = np.maximum(d[sel], c)
    out[sel] = d[sel] * (1.0 - m) + carved * m
    return out


def field(p, with_relief=True):
    """Distance at arbitrary points (all primitives, no culling)."""
    d = np.full(len(p), 1e3)
    for _name, prim, k, _bone in ENTRIES:
        d = gsdf.smin(d, prim_eval(prim, p), k)
    for _name, prim, k in CUTS:
        d = gsdf.smax(d, -prim_eval(prim, p), k)
    if with_relief:
        d = relief(p, d)
    d = limb_gap(p, d)
    d = np.maximum(d, -p[:, 2])          # flat soles: nothing under the ground
    return d


def grid_field(lo, hi, step, log=print):
    """Field on a regular grid (lo, hi corners), culled per primitive by its bounds."""
    lo = np.asarray(lo, dtype=np.float64)
    shape = tuple(int(np.ceil((hi[a] - lo[a]) / step)) + 1 for a in range(3))
    F = np.full(shape, 1e3, dtype=np.float32)
    axes = [lo[a] + step * np.arange(shape[a]) for a in range(3)]

    def block(prim, pad):
        bmin, bmax = prim_bounds(prim, pad)
        i0 = [max(0, int(np.floor((bmin[a] - lo[a]) / step))) for a in range(3)]
        i1 = [min(shape[a], int(np.ceil((bmax[a] - lo[a]) / step)) + 1) for a in range(3)]
        if any(i1[a] <= i0[a] for a in range(3)):
            return None, None
        g = np.stack(np.meshgrid(axes[0][i0[0]:i1[0]], axes[1][i0[1]:i1[1]], axes[2][i0[2]:i1[2]], indexing="ij"), axis=-1)
        return (slice(i0[0], i1[0]), slice(i0[1], i1[1]), slice(i0[2], i1[2])), g.reshape(-1, 3)

    for name, prim, k, _bone in ENTRIES:
        sl, pts = block(prim, k + 1.5)
        if sl is None:
            continue
        cur = F[sl].reshape(-1).astype(np.float64)
        F[sl] = gsdf.smin(cur, prim_eval(prim, pts), k).reshape(F[sl].shape).astype(np.float32)
    for name, prim, k in CUTS:
        sl, pts = block(prim, k + 1.0)
        if sl is None:
            continue
        cur = F[sl].reshape(-1).astype(np.float64)
        F[sl] = gsdf.smax(cur, -prim_eval(prim, pts), k).reshape(F[sl].shape).astype(np.float32)
    # relief only near the surface
    near = np.abs(F) < 1.2
    idx = np.nonzero(near)
    pts = np.stack([axes[0][idx[0]], axes[1][idx[1]], axes[2][idx[2]]], axis=1)
    F[idx] = relief(pts, F[idx].astype(np.float64)).astype(np.float32)
    n_relief = len(idx[0])
    # the limb gap, on every cell near the arms
    gidx = np.nonzero(F < GAP[2])
    gpts = np.stack([axes[0][gidx[0]], axes[1][gidx[1]], axes[2][gidx[2]]], axis=1)
    before = F[gidx].copy()
    F[gidx] = limb_gap(gpts, F[gidx].astype(np.float64)).astype(np.float32)
    n_gap = int(((before < 0) & (F[gidx] >= 0)).sum())
    zz = axes[2][None, None, :]
    F = np.maximum(F, -zz).astype(np.float32)
    log("grid %s, %d cells near the surface, limb gap turned %d cells outside" % (str(shape), n_relief, n_gap))
    return F


def body_mesh(step=0.2, log=print):
    lo = (-21.0, -20.0, -0.6)
    hi = (21.0, 23.0, 42.0)
    F = grid_field(lo, hi, step, log)
    v, q = gsdf.surface_nets(F, lo, step)
    if gsdf.signed_volume(v, q) < 0:
        q = q[:, ::-1]
    # flat soles: vertices that ended a little under the ground go onto it
    v[:, 2] = np.maximum(v[:, 2], 0.0)
    log("surface nets: %d vertices, %d quads" % (len(v), len(q)))
    return v, q


def bone_labels(p):
    """Bone of the primitive nearest to each point (the one that 'owns' the surface there)."""
    best = np.full(len(p), 1e9)
    lab = np.empty(len(p), dtype=object)
    for _name, prim, _k, bone in ENTRIES:
        d = prim_eval(prim, p)
        better = d < best
        best = np.where(better, d, best)
        lab[better] = bone
    return lab


def mouth_mask(p):
    """1 inside the mouth (the faces the mouth cut made), 0 outside."""
    prim = CUTS[0][1]
    d = prim_eval(prim, p)
    return 1.0 - gsdf.smoothstep(0.05, 0.45, d)


def eye_socket_mask(p):
    m = np.zeros(len(p))
    for _n, prim, _k in CUTS[1:3]:
        d = prim_eval(prim, p)
        m = np.maximum(m, 1.0 - gsdf.smoothstep(0.0, 0.3, d))
    return m


def trace_to_surface(origin, direction, fn=field, max_t=30.0):
    """March from `origin` along `direction` until the field turns negative; returns the point."""
    direction = np.asarray(direction, dtype=np.float64)
    direction = direction / np.linalg.norm(direction)
    t = 0.0
    p = np.asarray(origin, dtype=np.float64)
    prev = fn(p[None, :])[0]
    step = 0.05
    while t < max_t:
        t += step
        q = p + t * direction
        f = fn(q[None, :])[0]
        if (f < 0) != (prev < 0):
            # bisect
            a, b = t - step, t
            for _ in range(30):
                m = 0.5 * (a + b)
                fm = fn((p + m * direction)[None, :])[0]
                if (fm < 0) == (prev < 0):
                    a = m
                else:
                    b = m
            return p + 0.5 * (a + b) * direction
        prev = f
    return None


def trace_many(origins, dirs, max_t=20.0, step=0.06, fn=field):
    """Vectorised trace_to_surface: first sign change of the field along each ray (NaN if none)."""
    O = np.asarray(origins, dtype=np.float64)
    Dv = np.asarray(dirs, dtype=np.float64)
    Dv = Dv / np.linalg.norm(Dv, axis=1)[:, None]
    n = len(O)
    prev = fn(O) < 0
    lo = np.full(n, np.nan)
    done = np.zeros(n, dtype=bool)
    t = 0.0
    while t < max_t and not done.all():
        t += step
        live = ~done
        f = fn(O[live] + t * Dv[live]) < 0
        hit = f != prev[live]
        idx = np.nonzero(live)[0][hit]
        lo[idx] = t - step
        done[idx] = True
    a = lo.copy()
    b = lo + step
    ok = ~np.isnan(lo)
    for _ in range(18):
        m = 0.5 * (a + b)
        fm = np.zeros(n, dtype=bool)
        fm[ok] = fn(O[ok] + m[ok, None] * Dv[ok]) < 0
        same = fm == prev
        a = np.where(ok & same, m, a)
        b = np.where(ok & ~same, m, b)
    out = O + (0.5 * (a + b))[:, None] * Dv
    out[~ok] = np.nan
    return out

def _place_eyes():
    """Seat the eyes in the face: trace the surface without sockets where the design asks for an
    eye, cut a socket there, and sink the eyeball so it sits just under the old surface."""
    global EYE_L, CUTS
    (c, r), = D.eyes_l()
    hit = trace_many(np.array([[c[0], -24.0, c[2]]]), np.array([[0.0, 1.0, 0.0]]), 20.0)[0]
    if np.isnan(hit[0]):
        raise RuntimeError("eye trace missed the face")
    centre = hit + np.array([0.0, r - 0.06, 0.0])
    EYE_L = (centre, r)
    for side in (1.0, -1.0):
        cc = (float(centre[0] * side), float(centre[1] - 0.12), float(centre[2]))
        CUTS.append(("eye_" + ("l" if side > 0 else "r"), ("ell", cc, (r + 0.28, r + 0.18, r + 0.2), None), 0.3))


_place_eyes()