"""Make the chupacabra's 19 animation clips (RTM) from nothing but the scripts in gen/ and its own model.

  python gen_chupa_anim.py [--out clips] [--check] [clip ...]

Needs numpy and scipy, no Blender and no game. Every clip is solved frame by frame on the creature's own
joints (art/chupa_rig.py): body from keys and waves, then the limbs by IK onto points fixed on the ground.
Each file is read back and measured; the table it prints is the quality gate (limits in LIMITS). --check
measures the files that are there without writing any.
"""
import argparse
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "gen"))
import chupa_fk as K  # noqa: E402
import akit as A  # noqa: E402
import clipkit as C  # noqa: E402
import rtm_io  # noqa: E402  (the repo's RTM reader and writer, apps/tools/BlenderAddon)

TO_FILE = np.array([[-1, 0, 0], [0, 0, 1], [0, -1, 0]], float)      # design space -> file space
# the bone names in the order the writer checks them: body bones and the two weapon bones
NAMES = list(K.BONES) + list(K.RIG.RIDERS)
LIMITS = {"turn": 50.0, "foot_mm": -6.0, "body_mm": -8.0, "slide_mm": 6.0, "seam_mm": 0.5}
LOW = ("crawl", "freeze", "scuttle", "snapup", "turns", "gallop", "pounce")


def solve(name):
    """-> dict(frames=[(vals, root)], loop, travel=(x, y), plants={limb: [(from, to)]})"""
    if name in ("chupa_crawl", "chupa_flee_scuttle"):
        import quad as Q
        mod = __import__("crawl" if name == "chupa_crawl" else "scuttle")
        fr, g = Q.build(mod.CFG)
        return dict(frames=fr, loop=True, travel=(0, mod.CFG["travel"]), gaits=g)
    if name.startswith("chupa_crawl_turn"):
        import quad as Q
        import turns
        fr, g = Q.build(turns.cfg(name[-1]))
        return dict(frames=fr, loop=True, travel=(0, 0), gaits=g)
    if name == "chupa_gallop":
        import gallop
        fr, g, _ = gallop.build()
        return dict(frames=fr, loop=True, travel=(0, gallop.T), gaits=g)
    if name == "chupa_pounce":
        import pounce
        fr, g = pounce.build()
        return dict(frames=fr, loop=False, travel=(0, pounce.TRAVEL), gaits=g)
    if name == "chupa_snap_up":
        import snapup
        fr, g = snapup.build()
        return dict(frames=fr, loop=False, travel=(0, 0), gaits=g)
    if name == "chupa_freeze":
        import freeze
        return dict(frames=freeze.build(), loop=True, travel=(0, 0), gaits={})
    import upright as U
    if name == "chupa_dead":                # one key: the last frame of the death
        die = solve("chupa_die")
        v, r = die["frames"][-1]
        return dict(frames=[(v, r - np.array([*die["travel"], 0.0]))], loop=False, travel=(0, 0), gaits={})
    clip = U.CLIPS[name]
    fr = [(v, r) for v, r, _ in U.expand(clip)]
    if clip.loop:
        trav = (clip.travel_x, clip.travel)
    else:
        trav = tuple(fr[-1][1][:2] - fr[0][1][:2])
    plants = {}
    for leg in clip.legs:
        for f in range(len(fr)):
            st, _ = leg.state(f, clip.N if clip.loop else None)
            if st == "plant" and (not leg.active or leg.active(f)) and (not leg.w or leg.w(f) >= 1):
                plants.setdefault(leg.limb, []).append(f)
    return dict(frames=fr, loop=clip.loop, travel=trav, plants=plants)


def matrix12(W):
    R = TO_FILE @ W[:3, :3] @ TO_FILE.T
    t = TO_FILE @ W[:3, 3]
    return tuple(R[:, 0]) + tuple(R[:, 1]) + tuple(R[:, 2]) + tuple(t)


def write(clip, path):
    seq = list(clip["frames"])
    disp = np.array([*clip["travel"], 0.0], float)
    if clip["loop"]:
        seq.append((seq[0][0], seq[0][1] + disp))
    n, out = len(seq), []
    for i, (vals, root) in enumerate(seq):
        t = i / (n - 1) if n > 1 else 0.0
        m = A.fk(vals, np.array(root) - disp * t)           # in place; the header step moves the unit
        mats = {b: matrix12(m[b]) for b in K.BONES}
        for b, parent in K.RIG.RIDERS.items():
            mats[b] = mats[parent]
        out.append((t, [mats[b] for b in NAMES]))
    step = tuple(float(x) + 0.0 for x in TO_FILE @ disp)
    anim = rtm_io.new_animation(NAMES, out, step)
    rtm_io.write_rtm(anim, path, verify=True, require_bones=rtm_io.ENGINE_REQUIRED_MAN_BONES, looped=clip["loop"])


