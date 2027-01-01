"""The upright family and the one-shots, as data: idle, stalk and its turns, lope, rush, lunge,
recoil, feed, die. Built on clipkit and the poses in poses.py.

What this adds over clipkit.Clip (class ClipB):
- legs: thigh and knee are solved for a hock point derived from a toe-tip target plus an explicit
  foot orientation (planted = the pose's foot, heel-off, swing and pre-contact angles as curves),
  so the hock never flips;
- a floor pass: a foot that would dip under the ground has its target raised;
- arm IK with blend weights, and a head lock with a blend weight (lock to a world matrix).
"""
import math
import numpy as np
from scipy.optimize import least_squares
import chupa_fk as K
import clipkit as C
import poses as PZ
from clipkit import merge, full, sym

HEAD_ROLL = 8
CROUCH, PIN, UP, PRONE = PZ.CROUCH, PZ.PIN, PZ.UP, PZ.PRONE
V, G, F, W = K.mesh()
G = np.array(G)
FOOTV = {"RH": np.where(np.isin(G, ["pchodidlo", "pprsty"]))[0], "LH": np.where(np.isin(G, ["lchodidlo", "lprsty"]))[0]}
LEG = {"RH": ("pstehno", "pholen", "pchodidlo", "pprsty", "hock", "toe"),
       "LH": ("lstehno", "lholen", "lchodidlo", "lprsty", "L:hock", "L:toe")}
LEGPREV = {}


def hub_root(hub, x=0.0, y=0.0):
    return np.array([x, y, hub["h"] - K.joint("sacrum")[2]])


def hub_mats(hub, y=0.0):
    p = dict(hub)
    p["root_t"] = hub_root(hub, 0.0, y)
    return K.fk(p)


def hub_foot_rot(hub, limb):
    return hub_mats(hub)[LEG[limb][2]][:3, :3].copy()


def hub_foot_minz(hub, limb):
    p = dict(hub)
    p["root_t"] = hub_root(hub)
    return foot_minz({(b, a): p.get(b, (0, 0, 0))[a] for b, a in C.CH}, hub_root(hub), limb)


def hub_head_rot(hub):
    return hub_mats(hub)["hlava"][:3, :3].copy()


def rx(deg):
    return K.rot(0, deg)


def smooth_keys(keys, u):
    """keys: [(u, value)] sorted; smoothstep between neighbours, clamped."""
    if u <= keys[0][0]:
        return keys[0][1]
    for (u0, a), (u1, b) in zip(keys, keys[1:]):
        if u <= u1:
            s = (u - u0) / (u1 - u0) if u1 > u0 else 1.0
            s = s * s * (3 - 2 * s)
            return a + (b - a) * s
    return keys[-1][1]


def set_local_from_world(vals, mats, bone, Rw):
    par = K.HIER[bone][0]
    Rl = mats[par][:3, :3].T @ Rw
    p, r, y = K.world_euler(Rl)
    if K.SIDE[bone] == "L":
        r, y = -r, -y
    vals[(bone, 0)], vals[(bone, 1)], vals[(bone, 2)] = p, r, y


def foot_minz(vals, root, limb):
    return float(K.skin(K.fk(C.pose_dict(vals, root)))[FOOTV[limb], 2].min())


def solve_leg(vals, root, limb, T, Rf, key, roll_range=30.0):
    """Place the toe tip of `limb` at T (world) with the foot's world rotation Rf.
    Solves the thigh (three ways) and the knee for the ankle point, then sets the ankle exactly."""
    st, ho, ch, pr, aj, tj = LEG[limb]
    tipb, tip = C.tips()[limb]
    Rt = K.local_rot(pr, (vals[(pr, 0)], vals[(pr, 1)], vals[(pr, 2)]))
    ankle, toe = K.joint(aj), K.joint(tj)
    Aw = np.asarray(T, float) - Rf @ ((toe - ankle) + Rt @ (tip - toe))
    a0 = np.array([vals[(st, 0)], vals[(ho, 0)], vals[(st, 1)], vals[(st, 2)]])
    start = LEGPREV.get(key, a0)

    def res(a):
        v = dict(vals)
        v[(st, 0)], v[(ho, 0)], v[(st, 1)], v[(st, 2)] = a
        m = K.fk(C.pose_dict(v, root))
        e = K.xf(m, ho, ankle) - Aw
        return [e[1] * 40, e[2] * 40, e[0] * 40, (a[0] - a0[0]) * 0.002, (a[1] - a0[1]) * 0.002, (a[2] - a0[2]) * 0.02, (a[3] - a0[3]) * 0.05]

    lo, hi = [-70.0, -165.0, a0[2] - roll_range - 1e-3, a0[3] - roll_range - 1e-3], \
        [175.0, -8.0, a0[2] + roll_range + 1e-3, a0[3] + roll_range + 1e-3]
    best = None
    if key in LEGPREV and abs(LEGPREV[key][2] - a0[2]) > roll_range:
        start = np.array([start[0], start[1], a0[2], a0[3]])
    for k, s0 in enumerate((start, a0, (a0[0], -90.0, a0[2], a0[3]), (a0[0] + 30, -60.0, a0[2], a0[3]), (40.0, -40.0, a0[2], a0[3]))):
        s0 = np.clip(np.array(s0, float), np.array(lo) + 1e-3, np.array(hi) - 1e-3)
        r = least_squares(res, s0, method="trf", bounds=(lo, hi), max_nfev=300, xtol=1e-10, ftol=1e-10)
        cost = float(np.sum(np.array(res(r.x))[:3] ** 2))
        if best is None or cost < best[0] - 1e-6:
            best = (cost, r)
        if k == 0 and cost < 0.04:
            break
    r = best[1]
    LEGPREV[key] = r.x.copy()
    vals[(st, 0)], vals[(ho, 0)], vals[(st, 1)], vals[(st, 2)] = (float(x) for x in r.x)
    m = K.fk(C.pose_dict(vals, root))
    set_local_from_world(vals, m, ch, Rf)
    m = K.fk(C.pose_dict(vals, root))
    return float(np.linalg.norm(K.xf(m, pr, tip) - np.asarray(T)))


