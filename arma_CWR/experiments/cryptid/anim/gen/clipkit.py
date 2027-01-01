"""Clip evaluation: keys, curves, waves, step schedules (IK),
head lock and seeded jitter, expanded to every frame at 30 fps.

All angles: (pitch, roll, yaw) degrees, see chupa_fk.py for the convention.
"""
import math, random
import numpy as np
from scipy.optimize import least_squares
import chupa_fk as K

FPS = 30
NAMED = {}


def full(d):
    d = dict(d); d["_full"] = True
    return d
CH = [(b, a) for b in K.BONES for a in range(3)]


# ---------------------------------------------------------------- curves
def curve(kind, u):
    u = min(1.0, max(0.0, u))
    if kind == "lin":
        return u
    if kind == "ease":
        return u * u * (3 - 2 * u)
    if kind == "in":
        return u * u
    if kind == "out":
        return 1 - (1 - u) ** 2
    if kind == "out3":
        return 1 - (1 - u) ** 3
    if kind == "hold":
        return 0.0 if u < 1 else 1.0
    raise ValueError(kind)


def merge(base, over):
    p = {k: tuple(v) if isinstance(v, (list, tuple)) else v for k, v in base.items()}
    for k, v in over.items():
        if isinstance(v, dict):  # partial: {"p": .., "r": .., "y": ..}
            cur = list(p.get(k, (0, 0, 0)))
            for i, ax in enumerate("pry"):
                if ax in v:
                    cur[i] = v[ax]
            p[k] = tuple(cur)
        else:
            p[k] = v
    return p


def sym(d):
    d = dict(d)
    for b in list(d):
        if b in K.MIRROR and K.MIRROR[b] not in d:
            d[K.MIRROR[b]] = d[b]
    return d


# ---------------------------------------------------------------- tips
LM = None


def tips():
    global LM
    if LM is None:
        lm = K.landmarks()
        LM = {"RF": ("pruka", lm["claw_R"]), "LF": ("lruka", lm["claw_L"]),
              "RH": ("pprsty", lm["toe_R"]), "LH": ("lprsty", lm["toe_L"])}
    return LM


IKCH = {"RF": ["pbiceps", "ploket", "pruka"], "LF": ["lbiceps", "lloket", "lruka"],
        "RH": ["pstehno", "pholen", "pchodidlo"], "LH": ["lstehno", "lholen", "lchodidlo"]}


def pose_dict(vals, root):
    p = {b: (vals[(b, 0)], vals[(b, 1)], vals[(b, 2)]) for b in K.BONES}
    p["root_t"] = root
    return p


def tip_world(mats, limb):
    bone, pt = tips()[limb]
    return K.xf(mats, bone, pt)


IKDOF = {"F": [(0, 0), (0, 1), (1, 0), (2, 0)],   # biceps pitch+roll, elbow pitch, wrist pitch
         "H": [(0, 0), (0, 2), (1, 0), (2, 0)]}   # thigh pitch+yaw, knee pitch, ankle pitch
IKPREV = {}


def solve_limb(vals, root, limb, target, w_lat=1.0, key=None, dof=None):
    """Adjust the limb's bones so the limb tip hits target (world). Warm-started from the
    previous solved frame of the same clip and limb (key) for continuity."""
    bones = IKCH[limb]
    dof = dof or [(bones[i], ax) for i, ax in IKDOF[limb[1]]]
    a0 = np.array([vals[c] for c in dof], float)
    start = a0 + IKPREV.get(key, 0.0)

    def res(a):
        v = dict(vals)
        for c, x in zip(dof, a):
            v[c] = x
        m = K.fk(pose_dict(v, root))
        e = tip_world(m, limb) - target
        return np.concatenate([[e[1] * 40, e[2] * 40, e[0] * 40 * w_lat], (a - a0) * 0.012])

    lo, hi = a0 - 75, a0 + 75
    start = np.clip(start, lo + 1e-3, hi - 1e-3)
    r = least_squares(res, start, method="trf", bounds=(lo, hi), max_nfev=600)
    IKPREV[key] = r.x - a0
    for c, x in zip(dof, r.x):
        vals[c] = float(x)
    m = K.fk(pose_dict(vals, root))
    return float(np.linalg.norm(tip_world(m, limb) - target))


