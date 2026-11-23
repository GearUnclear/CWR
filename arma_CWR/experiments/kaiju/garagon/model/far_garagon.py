"""Garagon's far LODs (called by finish_garagon.py, Blender 4.3).

The shared far_lod.py (Dedushka's) is used as it is, untouched, for the body: it is run on a copy of
LOD0 WITHOUT the fins and with no glow slot, so each far LOD is one rebuilt skin per body group with
its own small hide sheet. Its names are then made Garagon's: the sheet "dg_f<n>h" (prefix uddedushka)
becomes udgaragon\\gar_f<n>h.paa and its PNG is renamed; its unused glow material is dropped.

The fins are NOT remeshed into the skin: the seven glow bands must stay their own draw sections and
named selections in every visual LOD. Each fin slab of LOD0 is copied with its LOD0 UVs, its gar_fin<n>
material and its bone, reduced on its own (a collapse to a share of its triangles, never under
FAR_FIN_MIN_TRIS), and joined to the far skin. No band can be dropped: every slab is kept.
"""
import os

import bmesh
import bpy
import numpy as np


def _faces_where(obj, keep):
    """Delete every face of obj whose material index is not in `keep`, and the loose vertices."""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bm.faces.ensure_lookup_table()
    drop = [f for f in bm.faces if f.material_index not in keep]
    if drop:
        bmesh.ops.delete(bm, geom=drop, context="FACES")
    loose = [v for v in bm.verts if not v.link_faces]
    if loose:
        bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()


def _copy(obj, name, collection=None):
    ob = obj.copy()
    ob.data = obj.data.copy()
    ob.name = name
    ob.modifiers.clear()
    (collection or bpy.context.scene.collection).objects.link(ob)
    return ob


def _pieces(mesh):
    """Connected pieces of a mesh, as lists of face indices."""
    parent = list(range(len(mesh.vertices)))

    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a
    for p in mesh.polygons:
        vs = list(p.vertices)
        for v in vs[1:]:
            a, b = find(vs[0]), find(v)
            if a != b:
                parent[b] = a
    out = {}
    for p in mesh.polygons:
        out.setdefault(find(p.vertices[0]), []).append(p.index)
    return list(out.values())


def _tris(mesh):
    return sum(len(p.vertices) - 2 for p in mesh.polygons)


def _decimated(ob, ratio):
    """ob's mesh reduced by a collapse to `ratio` of its triangles (vertex groups and UVs kept)."""
    mod = ob.modifiers.new("less", "DECIMATE")
    mod.decimate_type = "COLLAPSE"
    mod.ratio = max(0.0, min(1.0, ratio))
    mod.use_collapse_triangulate = True
    bpy.context.view_layer.update()
    deps = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(deps), preserve_all_data_layers=True, depsgraph=deps)
    ob.modifiers.clear()
    return me


def fins_for(lod0, fin_slots, ratio, min_tris, name, collection, say):
    """A copy of LOD0's fins, each slab reduced on its own. Returns (object, per band slab and triangle counts)."""
    src = _copy(lod0, name + "_src", collection)
    _faces_where(src, fin_slots)
    for vg in [vg for vg in src.vertex_groups if vg.name.startswith("kj_glow")]:
        src.vertex_groups.remove(vg)
    parts = []
    for k, faces in enumerate(_pieces(src.data)):
        ob = _copy(src, "%s_slab%02d" % (name, k), collection)
        slots = {src.data.polygons[f].material_index for f in faces}
        keep_faces = set(faces)
        bm = bmesh.new()
        bm.from_mesh(ob.data)
        bm.faces.ensure_lookup_table()
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in keep_faces], context="FACES")
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
        bm.to_mesh(ob.data)
        bm.free()
        n0 = _tris(ob.data)
        target = max(min_tris, int(round(ratio * n0)))
        got = None
        r = target / max(1, n0)
        for _try in range(4):
            if r >= 1.0:
                break
            me = _decimated(ob, r)
            if _tris(me) >= min_tris and len(me.polygons) > 0:
                got = me
                break
            bpy.data.meshes.remove(me)
            r = min(1.0, 2.0 * r)
        if got is not None:
            old = ob.data
            ob.data = got
            bpy.data.meshes.remove(old)
        parts.append((ob, slots))
    src_me = src.data
    bpy.data.objects.remove(src)
    bpy.data.meshes.remove(src_me)
    # join the slabs into one object
    first = parts[0][0]
    if len(parts) > 1:
        with bpy.context.temp_override(active_object=first, object=first, selected_objects=[p[0] for p in parts],
                                       selected_editable_objects=[p[0] for p in parts]):
            bpy.ops.object.join()
    report = {}
    for p in first.data.polygons:
        mat = first.material_slots[p.material_index].material
        band = int(mat.get("ud_band", 0))
        row = report.setdefault(band, {"triangles": 0})
        row["triangles"] += len(p.vertices) - 2
    for faces in _pieces(first.data):
        band = int(first.material_slots[first.data.polygons[faces[0]].material_index].material.get("ud_band", 0))
        report[band]["slabs"] = report[band].get("slabs", 0) + 1
    return first, report


