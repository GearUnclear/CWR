"""Rig for the soldier gesture clips (plain Python 3 + numpy). Adapted from the priest build's
gen_priest_anim.py (Skeleton, arm directions, monotone keys) with two additions the soldiers need:
a pelvis that can drop, shift and tilt while the feet stay planted (two-bone leg IK), and feet
that can step.

Space: RTM file space as the base pose poses it. The man faces -Z, his left is +X, up is +Y.
A bone's new absolute matrix is ``D_b @ S_b`` (``S_b`` the base pose matrix, ``D_b`` a rigid
world transform built parent first). The base pose and the rest joints are Bohemia data read from
the local extracts, so every RTM written with this rig is Bohemia-derived and stays local.

Channels (degrees unless noted). Spine and head ``<bone>_p`` pitch (+ bends forward), ``_r`` roll
(+ leans to his left), ``_y`` yaw (+ turns to his RIGHT). Pelvis ``hip_x``, ``hip_y``, ``hip_z``
(metres; +x his left, +y up, +z BACK) and ``hip_p``, ``hip_r``, ``hip_yaw`` (degrees, about the hip
centre). Feet ``<s>ft_x``, ``<s>ft_y``, ``<s>ft_z`` (metres) and ``<s>ft_p`` (degrees, + toe down).
Shoulders ``<s>sh_up``, ``<s>sh_fw``. Arms, chest frame: upper arm ``<s>ua_e`` (0 hanging, 90
horizontal, 180 up), ``<s>ua_z`` (0 out to the side, 90 forward); forearm ``<s>fa_e``, ``<s>fa_z``;
``<s>pron`` forearm twist, ``<s>wext`` wrist bend, ``<s>wdev`` wrist deviation. Sides: l, p (right).
"""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ADDON = os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d"))
sys.path.insert(0, ADDON)
import rtm_io  # noqa: E402
import rtm_rig  # noqa: E402

SPINE = ("bricho", "zebra", "hrudnik", "krk", "hlava")
SIDES = ("l", "p")
UP = np.array([0.0, 1.0, 0.0])
FWD = np.array([0.0, 0.0, -1.0])
RIGHT = np.array([-1.0, 0.0, 0.0])
OUT = {"l": np.array([1.0, 0.0, 0.0]), "p": np.array([-1.0, 0.0, 0.0])}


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


