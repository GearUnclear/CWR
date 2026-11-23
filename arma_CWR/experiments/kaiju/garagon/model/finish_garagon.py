"""Garagon's finishing exporter: the art lane's build in, a finished game model build folder out.

  blender --background --factory-startup <garagon.blend> --python finish_garagon.py -- <out_dir>
          [--rest <garagon_rest.json>] [--far hand|none]
          [--weightfix 0|1] [--yaw 0] [--blend <save the finished scene as>]

Blender 4.3, headless. Nothing is written into the source folder. Copied from Dedushka's
integration\\addon\\models\\finish_model.py and adapted; the shared far_lod.py is imported, unchanged
(far_garagon.py adapts its output), and nothing shared is edited, so Dedushka and the Hound build as
before. Settings: garagon_cfg.py beside this file.

What it takes (garagon\\art\\build_garagon.py): ONE mesh object built in the rig orientation (faces -Y,
his left +X, origin on the ground between the feet; --yaw 0), its vertex groups named for the
SKELETON.md bones with weights already blended, groups kj_glow1..7 on the fin bands, face
attributes ud_kind (0 body, 1 bone parts, 2 fin, 3 eye) and ud_band (1..7 on fin faces), body sheet
materials with one Image Texture each and fin materials gar_fin1..7 (custom property ud_band = n),
and the joint file garagon_rest.json beside the .blend (or the property ud_rest_json).

What it makes, as finish_model.py did for Dedushka, plus Garagon's contract (COMMON-BRIEF.md):

* Textures udgaragon\\<stem>.paa. Every fin face of band n is on gar_fin<n>, its own draw section,
  flagged FACE_NOLIGHT, and its points POINT_NOLIGHT (the loader makes material 220 of the pair);
  fin vertices are split off per band so no lit face and no other band shares a point. Named
  selections kj_glow1..7 hold exactly the fin faces of their band, in EVERY visual LOD.
* Weights checked (every vertex in a bone, at most 4, sums), kept as the art lane made them.
* Far LODs: the body by far_lod.py on a fin-less copy, the fins kept as their own reduced slabs.
* Geometry and FireGeometry: one convex box per bone; the throat is its own FireGeometry piece
  (gar_hit_throat); Geometry has nothing under 0.17 of the height; its radius is drawn in to the
  shared combat tuning (garagon_cfg.GEO_RADIUS).
* Memory points: SKELETON.md section 4, plus ded_mouth, gar_breath, gar_breath_dir, ded_furnace and
  ded_furnace_dir at the mouth in hlava, gar_throat in krk, and the named points.
* LandContact, HitPoints, autocenter 0, mass as Dedushka.

Writes into <out_dir>: garagon.p3d, dedushka_rest.json (the joint file with the anim block),
dedushka_export.json (the summary build-kj-dedushka.ps1 reads), gar_f<n>h.png far sheets, finish.log.

Blender space: x = his left, y = back, z = up. File space: (x, z, y).
"""
import json
import math
import os
import re
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
KAIJU = os.path.normpath(os.path.join(HERE, "..", ".."))
ENGINE_ROOT = os.path.normpath(os.path.join(KAIJU, "..", ".."))
ADDON_DIR = os.path.join(ENGINE_ROOT, "apps", "tools", "BlenderAddon")
SHARED = os.path.join(KAIJU, "integration", "addon", "models")
sys.path.insert(0, HERE)
sys.path.insert(1, SHARED)
import garagon_cfg as CFG  # noqa: E402

ADDON = CFG.ADDON
ROOT_COLLECTION = CFG.MODEL
FACE_NOLIGHT = 0x1
POINT_NOLIGHT = 0x10
FIN_NAME = re.compile(r"^gar_fin(\d)$", re.I)
STOCK_BONES = (
    "pchodidlo", "lchodidlo", "pprsty", "lprsty", "lholen", "pholen", "pstehno", "lstehno",
    "pzadek", "lzadek", "bricho", "zebra", "hrudnik", "krk", "prameno", "lrameno", "hlava",
    "pbiceps", "lbiceps", "ploket", "lloket", "roura", "zbran", "pruka", "lruka",
)
DED_BONES = ("ded_jaw", "ded_rib_l", "ded_rib_r", "ded_tail1", "ded_tail2", "ded_tail3", "ded_hang1", "ded_hang2")
ALL_BONES = STOCK_BONES + DED_BONES
GLOW_GROUPS = ["kj_glow%d" % n for n in range(1, CFG.N_BANDS + 1)]

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if not argv:
    raise SystemExit("usage: blender -b <garagon.blend> --python finish_garagon.py -- <out_dir> [options]")
OUT_DIR = os.path.abspath(argv[0])
OPT = {"rest": None, "far": "hand", "weightfix": "0", "yaw": "0", "blend": None}
i = 1
while i < len(argv):
    key = argv[i].lstrip("-")
    if key not in OPT:
        raise SystemExit("unknown option %s" % argv[i])
    OPT[key] = argv[i + 1]
    i += 2
OPT["yaw"] = float(OPT["yaw"])
os.makedirs(OUT_DIR, exist_ok=True)
BLEND_DIR = os.path.dirname(bpy.data.filepath) if bpy.data.filepath else os.getcwd()

sys.path.insert(0, ADDON_DIR)
import io_import_p3d as addon  # noqa: E402

addon.register()
from io_import_p3d.export_p3d import export_p3d  # noqa: E402
import far_garagon  # noqa: E402

WARN = []
SUMMARY = {"creature": "garagon", "blend": bpy.data.filepath, "warnings": WARN, "mode": "finished", "model": CFG.MODEL + ".p3d"}
LOG = open(os.path.join(OUT_DIR, "finish.log"), "w", encoding="utf-8")


def say(msg):
    print("[finish] " + msg, flush=True)
    LOG.write(msg + "\n")
    LOG.flush()


def warn(msg):
    WARN.append(msg)
    say("warning: " + msg)


def from_file(p):
    return Vector((p[0], p[2], p[1]))


def to_file(v):
    return [round(float(v[0]), 3), round(float(v[2]), 3), round(float(v[1]), 3)]


# ---------------------------------------------------------------------------------------------------
# Input
# ---------------------------------------------------------------------------------------------------
meshes = [o for o in bpy.context.scene.objects if o.type == "MESH" and len(o.data.polygons) > 0]
if len(meshes) != 1:
    raise SystemExit("expected one creature mesh, found %s" % [o.name for o in meshes])
src = meshes[0]
SUMMARY["objects"] = [src.name]
if src.get("ud_test_input"):
    SUMMARY["test_input"] = str(src["ud_test_input"])

rest_path_in = OPT["rest"] or os.path.join(BLEND_DIR, "garagon_rest.json")
if os.path.isfile(rest_path_in):
    with open(rest_path_in, "r", encoding="utf-8") as fh:
        REST = json.load(fh)
    SUMMARY["rest_from"] = rest_path_in
