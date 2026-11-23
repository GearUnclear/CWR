"""Offline look at Garagon's generated clips: strips of posed frames, no game, no Blender.

  python gar_preview.py <anim dir> <rest json> <out dir> [--only DedWalk,DedRoar] [--cols 10] [--film 24]

Reads the RTM files the generator wrote and poses a rough body (the capsules
gen_gar_anim.hull() uses for the fall: trunk, neck, head, limbs, tail) exactly
as the engine does (a straight blend of the two keys round a time, one rigid
matrix per bone). One PNG per clip: rows are views (side from his right, front,
three quarter, top), columns are moments spread over the clip. For a clip with
a step (the walk) a film strip too: the body advancing in the world past a still
camera, so planted feet must stay put and the roll and bob read as motion.
"""
import argparse
import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_gar_anim as GG  # noqa: E402  (also puts the shared rig and rtm_io on the path)
import ded_rig as R  # noqa: E402
import rtm_io  # noqa: E402

COL = {"trunk": (92, 84, 104), "neck": (100, 90, 112), "head": (110, 98, 120), "arm": (78, 72, 92),
       "leg": (70, 66, 84), "foot": (40, 40, 40), "tail": (86, 80, 98)}


def load_clip(path):
    anim = rtm_io.read_rtm(path)
    names = [n.lower() for n in anim.bone_names]
    frames = []
    for fr in anim.frames:
        mats = {}
        for nm, m in zip(names, fr.matrices):
            a = np.eye(4)
            a[:3, 0], a[:3, 1], a[:3, 2], a[:3, 3] = m[0:3], m[3:6], m[6:9], m[9:12]
            mats[nm] = a
        frames.append((fr.time, mats))
    return anim, frames


def at(frames, p):
    for i in range(len(frames) - 1):
        t0, t1 = frames[i][0], frames[i + 1][0]
        if t0 <= p <= t1:
            w = (p - t0) / (t1 - t0) if t1 > t0 else 0.0
            return {b: (1 - w) * frames[i][1][b] + w * frames[i + 1][1][b] for b in frames[i][1]}
    return frames[-1][1]


def basis(view):
    """Screen x, screen y and depth axes in file space (x left, y up, z back)."""
    if view == "top":
        return np.array([-1.0, 0.0, 0.0]), np.array([0.0, 0.0, -1.0]), np.array([0.0, -1.0, 0.0])
    yaw = {"side": 0.0, "front": 90.0, "three quarter": 50.0}[view]
    a = math.radians(yaw)
    sx = np.array([math.sin(a), 0.0, -math.cos(a)])        # side: he faces right on the page
    depth = np.array([math.cos(a), 0.0, math.sin(a)])
    return sx, np.array([0.0, 1.0, 0.0]), depth


