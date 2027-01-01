"""Limb IK with ground and continuity terms, gait schedules, head gimbal and the checks.
Design space as in chupa_fk.py (X right, Y forward, Z up, ground 0).
"""
import math
import numpy as np
from scipy.optimize import least_squares
import chupa_fk as K
import clipkit as C

FPS = 30
V, G, F, W = K.mesh()
G = np.array(G)
# the vertices a bone moves (half of them or more)
VB = {b: V[W[:, k] >= 0.5] for k, b in enumerate(K.BONES)}
LM = K.landmarks()
TIP = {"RF": ("pruka", LM["claw_R"]), "LF": ("lruka", LM["claw_L"]),
       "RH": ("pprsty", LM["toe_R"]), "LH": ("lprsty", LM["toe_L"])}
CHAIN = {"RF": ["prameno", "pbiceps", "ploket", "pruka"],
         "LF": ["lrameno", "lbiceps", "lloket", "lruka"],
         "RH": ["pzadek", "pstehno", "pholen", "pchodidlo", "pprsty"],
         "LH": ["lzadek", "lstehno", "lholen", "lchodidlo", "lprsty"]}
# end bones whose vertices must stay above the ground
GROUND_BONES = {"RF": ["pruka", "ploket"], "LF": ["lruka", "lloket"],
                "RH": ["pchodidlo", "pprsty", "pholen"], "LH": ["lchodidlo", "lprsty", "lholen"]}
# default IK degrees of freedom: (bone index in chain, axis)
DOF = {"F": [(1, 0), (1, 1), (1, 2), (2, 0), (3, 0)],
       "H": [(1, 0), (1, 2), (2, 0), (3, 0), (4, 0)]}
BOUNDS = {  # per (bone kind, axis): (lo, hi) anatomical degrees
    ("biceps", 0): (-120, 185), ("biceps", 1): (-150, 40), ("biceps", 2): (-60, 60),
    ("loket", 0): (2, 150), ("ruka", 0): (-70, 115),
    ("stehno", 0): (-40, 165), ("stehno", 2): (-70, 20), ("holen", 0): (-160, -2),
    ("chodidlo", 0): (-50, 95), ("prsty", 0): (-60, 40),
}


def kind(b):
    for k in ("biceps", "loket", "ruka", "stehno", "holen", "chodidlo", "prsty", "rameno", "zadek"):
        if b.endswith(k):
            return k
    return b


def pose_dict(vals, root):
    return C.pose_dict(vals, root)


def fk(vals, root):
    return K.fk(pose_dict(vals, root))


def wpt(m, bone, p):
    return m[bone][:3, :3] @ p + m[bone][:3, 3]


def local_mat(bone, ang):
    par, pj = K.HIER[bone]
    piv = K.joint(pj)
    Rm = K.local_rot(bone, ang)
    L = np.eye(4)
    L[:3, :3] = Rm
    L[:3, 3] = piv - Rm @ piv
    return L


def chain_fk(Mpar, bones, angs):
    out = {}
    M = Mpar
    for b, a in zip(bones, angs):
        M = M @ local_mat(b, a)
        out[b] = M
    return out


def tip_of(mats, limb):
    b, p = TIP[limb]
    return wpt(mats, b, p)


def vals_from(pose):
    return {(b, a): float(pose.get(b, (0, 0, 0))[a]) for b in K.BONES for a in range(3)}


def set_bone(vals, b, ang):
    for a in range(3):
        vals[(b, a)] = float(ang[a])


def get_bone(vals, b):
    return tuple(vals[(b, a)] for a in range(3))