elif src.get("ud_rest_json"):
    REST = json.loads(src["ud_rest_json"])
    SUMMARY["rest_from"] = "object property ud_rest_json"
else:
    raise SystemExit("no joint file: give --rest, or put garagon_rest.json beside the .blend")
if src.get("ud_rest_json") and os.path.isfile(rest_path_in):
    if json.loads(src["ud_rest_json"]).get("pivots") != REST.get("pivots"):
        warn("the joint file %s and the object's ud_rest_json differ in their pivots; the file is used" % rest_path_in)

PIV = {k: from_file(v) for k, v in REST["pivots"].items()}
PIV["bricho"] = from_file(REST["root"])
PTS = {k: from_file(v) for k, v in REST.get("points", {}).items()}
for need in ("mouth", "throat", "head_top", "hand_l", "hand_r", "foot_l", "foot_r", "heel_l", "heel_r"):
    if need not in PTS:
        warn("the joint file has no point '%s'" % need)


# ---------------------------------------------------------------------------------------------------
# Materials and textures
# ---------------------------------------------------------------------------------------------------
def material_image(mat):
    if not (mat and mat.use_nodes and mat.node_tree):
        return None
    nodes = [n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE" and n.image]
    return nodes[0].image if nodes else None


def fin_band(mat):
    """The glow band of a fin material (1..7), or 0 for a body sheet."""
    if mat is None:
        return 0
    if mat.get("ud_band"):
        return int(mat["ud_band"])
    m = FIN_NAME.match(mat.name)
    return int(m.group(1)) if m else 0


def stage_textures(obj):
    manifest = []
    for slot in obj.material_slots:
        mat = slot.material
        image = material_image(mat)
        if image is None:
            raise SystemExit("material '%s' has no image texture" % (mat.name if mat else None))
        srcp = os.path.normpath(bpy.path.abspath(image.filepath, library=image.library))
        if not os.path.isfile(srcp):
            raise SystemExit("texture file missing: %s" % srcp)
        w, h = image.size[0], image.size[1]
        stem = os.path.splitext(os.path.basename(srcp))[0].lower()
        band = fin_band(mat)
        if band and stem != "gar_fin%d" % band:
            raise SystemExit("fin material %s (band %d) uses the image %s; the contract wants gar_fin%d" % (mat.name, band, stem, band))
        tex = "%s\\%s.paa" % (ADDON, stem)
        if len(tex) > 31:
            raise SystemExit("texture path over 31 characters: %s" % tex)
        if max(w, h) > 4096 or (w & (w - 1)) or (h & (h - 1)):
            warn("sheet %s is %d x %d: DXT1 wants powers of two, 4096 at most" % (stem, w, h))
        mat["p3d_texture"] = tex
        mat["ud_stem"] = stem
        if band:
            mat["ud_band"] = band
        manifest.append({"png": srcp, "paa": stem + ".paa", "material": mat.name, "size": [w, h], "band": band,
                         "fullbright": bool(band)})
    stems = [m["paa"] for m in manifest]
    if len(set(stems)) != len(stems):
        raise SystemExit("two materials share one image: %s" % stems)
    return manifest


manifest = stage_textures(src)
fin_slots = {k: fin_band(s.material) for k, s in enumerate(src.material_slots) if fin_band(s.material)}
slot_of_band = {}
for k, b in fin_slots.items():
    if b in slot_of_band:
        raise SystemExit("two materials carry fin band %d" % b)
    slot_of_band[b] = k
missing_bands = [n for n in range(1, CFG.N_BANDS + 1) if n not in slot_of_band]
if missing_bands:
    raise SystemExit("no fin material for bands %s (want gar_fin1..gar_fin%d)" % (missing_bands, CFG.N_BANDS))
SUMMARY["sheets"] = {"body": [m["paa"] for m in manifest if not m["band"]], "fins": [m["paa"] for m in manifest if m["band"]]}


def world_bounds(obj):
    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def tri_count(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.polygons)


def lod_collection(root, name, resolution, props=None):
    col = bpy.data.collections.new(name)
    root.children.link(col)
    col["p3d_resolution"] = resolution
    for k, v in (props or {}).items():
        col["p3d_prop_" + k] = v
    return col


def inside_point(obj, guesses):
    mesh = obj.data
    bvh = BVHTree.FromPolygons([v.co for v in mesh.vertices], [tuple(p.vertices) for p in mesh.polygons])
    dirs = [Vector(d).normalized() for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1),
                                             (1, 1, 1), (-1, 1, 1), (1, -1, 1), (-1, -1, 1),
                                             (1, 1, -1), (-1, 1, -1), (1, -1, -1), (-1, -1, -1))]
    best, best_hits = None, -1
    for g in guesses:
        p = Vector(g)
        hits = sum(1 for d in dirs if bvh.ray_cast(p, d)[0] is not None)
        if hits > best_hits:
            best, best_hits = p, hits
        if hits == len(dirs):
            break
    return best, best_hits