class Skeleton:
    """A base pose (one frame of a stock RTM) plus the rest joints."""

    def __init__(self, base_path, base_frame, rest_path, weapon_on="zebra"):
        self.anim = rtm_io.read_rtm(base_path)
        self.names = list(self.anim.bone_names)
        fr = self.anim.frames[base_frame]
        self.S = {n.lower(): to4(m) for n, m in zip(self.names, fr.matrices)}
        rest = rtm_rig.load_rest_json(rest_path)
        pv = {k: np.array(v + [1.0]) for k, v in rest["pivots"].items()}
        self.parents = rest["parents"]
        hip = (pv["lzadek"] + pv["pzadek"]) / 2
        j = dict(pv)
        j["bricho"] = hip
        j["lrameno"] = pv["krk"]
        j["prameno"] = pv["krk"]
        self.J = {}
        for b in rtm_rig.bones_parent_first():
            src = self.parents[b] or b
            self.J[b] = (self.S[src] @ j[b])[:3] if b in j else None
        # the hip centre as posed (bricho is the root; its matrix carries the rest hip)
        self.hipc = (self.S["bricho"] @ hip)[:3]
        self.order = list(rtm_rig.bones_parent_first())
        self.weapon_on = weapon_on
        self.arm0 = {}
        for s in SIDES:
            sh, el, wr = self.J[s + "biceps"], self.J[s + "loket"], self.J[s + "ruka"]
            u0, f0 = unit(el - sh), unit(wr - el)
            h0 = unit(np.cross(u0, f0))
            self.arm0[s] = {"u0": u0, "f0": f0, "h0": h0, "ua": dir_angles(u0, s), "fa": dir_angles(f0, s)}
        self.leg0 = {}
        for s in SIDES:
            H, K, A = self.J[s + "stehno"], self.J[s + "holen"], self.J[s + "chodidlo"]
            n0 = unit(np.cross(K - H, A - K))
            self.leg0[s] = {"H": H, "K": K, "A": A, "n0": n0, "lt": float(np.linalg.norm(K - H)),
                            "ls": float(np.linalg.norm(A - K))}

    def base_pose(self):
        p = {}
        for b in SPINE:
            for c in "pry":
                p[f"{b}_{c}"] = 0.0
        for k in ("hip_x", "hip_y", "hip_z", "hip_p", "hip_r", "hip_yaw"):
            p[k] = 0.0
        for s in SIDES:
            a = self.arm0[s]
            p[s + "sh_up"] = p[s + "sh_fw"] = 0.0
            p[s + "ua_e"], p[s + "ua_z"] = a["ua"]
            p[s + "fa_e"], p[s + "fa_z"] = a["fa"]
            p[s + "pron"] = p[s + "wext"] = p[s + "wdev"] = 0.0
            for c in ("ft_x", "ft_y", "ft_z", "ft_p"):
                p[s + c] = 0.0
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
        if not 8.0 <= bend <= 172.0:
            raise ValueError(f"{s} elbow bend {bend:.1f} deg is outside 8..172 (hinge undefined)")
        h1 = unit(hb)
        ru = frame(du, h1) @ frame(a["u0"], a["h0"]).T
        sign = 1.0 if s == "l" else -1.0
        rf = rot(df, sign * p[s + "pron"]) @ frame(df, h1) @ frame(a["f0"], a["h0"]).T
        w1 = a["h0"]
        w2 = np.cross(a["f0"], a["h0"])
        rh = rf @ rot(w1, p[s + "wext"]) @ rot(w2, sign * p[s + "wdev"])
        return ru, rf, rh

    def pelvis(self, p):
        r = rot(UP, p["hip_yaw"]) @ rot(RIGHT, p["hip_p"]) @ rot(FWD, p["hip_r"])
        off = np.array([p["hip_x"], p["hip_y"], p["hip_z"]])
        return r, rigid(r, self.hipc, self.hipc + off)

    def foot(self, p, s):
        A = self.leg0[s]["A"]
        r = rot(np.cross(UP, FWD), p[s + "ft_p"])  # about his left-right axis
        off = np.array([p[s + "ft_x"], p[s + "ft_y"], p[s + "ft_z"]])
        return r, rigid(r, A, A + off)

    def leg_ik(self, s, dP, dF, rp):
        L = self.leg0[s]
        H = (dP @ np.append(L["H"], 1.0))[:3]
        A = (dF @ np.append(L["A"], 1.0))[:3]
        n = rp @ L["n0"]
        v = A - H
        d = float(np.linalg.norm(v))
        lt, ls = L["lt"], L["ls"]
        dmax = lt + ls - 1e-4
        if d > dmax:
            raise ValueError(f"{s} leg cannot reach: {d:.4f} > {dmax:.4f}")
        u = v / d
        a = (lt * lt - ls * ls + d * d) / (2 * d)
        h = math.sqrt(max(0.0, lt * lt - a * a))
        w = unit(np.cross(n, u))
        # knee on the same side as in the base pose
        mid0 = L["H"] + unit(L["A"] - L["H"]) * float((L["K"] - L["H"]) @ unit(L["A"] - L["H"]))
        side0 = L["K"] - mid0
        if np.linalg.norm(side0) > 1e-6:
            w0 = unit(np.cross(L["n0"], unit(L["A"] - L["H"])))
            if float(w0 @ side0) < 0:
                w = -w
        K = H + a * u + h * w
        rt = frame(unit(K - H), n) @ frame(unit(L["K"] - L["H"]), L["n0"]).T
        rs = frame(unit(A - K), n) @ frame(unit(L["A"] - L["K"]), L["n0"]).T
        return rigid(rt, L["H"], H), rigid(rs, L["K"], K), rt, rs

    def matrices(self, p):
        rw, d = {}, {}
        arms = {s: self.arm_rots(p, s) for s in SIDES}
        rp, dP = self.pelvis(p)
        legs_moved = any(abs(p[k]) > 1e-9 for k in ("hip_x", "hip_y", "hip_z", "hip_p", "hip_r", "hip_yaw")) or \
            any(abs(p[s + c]) > 1e-9 for s in SIDES for c in ("ft_x", "ft_y", "ft_z", "ft_p"))
        legs = {}
        for s in SIDES:
            rf, dF = self.foot(p, s)
            if legs_moved:
                dT, dS, rt, rs = self.leg_ik(s, dP, dF, rp)
            else:
                dT = dS = np.eye(4)
                rt = rs = np.eye(3)
            legs[s] = (dT, dS, dF, rt, rs, rf)
        for b in self.order:
            par = self.parents[b]
            if b.endswith("zadek"):
                rw[b], d[b] = rp, dP
                continue
            if b.endswith("stehno"):
                lg = legs[b[0]]
                rw[b], d[b] = lg[3], lg[0]
                continue
            if b.endswith("holen"):
                lg = legs[b[0]]
                rw[b], d[b] = lg[4], lg[1]
                continue
            if b.endswith("chodidlo") or b.endswith("prsty"):
                lg = legs[b[0]]
                rw[b], d[b] = lg[5], lg[2]
                continue
            if b == "zbran":
                rw[b], d[b] = rw[self.weapon_on], d[self.weapon_on]
                continue
            if b == "roura":
                rw[b], d[b] = rw["hrudnik"], d["hrudnik"]
                continue
            if b in SPINE:
                if par is None:
                    r = rp @ self.spine_rot(p, b)
                    jb = self.J[b]
                    to = (dP @ np.append(jb, 1.0))[:3]
                    rw[b] = r
                    d[b] = rigid(r, jb, to)
                    continue
                r = rw[par] @ self.spine_rot(p, b)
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
            to = (d[par] @ np.append(jb, 1.0))[:3]
            rw[b] = r
            d[b] = rigid(r, jb, to)
        return {b: d[b] @ self.S[b] for b in self.order}, d

    def points(self, p):
        """World points for previews and checks: joints, hand and foot ends."""
        m, d = self.matrices(p)
        out = {}
        for b in self.order:
            if self.J[b] is None:
                continue
            par = self.parents[b] or b
            out[b] = (d[par] @ np.append(self.J[b], 1.0))[:3] if self.parents[b] else (d[b] @ np.append(self.J[b], 1.0))[:3]
        # hand tips: 9 cm past the wrist along the forearm of the base pose, carried by the hand
        for s in SIDES:
            a = self.arm0[s]
            tip0 = self.J[s + "ruka"] + 0.09 * a["f0"]
            out[s + "hand_tip"] = (d[s + "ruka"] @ np.append(tip0, 1.0))[:3]
            toe0 = self.J[s + "prsty"] + np.array([0, -0.03, -0.08])
            out[s + "toe_tip"] = (d[s + "prsty"] @ np.append(toe0, 1.0))[:3]
            heel0 = self.J[s + "chodidlo"] + np.array([0, -0.08, 0.06])
            out[s + "heel"] = (d[s + "chodidlo"] @ np.append(heel0, 1.0))[:3]
        top0 = self.J["hlava"] + np.array([0, 0.22, 0.0])
        out["head_top"] = (d["hlava"] @ np.append(top0, 1.0))[:3]
        nose0 = self.J["hlava"] + np.array([0, 0.08, -0.12])
        out["nose"] = (d["hlava"] @ np.append(nose0, 1.0))[:3]
        return out

    def write(self, path, poses, looped):
        n = len(poses)
        frames = []
        for i, p in enumerate(poses):
            m, _ = self.matrices(p)
            frames.append((i / (n - 1), [to12(m[nm.lower()]) for nm in self.names]))
        anim = rtm_io.new_animation(self.names, frames, (0.0, 0.0, 0.0))
        rtm_io.write_rtm(anim, path, require_bones=rtm_io.ENGINE_REQUIRED_MAN_BONES, looped=looped)
        return anim


