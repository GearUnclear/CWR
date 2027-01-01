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
  ud_give_smoke   6.3 s  the hand-off, man A: up from the stand with the cigarette, a drag, the breath out, he looks
                         to the man on his left and holds it out on his fingertips; taken at 4.9 s; the hand drops low
  ud_give_smoke_out 1.0 s  A's hand settles, back to the stand
  ud_take_smoke   9.0 s  the hand-off, man B (at PAIR in A's frame): he watches A, reaches as it is offered, takes it
                         at 4.9 s, a drag, the breath out, the smoking hold (loop B follows)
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
        hip_x=0.005, hip_y=-0.057, hip_z=0.009, hip_yaw=25.0, hip_p=10.0, hip_r=-3.0,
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
    p = merge(p, **rg.reach(p, "l", [0.24, 0.91, -0.12], swivel=STAND_SWIVEL[0]))
    p = merge(p, **rg.reach(p, "p", [-0.15, 1.215, -0.05], swivel=STAND_SWIVEL[1]))
    # a hanging hand turns its palm in toward the thigh and a little back, the knuckles to the front
    want = unit3(np.array([-0.5, 0.0, 0.8]))
    best = None
    for pron in range(-180, 180, 5):
        q = merge(p, lpron=float(pron))
        _, d = rg.transforms(q)
        sc = float((d["lruka"][:3, :3] @ hand_axes(rg)[1]) @ want)
        if best is None or sc > best[0]:
            best = (sc, q)
    return best[1]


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


# The cigarette, as the left hand carries it. The model's hand is one rigid piece with no finger bones: a relaxed
# hand, the fingers curled toward the palm. Measured in game with rulers drawn on the hand (anim-1215 calibration):
# from the wrist joint the knuckles are 9 cm along the forearm line, the palm faces the man's back when the arm
# hangs in the rest pose, the thumb is on the body side, the fingertips sit 7.5 cm along and 5.5 cm out in front of
# the palm, and the thumb tip closes the hook from below. The cigarette is pinched in that hook (the fingertip pads
# on one side, the thumb on the other) and lies along the row of fingertips: the filter sticks out past the little
# finger, the lit end out on the thumb side. Held that way the palm turns up toward the face on the drag and the hand
# sits under the mouth, so the face stays in view.
# crew h4-sharedcig: was 0.064, 0.057, which is 2.4 cm from the nearest point of the hand mesh: the cigarette floated off
# the fingertips whenever the hand turned edge on. The fingertip ends are at along 7.7 to 8.9 cm, palm 3.9 to 4.5 cm.
CIG_ALONG, CIG_PALM = 0.080, 0.0455
CIG_FILTER, CIG_EMBER = 0.062, 0.040


def hand_axes(rg):
    """rest pose, left hand: (along the fingers, palm normal, thumb side)"""
    a = rg.arm0["l"]
    return a["f0"], -R.FWD, R.perp(np.array([-1.0, 0.0, 0.0]), a["f0"])


def cig(rg, pose):
    """the cigarette in a pose: (filter end, lit end), world"""
    _, d = rg.transforms(pose)
    along, palm, thumb = hand_axes(rg)
    k = rg.J["lruka"] + CIG_ALONG * along + CIG_PALM * palm
    return R.xf(d["lruka"], k - CIG_FILTER * thumb), R.xf(d["lruka"], k + CIG_EMBER * thumb)


def hand_pts(rg, pose):
    """knuckles and fingertips, world (for keeping the hand off the face)"""
    _, d = rg.transforms(pose)
    along, palm, thumb = hand_axes(rg)
    w = rg.J["lruka"]
    return [R.xf(d["lruka"], w + 0.09 * along), R.xf(d["lruka"], w + 0.075 * along + 0.055 * palm),
            R.xf(d["lruka"], w + 0.06 * along + 0.04 * palm + 0.03 * thumb)]


def way(left=0.0, up=0.0, fwd=0.0):
    return unit3(np.array([left, up, -fwd], float))


def aim(rg, pose, want, near=None):
    """turn the forearm (the wrist stays where it is) so the lit end points along `want` as well as it can"""
    best = None
    c = 0.0 if near is None else near
    for pron in np.arange(c - 140.0, c + 141.0, 10.0):
        p = merge(pose, lpron=float(pron))
        f, e = cig(rg, p)
        sc = float(unit3(e - f) @ want) - 0.0008 * abs(pron - c)
        if best is None or sc > best[0]:
            best = (sc, p)
    return best[1]


def hand_fit(rg, pose, want_thumb, want_palm):
    """turn the wrist (forearm twist, bend, side bend; the wrist joint stays put) so the thumb side and the palm
    point as asked, as well as the joint allows. Returns (pose, score: 2 is perfect)."""
    along, palm, thumb = hand_axes(rg)
    best = None
    for pron in range(-180, 180, 10):
        for wext in (-50, -35, -20, -10, 0, 10, 20, 35, 50):
            for wdev in (-25, -12, 0, 12, 25):
                p = merge(pose, lpron=float(pron), lwext=float(wext), lwdev=float(wdev))
                _, d = rg.transforms(p)
                m = d["lruka"][:3, :3]
                sc = float((m @ thumb) @ want_thumb + (m @ palm) @ want_palm) - 0.002 * abs(wext) - 0.002 * abs(wdev)
                if best is None or sc > best[1]:
                    best = (p, sc)
    return best


def to_lips(rg, face):
    """The drag pose. The cigarette points out of the mouth, forward and a little down; the hand holds it
    from below with the palm turned up and in, so the forearm comes up from the left side of the chest and the face
    stays in view. The wrist is placed so the filter end sits on the lips."""
    q = rg.points(face)
    fwd = unit3((q["nose"] - q["hlava"]) * np.array([1.0, 0.0, 1.0]))
    left = unit3(np.cross(R.UP, fwd))
    if left[0] < 0:
        left = -left
    # the rig's mouth point sits about 3.5 cm above the lips of the game model (seen in game)
    # crew h4-sharedcig 2026-12-15, measured from two 120 mm lenses: the old point was 34 mm in front of and 38 mm
    # below the model's lips
    lip = q["mouth"] - 0.026 * fwd + 0.003 * R.UP
    stick = unit3(0.85 * fwd - 0.2 * left - 0.32 * R.UP)
    palm_to = unit3(R.perp(0.75 * R.UP + 0.6 * left - 0.2 * fwd, stick))
    best = None
    for swivel in (8.0, 15.0, 22.0):
        target = lip + 0.03 * stick - 0.08 * R.UP - 0.02 * left
        try:
            for _ in range(5):
                p = merge(face, **rg.reach(face, "l", target, swivel))
                p, sc = hand_fit(rg, p, stick, palm_to)
                f, e = cig(rg, p)
                target = target + (lip - f)
            p = merge(p, **rg.reach(p, "l", target, swivel))
            f, e = cig(rg, p)
        except ValueError:
            continue
        miss = float(np.linalg.norm(f - lip))
        if best is None or sc - 20.0 * miss > best[0]:
            best = (sc - 20.0 * miss, p, miss, sc, swivel)
    p = best[1]
    print("  lips: miss %.1f cm, hand fit %.2f of 2, pron %d wext %d wdev %d swivel %d"
          % (100 * best[2], best[3], p["lpron"], p["lwext"], p["lwdev"], best[4]))
    return p


_POSES = {}


def smoke_poses(rg):
    if "smoke" not in _POSES:
        _POSES["smoke"] = _smoke_poses(rg)
    return _POSES["smoke"]


def _smoke_poses(rg):
    s = stand(rg)
    # the hold: weight a touch more on the left leg, head a little down, the cigarette hand low in front of the
    # left hip, forearm forward, palm turned in
    hold = arm(rg, add(s, hip_x=0.012, hip_r=1.0, hrudnik_r=-1.0, hlava_p=3.0, lsh_up=-2.0),
               "l", [0.21, 1.03, -0.27], 30.0, lpron=20.0, lwext=-8.0)
    # the hand at the lips: fingers just in front of the mouth, the elbow low and a little out; the head turns
    # to meet the hand
    face = add(hold, hlava_y=-8.0, krk_y=-3.0, hlava_p=1.0, lsh_up=3.0, lsh_fw=3.0)
    lips = to_lips(rg, face)
    lp = lips["lpron"]
    side = way(left=0.8, up=0.55, fwd=0.2)
    hold = aim(rg, hold, side, lp)
    # on the way up: the hand in front of the chest, the elbow leading
    mid = arm(rg, add(hold, lsh_up=1.5, lsh_fw=1.5, hlava_y=-4.0), "l", [0.19, 1.30, -0.31], 36.0,
              lwext=0.5 * (-8.0 + lips["lwext"]), lwdev=0.5 * lips["lwdev"])
    mid = aim(rg, mid, way(left=0.7, up=0.2, fwd=0.6), lp)
    # the drag: the chest fills, the shoulders come up
    drag = add(lips, hrudnik_p=-3.0, zebra_p=-1.5, lsh_up=2.0, psh_up=2.0, hlava_p=-2.0)
    # the hand comes away, out to the side at chest height, the head starts to tip back
    away = arm(rg, add(hold, hlava_p=-5.0, krk_p=-2.0, hrudnik_p=-2.0, lsh_up=1.0, psh_up=1.0),
               "l", [0.31, 1.37, -0.27], 45.0, lwext=-18.0)
    away = aim(rg, away, way(left=0.8, up=0.3, fwd=0.5), lp)
    # the breath out: head tipped back and a little to the right, chest sinks, the hand drifts down
    exhale = arm(rg, add(hold, hlava_p=-11.0, krk_p=-4.0, hlava_y=6.0, hlava_r=3.0, hrudnik_p=2.0, zebra_p=1.0,
                         lsh_up=-2.0, psh_up=-1.5),
                 "l", [0.25, 1.13, -0.28], 34.0, lwext=-10.0)
    exhale = aim(rg, exhale, side, lp)
    return s, hold, mid, lips, drag, away, exhale


def unit3(v):
    return v / np.linalg.norm(v)


def smooth(t, t0, t1):
    """0 before t0, 1 after t1, an eased ramp between"""
    if t <= t0:
        return 0.0
    if t >= t1:
        return 1.0
    x = (t - t0) / (t1 - t0)
    return x * x * x * (x * (6.0 * x - 15.0) + 10.0)


def weight_right(w, dip):
    """the weight carried over to the right leg (w 0..1; dip 0..1 is the sag while it travels). The feet stay put:
    the pelvis slides and tilts, the spine and shoulders lean back the other way, the head stays level."""
    return {"hip_x": -0.034 * w, "hip_r": -3.2 * w, "hip_y": -0.005 * dip, "hip_yaw": 2.0 * w, "bricho_r": 1.0 * w,
            "hrudnik_r": 2.4 * w, "hrudnik_y": -1.5 * w, "hlava_r": -0.9 * w, "lsh_up": 1.2 * w, "psh_up": -1.0 * w}


def breathing(b):
    """b 0..1: the chest fills and lifts, the shoulders rise, the belly and the head give a little the other way"""
    return {"hrudnik_p": -1.3 * b, "zebra_p": -0.6 * b, "bricho_p": 0.35 * b, "psh_up": 1.0 * b, "lsh_up": 1.0 * b,
            "hlava_p": 0.5 * b, "hip_y": 0.0015 * b}


def layers(p, *ls):
    for l in ls:
        p = apply_layer(p, l)
    return p


# The game blends into the way in and the way out (a quarter of a second, weight ramping up), so those clips do not
# ease in themselves: they are cut from a longer eased move, starting SKIP seconds into it, already moving a little.
SKIP = 0.14
TAIL = 0.5


def smoke_in(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 1.1
    half = arm(rg, add(s, hip_x=0.006, lsh_up=-1.0), "l", [0.22, 0.95, -0.21], 34.0, lpron=0.6 * hold["lpron"])
    kf = keyed([(0.0, s), (0.5 + SKIP, half), (T + SKIP, hold)], T + SKIP, LAGS)
    return sample(lambda t: kf(t + SKIP), T, FPS), T


def smoke_out(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 1.2
    # one move from the hold to the stand, eased at the end; on the way the wrist flicks the butt away and the
    # head dips after it
    # The clip also stops TAIL seconds short of the end of that move, still moving: the game then blends to the
    # stock Stand (under half a second), and my stand is only close to the stock one, not equal. A clip that eased
    # to a full stop first showed that blend as a second small move after the hand was down.
    kf = keyed([(0.0, hold), (T + SKIP + TAIL, s)], T + SKIP + TAIL, LAGS)

    def fn(t):
        flick = bump(t, 0.1, 0.5)
        nod = bump(t, 0.0, 1.1)
        return apply_layer(kf(t + SKIP), {"lwext": 20.0 * flick, "hlava_p": 3.0 * nod})
    return sample(fn, T, FPS), T


# loop timings the cigarette script needs: (ember hot from, to, breath out starts), seconds into the loop
LOOP_A_FX = (1.68, 2.85, 3.35)
LOOP_B_FX = (4.72, 5.5, 5.85)


def smoke_loop(rg):
    """loop A (10 s): a long drag early, the breath out with the head tipped back, an ash flick, the weight carried
    over to the right leg and back, a slow look along the road to his left"""
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 10.0
    # the ash flick: the hand out a little to the side, two quick wrist snaps
    ash = aim(rg, arm(rg, hold, "l", [0.33, 1.01, -0.22], 40.0, lwext=-6.0), way(left=0.7, up=0.7), hold["lpron"])
    # before the lift the shoulder drops and the hand sinks a touch; after the flick the hand comes back a little low
    antic = add(hold, lsh_up=-1.8, lfa_e=-3.0, hlava_p=1.0)
    low = add(hold, lfa_e=-2.5, lsh_up=-0.8)
    keys = [(0.0, hold), (0.5, hold), (0.78, antic), (1.28, mid), (1.66, lips), (2.75, drag), (2.95, lips),
            (3.3, away), (3.62, add(away, lsh_up=1.0, hlava_p=-1.5)), (4.35, exhale),
            (5.15, add(exhale, hlava_p=4.0, hlava_y=-2.0, lsh_up=1.0, psh_up=1.0)), (5.75, ash), (6.6, ash),
            (7.2, low), (7.65, hold), (T, hold)]
    kf = keyed(keys, T, LAGS)

    def fn(t):
        b = breath(t, T, cycles=3)
        flick = bump(t, 5.88, 6.1) + bump(t, 6.2, 6.42)
        look = bump(t, 6.9, 9.7)                       # a slow look to his left, along the road, and back
        look2 = bump(t, 7.6, 9.0)
        w = smooth(t, 4.4, 5.7) - smooth(t, 8.5, 9.8)  # the weight goes over to the right leg and comes back
        dip = bump(t, 4.4, 5.7) + bump(t, 8.5, 9.8)
        idle = wave(t, T, 2)
        return layers(kf(t), breathing(b), weight_right(w, dip), {
            "lwext": 22.0 * flick, "lfa_e": 3.0 * flick + 0.8 * idle, "lpron": -6.0 * flick,
            "hlava_y": -22.0 * look - 6.0 * look2, "krk_y": -8.0 * look, "hrudnik_y": -3.0 * look, "hlava_p": -2.0 * look,
            "hip_x": 0.003 * idle, "hip_z": 0.003 * (wave(t, T, 1, 1.0) - math.sin(1.0)),
            "bricho_p": 0.3 * (wave(t, T, 1, 2.0) - math.sin(2.0)),
        })
    return sample(fn, T, FPS), T


def smoke_loop_b(rg):
    """loop B (11.5 s), so two guards side by side do not move in step: he settles onto the right leg at once and
    stays there, looks to his right first, takes a shorter drag late, breathes the smoke out low to his left, then
    rolls his neck and shoulders before the weight comes back. No ash flick. Starts and ends on the same hold."""
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    T = 11.5
    antic = add(hold, lsh_up=-1.8, lfa_e=-3.0, hlava_p=1.0)
    down = aim(rg, arm(rg, add(hold, hlava_p=7.0, krk_p=2.0, hlava_y=-9.0, hrudnik_p=2.0, zebra_p=1.0, lsh_up=-1.5,
                               psh_up=-1.0), "l", [0.27, 1.08, -0.26], 36.0, lwext=-10.0),
               way(left=0.8, up=0.55, fwd=0.2), hold["lpron"])
    keys = [(0.0, hold), (3.55, hold), (3.82, antic), (4.32, mid), (4.7, lips), (5.4, drag), (5.6, lips),
            (5.9, add(away, hlava_p=6.0, krk_p=2.0, hlava_y=-4.0)), (6.6, down), (7.5, add(down, hlava_p=-3.0)),
            (8.1, add(hold, lfa_e=-2.5)), (8.5, hold), (T, hold)]
    kf = keyed(keys, T, LAGS)

    def fn(t):
        b = breath(t, T, cycles=4)
        w = smooth(t, 0.4, 1.7) - smooth(t, 10.0, 11.3)
        dip = bump(t, 0.4, 1.7) + bump(t, 10.0, 11.3)
        look = bump(t, 1.1, 3.7)                       # a look to his right, back before the drag
        roll = bump(t, 8.3, 10.2)                      # the neck roll: the head tips to one side then the other
        side = math.sin(2 * math.pi * (t - 8.3) / 1.9) if 8.3 < t < 10.2 else 0.0
        shrug = bump(t, 8.6, 9.5)
        shrug2 = bump(t, 8.9, 9.9)
        idle = wave(t, T, 3)
        return layers(kf(t), breathing(b), weight_right(w, dip), {
            "hlava_y": 19.0 * look, "krk_y": 7.0 * look, "hrudnik_y": 3.0 * look, "hlava_p": -1.5 * look + 2.0 * roll,
            "hlava_r": 7.0 * roll * side, "krk_r": 3.0 * roll * side,
            "psh_up": 4.0 * shrug, "lsh_up": 3.5 * shrug2, "psh_fw": -2.0 * shrug, "lsh_fw": -2.0 * shrug2,
            "hrudnik_p": -1.5 * shrug,
            "lfa_e": 0.8 * idle, "hip_x": 0.003 * idle, "hip_z": -0.003 * (wave(t, T, 1, 0.4) - math.sin(0.4)),
            "bricho_p": 0.3 * (wave(t, T, 1, 4.0) - math.sin(4.0)),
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



# ---------------------------------------------------------------------------
# the hand-off: A smokes, holds the cigarette out, B takes it and smokes on
#
# Two men, two clips, one timeline. Both clips start on the same frame from the stand. B stands at a fixed place in
# A's own frame (PAIR: metres to A's right, metres forward, degrees B is turned to his right of A's heading): on A's
# left, a little ahead, turned toward him. At HAND_T seconds the cigarette changes hands. From HAND_PIN[0] to
# HAND_PIN[1] both hands are solved onto the same cigarette (the same point and the same direction in the world), so
# the script may move it from A's table to B's anywhere in that window and it does not jump.
# The hands are rigid hooks with no finger bones, so they cannot share a grip: A offers it palm up on his fingertip
# row, and B's hand is A's hand turned about the cigarette (HAND_ROLL degrees), palm toward A, fingers up, so the two
# fingertip rows meet at the cigarette from two sides.
PAIR = tuple(float(v) for v in os.environ.get("UD_PAIR", "-0.72,0.26,40").split(","))
HAND_T = 4.9
HAND_PIN = (4.75, 5.05)
GIVE_T = 6.3          # A's clip ends here, the empty hand low and the head to the front again; ud_give_smoke_out
                      # takes him the last of the way to the stand
TAKE_T = 9.0          # B's clip ends on the smoking hold and runs on into loop B
GIVE_FX = (1.42, 2.55, 3.0)
TAKE_FX = (5.92, 6.85, 7.3)
LARM = ("lua_e", "lua_z", "lfa_e", "lfa_z", "lpron", "lwext", "lwdev")


def pair_xf():
    """B's own space -> A's own space (the RTM axes at the unit's origin: left +X, up +Y, back +Z)"""
    m = np.eye(4)
    m[:3, :3] = R.rot(R.UP, PAIR[2])
    m[:3, 3] = [-PAIR[0], 0.0, -PAIR[1]]
    return m


def hand_frame(rg, pose):
    """the left hand in a pose: (the cigarette's pinch point, the hand's rotation from rest), rig space"""
    _, d = rg.transforms(pose)
    along, palm, thumb = hand_axes(rg)
    return R.xf(d["lruka"], rg.J["lruka"] + CIG_ALONG * along + CIG_PALM * palm), d["lruka"][:3, :3].copy()


def hand_to(rg, pose, k, rh, swivel):
    """the pose with the left arm solved so the pinch point is at k and the hand is turned as rh (rig space); the
    elbow's swivel is the free choice. Exact when the wrist is in reach. Returns (pose, miss in metres)."""
    along, palm, thumb = hand_axes(rg)
    wrist = k - rh @ (CIG_ALONG * along + CIG_PALM * palm)
    p = merge(pose, **rg.reach(pose, "l", wrist, swivel))
    rw, _ = rg.transforms(p)
    a = rg.arm0["l"]
    du = R.arm_dir(p["lua_e"], p["lua_z"], "l")
    df = R.arm_dir(p["lfa_e"], p["lfa_z"], "l")
    f = R.frame(df, R.unit(np.cross(du, df))) @ R.frame(a["f0"], a["hf"]).T
    b0 = R.frame(a["f0"], a["hf"])
    q = b0.T @ (rw["lrameno"] @ f).T @ rh @ b0          # = Rx(twist) Ry(bend) Rz(side bend)
    bend = math.asin(max(-1.0, min(1.0, float(q[0, 2]))))
    p = merge(p, lpron=math.degrees(math.atan2(-q[1, 2], q[2, 2])), lwext=math.degrees(bend),
              lwdev=math.degrees(math.atan2(-q[0, 1], q[0, 0])))
    k2, r2 = hand_frame(rg, p)
    return p, float(np.linalg.norm(k2 - k)) + 0.05 * float(np.linalg.norm(r2 - rh))


def strain(p):
    return (p["lwext"] / 40.0) ** 2 + (p["lwdev"] / 20.0) ** 2


def best_hand(rg, pose, k, rh, swivels):
    best = None
    for sw in swivels:
        try:
            p, miss = hand_to(rg, pose, k, rh, sw)
        except ValueError:
            continue
        sc = strain(p) + 400.0 * miss
        if best is None or sc < best[0]:
            best = (sc, p, sw, miss)
    return best


def to_b(k, rh):
    """a pinch point and hand rotation in A's rig space -> the same in B's rig space"""
    m = pair_xf()
    return m[:3, :3].T @ (k + ORIGIN - m[:3, 3]) - ORIGIN, m[:3, :3].T @ rh


def to_a(v):
    """a point in B's rig space -> A's rig space"""
    m = pair_xf()
    return m[:3, :3] @ (np.asarray(v, float) + ORIGIN) + m[:3, 3] - ORIGIN


def pair_poses(rg):
    if "pair" not in _POSES:
        _POSES["pair"] = _pair_poses(rg)
    return _POSES["pair"]


def _pair_poses(rg):
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    along, palm, thumb = hand_axes(rg)
    u_, _, v_ = np.linalg.svd(np.column_stack([along, palm, thumb]))
    rest = u_ @ v_                                       # the hand's own axes, squared up
    # the bodies at the hand-over. A: weight a touch toward B, chest opened to his left. B: chest and weight a
    # touch toward A.
    body_a = add(s, hip_x=0.014, hip_r=1.0, hrudnik_y=-7.0, zebra_y=-4.0, lsh_fw=4.0, lsh_up=-1.0)
    body_b = add(s, hip_x=-0.012, hrudnik_y=5.0, zebra_y=3.0, hrudnik_p=2.0, lsh_fw=5.0, lsh_up=1.0)
    m = pair_xf()
    sh_a, _ = rg.shoulder(body_a, "l")
    sh_b = to_a(rg.shoulder(body_b, "l")[0])
    fwd_b = m[:3, :3] @ R.FWD
    best = None
    for h in HAND_AT[0]:
        for f in HAND_AT[1]:
            for u in HAND_AT[2]:
                k = sh_a + u * (sh_b - sh_a)
                k = np.array([k[0], h, k[2]]) + f * R.unit(R.FWD + fwd_b)
                to = R.unit((sh_b - sh_a) * np.array([1.0, 0.0, 1.0]))
                for az in (-25.0, 0.0, 25.0):
                    for el in (-5.0, 15.0, 35.0):
                        a_dir = R.rot(R.UP, az) @ to
                        a_dir = R.unit(math.cos(math.radians(el)) * a_dir + math.sin(math.radians(el)) * R.UP)
                        for roll in (-30.0, -10.0, 10.0, 30.0):
                            n = R.rot(a_dir, roll) @ R.perp(R.UP, a_dir)
                            rh = np.column_stack([a_dir, n, np.cross(a_dir, n)]) @ rest.T
                            ga = best_hand(rg, body_a, k, rh, (10.0, 30.0, 50.0))
                            if ga is None or ga[3] > 1e-3:
                                continue
                            stick = rh @ thumb
                            for psi in HAND_ROLLS:
                                kb, rb = to_b(k, R.rot(stick, psi) @ rh)
                                gb = best_hand(rg, body_b, kb, rb, (0.0, 12.0, 25.0, 40.0))
                                if gb is None or gb[3] > 1e-3:
                                    continue
                                # comfort: easy wrists, both elbows bent and hanging below the wrists
                                sc = ga[0] + gb[0] + 2.0 * abs(h - 1.24)
                                # the read: A offers it palm up, B's fingers point up and his palm is toward A, so
                                # the cigarette lies in view on top of A's fingertips and under B's (two fists met
                                # knuckle to knuckle read as a fist bump)
                                fing_b = (R.rot(stick, psi) @ rh) @ rest[:, 0]
                                sc += 5.0 * max(0.0, 0.85 - float(n @ R.UP)) + 5.0 * max(0.0, 0.45 - float(fing_b @ R.UP))
                                for g, drop in ((ga[1], 0.05), (gb[1], 0.10)):
                                    qq = rg.points(g)
                                    sc += 8.0 * max(0.0, qq["lloket"][1] - qq["lruka"][1] + drop)
                                    v1, v2 = qq["lbiceps"] - qq["lloket"], qq["lruka"] - qq["lloket"]
                                    ang = math.degrees(math.acos(float(R.unit(v1) @ R.unit(v2))))
                                    sc += 3.0 * max(0.0, (ang - 145.0) / 30.0)
                                if best is None or sc < best[0]:
                                    best = (sc, ga[1], gb[1], k, rh, psi, ga[2], gb[2])
    sc, offer, take, k, rh, psi, sw_a, sw_b = best
    kb, rb = to_b(k, R.rot(rh @ thumb, psi) @ rh)
    print("  hand-over: cigarette at %s (A's space), roll %d; A pron %d wext %d wdev %d swivel %d; "
          "B pron %d wext %d wdev %d swivel %d; score %.2f"
          % (np.round(k, 3), psi, offer["lpron"], offer["lwext"], offer["lwdev"], sw_a,
             take["lpron"], take["lwext"], take["lwdev"], sw_b, sc))
    print("  A's palm faces %s, B's fingers point %s (A's space: left, up, back)"
          % (np.round(rh @ rest[:, 1], 2), np.round((R.rot(rh @ thumb, psi) @ rh) @ rest[:, 0], 2)))
    return dict(offer=offer, take=take, a=(k, rh, sw_a), b=(kb, rb, sw_b))


HAND_ROLLS = (-120.0, -90.0, -60.0, 60.0, 90.0, 120.0, 180.0)
# where the search looks for the hand-over point: heights, metres in front of the line between the two left
# shoulders, and how far along that line from A (0.5 = half way)
HAND_AT = ((1.2, 1.28), (0.28, 0.36), (0.5, 0.62))


def turn_to(a, b):
    """b moved by whole turns to the value nearest a"""
    while b - a > 180.0:
        b -= 360.0
    while b - a < -180.0:
        b += 360.0
    return b


def pinned(rg, p, hand, w):
    """the pose with the left hand solved onto hand = (point, rotation, swivel) by weight w (1 = exactly on it)"""
    if w <= 0.0:
        return p
    q, _ = hand_to(rg, p, *hand)
    out = dict(p)
    for c in LARM:
        out[c] = p[c] + w * (turn_to(p[c], q[c]) - p[c])
    return out


def chain(first, keys, pose0=None):
    """keys in clip seconds; the clip is cut from a longer eased move that began SKIP seconds earlier at `first`"""
    ks = [(0.0, first)] + [(t + SKIP, p) for t, p in keys]
    kf = keyed(ks, ks[-1][0], LAGS)
    return lambda t: kf(t + SKIP)


def give_smoke(rg):
    """A (6.3 s): the hand comes up from the stand with the cigarette, a drag, the breath out to the front, then he
    looks to B and holds it out on his fingertips, palm up; it is taken at 4.9 s, the hand lingers, then drops low
    and he looks to the front again. The clip ends there, nearly still and with the head straight: the next move
    gives the head back to the game, and that switch showed as a one frame shift of the whole upper body when it
    came while the head was still turned to B."""
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    pp = pair_poses(rg)
    offer = pp["offer"]
    T = GIVE_T
    half = arm(rg, add(s, hip_x=0.006, lsh_up=-1.0), "l", [0.22, 0.95, -0.21], 34.0, lpron=0.6 * hold["lpron"])
    offer = dict(offer, lpron=turn_to(away["lpron"], offer["lpron"]))
    low = arm(rg, add(s, hip_x=0.004), "l", [0.23, 0.99, -0.19], 50.0)
    low = dict(low, lpron=turn_to(offer["lpron"], s["lpron"]))
    kf = chain(s, [(0.45, half), (0.95, mid), (1.4, lips), (2.45, drag), (2.62, lips), (2.95, away),
                   (3.25, add(away, lsh_up=1.0, hlava_p=-2.0)), (4.05, offer), (5.15, offer), (T, low)])

    def fn(t):
        b = breath(t, 5.2, cycles=2) if t < 5.2 else 0.0
        look = smooth(t, 3.4, 4.0) - smooth(t, 5.25, 6.05)   # he turns his head to B once the smoke is out
        nod = bump(t, 4.3, 4.9)
        p = layers(kf(t), breathing(b), {"hlava_y": -30.0 * look, "krk_y": -9.0 * look, "hlava_p": 3.0 * look + 2.0 * nod,
                                         "hrudnik_y": -2.0 * look})
        return pinned(rg, p, pp["a"], smooth(t, 4.25, 4.65) - smooth(t, 5.15, 5.4))
    return sample(fn, T, FPS), T


def give_smoke_out(rg):
    """A, after the hand-over (1.0 s): the low hand settles to the stand. Cut short like the smoke's way out so the
    game's blend to the stock Stand carries the last of the move."""
    s = stand(rg)
    last = give_smoke(rg)[0][-1]
    last = dict(last, lpron=turn_to(s["lpron"], last["lpron"]))
    T = 1.0
    kf = keyed([(0.0, last), (T + SKIP + TAIL, s)], T + SKIP + TAIL, LAGS)
    return sample(lambda t: kf(t + SKIP), T, FPS), T


def take_smoke(rg):
    """B (9.0 s): he looks over at A while A drags, his hand comes up as A holds it out, he takes it at 4.9 s with
    his fingertips (palm toward A, fingers up), turns it to his lips, a drag, the breath out, and he settles on the
    smoking hold, where loop B carries on"""
    s, hold, mid, lips, drag, away, exhale = smoke_poses(rg)
    pp = pair_poses(rg)
    take = pp["take"]
    T = TAKE_T
    wait = add(s, hip_x=-0.006, lsh_up=-0.5)
    ready = arm(rg, add(s, hip_x=-0.01, lsh_up=-1.5, hrudnik_y=2.0), "l", [0.20, 1.00, -0.20], 34.0)
    take = dict(take, lpron=turn_to(mid["lpron"], take["lpron"]))
    ready = dict(ready, lpron=0.5 * (s["lpron"] + take["lpron"]))
    kf = chain(s, [(0.9, wait), (3.45, wait), (3.95, ready), (4.62, take), (5.02, take), (5.45, mid), (5.9, lips),
                   (6.75, drag), (6.92, lips), (7.25, away), (7.55, add(away, lsh_up=1.0, hlava_p=-1.5)),
                   (8.25, exhale), (T, hold)])

    def fn(t):
        b = breath(t, T, cycles=3)
        look = smooth(t, 0.15, 0.9) - smooth(t, 4.0, 4.6)       # at A's face, to B's right
        down = smooth(t, 4.0, 4.6) - smooth(t, 5.1, 5.6)        # at the cigarette as he takes it
        chin = bump(t, 2.75, 3.5)                               # a small lift of the chin: "give it here"
        w = smooth(t, 1.2, 2.4) - smooth(t, 3.3, 4.3)           # he waits on his right leg
        dip = bump(t, 1.2, 2.4) + bump(t, 3.3, 4.3)
        p = layers(kf(t), breathing(b), weight_right(0.6 * w, 0.6 * dip), {
            "hlava_y": 36.0 * look + 20.0 * down, "krk_y": 11.0 * look + 7.0 * down, "hrudnik_y": 3.0 * look,
            "hlava_p": -4.0 * chin + 9.0 * down, "krk_p": 2.0 * down})
        return pinned(rg, p, pp["b"], smooth(t, 4.55, 4.75) - smooth(t, 5.05, 5.22))
    return sample(fn, T, FPS), T


def check_pair(rg, give, take):
    """the hand-over in numbers: how far apart the two cigarettes are around the hand-over (A's against B's, both
    ends), and how close the hands and the men come"""
    worst = 0.0
    lines = []
    for i in range(int(round(4.4 * FPS)), int(round(5.2 * FPS)) + 1):
        t = i / FPS
        fa, ea = cig(rg, give[min(i, len(give) - 1)])
        fb, eb = [to_a(v) for v in cig(rg, take[i])]
        gap = max(float(np.linalg.norm(fa - fb)), float(np.linalg.norm(ea - eb)))
        if HAND_PIN[0] - 1e-6 <= t <= HAND_PIN[1] + 1e-6:
            worst = max(worst, gap)
        if i % 3 == 0:
            lines.append("%.2f:%.1f" % (t, 100 * gap))
    i = int(round(HAND_T * FPS))
    qa, qb = rg.points(give[i]), rg.points(take[i])
    wr = float(np.linalg.norm(qa["lruka"] - to_a(qb["lruka"])))
    near = min(float(np.linalg.norm(a - to_a(b))) for a in hand_pts(rg, give[i]) for b in hand_pts(rg, take[i]))
    body = float(np.linalg.norm((qa["bricho"] - to_a(qb["bricho"])) * np.array([1.0, 0.0, 1.0])))
    print("hand-over: cigarette gap in the pinned window %.2f cm (must be under 2); gap by time (s:cm) %s"
          % (100 * worst, " ".join(lines)))
    print("  at %.1f s: wrists %.1f cm apart, nearest hand points %.1f cm, the men's hips %.2f m apart"
          % (HAND_T, 100 * wr, 100 * near, body))
    assert worst < 0.02, "the hands do not meet"


def preview_pair(rg, give, gout, take, folder, times=(0.0, 1.6, 3.0, 4.0, 4.6, 4.9, 5.3, 6.0, 7.4, 8.9)):
    """both men in A's space: seen from the front (top row) and from above (bottom row)"""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    a_all = give + gout[1:]
    fig, axes = plt.subplots(2, len(times), figsize=(2.6 * len(times), 8.0))
    for c, t in enumerate(times):
        i = int(round(t * FPS))
        pa = a_all[min(i, len(a_all) - 1)]
        pb = take[min(i, len(take) - 1)]
        qa = rg.points(pa)
        qb = {k: to_a(v) for k, v in rg.points(pb).items()}
        ca = cig(rg, pa) if t < HAND_T else [to_a(v) for v in cig(rg, pb)]
        for r, (h, v, sh, sv) in enumerate(((0, 1, -1.0, 1.0), (0, 2, -1.0, 1.0))):
            ax = axes[r][c]
            for q, col in ((qa, "tab:blue"), (qb, "tab:red")):
                for a, b in LIMBS:
                    ax.plot([sh * q[a][h], sh * q[b][h]], [sv * q[a][v], sv * q[b][v]], color=col,
                            lw=2.4 if a[0] == "l" or b[0] == "l" else 1.2)
            ax.plot([sh * ca[0][h], sh * ca[1][h]], [sv * ca[0][v], sv * ca[1][v]], color="orange", lw=3)
            ax.set_aspect("equal")
            ax.set_xlim(-1.35, 0.6)
            ax.set_ylim((-0.05, 2.05) if r == 0 else (0.75, -1.0))
            ax.set_xticks([])
            ax.set_yticks([])
            ax.set_title("%.1f s %s" % (t, "front" if r == 0 else "from above (front is up)"), fontsize=8)
    fig.suptitle("hand-off: A blue, B red, left arms thick, cigarette orange (front view: as a camera in front sees them)")
    fig.tight_layout()
    os.makedirs(folder, exist_ok=True)
    fig.savefig(os.path.join(folder, "ud_handoff.png"), dpi=70)
    plt.close(fig)


CLIPS = [("ud_smoke_in", smoke_in), ("ud_smoke_loop", smoke_loop), ("ud_smoke_loop_b", smoke_loop_b),
         ("ud_smoke_out", smoke_out),
         ("ud_signal_up", signal_up),
         ("ud_give_smoke", give_smoke), ("ud_give_smoke_out", give_smoke_out), ("ud_take_smoke", take_smoke)]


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
    # a stall: every tracked point nearly still for a moment in the middle of a clip reads as a robot's stop
    mv = [max(float(np.linalg.norm(b[k] - a[k])) for k in ("lhand_tip", "phand_tip", "head_top", "lloket", "bricho"))
          for a, b in zip(pts, pts[1:])]
    run = best = 0
    for v in mv[4:-4]:
        run = run + 1 if v < 0.0003 else 0
        best = max(best, run)
    print(f"  longest stall {best / FPS:.2f} s (frames in a row with every point under 0.3 mm)")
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


# Where the whole man stands in the written clips, against the rig's own space. Measured in game by laying the end
# of the way out over the stock Stand (red and cyan overlay, front and side): UD's clips stood about 2 cm to his
# right and 2 cm forward of it, feet and all, and the hand-over showed that as a slide. The signs were found by
# trial in game (the first try, +x +z, doubled the gap).
ORIGIN = np.array([-0.02, 0.0, -0.01])


def man_frame(v, direction=False):
    """RTM space -> the unit's own frame [right, forward, up] (what the fx script turns by getDir)"""
    if not direction:
        v = np.asarray(v, dtype=float) + ORIGIN
    return [round(-float(v[0]), 3), round(-float(v[2]), 3), round(float(v[1]), 3)]


def fx_table(rg, clips, path, fps=30):   # crew h4-sharedcig: was 15, half the clip keys: up to 3 cm off the hand on fast moves
    """smoke_tab.sqf: per smoke clip the cigarette's filter end, lit end, the mouth and the way the face points, in
    the unit's frame, `fps` samples a second (the script blends between samples); then ember hot from, to, breath
    out at (seconds, -1 for none) and whether the clip loops."""
    rows = []
    for clip in clips:
        move, (seq, T), fxt = clip[:3]
        loops = clip[3] if len(clip) > 3 else bool(fxt)
        n = int(round(T * fps)) + 1
        F, E, M, D = [], [], [], []
        for i in range(n):
            p = seq[min(len(seq) - 1, int(round(i * (len(seq) - 1) / (n - 1))))]
            f, e = cig(rg, p)
            q = rg.points(p)
            F.append(man_frame(f))
            E.append(man_frame(e))
            M.append(man_frame(q["mouth"] - 0.015 * unit3(q["nose"] - q["hlava"]) + 0.003 * R.UP))
            D.append(man_frame(unit3((q["nose"] - q["hlava"]) * np.array([1.0, 0.0, 1.0])), True))
        hot0, hot1, puff = fxt if fxt else (-1, -1, -1)
        # an array literal over 256 items is a script error in the engine: write long ones as sums of 200
        F, E, M, D = ["(" + " + ".join(str(v[j:j + 200]) for j in range(0, len(v), 200)) + ")" for v in (F, E, M, D)]
        rows.append('["%s", %g, %d, %s, %s, %s, %s, %g, %g, %g, %s]'
                    % (move, T, fps, F, E, M, D, hot0, hot1, puff, "true" if loops else "false"))
    with open(path, "w", newline="\n") as f:
        f.write('comment "written by gen_udanim.py: cigarette and mouth points for the smoke clips";\n')
        # one file per move, so no single expression gets long (the 30 a second table is 112 KB)
        f.write("UDSMOKE_TAB = [];\n")
        for i, r in enumerate(rows):
            with open(path.replace(".sqf", "_%d.sqf" % i), "w", newline="\n") as g:
                g.write("UDSMOKE_TAB set [%d, %s];\n" % (i, r))
            f.write('call compile loadFile "\\udanim\\smoke_tab_%d.sqf";\n' % i)
        f.write('comment "the hand-off: the place of B in the frame of A [metres to the right of A, metres forward, '
                'degrees B is turned to his right of the heading of A], the second the cigarette changes hands, the '
                'window (from, to) in which both hands hold it";\n')
        f.write("UDHANDOFF = [%g, %g, %g, %g, %g, %g];\n" % (PAIR + (HAND_T,) + HAND_PIN))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--joints", default=DEF_JOINTS)
    ap.add_argument("--out", default=DEF_OUT)
    ap.add_argument("--preview", default="")
    a = ap.parse_args()
    rg = R.Rig(R.load_joints(a.joints))
    rg.origin = ORIGIN
    os.makedirs(a.out, exist_ok=True)
    for name, fn in CLIPS:
        seq, T = fn(rg)
        rg.write(os.path.join(a.out, name + ".rtm"), seq)
        check(rg, name, seq, T)
        if a.preview:
            preview(rg, name, seq, T, a.preview)
    check_pair(rg, give_smoke(rg)[0], take_smoke(rg)[0])
    if a.preview:
        preview_pair(rg, give_smoke(rg)[0], give_smoke_out(rg)[0], take_smoke(rg)[0], a.preview)
    fx_table(rg, [("udsmokein", smoke_in(rg), None), ("udsmokein2", smoke_in(rg), None),
                  ("udsmoke", smoke_loop(rg), LOOP_A_FX), ("udsmoke2", smoke_loop_b(rg), LOOP_B_FX),
                  ("udsmokeout", smoke_out(rg), None),
                  ("udgivesmoke", give_smoke(rg), GIVE_FX, False), ("udtakesmoke", take_smoke(rg), TAKE_FX, False)],
             os.path.join(a.out, "smoke_tab.sqf"))


if __name__ == "__main__":
    main()
