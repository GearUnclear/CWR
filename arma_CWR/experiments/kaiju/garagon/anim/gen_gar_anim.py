"""Garagon animation generator: a model's joint file in, every clip out.

  python gen_gar_anim.py --rest <dedushka_rest.json> --out <dir> [--depth 6] [--addon uddedushka]

The suit-actor set: a man in a heavy 1960s rubber kaiju suit, slow and
weighty. Same CLI and same output layout as Dedushka's generator
(integration\\addon\\gen_ded_anim.py), so the shared move names (DedIdle,
DedWalk, ...) and the kj\\ script set work unchanged, plus Garagon's extra
clips:

  ded_<clip>.rtm            the 14 shared clips (same file names as Dedushka's)
  gar_tailsweep.rtm         GarTailSweep: the tail swung round in a wide low arc
  ded_anim_gen.hpp          #defines the moves class needs (seconds, turn rate)
  gar_moves_extra.hpp       the extra moves (GarTailSweep) for CfgMovesGaragon >> States
  ded_anim_timing.json      every clip: seconds, step, events with positions
  ded_anim_timing.sqf       the same for mission scripts (KJ_anim* globals, plus KJ_animGar*)
  FOOTFALLS.md              the footfall and event table, readable
  ded_anim_report.txt       the offline checks (slide, reach, speeds, key steps, tail, the fall)

The rig, the key builder, the planted-foot slide check and the file writers
are Dedushka's (imported from integration\\addon, never edited here). The
clips are Garagon's own. Plain Python with numpy; nothing Bohemia-derived.

Clip paths in the timing table and the extra hpp use the shared placeholder
prefix \\uddedushka\\anim\\ (as gen_ded_anim.py does) so the integration build's
rewrite to the creature's own clip folder applies unchanged; --addon changes it.

The build stops (exit 1) if an offline check fails.
"""
import argparse
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
INT_ADDON = os.path.normpath(os.path.join(HERE, "..", "..", "integration", "addon"))
sys.path.insert(0, INT_ADDON)
import gen_ded_anim as G  # noqa: E402  (Dedushka's generator: keys, checks, writers; also puts rtm_io on the path)
import ded_rig as R  # noqa: E402
import rtm_io  # noqa: E402
from ded_rig import add, mix, pulse, ramp, smooth, smoother  # noqa: E402

TAU = 2.0 * math.pi
SIDES = R.SIDES

# Fix round 2 (2026-11-26): clip families live in their own modules beside this file, so two people
# can work at once. Each may define defaults(rig) -> {tuning}, clips(ctx) -> [clip dicts] (a clip
# with an existing move name replaces it), hpp_defines(timing, prefix) -> [lines],
# hpp_states(timing, prefix) -> {move: [lines]} (replaces this file's block for that move or adds
# one), sqf_lines(timing, prof, holds) -> [lines], and check(ctx, clip, keys, report, failures).
sys.path.insert(0, HERE)
import gar_gait  # noqa: E402  (walk, turns, walk start and stop: the feet)
import gar_acts  # noqa: E402  (idle, beat, wind-up, holds, the end roar and the closing hold)
MODULES = (gar_gait, gar_acts)


def _mod(name):
    return [getattr(m, name) for m in MODULES if hasattr(m, name)]


# ===========================================================================
# The rig: Dedushka's, with Garagon's contract points.
# ===========================================================================
class GarRig(R.Rig):
    """Dedushka's rig plus the Garagon contract: the breath leaves the MOUTH (so `furnace`, which
    the shared beam timing reads, rides with the head), the weak spot is the `throat` (in the neck),
    and the tail tip is a named point for the tail sweep."""

    def __init__(self, rest):
        super().__init__(rest)
        pts = {k.lower(): R.vec(v) for k, v in (rest.get("points") or {}).items()}
        piv = self.piv
        # contract: furnace = mouth, in hlava
        self.points["furnace"] = pts.get("furnace", self.points["mouth"])
        # the throat: under the jaw, between the neck joint and the mouth
        self.points["throat"] = pts.get("throat", piv["krk"] + 0.6 * (self.points["mouth"] - piv["krk"])
                                        - np.array([0.0, 0.08 * self.height, 0.0]))
        tails = [b for b in ("ded_tail1", "ded_tail2", "ded_tail3") if self.has[b]]
        self.tail_bone = tails[-1] if tails else "bricho"
        if "tail_tip" in pts:
            self.points["tail_tip"] = pts["tail_tip"]
        elif len(tails) >= 2:
            self.points["tail_tip"] = piv[tails[-1]] + (piv[tails[-1]] - piv[tails[-2]])
        else:
            self.points["tail_tip"] = self.root + np.array([0.0, -0.5 * self.root[1], 0.3 * self.height])
        self.owner_of = {"furnace": "hlava", "mouth": "hlava", "head_top": "hlava", "throat": "krk",
                         "tail_tip": self.tail_bone}

    def point(self, mats, name):
        if name in self.owner_of:
            return R.apply(mats[self.owner_of[name]], self.points[name])
        return super().point(mats, name)


def load_rig(path):
    with open(path, encoding="utf-8") as fh:
        return GarRig(json.load(fh))


# ===========================================================================
# TUNING. Everything that sets the feel is in this block. A joint file may
# override any of it under its "anim" key (the same names). Dedushka's
# finishing keys are accepted too (the shared carriage ones are used).
# ===========================================================================
def default_profile(rig):
    hand_y = min(float(rig.points["hand_l"][1]), float(rig.points["hand_p"][1]))
    return {
        # Carriage (fix round 2026-11-23: the sheet's compact UPRIGHT suit stance, not a bear's hunch).
        # trunk_lean: the pelvis-to-neck-base line is tipped back to lean this far forward of plumb at
        # most (a sculpt already more upright is left alone); the neck gives neck_take of that back as a
        # forward jut, the head the rest, so the face keeps its level. stand_reach: the legs are
        # straightened to at least this share of full reach (the sculpt's crouch is deep, 0.78 on 3c).
        "hunch": 0.0,
        "trunk_lean": 4.0,
        "neck_take": 0.40,
        "stand_reach": 0.87,
        "knee_flex": 0.90,          # knees always bent: leg length in the stance as a share of full reach
        "arm_fwd": 4.0,             # arms carried this many degrees further forward than the sculpt
        "arm_stiff": 0.45,          # share of the trunk's bow and roll the arms follow (a suit arm is stiff)
        "jaw_rest": -5.0,           # the mouth hangs a little open
        # Walk: the suit-actor gait. One cycle is two steps.
        "walk_secs": 5.8,
        "stride": 0.64,             # metres per cycle as a share of leg length (short steps)
        "duty": 0.66,               # share of the cycle each foot is down
        "foot_lift": 0.090,         # swing height as a share of leg length (low: 1.3 m on 14.5 m legs; 0.06 shuffled)
        "foot_drop": 0.035,         # the last straight drop onto the ground
        "foot_wide": 0.030,         # the swinging foot goes round the standing one, share of leg length
        "sway": 0.24,               # sideways weight shift as a share of the foot spacing (his feet are wide: 20 m)
        "sway_dwell": 0.75,         # < 1: the weight sits over each foot, then is carried across
        "roll": -2.5,               # degrees the pelvis tilts down over the standing leg (the hip roll). Negative:
                                    # the swinging side drops, so the stiff standing leg can stay straight while
                                    # the wide-set swinging foot still reaches the ground (his feet are 20 m apart)
        "hip_yaw": 6.0,             # degrees the pelvis turns to carry the stepping leg's hip forward
        "chest_roll": 10.0,         # degrees the chest tilts on top of that: the shoulders rock the body over the
                                    # standing leg (net lean of the shoulders: roll + chest_roll)
        "shoulder_lead": 0.04,      # share of a cycle the shoulders' rock runs AHEAD of the hips (they lead)
        "head_level": 0.50,         # share of the trunk tilt the head takes back out
        "body_lag": 0.020,          # the trunk hangs back at each footfall, share of leg length
        "plant_reach": 0.985,       # ...and this straight as it plants (eases to stance_reach by 30% of the stance)
        "stance_reach": 0.955,      # stiff-kneed plant: the planted leg is this share of full reach (nearly
                                    # straight) from contact through the stance; the pelvis vaults over it
        "bob": 0.0,                 # extra pelvis rise over the standing leg (the stiff leg gives the vault)
        "shock": 0.010,             # the pelvis gives at each footfall, share of leg length (small: stiff knee)
        "shock_secs": 0.50,         # seconds from a footfall to the pelvis at its lowest (the nod follows, scaled)
        "jolt": 2.6,                # degrees the chest drops forward after each footfall (the weight landing)
        "head_bob": 6.5,            # degrees the head nods down after each footfall, then comes back up
        "arm_swing": 4.0,           # degrees the arms swing, late and opposite to the legs
        "tail_swing": 7.0,          # degrees at the tail root it sways against the hips (turns and idle)
        "tail_walk_drag": 0.20,     # metres: in the walk the tail's underside is drooped to this (it drags);
                                    # with no mesh, the tail tip point is held this high
        "tail_tip_follow": 0.45,    # walking, the tail tip goes this share of the hips' side-to-side...
        "tail_tip_lag": 0.14,       # ...this share of a cycle behind them (it drags and lags)
        "tail_floor": 0.5,          # metres: the tail tip point is lifted to stay at least this high
        "tail_drag": 0.4,           # metres: with the real mesh, the tail is drooped until its underside is this high
                                    # in the normal carriage (None: as sculpted)
        "heel_off": 6.0,            # degrees the heel peels off before toe-off (flat-footed)
        "walk_slowest": 0.6,
        "walk_blend": 1.0,
        # Turn on the spot. turn_rate is the engine's turnSpeed for the turn moves.
        "turn_rate": 0.14,          # rad/s
        "turn_secs": 6.4,
        "walk_turn_rate": 0.04,
        "idle_turn_rate": 0.025,
        # Durations, seconds.
        "idle_secs": 10.5, "dormant_secs": 16.0, "roar_secs": 8.5,
        "rise_secs": 6.0, "hold_secs": 2.4, "lower_secs": 6.5,
        "stomp_secs": 7.5, "swat_secs": 7.5, "flinch_secs": 3.8, "die_secs": 6.5, "tailsweep_secs": 7.5,
        "beat_secs": 8.5,           # GarBeat: plant, roar, head sweep left to right, chest heave
        # The breath (fix round): he leans IN toward what he burns, mouth wide; the beam holds aim left and right.
        "fire_lean": 10.0,          # degrees the trunk bows forward into the breath
        "fire_reach": 0.05,         # the pelvis comes forward this share of leg length
        "fire_down": 9.0,           # degrees the muzzle (head joint to mouth) points below level
        "fire_jaw": -38.0,          # jaw in the breath (negative opens)
        "aim_yaw": 18.0,            # GarBeamHoldL / R: degrees the muzzle turns left / right of the centre hold
        "aim_lean": 0.06,           # the weight shifts this share of the foot spacing toward the aim side
        "idle_breath": 1.6,         # the idle's breaths (1 = the round 3 depth)
        "rise_heave": 2.4,          # the chest heaves of DedBeamRise (round 3: 1.6)
        "stomp_foot": "p", "stomp_reach": 0.30, "stomp_height": 0.48,
        "swat_arm": "p",
        "tail_sweep_to": "p",       # the tail goes round to this side (p = his right)
        "flinch_foot": "p",         # the foot that staggers back
        "fall_side": "p",           # he topples to this side
        "fall_back": 25.0,          # degrees of the topple that go backwards rather than sideways
        "fall_prone": 35.0,         # degrees he rolls on towards his belly as he lands (the fins stay up)
        "hand_clearance": 0.012 * rig.height if hand_y < 0.05 * rig.height else None,
        "key_step_max": 12.0,
        # Shared carriage settings (Dedushka's names; the shared arms() reads them).
        "arm_out_l": 3.0, "arm_out_p": 3.0, "tail_lift": 0.0, "tail_sway": 1.0, "hang_swing": 1.0,
        # Accepted for joint files written for Dedushka's generator; not used here.
        "arm_back": 0.0, "tail_whip": 0.0, "toe_droop": 0.0, "tall": 0.0, "tall_arch": 0.0,
        "tall_arm_swing": 0.0, "tall_arm_out": 0.0, "fall_crumple": 0, "fall_depth": None,
        "pelvis_back": 0.0,
    }


# ===========================================================================
# Poses
# ===========================================================================
def stiff(pose, k):
    """A suit arm is stiff: it follows a share k of the trunk's bow and roll instead of hanging plumb
    (the shared arms() takes the trunk's bow and roll out of the arms)."""
    t_pitch = pose.get("root.pitch", 0.0) + pose.get("zebra.pitch", 0.0) + pose.get("hrudnik.pitch", 0.0)
    t_roll = pose.get("root.roll", 0.0) + pose.get("zebra.roll", 0.0) + pose.get("hrudnik.roll", 0.0)
    out = dict(pose)
    for s, sign in (("l", -1.0), ("p", 1.0)):
        out[s + "arm.swing"] = out.get(s + "arm.swing", 0.0) + k * t_pitch
        out[s + "arm.out"] = out.get(s + "arm.out", 0.0) + sign * k * t_roll
    return out


def stand_ratio(rig, pose, feet=SIDES):
    """The longest leg of `feet` (hip to ankle, at the foot targets the pose asks for) as a share of its
    full reach. Arm channels do not move the hips, so the pose needs no arms()."""
    trunk, _r = rig._trunk(pose)
    worst = 0.0
    for s in feet:
        leg = rig.legs[s]
        m_foot, _mt, _yaw = rig._foot(pose, s)
        d = float(np.linalg.norm(R.apply(m_foot, leg["ankle"]) - R.apply(trunk[s + "zadek"], leg["hip"])))
        worst = max(worst, d / (leg["l1"] + leg["l2"]))
    return worst


def solve_height(rig, pose, target, feet=SIDES):
    """root.y that puts the longest of `feet`'s legs at `target` of full reach (the pelvis rises or sinks).
    target may be a dict {side: share}: then each leg has its own limit and the tightest one rules."""
    lo, hi = -0.45 * rig.leg_len, 0.45 * rig.leg_len
    p = dict(pose)
    tg = target if isinstance(target, dict) else {s: target for s in feet}
    for _ in range(36):
        mid = 0.5 * (lo + hi)
        p["root.y"] = mid
        if any(stand_ratio(rig, p, (s,)) > tg[s] for s in tg):
            hi = mid
        else:
            lo = mid
    return 0.5 * (lo + hi)


def stiff_targets(prof, p, land, duty):
    """Per leg, the share of full reach the pelvis may stretch it to: stance_reach while the foot is down
    (a stiff, nearly straight leg), easing to almost full reach in the middle of its swing (so the lifted
    leg does not hold the pelvis down) and back to stance_reach as it lands, without a jump."""
    out = {}
    sr, pl = prof["stance_reach"], prof["plant_reach"]
    for s in SIDES:
        kind, u = G._gait(p, land[s], duty)
        if kind == "stance":
            # straightest as it plants (the stiff-kneed plant), settling to stance_reach by 30% of the stance
            out[s] = sr + (pl - sr) * (1.0 - smooth(u / 0.3))
        else:
            # lifted: free to almost full reach; over the last 30% of the swing back to the planting reach
            out[s] = sr + (0.995 - sr) * smooth(u / 0.3) + (pl - 0.995) * smooth((u - 0.7) / 0.3)
    return out


