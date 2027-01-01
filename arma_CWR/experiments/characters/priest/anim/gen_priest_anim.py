"""Generate the seven UDPriest RTM clips (plain Python 3 with numpy).

    python gen_priest_anim.py [--stand <civilstat.rtm>] [--rest <stock_rest.json>] [--out <dir>]

Every clip is keyed as joint rotations ON TOP OF the stock unarmed stand
(``civilstat.rtm``), so ``PriestStand`` frame 0 is that stand to the float.
The stand and the rest joints are Bohemia data: they are read from the local
extracts and every RTM written here is Bohemia-derived, so the output goes to
the notes folder, never into the repo. This file holds only the motion.

Space: RTM file space as the stand poses it. The man faces -Z, his left is +X,
up is +Y (see rtm_io.py). A bone's new absolute matrix is ``D_b @ S_b``
(``S_b`` the stand matrix, ``D_b`` a rigid world transform built parent first:
rotate about the bone's posed joint, carried by the parent's transform).

Rules the contract sets (CONTRACT.md, "Legs and cassock"): the lower body
(pelvis halves, thighs, shins, feet, toes) keeps the stand matrices in every
frame, and ``bricho`` turns at most 4 degrees. Loops close (last phase = first
phase); one-shots start and end exactly on the poses of the states they join.

Channels (degrees). Spine and head: ``<bone>_p`` pitch (+ bends forward, so a
negative head pitch looks up), ``_r`` roll (+ leans to his left), ``_y`` yaw
(+ turns right). Shoulders: ``<s>sh_up`` (shrug), ``<s>sh_fw`` (forward). Arms
per side s (l, p), directions in the chest frame: upper arm ``<s>ua_e`` (0 =
hanging, 90 = horizontal, 180 = straight up) and ``<s>ua_z`` (0 = out to the
side, 90 = forward); forearm ``<s>fa_e``, ``<s>fa_z`` the same way; ``<s>pron``
forearm twist about its own axis (+ turns the palm up when the forearm points forward;
mirrored for the right arm); ``<s>wext`` wrist bend about the elbow hinge axis (negative
straightens the hand up out of the stock fist curl in the orans); ``<s>wdev`` wrist deviation. The elbow hinge follows from the two directions, so the elbow
always bends like an elbow.
"""
import argparse
import json
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ADDON = os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d"))
sys.path.insert(0, ADDON)
import rtm_io  # noqa: E402
import rtm_rig  # noqa: E402

NOTES = r"D:\Arma_CWA_worktrees\kaiju-notes\priest"
DEF_STAND = os.path.join(NOTES, "ref", "Anim", "civilstat.rtm")
DEF_REST = os.path.join(NOTES, "anim", "stock_rest.json")
DEF_OUT = os.path.join(NOTES, "anim", "rtm")
FPS = 30

LOWER = ("pzadek", "lzadek", "pstehno", "lstehno", "pholen", "lholen", "pchodidlo", "lchodidlo", "pprsty", "lprsty")
SPINE = ("bricho", "zebra", "hrudnik", "krk", "hlava")
SIDES = ("l", "p")
UP = np.array([0.0, 1.0, 0.0])
FWD = np.array([0.0, 0.0, -1.0])
RIGHT = np.array([-1.0, 0.0, 0.0])
OUT = {"l": np.array([1.0, 0.0, 0.0]), "p": np.array([-1.0, 0.0, 0.0])}
BRICHO_MAX_DEG = 4.0


# ---------------------------------------------------------------------------
# math


def rot(axis, deg):
    a = np.asarray(axis, float)
    a = a / np.linalg.norm(a)
    t = math.radians(deg)
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(t) * k + (1 - math.cos(t)) * (k @ k)


def unit(v):
    return v / np.linalg.norm(v)


def to4(m12):
    a = np.eye(4)
    a[:3, 0], a[:3, 1], a[:3, 2], a[:3, 3] = m12[0:3], m12[3:6], m12[6:9], m12[9:12]
    return a


def to12(a):
    return tuple(float(v) for v in np.concatenate([a[:3, 0], a[:3, 1], a[:3, 2], a[:3, 3]]))


