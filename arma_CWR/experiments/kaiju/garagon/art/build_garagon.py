"""Garagon, the Quarry Demon: the whole model from nothing (Blender 4.3, headless).

  blender --background --factory-startup --python build_garagon.py -- --out <dir>
          [--step 0.2] [--tris 12000] [--paint 0|1] [--texscale 1.0] [--render blockout|day|none]

ORIENTATION: built directly in the game rig's orientation (SKELETON.md section 1): he faces -Y, his
left is +X, up is +Z, 1 unit = 1 m, the origin is on the ground between the feet. No yaw turn is
needed anywhere downstream (finish_garagon.py runs with --yaw 0).

What it makes (into <out>):
  garagon.blend          one mesh object "garagon": body skin + fins + bone parts, vertex groups named
                         for the bones of SKELETON.md plus kj_glow1..7 on the fin bands, materials
                         (one per texture sheet when painted), the joint text on the object and on
                         the collection as `ud_rest_json`
  garagon_rest.json      the joint file (ud-rtm-rest/1, file space)
  tex\\*.png             the painted sheets (with --paint 1)
  renders                blockout / day views (render_garagon.py)

Pieces: gsdf.py (distance field kit, surface nets), garagon_design.py (the numbers),
garagon_field.py (the body field), garagon_parts.py (fins, tusks, teeth, spikes, claws, eyes),
garagon_paint.py (UVs and painted sheets).
"""
import json
import math
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

import bmesh  # noqa: E402
import bpy  # noqa: E402
import numpy as np  # noqa: E402
from mathutils import Vector  # noqa: E402
from mathutils.kdtree import KDTree  # noqa: E402

import garagon_design as D  # noqa: E402
import garagon_field as G  # noqa: E402
import garagon_parts as PARTS  # noqa: E402
import render_garagon as R  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OPT = {"out": None, "step": "0.2", "tris": "12000", "paint": "0", "texscale": "1.0", "render": "blockout"}
i = 0
while i < len(argv):
    k = argv[i].lstrip("-")
    if k not in OPT:
        raise SystemExit("unknown option " + argv[i])
    OPT[k] = argv[i + 1]
    i += 2
if not OPT["out"]:
    raise SystemExit("--out <dir> is required")
OUT = os.path.abspath(OPT["out"])
os.makedirs(OUT, exist_ok=True)
T0 = time.time()
LOGF = open(os.path.join(OUT, "build.log"), "w", encoding="utf-8")


def log(msg):
    line = "[garagon %6.1fs] %s" % (time.time() - T0, msg)
    print(line, flush=True)
    LOGF.write(line + "\n")
    LOGF.flush()


STOCK = ("bricho", "zebra", "hrudnik", "krk", "hlava", "lrameno", "prameno", "lbiceps", "pbiceps", "lloket", "ploket",
         "lruka", "pruka", "lstehno", "pstehno", "lholen", "pholen", "lchodidlo", "pchodidlo", "lprsty", "pprsty")
TRUNK = ("bricho", "zebra", "hrudnik", "krk", "ded_tail1", "ded_tail2", "ded_tail3")


def to_file(v):
    return [round(float(v[0]), 3), round(float(v[2]), 3), round(float(v[1]), 3)]


# ---------------------------------------------------------------------------------------------------
# 1. the body skin
# ---------------------------------------------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)
step = float(OPT["step"])
dv, dq = G.body_mesh(step, log)
me = bpy.data.meshes.new("dense")
me.from_pydata(dv.tolist(), [], dq.tolist())
me.validate()
me.update()
dense_obj = bpy.data.objects.new("dense", me)
bpy.context.scene.collection.objects.link(dense_obj)
n_tris = 2 * len(dq)
target = int(OPT["tris"])
mod = dense_obj.modifiers.new("dec", "DECIMATE")
mod.decimate_type = "COLLAPSE"
mod.ratio = min(1.0, target / n_tris)
mod.use_collapse_triangulate = True
bpy.context.view_layer.update()
deps = bpy.context.evaluated_depsgraph_get()
body_me = bpy.data.meshes.new_from_object(dense_obj.evaluated_get(deps), depsgraph=deps)
bm = bmesh.new()
bm.from_mesh(body_me)
bmesh.ops.triangulate(bm, faces=bm.faces)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
bm.to_mesh(body_me)
bm.free()
BV = np.array([v.co[:] for v in body_me.vertices])
BT = np.array([p.vertices[:] for p in body_me.polygons], dtype=np.int64)
log("body: %d vertices, %d triangles (from %d)" % (len(BV), len(BT), n_tris))

