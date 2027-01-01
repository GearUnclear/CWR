"""Dump per-texel surface data of chupacabra LOD0 for the procedural painter.

blender --background art/chupacabra.blend --python art/paint/bake_texel_data.py -- <out.npz>

For every texel of the 512x512 atlas covered by a face of the right half
(mirrored halves share islands) it stores the design-space position, the
smooth normal, the region id, the face id and a 0..1 "tip" value for the
spine, claw, tooth and bone fans (1 at the apex, 0 at the base). Rows are in
image order (row 0 = top of the PNG). A second pass extends each triangle a
few texels past its edges so painting continues into the padding with real
3D data rather than smeared colour.
"""
import sys, os, re
import bpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0]
S = 512
ob = bpy.data.objects["chupacabra_lod0"]
me = ob.data
regions = ob["region_names"].split(",")
reg = np.zeros(len(me.polygons), np.int32)
me.attributes["region"].data.foreach_get("value", reg)
co = np.array([v.co[:] for v in me.vertices], np.float64)
cn = me.corner_normals
uvd = me.uv_layers["UVMap"].data

# ---- tip value for fan-shaped parts: apex = vertex shared by most faces of the part
tip_v = np.zeros(len(me.vertices))
# rigid bone group per vertex -> per face (majority)
gnames = [g.name for g in ob.vertex_groups]
vgrp = np.array([max(v.groups, key=lambda g: g.weight).group if len(v.groups) else -1 for v in me.vertices])
fgrp = np.array([np.bincount(vgrp[list(p.vertices)] + 1).argmax() - 1 for p in me.polygons])
# island per face: smallest rectangle of uv-islands.txt holding the face's UV centroid
isl_names, isl_rects = [], []
for line in open(os.path.join(os.path.dirname(bpy.data.filepath), "uv-islands.txt"), encoding="utf-8"):
    if line.startswith("#") or not line.strip():
        continue
    nm = line.split()[0]
    vals = [int(x) for x in re.findall(r"=\s*(\d+)", line)]
    isl_names.append(nm); isl_rects.append(vals)
isl_rects = np.array(isl_rects)
fisl = np.full(len(me.polygons), -1)
for p in me.polygons:
    u = np.mean([uvd[l].uv[0] for l in p.loop_indices]) * S
    v = (1 - np.mean([uvd[l].uv[1] for l in p.loop_indices])) * S
    x, y, w, h = isl_rects.T
    inr = (u >= x - 1) & (u <= x + w + 1) & (v >= y - 1) & (v <= y + h + 1)
    if inr.any():
        cand = np.where(inr)[0]
        fisl[p.index] = cand[np.argmin((w * h)[cand])]
fan_regs = {regions.index(r) for r in ("spine", "claw", "tooth", "bone")}
faces_by_reg = {}
for p in me.polygons:
    if reg[p.index] in fan_regs:
        faces_by_reg.setdefault(reg[p.index], []).append(p.index)
for r, flist in faces_by_reg.items():
    # union-find components over shared vertices
    parent = {f: f for f in flist}
    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]; a = parent[a]
        return a
    by_v = {}
    for f in flist:
        for v in me.polygons[f].vertices:
            by_v.setdefault(v, []).append(f)
    for v, fs in by_v.items():
        for f in fs[1:]:
            parent[find(f)] = find(fs[0])
    comps = {}
    for f in flist:
        comps.setdefault(find(f), []).append(f)
    for comp in comps.values():
        cnt = {}
        for f in comp:
            for v in me.polygons[f].vertices:
                cnt[v] = cnt.get(v, 0) + 1
        verts = list(cnt)
        apex = max(verts, key=lambda v: (cnt[v], co[v][2] * 0))
        d = np.linalg.norm(co[verts] - co[apex], axis=1)
        dm = d.max() if d.max() > 0 else 1
        for v, dd in zip(verts, d):
            tip_v[v] = max(tip_v[v], 1 - dd / dm)

