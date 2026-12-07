"""Garagon's acts (fix round 2): idle, beat, wind-up, beam holds, the end roar and the closing hold.
Imported by gen_gar_anim.py (see MODULES there for the hooks).

What this module makes (FIX2-BRIEF.md items 2, 4, 6 jaw, 8):

  DedIdle       never still: deep slow breaths (chest and shoulders heave), a slow weight shift, the head
                drifting; the jaw closed (jaw_rest), parting a little on each breath out
  GarBeat       a SHORT roar beat (about 3 s): plant, head up and turned a little to his left so the
                face reads from his left side, jaw wide, arms out and low; it ends on the normal
                carriage, which is DedBeamRise's first pose (the moves class chains them)
  DedBeamRise   the wind-up: braced and breathing hard through three chest heaves (the fin waves), then
                a long rear-back inhale (chest swells, head and shoulders back, arms drawn back), then the
                head THRUST forward into the fire pose (KJ_animGarThrust = the start of the snap)
  DedBeamHold   the breath held with RECOIL: the body shoved back and pushing into the beam twice a loop,
  GarBeamHoldL  a heavy breath per loop, the trembling strain; the mouth is solved onto the fire pose's
  GarBeamHoldR  mouth and muzzle each key (it wanders less than 0.5 m), so the beam's root holds
                (GarBeamHoldC is DedBeamHold's clip)
  GarRoarEnd    the victory roar: out of the beam hold (its first pose is the fire pose), chest out, head
                up and turned to his left, jaw wide, arms out wide and LOW (never in front of the face);
                then spent, into the closing hold's first pose
  GarEndHold    the closing hold (loop): heavy slow breathing, head a little low, shoulders heaving, arms
                hanging forward, a slow sway; kept going by queued cycles, left alone it blends to DedIdle

Every clip keeps a breathing sway, so he is never dead still. Pose channels and signs are gen_gar_anim's:
positive pitch of the trunk and head = back / up, positive ded_jaw.pitch closes, yaw + = his left.
"""
import math

import numpy as np

TAU = 2.0 * math.pi

# Clip lengths and the moments inside them (seconds). The defaults() keys may override the lengths.
# [garagon round 3, MOTION] M1: the roars come in and go out over 0.6 to 1.0 s, part by part (hips first, then
# chest, head, arms last), each with an overshoot and a settle (settle_in below), so the turn toward the camera
# side is carried by the body. GarBeat 3.0 -> 4.0 s, GarRoarEnd 5.4 -> 5.8 s.
BEAT = {"secs": 4.0, "planted": 0.40, "roar_start": 0.8, "roar_full": 1.45, "roar_end": 2.35, "settled": 3.95}
RISE_WAVES = (1.0, 2.2, 3.4)       # the three chest heaves (BREATH lights a fin wave on each)
# M2: the inhale no longer throws the head back; the head LOWERS into the fire pose over 0.75 s (lower .. thrust)
# and arrives on the thrust (KJ_animGarThrust, the ignition), pushing a little past it and settling.
RISE = {"secs": 6.6, "inhale_start": 3.6, "inhale_full": 4.8, "thrust": 5.55, "snap": 0.75}
ROAREND = {"secs": 5.8, "gather": 0.8, "roar_start": 1.15, "roar_full": 1.9, "roar_end": 3.6, "spent": 5.0}

# body parts of a pose offset, by channel prefix (M1 staging)
PARTS = {
    "hips": ("root.", "zebra."),
    "chest": ("hrudnik.", "lrameno.", "prameno."),
    "head": ("krk.", "hlava."),
    "arms": ("larm.", "parm.", "lbiceps.", "pbiceps.", "lloket.", "ploket.", "lruka.", "pruka."),
    "tail": ("ded_tail",),
}


def split_parts(pose):
    """{part: sub-offset}; channels of no part go to "hips"."""
    out = {k: {} for k in PARTS}
    for ch, v in pose.items():
        part = "hips"
        for nm, pre in PARTS.items():
            if ch.startswith(pre):
                part = nm
                break
        out[part][ch] = v
    return out


def settle_in(t, t0, dur, zeta=0.55, tail=2.2):
    """0 before t0; a damped step that reaches 1 at t0 + dur with zero speed at its start, overshoots by about
    exp(-zeta pi / sqrt(1 - zeta^2)) (12% at 0.55), swings back and settles; EXACTLY 1 from t0 + tail * dur on
    (the last stretch is blended onto 1), so a clip's end pose stays exact."""
    if t <= t0:
        return 0.0
    u = (t - t0) / dur
    if u >= tail:
        return 1.0
    q = math.sqrt(1.0 - zeta * zeta)
    wn = math.pi / q
    r = 1.0 - math.exp(-zeta * wn * u) * (math.cos(math.pi * u) + (zeta / q) * math.sin(math.pi * u))
    s = _smoother((u - (tail - 0.7)) / 0.7)
    return r * (1.0 - s) + s


def staged(A, pose, offset, weights):
    """Lay an offset on a pose part by part, each part at its own weight (weights {part: w})."""
    for nm, sub in split_parts(offset).items():
        if sub:
            pose = A.add(pose, sub, weights.get(nm, 0.0))
    return pose


def part_weights(t, t_in, t_out, dur_in, dur_out, lag_in=None, lag_out=None):
    """M1: the weight of each part of a roar: in from t_in (hips first, the arms last and slowest), out from
    t_out in the same order; each a settle_in (overshoot and settle), so nothing snaps."""
    lag_in = lag_in or {"hips": 0.0, "tail": 0.05, "chest": 0.10, "head": 0.20, "arms": 0.15}
    lag_out = lag_out or {"hips": 0.0, "tail": 0.05, "chest": 0.05, "head": 0.10, "arms": 0.15}
    zin = {"hips": 0.62, "tail": 0.5, "chest": 0.58, "head": 0.5, "arms": 0.5}
    out = {}
    for nm in PARTS:
        dur_i = dur_in * (1.2 if nm == "arms" else 1.0)
        w = settle_in(t, t_in + lag_in[nm], dur_i, zin[nm])
        if t_out is not None:
            dur_o = dur_out * (1.1 if nm == "arms" else 1.0)
            w -= settle_in(t, t_out + lag_out[nm], dur_o, zin[nm], tail=1.8)
        out[nm] = w
    return out
ENDHOLD_SECS = 5.0                 # two heavy breaths per cycle
ACTS_BLEND = 2.0                   # 1 / seconds: GarBeat and GarRoarEnd blend in over 0.5 s
ENDHOLD_BLEND = 1.0                # 1 / seconds: GarEndHold into DedIdle when left alone


