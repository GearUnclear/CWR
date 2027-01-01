"""Draws the real mesh posed by a clip, flat shaded, without Blender or the game.

  python mesh_frames.py <model.p3d> <anim dir> <out dir> [--clips ded_walk,ded_die] [--cols 8] [--views side,front,top]
        [--lod 0] [--px 160]

One PNG per clip: rows are views (side from his right, front, three quarter, top), columns are moments
spread over the clip (a loop: one cycle; a one-shot: start to end). The skinning is the engine's (p3d_pose:
the straight blend of the two keys round a phase and the weighted bone sum). Grey clay, one light; a
ground line. For judging shape and motion on the real body quickly; motion_render.py (Blender) is the
textured version.
"""
import argparse
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "integration", "addon", "models")))
import p3d_pose as pp  # noqa: E402

VIEWS = {
    "side": (np.array([0.0, 0.0, -1.0]), np.array([1.0, 0.0, 0.0])),      # screen x = his forward; depth = his left
    "front": (np.array([1.0, 0.0, 0.0]), np.array([0.0, 0.0, -1.0])),     # facing us: screen x = his left... mirrored below
    "quarter": (None, None),
    "top": (None, None),
}


def basis(view):
    if view == "side":          # from his right: he faces right on the page
        return np.array([0.0, 0.0, -1.0]), np.array([0.0, 1.0, 0.0]), np.array([1.0, 0.0, 0.0])
    if view == "front":         # he faces us: his left on the page's right
        return np.array([1.0, 0.0, 0.0]), np.array([0.0, 1.0, 0.0]), np.array([0.0, 0.0, 1.0])
    if view == "quarter":
        a = math.radians(50.0)
        sx = np.array([math.cos(a), 0.0, -math.sin(a)])
        depth = np.array([math.sin(a), 0.0, math.cos(a)])
        return sx, np.array([0.0, 1.0, 0.0]), depth
    # top: forward up the page, his left on the left
    return np.array([-1.0, 0.0, 0.0]), np.array([0.0, 0.0, -1.0]), np.array([0.0, -1.0, 0.0])


def draw(d, pts, tris, origin, scale, view, light=np.array([0.35, 0.8, -0.45])):
    sx, sy, depth = basis(view)
    light = light / np.linalg.norm(light)
    a, b, c = pts[tris[:, 0]], pts[tris[:, 1]], pts[tris[:, 2]]
    nrm = np.cross(b - a, c - a)
    ln = np.linalg.norm(nrm, axis=1)
    ok = ln > 1e-9
    nrm[ok] /= ln[ok, None]
    facing = nrm @ depth < 0.0                    # toward the camera (depth points away from it)
    z = ((a + b + c) / 3.0) @ depth
    order = np.argsort(-z)
    px = lambda p: (origin[0] + scale * (p @ sx), origin[1] - scale * (p @ sy))
    ax, ay = px(a)
    bx, by = px(b)
    cx, cy = px(c)
    shade = 0.35 + 0.65 * np.clip(nrm @ light, 0.0, 1.0)
    for i in order:
        if not facing[i]:
            continue
        g = int(70 + 150 * shade[i])
        d.polygon([(ax[i], ay[i]), (bx[i], by[i]), (cx[i], cy[i])], fill=(g, g - 6, g + 8))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("p3d")
    ap.add_argument("anim")
    ap.add_argument("out")
    ap.add_argument("--clips", default="ded_walk,ded_roar,ded_swat,ded_stomp,gar_tailsweep,ded_beamrise,ded_beamhold,ded_flinch,ded_die,ded_dead,ded_idle")
    ap.add_argument("--cols", type=int, default=8)
    ap.add_argument("--views", default="side,front,quarter,top")
    ap.add_argument("--lod", type=int, default=0)
    ap.add_argument("--px", type=int, default=170)
    ap.add_argument("--phases", default="", help="comma separated phases instead of --cols even ones")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    model = pp.load(a.p3d)
    lod = model.visual[a.lod]
    H = float(lod.points[:, 1].max())
    scale = a.px / H
    views = [v for v in a.views.split(",") if v]
    cw, ch = int(scale * H * 1.5), int(scale * H * 1.3)
    for stem in [c for c in a.clips.split(",") if c]:
        path = os.path.join(a.anim, stem + ".rtm")
        if not os.path.exists(path):
            continue
        clip = pp.read_clip(path)
        pose = pp.Pose(lod, clip)
        looped = stem in ("ded_walk", "ded_idle", "ded_turnl", "ded_turnr", "ded_beamhold", "ded_dormant")
        if a.phases:
            phases = [float(x) for x in a.phases.split(",")]
        elif stem == "ded_dead":
            phases = [0.0]
        else:
            n = a.cols
            phases = [i / n for i in range(n)] if looped else [i / (n - 1) for i in range(n)]
        img = Image.new("RGB", (cw * len(phases), ch * len(views) + 20), (196, 206, 216))
        d = ImageDraw.Draw(img)
        d.text((4, 4), "%s on %s" % (stem, os.path.basename(a.p3d)), fill=(0, 0, 0))
        for c, ph in enumerate(phases):
            pts = pose.at(ph)
            for r, view in enumerate(views):
                if view == "top":
                    origin = (cw * c + cw // 2, 20 + ch * r + ch // 2)
                else:
                    origin = (cw * c + cw // 2, 20 + ch * (r + 1) - int(0.08 * ch))
                    d.line([(cw * c, origin[1]), (cw * (c + 1) - 4, origin[1])], fill=(80, 95, 80), width=2)
                draw(d, pts, lod.tris, origin, scale, view)
                if r == 0:
                    d.text((cw * c + 4, 22), "phase %.2f" % ph, fill=(0, 0, 0))
        out = os.path.join(a.out, "mesh_%s.png" % stem)
        img.save(out)
        print(out)


if __name__ == "__main__":
    main()