class Leg:
    """A leg track. plants: [(f_from, f_to, (x, y, z))] toe-tip world targets.
    Between plants the toe swings (clipkit swing shapes). Foot orientation: planted =
    Rplant (or rot_fn(f)); swing = Rx(dphi) @ Rplant with dphi from swing_phi keys over
    the swing progress u; heel-off over the last `heel_frames` of a stance."""

    def __init__(self, limb, plants, Rplant, lift=0.05, shape="arc", travel=0.0, swing_phi=((0, 0), (1, 0)),
                 heel=0.0, heel_frames=0, active=None, rot_fn=None, w=None, extra_lift=None):
        self.limb, self.plants, self.Rplant = limb, plants, Rplant
        self.sched = {"plants": plants, "lift": lift, "shape": shape, "travel": travel}
        self.swing_phi, self.heel, self.heel_frames = swing_phi, heel, heel_frames
        self.active, self.rot_fn, self.w = active, rot_fn, w
        self.travel = travel
        self.extra_lift = extra_lift

    def state(self, f, N):
        """('plant', frames to lift) or ('swing', u)."""
        seq = sorted(self.plants, key=lambda q: q[0])
        for (a, b, p) in seq:
            if a <= f <= b:
                return "plant", b - f
            if N and a <= f + N <= b:
                return "plant", b - (f + N)
        prev = nxt = None
        for q in seq:
            if q[1] < f:
                prev = q
        for q in seq:
            if q[0] > f:
                nxt = q
                break
        if N:
            if prev is None:
                q = seq[-1]
                prev = (q[0] - N, q[1] - N, q[2])
            if nxt is None:
                q = seq[0]
                nxt = (q[0] + N, q[1] + N, q[2])
        if prev is None or nxt is None:
            return None, None
        return "swing", (f - prev[1]) / (nxt[0] - prev[1])

    def target(self, f, N):
        if self.active and not self.active(f):
            return None
        T = C.sched_target(self.sched, f, N)
        if T is None and not N:  # one-shot: hold the nearest plant before the first or after the last
            seq = sorted(self.plants, key=lambda q: q[0])
            if f > seq[-1][1]:
                T = seq[-1][2]
            elif f < seq[0][0]:
                T = seq[0][2]
        if T is None:
            return None
        if self.extra_lift:
            T = (T[0], T[1], T[2] + self.extra_lift(f))
        R0 = self.rot_fn(f) if self.rot_fn else self.Rplant
        st, x = self.state(f, N)
        if st == "plant":
            d = 0.0
            if self.heel_frames and x < self.heel_frames:
                d = -self.heel * C.curve("ease", 1 - x / self.heel_frames)
            return np.array(T), rx(d) @ R0
        if st == "swing":
            return np.array(T), rx(smooth_keys(self.swing_phi, x)) @ R0
        return None


class ClipB(C.Clip):
    def __init__(self, *a, legs=(), arms=None, headlock_b=None, post=None, pre=None, floor=True, foot_collide=False, **kw):
        super().__init__(*a, **kw)
        self.foot_collide = foot_collide
        self.legs = list(legs)
        self.arms = arms or {}  # limb -> (sched, weight fn or None)
        self.headlock_b = headlock_b  # f -> None or dict(R=3x3 world, w=weight, z=height or None)
        self.post, self.pre = post, pre
        self.floor = floor

    def frame(self, f, prev=None):
        vals, h, x, y = self.raw(f)
        for (bone, ax, amp, ph, kind, period) in self.waves:
            P = period or self.N
            vals[(bone, ax)] += amp * C.wave(kind, (f - ph) / P)
        for (amp, ph, kind, period) in self.h_waves:
            P = period or self.N
            h += amp * C.wave(kind, (f - ph) / P)
        t = f / self.N
        y += self.travel * t
        x += self.travel_x * t
        root = np.array([x, y, h - K.joint("sacrum")[2]])
        for ev in self.jitter_events():
            fr, bone, ax, amp, fin, hold, fout = ev
            vals[(bone, ax)] += amp * C.pulse(f, fr, fin, hold, fout)
        if self.pre:
            self.pre(f, vals, root)
        N = self.N if self.loop else None
        vals0 = dict(vals)
        vals, ikerr = self._solve(f, dict(vals0), root, N)
        if self.no_sink:
            for _ in range(3):
                P = K.posed(C.pose_dict(vals, root), ground=False)
                zmin = float(P["verts"][self._sink_mask(f, N), 2].min())
                if zmin > -0.001:
                    break
                root = root + np.array([0, 0, -zmin])
                vals, ikerr = self._solve(f, dict(vals0), root, N)
        return vals, root, ikerr

    def _sink_mask(self, f, N):
        if self.foot_collide:  # legs fold on the ground instead of lifting the body
            return ~np.isin(G, list(LEG["RH"][2:4] + LEG["LH"][2:4]))
        skip = set()
        for leg in self.legs:
            if leg.target(f, N) is not None and (not leg.w or leg.w(f) >= 1.0):
                skip |= set(LEG[leg.limb][:4])
        return ~np.isin(G, list(skip)) if skip else np.ones(len(G), bool)

    def _solve(self, f, vals, root, N):
            hl = self.headlock_b(f) if self.headlock_b else None
            if hl and hl.get("z") is not None:
                C.head_lock(vals, root, {"z": hl["z"]}, part="height")
            ikerr = 0.0
            for leg in self.legs:
                tg = leg.target(f, N)
                if tg is None:
                    continue
                T, Rf = tg
                w = leg.w(f) if leg.w else 1.0
                before = dict(vals)
                key = (self.name, leg.limb)
                e = solve_leg(vals, root, leg.limb, T, Rf, key)
                if self.floor:
                    for _ in range(3):
                        z = foot_minz(vals, root, leg.limb)
                        if z > -0.0015:
                            break
                        T = T + np.array([0, 0, -z + 0.001])
                        e = solve_leg(vals, root, leg.limb, T, Rf, key)
                if w < 1.0:
                    for k in vals:
                        vals[k] = before[k] + (vals[k] - before[k]) * w
                else:
                    ikerr = max(ikerr, e)
            if self.foot_collide:
                for limb in ("RH", "LH"):
                    z = foot_minz(vals, root, limb)
                    if z < -0.0005:
                        m = K.fk(C.pose_dict(vals, root))
                        bone, pt = C.tips()[limb]
                        T0 = K.xf(m, bone, pt) + np.array([0, 0, -z + 0.0005])
                        Rf0 = m[LEG[limb][2]][:3, :3].copy()
                        solve_leg(vals, root, limb, T0, Rf0, (self.name, limb, "col"), roll_range=0.5)
                        for _ in range(2):
                            z = foot_minz(vals, root, limb)
                            if z > -0.0015:
                                break
                            T0 = T0 + np.array([0, 0, -z + 0.0005])
                            solve_leg(vals, root, limb, T0, Rf0, (self.name, limb, "col"), roll_range=0.5)
            for limb, (sched, wfn) in self.arms.items():
                tgt = C.sched_target(sched, f, N)
                if tgt is None and not N:
                    seq = sorted(sched["plants"], key=lambda q: q[0])
                    tgt = seq[-1][2] if f > seq[-1][1] else (seq[0][2] if f < seq[0][0] else None)
                if tgt is None:
                    continue
                w = wfn(f) if wfn else 1.0
                if w <= 0:
                    continue
                before = dict(vals)
                e = C.solve_limb(vals, root, limb, np.array(tgt), key=(self.name, limb))
                if w < 1.0:
                    for k in vals:
                        vals[k] = before[k] + (vals[k] - before[k]) * w
                else:
                    ikerr = max(ikerr, e)
            if hl and hl.get("R") is not None and hl.get("w", 1.0) > 0:
                m = K.fk(C.pose_dict(vals, root))
                before = tuple(vals[("hlava", a)] for a in range(3))
                set_local_from_world(vals, m, "hlava", hl["R"])
                w = hl.get("w", 1.0)
                for a in range(3):
                    vals[("hlava", a)] = before[a] + (vals[("hlava", a)] - before[a]) * w
            if self.post:
                self.post(f, vals, root)
            return vals, ikerr