def defaults(rig):
    return {
        # Item 6: the jaw shut at rest (positive closes). The LOOK lane's round 5 head (art NOTES 17:45) is
        # shut and clean from +10 to +15; past +18 the tusks reach the brows.
        "jaw_rest": 12.0,
        # The jaw in the breath and in the roars: round 5's sculpt gapes less, so it opens further for the
        # same look (LOOK: about 10 to 15 deg more than round 4; clean down to -40 and a little past).
        "fire_jaw": -44.0,
        "roar_jaw": -44.0,
        "beat_secs": BEAT["secs"],
        "rise_secs": RISE["secs"],
        "roarend_secs": ROAREND["secs"],
        "endhold_secs": ENDHOLD_SECS,
        # How much he breathes when he stands (gen_gar_anim's breath() units; round 1 idle was 1.6).
        "idle_breath": 2.6,
        "hold_breath": 2.0,         # in the beam holds (on top of the recoil)
        "end_breath": 3.6,          # the closing hold: spent, heaving
        "recoil": 2.6,              # scales the body recoil in the beam holds (round 2: 1.7, frozen on film)
        "face_turn": 12.0,          # degrees the head turns to his LEFT in the roars (the v2/v3 camera side)
        # [garagon round 3, MOTION] M1: the roar is a turn of the whole body toward his left (the camera side):
        # degrees the hips, the lower and the upper chest add (the neck and head keep face_turn on top)
        "roar_turn": [5.0, 4.0, 5.0],
        # M3: the charge. Chest heave depth (gen_gar_anim breath() units; round 2 2.4 read frozen at 105 m),
        # the weight rocked foot to foot (share of the foot spacing either side), the growl's head shake (deg)
        "rise_heave": 6.0,
        "charge_rock": 0.065,
        "charge_shake": 6.0,
    }


# ---------------------------------------------------------------------------------------------------------
# helpers

def _smoother(x):
    x = max(0.0, min(1.0, x))
    return x * x * x * (x * (6.0 * x - 15.0) + 10.0)


def _ramp(t, t0, t1):
    if t1 <= t0:
        return 1.0 if t >= t1 else 0.0
    return _smoother((t - t0) / (t1 - t0))


def env(t, secs, edge=0.6):
    """1 inside a one-shot, easing to 0 over `edge` seconds at both ends (so its first and last poses are
    exactly its reference poses)."""
    return _ramp(t, 0.0, edge) * (1.0 - _ramp(t, secs - edge, secs))


def life(A, leg, t, breath_secs, shift_secs, amt, head=1.0, shift=1.0, phase=0.0):
    """The standing life: one breath every breath_secs (chest and shoulders rise, the pelvis lifts a hair),
    a weight shift every shift_secs (pelvis over one foot then the other, the chest and head rolling after
    it, late), and the head drifting a little. For a loop, give periods that divide its length."""
    br = math.sin(TAU * t / breath_secs + phase)
    sw = math.sin(TAU * t / shift_secs)
    lag = math.sin(TAU * t / shift_secs - 0.7)
    p = A.breath(br, amt)
    p = A.add(p, {
        "root.y": 0.0022 * amt * leg * br,
        # the shoulders heave a little more than breath() lifts them, the arms hang off them
        "lrameno.roll": -0.9 * amt * br, "prameno.roll": 0.9 * amt * br,
        "lloket.pitch": 0.5 * amt * br, "ploket.pitch": 0.5 * amt * br,
        "root.x": 0.022 * leg * sw * shift, "root.roll": 1.0 * sw * shift, "hrudnik.roll": 1.3 * lag * shift,
        "hlava.roll": -0.9 * lag * shift, "root.yaw": 0.7 * sw * shift,
        "hlava.yaw": 2.6 * head * math.sin(TAU * 2.0 * t / shift_secs + 0.9),
        "hlava.pitch": 1.4 * head * math.sin(TAU * 3.0 * t / shift_secs + 1.7),
        "krk.yaw": 1.0 * head * math.sin(TAU * 2.0 * t / shift_secs + 0.5),
        "lruka.pitch": 1.5 * lag, "pruka.pitch": -1.5 * lag,
        "ded_tail1.yaw": -2.0 * sw * shift, "ded_tail2.yaw": -3.0 * lag * shift, "ded_tail3.yaw": -4.0 * lag * shift,
    })
    return p, br


def jaw_angle(mats):
    """Degrees the jaw is turned from the head's own frame (the generator's jaw check measures the same)."""
    r = mats["hlava"][:3, :3].T @ mats["ded_jaw"][:3, :3]
    return math.degrees(math.acos(max(-1.0, min(1.0, (float(np.trace(r)) - 1.0) / 2.0))))


def ref_mats(ctx, pose):
    """The matrices the key builder will make of a clip pose (stiff arms, the tail guard, arms())."""
    A, rig, prof = ctx.A, ctx.rig, ctx.prof
    p = A.tail_guard(rig, A.stiff(dict(pose), prof["arm_stiff"]), prof["tail_floor"])
    return rig.evaluate(A.G.arms(p))[0]


def reach(ctx, pose):
    """Lower the pelvis where the feet could not be reached (as the key builder would), so the mouth solver
    works on the pelvis height the clip will really have."""
    A, rig, prof = ctx.A, ctx.rig, ctx.prof
    free = A.stiff(dict(pose), prof["arm_stiff"])
    drop = rig.reach_drop(A.G.arms(free))
    if drop > 0.0:
        pose = dict(pose)
        pose["root.y"] = pose.get("root.y", 0.0) - drop - 0.006 * rig.leg_len
    return pose


def aim_state(ctx, pose):
    """Mouth position (file space) and muzzle (yaw, pitch) of a clip pose."""
    mats = ctx.evaluate(pose)
    m = ctx.rig.point(mats, "mouth")
    y, p = ctx.A.muzzle(ctx.rig, mats)
    return np.array([m[0], m[1], m[2], y, p])