def _split_arms(obj, groups):
    """Cut each arm off the body copy along the faces where its group takes over (round 3b).

    Garagon's skin is one piece, so far_lod would put it all in the trunk group and remesh it as one
    skin: at the far voxel sizes the forearm and the thigh, which rest close, melt into one surface and
    tear into a strand when the arm lifts. Cut loose, each arm is its own piece and far_lod rebuilds it
    as its own skin (arm_l / arm_r), with bones from the arm's own LOD0 faces only.
    Returns the number of faces per arm group."""
    arm_groups = {g: set(bones) for g, bones in groups if g.startswith("arm_")}
    names = [vg.name.lower() for vg in obj.vertex_groups]
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    dl = bm.verts.layers.deform.verify()
    bm.faces.ensure_lookup_table()
    face_group = {}
    for f in bm.faces:
        score = {}
        total = 0.0
        for v in f.verts:
            for gi, w in v[dl].items():
                total += w
                nm = names[gi]
                for g, bones in arm_groups.items():
                    if nm in bones:
                        score[g] = score.get(g, 0.0) + w
        best = max(score.items(), key=lambda kv: kv[1]) if score else (None, 0.0)
        face_group[f.index] = best[0] if best[1] > 0.5 * total else None
    cut = [e for e in bm.edges if len(e.link_faces) == 2
           and face_group[e.link_faces[0].index] != face_group[e.link_faces[1].index]]
    if cut:
        bmesh.ops.split_edges(bm, edges=cut)
    counts = {}
    for g in face_group.values():
        if g:
            counts[g] = counts.get(g, 0) + 1
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    return counts, len(cut)


def build(lod0, skin_cls, fin_slots, root, height, out_dir, texdir, manifest, cfg, fin_ratios, fin_min_tris, lod_collection,
          addon, say, warn, shadow_max):
    import far_lod  # the shared module, unchanged
    scratch = bpy.data.collections.new("far_scratch")
    bpy.context.scene.collection.children.link(scratch)
    # ---- the body: far_lod on a fin-less copy -----------------------------------------------------------
    body = _copy(lod0, "garagon_lod0_nofins", scratch)
    _faces_where(body, {k for k in range(len(body.material_slots)) if k not in fin_slots})
    arms, n_cut = _split_arms(body, far_lod.GROUPS)
    say("far LODs: arms cut off the body copy (%s faces, %d edges split) so each is its own skin" % (arms, n_cut))
    skin = skin_cls(body)

    def quiet(msg):
        if "has no furnace face" in msg:
            return
        warn(msg)
    objs, info, far_manifest = far_lod.build(
        lod0=body, skin=skin, glow_slots=set(), root=root, height=height, tag="g", out_dir=out_dir, texdir=texdir,
        manifest=manifest, cfg=cfg, lod_collection=lod_collection, say=say, warn=quiet, furnace=None,
        glow_grow=(0, 0, 0), glow_gain=1.0, drop_bones=(), glow_votes=2)
    out_manifest = []
    for li, (ob, row) in enumerate(zip(objs, info), start=1):
        ob.name = "garagon_lod%d" % li
        me = ob.data
        hide = me.materials[0]
        old_stem = "dg_f%dh" % li
        stem = "gar_f%dh" % li
        hide.name = stem
        hide["p3d_texture"] = "%s\\%s.paa" % (addon, stem)
        hide["ud_stem"] = stem
        while len(me.materials) > 1:
            me.materials.pop(index=len(me.materials) - 1)
        old_png = os.path.join(out_dir, old_stem + ".png")
        new_png = os.path.join(out_dir, stem + ".png")
        if os.path.isfile(new_png):
            os.remove(new_png)
        os.replace(old_png, new_png)
        for m in far_manifest:
            if m.get("far_lod") == li and not m.get("fullbright"):
                out_manifest.append({"png": new_png, "paa": stem + ".paa", "material": stem, "size": m["size"], "far_lod": li,
                                     "fullbright": False})
        # ---- the fins, kept ------------------------------------------------------------------------------
        fins, frow = fins_for(lod0, fin_slots, fin_ratios[li - 1], fin_min_tris, "garagon_lod%d_fins" % li,
                              ob.users_collection[0], say)
        uv_f = fins.data.uv_layers.active
        if uv_f is not None:
            uv_f.name = me.uv_layers.active.name
        with bpy.context.temp_override(active_object=ob, object=ob, selected_objects=[ob, fins], selected_editable_objects=[ob, fins]):
            bpy.ops.object.join()
        while len(me.uv_layers) > 1:
            me.uv_layers.remove(me.uv_layers[-1])
        # the join brought every LOD0 slot along: keep only the materials a face uses
        idx = np.zeros(len(me.polygons), dtype=np.int32)
        me.polygons.foreach_get("material_index", idx)
        used = sorted(set(int(k) for k in idx))
        mats = [me.materials[k] for k in used]
        remap = np.zeros(max(used) + 1, dtype=np.int32)
        for new, old in enumerate(used):
            remap[old] = new
        me.materials.clear()
        for m in mats:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", remap[idx])
        me.update()
        bands_here = sorted(b for b in frow if b > 0)
        row["fins"] = {str(b): frow[b] for b in sorted(frow)}
        row["body_triangles"] = row.pop("triangles")
        row["triangles"] = _tris(me)
        row["vertices_before_split"] = len(me.vertices)
        row.pop("furnace_faces", None)
        row["sheets"].pop("glow", None)
        missing = [n for n in range(1, 8) if n not in bands_here]
        if missing:
            warn("far LOD %d: fin bands %s have no faces" % (li, missing))
        say("far LOD %d: body %d + fins %d triangles; fin slabs per band %s"
            % (li, row["body_triangles"], row["triangles"] - row["body_triangles"],
               {b: frow[b].get("slabs", 0) for b in bands_here}))
        if li == len(objs) and len(me.polygons) > shadow_max:
            warn("far LOD %d (the shadow LOD) has %d faces, over %d: it casts no shadow" % (li, len(me.polygons), shadow_max))
    # scratch body copy out
    for o in list(scratch.objects):
        me_ = o.data
        bpy.data.objects.remove(o)
        if me_.users == 0:
            bpy.data.meshes.remove(me_)
    bpy.data.collections.remove(scratch)
    return objs, info, out_manifest
