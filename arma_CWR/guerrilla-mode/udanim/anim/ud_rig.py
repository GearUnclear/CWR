"""From-scratch pose rig for the stock OFP soldier skeleton (plain Python 3 + numpy).

Every pose made with this rig starts from the model's own rest pose (every bone matrix the same
rigid transform: the man as modelled, turned to face -Z and lifted so his soles are on y = 0) and is
built only from the joint angles and offsets in the generator. No stock animation is read and no
stock pose is used as a base, so the clips hold no Bohemia key data.

The one outside input is the table of joint centres of the stock soldier model (24 points, see
load_joints). Any clip for that model has to turn its limbs about those points or the limbs come
apart. The table is a measurement of Bohemia's model, so it is read from a local file and is not
part of this source.

Space (the RTM file space of a posed man): he faces -Z, his left is +X, up is +Y, ground y = 0.

Channels (degrees unless noted):
  spine and head  <bone>_p pitch (+ bends forward), _r roll (+ leans to his left), _y yaw (+ turns to
                  his RIGHT); bones bricho, zebra, hrudnik, krk, hlava
  pelvis          hip_x, hip_y, hip_z (metres; +x his left, +y up, +z BACK), hip_p, hip_r, hip_yaw
  feet            <s>ft_x, <s>ft_y, <s>ft_z (metres, ankle offset from the rest ankle), <s>ft_p (+ toe
                  down), <s>ft_yaw (+ toe OUT, away from the other foot)
  shoulders       <s>sh_up, <s>sh_fw
  arms (in the chest's own frame)
                  upper arm <s>ua_e (0 hanging, 90 level, 180 up), <s>ua_z (0 out to the side, 90
                  forward, negative back); forearm <s>fa_e, <s>fa_z the same way; <s>pron forearm
                  twist; <s>wext wrist bend; <s>wdev wrist side bend
  sides           l (left), p (right, Czech "pravy", the stock bone prefix)
"""
import json
import math
import struct

import numpy as np

BONES = ("pchodidlo", "lchodidlo", "pprsty", "lprsty", "lholen", "pholen", "pstehno", "lstehno", "pzadek",
         "lzadek", "bricho", "zebra", "hrudnik", "krk", "prameno", "lrameno", "hlava", "pbiceps", "lbiceps",
         "ploket", "lloket", "roura", "zbran", "pruka", "lruka")
PARENTS = {
    "bricho": None, "zebra": "bricho", "hrudnik": "zebra", "krk": "hrudnik", "hlava": "krk",
    "lrameno": "hrudnik", "lbiceps": "lrameno", "lloket": "lbiceps", "lruka": "lloket",
    "prameno": "hrudnik", "pbiceps": "prameno", "ploket": "pbiceps", "pruka": "ploket",
    "lzadek": "bricho", "lstehno": "lzadek", "lholen": "lstehno", "lchodidlo": "lholen", "lprsty": "lchodidlo",
    "pzadek": "bricho", "pstehno": "pzadek", "pholen": "pstehno", "pchodidlo": "pholen", "pprsty": "pchodidlo",
    "roura": "hrudnik", "zbran": "hrudnik",
}
ORDER = ("bricho", "zebra", "hrudnik", "krk", "hlava", "lrameno", "lbiceps", "lloket", "lruka", "prameno",
         "pbiceps", "ploket", "pruka", "lzadek", "lstehno", "lholen", "lchodidlo", "lprsty", "pzadek", "pstehno",
         "pholen", "pchodidlo", "pprsty", "roura", "zbran")
SPINE = ("bricho", "zebra", "hrudnik", "krk", "hlava")
SIDES = ("l", "p")
UP = np.array([0.0, 1.0, 0.0])
FWD = np.array([0.0, 0.0, -1.0])
RIGHT = np.array([-1.0, 0.0, 0.0])
OUT = {"l": np.array([1.0, 0.0, 0.0]), "p": np.array([-1.0, 0.0, 0.0])}
# rest space (faces +X, left +Z) -> posed space (faces -Z, left +X)
TURN = np.array([[0.0, 0.0, 1.0], [0.0, 1.0, 0.0], [-1.0, 0.0, 0.0]])


def rot(axis, deg):
    a = np.asarray(axis, float)
    a = a / np.linalg.norm(a)
    t = math.radians(deg)
    k = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + math.sin(t) * k + (1 - math.cos(t)) * (k @ k)


def unit(v):
    return v / np.linalg.norm(v)


def perp(h, a):
    """h made square to the unit vector a"""
    return unit(h - float(h @ a) * a)


def to12(a):
    return tuple(float(v) for v in np.concatenate([a[:3, 0], a[:3, 1], a[:3, 2], a[:3, 3]]))