def hold_mouth(ctx, pose, want, iters=4):
    """Solve the head onto a mouth position and muzzle direction: want = [x, y, z, yaw, pitch] (file
    space, degrees). The pelvis moves sideways and fore and aft, the neck and the head turn, so the body
    can heave and recoil behind a beam root that holds still."""
    chans = ("root.x", "root.z", "krk.pitch", "hlava.pitch", "hlava.yaw")
    steps = (0.05, 0.05, 0.5, 0.5, 0.5)
    pose = reach(ctx, pose)
    for _ in range(iters):
        s0 = aim_state(ctx, pose)
        err = want - s0
        if abs(err[0]) + abs(err[1]) + abs(err[2]) < 0.01 and abs(err[3]) + abs(err[4]) < 0.05:
            break
        J = np.zeros((5, 5))
        for j, (c, h) in enumerate(zip(chans, steps)):
            q = dict(pose)
            q[c] = q.get(c, 0.0) + h
            J[:, j] = (aim_state(ctx, q) - s0) / h
        try:
            d = np.linalg.solve(J, err)
        except np.linalg.LinAlgError:
            d = np.linalg.lstsq(J, err, rcond=None)[0]
        pose = dict(pose)
        for c, v in zip(chans, d):
            pose[c] = pose.get(c, 0.0) + float(v)
    return pose


# ---------------------------------------------------------------------------------------------------------
# DedIdle

def clip_idle(ctx):
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    leg = rig.leg_len
    secs = prof["idle_secs"]
    jr = prof["jaw_rest"]

    def fn(p):
        t = p * secs
        pose, br = life(A, leg, t, secs / 3.0, secs, prof["idle_breath"])
        pose = A.add(n, pose)
        # he looks left, back, right, back (slow, held), over the drifting head
        look = 8.0 * (A.ramp(t, 1.0, 2.6) - A.ramp(t, 4.0, 5.4)) - 7.0 * (A.ramp(t, 6.0, 7.4) - A.ramp(t, 8.8, 10.2))
        twitch = 0.0
        for t0 in (2.1, 7.6):
            twitch += A.pulse(t - t0, 0.18) - 0.6 * A.pulse(t - t0 - 0.35, 0.22)
        pose = A.add(pose, {"hlava.yaw": 0.62 * look, "krk.yaw": 0.33 * look, "hrudnik.yaw": 0.12 * look,
                            "ded_tail3.yaw": 9.0 * twitch})
        # the jaw shut; it parts a few degrees as each breath goes out (a snort, not a gape)
        pose["ded_jaw.pitch"] = jr - 4.0 * max(0.0, -br) ** 1.5
        return pose
    return {"move": "DedIdle", "file": "ded_idle", "secs": secs, "looped": True, "keys": 32, "fn": fn,
            "events": [("breath_in", 1.0 / 12.0, "throat"), ("breath_in", 5.0 / 12.0, "throat"),
                       ("breath_in", 9.0 / 12.0, "throat")]}


# ---------------------------------------------------------------------------------------------------------
# GarBeat

def roar_pose(ctx, depth=1.0):
    """The roar itself, as an offset from the normal carriage: chest out, head up and turned to his left
    (the face reads from his left side), arms out wide and low, claws spread. The jaw is set by the clip."""
    leg = ctx.rig.leg_len
    ft = ctx.prof["face_turn"]
    rt = ctx.prof.get("roar_turn", [0.0, 0.0, 0.0])
    return {"zebra.pitch": 4.0, "hrudnik.pitch": 7.0, "krk.pitch": 5.0, "hlava.pitch": 7.0,
            # [garagon round 3, MOTION] M1: the body turns toward his left with the head (hips, belly, chest)
            "root.yaw": rt[0], "zebra.yaw": rt[1], "hrudnik.yaw": rt[2],
            "krk.yaw": 0.35 * ft, "hlava.yaw": 0.65 * ft, "hlava.roll": -3.0,
            "root.z": -0.012 * leg, "root.y": 0.004 * leg, "root.pitch": -1.5,
            "lrameno.roll": -6.0, "prameno.roll": 6.0, "lrameno.yaw": 7.0, "prameno.yaw": -7.0,
            # arms out to the sides and low: lifted out, swung back and turned so the forearms point out, not
            # forward (in game the forward forearms rose in front of his chin from the side)
            "larm.out": 30.0 * depth, "parm.out": 30.0 * depth, "larm.swing": -12.0 * depth, "parm.swing": -12.0 * depth,
            "lbiceps.yaw": 35.0 * depth, "pbiceps.yaw": -35.0 * depth,
            "lloket.pitch": 4.0, "ploket.pitch": 4.0, "lruka.pitch": -24.0, "pruka.pitch": -24.0,
            "ded_tail1.pitch": -5.0, "ded_tail2.pitch": -3.0}


def clip_beat(ctx):
    """GarBeat: plant, a short roar with the face showing, and straight on (the end is the normal carriage,
    where DedBeamRise starts; the moves class chains them)."""
    A, rig, prof, n = ctx.A, ctx.rig, ctx.prof, ctx.n
    leg = rig.leg_len
    secs = prof["beat_secs"]
    sc = secs / BEAT["secs"]
    jr, jroar = prof["jaw_rest"], prof["roar_jaw"]
    plant = {"root.y": -0.028 * leg, "root.z": 0.008 * leg, "zebra.pitch": -3.0, "hrudnik.pitch": -5.0,
             "krk.pitch": -5.0, "hlava.pitch": -7.0, "larm.out": 6.0, "parm.out": 6.0, "lloket.pitch": 12.0,
             "ploket.pitch": 12.0, "lrameno.roll": 3.0, "prameno.roll": -3.0, "ded_tail1.pitch": 2.0}
    roar = roar_pose(ctx)

    def fn(p):
        t = p * secs / sc
        # [garagon round 3, MOTION] M1: the gather, then the roar laid on part by part (hips lead, arms last),
        # each over about 0.6 s to arrive plus an overshoot and settle; out the same way from roar_end
        w_p = A.ramp(t, 0.0, 0.6) * (1.0 - A.ramp(t, 0.5, 1.2))
        wr = part_weights(t, 0.45, BEAT["roar_end"], 0.75, 0.72)
        pose = staged(A, A.add(n, plant, w_p), roar, wr)
        # the jaw: clamped shut in the plant, thrown wide in the roar, shut again as he settles
        jopen = A.ramp(t, 0.7, 1.25) * (1.0 - A.ramp(t, 2.2, 2.95))
        pose["ded_jaw.pitch"] = jr + 2.0 * w_p + (jroar - jr) * jopen
        # the cry shakes the head, the jaw and the hands; he leans into it as it goes on
        shake = jopen * A.ramp(t, 1.0, 1.35)
        pose = A.add(pose, {"hlava.roll": 2.2 * math.sin(TAU * 2.3 * t), "ded_jaw.pitch": 2.0 * math.sin(TAU * 3.6 * t),
                            "hrudnik.roll": 0.8 * math.sin(TAU * 2.7 * t + 1.0), "lruka.pitch": 4.0 * math.sin(TAU * 2.5 * t),
                            "pruka.pitch": 4.0 * math.sin(TAU * 2.5 * t + 2.0), "ded_tail3.yaw": 6.0 * math.sin(TAU * 0.8 * t),
                            "krk.pitch": -3.0 * A.ramp(t, 1.4, 2.2), "hrudnik.pitch": -2.0 * A.ramp(t, 1.4, 2.2)}, shake)
        # breathing under it all (eased off at both ends, so the clip starts and ends on the carriage)
        lf, _br = life(A, leg, t, 2.6, 6.0, 1.6, head=0.5)
        pose = A.add(pose, lf, env(t, BEAT["secs"], 0.45))
        return pose
    ev = [("planted", BEAT["planted"], "mouth"), ("roar_start", BEAT["roar_start"], "mouth"),
          ("roar_full", BEAT["roar_full"], "mouth"), ("roar_end", BEAT["roar_end"], "mouth"),
          ("settled", BEAT["settled"], "mouth")]
    return {"move": "GarBeat", "file": "gar_beat", "secs": secs, "looped": False, "keys": 26, "fn": fn,
            "key_step_max": prof["key_step_max"],
            "events": [(nm, tt * sc / secs, wh) for nm, tt, wh in ev]}