def rigid(r, pivot_from, pivot_to):
    """4x4: rotate by r about pivot_from, then move that pivot to pivot_to."""
    d = np.eye(4)
    d[:3, :3] = r
    d[:3, 3] = pivot_to - r @ pivot_from
    return d


def arm_dir(e, z, side):
    e, z = math.radians(e), math.radians(z)
    return -math.cos(e) * UP + math.sin(e) * (math.cos(z) * OUT[side] + math.sin(z) * FWD)


def dir_angles(d, side):
    d = unit(d)
    e = math.degrees(math.acos(max(-1.0, min(1.0, -float(d @ UP)))))
    z = math.degrees(math.atan2(float(d @ FWD), float(d @ OUT[side])))
    return e, z


def frame(a, h):
    return np.column_stack([a, h, np.cross(a, h)])


# ---------------------------------------------------------------------------
# skeleton


class Skeleton:
    def __init__(self, stand_path, rest_path):
        self.anim = rtm_io.read_rtm(stand_path)
        if len(self.anim.frames) < 1:
            raise SystemExit(f"{stand_path}: no phases")
        self.names = list(self.anim.bone_names)
        self.S = {n.lower(): to4(m) for n, m in zip(self.names, self.anim.frames[0].matrices)}
        rest = rtm_rig.load_rest_json(rest_path)
        pv = {k: np.array(v + [1.0]) for k, v in rest["pivots"].items()}
        self.parents = rest["parents"]
        hip = (pv["lzadek"] + pv["pzadek"]) / 2
        j = dict(pv)
        j["bricho"] = hip
        j["lrameno"] = pv["krk"]
        j["prameno"] = pv["krk"]
        # posed stand joints: the parent's matrix carries the child's rest pivot
        self.J = {}
        for b in rtm_rig.bones_parent_first():
            src = self.parents[b] or b
            self.J[b] = (self.S[src] @ j[b])[:3] if b in j else None
        self.order = [b for b in rtm_rig.bones_parent_first()]
        # stand arm directions and the elbow hinge
        self.arm0 = {}
        for s in SIDES:
            sh, el, wr = self.J[s + "biceps"], self.J[s + "loket"], self.J[s + "ruka"]
            u0, f0 = unit(el - sh), unit(wr - el)
            h0 = unit(np.cross(u0, f0))
            self.arm0[s] = {"u0": u0, "f0": f0, "h0": h0,
                            "ua": dir_angles(u0, s), "fa": dir_angles(f0, s),
                            "len_u": float(np.linalg.norm(el - sh)), "len_f": float(np.linalg.norm(wr - el))}

    def stand_pose(self):
        p = {}
        for b in SPINE:
            for c in "pry":
                p[f"{b}_{c}"] = 0.0
        for s in SIDES:
            a = self.arm0[s]
            p[s + "sh_up"] = p[s + "sh_fw"] = 0.0
            p[s + "ua_e"], p[s + "ua_z"] = a["ua"]
            p[s + "fa_e"], p[s + "fa_z"] = a["fa"]
            p[s + "pron"] = p[s + "wext"] = p[s + "wdev"] = 0.0
        return p

    def spine_rot(self, p, b):
        return rot(UP, p[b + "_y"]) @ rot(RIGHT, p[b + "_p"]) @ rot(FWD, p[b + "_r"])

    def arm_rots(self, p, s):
        a = self.arm0[s]
        du = arm_dir(p[s + "ua_e"], p[s + "ua_z"], s)
        df = arm_dir(p[s + "fa_e"], p[s + "fa_z"], s)
        hb = np.cross(du, df)
        bend = math.degrees(math.asin(min(1.0, float(np.linalg.norm(hb)))))
        if float(du @ df) < 0:
            bend = 180 - bend
        if not 12.0 <= bend <= 172.0:
            raise ValueError(f"{s} elbow bend {bend:.1f} deg is outside 12..172 (hinge undefined)")
        h1 = unit(hb)
        ru = frame(du, h1) @ frame(a["u0"], a["h0"]).T
        # twist and deviation are mirrored for the right arm so equal values give a symmetric pose
        sign = 1.0 if s == "l" else -1.0
        rf = rot(df, sign * p[s + "pron"]) @ frame(df, h1) @ frame(a["f0"], a["h0"]).T
        w1 = a["h0"]
        w2 = np.cross(a["f0"], a["h0"])
        rh = rf @ rot(w1, p[s + "wext"]) @ rot(w2, sign * p[s + "wdev"])
        return ru, rf, rh

    def matrices(self, p):
        if abs(p["bricho_p"]) + abs(p["bricho_r"]) + abs(p["bricho_y"]) > BRICHO_MAX_DEG + 1e-6:
            # sum of |angles| bounds the total turn
            raise ValueError(f"bricho turns more than {BRICHO_MAX_DEG} deg: {p['bricho_p']}, {p['bricho_r']}, {p['bricho_y']}")
        rw, d = {}, {}
        arms = {s: self.arm_rots(p, s) for s in SIDES}
        for b in self.order:
            par = self.parents[b]
            if b in LOWER:
                rw[b], d[b] = np.eye(3), np.eye(4)
                continue
            if b == "zbran":
                rw[b], d[b] = rw["pruka"], d["pruka"]
                continue
            if b == "roura":
                rw[b], d[b] = rw["hrudnik"], d["hrudnik"]
                continue
            if b in SPINE:
                r = self.spine_rot(p, b) if par is None else rw[par] @ self.spine_rot(p, b)
            elif b.endswith("rameno"):
                s = b[0]
                r = rw["hrudnik"] @ rot(np.cross(OUT[s], FWD), p[s + "sh_fw"]) @ rot(np.cross(OUT[s], UP), p[s + "sh_up"])
            elif b.endswith("biceps"):
                r = rw[b[0] + "rameno"] @ arms[b[0]][0]
            elif b.endswith("loket"):
                r = rw[b[0] + "rameno"] @ arms[b[0]][1]
            elif b.endswith("ruka"):
                r = rw[b[0] + "rameno"] @ arms[b[0]][2]
            else:
                raise KeyError(b)
            jb = self.J[b]
            to = jb if par is None else (d[par] @ np.append(jb, 1.0))[:3]
            rw[b] = r
            d[b] = rigid(r, jb, to)
        return {b: d[b] @ self.S[b] for b in self.order}

    def write(self, path, poses, looped):
        n = len(poses)
        frames = []
        for i, p in enumerate(poses):
            m = self.matrices(p)
            frames.append((i / (n - 1), [to12(m[nm.lower()]) for nm in self.names]))
        anim = rtm_io.new_animation(self.names, frames, (0.0, 0.0, 0.0))
        rtm_io.write_rtm(anim, path, require_bones=rtm_io.ENGINE_REQUIRED_MAN_BONES, looped=looped)
        return anim


