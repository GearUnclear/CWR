"""Shared all-fours loop builder (crawl, scuttle, crawl turns): body from a base pose plus
waves, head held by the waist and gimballed, four limbs on world-fixed plants by IK."""
import math
import numpy as np
import akit as A
from akit import K
import clipkit as C
import poses as PZ


def wave(kind, u):
    return C.wave(kind, u)


def body_frame(cfg, f):
    N = cfg["N"]
    vals = A.vals_from(cfg["base"])
    for (bone, ax, amp, ph, kind, period) in cfg.get("waves", ()):
        P = period or N
        vals[(bone, ax)] += amp * wave(kind, (f - ph) / P)
    h = cfg["base"]["h"]
    for (amp, ph, kind, period) in cfg.get("h_waves", ()):
        P = period or N
        h += amp * wave(kind, (f - ph) / P)
    y = cfg.get("travel", 0.0) * f / N
    x = cfg.get("travel_x", 0.0) * f / N
    root = np.array([x, y, h - K.joint("sacrum")[2]])
    hl = cfg.get("head")
    if hl:
        if hl.get("z") is not None:
            C.head_lock(vals, root, {"rot": hl["rot"], "z": hl["z"], "zrange": hl.get("zrange", 25)}, part="height")
        if hl.get("split"):
            from scipy.spatial.transform import Rotation as Rr
            A.set_bone(vals, "krk", (vals[("krk", 0)], 0.0, 0.0))
            m = A.fk(vals, root)
            Rk = m["krk"][:3, :3]
            Rh = A.rot_pry(*hl["rot"])
            rel = Rr.from_matrix(Rk.T @ Rh).as_rotvec()
            Rn = Rk @ Rr.from_rotvec(rel * hl["split"]).as_matrix()
            A.set_bone(vals, "krk", A.world_to_local(m, "krk", Rn))
            A.head_gimbal(vals, root, hl["rot"])
        else:
            A.head_gimbal(vals, root, hl["rot"], hl.get("neck"))
    return vals, root


def neutral_tips(cfg):
    v, r = body_frame(cfg, 0)
    vals = A.vals_from(cfg.get("tip_pose", cfg["base"]))
    r0 = np.array([0, 0, cfg["base"]["h"] - K.joint("sacrum")[2]])
    m = A.fk(vals, r0)
    return {l: A.tip_of(m, l) for l in A.TIP}


def build(cfg):
    N, T = cfg["N"], cfg.get("travel", 0.0)
    TX = cfg.get("travel_x", 0.0)
    tips = neutral_tips(cfg)
    gaits = {}
    bodies = [body_frame(cfg, f) for f in range(N)]
    for limb, L in cfg["limbs"].items():
        td, lo = L["td"], L["lo"]
        base = tips[limb]
        y = base[1] + T * td / N + L.get("reach", 0.0)
        if cfg.get("center"):
            fm = int(round((td + lo) / 2))
            m = A.fk(*bodies[fm % N])
            jn = ("L:" if limb[0] == "L" else "") + ("shoulder" if limb[1] == "F" else "hip")
            jb = {"RF": "pbiceps", "LF": "lbiceps", "RH": "pstehno", "LH": "lstehno"}[limb]
            j = A.wpt(m, jb, K.joint(jn)) + np.array([0, T * (fm // N), 0])
            y = j[1] - T * ((td + lo) / 2 - fm) / N * 0 + L.get("reach", 0.0)
        x = base[0] + L.get("lat", 0.0) + TX * td / N
        gaits[limb] = A.Gait([(td, lo, (x, y, L.get("z", 0.002)))], N, True, travel=T, travel_x=TX,
                             lift=L.get("lift", 0.05), shape=L.get("shape", "arc"), over=L.get("over", 0.0))
    sol = {l: A.LimbIK(l, w_cont=cfg.get("w_cont", 0.03)) for l in cfg["limbs"]}
    pref_sw = cfg.get("pref_swing", {})
    out = []
    for rep in range(2):  # second pass starts warm from the end of the first (seam)
        out = []
        for f in range(N):
            vals, root = dict(bodies[f][0]), bodies[f][1]
            m = A.fk(vals, root)
            keyed = {(b, a): vals[(b, a)] for b in K.BONES for a in range(3)}
            for limb, g in gaits.items():
                tgt, planted, u = g.target(f)
                pref = dict(keyed)
                if not planted and u is not None:
                    w = math.sin(math.pi * u)
                    for (b, a), d in pref_sw.get(limb, {}).items():
                        pref[(b, a)] += d * w
                sol[limb].solve(vals, root, tgt, mats=m, pref=pref, w_tip=100 if planted else 60)
            out.append((vals, root))
    return out, gaits