# ---------------------------------------------------------------------------------------------------------
# DedBeamRise: the wind-up

def clip_rise(ctx):
    A, rig, prof, n, chg, fire = ctx.A, ctx.rig, ctx.prof, ctx.n, ctx.chg, ctx.fire
    leg = rig.leg_len
    secs = prof["rise_secs"]
    sc = secs / RISE["secs"]
    jr = prof["jaw_rest"]
    t_in0, t_in1, t_th, snap = RISE["inhale_start"], RISE["inhale_full"], RISE["thrust"], RISE["snap"]
    # the charge posture: gen_gar_anim's charge pose with the jaw shut
    c = dict(chg)
    c["ded_jaw.pitch"] = jr
    # ...with the forearms lower than the charge pose holds them (raised, they hid his throat and chin
    # from the side in game): forward and down, the claws hanging
    for sd in "lp":
        c[sd + "arm.swing"] = n[sd + "arm.swing"] + 2.0
        c[sd + "loket.pitch"] = n[sd + "loket.pitch"] + 8.0
        c[sd + "ruka.pitch"] = n.get(sd + "ruka.pitch", 0.0) + 4.0
    # the rear-back inhale, on top of the charge: chest swelling, head and shoulders back, arms drawn back
    # the inhale, on top of the charge: chest swelling, shoulders up and back, arms drawn back. [garagon round 3,
    # MOTION] M2: the head no longer tips back to the sky (round 2: krk 7, hlava 18 deg up): it lifts only a
    # little and stays near level (the neck and head take back most of the chest's swell; acts1 showed the
    # muzzle 16 deg up with krk 1 / hlava 2), so the face shows from the side all through the wind-up
    rear = {"root.z": 0.018 * leg, "root.y": -0.012 * leg, "root.pitch": 2.0,
            "zebra.pitch": 5.0, "hrudnik.pitch": 12.0, "krk.pitch": -5.0, "hlava.pitch": -8.0,
            "lrameno.roll": -12.0, "prameno.roll": 12.0, "lrameno.yaw": 7.0, "prameno.yaw": -7.0,
            "larm.swing": -16.0, "parm.swing": -16.0, "larm.out": 16.0, "parm.out": 16.0,
            "lbiceps.yaw": 12.0, "pbiceps.yaw": -12.0,
            "lloket.pitch": 10.0, "ploket.pitch": 10.0, "lruka.pitch": -10.0, "pruka.pitch": -10.0,
            "ded_tail1.pitch": -3.0, "ded_tail2.pitch": -2.0, "ded_jaw.pitch": 2.0}
    spacing = abs(float(rig.points["foot_l"][0] - rig.points["foot_p"][0]))
    rock_m = prof["charge_rock"] * spacing
    shake_d = prof["charge_shake"]

    def fn(p):
        t = p * secs / sc
        w_c = A.ramp(t, 0.0, 1.0)                     # into the charge, straight out of the beat
        w_rear = A.ramp(t, t_in0, t_in1)              # the long inhale
        # M2: the head and chest LOWER onto the fire pose over `snap` seconds, arriving on the thrust (the
        # ignition), overshooting a little forward and settling (settle_in: zero speed at its start, no snap)
        # (one S over `snap` + 0.05 s, arriving on the thrust, then a small push past it at the ignition that
        # settles by 6.1 s; the round 2 snap 1 - (1 - u)^2.2 moved most of it in 3 frames)
        w_f = A.ramp(t, t_th - snap, t_th + 0.05)
        jab = math.sin(math.pi * min(1.0, max(0.0, (t - t_th + 0.05) / 0.55))) ** 2
        base = A.mix(A.add(A.mix(n, c, w_c), rear, w_rear), fire, w_f + 0.07 * jab)
        pose = base
        live = max(0.0, 1.0 - min(1.0, w_f))
        # the breath's kick: a shudder through chest, head and arms after the ignition, gone by the hold
        kick = math.sin(math.pi * min(1.0, max(0.0, (t - t_th) / (RISE["secs"] - t_th)))) * (1.0 if t > t_th else 0.0)
        pose = A.add(pose, {"hrudnik.pitch": 1.5 * math.sin(TAU * 4.0 * t), "hlava.roll": 1.2 * math.sin(TAU * 3.3 * t + 0.4),
                            "lruka.pitch": 3.0 * math.sin(TAU * 3.7 * t), "pruka.pitch": 3.0 * math.sin(TAU * 3.7 * t + 1.5),
                            "lrameno.roll": -2.0 * math.sin(TAU * 2.0 * t), "prameno.roll": 2.0 * math.sin(TAU * 2.0 * t)}, kick)
        # M3: the charge is never still. Each wave a deep heave (chest up, shoulders up, the pelvis lifting), a
        # growl that shakes the head side to side on its top, and the weight rocked from foot to foot between
        # the heaves (pelvis over one foot, the chest leaning after it), all eased in from the beat and out
        # into the inhale
        heave = 0.0
        growl = 0.0
        for i, tw in enumerate(RISE_WAVES):
            x = (t - tw + 0.25) / 0.95
            if 0.0 < x < 1.0:
                b = math.sin(math.pi * x) ** 2
                heave += (1.0 + 0.15 * i) * b
                growl += b * (1.0 if x > 0.25 else x / 0.25)
        on = A.ramp(t, 0.3, 1.0) * (1.0 - A.ramp(t, t_in0, t_in1)) * live
        pose = A.add(pose, A.breath(1.0, prof["rise_heave"] * heave * live * (1.0 - 0.7 * w_rear)))
        pose = A.add(pose, {"root.y": 0.008 * leg * heave * live * (1.0 - w_rear)})
        rk = math.sin(math.pi * (t - 0.4) / 1.2)       # over the left foot, then the right, a full rock per 2.4 s
        lag = math.sin(math.pi * (t - 0.6) / 1.2)
        pose = A.add(pose, {"root.x": rock_m * rk, "root.roll": 2.5 * rk, "zebra.roll": 1.0 * lag,
                            "hrudnik.roll": 2.0 * lag, "hlava.roll": -2.5 * lag, "root.yaw": 3.5 * rk, "hrudnik.yaw": 2.0 * lag,
                            "root.z": 0.025 * leg * math.sin(math.pi * (t - 0.4) / 0.6),
                            "lrameno.roll": -2.0 * max(0.0, lag), "prameno.roll": 2.0 * max(0.0, -lag),
                            "ded_tail1.yaw": -3.0 * lag, "ded_tail2.yaw": -4.0 * lag, "ded_tail3.yaw": -5.0 * lag}, on)
        sh = growl * on
        pose = A.add(pose, {"hlava.yaw": shake_d * math.sin(TAU * 2.6 * t), "krk.yaw": 0.4 * shake_d * math.sin(TAU * 2.6 * t - 0.6),
                            "hlava.roll": 0.6 * shake_d * math.sin(TAU * 2.6 * t + 1.1), "ded_jaw.pitch": -6.0,
                            "lruka.pitch": 4.0 * math.sin(TAU * 3.1 * t), "pruka.pitch": 4.0 * math.sin(TAU * 3.1 * t + 1.9)}, sh)
        # breathing hard between the heaves, and the strain: chest, head and hands tremble
        lf, _br = life(A, leg, t, 1.5, 4.0, 1.4, head=0.6, shift=0.3)
        pose = A.add(pose, lf, env(t, RISE["secs"], 0.5) * live * (1.0 - 0.6 * w_rear))
        effort = A.ramp(t, 0.6, 2.4) * live
        pose = A.add(pose, {"hrudnik.roll": 0.5 * math.sin(TAU * 1.9 * t), "hlava.roll": 0.8 * math.sin(TAU * 2.3 * t + 0.7),
                            "lruka.pitch": 2.5 * math.sin(TAU * 2.1 * t), "pruka.pitch": 2.5 * math.sin(TAU * 2.1 * t + 1.9),
                            "ded_tail3.yaw": 4.0 * math.sin(TAU * 0.9 * t)}, effort)
        # the inhale shudders at its top, just before the head comes down
        top = A.ramp(t, t_in1 - 0.6, t_in1) * live
        pose = A.add(pose, {"hrudnik.pitch": 0.8 * math.sin(TAU * 6.0 * t), "hlava.pitch": 0.8 * math.sin(TAU * 6.0 * t + 1.0)}, top)
        return pose
    ev = [("wave%d" % (i + 1), tw, "throat") for i, tw in enumerate(RISE_WAVES)]
    ev += [("inhale_start", t_in0, "throat"), ("inhale_full", t_in1, "mouth"), ("thrust", t_th, "mouth"),
           ("snap_done", t_th + 0.45, "mouth"), ("fire_ready", RISE["secs"], "mouth")]
    return {"move": "DedBeamRise", "file": "ded_beamrise", "secs": secs, "looped": False, "keys": 50, "fn": fn,
            "key_step_max": prof["key_step_max"], "end_ref": ctx.f_mats,
            "events": [(nm, tt * sc / secs, wh) for nm, tt, wh in ev]}