def expand(clip):
    for k in [k for k in LEGPREV if k[0] == clip.name]:
        del LEGPREV[k]
    for k in [k for k in C.IKPREV if k[0] == clip.name]:
        del C.IKPREV[k]
    if clip.loop and (clip.legs or clip.arms):  # warm-up so the seam starts on the same branch
        for f in range(clip.last_frame() + 1):
            clip.frame(f)
    return [clip.frame(f) for f in range(clip.last_frame() + 1)]


_orig_swing_shape = C.swing_shape


def _swing_shape(shape, u):
    """Extra swing shapes for B's gaits (patched into clipkit in this process only)."""
    if shape == "run":  # heel kicks up behind early, comes through low, reaches and plants
        if u < 0.3:
            hz = C.curve("out", u / 0.3)
        elif u < 0.6:
            hz = 1 - 0.65 * C.curve("ease", (u - 0.3) / 0.3)
        else:
            hz = 0.35 * (1 - C.curve("ease", (u - 0.6) / 0.4))
        return hz, C.curve("ease", u)
    if shape == "heron2":  # knee drawn up and forward, the foot hangs in front, then stabs down
        if u < 0.4:
            return C.curve("ease", u / 0.4), 0.35 * C.curve("ease", u / 0.4)
        if u < 0.68:
            return 1.0, 0.35 + 0.15 * (u - 0.4) / 0.28
        v = (u - 0.68) / 0.32
        return 1 - C.curve("ease", v), 0.5 + 0.5 * C.curve("ease", v)
    return _orig_swing_shape(shape, u)


C.swing_shape = _swing_shape

CLIPS = {}


def add(c):
    CLIPS[c.name] = c
    return c


def ramp(f, a, b):
    """0 before a, 1 after b, smooth between."""
    if f <= a:
        return 0.0
    if f >= b:
        return 1.0
    return C.curve("ease", (f - a) / (b - a))


def gait_legs(hub, N, travel, spec):
    """Leg tracks for a looped gait. spec: {limb: dict(td, S, lift, shape, reach, swing_phi, heel, heel_frames)}."""
    T = PZ.hub_tips(hub)
    out = []
    for limb, L in spec.items():
        td, S = L["td"], L["S"]
        base = T[limb]
        ytd = travel * td / N + base[1] + travel * S / (2 * N) + L.get("reach", 0.0)
        x = base[0] + L.get("lat", 0.0)
        zf = hub_foot_minz(hub, limb)
        out.append(Leg(limb, [(td, td + S, (x, ytd, base[2] - zf))], hub_foot_rot(hub, limb),
                       lift=L.get("lift", 0.05), shape=L.get("shape", "arc"), travel=travel,
                       swing_phi=L.get("swing_phi", ((0, 0), (1, 0))), heel=L.get("heel", 0.0),
                       heel_frames=L.get("heel_frames", 0)))
    return out


# ============================================================ chupa_idle_twitch (120, loop, step 0)
R_HEAD_CROUCH = hub_head_rot(CROUCH)


def _idle_post(f, vals, root):
    # body shudder f58..69: spine roll tremor at 7.5 Hz, the head held dead still in the world
    if 58 <= f <= 69:
        env = math.sin(math.pi * (f - 58) / 11)
        s = math.sin(2 * math.pi * (f - 58) / 4.0)
        vals[("zebra", 1)] += 3.0 * env * s
        vals[("hrudnik", 1)] += 2.2 * env * s
        vals[("lrameno", 1)] += -2.0 * env * s
        m = K.fk(C.pose_dict(vals, root))
        set_local_from_world(vals, m, "hlava", R_HEAD_CROUCH)