def neutral_pose(rig, prof):
    """N: his normal carriage, a heavy suit standing: knees bent, arms forward and down, head low and level."""
    b = prof["hunch"]
    # Upright: tip the trunk back about the pelvis until the pelvis-to-neck-base line leans trunk_lean
    # forward (no change when the sculpt is already that upright); the neck juts forward with part of
    # it and the head takes the rest back out, so the face looks where it looked.
    u = max(0.0, rig.spine_lean_deg() - prof["trunk_lean"])
    nk = prof["neck_take"]
    n = {
        "root.pitch": 0.70 * u,
        "zebra.pitch": -0.30 * b + 0.15 * u, "hrudnik.pitch": -0.35 * b + 0.15 * u,
        "krk.pitch": -0.35 * b - nk * u, "hlava.pitch": 0.9 * b - (1.0 - nk) * u,
        "larm.swing": prof["arm_fwd"], "parm.swing": prof["arm_fwd"], "lloket.pitch": 8.0, "ploket.pitch": 8.0,
        "lruka.pitch": 5.0, "pruka.pitch": 5.0, "ded_jaw.pitch": prof["jaw_rest"],
    }
    # Legs: straightened to stand_reach when the sculpt crouches deeper, never past knee_flex.
    target = min(max(stand_ratio(rig, dict(n, **{"root.y": 0.0})), prof["stand_reach"]), prof["knee_flex"])
    n["root.y"] = solve_height(rig, n, target)
    # The tail drags: with the real mesh, droop it from the root until its underside is tail_drag metres
    # up in the normal carriage (the suit's tail lies on the ground behind him).
    if MESH is not None and len(MESH.tail_ids) and prof.get("tail_drag") is not None and rig.has["ded_tail1"]:
        def tail_y(d):
            p = dict(n)
            p["ded_tail1.pitch"], p["ded_tail2.pitch"], p["ded_tail3.pitch"] = d, 0.5 * d, 0.3 * d
            trunk, _r = rig._trunk(G.arms(stiff(p, prof["arm_stiff"])))
            return MESH.tail_low(trunk)
        lo, hi = -40.0, 40.0                 # positive pitch swings a hanging part forward: the tail goes down
        if tail_y(lo) >= prof["tail_drag"] >= tail_y(hi):
            for _ in range(40):
                mid = 0.5 * (lo + hi)
                if tail_y(mid) > prof["tail_drag"]:
                    lo = mid
                else:
                    hi = mid
            d = 0.5 * (lo + hi)
            n["ded_tail1.pitch"], n["ded_tail2.pitch"], n["ded_tail3.pitch"] = d, 0.5 * d, 0.3 * d
    return n


def muzzle(rig, mats):
    """(yaw, pitch) in degrees of the line from the head joint to the mouth: where the breath points.
    Yaw + = his left; pitch + = up."""
    a = R.apply(mats["hlava"], rig.piv["hlava"])
    m = rig.point(mats, "mouth")
    d = m - a
    return math.degrees(math.atan2(float(d[0]), -float(d[2]))), math.degrees(math.atan2(float(d[1]), math.hypot(float(d[0]), float(d[2]))))


def _eval(rig, prof, pose):
    return rig.evaluate(G.arms(stiff(pose, prof["arm_stiff"])))[0]


def fire_pose(rig, prof, n, aim=0.0, mouth_y=None):
    """F: the breath. He leans IN toward what he burns: the trunk bowed forward and the pelvis pushed after
    it, braced low, the neck stretched out, the head levelled on the target (the muzzle fire_down below
    level) and the jaw wide. aim (degrees, + = his left) turns the muzzle that far, spread from the hips
    up to the head, with the weight shifted toward that side; mouth_y holds the mouth at that height
    (the centre hold's), so the beam's root does not jump as the BREATH lane blends left, centre, right."""
    leg = rig.leg_len
    lean = prof["fire_lean"]
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    f = dict(n)
    f.update({
        "root.y": n.get("root.y", 0.0) - 0.035 * leg, "root.z": n.get("root.z", 0.0) - prof["fire_reach"] * leg,
        "root.pitch": n.get("root.pitch", 0.0) - 0.40 * lean,
        "zebra.pitch": n["zebra.pitch"] - 0.25 * lean, "hrudnik.pitch": n["hrudnik.pitch"] - 0.35 * lean,
        "krk.pitch": n["krk.pitch"] - 10.0, "krk.yaw": 0.0,
        "ded_jaw.pitch": prof["fire_jaw"],
        "larm.swing": n["larm.swing"] + 14.0, "parm.swing": n["parm.swing"] + 14.0,
        "larm.out": 18.0, "parm.out": 18.0, "lloket.pitch": 30.0, "ploket.pitch": 30.0,
        "lruka.pitch": -16.0, "pruka.pitch": -16.0,
        "lrameno.roll": 3.0, "prameno.roll": -3.0, "lrameno.yaw": -4.0, "prameno.yaw": 4.0,
        "ded_tail1.pitch": n.get("ded_tail1.pitch", 0.0) - 3.0, "ded_tail2.pitch": n.get("ded_tail2.pitch", 0.0) + 3.0,
        "ded_tail3.pitch": n.get("ded_tail3.pitch", 0.0) + 4.0,
    })
    if aim:
        f = add(f, {"root.yaw": 0.15 * aim, "zebra.yaw": 0.15 * aim, "hrudnik.yaw": 0.22 * aim, "krk.yaw": 0.22 * aim,
                    "hlava.yaw": 0.26 * aim,
                    # lean into it: the weight goes over the foot on that side and the chest tips toward it
                    "root.x": prof["aim_lean"] * spacing * (1.0 if aim > 0 else -1.0),
                    "hrudnik.roll": 0.12 * aim, "zebra.roll": 0.06 * aim, "hlava.roll": -0.14 * aim,
                    # the arm on the aim side comes forward, the far one back (braced into the turn)
                    "larm.swing": 0.25 * aim, "parm.swing": -0.25 * aim,
                    # the tail swings out the other way
                    "ded_tail1.yaw": 0.3 * aim, "ded_tail2.yaw": 0.3 * aim, "ded_tail3.yaw": 0.3 * aim})
    f["hlava.pitch"] = n["hlava.pitch"]
    for _ in range(6):
        mats = _eval(rig, prof, f)
        if aim:
            # the yaw shares give about aim at the muzzle; trim the head's own yaw to land it exactly
            f["hlava.yaw"] += aim - muzzle(rig, mats)[0]
        f["hlava.pitch"] += -prof["fire_down"] - muzzle(rig, mats)[1]
        if mouth_y is not None:
            f["root.y"] += mouth_y - float(rig.point(_eval(rig, prof, f), "mouth")[1])
    return f


def charge_pose(rig, prof, n):
    """C: the breath building. Wide and low, head drawn back and down, chest swelling, shoulders hunched."""
    leg = rig.leg_len
    c = dict(n)
    c.update({
        "root.y": n.get("root.y", 0.0) - 0.05 * leg, "root.z": 0.015 * leg,
        "zebra.pitch": n["zebra.pitch"] + 3.0, "hrudnik.pitch": n["hrudnik.pitch"] + 6.0,
        "krk.pitch": n["krk.pitch"] + 10.0, "hlava.pitch": n["hlava.pitch"] - 16.0,
        "ded_jaw.pitch": -1.0,
        "lrameno.roll": -9.0, "prameno.roll": 9.0, "lrameno.yaw": -4.0, "prameno.yaw": 4.0,
        "larm.swing": n["larm.swing"] + 4.0, "parm.swing": n["parm.swing"] + 4.0,
        "larm.out": 6.0, "parm.out": 6.0, "lloket.pitch": 30.0, "ploket.pitch": 30.0,
        "lruka.pitch": 14.0, "pruka.pitch": 14.0,
        "ded_tail1.pitch": n.get("ded_tail1.pitch", 0.0) + 3.0, "ded_tail2.pitch": n.get("ded_tail2.pitch", 0.0) - 2.0,
    })
    return c


def breath(w, amount=1.0):
    """One breath, w in -1..1 (positive = in): the chest and the shoulders rise."""
    a = amount
    return {"hrudnik.pitch": 1.8 * a * w, "zebra.pitch": 0.7 * a * w, "krk.pitch": -0.7 * a * w,
            "hlava.pitch": -0.9 * a * w, "lrameno.roll": -2.6 * a * w, "prameno.roll": 2.6 * a * w,
            "larm.swing": -0.6 * a * w, "parm.swing": -0.6 * a * w}


def flat(c, e):
    """A sinusoid flattened at its peaks (e < 1): the weight dwells, then is carried across.

    tanh(k c) / tanh(k), k = 3.5 (1 - e): flat at the peaks, and a FINITE slope where it crosses zero
    (k / tanh(k) times the sinusoid's, 1.6 at e = 0.55). The first version, |c| ** e, has an infinite
    slope at the crossing: on the round 3 joints it snapped the head 3 m across in one key (23 m/s)."""
    k = 3.5 * (1.0 - e)
    if k < 1e-3:
        return c
    return math.tanh(k * c) / math.tanh(k)


# ===========================================================================
# Clips. Each returns a dict: move, file, secs, looped, keys, fn(p), events.
# fn(p) gives the pose at phase p in 0..1, BEFORE stiff() and arms() (build() applies them).
# ===========================================================================
def clip_idle(rig, prof, n):
    leg = rig.leg_len
    secs = prof["idle_secs"]

    def fn(p):
        t = p * secs
        br = math.sin(3.0 * TAU * p)                     # three heavy breaths per loop
        sw = math.sin(TAU * p)                           # one slow weight shift
        lagged = math.sin(TAU * p - 0.6)
        pose = add(n, breath(br, prof["idle_breath"]))
        pose["root.y"] = n.get("root.y", 0.0) + 0.0025 * prof["idle_breath"] * leg * br - 0.004 * leg * sw * sw
        # small head turns, held: he looks left, back, right, back
        look = 7.0 * (ramp(t, 1.2, 2.6) - ramp(t, 4.0, 5.2)) - 6.0 * (ramp(t, 6.0, 7.2) - ramp(t, 8.6, 9.9))
        twitch = 0.0
        for t0 in (2.1, 7.6):                            # the tail tip twitches twice
            twitch += pulse(t - t0, 0.18) - 0.6 * pulse(t - t0 - 0.35, 0.22)
        pose = add(pose, {
            "root.x": 0.022 * leg * sw, "root.roll": 0.9 * sw, "hrudnik.roll": 1.2 * lagged,
            "hlava.roll": -0.8 * lagged, "root.yaw": 0.6 * sw,
            "hlava.yaw": 0.65 * look, "krk.yaw": 0.35 * look, "hrudnik.yaw": 0.12 * look,
            "lruka.pitch": 1.5 * lagged, "pruka.pitch": -1.5 * lagged,
            "ded_tail1.yaw": -2.0 * sw, "ded_tail2.yaw": -3.0 * lagged, "ded_tail3.yaw": -4.0 * lagged + 9.0 * twitch,
            "ded_jaw.pitch": -1.5 * max(0.0, br),
        })
        return pose
    return {"move": "DedIdle", "file": "ded_idle", "secs": secs, "looped": True, "keys": 34, "fn": fn,
            "events": [("breath_in", 1.0 / 12.0, "throat"), ("breath_in", 5.0 / 12.0, "throat"),
                       ("breath_in", 9.0 / 12.0, "throat")]}


def clip_dormant(rig, prof, n):
    leg = rig.leg_len
    d = add(n, {"zebra.pitch": -4.0, "hrudnik.pitch": -5.0, "krk.pitch": -10.0, "hlava.pitch": -12.0,
                "root.y": -0.03 * leg, "ded_jaw.pitch": 3.0, "lloket.pitch": -3.0, "ploket.pitch": -3.0,
                "larm.swing": -2.0, "parm.swing": -2.0, "ded_tail1.pitch": 3.0, "ded_tail2.pitch": 2.0})

    def fn(p):
        br = math.sin(2.0 * TAU * p)
        pose = add(d, breath(br, 0.35))
        pose["root.y"] = d["root.y"] + 0.0006 * leg * br
        return pose
    return {"move": "DedDormant", "file": "ded_dormant", "secs": prof["dormant_secs"], "looped": True,
            "keys": 14, "fn": fn, "events": []}


def tail_follow(rig, pose, tip_x):
    """Turn the tail (yaw, spread down its bones) so its tip sits tip_x metres to his left (+x) of the body's
    centre line, whatever the pelvis does (its sway, roll and turn are taken out). Replaces tail yaw."""
    if not rig.has["ded_tail1"]:
        return pose
    root, tip = rig.piv["ded_tail1"], rig.points["tail_tip"]
    lt = max(1.0, math.hypot(float(tip[0] - root[0]), float(tip[2] - root[2])))
    want = float(tip[0]) + tip_x                 # the sculpted tip may sit off the centre line: keep its offset
    out = dict(pose)
    total = 0.0                                  # + = the tip to his right (-x)
    for _ in range(5):
        for b, share in (("ded_tail1", 0.40), ("ded_tail2", 0.33), ("ded_tail3", 0.27)):
            out[b + ".yaw"] = share * total
        trunk, _r = rig._trunk(out)
        err = float(R.apply(trunk[rig.tail_bone], tip)[0]) - want
        if abs(err) < 0.02:
            break
        total = max(-35.0, min(35.0, total + math.degrees(err / lt)))
    return out


def tail_hang(rig, pose, height, span=30.0):
    """Droop (or lift) the tail from its root, with some bend down its length, until its underside (the
    mesh) or its tip point (no mesh) is `height` metres up in this pose: a tail that drags on the ground."""
    if not rig.has["ded_tail1"]:
        return pose
    base = {b: pose.get(b + ".pitch", 0.0) for b in ("ded_tail1", "ded_tail2", "ded_tail3")}

    def trial(d):
        p = dict(pose)
        p["ded_tail1.pitch"] = base["ded_tail1"] + d
        p["ded_tail2.pitch"] = base["ded_tail2"] + 0.5 * d
        p["ded_tail3.pitch"] = base["ded_tail3"] + 0.3 * d
        return p

    def low(p):
        trunk, _r = rig._trunk(p)
        if MESH is not None and len(MESH.tail_ids):
            return MESH.tail_low(trunk)
        return float(R.apply(trunk[rig.tail_bone], rig.points["tail_tip"])[1])
    lo, hi = -span, span                     # positive pitch swings a hanging part forward: the tail goes down
    if low(trial(lo)) < height:
        return trial(lo)
    if low(trial(hi)) > height:
        return trial(hi)
    for _ in range(26):
        mid = 0.5 * (lo + hi)
        if low(trial(mid)) > height:
            lo = mid
        else:
            hi = mid
    return trial(0.5 * (lo + hi))


