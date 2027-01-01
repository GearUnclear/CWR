"""Makes every RTM clip CfgMovesHen names, from nothing (plain Python + numpy, no bpy).

  python gen_hen_anim.py --out <dir> [--fps 30]

Rig: anim/hen_skel.py (the joints the model is built on). The rest pose is the standing pose, so an identity
matrix is a correct standing bone; every clip is built from a few pose parameters per frame:
  body: root offset, pitch, roll, yaw (about the hip), spine flex;
  head: the head joint's position (carried with the body, or held fixed in the world for the walk's head bob)
        and its orientation in the world; the neck's two bones follow it (blend skinning stretches the neck);
  legs: two-bone IK from the knee (fixed in the body) through the hock to the foot joint target; the foot is
        flat while planted, toes curl in the swing;
  wings: flap (about the body's long axis), opening (twist flat and swing out), fan;
  tail, beak, wattles.
A planted foot moves backwards in the clip at exactly -step per cycle (the engine moves the unit forward by
+step per cycle, linearly in phase), so it stays put in the world. The report checks it, and that no planted
foot point leaves the ground plane.

Build space: x = her left, y = back, z = up. File space (RTM): (x, z, y). Forward is -y (build) = -Z (file).
Nothing here reads a stock file.
"""
import argparse
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ADDON_PKG = os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d"))
sys.path.insert(0, ADDON_PKG)
import hen_skel as S  # noqa: E402
import rtm_io  # noqa: E402

PIV = {k: np.array(v, float) for k, v in S.PIVOTS.items()}
FOOT_Y = PIV["lchodidlo"][1]       # rest foot joint y
FOOT_Z = PIV["lchodidlo"][2]


# ------------------------------------------------------------------------------------------------
# small math
# ------------------------------------------------------------------------------------------------
def T(v):
    m = np.eye(4)
    m[:3, 3] = v
    return m


def Rx(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4)
    m[1, 1], m[1, 2], m[2, 1], m[2, 2] = c, -s, s, c
    return m


def Ry(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4)
    m[0, 0], m[0, 2], m[2, 0], m[2, 2] = c, s, -s, c
    return m


def Rz(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4)
    m[0, 0], m[0, 1], m[1, 0], m[1, 1] = c, -s, s, c
    return m


def about(p, R):
    return T(p) @ R @ T(-np.asarray(p))


def app(M, p):
    return (M @ np.append(p, 1.0))[:3]


def rot3(M, v):
    return M[:3, :3] @ v