# ---------------------------------------------------------------------------------------------------------
# The beam holds: recoil

def clip_hold(ctx, fire, move, file, aim):
    """The breath held, with recoil: the body is shoved back and drives into the beam again twice a loop
    (pelvis back and down, the trunk tipped back, shoulders up, arms flung out; then forward and braced),
    with a heavy breath across the loop and the strain trembling in the chest and arms. Each key the mouth
    is solved back onto the fire pose's mouth and muzzle, the mouth giving 0.2 m along the beam with each
    shove, so the beam's root holds while the body works behind it."""
    A, rig, prof = ctx.A, ctx.rig, ctx.prof
    leg = rig.leg_len
    secs = prof["hold_secs"]
    rc = prof["recoil"]
    base = aim_state(ctx, fire)
    fm = ctx.evaluate(fire)
    a = A.R.apply(fm["hlava"], rig.piv["hlava"])
    axis = rig.point(fm, "mouth") - a
    axis = axis / float(np.linalg.norm(axis))
    shove = {"root.z": 0.022 * leg, "root.y": -0.010 * leg, "zebra.pitch": 2.5, "hrudnik.pitch": 3.5,
             "lrameno.roll": -4.0, "prameno.roll": 4.0, "larm.swing": -7.0, "parm.swing": -7.0,
             "larm.out": 7.0, "parm.out": 7.0, "lloket.pitch": 6.0, "ploket.pitch": 6.0,
             "lruka.pitch": -6.0, "pruka.pitch": -6.0, "ded_tail1.pitch": 2.0}

    def fn(p):
        # k: 1 = shoved back (at the loop start: the kick as the hold takes over from the rise), 0.2 = driven in
        k = 0.6 + 0.4 * math.cos(TAU * 2.0 * p)
        pose = A.add(fire, shove, rc * k)
        # [garagon round 3, MOTION] M4: the shoulders PUSH the breath out each time he drives in (shoulders
        # forward and down, chest down onto it, arms braced forward), and the weight shifts a little side to side
        dr = (0.6 - k) / 0.4
        pose = A.add(pose, {"lrameno.yaw": -7.0 * dr, "prameno.yaw": 7.0 * dr, "lrameno.roll": 3.0 * dr,
                            "prameno.roll": -3.0 * dr, "hrudnik.pitch": -2.5 * dr, "larm.swing": 6.0 * dr,
                            "parm.swing": 6.0 * dr, "root.x": 0.012 * leg * math.sin(TAU * p),
                            "root.roll": 1.2 * math.sin(TAU * p), "hrudnik.roll": -0.8 * math.sin(TAU * p - 0.5)})
        lf, _br = life(A, leg, p * secs, secs, secs, prof["hold_breath"], head=0.0, shift=0.4)
        pose = A.add(pose, lf)
        pose = A.add(pose, {"hrudnik.roll": 0.35 * math.sin(TAU * 5 * p + 1.0), "zebra.roll": 0.2 * math.sin(TAU * 4 * p + 0.3),
                            "lruka.pitch": 1.6 * math.sin(TAU * 4 * p), "pruka.pitch": 1.6 * math.sin(TAU * 4 * p + 2.4),
                            "lloket.pitch": 1.0 * math.sin(TAU * 5 * p + 0.5), "ploket.pitch": 1.0 * math.sin(TAU * 5 * p + 2.9),
                            "ded_tail3.yaw": 2.5 * math.sin(TAU * 2 * p), "ded_tail2.yaw": 1.2 * math.sin(TAU * 2 * p - 0.6)})
        pose["ded_jaw.pitch"] = fire["ded_jaw.pitch"] + 1.2 * math.sin(TAU * 6 * p + 1.3)
        # the beam root gives a little along the beam with each shove
        want = base.copy()
        want[:3] = base[:3] - axis * 0.22 * (k - 0.6) / 0.4
        want[3] += 0.12 * math.sin(TAU * 3 * p + 0.4)
        return hold_mouth(ctx, pose, want)
    return {"move": move, "file": file, "secs": secs, "looped": True, "keys": 24, "fn": fn,
            "events": [("furnace", 0.0, "mouth"), ("shoved", 0.0, "throat"), ("driven", 0.25, "throat")], "aim": aim}


