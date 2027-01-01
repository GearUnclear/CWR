"""The white hen (UDHen) and the canteen cup (UDCanteenCup), from nothing (Blender 4.3, headless).

  blender --background --factory-startup --python build_hen.py -- --out <dir> [--tex 2048] [--render 1]

Build space: metres, x = the hen's left, y = back (she faces -y), z = up, origin on the ground between the feet
(anim/hen_skel.py holds the joints). Every part is a signed distance field (gsdf.py, copied from the Garagon
art lane) meshed by surface nets, decimated, weighted to the skeleton by distance to bone segments, then joined.
One texture sheet, hen_co, painted in numpy from Cycles bakes of each texel's position, normal, part code and
ambient occlusion: overlapping feathers with barbs and grime, red comb and face, yellow beak and legs.

Writes into <out>:
  hen.blend, hen.p3d, hen_rest.json, hen_co.png, hen_export.json
  canteen_cup.p3d, cup_co.png
  renders\\*.png (model views), build.log
Nothing here reads a Bohemia file.
"""
import json
import math
import os
import sys
import time

import bmesh
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "anim"))
ENGINE_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
ADDON_DIR = os.path.join(ENGINE_ROOT, "apps", "tools", "BlenderAddon")

import gsdf as G  # noqa: E402
import hen_skel as S  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OPT = {"out": None, "tex": "2048", "render": "1", "lod0": "6000", "turn": "0"}
i = 0
while i < len(argv):
    k = argv[i].lstrip("-")
    if k not in OPT:
        raise SystemExit("unknown option " + argv[i])
    OPT[k] = argv[i + 1]
    i += 2
OUT = os.path.abspath(OPT["out"])
os.makedirs(os.path.join(OUT, "renders"), exist_ok=True)
TEX = int(OPT["tex"])
LOGF = open(os.path.join(OUT, "build.log"), "w", encoding="utf-8")
T0 = time.time()
ADDON = "udhen"


def log(msg):
    line = "[hen %6.1fs] %s" % (time.time() - T0, msg)
    print(line, flush=True)
    LOGF.write(line + "\n")
    LOGF.flush()


NOISE = G.Noise(seed=11)

# part codes (painted per code)
C_BODY, C_WING, C_TAIL, C_RED, C_BEAK, C_EYE, C_LEG, C_DRUM = 1, 2, 3, 4, 5, 6, 7, 8


# ------------------------------------------------------------------------------------------------
# fields
# ------------------------------------------------------------------------------------------------
def body_base(p):
    d = G.sd_ellipsoid(p, (0, 0.010, 0.232), (0.067, 0.125, 0.078), rot=(12, 0, 0))
    d = G.smin(d, G.sd_ellipsoid(p, (0, -0.050, 0.226), (0.062, 0.068, 0.070)), 0.03)
    d = G.smin(d, G.sd_ellipsoid(p, (0, 0.075, 0.262), (0.058, 0.070, 0.052), rot=(20, 0, 0)), 0.03)
    d = G.smin(d, G.sd_ellipsoid(p, (0, 0.045, 0.186), (0.055, 0.070, 0.045)), 0.03)
    for sx in (1.0, -1.0):
        d = G.smin(d, G.sd_ellipsoid(p, (0.040 * sx, 0.000, 0.168), (0.026, 0.034, 0.030)), 0.02)
    d = G.smin(d, G.sd_ellipsoid(p, (0, -0.066, 0.262), (0.055, 0.040, 0.050)), 0.03)
    return d


def neck_head(p):
    n = G.sd_round_cone(p, (0, -0.074, 0.268), (0, -0.101, 0.321), 0.036, 0.024)
    n = G.smin(n, G.sd_round_cone(p, (0, -0.101, 0.321), (0, -0.114, 0.349), 0.026, 0.0185), 0.01)
    h = G.sd_ellipsoid(p, (0, -0.122, 0.3565), (0.0185, 0.026, 0.0205))
    return G.smin(n, h, 0.012)


def body_field(p):
    d = G.smin(body_base(p), neck_head(p), 0.026)
    z, y = p[:, 2], p[:, 1]
    head_w = G.smoothstep(0.300, 0.335, z) * G.smoothstep(-0.085, -0.105, y)
    lump = NOISE.fbm(p, 0.016, octaves=2) * 0.0016 * (1.0 - 0.85 * head_w)
    under = G.smoothstep(0.215, 0.165, z) * (1.0 - head_w)
    fluff = NOISE.fbm(p + 3.7, 0.009, octaves=2) * 0.0032 * under
    # neck hackles: a ruff of loose feather ends round the neck base
    ruff = G.smoothstep(0.035, 0.0, np.abs(z - 0.282)) * G.smoothstep(-0.03, -0.07, y) * (1 - head_w)
    hack = NOISE.fbm(p * np.array([1.0, 1.0, 0.35]) + 8.1, 0.006, octaves=1) * 0.0025 * ruff
    return d + lump + fluff + hack


def wing_field(p):
    """Left wing: a plate that hugs the body, proud of it, teardrop shaped on the flank."""
    b = body_base(p)
    shell = np.abs(b - 0.0013) - 0.0050
    m1 = G.sd_ellipsoid(p, (0.07, 0.022, 0.248), (0.2, 0.090, 0.041), rot=(6, 0, 0))
    m2 = G.sd_ellipsoid(p, (0.07, 0.092, 0.255), (0.2, 0.050, 0.021), rot=(10, 0, 0))
    mask = G.smin(m1, m2, 0.012)
    # scalloped primary tips at the rear
    y, z = p[:, 1], p[:, 2]
    mask = mask + 0.0022 * np.maximum(0.0, np.sin(z * 2 * math.pi / 0.0075)) * G.smoothstep(0.06, 0.12, y)
    mask = G.smax(mask, 0.022 - p[:, 0], 0.004)
    return G.smax(shell, mask, 0.0025)


def tail_field(p):
    a = G.sd_ellipsoid(p, (0.008, 0.146, 0.305), (0.0085, 0.030, 0.068), rot=(-28, -12, 0))
    b = G.sd_ellipsoid(p, (-0.008, 0.146, 0.305), (0.0085, 0.030, 0.068), rot=(-28, 12, 0))
    a = G.smin(a, G.sd_round_cone(p, (0.006, 0.150, 0.300), (0.002, 0.182, 0.368), 0.016, 0.003), 0.01)
    b = G.smin(b, G.sd_round_cone(p, (-0.006, 0.150, 0.300), (-0.002, 0.182, 0.368), 0.016, 0.003), 0.01)
    d = G.smin(a, b, 0.006)
    d = G.smin(d, G.sd_ellipsoid(p, (0, 0.120, 0.272), (0.030, 0.032, 0.030)), 0.012)
    # feather ends: ragged top
    top = G.smoothstep(0.31, 0.35, p[:, 2])
    d = d + top * 0.0025 * np.maximum(0.0, np.sin(p[:, 0] * 2 * math.pi / 0.006 + p[:, 1] * 300))
    return d