# ---------------------------------------------------------------------------
# keys and curves


def merge(base, **over):
    p = dict(base)
    for k, v in over.items():
        if k not in p:
            raise KeyError(k)
        p[k] = v
    return p


def add(base, **delta):
    p = dict(base)
    for k, v in delta.items():
        if k not in p:
            raise KeyError(k)
        p[k] = p[k] + v
    return p


def both(**kw):
    """{'ua_e': 3} -> {'lua_e': 3, 'pua_e': 3}."""
    out = {}
    for k, v in kw.items():
        for s in SIDES:
            out[s + k] = v
    return out


def hermite(ts, vs, t):
    """Monotone cubic through (ts, vs): flat at the ends and at every local extremum."""
    n = len(ts)
    if t <= ts[0]:
        return vs[0]
    if t >= ts[-1]:
        return vs[-1]
    m = [0.0] * n
    for i in range(1, n - 1):
        d0 = (vs[i] - vs[i - 1]) / (ts[i] - ts[i - 1])
        d1 = (vs[i + 1] - vs[i]) / (ts[i + 1] - ts[i])
        if d0 * d1 <= 0:
            m[i] = 0.0
        else:
            # Fritsch-Carlson harmonic mean keeps it monotone between keys
            w1 = 2 * (ts[i + 1] - ts[i]) + (ts[i] - ts[i - 1])
            w2 = (ts[i + 1] - ts[i]) + 2 * (ts[i] - ts[i - 1])
            m[i] = (w1 + w2) / (w1 / d0 + w2 / d1)
    i = max(k for k in range(n - 1) if ts[k] <= t)
    h = ts[i + 1] - ts[i]
    s = (t - ts[i]) / h
    h00 = 2 * s ** 3 - 3 * s ** 2 + 1
    h10 = s ** 3 - 2 * s ** 2 + s
    h01 = -2 * s ** 3 + 3 * s ** 2
    h11 = s ** 3 - s ** 2
    return h00 * vs[i] + h10 * h * m[i] + h01 * vs[i + 1] + h11 * h * m[i + 1]