# ---------------------------------------------------------------------------------------------------------
# GarEndHold and GarRoarEnd

def end_pose(ctx):
    """The closing hold's carriage: spent. Head a little low, chest sunk, knees a little more bent, arms
    hanging forward, the jaw parted for breath."""
    leg = ctx.rig.leg_len
    n = ctx.n
    e = ctx.A.add(n, {"root.y": -0.018 * leg, "root.z": 0.006 * leg, "zebra.pitch": -2.5, "hrudnik.pitch": -4.0,
                      "krk.pitch": -5.0, "hlava.pitch": -4.0, "larm.swing": 7.0, "parm.swing": 7.0,
                      "larm.out": 3.0, "parm.out": 3.0, "lloket.pitch": 4.0, "ploket.pitch": 4.0,
                      "lruka.pitch": 6.0, "pruka.pitch": 6.0, "lrameno.roll": 2.5, "prameno.roll": -2.5,
                      "ded_tail1.pitch": 1.0})
    e["ded_jaw.pitch"] = ctx.prof["jaw_rest"] - 6.0
    return e


def endhold_fn(ctx):
    A, rig, prof = ctx.A, ctx.rig, ctx.prof
    leg = rig.leg_len
    secs = prof["endhold_secs"]
    e = end_pose(ctx)

    def fn(p):
        t = p * secs
        lf, br = life(A, leg, t, secs / 2.0, secs, prof["end_breath"], head=0.8, shift=1.3)
        pose = A.add(e, lf)
        # breathing out through the mouth: the jaw drops as the chest falls; the head lifts on the breath in
        pose["ded_jaw.pitch"] = e["ded_jaw.pitch"] - 7.0 * max(0.0, -br)
        pose = A.add(pose, {"krk.pitch": 1.5 * br, "root.z": 0.003 * leg * br})
        return pose
    return fn


def clip_endhold(ctx):
    fn = endhold_fn(ctx)
    prof = ctx.prof
    return {"move": "GarEndHold", "file": "gar_endhold", "secs": prof["endhold_secs"], "looped": True, "keys": 26,
            "fn": fn, "events": [("breath_in", 0.125, "throat"), ("breath_out", 0.375, "mouth"), ("breath_in", 0.625, "throat"),
                                 ("breath_out", 0.875, "mouth")]}


def clip_roarend(ctx, end_first):
    """GarRoarEnd: the victory roar out of the beam hold (first pose = the fire pose; it also plays from the
    idle, through the act blend), ending on GarEndHold's first pose."""
    A, rig, prof, n, fire = ctx.A, ctx.rig, ctx.prof, ctx.n, ctx.fire
    leg = rig.leg_len
    secs = prof["roarend_secs"]
    sc = secs / ROAREND["secs"]
    jr, jroar = prof["jaw_rest"], prof["roar_jaw"]
    gather = {"root.y": -0.030 * leg, "root.z": 0.012 * leg, "zebra.pitch": -3.0, "hrudnik.pitch": -6.0,
              "krk.pitch": -6.0, "hlava.pitch": -8.0, "larm.swing": -2.0, "parm.swing": -2.0, "larm.out": 10.0,
              "parm.out": 10.0, "lloket.pitch": 22.0, "ploket.pitch": 22.0, "lrameno.roll": 4.0, "prameno.roll": -4.0,
              "ded_tail1.pitch": 2.0}
    roar = roar_pose(ctx, depth=1.2)
    roar = A.add(roar, {"hrudnik.pitch": 3.0, "zebra.pitch": 1.5, "hlava.pitch": 0.0, "root.y": 0.004 * leg,
                        "lruka.pitch": -6.0, "pruka.pitch": -6.0, "larm.swing": -6.0, "parm.swing": -6.0})

    def fn(p):
        t = p * secs / sc
        # out of the breath: the fire pose lets go over the first 0.9 s
        # [garagon round 3, MOTION] M1: the fire pose lets go over 1.1 s, the gather, then the roar part by
        # part (hips lead, arms last), each arriving over about 0.7 s with an overshoot and settle; out the same
        w_off = A.ramp(t, 0.0, 1.1)
        base = A.mix(fire, n, w_off)
        w_g = A.ramp(t, 0.15, 0.85) * (1.0 - A.ramp(t, 0.85, 1.7))
        wr = part_weights(t, 0.8, ROAREND["roar_end"], 0.8, 0.75)
        pose = staged(A, A.add(base, gather, w_g), roar, wr)
        # into the closing hold's first pose
        w_e = A.ramp(t, 4.2, ROAREND["secs"] - 0.05)
        pose = A.mix(pose, end_first, w_e)
        jopen = A.ramp(t, 1.0, 1.65) * (1.0 - A.ramp(t, ROAREND["roar_end"], ROAREND["spent"] - 0.4))
        jaw_base = fire["ded_jaw.pitch"] + (jr - fire["ded_jaw.pitch"]) * A.ramp(t, 0.1, 0.9)
        jaw = jaw_base + (jroar - jaw_base) * jopen
        pose["ded_jaw.pitch"] = jaw + (end_first["ded_jaw.pitch"] - jaw) * w_e
        shake = jopen * A.ramp(t, 1.5, 1.9)
        pose = A.add(pose, {"hlava.roll": 2.4 * math.sin(TAU * 2.2 * t), "ded_jaw.pitch": 2.0 * math.sin(TAU * 3.5 * t),
                            "hrudnik.roll": 0.9 * math.sin(TAU * 2.6 * t + 1.0), "lruka.pitch": 5.0 * math.sin(TAU * 2.4 * t),
                            "pruka.pitch": 5.0 * math.sin(TAU * 2.4 * t + 2.0), "lloket.pitch": 3.0 * math.sin(TAU * 1.9 * t),
                            "ploket.pitch": 3.0 * math.sin(TAU * 1.9 * t + 1.3), "ded_tail3.yaw": 7.0 * math.sin(TAU * 0.7 * t),
                            # he pushes the cry out: the chest heaves with it and he leans in late
                            "hrudnik.pitch": 1.5 * math.sin(TAU * 1.1 * t) - 2.5 * A.ramp(t, 2.4, 3.4),
                            "krk.pitch": -2.0 * A.ramp(t, 2.4, 3.4)}, shake)
        # breathing all through (none at the very start and end: those poses are fixed)
        lf, _br = life(A, leg, t, 2.5, 5.0, 2.0, head=0.4)
        pose = A.add(pose, lf, env(t, ROAREND["secs"], 0.6))
        return pose
    ev = [("gather", ROAREND["gather"], "mouth"), ("roar_start", ROAREND["roar_start"], "mouth"),
          ("roar_full", ROAREND["roar_full"], "mouth"), ("roar_end", ROAREND["roar_end"], "mouth"),
          ("spent", ROAREND["spent"], "mouth")]
    return {"move": "GarRoarEnd", "file": "gar_roarend", "secs": secs, "looped": False, "keys": 34, "fn": fn,
            "key_step_max": prof["key_step_max"], "start_ref": ctx.f_mats,
            "events": [(nm, tt * sc / secs, wh) for nm, tt, wh in ev]}