def rigid(r, pivot_from, pivot_to):
    d = np.eye(4)
    d[:3, :3] = r
    d[:3, 3] = pivot_to - r @ pivot_from
    return d


def xf(d, p):
    return (d @ np.append(p, 1.0))[:3]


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


def load_joints(path):
    """Joint centres of the stock soldier in its rest space, from a local json: {"pivots": {bone: [x, y, z]}}."""
    with open(path, "r", encoding="utf-8") as f:
        data = json.load(f)
    return {k.lower(): np.array(v, float) for k, v in data["pivots"].items()}


class Rig:
    def __init__(self, joints, ground=1.11, weapon_on="hrudnik", weapon_fix=None):
        """ground: metres from the rest origin down to the soles. weapon_on: the bone the rifle rides on (in the
        rest pose the rifle is slung on the back, so riding the chest keeps it slung). weapon_fix: an extra 4x4
        applied to the rifle in posed rest space first (to put it somewhere else)."""
        self.B = np.eye(4)
        self.B[:3, :3] = TURN
        self.B[1, 3] = ground
        pv = dict(joints)
        hip = (pv["lzadek"] + pv["pzadek"]) / 2
        pv["bricho"] = hip
        pv["lrameno"] = pv["krk"]
        pv["prameno"] = pv["krk"]
        self.J = {b: xf(self.B, pv[b]) for b in BONES if b not in ("roura", "zbran")}
        self.hipc = self.J["bricho"]
        self.weapon_on = weapon_on
        self.weapon_fix = np.eye(4) if weapon_fix is None else weapon_fix
        self.arm0 = {}
        for s in SIDES:
            sh, el, wr = self.J[s + "biceps"], self.J[s + "loket"], self.J[s + "ruka"]
            u0, f0 = unit(el - sh), unit(wr - el)
            # the elbow hinge of the hanging rest arm: the forearm folds forward, so the axis is his left-right
            hx = np.array([1.0, 0.0, 0.0])
            self.arm0[s] = {"u0": u0, "f0": f0, "hu": perp(hx, u0), "hf": perp(hx, f0),
                            "ua": dir_angles(u0, s), "fa": dir_angles(f0, s),
                            "lu": float(np.linalg.norm(el - sh)), "lf": float(np.linalg.norm(wr - el))}
        self.leg0 = {}
        for s in SIDES:
            H, K, A = self.J[s + "stehno"], self.J[s + "holen"], self.J[s + "chodidlo"]
            t0, s0 = unit(K - H), unit(A - K)
            # the knee hinge: his left-right axis (the sign that makes a forward knee positive)
            nx = np.array([1.0, 0.0, 0.0])
            self.leg0[s] = {"H": H, "K": K, "A": A, "t0": t0, "s0": s0, "nt": perp(nx, t0), "ns": perp(nx, s0),
                            "lt": float(np.linalg.norm(K - H)), "ls": float(np.linalg.norm(A - K))}

    def rest_pose(self):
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
            # the rest arm is nearly straight; give the forearm a small forward fold so the hinge is defined
            p[s + "fa_e"], p[s + "fa_z"] = 20.0, 90.0
            p[s + "pron"] = p[s + "wext"] = p[s + "wdev"] = 0.0
            for c in ("ft_x", "ft_y", "ft_z", "ft_p", "ft_yaw"):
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
        if not 6.0 <= bend <= 172.0:
            raise ValueError(f"{s} elbow bend {bend:.1f} deg is outside 6..172 (hinge undefined)")
        h1 = unit(hb)
        ru = frame(du, h1) @ frame(a["u0"], a["hu"]).T
        sign = 1.0 if s == "l" else -1.0
        rf = rot(df, sign * p[s + "pron"]) @ frame(df, h1) @ frame(a["f0"], a["hf"]).T
        w1 = a["hf"]
        w2 = np.cross(a["f0"], a["hf"])
        rh = rf @ rot(w1, p[s + "wext"]) @ rot(w2, sign * p[s + "wdev"])
        return ru, rf, rh

    def pelvis(self, p):
        r = rot(UP, p["hip_yaw"]) @ rot(RIGHT, p["hip_p"]) @ rot(FWD, p["hip_r"])
        off = np.array([p["hip_x"], p["hip_y"], p["hip_z"]])
        return r, rigid(r, self.hipc, self.hipc + off)

    def foot(self, p, s):
        A = self.leg0[s]["A"]
        sign = -1.0 if s == "l" else 1.0   # about +Y a positive turn takes -Z toward -X (his right)
        ry = rot(UP, sign * p[s + "ft_yaw"])
        r = ry @ rot(RIGHT, p[s + "ft_p"])
        off = np.array([p[s + "ft_x"], p[s + "ft_y"], p[s + "ft_z"]])
        return r, rigid(r, A, A + off), ry @ FWD

    def leg_ik(self, s, dP, dF, rp, foot_fwd):
        L = self.leg0[s]
        H = xf(dP, L["H"])
        A = xf(dF, L["A"])
        v = A - H
        d = float(np.linalg.norm(v))
        lt, ls = L["lt"], L["ls"]
        dmax = lt + ls - 1e-4
        if d > dmax:
            raise ValueError(f"{s} leg cannot reach: {d:.4f} > {dmax:.4f}")
        u = v / d
        # the knee points where the foot points
        f = foot_fwd
        w = perp(f, u)
        n = np.cross(u, w)          # hinge; for u down and w forward this is his left (+X)
        a = (lt * lt - ls * ls + d * d) / (2 * d)
        h = math.sqrt(max(0.0, lt * lt - a * a))
        K = H + a * u + h * w
        t1, s1 = unit(K - H), unit(A - K)
        rt = frame(t1, perp(n, t1)) @ frame(L["t0"], L["nt"]).T
        rs = frame(s1, perp(n, s1)) @ frame(L["s0"], L["ns"]).T
        return rigid(rt, L["H"], H), rigid(rs, L["K"], K), rt, rs

    def transforms(self, p):
        """the rigid world transform of every bone from the posed rest: {bone: (R, D)}"""
        rw, d = {}, {}
        arms = {s: self.arm_rots(p, s) for s in SIDES}
        rp, dP = self.pelvis(p)
        legs = {}
        for s in SIDES:
            rf, dF, ffw = self.foot(p, s)
            dT, dS, rt, rs = self.leg_ik(s, dP, dF, rp, ffw)
            legs[s] = (dT, dS, dF, rt, rs, rf)
        for b in ORDER:
            par = PARENTS[b]
            if b.endswith("zadek"):
                rw[b], d[b] = rp, dP
                continue
            if b.endswith("stehno"):
                rw[b], d[b] = legs[b[0]][3], legs[b[0]][0]
                continue
            if b.endswith("holen"):
                rw[b], d[b] = legs[b[0]][4], legs[b[0]][1]
                continue
            if b.endswith("chodidlo") or b.endswith("prsty"):
                rw[b], d[b] = legs[b[0]][5], legs[b[0]][2]
                continue
            if b == "zbran":
                rw[b], d[b] = rw[self.weapon_on], d[self.weapon_on] @ self.weapon_fix
                continue
            if b == "roura":
                rw[b], d[b] = rw["hrudnik"], d["hrudnik"]
                continue
            if b in SPINE:
                if par is None:
                    r = rp @ self.spine_rot(p, b)
                    rw[b] = r
                    d[b] = rigid(r, self.J[b], xf(dP, self.J[b]))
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
            rw[b] = r
            d[b] = rigid(r, self.J[b], xf(d[par], self.J[b]))
        return rw, d

    def matrices(self, p):
        _, d = self.transforms(p)
        o = np.eye(4)
        o[:3, 3] = getattr(self, "origin", (0.0, 0.0, 0.0))   # where the whole man stands in the written clip
        return {b: o @ d[b] @ self.B for b in BONES}

    def points(self, p):
        """World points for previews and checks: joints, hand and foot ends, mouth."""
        rw, d = self.transforms(p)
        out = {}
        for b in ORDER:
            if b in ("roura", "zbran"):
                continue
            par = PARENTS[b] or b
            out[b] = xf(d[par], self.J[b])
        for s in SIDES:
            a = self.arm0[s]
            out[s + "hand_tip"] = xf(d[s + "ruka"], self.J[s + "ruka"] + 0.09 * a["f0"])
            out[s + "toe_tip"] = xf(d[s + "prsty"], self.J[s + "prsty"] + np.array([0, -0.03, -0.08]))
            out[s + "heel"] = xf(d[s + "chodidlo"], self.J[s + "chodidlo"] + np.array([0, -0.08, 0.06]))
        out["head_top"] = xf(d["hlava"], self.J["hlava"] + np.array([0, 0.22, 0.0]))
        out["nose"] = xf(d["hlava"], self.J["hlava"] + np.array([0, 0.08, -0.12]))
        out["mouth"] = xf(d["hlava"], self.J["hlava"] + np.array([0, 0.045, -0.105]))
        return out

    def reach(self, p, s, target, swivel, tip=0.0):
        """Arm channels that put the wrist (or a point `tip` metres past it along the forearm) on a world point.
        swivel: the elbow's turn about the shoulder-to-target line, 0 = elbow as low as it goes, + = out to the
        side. Returns {ua_e, ua_z, fa_e, fa_z} for side s, for the pose's chest."""
        rw, d = self.transforms(p)
        a = self.arm0[s]
        rc = rw[s + "rameno"]
        sh = xf(d[s + "rameno"], self.J[s + "biceps"])
        lu, lf = a["lu"], a["lf"] + tip
        v = np.asarray(target, float) - sh
        dist = min(float(np.linalg.norm(v)), lu + lf - 1e-3)
        u = unit(v)
        x = (lu * lu - lf * lf + dist * dist) / (2 * dist)
        h = math.sqrt(max(0.0, lu * lu - x * x))
        down = perp(-UP, u) if abs(float(u @ UP)) < 0.98 else perp(-FWD, u)
        side = np.cross(u, down)
        if float(side @ (rc @ OUT[s])) < 0:
            side = -side
        w = math.cos(math.radians(swivel)) * down + math.sin(math.radians(swivel)) * side
        el = sh + x * u + h * w
        du = rc.T @ unit(el - sh)
        df = rc.T @ unit(sh + dist * u - el)
        ue, uz = dir_angles(du, s)
        fe, fz = dir_angles(df, s)
        return {s + "ua_e": ue, s + "ua_z": uz, s + "fa_e": fe, s + "fa_z": fz}

    def shoulder(self, p, s):
        """the shoulder joint of side s in the pose (world) and the full arm length"""
        _, d = self.transforms(p)
        return xf(d[s + "rameno"], self.J[s + "biceps"]), self.arm0[s]["lu"] + self.arm0[s]["lf"]

    def write(self, path, poses, step=(0.0, 0.0, 0.0)):
        """poses: one per frame, the first at phase 0 and the last at phase 1 (for a loop the last equals the
        first; the engine drops it)."""
        n = len(poses)
        frames = []
        for i, p in enumerate(poses):
            m = self.matrices(p)
            frames.append((i / (n - 1), [to12(m[b]) for b in BONES]))
        write_rtm(path, BONES, frames, step)
        return n