def lag_of(ch, lags):
    for prefix, lag in lags:
        if ch.endswith(prefix) or ch.startswith(prefix):
            return lag
    return 0.0


def keyed(keys, duration, lags):
    """keys: [(seconds, full pose)], first at 0 and last at duration. Interior keys of
    a channel are delayed by its lag (overlapping action), ends stay put."""
    chans = keys[0][1].keys()
    tracks = {}
    for ch in chans:
        lag = lag_of(ch, lags)
        ts, vs = [], []
        for i, (t, pose) in enumerate(keys):
            if 0 < i < len(keys) - 1:
                t = min(t + lag, duration - 0.05 * (len(keys) - 1 - i))
            if ts and t <= ts[-1]:
                t = ts[-1] + 1e-3
            ts.append(t)
            vs.append(pose[ch])
        tracks[ch] = (ts, vs)

    def at(t):
        return {ch: hermite(ts, vs, t) for ch, (ts, vs) in tracks.items()}

    return at


def wave(t, period, cycles=1, phase=0.0):
    """sin with a whole number of cycles per period: 0 at t = 0 and t = period when phase is 0."""
    return math.sin(2 * math.pi * (cycles * t / period) + phase)


def breath(t, period, cycles=1):
    """0 at the loop ends, 1 at full inhale; smooth, periodic (inhale a bit shorter than exhale)."""
    x = (cycles * t / period) % 1.0
    # skewed raised cosine: inhale over 42 % of the cycle, exhale over the rest
    k = 0.42
    if x < k:
        return 0.5 - 0.5 * math.cos(math.pi * x / k)
    return 0.5 + 0.5 * math.cos(math.pi * (x - k) / (1 - k))


def env(t, duration, edge=0.35):
    """0 at both ends of a one-shot, 1 inside, smooth."""
    a = min(1.0, t / edge, (duration - t) / edge)
    a = max(0.0, a)
    return a * a * (3 - 2 * a)


def tremor(t, period, seed, amp):
    """Small periodic shake (about 4 to 7 Hz) that swells and fades once per period. The swell
    (a raised cosine) makes it exactly 0, with zero speed, at t = 0 and t = period, so a loop
    start or a join never kicks (in game the bare sines gave a 5 mm one-frame hand step there)."""
    rng = np.random.default_rng(seed)
    out = 0.0
    for _ in range(3):
        hz = rng.uniform(4.0, 7.0)
        cycles = max(1, round(hz * period))
        out += wave(t, period, cycles) * rng.uniform(0.5, 1.0)
    swell = 0.5 - 0.5 * math.cos(2 * math.pi * t / period)
    return 1.4 * amp * swell * out / 2.0


def apply_layer(p, layer):
    q = dict(p)
    for k, v in layer.items():
        q[k] = q[k] + v
    return q


# ---------------------------------------------------------------------------
# the poses


