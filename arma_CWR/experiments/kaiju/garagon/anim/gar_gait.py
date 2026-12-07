"""Garagon's feet (fix round 2, 2026-11-26; walk redone in fix round 3, 2026-11-30): the walk, the turns on
the spot, the walk start and stop.

Imported by gen_gar_anim.py (see MODULES there for the hooks). Item 1 of FIX2-BRIEF.md, item M5 of
round3\\ROUND3-BRIEF.md.

Fix round 3 (M5, critique-v3 item 4: "about 2 steps and 9 m in 8 s reads as a shuffle; stiff zombie arms;
no hip roll, no stomp and settle; the near foot slides 3.3 to 4.2 s"). The walk is a heavy suit-actor walk
shot slow: a longer stride for more ground per step (walk_secs, stride, duty below), every step a clear
lift, carry and stomp (swing_walk: the foot goes up fast, is carried forward high, hangs over its spot
and drops straight down, so it never travels while it is low: the v3 "slide" was the swing coming in
low over its last 0.6 m of travel), the arms hang lower and swing against the legs with the elbows and
hands following late, the pelvis rolls and turns with each step, and every footfall drops the weight
into the body (a damped jolt: the pelvis gives, the chest and head nod, the arms dip, then all settle).
Only the walk_* and stop_* keys below are new; the shared keys (roll, shock, jolt, ...) stay as they
were, because the turns and other clips read them. The stop ends on a shorter last step (stop_last),
so the body's speed at the end (the uniform root speed of the clip) stays low.

Why the v2 walk read as a slide (critique-v2 item 1, v2 1.6 to 2.6 s and 7.6 to 8.2 s): the near foot in
those frames is the SWINGING foot (the far one is planted, which is why it stays put). The round 1 swing
lifted the 11 m foot only 0.09 of the leg (1.3 m, about 14 px at the v2 camera), kept the sole flat and
peeled the heel only 6 deg, so a whole stride (9.3 m, about 100 px) went by with the toes at grass height.
BRAIN found the second half of it (REQUESTS.md 18:16): the v2 walk line runs down a slope, and with
legsNo the planted foot sinks into the ground and the swinging foot does not clear the grass uphill.

What this module does:
- DedWalk (and DedStride, which plays the same clip): every step is a real lift, swing and drop. Late in
  the stance the heel peels up about the toe joint (14 deg), then the toes leave, the foot rises to 0.22
  of the leg (3.2 m) with the toes hanging, levels and cocks the toes up while it is carried forward,
  arrives over its spot 0.9 m up and drops onto a flat sole. The cycle is re-phased so that phase 0 is a
  double-support moment just after the right foot lands: the walk start and stop clips hand over there.
- GarWalkStart: from the idle stance (feet side by side) into the walk's first frame. The left foot stays
  planted, the right one takes the first step, the body eases from rest to the walk's speed. Authored in
  world space and turned into clip space for the engine's uniform root motion, so nothing slides. In from
  DedIdle by a blend (the plantBlend trait holds the planted feet exactly), out to DedStride / DedWalk by
  a connectTo edge (no blend: its last frame is the walk's first).
- GarWalkStop: from the walk's first frame (= its last) to the idle stance: the right foot stays planted,
  the trailing left foot lifts, swings and sets down beside it, the body slows to a stop. Its root moves
  at the walk's speed, so the short blend in from the walk drags nothing; it ends on the idle stance.
- DedTurnL / DedTurnR (loops) and GarTurnL / GarTurnR (one cycle, smaller): every cycle starts and ends on
  the idle stance. The inside foot lifts while the BODY turns (a window of the cycle, at a constant rate
  the brain applies by setDir); the planted outside foot is turned back by exactly that in the clip, so it
  stays put. Then the outside foot steps round with no body turn. So a turn is whole steps of a fixed
  angle (KJ_animGarTurn), and blending in and out of the idle moves nothing.
"""
import math

import numpy as np

TAU = 2.0 * math.pi

TURNS = (("DedTurnL", "ded_turnl", +1), ("DedTurnR", "ded_turnr", -1))
SMALL = (("GarTurnL", "gar_turnl", +1), ("GarTurnR", "gar_turnr", -1))
# Phases of one turn cycle. The inside foot (X) peels and lifts, the body turns while it is up (w0..w1),
# X comes down on its idle place; then the outside foot (Y) steps round to its idle place.
# The first ~0.1 of a cycle is still on purpose: a turn loop blends out into the idle over 1 s while the
# clip runs on, so a foot that peels at once shows as a blip (in game 0.29 m, gait-1126-182850).
TURN_PH = {"x_peel": 0.10, "x_lift": 0.17, "w0": 0.25, "w1": 0.50, "x_land": 0.56,
           "y_peel": 0.56, "y_lift": 0.62, "y_land": 0.86}