def clip_walk(rig, prof, n):
    """The suit-actor gait: short heavy flat steps, the whole body rolled over the standing leg."""
    leg = rig.leg_len
    secs = prof["walk_secs"]
    stride = prof["stride"] * leg
    duty = prof["duty"]
    reach = 0.5 * stride * duty
    land = {"l": (1.0 - 0.5 * duty) % 1.0, "p": (0.5 - 0.5 * duty) % 1.0}
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    lift, drop, wide = prof["foot_lift"] * leg, prof["foot_drop"] * leg, prof["foot_wide"] * leg
    lag = prof["body_lag"] * leg
    e = prof["sway_dwell"]
    # Both feet step about the same fore-aft point, whatever the sculpt: a rest pose with one foot ahead
    # (the stand-in's were 2.05 m apart) otherwise gives a limp, short and long steps (2.6 and 8.5 m in game).
    zc = 0.5 * sum(float(rig.legs[s]["contact"][2]) for s in SIDES)
    centre = {s: zc - float(rig.legs[s]["contact"][2]) for s in SIDES}

    def fn(p):
        pose = dict(n)
        for s in SIDES:
            side = 1.0 if s == "l" else -1.0
            kind, u = G._gait(p, land[s], duty)
            k = s + "foot"
            if kind == "stance":
                fwd = reach - stride * duty * u
                pose[k + ".heel"] = prof["heel_off"] * smooth((u - 0.80) / 0.20)
            else:
                travel, up, hold, _fall = G._swing_profile(u, hover=0.80)
                fwd = -reach + stride * travel - stride * (1.0 - duty) * u
                pose[k + ".y"] = lift * up + drop * hold
                # round the standing leg, out wide, and set down where it started across
                pose[k + ".x"] = side * wide * math.sin(math.pi * travel) ** 2
                pose[k + ".heel"] = prof["heel_off"] * (1.0 - smooth(u / 0.3))
                # the sole stays nearly flat; the toes hang a touch and level out before the drop
                pose[k + ".pitch"] = -4.0 * math.sin(math.pi * min(u / 0.7, 1.0)) ** 2
                pose[k + ".roll"] = side * 3.0 * math.sin(math.pi * travel) ** 2
            pose[k + ".z"] = -fwd + centre[s]
        # The Toho suit walk. The shoulders throw the weight over the stepping side (they lead), the hips
        # roll and swing after them; weight dwells over each foot, then is thrown across.
        sl = prof["shoulder_lead"]
        over = flat(math.cos(TAU * (p - 0.02)), e)                  # the hips: + = over the left foot
        over_ch = flat(math.cos(TAU * (p - 0.02 + sl)), e)          # the shoulders, ahead of the hips
        over_head = flat(math.cos(TAU * (p - 0.02 + sl - 0.10)), e)  # the head rides late on the shoulders
        sway_x = prof["sway"] * spacing * 0.5
        pose["root.x"] = sway_x * over
        pose["root.roll"] = prof["roll"] * over
        pose["zebra.roll"] = 0.35 * prof["chest_roll"] * over_ch
        pose["hrudnik.roll"] = 0.65 * prof["chest_roll"] * over_ch
        pose["hlava.roll"] = -prof["head_level"] * (prof["roll"] + prof["chest_roll"]) * over_head
        # the shoulder over the standing leg drops, the other rides up (the shrugging suit rock)
        pose["lrameno.roll"] = 1.5 * over_ch
        pose["prameno.roll"] = 1.5 * over_ch
        # The hip of the stepping leg swings forward (the hip roll); the chest turns against it, late.
        lead = math.cos(TAU * (p - land["p"]))
        pose["root.yaw"] = prof["hip_yaw"] * lead
        pose["zebra.yaw"] = -0.4 * prof["hip_yaw"] * math.cos(TAU * (p - land["p"] - 0.05))
        pose["hrudnik.yaw"] = -0.7 * prof["hip_yaw"] * math.cos(TAU * (p - land["p"] - 0.09))
        pose["hlava.yaw"] = 0.4 * prof["hip_yaw"] * math.cos(TAU * (p - land["p"] - 0.14))
        # Twice per cycle: hangs back as the foot goes out, then is hauled over it.
        two = 2.0 * TAU * (p - land["p"])
        pose["root.z"] = n.get("root.z", 0.0) + lag * math.cos(two - 0.5)
        pose["zebra.pitch"] = n["zebra.pitch"] - 0.8 * math.cos(two - 1.4)
        pose["hrudnik.pitch"] = n["hrudnik.pitch"] - 1.2 * math.cos(two - 1.7)
        shock = 0.0
        q = prof["shock_secs"] / 0.26          # the shock and everything it sets off, slowed by mass
        j = prof["jolt"]
        for s in SIDES:
            t = ((p - land[s]) % 1.0) * secs                        # seconds since this foot landed
            shock += pulse(t, 0.26 * q)
            # the weight lands: chest, then neck, then the head nods down and comes back up
            pose["zebra.pitch"] -= 0.4 * j * pulse(t - 0.06 * q, 0.26 * q)
            pose["hrudnik.pitch"] -= 0.6 * j * pulse(t - 0.12 * q, 0.28 * q)
            pose["krk.pitch"] = pose.get("krk.pitch", 0.0) - 0.45 * prof["head_bob"] * pulse(t - 0.20 * q, 0.30 * q)
            pose["hlava.pitch"] = pose.get("hlava.pitch", 0.0) - prof["head_bob"] * pulse(t - 0.28 * q, 0.32 * q)
            pose["ded_jaw.pitch"] = pose.get("ded_jaw.pitch", 0.0) - 3.0 * pulse(t - 0.36 * q, 0.30 * q)
            pose["lrameno.roll"] = pose.get("lrameno.roll", 0.0) + 1.5 * pulse(t - 0.16 * q, 0.3 * q)
            pose["prameno.roll"] = pose.get("prameno.roll", 0.0) - 1.5 * pulse(t - 0.16 * q, 0.3 * q)
        # Stiff-kneed plant: the pelvis rides as high as keeps the longer planted leg at stance_reach (all
        # feet count, a lifted one too, so the height runs on without a jump when a foot comes down); the
        # pelvis vaults over each straight leg and sinks between them, and gives a little at each footfall.
        pose["root.y"] = (solve_height(rig, pose, stiff_targets(prof, p, land, duty))
                          + prof["bob"] * leg * math.cos(two - math.pi - 0.3) - prof["shock"] * leg * shock)
        # Arms held forward, swinging a little, late and against the legs.
        a = prof["arm_swing"]
        pose["larm.swing"] = n["larm.swing"] + a * math.cos(TAU * (p - land["p"] - 0.12))
        pose["parm.swing"] = n["parm.swing"] + a * math.cos(TAU * (p - land["l"] - 0.12))
        pose["lloket.pitch"] = n["lloket.pitch"] + 3.0 * math.cos(TAU * (p - land["p"] - 0.2))
        pose["ploket.pitch"] = n["ploket.pitch"] + 3.0 * math.cos(TAU * (p - land["l"] - 0.2))
        pose["lruka.pitch"] = n["lruka.pitch"] + 3.0 * math.cos(TAU * (p - land["p"] - 0.28))
        pose["pruka.pitch"] = n["pruka.pitch"] + 3.0 * math.cos(TAU * (p - land["l"] - 0.28))
        # The tail drags: its tip follows the hips' side-to-side late and short (the ground holds it back),
        # and it is drooped onto the ground.
        tip_x = prof["tail_tip_follow"] * sway_x * flat(math.cos(TAU * (p - 0.02 - prof["tail_tip_lag"])), e)
        pose = tail_hang(rig, tail_follow(rig, pose, tip_x), prof["tail_walk_drag"], 12.0)  # droop it (a little: a big droop curls it under him), aim it again
        return tail_follow(rig, pose, tip_x)
    events = [("foot_r_down", land["p"], "foot_p"), ("foot_l_down", land["l"], "foot_l"),
              ("foot_r_up", (land["p"] + duty) % 1.0, "foot_p"), ("foot_l_up", (land["l"] + duty) % 1.0, "foot_l")]
    return {"move": "DedWalk", "file": "ded_walk", "secs": secs, "looped": True, "keys": 56, "fn": fn,
            "step": (0.0, 0.0, -stride), "events": events, "gait": {"land": land, "duty": duty, "stride": stride}}


def clip_turn(rig, prof, n, direction):
    """Stepping round on the spot with the same rolling weight. direction +1 = left."""
    leg = rig.leg_len
    secs = prof["turn_secs"]
    duty = prof["duty"]
    per_cycle = math.degrees(prof["turn_rate"]) * secs
    half = 0.5 * per_cycle * duty
    inside, outside = ("l", "p") if direction > 0 else ("p", "l")
    land = {inside: (1.0 - 0.5 * duty) % 1.0, outside: (0.5 - 0.5 * duty) % 1.0}
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    lift, drop = 0.05 * leg, 0.025 * leg
    e = prof["sway_dwell"]

    def fn(p):
        pose = dict(n)
        for s in SIDES:
            kind, u = G._gait(p, land[s], duty)
            k = s + "foot"
            if kind == "stance":
                ahead = half - per_cycle * duty * u
                pose[k + ".heel"] = 0.6 * prof["heel_off"] * smooth((u - 0.8) / 0.2)
            else:
                travel, up, hold, _fall = G._swing_profile(u, hover=0.8)
                ahead = -half + per_cycle * travel - per_cycle * (1.0 - duty) * u
                pose[k + ".y"] = lift * up + drop * hold
                pose[k + ".pitch"] = -3.0 * math.sin(math.pi * min(u / 0.7, 1.0)) ** 2
                pose[k + ".heel"] = 0.6 * prof["heel_off"] * (1.0 - smooth(u / 0.3))
            pose[k + ".orbit"] = direction * ahead
        side = 1.0 if inside == "l" else -1.0
        sl = prof["shoulder_lead"]
        over = side * flat(math.cos(TAU * (p - 0.02)), e)        # + = over the left foot
        over_ch = side * flat(math.cos(TAU * (p - 0.02 + sl)), e)
        over_head = side * flat(math.cos(TAU * (p - 0.02 + sl - 0.10)), e)
        sway_x = 0.85 * prof["sway"] * spacing * 0.5
        pose["root.x"] = sway_x * over
        pose["root.roll"] = 0.8 * prof["roll"] * over
        pose["zebra.roll"] = 0.3 * prof["chest_roll"] * over_ch
        pose["hrudnik.roll"] = 0.55 * prof["chest_roll"] * over_ch
        pose["lrameno.roll"] = 1.2 * over_ch
        pose["prameno.roll"] = 1.2 * over_ch
        pose["hlava.roll"] = -prof["head_level"] * (0.8 * prof["roll"] + 0.85 * prof["chest_roll"]) * over_head
        # The head goes first, the chest follows, the arms trail.
        pose["hlava.yaw"] = direction * 8.0
        pose["krk.yaw"] = direction * 3.0
        pose["hrudnik.yaw"] = direction * 3.0
        pose["larm.swing"] = n["larm.swing"] + 2.0 * math.cos(TAU * (p - 0.2))
        pose["parm.swing"] = n["parm.swing"] - 2.0 * math.cos(TAU * (p - 0.2))
        shock = 0.0
        j = prof["jolt"]
        for s in SIDES:
            t = ((p - land[s]) % 1.0) * secs
            q = prof["shock_secs"] / 0.26
            shock += pulse(t, 0.26 * q)
            pose["zebra.pitch"] = pose.get("zebra.pitch", 0.0) - 0.3 * j * pulse(t - 0.06 * q, 0.26 * q)
            pose["hrudnik.pitch"] = pose.get("hrudnik.pitch", 0.0) - 0.5 * j * pulse(t - 0.12 * q, 0.28 * q)
            pose["krk.pitch"] = pose.get("krk.pitch", 0.0) - 0.3 * prof["head_bob"] * pulse(t - 0.2 * q, 0.3 * q)
            pose["hlava.pitch"] = pose.get("hlava.pitch", 0.0) - 0.8 * prof["head_bob"] * pulse(t - 0.28 * q, 0.32 * q)
        # the same stiff-kneed plant as the walk
        pose["root.y"] = solve_height(rig, pose, stiff_targets(prof, p, land, duty)) - 0.8 * prof["shock"] * leg * shock
        # the tail drags round behind him, swung to the outside of the turn and lagging the hips
        tip_x = direction * 0.15 * spacing + 0.4 * sway_x * flat(math.cos(TAU * (p - 0.02 - prof["tail_tip_lag"])), e) * side
        pose = tail_hang(rig, tail_follow(rig, pose, tip_x), prof["tail_walk_drag"], 12.0)  # droop it (a little: a big droop curls it under him), aim it again         # turning left the dragged tip stays out to his left
        return tail_follow(rig, pose, tip_x)
    name = "L" if direction > 0 else "R"
    en = {"l": "l", "p": "r"}
    events = [("foot_%s_down" % en[s], land[s], "foot_" + s) for s in (outside, inside)]
    return {"move": "DedTurn" + name, "file": "ded_turn" + name.lower(), "secs": secs, "looped": True, "keys": 56,
            "fn": fn, "events": events,
            "turn": {"direction": direction, "rate": prof["turn_rate"], "land": land, "duty": duty}}


def clip_roar(rig, prof, n):
    """The classic pose: head thrown up and back, jaw wide, arms out and up, chest out."""
    leg = rig.leg_len
    secs = prof["roar_secs"]
    sc = secs / 8.5
    gather = {"zebra.pitch": -5.0, "hrudnik.pitch": -7.0, "krk.pitch": -8.0, "hlava.pitch": -12.0,
              "root.y": -0.035 * leg, "root.z": 0.012 * leg, "lloket.pitch": 16.0, "ploket.pitch": 16.0,
              "larm.swing": -3.0, "parm.swing": -3.0, "larm.out": -2.0, "parm.out": -2.0, "ded_jaw.pitch": 4.0,
              "lrameno.roll": -4.0, "prameno.roll": 4.0}
    throw = {"zebra.pitch": 5.0, "hrudnik.pitch": 9.0, "krk.pitch": 14.0, "hlava.pitch": 20.0,
             "root.z": -0.04 * leg, "root.y": 0.006 * leg, "root.pitch": -3.0,
             "ded_jaw.pitch": -47.0,          # fix round 2: jaw_rest is now +12 (shut)
             "lrameno.roll": -8.0, "prameno.roll": 8.0, "lrameno.yaw": 6.0, "prameno.yaw": -6.0,
             "larm.out": 56.0, "parm.out": 56.0, "larm.swing": 40.0, "parm.swing": 40.0,
             "lloket.pitch": 58.0, "ploket.pitch": 58.0, "lruka.pitch": -20.0, "pruka.pitch": -20.0,
             "ded_tail1.pitch": -7.0, "ded_tail2.pitch": -4.0}
    sag = {"zebra.pitch": -2.0, "hrudnik.pitch": -3.0, "krk.pitch": -4.0, "hlava.pitch": -6.0, "root.y": -0.012 * leg,
           "lloket.pitch": 4.0, "ploket.pitch": 4.0}

    def fn(p):
        t = p * secs / sc
        w_g = ramp(t, 0.2, 2.0) * (1.0 - ramp(t, 2.1, 3.4))
        w_t = ramp(t, 2.2, 3.8) * (1.0 - ramp(t, 6.4, 8.0))
        spent = ramp(t, 4.4, 6.6)
        w_s = ramp(t, 6.2, 7.3) * (1.0 - ramp(t, 7.3, 8.5))
        pose = add(add(add(n, gather, w_g), throw, w_t * (1.0 - 0.18 * spent)), sag, w_s)
        shake = w_t * ramp(t, 3.2, 4.0)
        pose = add(pose, {"hlava.roll": 1.8 * math.sin(TAU * 2.1 * t), "hlava.yaw": 5.0 * math.sin(TAU * 0.28 * (t - 3.2)),
                          "krk.yaw": 2.5 * math.sin(TAU * 0.28 * (t - 3.2)), "hrudnik.roll": 0.6 * math.sin(TAU * 2.7 * t + 1.0),
                          "ded_jaw.pitch": 1.8 * math.sin(TAU * 3.4 * t),
                          "lruka.pitch": 3.0 * math.sin(TAU * 2.4 * t), "pruka.pitch": 3.0 * math.sin(TAU * 2.4 * t + 2.0),
                          "ded_tail3.yaw": 8.0 * math.sin(TAU * 0.5 * (t - 3.0))}, shake)
        return pose
    return {"move": "DedRoar", "file": "ded_roar", "secs": secs, "looped": False, "keys": 44, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [("head_down", 2.0 * sc / secs, "mouth"), ("roar_start", 3.0 * sc / secs, "mouth"),
                       ("roar_full", 3.9 * sc / secs, "mouth"), ("roar_end", 6.6 * sc / secs, "mouth")]}


# The breath. The script lights the fins in waves during DedBeamRise; the chest heaves with each.
BREATH_WAVES = (1.3, 2.7, 3.8)     # seconds into a 6.0 s rise; scaled with rise_secs