def read_mats(path):
    """File -> (times, [{bone: 4x4 design matrix}], design step)"""
    with open(path, "rb") as fh:
        anim = rtm_io.read_rtm_strict(fh.read())
    names = [n.lower() for n in anim.bone_names]
    out = []
    for fr in anim.frames:
        ms = {}
        for b in K.BONES:
            a = np.array(fr.matrices[names.index(b)], float).reshape(4, 3)
            M = np.eye(4)
            M[:3, :3] = TO_FILE.T @ a[:3].T @ TO_FILE
            M[:3, 3] = TO_FILE.T @ a[3]
            ms[b] = M
        out.append(ms)
    return [fr.time for fr in anim.frames], out, TO_FILE.T @ np.array(anim.step)


def plant_frames(clip):
    """{limb: [runs of frames in which the foot stands still]}"""
    runs = {}
    n = len(clip["frames"])
    for limb, g in (clip.get("gaits") or {}).items():
        for td, lo, _ in g.plants:
            runs.setdefault(limb, []).append(list(range(math.ceil(td - 1e-6), math.floor(lo + 1e-6) + 1)))
    for limb, fs in (clip.get("plants") or {}).items():
        run = [fs[0]]
        for f in fs[1:]:
            if f == run[-1] + 1:
                run.append(f)
            else:
                runs.setdefault(limb, []).append(run)
                run = [f]
        runs.setdefault(limb, []).append(run)
    return runs, n


def measure(name, clip, path):
    times, mats, step = read_mats(path)
    turn = (0.0, None, None)
    for i in range(1, len(mats)):
        for b in K.BONES:
            a = A.rot_angle(mats[i - 1][b][:3, :3], mats[i][b][:3, :3])
            if a > turn[0]:
                turn = (a, i, b)
    G = np.array(K.mesh()[1])
    feet = np.isin(G, A.FOOT_BONES)
    fz, bz = (9.0, None), (9.0, None)
    for i, m in enumerate(mats):
        z = K.skin(m)[:, 2]
        fz, bz = min(fz, (float(z[feet].min()), i)), min(bz, (float(z.min()), i))
    slide = (0.0, None)
    runs, n = plant_frames(clip)
    for limb, rs in runs.items():
        for run in rs:
            pts = []
            for f in run:
                k = f // n if clip["loop"] else 0
                i = f - k * n
                pts.append(A.tip_of(mats[i], limb)[:2] + step[:2] * (times[i] + k))
            # frame to frame, so a skid that is part of the act does not count
            d = max([float(np.linalg.norm(b - a)) for a, b in zip(pts, pts[1:])] or [0.0])
            slide = max(slide, (d, limb), key=lambda q: q[0])
    seam = 0.0
    if clip["loop"]:
        seam = max(float(np.abs(mats[0][b] - mats[-1][b]).max()) for b in K.BONES)
    r = dict(turn=turn[0], foot_mm=fz[0] * 1000, body_mm=bz[0] * 1000, slide_mm=slide[0] * 1000, seam_mm=seam * 1000)
    bad = [k for k, v in r.items() if (v < LIMITS[k] if k in ("foot_mm", "body_mm") else v > LIMITS[k])]
    print("%-26s %3d phases  step %6.2f  turn %5.1f @%s %-9s foot %6.1f @%-3s body %6.1f @%-3s slide %5.1f %s seam %.2f  %s" % (
        name, len(mats), step[1], turn[0], turn[1], turn[2], r["foot_mm"], fz[1], r["body_mm"], bz[1], r["slide_mm"],
        slide[1], r["seam_mm"], "CHECK " + ",".join(bad) if bad else "ok"), flush=True)
    return not bad


ALL = ["chupa_idle_twitch", "chupa_stalk_crouch", "chupa_stalk_crouch_turnl", "chupa_stalk_crouch_turnr", "chupa_lope",
       "chupa_sprint_rush", "chupa_freeze", "chupa_crawl", "chupa_crawl_turnl", "chupa_crawl_turnr", "chupa_flee_scuttle",
       "chupa_gallop", "chupa_snap_up", "chupa_lunge_strike", "chupa_pounce", "chupa_feed", "chupa_recoil", "chupa_die",
       "chupa_dead"]

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("clips", nargs="*")
    ap.add_argument("--out", default=os.path.join(HERE, "clips"))
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    good = True
    for name in a.clips or ALL:
        clip = solve(name)
        path = os.path.join(a.out, name + ".rtm")
        if not a.check:
            write(clip, path)
        good &= measure(name, clip, path)
    sys.exit(0 if good else 1)
