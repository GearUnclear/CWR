"""Checks a finished Garagon P3D for skin welded between an arm and a leg (or the trunk).

  python check_weld.py <model.p3d> <anim dir> [--clips ded_roar,ded_swat,ded_beamrise,...] [--steps 40]
                       [--ratio 2.0] [--min 1.5] [--out report.txt]

Per visual LOD:
  * mixed: vertices whose weights mix an arm bone (biceps, loket, ruka) with a leg bone (stehno, holen,
    chodidlo, prsty);
  * bridges: triangles whose corners have arm-dominant AND leg-dominant vertices;
  * stretched: posing every clip the way the engine does (p3d_pose), triangles whose longest edge grows
    to more than --ratio times its rest length and more than --min metres (a strand of skin pulled
    between two limbs); counted per clip at the worst phase, per side.
Exit 1 if any LOD has mixed vertices, bridges, or a stretched triangle with arm and leg corners.
"""
import argparse
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "integration", "addon", "models")))
import p3d_pose as pp  # noqa: E402

ARM = ("lbiceps", "pbiceps", "lloket", "ploket", "lruka", "pruka")
LEG = ("lstehno", "pstehno", "lholen", "pholen", "lchodidlo", "pchodidlo", "lprsty", "pprsty")


def weights(lod, bones):
    n = len(lod.points)
    w = np.zeros(n)
    for b in bones:
        s = lod.sel.get(b)
        if not s:
            continue
        for vi, val in s.items():
            w[vi] += val
    return w


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("p3d")
    ap.add_argument("anim")
    ap.add_argument("--clips", default="ded_roar,ded_swat,ded_beamrise,ded_beamhold,ded_stomp,ded_walk,ded_flinch,ded_die")
    ap.add_argument("--steps", type=int, default=40)
    ap.add_argument("--ratio", type=float, default=2.0)
    ap.add_argument("--min", type=float, default=1.5)
    ap.add_argument("--out", default="")
    a = ap.parse_args()
    model = pp.load(a.p3d)
    rep = ["weld check: %s with %s" % (a.p3d, a.anim)]
    bad = False
    for li, lod in enumerate(model.visual):
        wa = weights(lod, ARM)
        wl = weights(lod, LEG)
        tot = np.zeros(len(lod.points))
        for vals in lod.sel.values():
            pass
        mixed = (wa > 1e-6) & (wl > 1e-6)
        arm_dom = wa > 0.5
        leg_dom = wl > 0.5
        t = lod.tris
        bridge = (arm_dom[t].any(axis=1)) & (leg_dom[t].any(axis=1))
        side = np.where(lod.points[t].mean(axis=1)[:, 0] < 0, "right", "left")
        rep.append("LOD %d (res %g): %d points, %d tris; mixed arm/leg vertices %d; bridge tris %d (left %d, right %d)" % (
            li, lod.resolution, len(lod.points), len(t), int(mixed.sum()), int(bridge.sum()),
            int((bridge & (side == "left")).sum()), int((bridge & (side == "right")).sum())))
        if mixed.any() or bridge.any():
            bad = True
            for vi in np.nonzero(mixed)[0][:8]:
                p = lod.points[vi]
                rep.append("    mixed v%d at file (%.2f, %.2f, %.2f): arm %.2f leg %.2f" % (vi, p[0], p[1], p[2], wa[vi], wl[vi]))
        rest = lod.points
        e_rest = np.stack([np.linalg.norm(rest[t[:, (k + 1) % 3]] - rest[t[:, k]], axis=1) for k in range(3)], axis=1)
        armish = (wa > 0.05)[t].any(axis=1)
        legish = (wl > 0.05)[t].any(axis=1)
        for stem in [c for c in a.clips.split(",") if c]:
            path = os.path.join(a.anim, stem + ".rtm")
            if not os.path.exists(path):
                continue
            pose = pp.Pose(lod, pp.read_clip(path))
            worst = np.zeros(len(t), dtype=bool)
            worst_n, worst_ph, worst_len = 0, 0.0, 0.0
            for i in range(a.steps):
                ph = i / (a.steps - 1)
                pts = pose.at(ph)
                e = np.stack([np.linalg.norm(pts[t[:, (k + 1) % 3]] - pts[t[:, k]], axis=1) for k in range(3)], axis=1)
                st = ((e > a.ratio * np.maximum(e_rest, 1e-3)) & (e > a.min)).any(axis=1)
                st_al = st & armish & legish
                worst |= st_al
                if st_al.sum() > worst_n:
                    worst_n, worst_ph, worst_len = int(st_al.sum()), ph, float(e[st_al].max())
            rep.append("    %-14s stretched arm-leg tris: worst %d at phase %.2f (longest edge %.1f m); over the clip %d (left %d, right %d)" % (
                stem, worst_n, worst_ph, worst_len, int(worst.sum()), int((worst & (side == "left")).sum()),
                int((worst & (side == "right")).sum())))
            if worst.any():
                bad = True
    rep.append("")
    rep.append("FAILED: arm and leg skins are joined" if bad else "weld check passed: arm and leg skins are apart in every visual LOD")
    text = "\n".join(rep)
    print(text)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as fh:
            fh.write(text + "\n")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