def poses(sk):
    stand = sk.stand_pose()
    orans = merge(
        stand,
        bricho_p=-1.5, zebra_p=-2.0, hrudnik_p=-3.0, krk_p=-6.0, hlava_p=-12.0,
        lsh_up=5.0, psh_up=4.0, lsh_fw=2.0, psh_fw=2.5,
        lua_e=80.0, lua_z=40.0, lfa_e=150.0, lfa_z=16.0, lpron=5.0, lwext=-28.0, lwdev=0.0,
        pua_e=77.0, pua_z=44.0, pfa_e=147.0, pfa_z=20.0, ppron=9.0, pwext=-25.0, pwdev=0.0,
    )
    slumped = merge(
        stand,
        # lead panel round 1 (2026-11-30): the old 16 + 24 degree neck read as "snapped" and the arms held out
        # wide read as "carrying a barrel"; the bow now comes more from the spine, the arms sink closer in.
        bricho_p=3.0, zebra_p=8.0, hrudnik_p=12.5, krk_p=10.0, hlava_p=15.0,
        lsh_up=-3.5, psh_up=-4.0, lsh_fw=9.0, psh_fw=8.0,
        lua_e=22.0, lua_z=30.0, lfa_e=80.0, lfa_z=40.0, lpron=60.0, lwext=-22.0, lwdev=0.0,
        pua_e=21.0, pua_z=32.0, pfa_e=78.0, pfa_z=42.0, ppron=55.0, pwext=-18.0, pwdev=0.0,
    )
    return stand, orans, slumped


LAGS = [  # overlapping action: shoulders lead, elbows follow, hands and head trail
    ("sh_up", 0.0), ("sh_fw", 0.0),
    ("ua_e", 0.05), ("ua_z", 0.05),
    ("fa_e", 0.14), ("fa_z", 0.14), ("pron", 0.18),
    ("wext", 0.22), ("wdev", 0.22),
    ("hlava_", 0.25), ("krk_", 0.18),
    ("hrudnik_", 0.04), ("zebra_", 0.02),
]


def sample(fn, duration):
    n = int(round(duration * FPS)) + 1
    return [fn(i * duration / (n - 1)) for i in range(n)]