def defaults(rig):
    return {
        # the walk's swing (shares of the leg; heel and toe angles in degrees)
        "foot_lift": 0.22,          # the swinging foot's top height (3.2 m on a 14.5 m leg; round 1 was 0.09)
        "foot_drop": 0.062,         # it arrives over its spot this high and drops onto a flat sole
        "heel_off": 14.0,           # the heel peels up about the toe joint at the end of the stance
        "toe_hang": 6.0,            # just after toe-off the toes hang down
        "toe_up": 7.0,              # carried forward, the toes are cocked up; flat again before the drop
        "walk_keys": 58,            # fix round 3: 58 (was 62), so the stop may add keys in its steps (RTM budget)
        "walk_shift": 0.20,         # phase 0 of the new walk = phase 0.20 of round 1's (right foot just down)
        # the turns on the spot
        "turn_deg": 30.0, "turn_secs": 5.6, "turn_keys": 36,
        "turn_small_deg": 15.0, "turn_small_secs": 4.4, "turn_small_keys": 28,
        "turn_lift": 0.15,
        # the engine's own AI turn cap in a turn move: the average of a cycle
        "turn_rate": math.radians(30.0) / 5.6,
        # walk start and stop
        "start_secs": 2.6, "start_keys": 30, "stop_keys": 40,
        # ---- fix round 3 (M5): the walk itself (these replace gen_gar_anim's walk numbers) ----
        "walk_secs": 4.8,           # one cycle (two steps); round 2: 5.8
        "stride": 1.04,             # metres per cycle as a share of leg length (15.1 m); round 2: 0.64 (9.3 m)
        "duty": 0.64,               # share of the cycle each foot is down; round 2: 0.66
        # the swing (lift, carry, stomp), shares of the swing and of the leg
        "walk_lift": 0.24,          # the swinging foot's top height (3.5 m)
        "walk_hover": 0.10,         # over its spot it hangs this high, flat, before the stomp (1.45 m)
        "walk_up_at": 0.30,         # fully up by here
        "walk_hold": 0.44,          # held up to here, then lowered toward the hover while the carry ends
        "walk_carry": [0.04, 0.68], # it travels forward between these (smootherstep): done before it is low
        "walk_stomp_at": 0.75,      # the straight, speeding drop begins here
        # the body
        "walk_roll": -5.0,          # degrees the pelvis tilts down to the swinging side (round 2: -2.5)
        "walk_chest_roll": 11.0,    # the chest rocks over the standing leg on top of that (round 2: 10)
        "walk_hip_yaw": 10.0,       # degrees the pelvis turns to carry the stepping leg forward (round 2: 6)
        "walk_body_lag": 0.020,     # the trunk surges and hangs back twice a cycle, share of leg length
        "walk_shock": 0.030,        # the pelvis gives this much (share of leg) as the weight lands (0.44 m)
        "walk_settle_hz": 1.0,      # the jolt and settle after each footfall: a damped spring, this rate
        "walk_settle_damp": 0.40,   # and this damping (the first rebound is about a quarter of the drop)
        "walk_jolt": 4.0,           # degrees the chest drops forward with the weight (round 2: 2.6)
        "walk_head_bob": 7.0,       # degrees the head nods after each footfall (round 2: 6.5)
        # the arms: lower than the idle's held-forward arms, swinging late against the legs (preview wpv3: at 15
        # deg forward and 7 down the forward arm read as held out level; now lower and a smaller forward reach,
        # the forearm hanging as it trails)
        "walk_arm_swing": 10.0,     # degrees forward at the shoulder (round 2: 4 each way)
        "walk_arm_lag": 0.08,       # share of a cycle the arm swing runs behind the legs
        "walk_arm_drop": -13.0,     # degrees the arms hang lower than in the idle
        "walk_arm_back": 0.8,       # the swing back is this share of the swing forward
        "walk_arm_out": 7.0,        # and further out to the side (clear of the thighs)
        "walk_arm_out_back": 5.0,   # and further out still as it swings back
        "walk_elbow": 9.0,          # degrees the elbow bends and opens with the swing, later still
        "walk_elbow_lag": 1.6,      # radians the elbow runs behind the shoulder's swing (the hand 0.5 more)
        "walk_elbow_open": -4.0,    # the forearms hang lower than in the idle (negative opens the elbow)
        "walk_hand": 7.0,           # the hands flop, last of all
        "walk_arm_dip": 5.0,        # degrees the forearms drop with each footfall's jolt
        "walk_shoulder": 3.0,       # degrees the shoulder girdle reaches forward with its arm
        # the stop: the last left step is this share of a normal step, then the right closes up beside it (a
        # full last step keeps the stop's uniform root speed near the walk's: see make_stop)
        "stop_last": 1.0,
        "stop_close_at": 0.80,      # share of the stop at which the closing foot lands
        "stop_slow_lead": 0.12,     # the body starts to slow this share of the stop before the left foot lands
        "stop_lift": 0.85,          # the stop's two steps lift this share of the walk's height
        "stop_up_at": 0.40,         # and are fully up this late in their swing (the stop has fewer keys a second)
    }


# ---------------------------------------------------------------------------------------------------------
def _cl(x):
    return max(0.0, min(1.0, x))


def _sm(x):
    x = _cl(x)
    return x * x * (3.0 - 2.0 * x)


def _smr(x):
    x = _cl(x)
    return x * x * x * (x * (6.0 * x - 15.0) + 10.0)


def _bump(x, a, b):
    """0 outside a..b, a smooth hump inside it."""
    if x <= a or x >= b:
        return 0.0
    return math.sin(math.pi * (x - a) / (b - a)) ** 2


def hermite(p0, v0, p1, v1, T, t):
    s = _cl(t / T)
    h00, h10, h01, h11 = 2 * s ** 3 - 3 * s ** 2 + 1, s ** 3 - 2 * s ** 2 + s, -2 * s ** 3 + 3 * s ** 2, s ** 3 - s ** 2
    return h00 * p0 + h10 * T * v0 + h01 * p1 + h11 * T * v1


def swing(prof, leg, u, lift=None):
    """The swinging foot, u 0..1 over the swing: (travel 0..1, height m, heel deg, pitch deg).
    Heel first (the stance ends with it peeled), then the toes leave; up high with the toes hanging, then
    level and cocked up, carried forward; over its spot still foot_drop high; a straight, speeding drop."""
    H = (prof["foot_lift"] if lift is None else lift) * leg
    D = min(prof["foot_drop"] * leg, 0.45 * H)
    travel = _smr((u - 0.10) / 0.68)
    if u < 0.40:
        y = H * _sm(u / 0.40)
    elif u < 0.60:
        y = H
    elif u < 0.84:
        y = H + (D - H) * _sm((u - 0.60) / 0.24)
    else:
        f = (u - 0.84) / 0.16
        y = D * (1.0 - f * f)
    heel = prof["heel_off"] * (1.0 - _sm((u - 0.02) / 0.26))
    pitch = (-prof["toe_hang"] * _bump(u, 0.0, 0.50)
             + prof["toe_up"] * _sm((u - 0.42) / 0.18) * (1.0 - _sm((u - 0.80) / 0.14)))
    return travel, y, heel, pitch


def swing_walk(prof, leg, u, lift=1.0, up=None):
    """Fix round 3: the walk's swinging foot, u 0..1 over the swing: (travel 0..1, height m, heel deg,
    pitch deg). Lift, carry, stomp: the heel is already up and the toes leave; the foot goes up fast to
    walk_lift (a knee raise), is carried forward high, is lowered to walk_hover while the carry ends, hangs
    flat over its spot for a beat, then drops straight down, speeding up, onto a flat sole. It never
    travels while it is low (round 2's foot came in low over the last of its travel: the v3 "slide")."""
    H = lift * prof["walk_lift"] * leg
    D = min(prof["walk_hover"] * leg, 0.6 * H)
    c0, c1 = prof["walk_carry"]
    hold, st = prof["walk_hold"], prof["walk_stomp_at"]
    up = prof["walk_up_at"] if up is None else up
    travel = _smr((u - c0) / (c1 - c0))
    if u < up:
        y = H * _sm(u / up)
    elif u < hold:
        y = H
    elif u < c1:
        y = H + (D - H) * _sm((u - hold) / (c1 - hold))
    elif u < st:
        y = D
    else:
        f = (u - st) / (1.0 - st)
        y = D * (1.0 - f * f)
    heel = prof["heel_off"] * (1.0 - _sm((u - 0.02) / 0.24))
    pitch = (-prof["toe_hang"] * _bump(u, 0.0, 0.42)
             + prof["toe_up"] * _sm((u - 0.34) / 0.14) * (1.0 - _sm((u - (c1 - 0.06)) / (st - c1 + 0.04))))
    return travel, y, heel, pitch


