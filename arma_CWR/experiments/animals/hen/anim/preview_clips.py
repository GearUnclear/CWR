"""Draws the clips on the hen without the game (Blender 4.3, headless).

  blender --background <model dir>/hen.blend --python preview_clips.py -- <rtm dir> <out dir> [clips] [--every N]
          [--views side,q34,front,low] [--res 640x480]

Skins LOD0 the way the engine does (linear blend of the RTM matrices with the vertex group weights, at most 3
per vertex here), moves the unit forward by the clip's step (so a planted foot must stand still in the frame),
renders each frame with Workbench (textured, flat studio light), and writes <out>/<clip>_<view>/####.png plus
<out>/<clip>_stats.json with the lowest skinned vertex over the ground per frame (sinking or floating).
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d")))
import rtm_io  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:]
RTM_DIR, OUT = argv[0], argv[1]
CLIPS = None
EVERY = 1
VIEWS = ["side", "q34"]
RES = (640, 480)
i = 2
while i < len(argv):
    if argv[i] == "--every":
        EVERY = int(argv[i + 1]); i += 2
    elif argv[i] == "--views":
        VIEWS = argv[i + 1].split(","); i += 2
    elif argv[i] == "--res":
        RES = tuple(int(x) for x in argv[i + 1].split("x")); i += 2
    else:
        CLIPS = argv[i].split(","); i += 1
os.makedirs(OUT, exist_ok=True)

SWAP = np.array([[1, 0, 0], [0, 0, 1], [0, 1, 0]], float)


def mat_build(m):
    """RTM 12 floats (file space) -> 3x4 in build space."""
    R = np.array([[m[0], m[3], m[6]], [m[1], m[4], m[7]], [m[2], m[5], m[8]]])
    t = np.array([m[9], m[10], m[11]])
    Rb = SWAP @ R @ SWAP
    tb = SWAP @ t
    return Rb, tb


ob = bpy.data.objects["hen_lod0"]
me = ob.data
rest = np.array([v.co[:] for v in me.vertices])
names = {g.index: g.name for g in ob.vertex_groups}
W = []
for v in me.vertices:
    gs = sorted([(g.weight, names[g.group]) for g in v.groups], reverse=True)[:4]
    tot = sum(w for w, _ in gs) or 1.0
    W.append([(n, w / tot) for w, n in gs])
WB = {}
for vi, ws in enumerate(W):
    for n, w in ws:
        WB.setdefault(n, np.zeros(len(rest)))[vi] = w
for o in bpy.data.objects:
    if o.type == "MESH" and o is not ob:
        o.hide_render = True

sc = bpy.context.scene
sc.render.engine = "BLENDER_WORKBENCH"
sc.display.shading.light = "STUDIO"
sc.display.shading.color_type = "TEXTURE"
sc.display.shading.show_shadows = True
sc.render.resolution_x, sc.render.resolution_y = RES
sc.render.film_transparent = False
sc.display.shading.background_type = "VIEWPORT"
bpy.ops.mesh.primitive_plane_add(size=6)
floor = bpy.context.active_object
fm = bpy.data.materials.new("floorm")
fm.diffuse_color = (0.35, 0.33, 0.30, 1)
floor.data.materials.append(fm)
# a grid of thin lines on the floor so a sliding foot shows
for k in range(-30, 31):
    for axis in (0, 1):
        bpy.ops.mesh.primitive_cube_add(size=1)
        c = bpy.context.active_object
        c.scale = (6, 0.0015, 0.0005) if axis == 0 else (0.0015, 6, 0.0005)
        c.location = (0, k * 0.05, 0.0002) if axis == 0 else (k * 0.05, 0, 0.0002)
        c.data.materials.append(fm)
        c.color = (0.2, 0.2, 0.2, 1)
cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.lens = 50

VIEW = {"side": (90, 6, 1.1, 0.18), "q34": (35, 12, 1.1, 0.18), "front": (0, 5, 1.1, 0.18), "low": (60, 2, 0.6, 0.12),
        "head": (25, 3, 0.55, 0.33), "leg_side": (95, 4, 0.40, 0.10), "leg_front": (20, 6, 0.40, 0.10),
        "leg_below": (60, -14, 0.40, 0.11), "leg_back": (160, 8, 0.40, 0.10)}


def place_cam(view, center):
    az, el, d, tz = VIEW[view]
    a, e = math.radians(az), math.radians(el)
    t = Vector((center[0], center[1] + (-0.11 if view == "head" else 0.0), tz))
    cam.location = (t.x + d * math.sin(a) * math.cos(e), t.y - d * math.cos(a) * math.cos(e), t.z + d * math.sin(e))
    cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()


files = sorted(f for f in os.listdir(RTM_DIR) if f.endswith(".rtm"))
for f in files:
    clip = f[:-4]
    if CLIPS and clip not in CLIPS:
        continue
    anim = rtm_io.read_rtm(os.path.join(RTM_DIR, f))
    bones = list(anim.bone_names) if hasattr(anim, "bone_names") else [b for b in anim.bones]
    step = np.array(anim.step if hasattr(anim, "step") else (0, 0, 0), float)
    step_b = SWAP @ step
    stats = []
    nfr = len(anim.frames)
    for vname in VIEWS:
        os.makedirs(os.path.join(OUT, "%s_%s" % (clip, vname)), exist_ok=True)
    for fi in range(0, nfr, EVERY):
        fr = anim.frames[fi]
        mats = {b: mat_build(m) for b, m in zip(bones, fr.matrices)}
        adv = step_b * fr.time
        pos = np.zeros_like(rest)
        for n, w in WB.items():
            R, t = mats.get(n, (np.eye(3), np.zeros(3)))
            pos += w[:, None] * (rest @ R.T + t)
        pos += adv
        me.vertices.foreach_set("co", pos.ravel())
        me.update()
        stats.append({"t": fr.time, "zmin": float(pos[:, 2].min())})
        center = (0.0, adv[1] if abs(adv[1]) < 0.5 else adv[1], 0)
        for vname in VIEWS:
            place_cam(vname, (0.0, adv[1] * 0.5, 0))
            sc.render.filepath = os.path.join(OUT, "%s_%s" % (clip, vname), "%04d.png" % fi)
            bpy.ops.render.render(write_still=True)
    me.vertices.foreach_set("co", rest.ravel())
    me.update()
    with open(os.path.join(OUT, clip + "_stats.json"), "w") as fh:
        json.dump({"clip": clip, "frames": stats, "zmin": min(s["zmin"] for s in stats)}, fh, indent=1)
    print("[preview] %s %d frames zmin %.4f" % (clip, len(stats), min(s["zmin"] for s in stats)), flush=True)