def clips(sk):
    stand, orans, slumped = poses(sk)
    out = {}

    # --- PriestStand: loop 6 s, frame 0 = the stock stand -------------------
    T = 6.0

    def stand_fn(t):
        b = breath(t, T)
        layer = {"zebra_p": -0.5 * b, "hrudnik_p": -0.9 * b, "krk_p": 0.5 * b, "hlava_p": 0.6 * b,
                 "lsh_up": 0.9 * b, "psh_up": 0.8 * b, "lua_e": 0.6 * b, "pua_e": 0.5 * b,
                 # weight settle: a slow sway of the trunk, one cycle per loop
                 "bricho_r": 0.35 * wave(t, T), "bricho_y": 0.25 * wave(t, T, 1, 0.0) * wave(t, T, 2),
                 "hrudnik_r": -0.3 * wave(t, T), "hlava_r": 0.4 * wave(t, T, 1) ** 2,
                 "hlava_y": 0.8 * wave(t, T, 1) * 0.5 * (1 - math.cos(2 * math.pi * t / T)),
                 "lfa_e": 0.8 * b, "pfa_e": 0.6 * b}
        return apply_layer(stand, layer)

    out["priest_stand"] = (sample(stand_fn, T), True, T)

    # --- PriestRaise: one shot 3 s, stand -> orans --------------------------
    T = 3.0
    s0 = sk.stand_pose()
    inhale = add(stand, hrudnik_p=-1.5, zebra_p=-0.8, lsh_up=1.5, psh_up=1.3, hlava_p=-1.0)
    dip = add(stand, hrudnik_p=1.2, zebra_p=0.8, krk_p=1.5, hlava_p=3.0, lsh_up=-1.5, psh_up=-1.8,
              lua_e=-3.0, pua_e=-2.5, lfa_e=-3.0, pfa_e=-2.0, bricho_p=0.5)
    mid = merge(
        stand,
        bricho_p=-0.5, zebra_p=-1.0, hrudnik_p=-1.5, krk_p=-2.0, hlava_p=-4.0,
        lsh_up=4.0, psh_up=3.5, lsh_fw=2.5, psh_fw=3.0,
        lua_e=50.0, lua_z=40.0, lfa_e=120.0, lfa_z=30.0, lpron=40.0, lwext=-14.0,
        pua_e=46.0, pua_z=44.0, pfa_e=115.0, pfa_z=34.0, ppron=36.0, pwext=-12.0,
    )
    over = add(orans, lua_e=3.5, pua_e=3.0, lfa_e=4.0, pfa_e=3.5, hlava_p=-2.5, lsh_up=1.0, psh_up=1.0,
               lwext=-4.0, pwext=-4.0)
    kf = keyed([(0.0, s0), (0.45, inhale), (0.80, dip), (1.65, mid), (2.45, over), (T, orans)], T, LAGS)
    out["priest_raise"] = (sample(kf, T), False, T)

    # --- PriestOrans: loop 5 s, frame 0 = orans ------------------------------
    T = 5.0

    def orans_fn(t):
        b = breath(t, T)
        sag = 0.5 - 0.5 * math.cos(2 * math.pi * t / T)  # the arms tire a little and recover
        layer ={"zebra_p": -0.6 * b, "hrudnik_p": -1.3 * b, "krk_p": 0.4 * b, "hlava_p": -1.0 * b,
                 "lsh_up": 1.4 * b, "psh_up": 1.2 * b,
                 "lua_e": 1.6 * b - 1.8 * sag + tremor(t, T, 1, 0.35),
                 "pua_e": 1.4 * b - 1.0 * sag + tremor(t, T, 2, 0.35),
                 "lfa_e": 1.0 * b - 1.0 * sag + tremor(t, T, 3, 0.5),
                 "pfa_e": 0.8 * b - 1.4 * sag + tremor(t, T, 4, 0.5),
                 "lfa_z": tremor(t, T, 5, 0.4), "pfa_z": tremor(t, T, 6, 0.4),
                 "lwext": tremor(t, T, 7, 0.8), "pwext": tremor(t, T, 8, 0.8),
                 "bricho_r": 0.3 * wave(t, T), "hlava_r": -0.6 * wave(t, T)}
        return apply_layer(orans, layer)

    out["priest_orans"] = (sample(orans_fn, T), True, T)

    # --- PriestCry: one shot 3 s, orans -> orans -----------------------------
    T = 3.0
    gather = add(orans, hrudnik_p=-4.0, zebra_p=-2.0, bricho_p=-1.0, krk_p=-3.0, hlava_p=-8.0,
                 lsh_up=3.0, psh_up=2.5, lua_e=5.0, pua_e=4.5, lfa_e=3.0, pfa_e=2.5, lua_z=3.0, pua_z=3.0,
                 lwext=4.0, pwext=4.0)
    call = add(orans, hrudnik_p=-1.0, zebra_p=-0.5, bricho_p=-1.5, krk_p=-6.0, hlava_p=-14.0,
               lsh_up=5.0, psh_up=4.5, lsh_fw=-1.5, psh_fw=-1.5,
               lua_e=17.0, pua_e=15.0, lua_z=-12.0, pua_z=-11.0, lfa_e=9.0, pfa_e=8.0, lfa_z=-8.0, pfa_z=-7.0,
               lwext=-10.0, pwext=-9.0, lpron=8.0, ppron=8.0)
    strain = add(call, lua_e=-1.5, pua_e=-2.0, hlava_p=2.0, krk_p=1.0, hrudnik_p=1.5, lwext=2.0, pwext=2.0)
    settle = add(orans, lua_e=-2.5, pua_e=-2.0, lfa_e=-2.0, pfa_e=-1.5, hlava_p=1.5, hrudnik_p=0.8, lsh_up=-1.0,
                 psh_up=-1.0)
    kf = keyed([(0.0, orans), (0.55, gather), (1.0, call), (1.85, strain), (2.55, settle), (T, orans)], T, LAGS)

    def cry_fn(t):
        e = env(t, T, 0.5)
        layer = {"lfa_e": e * tremor(t, T, 21, 0.9), "pfa_e": e * tremor(t, T, 22, 0.9),
                 "lua_e": e * tremor(t, T, 23, 0.5), "pua_e": e * tremor(t, T, 24, 0.5),
                 "lwext": e * tremor(t, T, 25, 1.2), "pwext": e * tremor(t, T, 26, 1.2),
                 "hlava_p": e * tremor(t, T, 27, 0.4)}
        return apply_layer(kf(t), layer)

    out["priest_cry"] = (sample(cry_fn, T), False, T)

    # --- PriestSlump: one shot 3.5 s, orans -> slumped -----------------------
    T = 3.5
    last = add(orans, lua_e=2.0, pua_e=2.0, hlava_p=-3.0, hrudnik_p=-1.5, lsh_up=1.0, psh_up=1.0)
    release = merge(
        orans,
        lsh_up=-1.0, psh_up=-1.5, lsh_fw=4.0, psh_fw=4.0,
        hrudnik_p=1.0, zebra_p=1.0, bricho_p=0.0, krk_p=0.0, hlava_p=0.0,
        lua_e=58.0, lua_z=46.0, lfa_e=125.0, lfa_z=32.0, lpron=25.0, lwext=-25.0,
        pua_e=54.0, pua_z=49.0, pfa_e=120.0, pfa_z=36.0, ppron=24.0, pwext=-22.0,
    )
    deep = add(slumped, lua_e=-3.0, pua_e=-3.5, lfa_e=-4.0, pfa_e=-4.0, hlava_p=3.0, krk_p=1.5, hrudnik_p=1.0,
               lsh_up=-1.0, psh_up=-1.0)
    kf = keyed([(0.0, orans), (0.45, last), (1.35, release), (2.9, deep), (T, slumped)], T, LAGS)
    out["priest_slump"] = (sample(kf, T), False, T)

    # --- PriestSlumped: loop 6 s ---------------------------------------------
    T = 6.0

    def slumped_fn(t):
        b = breath(t, T)
        layer = {"zebra_p": -0.6 * b, "hrudnik_p": -1.2 * b, "krk_p": -0.5 * b, "hlava_p": -1.2 * b,
                 "lsh_up": 1.3 * b, "psh_up": 1.2 * b, "lua_e": 0.9 * b, "pua_e": 0.8 * b,
                 "lfa_e": 1.2 * b, "pfa_e": 1.0 * b,
                 "bricho_r": 0.25 * wave(t, T), "hlava_r": 0.5 * wave(t, T),
                 "lfa_z": tremor(t, T, 31, 0.25), "pfa_z": tremor(t, T, 32, 0.25)}
        return apply_layer(slumped, layer)

    out["priest_slumped"] = (sample(slumped_fn, T), True, T)

    # --- PriestLower: one shot 2.5 s, orans -> stand --------------------------
    T = 2.5
    lift = add(orans, lua_e=2.0, pua_e=1.5, hlava_p=-1.0, hrudnik_p=-1.0, lsh_up=0.8, psh_up=0.8)
    half = merge(
        stand,
        hrudnik_p=-0.5, krk_p=-1.0, hlava_p=-3.0,
        lsh_up=1.0, psh_up=1.0, lsh_fw=2.0, psh_fw=2.0,
        lua_e=40.0, lua_z=38.0, lfa_e=108.0, lfa_z=30.0, lpron=30.0, lwext=-10.0,
        pua_e=37.0, pua_z=41.0, pfa_e=104.0, pfa_z=33.0, ppron=28.0, pwext=-9.0,
    )
    swing = add(stand, lua_e=-3.0, pua_e=-2.5, lfa_e=-4.0, pfa_e=-3.5, hlava_p=1.0)
    kf = keyed([(0.0, orans), (0.3, lift), (1.15, half), (2.05, swing), (T, stand)], T, LAGS)
    out["priest_lower"] = (sample(kf, T), False, T)
    return out


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--stand", default=DEF_STAND)
    ap.add_argument("--rest", default=DEF_REST)
    ap.add_argument("--out", default=DEF_OUT)
    ap.add_argument("--only", nargs="*")
    args = ap.parse_args(argv)
    if not os.path.exists(args.rest):
        rest = rtm_rig.derive_rest_joints_from_dir(os.path.dirname(args.stand))
        rtm_rig.save_rest_json(rest, args.rest)
    sk = Skeleton(args.stand, args.rest)
    os.makedirs(args.out, exist_ok=True)
    summary = {}
    for name, (seq, looped, dur) in clips(sk).items():
        if args.only and name not in args.only:
            continue
        path = os.path.join(args.out, name + ".rtm")
        anim = sk.write(path, seq, looped)
        summary[name] = {"seconds": dur, "speed": -dur, "looped": looped, "phases": len(seq)}
        print(f"{name}: {rtm_io.describe(anim)} looped={looped} speed={-dur}")
    with open(os.path.join(args.out, "clips.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)


if __name__ == "__main__":
    main()
