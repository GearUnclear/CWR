"""Uslu dur! soldier animations made from scratch: the guard's smoke and the leader's move-up signal.

    python gen_udanim.py [--joints <json>] [--out <dir>] [--preview <png dir>]

Every key below is hand-set joint angles on the rig in ud_rig.py, which starts from the model's rest
pose. No stock animation is read. Two things were done against a reference and are not copies:
- STAND is my own pose, set by hand so it sits close to where the game's rifle-slung stand puts the
  feet, hips and hands (I looked at the joint positions of the stock stand to pick the numbers, all
  rounded). It has to be close or the feet slide when the game blends from its stand into a clip.
- the joint centres of the soldier model come from a local file (see ud_rig.load_joints).

Clips (30 keys a second, the engine plays them at any frame rate):
  ud_smoke_in     1.1 s  stand -> the smoking hold (left hand comes up with the cigarette, weight settles)
  ud_smoke_loop  10.0 s  loop: hand to the lips, a drag, the hand comes away, a long breath out with the head
                         tipped back, a flick of ash, a slow look along the road, back to the hold
  ud_smoke_out    1.0 s  the hold -> stand (he drops the cigarette hand)
  ud_signal_up    3.2 s  "move up / follow me": a look back over the right shoulder, the right arm goes up and
                         back, sweeps over the shoulder to point ahead, a second shorter sweep, then back to the
                         sling. The left arm and the rifle (slung) stay put.
The right hand rests on the rifle sling in STAND, so the smoke uses the left hand and never lets go of the rifle.
"""
import argparse
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ud_rig as R  # noqa: E402
from ud_rig import add, merge, keyed, sample, apply_layer, breath, bump, wave  # noqa: E402

DEF_JOINTS = os.environ.get("UD_MAN_JOINTS", r"D:\Arma_CWA_worktrees\kaiju-notes\priest\anim\stock_rest.json")
DEF_OUT = os.path.join(HERE, "..", "..", "..", "..", "tmp", "udanim-build", "rtm")   # repo-root tmp (gitignored)
FPS = 30

# how far behind its joint each part's keys land (seconds): the hand trails the forearm, the forearm the arm
LAGS = [("sh_up", 0.0), ("sh_fw", 0.0), ("ua_e", 0.03), ("ua_z", 0.03), ("fa_e", 0.07), ("fa_z", 0.07),
        ("pron", 0.09), ("wext", 0.11), ("wdev", 0.11), ("hrudnik_", 0.02), ("zebra_", 0.01)]
# the signal: the head leads
LAGS_SIG = [("hlava_", 0.0), ("krk_", 0.0), ("sh_up", 0.02), ("sh_fw", 0.02), ("ua_e", 0.04), ("ua_z", 0.04),
            ("fa_e", 0.02), ("fa_z", 0.02), ("pron", 0.10), ("wext", 0.13), ("wdev", 0.13),
            ("hrudnik_", 0.03), ("zebra_", 0.03), ("hip_", 0.05)]


def stand(rg):
    """The rifle-slung stand: body turned a little to his right, right foot back and turned out, knees soft,
    weight toward the left leg, head to the front, left arm hanging, right hand up on the sling."""
    p = rg.rest_pose()
    p = merge(
        p,
        hip_x=-0.007, hip_y=-0.057, hip_z=0.009, hip_yaw=25.0, hip_p=10.0, hip_r=-3.0,
        bricho_y=-5.0, bricho_p=-18.0, bricho_r=13.0,
        zebra_p=6.0, zebra_r=-6.0,
        hrudnik_y=-7.0, hrudnik_p=12.0, hrudnik_r=-2.0,
        krk_y=-14.0, krk_p=-6.0, hlava_p=4.0,
        lsh_up=13.0, psh_up=22.0,
        lft_x=-0.159, lft_y=0.003, lft_z=0.095, lft_yaw=12.0,
        pft_x=0.069, pft_y=0.022, pft_z=0.235, pft_yaw=60.0, pft_p=10.0,
    )
    # the left hand hangs by the thigh, the elbow a little out; the right hand is up on the sling in front of
    # the right chest, the elbow out and back
    p = merge(p, **rg.reach(p, "l", [0.20, 0.91, -0.12], swivel=STAND_SWIVEL[0]))
    p = merge(p, **rg.reach(p, "p", [-0.15, 1.19, -0.05], swivel=STAND_SWIVEL[1]))
    return p


STAND_SWIVEL = [85.0, 45.0]


# ---------------------------------------------------------------------------
# the smoke