def clip_beam_rise(rig, prof, n, chg, fire):
    secs = prof["rise_secs"]
    sc = secs / 6.0
    t_thrust = 4.6

    def fn(p):
        t = p * secs / sc
        w_c = ramp(t, 0.2, 2.6)                       # into the charge
        w_f = ramp(t, t_thrust, 5.85)                 # the thrust into the fire pose
        pose = mix(mix(n, chg, w_c), fire, w_f)
        heave = 0.0
        for i, tw in enumerate(BREATH_WAVES):         # each wave: a deep heave of the chest
            heave += (0.7 + 0.25 * i) * pulse(t - tw + 0.15, 0.45)
        pose = add(pose, breath(1.0, prof["rise_heave"] * heave * (1.0 - w_f)))
        pose = add(pose, {"root.y": -0.006 * rig.leg_len * heave * (1.0 - w_f)})
        effort = ramp(t, 0.8, 3.0) * (1.0 - ramp(t, t_thrust, 5.6))
        pose = add(pose, {"hrudnik.roll": 0.4 * math.sin(TAU * 1.9 * t), "hlava.roll": 0.7 * math.sin(TAU * 2.3 * t + 0.7),
                          "lruka.pitch": 2.0 * math.sin(TAU * 2.1 * t), "pruka.pitch": 2.0 * math.sin(TAU * 2.1 * t + 1.9),
                          "ded_tail3.yaw": 4.0 * math.sin(TAU * 0.9 * t)}, effort)
        return pose
    ev = [("wave%d" % (i + 1), tw * sc / secs, "throat") for i, tw in enumerate(BREATH_WAVES)]
    return {"move": "DedBeamRise", "file": "ded_beamrise", "secs": secs, "looped": False, "keys": 52, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": ev + [("thrust", t_thrust * sc / secs, "mouth"), ("fire_ready", 1.0, "mouth")]}


def clip_beam_hold(rig, prof, fire, move="DedBeamHold", file="ded_beamhold", aim=0.0):
    """The breath held: leaning in, braced, the strain showing in the chest, the arms and a deep slow push
    of the whole body INTO the beam twice a loop; the head nearly still so the beam's root holds. The aim
    holds (GarBeamHoldL / R) are the same loop turned `aim` degrees, same length, same mouth height."""
    leg = rig.leg_len

    def fn(p):
        push = math.sin(TAU * 2 * p)
        return add(fire, {"hrudnik.pitch": -0.5 * push + 0.3 * math.sin(TAU * 3 * p), "zebra.pitch": -0.3 * push,
                          "root.z": -0.004 * leg * push, "krk.pitch": 0.3 * push, "hlava.pitch": 0.45 * push,
                          "hrudnik.roll": 0.25 * math.sin(TAU * 5 * p + 1.0),
                          "zebra.roll": 0.15 * math.sin(TAU * 4 * p + 0.3),
                          "lrameno.roll": 0.8 * push, "prameno.roll": -0.8 * push,
                          "hlava.roll": 0.12 * math.sin(TAU * 6 * p), "hlava.yaw": 0.15 * math.sin(TAU * 3 * p + 0.4),
                          "lruka.pitch": 1.2 * math.sin(TAU * 4 * p), "pruka.pitch": 1.2 * math.sin(TAU * 4 * p + 2.4),
                          "lloket.pitch": 0.6 * math.sin(TAU * 5 * p + 0.5), "ploket.pitch": 0.6 * math.sin(TAU * 5 * p + 2.9),
                          "ded_jaw.pitch": 0.5 * math.sin(TAU * 6 * p + 1.3),
                          "ded_tail3.yaw": 2.0 * math.sin(TAU * 2 * p)})
    return {"move": move, "file": file, "secs": prof["hold_secs"], "looped": True, "keys": 24 if aim else 30,
            "fn": fn, "events": [("furnace", 0.0, "mouth")], "aim": aim}


def clip_beam_lower(rig, prof, n, fire):
    leg = rig.leg_len
    secs = prof["lower_secs"]
    sc = secs / 6.5
    spent = {"zebra.pitch": -3.0, "hrudnik.pitch": -5.0, "krk.pitch": -8.0, "hlava.pitch": -10.0,
             "root.y": -0.03 * leg, "ded_jaw.pitch": -8.0, "lloket.pitch": -2.0, "ploket.pitch": -2.0,
             "larm.swing": -3.0, "parm.swing": -3.0}

    def fn(p):
        t = p * secs / sc
        pose = dict(n)
        for k in set(n) | set(fire):
            if k.startswith(("ded_jaw", "hlava.", "krk.")):
                w = 1.0 - ramp(t, 0.0, 1.4)            # the head comes down first, the jaw half shuts
            elif k.startswith(("larm.", "parm.", "lloket", "ploket", "lruka", "pruka", "lrameno", "prameno")):
                w = 1.0 - ramp(t, 0.4, 2.6)
            else:
                w = 1.0 - ramp(t, 0.8, 3.6)
            pose[k] = n.get(k, 0.0) + w * (fire.get(k, 0.0) - n.get(k, 0.0))
        w_s = ramp(t, 0.9, 2.4) * (1.0 - ramp(t, 4.6, 6.4))
        pose = add(pose, spent, w_s)
        # the head shakes off the breath: three slow shakes, dying away
        sh = ramp(t, 1.0, 1.5) * (1.0 - ramp(t, 3.9, 4.8))
        pose = add(pose, {"hlava.yaw": 11.0 * math.sin(TAU * 1.05 * (t - 1.0)) * math.exp(-max(t - 1.6, 0.0) / 1.6),
                          "krk.yaw": 4.0 * math.sin(TAU * 1.05 * (t - 1.12)) * math.exp(-max(t - 1.6, 0.0) / 1.6),
                          "hlava.roll": 3.0 * math.sin(TAU * 1.05 * (t - 1.2)),
                          "ded_jaw.pitch": -4.0 * abs(math.sin(TAU * 1.05 * (t - 1.0)))}, sh)
        return pose
    return {"move": "DedBeamLower", "file": "ded_beamlower", "secs": secs, "looped": False, "keys": 28, "fn": fn,  # [garagon round 3, MOTION] 40 -> 28: Garagon plays it only after a cut-short breath; the keys went to the roars
            "key_step_max": prof["key_step_max"],
            # ribs_closed: Dedushka's name for the first beat of the lower (the shared tests read it)
            "events": [("jaw_shut", 1.4 * sc / secs, "mouth"), ("ribs_closed", 1.4 * sc / secs, "mouth"),
                       ("head_shake", 1.5 * sc / secs, "head_top"),
                       ("lowest", 2.6 * sc / secs, "head_top")]}


def clip_stomp(rig, prof, n):
    """Knee high, then the whole body comes down with the foot."""
    leg = rig.leg_len
    secs = prof["stomp_secs"]
    sc = secs / 7.5
    s = prof["stomp_foot"]
    o = "l" if s == "p" else "p"
    side = 1.0 if s == "l" else -1.0
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    reach, high = prof["stomp_reach"] * leg, prof["stomp_height"] * leg
    k = s + "foot"
    t_top, t_hit = 3.9, 4.75

    def fn(p):
        t = p * secs / sc
        pose = dict(n)
        w_shift = ramp(t, 0.0, 2.0) * (1.0 - ramp(t, 5.4, 7.0))
        w_up = ramp(t, 1.7, t_top)
        fall = min(max((t - t_top) / (t_hit - t_top), 0.0), 1.0)
        fall = fall * fall
        back = ramp(t, 5.5, 7.0)
        lifted = math.sin(math.pi * back) ** 2
        # weight over the standing foot: the pelvis goes part of the way, the trunk leans the rest
        pose["root.x"] = -side * 0.30 * spacing * w_shift
        pose["root.roll"] = -side * 5.0 * w_shift
        pose["hrudnik.roll"] = -side * 4.0 * w_shift
        pose["hlava.roll"] = side * 3.0 * w_shift
        if t <= t_top:
            pose[k + ".y"] = high * w_up
            pose[k + ".z"] = -0.2 * reach * w_up
            pose[k + ".pitch"] = -8.0 * math.sin(math.pi * min(w_up, 1.0)) * (1.0 - w_up) + 5.0 * w_up
        elif t <= t_hit:
            pose[k + ".y"] = high * (1.0 - fall)
            pose[k + ".z"] = -reach * (0.2 + 0.8 * fall)
            pose[k + ".pitch"] = 5.0 * (1.0 - fall)
        else:
            pose[k + ".y"] = 0.04 * leg * lifted
            pose[k + ".z"] = -reach * (1.0 - back)
        # Up on the standing leg, leaning back as the knee comes up...
        up = w_up * (1.0 - ramp(t, t_top - 0.2, t_hit))
        pose = add(pose, {"zebra.pitch": 3.0, "hrudnik.pitch": 4.5, "krk.pitch": 4.0, "hlava.pitch": 2.0,
                          "root.z": 0.02 * leg, "root.y": 0.02 * leg,
                          "larm.out": 14.0, "parm.out": 14.0, "larm.swing": 8.0, "parm.swing": 8.0,
                          "lloket.pitch": 12.0, "ploket.pitch": 12.0}, up)
        # ...then the whole body comes down with the foot, and a little after it.
        after = t - t_hit
        drive = ramp(t, t_top + 0.15, t_hit + 0.35) * (1.0 - ramp(t, 5.4, 7.2))
        pose = add(pose, {"zebra.pitch": -4.0, "hrudnik.pitch": -6.0, "krk.pitch": -4.0, "hlava.pitch": -3.0,
                          "root.z": -0.05 * leg, "root.y": -0.05 * leg, "larm.swing": -2.0, "parm.swing": -2.0,
                          "larm.out": 4.0, "parm.out": 4.0}, drive)
        hit = pulse(after, 0.2)
        pose = add(pose, {"root.y": -0.025 * leg, "hrudnik.pitch": -2.0, "ded_jaw.pitch": -6.0}, hit)
        pose = add(pose, {"krk.pitch": -3.0, "hlava.pitch": -5.0, "lrameno.roll": 2.0, "prameno.roll": -2.0,
                          "ded_tail3.pitch": 4.0, "ded_tail2.pitch": 2.0}, pulse(after - 0.2, 0.3))
        shudder = pulse(after - 0.1, 0.4)
        pose = add(pose, {"hrudnik.roll": 1.0 * math.sin(TAU * 2.2 * after), "hlava.roll": 1.5 * math.sin(TAU * 2.2 * after + 0.8)},
                   shudder)
        strain = w_up * (1.0 - ramp(t, t_top, t_hit))
        pose = add(pose, {"hrudnik.roll": 0.5 * math.sin(TAU * 2.0 * t), k + ".roll": 1.0 * math.sin(TAU * 2.0 * t)}, strain)
        return pose
    en = {"l": "l", "p": "r"}[s]
    return {"move": "DedStomp", "file": "ded_stomp", "secs": secs, "looped": False, "keys": 56, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [("foot_%s_up" % en, 1.7 * sc / secs, "foot_" + s), ("foot_top", t_top * sc / secs, "foot_" + s),
                       ("impact", t_hit * sc / secs, "foot_" + s), ("foot_%s_home" % en, 7.0 * sc / secs, "foot_" + s)],
            "other_foot": o}


def clip_swat(rig, prof, n):
    """A big overarm claw swipe with the huge forearm; the weight follows it through."""
    leg = rig.leg_len
    secs = prof["swat_secs"]
    sc = secs / 7.5
    s = prof["swat_arm"]
    o = "l" if s == "p" else "p"
    d = 1.0 if s == "p" else -1.0                 # +1: right arm, the blow comes down across to his left
    sgn = -1.0 if s == "l" else 1.0               # the arms() sign of this arm's side
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    t_up, t0, t1 = 2.5, 2.8, 4.1                  # raised by t_up; the blow from t0 to t1

    def fn(p):
        t = p * secs / sc
        pose = dict(n)
        raise_ = ramp(t, 0.3, t_up)
        strike = ramp(t, t0, t1)
        home = ramp(t, 4.6, 7.2)
        # the arm: up high on its own side, elbow cocked, claws back...
        high = {s + "arm.swing": 128.0, s + "arm.out": 34.0, s + "loket.pitch": 62.0, s + "ruka.pitch": -24.0,
                s + "rameno.roll": -sgn * 8.0}
        # ...then over and down across the front to the other side, the forearm thrown out straight
        low = {s + "arm.swing": 42.0, s + "arm.out": -12.0, s + "biceps.yaw": d * 36.0, s + "loket.pitch": 14.0,
               s + "ruka.pitch": 16.0, s + "rameno.roll": sgn * 4.0}
        arm = mix(mix({}, high, raise_), low, strike)
        arm = mix(arm, {}, home)
        for kk, v in arm.items():
            pose[kk] = n.get(kk, 0.0) + v
        # The trunk winds back to the arm's side, leaning back; then is thrown through after the claws.
        wind = raise_ * (1.0 - ramp(t, t0 - 0.1, t0 + 0.6))
        follow = ramp(t, t0 + 0.15, t1 + 0.45) * (1.0 - home)
        yaw = d * (-14.0 * wind + 20.0 * follow)
        pose = add(pose, {"root.yaw": 0.3 * yaw, "zebra.yaw": 0.3 * yaw, "hrudnik.yaw": 0.4 * yaw, "hlava.yaw": 0.3 * yaw})
        pose = add(pose, {"zebra.pitch": 3.0, "hrudnik.pitch": 4.0, "krk.pitch": 3.0, "root.x": -d * 0.18 * spacing,
                          "root.roll": d * 2.0, "hrudnik.roll": -d * 4.0,
                          o + "arm.out": 8.0, o + "arm.swing": -4.0}, wind)
        pose = add(pose, {"zebra.pitch": -4.0, "hrudnik.pitch": -6.0, "krk.pitch": -3.0, "hlava.pitch": 2.0,
                          "root.x": d * 0.22 * spacing, "root.roll": -d * 2.5, "hrudnik.roll": d * 5.0,
                          "root.y": -0.03 * leg, "root.z": -0.025 * leg,
                          o + "arm.swing": 8.0, o + "arm.out": 6.0}, follow)
        spent = pulse(t - t1, 0.5)
        pose = add(pose, {"hlava.pitch": -4.0, "krk.pitch": -2.0, "root.y": -0.01 * leg, "ded_jaw.pitch": -8.0}, spent)
        pose = add(pose, {"ded_tail1.yaw": d * 6.0, "ded_tail2.yaw": d * 9.0, "ded_tail3.yaw": d * 11.0}, follow)
        pose = add(pose, {"ded_tail1.yaw": -d * 4.0, "ded_tail2.yaw": -d * 6.0, "ded_tail3.yaw": -d * 7.0}, wind)
        return pose
    hand = "hand_" + s
    scan = [("sweep_%02d" % i, (t0 + (t1 - t0) * i / 8.0) * sc / secs, hand) for i in range(9)]
    return {"move": "DedSwat", "file": "ded_swat", "secs": secs, "looped": False, "keys": 48, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [("arm_raised", t_up * sc / secs, hand)] + scan + [("arm_down", 7.2 * sc / secs, hand)],
            "sweep": (t0 * sc, t1 * sc)}


def clip_tailsweep(rig, prof, n):
    """GarTailSweep: the body twists and the tail swings round in a wide low arc across one side and behind."""
    leg = rig.leg_len
    secs = prof["tailsweep_secs"]
    sc = secs / 7.5
    to = prof["tail_sweep_to"]
    d = 1.0 if to == "p" else -1.0          # +1: the tip ends on his right (positive tail yaw)
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    t_w, t0, t1 = 2.2, 2.7, 4.1             # wound by t_w; the sweep from t0 to t1

    def fn(p):
        t = p * secs / sc
        pose = dict(n)
        wind = ramp(t, 0.3, t_w) * (1.0 - ramp(t, t0 - 0.1, t0 + 0.9))
        sweep = ramp(t, t0, t1) * (1.0 - ramp(t, 4.9, 7.3))
        # The hips throw the tail: a pelvis turned left (positive yaw) swings its back, and the tail, to his
        # right. The chest holds back against it and the head looks round over the shoulder at the tail.
        pose = add(pose, {"root.yaw": -d * 14.0, "zebra.yaw": -d * 4.0, "hrudnik.yaw": d * 3.0, "krk.yaw": d * 4.0,
                          "hlava.yaw": d * 10.0, "root.x": -d * 0.15 * spacing, "root.roll": -d * 2.0,
                          "hrudnik.roll": -d * 3.0, "ded_tail1.yaw": -d * 24.0, "ded_tail2.yaw": -d * 18.0,
                          "ded_tail3.yaw": -d * 12.0, "root.y": -0.02 * leg}, wind)
        pose = add(pose, {"root.yaw": d * 26.0, "zebra.yaw": d * 6.0, "hrudnik.yaw": -d * 4.0, "krk.yaw": -d * 6.0,
                          "hlava.yaw": -d * 18.0, "root.x": d * 0.2 * spacing, "root.roll": d * 3.0,
                          "hrudnik.roll": d * 4.0, "zebra.pitch": -2.0, "hrudnik.pitch": -3.0,
                          "ded_tail1.yaw": d * 40.0, "ded_tail2.yaw": d * 36.0, "ded_tail3.yaw": d * 30.0,
                          "ded_tail1.pitch": -5.0, "ded_tail2.pitch": 2.0, "ded_tail3.pitch": 3.0,
                          "larm.out": 10.0, "parm.out": 10.0, "root.y": -0.03 * leg}, sweep)
        # the tail goes round late down its length: a whip
        lag = ramp(t, t0 + 0.25, t1 + 0.35) - ramp(t, t0, t1)
        pose = add(pose, {"ded_tail2.yaw": -d * 10.0, "ded_tail3.yaw": -d * 16.0}, lag)
        hit = pulse(t - t1, 0.35)
        pose = add(pose, {"ded_tail3.yaw": d * 6.0, "hlava.pitch": -2.0, "ded_jaw.pitch": -8.0}, hit)
        return pose
    scan = [("tail_%02d" % i, (t0 - 0.2 + (t1 + 0.55 - t0) * i / 10.0) * sc / secs, "tail_tip") for i in range(11)]
    return {"move": "GarTailSweep", "file": "gar_tailsweep", "secs": secs, "looped": False, "keys": 44, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [("tail_wound", t_w * sc / secs, "tail_tip")] + scan + [("tail_home", 7.3 * sc / secs, "tail_tip")],
            "sweep": (t0 * sc, (t1 + 0.35) * sc)}


def clip_beat(rig, prof, n):
    """GarBeat: the theatrical beat before the breath (fix 5). Feet planted throughout. He plants and
    gathers, throws his head up in a roar (jaw wide, arms out and up, chest out), brings it down and
    sweeps it slowly from his left to his right across what is in front of him, mouth half open, heaves
    one huge breath into his chest, and lets it settle into the normal carriage, where DedBeamRise starts."""
    leg = rig.leg_len
    secs = prof["beat_secs"]
    sc = secs / 8.5
    plant = {"root.y": -0.035 * leg, "root.z": 0.01 * leg, "zebra.pitch": -3.0, "hrudnik.pitch": -5.0,
             "krk.pitch": -6.0, "hlava.pitch": -8.0, "larm.out": 8.0, "parm.out": 8.0, "lloket.pitch": 12.0,
             "ploket.pitch": 12.0, "lrameno.roll": -4.0, "prameno.roll": 4.0, "ded_jaw.pitch": 3.0,
             "ded_tail1.pitch": 2.0}
    roar = {"zebra.pitch": 5.0, "hrudnik.pitch": 9.0, "krk.pitch": 15.0, "hlava.pitch": 24.0,
            "root.z": -0.03 * leg, "root.y": 0.004 * leg, "root.pitch": -2.0,
            "ded_jaw.pitch": -40.0,
            "lrameno.roll": -8.0, "prameno.roll": 8.0, "lrameno.yaw": 6.0, "prameno.yaw": -6.0,
            "larm.out": 40.0, "parm.out": 40.0, "larm.swing": 30.0, "parm.swing": 30.0,
            "lloket.pitch": 48.0, "ploket.pitch": 48.0, "lruka.pitch": -20.0, "pruka.pitch": -20.0,
            "ded_tail1.pitch": -6.0, "ded_tail2.pitch": -3.0}
    look = {"krk.pitch": -3.0, "hlava.pitch": -3.0, "ded_jaw.pitch": -15.0, "root.y": -0.01 * leg,
            "larm.out": 6.0, "parm.out": 6.0, "lloket.pitch": 10.0, "ploket.pitch": 10.0}
    heave = {"root.y": 0.012 * leg, "ded_jaw.pitch": -6.0, "larm.out": 8.0, "parm.out": 8.0, "lloket.pitch": 6.0,
             "ploket.pitch": 6.0}
    t_l, t_r = 4.4, 6.2                     # head round to his left by t_l, then swept across to his right by t_r
    yaw_max = 36.0

    def fn(p):
        t = p * secs / sc
        w_p = ramp(t, 0.1, 1.0) * (1.0 - ramp(t, 1.3, 2.3))
        w_r = ramp(t, 1.3, 2.4) * (1.0 - ramp(t, 3.3, 4.3))
        w_l = ramp(t, 3.4, 4.3) * (1.0 - ramp(t, 6.3, 7.1))
        w_h = ramp(t, 6.4, 7.3) * (1.0 - ramp(t, 7.5, 8.4))
        pose = add(add(add(n, plant, w_p), roar, w_r), look, w_l)
        pose = add(pose, heave, w_h)
        pose = add(pose, breath(1.0, 3.2 * w_h))
        # the roar shakes the head and the hands; the cry dies out
        shake = w_r * ramp(t, 2.2, 2.6)
        pose = add(pose, {"hlava.roll": 2.0 * math.sin(TAU * 2.2 * t), "ded_jaw.pitch": 2.0 * math.sin(TAU * 3.5 * t),
                          "hrudnik.roll": 0.7 * math.sin(TAU * 2.7 * t + 1.0), "lruka.pitch": 3.0 * math.sin(TAU * 2.4 * t),
                          "pruka.pitch": 3.0 * math.sin(TAU * 2.4 * t + 2.0), "ded_tail3.yaw": 6.0 * math.sin(TAU * 0.6 * t)},
                   shake)
        # the slow sweep: left, then across to the right, then back to the middle for the heave
        y = yaw_max * (ramp(t, 3.5, t_l) - 2.0 * ramp(t, t_l + 0.2, t_r) + ramp(t, t_r + 0.2, 7.2))
        pose = add(pose, {"hlava.yaw": 0.48 * y, "krk.yaw": 0.30 * y, "hrudnik.yaw": 0.14 * y, "zebra.yaw": 0.08 * y,
                          "hlava.roll": -0.08 * y, "ded_tail2.yaw": 0.15 * y, "ded_tail3.yaw": 0.2 * y,
                          # a low growl as he looks: the jaw works a little
                          "ded_jaw.pitch": -2.0 * math.sin(TAU * 1.3 * t) * w_l})
        return pose
    ev = [("planted", 1.0, "mouth"), ("roar_start", 1.7, "mouth"), ("roar_full", 2.4, "mouth"),
          ("roar_end", 3.4, "mouth"), ("look_left", t_l, "mouth"), ("look_mid", 0.5 * (t_l + 0.2 + t_r), "mouth"),
          ("look_right", t_r, "mouth"), ("heave", 7.3, "throat"), ("settled", 8.4, "mouth")]
    return {"move": "GarBeat", "file": "gar_beat", "secs": secs, "looped": False, "keys": 56, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [(nm, tt * sc / secs, wh) for nm, tt, wh in ev]}


def clip_flinch(rig, prof, n):
    """A big recoil from a hit, staggering a step back and stepping in again."""
    leg = rig.leg_len
    secs = prof["flinch_secs"]
    sc = secs / 3.8
    s = prof["flinch_foot"]
    k = s + "foot"
    back_m = 0.16 * leg

    def fn(p):
        t = p * secs / sc
        hit = ramp(t, 0.0, 0.45) * (1.0 - ramp(t, 0.7, 2.4))
        pose = add(n, {"zebra.pitch": 3.0, "hrudnik.pitch": 5.0, "krk.pitch": 4.0, "hlava.pitch": 9.0,
                       "hrudnik.yaw": 5.0, "hrudnik.roll": -3.0, "hlava.yaw": -6.0,
                       "root.z": 0.05 * leg, "root.y": -0.02 * leg,
                       "larm.out": 16.0, "parm.out": 16.0, "larm.swing": 18.0, "parm.swing": 18.0,
                       "lloket.pitch": 18.0, "ploket.pitch": 18.0, "lruka.pitch": -14.0, "pruka.pitch": -14.0,
                       "lrameno.roll": -4.0, "prameno.roll": 4.0, "ded_jaw.pitch": -32.0,
                       "ded_tail1.pitch": -6.0}, hit)
        # the stagger: the foot goes back (lands 1.15 s), the body settles back over it, then it steps home (lands 3.0 s)
        out_ = ramp(t, 0.25, 1.15)
        home = ramp(t, 2.1, 3.0)
        pose[k + ".z"] = back_m * (out_ - home)
        pose[k + ".y"] = 0.04 * leg * (math.sin(math.pi * out_) ** 2 + math.sin(math.pi * home) ** 2)
        pose[k + ".pitch"] = -4.0 * math.sin(math.pi * out_) ** 2 - 4.0 * math.sin(math.pi * home) ** 2
        over = ramp(t, 0.5, 1.6) * (1.0 - ramp(t, 2.0, 3.4))
        pose = add(pose, {"root.z": 0.05 * leg, "root.y": -0.015 * leg}, over)
        ring = ramp(t, 0.2, 0.5) * math.exp(-max(t - 0.5, 0.0) / 0.7) * (1.0 - ramp(t, 2.8, 3.8))
        w = math.sin(TAU * 1.8 * (t - 0.2))
        pose = add(pose, {"hrudnik.roll": 1.2 * w, "hlava.roll": -2.0 * w, "hlava.pitch": 1.5 * w,
                          "lruka.pitch": 3.0 * w, "pruka.pitch": -3.0 * w, "ded_tail2.yaw": 5.0 * w, "ded_tail3.yaw": 7.0 * w}, ring)
        return pose
    en = {"l": "l", "p": "r"}[s]
    return {"move": "DedFlinch", "file": "ded_flinch", "secs": secs, "looped": False, "keys": 38, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [("deepest", 0.4 * sc / secs, "head_top"), ("foot_%s_down" % en, 1.15 * sc / secs, "foot_" + s),
                       ("foot_%s_home" % en, 3.0 * sc / secs, "foot_" + s)]}


# ===========================================================================
# The fall: not rigid. Knees buckle, he twists and topples sideways and back, arms and tail flop,
# the head bounces; he ends lying on his side on the ground.
# ===========================================================================
def hull(rig, mats):
    """Rough body volume as capsules (a, b, radius, kind) in file space, for the ground contact of the
    fall and the previews. Feet are their sole points (radius 0), so standing he touches the ground
    with his soles only. `girdle` spheres sit on the shoulder and hip joints: lying on his side he
    rests on the trunk, a shoulder and a hip. Limb kinds carry the side: arm_l, leg_p, foot_l, ...
    With the real model loaded (MESH) it is the skinned mesh instead."""
    if MESH is not None:
        return MeshPose(MESH, mats)
    H = rig.height
    P = lambda b: R.apply(mats[b], rig.piv[b])
    # the chest is as broad as the shoulders allow (a broad suit torso reaches most of the way to the arm joints)
    chest = max(0.16 * H, 0.72 * 0.5 * abs(float(rig.piv["lbiceps"][0] - rig.piv["pbiceps"][0])))
    belly = max(0.14 * H, 0.9 * 0.5 * abs(float(rig.piv["lstehno"][0] - rig.piv["pstehno"][0])))
    caps = [
        (P("bricho"), P("zebra"), belly, "trunk"), (P("zebra"), P("hrudnik"), chest, "trunk"),
        (P("hrudnik"), P("krk"), chest, "trunk"), (P("krk"), P("hlava"), 0.10 * H, "neck"),
        (P("hlava"), rig.point(mats, "mouth"), 0.08 * H, "head"), (P("hlava"), rig.point(mats, "head_top"), 0.05 * H, "head"),
    ]
    for s in SIDES:
        caps += [(P(s + "biceps"), P(s + "biceps"), 0.055 * H, "girdle"), (P(s + "stehno"), P(s + "stehno"), 0.075 * H, "girdle"),
                 (P(s + "biceps"), P(s + "loket"), 0.055 * H, "arm_" + s), (P(s + "loket"), P(s + "ruka"), 0.065 * H, "arm_" + s),
                 (P(s + "ruka"), rig.point(mats, "hand_" + s), 0.04 * H, "arm_" + s),
                 (P(s + "stehno"), P(s + "holen"), 0.075 * H, "leg_" + s), (P(s + "holen"), P(s + "chodidlo"), 0.055 * H, "leg_" + s)]
        leg = rig.legs[s]
        on = {"foot": mats[s + "chodidlo"], "toe": mats[s + "prsty"]}
        for q, owner in ((leg["contact"], leg["contact_on"]), (leg["heel_ground"], leg["heel_on"]), (leg["toe_ground"], "toe")):
            pt = R.apply(on[owner], q)
            caps.append((pt, pt, 0.0, "foot_" + s))
    tails = [b for b in ("ded_tail1", "ded_tail2", "ded_tail3") if rig.has[b]]
    chain = [P(b) for b in tails] + [rig.point(mats, "tail_tip")]
    for i in range(len(chain) - 1):
        caps.append((chain[i], chain[i + 1], max(0.07 - 0.015 * i, 0.03) * H, "tail"))
    return caps


SUPPORT = ("trunk", "girdle")

# The real model, when its P3D lies beside the joint file (a model build folder): the fall and the tail
# guard then judge the ground by the skinned mesh instead of the rough capsules.
MESH = None
MESH_KIND = {}
for _b in ("bricho", "zebra", "hrudnik", "lzadek", "pzadek", "lrameno", "prameno", "ded_rib_l", "ded_rib_r", "roura"):
    MESH_KIND[_b] = "trunk"
for _b, _k in (("krk", "neck"), ("ded_hang2", "neck"), ("hlava", "head"), ("ded_jaw", "head"), ("ded_hang1", "head"),
               ("ded_tail1", "tail"), ("ded_tail2", "tail"), ("ded_tail3", "tail"), ("zbran", "arm_p")):
    MESH_KIND[_b] = _k
for _s in SIDES:
    for _b in ("biceps", "loket", "ruka"):
        MESH_KIND[_s + _b] = "arm_" + _s
    for _b in ("stehno", "holen"):
        MESH_KIND[_s + _b] = "leg_" + _s
    for _b in ("chodidlo", "prsty"):
        MESH_KIND[_s + _b] = "foot_" + _s


class MeshBody:
    """One visual LOD of the model, skinned like the engine (weighted sum of bone matrix times point).
    Each point gets a kind from its main bone; arm and thigh points near the shoulder and hip joints
    are `girdle` (lying on his side he rests on trunk, shoulder and hip)."""

    def __init__(self, path, rig, max_points=9000):
        sys.path.insert(0, os.path.normpath(os.path.join(INT_ADDON, "models")))
        import p3d_pose as pp
        model = pp.load(path)
        lods = sorted(model.visual, key=lambda l: l.resolution)
        lod = next((l for l in lods if len(l.points) <= max_points), lods[0])
        self.path, self.resolution = path, lod.resolution
        self.pts = lod.points
        bones = [b for b in R.BONES if b in lod.sel]
        n = len(self.pts)
        w = np.zeros((len(bones), n))
        for k, b in enumerate(bones):
            sel = lod.sel[b]
            idx = np.fromiter(sel.keys(), dtype=np.int64)
            w[k, idx] = np.fromiter(sel.values(), dtype=np.float64)
        s = w.sum(axis=0)
        self.unbound = s < 1e-6
        s[self.unbound] = 1.0
        w /= s
        self.bones = bones
        self.idx = [np.nonzero(w[k])[0] for k in range(len(bones))]
        self.w = [w[k, i] for k, i in enumerate(self.idx)]
        main = [bones[i] for i in np.argmax(w, axis=0)]
        kind = []
        for i, b in enumerate(main):
            kd = "other" if self.unbound[i] else MESH_KIND.get(b, "other")
            if b[1:] in ("biceps", "stehno") and np.linalg.norm(self.pts[i] - rig.piv[b]) < 0.12 * rig.height:
                kd = "girdle"
            kind.append(kd)
        self.kind = np.array(kind, dtype=object)
        self.tail_ids = np.nonzero(self.kind == "tail")[0]
        rest_tail = float(self.pts[self.tail_ids, 1].min()) if len(self.tail_ids) else 0.0
        self.tail_floor = min(0.1, rest_tail)
        # the tail's points alone, for the many tail searches (the walk droops it key by key)
        tw = w[:, self.tail_ids]
        self.tail_parts = [(b, np.nonzero(tw[k])[0], tw[k][np.nonzero(tw[k])[0]]) for k, b in enumerate(bones)
                           if np.any(tw[k])]
        self.tail_pts = self.pts[self.tail_ids]

    def posed(self, mats, only=None):
        pts = self.pts
        out = np.zeros_like(pts)
        acc = np.zeros(len(pts))
        for b, idx, wk in zip(self.bones, self.idx, self.w):
            if b not in mats:
                continue
            m = mats[b]
            out[idx] += (pts[idx] @ m[:3, :3].T + m[:3, 3]) * wk[:, None]
            acc[idx] += wk
        miss = acc < 1e-6
        out[miss] = pts[miss]
        out[~miss] /= acc[~miss, None]
        return out

    def tail_low(self, trunk_mats):
        if not len(self.tail_ids):
            return 9e9
        pts = self.tail_pts
        y = np.zeros(len(pts))
        acc = np.zeros(len(pts))
        for b, idx, wk in self.tail_parts:
            if b not in trunk_mats:
                continue
            m = trunk_mats[b]
            y[idx] += (pts[idx] @ m[1, :3] + m[1, 3]) * wk
            acc[idx] += wk
        miss = acc < 1e-6
        y[miss] = pts[miss, 1]
        y[~miss] /= acc[~miss]
        return float(y.min())


class MeshPose:
    def __init__(self, body, mats):
        self.p = body.posed(mats)
        self.kind = body.kind

    def lowest(self, M=None, kinds=None):
        if kinds:
            base = np.array([k.split("_")[0] for k in self.kind], dtype=object)
            mask = np.isin(self.kind, kinds) | np.isin(base, kinds)
            if not mask.any():
                return 9e9
            p = self.p[mask]
        else:
            p = self.p
        y = p[:, 1] if M is None else p @ M[1, :3] + M[1, 3]
        return float(y.min())


def lowest(caps, M=None, kinds=None):
    """Lowest surface point of the capsules (optionally only these kinds; "arm" matches arm_l and arm_p),
    or of the skinned mesh when `caps` is a MeshPose."""
    if isinstance(caps, MeshPose):
        return caps.lowest(M, kinds)
    low = 9e9
    for a, b, r, kind in caps:
        if kinds and kind not in kinds and kind.split("_")[0] not in kinds:
            continue
        for q in (a, b):
            y = float((M[:3, :3] @ q + M[:3, 3])[1]) if M is not None else float(q[1])
            low = min(low, y - r)
    return low


def axis_angle(axis, deg):
    a = R.unit(np.asarray(axis, dtype=float))
    th = math.radians(deg)
    k = np.array([[0.0, -a[2], a[1]], [a[2], 0.0, -a[0]], [-a[1], a[0], 0.0]])
    return np.eye(3) + math.sin(th) * k + (1.0 - math.cos(th)) * (k @ k)


def build_fall(rig, prof, n):
    """Keys of DedDying: [(phase, {bone: 4x4})], plus a report dict.

    Not rigid: the knees buckle (the pelvis drops, the feet stay planted), he twists, then topples
    to one side and partly backwards about the outer edge of that foot, accelerating like a falling
    body; the arms, the tail and the upper leg flop on landing and the head bounces off the ground.
    The lying pose is solved first: he is laid on the ground by his trunk, shoulder and hip, and
    each limb, the head and the tail are bent (a greedy search over their own channels) until
    nothing of them is under the ground, so no limb props him up and nothing sinks in. While he
    goes over, the lowest part of him is kept on the ground."""
    leg = rig.leg_len
    H = rig.height
    k_st = prof["arm_stiff"]
    secs = prof["die_secs"]
    s = prof["fall_side"]
    o = "l" if s == "p" else "p"
    sx = 1.0 if s == "l" else -1.0             # the fall side's x sign (his left is +x)
    back = math.radians(prof["fall_back"])
    axis = np.array([sx * math.sin(back), 0.0, math.cos(back)])   # tips his top toward the fall side and back
    t_buckle, t_hit = 1.5, 3.6   # [garagon round 3, DEATH] the blow at 3.6 s: kj\combat\death.sqs's dust and shake (0.72 x 5 s)
    dead = dict(n)
    dead.update({
        "root.yaw": -sx * 14.0, "zebra.yaw": -sx * 8.0, "hrudnik.yaw": -sx * 8.0, "zebra.pitch": n["zebra.pitch"] + 6.0,
        "hrudnik.pitch": n["hrudnik.pitch"] + 6.0, "krk.pitch": 8.0, "hlava.pitch": 6.0,
        "ded_jaw.pitch": -38.0, "root.y": -0.30 * leg,
        s + "arm.swing": 70.0, s + "arm.out": 20.0, s + "loket.pitch": 30.0,
        o + "arm.swing": 75.0, o + "arm.out": -25.0, o + "loket.pitch": 25.0,
        s + "foot.z": -0.12 * leg, s + "foot.y": 0.06 * leg,
        o + "foot.z": -0.22 * leg, o + "foot.y": 0.16 * leg,
        "ded_tail1.yaw": -sx * 14.0, "ded_tail2.yaw": -sx * 12.0, "ded_tail3.yaw": -sx * 10.0,
    })

    # As he lands he rolls on towards his belly about his own length, so the trunk comes down on the
    # ground (a broad shoulder and hip alone would hold a side-lying trunk off it) and the fins stay up.
    r90 = axis_angle(axis, 90.0)
    length = r90 @ np.array([0.0, 1.0, 0.0])
    beta = float(prof["fall_prone"])
    if (axis_angle(length, beta) @ (r90 @ np.array([0.0, 0.0, 1.0])))[1] < (r90 @ np.array([0.0, 0.0, 1.0]))[1]:
        beta = -beta                                   # the sign that turns his back up
    r_final = axis_angle(length, beta) @ r90

    def lying(pose):
        mats, _st = rig.evaluate(G.arms(stiff(pose, k_st)))
        caps = hull(rig, mats)
        W = R.m4(r_final)
        W[1, 3] = -lowest(caps, W, SUPPORT)
        return mats, caps, W

    groups = [
        (("arm_" + s,), [s + "arm.swing", s + "arm.out", s + "loket.pitch", s + "biceps.yaw"], 4.0),
        (("arm_" + o,), [o + "arm.swing", o + "arm.out", o + "loket.pitch", o + "biceps.yaw"], 4.0),
        (("leg_" + s, "foot_" + s), [s + "foot.x", s + "foot.y", s + "foot.z"], 0.02 * leg),
        (("leg_" + o, "foot_" + o), [o + "foot.x", o + "foot.y", o + "foot.z"], 0.02 * leg),
        (("head", "neck"), ["krk.pitch", "krk.roll", "hlava.pitch", "hlava.roll", "krk.yaw"], 3.0),
        (("tail",), ["ded_tail1.pitch", "ded_tail1.yaw", "ded_tail2.pitch", "ded_tail2.yaw", "ded_tail3.pitch"], 3.0),
    ]
    clear = -0.2
    for kinds, chans, step in groups:
        for _ in range(60):
            _m, caps, W = lying(dead)
            low = lowest(caps, W, kinds)
            if low >= clear:
                break
            best = None
            for ch in chans:
                for sg in (1.0, -1.0):
                    trial = dict(dead)
                    trial[ch] = trial.get(ch, 0.0) + sg * step
                    _m2, c2, W2 = lying(trial)
                    l2 = lowest(c2, W2, kinds)
                    if best is None or l2 > best[0]:
                        best = (l2, ch, sg)
            if best[0] <= low + 1e-4:
                break
            dead[best[1]] = dead.get(best[1], 0.0) + best[2] * step

    # [garagon round 3, DEATH] D1: the dead weight lies on the ground. The pass above only lifts what is under
    # the ground, so the head was left 5.3 m and the tail 11.5 m up in the air (round 2 report). Now the head,
    # the tail and the arms are let down again, by the same channels, until each rests just above the ground
    # (lowest part within rest_hi of it), never into it and never so low that it props the trunk.
    rest_hi = 0.35
    for kinds, chans, step in groups:
        if kinds[0].startswith("leg"):
            continue
        for _ in range(60):
            _m, caps, W = lying(dead)
            low = lowest(caps, W, kinds)
            if low <= rest_hi:
                break
            best = None
            for ch in chans:
                for sg in (1.0, -1.0):
                    trial = dict(dead)
                    trial[ch] = trial.get(ch, 0.0) + sg * step * 0.5
                    _m2, c2, W2 = lying(trial)
                    l2 = lowest(c2, W2, kinds)
                    if l2 < clear or lowest(c2, W2, None) < lowest(c2, W2, SUPPORT) - 0.25:
                        continue
                    if best is None or l2 < best[0]:
                        best = (l2, ch, sg)
            if best is None or best[0] >= low - 1e-4:
                break
            dead[best[1]] = dead.get(best[1], 0.0) + best[2] * step * 0.5

    buckle = dict(n)
    buckle.update({"root.y": -0.24 * leg, "root.z": 0.02 * leg, "root.roll": sx * 5.0, "root.yaw": -sx * 8.0,
                   "zebra.pitch": n["zebra.pitch"] - 6.0, "hrudnik.pitch": n["hrudnik.pitch"] - 8.0,
                   "krk.pitch": n.get("krk.pitch", 0.0) - 10.0, "hlava.pitch": n["hlava.pitch"] - 6.0,
                   "hrudnik.yaw": -sx * 8.0, "ded_jaw.pitch": -18.0,
                   "larm.swing": -4.0, "parm.swing": -4.0, "larm.out": 8.0, "parm.out": 8.0,
                   "lloket.pitch": 4.0, "ploket.pitch": 4.0})

    # [garagon round 3, DEATH] D1: a heavy fall. He sways back against it, teeters, then goes over like a toppling
    # tower (a rigid body tipping about its foot: very slow at first, fastest at the ground); the head, the arms
    # and the tail trail the trunk and slam down after it; the body rebounds twice off the ground, rolls on
    # toward his belly under its own weight, and the last strength goes out of the neck over the closing seconds.
    limb_pre = ("larm", "parm", "lloket", "ploket", "lbiceps", "pbiceps", "lruka", "pruka", "krk", "hlava",
                "ded_jaw", "ded_tail")
    t_top0, th0 = 1.0, 1.0                             # the topple starts here, from this many degrees

    def pose_at(t):
        w_b = ramp(t, 0.0, t_buckle)
        w_d = ramp(t, 1.0, t_hit + 0.2)
        w_l = ramp(t, 1.4, t_hit + 0.45)               # the free parts trail the trunk and arrive after it
        base = mix(n, buckle, w_b)
        pose = mix(base, dead, w_d)
        lag = mix(base, dead, w_l)
        for k in pose:
            if k.startswith(limb_pre):
                pose[k] = lag.get(k, pose[k])
        a = t - t_hit
        if a > 0.0:
            bounce = abs(math.sin(TAU * 1.4 * a)) * math.exp(-a / 0.55)    # the head comes up off the ground, drops back
            flop = math.sin(TAU * 1.1 * a) * math.exp(-a / 0.7)
            slam = pulse(a, 0.10) * math.exp(-a / 0.35)                    # the trunk gives under the blow
            # lying on the fall side, a roll toward his upper side lifts the head off the ground
            pose = add(pose, {"krk.roll": -sx * 5.0 * bounce, "hlava.roll": -sx * 9.0 * bounce, "hlava.pitch": 4.0 * bounce,
                              "ded_jaw.pitch": 6.0 * bounce,
                              o + "arm.out": 14.0 * flop, o + "loket.pitch": 10.0 * flop,
                              "ded_tail2.yaw": -sx * 6.0 * flop, "ded_tail3.yaw": -sx * 10.0 * flop,
                              o + "foot.y": 0.03 * leg * abs(flop),
                              "zebra.pitch": 3.0 * slam, "hrudnik.pitch": 4.0 * slam})
            # the neck still holds the head a little off the ground after the blow, then lets it down
            hold = ramp(a, 0.2, 0.6) * (1.0 - ramp(a, 1.0, secs - t_hit - 0.2))
            pose = add(pose, {"krk.roll": -sx * 4.0 * hold, "hlava.roll": -sx * 3.0 * hold, "ded_jaw.pitch": 5.0 * hold})
        pose = add(pose, {"hrudnik.roll": 2.0 * math.sin(TAU * 1.6 * t)}, ramp(t, 0.0, 0.3) * (1.0 - ramp(t, 0.9, 1.5)))
        return pose

    # the topple: theta'' = k sin(theta) from th0 degrees at rest at t_top0, k chosen so it meets the ground at t_hit
    def topple_curve(k, dt=0.002):
        th, om, t, out = math.radians(th0), 0.0, t_top0, [(t_top0, th0)]
        while t < t_hit + 0.5 and th < math.pi / 2:
            def f(x):
                return k * math.sin(x)
            # RK4 on (theta, omega)
            k1t, k1o = om, f(th)
            k2t, k2o = om + 0.5 * dt * k1o, f(th + 0.5 * dt * k1t)
            k3t, k3o = om + 0.5 * dt * k2o, f(th + 0.5 * dt * k2t)
            k4t, k4o = om + dt * k3o, f(th + dt * k3t)
            th += dt * (k1t + 2 * k2t + 2 * k3t + k4t) / 6.0
            om += dt * (k1o + 2 * k2o + 2 * k3o + k4o) / 6.0
            t += dt
            out.append((t, math.degrees(th)))
        return out

    k_lo, k_hi = 0.05, 50.0
    for _ in range(60):
        k_mid = 0.5 * (k_lo + k_hi)
        if topple_curve(k_mid)[-1][0] > t_hit:
            k_lo = k_mid
        else:
            k_hi = k_mid
    curve = topple_curve(k_hi)
    t_end = curve[-1][0]

    def topple(t):
        if t <= t_top0:
            return th0
        if t >= t_end:
            return 90.0
        lo, hi = 0, len(curve) - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if curve[mid][0] <= t:
                lo = mid
            else:
                hi = mid
        (ta, aa), (tb, ab) = curve[lo], curve[hi]
        return aa + (ab - aa) * (t - ta) / max(tb - ta, 1e-9)

    def angle_at(t):
        # he sways back against it first (about 2.5 deg away from the fall side, at 1 s)
        sway = -2.5 * math.sin(math.pi * (t - 0.3) / 1.5) if 0.3 < t < 1.8 else 0.0
        ang = topple(t) * ramp(t, 0.6, 1.2) + sway
        a = t - t_hit
        if a > 0.0:
            ang = 90.0 - 5.0 * abs(math.sin(math.pi * a / 0.55)) * math.exp(-a / 0.4)    # two rebounds, the second small
        return ang

    def rot_at(t):
        # he rolls on toward his belly under his own weight, from just before the blow to well after it
        return axis_angle(length, beta * ramp(t, t_hit - 0.5, t_hit + 1.3)) @ axis_angle(axis, angle_at(t))

    # keys where the motion is: one at least every 0.16 s, one whenever the topple has turned 5 deg since the
    # last key, every 0.05 s through the blow and the rebounds (the trailing parts slam down then)
    times = [0.0]
    grid = [i * 0.005 for i in range(int(round(secs / 0.005)) + 1)]
    for t in grid[1:]:
        gap = 0.05 if (t_hit - 0.15) <= t <= (t_hit + 0.75) else 0.16
        if t - times[-1] >= gap - 1e-9 or abs(angle_at(t) - angle_at(times[-1])) >= 4.0:
            times.append(t)
    if abs(times[-1] - secs) > 1e-6:
        times.append(secs)
    if all(abs(x - t_hit) > 1e-6 for x in times):
        times = sorted(times + [t_hit])
    n_keys = len(times) - 1
    frames = []
    reports = {}
    for i, t in enumerate(times):
        p = t / secs
        pose = pose_at(t)
        mats, _st = rig.evaluate(G.arms(stiff(pose, k_st)))
        caps = hull(rig, mats)
        Rm = rot_at(t)
        pivot = R.apply(mats[s + "chodidlo"], rig.legs[s]["contact"]) + np.array([sx * 0.06 * H, 0.0, 0.0])
        pivot[1] = 0.0
        W = R.m4(Rm, pivot - Rm @ pivot)
        W[1, 3] -= lowest(caps, W)                         # the lowest part of him on the ground, never under it
        frames.append((p, {b: W @ mats[b] for b in R.BONES}))
        if i == n_keys:
            for name, kinds in (("all", None), ("support", SUPPORT), ("trunk", ("trunk",)), ("head", ("head", "neck")),
                                ("tail", ("tail",)), ("arm", ("arm",)), ("leg", ("leg", "foot"))):
                reports["final_low_" + name] = lowest(caps, W, kinds)
    reports["keys"] = n_keys
    reports["t_hit"] = t_hit
    reports["dead_pose"] = dead
    return frames, reports


# ===========================================================================
# Building, checks, files
# ===========================================================================
def tail_guard(rig, pose, floor):
    """The tail drags low but never into the ground: lift it at the root (and a little at the middle)
    just as far as keeps the tip `floor` metres up, whatever the trunk does."""
    if not rig.has["ded_tail1"]:
        return pose
    # the key builder lowers the pelvis where the legs cannot reach; judge the tail at that height
    test = dict(pose)
    top = max(pose.get("root.y", 0.0), 0.0)
    free = dict(pose)
    free["root.y"] = top
    drop = rig.reach_drop(G.arms(free))
    if drop > 0.0:
        test["root.y"] = min(pose.get("root.y", 0.0), top - drop - 0.004 * rig.leg_len)
    for _ in range(60):
        test["ded_tail1.pitch"], test["ded_tail2.pitch"] = pose.get("ded_tail1.pitch", 0.0), pose.get("ded_tail2.pitch", 0.0)
        trunk, _r = rig._trunk(G.arms(test))
        if MESH is not None and len(MESH.tail_ids):
            # the real tail's underside: never lower than the sculpt has it, nor than 0.1 m
            if MESH.tail_low(trunk) >= MESH.tail_floor:
                break
        elif float(R.apply(trunk[rig.tail_bone], rig.points["tail_tip"])[1]) >= floor:
            break
        pose["ded_tail1.pitch"] = pose.get("ded_tail1.pitch", 0.0) - 0.6     # negative: a hanging part swings back, up
        pose["ded_tail2.pitch"] = pose.get("ded_tail2.pitch", 0.0) - 0.3
    return pose


def gait_report(rig, clip, keys, n_mats, report):
    """Numbers for the suit-walk cues: how straight the planted leg is, how far the hips, the shoulders and
    the head travel, and how the tail tip drags behind the hips."""
    g = clip.get("gait") or clip.get("turn")
    ks = keys[:-1]                                   # a loop: the last key is the first again
    ratios, pel, sho, head, tip = [], [], [], [], []
    for t, m in ks:
        for s in SIDES:
            kind, _u = G._gait(t, g["land"][s], g["duty"])
            if kind == "stance":
                leg = rig.legs[s]
                hip = R.apply(m[s + "stehno"], rig.piv[s + "stehno"])
                ank = R.apply(m[s + "chodidlo"], rig.piv[s + "chodidlo"])
                ratios.append(float(np.linalg.norm(ank - hip)) / (leg["l1"] + leg["l2"]))
        pel.append(R.apply(m["bricho"], rig.root))
        sho.append(0.5 * (R.apply(m["lbiceps"], rig.piv["lbiceps"]) + R.apply(m["pbiceps"], rig.piv["pbiceps"])))
        head.append(R.apply(m["hlava"], rig.piv["hlava"]))
        tip.append(rig.point(m, "tail_tip"))
    pel, sho, head, tip = (np.array(a) for a in (pel, sho, head, tip))
    rng = lambda a, i: float(a[:, i].max() - a[:, i].min())
    # the tail tip's lag behind the hips, side to side: the shift of the best cross-correlation
    px, tx = pel[:, 0] - pel[:, 0].mean(), tip[:, 0] - tip[:, 0].mean()
    lag = max(range(len(px)), key=lambda k: float(np.dot(px, np.roll(tx, -k))))
    report.append("    gait: planted leg (contact to 75%% of the stance) %.3f to %.3f of full reach (mean %.3f); hips side to side %.2f m, up and down %.2f m; "
                  "shoulders side to side %.2f m; head side to side %.2f m, up and down %.2f m; tail tip %.2f to %.2f m up, "
                  "side to side %.2f m, %.2f of a cycle behind the hips"
                  % (min(ratios), max(ratios), float(np.mean(ratios)), rng(pel, 0), rng(pel, 1), rng(sho, 0), rng(head, 0),
                     rng(head, 1), float(tip[:, 1].min()), float(tip[:, 1].max()), rng(tip, 0), lag / len(px)))


def wrap(clip, prof, rig):
    """The pose a clip function gives, made ready for the shared key builder: stiff arms, the tail off the
    ground (arms() is applied by the key builder)."""
    k = prof["arm_stiff"]
    f = clip["fn"]
    floor = prof["tail_floor"]
    out = dict(clip)
    out["fn"] = lambda p: tail_guard(rig, stiff(f(p), k), floor)
    return out


def tail_low(rig, keys):
    low = 9e9
    for _, mats in keys:
        low = min(low, float(rig.point(mats, "tail_tip")[1]))
    return low


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rest", required=True, help="the model's joint file (ud-rtm-rest/1)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--depth", type=float, default=0.0, help="accepted for the shared build's CLI; not used")
    ap.add_argument("--addon", default="uddedushka", help="pbo prefix written into clip paths (the shared placeholder by default)")
    ap.add_argument("--model", default="", help="the model's P3D for ground contact (default: garagon.p3d or dedushka.p3d "
                                                "beside the joint file, when there is one)")
    ap.add_argument("--no-model", action="store_true", help="judge the ground by the rough capsules even if a P3D is there")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)

    rig = load_rig(args.rest)
    global MESH
    model = args.model
    if not model and not args.no_model:
        d = os.path.dirname(os.path.abspath(args.rest))
        model = next((os.path.join(d, f) for f in ("garagon.p3d", "dedushka.p3d") if os.path.exists(os.path.join(d, f))), "")
    if model:
        MESH = MeshBody(model, rig)
        print("ground contact by the mesh: %s (LOD %.3g, %d points)" % (model, MESH.resolution, len(MESH.pts)))
    prof = default_profile(rig)
    for fn_ in _mod("defaults"):
        prof.update(fn_(rig))
    for k, v in (rig.rest.get("anim") or {}).items():
        if k not in prof:
            raise SystemExit("joint file: unknown anim setting %r" % k)
        prof[k] = v
    rig.hand_clearance = prof["hand_clearance"]
    for k in G.CARRIAGE:
        G.CARRIAGE[k] = float(prof[k])

    n = neutral_pose(rig, prof)
    chg = charge_pose(rig, prof, n)
    fire = fire_pose(rig, prof, n)
    k_st = prof["arm_stiff"]
    n_mats, n_stretch = rig.evaluate(G.arms(stiff(n, k_st)))
    f_mats, f_stretch = rig.evaluate(G.arms(stiff(fire, k_st)))
    if n_stretch > 1e-6 or f_stretch > 1e-6:
        raise SystemExit("the normal or the fire pose cannot be reached by the legs (%.3f, %.3f m)" % (n_stretch, f_stretch))

    # the aim holds: the same breath turned left and right, the mouth at the centre hold's height
    mouth_y = float(rig.point(f_mats, "mouth")[1])
    aim = prof["aim_yaw"]
    fire_l = fire_pose(rig, prof, n, +aim, mouth_y)
    fire_r = fire_pose(rig, prof, n, -aim, mouth_y)
    clips = [
        clip_idle(rig, prof, n), clip_walk(rig, prof, n), clip_turn(rig, prof, n, +1), clip_turn(rig, prof, n, -1),
        clip_roar(rig, prof, n), clip_beam_rise(rig, prof, n, chg, fire), clip_beam_hold(rig, prof, fire),
        clip_beam_lower(rig, prof, n, fire), clip_stomp(rig, prof, n), clip_swat(rig, prof, n),
        clip_flinch(rig, prof, n), clip_dormant(rig, prof, n), clip_tailsweep(rig, prof, n),
        clip_beat(rig, prof, n),
        clip_beam_hold(rig, prof, fire_l, "GarBeamHoldL", "gar_beamhold_l", +aim),
        clip_beam_hold(rig, prof, fire_r, "GarBeamHoldR", "gar_beamhold_r", -aim),
    ]
    by_move = {c["move"]: c for c in clips}
    by_move["DedBeamRise"]["end_ref"] = f_mats
    by_move["DedBeamLower"]["start_ref"] = f_mats
    # the clip modules (fix round 2): replace clips by move name or add new ones
    ctx = argparse.Namespace(rig=rig, prof=prof, n=n, chg=chg, fire=fire, fire_l=fire_l, fire_r=fire_r,
                             n_mats=n_mats, f_mats=f_mats, A=sys.modules[__name__],
                             evaluate=lambda pose: _eval(rig, prof, pose))
    for fn_ in _mod("clips"):
        for c in fn_(ctx):
            if c["move"] in by_move:
                clips[clips.index(by_move[c["move"]])] = c
            else:
                clips.append(c)
            by_move[c["move"]] = c
    clips = [wrap(c, prof, rig) for c in clips]

    report = ["Garagon animation set (suit-actor clips), offline checks", "joint file: %s" % os.path.abspath(args.rest),
              "height %.1f m, leg %.2f m, rest spine lean %.1f deg" % (rig.height, rig.leg_len, rig.spine_lean_deg()),
              "optional bones with a joint: %s" % (", ".join(b for b in R.EXTRA_BONES if rig.has[b]) or "none"),
              "ground contact of the fall and the tail: %s" % (
                  "the mesh, %s (LOD %.3g, %d points)" % (MESH.path, MESH.resolution, len(MESH.pts)) if MESH is not None
                  else "rough capsules (no model P3D beside the joint file)"),
              "settings: " + json.dumps(prof, sort_keys=True), ""]
    timing = {"format": "ded-anim-timing/1", "creature": "garagon", "rest": os.path.abspath(args.rest), "height_m": rig.height,
              "leg_m": rig.leg_len, "frame": "[right, forward, up] metres from the unit's position, unit facing forward",
              "turn_rate_rad_s": prof["turn_rate"], "clips": []}
    failures = []
    prefix = "\\%s\\anim\\" % args.addon

    def write(file_stem, frames, step, looped):
        path = os.path.join(args.out, file_stem + ".rtm")
        anim = rtm_io.new_animation(R.BONES, [(t, [R.to12(m[b]) for b in R.BONES]) for t, m in frames], step)
        rtm_io.write_rtm(anim, path, verify=True, require_bones=R.BONES, looped=looped)
        back = rtm_io.read_rtm(path, strict=True)
        return rtm_io.describe(back)

    tail_floor = -0.02 * rig.height
    holds = {}
    written = {}
    for clip in clips:
        keys, fit = G.build_keys(rig, clip)
        written[clip["move"]] = len(keys)
        step = clip.get("step", (0.0, 0.0, 0.0))
        desc = write(clip["file"], keys, step, clip["looped"])
        chk = G.check_clip(rig, clip, keys, n_mats)
        chk.update(fit)
        events = []
        for label, phase, what in clip["events"]:
            mats = G.sample(keys, phase, clip["looped"])
            ph = phase % 1.0 if clip["looped"] else phase
            events.append({"name": label, "phase": round(ph, 4), "t": round(ph * clip["secs"], 3),
                           "key": round(ph * clip["keys"], 2), "pos": R.script_xyz(rig.point(mats, what))})
        events.sort(key=lambda e: e["t"])
        entry = {"move": clip["move"], "file": "%s%s.rtm" % (prefix, clip["file"]), "secs": clip["secs"],
                 "looped": clip["looped"], "keys": clip["keys"], "step_m": round(-step[2], 4), "events": events}
        if "gait" in clip:
            entry["speed_m_s"] = round(-step[2] / clip["secs"], 4)
            entry["slowest"] = prof["walk_slowest"]
        entry.update(clip.get("timing_extra") or {})
        timing["clips"].append(entry)
        for fn_ in _mod("check"):
            fn_(ctx, clip, keys, report, failures)
        tl = tail_low(rig, keys)
        report.append("%s  (%s, %.1f s, %s)" % (clip["move"], desc, clip["secs"], "loop" if clip["looped"] else "one shot"))
        if clip["move"] in ("DedBeamHold", "GarBeamHoldL", "GarBeamHoldR"):
            # the beam leaves the mouth: how far it wanders while he holds, and where it points
            mp = np.array([rig.point(m, "mouth") for _t, m in keys])
            wob = float(np.max(np.linalg.norm(mp - mp.mean(axis=0), axis=1)))
            mz = [muzzle(rig, m) for _t, m in keys]
            jaw = math.degrees(math.acos(max(-1.0, min(1.0, (float(np.trace(keys[0][1]["hlava"][:3, :3].T @ keys[0][1]["ded_jaw"][:3, :3])) - 1.0) / 2.0))))
            holds[clip["move"]] = {"aim": clip.get("aim", 0.0), "mouth": R.script_xyz(mp.mean(axis=0)),
                                   "yaw": float(np.mean([a for a, _b in mz])), "pitch": float(np.mean([b for _a, b in mz])),
                                   "jaw": jaw, "wander": wob}
            report.append("    mouth wanders %.2f m from its mean while he holds the breath; mouth %s (right, forward, up); "
                          "muzzle %+.1f deg yaw (+ = his left), %+.1f deg pitch; jaw open %.0f deg"
                          % (wob, holds[clip["move"]]["mouth"], holds[clip["move"]]["yaw"], holds[clip["move"]]["pitch"], jaw))
            if wob > 0.5:
                failures.append("%s: the mouth wanders %.2f m" % (clip["move"], wob))
            if jaw < 34.0:
                failures.append("%s: the jaw is open only %.0f deg" % (clip["move"], jaw))
        if clip["move"] in ("DedWalk", "DedTurnL") and (clip.get("gait") or clip.get("turn")):
            gait_report(rig, clip, keys, n_mats, report)
        if chk.get("keys_added"):
            report.append("    %d keys added where a bone turned more than %.1f deg between two keys (%d keys written, uneven times)"
                          % (chk["keys_added"], clip["key_step_max"], chk["keys_written"]))
        report.append("    largest key step %.1f deg, fastest bone %.0f deg/s, pelvis lowered for reach %.3f m, "
                      "leg stretch %.4f m, lowest sole %.3f m, lowest tail tip %.2f m" % (
                          chk["max_key_step_deg"], chk["max_bone_turn_deg_s"], chk["pelvis_lowered_m"],
                          chk["leg_stretch_m"], chk["lowest_sole_m"], tl))
        report.append("    fastest points, m/s: " + ", ".join("%s %.1f" % kv for kv in chk["max_speed_m_s"].items()))
        if "planted_slide_m" in chk:
            report.append("    planted foot slide over a stance: %.4f m" % chk["planted_slide_m"])
            if chk["planted_slide_m"] > 0.02:
                failures.append("%s: a planted foot slides %.3f m" % (clip["move"], chk["planted_slide_m"]))
        if "start_gap_m" in chk:
            report.append("    start is %.3f m from its reference pose, end %.3f m" % (chk["start_gap_m"], chk["end_gap_m"]))
            if chk["start_gap_m"] > 0.05 or chk["end_gap_m"] > 0.05:
                failures.append("%s: does not start or end on its reference pose" % clip["move"])
        if chk["leg_stretch_m"] > 1e-4:
            failures.append("%s: a foot is out of reach by %.3f m" % (clip["move"], chk["leg_stretch_m"]))
        if chk["lowest_sole_m"] < -0.02:
            failures.append("%s: a sole goes %.3f m under the ground" % (clip["move"], -chk["lowest_sole_m"]))
        if chk["max_key_step_deg"] > 15.0:
            failures.append("%s: %.1f degrees between two keys (add keys)" % (clip["move"], chk["max_key_step_deg"]))
        if tl < tail_floor:
            failures.append("%s: the tail tip goes %.2f m under the ground" % (clip["move"], -tl))

    # The fall.
    die, fr = build_fall(rig, prof, n)
    step_deg = 0.0
    step_at = (0.0, "")      # [garagon round 3, DEATH] where the largest key step is (s, bone)
    for i in range(len(die) - 1):
        for b in R.BONES:
            d_ = R.rot_angle_deg(die[i][1][b][:3, :3].T @ die[i + 1][1][b][:3, :3])
            if d_ > step_deg:
                step_deg, step_at = d_, (die[i][0] * prof["die_secs"], b)
    report.append("DedDying  (%s, %.1f s, one shot)" % (write("ded_die", die, (0, 0, 0), False), prof["die_secs"]))
    report.append("    the fall: knees buckle, he twists and topples to his %s and %.0f deg back; largest key step %.1f deg"
                  " (%s at %.2f s); %d keys, the blow at %.2f s"
                  % ("right" if prof["fall_side"] == "p" else "left", prof["fall_back"], step_deg, step_at[1], step_at[0],
                     fr["keys"], fr.get("t_hit", 0.0)))
    report.append("    lying (" + ("the mesh" if MESH is not None else "rough capsules") + "): lowest part %.2f m; trunk, shoulder and hip %.2f m (trunk alone %.2f m); head %.2f m, "
                  "tail %s, arms %.2f m, legs %.2f m above the ground"
                  % (fr["final_low_all"], fr["final_low_support"], fr["final_low_trunk"], fr["final_low_head"],
                     ("%.2f m" % fr["final_low_tail"]) if fr["final_low_tail"] < 1e8 else "(none)",
                     fr["final_low_arm"], fr["final_low_leg"]))
    if step_deg > 15.0:
        failures.append("DedDying: %.1f degrees between two keys" % step_deg)
    if fr["final_low_support"] - fr["final_low_all"] > 0.5:
        failures.append("DedDying: lying, a limb props him %.2f m off the ground" % (fr["final_low_support"] - fr["final_low_all"]))
    # with the mesh the trunk core sits inside broad shoulders, hips and arms: judge it against his height
    if fr["final_low_trunk"] - fr["final_low_support"] > (0.15 if MESH is not None else 0.12) * rig.height:
        failures.append("DedDying: lying, the trunk hangs %.2f m over the ground" % (fr["final_low_trunk"] - fr["final_low_support"]))
    report.append("DedDead  (%s)" % write("ded_dead", [(0.0, die[-1][1])], (0, 0, 0), None))
    timing["clips"].append({"move": "DedDying", "file": "%sded_die.rtm" % prefix, "secs": prof["die_secs"],
                            "looped": False, "keys": fr["keys"], "step_m": 0.0, "events": []})

    timing["poses"] = {
        "normal": {k: R.script_xyz(rig.point(n_mats, k)) for k in ("furnace", "head_top", "mouth", "throat")},
        "tall": {k: R.script_xyz(rig.point(f_mats, k)) for k in ("furnace", "head_top", "mouth", "throat")},
    }
    tail_root_bone = "ded_tail1" if rig.has["ded_tail1"] else "bricho"
    timing["poses"]["normal"]["tail_root"] = R.script_xyz(R.apply(n_mats[tail_root_bone], rig.piv[tail_root_bone]))
    report.append("")
    report.append("normal carriage: top of head %.1f m, mouth %s, throat %s" % (
        timing["poses"]["normal"]["head_top"][2], timing["poses"]["normal"]["mouth"], timing["poses"]["normal"]["throat"]))
    report.append("breath (fire pose): top of head %.1f m, mouth %s" % (timing["poses"]["tall"]["head_top"][2],
                                                                          timing["poses"]["tall"]["mouth"]))
    walk = next(c for c in timing["clips"] if c["move"] == "DedWalk")
    report.append("walk: %.2f m per cycle in %.1f s = %.2f m/s (%.1f km/h); slowest %.2f m/s; a footfall every %.1f s" % (
        walk["step_m"], walk["secs"], walk["speed_m_s"], walk["speed_m_s"] * 3.6, walk["speed_m_s"] * prof["walk_slowest"],
        0.5 * walk["secs"]))
    sweep = next(c for c in timing["clips"] if c["move"] == "GarTailSweep")
    tips = [e for e in sweep["events"] if e["name"].startswith("tail_")]
    tr = timing["poses"]["normal"]["tail_root"]
    pts = [e["pos"] for e in tips if e["name"][5:].isdigit()]
    angs = [math.degrees(math.atan2(q[0] - tr[0], -(q[1] - tr[1]))) for q in pts]
    rads = [math.hypot(q[0], q[1]) for q in pts]
    ups = [q[2] for q in pts]
    report.append("tail sweep: about the tail root the tip goes from %.0f to %.0f deg (0 = straight behind, + = his right); "
                  "%.1f to %.1f m from his feet, %.1f to %.1f m up" % (angs[0], angs[-1], min(rads), max(rads), min(ups), max(ups)))
    written["DedDying"], written["DedDead"] = len(die), 1
    total = sum(written.values()) * len(R.BONES)
    report.append("matrices in all clips as written (keys added for big turns counted): %d (the engine's RTM cache "
                  "holds 32000; GarBeamHoldC reuses DedBeamHold's clip)" % total)
    if total > 32000:
        report.append("WARNING: over the cache: the engine evicts and reloads clips (a hitch, not a failure)")
    report.append("")
    report.append("FAILED: " + "; ".join(failures) if failures else "all offline checks passed")

    with open(os.path.join(args.out, "ded_anim_report.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(report) + "\n")
    with open(os.path.join(args.out, "ded_anim_timing.json"), "w", encoding="utf-8") as fh:
        json.dump(timing, fh, indent=1)
    G.write_hpp(os.path.join(args.out, "ded_anim_gen.hpp"), timing, prof)
    G.write_sqf(os.path.join(args.out, "ded_anim_timing.sqf"), timing, prof)
    G.write_md(os.path.join(args.out, "FOOTFALLS.md"), timing, prof)
    retitle(args.out)
    append_sqf(os.path.join(args.out, "ded_anim_timing.sqf"), timing, prof, holds)
    write_extra_hpp(os.path.join(args.out, "gar_moves_extra.hpp"), timing, prefix)
    print("\n".join(report))
    if failures:
        raise SystemExit(1)


def retitle(out):
    """The shared writers name Dedushka and gen_ded_anim.py in their headers; say who wrote these."""
    for name in ("ded_anim_gen.hpp", "ded_anim_timing.sqf", "FOOTFALLS.md"):
        path = os.path.join(out, name)
        text = open(path, encoding="utf-8").read()
        text = text.replace("gen_ded_anim.py", "gen_gar_anim.py (garagon\\anim)").replace("Dedushka", "Garagon")
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(text)


def _arr(v):
    if isinstance(v, (list, tuple)):
        return "[" + ", ".join(_arr(x) for x in v) + "]"
    if isinstance(v, str):
        return '"%s"' % v
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, float):
        text = ("%.4f" % v).rstrip("0").rstrip(".")
        return "0" if text in ("-0", "") else text
    return str(v)


def append_sqf(path, timing, prof, holds):
    """Garagon's own globals, put in before the shared table's last line (KJ_animLoaded = true;)."""
    clips = {c["move"]: c for c in timing["clips"]}
    sweep, rise, beat = clips["GarTailSweep"], clips["DedBeamRise"], clips["GarBeat"]
    ev = {e["name"]: e for e in sweep["events"]}
    path_pts = [[e["t"], e["pos"]] for e in sweep["events"] if e["name"][5:].isdigit()]
    lines = [
        "// ---- Garagon (gen_gar_anim.py) -------------------------------------------------------------",
        "// The tail sweep (names the integration lane reads): seconds GarTailSweep takes, the tail root in the",
        "// normal carriage, and [seconds, tail tip [right, forward, up]] samples across the sweep (the crush",
        "// lane hits what the tip passes). The tip goes round from behind him on one side to the other side.",
        "KJ_animTailSecs = %s;" % _arr(float(sweep["secs"])),
        "KJ_animTailRoot = %s;" % _arr(timing["poses"]["normal"]["tail_root"]),
        "KJ_animTailPath = %s;" % _arr(path_pts),
        "KJ_animTailSide = %s;" % _arr("R" if prof["tail_sweep_to"] == "p" else "L"),
        "KJ_animTailWound = %s;" % _arr(float(ev["tail_wound"]["t"])),
        "// The breath: seconds into DedBeamRise of each chest heave (light a fin wave on each), the thrust into",
        "// the fire pose, the mouth in the fire pose, and the throat (the weak spot) in the normal and the fire pose.",
        "KJ_animGarWaves = %s;" % _arr([float(e["t"]) for e in rise["events"] if e["name"].startswith("wave")]),
        "KJ_animGarThrust = %s;" % _arr(float(next(e["t"] for e in rise["events"] if e["name"] == "thrust"))),
        "KJ_animGarMouthFire = %s;" % _arr(timing["poses"]["tall"]["mouth"]),
        "KJ_animGarThroat = %s;" % _arr(timing["poses"]["normal"]["throat"]),
        "KJ_animGarThroatFire = %s;" % _arr(timing["poses"]["tall"]["throat"]),
        "// GarBeat (fix round): the beat before the breath. Seconds it takes, and [event, seconds, [right, forward,",
        "// up]] (mouth, the heave at the throat). Play it from the idle; it ends on the normal carriage, where",
        "// DedBeamRise starts (the moves class lets it blend straight into DedBeamRise).",
        "KJ_animGarBeatSecs = %s;" % _arr(float(beat["secs"])),
        "KJ_animGarBeat = %s;" % _arr([[e["name"], e["t"], e["pos"]] for e in beat["events"]]),
        "// The aim holds (fallback for the engine aim layer): [move, muzzle yaw deg (+ = his left), mouth",
        "// [right, forward, up], muzzle pitch deg]. Same loop length as DedBeamHold (KJ_animBeamHoldSecs), same",
        "// mouth height and jaw. GarBeamHoldC is DedBeamHold's clip with the slow aim blend.",
        "KJ_animGarAimSecs = %s;" % _arr(float(clips["DedBeamHold"]["secs"])),
        "KJ_animGarAim = %s;" % _arr([[mv if mv != "DedBeamHold" else "GarBeamHoldC", round(h["yaw"], 2), h["mouth"], round(h["pitch"], 2)]
                                      for mv, h in sorted(holds.items(), key=lambda kv: -kv[1]["yaw"])]),
        ""]
    for fn_ in _mod("sqf_lines"):
        lines += list(fn_(timing, prof, holds)) + [""]
    text = open(path, encoding="utf-8").read()
    marker = "KJ_animLoaded = true;"
    if marker not in text:
        raise SystemExit("ded_anim_timing.sqf: no %r line to put Garagon's globals before" % marker)
    text = text.replace(marker, "\n".join(lines) + marker)
    with open(path, "w", encoding="utf-8") as fh:
        fh.write(text)
    # the extra moves' lengths for the moves class, beside the shared numbers
    hpp = os.path.join(os.path.dirname(path), "ded_anim_gen.hpp")
    with open(hpp, "a", encoding="utf-8") as fh:
        fh.write("// Garagon's extra moves: seconds (negative speed).\n#define GAR_SPD_TAILSWEEP -%s\n#define GAR_SPD_BEAT -%s\n"
                 % (_secs_txt(sweep["secs"]), _secs_txt(beat["secs"])))


def _secs_txt(v):
    return ("%.3f" % v).rstrip("0").rstrip(".")


AIM_BLEND = 0.5        # 1 / seconds: the aim holds blend into one another over 2 s (a slow head sweep)


def write_extra_hpp(path, timing, prefix):
    clips = {c["move"]: c for c in timing["clips"]}
    holds = ["GarBeamHoldL", "GarBeamHoldC", "GarBeamHoldR"]

    def hold(name, rtm):
        others = [h for h in holds if h != name] + ["DedBeamHold"]
        to = ", ".join('"%s", DED_COST' % h for h in others) + ', "DedBeamLower", DED_COST'
        return ["        class %s : DedBase" % name,
                "        {",
                "            actions = \"DedBeamActions\";",
                "            file = %s;" % rtm,
                "            speed = DED_SPD_HOLD;",
                "            interpolationSpeed = GAR_BLEND_AIM;",
                "            interpolateFrom[] = {\"DedBeamHold\", DED_COST, \"DedBeamRise\", DED_COST};",
                "            interpolateTo[] = {%s};" % to,
                "        };"]
    defines = [
        "// Garagon's extra moves, written by gen_gar_anim.py (garagon\\anim). Do not edit: rerun the generator.",
        "// gen_config.py puts these states into CfgMovesGaragon >> States before the beam states and adds each",
        "// to DedDying's interpolateFrom[] (he can die out of any of them).",
        "// Clip paths: the shared placeholder prefix, rewritten by the build like every other clip path.",
        "#define GAR_RTM_TAILSWEEP \"%sgar_tailsweep.rtm\"" % prefix,
        "#define GAR_SPD_TAILSWEEP -%s" % _secs_txt(clips["GarTailSweep"]["secs"]),
        "#define GAR_RTM_BEAT \"%sgar_beat.rtm\"" % prefix,
        "#define GAR_SPD_BEAT -%s" % _secs_txt(clips["GarBeat"]["secs"]),
        "#define GAR_RTM_HOLDL \"%sgar_beamhold_l.rtm\"" % prefix,
        "#define GAR_RTM_HOLDR \"%sgar_beamhold_r.rtm\"" % prefix,
        "#define GAR_BLEND_AIM %s" % AIM_BLEND,
    ]
    for fn_ in _mod("hpp_defines"):
        defines += list(fn_(timing, prefix))
    blocks = {
        "GarTailSweep": [
            "        // the tail sweep: an act (in from any loop, out to the idle)",
            "        class GarTailSweep : DedAct",
            "        {",
            "            file = GAR_RTM_TAILSWEEP;",
            "            speed = GAR_SPD_TAILSWEEP;",
            "        };"],
        "GarBeat": [
            "        // the beat before the breath: an act that may run straight on into DedBeamRise (it ends on the",
            "        // normal carriage, where the rise starts), or back to the idle",
            "        class GarBeat : DedAct",
            "        {",
            "            file = GAR_RTM_BEAT;",
            "            speed = GAR_SPD_BEAT;",
            "            interpolateTo[] = {\"DedBeamRise\", DED_COST, \"DedIdle\", DED_COST};",
            "        };"],
        "GarRoarEnd": [
            "        // the roar after the breath is cut off (lead, fix round): DedRoar's clip as an act that may also",
            "        // start straight out of the beam hold and the aim holds, then back to the idle, so the breath can",
            "        // end on a roar without playing DedBeamLower first",
            "        class GarRoarEnd : DedAct",
            "        {",
            "            file = DED_RTM_ROAR;",
            "            speed = DED_SPD_ROAR;",
            "            interpolateFrom[] = {\"DedIdle\", DED_COST_ACT, \"DedWalk\", DED_COST_ACT, \"DedStride\", DED_COST_ACT, "
            "\"DedTurnL\", DED_COST_ACT, \"DedTurnR\", DED_COST_ACT, \"DedBeamHold\", DED_COST, \"GarBeamHoldL\", DED_COST, "
            "\"GarBeamHoldC\", DED_COST, \"GarBeamHoldR\", DED_COST};",
            "        };"],
        "GarBeamHoldL": ["        // the aim holds: the breath held turned left / centre / right, loops of DedBeamHold's length. They",
                         "        // blend into one another over 1 / GAR_BLEND_AIM seconds. A script keeps one going by queuing its",
                         "        // cycles (playMove, like the walk); left alone after a cycle he falls back to DedBeamHold (centre)."]
                        + hold("GarBeamHoldL", "GAR_RTM_HOLDL"),
        "GarBeamHoldC": hold("GarBeamHoldC", "DED_RTM_HOLD"),
        "GarBeamHoldR": hold("GarBeamHoldR", "GAR_RTM_HOLDR"),
    }
    for fn_ in _mod("hpp_states"):
        blocks.update(fn_(timing, prefix))
    lines = list(defines)
    for name, block in blocks.items():
        lines += list(block)
    lines.append("")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines))


if __name__ == "__main__":
    main()
