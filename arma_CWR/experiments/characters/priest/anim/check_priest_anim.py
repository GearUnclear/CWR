"""Checks the generated priest clips against the contract, offline (plain Python + numpy).

    python check_priest_anim.py [--rtm <dir>] [--model <p3d>] [--stand <civilstat.rtm>] [--dll <PoseidonFormats.dll>]

Matrix checks (RTM only): PriestStand frame 0 = the stock stand, loops close,
one-shots start and end on the poses they join, the lower body keeps the stand
matrices, bricho turns at most 4 degrees.
Mesh checks (LOD 0 skinned as the engine does, rtm_engine): palm centres (the
hand selection's centroid, or the priest_hand_* memory points when the model
has them) against the head, how far out the hands are, foot drift, and the
largest vertex jump between neighbouring phases (a pop shows as a spike).
Prints a table and exits 1 when a hard rule fails.
"""
import argparse
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_priest_anim as G  # noqa: E402
from rtm_io import read_rtm  # noqa: E402
import rtm_engine  # noqa: E402
import p3d_lib  # noqa: E402

DEF_MODEL = os.path.join(G.NOTES, "ref", "Data3D", "mc civil2stary.p3d")
DEF_DLL = r"D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonFormats.dll"
STATES = [("priest_stand", True), ("priest_raise", False), ("priest_orans", True), ("priest_cry", False),
          ("priest_slump", False), ("priest_slumped", True), ("priest_lower", False)]
JOINS = [  # (clip, its end: 0 or -1, other clip, its end)
    ("priest_raise", 0, "priest_stand", 0), ("priest_raise", -1, "priest_orans", 0),
    ("priest_cry", 0, "priest_orans", 0), ("priest_cry", -1, "priest_orans", 0),
    ("priest_slump", 0, "priest_orans", 0), ("priest_slump", -1, "priest_slumped", 0),
    ("priest_lower", 0, "priest_orans", 0), ("priest_lower", -1, "priest_stand", 0),
]


def mats(anim, i):
    return np.array([G.to4(m) for m in anim.frames[i].matrices])


def mdiff(a, b):
    return float(np.max(np.abs(a - b)))


def load_mesh(path, dll):
    os.environ["POSEIDON_FORMATS_DLL"] = dll
    p3d_lib.load()
    m = p3d_lib.P3DModel(path)
    bc = m.bounding_center()
    pts = np.array([(x + bc[0], y + bc[1], z + bc[2]) for x, y, z in m.get_vertices(0)])
    sels = {}
    for si in range(m.selection_count(0)):
        idx, w = m.get_selection_vertices(0, si)
        sels[m.selection_name(0, si).lower()] = dict(zip(idx, w))
    mem = {}
    for lod in range(m.lod_count):
        if abs(m.lod_resolution(lod) - 1e15) / 1e15 < 1e-3:
            mp = m.get_vertices(lod)
            for si in range(m.selection_count(lod)):
                nm = m.selection_name(lod, si).lower()
                if nm.startswith("priest_"):
                    idx, _ = m.get_selection_vertices(lod, si)
                    if len(idx) >= 1:
                        x, y, z = mp[idx[0]]
                        mem[nm] = np.array([x + bc[0], y + bc[1], z + bc[2]])
    m.close()
    return pts, sels, mem


