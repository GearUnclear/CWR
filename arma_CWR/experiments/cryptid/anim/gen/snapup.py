"""chupa_snap_up, final: all-fours neutral to the hunched stand in 13 frames (0.45 s), step 0.

Starts on the freeze's frame 0 (the all-fours neutral), ends exactly on CROUCH (the idle's
frame 0, CROUCH). Hoisted by the neck: the neck jerks up first with the head held
level, the body unfolds too tall with the arms dead, the arms fling wide at the top, then it
folds into the hunch. The hind feet skip forward under it (no arms used).
"""
import numpy as np
import akit as A
from akit import K
import clipkit as C
import poses as PZ

N = 13
HR = 8
import freeze as FZ
START = FZ.BODY
CROUCH = PZ.CROUCH


def build():
    T_PR = PZ.hub_tips(START)
    T_CR = PZ.hub_tips(CROUCH)
    hoist = C.merge(CROUCH, {"bricho": (-8, 0, 0), "zebra": (-4, 0, 0), "hrudnik": (-2, 0, 0), "krk": (12, 0, 0), "hlava": (5, HR, 0),
                             "pstehno": (25, -4, 0), "pholen": (-30, 0, 0), "pchodidlo": (5, 0, 0),
                             "lstehno": (5, -6, 0), "lholen": (-55, 0, 0), "lchodidlo": (15, 0, 0),
                             "pbiceps": (8, -12, 0), "ploket": (12, 0, 0), "pruka": (10, 0, 0),
                             "lbiceps": (4, -14, 0), "lloket": (18, 0, 0), "lruka": (12, 0, 0), "h": 1.02})
    over = C.merge(CROUCH, {"bricho": (4, 0, 0), "zebra": (4, 0, 0), "hrudnik": (2, 0, 0), "krk": (5, 0, 0), "hlava": (-12, HR + 4, 0),
                            "pstehno": (10, -4, 0), "pholen": (-15, 0, 0), "pchodidlo": (-10, 0, 0),
                            "pbiceps": (12, -84, 0), "ploket": (30, 0, 0), "pruka": (-12, 0, 0),
                            "lbiceps": (-4, -76, 0), "lloket": (44, 0, 0), "lruka": (-8, 0, 0), "h": 1.00})
    mid = C.merge(START, {"krk": (95, 0, 0), "hlava": (5, HR, 0), "lbiceps": (-40, -80, 0), "lloket": (110, 0, -20), "lruka": (30, 0, 0)})
    half = C.merge(START, {"bricho": (-40, 0, 0), "zebra": (-14, 0, 0), "hrudnik": (-8, 0, 0), "krk": (60, 0, 0), "hlava": (5, HR, 0),
                           "pbiceps": (-5, -45, 0), "ploket": (60, 0, -10), "pruka": (5, 0, 0),
                           "lbiceps": (-8, -45, 0), "lloket": (62, 0, -10), "lruka": (10, 0, 0),
                           "pstehno": (70, -2, -12), "pholen": (-95, 0, 0), "lstehno": (50, -2, -10), "lholen": (-75, 0, 0), "lchodidlo": (30, 0, 0), "h": 0.68})
    clip = C.Clip("chupa_snap_up_A", N, False, START, [
        (0, {}, "lin", "S0 all-fours neutral (= freeze frame 0)"),
        (2, C.full(mid), "lin", "S1 neck jerks up first, eye rises"),
        (4, C.full(half), "lin", "hoisting, arms dropping dead"),
        (6, C.full(hoist), "lin", "S2 hoisted tall, arms limp"),
        (9, C.full(over), "lin", "S3 overshoot: up on its toes, arms flung wide"),
        (13, C.full(CROUCH), "lin", "S4 folds into the hunched stand (= idle frame 0)"),
    ])
    raw = []
    for f in range(N + 1):
        vals, h, x, y = clip.raw(f)
        raw.append((vals, np.array([x, y, h - K.joint("sacrum")[2]])))
    pr = {l: np.array(T_PR[l]) * [1, 1, 0] + [0, 0, 0.002] for l in ("RH", "LH")}
    cr = {l: np.array(T_CR[l]) * [1, 1, 0] + [0, 0, 0.002] for l in ("RH", "LH")}
    specs = {l: [None] * (N + 1) for l in ("RH", "LH")}
    for f in range(N + 1):
        if f <= 3:
            specs["RH"][f] = (pr["RH"], 100.0)
        if f <= 1:
            specs["LH"][f] = (pr["LH"], 100.0)
        if f >= 10:
            specs["RH"][f] = (cr["RH"], 100.0)
        if f >= 10:
            specs["LH"][f] = (cr["LH"], 100.0)
    sol = {l: A.LimbIK(l) for l in ("RH", "LH")}
    def post(f, vals, root):
        if f == 10:  # settle toward the crouch feet, not the toe-stand
            for l in sol.values():
                l.w_cont, l.w_pref = 0.005, 0.01
    frames = A.run_limbs(raw, specs, sol, r_in=2, r_out=4, hump={"RH": 0.10, "LH": 0.05}, post=post)
    frames[0] = (A.vals_from(START), np.array([0, 0, START["h"] - K.joint("sacrum")[2]]))
    frames[N] = (A.vals_from(CROUCH), np.array([0, 0, CROUCH["h"] - K.joint("sacrum")[2]]))
    gaits = {"RH": A.Gait([(0, 3, pr["RH"]), (10, 13, cr["RH"])], N, False),
             "LH": A.Gait([(0, 1, pr["LH"]), (10, 13, cr["LH"])], N, False)}
    return frames, gaits