add(ClipB("chupa_idle_twitch", 120, True, CROUCH, [
    (0, {}, "lin", "I0 upright neutral: dead still, no breathing"),
    (10, {}, "lin", ""),
    (12, {"krk": (45, 0, 18), "hlava": (25, HEAD_ROLL, 22)}, "hold", "I1 head snaps 40 deg left"),
    (19, {"krk": (45, 0, 18), "hlava": (25, HEAD_ROLL, 22)}, "lin", ""),
    (21, {"krk": (45, 0, 21), "hlava": (25, HEAD_ROLL + 3, 26)}, "hold", "I1b a second, smaller tick further left"),
    (30, {"krk": (45, 0, 21), "hlava": (25, HEAD_ROLL + 3, 26)}, "lin", ""),
    (33, {}, "lin", "snaps back"),
    (72, {}, "ease", ""),
    (92, {"krk": (45, 16, 4), "hlava": (27, 42, 10)}, "hold", "I2 slow tilt, far past human"),
    (98, {"krk": (45, 16, 4), "hlava": (27, 42, 10)}, "lin", ""),
    (100, {"krk": (45, 18, 4), "hlava": (27, 47, 12)}, "hold", "I2b ratchets one notch further"),
    (104, {"krk": (45, 18, 4), "hlava": (27, 47, 12)}, "lin", ""),
    (107, {}, "lin", "snaps upright"),
    (120, {}, "lin", ""),
], events=[(44, "pruka", 0, -13.0, 1, 0, 3), (111, "lrameno", 1, -12.0, 1, 0, 5), (40, "lruka", 0, -9.0, 1, 1, 2)],
    post=_idle_post, sheet=[0, 12, 21, 62, 92, 100, 111]))


# ============================================================ chupa_stalk_crouch (48, loop, Z -1.40)
ST_N, ST_T = 48, 1.40


def _stalk_head(f):
    # bird head: orientation locked, height locked; yaw ratchets in 2-frame ticks
    yaw = smooth_keys([(0, 0), (8, 0), (10, 7), (22, 7), (24, 7), (30, 7), (32, -5), (42, -5), (45, 0), (48, 0)], f)
    return {"R": K.rot(2, yaw) @ R_HEAD_CROUCH, "z": PZ.hub_tips(CROUCH)["head"][2], "w": 1.0}


HERON = ((0, -12), (0.4, -38), (0.68, -42), (0.9, -10), (1.0, 0))
add(ClipB("chupa_stalk_crouch", ST_N, True, CROUCH, [(0, {}, "lin", "K0 right foot plants"), (ST_N, {}, "lin", "")],
    travel=ST_T,
    waves=[("bricho", 1, 5, 0, "sin", None), ("lbiceps", 0, 8, 24, "sin", None), ("pbiceps", 0, 4.8, 3, "sin", None),
           ("lloket", 0, 6, 28, "sin", None)],
    h_waves=[(0.01, 0, "sin", 24)],
    legs=gait_legs(CROUCH, ST_N, ST_T, {
        "RH": dict(td=0, S=34, lift=0.22, shape="heron2", swing_phi=HERON, heel=14, heel_frames=6),
        "LH": dict(td=24, S=34, lift=0.12, shape="heron2", reach=-0.03, swing_phi=HERON, heel=10, heel_frames=6)}),
    headlock_b=_stalk_head,
    sheet=[0, 6, 14, 24, 30, 38]))


# ============================================================ stalk turns (30, loop, step 0)
def stalk_turn(side):
    s = 1 if side == "l" else -1
    T = PZ.hub_tips(CROUCH)
    legs = [Leg("RH", [(0, 18, (T["RH"][0], T["RH"][1], 0.0))], hub_foot_rot(CROUCH, "RH"), lift=0.14, shape="heron",
                swing_phi=((0, -10), (0.3, -38), (0.7, -40), (0.9, -8), (1, 0))),
            Leg("LH", [(15, 33, (T["LH"][0], T["LH"][1], 0.0))], hub_foot_rot(CROUCH, "LH"), lift=0.10, shape="heron",
                swing_phi=((0, -8), (0.3, -30), (0.7, -32), (0.9, -6), (1, 0)))]
    base = merge(CROUCH, {"zebra": (-18, 0, 5 * s), "hrudnik": (-16, 0, 10 * s), "krk": (45, 0, 15 * s)})

    def head(f):
        yaw = smooth_keys([(0, 35), (5, 35), (7, 41), (20, 41), (22, 35), (30, 35)], f)
        return {"R": K.rot(2, yaw * s) @ R_HEAD_CROUCH, "z": T["head"][2], "w": 1.0}
    return add(ClipB(f"chupa_stalk_crouch_turn{side}", 30, True, base,
                     [(0, {}, "lin", "Q0 head and chest lead, right foot plants"), (30, {}, "lin", "")],
                     waves=[("bricho", 2, 5 * s, 0, "abs", 15)], legs=legs, headlock_b=head,
                     sheet=[0, 6, 9, 15, 24]))


stalk_turn("l")
stalk_turn("r")

# ============================================================ chupa_lope (22, loop, Z -3.0)
LOPE = PZ.LOPE
LP_N, LP_T = 22, 3.0
R_HEAD_LOPE = hub_head_rot(LOPE)
add(ClipB("chupa_lope", LP_N, True, LOPE, [(0, {}, "lin", "L0 right foot plants"), (LP_N, {}, "lin", "")],
    travel=LP_T,
    waves=[("pbiceps", 0, 21, 3, "cos", None), ("lbiceps", 0, 35, 11, "cos", None),
           ("bricho", 2, 7, 0, "cos", None)],
    h_waves=[(0.05, 2, "sin", 11)],
    legs=gait_legs(LOPE, LP_N, LP_T, {
        "RH": dict(td=0, S=7, lift=0.30, shape="run", reach=-0.06, swing_phi=((0, -26), (0.3, -55), (0.6, -15), (0.85, 6), (1, 0)),
                   heel=26, heel_frames=3),
        "LH": dict(td=11, S=7, lift=0.22, shape="run", reach=-0.10, swing_phi=((0, -22), (0.3, -45), (0.6, -12), (0.85, 6), (1, 0)),
                   heel=22, heel_frames=3)}),
    headlock_b=lambda f: {"R": R_HEAD_LOPE, "z": PZ.hub_tips(LOPE)["head"][2] + 0.04, "w": 1.0},
    sheet=[0, 3, 5, 8, 11, 16]))

