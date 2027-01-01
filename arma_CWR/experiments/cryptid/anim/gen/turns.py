"""chupa_crawl_turnl / chupa_crawl_turnr, final: 36 frames (1.2 s) loop, step 0, root not
rotated (the engine turns the unit). Body in a C-curve into the turn, the head already 40
degrees round and gimballed level; each limb lifts for 8 frames and replants on its own
spot: RF 0, RH 9, LF 18, LH 27. Turn right is built with the turn sign flipped, not mirrored,
so the signature asymmetries (head tilt, hiked left shoulder, dragging left hind) stay put.
"""
import quad as Q
import clipkit as C
import poses as PZ

HR = 8


def cfg(side):
    s = 1 if side == "l" else -1
    base = C.merge(PZ.PRONE, {"bricho": (-62, 0, -6 * s), "zebra": (-20, 0, 6 * s), "hrudnik": (-12, 0, 10 * s), "krk": (72, 0, 0)})
    return {
        "N": 36, "travel": 0.0,
        "base": base, "tip_pose": PZ.PRONE,
        "waves": [("hrudnik", 1, 4 * s, 0, "abs", 18), ("bricho", 2, -2 * s, 0, "sin", 18)],
        "head": {"rot": (0.0, HR, 40.0 * s), "z": PZ.hub_tips(PZ.PRONE)["head"][2], "split": 0.4},
        "limbs": {
            "RF": dict(td=0, lo=26, lift=0.15, shape="stab"),
            "RH": dict(td=9, lo=35, lift=0.05, shape="arc"),
            "LF": dict(td=18, lo=44, lift=0.14, shape="stab"),
            "LH": dict(td=27, lo=53, lift=0.02, shape="drag", reach=-0.02),
        },
        "pref_swing": {"RF": {("pbiceps", 1): -15, ("pruka", 0): 30}, "LF": {("lbiceps", 1): -15, ("lruka", 0): 30}},
    }