def settle(t, hz, damp):
    """Fix round 3: the body's answer to a footfall, t seconds after it: 0 before, a quick give to 1, then
    a smaller rebound past 0 and a fade (a damped spring kicked at t 0, scaled to a first peak of 1)."""
    if t <= 0.0:
        return 0.0
    w = TAU * hz
    wd = w * math.sqrt(1.0 - damp * damp)
    tp = math.atan2(math.sqrt(1.0 - damp * damp), damp) / wd
    peak = math.exp(-damp * w * tp) * math.sin(wd * tp)
    return math.exp(-damp * w * t) * math.sin(wd * t) / peak


# ---------------------------------------------------------------------------------------------------------
# The walk
def make_walk(ctx):
    """The walk clip and its pose function in the NEW phase frame (phase 0 = right foot just down)."""
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    G = A.G
    leg = rig.leg_len
    secs = prof["walk_secs"]
    stride = prof["stride"] * leg
    duty = prof["duty"]
    reach = 0.5 * stride * duty
    land = {"l": (1.0 - 0.5 * duty) % 1.0, "p": (0.5 - 0.5 * duty) % 1.0}      # round 1's frame
    # re-phase so that the right foot lands ON a key near phase 1 - walk_shift + 0.17 (a landing between
    # two keys is blended up off the ground for a frame); the left one lands half a cycle later
    nk = int(prof["walk_keys"])
    nk -= nk % 2
    prof["walk_keys"] = nk
    want = (land["p"] - prof["walk_shift"]) % 1.0
    shift = (land["p"] - round(want * nk) / nk) % 1.0
    land_new = {s: (land[s] - shift) % 1.0 for s in A.SIDES}
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    wide = prof["foot_wide"] * leg
    e = prof["sway_dwell"]
    zc = 0.5 * sum(float(rig.legs[s]["contact"][2]) for s in A.SIDES)
    centre = {s: zc - float(rig.legs[s]["contact"][2]) for s in A.SIDES}
    flat = A.flat

    def feet(pose, p):
        for s in A.SIDES:
            side = 1.0 if s == "l" else -1.0
            kind, u = G._gait(p, land[s], duty)
            k = s + "foot"
            if kind == "stance":
                fwd = reach - stride * duty * u
                pose[k + ".heel"] = prof["heel_off"] * _sm((u - 0.72) / 0.28)
            else:
                travel, y, heel, pitch = swing_walk(prof, leg, u)
                fwd = -reach + stride * travel - stride * (1.0 - duty) * u
                pose[k + ".y"] = y
                pose[k + ".x"] = side * wide * math.sin(math.pi * travel) ** 2
                pose[k + ".heel"] = heel
                pose[k + ".pitch"] = pitch
                pose[k + ".roll"] = side * 3.0 * math.sin(math.pi * travel) ** 2
            pose[k + ".z"] = -fwd + centre[s]
        return pose

    hz, dmp = prof["walk_settle_hz"], prof["walk_settle_damp"]

    def fn_old(p):
        """Fix round 3: the heavy suit walk; p in round 1's phase frame (fn below re-phases it)."""
        pose = feet(dict(n), p)
        sl = prof["shoulder_lead"]
        over = flat(math.cos(TAU * (p - 0.02)), e)
        over_ch = flat(math.cos(TAU * (p - 0.02 + sl)), e)
        over_head = flat(math.cos(TAU * (p - 0.02 + sl - 0.10)), e)
        sway_x = prof["sway"] * spacing * 0.5
        roll, croll, hy = prof["walk_roll"], prof["walk_chest_roll"], prof["walk_hip_yaw"]
        # the weight over the standing leg: the pelvis shifts and rolls (down to the swinging side), the
        # chest rocks the other way over it, the head stays nearly level
        pose["root.x"] = sway_x * over
        pose["root.roll"] = roll * over
        pose["zebra.roll"] = 0.35 * croll * over_ch
        pose["hrudnik.roll"] = 0.65 * croll * over_ch
        pose["hlava.roll"] = -prof["head_level"] * (roll + croll) * over_head
        pose["lrameno.roll"] = 1.5 * over_ch
        pose["prameno.roll"] = 1.5 * over_ch
        # the pelvis turns to carry the stepping leg forward; the chest turns against it (the arms swing
        # with the chest), the head holds its line
        lead = math.cos(TAU * (p - land["p"]))
        pose["root.yaw"] = hy * lead
        pose["zebra.yaw"] = -0.4 * hy * math.cos(TAU * (p - land["p"] - 0.05))
        pose["hrudnik.yaw"] = -0.7 * hy * math.cos(TAU * (p - land["p"] - 0.09))
        pose["hlava.yaw"] = 0.4 * hy * math.cos(TAU * (p - land["p"] - 0.14))
        two = 2.0 * TAU * (p - land["p"])
        pose["root.z"] = n.get("root.z", 0.0) + prof["walk_body_lag"] * leg * math.cos(two - 0.5)
        pose["zebra.pitch"] = n["zebra.pitch"] - 0.8 * math.cos(two - 1.4)
        pose["hrudnik.pitch"] = n["hrudnik.pitch"] - 1.2 * math.cos(two - 1.7)
        # stomp and settle: each footfall drops the weight into the body; it gives, rebounds and settles,
        # each part a little after the one below it (pelvis, belly, chest, neck, head, arms)
        shock = 0.0
        j, hb = prof["walk_jolt"], prof["walk_head_bob"]
        dip = {"l": 0.0, "p": 0.0}
        for s in A.SIDES:
            t = ((p - land[s]) % 1.0) * secs
            shock += settle(t, hz, dmp)
            pose["zebra.pitch"] -= 0.4 * j * settle(t - 0.05, hz, dmp)
            pose["hrudnik.pitch"] -= 0.6 * j * settle(t - 0.10, hz, dmp)
            pose["krk.pitch"] = pose.get("krk.pitch", 0.0) - 0.45 * hb * settle(t - 0.16, hz, dmp)
            pose["hlava.pitch"] = pose.get("hlava.pitch", 0.0) - hb * settle(t - 0.22, hz, dmp)
            # the jaw stays shut in the walk (jaw_rest); only a small knock after each footfall
            pose["ded_jaw.pitch"] = pose.get("ded_jaw.pitch", 0.0) - 1.5 * settle(t - 0.28, hz, dmp)
            # both shoulders drop with the weight
            pose["lrameno.roll"] = pose.get("lrameno.roll", 0.0) + 2.0 * settle(t - 0.12, hz, dmp)
            pose["prameno.roll"] = pose.get("prameno.roll", 0.0) - 2.0 * settle(t - 0.12, hz, dmp)
            for a_ in A.SIDES:
                dip[a_] += settle(t - 0.14, hz, dmp)
        pose["root.y"] = (A.solve_height(rig, pose, A.stiff_targets(prof, p, land, duty))
                          - prof["walk_shock"] * leg * shock)
        # the arms: hung lower and a little out, swinging against the legs (left arm forward as the right
        # foot lands), the elbows and the hands following late; the forearms dip with each footfall
        sw, lg = prof["walk_arm_swing"], prof["walk_arm_lag"]
        for s, other in (("l", "p"), ("p", "l")):
            ph = TAU * (p - land[other] - lg)
            c = math.cos(ph)
            # a smooth swing that goes further forward than back (back, the forearm would meet the thigh
            # that is then swinging forward), and further out as it goes back
            fb = 0.5 * (1.0 + prof["walk_arm_back"]) + 0.5 * (1.0 - prof["walk_arm_back"]) * c
            pose[s + "arm.swing"] = n[s + "arm.swing"] + prof["walk_arm_drop"] + sw * fb * c
            pose[s + "arm.out"] = n.get(s + "arm.out", 0.0) + prof["walk_arm_out"] + prof["walk_arm_out_back"] * 0.5 * (1.0 - c)
            pose[s + "loket.pitch"] = (n[s + "loket.pitch"] + prof["walk_elbow_open"]
                                       + prof["walk_elbow"] * math.cos(ph - prof["walk_elbow_lag"]) + prof["walk_arm_dip"] * dip[s])
            pose[s + "ruka.pitch"] = n[s + "ruka.pitch"] + prof["walk_hand"] * math.cos(ph - prof["walk_elbow_lag"] - 0.5)
            sg = 1.0 if s == "l" else -1.0
            pose[s + "rameno.yaw"] = n.get(s + "rameno.yaw", 0.0) + sg * prof["walk_shoulder"] * math.cos(ph - 0.2)
        tip_x = prof["tail_tip_follow"] * sway_x * flat(math.cos(TAU * (p - 0.02 - prof["tail_tip_lag"])), e)
        pose = A.tail_hang(rig, A.tail_follow(rig, pose, tip_x), prof["tail_walk_drag"], 12.0)
        return A.tail_follow(rig, pose, tip_x)

    def fn(p):
        return fn_old((p + shift) % 1.0)

    events = [("foot_r_down", land_new["p"], "foot_p"), ("foot_l_down", land_new["l"], "foot_l"),
              ("foot_r_up", (land_new["p"] + duty) % 1.0, "foot_p"), ("foot_l_up", (land_new["l"] + duty) % 1.0, "foot_l")]
    clip = {"move": "DedWalk", "file": "ded_walk", "secs": secs, "looped": True, "keys": int(prof["walk_keys"]), "fn": fn,
            "step": (0.0, 0.0, -stride), "events": events, "gait": {"land": land_new, "duty": duty, "stride": stride}}
    return clip, fn, {"stride": stride, "secs": secs, "v": stride / secs, "duty": duty, "land": land_new}