def leg_field(p):
    k, h, f = S.PIV_L["lstehno"], S.PIV_L["lholen"], S.PIV_L["lchodidlo"]
    d = G.sd_round_cone(p, h, f, 0.0068, 0.0052)
    d = G.smin(d, G.sd_ellipsoid(p, h, (0.0068, 0.0075, 0.0072)), 0.004)
    # the tibia stub: the scaly leg runs on up from the hock into the feathered drumstick (no air gap)
    d = G.smin(d, G.sd_round_cone(p, h, (k[0], 0.016, 0.124), 0.0066, 0.0070), 0.003)
    pad = G.sd_ellipsoid(p, (f[0], f[1] - 0.004, 0.0085), (0.0085, 0.0095, 0.0060))
    d = G.smin(d, pad, 0.004)
    for name, tip in S.TOES_L.items():
        r0 = S.TOE_R0 * (0.85 if name == "hind" else 1.0)
        base = (f[0], f[1], 0.0068)
        d = G.smin(d, G.sd_round_cone(p, base, tip, r0, S.TOE_R1), 0.003)
        # claw: a short cone past the tip
        tv = np.array(tip) - np.array(base)
        tv[2] = 0
        tv = tv / np.linalg.norm(tv)
        ct = (tip[0] + tv[0] * 0.0065, tip[1] + tv[1] * 0.0065, 0.0018)
        d = G.smin(d, G.sd_round_cone(p, tip, ct, S.TOE_R1 * 0.8, 0.0006), 0.0015)
    # spur stub on the back of the shank
    d = G.smin(d, G.sd_round_cone(p, (h[0], 0.003, 0.035), (h[0], 0.009, 0.034), 0.0025, 0.0012), 0.002)
    d = np.maximum(d, -p[:, 2] + 0.0004)
    return d


def drum_field(p):
    # the feathered drumstick runs down over the top of the hock (it overlaps the tibia stub of the leg mesh)
    d = G.sd_round_cone(p, (0.040, -0.006, 0.170), (0.040, 0.0225, 0.1015), 0.022, 0.0084)
    z = p[:, 2]
    d = d + NOISE.fbm(p + 1.3, 0.005, octaves=2) * 0.0026 * G.smoothstep(0.106, 0.130, z)
    return d


def comb_field(p):
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    y0, y1 = -0.150, -0.095
    u = np.clip((y - y0) / (y1 - y0), 0, 1)
    env = np.sin(np.pi * u) ** 0.8
    spikes = (0.5 + 0.5 * np.cos(2 * np.pi * (5 * u - 0.5))) ** 1.6
    ztop = 0.371 + env * (0.0105 + 0.0105 * spikes * (0.6 + 0.4 * env))
    # a slight flop to her right towards the top
    xc = -0.0035 * np.clip((z - 0.376) / 0.022, 0, 1) ** 2
    th = 0.0023 * (1.0 - 0.50 * np.clip((z - 0.372) / 0.020, 0, 1))
    d = np.maximum.reduce([np.abs(x - xc) - th, 0.364 - z, (z - ztop) * 0.8, (y0 - y), (y - y1)])
    return d - 0.0009 + NOISE.fbm(p + 4.4, 0.0025, octaves=1) * 0.0003


def wattle_field(p):
    d = G.sd_ellipsoid(p, (0.0058, -0.1375, 0.3335), (0.0050, 0.0085, 0.0125), rot=(-12, 4, 0))
    d = G.smin(d, G.sd_ellipsoid(p, (-0.0058, -0.1375, 0.3335), (0.0050, 0.0085, 0.0125), rot=(-12, -4, 0)), 0.002)
    return d + NOISE.fbm(p + 9.0, 0.003, octaves=1) * 0.0006


def beak_upper(p):
    q = p * np.array([1.18, 1.0, 1.0])
    d = G.sd_round_cone(q, (0, -0.135, 0.3565), (0, -0.157, 0.3530), 0.0074, 0.0028)
    d = G.smin(d, G.sd_round_cone(q, (0, -0.157, 0.3530), (0, -0.1655, 0.3475), 0.0028, 0.0009), 0.002)
    return d


def beak_lower(p):
    q = p * np.array([1.2, 1.0, 1.0])
    d = G.sd_round_cone(q, (0, -0.135, 0.3495), (0, -0.1585, 0.3480), 0.0056, 0.0010)
    return d


def eye_field(p):
    return np.linalg.norm(p - np.array([0.0166, -0.1292, 0.3612]), axis=1) - 0.0052


# ------------------------------------------------------------------------------------------------
# meshing
# ------------------------------------------------------------------------------------------------
def mesh_from_field(fn, lo, hi, step):
    lo = np.asarray(lo, float)
    hi = np.asarray(hi, float)
    n = np.ceil((hi - lo) / step).astype(int) + 1
    xs = [lo[a] + np.arange(n[a]) * step for a in range(3)]
    X, Y, Z = np.meshgrid(*xs, indexing="ij")
    pts = np.stack([X.ravel(), Y.ravel(), Z.ravel()], axis=1)
    F = np.empty(len(pts))
    chunk = 400000
    for s in range(0, len(pts), chunk):
        F[s:s + chunk] = fn(pts[s:s + chunk])
    F = F.reshape(n)
    verts, quads = G.surface_nets(F, lo, step)
    return verts, quads


def make_obj(name, verts, quads, mirror=False):
    v = np.array(verts, float)
    q = np.array(quads, int)
    if mirror:
        v = v * np.array([-1.0, 1.0, 1.0])
        q = q[:, ::-1]
    me = bpy.data.meshes.new(name)
    me.from_pydata(v.tolist(), [], q.tolist())
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def decimate(ob, target_faces):
    nf = len(ob.data.polygons)
    if nf <= target_faces:
        return
    m = ob.modifiers.new("dec", "DECIMATE")
    m.decimate_type = "COLLAPSE"
    m.ratio = target_faces / nf
    m.use_collapse_triangulate = True
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=m.name)


def smooth(ob, iters=2, factor=0.5):
    m = ob.modifiers.new("sm", "SMOOTH")
    m.iterations = iters
    m.factor = factor
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=m.name)


def seg_dist(P, a, b):
    a = np.asarray(a)
    b = np.asarray(b)
    ab = b - a
    t = np.clip(((P - a) @ ab) / (ab @ ab), 0, 1)
    return np.linalg.norm(P - (a + t[:, None] * ab[None, :]), axis=1)


def set_weights(ob, bones, sigma=0.018, fixed=None, keep=3):
    """Distance weights to bone segments (S.SEGS, or a point pivot for bones without one)."""
    P = np.array([v.co[:] for v in ob.data.vertices])
    if fixed is not None:
        W = fixed(P)
    else:
        W = {}
        for b in bones:
            if b in S.SEGS:
                d = seg_dist(P, *S.SEGS[b])
            else:
                d = np.linalg.norm(P - np.array(S.PIVOTS[b]), axis=1)
            W[b] = np.exp(-(d / sigma) ** 2) + 1e-6
    names = list(W.keys())
    M = np.stack([W[n] for n in names], axis=1)
    order = np.argsort(-M, axis=1)
    groups = {n: ob.vertex_groups.get(n) or ob.vertex_groups.new(name=n) for n in names}
    for vi in range(len(P)):
        idx = order[vi, :keep]
        w = M[vi, idx]
        w = w / w.sum()
        for j, wt in zip(idx, w):
            if wt >= 0.04:
                groups[names[j]].add([vi], float(wt), "REPLACE")
    return ob