def finish_lod(obj, anchor_at):
    """Split each fin band off (no shared point with a lit face or another band), add mip anchors, sort
    faces by material, write both no-light flags on the fins and rebuild kj_glow1..7 from the faces."""
    mesh = obj.data
    band_of = {k: fin_band(s.material) for k, s in enumerate(obj.material_slots)}
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bm.faces.ensure_lookup_table()
    for b in sorted(set(v for v in band_of.values() if v)):
        faces = [f for f in bm.faces if band_of.get(f.material_index) == b]
        if faces and len(faces) < len(bm.faces):
            bmesh.ops.split(bm, geom=faces)
            bm.faces.ensure_lookup_table()
    # anchor points are marked in a layer: BMesh reuses freed slots, so a new point's index says nothing
    tag = bm.verts.layers.int.new("ud_anchor")
    anchors = 0
    if anchor_at is not None:
        uv = bm.loops.layers.uv.active
        dv = bm.verts.layers.deform.verify()
        root_group = obj.vertex_groups["bricho"].index
        bm.faces.ensure_lookup_table()
        first = {}
        for f in bm.faces:
            if f.material_index not in first:
                first[f.material_index] = f.loops[0][uv].uv.copy()
        for k, (slot, at) in enumerate(sorted(first.items())):
            base = anchor_at + Vector((0.05 * k, 0.0, 0.0))
            vs = [bm.verts.new(base), bm.verts.new(base + Vector((0.03, 0, 0))), bm.verts.new(base + Vector((0, 0, 0.03)))]
            for v in vs:
                v[dv][root_group] = 1.0
                v[tag] = 1
            f = bm.faces.new(vs)
            f.material_index = slot
            f.smooth = True
            for loop in f.loops:
                loop[uv].uv = at
            anchors += 1
    bm.faces.sort(key=lambda f: f.material_index)
    bm.faces.index_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    for name in ("p3d_face_flags", "p3d_point_flags"):
        stale = mesh.attributes.get(name)
        if stale is not None:
            mesh.attributes.remove(stale)
    nv = len(mesh.vertices)
    is_anchor = np.zeros(nv, dtype=np.int32)
    mesh.attributes["ud_anchor"].data.foreach_get("value", is_anchor)
    mesh.attributes.remove(mesh.attributes["ud_anchor"])
    fflags = np.zeros(len(mesh.polygons), dtype=np.int32)
    pflags = np.zeros(nv, dtype=np.int32)
    lit = np.zeros(nv, dtype=bool)
    band_verts = {b: set() for b in range(1, CFG.N_BANDS + 1)}
    vert_band = np.zeros(nv, dtype=np.int32)
    clash = 0
    for poly in mesh.polygons:
        b = band_of.get(poly.material_index, 0)
        vs = list(poly.vertices)
        if b:
            fflags[poly.index] = FACE_NOLIGHT
            pflags[vs] = POINT_NOLIGHT
            for v in vs:
                if vert_band[v] and vert_band[v] != b:
                    clash += 1
                vert_band[v] = b
                if not is_anchor[v]:
                    band_verts[b].add(v)
        else:
            lit[vs] = True
    shared = int((lit & (pflags > 0)).sum())
    mesh.attributes.new("p3d_face_flags", "INT", "FACE").data.foreach_set("value", fflags)
    mesh.attributes.new("p3d_point_flags", "INT", "POINT").data.foreach_set("value", pflags)
    # kj_glow<n>: the fin faces of band n (the anchor triangles inside the pelvis are left out)
    for name in GLOW_GROUPS:
        vg = obj.vertex_groups.get(name)
        if vg is not None:
            obj.vertex_groups.remove(vg)
    for b, vs in band_verts.items():
        vg = obj.vertex_groups.new(name="kj_glow%d" % b)
        if vs:
            vg.add(sorted(vs), 1.0, "REPLACE")
    if shared:
        warn("%s: %d points are shared by a lit face and a fin face" % (obj.name, shared))
    if clash:
        warn("%s: %d fin points are shared by two bands" % (obj.name, clash))
    runs = 1 + sum(1 for k in range(1, len(mesh.polygons))
                   if mesh.polygons[k].material_index != mesh.polygons[k - 1].material_index)
    band_faces = {}
    for poly in mesh.polygons:
        b = band_of.get(poly.material_index, 0)
        if b:
            band_faces[b] = band_faces.get(b, 0) + 1
    return {"fin_faces": int((fflags > 0).sum()), "fin_faces_per_band": {str(b): band_faces.get(b, 0) for b in range(1, 8)},
            "nolight_points": int((pflags > 0).sum()), "points_shared_lit_and_fin": shared, "points_shared_by_two_bands": clash,
            "anchors": anchors, "material_runs": runs, "triangles": tri_count(mesh), "vertices": nv}


def split_vertices(obj):
    """What the engine makes of the points: one vertex per distinct (point, normal, UV)."""
    me = obj.data
    uvl = me.uv_layers.active
    if uvl is None:
        return len(me.vertices)
    return len({(l.vertex_index, tuple(round(c, 4) for c in n.vector), tuple(round(c, 4) for c in uv.uv))
                for l, n, uv in zip(me.loops, me.corner_normals, uvl.data)})


# ---------------------------------------------------------------------------------------------------
# Weights as arrays
# ---------------------------------------------------------------------------------------------------
class Skin:
    def __init__(self, obj):
        self.obj = obj
        mesh = obj.data
        self.n = len(mesh.vertices)
        self.P = np.array([v.co[:] for v in mesh.vertices], dtype=np.float64)
        self.names = [vg.name.lower() for vg in obj.vertex_groups]
        self.col = {n: k for k, n in enumerate(self.names)}
        self.W = np.zeros((self.n, len(self.names)))
        for v in mesh.vertices:
            for g in v.groups:
                self.W[v.index, g.group] = g.weight
        parent = np.arange(self.n)

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a
        for e in mesh.edges:
            a, b = find(e.vertices[0]), find(e.vertices[1])
            if a != b:
                parent[b] = a
        self.piece = np.array([find(k) for k in range(self.n)])

    def bone(self, name):
        if name not in self.col:
            self.col[name] = len(self.names)
            self.names.append(name)
            self.W = np.concatenate([self.W, np.zeros((self.n, 1))], axis=1)
        return self.col[name]

    def main(self):
        return np.argmax(self.W, axis=1)

    def pieces_with(self, name, share=0.02):
        k = self.bone(name)
        dom = self.main() == k
        out = []
        for pid in np.unique(self.piece[dom]):
            members = self.piece == pid
            if dom[members].sum() >= max(3, share * members.sum()):
                out.append(pid)
        return out

    def check(self):
        s = self.W.sum(axis=1)
        nb = (self.W > 0).sum(axis=1)
        q = self.W * 128.0
        off_step = int((np.abs(q - np.round(q)) > 1e-3).any(axis=1).sum())
        return {"vertices": int(self.n), "no_bone": int((s < 1e-6).sum()), "over_4_bones": int((nb > 4).sum()),
                "bones_per_vertex": {str(k): int((nb == k).sum()) for k in range(0, int(nb.max()) + 1) if (nb == k).any()},
                "sum_min": round(float(s.min()), 4), "sum_max": round(float(s.max()), 4),
                "sum_off_1_by_over_1_256": int((np.abs(s - 1.0) > 1.0 / 256).sum()),
                "weights_off_the_1_128_step": off_step}

    def write(self):
        """Writes the weights back, repairing only what breaks a rule: no bone (-> bricho), more than 4
        bones (the 4 largest kept), sums off 1. Weights under half a step (1/256) are dropped."""
        obj = self.obj
        s = self.W.sum(axis=1)
        bare = int((s < 1e-6).sum())
        if bare:
            warn("%d vertices carry no bone; put on bricho" % bare)
            self.W[s < 1e-6, self.bone("bricho")] = 1.0
        order = np.argsort(-self.W, axis=1)
        keep = np.zeros_like(self.W, dtype=bool)
        np.put_along_axis(keep, order[:, :4], True, axis=1)
        self.W[~keep] = 0.0
        self.W[self.W < 0.5 / 128.0] = 0.0
        self.W /= self.W.sum(axis=1)[:, None]
        for vg in list(obj.vertex_groups):
            obj.vertex_groups.remove(vg)
        for k, name in enumerate(self.names):
            idx = np.nonzero(self.W[:, k] > 0)[0]
            if len(idx) == 0:
                continue
            vg = obj.vertex_groups.new(name=name)
            for i_ in idx:
                vg.add([int(i_)], float(self.W[i_, k]), "REPLACE")


