"""Forward kinematics of the chupacabra on its own skeleton (art/chupa_rig.py).

Space (design space, as in art/): X = creature's right, Y = forward, Z = up,
feet on Z = 0 at rest.

Angle convention used by every pose:
  bone: (pitch, roll, yaw) in degrees, about the creature's rest axes X, Y, Z,
  applied X first, then Y, then Z (matrix Rz @ Ry @ Rx), pivot at the bone's
  joint, relative to the parent (plain FK, parent first).
  Left bones are written ANATOMICALLY: the same number means the same motion
  as on the right. To get raw world-axis angles for a left bone, negate roll
  and yaw (the X mirror).
"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.normpath(os.path.join(HERE, "..", "..", "art"))
ADDON = os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d"))
for _p in (ART, ADDON):
    if _p not in sys.path:
        sys.path.insert(0, _p)
import chupa_rig as RIG  # noqa: E402
import mlod_writer  # noqa: E402

P3D = os.path.join(ART, "chupacabra.p3d")
HIER = {b: (RIG.PARENT[b], RIG.PIVOT[b]) for b in RIG.BONES}   # bone: (parent, pivot joint)
MIRROR = RIG.LEFT
BONES = RIG.BONES
SIDE = {b: ("R" if b in MIRROR else "L" if b in MIRROR.values() else "C") for b in BONES}


def joint(name):
    return np.array(RIG.joint(name), float)


def rot(axis, deg):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    if axis == 0:
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if axis == 1:
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])


def local_rot(bone, ang):
    p, r, y = (list(ang) + [0, 0, 0])[:3]
    if SIDE[bone] == "L":
        r, y = -r, -y
    return rot(2, y) @ rot(1, r) @ rot(0, p)


def fk(pose):
    """pose: {'root': (x, y, h) or None, bone: (p, r, y)}. Returns bone -> 4x4 world matrix
    (rest -> posed), before grounding. root = translation of the pelvis joint from rest."""
    mats = {}
    root = pose.get("root_t", (0.0, 0.0, 0.0))

    def get(b):
        if b in mats:
            return mats[b]
        par, pj = HIER[b]
        piv = joint(pj)
        R = local_rot(b, pose.get(b, (0, 0, 0)))
        L = np.eye(4); L[:3, :3] = R; L[:3, 3] = piv - R @ piv
        if par is None:
            T = np.eye(4); T[:3, 3] = root
            m = T @ L
        else:
            m = get(par) @ L
        mats[b] = m
        return m

    for b in BONES:
        get(b)
    return mats


_MESH = None


def mesh():
    """(vertices, main bone per vertex, faces, weights [vertex, bone]) of the nearest LOD of the P3D."""
    global _MESH
    if _MESH is None:
        with open(P3D, "rb") as fh:
            lod = mlod_writer.read_mlod(fh.read())[1][0]
        V = np.array(lod.points, float)
        V = np.stack([-V[:, 0], -V[:, 2], V[:, 1]], axis=1)         # file space to design space
        W = np.zeros((len(V), len(BONES)))
        for sel in lod.selections:
            if sel.name.lower() in BONES:
                for i, w in sel.points.items():
                    W[i, BONES.index(sel.name.lower())] = w
        W /= W.sum(axis=1, keepdims=True)
        G = [BONES[k] for k in W.argmax(axis=1)]
        F = [[c[0] for c in f.corners] for f in lod.faces]
        _MESH = (V, G, F, W)
    return _MESH


def skin(mats):
    """Posed vertices, blended the way the engine blends them."""
    V, _, _, W = mesh()
    M = np.array([mats[b] for b in BONES])
    B = np.einsum("vb,bij->vij", W, M)
    return np.einsum("vij,vj->vi", B[:, :3, :3], V) + B[:, :3, 3]


def landmarks():
    """Rest-space end points derived from the mesh (snout, claw and toe tips)."""
    V, G, _, _ = mesh()
    G = np.array(G)
    def pick(group, key):
        idx = np.where(G == group)[0]
        return V[idx[np.argmax(key(V[idx]))]]
    lm = {}
    lm["snout"] = pick("hlava", lambda v: v[:, 1] + 0.3 * v[:, 2])
    lm["claw_R"] = pick("pruka", lambda v: -v[:, 2])
    lm["claw_L"] = pick("lruka", lambda v: -v[:, 2])
    mid = joint("toe")[0] + 0.004               # the middle one of three toes
    lm["toe_R"] = pick("pprsty", lambda v: v[:, 1] - np.abs(v[:, 0] - mid))
    lm["toe_L"] = pick("lprsty", lambda v: v[:, 1] - np.abs(v[:, 0] + mid))
    return lm


def posed(pose, ground=True):
    """Returns dict with mats, posed verts, the ground shift and the pelvis height."""
    mats = fk(pose)
    PV = skin(mats)
    dz = 0.0
    if pose.get("h") is not None:
        pel = mats["bricho"][:3, :3] @ joint("sacrum") + mats["bricho"][:3, 3]
        dz = pose["h"] - pel[2]
    elif ground:
        dz = -PV[:, 2].min()
    PV[:, 2] += dz
    for m in mats.values():
        m[2, 3] += dz
    pel = mats["bricho"][:3, :3] @ joint("sacrum") + mats["bricho"][:3, 3]
    return {"mats": mats, "verts": PV, "dz": dz, "pelvis": pel}


def xf(mats, bone, p):
    m = mats[bone]
    return m[:3, :3] @ p + m[:3, 3]


def world_euler(m3):
    """Decompose a world rotation into (pitch X, roll Y, yaw Z) for R = Rz Ry Rx."""
    sy = -m3[2, 0]
    roll = math.degrees(math.asin(max(-1, min(1, sy))))
    pitch = math.degrees(math.atan2(m3[2, 1], m3[2, 2]))
    yaw = math.degrees(math.atan2(m3[1, 0], m3[0, 0]))
    return pitch, roll, yaw