# ============================================================ chupa_sprint_rush (14, loop, Z -3.6)
RUSH = PZ.RUSH
RU_N, RU_T = 14, 3.6
R_HEAD_RUSH = hub_head_rot(UP)
add(ClipB("chupa_sprint_rush", RU_N, True, RUSH, [(0, {}, "lin", "R0 right foot plants"), (RU_N, {}, "lin", "")],
    travel=RU_T,
    waves=[("bricho", 2, 6, 0, "cos", None), ("bricho", 1, 4, 0, "cos", None),
           ("pbiceps", 0, 4, 2, "cos", 7), ("lbiceps", 0, 5, 5, "cos", 7)],
    h_waves=[(0.03, 2, "sin", 7)],
    legs=gait_legs(RUSH, RU_N, RU_T, {
        "RH": dict(td=0, S=4, lift=0.38, shape="run", reach=0.12, swing_phi=((0, -32), (0.3, -62), (0.6, -15), (0.85, 6), (1, 0)),
                   heel=32, heel_frames=3),
        "LH": dict(td=7, S=4, lift=0.28, shape="run", reach=0.13, swing_phi=((0, -28), (0.3, -52), (0.6, -12), (0.85, 6), (1, 0)),
                   heel=28, heel_frames=3)}),
    headlock_b=lambda f: {"R": R_HEAD_RUSH, "z": PZ.hub_tips(RUSH)["head"][2], "w": 1.0},
    jitter=[dict(seed=7302, bones=["pruka", "lruka", "ploket", "lloket"], axes=(0, 2), amp=(3, 6), every=(1, 3), fin=(0, 0),
                 hold=(0, 1), fout=(0, 1))],
    sheet=[0, 2, 4, 7, 9, 11]))

# ============================================================ chupa_lunge_strike (0..21, one-shot, Z -1.5)
_TC = PZ.hub_tips(CROUCH)
RF_CR, RL_CR = hub_foot_rot(CROUCH, "RH"), hub_foot_rot(CROUCH, "LH")
LUNGE_LEGS = [
    Leg("RH", [(0, 2, (_TC["RH"][0], _TC["RH"][1], 0.0)), (9, 21, (_TC["RH"][0], _TC["RH"][1] + 0.95, 0.0))], RF_CR,
        lift=0.14, swing_phi=((0, -30), (0.4, -45), (0.8, 5), (1, 0)), heel=20, heel_frames=2),
    Leg("LH", [(0, 6, (_TC["LH"][0], _TC["LH"][1], 0.0)), (15, 21, (_TC["LH"][0], _TC["LH"][1] + 1.42, 0.0))], RL_CR,
        lift=0.12, swing_phi=((0, -38), (0.4, -50), (0.8, 5), (1, 0)), heel=32, heel_frames=4),
]


def _lunge_head(f):
    # the eye stays on him through the leap, then the head is thrown into the bite
    return {"R": R_HEAD_CROUCH, "w": 1.0 - ramp(f, 14, 19)}


add(ClipB("chupa_lunge_strike", 21, False, CROUCH, [
    (0, {}, "lin", "Ls0 hunched stand"),
    (3, {"bricho": (-35, 0, 0), "krk": (40, 0, 0), "h": 0.86, "y": 0.18}, "lin", "Ls1 springs forward, no wind-up"),
    (6, {"bricho": (-33, 0, -6), "zebra": (-16, 0, -5), "hrudnik": (-12, 0, -5), "krk": (37, 0, 0),
         "pbiceps": (130, -10, -12), "ploket": (25, 0, 0), "pruka": (-20, 0, 0), "lbiceps": (78, -22, 0), "lloket": (30, 0, 0),
         "h": 0.92, "y": 0.45}, "lin", "Ls1b right arm rising"),
    (9, {"bricho": (-30, 0, -10), "zebra": (-15, 0, -8), "hrudnik": (-10, 0, -8), "krk": (35, 0, 0), "pbiceps": (170, -10, -20),
         "ploket": (30, 0, 0), "pruka": (-35, 0, 0), "lbiceps": (80, -30, 0), "lloket": (40, 0, 0), "h": 0.95, "y": 0.78}, "lin",
     "Ls2 right claws overhead, mid-lunge"),
    (15, {"bricho": (-40, 0, 4), "zebra": (-15, 0, 4), "hrudnik": (-10, 0, 4), "krk": (40, 0, 0), "pbiceps": (135, 0, -12),
          "ploket": (28, 0, 0), "pruka": (-25, 0, 0), "lbiceps": (95, -25, 0), "lloket": (30, 0, 0), "h": 0.93, "y": 1.22}, "in",
     "Ls3 reaching, rake starting down"),
    (18, {"bricho": (-42.4, 0, 7.2), "zebra": (-15, 0, 6.4), "hrudnik": (-10, 0, 6.4), "krk": (46, 0, 0), "hlava": (15, HEAD_ROLL, 0),
          "pbiceps": (97, 10, 11), "ploket": (25, 0, 0), "pruka": (-5, 0, 0),
          "lbiceps": (85, -23, 0), "lloket": (38, 0, 0), "lruka": (7, 0, 0), "h": 0.918, "y": 1.33}, "lin",
     "Ls3b the rake accelerating down"),
    (21, {"bricho": (-45, 0, 12), "zebra": (-15, 0, 10), "hrudnik": (-10, 0, 10), "krk": (55, 0, 0), "hlava": (-5, HEAD_ROLL, 0),
          "pbiceps": (40, 25, 40), "ploket": (20, 0, 0), "pruka": (25, 0, 0),
          "lbiceps": (70, -20, 0), "lloket": (50, 0, 0), "lruka": (10, 0, 0), "h": 0.90, "y": 1.50}, "lin",
     "Ls4 HIT = last frame: right rake across his chest, jaws forward; ends extended"),
], legs=LUNGE_LEGS, headlock_b=_lunge_head,
    sheet=[0, 3, 6, 9, 15, 18, 21]))


