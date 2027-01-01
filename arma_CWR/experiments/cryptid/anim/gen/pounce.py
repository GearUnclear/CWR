"""chupa_pounce, final: 4 m leap from the gallop onto a man's back, riding him down into PIN.

Frame 0 = the final gallop's frame 0 (the chase it is cut from). Frames 0..24 (0.8 s).
The coil only drops the hindquarters (the head keeps gliding), the hind toes stay planted
through the push, the claws hook his back at 1.35 m and ride him down; frame 24 is the
PIN hub exactly (= chupa_feed frame 0, and where lunge_strike may take over). Hit lands
on the last frame.
"""
import math
import numpy as np
from scipy.optimize import least_squares
import akit as A
from akit import K
import clipkit as C
import poses as PZ
import gallop as GL

N = 24
TRAVEL = 4.0
PIN = dict(PZ.PIN)
HR = 8.0


def ang(vals, b):
    return A.get_bone(vals, b)


def build():
    gfr, ggaits, _ = GL.build()
    g0v, g0r = gfr[0]
    g0 = {b: ang(g0v, b) for b in K.BONES}
    y0 = float(g0r[1] + K.joint("sacrum")[1])
    pel0 = g0r + K.joint("sacrum")
    g0["h"], g0["y"] = float(pel0[2]), float(pel0[1])
    m0 = A.fk(g0v, g0r)
    head0 = A.head_pivot(m0)

    LEAP = C.merge(g0, {"bricho": (-80, 0, 0), "zebra": (-6, 0, 0), "hrudnik": (2, 0, 0),
                        "pstehno": (-5, 0, -8), "pholen": (-12, 0, 0), "pchodidlo": (-35, 0, 0), "pprsty": (-10, 0, 0),
                        "lstehno": (40, 0, -10), "lholen": (-80, 0, 0), "lchodidlo": (5, 0, 0),
                        "pbiceps": (168, -8, -30), "ploket": (25, 0, 0), "pruka": (-30, 0, 0),
                        "lbiceps": (150, -12, -25), "lloket": (40, 0, 0), "lruka": (-25, 0, 0)})
    pin_end = dict(PIN)
    # world travel chosen so that, with the contract header step of 4.0 m, the in-place end
    # is the PIN hub exactly (pelvis at its rest y) while frame 0 stays the gallop's frame 0
    pin_end["y"] = TRAVEL + float(K.joint("sacrum")[1])
    keys = [
        (0, C.full(g0), "lin", "from the gallop"),
        (4, C.full(C.merge(g0, {"bricho": (-60, 0, 0), "zebra": (-16, 0, 0), "hrudnik": (-10, 0, 0),
                                "pstehno": (120, 0, -15), "pholen": (-135, 0, 0), "pchodidlo": (38, 0, 0), "pprsty": (0, 0, 0),
                                "lstehno": (118, 0, -15), "lholen": (-135, 0, 0), "lchodidlo": (38, 0, 0), "lprsty": (0, 0, 0),
                                "pbiceps": (85, -30, 0), "ploket": (55, 0, -10), "pruka": (15, 0, 0), "lbiceps": (100, -30, 0), "lloket": (60, 0, -10), "lruka": (25, 0, 0),
                                "h": 0.54, "y": y0 + 0.80})), "lin", "coil: hindquarters drop"),
        (7, C.full(C.merge(LEAP, {"pbiceps": (135, -10, -25), "lbiceps": (128, -15, -20), "h": 0.86, "y": y0 + 1.25})), "lin", "launch"),
        (11, C.full(C.merge(LEAP, {"h": 1.33, "y": y0 + 2.42})), "lin", "apex"),
        (14, C.full(C.merge(LEAP, {"pbiceps": (128, -10, -35), "lbiceps": (122, -12, -30), "ploket": (60, 0, 0), "lloket": (70, 0, 0),
                                   "pruka": (25, 0, 0), "lruka": (30, 0, 0), "pstehno": (85, 0, -15), "pholen": (-105, 0, 0),
                                   "lstehno": (70, 0, -15), "lholen": (-110, 0, 0), "h": 1.22, "y": y0 + 3.10})), "lin", "hook"),
        (19, C.full(C.merge(PIN, {"h": 0.72, "y": y0 + 3.72, "krk": (18, 0, 0), "hlava": (-12, HR, 0)})), "out", "ride down"),
        (24, C.full(pin_end), "lin", "PIN landing, hit"),
    ]
    clip = C.Clip("chupa_pounce_A", N, False, g0, keys)

    pm = PIN["h"] - K.joint("sacrum")[2]
    pin_root = np.array([0.0, pin_end["y"] - K.joint("sacrum")[1], pm])
    mpin = A.fk(A.vals_from(PIN), pin_root)
    pin_tip = {l: A.tip_of(mpin, l) for l in A.TIP}
    rf_plant = ggaits["RF"].plants[0][2]

    def raw(f):
        vals, h, x, y = clip.raw(f)
        root = np.array([x, y - K.joint("sacrum")[1], h - K.joint("sacrum")[2]])
        return vals, root

    v3, r3 = raw(4)
    m3 = A.fk(v3, r3)
    hip = {"RH": A.wpt(m3, "pstehno", K.joint("hip")), "LH": A.wpt(m3, "lstehno", K.joint("L:hip"))}
    push = {"RH": np.array([0.19, hip["RH"][1] - 0.20, 0.003]), "LH": np.array([-0.17, hip["LH"][1] - 0.26, 0.003])}

    def hook_target(limb, f):
        p = pin_tip[limb]
        hook = np.array([p[0] * 1.25, p[1] - 0.25, 1.33])
        if f <= 14:
            return hook
        u = min(1.0, (f - 14) / 8.0)
        u = 1 - (1 - u) ** 2
        return hook + (p - hook) * u

    bodies = []
    hl19 = None
    for f in range(N + 1):
        vals, root = raw(f)
        if f <= 5:
            tgt = np.array([0.0, head0[1] + (GL.v * 0.85) * f, head0[2]])
            zr = root[2]

            def res(x):
                vv = dict(vals)
                vv[("bricho", 0)] = x[1]
                m = A.fk(vv, np.array([0.0, x[0], zr]))
                h = A.head_pivot(m)
                return [(h[1] - tgt[1]) * 50, (h[2] - tgt[2]) * 50]
            r = least_squares(res, [root[1], vals[("bricho", 0)]], bounds=([-5, -100], [10, -40]))
            w = 1.0 if f <= 4 else 0.5
            vals[("bricho", 0)] = vals[("bricho", 0)] + (r.x[1] - vals[("bricho", 0)]) * w
            root[1] = root[1] + (r.x[0] - root[1]) * w
        if f <= 19:
            hp_ = 0.0 if f <= 8 else (-6.0 if f <= 11 else -6.0 - 14.0 * (f - 11) / 8)
            A.head_gimbal(vals, root, (hp_, HR, 0.0))
            if f == 19:
                hl19 = A.get_bone(vals, "hlava")
        else:
            u = (f - 19) / 5.0
            A.set_bone(vals, "hlava", tuple(a + (b - a) * u for a, b in zip(hl19, PIN["hlava"])))
        bodies.append((vals, root))
    specs = {l: [None] * (N + 1) for l in A.TIP}
    for f in range(N + 1):
        if f <= 2:
            specs["RF"][f] = (rf_plant, 100.0)
        for l in ("RH", "LH"):
            if 4 <= f <= 7:
                specs[l][f] = (push[l], 100.0)
            if f >= 21:
                specs[l][f] = (pin_tip[l], 100.0)
        for l in ("RF", "LF"):
            if f >= 14:
                specs[l][f] = (hook_target(l, f), 100.0)
    sol = {l: A.LimbIK(l) for l in A.TIP}
    gdof = A.DOF["F"]
    sol["RF"].prev = np.array([g0v[(A.CHAIN["RF"][i], ax)] for i, ax in gdof])
    frames = A.run_limbs(bodies, specs, sol, r_in=3, r_out=4, hump={"RH": 0.14, "LH": 0.08, "RF": 0.10, "LF": 0.10})
    frames[0] = (dict(g0v), g0r.copy())
    frames[N] = (A.vals_from(PIN), pin_root.copy())
    gaits = {"RF": A.Gait([(0, 2, rf_plant)], N, False),
             "RH": A.Gait([(4, 7, push["RH"]), (21, 24, pin_tip["RH"])], N, False),
             "LH": A.Gait([(4, 7, push["LH"]), (21, 24, pin_tip["LH"])], N, False)}
    return frames, gaits