# ----------------------------------------------------------------- IK
class LimbIK:
    """One limb's solver with memory of the previous frame (continuity)."""

    def __init__(self, limb, dof=None, w_tip=100.0, w_pref=0.015, w_cont=0.03, w_ground=200.0,
                 bounds=None, floor=0.0):
        self.limb = limb
        self.bones = CHAIN[limb]
        self.dof = dof or DOF[limb[1]]
        self.w_tip, self.w_pref, self.w_cont, self.w_ground = w_tip, w_pref, w_cont, w_ground
        self.prev = None
        self.floor = floor
        self.bounds = bounds or {}

    def bnd(self, i, ax):
        b = self.bones[i]
        key = (b, ax)
        if key in self.bounds:
            return self.bounds[key]
        return BOUNDS.get((kind(b), ax), (-180, 180))

    def solve(self, vals, root, target, mats=None, pref=None, w_tip=None, ground=True, cont=True):
        """target: world point for the limb tip (or None: pref only). pref: {(bone, ax): deg}."""
        if mats is None:
            mats = fk(vals, root)
        par = K.HIER[self.bones[0]][0]
        Mpar = mats[par]
        base = [list(get_bone(vals, b)) for b in self.bones]
        a0 = np.array([base[i][ax] for i, ax in self.dof], float)
        pr = np.array([(pref or {}).get((self.bones[i], ax), base[i][ax]) for i, ax in self.dof], float)
        lo = np.array([self.bnd(i, ax)[0] for i, ax in self.dof], float)
        hi = np.array([self.bnd(i, ax)[1] for i, ax in self.dof], float)
        start = self.prev if (cont and self.prev is not None) else pr
        start = np.clip(start, lo + 1e-3, hi - 1e-3)
        wt = self.w_tip if w_tip is None else w_tip
        gb = GROUND_BONES[self.limb] if ground else []
        tb, tp = TIP[self.limb]

        def angs(x):
            ang = [list(r) for r in base]
            for (i, ax), v in zip(self.dof, x):
                ang[i][ax] = v
            return ang

        def res(x):
            cm = chain_fk(Mpar, self.bones, angs(x))
            r = []
            if target is not None:
                t = cm[tb][:3, :3] @ tp + cm[tb][:3, 3]
                r.extend((t - target) * wt)
            for b in gb:
                z = (VB[b] @ cm[b][:3, :3].T)[:, 2] + cm[b][2, 3]
                r.append(np.minimum(0.0, z - self.floor).min() * self.w_ground)
            r.extend((x - pr) * self.w_pref)
            if cont and self.prev is not None:
                r.extend((x - self.prev) * self.w_cont)
            return np.array(r, float)

        sol = least_squares(res, start, bounds=(lo, hi), method="trf", max_nfev=400, xtol=1e-8, ftol=1e-10)
        x = sol.x
        self.prev = x.copy()
        ang = angs(x)
        for b, a in zip(self.bones, ang):
            set_bone(vals, b, a)
        cm = chain_fk(Mpar, self.bones, ang)
        err = 0.0
        if target is not None:
            t = cm[tb][:3, :3] @ tp + cm[tb][:3, 3]
            err = float(np.linalg.norm(t - target))
        return err


# ----------------------------------------------------------------- head gimbal
def world_to_local(mats, bone, Rw):
    par = K.HIER[bone][0]
    Rl = mats[par][:3, :3].T @ Rw
    p, r, y = K.world_euler(Rl)
    if K.SIDE[bone] == "L":
        r, y = -r, -y
    return (p, r, y)


def rot_pry(p, r, y):
    return K.rot(2, y) @ K.rot(1, r) @ K.rot(0, p)


def head_gimbal(vals, root, head_rot, neck_rot=None):
    """Set krk (optional) and hlava so their WORLD rotations are fixed (pitch, roll, yaw)."""
    m = fk(vals, root)
    if neck_rot is not None:
        set_bone(vals, "krk", world_to_local(m, "krk", rot_pry(*neck_rot)))
        m = fk(vals, root)
    set_bone(vals, "hlava", world_to_local(m, "hlava", rot_pry(*head_rot)))


def head_pivot(m):
    return wpt(m, "krk", K.joint("skull"))


# ----------------------------------------------------------------- schedules
def smooth(u):
    u = min(1.0, max(0.0, u))
    return u * u * (3 - 2 * u)


