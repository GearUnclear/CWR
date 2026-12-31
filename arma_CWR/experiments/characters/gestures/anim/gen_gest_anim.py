"""Generate the cold-open soldier gesture clips (Bonfire trailer, CO-3 to B01).

    python gen_gest_anim.py [--out <dir>] [--only name ...]

Soldier A (SoldierEB, SAFE, rifle slung: the stock "Stand", bezstanistat.rtm) and soldier B (sitting
against the sandbags: the stock sit, bezsedi.rtm frame 0, which EffectStandSitDownVer2 plays). Every
clip is keyed as joint rotations on top of that stock base pose, so it starts and ends exactly on it.
The base poses and rest joints are Bohemia data read from the local extracts, so the RTMs written here
are Bohemia-derived and stay local game data (never in the repo). This file holds only the motion.

Set geometry the clips are keyed for (gen_coldopen_dusk.py, K = 305): the hen stops 5.6 m in front of A,
1.5 degrees to his left, on the ground; B sits 3.0 m from A, 16 degrees to A's left; A is 59 degrees to B's
right and 14 degrees above B's eye line. Timing against the voice files: see clips.json "cue".
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from scipy.spatial.transform import Rotation, Slerp

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gest_rig as G  # noqa: E402
from gest_rig import add, merge, keyed, sample, apply_layer, breath, wave, bump, tremor, env  # noqa: E402,F401

REF = r"D:\Arma_CWA_worktrees\kaiju-notes\priest\ref\Anim"
REST = r"D:\Arma_CWA_worktrees\kaiju-notes\priest\anim\stock_rest.json"
DEF_OUT = r"D:\Arma_CWA_worktrees\kaiju-notes\soldier-gestures\anim\rtm"
FPS = 30

LAGS = [
    ("sh_up", 0.0), ("sh_fw", 0.0),
    ("ua_e", 0.03), ("ua_z", 0.03),
    ("fa_e", 0.07), ("fa_z", 0.07), ("pron", 0.09),
    ("wext", 0.11), ("wdev", 0.11),
    ("hlava_", 0.0), ("krk_", 0.0),
    ("hrudnik_", 0.02), ("zebra_", 0.01),
]
# B is slow: his head trails his neck, his hand trails his forearm
LAGS_B = [
    ("sh_up", 0.0), ("sh_fw", 0.0),
    ("ua_e", 0.04), ("ua_z", 0.04),
    ("fa_e", 0.08), ("fa_z", 0.08), ("pron", 0.10),
    ("wext", 0.13), ("wdev", 0.13),
    ("hlava_", 0.12), ("krk_", 0.06),
    ("hrudnik_", 0.02), ("zebra_", 0.01),
]
# the snap: the head leads everything
LAGS_SNAP = [
    ("hlava_", -0.0), ("krk_", 0.0),
    ("sh_up", 0.02), ("sh_fw", 0.02),
    ("ua_e", 0.04), ("ua_z", 0.04),
    ("fa_e", 0.08), ("fa_z", 0.08), ("pron", 0.09),
    ("wext", 0.10), ("wdev", 0.10),
    ("hrudnik_", 0.03), ("zebra_", 0.03), ("bricho_", 0.04), ("hip_", 0.04),
]


def stand_skeleton():
    return G.Skeleton(os.path.join(REF, "bezstanistat.rtm"), 0, REST, weapon_on="zebra")


def sit_skeleton():
    return G.Skeleton(os.path.join(REF, "bezsedi.rtm"), 0, REST, weapon_on="lruka")


# ---------------------------------------------------------------------------
# A: the point


def a_poses(sk):
    s = sk.base_pose()
    pa = {k: s[k] for k in ("pua_e", "pua_z", "pfa_e", "pfa_z", "lua_e", "lua_z", "lfa_e", "lfa_z")}
    # panel 1: "no spot beat" -> a fast, big head snap to the hen with the chest coming up alert
    spot = add(s, hlava_p=16.0, krk_p=6.0, hlava_y=-4.0, krk_y=-1.5, lsh_up=4.0, psh_up=4.0, hrudnik_p=-2.5,
               zebra_p=-1.0, hrudnik_y=-3.0, hip_y=0.006)
    wind = merge(add(s, hlava_p=9.0, krk_p=3.0, hlava_y=-2.0, hrudnik_p=4.0, zebra_p=2.0, hip_y=-0.03,
                     hip_z=0.01, lsh_up=2.0, psh_up=5.0, hrudnik_y=-4.0, zebra_y=-2.0),
                 pua_e=42.0, pua_z=55.0, pfa_e=72.0, pfa_z=100.0,
                 lua_e=28.0, lua_z=40.0, lfa_e=88.0, lfa_z=95.0)
    # the point: right arm out at the hen, near level and a little out to his right so it clears his torso from
    # any side (r2 in game: a 27 deg down, inward point read as a fist at the chest); a moderate lean in; left fist
    # low at the hip, slightly forward (r2: a fist at the belt read as both hands in front of the belly)
    point = merge(add(s, bricho_p=2.0, zebra_p=4.0, hrudnik_p=6.0, krk_p=1.0, hlava_p=4.0, hlava_y=-2.0,
                      hip_y=-0.02, hip_z=0.035, hip_p=-1.0, psh_fw=3.0, psh_up=0.0, lsh_up=2.0,
                      hrudnik_y=4.0, zebra_y=2.0),
                  # panel 1: "wrist droops into a claw" -> the hand straightened up out of the stock fist curl
                  pua_e=85.0, pua_z=68.0, pfa_e=86.0, pfa_z=84.0, ppron=-10.0, pwext=-32.0,
                  lua_e=18.0, lua_z=55.0, lfa_e=62.0, lfa_z=88.0, lpron=10.0)
    return s, spot, wind, point


def a_point_keys(sk, end_hold):
    """The shout: CHIC (clip 0.55), ken, JOCK (1.50), the held EEEY to 2.6. Call it 0.45 s before the line."""
    s, spot, wind, point = a_poses(sk)
    chic = add(point, hip_y=0.012, pua_e=3.0, pfa_e=2.0, psh_fw=2.0, hlava_p=-3.0, krk_p=-1.0, lsh_up=1.5,
               psh_up=1.5)
    ken = add(point, hip_y=-0.005, pua_e=-1.0, hlava_p=-1.0)
    dip = add(point, hip_y=-0.04, hip_z=0.01, pfa_e=-22.0, pua_e=-6.0, psh_fw=-2.0, hrudnik_p=2.0, lsh_up=-1.0,
              psh_up=-1.0, lfa_e=10.0, lua_e=5.0)
    jock = add(point, hip_y=0.018, pua_e=6.0, pfa_e=3.0, psh_fw=4.0, psh_up=3.0, lsh_up=3.0, hrudnik_p=-2.0,
               krk_p=-3.0, hlava_p=-7.0, lfa_e=-18.0, lua_e=-6.0)
    eey = add(point, hip_y=-0.005, pua_e=8.0, pfa_e=4.0, psh_fw=3.0, psh_up=2.5, hrudnik_p=1.0, krk_p=-2.0,
              hlava_p=-6.0, hlava_r=4.0, lfa_e=-10.0, lua_e=-3.0, bricho_p=1.0)
    hold = add(point, hip_y=-0.006, pua_e=4.0, hlava_p=-2.0, hlava_r=5.0, psh_up=1.0, lsh_up=0.5)
    keys = [(0.0, s), (0.12, spot), (0.28, wind), (0.45, point), (0.68, chic), (0.92, ken), (1.30, dip),
            (1.50, jock), (1.85, eey), (2.30, eey), (2.6, hold)]
    if end_hold:
        return keys, 2.6, hold
    sag = add(hold, pua_e=-14.0, pfa_e=-10.0, psh_fw=-4.0, hrudnik_p=-2.0, hlava_p=2.0, hip_y=0.002)
    down = add(s, psh_up=-1.5, lsh_up=-1.0, hlava_p=3.0, pua_e=4.0, pfa_e=4.0)
    keys = keys[:-1] + [(2.45, eey), (2.75, sag), (3.15, down), (3.5, s)]
    return keys, 3.5, None


def a_wobble(t, T, t0, t1):
    """Excited vibrato of the pointing arm and a bit of the head during the held shout."""
    e = bump(t, t0, t1) if t1 > t0 else 0.0
    return {"pua_e": e * tremor(t, T, 41, 0.7), "pfa_e": e * tremor(t, T, 42, 0.9),
            "pua_z": e * tremor(t, T, 43, 0.6), "hlava_p": e * tremor(t, T, 44, 0.5),
            "hrudnik_p": e * tremor(t, T, 45, 0.25)}


def a_clips(sk):
    out = {}
    s = sk.base_pose()
    keys, T, hold = a_point_keys(sk, end_hold=True)
    kf = keyed(keys, T, LAGS_SNAP)
    out["gest_a_point"] = (sample(lambda t: apply_layer(kf(t), a_wobble(t, T, 1.55, 2.5)), T, FPS), False, T)
    keys2, T2, _ = a_point_keys(sk, end_hold=False)
    kf2 = keyed(keys2, T2, LAGS_SNAP)
    out["gest_a_point_yell"] = (sample(lambda t: apply_layer(kf2(t), a_wobble(t, T2, 1.55, 2.5)), T2, FPS), False, T2)

    # the hold loop: pleased with himself, two little "heh" bobs, breathing; arm stays out
    TH = 3.0

    def hold_fn(t):
        b = breath(t, TH)
        heh = bump(t, 0.15, 0.5) + 0.8 * bump(t, 0.55, 0.9)
        jab = bump(t, 0.2, 0.45) + 0.8 * bump(t, 0.6, 0.85)
        glance = bump(t, 1.1, 2.6)  # panel 1: "pleased": a look over to B and back, chest out
        layer = {"hrudnik_p": -0.8 * b + 3.0 * heh - 2.5 * glance, "zebra_p": -0.4 * b - 1.0 * glance,
                 "lsh_up": 0.8 * b + 4.0 * heh, "psh_up": 0.6 * b + 3.0 * heh,
                 "hlava_p": 0.5 * b - 3.0 * heh - 4.0 * glance, "hlava_y": -22.0 * glance, "krk_y": -8.0 * glance,
                 "hlava_r": 0.8 * wave(t, TH) - 4.0 * glance,
                 "pua_e": -0.6 * b + 4.0 * jab + tremor(t, TH, 51, 0.35) - 2.0 * glance,
                 "pfa_e": 6.0 * jab + tremor(t, TH, 52, 0.45), "psh_fw": 3.0 * jab,
                 "hip_y": -0.015 * heh, "bricho_r": 0.4 * wave(t, TH)}
        return apply_layer(hold, layer)

    out["gest_a_point_hold"] = (sample(hold_fn, TH, FPS), True, TH)

    # the sink: "Man, shut up." lands; a beat, then the arm deflates to his side, shoulders drop
    TS = 2.4
    beat = add(hold, pua_e=-1.0, hlava_p=1.0)
    half = add(hold, pua_e=-30.0, pua_z=-20.0, pfa_e=-35.0, pfa_z=-15.0, psh_fw=-4.0, psh_up=-3.0, lsh_up=-2.0,
               hrudnik_p=-3.0, zebra_p=-2.0, bricho_p=-1.0, hlava_p=4.0, hip_y=0.006)
    low = add(s, psh_up=-3.0, lsh_up=-2.5, hrudnik_p=1.5, hlava_p=4.0, pua_e=5.0, pfa_e=-6.0, pfa_z=-8.0)
    # the head is left to doWatch in this state (head = headDefault): keep the base head values
    for k in ("hlava_p", "hlava_y", "hlava_r", "krk_p", "krk_y", "krk_r"):
        beat[k] = half[k] = low[k] = s[k]
    hold_nohead = dict(hold)
    for k in ("hlava_p", "hlava_y", "hlava_r", "krk_p", "krk_y", "krk_r"):
        hold_nohead[k] = s[k]
    kf = keyed([(0.0, hold_nohead), (0.35, beat), (1.15, half), (1.9, low), (TS, s)], TS, LAGS)
    out["gest_a_point_sink"] = (sample(kf, TS, FPS), False, TS)

    # the startle: a jolt (shoulders up, head ducks, hands come up), then a half step back with the right foot
    TA = 0.7
    jolt = merge(add(s, psh_up=16.0, lsh_up=15.0, hrudnik_p=10.0, zebra_p=4.0, krk_p=12.0, hlava_p=9.0,
                     hip_y=-0.06, hip_z=0.025, hlava_y=4.0, hrudnik_y=3.0),
                 pua_e=72.0, pua_z=62.0, pfa_e=150.0, pfa_z=110.0, pwext=-15.0,
                 lua_e=68.0, lua_z=64.0, lfa_e=148.0, lfa_z=112.0, lwext=-15.0)
    lift = add(jolt, pft_y=0.09, pft_z=0.08, pft_p=12.0, hip_z=0.04, hip_y=-0.01, hip_r=-2.5, hrudnik_p=-2.0)
    land = add(jolt, pft_z=0.21, hip_z=0.085, hip_y=-0.025, hip_r=-1.0, hrudnik_p=-3.0, psh_up=-3.0, lsh_up=-3.0,
               krk_p=-3.0, hlava_p=-4.0, hlava_y=-2.0)
    endp = add(land, hip_y=-0.01, psh_up=-1.5, lsh_up=-1.5, pua_e=-6.0, lua_e=-6.0)
    lags_fast = [(k, v * 0.4) for k, v in LAGS]
    kf = keyed([(0.0, s), (0.07, jolt), (0.22, lift), (0.38, land), (0.55, endp), (TA, endp)], TA, lags_fast)
    out["gest_a_startle"] = (sample(kf, TA, FPS), False, TA)

    # B's standing startle variant (if B stands): a hunch with both hands to the helmet, no step, a turn away
    TB = 0.7
    cover = merge(add(s, psh_up=10.0, lsh_up=11.0, hrudnik_p=12.0, zebra_p=6.0, bricho_p=3.0, krk_p=12.0,
                      hlava_p=8.0, hip_y=-0.07, hip_z=0.04, hlava_y=-6.0, hrudnik_y=-8.0, zebra_y=-4.0,
                      hip_yaw=-6.0),
                  pua_e=128.0, pua_z=70.0, pfa_e=150.0, pfa_z=170.0, pwext=-10.0,
                  lua_e=125.0, lua_z=68.0, lfa_e=152.0, lfa_z=172.0, lwext=-10.0)
    jerk = add(s, psh_up=8.0, lsh_up=8.0, hlava_p=-6.0, krk_p=-3.0, hrudnik_p=-2.0, hip_y=0.008)
    endb = add(cover, hip_y=0.01, hrudnik_p=-3.0, krk_p=-4.0, hlava_p=-5.0, hlava_y=10.0)
    kf = keyed([(0.0, s), (0.08, jerk), (0.30, cover), (TB, endb)], TB, lags_fast)
    out["gest_b_startle"] = (sample(kf, TB, FPS), False, TB)
    return out


# ---------------------------------------------------------------------------
# B: sitting


def b_clips(sk):
    out = {}
    s = sk.base_pose()

    # the sit loop: slow breathing, a tiny settle; frame 0 = the stock sit
    TL = 5.0

    def sit_fn(t):
        b = breath(t, TL)
        return apply_layer(s, {"hrudnik_p": -1.2 * b, "zebra_p": -0.5 * b, "lsh_up": 1.0 * b, "psh_up": 0.9 * b,
                               "krk_p": 0.6 * b, "hlava_p": 0.8 * b, "hlava_r": 0.6 * wave(t, TL),
                               "bricho_r": 0.3 * wave(t, TL)})

    out["gest_b_sit"] = (sample(sit_fn, TL, FPS), True, TL)

    # the deadpan: a slow turn of the head to A (59 deg right, 14 deg up), a flat hold ("Man,"), a lazy
    # flick of the right hand off the knee with a little turn-away ("shut up"), then he looks back down.
    T = 3.7
    breath_in = add(s, hrudnik_p=-1.5, lsh_up=1.2, psh_up=1.0, zebra_p=-0.5)
    look = add(s, hlava_y=27.0, krk_y=12.0, hrudnik_y=6.0, zebra_y=2.5, hlava_p=-11.0, krk_p=-7.0, hrudnik_p=-4.0,
               zebra_p=-1.5, hlava_r=-3.0, psh_up=0.5)
    hold = add(look, hlava_p=1.0, hlava_r=-1.0)
    # panel 1: the flick read as "stop" (a forward palm): now a short backhand wave, wrist-led, elbow on the knee
    lift = add(hold, pua_e=2.0, pfa_e=10.0, ppron=30.0, pwext=-15.0, psh_up=1.0)
    flick = add(hold, pua_e=3.0, pfa_e=14.0, pfa_z=-25.0, ppron=65.0, pwext=-48.0, pwdev=22.0,
                psh_up=1.0, hlava_y=-3.0, hlava_r=2.0, hlava_p=1.0)
    drop = add(hold, pfa_e=2.0, ppron=5.0, pwext=-4.0, hlava_y=-2.0, hlava_p=1.0)
    stare = add(hold, hlava_p=2.0, hlava_y=-3.0, hlava_r=-1.0)
    away = add(s, hlava_y=-5.0, krk_y=-1.0, hlava_p=6.0, krk_p=2.0, lsh_up=-2.0, psh_up=-2.5, hrudnik_p=2.0)
    kf = keyed([(0.0, s), (0.28, breath_in), (1.05, look), (1.5, hold), (1.64, lift), (1.8, flick),
                (2.05, drop), (2.75, stare), (3.45, away), (T, s)], T, LAGS_B)
    out["gest_b_deadpan"] = (sample(kf, T, FPS), False, T)

    # the flick only: the script's B who never looks up; a tiny head lift, the hand flick, a sigh
    T = 1.7
    up = add(s, hlava_p=-4.0, krk_p=-1.5, hlava_y=4.0)
    lift = add(up, pua_e=8.0, pfa_e=22.0, ppron=25.0, pwext=-10.0, psh_up=2.0)
    flick = add(up, pua_e=10.0, pua_z=-12.0, pfa_e=30.0, pfa_z=-55.0, ppron=40.0, pwext=-38.0, pwdev=12.0,
                psh_up=1.5, hlava_y=-3.0, hlava_r=2.0)
    sigh = add(s, hlava_p=4.0, krk_p=1.5, lsh_up=-2.0, psh_up=-2.5, hrudnik_p=2.5, pfa_e=3.0)
    kf = keyed([(0.0, s), (0.3, up), (0.5, lift), (0.66, flick), (0.95, sigh), (T, s)], T, LAGS_B)
    out["gest_b_flick"] = (sample(kf, T, FPS), False, T)

    # the seated startle: he jolts awake (head snaps up, shoulders up, hands off the knees, back straight),
    # then turns toward the stand-up; ends on the stock stand-up's first frame (bezvztava.rtm frame 0)
    T = 0.7
    jolt = add(s, hlava_p=-16.0, krk_p=-8.0, hrudnik_p=-10.0, zebra_p=-5.0, bricho_p=-3.0, psh_up=12.0, lsh_up=11.0,
               pua_e=10.0, lua_e=12.0, pfa_e=25.0, lfa_e=28.0, hlava_y=-6.0)
    look = add(jolt, hlava_y=14.0, krk_y=5.0, hrudnik_p=4.0, psh_up=-4.0, lsh_up=-4.0)
    kf = keyed([(0.0, s), (0.07, jolt), (0.3, look), (T, look)], T, [(k, v * 0.3) for k, v in LAGS_B])
    out["gest_b_startle_sit"] = (sample(kf, T, FPS), False, T)
    return out


# ---------------------------------------------------------------------------


def crossfade_to(sk, poses, target_path, target_frame, t_from, duration, t_to=None):
    """The clip's matrices, crossfaded (rotation slerp, position lerp) to a stock frame over [t_from, end]."""
    tgt = G.rtm_io.read_rtm(target_path)
    T = {n.lower(): G.to4(m) for n, m in zip(tgt.bone_names, tgt.frames[target_frame].matrices)}
    n = len(poses)
    frames = []
    for i, p in enumerate(poses):
        t = i * duration / (n - 1)
        m, _ = sk.matrices(p)
        t_end = duration if t_to is None else t_to
        a = 0.0 if t <= t_from else min(1.0, (t - t_from) / (t_end - t_from))
        a = a * a * (3 - 2 * a)
        mm = {}
        for b, m0 in m.items():
            if a <= 0:
                mm[b] = m0
                continue
            m1 = T[b]
            # RTM matrices may carry scale; slerp the orthonormal part, lerp the rest
            r = Rotation.from_matrix(np.stack([_ortho(m0[:3, :3]), _ortho(m1[:3, :3])]))
            rr = Slerp([0, 1], r)([a]).as_matrix()[0]
            out = np.eye(4)
            out[:3, :3] = rr
            out[:3, 3] = (1 - a) * m0[:3, 3] + a * m1[:3, 3]
            mm[b] = out
        frames.append((i / (n - 1), [G.to12(mm[nm.lower()]) for nm in sk.names]))
    return frames


