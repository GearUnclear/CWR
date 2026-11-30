"""Checks Garagon's clips on the real mesh: what goes under the ground, and how the dead body lies.

  python check_mesh.py <model.p3d> <anim dir> [--lod 0] [--steps 60] [--out <report.txt>]

Poses the visual LOD with every clip the way the engine does (p3d_pose.py, the straight blend of the two
keys round a phase and the weighted bone sum) at --steps phases, and reports per clip the lowest vertex
of each part (trunk, head, arms, legs, feet, tail), so a sole or a tail tip going under the ground shows
in metres. The soles may touch (0) but not sink; the tail may drag but not dig in.

For the dead pose (ded_dead.rtm) it reports how far each part is off the ground and how much of the trunk
is within 1 m of it: the body should rest ON the ground (the lowest part near 0, nothing far below, the
trunk touching), not hang over it or sink into it.
Exit 1 if a sole goes more than 0.3 m under, any other part more than 1.0 m under, or the dead trunk
is more than 0.15 of his height above his lowest point. Plain Python with numpy; nothing is written but the report.
"""
import argparse
import glob
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "integration", "addon", "models")))
import p3d_pose as pp  # noqa: E402

PARTS = {
    "trunk": ("bricho", "zebra", "hrudnik", "lzadek", "pzadek", "lrameno", "prameno", "ded_rib_l", "ded_rib_r"),
    "head": ("krk", "hlava", "ded_jaw", "ded_hang1", "ded_hang2"),
    "arms": ("lbiceps", "pbiceps", "lloket", "ploket", "lruka", "pruka", "zbran"),
    "legs": ("lstehno", "pstehno", "lholen", "pholen"),
    "feet": ("lchodidlo", "pchodidlo", "lprsty", "pprsty"),
    "tail": ("ded_tail1", "ded_tail2", "ded_tail3"),
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("p3d")
    ap.add_argument("anim")
    ap.add_argument("--lod", type=int, default=0)
    ap.add_argument("--steps", type=int, default=60)
    ap.add_argument("--out", default="")
    a = ap.parse_args()
    model = pp.load(a.p3d)
    lod = model.visual[a.lod]
    rep = ["mesh check: %s LOD %d (%d points) with %s" % (a.p3d, a.lod, len(lod.points), a.anim)]
    fail = []
    for path in sorted(glob.glob(os.path.join(a.anim, "*.rtm"))):
        stem = os.path.splitext(os.path.basename(path))[0]
        clip = pp.read_clip(path)
        pose = pp.Pose(lod, clip)
        main = np.array(pose.main_bone())
        part = np.array(["other"] * len(main), dtype=object)
        for name, bones in PARTS.items():
            part[np.isin(main, bones)] = name
        steps = 1 if stem == "ded_dead" else a.steps
        low = {k: 9e9 for k in PARTS}
        at = {k: 0.0 for k in PARTS}
        for i in range(steps):
            ph = 0.0 if steps == 1 else i / (steps - 1)
            pts = pose.at(ph)
            for k in PARTS:
                m = part == k
                if m.any():
                    v = float(pts[m, 1].min())
                    if v < low[k]:
                        low[k], at[k] = v, ph
        rep.append("%-16s " % stem + "  ".join("%s %s" % (k, ("%.2f@%.2f" % (low[k], at[k])) if low[k] < 1e8 else "-") for k in PARTS))
        if low["feet"] < -0.3:
            fail.append("%s: a sole %.2f m under the ground" % (stem, -low["feet"]))
        for k in ("trunk", "head", "arms", "legs", "tail"):
            if low[k] < -1.0:
                fail.append("%s: the %s %.2f m under the ground" % (stem, k, -low[k]))
        if stem == "ded_dead":
            pts = pose.at(0.0)
            m = part == "trunk"
            ty = pts[m, 1]
            rep.append("    dead: lowest point %.2f m; trunk lowest %.2f m, %.0f%% of the trunk within 1 m of the ground; "
                       "highest point %.2f m" % (float(pts[:, 1].min()), float(ty.min()), 100.0 * float((ty < 1.0).mean()),
                                                float(pts[:, 1].max())))
            # the trunk core sits inside broad shoulders, hips and arms: it may be up to 0.15 of his height off the ground
            hgt = float(lod.points[:, 1].max())
            if float(ty.min()) - float(pts[:, 1].min()) > 0.15 * hgt:
                fail.append("ded_dead: the trunk hangs %.2f m over the ground" % float(ty.min()))
    rep.append("")
    rep.append("FAILED: " + "; ".join(fail) if fail else "mesh checks passed")
    text = "\n".join(rep)
    print(text)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as fh:
            fh.write(text + "\n")
    sys.exit(1 if fail else 0)


if __name__ == "__main__":
    main()
