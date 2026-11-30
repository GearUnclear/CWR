"""Checks a finished Garagon P3D by reading it back, not from the exporter's own bookkeeping.

  blender --background --factory-startup --python verify_garagon.py -- <garagon.p3d> [--json <out.json>]

Two readers:
1. The add-on's own importer (io_import_p3d, through PoseidonFormats.dll; the main checkout's build is
   used when POSEIDON_FORMATS_DLL is not set). Per visual LOD: kj_glow1..7 exist and hold faces, every
   such face carries udgaragon\\gar_fin<n>.paa and the no-light face flag, every face of that texture
   is in the selection (the LOD0 mip anchors excepted), no lit face is flagged; every vertex is in a
   bone, at most 4 bones; vertex counts. Memory: every contract point exists and is in its bone.
2. mlod_writer.read_mlod (the byte layout): point flags (POINT_NOLIGHT on every fin face's points and on
   no point of a lit face), textures per LOD, and the shadow LOD's face count.

Exit code 0 when every check passes, 1 otherwise. Prints one line per check.
"""
import json
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
ADDON_DIR = os.path.join(ENGINE_ROOT, "apps", "tools", "BlenderAddon")
DEFAULT_DLL = r"D:\Arma_CWA\arma_CWR\dist\x64-win-rwdi\PoseidonFormats.dll"
sys.path.insert(0, ADDON_DIR)
sys.path.insert(0, os.path.join(ADDON_DIR, "io_import_p3d"))

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
if not argv:
    raise SystemExit("usage: blender -b --python verify_garagon.py -- <garagon.p3d> [--json out.json]")
P3D = os.path.abspath(argv[0])
OUT_JSON = argv[argv.index("--json") + 1] if "--json" in argv else None
os.environ.setdefault("POSEIDON_FORMATS_DLL", DEFAULT_DLL)

import io_import_p3d as addon  # noqa: E402
from io_import_p3d import import_p3d  # noqa: E402
import mlod_writer as mw  # noqa: E402

addon.register()
BONES = {
    "pchodidlo", "lchodidlo", "pprsty", "lprsty", "lholen", "pholen", "pstehno", "lstehno", "pzadek", "lzadek", "bricho",
    "zebra", "hrudnik", "krk", "prameno", "lrameno", "hlava", "pbiceps", "lbiceps", "ploket", "lloket", "roura", "zbran",
    "pruka", "lruka", "ded_jaw", "ded_rib_l", "ded_rib_r", "ded_tail1", "ded_tail2", "ded_tail3", "ded_hang1", "ded_hang2",
}
MEMORY = {
    "zamerny": "hrudnik", "osa mireni": "bricho", "osa otaceni": "hrudnik", "pilot": "hlava", "stopal": None, "stopap": None,
    "zbran": "zbran", "roura": "roura", "granat": "pruka", "granat2": "lruka", "doplnovani": "hrudnik", "doplnovani2": "hrudnik",
    "ded_furnace": "hlava", "ded_furnace_dir": "hlava", "ded_mouth": "hlava", "gar_breath": "hlava", "gar_breath_dir": "hlava",
    "gar_throat": "krk", "ded_head": "hlava", "ded_head_top": "hlava", "ded_eye_l": "hlava", "ded_eye_r": "hlava",
    "ded_hand_l": "lruka", "ded_hand_r": "pruka", "ded_claw_l": "lruka", "ded_claw_r": "pruka", "ded_sole_l": None,
    "ded_sole_r": None, "ded_heel_l": None, "ded_heel_r": None, "ded_toe_l": "lprsty", "ded_toe_r": "pprsty",
    "ded_knee_l": "lholen", "ded_knee_r": "pholen", "ded_jaw_tip": "ded_jaw", "ded_tail_tip": "ded_tail3",
}
FIN_TEX = {"udgaragon\\gar_fin%d.paa" % n: n for n in range(1, 8)}
RESULTS = []


def check(ok, what):
    RESULTS.append({"ok": bool(ok), "check": what})
    print("[verify] %s %s" % ("ok  " if ok else "FAIL", what), flush=True)


# ---------------------------------------------------------------------------------------------------
# 1. the add-on's importer
# ---------------------------------------------------------------------------------------------------
bpy.ops.wm.read_factory_settings(use_empty=True)
import_p3d.do_import(bpy.context, P3D, {"import_materials": True, "import_selections": True, "import_normals": True,
                                        "import_proxies": False, "import_properties": True, "lod_filter": "ALL"})
objs = sorted([o for o in bpy.data.objects if o.type == "MESH" and "cwr_lod_resolution" in o.keys()],
              key=lambda o: o["cwr_lod_index"])