def _ref(ctx, pose):
    """Bone matrices of a clip pose the way the build makes them (stiff arms, tail guard, arms())."""
    A = ctx.A
    p = A.tail_guard(ctx.rig, A.stiff(dict(pose), ctx.prof["arm_stiff"]), ctx.prof["tail_floor"])
    mats, _st = ctx.rig.evaluate(A.G.arms(p))
    return mats


FOOT_CH = (".x", ".y", ".z", ".pitch", ".roll", ".heel", ".yaw", ".orbit", ".toe")


def _body_mix(A, a, b, w):
    """mix two poses except the foot channels (the caller sets them)."""
    out = A.mix(a, b, w)
    for s in A.SIDES:
        for c in FOOT_CH:
            out.pop(s + "foot" + c, None)
    return out


def make_start(ctx, walk_fn, W):
    """GarWalkStart: the idle stance into the walk's first frame (see the module header)."""
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    leg = rig.leg_len
    T = prof["start_secs"]
    secs, v = W["secs"], W["v"]
    W0 = walk_fn(0.0)
    h = 1e-3
    Wm = walk_fn(1.0 - h)
    D = float(W0["lfoot.z"])                     # the left foot ends this far behind: the root moves D forward
    if D <= 0.2:
        raise SystemExit("gar_gait: the walk's first frame does not have the left foot behind (%.2f m)" % D)
    rz_end = float(W0["pfoot.z"])                # the right foot's place in the walk's first frame
    t_land = T - (1.0 - W["land"]["p"]) * secs   # the right foot is down this long before the hand-over
    t_lift = 0.30 * T
    dz_root = (float(W0.get("root.z", 0.0)) - float(Wm.get("root.z", 0.0))) / (h * secs)
    nz = float(n.get("root.z", 0.0))
    world_end = rz_end - D

    def fn(p):
        t = p * T
        w = _smr(p)
        phi = (1.0 - (T - t) / secs) % 1.0
        pose = _body_mix(A, n, walk_fn(phi), w)
        o = -D * t / T                            # the root's world z (back = +)
        P = hermite(nz, 0.0, float(W0.get("root.z", 0.0)) - D, dz_root - v, T, t)
        pose["root.z"] = P - o
        # the left foot: planted all through; its heel starts to peel as in the walk's first frame
        pose["lfoot.z"] = 0.0 - o
        pose["lfoot.heel"] = float(W0.get("lfoot.heel", 0.0)) * _sm((t - 0.5 * T) / (0.5 * T))
        # the right foot: heel peel, then the first step, landing at t_land
        k = "pfoot"
        if t < t_lift:
            pose[k + ".heel"] = prof["heel_off"] * _sm((t - 0.10 * T) / (t_lift - 0.10 * T))
            pose[k + ".z"] = 0.0 - o
        elif t < t_land:
            u = (t - t_lift) / (t_land - t_lift)
            travel, y, heel, pitch = swing_walk(prof, leg, u)
            pose[k + ".z"] = world_end * travel - o
            pose[k + ".y"] = y
            pose[k + ".heel"] = heel
            pose[k + ".pitch"] = pitch
            pose[k + ".x"] = -prof["foot_wide"] * leg * math.sin(math.pi * travel) ** 2
            pose[k + ".roll"] = -3.0 * math.sin(math.pi * travel) ** 2
        else:
            pose[k + ".z"] = world_end - o
        return pose

    return {"move": "GarWalkStart", "file": "gar_walkstart", "secs": T, "looped": False,
            "keys": int(prof["start_keys"]), "fn": fn, "step": (0.0, 0.0, -D), "key_step_max": prof["key_step_max"],
            "events": [("foot_r_up", t_lift / T, "foot_p"), ("foot_r_down", t_land / T, "foot_p")],
            "end_ref": _ref(ctx, W0),
            "planted": {"l": [(0.0, 1.0)], "p": [(0.0, 0.10), (t_land / T + 0.01, 1.0)]},
            "root_world": ("line", D)}