# ---------------------------------------------------------------------------------------------------------
# hooks

def clips(ctx):
    aim = ctx.prof["aim_yaw"]
    endhold = clip_endhold(ctx)
    end_first = endhold["fn"](0.0)
    roarend = clip_roarend(ctx, end_first)
    roarend["end_ref"] = ref_mats(ctx, end_first)
    return [
        clip_idle(ctx),
        clip_beat(ctx),
        clip_rise(ctx),
        clip_hold(ctx, ctx.fire, "DedBeamHold", "ded_beamhold", 0.0),
        clip_hold(ctx, ctx.fire_l, "GarBeamHoldL", "gar_beamhold_l", +aim),
        clip_hold(ctx, ctx.fire_r, "GarBeamHoldR", "gar_beamhold_r", -aim),
        roarend,
        endhold,
    ]


MINE = ("DedIdle", "GarBeat", "DedBeamRise", "DedBeamHold", "GarBeamHoldL", "GarBeamHoldR", "GarRoarEnd", "GarEndHold")
_KEYS = {}


def check(ctx, clip, keys, report, failures):
    """Offline checks for the acts: the jaw shut in the idle, the hands below the face in the roars, never
    still, and the key budget (285 keys for these clips)."""
    mv = clip["move"]
    if mv not in MINE:
        return
    rig, prof, R = ctx.rig, ctx.prof, ctx.A.R
    lines = []
    _KEYS[mv] = len(keys)
    if mv == "DedIdle":
        jaws = [jaw_angle(m) for _t, m in keys]
        lines.append("acts: jaw in the idle %.1f to %.1f deg from the sculpt (jaw_rest %+.0f; + closes)"
                     % (min(jaws), max(jaws), prof["jaw_rest"]))
    if mv in ("GarBeat", "GarRoarEnd"):
        # arms low, so the face shows from the side: the hands well under the mouth, the elbows under the shoulders
        worst, elbow = -1e9, -1e9
        ev = {nm: ph for nm, ph, _w in clip["events"]}
        for _t, m in keys:
            if not (ev["roar_start"] <= _t <= ev["roar_end"]):
                continue
            mouth_y = float(rig.point(m, "mouth")[1])
            for s in "lp":
                worst = max(worst, float(rig.point(m, "hand_" + s)[1]) - mouth_y)
                elbow = max(elbow, float(R.apply(m[s + "loket"], rig.piv[s + "loket"])[1])
                            - float(R.apply(m[s + "biceps"], rig.piv[s + "biceps"])[1]))
        jaws = [jaw_angle(m) for _t, m in keys]
        lines.append("acts: in the roar, hands at least %.1f m below the mouth, elbows at least %.1f m below the shoulders; jaw open up "
                     "to %.0f deg" % (-worst, -elbow, max(jaws)))
        if worst > -12.5 or elbow > -5.0:
            failures.append("%s: an arm comes up toward the face (hands %.1f m under the mouth, elbows %.1f m under the "
                            "shoulders; want 12.5 and 5; in v2 11 m hid his chin)" % (mv, -worst, -elbow))
    # never still: in every second of the clip the shoulders move at least 0.08 m
    secs = clip["secs"]
    pts = []
    for t, m in keys:
        sh = 0.5 * (R.apply(m["lbiceps"], rig.piv["lbiceps"]) + R.apply(m["pbiceps"], rig.piv["pbiceps"]))
        pts.append((t * secs, sh, R.apply(m["hlava"], rig.piv["hlava"])))
    least_sh, least_hd = 9e9, 9e9
    for i in range(len(pts)):
        j = i
        while j + 1 < len(pts) and pts[j + 1][0] - pts[i][0] <= 1.0:
            j += 1
        if pts[j][0] - pts[i][0] < 0.8:
            continue
        seg = np.array([q[1] for q in pts[i:j + 1]])
        hd = np.array([q[2] for q in pts[i:j + 1]])
        least_sh = min(least_sh, float(np.max(np.linalg.norm(seg - seg[0], axis=1))))
        least_hd = min(least_hd, float(np.max(np.linalg.norm(hd - hd[0], axis=1))))
    lines.append("acts: in every second the shoulders move at least %.2f m, the head joint %.2f m" % (least_sh, least_hd))
    if least_sh < 0.08:
        failures.append("%s: nearly still for a second (shoulders move %.2f m)" % (mv, least_sh))
    if mv == MINE[-1] or len(_KEYS) == len(MINE):
        lines.append("acts: keys written by the acts clips so far %d (budget 295; round 3: DedBeamLower gave 12 keys): %s"
                     % (sum(_KEYS.values()), ", ".join("%s %d" % kv for kv in _KEYS.items())))
        if len(_KEYS) == len(MINE) and sum(_KEYS.values()) > 295:
            failures.append("acts clips write %d keys (budget 295; round 3: DedBeamLower gave 12 keys)" % sum(_KEYS.values()))
    for ln in lines:
        report.append("    [%s] %s" % (mv, ln))