def tag_code(ob, code):
    me = ob.data
    a = me.attributes.get("ud_code") or me.attributes.new("ud_code", "INT", "FACE")
    for d in a.data:
        d.value = code


def build_part(name, field, lo, hi, step, faces, code, bones=None, sigma=0.018, fixed=None, mirror=False,
               smooth_it=1):
    v, q = mesh_from_field(field, lo, hi, step)
    ob = make_obj(name, v, q, mirror)
    if smooth_it:
        smooth(ob, smooth_it, 0.5)
    raw = len(ob.data.polygons)
    decimate(ob, faces)
    tag_code(ob, code)
    if bones or fixed:
        set_weights(ob, bones, sigma, fixed)
    log("part %-12s %7d quads -> %5d faces" % (name, raw, len(ob.data.polygons)))
    return ob


def ramp(x, a, b):
    return np.clip((x - a) / (b - a), 0.0, 1.0)


def wing_weights(side):
    s = "l" if side == "l" else "p"

    def fn(P):
        y = P[:, 1]
        w_b = 1.0 - ramp(y, -0.030, 0.020)
        w_r = ramp(y, 0.045, 0.085)
        w_l = np.clip(1.0 - w_b - w_r, 0, 1)
        root = 1.0 - ramp(y, -0.060, -0.035)
        return {s + "rameno": root * 0.5 + 1e-6, s + "biceps": w_b * (1 - 0.5 * root) + 1e-6,
                s + "loket": w_l + 1e-6, s + "ruka": w_r + 1e-6}
    return fn


def build_hen():
    parts = []
    lodf = int(OPT["lod0"]) / 7000.0
    body = build_part("body", body_field, (-0.09, -0.165, 0.125), (0.09, 0.165, 0.405), 0.0022,
                      int(3900 * lodf), C_BODY,
                      ["bricho", "zebra", "hrudnik", "krk", "hen_neck2", "hlava"], sigma=0.022)
    parts.append(body)
    for side, mir in (("l", False), ("p", True)):
        w = build_part("wing_" + side, wing_field, (0.010, -0.085, 0.185), (0.100, 0.150, 0.315), 0.0012,
                       int(520 * lodf), C_WING, fixed=wing_weights(side), mirror=mir, smooth_it=1)
        parts.append(w)
        leg = build_part("leg_" + side, leg_field, (0.008, -0.080, 0.0), (0.078, 0.040, 0.134), 0.0008,
                         int(560 * lodf), C_LEG, fixed=leg_weights(side), mirror=mir, smooth_it=1)
        parts.append(leg)
        dr = build_part("drum_" + side, drum_field, (0.004, -0.042, 0.085), (0.076, 0.050, 0.215), 0.0014,
                        int(260 * lodf), C_DRUM, fixed=drum_weights(side), mirror=mir, smooth_it=1)
        parts.append(dr)
    parts.append(build_part("tail", tail_field, (-0.05, 0.080, 0.225), (0.05, 0.215, 0.395), 0.0013,
                            int(420 * lodf), C_TAIL, fixed=lambda P: {"hen_tail": 1.0 - 0.6 * (1 - ramp(P[:, 2], 0.262, 0.285)),
                                                                      "bricho": 0.6 * (1 - ramp(P[:, 2], 0.262, 0.285)) + 1e-6}))
    parts.append(build_part("comb", comb_field, (-0.010, -0.156, 0.358), (0.010, -0.088, 0.404), 0.0005,
                            int(380 * lodf), C_RED, fixed=lambda P: {"hlava": np.ones(len(P))}))
    parts.append(build_part("wattle", wattle_field, (-0.014, -0.150, 0.316), (0.014, -0.126, 0.352), 0.0006,
                            int(160 * lodf), C_RED, fixed=lambda P: {"hen_wattle": ramp(P[:, 2], 0.344, 0.338) + 1e-6,
                                                                     "hlava": 1.0 - ramp(P[:, 2], 0.344, 0.338) + 1e-6}))
    parts.append(build_part("beak_u", beak_upper, (-0.010, -0.170, 0.343), (0.010, -0.126, 0.367), 0.0005,
                            int(160 * lodf), C_BEAK, fixed=lambda P: {"hlava": np.ones(len(P))}))
    parts.append(build_part("beak_l", beak_lower, (-0.008, -0.162, 0.340), (0.008, -0.127, 0.358), 0.0005,
                            int(90 * lodf), C_BEAK, fixed=lambda P: {"hen_beak": np.ones(len(P))}))
    for side, mir in (("l", False), ("p", True)):
        e = build_part("eye_" + side, eye_field, (0.008, -0.138, 0.352), (0.026, -0.120, 0.371), 0.0005,
                       int(90 * lodf), C_EYE, fixed=lambda P: {"hlava": np.ones(len(P))}, mirror=mir, smooth_it=0)
        parts.append(e)
    # join
    for o in bpy.context.view_layer.objects:
        o.select_set(o in parts)
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.join()
    hen = body
    hen.name = "hen_hi"
    for p in hen.data.polygons:
        p.use_smooth = True
    log("joined: %d faces, %d verts" % (len(hen.data.polygons), len(hen.data.vertices)))
    return hen


def leg_weights(side):
    s = "l" if side == "l" else "p"
    f = S.PIV_L["lchodidlo"]

    def fn(P):
        x = np.abs(P[:, 0])
        y, z = P[:, 1], P[:, 2]
        foot = 1.0 - ramp(z, 0.012, 0.022)
        shank = 1.0 - foot
        # above the hock the stub follows the drumstick, blended over the joint so it bends and never splits
        up = ramp(z, 0.093, 0.108)
        shank = shank * (1.0 - up)
        # toe tips past the curl pivot go with lprsty (front toes only)
        toe = ramp(-(y - f[1]), 0.016, 0.030) * foot
        return {s + "holen": shank + 1e-6, s + "chodidlo": foot * (1 - toe) + 1e-6, s + "prsty": toe + 1e-6,
                s + "stehno": up + 1e-6}
    return fn


def drum_weights(side):
    s = "l" if side == "l" else "p"

    def fn(P):
        z = P[:, 2]
        low = 1.0 - ramp(z, 0.095, 0.112)
        return {s + "stehno": 1.0 - 0.5 * low + 1e-6, s + "holen": 0.5 * low + 1e-6}
    return fn


# ------------------------------------------------------------------------------------------------
# UVs, bakes, paint
# ------------------------------------------------------------------------------------------------
def uv_unwrap(ob, margin=0.003):
    bpy.context.view_layer.objects.active = ob
    for o in bpy.context.view_layer.objects:
        o.select_set(o is ob)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60.0), island_margin=margin, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=margin, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")


def code_color_attr(ob):
    me = ob.data
    codes = np.zeros(len(me.polygons), dtype=np.int64)
    me.attributes["ud_code"].data.foreach_get("value", codes)
    ca = me.color_attributes.get("ud_codec") or me.color_attributes.new("ud_codec", "FLOAT_COLOR", "CORNER")
    cols = np.zeros((len(me.loops), 4), dtype=np.float32)
    for p in me.polygons:
        cols[p.loop_start:p.loop_start + p.loop_total, 0] = codes[p.index] / 16.0
        cols[p.loop_start:p.loop_start + p.loop_total, 3] = 1.0
    ca.data.foreach_set("color", cols.ravel())