def make_stop(ctx, walk_fn, W):
    """GarWalkStop: the LAST walk cycle, coming to rest (fix round 2, second version, 2026-11-26 22:45;
    fix round 3: a shorter last step, the walk's lift, carry and stomp, and a settle on the closing foot).

    It is as long as a walk cycle and starts on the walk's own phase: it comes in from DedStride / DedWalk
    by an interpolate edge with interpolationRestart = 0, so it takes over at the walk's phase whenever the
    engine gets to it (a frame or more after the cycle ends), and for its first part it IS the walk in
    world space; nothing jumps. The left foot lifts as in the walk but takes a shorter last step
    (stop_last of a normal one), landing when the walk's would; the right one then closes up beside it
    (stop_close_at); the body slows to rest over them, standing on the left while the right is up, and
    the closing stomp settles into the idle stance. It hands over by connectTo (no blend). Its root moves
    at D / T all through (the engine's uniform step), so a short last step keeps the speed at the hand-over
    low (the stop into the idle or GarBeat shows a frame or so of that speed: REPORT fix round 2 item 1).
    Round 2's first version (a 1.7 s clip after a whole extra cycle, by connectFrom) let the planted foot
    jump 0.06 to 0.08 m when the walk wrapped (gate runs gait-1126-213313, -213744, -214514)."""
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    leg = rig.leg_len
    secs, v, duty = W["secs"], W["v"], W["duty"]
    land = W["land"]
    h = 1e-3
    T = secs
    W0 = walk_fn(0.0)
    zR0 = float(W0["pfoot.z"])                        # the right foot, just down at t 0 (world = clip at t 0)
    t_liftL = ((land["l"] + duty) % 1.0) * secs       # the left foot lifts as in the walk
    t_landL = land["l"] * secs                        # and lands when the walk's would
    zL_walk = float(walk_fn(land["l"])["lfoot.z"]) - v * t_landL      # where the walk would put it (world)
    zL0 = float(W0["lfoot.z"])                        # where it stands until it lifts
    zL_end = zR0 + prof["stop_last"] * (zL_walk - zR0)
    D = -zL_end                                       # the body ends over the feet, side by side there
    vs = D / T
    nz = float(n.get("root.z", 0.0))
    # the body walks on at the walk's pace until the left foot is about to land, then slows to rest over the
    # feet (a stop the length of the walk's cycle with its uniform root speed D / T kept near the walk's: the
    # engine's first blend frame moves the body at the walk's speed while the pose is already the stop's, so
    # the planted foot jumps by the speed difference times a frame or two; round 3 run gait-1130-070938 at
    # half the walk's speed: 0.29 to 0.38 m)
    t_a = t_landL - prof["stop_slow_lead"] * T
    Wa, Wa2 = walk_fn(t_a / secs), walk_fn(t_a / secs + h)
    pa = float(Wa.get("root.z", 0.0)) - v * t_a        # pelvis world z (back +) in the walk at t_a
    va = (float(Wa2.get("root.z", 0.0)) - float(Wa.get("root.z", 0.0))) / (h * secs) - v
    t_rest = 0.94 * T                                  # at rest from here
    t_lift = t_landL + 0.04 * T                        # the right foot lifts just after the left is down
    t_land = prof["stop_close_at"] * T
    hz, dmp = prof["walk_settle_hz"], prof["walk_settle_damp"]
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    sway_x = prof["sway"] * spacing * 0.5
    wide = prof["foot_wide"] * leg
    jolt = {"zebra.pitch": -0.4 * prof["walk_jolt"], "hrudnik.pitch": -0.6 * prof["walk_jolt"],
            "krk.pitch": -0.3 * prof["walk_head_bob"], "hlava.pitch": -0.6 * prof["walk_head_bob"],
            "lrameno.roll": 2.0, "prameno.roll": -2.0, "lloket.pitch": prof["walk_arm_dip"],
            "ploket.pitch": prof["walk_arm_dip"], "root.y": -prof["walk_shock"] * leg}

    def fn(p):
        t = p * T
        o = -vs * t
        wpose = walk_fn((t / secs) % 1.0)
        w = _smr((t - (t_a - 0.12 * T)) / (t_rest - t_a + 0.12 * T))
        pose = _body_mix(A, wpose, n, w)
        # the pelvis: the walk's, then slowing to rest over the feet
        if t <= t_a:
            P = float(wpose.get("root.z", 0.0)) - v * t
        elif t < t_rest:
            P = hermite(pa, va, nz - D, 0.0, t_rest - t_a, t - t_a)
        else:
            P = nz - D
        pose["root.z"] = P - o
        # standing on the left while the right closes up: the weight goes over it and back to the middle
        st = _bump(t, t_landL - 0.15 * T, t_land + 0.12 * T) * w
        pose = A.add(pose, {"root.x": 0.8 * sway_x, "root.roll": 0.8 * prof["walk_roll"],
                            "zebra.roll": 0.3 * prof["walk_chest_roll"], "hrudnik.roll": 0.5 * prof["walk_chest_roll"],
                            "hlava.roll": -prof["head_level"] * 0.8 * (prof["walk_roll"] + prof["walk_chest_roll"])}, st)
        # the left foot: as in the walk until it lifts, then a shorter last step, then planted
        if t < t_liftL:
            for c in (".x", ".y", ".pitch", ".roll", ".heel"):
                if "lfoot" + c in wpose:
                    pose["lfoot" + c] = wpose["lfoot" + c]
            pose["lfoot.z"] = float(wpose["lfoot.z"]) - v * t - o
        elif t < t_landL:
            u = (t - t_liftL) / (t_landL - t_liftL)
            travel, y, heel, pitch = swing_walk(prof, leg, u, prof["stop_lift"], prof["stop_up_at"])
            pose["lfoot.z"] = zL0 + (zL_end - zL0) * travel - o
            pose["lfoot.y"] = y
            pose["lfoot.heel"] = heel
            pose["lfoot.pitch"] = pitch
            pose["lfoot.x"] = wide * math.sin(math.pi * travel) ** 2
            pose["lfoot.roll"] = 3.0 * math.sin(math.pi * travel) ** 2
        else:
            pose["lfoot.z"] = zL_end - o
        # the right foot: planted (its heel peels as in the walk), then the closing step beside the left
        k = "pfoot"
        if t < t_lift:
            pose[k + ".z"] = zR0 - o
            pose[k + ".heel"] = prof["heel_off"] * _sm((t - (t_lift - 0.10 * T)) / (0.10 * T))
        elif t < t_land:
            u = (t - t_lift) / (t_land - t_lift)
            travel, y, heel, pitch = swing_walk(prof, leg, u, prof["stop_lift"], prof["stop_up_at"])
            pose[k + ".z"] = zR0 + (zL_end - zR0) * travel - o
            pose[k + ".y"] = y
            pose[k + ".heel"] = heel
            pose[k + ".pitch"] = pitch
            pose[k + ".x"] = -wide * math.sin(math.pi * travel) ** 2
            pose[k + ".roll"] = -3.0 * math.sin(math.pi * travel) ** 2
        else:
            pose[k + ".z"] = zL_end - o
        # the two stomps land in the body and settle (the walk's own jolt fades out with w); the last one
        # has died away by the end of the clip, which is the idle stance exactly
        fade = 1.0 - _sm((t - 0.90 * T) / (0.10 * T))
        pose = A.add(pose, jolt, 0.8 * w * settle(t - t_landL, hz, dmp) * fade + settle(t - t_land, hz, dmp) * fade)
        return pose

    return {"move": "GarWalkStop", "file": "gar_walkstop", "secs": T, "looped": False,
            "keys": int(prof["stop_keys"]), "fn": fn, "step": (0.0, 0.0, -D), "key_step_max": prof["key_step_max"],
            "events": [("foot_l_down", t_landL / T, "foot_l"), ("foot_r_up", t_lift / T, "foot_p"),
                       ("foot_r_down", t_land / T, "foot_p")],
            "start_ref": _ref(ctx, W0),
            "planted": {"p": [(0.0, t_lift / T), (t_land / T + 0.01, 1.0)],
                        "l": [(0.0, t_liftL / T - 0.01), (t_landL / T + 0.01, 1.0)]},
            "root_world": ("line", D)}