def hpp_defines(timing, prefix):
    by = {c["move"]: c for c in timing["clips"]}

    def secs(m):
        return ("%.3f" % by[m]["secs"]).rstrip("0").rstrip(".")
    out = ["// gar_acts.py: the victory roar and the closing hold; GarBeat and GarRoarEnd blend in over 1 / GAR_BLEND_ACTS s",
           "#define GAR_BLEND_ACTS %s" % ACTS_BLEND]
    if "GarRoarEnd" in by:
        out += ["#define GAR_RTM_ROAREND \"%sgar_roarend.rtm\"" % prefix, "#define GAR_SPD_ROAREND -%s" % secs("GarRoarEnd")]
    if "GarEndHold" in by:
        out += ["#define GAR_RTM_ENDHOLD \"%sgar_endhold.rtm\"" % prefix, "#define GAR_SPD_ENDHOLD -%s" % secs("GarEndHold"),
                "#define GAR_BLEND_ENDHOLD %s" % ENDHOLD_BLEND]
    return out


FROM_LOOPS = ('"DedIdle", DED_COST_ACT, "DedWalk", DED_COST_ACT, "DedStride", DED_COST_ACT, "DedTurnL", DED_COST_ACT, '
              '"DedTurnR", DED_COST_ACT')


def hpp_states(timing, prefix):
    by = {c["move"]: c for c in timing["clips"]}
    out = {}
    if "GarBeat" in by:
        out["GarBeat"] = [
            "        // the short roar beat (gar_acts.py): an act that may run straight on into DedBeamRise (it ends on",
            "        // the normal carriage, where the rise starts), or back to the idle. A 0.5 s blend in, so the roar",
            "        // lands at its timing-table seconds",
            "        class GarBeat : DedAct",
            "        {",
            "            file = GAR_RTM_BEAT;",
            "            speed = GAR_SPD_BEAT;",
            "            interpolationSpeed = GAR_BLEND_ACTS;",
            "            interpolateTo[] = {\"DedBeamRise\", DED_COST, \"DedIdle\", DED_COST};",
            "        };"]
    if "GarRoarEnd" in by:
        to = '"GarEndHold", DED_COST, "DedIdle", DED_COST' if "GarEndHold" in by else '"DedIdle", DED_COST'
        out["GarRoarEnd"] = [
            "        // the victory roar (gar_acts.py): its own clip, face visible, arms out wide and low. It starts",
            "        // straight out of the beam hold and the aim holds (its first pose is the fire pose) or from the",
            "        // loops, and ends on GarEndHold's first pose: queue GarEndHold behind it for the closing hold",
            "        class GarRoarEnd : DedAct",
            "        {",
            "            file = GAR_RTM_ROAREND;",
            "            speed = GAR_SPD_ROAREND;",
            "            interpolationSpeed = GAR_BLEND_ACTS;",
            "            interpolateFrom[] = {%s, \"DedBeamHold\", DED_COST, \"GarBeamHoldL\", DED_COST, "
            "\"GarBeamHoldC\", DED_COST, \"GarBeamHoldR\", DED_COST};" % FROM_LOOPS,
            "            interpolateTo[] = {%s};" % to,
            "        };"]
    if "GarEndHold" in by:
        out["GarEndHold"] = [
            "        // the closing hold (gar_acts.py): a loop of heavy breathing after the victory roar. A script",
            "        // keeps it by queuing its cycles (playMove, one per cycle, like the aim holds); left alone after",
            "        // a cycle he blends back to DedIdle",
            "        class GarEndHold : DedBase",
            "        {",
            "            file = GAR_RTM_ENDHOLD;",
            "            speed = GAR_SPD_ENDHOLD;",
            "            interpolationSpeed = GAR_BLEND_ENDHOLD;",
            "            interpolateFrom[] = {\"GarRoarEnd\", DED_COST, \"DedIdle\", DED_COST_ACT};",
            "            interpolateTo[] = {\"DedIdle\", DED_COST};",
            "        };"]
    return out


def sqf_lines(timing, prof, holds):
    by = {c["move"]: c for c in timing["clips"]}

    def arr(v):
        if isinstance(v, (list, tuple)):
            return "[" + ", ".join(arr(x) for x in v) + "]"
        if isinstance(v, str):
            return '"%s"' % v
        if isinstance(v, float):
            text = ("%.4f" % v).rstrip("0").rstrip(".")
            return "0" if text in ("-0", "") else text
        return str(v)
    out = ["// gar_acts.py (fix round 2): the wind-up, the victory roar and the closing hold."]
    r = by.get("DedBeamRise")
    if r:
        ev = {e["name"]: e for e in r["events"]}
        out += ["// DedBeamRise: seconds it takes; [event, seconds, [right, forward, up]] (waves at the throat, the",
                "// inhale, the thrust = the start of the head's snap forward: fire the ignition flash on it).",
                "KJ_animGarRiseSecs = %s;" % arr(float(r["secs"])),
                "KJ_animGarRise = %s;" % arr([[e["name"], float(e["t"]), e["pos"]] for e in r["events"]])]
        if "inhale_start" in ev:
            out.append("KJ_animGarInhale = %s;" % arr([float(ev["inhale_start"]["t"]), float(ev["inhale_full"]["t"])]))
    e = by.get("GarRoarEnd")
    if e:
        out += ["// GarRoarEnd: the victory roar out of the beam hold; [event, seconds, mouth [right, forward, up]].",
                "KJ_animGarRoarEndSecs = %s;" % arr(float(e["secs"])),
                "KJ_animGarRoarEnd = %s;" % arr([[x["name"], float(x["t"]), x["pos"]] for x in e["events"]])]
    h = by.get("GarEndHold")
    if h:
        out += ["// GarEndHold: the closing hold, a loop; queue one cycle (playMove) per KJ_animGarEndHoldSecs.",
                "KJ_animGarEndHoldSecs = %s;" % arr(float(h["secs"]))]
    out.append("KJ_animGarJawRest = %s;" % arr(float(prof["jaw_rest"])))
    return out