def smoothstep(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def fix_weights(skin):
    """creature_cfg.WEIGHTS-style rules (garagon_cfg.WEIGHTS), only with --weightfix 1."""
    report = []
    P = skin.P
    for rule in CFG.WEIGHTS:
        if rule[0] == "root":
            _, child, parent, joint, toward, t_in, t_out = rule
            origin = np.array(PIV[joint])
            d = np.array(PIV[toward]) - origin
            d /= np.linalg.norm(d)
            ic, ip = skin.bone(child), skin.bone(parent)
            pieces = skin.pieces_with(child)
            mask = np.isin(skin.piece, pieces) & ((skin.W[:, ic] + skin.W[:, ip]) > 0)
            t = (P[mask] - origin) @ d
            near = t < t_out
            idx = np.nonzero(mask)[0][near]
            s = smoothstep((t[near] - t_in) / (t_out - t_in))
            m = skin.W[idx, ic] + skin.W[idx, ip]
            skin.W[idx, ic] = m * s
            skin.W[idx, ip] = m * (1.0 - s)
            report.append("root of %s in %s: %d vertices re-weighted" % (child, parent, len(idx)))
        else:
            warn("weight rule %s is not known here" % (rule[0],))
    return report


# ---------------------------------------------------------------------------------------------------
# Helper meshes
# ---------------------------------------------------------------------------------------------------
def helper_object(name, collection, hulls=(), points=()):
    """hulls: [(corners (8 x 3), [selection names])]; points: [(co, [selection names])]."""
    verts, faces, groups = [], [], {}
    quads = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    for corners, names in hulls:
        base = len(verts)
        verts += [tuple(c) for c in corners]
        centre = np.mean(np.array(corners), axis=0)
        for q in quads:
            a, b, c = (np.array(corners[q[k]]) for k in range(3))
            nrm = np.cross(b - a, c - a)
            out = float(np.dot(nrm, a - centre))
            qq = q if out > 0 else tuple(reversed(q))
            faces.append((base + qq[0], base + qq[1], base + qq[2]))
            faces.append((base + qq[0], base + qq[2], base + qq[3]))
        for g in names:
            groups.setdefault(g, []).extend(range(base, base + 8))
    for co, names in points:
        verts.append(tuple(co))
        for g in names:
            groups.setdefault(g, []).append(len(verts) - 1)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    for g, idx in groups.items():
        obj.vertex_groups.new(name=g).add(idx, 1.0, "REPLACE")
    return obj


def frame_for(axis):
    w = np.array([0.0, 0.0, 1.0]) if axis is None else np.array(axis, dtype=np.float64)
    w /= np.linalg.norm(w)
    ref = np.array([1.0, 0.0, 0.0])
    if abs(float(ref @ w)) > 0.9:
        ref = np.array([0.0, 1.0, 0.0])
    u = ref - float(ref @ w) * w
    u /= np.linalg.norm(u)
    v = np.cross(w, u)
    return u, v, w


def fit_box(pts, axis, pct=1.5, min_side=0.0, clip_lo=None):
    if len(pts) < 6:
        return None
    u, v, w = frame_for(axis)
    a, b, t = pts @ u, pts @ v, pts @ w
    lo, hi = np.percentile(t, pct), np.percentile(t, 100.0 - pct)
    if clip_lo is not None:
        lo = max(lo, clip_lo)
    if hi - lo < 0.3:
        return None
    span = hi - lo
    ends = []
    for sel in (t <= lo + 0.45 * span, t >= hi - 0.45 * span):
        if sel.sum() < 3:
            sel = np.ones(len(pts), dtype=bool)
        a0, a1 = np.percentile(a[sel], pct), np.percentile(a[sel], 100.0 - pct)
        b0, b1 = np.percentile(b[sel], pct), np.percentile(b[sel], 100.0 - pct)
        if a1 - a0 < min_side:
            m = 0.5 * (a0 + a1)
            a0, a1 = m - 0.5 * min_side, m + 0.5 * min_side
        if b1 - b0 < min_side:
            m = 0.5 * (b0 + b1)
            b0, b1 = m - 0.5 * min_side, m + 0.5 * min_side
        ends.append((a0, a1, b0, b1))
    corners = []
    for (a0, a1, b0, b1), tt in zip(ends, (lo, hi)):
        for aa, bb in ((a0, b0), (a1, b0), (a1, b1), (a0, b1)):
            corners.append(aa * u + bb * v + tt * w)
    return corners


def box_volume(corners):
    c = np.array(corners)
    centre = c.mean(axis=0)
    vol = 0.0
    for q in [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]:
        for tri in ((q[0], q[1], q[2]), (q[0], q[2], q[3])):
            a, b, d = c[tri[0]] - centre, c[tri[1]] - centre, c[tri[2]] - centre
            vol += abs(float(np.dot(a, np.cross(b, d)))) / 6.0
    return vol


def joint_or_point(name):
    if name is None:
        return None
    if name.startswith("@"):
        return np.array(PTS[name[1:]])
    return np.array(PIV[name])


# ===================================================================================================
# Build
# ===================================================================================================
turn = Matrix.Rotation(math.radians(OPT["yaw"]), 4, "Z")
EMPTY = {o.name: turn @ o.matrix_world.translation for o in bpy.data.objects if o.type == "EMPTY"}

root = bpy.data.collections.new(ROOT_COLLECTION)
bpy.context.scene.collection.children.link(root)
lod0_col = lod_collection(root, "lod0", 1.0, {"lodnoshadow": "1"})
lod0 = src.copy()
lod0.data = src.data.copy()
lod0.name = "garagon_lod0"
lod0_col.objects.link(lod0)
lod0.data.transform(src.matrix_world)
lod0.matrix_world = Matrix.Identity(4)
if abs(OPT["yaw"]) > 1e-6:
    lod0.data.transform(turn)
lod0.data.update()
SUMMARY["yaw_deg"] = OPT["yaw"]
lo, hi = world_bounds(lod0)
if abs(lo.z) > 0.05:
    warn("lowest point is at z = %.2f m; moved by %.2f m so the feet stand on z = 0" % (lo.z, -lo.z))
    lod0.data.transform(Matrix.Translation((0, 0, -lo.z)))
    lod0.data.update()
    lo, hi = world_bounds(lod0)
mesh0 = lod0.data
# the stature: the crown of the head (the joint file's height_m); the fins stand higher
H = float(REST.get("height_m") or hi.z)
SUMMARY["bounds"] = {"min": [round(c, 3) for c in lo], "max": [round(c, 3) for c in hi]}
SUMMARY["height_m"] = round(H, 3)
SUMMARY["height_with_fins_m"] = round(hi.z, 3)
SUMMARY["depth_forward_m"] = round(-lo.y, 2)
reach = max(abs(lo.x), abs(hi.x), abs(lo.y), abs(hi.y))
SUMMARY["plan_reach_m"] = round(reach, 2)
if reach > 20:
    warn("a part reaches %.1f m from the origin in plan view (keep within 20, grid margin 25)" % reach)

# ---- face attributes: every fin face on its band's material -------------------------------------------
kind = np.zeros(len(mesh0.polygons), dtype=np.int64)
band_attr = np.zeros(len(mesh0.polygons), dtype=np.int64)
if "ud_kind" in mesh0.attributes:
    mesh0.attributes["ud_kind"].data.foreach_get("value", kind)
else:
    warn("no face attribute ud_kind")
if "ud_band" in mesh0.attributes:
    mesh0.attributes["ud_band"].data.foreach_get("value", band_attr)
else:
    warn("no face attribute ud_band; the bands are read from the materials")
mat_idx = np.zeros(len(mesh0.polygons), dtype=np.int64)
mesh0.polygons.foreach_get("material_index", mat_idx)
mat_band = np.array([fin_band(lod0.material_slots[m].material) for m in mat_idx])
moved = 0
if "ud_band" in mesh0.attributes:
    wrong = np.nonzero((band_attr > 0) & (mat_band != band_attr))[0]
    for f in wrong:
        mat_idx[f] = slot_of_band[int(band_attr[f])]
    moved = len(wrong)
    stray = int(((band_attr == 0) & (mat_band > 0)).sum())
    if stray:
        warn("%d faces with ud_band 0 are on a fin material (left there)" % stray)
    if moved:
        warn("%d fin faces were on another material than gar_fin<their band>; moved" % moved)
        mesh0.polygons.foreach_set("material_index", mat_idx.astype(np.int32))
        mesh0.update()
    if ((kind == 2) != (band_attr > 0)).any():
        warn("%d faces disagree between ud_kind 2 (fin) and ud_band > 0" % int(((kind == 2) != (band_attr > 0)).sum()))
mat_band = np.array([fin_band(lod0.material_slots[m].material) for m in mat_idx])
SUMMARY["fin_faces_moved_to_their_band"] = moved
SUMMARY["lod0_faces_per_band"] = {str(b): int((mat_band == b).sum()) for b in range(1, CFG.N_BANDS + 1)}

# ---- the kj_glow groups of the input: checked against the faces, then rebuilt per LOD at the end ----------
names_in = [vg.name for vg in lod0.vertex_groups]
glow_check = {}
for b in range(1, CFG.N_BANDS + 1):
    vg = lod0.vertex_groups.get("kj_glow%d" % b)
    face_verts = set()
    for p in mesh0.polygons:
        if mat_band[p.index] == b:
            face_verts.update(p.vertices)
    if vg is None:
        glow_check[b] = "missing in the input"
        continue
    gi = vg.index
    in_group = {v.index for v in mesh0.vertices for g in v.groups if g.group == gi and g.weight > 0}
    glow_check[b] = {"group_vertices": len(in_group), "fin_face_vertices": len(face_verts),
                     "group_not_on_band": len(in_group - face_verts), "band_not_in_group": len(face_verts - in_group)}
SUMMARY["input_glow_groups"] = glow_check
for b, row in glow_check.items():
    if row == "missing in the input" or row["group_not_on_band"] or row["band_not_in_group"]:
        warn("input group kj_glow%d does not match the fin faces of band %d: %s (rebuilt from the faces)" % (b, b, row))
for vg in [vg for vg in lod0.vertex_groups if vg.name.lower() not in ALL_BONES]:
    if vg.name not in GLOW_GROUPS:
        warn("vertex group '%s' is not a bone of SKELETON.md; dropped" % vg.name)
    lod0.vertex_groups.remove(vg)
if "bricho" not in lod0.vertex_groups:
    lod0.vertex_groups.new(name="bricho")

# ---- skin ---------------------------------------------------------------------------------------------
skin = Skin(lod0)
SUMMARY["weights_as_given"] = skin.check()
say("weights as given: %s" % SUMMARY["weights_as_given"])
SUMMARY["pieces"] = int(len(np.unique(skin.piece)))
if OPT["weightfix"] == "1":
    SUMMARY["weight_fixes"] = fix_weights(skin)
skin.write()
skin = Skin(lod0)
SUMMARY["weights_as_written"] = skin.check()
SUMMARY["skin"] = "bones: %s" % sorted(vg.name for vg in lod0.vertex_groups)

fin_vert = np.zeros(skin.n, dtype=bool)
eye_vert = {"l": [], "r": []}
for poly in mesh0.polygons:
    if mat_band[poly.index]:
        fin_vert[list(poly.vertices)] = True
    if kind[poly.index] == 3:
        for v in poly.vertices:
            eye_vert["l" if skin.P[v, 0] > 0 else "r"].append(v)
main_bone = np.array([skin.names[k] for k in skin.main()])
P0 = skin.P

# sticks (long thin pieces) are kept out of the measured points and hulls, as for Dedushka A
stick = np.zeros(skin.n, dtype=bool)
for pid in np.unique(skin.piece):
    members = skin.piece == pid
    q = P0[members]
    if len(q) < 4:
        continue
    c = q - q.mean(axis=0)
    _u, sv, _vt = np.linalg.svd(c, full_matrices=False)
    ext = np.sort(np.ptp(c @ _vt.T, axis=0))[::-1]
    if ext[0] > 6.0 and ext[1] < 0.9:
        stick[members] = True
SUMMARY["stick_vertices"] = int(stick.sum())
body_vert = ~stick & ~fin_vert
# where each bone's vertices are (main bone, fins left out): file space min / max, for the art lane
SUMMARY["bone_extent_file"] = {}
for b_ in sorted(set(main_bone)):
    q_ = P0[(main_bone == b_) & body_vert]
    if len(q_):
        SUMMARY["bone_extent_file"][b_] = {"vertices": int(len(q_)), "min": to_file(Vector(q_.min(axis=0))), "max": to_file(Vector(q_.max(axis=0)))}

# ---- points measured on the mesh -------------------------------------------------------------------------
def lowest_of(bones):
    sel = np.isin(main_bone, bones) & body_vert
    if not sel.any():
        return None
    k = np.nonzero(sel)[0][np.argmin(P0[sel, 2])]
    return Vector(P0[k])


def farthest_of(bones, origin):
    sel = np.isin(main_bone, bones) & body_vert
    if not sel.any():
        return None
    d = np.linalg.norm(P0[sel] - np.array(origin), axis=1)
    return Vector(P0[np.nonzero(sel)[0][np.argmax(d)]])


for s_, en in (("l", "l"), ("p", "r")):
    claw = lowest_of([s_ + "ruka"])
    if claw is not None:
        PTS["claw_" + en] = claw
    toe = np.isin(main_bone, [s_ + "prsty"]) & body_vert
    if toe.any():
        k = np.nonzero(toe)[0][np.argmin(P0[toe, 1])]
        PTS["toe_" + en] = Vector((P0[k][0], P0[k][1], 0.0))
if "ded_tail3" in PIV:
    PTS["tail_tip"] = farthest_of(["ded_tail3"], PIV["ded_tail3"])
jaw_tip = farthest_of(["ded_jaw"], PIV.get("ded_jaw", PIV["hlava"]))
if jaw_tip is not None:
    PTS["jaw_tip"] = jaw_tip
head_sel = (main_bone == "hlava") & body_vert
PTS["head"] = Vector(0.5 * (np.percentile(P0[head_sel], 5, axis=0) + np.percentile(P0[head_sel], 95, axis=0)))
body_tris = [tuple(p.vertices) for p in mesh0.polygons if not mat_band[p.index]]
bvh_body = BVHTree.FromPolygons([v.co for v in mesh0.vertices], body_tris)
bvh0 = BVHTree.FromPolygons([v.co for v in mesh0.vertices], [tuple(p.vertices) for p in mesh0.polygons])
# the front of the chest at the chest joint's height (zamerny, the aim point, sits a metre inside it)
cz = PIV["hrudnik"].z
hit = bvh_body.ray_cast(Vector((0.0, lo.y - 5.0, cz)), Vector((0.0, 1.0, 0.0)), 200.0)
if hit[0] is None:
    warn("no chest front found at %.1f m; zamerny at the chest joint" % cz)
    chest_front = PIV["hrudnik"].copy()
else:
    chest_front = hit[0]
PTS["chest_front"] = chest_front
SUMMARY["chest_front_file"] = to_file(chest_front)
# the eyes: the middle of each eye piece (ud_kind 3), moved onto its nearest face
EYES = {}
for en, vs in eye_vert.items():
    if len(vs) >= 3:
        c = Vector(P0[np.unique(vs)].mean(axis=0))
        h_ = bvh0.find_nearest(c)
        EYES[en] = h_[0] if h_[0] is not None else c
if len(EYES) != 2:
    warn("eye pieces found: %s (want l and r); the eye points are guessed from the head" % sorted(EYES))
    base = (PIV["hlava"] + PTS.get("head_top", PIV["hlava"]) + PTS.get("mouth", PIV["hlava"])) / 3.0
    EYES = {"l": base + Vector((1.5, 0, 0)), "r": base + Vector((-1.5, 0, 0))}

# ---- the joint file of this build --------------------------------------------------------------------------
rest_out = json.loads(json.dumps(REST))
rest_out.setdefault("anim", {}).update(CFG.ANIM)
rest_out.setdefault("points", {})
H8 = 0.08 * H
for en in ("l", "r"):
    if "claw_" + en in PTS and PTS["claw_" + en].z < H8:
        rest_out["points"]["claw_" + en] = to_file(PTS["claw_" + en])
if "tail_tip" in PTS and PTS["tail_tip"] is not None:
    rest_out["points"]["tail_tip"] = to_file(PTS["tail_tip"])
if "mouth" in PTS:
    rest_out["points"].setdefault("breath", to_file(PTS["mouth"]))
    rest_out["points"].setdefault("furnace", to_file(PTS["mouth"]))
trunk_sel = np.isin(main_bone, ["hrudnik", "zebra", "bricho"]) & body_vert
trunk_depth = float(-P0[trunk_sel, 1].min())
rest_out["anim"]["fall_depth"] = round(min(trunk_depth, float(-chest_front.y) + 0.085 * H), 2)
SUMMARY["fall"] = {"trunk_forward_depth_m": round(trunk_depth, 2), "lift_m": rest_out["anim"]["fall_depth"]}
rest_out["note"] = REST.get("note", "") + " Finished by garagon\\model\\finish_garagon.py: anim fall settings, claw, tail tip and breath points."
rest_path = os.path.join(OUT_DIR, "dedushka_rest.json")
with open(rest_path, "w", encoding="utf-8") as fh:
    json.dump(rest_out, fh, indent=1, sort_keys=True)
SUMMARY["rest_json"] = rest_path


# ---- visual LODs --------------------------------------------------------------------------------------------
def small_sheets(manifest_, px, folder):
    """The LOD0 sheets at px for the far bakes (far_lod reads <folder>/<stem>.png)."""
    os.makedirs(folder, exist_ok=True)
    for m in manifest_:
        img = bpy.data.images.load(m["png"])
        if max(img.size) > px:
            img.scale(px, px)
        img.filepath_raw = os.path.join(folder, os.path.splitext(m["paa"])[0] + ".png")
        img.file_format = "PNG"
        img.save()
        bpy.data.images.remove(img)
    return folder


lods = [lod0]
far_info = []
if OPT["far"] == "hand":
    tex_small = small_sheets(manifest, CFG.FAR_TEX_PX, os.path.join(OUT_DIR, "_tex_far_src"))
    far_objs, far_info, far_manifest = far_garagon.build(
        lod0=lod0, skin_cls=Skin, fin_slots=set(fin_slots), root=root, height=H, out_dir=OUT_DIR, texdir=tex_small,
        manifest=manifest, cfg=CFG.FAR, fin_ratios=CFG.FAR_FINS, fin_min_tris=CFG.FAR_FIN_MIN_TRIS,
        lod_collection=lod_collection, addon=ADDON, say=say, warn=warn, shadow_max=CFG.SHADOW_MAX_FACES)
    lods += far_objs
    manifest += far_manifest
    import shutil
    shutil.rmtree(tex_small, ignore_errors=True)
elif OPT["far"] != "none":
    raise SystemExit("--far hand or none")

r = PIV["bricho"]
guesses = [r, r + Vector((0, 0, 1)), r + Vector((0, 0, -1)), r + Vector((0, 1, 0)), r + Vector((0, -1, 0))]
cx, cy = (lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5
for zf in (0.45, 0.5, 0.4, 0.55, 0.6):
    for dy in (0.0, 2.0, -2.0, 4.0):
        guesses.append(Vector((cx, cy + dy, zf * H)))
anchor, hits = inside_point(lod0, guesses)
SUMMARY["mip_anchor_at"] = [round(c, 2) for c in anchor]
SUMMARY["mip_anchor_rays_hit"] = "%d of 14" % hits
SUMMARY["lod_detail"] = []
for k, obj in enumerate(lods):
    row = finish_lod(obj, anchor if k == 0 else None)
    row["lod"] = k
    row["split_vertices_estimate"] = split_vertices(obj)
    if row["split_vertices_estimate"] > 32767:
        warn("LOD %d has about %d vertices after normal and UV splits; the engine limit is 32767" % (k, row["split_vertices_estimate"]))
    empty = [b for b, n in row["fin_faces_per_band"].items() if n == 0]
    if empty:
        warn("LOD %d: no fin faces in bands %s" % (k, empty))
    SUMMARY["lod_detail"].append(row)
    say("LOD %d: %s" % (k, row))
last = lods[-1]
if len(last.data.polygons) > CFG.SHADOW_MAX_FACES:
    warn("the last visual LOD (the shadow) has %d faces, over %d" % (len(last.data.polygons), CFG.SHADOW_MAX_FACES))

# ---- collision and hit shapes ---------------------------------------------------------------------------------
floor = max(6.0, CFG.GEO_FLOOR * H)
swing = CFG.GEO_SWING_MARGIN
SWINGING = ("biceps", "loket", "ruka", "ded_tail", "ded_hang", "ded_jaw", "stehno")
fire_hulls, geo_hulls, hull_report = [], [], []
region_of = {h: reg for reg, hs in CFG.REGIONS.items() for h in hs}
hull_ok = ~stick & (~fin_vert if CFG.HULL_SKIP_FINS else np.ones(skin.n, dtype=bool))
throat_sel = None
for name, owner, bones, a_from, a_to, opt in CFG.HULLS:
    sel = np.isin(main_bone, bones) & hull_ok
    if sel.sum() < 6:
        warn("hull %s: no vertices on %s" % (name, bones))
        continue
    axis = None
    if a_from is not None and a_to is not None:
        try:
            axis = joint_or_point(a_to) - joint_or_point(a_from)
        except KeyError:
            axis = None
        if axis is not None and np.linalg.norm(axis) < 0.5:
            axis = None
    min_side = opt.get("min_side", 0.0)
    entries = []          # (hull name, its points, axis, pct)
    if opt.get("split_throat") and "throat" in PTS:
        tp = np.array(PTS["throat"])
        throat_sel = np.isin(main_bone, CFG.THROAT["bones"]) & hull_ok & (np.linalg.norm(P0 - tp, axis=1) < CFG.THROAT["r"])
        entries.append((opt["split_throat"], P0[throat_sel], None, 1.0, CFG.THROAT["min_side"]))
        entries.append((name, P0[sel & ~throat_sel], axis, 1.5, min_side))
        SUMMARY["throat_piece_vertices"] = int(throat_sel.sum())
    else:
        entries.append((name, P0[sel], axis, 0.5 if opt.get("flat") else 1.5, min_side))
    for hname, pts_, ax, pct, ms in entries:
        corners_ = fit_box(pts_, ax, pct, ms)
        if corners_ is None:
            warn("hull %s: nothing to wrap" % hname)
            continue
        corners_ = [np.array([c_[0], c_[1], max(c_[2], 0.0)]) for c_ in corners_]
        sels = [owner, "ded_hull_" + hname]
        if hname in region_of:
            sels.append(region_of[hname])
        fire_hulls.append((corners_, sels))
        c = np.array(corners_)
        row = {"hull": hname, "bone": owner, "volume_m3": round(box_volume(corners_), 1),
               "low_m": round(float(c[:, 2].min()), 2), "high_m": round(float(c[:, 2].max()), 2), "in_collision": False}
        if not opt.get("fire"):
            cut = floor + (swing if any(owner.endswith(s) or owner.startswith(s) for s in SWINGING) else 0.0)
            keep = pts_[pts_[:, 2] >= cut]
            gbox = fit_box(keep, ax, 1.5, ms) if len(keep) >= 6 else None
            if gbox is not None:
                for k in range(8):
                    if gbox[k][2] < cut:
                        gbox[k] = np.array([gbox[k][0], gbox[k][1], cut])
                geo_hulls.append((gbox, [owner, "ded_hull_" + hname]))
                row["in_collision"] = True
                row["collision_low_m"] = round(float(np.array(gbox)[:, 2].min()), 2)
        hull_report.append(row)
SUMMARY["hulls"] = hull_report
SUMMARY["geometry_floor_m"] = round(floor, 2)


def half_diagonal(hulls):
    c = np.concatenate([np.array(h[0]) for h in hulls])
    return 0.5 * float(np.linalg.norm(c.max(axis=0) - c.min(axis=0))), 0.5 * (c.max(axis=0) + c.min(axis=0))


# The engine's "geometry radius" is half the diagonal of the Geometry LOD's box; the AI's "is it worth
# firing" gate and the damage scale read it (VehicleAICombat.cpp, Target.cpp, Dammage.cpp). The shared
# combat tuning was measured on Dedushka A's 21.32 m, so the shape is drawn in about its centre to
# garagon_cfg.GEO_RADIUS when it is larger (None: life size).
r_now, centre = half_diagonal(geo_hulls)
SUMMARY["geometry_radius_as_fitted_m"] = round(r_now, 3)
_c_all = np.concatenate([np.array(h[0]) for h in geo_hulls])
SUMMARY["geometry_box_as_fitted"] = {"min": [round(float(x), 2) for x in _c_all.min(axis=0)],
                                     "max": [round(float(x), 2) for x in _c_all.max(axis=0)]}
# what each box adds to the radius (the radius with that box left out), for choosing what to leave out
SUMMARY["geometry_radius_without"] = {h[1][1][len("ded_hull_"):]: round(half_diagonal([g for g in geo_hulls if g is not h])[0], 2)
                                      for h in geo_hulls}
if CFG.GEO_RADIUS and r_now > CFG.GEO_RADIUS:
    f = CFG.GEO_RADIUS / r_now
    geo_hulls = [([centre + f * (np.array(c_) - centre) for c_ in h[0]], h[1]) for h in geo_hulls]
    SUMMARY["geometry_drawn_in_by"] = round(f, 3)
r_now, _c = half_diagonal(geo_hulls)
SUMMARY["geometry_radius_m"] = round(r_now, 3)
SUMMARY["geometry_lowest_m"] = round(float(min(np.array(h[0])[:, 2].min() for h in geo_hulls)), 2)
say("collision shape: %d boxes, radius %.2f m (fitted %.2f), lowest point %.2f m; hit shape: %d boxes"
    % (len(geo_hulls), r_now, SUMMARY["geometry_radius_as_fitted_m"], SUMMARY["geometry_lowest_m"], len(fire_hulls)))

by_name = {h[1][1][len("ded_hull_"):]: np.array(h[0]) for h in fire_hulls}
combat = {"legs_up_m": round(max(PIV["lstehno"].z, PIV["pstehno"].z) + 0.5, 2)}
if "head" in by_name:
    hc = np.array(PTS["head"])
    far_c = float(np.linalg.norm(by_name["head"] - hc, axis=1).max())
    combat.update({"head_point": "ded_head", "head_r_m": round(0.75 * far_c, 2),
                   "head_right_fwd_up": [round(-float(hc[0]), 2), round(-float(hc[1]), 2), round(float(hc[2]), 2)]})
if "throat" in by_name and "throat" in PTS:
    tb = by_name["throat"]
    tp = PTS["throat"]
    # (not written as furnace_r_m: the creature table's kjWeakR is the integration lane's to set)
    combat.update({"throat_point": "gar_throat", "throat_r_m": round(0.75 * 0.5 * float(np.hypot(np.ptp(tb[:, 0]), np.ptp(tb[:, 2]))), 2),
                   "throat_right_fwd_up": [round(-float(tp[0]), 2), round(-float(tp[1]), 2), round(float(tp[2]), 2)]})
SUMMARY["combat"] = combat
say("hit regions: %s" % combat)

geo = lod_collection(root, "Geometry", "Geometry", {"autocenter": "0"})
geo["p3d_mass"] = CFG.MASS_KG
helper_object("garagon_geometry", geo, hulls=geo_hulls)
fire = lod_collection(root, "FireGeometry", "FireGeometry")
helper_object("garagon_firegeometry", fire, hulls=fire_hulls)

# ---- memory points ------------------------------------------------------------------------------------------
mem = lod_collection(root, "Memory", "Memory")
mouth = PTS.get("mouth", PIV["hlava"])
throat = PTS.get("throat", 0.5 * (PIV["krk"] + mouth))
down = math.radians(CFG.BREATH_DOWN_DEG)
breath_dir = mouth + Vector((0.0, -math.cos(down), -math.sin(down)))
zamerny = chest_front + Vector((0.0, CFG.ZAMERNY_IN_M, 0.0))
eye = (EYES["l"] + EYES["r"]) * 0.5
hand_r, hand_l = PTS.get("hand_r", PIV["pruka"]), PTS.get("hand_l", PIV["lruka"])
foot_l, foot_r = PTS.get("foot_l", PIV["lchodidlo"]), PTS.get("foot_r", PIV["pchodidlo"])
back = PIV["hrudnik"] + Vector((0, 4.0, 3.0))


def sole_bone(side, p):
    return side + ("prsty" if p.y < PIV[side + "prsty"].y - 1e-6 else "chodidlo")


pts = [
    (zamerny, ["zamerny", "hrudnik"]),
    (PIV["bricho"] + Vector((0, 0, 6)), ["osa mireni", "bricho"]),
    (PIV["krk"], ["osa otaceni", "hrudnik"]),
    (eye, ["pilot", "hlava"]),
    (Vector((foot_l.x, foot_l.y, 0.05)), ["stopaL", sole_bone("l", foot_l)]),
    (Vector((foot_r.x, foot_r.y, 0.05)), ["stopaP", sole_bone("p", foot_r)]),
    (hand_r, ["zbran"]), (hand_r + Vector((0, -2, 0)), ["zbran"]),
    (back, ["roura"]), (back + Vector((0, 0, 2)), ["roura"]),
    (hand_r, ["pruka", "granat"]), (hand_l, ["lruka", "granat2"]),
    (zamerny + Vector((0, 0, -1)), ["doplnovani", "hrudnik"]), (zamerny + Vector((0, 0, -2)), ["doplnovani2", "hrudnik"]),
    # the breath leaves the mouth: the old beam points are there too, in the head
    (mouth, ["ded_mouth", "hlava"]),
    (mouth, ["gar_breath", "hlava"]), (breath_dir, ["gar_breath_dir", "hlava"]),
    (mouth, ["ded_furnace", "hlava"]), (breath_dir, ["ded_furnace_dir", "hlava"]),
    (throat, ["gar_throat", "krk"]),
    (PTS["head"], ["ded_head", "hlava"]),
    (PTS.get("head_top", PIV["hlava"]), ["ded_head_top", "hlava"]),
    (EYES["l"], ["ded_eye_l", "hlava"]), (EYES["r"], ["ded_eye_r", "hlava"]),
    (hand_l, ["ded_hand_l", "lruka"]), (hand_r, ["ded_hand_r", "pruka"]),
    (Vector((foot_l.x, foot_l.y, 0.05)), ["ded_sole_l", sole_bone("l", foot_l)]),
    (Vector((foot_r.x, foot_r.y, 0.05)), ["ded_sole_r", sole_bone("p", foot_r)]),
    (PIV["lholen"], ["ded_knee_l", "lholen"]), (PIV["pholen"], ["ded_knee_r", "pholen"]),
]
for en, side in (("l", "l"), ("r", "p")):
    if "heel_" + en in PTS:
        hp_ = PTS["heel_" + en]
        pts.append((Vector((hp_.x, hp_.y, 0.05)), ["ded_heel_" + en, sole_bone(side, hp_)]))
    if "toe_" + en in PTS:
        pts.append((Vector((PTS["toe_" + en].x, PTS["toe_" + en].y, 0.05)), ["ded_toe_" + en, side + "prsty"]))
    if "claw_" + en in PTS:
        pts.append((PTS["claw_" + en], ["ded_claw_" + en, side + "ruka"]))
if "jaw_tip" in PTS:
    pts.append((PTS["jaw_tip"], ["ded_jaw_tip", "ded_jaw"]))
if PTS.get("tail_tip") is not None:
    pts.append((PTS["tail_tip"], ["ded_tail_tip", "ded_tail3"]))
for bone in ALL_BONES:
    if bone in PIV and bone not in ("lzadek", "pzadek", "roura", "zbran"):
        pts.append((PIV[bone], [bone]))
helper_object("garagon_memory", mem, points=pts)
mem_report = []
for co, names in pts:
    h_ = bvh0.find_nearest(Vector(co))
    point_name = next((n for n in names if n not in ALL_BONES), names[0])
    bone_name = next((n for n in names if n in ALL_BONES), names[0])
    mem_report.append({"point": point_name, "bone": bone_name, "at_file": to_file(Vector(co)),
                       "to_surface_m": round(h_[3], 2) if h_[0] is not None else None})
SUMMARY["memory"] = mem_report

land = lod_collection(root, "LandContact", "LandContact")
helper_object("garagon_landcontact", land, points=[((0, 0, 0), [])])
hit_col = lod_collection(root, "HitPoints", "HitPoints")
hp = [(PTS["head"], ["hlava"]), (0.5 * (PIV["hrudnik"] + zamerny), ["hrudnik", "telo"]), (PIV["bricho"], ["bricho", "telo"])]
for s_ in ("l", "p"):
    hp += [(0.5 * (PIV[s_ + "biceps"] + PIV[s_ + "loket"]), [s_ + "biceps", "ruce"]),
           (0.5 * (PIV[s_ + "loket"] + PIV[s_ + "ruka"]), [s_ + "loket", "ruce"]),
           (0.5 * (PIV[s_ + "stehno"] + PIV[s_ + "holen"]), [s_ + "stehno", "nohy"]),
           (0.5 * (PIV[s_ + "holen"] + PIV[s_ + "chodidlo"]), [s_ + "holen", "nohy"]),
           (PIV[s_ + "chodidlo"], [s_ + "chodidlo", "nohy"])]
helper_object("garagon_hitpoints", hit_col, points=hp)

# ---- export -------------------------------------------------------------------------------------------------
out_p3d = os.path.join(OUT_DIR, CFG.MODEL + ".p3d")
result = export_p3d(out_p3d, root)
WARN.extend(result.get("warnings") or [])
SUMMARY["p3d"] = out_p3d
SUMMARY["lods"] = result["lods"]
SUMMARY["textures"] = manifest
SUMMARY["far"] = far_info
long_tex = [t for l in result["lods"] for t in l["textures"] if len(t) > 31]
if long_tex:
    raise SystemExit("texture names over 31 characters: %s" % sorted(set(long_tex)))
with open(os.path.join(OUT_DIR, "dedushka_export.json"), "w", encoding="utf-8") as fh:
    json.dump(SUMMARY, fh, indent=1, default=str)
if OPT["blend"]:
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(OPT["blend"]), check_existing=False, compress=True)
say("%s, wrote %s (%d bytes), %d textures, %d warnings" % (SUMMARY["mode"], out_p3d, result["bytes"], len(manifest), len(WARN)))
LOG.close()