visual = [o for o in objs if float(o["cwr_lod_resolution"]) < 1000.0]
check(len(visual) >= 4, "visual LODs read back: %d (%s)" % (len(visual), [round(float(o["cwr_lod_resolution"]), 2) for o in visual]))
report = {"lods": []}
for o in visual:
    me = o.data
    li = int(o["cwr_lod_index"])
    names = [g.name.lower() for g in o.vertex_groups]
    vg_of = {g.name.lower(): g.index for g in o.vertex_groups}
    members = {k: set() for k in range(len(names))}
    bones_per_v = []
    for v in me.vertices:
        nb = 0
        for g in v.groups:
            if g.weight > 0:
                members[g.group].add(v.index)
                if names[g.group] in BONES:
                    nb += 1
        bones_per_v.append(nb)
    ff = me.attributes.get("cwr_face_flags")
    flags = [ff.data[p.index].value if ff else 0 for p in me.polygons]
    tex = [str(o.material_slots[p.material_index].material.get("cwr_texture", "")).lower() if o.material_slots else "" for p in me.polygons]
    row = {"lod": li, "resolution": round(float(o["cwr_lod_resolution"]), 2), "vertices": len(me.vertices), "faces": len(me.polygons),
           "textures": sorted(set(tex)), "bands": {}}
    check(len(me.vertices) <= 32767, "LOD %d: %d points (limit 32767)" % (li, len(me.vertices)))
    no_bone = sum(1 for n in bones_per_v if n == 0)
    over4 = sum(1 for n in bones_per_v if n > 4)
    check(no_bone == 0, "LOD %d: every point in a bone (%d without)" % (li, no_bone))
    check(over4 == 0, "LOD %d: at most 4 bones a point (%d over)" % (li, over4))
    for t in set(tex):
        check(len(t) <= 31 and t.startswith("udgaragon\\"), "LOD %d: texture %s under udgaragon\\, %d characters" % (li, t, len(t)))
    for n in range(1, 8):
        name = "kj_glow%d" % n
        if name not in vg_of:
            check(False, "LOD %d: selection %s exists" % (li, name))
            continue
        vs = members[vg_of[name]]
        in_sel = [p.index for p in me.polygons if all(v in vs for v in p.vertices)]
        of_tex = [p.index for p in me.polygons if FIN_TEX.get(tex[p.index]) == n]
        wrong_tex = [f for f in in_sel if FIN_TEX.get(tex[f]) != n]
        lit = [f for f in in_sel if not (flags[f] & 0x1)]
        outside = [f for f in of_tex if f not in set(in_sel)]
        row["bands"][str(n)] = {"faces": len(in_sel), "texture_faces": len(of_tex), "outside": len(outside)}
        check(len(in_sel) > 0, "LOD %d: %s holds %d faces" % (li, name, len(in_sel)))
        check(not wrong_tex, "LOD %d: %s faces all on gar_fin%d (%d not)" % (li, name, n, len(wrong_tex)))
        check(not lit, "LOD %d: %s faces all no-light (%d lit)" % (li, name, len(lit)))
        # the LOD0 mip anchors: one triangle per texture inside the pelvis, in no glow selection
        check(len(outside) <= (1 if li == 0 else 0), "LOD %d: gar_fin%d faces outside %s: %d" % (li, n, name, len(outside)))
    lit_flagged = sum(1 for f, t in enumerate(tex) if t not in FIN_TEX and flags[f] & 0x1)
    check(lit_flagged == 0, "LOD %d: no body face flagged no-light (%d)" % (li, lit_flagged))
    report["lods"].append(row)

mem = [o for o in objs if "memory" in str(o.name).lower() or abs(float(o["cwr_lod_resolution"]) - 1e15) / 1e15 < 1e-3]
if mem:
    o = mem[0]
    vg = {g.name.lower(): g.index for g in o.vertex_groups}
    in_g = {}
    for v in o.data.vertices:
        for g in v.groups:
            in_g.setdefault(g.group, set()).add(v.index)
    missing, wrong_bone = [], []
    for name, bone in MEMORY.items():
        if name not in vg:
            missing.append(name)
            continue
        if bone and not (in_g.get(vg[name], set()) & in_g.get(vg.get(bone, -1), set())):
            wrong_bone.append("%s not in %s" % (name, bone))
    check(not missing, "Memory: contract points present (%d missing: %s)" % (len(missing), missing))
    check(not wrong_bone, "Memory: each point in its bone (%s)" % wrong_bone)
    report["memory_points"] = sorted(vg)
else:
    check(False, "Memory LOD read back")