class Gait:
    """Plants for one limb: list of (touchdown frame, lift frame, world point). Loops wrap with
    travel (world metres per cycle along +Y) and travel_x."""

    def __init__(self, plants, N, loop, travel=0.0, travel_x=0.0, lift=0.1, shape="arc", over=0.0):
        self.plants = sorted(plants, key=lambda p: p[0])
        self.N, self.loop, self.travel, self.travel_x = N, loop, travel, travel_x
        self.lift, self.shape, self.over = lift, shape, over

    def ref(self, f):
        return np.array([self.travel_x * f / self.N, self.travel * f / self.N, 0.0])

    def planted(self, f):
        for td, lo, p in self.plants:
            for k in ((0, -1, 1) if self.loop else (0,)):
                if td + k * self.N - 1e-6 <= f <= lo + k * self.N + 1e-6:
                    return np.array(p) + np.array([self.travel_x, self.travel, 0.0]) * k
        return None

    def target(self, f):
        p = self.planted(f)
        if p is not None:
            return p, True, None
        ext = []
        for k in ((-1, 0, 1) if self.loop else (0,)):
            for td, lo, pp in self.plants:
                off = np.array([self.travel_x, self.travel, 0.0]) * k
                ext.append((td + k * self.N, lo + k * self.N, np.array(pp) + off))
        ext.sort(key=lambda q: q[0])
        prev = [q for q in ext if q[1] < f]
        nxt = [q for q in ext if q[0] > f]
        if not prev or not nxt:
            return None, False, None
        a, b = prev[-1], nxt[0]
        u = (f - a[1]) / (b[0] - a[1])
        rL = a[2] - self.ref(a[1])
        rT = b[2] - self.ref(b[0])
        hz, prog = swing(self.shape, u, self.over)
        r = rL + (rT - rL) * prog
        z = a[2][2] + (b[2][2] - a[2][2]) * min(1, max(0, prog)) + self.lift * hz
        pos = self.ref(f) + r
        pos[2] = z
        return pos, False, u


def swing(shape, u, over=0.0):
    """(height factor, body-relative forward progress) through a swing, u in 0..1."""
    if shape == "arc":
        return math.sin(math.pi * u), smooth(u)
    if shape == "reach":  # lift and fold, reach past the plant, pull back into it (raking strike)
        hz = math.sin(math.pi * u) ** 0.7
        if u < 0.82:
            prog = (1 + over) * smooth(u / 0.82)
        else:
            prog = (1 + over) - over * smooth((u - 0.82) / 0.18)
        return hz, prog
    if shape == "snatch":  # flick the foot up early, then reach and slam
        hz = math.sin(math.pi * u) ** 0.6
        hz *= 1.0 if u > 0.15 else 0.6 + 0.4 * u / 0.15
        prog = smooth(max(0.0, (u - 0.12) / 0.88)) ** 0.85
        return hz, prog
    if shape == "stab":  # rise fast, hang high, stab down in the last fifth
        if u < 0.35:
            hz = 1 - (1 - u / 0.35) ** 2
        elif u < 0.8:
            hz = 1.0
        else:
            hz = 1 - (u - 0.8) / 0.2
        return hz, smooth(min(1.0, u / 0.8))
    if shape == "drag":
        return math.sin(math.pi * u) ** 3, smooth(u)
    raise ValueError(shape)


# ----------------------------------------------------------------- checks
def world_rots(m):
    return {b: m[b][:3, :3] for b in K.BONES}


def rot_angle(Ra, Rb):
    c = (np.trace(Ra.T @ Rb) - 1) / 2
    return math.degrees(math.acos(max(-1.0, min(1.0, c))))


posed_verts = K.skin


FOOT_BONES = ["pruka", "lruka", "pchodidlo", "lchodidlo", "pprsty", "lprsty"]


def check(frames, loop, travel=0.0, travel_x=0.0, gaits=None, allow=()):
    """frames: list of (vals, root). Returns a dict of per-frame numbers."""
    mats = [fk(v, r) for v, r in frames]
    seq = list(mats)
    if loop:
        v0, r0 = frames[0]
        seq.append(fk(v0, r0 + np.array([travel_x, travel, 0.0])))
    rep = {"max_rot": 0.0, "max_rot_at": None, "per_frame_rot": []}
    for i in range(1, len(seq)):
        worst = (0.0, None)
        for b in K.BONES:
            a = rot_angle(seq[i - 1][b][:3, :3], seq[i][b][:3, :3])
            if a > worst[0]:
                worst = (a, b)
        rep["per_frame_rot"].append((i, round(worst[0], 1), worst[1]))
        if worst[0] > rep["max_rot"] and i not in allow:
            rep["max_rot"], rep["max_rot_at"] = round(worst[0], 1), (i, worst[1])
    zf, za = 9.0, 9.0
    zf_at = za_at = None
    for i, m in enumerate(mats):
        PV = posed_verts(m)
        z = PV[:, 2].min()
        if z < za:
            za, za_at = float(z), i
        zz = min(PV[G == b][:, 2].min() for b in FOOT_BONES)
        if zz < zf:
            zf, zf_at = float(zz), i
    rep["min_z_all"], rep["min_z_all_at"] = round(za, 4), za_at
    rep["min_z_feet"], rep["min_z_feet_at"] = round(zf, 4), zf_at
    if gaits:
        sl = {}
        for limb, g in gaits.items():
            worst, wz = 0.0, 0.0
            for td, lo, p in g.plants:
                for f in range(len(frames)):
                    sh = None
                    if td - 1e-6 <= f <= lo + 1e-6:
                        sh = 0.0
                    elif loop and td - 1e-6 <= f + g.N <= lo + 1e-6:
                        sh = 1.0
                    if sh is None:
                        continue
                    t = tip_of(mats[f], limb) + np.array([travel_x, travel, 0.0]) * sh
                    worst = max(worst, float(np.linalg.norm(t[:2] - np.array(p)[:2])))
                    wz = max(wz, abs(float(t[2] - p[2])))
            sl[limb] = (round(worst, 4), round(wz, 4))
        rep["plant_slide_xy_z"] = sl
    return rep