# ============================================================ chupa_recoil (0..27, one-shot, Z +1.5)
TPR = PZ.hub_tips(PRONE)
RF_PR, RL_PR = hub_foot_rot(PRONE, "RH"), hub_foot_rot(PRONE, "LH")


def _slerp_rot(Ra, Rb, s):
    from scipy.spatial.transform import Rotation as Ro, Slerp
    rr = Ro.from_matrix([Ra, Rb])
    return Slerp([0, 1], rr)([s]).as_matrix()[0]


def _rec_rot(Rp, Rc):
    return lambda f: _slerp_rot(Rp, Rc, ramp(f, 20, 26))


def _rec_hind(limb, Rp, Rc):
    x = _TC[limb][0]
    yland = TPR[limb][1] - 1.15
    yend = _TC[limb][1] - 1.50
    # lands at f11, skids with the body to f16 (a slide on purpose), then planted to the end
    yskid = TPR[limb][1] - 1.45
    # lands at f11, skids with the body to f16, holds through the coil, then a short hop forward under the
    # rising body (feet land where the hunched stand wants them)
    return Leg(limb, [(8, 8, (TPR[limb][0], yland + 0.12, 0.10)), (11, 11, (TPR[limb][0], yland, 0.0)),
                      (16, 21, (TPR[limb][0], yskid, 0.0)), (24, 27, (x, yend, 0.0))],
               Rp, lift=0.0, shape="arc",
               rot_fn=_rec_rot(Rp, Rc), w=lambda f: ramp(f, 8, 11),
               extra_lift=lambda f: 0.07 * math.sin(math.pi * (f - 21) / 3) if 21 < f < 24 else 0.0)


def _rec_fore(limb):
    p = TPR[limb]
    # claws land at f11, furrow 0.30 m with the body to f16, held to f20, then let go
    return ({"plants": [(8, 8, (p[0], p[1] - 1.0, p[2] + 0.15)), (11, 11, (p[0], p[1] - 1.15, p[2])),
                        (16, 20, (p[0], p[1] - 1.45, p[2]))], "lift": 0.0, "shape": "arc"},
            lambda f: ramp(f, 8, 11) * (1 - ramp(f, 20, 24)))


def _rec_head(f):
    return {"R": R_HEAD_CROUCH, "w": ramp(f, 2, 5)}


add(ClipB("chupa_recoil", 27, False, CROUCH, [
    (0, {}, "lin", "Rc0 any pose, blended in fast (hunched stand shown)"),
    (2, {"bricho": (-12, -6, 8), "zebra": (2, 0, 0), "hrudnik": (4, 0, 0), "krk": (10, 0, 0), "hlava": (-25, -15, 20),
         "pbiceps": (30, -62, 0), "lbiceps": (20, -70, 0), "ploket": (14, 0, 0), "lloket": (22, 0, 0), "h": 0.95, "y": -0.15}, "lin",
     "Rc1 struck: head whipped away, arms thrown wide"),
    (5, {"bricho": (-5, -4, 4), "zebra": (2, 0, 0), "hrudnik": (0, 0, 0), "krk": (20, 0, 0), "hlava": (5, HEAD_ROLL, 0),
         "pbiceps": (25, -88, 0), "lbiceps": (10, -95, 0), "ploket": (25, 0, 0), "lloket": (35, 0, 0), "pstehno": (60, 0, -20), "pholen": (-90, 0, 0),
         "h": 1.10, "y": -0.60}, "out", "Rc2 airborne backward, head already back on him, arms spread like a spider"),
    (11, full(merge(PRONE, {"h": 0.55, "y": -1.15, "krk": (60, 0, 0)})), "out", "Rc3 lands on all fours"),
    (16, full(merge(PRONE, {"h": 0.46, "y": -1.45})), "ease", "Rc4 skid ends, claws furrowing"),
    (20, full(merge(PRONE, {"h": 0.40, "y": -1.50, "prameno": (0, -25, 0), "lrameno": (0, -35, 0), "bricho": (-66, 0, 0)})), "lin",
     "Rc5 coil: shoulders up, head dead still"),
    (27, full(merge(CROUCH, {"y": -1.50})), "lin", "Rc6 snaps up into the hunched stand, ready to come again"),
], legs=[_rec_hind("RH", RF_PR, RF_CR), _rec_hind("LH", RL_PR, RL_CR)],
    arms={"RF": _rec_fore("RF"), "LF": _rec_fore("LF")}, headlock_b=_rec_head, no_sink=True,
    sheet=[0, 2, 5, 11, 16, 20, 23, 27]))


# ============================================================ chupa_feed (90, loop, step 0)
def _Y(k, y, c=0, h=-14, r=0):
    return {"krk": (k, r, c), "hlava": (-10 if k < 80 else 40, HEAD_ROLL, y), "hrudnik": (h, 0, 0)}


_TPIN = PZ.hub_tips(PIN)


def _pin_arm(limb):
    p = _TPIN[limb]
    return ({"plants": [(0, 90, tuple(p))], "lift": 0.0}, None)