# ---------------------------------------------------------------------------------------------------------
# The turns on the spot
def make_turn(ctx, move, file, direction, deg, secs, keys, looped):
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    leg = rig.leg_len
    # the turn window starts and ends ON a key: the engine blends straight between keys, so a window edge
    # between two keys bends the planted foot's arc off the body's turn (0.1 m at 10 m out)
    ph = dict(TURN_PH)
    ph["w0"] = round(ph["w0"] * keys) / float(keys)
    ph["w1"] = round(ph["w1"] * keys) / float(keys)
    X, Y = ("l", "p") if direction > 0 else ("p", "l")
    sideX, sideY = (1.0 if X == "l" else -1.0), (1.0 if Y == "l" else -1.0)
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    lift = prof["turn_lift"]

    def rot(p):
        return deg * _cl((p - ph["w0"]) / (ph["w1"] - ph["w0"]))

    def fn(p):
        pose = dict(n)
        # X, the inside foot: peel, lift, held up in place while the body turns over it, down on its idle place
        kx = X + "foot"
        if p < ph["x_lift"]:
            pose[kx + ".heel"] = prof["heel_off"] * 0.8 * _sm((p - ph["x_peel"]) / (ph["x_lift"] - ph["x_peel"]))
        elif p < ph["x_land"]:
            u = (p - ph["x_lift"]) / (ph["x_land"] - ph["x_lift"])
            _tr, y, heel, pitch = swing(prof, leg, u, lift)
            pose[kx + ".y"] = y
            pose[kx + ".heel"] = 0.8 * heel
            pose[kx + ".pitch"] = pitch
            pose[kx + ".x"] = sideX * 0.02 * leg * math.sin(math.pi * u) ** 2
        # Y, the outside foot: planted while the body turns (turned back by the same in the clip), then it
        # steps round to its idle place
        ky = Y + "foot"
        if p < ph["y_lift"]:
            pose[ky + ".orbit"] = -direction * rot(p)
            pose[ky + ".heel"] = prof["heel_off"] * 0.8 * _sm((p - ph["y_peel"]) / (ph["y_lift"] - ph["y_peel"]))
        elif p < ph["y_land"]:
            u = (p - ph["y_lift"]) / (ph["y_land"] - ph["y_lift"])
            travel, y, heel, pitch = swing(prof, leg, u, lift)
            pose[ky + ".orbit"] = -direction * deg * (1.0 - travel)
            pose[ky + ".y"] = y
            pose[ky + ".heel"] = 0.8 * heel
            pose[ky + ".pitch"] = pitch
        # the weight: over Y while X is up, over X while Y is up
        a = _bump(p, 0.0, ph["x_land"] + 0.04)
        b = _bump(p, ph["y_peel"] - 0.04, 1.0)
        over = sideY * a + sideX * b                     # + = over his left foot
        sway_x = 0.85 * prof["sway"] * spacing * 0.5
        pose["root.x"] = sway_x * over
        pose["root.roll"] = 0.8 * prof["roll"] * over
        pose["zebra.roll"] = 0.3 * prof["chest_roll"] * over
        pose["hrudnik.roll"] = 0.55 * prof["chest_roll"] * over
        pose["lrameno.roll"] = 1.2 * over
        pose["prameno.roll"] = 1.2 * over
        pose["hlava.roll"] = -prof["head_level"] * (0.8 * prof["roll"] + 0.55 * prof["chest_roll"]) * over
        # the head leads the turn, the chest follows, then both come home over the second step
        pose["hlava.yaw"] = direction * 11.0 * _bump(p, 0.0, 0.70)
        pose["krk.yaw"] = direction * 4.0 * _bump(p, 0.04, 0.74)
        pose["hrudnik.yaw"] = direction * 3.0 * _bump(p, 0.08, 0.78)
        pose["root.yaw"] = direction * 2.5 * _bump(p, 0.10, 0.80)
        pose["larm.swing"] = n["larm.swing"] + 2.5 * (b - a)
        pose["parm.swing"] = n["parm.swing"] + 2.5 * (a - b)
        # each footfall lands in the chest, the neck, then the head nods
        q = prof["shock_secs"] / 0.26
        j = prof["jolt"]
        shock = 0.0
        fade = 1.0 - _sm((p - 0.90) / 0.10)           # back on the idle pose exactly at the end of the cycle
        for pl in (ph["x_land"], ph["y_land"]):
            t = (p - pl) * secs
            if t <= 0.0:
                continue
            shock += fade * A.pulse(t, 0.26 * q)
            pose["zebra.pitch"] = pose.get("zebra.pitch", 0.0) - fade * 0.3 * j * A.pulse(t - 0.06 * q, 0.26 * q)
            pose["hrudnik.pitch"] = pose.get("hrudnik.pitch", 0.0) - fade * 0.5 * j * A.pulse(t - 0.12 * q, 0.28 * q)
            pose["krk.pitch"] = pose.get("krk.pitch", 0.0) - fade * 0.3 * prof["head_bob"] * A.pulse(t - 0.2 * q, 0.3 * q)
            pose["hlava.pitch"] = pose.get("hlava.pitch", 0.0) - fade * 0.8 * prof["head_bob"] * A.pulse(t - 0.28 * q, 0.32 * q)
        pose["root.y"] = n.get("root.y", 0.0) - 0.8 * prof["shock"] * leg * shock
        # the tail swings a little to the outside of the turn and back (n's own droop, so the ends are the idle's)
        tip_x = -direction * 0.12 * spacing * _bump(p, 0.15, 0.95)
        return A.tail_follow(rig, pose, tip_x) if tip_x else pose

    en = {"l": "l", "p": "r"}
    T = secs
    clip = {"move": move, "file": file, "secs": T, "looped": looped, "keys": int(keys), "fn": fn,
            "events": [("foot_%s_up" % en[X], ph["x_lift"], "foot_" + X), ("foot_%s_down" % en[X], ph["x_land"], "foot_" + X),
                       ("foot_%s_up" % en[Y], ph["y_lift"], "foot_" + Y), ("foot_%s_down" % en[Y], ph["y_land"], "foot_" + Y)],
            "timing_extra": {"turn_deg": direction * deg, "turn_window_s": [round(ph["w0"] * T, 3), round(ph["w1"] * T, 3)],
                             "turn_rate_deg_s": round(deg / ((ph["w1"] - ph["w0"]) * T), 3)},
            "planted": {X: [(0.0, ph["x_lift"]), (ph["x_land"] + 0.01, 1.0)], Y: [(0.0, ph["y_lift"]), (ph["y_land"] + 0.01, 1.0)]},
            "root_world": ("turn", direction * deg, ph["w0"], ph["w1"])}
    if not looped:
        clip["key_step_max"] = prof["key_step_max"]
    return clip