# dense normals and labels for the weights
dense_me = dense_obj.data
dense_me.update()
DN = np.array([v.normal[:] for v in dense_me.vertices])
DL = G.bone_labels(dv)
bpy.data.objects.remove(dense_obj)

# ---------------------------------------------------------------------------------------------------
# 2. weights of the skin: the bone of the nearest primitive, blurred over the surface
# ---------------------------------------------------------------------------------------------------
BONES = sorted(set(DL.tolist()))
col = {b: k for k, b in enumerate(BONES)}
dl_idx = np.array([col[b] for b in DL])
kd = KDTree(len(dv))
for k, p in enumerate(dv):
    kd.insert(p, k)
kd.balance()
body_me.update()
BN = np.array([v.normal[:] for v in body_me.vertices])
own = G.bone_labels(BV)
W = np.zeros((len(BV), len(BONES)))
for vi in range(len(BV)):
    b = own[vi]
    if b in ("hlava", "ded_jaw"):
        rad = 0.7
    elif b in TRUNK:
        rad = 2.4
    else:
        rad = 1.4
    hits = kd.find_range(BV[vi], rad)
    if not hits:
        W[vi, col[b]] = 1.0
        continue
    idx = np.array([h[1] for h in hits])
    dist = np.array([h[2] for h in hits])
    ok = DN[idx] @ BN[vi] > 0.25
    if not ok.any():
        W[vi, col[b]] = 1.0
        continue
    wgt = np.exp(-(dist[ok] / (0.5 * rad)) ** 2)
    np.add.at(W[vi], dl_idx[idx[ok]], wgt)


def quantise(W):
    order = np.argsort(-W, axis=1)
    keep = np.zeros_like(W, dtype=bool)
    np.put_along_axis(keep, order[:, :3], True, axis=1)
    W = np.where(keep, W, 0.0)
    W = W / np.maximum(W.sum(axis=1), 1e-12)[:, None]
    W[W < 0.05] = 0.0
    W = W / np.maximum(W.sum(axis=1), 1e-12)[:, None]
    Q = np.round(W * 128.0)
    # fix the sum to 128 on the largest
    top = np.argmax(Q, axis=1)
    Q[np.arange(len(Q)), top] += 128 - Q.sum(axis=1)
    return Q / 128.0


# round 3b: an arm vertex takes no leg bone and a leg vertex no arm bone (the forearm rests against the
# thigh; a shared weight there tears a strand of skin between them when the arm lifts)
arm_cols = [col[b] for b in G.ARM_BONES if b in col]
leg_cols = [col[b] for b in G.LEG_BONES if b in col]
is_arm = np.isin(own, G.ARM_BONES)
is_leg = np.isin(own, G.LEG_BONES)
n_cut = int(((W[is_arm][:, leg_cols] > 0).any(axis=1)).sum() + ((W[is_leg][:, arm_cols] > 0).any(axis=1)).sum())
W[np.ix_(is_arm, leg_cols)] = 0.0
W[np.ix_(is_leg, arm_cols)] = 0.0
for vi in np.nonzero(W.sum(axis=1) <= 0)[0]:
    W[vi, col[own[vi]]] = 1.0
log("limb split: %d vertices lost a weight across arm and leg" % n_cut)
W = quantise(W)
log("skin weights: %s vertices on 1/2/3 bones" % [int(((W > 0).sum(axis=1) == k).sum()) for k in (1, 2, 3)])

# ---------------------------------------------------------------------------------------------------
# 3. parts
# ---------------------------------------------------------------------------------------------------
parts = PARTS.all_parts(log)