add(ClipB("chupa_feed", 90, True, PIN, [
    (0, {}, "lin", "Fd0 pin, snout at his neck (= pounce last frame)"),
    (2, {}, "lin", ""),
    (4, _Y(50, 20, r=-8), "hold", "Fd1 yank 1, tearing twist"),
    (5, _Y(50, 20, r=-8), "ease", ""),
    (9, {}, "lin", ""),
    (11, {}, "lin", ""),
    (13, _Y(48, -18, h=-15, r=10), "hold", "yank 2"),
    (14, _Y(48, -18, h=-15, r=10), "ease", ""),
    (18, {}, "lin", ""),
    (19, {}, "lin", ""),
    (21, _Y(55, 25, h=-13, r=-6), "hold", "yank 3, the hardest"),
    (23, _Y(55, 25, h=-13, r=-6), "ease", ""),
    (27, {}, "lin", "Fd2 swallowing (pops on chest and neck)"),
    (44, {}, "lin", "dead still"),
    (48, _Y(95, 25, 30), "hold", "Fd3 head snaps up, looks left"),
    (53, _Y(95, 25, 30), "lin", ""),
    (55, _Y(95, 5, 5), "hold", "scan ratchet"),
    (59, _Y(95, 5, 5), "lin", ""),
    (61, _Y(95, -20, -20), "hold", "Fd4 looks right, holds (the look at the camera)"),
    (73, _Y(95, -20, -20), "in", ""),
    (80, {}, "lin", "Fd5 drops back to the body"),
    (81, {}, "lin", ""),
    (83, _Y(52, 15, r=-6), "hold", "yank 4"),
    (84, _Y(52, 15, r=-6), "ease", ""),
    (88, {}, "lin", ""),
    (90, {}, "lin", ""),
], jitter=[dict(seed=5520, bones=["hrudnik", "krk"], axes=(0, 1), amp=(1.5, 3), every=(1, 2), fin=(0, 0), hold=(0, 1),
                fout=(0, 1), start=27, end=36)],
    events=[(5, "pruka", 0, 10.0, 1, 2, 3), (22, "lruka", 0, 9.0, 1, 2, 3)],
    arms={"RF": _pin_arm("RF"), "LF": _pin_arm("LF")},
    sheet=[0, 4, 13, 21, 44, 48, 61, 80]))


# ============================================================ chupa_die (0..42, one-shot, Z -0.8)
NAMED_CURL = {"bricho": (-35, 88, -30), "zebra": (-15, 6, -10), "hrudnik": (-15, 4, -5), "krk": (70, 10, 0), "hlava": (35, 6, 0),
              "pstehno": (110, 0, -10), "pholen": (-145, 0, 0), "pchodidlo": (40, 0, 0),
              "lstehno": (115, 0, -15), "lholen": (-145, 0, 0), "lchodidlo": (40, 0, 0),
              "pbiceps": (60, 20, 30), "ploket": (140, 0, 0), "pruka": (40, 0, 0),
              "lbiceps": (70, 15, 25), "lloket": (140, 0, 0), "lruka": (40, 0, 0), "y": 0.8, "x": 0.0, "h": "ground"}


def lie_on_side(pose):
    """Fold the right arm and leg so that the trunk itself lies on the ground, not a claw or a toe.
    Changes the angles as little as it can; the trunk's own pose stays."""
    dof = [("prameno", 1), ("pbiceps", 0), ("pbiceps", 1), ("pbiceps", 2), ("ploket", 0), ("ploket", 2), ("pruka", 0),
           ("pstehno", 0), ("pstehno", 1), ("pstehno", 2), ("pholen", 0), ("pchodidlo", 0)]
    full_pose = merge(CROUCH, {k: v for k, v in pose.items() if k in K.BONES})
    a0 = np.array([full_pose.get(b, (0, 0, 0))[x] for b, x in dof], float)
    trunk = np.isin(G, ["hrudnik", "pbiceps", "pzadek", "zebra", "bricho"])
    limbs = [np.isin(G, [b]) for b in ("ploket", "pruka", "pstehno", "pholen", "pchodidlo", "pprsty", "lruka", "lprsty", "hlava")]
    limits = {("pholen", 0): (-160, -5), ("ploket", 0): (0, 150), ("pruka", 0): (-60, 75), ("pchodidlo", 0): (-50, 60)}

    def bent(x):
        p = {b: list(full_pose.get(b, (0, 0, 0))) for b in K.BONES}
        for (b, ax), v in zip(dof, x):
            p[b][ax] = float(v)
        return {b: tuple(v) for b, v in p.items()}

    def miss(x):
        z = K.skin(K.fk(dict(bent(x), root_t=np.zeros(3))))[:, 2]
        low = z[trunk].min()
        return np.concatenate([[min(0.0, z[i].min() - low - 0.004) * 60 for i in limbs], (x - a0) * 0.006])

    lo = np.array([limits.get(d, (-400, 400))[0] for d in dof], float)
    hi = np.array([limits.get(d, (-400, 400))[1] for d in dof], float)
    r = least_squares(miss, np.clip(a0, lo + 0.1, hi - 0.1), bounds=(lo, hi), diff_step=1e-3)
    p = bent(r.x)
    return dict(pose, **{b: tuple(round(v, 1) for v in p[b]) for b in {d[0] for d in dof}})


NAMED_CURL = lie_on_side(NAMED_CURL)
C.NAMED["CURL_B"] = NAMED_CURL
_D6 = {"bricho": (-30, 20, -15), "zebra": (-5, 8, -10), "hrudnik": (-5, 5, -10), "krk": (-10, 0, 0), "hlava": (-25, 20, 0),
       "lstehno": (90, 0, 0), "lholen": (-130, 0, 0), "pstehno": (60, 0, 0), "pholen": (-80, 0, 0),
       "pbiceps": (70, -50, 0), "ploket": (30, 0, 0), "lbiceps": (60, -40, 0), "h": 0.60, "y": 0.15}
_D11 = {"bricho": (-45, 70, -30), "zebra": (-5, 10, -10), "hrudnik": (-5, 5, -5), "krk": (10, 10, 0), "hlava": (-10, 10, 0),
        "lstehno": (80, 0, 20), "lholen": (-80, 0, 0), "pstehno": (90, 0, 20), "pholen": (-110, 0, 0),
        "pbiceps": (90, -30, 0), "lbiceps": (100, -20, 0), "h": 0.38, "y": 0.55}


