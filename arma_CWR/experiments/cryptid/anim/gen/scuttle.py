"""chupa_flee_scuttle, final: 18 frames (0.6 s) loop, 2.1 m per cycle (3.5 m/s).

Low lizard trot with an S-wave through the spine, leaving fast while the head stays turned
140 degrees back over its right shoulder, locked on the pursuer (gimbal: world yaw -140).
RF plants at 0, LF at 9; each hind lands a frame after its diagonal fore (the hitch); the
left hind drags.
"""
import quad as Q
import clipkit as C
import poses as PZ

HR = 8
FL = C.merge(PZ.PRONE, {"bricho": (-66, 0, 0), "krk": (68, 0, 0), "pbiceps": (10, -60, 0), "ploket": (80, 0, -10),
                        "lbiceps": (10, -60, 0), "lloket": (80, 0, -10), "h": 0.46})
CFG = {
    "N": 18, "travel": 2.10, "center": True,
    "base": FL, "tip_pose": FL,
    "waves": [("bricho", 2, 14, 0, "sin", None), ("zebra", 2, -7, 0, "sin", None), ("hrudnik", 2, 13, 9, "sin", None),
              ("zebra", 1, 3, 4.5, "sin", None)],
    "h_waves": [(0.015, 0, "sin", 9)],
    "head": {"rot": (5.0, HR, -140.0), "z": None, "split": 0.5},
    "limbs": {
        "RF": dict(td=0, lo=7, lift=0.15, shape="stab", reach=0.08, lat=0.05),
        "LH": dict(td=1, lo=9, lift=0.035, shape="drag", reach=0.02),
        "LF": dict(td=9, lo=16, lift=0.14, shape="stab", reach=0.08, lat=-0.05),
        "RH": dict(td=10, lo=18, lift=0.09, shape="arc", reach=0.07),
    },
}