def write_rtm(path, bones, frames, step=(0.0, 0.0, 0.0)):
    """RTM_0101: magic, step xyz, phase count, bone count, 32-byte names, then per phase a time and per bone a
    name and 12 floats (the 3x3 columns, then the position). See engine/Poseidon/Asset/Formats/RTM/RTMReader.hpp."""
    def name(b):
        e = b.encode("latin-1")
        return e + b"\0" * (32 - len(e))
    out = bytearray(b"RTM_0101")
    out += struct.pack("<3f", *step)
    out += struct.pack("<2i", len(frames), len(bones))
    for b in bones:
        out += name(b)
    for t, mats in frames:
        out += struct.pack("<f", t)
        for b, m in zip(bones, mats):
            if not all(math.isfinite(v) for v in m):
                raise ValueError(f"non-finite matrix for {b}")
            out += name(b)
            out += struct.pack("<12f", *m)
    with open(path, "wb") as f:
        f.write(bytes(out))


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


def hermite(ts, vs, t):
    """monotone cubic through the keys (no overshoot, flat at turning points)"""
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
    for key, lag in lags:
        if ch.endswith(key) or ch.startswith(key):
            return lag
    return 0.0


def keyed(keys, duration, lags=()):
    """keys: [(seconds, pose)], first at 0, last at duration. Interior keys are delayed per channel by `lags`
    ([(channel prefix or suffix, seconds)]) so the hand trails the arm and the arm trails the shoulder."""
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
            v = pose[ch]
            if ch.endswith("a_z") and vs:
                # a bearing: take the short way round from the key before
                while v - vs[-1] > 180.0:
                    v -= 360.0
                while v - vs[-1] < -180.0:
                    v += 360.0
            ts.append(t)
            vs.append(v)
        tracks[ch] = (ts, vs)

    def at(t):
        return {ch: hermite(ts, vs, t) for ch, (ts, vs) in tracks.items()}

    return at


def wave(t, period, cycles=1, phase=0.0):
    return math.sin(2 * math.pi * (cycles * t / period) + phase)


def breath(t, period, cycles=1):
    """0..1..0 per cycle, the in-breath shorter than the out-breath; whole cycles fit the period (loops)"""
    x = (cycles * t / period) % 1.0
    k = 0.42
    if x < k:
        return 0.5 - 0.5 * math.cos(math.pi * x / k)
    return 0.5 + 0.5 * math.cos(math.pi * (x - k) / (1 - k))


def bump(t, t0, t1):
    """0 outside [t0, t1], a smooth hump of height 1 inside"""
    if t <= t0 or t >= t1:
        return 0.0
    return 0.5 - 0.5 * math.cos(2 * math.pi * (t - t0) / (t1 - t0))


def apply_layer(p, layer):
    q = dict(p)
    for k, v in layer.items():
        q[k] = q[k] + v
    return q


def sample(fn, duration, fps=30):
    n = int(round(duration * fps)) + 1
    return [fn(i * duration / (n - 1)) for i in range(n)]