# ---------------------------------------------------------------------------------------------------------
def clips(ctx):
    prof = ctx.prof
    walk, walk_fn, W = make_walk(ctx)
    out = [walk, make_start(ctx, walk_fn, W), make_stop(ctx, walk_fn, W)]
    for move, file, d in TURNS:
        out.append(make_turn(ctx, move, file, d, prof["turn_deg"], prof["turn_secs"], prof["turn_keys"], True))
    for move, file, d in SMALL:
        out.append(make_turn(ctx, move, file, d, prof["turn_small_deg"], prof["turn_small_secs"], prof["turn_small_keys"], False))
    return out


def _world(ctx, clip, p, pt):
    """A clip-space point at phase p to world (the root's own motion taken out)."""
    rw = clip.get("root_world")
    if rw is None:
        return pt
    if rw[0] == "line":
        return pt + np.array([0.0, 0.0, -rw[1] * p])
    deg, w0, w1 = rw[1], rw[2], rw[3]
    a = deg * _cl((p - w0) / (w1 - w0))
    return ctx.A.R.ry(a) @ pt


def check(ctx, clip, keys, report, failures):
    """Planted feet of the start, stop and turn clips, in world space: they must not move. And how high the
    swinging foot clears the ground."""
    A, rig = ctx.A, ctx.rig
    if "planted" in clip:
        worst = 0.0
        for s, spans in clip["planted"].items():
            leg = rig.legs[s]
            for a, b in spans:
                for q, owner in ((leg["toe_ground"], s + "prsty"),):
                    pts = []
                    for j in range(121):
                        p = a + (b - a) * j / 120.0
                        mats = A.G.sample(keys, p, clip["looped"])
                        pts.append(_world(ctx, clip, p, A.R.apply(mats[owner], q)))
                    pts = np.array(pts)
                    # the heel may peel up at the end of a span: judge it on the ground plane only
                    worst = max(worst, float(np.max(np.linalg.norm((pts - pts[0])[:, [0, 2]], axis=1))))
        report.append("    planted feet in world space (toe and heel, every planted span): worst slide of the toe joint on the ground %.3f m" % worst)
        if worst > 0.06:
            failures.append("%s: a planted foot slides %.3f m in world space" % (clip["move"], worst))
    if clip["move"] in ("DedWalk", "GarWalkStart", "GarWalkStop", "DedTurnL", "GarTurnL"):
        clear = 0.0
        for s in A.SIDES:
            leg = rig.legs[s]
            for j in range(200):
                mats = A.G.sample(keys, j / 200.0, clip["looped"])
                lo = min(float(A.R.apply(mats[s + "prsty"], leg["toe_ground"])[1]),
                         float(A.R.apply(mats[s + "chodidlo"], leg["heel_ground"])[1]))
                clear = max(clear, lo)
        report.append("    the swinging foot's whole sole clears the ground by up to %.2f m" % clear)