def arm(rg, pose, side, wrist, swivel, **more):
    """the pose with one arm reaching a world point (see Rig.reach), plus hand channels"""
    return merge(merge(pose, **rg.reach(pose, side, wrist, swivel)), **more)


def point(rg, pose, side, direction, frac, swivel, **more):
    """the pose with one arm stretched along a world direction (frac of its full length: under 1 keeps the elbow
    a little bent)"""
    sh, full = rg.shoulder(pose, side)
    return arm(rg, pose, side, sh + frac * full * unit3(np.array(direction, float)), swivel, **more)


def smoke_poses(rg):
    s = stand(rg)
    # the hold: weight a touch more on the left leg, head a little down, the cigarette hand low in front of the
    # left hip, forearm forward, palm turned in
    hold = arm(rg, add(s, hip_x=0.012, hip_r=1.0, hrudnik_r=-1.0, hlava_p=3.0, lsh_up=-2.0),
               "l", [0.21, 1.03, -0.27], 30.0, lpron=20.0, lwext=-8.0)
    # the hand at the lips: fingers just in front of the mouth, the elbow low and a little out; the head turns
    # to meet the hand
    face = add(hold, hlava_y=-8.0, krk_y=-3.0, hlava_p=1.0, lsh_up=3.0, lsh_fw=3.0)
    q = rg.points(face)
    fwd = unit3(q["nose"] - q["hlava"])
    lips = merge(face, **rg.reach(face, "l", q["mouth"] + 0.03 * np.array([fwd[0], 0.0, fwd[2]]) + np.array([0.02, -0.035, 0.0]),
                                  swivel=38.0, tip=0.09))
    lips = merge(lips, lpron=35.0, lwext=-25.0)
    # on the way up: the hand in front of the chest, the elbow leading
    mid = arm(rg, add(hold, lsh_up=1.5, lsh_fw=1.5, hlava_y=-4.0), "l", [0.19, 1.30, -0.31], 36.0, lpron=28.0, lwext=-16.0)
    # the drag: the chest fills, the shoulders come up
    drag = add(lips, hrudnik_p=-3.0, zebra_p=-1.5, lsh_up=2.0, psh_up=2.0, hlava_p=-2.0)
    # the hand comes away, out to the side at chest height, the head starts to tip back
    away = arm(rg, add(hold, hlava_p=-5.0, krk_p=-2.0, hrudnik_p=-2.0, lsh_up=1.0, psh_up=1.0),
               "l", [0.31, 1.37, -0.27], 45.0, lpron=40.0, lwext=-18.0)
    # the breath out: head tipped back and a little to the right, chest sinks, the hand drifts down
    exhale = arm(rg, add(hold, hlava_p=-11.0, krk_p=-4.0, hlava_y=6.0, hlava_r=3.0, hrudnik_p=2.0, zebra_p=1.0,
                         lsh_up=-2.0, psh_up=-1.5),
                 "l", [0.25, 1.13, -0.28], 34.0, lpron=28.0, lwext=-10.0)
    return s, hold, mid, lips, drag, away, exhale


def unit3(v):
    return v / np.linalg.norm(v)