def _mix(a, b, u):
    out = {}
    for k in set(a) | set(b):
        va, vb = a.get(k, CROUCH.get(k)), b.get(k, CROUCH.get(k))
        if isinstance(va, tuple):
            out[k] = tuple(x + (y - x) * u for x, y in zip(va, vb))
        else:
            out[k] = va + (vb - va) * u
    return out


C.NAMED["DIE9"] = dict(_mix(_D6, _D11, 0.36), pstehno=(75, 0, 10), pholen=(-125, 0, 0), lstehno=(95, 0, 5), lholen=(-115, 0, 0),
                      pbiceps=(100, -40, 0), ploket=(25, 0, 0), lbiceps=(90, -30, 0))
DIE_LEGS = [
    Leg("RH", [(0, 7, (_TC["RH"][0], _TC["RH"][1], 0.0))], RF_CR, active=lambda f: f <= 7),
    Leg("LH", [(0, 7, (_TC["LH"][0], _TC["LH"][1], 0.0))], RL_CR, active=lambda f: f <= 7),
]
add(ClipB("chupa_die", 42, False, CROUCH, [
    (0, {}, "lin", "D0 hunched stand (also blended from all-fours poses)"),
    (2, {"bricho": (-16, 0, 0), "zebra": (2, 0, 0), "hrudnik": (2, 0, 0), "krk": (-5, 0, 0), "hlava": (-30, 0, 0),
         "pbiceps": (62, -62, 0), "lbiceps": (40, -68, 0), "ploket": (10, 0, 0), "lloket": (15, 0, 0), "h": 0.92, "y": -0.05}, "lin",
     "D1 hit: head whips back, arms fling"),
    (6, {"bricho": (-30, 20, -15), "zebra": (-5, 8, -10), "hrudnik": (-5, 5, -10), "krk": (-10, 0, 0), "hlava": (-25, 20, 0),
         "lstehno": (90, 0, 0), "lholen": (-130, 0, 0), "pstehno": (60, 0, 0), "pholen": (-80, 0, 0),
         "pbiceps": (70, -50, 0), "ploket": (30, 0, 0), "lbiceps": (60, -40, 0), "h": 0.60, "y": 0.15}, "in",
     "D2 left knee goes, twisting to its right"),
    (9, "DIE9", "lin", "D2b falling, legs folding under"),
    (11, {"bricho": (-45, 70, -30), "zebra": (-5, 10, -10), "hrudnik": (-5, 5, -5), "krk": (10, 10, 0), "hlava": (-10, 10, 0),
          "lstehno": (80, 0, 20), "lholen": (-80, 0, 0), "pstehno": (90, 0, 20), "pholen": (-110, 0, 0),
          "pbiceps": (90, -30, 0), "lbiceps": (100, -20, 0), "h": 0.38, "y": 0.55}, "in", "D3 pitching forward onto its right side"),
    (13, lie_on_side({"bricho": (-35, 88, -30), "zebra": (-5, 6, -10), "hrudnik": (-5, 4, -5), "krk": (20, 8, 0), "hlava": (-10, 6, 0),
          "lstehno": (70, 0, 0), "lholen": (-100, 0, 0), "pstehno": (60, 0, -15), "pholen": (-145, 0, 0),
          "pbiceps": (100, -20, 0), "lbiceps": (90, -30, 0), "h": "ground", "y": 0.75}), "out", "D4 impact"),
    (15, lie_on_side({"bricho": (-35, 84, -30), "zebra": (-5, 6, -10), "hrudnik": (-5, 4, -5), "krk": (20, 8, 0), "hlava": (-10, 6, 0),
          "lstehno": (70, 0, 0), "lholen": (-100, 0, 0), "pstehno": (60, 0, -15), "pholen": (-145, 0, 0),
          "pbiceps": (100, -20, 0), "lbiceps": (90, -30, 0), "h": "ground+0.03", "y": 0.8}), "in", "bounce"),
    (24, "CURL_B", "lin", "D5 curled like a dead spider, head arched back"),
    (28, "CURL_B", "lin", ""),
    (30, ("CURL_B", {"lstehno": (75, 0, 0), "lholen": (-90, 0, 0)}), "lin", "D6 late kick (left leg)"),
    (34, "CURL_B", "lin", ""),
    (36, "CURL_B", "lin", ""),
    (38, ("CURL_B", {"pruka": (0, 0, 0)}), "lin", "D7 claw flick"),
    (41, "CURL_B", "lin", ""),
    (42, "CURL_B", "lin", "D8 dead = chupa_dead"),
], legs=DIE_LEGS, no_sink=True, foot_collide=True,
    sheet=[0, 2, 6, 9, 11, 13, 24, 30, 42]))


def _die_leg_keys():
    """Second pass: the legs leave the ground from exactly where the planted IK had them at f7,
    and fold toward the fallen pose (f13) in local angles, so the release cannot pop."""
    clip = CLIPS["chupa_die"]
    fr = expand(clip)
    v7 = fr[7][0]
    legb = ["pstehno", "pholen", "pchodidlo", "lstehno", "lholen", "lchodidlo"]
    k13 = clip.key_pose([k[0] for k in clip.keys].index(13))
    l7 = {b: tuple(v7[(b, a)] for a in range(3)) for b in legb}
    keys = []
    for (f, over, interp, label) in clip.keys:
        if f in (9, 11):
            over = dict(clip.key_pose([k[0] for k in clip.keys].index(f)))
            over.pop("_full", None)
            u = (f - 7) / 6.0
            for b in legb:
                over[b] = tuple(a + (c - a) * u for a, c in zip(l7[b], k13.get(b, (0, 0, 0))))
            over = full(over)
        keys.append((f, over, interp, label))
        if f == 6:
            k7 = dict(_mix(_D6, C.NAMED["DIE9"], 1 / 3.0))
            k7.update(l7)
            keys.append((7, full(merge(CROUCH, k7)), "lin", "D2a feet leave the ground"))
    clip.keys = keys
    clip._kp = {}
    clip.legs = [Leg(l.limb, l.plants, l.Rplant, active=lambda f: f <= 6) for l in clip.legs]


_die_leg_keys()