# ---------------------------------------------------------------- clip
class Clip:
    def __init__(self, name, frames, loop, base, keys, travel=0.0, travel_x=0.0, waves=(),
                 steps=None, headlock=None, jitter=(), notes="", sheet=None,
                 key_names=None, h_waves=(), checks=True, events=(), no_sink=False):
        self.name, self.N, self.loop = name, frames, loop
        self.base, self.keys = base, keys  # keys: [(frame, overrides, interp_to_next, label)]
        self.travel, self.travel_x = travel, travel_x
        self.waves, self.h_waves = waves, h_waves
        self.steps = steps or {}
        self.headlock = headlock
        self.jitter = jitter
        self.notes = notes
        self.sheet = sheet
        self.checks = checks
        self.events = list(events)
        self.no_sink = no_sink
        self._kp = {}

    # key pose (full) at key index
    def key_pose(self, i):
        if i in self._kp:
            return self._kp[i]
        f, over, interp, label = self.keys[i]
        extra = {}
        if isinstance(over, str):
            over = NAMED[over]
        elif isinstance(over, tuple):
            over, extra = NAMED[over[0]], over[1]
        over = dict(over); over.update(extra)
        if over.pop("_full", False):
            p = dict(over)
        else:
            p = merge(self.base, over)
        h = p.get("h")
        if isinstance(h, str) and h.startswith("ground"):
            q = dict(p); q.pop("h")
            q["root_t"] = (0.0, 0.0, 0.0)
            P = K.posed(q, ground=True)
            p["h"] = float(P["pelvis"][2]) + (float(h[6:]) if len(h) > 6 else 0.0)
        self._kp[i] = p
        return p

    def last_frame(self):
        return self.N - 1 if self.loop else self.N

    def raw(self, f):
        """Keyed channels + root at frame f, before waves, IK, head lock, jitter."""
        ks = self.keys
        if f <= ks[0][0]:
            i0 = i1 = 0; u = 0
        elif f >= ks[-1][0]:
            i0 = i1 = len(ks) - 1; u = 0
        else:
            i0 = max(i for i in range(len(ks)) if ks[i][0] <= f)
            i1 = i0 + 1
            u = curve(ks[i0][2], (f - ks[i0][0]) / (ks[i1][0] - ks[i0][0]))
        A, B = self.key_pose(i0), self.key_pose(i1)
        vals = {}
        for b, a in CH:
            va = A.get(b, (0, 0, 0))[a]; vb = B.get(b, (0, 0, 0))[a]
            vals[(b, a)] = va + (vb - va) * u
        def lerp(k, d=0.0):
            va, vb = A.get(k, d), B.get(k, d)
            return va + (vb - va) * u
        h = lerp("h", 1.0); y = lerp("y"); x = lerp("x")
        return vals, h, x, y

    def frame(self, f, prev=None):
        vals, h, x, y = self.raw(f)
        t = f / self.N
        for (bone, ax, amp, ph, kind, period) in self.waves:
            P = period or self.N
            vals[(bone, ax)] += amp * wave(kind, (f - ph) / P)
        for (amp, ph, kind, period) in self.h_waves:
            P = period or self.N
            h += amp * wave(kind, (f - ph) / P)
        y += self.travel * t
        x += self.travel_x * t
        root = np.array([x, y, h - K.joint("sacrum")[2]])
        # jitter (additive, before IK so planted limbs stay planted)
        for ev in self.jitter_events():
            fr, bone, ax, amp, fin, hold, fout = ev
            vals[(bone, ax)] += amp * pulse(f, fr, fin, hold, fout)
        if self.no_sink:  # lift the whole body if any vertex would go under the ground
            P = K.posed(pose_dict(vals, root), ground=False)
            zmin = float(P["verts"][:, 2].min())
            if zmin < 0:
                root = root + np.array([0, 0, -zmin])
        hl = None
        if self.headlock:
            hl = self.headlock(f) if callable(self.headlock) else self.headlock
            if hl:
                head_lock(vals, root, hl, part="height")
        # step schedules (IK)
        ikerr = 0.0
        for limb, sched in self.steps.items():
            tgt = sched_target(sched, f, self.N if self.loop else None)
            if tgt is not None:
                dof = None
                if sched.get("dof") == "pitch":
                    bs = IKCH[limb]
                    dof = [(bs[0], 0), (bs[1], 0), (bs[2], 0)]
                ikerr = max(ikerr, solve_limb(vals, root, limb, np.array(tgt), key=(self.name, limb), dof=dof))
        # head lock (orientation)
        if hl:
            hl2 = dict(hl); hl2["z"] = None
            head_lock(vals, root, hl2)
        return vals, root, ikerr

    _jit = None

    def jitter_events(self):
        if self._jit is None:
            ev = []
            for spec in self.jitter:
                ev += make_jitter(self, **spec)
            self._jit = ev + self.events
        return self._jit