def draw_body(d, rig, mats, origin, scale, view, shift=None, extra=()):
    sx, sy, depth = basis(view)
    caps = GG.hull(rig, mats)
    items = []
    for a, b, r, kind in caps:
        if shift is not None:
            a, b = a + shift, b + shift
        items.append((float(np.dot(0.5 * (a + b), depth)), a, b, r, kind))
    def proj(p):
        return (origin[0] + scale * float(np.dot(p, sx)), origin[1] - scale * float(np.dot(p, sy)))
    for _z, a, b, r, kind in sorted(items, key=lambda t: -t[0]):
        pa, pb = proj(a), proj(b)
        col = COL.get(kind.split("_")[0], (120, 110, 100))
        w = max(2, int(2 * r * scale))
        if kind.startswith("foot") or kind == "girdle":
            d.ellipse([pa[0] - 2, pa[1] - 2, pa[0] + 2, pa[1] + 2], fill=(20, 20, 20))
            continue
        d.line([pa, pb], fill=col, width=w)
        for q in (pa, pb):
            d.ellipse([q[0] - w / 2, q[1] - w / 2, q[0] + w / 2, q[1] + w / 2], fill=col)
    # bones over the top, thin, so the pose reads
    for bn in R.BONES:
        par = rig.parents[bn]
        if par is None or (bn not in R.STOCK_BONES and not rig.has.get(bn, False)):
            continue
        a = R.apply(mats[par], rig.piv[par]) + (shift if shift is not None else 0)
        c = R.apply(mats[bn], rig.piv[bn]) + (shift if shift is not None else 0)
        d.line([proj(a), proj(c)], fill=(230, 220, 200), width=1)
    for name, colr in (("mouth", (255, 80, 60)), ("throat", (240, 220, 120)), ("tail_tip", (60, 200, 240))) + tuple(extra):
        q = rig.point(mats, name) + (shift if shift is not None else 0)
        pq = proj(q)
        d.ellipse([pq[0] - 3, pq[1] - 3, pq[0] + 3, pq[1] + 3], fill=colr)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("anim_dir")
    ap.add_argument("rest")
    ap.add_argument("out_dir")
    ap.add_argument("--only", default="")
    ap.add_argument("--cols", type=int, default=10)
    ap.add_argument("--film", type=int, default=24, help="frames per walk cycle in the film strip")
    args = ap.parse_args()
    os.makedirs(args.out_dir, exist_ok=True)
    rig = GG.load_rig(args.rest)
    timing = json.load(open(os.path.join(args.anim_dir, "ded_anim_timing.json"), encoding="utf-8"))
    only = [s for s in args.only.split(",") if s]
    H = rig.height
    scale = 130.0 / H
    cw, ch = int(scale * H * 1.5), int(scale * H * 1.25)
    views = ["side", "front", "three quarter", "top"]
    for clip in timing["clips"]:
        if only and clip["move"] not in only:
            continue
        stem = clip["file"].split("\\")[-1]
        _anim, frames = load_clip(os.path.join(args.anim_dir, stem))
        cols = args.cols
        img = Image.new("RGB", (cw * cols, ch * len(views) + 24), (196, 204, 212))
        d = ImageDraw.Draw(img)
        d.text((6, 4), "%s  %.1f s  %s  step %.2f m" % (clip["move"], clip["secs"], "loop" if clip["looped"] else "one shot",
                                                         clip["step_m"]), fill=(0, 0, 0))
        for r, view in enumerate(views):
            ground = 24 + ch * (r + 1) - int(0.08 * ch) if view != "top" else 24 + ch * r + ch // 2
            if view != "top":
                d.line([(0, ground), (img.width, ground)], fill=(90, 100, 90), width=2)
            for c in range(cols):
                p = c / cols if clip["looped"] else c / (cols - 1)
                mats = at(frames, p)
                draw_body(d, rig, mats, (cw * c + cw // 2, ground), scale, view)
                if r == 0:
                    d.text((cw * c + 4, 26), "%.2f s" % (p * clip["secs"]), fill=(0, 0, 0))
            d.text((4, ground + 4 if view != "top" else 24 + ch * r + 4), view, fill=(0, 0, 0))
        img.save(os.path.join(args.out_dir, "preview_%s.png" % clip["move"]))
        if clip["step_m"] or clip["looped"]:
            film_grid(rig, clip, frames, args.out_dir, args.film)
    print("previews in", args.out_dir)


def film_grid(rig, clip, frames, out_dir, n):
    """One cycle past a still camera: rows of side views (the body advancing over ground ticks every
    metre... every 5 m), then rows of front views, n frames, 6 to a row, plus curves of the motion."""
    H = rig.height
    fs = 7.0
    step = clip["step_m"]
    per_row = 6
    rows = (n + per_row - 1) // per_row
    cw_s = int(fs * (H * 1.05 + step))
    cw_f = int(fs * H * 0.75)
    chh = int(fs * H * 1.12)
    W = max(cw_s, cw_f) * per_row
    img = Image.new("RGB", (W, chh * rows * 2 + 30), (196, 204, 212))
    d = ImageDraw.Draw(img)
    d.text((4, 4), "%s: %d frames over one %.1f s cycle, %.2f s apart. Side views (still camera, ticks every 5 m), then front views."
           % (clip["move"], n, clip["secs"], clip["secs"] / n), fill=(0, 0, 0))
    for i in range(n):
        p = i / n
        mats = at(frames, p)
        r, c = i // per_row, i % per_row
        # side
        x0, ground = c * max(cw_s, cw_f), 30 + chh * (r + 1) - 6
        d.line([(x0, ground), (x0 + cw_s - 6, ground)], fill=(90, 100, 90), width=1)
        ox = x0 + int(fs * H * 0.45)
        for mark in range(-10, int(step) + 30, 5):
            xm = ox + int(fs * mark)
            if x0 <= xm < x0 + cw_s - 6:
                d.line([(xm, ground), (xm, ground + 5)], fill=(40, 40, 40), width=2)
        draw_body(d, rig, mats, (ox, ground), fs, "side", shift=np.array([0.0, 0.0, -step * p]))
        d.text((x0 + 4, ground - chh + 14), "%.2f s" % (p * clip["secs"]), fill=(0, 0, 0))
        # front
        x0, ground = c * max(cw_s, cw_f), 30 + chh * (rows + r + 1) - 6
        d.line([(x0, ground), (x0 + cw_f - 6, ground)], fill=(90, 100, 90), width=1)
        draw_body(d, rig, mats, (x0 + cw_f // 2, ground), fs, "front")
        d.line([(x0 + cw_f // 2, ground), (x0 + cw_f // 2, ground - chh + 20)], fill=(170, 175, 185), width=1)
        d.text((x0 + 4, ground - chh + 14), "%.2f s" % (p * clip["secs"]), fill=(0, 0, 0))
    img.save(os.path.join(out_dir, "film_%s.png" % clip["move"]))
    # curves over two cycles
    m = 160
    names = [("pelvis height", lambda M: R.apply(M["bricho"], rig.piv["bricho"])[1]),
             ("pelvis sideways (left +)", lambda M: R.apply(M["bricho"], rig.piv["bricho"])[0]),
             ("head top height", lambda M: rig.point(M, "head_top")[1]),
             ("head top sideways", lambda M: rig.point(M, "head_top")[0]),
             ("left sole height", lambda M: rig.point(M, "foot_l")[1]),
             ("right sole height", lambda M: rig.point(M, "foot_p")[1]),
             ("tail tip sideways", lambda M: rig.point(M, "tail_tip")[0]),
             ("tail tip height", lambda M: rig.point(M, "tail_tip")[1])]
    cw, chc = 900, 110
    img = Image.new("RGB", (cw + 220, chc * len(names) + 30), (250, 250, 250))
    d = ImageDraw.Draw(img)
    d.text((4, 4), "%s over two cycles (%.1f s); grey lines at the footfalls" % (clip["move"], 2 * clip["secs"]), fill=(0, 0, 0))
    falls = [e["phase"] for e in clip["events"] if e["name"].endswith("_down")]
    vals = []
    for j in range(m + 1):
        M = at(frames, (2.0 * j / m) % 1.0)
        vals.append([float(f(M)) for _nm, f in names])
    for k, (nm, _f) in enumerate(names):
        y0 = 30 + chc * k
        col = [v[k] for v in vals]
        lo, hi = min(col), max(col)
        span = max(hi - lo, 1e-6)
        for ph in falls:
            for cyc in (0, 1):
                x = 200 + int(cw * (ph + cyc) / 2.0)
                d.line([(x, y0 + 4), (x, y0 + chc - 8)], fill=(200, 200, 200))
        pts = [(200 + int(cw * j / m), y0 + chc - 10 - int((chc - 20) * (v - lo) / span)) for j, v in enumerate(col)]
        d.line(pts, fill=(40, 60, 160), width=2)
        d.text((4, y0 + 10), nm, fill=(0, 0, 0))
        d.text((4, y0 + 26), "%.2f .. %.2f m" % (lo, hi), fill=(80, 80, 80))
    img.save(os.path.join(out_dir, "curves_%s.png" % clip["move"]))

if __name__ == "__main__":
    main()
