r"""A throwaway painted input for the finishing exporter, made from an unpainted art build.

  blender --background --factory-startup <art build>/garagon.blend --python make_test_input.py -- <out dir> [--px 1024]

The art lane's round 1 blockout has one material and no UVs. This gives it what a painted build
will have, so finish_garagon.py can run end to end before the painted build exists:

* body sheets gar_legs (thighs, shins, feet), gar_torso (pelvis, waist, chest, shoulders, tail) and
  gar_head (neck, head, jaw, arms, hands), chosen per face by the bone that carries most of it;
* seven fin materials gar_fin1 .. gar_fin7 (custom property ud_band = n), chosen by the face
  attribute ud_band;
* one UV layer "UVMap" from a smart project per material;
* a flat colour PNG per material with a faint checker (so a wrong UV shows in a bake), in tex\.

Writes <out dir>/garagon.blend, <out dir>/tex/*.png and a copy of garagon_rest.json. Nothing in
the source folder is changed. Nothing here is art: the colours only tell the sheets apart.
"""
import json
import math
import os
import shutil
import sys

import bmesh
import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if not argv:
    raise SystemExit("usage: blender -b <garagon.blend> --python make_test_input.py -- <out dir> [--px 1024]")
OUT = os.path.abspath(argv[0])
PX = int(argv[argv.index("--px") + 1]) if "--px" in argv else 1024
TEX = os.path.join(OUT, "tex")
os.makedirs(TEX, exist_ok=True)

SHEETS = {
    "gar_legs": ((0.24, 0.21, 0.26), ("stehno", "holen", "chodidlo", "prsty")),
    "gar_torso": ((0.27, 0.23, 0.30), ("bricho", "zebra", "hrudnik", "rameno", "ded_tail")),
    "gar_head": ((0.30, 0.25, 0.32), ("krk", "hlava", "ded_jaw", "biceps", "loket", "ruka")),
}
FIN_RGB = (0.82, 0.80, 0.74)

src = [o for o in bpy.context.scene.objects if o.type == "MESH" and o.name == "garagon"]
if not src:
    raise SystemExit("no mesh object 'garagon'")
obj = src[0]
me = obj.data
names = [g.name for g in obj.vertex_groups]


def sheet_of(bone):
    for stem, (_rgb, keys) in SHEETS.items():
        if any(k in bone for k in keys):
            return stem
    return "gar_torso"


def save_png(path, rgb, px, checker=True):
    img = bpy.data.images.new(os.path.basename(path), px, px, alpha=False)
    buf = np.ones((px, px, 4), dtype=np.float32)
    buf[:, :, :3] = rgb
    if checker:
        cell = max(8, px // 16)
        yy, xx = np.mgrid[0:px, 0:px]
        odd = ((yy // cell + xx // cell) % 2 == 1)
        buf[odd, :3] *= 1.18
    img.pixels.foreach_set(buf.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    return img


def material(stem, rgb, px, band=0):
    path = os.path.join(TEX, stem + ".png")
    img = save_png(path, rgb, px)
    img.filepath = path
    mat = bpy.data.materials.new(stem)
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if band:
        mat["ud_band"] = band
    return mat


# ---- materials -------------------------------------------------------------------------------------
me.materials.clear()
order = list(SHEETS) + ["gar_fin%d" % n for n in range(1, 8)]
for stem in order:
    if stem.startswith("gar_fin"):
        n = int(stem[-1])
        me.materials.append(material(stem, FIN_RGB, 256, band=n))
    else:
        me.materials.append(material(stem, SHEETS[stem][0], PX))
slot = {stem: k for k, stem in enumerate(order)}

band = np.zeros(len(me.polygons), dtype=np.int64)
me.attributes["ud_band"].data.foreach_get("value", band)
W = np.zeros((len(me.vertices), len(names)))
for v in me.vertices:
    for g in v.groups:
        if not names[g.group].startswith("kj_glow"):
            W[v.index, g.group] = g.weight
mat_idx = np.zeros(len(me.polygons), dtype=np.int32)
for p in me.polygons:
    if band[p.index] > 0:
        mat_idx[p.index] = slot["gar_fin%d" % band[p.index]]
    else:
        bone = names[int(np.argmax(W[list(p.vertices)].sum(axis=0)))]
        mat_idx[p.index] = slot[sheet_of(bone)]
me.polygons.foreach_set("material_index", mat_idx)
me.update()

# ---- UVs: a smart project per material ---------------------------------------------------------------
if not me.uv_layers:
    me.uv_layers.new(name="UVMap")
bpy.context.view_layer.objects.active = obj
for o in bpy.context.view_layer.objects:
    o.select_set(o is obj)
for k in range(len(order)):
    if not (mat_idx == k).any():
        continue
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(me)
    for f in bm.faces:
        f.select = f.material_index == k
    bmesh.update_edit_mesh(me)
    bpy.ops.uv.smart_project(angle_limit=math.radians(66.0), island_margin=0.004, area_weight=0.0, correct_aspect=True,
                             scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")

counts = {stem: int((mat_idx == k).sum()) for stem, k in slot.items()}
print("[test input] faces per material: %s" % counts)
rest_src = os.path.join(os.path.dirname(bpy.data.filepath), "garagon_rest.json")
if os.path.isfile(rest_src):
    shutil.copyfile(rest_src, os.path.join(OUT, "garagon_rest.json"))
with open(os.path.join(OUT, "test_input.json"), "w", encoding="utf-8") as fh:
    json.dump({"from": bpy.data.filepath, "faces_per_material": counts, "sheet_px": PX}, fh, indent=1)
obj["ud_test_input"] = "throwaway flat colour sheets and smart-project UVs by garagon\\model\\make_test_input.py, from %s" % bpy.data.filepath
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "garagon.blend"), check_existing=False, compress=True)
print("[test input] wrote %s" % os.path.join(OUT, "garagon.blend"))