def norm(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-12 else v


def frame(axis, lateral):
    e1 = norm(axis)
    e2 = norm(lateral - (lateral @ e1) * e1)
    e3 = np.cross(e1, e2)
    return np.stack([e1, e2, e3], axis=1)


def aim(ra, rb, pa, pb, rlat, plat):
    """Rigid matrix that maps rest point ra to pa and the rest direction ra->rb onto pa->pb."""
    Fr = frame(rb - ra, rlat)
    Fp = frame(pb - pa, plat)
    R = Fp @ Fr.T
    m = np.eye(4)
    m[:3, :3] = R
    m[:3, 3] = pa - R @ ra
    return m


def ease(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * (3 - 2 * x)


def ease5(x):
    x = min(max(x, 0.0), 1.0)
    return x * x * x * (x * (x * 6 - 15) + 10)


def lerp(a, b, t):
    return a + (b - a) * t


def keys(t, ks, fn=ease):
    """Piecewise eased interpolation over [(time, value), ...] (values may be numbers or arrays)."""
    if t <= ks[0][0]:
        return np.array(ks[0][1], float) if not np.isscalar(ks[0][1]) else ks[0][1]
    for (t0, v0), (t1, v1) in zip(ks, ks[1:]):
        if t <= t1:
            u = fn((t - t0) / (t1 - t0)) if t1 > t0 else 1.0
            if np.isscalar(v0):
                return v0 + (v1 - v0) * u
            return np.array(v0, float) + (np.array(v1, float) - np.array(v0, float)) * u
    v = ks[-1][1]
    return np.array(v, float) if not np.isscalar(v) else v


D = math.radians


# ------------------------------------------------------------------------------------------------
# the pose -> matrices
# ------------------------------------------------------------------------------------------------
def default_pose():
    return {
        "root": np.zeros(3), "pitch": 0.0, "roll": 0.0, "yaw": 0.0, "pivot": None,
        "flex": 0.0, "chest": 0.0,
        "head": None, "head_off": np.zeros(3), "head_world": None, "hyaw": 0.0, "hpitch": 0.0, "hroll": 0.0,
        "beak": 0.0, "wattle": 0.0, "wattle_side": 0.0,
        "feet": {"l": None, "p": None}, "fpitch": {"l": 0.0, "p": 0.0}, "curl": {"l": 0.0, "p": 0.0},
        "leg_body": {"l": None, "p": None},
        "flap": {"l": 0.0, "p": 0.0}, "flap2": {"l": 0.0, "p": 0.0}, "open": {"l": 0.0, "p": 0.0},
        "fan": {"l": 0.0, "p": 0.0},
        "wtwitch": {"l": 0.0, "p": 0.0},
        "tail": 0.0, "tail_yaw": 0.0,
    }


NECK_K0, NECK_K1, NECK_K2 = PIV["krk"], PIV["hen_neck2"], PIV["hlava"]
_n02 = NECK_K2 - NECK_K0
NECK_LEN = np.linalg.norm(_n02)
NECK_T1 = float((NECK_K1 - NECK_K0) @ _n02 / (_n02 @ _n02))
NECK_O = NECK_K1 - (NECK_K0 + NECK_T1 * _n02)
LEG_A = np.linalg.norm(PIV["lholen"] - PIV["lstehno"])
LEG_B = np.linalg.norm(PIV["lchodidlo"] - PIV["lholen"])
WARN = []
CARRY_DROP = 0.016
HEAD_BASE = math.radians(11)
# standing feet: staggered a little (left ahead), so the legs never read as one leg side-on
STAND_Y = {"l": PIV["lchodidlo"][1] - 0.008, "p": PIV["lchodidlo"][1] + 0.005}


def _foot_pts(side):
    sx = 1.0 if side == "l" else -1.0
    toes = [np.array([v[0] * sx, v[1], v[2] - S.TOE_R1]) for k, v in S.TOES_L.items()]
    fj = PIV[side + "chodidlo"]
    pad = np.array([fj[0], fj[1] - 0.004, 0.0025])
    hind = toes[3]
    front = toes[:3]
    claws = []
    for t in front:
        dv = t[:2] - fj[:2]
        dv = dv / np.linalg.norm(dv)
        claws.append(np.array([t[0] + dv[0] * 0.0065, t[1] + dv[1] * 0.0065, 0.0012]))
    return [pad, hind], front + claws


FOOT_PTS = {}
TOE_PTS = {}
for _s in "lp":
    FOOT_PTS[_s], TOE_PTS[_s] = _foot_pts(_s)


def solve(pose):
    """Global 4x4 build-space matrix per bone."""
    G = {}
    piv = pose["pivot"] if pose["pivot"] is not None else PIV["bricho"]
    R = Rz(pose["yaw"]) @ Rx(pose["pitch"]) @ Ry(pose["roll"])
    # the hen's carriage (fresh-eyes panel 1): the body sits a little lower than the sculpt, so the hocks bend
    drop = 0.0 if pose["pivot"] is not None else CARRY_DROP
    Gb = T(np.asarray(pose["root"], float) + np.array([0.0, 0.0, -drop])) @ about(piv, R)
    G["bricho"] = Gb
    G["lzadek"] = G["pzadek"] = Gb
    G["zebra"] = Gb @ about(PIV["zebra"], Rx(pose["flex"]))
    G["hrudnik"] = G["zebra"] @ about(PIV["hrudnik"], Rx(pose["chest"]))
    Gc = G["hrudnik"]
    G["roura"] = Gc
    # head and neck
    k0 = app(Gc, NECK_K0)
    if pose["head_world"] is not None:
        k2 = np.asarray(pose["head_world"], float)
    else:
        k2 = app(Gc, NECK_K2) + np.asarray(pose["head_off"], float)
    span = k2 - k0
    ln = np.linalg.norm(span)
    bend = rot3(Gc, NECK_O) * (NECK_LEN / max(ln, 1e-6)) ** 1.5
    k1 = k0 + NECK_T1 * span + bend
    lat = rot3(Gc, np.array([1.0, 0, 0]))
    G["krk"] = aim(NECK_K0, NECK_K1, k0, k1, np.array([1.0, 0, 0]), lat)
    G["hen_neck2"] = aim(NECK_K1, NECK_K2, k1, k2, np.array([1.0, 0, 0]), lat)
    # head carried level with the beak a little down (panel 1: a beak pointing at the sky read as robotic)
    Rh = Rz(pose["yaw"] + pose["hyaw"]) @ Rx(pose["hpitch"] + pose.get("hbase", HEAD_BASE)) @ Ry(pose["hroll"])
    G["hlava"] = T(k2) @ Rh @ T(-NECK_K2)
    G["hen_beak"] = G["hlava"] @ about(PIV["hen_beak"], Rx(pose["beak"]))
    G["hen_wattle"] = G["hlava"] @ about(PIV["hen_wattle"], Rx(pose["wattle"]) @ Ry(pose["wattle_side"]))
    # tail
    G["hen_tail"] = Gb @ about(PIV["hen_tail"], Rx(pose["tail"]) @ Rz(pose["tail_yaw"]))
    # wings
    for s, sg in (("l", 1.0), ("p", -1.0)):
        o = pose["open"][s]
        root = about(PIV[s + "rameno"], Ry(-sg * pose["flap"][s]) @ Rz(-sg * D(6) * pose["wtwitch"][s]))
        G[s + "rameno"] = Gc @ root
        spread = Rz(-sg * D(78) * o) @ Ry(-sg * D(88) * o) @ Rx(D(-8) * o)
        G[s + "biceps"] = G[s + "rameno"] @ about(PIV[s + "biceps"], spread)
        f = pose["fan"][s]
        # an opening wing also grows longer: the feathers slide out of their folded stack (a stretch along the
        # folded wing's length, +y in the rest pose, which the spread turns outwards)
        G[s + "loket"] = G[s + "biceps"] @ about(PIV[s + "loket"], Rz(-sg * D(18) * f) @ Ry(-sg * pose["flap2"][s]))             @ T(np.array([0.0, 0.012 * f, 0.0]))
        G[s + "ruka"] = G[s + "loket"] @ about(PIV[s + "ruka"], Rz(-sg * D(22) * f) @ Ry(-sg * 0.8 * pose["flap2"][s]))             @ T(np.array([0.0, 0.022 * f, 0.0]))
    G["zbran"] = G["pruka"]
    # legs
    for s in ("l", "p"):
        kn_r = PIV[s + "stehno"]
        hk_r = PIV[s + "holen"]
        fj_r = PIV[s + "chodidlo"]
        kn = app(Gb, kn_r)
        if pose["leg_body"][s] is not None:
            fj = app(Gb, fj_r + np.asarray(pose["leg_body"][s], float))
        elif pose["feet"][s] is not None:
            fj = np.asarray(pose["feet"][s], float)
        else:
            fj = fj_r.copy()
        dv = fj - kn
        d = np.linalg.norm(dv)
        if d > (LEG_A + LEG_B) * 0.995:
            WARN.append("leg %s overreach %.4f > %.4f" % (s, d, (LEG_A + LEG_B) * 0.995))
            d = (LEG_A + LEG_B) * 0.995
            fj = kn + norm(dv) * d
        u = norm(fj - kn)
        pole = rot3(Gb, np.array([0.0, 1.0, 0.0]))
        v = norm(pole - (pole @ u) * u)
        ca = (LEG_A ** 2 + d ** 2 - LEG_B ** 2) / (2 * LEG_A * d)
        sa = math.sqrt(max(0.0, 1 - ca * ca))
        hk = kn + LEG_A * (ca * u + sa * v)
        blat = rot3(Gb, np.array([1.0, 0, 0]))
        G[s + "stehno"] = aim(kn_r, hk_r, kn, hk, np.array([1.0, 0, 0]), blat)
        G[s + "holen"] = aim(hk_r, fj_r, hk, fj, np.array([1.0, 0, 0]), blat)
        Rf = Rz(pose["yaw"]) @ Rx(pose["fpitch"][s])
        if pose["leg_body"][s] is not None:
            Rf = Gb.copy()
            Rf[:3, 3] = 0
            Rf = Rf @ Rx(pose["fpitch"][s])
        gf = T(fj) @ Rf @ T(-fj_r)
        gt = gf @ about(PIV[s + "prsty"], Rx(pose["curl"][s]))
        # never through the ground: lift a pitched or curled foot until its lowest point is on it
        low = min(min(app(gf, p)[2] for p in FOOT_PTS[s]), min(app(gt, p)[2] for p in TOE_PTS[s]))
        if low < -1e-5 and pose["leg_body"][s] is None and not pose.get("_lifted_" + s):
            q = dict(pose)
            q["feet"] = dict(pose["feet"])
            # a swinging foot (pitched or curled) keeps 4 mm of air under it
            q["feet"][s] = fj + np.array([0.0, 0.0, -low + (0.004 if (pose["fpitch"][s] or pose["curl"][s]) else 0.0)])
            q["_lifted_" + s] = True
            return solve(q)
        G[s + "chodidlo"] = gf
        G[s + "prsty"] = gt
    return G


SWAP = np.array([[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0], [0, 0, 0, 1]], float)


def to_rtm(M):
    F = SWAP @ M @ SWAP
    R = F[:3, :3]
    t = F[:3, 3]
    return (R[0, 0], R[1, 0], R[2, 0], R[0, 1], R[1, 1], R[2, 1], R[0, 2], R[1, 2], R[2, 2], t[0], t[1], t[2])


def matrices(pose):
    G = solve(pose)
    return [tuple(float(x) for x in to_rtm(G[b])) for b in S.BONES], G


# ------------------------------------------------------------------------------------------------
# gait helpers
# ------------------------------------------------------------------------------------------------
def foot_track(ph, duty, L, c, x, lift, ground=FOOT_Z, toe_down=D(35), curl=D(55), lift_bias=0.4):
    """A foot over one cycle (phase 0..1, stance first). Returns (pos, foot pitch, toe curl, planted)."""
    y_td = c - L * duty / 2.0
    y_lo = c + L * duty / 2.0
    if ph < duty:
        u = ph / duty
        return np.array([x, lerp(y_td, y_lo, u), ground]), 0.0, 0.0, True
    u = (ph - duty) / (1.0 - duty)
    y = lerp(y_lo, y_td, ease5(u))
    # the foot leaves and meets the ground quickly (sin^0.5), the toes tip down only once it is up (sin^1.5), so
    # nothing scrapes along the road in the swing
    z = ground + lift * math.sin(math.pi * u) ** 0.5
    fp = toe_down * math.sin(math.pi * u) ** 1.5
    cu = curl * math.sin(math.pi * min(1.0, u * 1.15)) ** 0.6
    return np.array([x, y, z]), fp, cu, False


# ------------------------------------------------------------------------------------------------
# clips: each returns (list of (time 0..1, pose), step in file space, looped, duration seconds)
# ------------------------------------------------------------------------------------------------
REST_HEAD = NECK_K2.copy()
FEET_X = {"l": PIV["lchodidlo"][0] - 0.004, "p": PIV["pchodidlo"][0] + 0.004}


def clip_idle(n=181, dur=6.0):
    # head saccades: (time, yaw, pitch, roll, head offset)
    sac = [(0.00, 0, 0, 0, (0, 0, 0)), (0.70, 0, 0, 0, (0, 0, 0)), (0.80, 32, -4, -10, (0, 0.002, 0.003)),
           (1.85, 32, -4, -10, (0, 0.002, 0.003)), (1.93, -8, 6, 2, (0, -0.004, -0.002)),
           (2.85, -8, 6, 2, (0, -0.004, -0.002)), (2.94, -38, -2, 12, (0.0, 0.001, 0.002)),
           (3.95, -38, -2, 12, (0.0, 0.001, 0.002)), (4.04, 4, -10, -4, (0, -0.002, 0.006)),
           (4.95, 4, -10, -4, (0, -0.002, 0.006)), (5.05, 14, 2, 0, (0, 0, 0)), (5.80, 14, 2, 0, (0, 0, 0)),
           (5.90, 0, 0, 0, (0, 0, 0)), (6.00, 0, 0, 0, (0, 0, 0))]
    frames = []
    prev = None
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        br = math.sin(2 * math.pi * 4 * t)
        p["root"] = np.array([0.0015 * math.sin(2 * math.pi * t), 0.0, 0.0012 * br])
        p["chest"] = D(0.9) * br
        p["roll"] = D(1.2) * math.sin(2 * math.pi * t)
        p["tail"] = D(4) * math.exp(-((ts - 3.45) / 0.08) ** 2) + D(0.6) * br
        p["tail_yaw"] = D(6) * math.exp(-((ts - 3.50) / 0.10) ** 2)
        hv = keys(ts, [(k[0], np.array([k[1], k[2], k[3]] + list(k[4]), float)) for k in sac])
        p["hyaw"], p["hpitch"], p["hroll"] = D(hv[0]), D(hv[1]), D(hv[2])
        p["head_off"] = hv[3:6] + np.array([0, 0, 0.0008 * br])
        p["wtwitch"] = {"l": math.exp(-((ts - 2.2) / 0.06) ** 2), "p": 0.0}
        # wattles swing a little after each head jerk
        if prev is not None:
            p["wattle_side"] = 0.6 * prev["wattle_side"] - 0.9 * (p["hyaw"] - prev["hyaw"])
            p["wattle"] = 0.6 * prev["wattle"] - 0.9 * (p["hpitch"] - prev["hpitch"])
        p["feet"] = {s: np.array([FEET_X[s], STAND_Y[s], FOOT_Z]) for s in "lp"}
        frames.append((t, p))
        prev = p
    return frames, (0.0, 0.0, 0.0), True, dur


def walk_like(n, dur, L, duty, lift, lower, head_hold, pitch, bob, roll_amp, head_fwd=0.0, head_down=0.0,
              tail=0.0, wings=None, flap=None):
    v = L / dur
    frames = []
    c = FOOT_Y - 0.004
    for i in range(n):
        t = i / (n - 1)
        p = default_pose()
        feet = {}
        planted = {}
        for s, off in (("l", 0.0), ("p", 0.5)):
            ph = (t + off) % 1.0
            pos, fp, cu, pl = foot_track(ph, duty, L, c, FEET_X[s], lift)
            feet[s] = pos
            p["fpitch"][s] = fp
            p["curl"][s] = cu
            planted[s] = pl
        p["feet"] = feet
        # body: lowered, a bob twice a cycle, rolled over the planted foot
        p["root"] = np.array([0.003 * math.sin(2 * math.pi * t) * (roll_amp > 0),
                              0.0, -lower + bob * math.cos(4 * math.pi * (t - 0.1))])
        p["pitch"] = pitch + D(1.2) * math.sin(4 * math.pi * t)
        p["roll"] = roll_amp * math.sin(2 * math.pi * t)
        p["tail"] = tail + D(3) * math.sin(4 * math.pi * t + 1.0)
        p["tail_yaw"] = D(4) * math.sin(2 * math.pi * t)
        # head bob: per step, held still in the world for head_hold of the step, then thrust forward
        if head_hold > 0:
            half = 0.5
            u = (t % half) / half
            k = t // half
            step = L * half
            # world y of the head joint (clip frame moves with the unit: the clip frame itself is the body,
            # so a world-still head goes backwards in the clip at speed v)
            y0 = REST_HEAD[1] - head_fwd - step * 0.5 * head_hold
            if u < head_hold:
                yy = y0 + v * dur * half * u   # drifts back in clip space as the body walks on
            else:
                w = ease5((u - head_hold) / (1 - head_hold))
                yy = (y0 + v * dur * half * head_hold) + (-(v * dur * half * head_hold)) * w
            p["head_world"] = np.array([0.0, yy, REST_HEAD[2] - lower - head_down + 0.003 * math.sin(4 * math.pi * t)])
            p["hpitch"] = D(-2)
        else:
            p["head_off"] = np.array([0.0, -head_fwd, -head_down])
            p["hpitch"] = -pitch * 0.9
        if wings is not None:
            for s in "lp":
                p["open"][s] = wings
                p["fan"][s] = wings
                p["flap"][s] = flap(t) if flap else 0.0
                # the outer wing trails the stroke (a lag of 0.12 cycle), so the wing bends like feathers
                p["flap2"][s] = 0.45 * ((flap((t - 0.12) % 1.0) - flap(t)) if flap else 0.0)
        p["wattle"] = D(10) * math.sin(4 * math.pi * t - 1.2)
        frames.append((t, p))
    return frames, (0.0, 0.0, -L), True, dur


def clip_walk():
    return walk_like(n=33, dur=0.56, L=0.16, duty=0.60, lift=0.036, lower=0.006, head_hold=0.55, pitch=D(2),
                     bob=0.0025, roll_amp=D(2.5))


def clip_run():
    def flap(t):
        # one beat per cycle: fast downstroke, slower upstroke; up 70, down -12 degrees
        a = (t + 0.15) % 1.0
        return D(-8) + D(78) * (0.5 + 0.5 * math.cos(2 * math.pi * a))
    fr, step, looped, dur = walk_like(n=17, dur=0.176, L=0.67, duty=0.30, lift=0.050, lower=0.026,
                                      head_hold=0.0, pitch=D(14), bob=0.008, roll_amp=0.0, head_fwd=0.028,
                                      head_down=0.022, tail=D(-10), wings=0.58, flap=flap)
    # (lower 0.036: the run keeps 1 percent of leg reach in hand)
    return fr, step, looped, dur


def clip_turn(side):
    n, dur = 25, 0.60
    frames = []
    for i in range(n):
        t = i / (n - 1)
        p = default_pose()
        for s, off in (("l", 0.0), ("p", 0.5)):
            ph = (t + off) % 1.0
            u = min(1.0, max(0.0, (ph - 0.5) / 0.4))
            lift = 0.026 * math.sin(math.pi * u) if 0 < u < 1 else 0.0
            p["feet"][s] = np.array([FEET_X[s], FOOT_Y, FOOT_Z + lift])
            p["fpitch"][s] = D(20) * math.sin(math.pi * u) if 0 < u < 1 else 0.0
            p["curl"][s] = D(35) * math.sin(math.pi * u) if 0 < u < 1 else 0.0
        p["root"] = np.array([0.0, 0.0, -0.004 + 0.002 * math.cos(4 * math.pi * t)])
        p["roll"] = D(2) * math.sin(2 * math.pi * t)
        sg = 1.0 if side == "l" else -1.0
        p["hyaw"] = sg * D(12)
        frames.append((t, p))
    return frames, (0.0, 0.0, 0.0), True, dur


def walk_phase0_pose():
    fr, _, _, _ = clip_walk()
    return fr[0][1]


def clip_stop(n=19, dur=0.45):
    """From walk phase 0 (left foot just down in front, right foot planted behind): the right foot steps up
    beside the left, the body runs on a little and settles. The unit advances by the step over the clip."""
    w0 = walk_phase0_pose()
    yl0 = float(w0["feet"]["l"][1])
    yr0 = float(w0["feet"]["p"][1])
    step = STAND_Y["l"] - yl0
    t_lift, t_land = 0.05, 0.32
    frames = []
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        yl = yl0 + step * t
        fp = cu = 0.0
        zr = FOOT_Z
        if ts < t_lift:
            yr = yr0 + step * t
        elif ts < t_land:
            u = (ts - t_lift) / (t_land - t_lift)
            ya = yr0 + step * (t_lift / dur)
            yb = STAND_Y["p"] - step * (1 - t_land / dur)
            yr = lerp(ya, yb, ease5(u))
            zr = FOOT_Z + 0.030 * math.sin(math.pi * u) ** 0.8
            fp, cu = D(30) * math.sin(math.pi * u), D(45) * math.sin(math.pi * u)
        else:
            yr = STAND_Y["p"] - step * (1 - t)
        p["feet"] = {"l": np.array([FEET_X["l"], yl, FOOT_Z]), "p": np.array([FEET_X["p"], yr, zr])}
        p["fpitch"]["p"], p["curl"]["p"] = fp, cu
        lowr = keys(ts, [(0.0, 0.006), (0.30, 0.008), (0.45, 0.0)])
        p["root"] = np.array([0.0, 0.0, -lowr])
        p["pitch"] = keys(ts, [(0.0, D(2)), (0.18, D(6)), (0.36, D(-1.5)), (0.45, 0.0)])
        h_rel = keys(ts, [(0.0, -0.010), (0.14, 0.008), (0.30, -0.004), (0.45, 0.0)])
        p["head_off"] = np.array([0.0, h_rel, keys(ts, [(0.0, -0.006), (0.25, 0.003), (0.45, 0.0)])])
        p["hpitch"] = keys(ts, [(0.0, D(-2)), (0.2, D(3)), (0.45, 0.0)])
        p["wattle"] = D(14) * math.sin(math.pi * min(1, ts / 0.3)) * math.exp(-ts * 3)
        p["tail"] = keys(ts, [(0.0, 0.0), (0.2, D(6)), (0.45, 0.0)])
        frames.append((t, p))
    return frames, (0.0, 0.0, -step), False, dur


def peck_pose(p, depth, ts_side=0.0, beak_open=0.0):
    """Blend a pose towards the peck: depth 0 = upright, 1 = beak on the ground."""
    p["pitch"] = D(27) * depth
    p["root"] = np.array([0.0, 0.0, -0.038 * depth])
    p["chest"] = D(8) * depth
    p["tail"] = D(7) * depth
    # head joint target: carried rest position, blended to the ground point in the clip frame
    G = solve(dict(p, head_world=None, head_off=np.zeros(3)))
    carried = app(G["hrudnik"], NECK_K2)
    hp = D(78) * depth
    beak_tip = np.array([0.0, -0.166, 0.347])
    rel = beak_tip - NECK_K2
    rel_r = (Rx(hp)[:3, :3] @ rel)
    ground_tip = np.array([ts_side, -0.135, 0.004])
    target = ground_tip - rel_r
    # the neck reaches forward and down in an arc, not back into the chest
    p["head_world"] = lerp(carried, target, ease(depth)) + np.array([0.0, -0.032, 0.012]) * math.sin(math.pi * min(1.0, depth))
    p["hpitch"] = hp
    p["hbase"] = HEAD_BASE * (1.0 - depth)
    p["beak"] = beak_open
    p["wattle"] = -hp * 0.55
    return p


def clip_peck(npecks=1):
    dur = 0.85 if npecks == 1 else 1.40
    n = int(round(dur * 30)) + 1
    frames = []
    if npecks == 1:
        dk = [(0.0, 0.0), (0.16, 0.85), (0.21, 1.0), (0.30, 1.0), (0.42, 0.55), (0.60, 0.35), (0.85, 0.0)]
        sk = [(0.0, 0.0), (0.85, 0.0)]
    else:
        dk = [(0.0, 0.0), (0.16, 0.85), (0.21, 1.0), (0.29, 1.0), (0.42, 0.62), (0.54, 0.86), (0.59, 1.0),
              (0.68, 1.0), (0.84, 0.5), (1.05, 0.30), (1.40, 0.0)]
        sk = [(0.0, 0.0), (0.42, 0.0), (0.54, 0.012), (1.0, 0.012), (1.40, 0.0)]
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        p["feet"] = {s: np.array([FEET_X[s], STAND_Y[s], FOOT_Z]) for s in "lp"}
        depth = keys(ts, dk)
        side = keys(ts, sk)
        bo = D(14) * max(0.0, depth - 0.9) / 0.1
        peck_pose(p, depth, side, bo)
        # a head shake as it comes up
        shake_t = 0.36 if npecks == 1 else 0.74
        p["hyaw"] = D(9) * math.sin(2 * math.pi * (ts - shake_t) / 0.11) * math.exp(-((ts - shake_t - 0.08) / 0.09) ** 2) \
            if ts > shake_t else 0.0
        frames.append((t, p))
    return frames, (0.0, 0.0, 0.0), False, dur


def clip_look(side):
    sg = 1.0 if side == "l" else -1.0
    dur = 2.0
    n = 61
    ks = [(0.00, (0, 0, 0, 0, 0, 0)), (0.07, (0, 4, 0, 0, -0.006, -0.004)), (0.15, (0, -2, 0, 0, 0.004, 0.006)),
          (0.22, (0, 0, 0, 0, 0, 0.003)), (0.29, (42, -8, -32, 0, 0.002, 0.009)), (0.95, (42, -8, -32, 0, 0.002, 0.009)),
          (1.02, (58, -3, -20, 0, 0.000, 0.010)), (1.55, (58, -3, -20, 0, 0.000, 0.010)),
          (1.65, (6, 2, -4, 0, -0.002, 0.003)), (2.00, (0, 0, 0, 0, 0, 0))]
    frames = []
    prev = None
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        p["feet"] = {s: np.array([FEET_X[s], STAND_Y[s], FOOT_Z]) for s in "lp"}
        v = keys(ts, [(k, np.array(val, float)) for k, val in ks], fn=ease5)
        p["hyaw"], p["hpitch"], p["hroll"] = sg * D(v[0]), D(v[1]), sg * D(v[2])
        p["head_off"] = np.array([sg * v[3], v[4], v[5]])
        p["beak"] = D(10) * math.exp(-((ts - 0.42) / 0.05) ** 2)   # a cluck as it looks
        p["root"] = np.array([0.0, 0.0, 0.003 * math.exp(-((ts - 0.35) / 0.3) ** 2)])
        p["tail"] = D(5) * math.exp(-((ts - 0.35) / 0.2) ** 2)
        if prev is not None:
            p["wattle_side"] = 0.65 * prev["wattle_side"] - 1.0 * (p["hyaw"] - prev["hyaw"])
            p["wattle"] = 0.65 * prev["wattle"] - 1.0 * (p["hpitch"] - prev["hpitch"])
        frames.append((t, p))
        prev = p
    return frames, (0.0, 0.0, 0.0), False, dur


def run_first_pose():
    fr, _, _, _ = clip_run()
    return fr[0][1]


def clip_startle():
    dur = 0.30
    n = 10
    r0 = run_first_pose()
    frames = []
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        p["feet"] = {s: np.array([FEET_X[s], STAND_Y[s], FOOT_Z]) for s in "lp"}
        jolt = math.exp(-((ts - 0.07) / 0.05) ** 2)
        go = ease((ts - 0.10) / 0.20)
        p["root"] = np.array([0.0, 0.0, 0.006 * jolt - 0.030 * go])
        p["pitch"] = D(-6) * jolt + D(12) * go
        p["head_off"] = np.array([0.0, 0.010 * jolt - 0.024 * go, 0.012 * jolt - 0.020 * go])
        p["hpitch"] = D(-10) * jolt - D(12) * go
        for s in "lp":
            p["open"][s] = 0.25 * jolt + 0.80 * go
            p["fan"][s] = p["open"][s]
            p["flap"][s] = D(25) * jolt + r0["flap"][s] * go
        p["tail"] = D(12) * jolt - D(8) * go
        p["wattle"] = D(15) * jolt
        frames.append((t, p))
    return frames, (0.0, 0.0, 0.0), False, dur


def clip_hop():
    dur = 0.75
    n = 23
    fwd = 0.25
    v = fwd / dur
    frames = []
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        # crouch 0..0.15, air 0.15..0.55, land 0.55..0.75
        if ts < 0.15:
            ground = True
            z = -0.025 * ease(ts / 0.15)
        elif ts < 0.55:
            ground = False
            u = (ts - 0.15) / 0.40
            z = -0.025 + 0.085 * (4 * u * (1 - u)) + 0.025 * u
        else:
            ground = True
            u = (ts - 0.55) / 0.20
            z = -0.022 * math.sin(math.pi * u)
        p["root"] = np.array([0.0, 0.0, z])
        p["pitch"] = keys(ts, [(0.0, 0.0), (0.12, D(12)), (0.25, D(-6)), (0.5, D(4)), (0.62, D(8)), (0.75, 0.0)])
        for s, sx in (("l", FEET_X["l"]), ("p", FEET_X["p"])):
            if ts < 0.15:
                p["feet"][s] = np.array([sx, FOOT_Y + v * ts, FOOT_Z])
            elif ts >= 0.55:
                p["feet"][s] = np.array([sx, FOOT_Y - v * (dur - ts), FOOT_Z])
            else:
                u = (ts - 0.15) / 0.40
                tuck = math.sin(math.pi * u)
                # the body is still low at take-off and landing: keep the feet up by that much (no sinking)
                p["leg_body"][s] = np.array([0.0, 0.034 * tuck - 0.03 * u, 0.085 * tuck + max(0.0, -z) + CARRY_DROP + 0.003])
                p["curl"][s] = D(50) * tuck
                p["fpitch"][s] = D(30) * tuck
        op = keys(ts, [(0.0, 0.0), (0.12, 0.9), (0.60, 0.9), (0.75, 0.0)])
        for s in "lp":
            p["open"][s] = op
            p["fan"][s] = op
            beat = (ts - 0.10) / 0.16
            p["flap"][s] = op * (D(-12) + D(72) * (0.5 + 0.5 * math.cos(2 * math.pi * beat))) if 0.08 < ts < 0.64 else D(10) * op
        p["head_off"] = np.array([0.0, -0.01 * op, 0.008 * op])
        p["hpitch"] = -p["pitch"] * 0.8
        p["tail"] = keys(ts, [(0.0, 0.0), (0.2, D(15)), (0.5, D(-5)), (0.75, 0.0)])
        frames.append((t, p))
    return frames, (0.0, 0.0, -fwd), False, dur


DIE_LIFT = 0.050


def clip_die():
    dur = 1.1
    n = 34
    frames = []
    pivot = np.array([FEET_X["l"] + 0.03, FOOT_Y, 0.0])
    for i in range(n):
        t = i / (n - 1)
        ts = t * dur
        p = default_pose()
        f = ease(min(1.0, ts / 0.65))
        p["pivot"] = pivot
        p["roll"] = D(84) * f * f
        p["root"] = np.array([0.0, 0.0, DIE_LIFT * f])
        kick = math.sin(2 * math.pi * ts / 0.22) * math.exp(-((ts - 0.8) / 0.25) ** 2)
        for s in "lp":
            p["leg_body"][s] = np.array([0.0, -0.02 * f + 0.02 * kick * (1 if s == "l" else -1), 0.03 * f])
            p["curl"][s] = D(60) * f
            p["open"][s] = 0.10 * f
            p["flap"][s] = D(10) * f * (1 if s == "p" else -1)
        p["head_off"] = np.array([0.0, -0.02 * f, -0.05 * f])
        p["hpitch"] = D(30) * f
        p["hroll"] = D(-60) * f
        p["tail"] = D(-10) * f
        frames.append((t, p))
    return frames, (0.0, 0.0, 0.0), False, dur


CLIPS = {
    "hen_idle": clip_idle,
    "hen_walk": clip_walk,
    "hen_run": clip_run,
    "hen_turnl": lambda: clip_turn("l"),
    "hen_turnr": lambda: clip_turn("r"),
    "hen_stop": clip_stop,
    "hen_lookl": lambda: clip_look("l"),
    "hen_lookr": lambda: clip_look("r"),
    "hen_peck": lambda: clip_peck(1),
    "hen_peck2": lambda: clip_peck(2),
    "hen_startle": clip_startle,
    "hen_hop": clip_hop,
    "hen_die": clip_die,
}


# ------------------------------------------------------------------------------------------------
# checks
# ------------------------------------------------------------------------------------------------
CONTACTS = {"l": ["hen_foot_l", "hen_toe_l", "hen_heel_l"], "p": ["hen_foot_r", "hen_toe_r", "hen_heel_r"]}


def check(name, frames, step, dur):
    """Planted feet: world slide over each stance run and height over the ground plane."""
    out = {"clip": name, "seconds": dur, "speed_ms": round(-step[2] / dur, 3)}
    worst_slide = 0.0
    worst_h = 0.0
    low_any = 0.0
    for s in "lp":
        runs = []
        cur = []
        for t, p in frames:
            G = solve(p)
            world_y = -step[2] * t        # the unit's own advance in build space is -y per +L ... see below
            pts = []
            for mp in CONTACTS[s]:
                co, groups = S.MEM[mp]
                q = app(G[groups[0]], np.array(co))
                # the engine moves the unit forward (build -y) by L*t
                q = q + np.array([0.0, -world_y, 0.0])
                pts.append(q)
                low_any = min(low_any, q[2])
            planted = p["feet"][s] is not None and p["leg_body"][s] is None and abs(p["feet"][s][2] - FOOT_Z) < 1e-6 \
                and p["fpitch"][s] == 0.0
            if planted:
                cur.append(pts)
            elif cur:
                runs.append(cur)
                cur = []
        if cur:
            runs.append(cur)
        for r in runs:
            a = np.array(r)               # (frames, points, 3)
            sl = np.max(np.linalg.norm(a[:, :, :2] - a[0:1, :, :2], axis=2))
            worst_slide = max(worst_slide, sl)
            worst_h = max(worst_h, float(np.max(np.abs(a[:, :, 2]))))
    out["planted_slide_m"] = round(worst_slide, 5)
    out["planted_height_m"] = round(worst_h, 5)
    out["lowest_contact_m"] = round(low_any, 5)
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    report = []
    timing = {}
    poses = {}
    for name, fn in CLIPS.items():
        if a.only and name not in a.only.split(","):
            continue
        WARN.clear()
        frames, step, looped, dur = fn()
        mats = [(t, matrices(p)[0]) for t, p in frames]
        anim = rtm_io.new_animation(list(S.BONES), mats, step)
        path = os.path.join(a.out, name + ".rtm")
        rtm_io.write_rtm(anim, path, verify=True, looped=looped)
        chk = check(name, frames, step, dur)
        chk["warnings"] = sorted(set(WARN))
        chk["frames"] = len(frames)
        chk["looped"] = looped
        report.append(chk)
        timing[name] = {"seconds": dur, "step_file": step, "looped": looped}
        print("[anim] %-12s %3d frames %.3f s step %.3f m speed %.2f m/s slide %.4f h %.4f low %.4f %s" % (
            name, len(frames), dur, -step[2], chk["speed_ms"], chk["planted_slide_m"], chk["planted_height_m"],
            chk["lowest_contact_m"], ("WARN " + "; ".join(chk["warnings"])) if chk["warnings"] else ""), flush=True)
    # the dead pose: one key, the last frame of the die clip
    if not a.only or "hen_die" in a.only:
        frames, step, looped, dur = clip_die()
        last = matrices(frames[-1][1])[0]
        anim = rtm_io.new_animation(list(S.BONES), [(0.0, last), (1.0, last)], (0.0, 0.0, 0.0))
        rtm_io.write_rtm(anim, os.path.join(a.out, "hen_dead.rtm"), verify=True, looped=False)
        timing["hen_dead"] = {"seconds": 1e10, "step_file": [0, 0, 0], "looped": False}
    with open(os.path.join(a.out, "hen_anim_report.json"), "w") as fh:
        json.dump({"clips": report, "timing": timing}, fh, indent=1)
    bad = [r for r in report if r["planted_slide_m"] > 0.004 or r["planted_height_m"] > 0.003]
    if bad:
        print("[anim] CHECK FAILED:", [(r["clip"], r["planted_slide_m"], r["planted_height_m"]) for r in bad])
        return 1
    print("[anim] all planted-foot checks pass")
    return 0


if __name__ == "__main__":
    sys.exit(main())