def skin_all(pts, W, M):
    """pts (n,3), W (n,25) dense weights, M (25,4,4) -> (n,3)."""
    ph = np.c_[pts, np.ones(len(pts))]
    per = np.einsum("bij,nj->nbi", M[:, :3, :], ph)  # (n, 25, 3)
    return np.einsum("nb,nbi->ni", W, per)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rtm", default=G.DEF_OUT)
    ap.add_argument("--model", default=DEF_MODEL)
    ap.add_argument("--stand", default=G.DEF_STAND)
    ap.add_argument("--dll", default=DEF_DLL)
    args = ap.parse_args(argv)
    fails = []
    stand = read_rtm(args.stand)
    names = [n.lower() for n in stand.bone_names]
    clips = {n: read_rtm(os.path.join(args.rtm, n + ".rtm")) for n, _ in STATES}
    for n, a in clips.items():
        if [b.lower() for b in a.bone_names] != names:
            fails.append(f"{n}: bone order differs from the stand")
    s0 = mats(stand, 0)
    d = mdiff(mats(clips["priest_stand"], 0), s0)
    print(f"PriestStand frame 0 vs civilstat: max matrix diff {d:.2e}")
    if d > 1e-5:
        fails.append("PriestStand frame 0 is not the stock stand")
    for n, looped in STATES:
        if looped:
            d = mdiff(mats(clips[n], 0), mats(clips[n], -1))
            print(f"loop {n}: last vs first {d:.2e}")
            if d > 1e-5:
                fails.append(f"{n} loop does not close")
    for a, ia, b, ib in JOINS:
        d = mdiff(mats(clips[a], ia), mats(clips[b], ib))
        print(f"join {a}[{ia}] vs {b}[{ib}]: {d:.2e}")
        if d > 1e-5:
            fails.append(f"join {a}[{ia}] / {b}[{ib}]")
    low = [names.index(b) for b in G.LOWER]
    bri = names.index("bricho")
    for n, a in clips.items():
        worst = 0.0
        bang = 0.0
        for i in range(len(a.frames)):
            m = mats(a, i)
            worst = max(worst, mdiff(m[low], s0[low]))
            r = m[bri][:3, :3] @ s0[bri][:3, :3].T
            bang = max(bang, math.degrees(math.acos(max(-1, min(1, (np.trace(r) - 1) / 2)))))
        print(f"{n}: lower body max diff {worst:.2e}, bricho max turn {bang:.2f} deg")
        if worst > 1e-5:
            fails.append(f"{n}: lower body moves")
        if bang > G.BRICHO_MAX_DEG + 1e-3:
            fails.append(f"{n}: bricho turns {bang:.2f} deg")

    # mesh metrics
    pts, sels, mem = load_mesh(args.model, args.dll)
    wl = rtm_engine.vertex_weights(sels, names, len(pts))
    W = np.zeros((len(pts), len(names)))
    for vi, ws in enumerate(wl):
        for bi, w in ws:
            W[vi, bi] += w
    unweighted = np.where(W.sum(1) < 1e-6)[0]
    W[unweighted, :] = 0

    # proxy triangles (weapon, NVG, flag) sit at odd places: leave them out
    proxy = set()
    for k, v in sels.items():
        if k.startswith("proxy:"):
            proxy.update(v.keys())
    keep = np.array([i for i in range(len(pts)) if i not in proxy], dtype=int)
    pts, W = pts[keep], W[keep]
    remap = {old: new for new, old in enumerate(keep)}
    sels = {k: {remap[i]: w for i, w in v.items() if i in remap} for k, v in sels.items()}
    unweighted = np.where(W.sum(1) < 1e-6)[0]

    def sel_idx(name):
        return np.array(sorted(sels.get(name, {}).keys()), dtype=int)

    hands = {s: sel_idx(s + "ruka") for s in "lp"}
    head = sel_idx("hlava")
    feet = np.concatenate([sel_idx("lchodidlo"), sel_idx("pchodidlo"), sel_idx("lprsty"), sel_idx("pprsty")])
    print(f"model {os.path.basename(args.model)}: {len(pts)} verts, unweighted {len(unweighted)}, memory points {sorted(mem)}")
    use_mem = all(k in mem for k in ("priest_hand_l", "priest_hand_r", "priest_head"))
    bone_of = {"priest_hand_l": "lruka", "priest_hand_r": "pruka", "priest_head": "hlava"}

    def point(M, key):
        if use_mem:
            b = names.index(bone_of[key])
            return (M[b] @ np.append(mem[key], 1.0))[:3]
        return None

    foot0 = skin_all(pts[feet], W[feet], s0)
    print(f"{'clip':16s} {'phase':>5s} {'handL y':>8s} {'handR y':>8s} {'head y':>7s} {'outL':>6s} {'outR':>6s} {'hatTop':>6s} {'jump mm':>8s}")
    for n, a in clips.items():
        prev = None
        maxjump = 0.0
        maxfoot = 0.0
        rows = []
        nfr = len(a.frames)
        for i in range(nfr):
            M = mats(a, i)
            P = skin_all(pts, W, M)
            if unweighted.size:
                P[unweighted] = pts[unweighted]
            if prev is not None:
                maxjump = max(maxjump, float(np.max(np.linalg.norm(P - prev, axis=1))))
            prev = P
            maxfoot = max(maxfoot, float(np.max(np.linalg.norm(P[feet] - foot0, axis=1))))
            if use_mem:
                hl, hr, hd = point(M, "priest_hand_l"), point(M, "priest_hand_r"), point(M, "priest_head")
            else:
                hl, hr, hd = P[hands["l"]].mean(0), P[hands["p"]].mean(0), P[head].mean(0)
            top = float(P[head][:, 1].max())
            rows.append((i / (nfr - 1), hl, hr, hd, top))
        step = max(1, (nfr - 1) // 6)
        for k, (t, hl, hr, hd, top) in enumerate(rows):
            if k % step == 0 or k == nfr - 1:
                print(f"{n:16s} {t:5.2f} {hl[1]:8.3f} {hr[1]:8.3f} {hd[1]:7.3f} {abs(hl[0]):6.3f} {abs(hr[0]):6.3f} {top:6.3f}")
        fps = (nfr - 1) / {"priest_stand": 6, "priest_raise": 3, "priest_orans": 5, "priest_cry": 3,
                           "priest_slump": 3.5, "priest_slumped": 6, "priest_lower": 2.5}[n]
        print(f"{n:16s} max vertex move per phase {maxjump * 1000:.1f} mm ({maxjump * fps:.2f} m/s), feet drift {maxfoot * 1000:.2f} mm")
        if maxfoot > 0.01:
            fails.append(f"{n}: feet move {maxfoot * 1000:.1f} mm")
        if n in ("priest_orans",):
            for t, hl, hr, hd, top in rows:
                for side, h in (("L", hl), ("R", hr)):
                    if h[1] < hd[1] - 0.10 or abs(h[0]) < 0.35:
                        fails.append(f"orans t={t:.2f}: hand {side} at y {h[1]:.3f} out {abs(h[0]):.3f} (head {hd[1]:.3f})")
                        break
        if n == "priest_slumped":
            sh = max(float(P[sel_idx('lrameno')][:, 1].mean()) if sel_idx('lrameno').size else 1.4, 1.3)
            for t, hl, hr, hd, top in rows:
                if hl[1] > 1.40 or hr[1] > 1.40:
                    fails.append(f"slumped t={t:.2f}: hands not below the shoulders")
                    break
    if fails:
        print("FAIL:")
        for f in fails:
            print("  " + f)
        return 1
    print("ALL CHECKS PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