pos = np.zeros((S, S, 3), np.float32)
nrm = np.zeros((S, S, 3), np.float32)
rid = np.full((S, S), -1, np.int16)
fid = np.full((S, S), -1, np.int32)
tip = np.zeros((S, S), np.float32)
inside_mask = np.zeros((S, S), bool)
best = np.full((S, S), -1e9, np.float32)  # how far inside (min barycentric), for the bleed pass


def raster(eps_px, only_empty):
    for p in me.polygons:
        vs = list(p.vertices)
        cen = co[vs].mean(0)
        if cen[0] < -1e-4:
            continue  # left half: same texels as the right half
        li = list(p.loop_indices)
        uv = np.array([uvd[l].uv[:] for l in li])
        nn = np.array([cn[l].vector[:] for l in li])
        for k in range(1, len(vs) - 1):
            idx = [0, k, k + 1]
            P = uv[idx] * S
            P[:, 1] = S - P[:, 1]  # image rows from top
            xmin = max(int(np.floor(P[:, 0].min() - eps_px)) - 1, 0)
            xmax = min(int(np.ceil(P[:, 0].max() + eps_px)) + 1, S - 1)
            ymin = max(int(np.floor(P[:, 1].min() - eps_px)) - 1, 0)
            ymax = min(int(np.ceil(P[:, 1].max() + eps_px)) + 1, S - 1)
            if xmax < xmin or ymax < ymin:
                continue
            xs, ys = np.meshgrid(np.arange(xmin, xmax + 1) + 0.5, np.arange(ymin, ymax + 1) + 0.5)
            (x0, y0), (x1, y1), (x2, y2) = P
            den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            if abs(den) < 1e-9:
                continue
            a = ((y1 - y2) * (xs - x2) + (x2 - x1) * (ys - y2)) / den
            b = ((y2 - y0) * (xs - x2) + (x0 - x2) * (ys - y2)) / den
            c = 1 - a - b
            # signed distance in pixels to the triangle (approx): min barycentric * altitude
            alt = np.array([abs(den) / np.hypot(*(P[(i + 1) % 3] - P[(i + 2) % 3])) for i in range(3)])
            m = np.minimum(np.minimum(a * alt[0], b * alt[1]), c * alt[2])
            ok = m >= -eps_px
            sub_best = best[ymin:ymax + 1, xmin:xmax + 1]
            take = ok & (m > sub_best)
            if only_empty:
                take &= ~inside_mask[ymin:ymax + 1, xmin:xmax + 1]
            if not take.any():
                continue
            vi = [vs[i] for i in idx]
            W = np.stack([a, b, c], -1)
            pp = W @ co[vi]
            nv = W @ nn[idx]
            tt = W @ tip_v[vi]
            sl = (slice(ymin, ymax + 1), slice(xmin, xmax + 1))
            pos[sl][take] = pp[take]
            nrm[sl][take] = nv[take]
            tip[sl][take] = tt[take]
            rid[sl][take] = reg[p.index]
            fid[sl][take] = p.index
            sub_best[take] = m[take]


raster(0.0, False)
inside_mask[:] = best >= 0
raster(4.0, True)  # extend 4 px past edges into the padding
nrm /= np.maximum(np.linalg.norm(nrm, axis=-1, keepdims=True), 1e-6)
covered = rid >= 0
grp = np.where(fid >= 0, fgrp[np.maximum(fid, 0)], -1)
isl = np.where(fid >= 0, fisl[np.maximum(fid, 0)], -1)
np.savez_compressed(OUT, grp=grp, groups=np.array(gnames), isl=isl, islands=np.array(isl_names), pos=pos, nrm=nrm, rid=rid, fid=fid, tip=tip, inside=inside_mask,
                    covered=covered, regions=np.array(regions))
print("[bake] inside", int(inside_mask.sum()), "covered", int(covered.sum()), "->", OUT, flush=True)
