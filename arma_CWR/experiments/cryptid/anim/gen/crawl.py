"""chupa_crawl, final: 36 frames (1.2 s) loop, 0.8 m per cycle.

Belly low, spider elbows above the back, neck vertical and the head gliding level on a line
(waist holds its height, gimbal holds its angle). Forelimbs step high and stab down claw
first (short stance, long hanging swing); hind feet in a lateral sequence, the left one
dragging and planting short. RF plants at 0, LF at 18; at frame 0 the left fore hangs
lifted where the freeze holds it.
"""
import quad as Q
import poses as PZ
from akit import K

HR = 8
CFG = {
    "N": 36, "travel": 0.80,
    "base": PZ.PRONE, "tip_pose": PZ.PRONE,
    "waves": [("bricho", 2, 6, 0, "sin", None), ("hrudnik", 2, -6, 0, "sin", None),
              ("zebra", 1, 3, 4, "sin", None), ("hrudnik", 1, -2.5, 9, "sin", None)],
    "h_waves": [(0.015, 4, "sin", 18)],
    "head": {"rot": (0.0, HR, 0.0), "z": PZ.hub_tips(PZ.PRONE)["head"][2]},
    "limbs": {
        "RF": dict(td=0, lo=14, lift=0.24, shape="stab", reach=0.0),
        "LH": dict(td=12, lo=36, lift=0.025, shape="drag", reach=-0.04),
        "LF": dict(td=18, lo=32, lift=0.22, shape="stab", reach=0.0),
        "RH": dict(td=29, lo=53, lift=0.07, shape="arc", reach=0.0),
    },
    # in swing: hike the shoulder and fold the elbow higher (spider)
    "pref_swing": {"RF": {("pbiceps", 1): -20, ("ploket", 0): 10, ("pruka", 0): 35},
                   "LF": {("lbiceps", 1): -20, ("lloket", 0): 10, ("lruka", 0): 35}},
}