# ---------------------------------------------------------------------------
# keys and curves (from the priest generator)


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


def hermite(ts, vs, t):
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
    """keys: [(seconds, pose)], first at 0, last at duration; interior keys delayed per channel lag."""
    chans = keys[0][1].keys()
    tracks = {}
    for ch in chans:
        lag = lag_of(ch, lags)
        ts, vs = [], []
        for i, (t, pose) in enumerate(keys):
            if 0 < i < len(keys) - 1:
                t = min(t + lag, duration - 0.03 * (len(keys) - 1 - i))
            if ts and t <= ts[-1]:
                t = ts[-1] + 1e-3
            ts.append(t)
            vs.append(pose[ch])
        tracks[ch] = (ts, vs)

    def at(t):
        return {ch: hermite(ts, vs, t) for ch, (ts, vs) in tracks.items()}

    return at


def wave(t, period, cycles=1, phase=0.0):
    return math.sin(2 * math.pi * (cycles * t / period) + phase)


def breath(t, period, cycles=1):
    x = (cycles * t / period) % 1.0
    k = 0.42
    if x < k:
        return 0.5 - 0.5 * math.cos(math.pi * x / k)
    return 0.5 + 0.5 * math.cos(math.pi * (x - k) / (1 - k))


def env(t, duration, edge=0.35):
    a = max(0.0, min(1.0, t / edge, (duration - t) / edge))
    return a * a * (3 - 2 * a)


def bump(t, t0, t1):
    """0 outside [t0, t1], a smooth raised cosine hump of height 1 inside."""
    if t <= t0 or t >= t1:
        return 0.0
    return 0.5 - 0.5 * math.cos(2 * math.pi * (t - t0) / (t1 - t0))


def tremor(t, period, seed, amp):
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


def sample(fn, duration, fps=30):
    n = int(round(duration * fps)) + 1
    return [fn(i * duration / (n - 1)) for i in range(n)]
