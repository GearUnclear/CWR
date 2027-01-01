"""Signed distance toolkit (copied from the Garagon art lane, unchanged; used for the hen) (numpy only, no Blender).

Everything is made from nothing: analytic primitives joined with smooth unions, value noise for
lumps, and a surface-nets mesher that turns the field into a closed quad mesh.

Space: Blender build space, metres. x = his left, y = back (he faces -y), z = up.
Inside is negative.
"""
import math

import numpy as np


# ---------------------------------------------------------------------------------------------
# small helpers
# ---------------------------------------------------------------------------------------------
def euler_matrix(deg):
    """Rotation matrix from XYZ Euler degrees (applied X, then Y, then Z), like Blender."""
    rx, ry, rz = (math.radians(a) for a in deg)
    cx, sx, cy, sy, cz, sz = math.cos(rx), math.sin(rx), math.cos(ry), math.sin(ry), math.cos(rz), math.sin(rz)
    mx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    my = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    mz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return mz @ my @ mx


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def smin(a, b, k):
    if k <= 0:
        return np.minimum(a, b)
    h = np.clip(k - np.abs(a - b), 0.0, None) / k
    return np.minimum(a, b) - h * h * k * 0.25


def smax(a, b, k):
    return -smin(-a, -b, k)


# ---------------------------------------------------------------------------------------------
# primitives: each takes points (N, 3) and returns distances (N,)
# ---------------------------------------------------------------------------------------------
def sd_ellipsoid(p, c, r, rot=None):
    q = p - np.asarray(c, dtype=np.float64)
    if rot is not None:
        q = q @ euler_matrix(rot)          # world -> local is R^T q, as rows: q @ R
    r = np.asarray(r, dtype=np.float64)
    k0 = np.linalg.norm(q / r, axis=1)
    k1 = np.linalg.norm(q / (r * r), axis=1)
    k1 = np.maximum(k1, 1e-9)
    return k0 * (k0 - 1.0) / k1


def sd_round_cone(p, a, b, r1, r2):
    """Capsule whose radius runs from r1 at a to r2 at b (Inigo Quilez's exact round cone)."""
    a = np.asarray(a, dtype=np.float64)
    b = np.asarray(b, dtype=np.float64)
    ba = b - a
    l2 = float(ba @ ba)
    rr = r1 - r2
    a2 = l2 - rr * rr
    il2 = 1.0 / l2
    pa = p - a
    y = pa @ ba
    z = y - l2
    xv = pa * l2 - np.outer(y, ba)
    x2 = np.einsum("ij,ij->i", xv, xv)
    y2 = y * y * l2
    z2 = z * z * l2
    k = math.copysign(1.0, rr) * rr * rr * x2 if rr != 0 else np.zeros_like(x2)
    d_b = np.sqrt(x2 + z2) * il2 - r2
    d_a = np.sqrt(x2 + y2) * il2 - r1
    d_m = (np.sqrt(np.maximum(x2 * a2 * il2, 0.0)) + y * rr) * il2 - r1
    out = np.where(np.sign(z) * a2 * z2 > k, d_b, np.where(np.sign(y) * a2 * y2 < k, d_a, d_m))
    return out


def sd_box(p, c, half, rot=None, round_=0.0):
    q = p - np.asarray(c, dtype=np.float64)
    if rot is not None:
        q = q @ euler_matrix(rot)
    d = np.abs(q) - (np.asarray(half, dtype=np.float64) - round_)
    out = np.linalg.norm(np.maximum(d, 0.0), axis=1) + np.minimum(d.max(axis=1), 0.0)
    return out - round_


def sd_plane_z(p, z0):
    """Half space under z0 is outside: distance is z0 - z (inside above)."""
    return z0 - p[:, 2]


# ---------------------------------------------------------------------------------------------
# value noise (3D), deterministic
# ---------------------------------------------------------------------------------------------
class Noise:
    def __init__(self, seed=7):
        rng = np.random.default_rng(seed)
        self.perm = np.concatenate([rng.permutation(256)] * 2).astype(np.int64)
        self.vals = rng.uniform(-1.0, 1.0, 256)

    def _hash(self, ix, iy, iz):
        p = self.perm
        return self.vals[p[(p[(p[ix & 255] + iy) & 255] + iz) & 255]]

    def value(self, pts):
        pi = np.floor(pts).astype(np.int64)
        f = pts - pi
        u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0)
        ix, iy, iz = pi[:, 0], pi[:, 1], pi[:, 2]
        out = 0.0
        for dx in (0, 1):
            wx = u[:, 0] if dx else 1.0 - u[:, 0]
            for dy in (0, 1):
                wy = u[:, 1] if dy else 1.0 - u[:, 1]
                for dz in (0, 1):
                    wz = u[:, 2] if dz else 1.0 - u[:, 2]
                    out = out + wx * wy * wz * self._hash(ix + dx, iy + dy, iz + dz)
        return out

    def fbm(self, pts, scale, octaves=3, gain=0.5, lac=2.03):
        amp, tot, out = 1.0, 0.0, 0.0
        s = scale
        for o in range(octaves):
            out = out + amp * self.value(pts / s + 17.31 * o)
            tot += amp
            amp *= gain
            s /= lac
        return out / tot