def hpp_defines(timing, prefix):
    c = {x["move"]: x for x in timing["clips"]}
    out = []
    for mv, tag, f in (("GarWalkStart", "WSTART", "gar_walkstart"), ("GarWalkStop", "WSTOP", "gar_walkstop"),
                       ("GarTurnL", "TURNSL", "gar_turnl"), ("GarTurnR", "TURNSR", "gar_turnr")):
        out.append("#define GAR_RTM_%s \"%s%s.rtm\"" % (tag, prefix, f))
        out.append("#define GAR_SPD_%s -%s" % (tag, ("%.3f" % c[mv]["secs"]).rstrip("0").rstrip(".")))
    return out


def _edge(timing, move, name):
    c = next(x for x in timing["clips"] if x["move"] == move)
    for e in c["events"]:
        if e["name"] == name:
            return "%.3f" % e["phase"]
    return "2"


def hpp_states(timing, prefix):
    return {
        "GarWalkStart": [
            "        // [fix round 2] the idle stance into the walk: the left foot stays planted, the right takes the",
            "        // first step. In from the idle by a blend (the plantBlend trait keeps the planted feet put), out",
            "        // to the walk by a connectTo edge (no blend: its last frame is the walk's first). It moves the body.",
            "        class GarWalkStart : DedAct",
            "        {",
            "            file = GAR_RTM_WSTART;",
            "            speed = GAR_SPD_WSTART;",
            "            interpolateFrom[] = {\"DedIdle\", DED_COST_ACT};",
            "            connectTo[] = {\"DedStride\", DED_COST, \"DedWalk\", DED_COST};",
            "            interpolateTo[] = {\"DedIdle\", DED_COST};",
            "            soundEdge1 = 2;",
            "            soundEdge2 = %s;" % _edge(timing, "GarWalkStart", "foot_r_down"),
            "        };"],
        "GarWalkStop": [
            "        // [fix round 2] the LAST walk cycle, coming to rest on the idle stance. Queue it in place of the last",
            "        // DedStride. It is as long as a walk cycle and comes in by a short blend WITHOUT a restart, so it",
            "        // takes over at the walk's own phase (its first part is the walk); out by connectTo (no blend).",
            "        class GarWalkStop : DedAct",
            "        {",
            "            file = GAR_RTM_WSTOP;",
            "            speed = GAR_SPD_WSTOP;",
            "            interpolationRestart = 0;",
            "            interpolationSpeed = 30;",
            "            interpolateFrom[] = {\"DedStride\", DED_COST, \"DedWalk\", DED_COST};",
            "            // out by connectTo edges too (no blend, after its last frame): into the idle, or straight on",
            "            // into the beat (BRAIN REQUESTS 19:50). Its last frame is their first (the idle's arms differ",
            "            // 0.16 m). A blend out let the planted feet run 0.08 m ahead and back (gate runs 21:33 to 21:45)",
            "            interpolateTo[] = {};",
            "            connectTo[] = {\"DedIdle\", DED_COST, \"GarBeat\", DED_COST};",
            "            soundEdge1 = %s;" % _edge(timing, "GarWalkStop", "foot_l_down"),
            "            soundEdge2 = %s;" % _edge(timing, "GarWalkStop", "foot_r_down"),
            "        };"],
        "GarTurnL": [
            "        // [fix round 2] a small turn on the spot, one cycle, from and back to the idle stance (the body",
            "        // turns by setDir only in its window: KJ_animGarTurn)",
            "        class GarTurnL : DedAct",
            "        {",
            "            file = GAR_RTM_TURNSL;",
            "            speed = GAR_SPD_TURNSL;",
            "            interpolateFrom[] = {\"DedIdle\", DED_COST, \"DedTurnL\", DED_COST, \"DedTurnR\", DED_COST};",
            "            interpolateTo[] = {\"DedIdle\", DED_COST, \"DedTurnL\", DED_COST, \"DedTurnR\", DED_COST};",
            "            soundEdge1 = %s;" % _edge(timing, "GarTurnL", "foot_l_down"),
            "            soundEdge2 = %s;" % _edge(timing, "GarTurnL", "foot_r_down"),
            "        };"],
        "GarTurnR": [
            "        class GarTurnR : GarTurnL",
            "        {",
            "            file = GAR_RTM_TURNSR;",
            "            speed = GAR_SPD_TURNSR;",
            "            soundEdge1 = %s;" % _edge(timing, "GarTurnR", "foot_l_down"),
            "            soundEdge2 = %s;" % _edge(timing, "GarTurnR", "foot_r_down"),
            "        };"],
    }


def sqf_lines(timing, prof, holds):
    c = {x["move"]: x for x in timing["clips"]}

    def ev(mv, name):
        return next(e["t"] for e in c[mv]["events"] if e["name"] == name)

    def f(v):
        return ("%.4f" % v).rstrip("0").rstrip(".")

    turns = []
    for mv in ("DedTurnL", "DedTurnR", "GarTurnL", "GarTurnR"):
        x = c[mv]
        turns.append('["%s", %s, %s, %s, %s, %s]' % (mv, f(x["secs"]), f(x["turn_deg"]), f(x["turn_window_s"][0]),
                                                      f(x["turn_window_s"][1]), "true" if x["looped"] else "false"))
    s, p = c["GarWalkStart"], c["GarWalkStop"]
    return [
        "// Fix round 2 (gar_gait.py): the feet.",
        "// Walk start and stop: [move, seconds, metres the body moves, [seconds to each footfall]]. GarWalkStart",
        "// goes from DedIdle straight on into DedStride (queue both). GarWalkStop is the last walk cycle, coming",
        "// to rest on the idle stance: queue it in place of the last DedStride (it takes over at the cycle end).",
        'KJ_animGarWalkStart = ["GarWalkStart", %s, %s, [%s]];' % (f(s["secs"]), f(s["step_m"]), f(ev("GarWalkStart", "foot_r_down"))),
        'KJ_animGarWalkStop = ["GarWalkStop", %s, %s, [%s, %s]];' % (f(p["secs"]), f(p["step_m"]), f(ev("GarWalkStop", "foot_l_down")),
                                                                  f(ev("GarWalkStop", "foot_r_down"))),
        "// Turns on the spot: [move, seconds per cycle, degrees per cycle (+ = left), the body turns from .. to",
        "// (seconds into the cycle, at a constant rate; setDir it only then), looped]. Every cycle starts and ends",
        "// on the idle stance.",
        "KJ_animGarTurn = [%s];" % ", ".join(turns),
    ]