def smoke_in(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 1.1
    half = arm(rg, add(s, hip_x=0.006, lsh_up=-1.0), "l", [0.22, 0.95, -0.21], 34.0, lpron=10.0)
    return sample(keyed([(0.0, s), (0.5, half), (T, hold)], T, LAGS), T, FPS), T


def smoke_out(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 1.0
    # he lets the hand fall (the flick that drops the butt is the wrist key), then settles
    drop = arm(rg, add(s, hip_x=0.006, hlava_p=4.0), "l", [0.22, 0.94, -0.19], 34.0, lwext=18.0)
    return sample(keyed([(0.0, hold), (0.4, drop), (T, s)], T, LAGS), T, FPS), T


def smoke_loop(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 10.0
    # the ash flick: the hand out a little to the side, two quick wrist snaps
    ash = arm(rg, hold, "l", [0.33, 1.01, -0.22], 40.0, lpron=30.0, lwext=-6.0)
    keys = [(0.0, hold), (0.7, hold), (1.15, mid), (1.55, lips), (2.6, drag), (2.95, away), (3.9, exhale),
            (5.0, add(exhale, hlava_p=4.0, hlava_y=-2.0, lsh_up=1.0, psh_up=1.0)), (5.6, ash), (6.5, ash),
            (7.1, hold), (T, hold)]
    kf = keyed(keys, T, LAGS)

    def fn(t):
        b = breath(t, T, cycles=3)
        flick = bump(t, 5.75, 5.97) + bump(t, 6.05, 6.27)
        look = bump(t, 6.9, 9.7)                       # a slow look to his left, along the road, and back
        look2 = bump(t, 7.6, 9.0)
        sway = wave(t, T, 1)                           # weight drifts once a loop
        return apply_layer(kf(t), {
            "hrudnik_p": -0.7 * b, "psh_up": 0.5 * b, "lsh_up": 0.5 * b, "zebra_p": -0.3 * b,
            "lwext": 22.0 * flick, "lfa_e": 3.0 * flick, "lpron": -6.0 * flick,
            "hlava_y": -22.0 * look - 6.0 * look2, "krk_y": -8.0 * look, "hrudnik_y": -3.0 * look, "hlava_p": -2.0 * look,
            "hip_x": 0.004 * sway, "hip_r": 0.4 * sway, "hrudnik_r": -0.4 * sway,
        })
    return sample(fn, T, FPS), T


# ---------------------------------------------------------------------------
# the signal


def signal_up(rg):
    s = stand(rg)
    T = 3.2
    # he looks back over his right shoulder at his men; the hand leaves the sling
    look = arm(rg, add(s, hlava_y=52.0, krk_y=14.0, hrudnik_y=10.0, zebra_y=5.0, hlava_p=-2.0, psh_up=2.0, hip_x=-0.006),
               "p", [-0.36, 1.36, -0.02], 55.0, pwext=-10.0)
    # the arm up and back, hand behind and above the head, the chest opened to the right
    back = arm(rg, add(s, hlava_y=46.0, krk_y=14.0, hrudnik_y=16.0, zebra_y=8.0, hrudnik_p=-6.0, zebra_p=-3.0,
                       psh_up=10.0, psh_fw=-8.0, hip_x=-0.008, hip_z=0.01, hlava_p=-4.0),
               "p", [-0.30, 1.93, 0.20], 50.0, pwext=-12.0, ppron=-20.0)
    # the sweep over the shoulder to the front: the arm near level, pointing ahead and a little up, palm down;
    # the head comes round to the front with it and the body leans into it
    fwd = point(rg, add(s, hlava_y=-2.0, krk_y=-1.0, hrudnik_y=-14.0, zebra_y=-6.0, hrudnik_p=4.0, zebra_p=3.0,
                      bricho_p=2.0, psh_up=-6.0, psh_fw=10.0, hip_z=-0.02, hip_y=-0.012, hlava_p=-6.0),
                "p", [-0.06, 0.16, -1.0], 0.985, 25.0,
              pwext=8.0, ppron=-60.0)
    # the second, shorter wind: the arm back up beside the head, the head stays to the front
    up2 = arm(rg, add(s, hlava_y=6.0, hrudnik_y=4.0, hrudnik_p=-3.0, psh_up=8.0, psh_fw=-2.0, hlava_p=-2.0),
              "p", [-0.27, 1.98, -0.02], 50.0, pwext=-10.0, ppron=-30.0)
    fwd2 = point(rg, add(fwd, hrudnik_p=1.0, hip_z=-0.005), "p", [-0.06, 0.08, -1.0], 0.988, 25.0)
    hold = add(fwd2, hip_y=0.004, psh_up=-1.0)
    # coming home: the elbow drops first, the hand comes back to the sling
    home = arm(rg, add(s, psh_up=-2.0, hrudnik_p=1.0), "p", [-0.20, 1.27, -0.22], 50.0)
    keys = [(0.0, s), (0.30, look), (0.72, back), (1.05, fwd), (1.22, add(fwd, hip_y=-0.006, hrudnik_p=1.0)), (1.55, up2),
            (1.88, fwd2), (2.25, hold), (2.75, home), (T, s)]
    return sample(keyed(keys, T, LAGS_SIG), T, FPS), T


CLIPS = [("ud_smoke_in", smoke_in), ("ud_smoke_loop", smoke_loop), ("ud_smoke_out", smoke_out),
         ("ud_signal_up", signal_up)]


# ---------------------------------------------------------------------------
# checks and previews


LIMBS = [("bricho", "zebra"), ("zebra", "hrudnik"), ("hrudnik", "krk"), ("krk", "hlava"), ("hlava", "head_top"),
         ("hlava", "nose"), ("krk", "lbiceps"), ("lbiceps", "lloket"), ("lloket", "lruka"), ("lruka", "lhand_tip"),
         ("krk", "pbiceps"), ("pbiceps", "ploket"), ("ploket", "pruka"), ("pruka", "phand_tip"),
         ("bricho", "lstehno"), ("lstehno", "lholen"), ("lholen", "lchodidlo"), ("lchodidlo", "ltoe_tip"),
         ("lchodidlo", "lheel"), ("bricho", "pstehno"), ("pstehno", "pholen"), ("pholen", "pchodidlo"),
         ("pchodidlo", "ptoe_tip"), ("pchodidlo", "pheel")]


def check(rg, name, seq, T):
    """numbers a reviewer wants: planted feet, start and end, loop closure, hand through the body"""
    pts = [rg.points(p) for p in seq]
    foot = max(float(np.linalg.norm(q[k] - pts[0][k])) for q in pts for k in ("lchodidlo", "pchodidlo", "ltoe_tip", "ptoe_tip"))
    ends = max(abs(seq[0][k] - seq[-1][k]) for k in seq[0])
    step = max(float(np.linalg.norm(b[k] - a[k])) for a, b in zip(pts, pts[1:]) for k in ("lhand_tip", "phand_tip", "head_top"))
    # the hands against the trunk: distance from the spine line, below 0.09 m is inside the chest
    clear = 9.0
    for q in pts:
        for h in ("lhand_tip", "phand_tip", "lruka", "pruka"):
            for a, b in (("bricho", "zebra"), ("zebra", "hrudnik"), ("hrudnik", "krk")):
                ab = q[b] - q[a]
                u = max(0.0, min(1.0, float((q[h] - q[a]) @ ab) / float(ab @ ab)))
                clear = min(clear, float(np.linalg.norm(q[h] - (q[a] + u * ab))))
    bend = 180.0
    for p in seq:
        for sd in R.SIDES:
            c = float(R.arm_dir(p[sd + "ua_e"], p[sd + "ua_z"], sd) @ R.arm_dir(p[sd + "fa_e"], p[sd + "fa_z"], sd))
            bend = min(bend, math.degrees(math.acos(max(-1.0, min(1.0, c)))))
    print(f"  least elbow bend {bend:.1f} deg")
    print(f"{name}: {len(seq)} keys {T:.1f} s, feet move {foot * 1000:.1f} mm, first-last pose gap {ends:.3f}, "
          f"fastest key step {step * 100:.1f} cm, hand to spine min {clear * 100:.1f} cm")


def preview(rg, name, seq, T, folder, cols=10):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    idx = [round(i * (len(seq) - 1) / (cols - 1)) for i in range(cols)]
    fig, axes = plt.subplots(2, cols, figsize=(2.0 * cols, 7.6))
    for c, i in enumerate(idx):
        q = rg.points(seq[i])
        for r, (ax_h, label) in enumerate(((0, "front"), (2, "side"))):
            ax = axes[r][c]
            for a, b in LIMBS:
                col = "tab:red" if a.startswith("p") or b.startswith("p") else ("tab:blue" if a.startswith("l") or b.startswith("l") else "k")
                sgn = -1.0 if ax_h == 0 else -1.0       # front view: his left on the right of the picture mirrored
                ax.plot([sgn * q[a][ax_h], sgn * q[b][ax_h]], [q[a][1], q[b][1]], color=col, lw=2)
            ax.plot([sgn * q["mouth"][ax_h]], [q["mouth"][1]], "g.", ms=5)
            ax.set_xlim(-0.75, 0.75)
            ax.set_ylim(-0.05, 2.15)
            ax.set_aspect("equal")
            ax.axhline(0, color="gray", lw=0.5)
            ax.set_xticks([])
            ax.set_yticks([])
            ax.set_title(f"{label} {i * T / (len(seq) - 1):.2f}s", fontsize=8)
    fig.suptitle(name + "  (red = his right, blue = his left; front view as a camera in front of him sees it)")
    fig.tight_layout()
    os.makedirs(folder, exist_ok=True)
    fig.savefig(os.path.join(folder, name + ".png"), dpi=70)
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--joints", default=DEF_JOINTS)
    ap.add_argument("--out", default=DEF_OUT)
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    rg = R.Rig(R.load_joints(a.joints))
    os.makedirs(a.out, exist_ok=True)
    for name, fn in CLIPS:
        seq, T = fn(rg)
        rg.write(os.path.join(a.out, name + ".rtm"), seq)
        check(rg, name, seq, T)
        if a.preview:
            preview(rg, name, seq, T, a.preview)


if __name__ == "__main__":
    main()