def wave(kind, u):
    u = u % 1.0
    if kind == "sin":
        return math.sin(2 * math.pi * u)
    if kind == "cos":
        return math.cos(2 * math.pi * u)
    if kind == "tri":
        return 4 * u - 1 if u < 0.5 else 3 - 4 * u
    if kind == "abs":  # bounce: 0 at u=0 and 0.5, peak at 0.25/0.75
        return abs(math.sin(2 * math.pi * u))
    raise ValueError(kind)


def pulse(f, fr, fin, hold, fout):
    if fin + hold + fout == 0:
        hold = 1  # a one-frame pop
    if f < fr:
        return 0.0
    if f < fr + fin:
        return (f - fr + 1) / (fin + 1) if fin else 1.0
    if f < fr + fin + hold:
        return 1.0
    if f < fr + fin + hold + fout:
        return 1.0 - (f - fr - fin - hold + 1) / (fout + 1)
    return 0.0


def make_jitter(clip, seed, bones, axes=(0, 1, 2), amp=(2, 5), every=(10, 30), fin=(0, 1),
                hold=(0, 2), fout=(1, 3), start=0, end=None):
    """Seeded twitch events. Deterministic: same seed, same events. Kept inside the clip
    (events never straddle a loop seam)."""
    rnd = random.Random(seed)
    end = clip.N - 1 if end is None else end
    f = start + rnd.randint(*every) // 2
    ev = []
    while True:
        fi, ho, fo = rnd.randint(*fin), rnd.randint(*hold), rnd.randint(*fout)
        if f + fi + ho + fo >= end:
            break
        b = rnd.choice(bones); a = rnd.choice(axes)
        s = rnd.choice((-1, 1)) * rnd.uniform(*amp)
        ev.append((f, b, a, round(s, 1), fi, ho, fo))
        f += fi + ho + fo + rnd.randint(*every)
    return ev


# step schedule: list of plants (f_from, f_to, (x, y, z)) in clip frames; between plants
# the tip swings with ("lift", height, shape). For loops, wraps around.
def sched_target(sched, f, N):
    plants, lift, shape = sched["plants"], sched.get("lift", 0.05), sched.get("shape", "arc")
    for (a, b, p) in plants:
        if a <= f <= b:
            return p
        if N and a <= f + N <= b:
            return (p[0], p[1] - sched.get("travel", 0.0), p[2])
    # swing: find previous plant end and next plant start
    seq = sorted(plants, key=lambda q: q[0])
    prev = nxt = None
    for q in seq:
        if q[1] < f:
            prev = q
    for q in seq:
        if q[0] > f:
            nxt = q; break
    tr = sched.get("travel", 0.0)
    if N:
        if prev is None:
            q = seq[-1]; prev = (q[0] - N, q[1] - N, (q[2][0], q[2][1] - tr, q[2][2]))
        if nxt is None:
            q = seq[0]; nxt = (q[0] + N, q[1] + N, (q[2][0], q[2][1] + tr, q[2][2]))
    if prev is None or nxt is None:
        return None
    u = (f - prev[1]) / (nxt[0] - prev[1])
    p0, p1 = np.array(prev[2]), np.array(nxt[2])
    hz, hy = swing_shape(shape, u)
    pos = p0 + (p1 - p0) * hy
    pos[2] = p0[2] + (p1[2] - p0[2]) * hy + lift * hz
    return tuple(pos)