def cellular(pts, size, seed=3, jitter=0.85, with_delta=False):
    """3D Worley noise. Returns (F1, F2, cell id hash in 0..1) for cells of `size` metres, and with
    `with_delta` also the offset from the nearest feature point to each point, in metres."""
    q = pts / size
    base = np.floor(q).astype(np.int64)
    f1 = np.full(len(q), 9.0)
    f2 = np.full(len(q), 9.0)
    cid = np.zeros(len(q))
    delta = np.zeros_like(q) if with_delta else None
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = base + np.array([dx, dy, dz])
                h = (c[:, 0] * 73856093) ^ (c[:, 1] * 19349663) ^ (c[:, 2] * 83492791) ^ (seed * 2654435761)
                h = (h * 2246822519) & 0xFFFFFFFF
                r1 = ((h >> 3) & 1023) / 1023.0
                r2 = ((h >> 13) & 1023) / 1023.0
                r3 = ((h >> 23) & 511) / 511.0
                fp = c + 0.5 + jitter * (np.stack([r1, r2, r3], axis=1) - 0.5)
                d = np.linalg.norm(q - fp, axis=1)
                closer = d < f1
                f2 = np.where(closer, f1, np.minimum(f2, d))
                cid = np.where(closer, ((h >> 7) & 4095) / 4095.0, cid)
                if with_delta:
                    delta = np.where(closer[:, None], q - fp, delta)
                f1 = np.where(closer, d, f1)
    if with_delta:
        return f1, f2, cid, delta * size
    return f1, f2, cid


# ---------------------------------------------------------------------------------------------
# surface nets
# ---------------------------------------------------------------------------------------------
_CORNERS = [(0, 0, 0), (1, 0, 0), (0, 1, 0), (1, 1, 0), (0, 0, 1), (1, 0, 1), (0, 1, 1), (1, 1, 1)]
_EDGES = [(0, 1), (2, 3), (4, 5), (6, 7), (0, 2), (1, 3), (4, 6), (5, 7), (0, 4), (1, 5), (2, 6), (3, 7)]


def surface_nets(F, origin, step):
    """Closed quad mesh of the zero set of F (negative inside). Returns (verts (n,3), quads (m,4)),
    quads wound counter-clockwise seen from outside."""
    nx, ny, nz = F.shape
    inside = F < 0.0
    sl = lambda d, n: slice(d, n - 1 + d)  # noqa: E731
    code = np.zeros((nx - 1, ny - 1, nz - 1), dtype=np.uint8)
    for bit, (dx, dy, dz) in enumerate(_CORNERS):
        code |= inside[sl(dx, nx), sl(dy, ny), sl(dz, nz)].astype(np.uint8) << bit
    active = (code != 0) & (code != 255)
    act_idx = np.nonzero(active)
    n = len(act_idx[0])
    vid = -np.ones(active.shape, dtype=np.int64)
    vid[active] = np.arange(n)
    acc = np.zeros((n, 3))
    cnt = np.zeros(n)
    corner_vals = [F[sl(dx, nx), sl(dy, ny), sl(dz, nz)][active] for (dx, dy, dz) in _CORNERS]
    for a, b in _EDGES:
        fa, fb = corner_vals[a], corner_vals[b]
        cross = (fa < 0) != (fb < 0)
        t = np.where(cross, fa / np.where(cross, fa - fb, 1.0), 0.0)
        pa = np.array(_CORNERS[a], dtype=np.float64)
        pb = np.array(_CORNERS[b], dtype=np.float64)
        pos = pa[None, :] + t[:, None] * (pb - pa)[None, :]
        acc += pos * cross[:, None]
        cnt += cross
    verts = (np.stack(act_idx, axis=1) + acc / np.maximum(cnt, 1)[:, None]) * step + np.asarray(origin)
    quads = []
    # x edges: (i,j,k)-(i+1,j,k), cells around: (i, j-1..j, k-1..k)
    e = inside[:-1, 1:-1, 1:-1] != inside[1:, 1:-1, 1:-1]
    i, j, k = np.nonzero(e)
    j, k = j + 1, k + 1
    q = np.stack([vid[i, j - 1, k - 1], vid[i, j, k - 1], vid[i, j, k], vid[i, j - 1, k]], axis=1)
    flip = ~inside[i, j, k]
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    # y edges: cells (i-1..i, j, k-1..k); plane (z, x)
    e = inside[1:-1, :-1, 1:-1] != inside[1:-1, 1:, 1:-1]
    i, j, k = np.nonzero(e)
    i, k = i + 1, k + 1
    q = np.stack([vid[i - 1, j, k - 1], vid[i - 1, j, k], vid[i, j, k], vid[i, j, k - 1]], axis=1)
    flip = ~inside[i, j, k]
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    # z edges: cells (i-1..i, j-1..j, k); plane (x, y)
    e = inside[1:-1, 1:-1, :-1] != inside[1:-1, 1:-1, 1:]
    i, j, k = np.nonzero(e)
    i, j = i + 1, j + 1
    q = np.stack([vid[i - 1, j - 1, k], vid[i, j - 1, k], vid[i, j, k], vid[i - 1, j, k]], axis=1)
    flip = ~inside[i, j, k]
    q[flip] = q[flip][:, ::-1]
    quads.append(q)
    quads = np.concatenate(quads)
    quads = quads[(quads >= 0).all(axis=1)]
    return verts, quads


def signed_volume(verts, quads):
    v = verts
    tot = 0.0
    for a, b, c in ((0, 1, 2), (0, 2, 3)):
        pa, pb, pc = v[quads[:, a]], v[quads[:, b]], v[quads[:, c]]
        tot += float(np.einsum("ij,ij->i", pa, np.cross(pb, pc)).sum()) / 6.0
    return tot


def gradient(fn, pts, h=0.05):
    """Numerical gradient of a field function fn(points) -> values."""
    g = np.zeros_like(pts)
    for ax in range(3):
        d = np.zeros(3)
        d[ax] = h
        g[:, ax] = (fn(pts + d) - fn(pts - d)) / (2 * h)
    n = np.linalg.norm(g, axis=1)
    return g / np.maximum(n, 1e-9)[:, None]
