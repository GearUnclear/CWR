"""Build the chupacabra: mesh, UVs, weights, collision boxes and points, then chupacabra.blend and .p3d.

  blender --background --factory-startup --python build_chupacabra.py

Needs Blender 4.3. Everything comes from the scripts in this folder: chupa_parts.py (the shapes),
chupa_lib.py (lofts, UV packing, skin weights) and chupa_rig.py (the joints). It writes, beside itself:
chupacabra.blend, chupacabra.p3d, chupacabra_rest.json (joints in file space) and uv-islands.txt.
The texture is textures/chupa_co.png; to paint it again see paint/.
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "..", "apps", "tools", "BlenderAddon")))
import bpy
import numpy as np
from mathutils import Vector

import chupa_lib as L
import chupa_parts as P
import chupa_rig as RIG
import io_import_p3d as addon
from io_import_p3d.export_p3d import export_p3d

ATLAS = 512
TEXTURE = os.path.join(HERE, "textures", "chupa_co.png")
P3D_TEXTURE = "udchupa\\chupa_co.paa"
LOD_COLL = [("LOD_0.150", 0.15), ("LOD_1.000", 1.0), ("LOD_5.000", 5.0)]
REGIONS = sorted(("skin", "back", "belly", "bone", "spine", "claw", "tooth", "mouth", "socket", "eye"))


def log(*a):
    print("[chupa]", *a, flush=True)


# ------------------------------------------------------------------ mesh data
halves = {lod: P.build_half(lod) for lod in (0, 1, 2)}
islands = dict(halves[0].islands)
assert not (set(halves[1].islands) | set(halves[2].islands)) - set(islands), "an island only a far LOD has"
rects, scale = L.pack(islands, size=ATLAS, pad_px=5)
full = {lod: L.mirrored(h) for lod, h in halves.items()}
M0 = full[0]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.unit_settings.system = "METRIC"
addon.register()


def new_coll(name, parent=None, **props):
    c = bpy.data.collections.new(name)
    (parent or scene.collection).children.link(c)
    for k, v in props.items():
        c[k] = v
    return c


mat = bpy.data.materials.new("chupacabra")
mat.use_nodes = True
tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
if os.path.exists(TEXTURE):
    tex.image = bpy.data.images.load(TEXTURE)
mat.node_tree.links.new(tex.outputs["Color"], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
mat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.8
mat.use_backface_culling = True
mat["p3d_texture"] = P3D_TEXTURE


def add_weights(ob, weights):
    for b in RIG.BONES:
        ob.vertex_groups.new(name=b)
    for i, w in enumerate(weights):
        for b, v in w.items():
            ob.vertex_groups[b].add([i], v, "REPLACE")


def make_mesh_object(name, M, coll, lod):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(c) for c in M.co], [], [f["v"] for f in M.faces])
    me.update()
    assert len(me.polygons) == len(M.faces)
    uvl = me.uv_layers.new(name="UVMap")
    for poly, f in zip(me.polygons, M.faces):
        for li, (isl, lu, lv) in zip(poly.loop_indices, f["uv"]):
            uvl.data[li].uv = L.apply_uv(rects, isl, lu, lv)
    me.polygons.foreach_set("use_smooth", [f["smooth"] for f in M.faces])
    ra = me.attributes.new("region", "INT", "FACE")
    ra.data.foreach_set("value", [REGIONS.index(f["region"]) for f in M.faces])
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    add_weights(ob, M.w)
    ob["cwr_lod_index"] = lod
    ob["region_names"] = ",".join(REGIONS)
    return ob


# Mesh data is in design space (feet at Z = 0, +Y forward). The parent empty turns it round, so the file
# faces -z like every posed clip; the origin stays on the ground between the feet.
root = new_coll("chupa")
file_space = bpy.data.objects.new("chupa_file_space", None)
scene.collection.objects.link(file_space)
file_space.rotation_euler = (0.0, 0.0, math.pi)
objs = {}
EXPORTED = []
for lod, (cname, res) in enumerate(LOD_COLL):
    c = new_coll(cname, root, lod_resolution=res, p3d_resolution=res)
    if lod < 2:
        c["p3d_prop_lodnoshadow"] = "1"
    objs[lod] = make_mesh_object(f"chupacabra_lod{lod}", full[lod], c, lod)
    EXPORTED.append(objs[lod])
    log(f"LOD{lod}: {full[lod].tri_count()} triangles, {len(full[lod].co)} vertices")


# ------------------------------------------------------------------ collision boxes, fitted to the mesh
def pca_box(pts, shrink=1.0, pad=0.0):
    A = np.array([tuple(p) for p in pts])
    c = A.mean(axis=0)
    cov = np.cov((A - c).T)
    w, V = np.linalg.eigh(cov)
    V = V[:, ::-1]
    proj = (A - c) @ V
    mn, mx = proj.min(axis=0), proj.max(axis=0)
    mid = (mn + mx) / 2
    half = (mx - mn) / 2 * shrink + pad
    center = c + V @ mid
    axes = [Vector(V[:, k]) for k in range(3)]
    if axes[0].cross(axes[1]).dot(axes[2]) < 0:
        axes[2] = -axes[2]
    return Vector(center), axes, half


def box_geo(center, axes, half):
    verts = []
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                verts.append(center + axes[0] * (sx * half[0]) + axes[1] * (sy * half[1]) + axes[2] * (sz * half[2]))
    quads = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    out = []
    for q in quads:
        p = [verts[i] for i in q]
        n = L.newell(p)
        cen = sum(p, Vector()) / 4
        out.append(q if n.dot(cen - center) > 0 else tuple(reversed(q)))
    return verts, out


def make_box_object(name, boxes, coll, lod_index, mass=None):
    V, F, G = [], [], []
    for bi, (bone, center, axes, half) in enumerate(boxes):
        vs, qs = box_geo(center, axes, half)
        base = len(V)
        V += vs
        F += [tuple(base + i for i in q) for q in qs]
        G.append((bone, f"component{bi + 1:02d}", list(range(base, base + 8))))
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in V], [], F)
    me.update()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    for bone, comp, idx in G:
        if bone not in ob.vertex_groups:
            ob.vertex_groups.new(name=bone)
        ob.vertex_groups[bone].add(idx, 1.0, "REPLACE")
        ob.vertex_groups.new(name=comp).add(idx, 1.0, "REPLACE")
    if mass is not None:
        ma = me.attributes.new("p3d_mass", "FLOAT", "POINT")
        ma.data.foreach_set("value", [mass / len(V)] * len(V))
        ob["p3d_mass"] = mass
    ob["cwr_lod_index"] = lod_index
    return ob


def pts_of(groups, skip_flags=("nofire",)):
    return [M0.co[i] for i in range(len(M0.co))
            if max(M0.w[i], key=M0.w[i].get) in groups and not (M0.flags[i] & set(skip_flags))]


TORSO_G = {"pzadek", "lzadek", "bricho", "zebra", "hrudnik", "krk", "prameno", "lrameno"}
geo_boxes = []
for bone, groups, shrink in [
        ("hlava", {"hlava"}, 0.9), ("zebra", TORSO_G, 0.92),
        ("pstehno", {"pstehno"}, 0.9), ("lstehno", {"lstehno"}, 0.9),
        ("pholen", {"pholen"}, 0.9), ("lholen", {"lholen"}, 0.9),
        ("pchodidlo", {"pchodidlo", "pprsty"}, 0.9), ("lchodidlo", {"lchodidlo", "lprsty"}, 0.9)]:
    pts = pts_of(groups, ("nofire", "spine"))
    c, ax, hf = pca_box(pts, shrink)
    geo_boxes.append((bone, c, ax, hf))
fire_boxes = []
for bone, groups, shrink in [
        ("hlava", {"hlava"}, 0.95), ("zebra", TORSO_G, 0.95),
        ("pbiceps", {"pbiceps"}, 1.0), ("lbiceps", {"lbiceps"}, 1.0),
        ("ploket", {"ploket"}, 1.0), ("lloket", {"lloket"}, 1.0),
        ("pruka", {"pruka"}, 0.95), ("lruka", {"lruka"}, 0.95),
        ("pstehno", {"pstehno"}, 1.0), ("lstehno", {"lstehno"}, 1.0),
        ("pholen", {"pholen"}, 1.0), ("lholen", {"lholen"}, 1.0),
        ("pchodidlo", {"pchodidlo", "pprsty"}, 1.0), ("lchodidlo", {"lchodidlo", "lprsty"}, 1.0)]:
    pts = pts_of(groups)
    c, ax, hf = pca_box(pts, shrink)
    fire_boxes.append((bone, c, ax, hf))

cg = new_coll("Geometry", root, p3d_resolution="Geometry", p3d_mass=55.0,
              p3d_prop_autocenter="0")
ob_geo = make_box_object("chupacabra_geometry", geo_boxes, cg, 3, mass=55.0)
cf = new_coll("FireGeometry", root, p3d_resolution="FireGeometry")
ob_fire = make_box_object("chupacabra_firegeometry", fire_boxes, cf, 4)
for o in (ob_geo, ob_fire):
    o.display_type = "WIRE"
    EXPORTED.append(o)

# ------------------------------------------------------------------ points, placed on the creature itself
def J(n):
    return Vector(RIG.joint(n))


def centre(*bones):
    """Middle of the vertices these bones carry."""
    p = [c for c, w in zip(M0.co, M0.w) if max(w, key=w.get) in bones]
    return sum(p, Vector()) / len(p)


def sole(side):
    p = [c for c, w in zip(M0.co, M0.w) if max(w, key=w.get) in (side + "chodidlo", side + "prsty") and c.z < 0.05]
    c = sum(p, Vector()) / len(p)
    return Vector((c.x, c.y, 0.01))


eyes = [c for c, f in zip(M0.co, M0.flags) if "eye" in f]
eye = sum(eyes, Vector()) / len(eyes)
eye.x = 0.0
chest = Vector((0.0, 0.0, 0.5 * (J("ribs").z + J("neck_base").z)))
head = centre("hlava")
head.x = 0.0
ahead, up = Vector((0, 0.4, 0)), Vector((0, 0, 0.25))
hump = J("neck_base") + Vector((0, -0.08, 0))
hand_r, hand_l = centre("pruka"), centre("lruka")
MEMORY = [
    (chest, ("zamerny", "hrudnik")), (J("waist"), ("osa mireni", "bricho")),
    (J("neck_base"), ("osa otaceni", "hrudnik")), (eye, ("pilot", "hlava")),
    (sole("l"), ("stopal", "lchodidlo")), (sole("p"), ("stopap", "pchodidlo")),
    (hand_r, ("granat", "pruka")), (hand_l, ("granat2", "lruka")),
    (chest + ahead, ("doplnovani", "hrudnik")), (chest + 2 * ahead, ("doplnovani2", "hrudnik")),
    # it carries nothing; these keep the two weapon axes the engine asks for inside the body
    (hand_r, ("zbran",)), (hand_r + ahead, ("zbran",)), (hump, ("roura",)), (hump + up, ("roura",)),
]
HITPOINTS = [(head, ("hlava",)), (chest, ("hrudnik", "telo")), (J("sacrum"), ("bricho", "telo"))]
for s in "pl":
    HITPOINTS += [(centre(s + b), (s + b, "ruce")) for b in ("biceps", "loket")]
    HITPOINTS += [(centre(s + b), (s + b, "nohy")) for b in ("stehno", "holen", "chodidlo")]


def point_lod(cname, points):
    c = new_coll(cname, root, p3d_resolution=cname)
    me = bpy.data.meshes.new("chupacabra_" + cname.lower())
    me.from_pydata([tuple(p) for p, _ in points], [], [])
    ob = bpy.data.objects.new(me.name, me)
    c.objects.link(ob)
    for i, (_, names) in enumerate(points):
        for n in names:
            (ob.vertex_groups.get(n) or ob.vertex_groups.new(name=n)).add([i], 1.0, "REPLACE")
    EXPORTED.append(ob)


point_lod("Memory", MEMORY)
point_lod("LandContact", [(Vector((0, 0, 0)), ())])
point_lod("HitPoints", HITPOINTS)
for o in EXPORTED:
    o.parent = file_space
bpy.context.view_layer.update()

# ------------------------------------------------------------------ files
with open(os.path.join(HERE, "uv-islands.txt"), "w", encoding="utf-8", newline="\n") as fh:
    fh.write("# UV islands on the 512x512 atlas, pixel rectangles (x, y from TOP-left, w, h)\n")
    fh.write("# Left/right halves of the body share the same islands (mirrored texture).\n")
    for name, (x, y, w, h) in sorted(rects.items(), key=lambda kv: (1 - kv[1][1] - kv[1][3], kv[1][0])):
        fh.write(f"{name:14s} x={round(x * ATLAS):4d} y={round((1 - y - h) * ATLAS):4d} "
                 f"w={round(w * ATLAS):4d} h={round(h * ATLAS):4d}\n")
with open(os.path.join(HERE, "chupacabra_rest.json"), "w", newline="\n") as fh:
    json.dump(RIG.rest_json(), fh, indent=1, sort_keys=True)
    fh.write("\n")
for scr in bpy.data.screens:                # no folder of the machine it was built on
    for space in (sp for area in scr.areas for sp in area.spaces if sp.type == "FILE_BROWSER"):
        if space.params:
            space.params.directory = b"//" + b" " * 60
            space.params.directory = b"//"
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "chupacabra.blend"), compress=True, relative_remap=True)
result = export_p3d(os.path.join(HERE, "chupacabra.p3d"), "chupa")
log("warnings:", result.get("warnings"))
log("done")