def bake(ob, mat, size, what, samples=1, ao_dist=0.05):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.render.bake.margin = 8
    sc.render.bake.margin_type = "EXTEND"
    img = bpy.data.images.new("bake_" + what, size, size, alpha=True, float_buffer=True)
    img.colorspace_settings.name = "Non-Color"
    img.generated_color = (0, 0, 0, 0)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.nodes.active = tex
    if what in ("pos", "nrm", "code"):
        em = nt.nodes.new("ShaderNodeEmission")
        nt.links.new(em.outputs[0], out.inputs[0])
        if what == "code":
            at = nt.nodes.new("ShaderNodeAttribute")
            at.attribute_name = "ud_codec"
            nt.links.new(at.outputs["Color"], em.inputs[0])
        else:
            geo = nt.nodes.new("ShaderNodeNewGeometry")
            vm = nt.nodes.new("ShaderNodeVectorMath")
            vm.operation = "MULTIPLY_ADD"
            if what == "pos":
                vm.inputs[1].default_value = (2.0, 2.0, 2.0)
                vm.inputs[2].default_value = (0.5, 0.5, 0.25)
                nt.links.new(geo.outputs["Position"], vm.inputs[0])
            else:
                vm.inputs[1].default_value = (0.5, 0.5, 0.5)
                vm.inputs[2].default_value = (0.5, 0.5, 0.5)
                nt.links.new(geo.outputs["Normal"], vm.inputs[0])
            nt.links.new(vm.outputs[0], em.inputs[0])
    else:
        bs = nt.nodes.new("ShaderNodeBsdfDiffuse")
        nt.links.new(bs.outputs[0], out.inputs[0])
    bpy.context.view_layer.objects.active = ob
    for o in bpy.context.view_layer.objects:
        o.select_set(o is ob)
    if what == "ao":
        sc.world = sc.world or bpy.data.worlds.new("w")
        sc.world.light_settings.distance = ao_dist
        bpy.ops.object.bake(type="AO", margin=8, use_clear=True)
    else:
        bpy.ops.object.bake(type="EMIT", margin=8, use_clear=True)
    buf = np.empty(size * size * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    bpy.data.images.remove(img)
    log("baked %s %d" % (what, size))
    return buf.reshape(size, size, 4)


def srgb(c):
    return np.array(c, dtype=np.float32)


def mix(a, b, t):
    t = np.asarray(t, dtype=np.float32)[..., None]
    return a * (1.0 - t) + b * t


def normalize(v):
    return v / np.maximum(np.linalg.norm(v, axis=1, keepdims=True), 1e-9)


def tangent(f, N):
    f = f - (f * N).sum(1, keepdims=True) * N
    return normalize(f)


WHITE = srgb((0.885, 0.862, 0.880))
COOL = srgb((0.60, 0.62, 0.65))
CREAM = srgb((0.90, 0.86, 0.75))
DIRT = srgb((0.56, 0.49, 0.40))
RED = srgb((0.70, 0.095, 0.085))
RED_HI = srgb((0.86, 0.25, 0.20))
RED_DARK = srgb((0.38, 0.04, 0.05))
LOBE = srgb((0.93, 0.85, 0.79))
HORN = srgb((0.84, 0.71, 0.40))
HORN_TIP = srgb((0.58, 0.48, 0.32))
YELLOW = srgb((0.86, 0.68, 0.24))
YELLOW_DARK = srgb((0.55, 0.40, 0.14))
CLAW = srgb((0.76, 0.70, 0.56))
IRIS = srgb((0.86, 0.48, 0.10))
IRIS_DARK = srgb((0.55, 0.24, 0.05))
PUPIL = srgb((0.03, 0.02, 0.02))


def feather_tone(P, N, flow, size, seed, dark=0.84, barb=0.0009):
    f = tangent(flow, N)
    f1, f2, cid, delta = G.cellular(P, size, seed=seed, jitter=0.9, with_delta=True)
    along = (delta * f).sum(1) / size
    edge = f2 - f1
    cres = G.smoothstep(0.075, 0.0, edge) * G.smoothstep(0.10, 0.45, along)
    base = 1.0 - 0.085 * G.smoothstep(0.30, -0.65, along)
    tone = base * (1.0 - (1.0 - dark) * cres) * (1.0 + 0.03 * (cid - 0.5))
    g = normalize(np.cross(N, f))
    ph = (P * g).sum(1) / barb + 2.5 * NOISE.value(P / 0.004)
    tone = tone * (0.965 + 0.035 * (0.5 + 0.5 * np.sin(2 * np.pi * ph)))
    shaft = G.smoothstep(0.05, 0.0, np.abs(((delta * g).sum(1)) / size)) * G.smoothstep(-0.4, 0.2, along)
    tone = tone * (1.0 - 0.05 * shaft)
    return tone


def paint_feathers(P, N, ao, code):
    x, y, z = P[:, 0], P[:, 1], P[:, 2]
    n = len(P)
    flow = np.tile(np.array([0.0, 1.0, -0.35]), (n, 1))
    neck = G.smoothstep(-0.060, -0.085, y) * G.smoothstep(0.255, 0.285, z)
    fneck = np.array([0.0, 0.040, -0.068])
    flow = mix(flow, np.tile(fneck, (n, 1)), neck)
    breast = G.smoothstep(-0.040, -0.080, y) * G.smoothstep(0.27, 0.23, z)
    flow = mix(flow, np.tile(np.array([0.0, 0.35, -1.0]), (n, 1)), breast)
    low = G.smoothstep(0.205, 0.17, z)
    flow = mix(flow, np.tile(np.array([0.0, 0.5, -1.0]), (n, 1)), low)
    wing = code == C_WING
    tail = code == C_TAIL
    drum = code == C_DRUM
    flow[wing] = (0.0, 1.0, -0.05)
    flow[tail] = (0.0, 0.55, 0.83)
    flow[drum] = (0.0, 0.25, -1.0)
    head = G.smoothstep(0.322, 0.340, z) * G.smoothstep(-0.100, -0.112, y)
    size = 0.011 * (1 - neck) + 0.0072 * neck
    size = size * (1 - head) + 0.0036 * head
    size = np.where(wing, 0.0105, size)
    size = np.where(tail, 0.016, size)
    size = np.where(drum, 0.0065, size)
    # cellular needs one size: quantize into bands and blend
    tone = np.ones(n)
    for s in (0.0036, 0.0072, 0.011, 0.016):
        w = np.clip(1.0 - np.abs(size - s) / (0.5 * s), 0, 1)
        sel = w > 0
        if sel.any():
            t = feather_tone(P[sel], N[sel], flow[sel], s, seed=int(s * 1e4))
            tone[sel] = tone[sel] * (1 - w[sel]) + t * w[sel]
    # primaries and tail feathers: long vanes, an edge line every few millimetres
    prim = wing & (y > 0.045)
    if prim.any():
        ln = np.abs(((z[prim] - 0.25 + 0.02 * y[prim]) / 0.0068) % 1.0 - 0.5)
        tone[prim] *= 1.0 - 0.18 * G.smoothstep(0.08, 0.0, ln) * G.smoothstep(0.045, 0.075, y[prim])
    if tail.any():
        g = normalize(np.cross(N[tail], tangent(flow[tail], N[tail])))
        ln = np.abs(((P[tail] * g).sum(1) / 0.0095) % 1.0 - 0.5)
        # separate tail feathers: a shadowed edge line and a lighter vane between
        tone[tail] *= (1.0 - 0.30 * G.smoothstep(0.08, 0.0, ln)) * (0.96 + 0.06 * G.smoothstep(0.1, 0.45, ln))
    col = WHITE[None, :] * tone[:, None]
    col = mix(col, COOL[None, :] * tone[:, None], np.clip((1 - tone) * 1.6, 0, 0.55))
    col = mix(col, CREAM[None, :] * tone[:, None], 0.35 * neck * G.smoothstep(0.30, 0.27, z))
    # grime: underside, low belly, rump, legs' feather trousers, tail tips
    dn = NOISE.fbm(P + 2.2, 0.030, octaves=3)
    grime = 0.45 * low * (1 - drum) + 0.30 * G.smoothstep(-0.2, -0.7, N[:, 2]) * (1 - 0.7 * drum) + 0.06 * drum
    grime = grime + 0.18 * tail * G.smoothstep(0.32, 0.36, z)
    grime = np.clip(grime * (0.55 + 0.9 * dn), 0, 0.65)
    col = mix(col, DIRT[None, :] * tone[:, None], grime * 0.55)
    # a few random dark smudges (road dust) on the body
    sm = G.smoothstep(0.60, 0.80, NOISE.fbm(P * 1.0 + 11.0, 0.02, octaves=2)) * 0.10
    col = mix(col, DIRT[None, :] * 0.85, sm)
    # face: bare red skin round the eye and down the cheek; pale earlobe
    ax = np.abs(x)
    side = G.smoothstep(0.006, 0.010, ax)
    fe = ((y + 0.1305) / 0.0165) ** 2 + ((z - 0.355) / 0.0145) ** 2
    fe = fe + 0.35 * NOISE.fbm(P + 6.0, 0.0025, octaves=2)
    face = side * G.smoothstep(1.18, 0.70, fe) * (code == C_BODY)
    throat = G.smoothstep(-0.130, -0.135, y) * G.smoothstep(0.348, 0.343, z) * G.smoothstep(0.336, 0.340, z) * (code == C_BODY)
    face = np.maximum(face, throat)
    lobe_e = ((y + 0.1170) / 0.0042) ** 2 + ((z - 0.3480) / 0.0052) ** 2 + 0.25 * NOISE.fbm(P + 2.0, 0.002)
    lobe = side * G.smoothstep(1.15, 0.75, lobe_e) * (code == C_BODY)
    wr = G.cellular(P, 0.0011, seed=21)
    skin = mix(np.tile(RED, (n, 1)), np.tile(RED_HI, (n, 1)), 0.35 * G.smoothstep(0.2, 0.8, NOISE.fbm(P, 0.0025)))
    skin = mix(skin, np.tile(RED_DARK, (n, 1)), 0.40 * G.smoothstep(0.18, 0.0, wr[1] - wr[0]))
    col = mix(col, skin, face)
    col = mix(col, np.tile(LOBE, (n, 1)) * (0.92 + 0.08 * NOISE.fbm(P, 0.001))[:, None], lobe)
    return col


def paint_red(P, N, ao):
    n = len(P)
    pits = G.cellular(P, 0.0016, seed=5)
    pit = G.smoothstep(0.25, 0.0, pits[1] - pits[0])
    t = NOISE.fbm(P, 0.003, octaves=2)
    col = mix(np.tile(RED, (n, 1)), np.tile(RED_HI, (n, 1)), np.clip(0.3 + 0.5 * t + 0.4 * G.smoothstep(0.383, 0.398, P[:, 2]), 0, 0.8))
    col = mix(col, np.tile(RED_DARK, (n, 1)), 0.18 * pit)
    return col


def paint_beak(P, N, ao):
    n = len(P)
    y = P[:, 1]
    col = mix(np.tile(HORN, (n, 1)), np.tile(HORN_TIP, (n, 1)), G.smoothstep(-0.150, -0.164, y))
    col = col * (0.95 + 0.05 * NOISE.fbm(P, 0.002))[:, None]
    ax = np.abs(P[:, 0])
    nos = ((ax - 0.0036) / 0.0016) ** 2 + ((y + 0.1395) / 0.0020) ** 2 + ((P[:, 2] - 0.3586) / 0.0015) ** 2
    col = mix(col, np.tile(srgb((0.12, 0.09, 0.06)), (n, 1)), G.smoothstep(1.2, 0.7, nos))
    return col


def paint_eye(P, N, ao):
    n = len(P)
    c = np.array([0.0166, -0.1292, 0.3612])
    c = np.where(P[:, :1] < 0, c * np.array([-1, 1, 1]), c)
    d = normalize(np.stack([np.sign(P[:, 0]), np.full(n, -0.30), np.full(n, 0.08)], axis=1))
    r = normalize(P - c)
    cs = (r * d).sum(1)
    col = np.tile(srgb((0.30, 0.10, 0.08)), (n, 1))
    col = mix(col, np.tile(IRIS_DARK, (n, 1)), G.smoothstep(0.55, 0.62, cs))
    col = mix(col, np.tile(IRIS, (n, 1)), G.smoothstep(0.66, 0.74, cs) * (0.8 + 0.2 * NOISE.value(P / 0.0006)))
    col = mix(col, np.tile(PUPIL, (n, 1)), G.smoothstep(0.905, 0.925, cs))
    hl = normalize(d + np.array([0.0, -0.25, 0.45]))
    col = mix(col, np.tile(srgb((0.95, 0.93, 0.88)), (n, 1)), G.smoothstep(0.988, 0.994, (r * hl).sum(1)))
    return col


def paint_leg(P, N, ao):
    n = len(P)
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    f1, f2, _ = G.cellular(P, 0.0024, seed=7)
    sc = G.smoothstep(0.22, 0.0, f2 - f1)
    col = np.tile(YELLOW, (n, 1)) * (1.0 - 0.28 * sc)[:, None]
    # big transverse scutes on the front of the shank
    front = G.smoothstep(0.0, -0.6, N[:, 1]) * G.smoothstep(0.018, 0.03, z)
    sct = G.smoothstep(0.12, 0.0, np.abs(((z / 0.0036) % 1.0) - 0.5) - 0.38)
    col = col * (1.0 - 0.25 * front * sct)[:, None]
    col = mix(col, np.tile(YELLOW_DARK, (n, 1)), 0.35 * G.smoothstep(0.1, -0.8, N[:, 2]) * G.smoothstep(0.012, 0.004, z))
    # claws past each toe tip
    claw = np.zeros(n)
    f = np.array(S.PIV_L["lchodidlo"])
    for tip in S.TOES_L.values():
        t = np.array(tip)
        dv = t[:2] - f[:2]
        dv = dv / np.linalg.norm(dv)
        q = np.stack([x, y], axis=1) - t[None, :2]
        past = q @ dv
        claw = np.maximum(claw, G.smoothstep(-0.0005, 0.0012, past) * G.smoothstep(0.012, 0.006, np.linalg.norm(q, axis=1)))
    col = mix(col, np.tile(CLAW, (n, 1)), claw)
    # road dust on the toes
    col = mix(col, np.tile(DIRT, (n, 1)), 0.45 * G.smoothstep(0.012, 0.003, z) * (0.6 + 0.6 * NOISE.fbm(P, 0.004)))
    return col


def paint_sheet(pos, nrm, ao, codes):
    valid = pos[..., 3] > 0.5
    P = (pos[..., :3][valid] - np.array([0.5, 0.5, 0.25])) / 2.0
    N = normalize(nrm[..., :3][valid] * 2.0 - 1.0)
    A = ao[..., 0][valid]
    C = np.rint(codes[..., 0][valid] * 16.0).astype(int)
    col = np.zeros((len(P), 3), dtype=np.float32)
    for c, fn in ((C_BODY, None), (C_WING, None), (C_TAIL, None), (C_DRUM, None)):
        pass
    feather = np.isin(C, [C_BODY, C_WING, C_TAIL, C_DRUM])
    if feather.any():
        col[feather] = paint_feathers(P[feather], N[feather], A[feather], C[feather])
    for c, fn in ((C_RED, paint_red), (C_BEAK, paint_beak), (C_EYE, paint_eye), (C_LEG, paint_leg)):
        m = C == c
        if m.any():
            col[m] = fn(P[m], N[m], A[m])
    # ambient occlusion: soft, so the white reads as white but creases read as feathers
    aof = 0.52 + 0.48 * np.clip(A, 0, 1) ** 0.85
    aof = np.where(C == C_EYE, 0.75 + 0.25 * aof, aof)
    # the wings open in the run: their inner faces and the flank under them must not be baked dark
    aof = np.where(C == C_WING, 0.80 + 0.20 * aof, aof)
    # the drumstick's top swings out of the belly in the walk and run: no baked dark there either
    aof = np.where(C == C_DRUM, 0.82 + 0.18 * aof, aof)
    # the tail lifts in the peck and the hop: its root (baked inside the rump) must not show as a dark patch
    aof = np.where((C == C_TAIL) & (P[:, 2] < 0.29), 0.78 + 0.22 * aof, aof)
    rump = (C == C_BODY) & (P[:, 1] > 0.09) & (P[:, 2] > 0.24)
    aof = np.where(rump, 0.72 + 0.28 * aof, aof)
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    under = (C == C_BODY) & (x > 0.045) & (y > -0.075) & (y < 0.14) & (z > 0.20) & (z < 0.30)
    aof = np.where(under, 0.78 + 0.22 * aof, aof)
    col = col * aof[:, None]
    out = np.zeros(pos.shape[:2] + (3,), dtype=np.float32)
    out[valid] = np.clip(col, 0, 1)
    # dilate a few texels into the gutters so mips do not bleed black
    for _ in range(6):
        m = np.zeros(valid.shape, bool)
        acc = np.zeros_like(out)
        cnt = np.zeros(valid.shape)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            sv = np.roll(valid, (dy, dx), (0, 1))
            so = np.roll(out, (dy, dx), (0, 1))
            acc += so * sv[..., None]
            cnt += sv
        grow = (~valid) & (cnt > 0)
        out[grow] = acc[grow] / cnt[grow][:, None]
        valid = valid | grow
    return out


def save_png(path, rgb):
    h, w = rgb.shape[:2]
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False)
    px = np.ones((h, w, 4), dtype=np.float32)
    px[..., :3] = rgb
    img.pixels.foreach_set(px.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def textured_material(name, png, paa):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bs.inputs["Roughness"].default_value = 0.85
    tex = nt.nodes.new("ShaderNodeTexImage")
    img = bpy.data.images.load(png, check_existing=True)
    img.reload()
    tex.image = img
    nt.links.new(tex.outputs["Color"], bs.inputs["Base Color"])
    nt.links.new(bs.outputs[0], out.inputs[0])
    mat["p3d_texture"] = paa
    mat.use_backface_culling = True
    return mat


def texture_hen(hen):
    uv_unwrap(hen, 0.0025)
    code_color_attr(hen)
    mat = bpy.data.materials.new("hen_co")
    mat.use_nodes = True
    hen.data.materials.clear()
    hen.data.materials.append(mat)
    pos = bake(hen, mat, TEX, "pos")
    nrm = bake(hen, mat, TEX, "nrm")
    cod = bake(hen, mat, TEX, "code")
    ao = bake(hen, mat, TEX // 2, "ao", samples=48, ao_dist=0.05)
    ao = np.repeat(np.repeat(ao, 2, axis=0), 2, axis=1)
    rgb = paint_sheet(pos, nrm, ao, cod)
    png = os.path.join(OUT, "hen_co.png")
    save_png(png, rgb)
    log("painted %s" % png)
    textured_material("hen_co", png, ADDON + "\\hen_co.paa")


# ------------------------------------------------------------------------------------------------
# LODs and the other P3D levels
# ------------------------------------------------------------------------------------------------
LOD_RES = [0.0, 0.30, 0.55, 0.80]
LOD_FACES = [None, 0.55, 0.20, 0.07]


def clean_weights(ob, keep=3):
    me = ob.data
    names = {g.index: g.name for g in ob.vertex_groups}
    for v in me.vertices:
        gs = sorted([(g.weight, g.group) for g in v.groups], reverse=True)
        if not gs:
            continue
        keepg = gs[:keep]
        tot = sum(w for w, _ in keepg) or 1.0
        for w, gi in gs[keep:]:
            ob.vertex_groups[gi].remove([v.index])
        for w, gi in keepg:
            ob.vertex_groups[gi].add([v.index], w / tot, "REPLACE")


def lod_collection(root, name, res, props=None):
    col = bpy.data.collections.new(name)
    root.children.link(col)
    col["p3d_resolution"] = res
    for k, v in (props or {}).items():
        col["p3d_prop_" + k] = v
    return col


def move_to(ob, col):
    for c in list(ob.users_collection):
        c.objects.unlink(ob)
    col.objects.link(ob)


class MB:
    def __init__(self):
        self.v, self.f, self.g = [], [], {}

    def box(self, groups, lo, hi):
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        b = len(self.v)
        self.v += [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        for f in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            self.f.append(tuple(b + i for i in f))
        for gname in groups:
            self.g.setdefault(gname, []).extend(range(b, b + 8))

    def point(self, co, groups):
        self.v.append(tuple(co))
        for gname in groups:
            self.g.setdefault(gname, []).append(len(self.v) - 1)

    def build(self, name, col):
        me = bpy.data.meshes.new(name)
        me.from_pydata(self.v, [], self.f)
        me.update()
        ob = bpy.data.objects.new(name, me)
        col.objects.link(ob)
        for gname, idx in self.g.items():
            ob.vertex_groups.new(name=gname).add(idx, 1.0, "REPLACE")
        return ob


def hen_lods(hen):
    root = bpy.data.collections.new("hen")
    bpy.context.scene.collection.children.link(root)
    tris = []
    for li, res in enumerate(LOD_RES):
        props = {"lodnoshadow": "1"} if li < 2 else None
        col = lod_collection(root, "lod%d" % li, res, props)
        if li == 0:
            ob = hen
        else:
            ob = hen.copy()
            ob.data = hen.data.copy()
            bpy.context.scene.collection.objects.link(ob)
            decimate(ob, int(len(hen.data.polygons) * LOD_FACES[li]))
            clean_weights(ob)
        ob.name = "hen_lod%d" % li
        move_to(ob, col)
        tris.append(len(ob.data.polygons))
    log("visual LOD faces %s" % tris)
    # Geometry and FireGeometry: boxes following their bones
    for lname in ("Geometry", "FireGeometry"):
        props = {"autocenter": "0"} if lname == "Geometry" else None
        col = lod_collection(root, lname, lname, props)
        if lname == "Geometry":
            col["p3d_mass"] = 2.0
        mb = MB()
        mb.box(["zebra"], (-0.065, -0.11, 0.165), (0.065, 0.13, 0.300))
        mb.box(["krk"], (-0.03, -0.11, 0.270), (0.03, -0.07, 0.330))
        mb.box(["hlava"], (-0.02, -0.165, 0.332), (0.02, -0.100, 0.395))
        for s, sx in (("l", 1), ("p", -1)):
            xs = sorted((0.030 * sx, 0.050 * sx))
            mb.box([s + "holen"], (xs[0], -0.005, 0.012), (xs[1], 0.030, 0.100))
            mb.box([s + "chodidlo"], (xs[0] - 0.01, -0.065, 0.0), (xs[1] + 0.01, 0.020, 0.012))
            if lname == "FireGeometry":
                mb.box([s + "loket"], (min(0.06 * sx, 0.085 * sx), -0.04, 0.22), (max(0.06 * sx, 0.085 * sx), 0.12, 0.28))
        mb.build("hen_" + lname.lower(), col)
    # Memory
    col = lod_collection(root, "Memory", "Memory")
    mb = MB()
    for name, (co, groups) in S.MEM.items():
        mb.point(co, [name] + groups)
    for name, pts in S.MEM_PAIRS.items():
        for co, groups in pts:
            mb.point(co, groups)
    for b in S.MEM_BONEPTS:
        mb.point(S.PIVOTS[b], [b])
    mb.build("hen_memory", col)
    # LandContact: one point at the origin
    col = lod_collection(root, "LandContact", "LandContact")
    mb = MB()
    mb.point((0, 0, 0), [])
    mb.build("hen_landcontact", col)
    # HitPoints
    col = lod_collection(root, "HitPoints", "HitPoints")
    mb = MB()
    mb.point((0, -0.122, 0.356), ["hlava", "hlava"])
    mb.point((0, 0.0, 0.232), ["zebra", "telo"])
    for s, sx in (("l", 1), ("p", -1)):
        mb.point((0.07 * sx, 0.02, 0.25), [s + "loket", "ruce"])
        mb.point((0.04 * sx, 0.01, 0.13), [s + "stehno", "nohy"])
        mb.point((0.04 * sx, 0.01, 0.05), [s + "holen", "nohy"])
    mb.build("hen_hitpoints", col)
    return root, tris


# ------------------------------------------------------------------------------------------------
# canteen cup
# ------------------------------------------------------------------------------------------------
CUP_R = 0.040
CUP_H = 0.085
WATER_Z = CUP_H - 0.010


def cup_field(p):
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    r = np.sqrt(x * x + y * y)
    # dents: a soft bump field on the wall radius
    dent = 0.0012 * np.maximum(0.0, NOISE.fbm(p * np.array([1, 1, 0.6]) + 4.0, 0.025, octaves=2) - 0.1)
    rr = CUP_R - dent - 0.0015 * (1 - G.smoothstep(0.0, 0.012, z))   # rounded foot
    wall = np.maximum(np.abs(r - (rr - 0.0006)) - 0.0006, np.maximum(-z, z - CUP_H))
    bottom = np.maximum(r - rr, np.abs(z - 0.0012) - 0.0012)
    rim = np.sqrt((r - CUP_R) ** 2 + (z - CUP_H) ** 2) - 0.0019
    water = np.maximum(r - (rr - 0.0011), np.abs(z - (WATER_Z - 0.0015)) - 0.0015)
    d = np.minimum.reduce([wall, bottom, rim, water])
    # wire handle: a loop on +x
    hx = CUP_R + 0.014
    q = np.stack([x - (CUP_R + 0.002), z - 0.050], axis=1)
    ring = np.abs(np.sqrt((x - (CUP_R + 0.001)) ** 2 + (z - 0.050) ** 2) - 0.022)
    handle = np.sqrt(ring ** 2 + y ** 2) - 0.0016
    handle = np.maximum(handle, (CUP_R - 0.001) - x)
    _ = (hx, q)
    return np.minimum(d, handle)


def build_cup():
    v, q = mesh_from_field(cup_field, (-0.046, -0.046, -0.003), (0.068, 0.046, 0.092), 0.0007)
    ob = make_obj("cup", v, q)
    raw = len(ob.data.polygons)
    decimate(ob, 1800)
    for p in ob.data.polygons:
        p.use_smooth = True
    log("cup %d -> %d faces" % (raw, len(ob.data.polygons)))
    uv_unwrap(ob, 0.006)
    me = ob.data
    a = me.attributes.new("ud_code", "INT", "FACE")
    for d in a.data:
        d.value = 1
    code_color_attr(ob)
    mat = bpy.data.materials.new("cup_co")
    mat.use_nodes = True
    me.materials.append(mat)
    pos = bake(ob, mat, 512, "pos")
    nrm = bake(ob, mat, 512, "nrm")
    ao = bake(ob, mat, 512, "ao", samples=32, ao_dist=0.03)
    valid = pos[..., 3] > 0.5
    P = (pos[..., :3][valid] - np.array([0.5, 0.5, 0.25])) / 2.0
    N = normalize(nrm[..., :3][valid] * 2 - 1)
    A = ao[..., 0][valid]
    n = len(P)
    r = np.sqrt(P[:, 0] ** 2 + P[:, 1] ** 2)
    alu = srgb((0.60, 0.61, 0.60))
    col = np.tile(alu, (n, 1))
    # brushed and scuffed: fine horizontal streaks, dull oxide patches, dark scratches
    streak = NOISE.value(np.stack([P[:, 0] * 30, P[:, 1] * 30, P[:, 2] * 1500], axis=1))
    col = col * (0.93 + 0.07 * streak)[:, None]
    ox = G.smoothstep(0.1, 0.6, NOISE.fbm(P + 1.0, 0.02, octaves=3))
    col = mix(col, srgb((0.45, 0.46, 0.44)), 0.5 * ox)
    scr = G.smoothstep(0.92, 0.99, np.abs(np.sin(P[:, 2] * 900 + 40 * NOISE.value(P / 0.01))))
    col = col * (1.0 - 0.15 * scr * G.smoothstep(0.3, 0.7, NOISE.fbm(P + 7, 0.015)))[:, None]
    # the bright rolled rim
    rim = G.smoothstep(CUP_H - 0.004, CUP_H - 0.001, P[:, 2]) * (r > CUP_R - 0.004)
    col = mix(col, srgb((0.86, 0.86, 0.84)), 0.8 * rim)
    # water: a dark disc with a faint sky sheen
    water = (np.abs(P[:, 2] - WATER_Z) < 0.0006) & (r < CUP_R - 0.0008) & (N[:, 2] > 0.8)
    wcol = mix(np.tile(srgb((0.06, 0.07, 0.075)), (n, 1)), np.tile(srgb((0.30, 0.33, 0.38)), (n, 1)),
               0.35 * G.smoothstep(0.0, CUP_R, r))
    col[water] = wcol[water]
    # inside of the cup above the water: darker
    inside = (r < CUP_R - 0.0006) & (P[:, 2] > WATER_Z) & (N[:, 2] < 0.5) & ~water
    col[inside] *= 0.7
    col = col * (0.55 + 0.45 * np.clip(A, 0, 1))[:, None]
    out = np.zeros(pos.shape[:2] + (3,), dtype=np.float32)
    out[valid] = np.clip(col, 0, 1)
    png = os.path.join(OUT, "cup_co.png")
    save_png(png, out)
    textured_material("cup_co", png, ADDON + "\\cup_co.paa")
    me.materials.clear()
    me.materials.append(bpy.data.materials["cup_co"])
    # LODs
    root = bpy.data.collections.new("cup")
    bpy.context.scene.collection.children.link(root)
    c0 = lod_collection(root, "c_lod0", 0.0)
    move_to(ob, c0)
    ob1 = ob.copy()
    ob1.data = ob.data.copy()
    bpy.context.scene.collection.objects.link(ob1)
    decimate(ob1, 360)
    c1 = lod_collection(root, "c_lod1", 0.10)
    move_to(ob1, c1)
    g = lod_collection(root, "c_Geometry", "Geometry", {"autocenter": "0"})
    g["p3d_mass"] = 0.2
    mb = MB()
    mb.box([], (-CUP_R, -CUP_R, 0.0), (CUP_R, CUP_R, CUP_H))
    mb.build("cup_geometry", g)
    m = lod_collection(root, "c_Memory", "Memory")
    mb = MB()
    mb.point((0, 0, WATER_Z), ["cup_water"])
    mb.point((0, 0, CUP_H), ["cup_rim"])
    mb.build("cup_memory", m)
    return root


# ------------------------------------------------------------------------------------------------
# preview renders
# ------------------------------------------------------------------------------------------------
def render_views(objs, prefix, views, dusk=False, res=(900, 700), target=(0, 0, 0.20), dist=0.95):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 48
    sc.cycles.use_denoising = False
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.film_transparent = False
    world = sc.world or bpy.data.worlds.new("w")
    sc.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    bg.inputs[0].default_value = (0.20, 0.22, 0.27, 1) if dusk else (0.42, 0.42, 0.42, 1)
    bg.inputs[1].default_value = 0.6 if dusk else 1.0
    for o in list(bpy.data.objects):
        if o.type in ("LIGHT", "CAMERA"):
            bpy.data.objects.remove(o)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sc.collection.objects.link(sun)
    if dusk:
        sun.data.energy = 2.0
        sun.data.color = (1.0, 0.62, 0.42)
        sun.rotation_euler = (math.radians(84), 0, math.radians(-60))
    else:
        sun.data.energy = 3.0
        sun.rotation_euler = (math.radians(45), 0, math.radians(30))
    floor = bpy.data.objects.get("floor")
    if floor is None:
        bpy.ops.mesh.primitive_plane_add(size=4)
        floor = bpy.context.active_object
        floor.name = "floor"
        fm = bpy.data.materials.new("floor")
        fm.use_nodes = True
        fm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.15, 0.14, 1)
        floor.data.materials.append(fm)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.lens = 50
    out = []
    for name, v in views.items():
        az, el, d, tz, lens = v[:5]
        ty = v[5] if len(v) > 5 else target[1]
        cam.data.lens = lens
        a, e = math.radians(az), math.radians(el)
        t = (target[0], ty, tz)
        cam.location = (t[0] + d * math.sin(a) * math.cos(e), t[1] - d * math.cos(a) * math.cos(e), t[2] + d * math.sin(e))
        direction = np.array(t) - np.array(cam.location)
        from mathutils import Vector
        cam.rotation_euler = Vector(direction).to_track_quat("-Z", "Y").to_euler()
        path = os.path.join(OUT, "renders", ("%s.png" % name) if "/" in name else "%s_%s.png" % (prefix, name))
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True)
        out.append(path)
    log("rendered %d views %s" % (len(out), prefix))
    return out


def main():
    for block in (bpy.data.objects, bpy.data.meshes, bpy.data.materials, bpy.data.images, bpy.data.collections):
        for it in list(block):
            block.remove(it)
    hen = build_hen()
    texture_hen(hen)
    root, tris = hen_lods(hen)
    rest = S.rest_json(0.40)
    with open(os.path.join(OUT, "hen_rest.json"), "w", encoding="utf-8") as fh:
        json.dump(rest, fh, indent=1, sort_keys=True)
    root["ud_rest_json"] = json.dumps(rest)
    cup = build_cup()
    sys.path.insert(0, ADDON_DIR)
    import io_import_p3d as addon
    addon.register()
    from io_import_p3d.export_p3d import export_p3d
    s1 = export_p3d(os.path.join(OUT, "hen.p3d"), "hen")
    s2 = export_p3d(os.path.join(OUT, "canteen_cup.p3d"), "cup")
    summ = {"hen": s1, "cup": s2, "tris": tris}
    with open(os.path.join(OUT, "hen_export.json"), "w") as fh:
        json.dump(summ, fh, indent=1, default=str)
    log("export warnings hen %s cup %s" % (s1.get("warnings"), s2.get("warnings")))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "hen.blend"))
    if OPT["render"] != "0":
        lod0 = bpy.data.objects["hen_lod0"]
        for o in bpy.data.objects:
            o.hide_render = o.type == "MESH" and o is not lod0 and o.name != "floor"
        views = {"front": (0, 8, 0.95, 0.21, 50), "side": (90, 5, 0.95, 0.21, 50), "q34": (40, 12, 0.95, 0.21, 50),
                 "rear34": (150, 18, 0.95, 0.21, 50), "head": (60, 4, 0.30, 0.355, 50, -0.125), "low": (25, -3, 0.75, 0.18, 50)}
        render_views([lod0], "hen", views)
        render_views([lod0], "hen_dusk", {"q34": (40, 8, 0.95, 0.21, 50), "head": (300, 4, 0.30, 0.355, 50, -0.125)}, dusk=True)
        if OPT["turn"] != "0":
            os.makedirs(os.path.join(OUT, "renders", "turn"), exist_ok=True)
            tv = {"turn/%03d" % k: (k * 7.5, 10, 1.0, 0.20, 50) for k in range(48)}
            render_views([lod0], "t", tv, res=(640, 520))
        cupo = bpy.data.objects["cup"]
        for o in bpy.data.objects:
            o.hide_render = o.type == "MESH" and o is not cupo and o.name != "floor"
        render_views([cupo], "cup", {"q34": (35, 25, 0.35, 0.045, 50), "top": (20, 60, 0.30, 0.06, 50)}, target=(0, 0, 0.045))
    log("done")


main()
