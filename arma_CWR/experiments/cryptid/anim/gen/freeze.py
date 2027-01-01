"""chupa_freeze, final: the statue. 180 frames (6 s) loop, step 0.

Body frozen on the all-fours neutral (PRONE with the left fore lifted 17 cm). No breath.
The head alone moves: dead still for half a second, two 2-frame ratchets toward its right
shoulder with holds, a slow creep to full tilt, a long hold, a 3-frame flip to the other
side, a hold, and a slow return that closes the loop. One flinch of the lifted claw.
"""
import numpy as np
import akit as A
from akit import K
import clipkit as C
import poses as PZ

N = 180


def crawl_f0():
    """The all-fours neutral = the crawl's frame 0 exactly (caught mid-step: RF just planted,
    LF hanging 17 cm up, hinds where the crawl has them)."""
    import quad as Q
    import crawl as CR
    frames, _ = Q.build(CR.CFG)
    vals, root = frames[0]
    pose = {b: A.get_bone(vals, b) for b in K.BONES}
    pose["h"] = float(root[2] + K.joint("sacrum")[2])
    pose["y"] = float(root[1])
    pose["x"] = float(root[0])
    return pose


BODY = crawl_f0()
H0 = BODY["hlava"]
# head angles are local to the neck; offsets from the neutral head
_h = H0
R1, R2, FULL, FLIP = [(_h[0] + a, _h[1] + b, _h[2] + c) for a, b, c in ((-3, 10, 2), (-5, 20, 4), (-6, 30, 6), (-2, -30, -8))]


def build():
    clip = C.Clip("chupa_freeze_A", N, True, BODY, [
        (0, {}, "lin", "F0 all-fours neutral"),
        (14, {}, "lin", ""),
        (16, {"hlava": R1}, "hold", "ratchet 1 (2 frames)"),
        (28, {"hlava": R1}, "lin", ""),
        (30, {"hlava": R2}, "hold", "ratchet 2 (2 frames)"),
        (42, {"hlava": R2}, "ease", ""),
        (64, {"hlava": FULL}, "hold", "F1 full tilt, crept into"),
        (110, {"hlava": FULL}, "lin", ""),
        (113, {"hlava": FLIP}, "hold", "F2 flip to the other side (3 frames)"),
        (145, {"hlava": FLIP}, "ease", ""),
        (180, {}, "lin", "back to F0 (loop)"),
    ], events=[(92, "lruka", 0, -5.7, 0, 1, 3)])
    frames = [(v, r) for v, r, e in C.expand(clip)]
    return frames