# ---------------------------------------------------------------------------------------------------
# 4. one object
# ---------------------------------------------------------------------------------------------------
verts = [BV]
tris = [BT]
kind = ["body"] * len(BT)            # per face
fband = [0] * len(BT)
vbone_rigid = [None] * len(BV)
vband = [0] * len(BV)
vkind = ["body"] * len(BV)
base = len(BV)
for p in parts:
    verts.append(p.verts)
    tris.append(p.tris + base)
    kind += [p.kind] * len(p.tris)
    fband += [p.band] * len(p.tris)
    vbone_rigid += [p.bone] * len(p.verts)
    vband += [p.band] * len(p.verts)
    vkind += [p.kind] * len(p.verts)
    base += len(p.verts)
V = np.concatenate(verts)
T = np.concatenate(tris)
mesh = bpy.data.meshes.new("garagon")
mesh.from_pydata(V.tolist(), [], T.tolist())
mesh.update()
obj = bpy.data.objects.new("garagon", mesh)
coll = bpy.data.collections.new("garagon")
bpy.context.scene.collection.children.link(coll)
coll.objects.link(obj)
for poly in mesh.polygons:
    poly.use_smooth = True
mesh.attributes.new("ud_kind", "INT", "FACE").data.foreach_set(
    "value", [{"body": 0, "bone": 1, "fin": 2, "eye": 3}[k] for k in kind])
mesh.attributes.new("ud_band", "INT", "FACE").data.foreach_set("value", fband)
# ivory (tusks, claws, teeth) = 1, stone (brows, cheek spikes, horn) = 2
fsub = [0] * len(BT)
for p in parts:
    sub = 1 if p.name.startswith(("tusk", "claw", "tooth")) else (2 if p.name.startswith(("brow", "cheekspike", "horn")) else 0)
    fsub += [sub] * len(p.tris)
mesh.attributes.new("ud_sub", "INT", "FACE").data.foreach_set("value", fsub)

# vertex groups
groups = {}


def group(name):
    if name not in groups:
        groups[name] = obj.vertex_groups.new(name=name)
    return groups[name]


for b in STOCK + ("ded_jaw", "ded_tail1", "ded_tail2", "ded_tail3"):
    group(b)
for k, b in enumerate(BONES):
    idx = np.nonzero(W[:, k] > 0)[0]
    for vi in idx:
        group(b).add([int(vi)], float(W[vi, k]), "REPLACE")
for vi in range(len(BV), len(V)):
    group(vbone_rigid[vi]).add([vi], 1.0, "REPLACE")
    if vband[vi]:
        group("kj_glow%d" % vband[vi]).add([vi], 1.0, "REPLACE")
log("vertex groups: %s" % sorted(groups))