# ---------------------------------------------------------------------------------------------------
# 2. the byte layout
# ---------------------------------------------------------------------------------------------------
_ver, lods, warns = mw.read_mlod(open(P3D, "rb").read())
vis = [l for l in lods if l.resolution < 1000.0]
for k, l in enumerate(vis):
    pf = l.point_flags or [0] * len(l.points)
    fin_pts, lit_pts = set(), set()
    for f in l.faces:
        pts = [c[0] for c in f.corners]
        (fin_pts if f.texture.lower() in FIN_TEX else lit_pts).update(pts)
    bad_fin = sum(1 for p in fin_pts if not (pf[p] & 0x10))
    bad_lit = sum(1 for p in lit_pts if pf[p] & 0x10)
    check(bad_fin == 0, "file LOD %d: every fin point POINT_NOLIGHT (%d not, of %d)" % (k, bad_fin, len(fin_pts)))
    check(bad_lit == 0 and not (fin_pts & lit_pts), "file LOD %d: no lit face on a no-light point (%d flagged, %d shared)"
          % (k, bad_lit, len(fin_pts & lit_pts)))
    runs = 1 + sum(1 for a, b in zip(l.faces, l.faces[1:]) if a.texture != b.texture)
    check(runs == len({f.texture for f in l.faces}), "file LOD %d: one run of faces per texture (%d runs, %d textures)"
          % (k, runs, len({f.texture for f in l.faces})))
def piece_volumes(l):
    """Signed volume in file order of every connected piece (features\\finals\\check_winding.py does the
    whole LOD; the right way out is NEGATIVE, as on the proxy and on Dedushka). Returns [(volume, faces, texture)]."""
    parent = list(range(len(l.points)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for f in l.faces:
        c = [x[0] for x in f.corners]
        for p in c[1:]:
            a, b = find(c[0]), find(p)
            if a != b:
                parent[b] = a
    acc = {}
    for f in l.faces:
        c = [l.points[x[0]] for x in f.corners]
        vol = 0.0
        for k in range(1, len(c) - 1):
            a, b, d = c[0], c[k], c[k + 1]
            vol += (a[0] * (b[1] * d[2] - b[2] * d[1]) - a[1] * (b[0] * d[2] - b[2] * d[0]) + a[2] * (b[0] * d[1] - b[1] * d[0])) / 6.0
        key = find(f.corners[0][0])
        row = acc.setdefault(key, [0.0, 0, f.texture.lower()])
        row[0] += vol
        row[1] += 1
    return list(acc.values())


for k, l in enumerate(vis):
    pv = [x for x in piece_volumes(l) if x[1] >= 4]     # the LOD0 mip anchors are single triangles
    total = sum(v for v, _n, _t in pv)
    flipped = [(round(v, 2), n, t) for v, n, t in pv if v > 1e-4]
    fins = [(v, n, t) for v, n, t in pv if t in FIN_TEX]
    fins_flipped = [x for x in fins if x[0] > 1e-4]
    check(total < 0, "file LOD %d winding: signed volume %+.1f m3 (negative = right way out)" % (k, total))
    check(not fins_flipped, "file LOD %d winding: fin slabs inside out: %d of %d" % (k, len(fins_flipped), len(fins)))
    report.setdefault("winding", []).append({"lod": k, "signed_volume_m3": round(total, 1), "pieces": len(pv),
                                             "pieces_positive": sorted(flipped, key=lambda x: -x[0])[:12]})
    print("[verify] file LOD %d: %d pieces, %d with positive volume (open or inside out) %s"
          % (k, len(pv), len(flipped), sorted(flipped, key=lambda x: -x[0])[:6]))
for l in lods:
    nm = mw.lod_name(l.resolution).lower()
    if nm.startswith("geometry") or nm.startswith("firegeometry"):
        pv = piece_volumes(l)
        bad = [round(v, 1) for v, n, _t in pv if v >= 0]
        check(not bad, "%s: %d boxes, all right way out (%d not: %s)" % (nm, len(pv), len(bad), bad[:5]))
check(len(vis[-1].faces) <= 512, "the last visual LOD (the shadow) has %d faces (limit 512)" % len(vis[-1].faces))
geo = [l for l in lods if mw.lod_name(l.resolution).lower().startswith("geometry")]
props = dict((k.lower(), v) for k, v in geo[0].properties) if geo else {}
check(props.get("autocenter") == "0", "Geometry: autocenter = %s" % props.get("autocenter"))
check(bool(geo) and geo[0].mass is not None, "Geometry: mass present")
report["file_lods"] = [mw.lod_name(l.resolution) for l in lods]
report["checks"] = RESULTS
failed = [r for r in RESULTS if not r["ok"]]
report["failed"] = len(failed)
print("[verify] %d checks, %d failed" % (len(RESULTS), len(failed)))
if OUT_JSON:
    with open(OUT_JSON, "w", encoding="utf-8") as fh:
        json.dump(report, fh, indent=1)
sys.exit(1 if failed else 0)