def swing_shape(shape, u):
    """returns (height factor 0..1, horizontal progress 0..1)."""
    if shape == "arc":
        return math.sin(math.pi * u), curve("ease", u)
    if shape == "stab":  # rise fast, hang high, stab down in the last fifth
        hz = curve("out", u / 0.35) if u < 0.35 else (1.0 if u < 0.8 else 1 - curve("lin", (u - 0.8) / 0.2))
        return hz, curve("ease", min(1, u / 0.8))
    if shape == "heron":  # lift (30%), hold high (40%), place fast (30%)
        if u < 0.3:
            return curve("out", u / 0.3), 0.15 * u / 0.3
        if u < 0.7:
            return 1.0, 0.15
        return 1 - curve("in", (u - 0.7) / 0.3), 0.15 + 0.85 * curve("lin", (u - 0.7) / 0.3)
    if shape == "linarc":  # constant forward speed through the swing (fast gaits)
        return math.sin(math.pi * u), u
    if shape == "drag":  # barely lifts, scuffs
        return math.sin(math.pi * u) ** 3, curve("ease", u)
    if shape == "snatch":  # gallop: tuck high early, reach and slam
        return math.sin(math.pi * min(1, u * 1.25)) if u < 0.8 else 0.0, curve("out", u)
    raise ValueError(shape)


def head_lock(vals, root, hl, part="all"):
    """Set krk pitch so the head pivot sits at hl['z'] (if given), then set hlava so the
    head's world rotation is (pitch, roll, yaw) = hl['rot']."""
    if hl.get("z") is not None and part in ("all", "height"):
        # the neck is short, so height is held by bending the waist (zebra)
        z = hl["z"]; zb = hl.get("zbone", ("zebra", 0)); rng = hl.get("zrange", 25)
        k0 = vals[zb]
        def res(a):
            v = dict(vals); v[zb] = a[0]
            m = K.fk(pose_dict(v, root))
            return [(K.xf(m, "krk", K.joint("skull"))[2] - z) * 50, (a[0] - k0) * 0.002]
        r = least_squares(res, [k0], method="trf", bounds=([k0 - rng], [k0 + rng]))
        vals[zb] = float(r.x[0])
        # keep the neck's own world angle: counter-rotate krk by the same amount
        vals[("krk", 0)] -= float(r.x[0]) - k0
    if part == "height":
        return
    m = K.fk(pose_dict(vals, root))
    Rp = m["krk"][:3, :3]
    p, r, y = hl["rot"]
    Rt = K.rot(2, y) @ K.rot(1, r) @ K.rot(0, p)
    Rl = Rp.T @ Rt
    lp, lr, ly = K.world_euler(Rl)
    vals[("hlava", 0)], vals[("hlava", 1)], vals[("hlava", 2)] = lp, lr, ly


# ---------------------------------------------------------------- expand
def expand(clip):
    for k in [k for k in IKPREV if k[0] == clip.name]:
        del IKPREV[k]
    if clip.loop and clip.steps:  # warm-up pass so the seam frame starts on the same branch
        for f in range(clip.last_frame() + 1):
            clip.frame(f)
    out = []
    for f in range(clip.last_frame() + 1):
        vals, root, ikerr = clip.frame(f)
        out.append((vals, root, ikerr))
    return out