def _ortho(m):
    u, _, vt = np.linalg.svd(m)
    r = u @ vt
    if np.linalg.det(r) < 0:
        u[:, -1] *= -1
        r = u @ vt
    return r


CUES = {
    "gest_a_point": "call 0.45 s before say co_a_jockey: the arm lands on CHIC, the bounce on JOCK, ends holding (GestAPointHold)",
    "gest_a_point_yell": "the same shout, self-contained: back to the stand at 3.5 s",
    "gest_a_point_hold": "loop: arm held out, two little proud bobs",
    "gest_a_point_sink": "call about 0.3 s after B's 'shut up': a beat, then the arm sinks (2.4 s); head free for doWatch",
    "gest_a_startle": "call on the blast or siren: 0.6 s jolt and half step back, then any run move",
    "gest_b_startle": "B's standing variant: hunch, hands to the helmet, 0.7 s",
    "gest_b_sit": "loop: the stock sit with slow breathing",
    "gest_b_deadpan": "call 0.85 s before say co_b_shutup: the turn, 'Man,' on the hold, the flick on 'up', a held stare, the slow look down (3.7 s)",
    "gest_b_flick": "call 0.35 s before 'shut up' (line +0.6): never looks up, just the hand",
    "gest_b_startle_sit": "jolt awake 0.7 s, then the stock stand-up sped up (GestBScramble, 1.5 s)",
}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=DEF_OUT)
    ap.add_argument("--only", nargs="*")
    args = ap.parse_args(argv)
    os.makedirs(args.out, exist_ok=True)
    ska, skb = stand_skeleton(), sit_skeleton()
    summary = {}
    allclips = [(ska, a_clips(ska)), (skb, b_clips(skb))]
    for sk, clips in allclips:
        for name, (seq, looped, dur) in clips.items():
            if args.only and name not in args.only:
                continue
            path = os.path.join(args.out, name + ".rtm")
            if name == "gest_b_startle_sit":
                frames = crossfade_to(sk, seq, os.path.join(REF, "bezvztava.rtm"), 0, 0.3, dur, t_to=0.54)
                anim = G.rtm_io.new_animation(sk.names, frames, (0.0, 0.0, 0.0))
                G.rtm_io.write_rtm(anim, path, require_bones=G.rtm_io.ENGINE_REQUIRED_MAN_BONES, looped=False)
            else:
                anim = sk.write(path, seq, looped)
            summary[name] = {"seconds": dur, "speed": -dur, "looped": looped, "phases": len(seq),
                             "cue": CUES.get(name, "")}
            print(f"{name}: {G.rtm_io.describe(anim)} looped={looped} speed={-dur}")
    with open(os.path.join(args.out, "clips.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)


if __name__ == "__main__":
    main()