def run_limbs(raw_frames, specs, solvers, r_in=2, r_out=3, lift=None, post=None, hump=None):
    """raw_frames: list of (vals, root) with keyed (FK) limb angles and finished body/head.
    specs: {limb: [None or (target point, weight) per frame]}. Plant segments are solved by IK;
    free frames follow the keys, eased in from the last IK solution (r_out frames) and eased
    toward the next target from the keyed tip (r_in frames)."""
    out = []
    n = len(raw_frames)
    lift = lift or {}
    keyed_tips = []
    for vals, root in raw_frames:
        m = fk(vals, root)
        keyed_tips.append({l: tip_of(m, l) for l in specs})
    last = {l: None for l in specs}
    lastf = {l: None for l in specs}
    for f, (vals0, root) in enumerate(raw_frames):
        vals = dict(vals0)
        m = fk(vals, root)
        keyed = {(b, a): vals[(b, a)] for b in K.BONES for a in range(3)}
        for limb, sp in specs.items():
            s = solvers[limb]
            bones = CHAIN[limb]
            if sp[f] is not None:
                tgt, w = sp[f]
                s.solve(vals, root, np.array(tgt), mats=m, pref=keyed, w_tip=w, cont=s.prev is not None)
                last[limb] = {b: get_bone(vals, b) for b in bones}
                lastf[limb] = f
                continue
            nxt = next((k for k in range(f + 1, n) if sp[k] is not None), None)
            if nxt is not None and nxt - f <= r_in:
                u = (r_in + 1 - (nxt - f)) / (r_in + 1)
                tgt = keyed_tips[f][limb] + (np.array(sp[nxt][0]) + np.array(lift.get(limb, (0, 0, 0.04))) - keyed_tips[f][limb]) * u
                hz = (hump or {}).get(limb, 0.0)
                if hz:
                    tgt = tgt.copy()
                    tgt[2] = max(tgt[2], np.array(sp[nxt][0])[2] + hz * math.sin(math.pi * 0.5 * (1 - u) / (1 - 1 / (r_in + 1)) if u < 1 else 0.0))
                s.solve(vals, root, tgt, mats=m, pref=keyed, w_tip=30.0, cont=s.prev is not None)
                last[limb] = None
                continue
            pref = dict(keyed)
            if last[limb] is not None and f - lastf[limb] <= r_out:
                d = 1 - (f - lastf[limb]) / (r_out + 1)
                for b in bones:
                    for a in range(3):
                        pref[(b, a)] = keyed[(b, a)] + (last[limb][b][a] - keyed[(b, a)]) * d
                for b in bones:
                    set_bone(vals, b, tuple(pref[(b, a)] for a in range(3)))
            s.prev = None
            s.solve(vals, root, None, mats=m, pref=pref, cont=False)
        if post:
            post(f, vals, root)
        out.append((vals, root))
    return out


def rot_detail(frames, f, top=4):
    a, b = fk(*frames[f - 1]), fk(*frames[f])
    r = sorted(((rot_angle(a[x][:3, :3], b[x][:3, :3]), x) for x in K.BONES), reverse=True)[:top]
    return [(round(d, 1), x) for d, x in r]