# region colours for the blockout views
belly = G.paint_belly(V)
mouth = G.mouth_mask(V)
hide = np.array([0.20, 0.185, 0.225])
sand = np.array([0.62, 0.55, 0.44])
pale = np.array([0.80, 0.74, 0.62])
red = np.array([0.55, 0.16, 0.16])
white = np.array([0.92, 0.90, 0.85])
C = hide[None, :] * (1 - belly[:, None]) + sand[None, :] * belly[:, None]
C = C * (1 - mouth[:, None]) + red[None, :] * mouth[:, None]
vk = np.array(vkind)
C[vk == "bone"] = pale
C[vk == "fin"] = pale * 0.96
C[vk == "eye"] = white
ca = mesh.color_attributes.new("Col", "BYTE_COLOR", "POINT")
rgba = np.concatenate([C, np.ones((len(C), 1))], axis=1).astype(np.float32)
ca.data.foreach_set("color", rgba.ravel())
mesh.color_attributes.active_color = ca
mat = bpy.data.materials.new("blockout")
mat.use_nodes = True
nt = mat.node_tree
bsdf = nt.nodes["Principled BSDF"]
attr = nt.nodes.new("ShaderNodeVertexColor")
attr.layer_name = "Col"
nt.links.new(attr.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Roughness"].default_value = 0.8
mesh.materials.append(mat)

# ---------------------------------------------------------------------------------------------------
# 5. the joint file
# ---------------------------------------------------------------------------------------------------
PIV = D.pivots()
height = float(V[:, 2].max())
crown = G.trace_many(np.array([D.PH((0.0, -9.4, 46.0))]), np.array([[0.0, 0.0, -1.0]]), 12.0)[0]
throat_hit = G.trace_many(np.array([D.P((0.0, -20.0, 26.9))]), np.array([[0.0, 1.0, 0.0]]), 18.0)[0]
mouth_pt = np.array(D.PH((0.0, -14.6, 32.3)))
pts = {"mouth": mouth_pt, "furnace": mouth_pt, "throat": throat_hit + np.array([0.0, 0.35, 0.0]), "head_top": crown}
for s_, sign in (("l", 1.0), ("r", -1.0)):
    side = "l" if sign > 0 else "p"
    ank, toe = PIV[side + "chodidlo"], PIV[side + "prsty"]
    c = 0.5 * (ank + toe)
    pts["foot_" + s_] = np.array([c[0], c[1], 0.0])
    hl = np.array(D.foot_local(0.0, -5.4, 0.0))
    pts["heel_" + s_] = np.array([hl[0] * sign, hl[1], 0.0])
    tips = np.array([f[2] for f in D.FINGERS_L])
    hp = tips.mean(axis=0) + np.array([0.0, 0.2, 0.5])
    pts["hand_" + s_] = np.array([hp[0] * sign, hp[1], hp[2]])
rest = {
    "format": "ud-rtm-rest/1",
    "creature": "garagon",
    "height_m": round(float(crown[2]), 2),
    "height_with_fins_m": round(height, 2),
    "root": to_file(PIV["bricho"]),
    "pivots": {k: to_file(v) for k, v in PIV.items() if k != "bricho"},
    "points": {k: to_file(v) for k, v in pts.items()},
    "note": "Garagon from build_garagon.py (garagon\\art). Built facing -Y in Blender, so no yaw turn. "
            "furnace = mouth (the breath leaves the mouth); throat = the weak spot under the jaw.",
}
rest_txt = json.dumps(rest, indent=1, sort_keys=True)
with open(os.path.join(OUT, "garagon_rest.json"), "w", encoding="utf-8") as fh:
    fh.write(rest_txt)
obj["ud_rest_json"] = rest_txt
coll["ud_rest_json"] = rest_txt
log("height %.2f m (crown %.2f), joint file written" % (height, crown[2]))
log("plan reach %.2f m" % float(np.hypot(V[:, 0], V[:, 1]).max()))
log("triangles: body %d, parts %d, total %d; vertices %d" % (len(BT), len(T) - len(BT), len(T), len(V)))

# empties for the points (handy in the .blend)
pcoll = bpy.data.collections.new("garagon_points")
bpy.context.scene.collection.children.link(pcoll)
for k, v in list(pts.items()) + [("joint_" + k, v) for k, v in PIV.items()]:
    e = bpy.data.objects.new(k, None)
    e.empty_display_size = 0.6
    e.location = Vector(v)
    pcoll.objects.link(e)

# ---------------------------------------------------------------------------------------------------
# 6. paint
# ---------------------------------------------------------------------------------------------------
if OPT["paint"] == "1":
    import garagon_paint  # noqa: E402
    garagon_paint.paint(obj, OUT, float(OPT["texscale"]), log)

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "garagon.blend"), check_existing=False, compress=True)
log("saved %s" % os.path.join(OUT, "garagon.blend"))

# ---------------------------------------------------------------------------------------------------
# 7. views
# ---------------------------------------------------------------------------------------------------
if OPT["render"] == "blockout":
    for e in pcoll.objects:
        e.hide_render = True
    R.render(["front", "side", "q3", "head", "back", "headfront", "headside", "finsback"], OUT, "clay", "WORKBENCH")
elif OPT["render"] == "day":
    for e in pcoll.objects:
        e.hide_render = True
    R.render(["front", "side", "q3", "head", "back", "feet"], OUT, "day", "EEVEE")
    R.render(["q3", "side"], OUT, "night", "EEVEE", night=True)
    R.render(["front", "side", "q3"], OUT, "cut", "WORKBENCH", transparent=True)
log("done")
