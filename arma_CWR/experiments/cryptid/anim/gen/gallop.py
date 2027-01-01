"""chupa_gallop, final: bounding gallop at 28 km/h (3.89 m per 15-frame cycle).

Head pivot glides on a straight level line at constant speed with a fixed world
orientation (the gimbal). The chest follows the head; the pelvis is solved from a
height curve and a spine wave (gathered at the hind landing, snapping open at the
hind push-off), so the hips surge toward the shoulders and away again. Planted
claws and toes are fixed in world space; the export makes the clip in place.
"""
import math
import numpy as np
from scipy.optimize import least_squares
import akit as A
from akit import K
import poses as PZ

N, T = 15, 3.89
v = T / N
GAL = dict(PZ.GAL)
HEAD_Z = 0.71
HEAD_ROT = (0.0, 8.0, 0.0)
NECK_ROT = (-37.0, 0.0, 0.0)


def flex(f):
    """-1 extended (fore touchdown), +1 gathered (hind touchdown, f10); fast reopening."""
    f = f % N
    if f <= 10:
        return -math.cos(math.pi * f / 10)
    return math.cos(math.pi * (f - 10) / 5)


def hp(f):
    return 0.605 + 0.045 * math.cos(2 * math.pi * (f - 5.0) / N)


def body(f):
    vals = A.vals_from(GAL)
    s = flex(f)
    ch = -17.0 - 26.0 * s           # chest relative to lumbar: gathered -43, extended +9
    A.set_bone(vals, "zebra", (0.55 * ch, 0, 0))
    A.set_bone(vals, "hrudnik", (0.45 * ch, 1.5 * math.sin(2 * math.pi * f / N), 0))
    yaw = 5.0 * math.sin(2 * math.pi * (f - 2) / N)
    A.set_bone(vals, "bricho", (-70.0, 0.0, yaw))
    A.set_bone(vals, "zebra", (0.55 * ch, 0, -0.6 * yaw))
    A.set_bone(vals, "prameno", (6 * math.sin(2 * math.pi * f / N), -10, 0))
    A.set_bone(vals, "lrameno", (6 * math.sin(2 * math.pi * (f - 7.5) / N), -20, 0))
    zr = hp(f) - K.joint("sacrum")[2]
    target = np.array([0.0, Y0 + v * f, HEAD_Z])

    def res(x):
        vv = dict(vals)
        vv[("bricho", 0)] = x[1]
        m = A.fk(vv, np.array([0.0, x[0], zr]))
        h = A.head_pivot(m)
        return [(h[1] - target[1]) * 50, (h[2] - target[2]) * 50]

    x0 = BODY_PREV.get("x", [v * f, -70.0])
    r = least_squares(res, x0, bounds=([-5, -110], [10, -35]))
    BODY_PREV["x"] = r.x
    vals[("bricho", 0)] = float(r.x[1])
    root = np.array([0.0, float(r.x[0]), zr])
    A.head_gimbal(vals, root, HEAD_ROT, NECK_ROT)
    return vals, root


BODY_PREV = {}
_m0 = A.fk(A.vals_from(GAL), np.array([0, 0, GAL["h"] - K.joint("sacrum")[2]]))
Y0 = float(A.head_pivot(_m0)[1])

# limb timing (frames): touchdown, lift
TIMING = {"RF": (0.0, 3.0), "LF": (7.5, 10.5), "LH": (9.5, 13.5), "RH": (11.0, 14.5)}
LIFT = {"RF": 0.34, "LF": 0.29, "LH": 0.22, "RH": 0.26}
REACH = {"RF": 0.06, "LF": 0.04, "LH": -0.03, "RH": 0.08}   # plant y offset from joint at mid-stance
LAT = {"RF": 0.24, "LF": -0.23, "LH": -0.17, "RH": 0.19}
PREF_ST = {"F": {(1, 0): 55, (1, 1): -25, (1, 2): 0, (2, 0): 60, (3, 0): -10},
           "H": {(1, 0): 95, (1, 2): -12, (2, 0): -110, (3, 0): 50, (4, 0): -15}}
PREF_SW = {"F": {(1, 0): 40, (1, 1): -30, (1, 2): 0, (2, 0): 120, (3, 0): 70},
           "H": {(1, 0): 120, (1, 2): -12, (2, 0): -150, (3, 0): 75, (4, 0): -15}}


def joint_world(m, limb):
    return A.wpt(m, CH0[limb], K.joint(("L:" if limb[0] == "L" else "") + ("shoulder" if limb[1] == "F" else "hip")))


CH0 = {"RF": "pbiceps", "LF": "lbiceps", "RH": "pstehno", "LH": "lstehno"}


def build():
    BODY_PREV.clear()
    bodies = [body(f) for f in range(N)]
    BODY_PREV.clear()
    bodies = [body(f) for f in range(N)]
    mats = [A.fk(v_, r_) for v_, r_ in bodies]
    gaits = {}
    for limb, (td, lo) in TIMING.items():
        fm = (td + lo) / 2
        f0 = int(math.floor(fm)) % N
        fr = fm - math.floor(fm)
        j0 = joint_world(mats[f0], limb)
        j1 = joint_world(mats[(f0 + 1) % N], limb) + (np.array([0, T, 0]) if f0 + 1 >= N else 0)
        j = j0 + (j1 - j0) * fr
        p = (LAT[limb], float(j[1] + REACH[limb]), 0.003)
        shape = "reach" if limb[1] == "F" else "snatch"
        gaits[limb] = A.Gait([(td, lo, p)], N, True, travel=T, lift=LIFT[limb], shape=shape,
                             over=0.10 if limb[1] == "F" else 0.0)
    solvers = {l: A.LimbIK(l) for l in TIMING}
    out = []
    errs = {}
    for rep in range(2):
        out = []
        for f in range(N):
            vals, root = dict(bodies[f][0]), bodies[f][1]
            m = A.fk(vals, root)
            for limb, g in gaits.items():
                tgt, planted, u = g.target(f)
                kind = limb[1]
                if planted:
                    w = 1.0
                else:
                    w = math.sin(math.pi * u) if u is not None else 0.0
                pref = {}
                for (i, ax), a in PREF_ST[kind].items():
                    b = A.CHAIN[limb][i]
                    a2 = PREF_SW[kind][(i, ax)]
                    pref[(b, ax)] = a + (a2 - a) * w
                e = solvers[limb].solve(vals, root, tgt, mats=m, pref=pref, w_tip=100 if planted else 60)
                errs[(limb, f)] = e if planted else 0.0
            out.append((vals, root))
    return out, gaits, errs
