"""Garagon's UV layout and painted sheets (Blender 4.3, called by build_garagon.py).

Sheets (materials): gar_legs, gar_torso, gar_armshead (4096 at texscale 1) for the hide, and
gar_fin1 .. gar_fin7 for the seven fin bands (each band its own sheet, so its own draw section).

Layout: faces are grouped by sheet and by texel density class (TEXTURE-BUDGET.md: 192 feet, 128 shins,
96 thighs, forearms, hands and face, 64 the rest), each group unwrapped on its own (so a density step
falls on a joint), scaled to its density, then each sheet packed with gutters.

Paint: Cycles bakes each texel's position, normal, part code and ambient occlusion; numpy then paints
every texel from those (pebbled rock hide, sandy granular belly and throat, red mouth, pale bone and
stone, pale crystalline fins, eyes). Everything from noise and geometry; nothing loaded from outside.
"""
import math
import os

import bmesh
import bpy
import numpy as np

import garagon_design as D
import garagon_field as G
import gsdf

LEGS = ("lstehno", "pstehno", "lholen", "pholen", "lchodidlo", "pchodidlo", "lprsty", "pprsty")
ARMS = ("lbiceps", "pbiceps", "lloket", "ploket", "lruka", "pruka", "lrameno", "prameno")
HEAD = ("hlava", "ded_jaw")
DENSITY = {"lchodidlo": 170, "pchodidlo": 170, "lprsty": 170, "pprsty": 170, "lholen": 140, "pholen": 140,
           "lstehno": 100, "pstehno": 100, "lloket": 96, "ploket": 96, "lruka": 96, "pruka": 96, "hlava": 96, "ded_jaw": 96}
BODY_SHEETS = {"gar_legl": 4096, "gar_legr": 4096, "gar_torso": 4096, "gar_arms": 4096, "gar_head": 4096}
FIN_PX = 1024            # at texscale 1; bands over FIN_BIG_M2 get twice that
FIN_BIG_M2 = 200.0
NOISE = gsdf.Noise(seed=23)


def srgb(c):
    return np.array(c, dtype=np.float32)


# ---------------------------------------------------------------------------------------------------
# layout
# ---------------------------------------------------------------------------------------------------
def face_bones(obj):
    me = obj.data
    names = {vg.index: vg.name for vg in obj.vertex_groups}
    vb = []
    for v in me.vertices:
        best, bw = "bricho", -1.0
        for g in v.groups:
            nm = names[g.group]
            if nm.startswith("kj_glow"):
                continue
            if g.weight > bw:
                best, bw = nm, g.weight
        vb.append(best)
    out = []
    for p in me.polygons:
        cnt = {}
        for vi in p.vertices:
            cnt[vb[vi]] = cnt.get(vb[vi], 0) + 1
        out.append(max(cnt.items(), key=lambda kv: kv[1])[0])
    return out


def assign_sheets(obj, log):
    me = obj.data
    kind = np.zeros(len(me.polygons), dtype=np.int64)
    band = np.zeros(len(me.polygons), dtype=np.int64)
    me.attributes["ud_kind"].data.foreach_get("value", kind)
    me.attributes["ud_band"].data.foreach_get("value", band)
    fb = face_bones(obj)
    sheet, dens = [], []
    for k in range(len(me.polygons)):
        b = fb[k]
        if kind[k] == 2:
            sheet.append("gar_fin%d" % band[k])
            dens.append(64)
            continue
        if b in LEGS:
            sheet.append("gar_legl" if b.startswith("l") else "gar_legr")
        elif b in ARMS:
            sheet.append("gar_arms")
        elif b in HEAD or kind[k] == 3:
            sheet.append("gar_head")
        else:
            sheet.append("gar_torso")
        d = DENSITY.get(b, 64)
        if kind[k] == 1 and b in ("hlava", "ded_jaw"):
            d = 96
        dens.append(d)
    return sheet, np.array(dens), kind, band


def poly_areas(me):
    a = np.zeros(len(me.polygons))
    me.polygons.foreach_get("area", a)
    return a


def uv_areas(me, uv):
    out = np.zeros(len(me.polygons))
    data = np.zeros(len(me.loops) * 2)
    uv.data.foreach_get("uv", data)
    data = data.reshape(-1, 2)
    for p in me.polygons:
        idx = list(p.loop_indices)
        q = data[idx]
        s = 0.0
        for k in range(1, len(q) - 1):
            a, b = q[k] - q[0], q[k + 1] - q[0]
            s += 0.5 * abs(a[0] * b[1] - a[1] * b[0])
        out[p.index] = s
    return out, data


def layout(obj, sheet, dens, log, texscale):
    me = obj.data
    if not me.uv_layers:
        me.uv_layers.new(name="UVMap")
    uv = me.uv_layers.active
    bpy.context.view_layer.objects.active = obj
    for o in bpy.context.view_layer.objects:
        o.select_set(o is obj)
    bpy.context.scene.tool_settings.use_uv_select_sync = True
    area3d = poly_areas(me)
    groups = {}
    for k, (s, d) in enumerate(zip(sheet, dens)):
        groups.setdefault((s, int(d)), []).append(k)
    # 1. unwrap each group, then scale it to its density
    for (s, d), faces in sorted(groups.items()):
        fs = set(faces)
        bpy.ops.object.mode_set(mode="EDIT")
        bm = bmesh.from_edit_mesh(me)
        bm.faces.ensure_lookup_table()
        for f in bm.faces:
            f.select = f.index in fs
        bmesh.update_edit_mesh(me)
        bpy.ops.uv.smart_project(angle_limit=math.radians(62.0), island_margin=0.004, area_weight=0.0,
                                 correct_aspect=True, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        uv = me.uv_layers.active
        ua, data = uv_areas(me, uv)
        idx = np.array(faces)
        ratio = math.sqrt(ua[idx].sum() / max(area3d[idx].sum(), 1e-9))       # uv units per metre now
        f = (d / 1000.0) / max(ratio, 1e-12)
        loops = np.concatenate([np.arange(me.polygons[i].loop_start, me.polygons[i].loop_start + me.polygons[i].loop_total) for i in faces])
        data[loops] *= f
        uv.data.foreach_set("uv", data.ravel())
    # 2. pack each sheet
    sizes = {}
    for s in sorted(set(sheet)):
        faces = [k for k, x in enumerate(sheet) if x == s]
        fs = set(faces)
        bpy.ops.object.mode_set(mode="EDIT")
        bm = bmesh.from_edit_mesh(me)
        for f in bm.faces:
            f.select = f.index in fs
        bmesh.update_edit_mesh(me)
        if s.startswith("gar_fin"):
            px = FIN_PX * (2 if area3d[faces].sum() > FIN_BIG_M2 else 1)
        else:
            px = BODY_SHEETS[s]
        px = max(128, int(px * texscale))
        margin = 24.0 / px if px >= 2048 else 12.0 / px
        bpy.ops.uv.pack_islands(udim_source="CLOSEST_UDIM", rotate=True, scale=True, margin_method="FRACTION",
                                margin=margin, shape_method="CONCAVE")
        bpy.ops.object.mode_set(mode="OBJECT")
        sizes[s] = px
    # 3. report densities
    uv = me.uv_layers.active
    ua, _ = uv_areas(me, uv)
    report = {}
    for (s, d), faces in sorted(groups.items()):
        idx = np.array(faces)
        got = math.sqrt(ua[idx].sum() / max(area3d[idx].sum(), 1e-9)) * sizes[s]
        report["%s/%d" % (s, d)] = (round(float(area3d[idx].sum()), 1), round(got / max(texscale, 1e-9), 1))
    for k, v in sorted(report.items()):
        log("layout %-22s area %7.1f m2, texels per metre at texscale 1: %6.1f" % (k, v[0], v[1]))
    return sizes, report


# ---------------------------------------------------------------------------------------------------
# bakes
# ---------------------------------------------------------------------------------------------------
def make_material(name, img_path=None, band=0):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    if band:
        mat["ud_band"] = band
    return mat


def bake_pass(obj, mats, sizes, what, log, scale=1.0, samples=1):
    """Bake one pass into a fresh image per sheet; returns {sheet: float array (h, w, 4)}."""
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = samples
    sc.render.bake.margin = 16
    sc.render.bake.margin_type = "EXTEND"
    imgs = {}
    for s, mat in mats.items():
        px = max(64, int(sizes[s] * scale))
        img = bpy.data.images.new("bake_%s_%s" % (what, s), px, px, alpha=True, float_buffer=True)
        img.colorspace_settings.name = "Non-Color"
        img.generated_color = (0.0, 0.0, 0.0, 0.0)
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = img
        nt.nodes.active = tex
        if what in ("pos", "nrm", "code"):
            em = nt.nodes.new("ShaderNodeEmission")
            nt.links.new(em.outputs[0], out.inputs[0])
            if what in ("pos", "nrm"):
                # remapped into 0..1 so nothing is clamped: position (p + 25) / 50, normal n / 2 + 1/2
                geo = nt.nodes.new("ShaderNodeNewGeometry")
                vm = nt.nodes.new("ShaderNodeVectorMath")
                vm.operation = "MULTIPLY_ADD"
                if what == "pos":
                    vm.inputs[1].default_value = (0.02, 0.02, 0.02)
                    vm.inputs[2].default_value = (0.5, 0.5, 0.5)
                    nt.links.new(geo.outputs["Position"], vm.inputs[0])
                else:
                    vm.inputs[1].default_value = (0.5, 0.5, 0.5)
                    vm.inputs[2].default_value = (0.5, 0.5, 0.5)
                    nt.links.new(geo.outputs["Normal"], vm.inputs[0])
                nt.links.new(vm.outputs[0], em.inputs[0])
            else:
                at = nt.nodes.new("ShaderNodeAttribute")
                at.attribute_name = "ud_code"
                nt.links.new(at.outputs["Color"], em.inputs[0])
        else:
            bs = nt.nodes.new("ShaderNodeBsdfDiffuse")
            nt.links.new(bs.outputs[0], out.inputs[0])
        imgs[s] = img
    bpy.context.view_layer.objects.active = obj
    for o in bpy.context.view_layer.objects:
        o.select_set(o is obj)
    if what == "ao":
        sc.world = sc.world or bpy.data.worlds.new("w")
        sc.world.light_settings.distance = 5.0
        bpy.ops.object.bake(type="AO", margin=16, use_clear=False)
    else:
        bpy.ops.object.bake(type="EMIT", margin=16, use_clear=False)
    out = {}
    for s, img in imgs.items():
        w, h = img.size
        buf = np.empty(w * h * 4, dtype=np.float32)
        img.pixels.foreach_get(buf)
        out[s] = buf.reshape(h, w, 4)
        bpy.data.images.remove(img)
    log("baked %s for %d sheets" % (what, len(out)))
    return out


# ---------------------------------------------------------------------------------------------------
# paint recipes (sRGB values written straight to the sheet)
# ---------------------------------------------------------------------------------------------------
# round 5 (owner change): back to the sheet's dark grey-purple with brown dirt, near round 3's grey (round 4's
# charcoal-brown read red-brown under the clip's low warm dusk sun). Blue a touch over red so the warm sun
# lands it on grey-purple; the brown is dirt in the crevices and low on the legs, not on the pebble tops.
# v5 (2026-11-26 23:00, main session via the lead: v4/v4b read saturated indigo/violet by day, no dirt):
# a near-neutral warm grey with a slight purple cast and big earthy dirt patches; by day first, dusk dark.
# v4b: green lowered (purple = low green, not more blue), so the clip's light, which cuts blue a little more
# than green, still leaves blue over green at dusk (v4 read dark red-brown there: 46 33 32).
# v4 (2026-11-26 21:30, the lead after the v3 clip: v3 read light pink-brown mauve at 18:27 with the rim
# light): hue halfway between v2 and v3, about 15 percent darker, darker dirt; dark grey-mauve at dusk.
# v3 (2026-11-26 19:15, main session via the lead: v2 read navy by day): a neutral, warm-leaning grey-purple
# (R a touch over B, G lowest) and patchy brown dirt that shows by day; dusk goes a little warmer again.
# v2 (after photo run 6: at 18:27 v1 still read red-brown, the light there is about R 0.86 G 0.70 B 0.64 of
# the texture against R 0.88 G 0.93 B 1.07 by day): bluer again and less dirt, a cool slate by day.
HIDE_DARK = srgb((0.085, 0.078, 0.094))
HIDE_MID = srgb((0.225, 0.210, 0.243))
HIDE_HI = srgb((0.38, 0.365, 0.40))
HIDE_BROWN = srgb((0.34, 0.25, 0.16))
HIDE_SPECK = srgb((0.40, 0.35, 0.30))
CREVICE = srgb((0.040, 0.036, 0.040))
SAND = srgb((0.63, 0.555, 0.45))     # round 5 v2: a touch cooler (it read orange at 18:27)
SAND_HI = srgb((0.82, 0.71, 0.55))
SAND_DARK = srgb((0.38, 0.29, 0.20))
MOUTH = srgb((0.58, 0.22, 0.22))
MOUTH_DARK = srgb((0.24, 0.07, 0.08))
IVORY = srgb((0.88, 0.82, 0.68))
IVORY_BASE = srgb((0.55, 0.45, 0.33))
STONE = srgb((0.75, 0.71, 0.65))     # round 5: greyer stone (round 4 0.80 0.72 0.61; it read orange at dusk)
STONE_DARK = srgb((0.40, 0.34, 0.27))
EYE_WHITE = srgb((0.78, 0.74, 0.64))
LID = srgb((0.16, 0.145, 0.16))
PUPIL = srgb((0.06, 0.05, 0.04))
IRIS = srgb((0.42, 0.30, 0.14))
EARTH = srgb((0.30, 0.25, 0.20))


def mix(a, b, t):
    t = np.asarray(t, dtype=np.float32)[..., None]
    return a * (1.0 - t) + b * t


def paint_hide(P, N, ao):
    n = len(P)
    # pebble size wanders between about 0.35 and 0.7 m
    warp = P + 0.6 * np.stack([NOISE.value(P / 2.0 + 1.0), NOISE.value(P / 2.0 + 7.0), NOISE.value(P / 2.0 + 13.0)], axis=1)
    f1, f2, cid, dl = gsdf.cellular(warp, 0.5, seed=3, with_delta=True)
    edge = f2 - f1
    crev = 1.0 - gsdf.smoothstep(0.0, 0.07, edge)
    dome = 1.0 - np.clip(f1 / 0.75, 0.0, 1.0) ** 2
    # each pebble a dome lit from above, like a suit under studio lamps: its normal leans away from
    # the pebble centre, and the light comes from high in front
    bump = N + 1.6 * dl / 0.5 * (1.0 - 0.6 * crev)[:, None]
    bump /= np.maximum(np.linalg.norm(bump, axis=1), 1e-6)[:, None]
    light = np.array([0.25, -0.45, 0.86])
    light /= np.linalg.norm(light)
    lit = np.clip(bump @ light, 0.0, 1.0)
    flat = np.clip(N @ light, 0.0, 1.0)
    relief = np.clip(0.86 + 0.9 * (lit - flat), 0.4, 1.4)
    g1, g2, gid = gsdf.cellular(P, 1.7, seed=8)
    big_crev = 1.0 - gsdf.smoothstep(0.0, 0.07, g2 - g1)
    grain = NOISE.value(P / 0.11)
    blotch = NOISE.fbm(P, 3.0, octaves=3)
    v = 0.25 + 0.38 * cid + 0.22 * dome + 0.12 * (gid - 0.5) + 0.08 * grain
    col = mix(HIDE_DARK, HIDE_MID, np.clip(v * 1.5, 0, 1))
    col = mix(col, HIDE_HI, np.clip((dome - 0.55) * 1.6 * (0.6 + 0.4 * cid), 0, 1) * 0.55)
    brown = gsdf.smoothstep(0.1, 0.5, NOISE.value(P / 0.55 + 3.0) + 0.4 * blotch)
    # round 5: brown dirt settles between the pebbles and in patches, more low on the body
    # v3: patchy, so it shows by day as brown dirt rather than an overall tint (and heavier low on the legs)
    dirt_low = 0.4 + 0.6 * (1.0 - gsdf.smoothstep(3.0, 15.0, P[:, 2]))
    # v5: bigger, more contrasty earth patches that read by day (the sheet's brown dirt)
    patch = gsdf.smoothstep(0.38, 0.7, NOISE.value(P / 2.4 + 9.0) + 0.3 * blotch)
    col = mix(col, HIDE_BROWN, np.clip(brown * 0.25 + patch * 0.75, 0.0, 0.85) * (0.5 + 0.5 * (1.0 - dome)) * dirt_low)
    # a little grit on the pebble tops (fewer and paler than round 4's rust flecks)
    s1, s2, sid = gsdf.cellular(P, 0.16, seed=29)
    speck = gsdf.smoothstep(0.66, 0.92, sid) * (1.0 - gsdf.smoothstep(0.05, 0.11, s1))
    col = mix(col, HIDE_SPECK, speck * (0.12 + 0.2 * dome))
    col = col * relief[:, None]
    col = mix(col, mix(CREVICE[None, :].repeat(n, 0), HIDE_BROWN * 0.5, np.clip(0.35 + 0.5 * brown, 0, 1)), np.maximum(crev * 0.6, big_crev * 0.4))
    # earth on the feet
    low = 1.0 - gsdf.smoothstep(0.5, 3.5, P[:, 2])
    col = mix(col, EARTH, low * 0.35 * (0.5 + 0.5 * gsdf.smoothstep(-0.2, 0.4, NOISE.value(P / 0.8))))
    return col


def paint_belly(P, N, ao):
    f1, f2, cid = gsdf.cellular(P, 0.30, seed=5)
    edge = f2 - f1
    crev = 1.0 - gsdf.smoothstep(0.0, 0.14, edge)
    dome = 1.0 - np.clip(f1 / 0.75, 0.0, 1.0) ** 2
    spacing, _ = D.BELLY_GROOVE
    zz = P[:, 2] + 0.35 * G.NOISE.value(P / 2.5 + 5.0)
    groove = gsdf.smoothstep(0.8, 1.0, np.cos(2.0 * np.pi * zz / spacing))
    grain = NOISE.value(P / 0.09)
    v = 0.35 + 0.35 * cid + 0.25 * dome + 0.1 * grain
    col = mix(SAND_DARK, SAND, np.clip(v * 1.25, 0, 1))
    col = mix(col, SAND_HI, np.clip(dome - 0.6, 0, 1) * 0.8)
    col = mix(col, SAND_DARK * 0.7, np.maximum(crev * 0.6, groove * 0.25))
    return col


def paint_bone(P, N, ao, sub):
    # round 4: bone, not crackle glaze. Ivory (tusks, claws, teeth): fine lengthwise grain, a few pits,
    # browner and darker toward the root (low AO there). Stone-bone (brows, cheek spikes, horn): broad
    # facet tones, sandy speckle, no crack lines.
    grain = NOISE.value(P / np.array([0.5, 0.5, 0.08]))
    fine = NOISE.value(P / 0.04)
    f1, f2, cid = gsdf.cellular(P, 0.55, seed=11)
    p1, p2, pid = gsdf.cellular(P, 0.09, seed=13)
    pits = gsdf.smoothstep(0.75, 0.95, pid) * (1.0 - gsdf.smoothstep(0.02, 0.05, p1))
    ivory = (sub == 1)
    base = np.where(ivory[:, None], IVORY, STONE)
    col = base * (0.88 + 0.08 * grain[:, None] + 0.04 * fine[:, None] + np.where(ivory, 0.03, 0.12)[:, None] * (cid[:, None] - 0.5))
    root = 1.0 - gsdf.smoothstep(0.3, 0.75, ao)
    col = mix(col, IVORY_BASE, root * 0.55)
    col = mix(col, STONE_DARK, pits * np.where(ivory, 0.25, 0.4))
    return col


def paint_fin(P, N, ao):
    # round 4: pale quarry stone, no crack network (round 3's read as crackle glaze). Broad tone
    # patches, faint bedding strata, granular speckle, a few pits; the facet shading itself comes from the
    # faceted geometry. The stone browns toward the hide it grows from (low AO there).
    f1, f2, cid = gsdf.cellular(P, 1.4, seed=17)
    strata = NOISE.value(P / np.array([2.5, 2.5, 0.35]) + 2.0)
    g1, g2, gid = gsdf.cellular(P, 0.12, seed=19)
    speck = gsdf.smoothstep(0.6, 0.95, gid)
    p1, p2, pid = gsdf.cellular(P, 0.3, seed=21)
    pits = gsdf.smoothstep(0.8, 0.97, pid) * (1.0 - gsdf.smoothstep(0.03, 0.08, p1))
    grain = NOISE.value(P / 0.05)
    # round 5: rock slabs for the unlit look (the glow look 5 uses this sheet only for facet shading):
    # stronger broad tone patches and bedding strata, and a few dark split seams between the big cells
    facet = 0.78 + 0.22 * cid + 0.05 * grain + 0.12 * (strata - 0.5)
    col = STONE[None, :] * facet[:, None]
    seam = 1.0 - gsdf.smoothstep(0.0, 0.06, f2 - f1)
    col = mix(col, STONE_DARK, np.maximum(speck * 0.32 + pits * 0.55, seam * 0.45))
    base = 1.0 - gsdf.smoothstep(0.35, 0.8, ao)
    col = mix(col, HIDE_BROWN * 0.8, base * 0.55)
    return np.clip(col, 0, 1)


def paint_eye(P, N, ao):
    out = np.zeros((len(P), 3), dtype=np.float32)
    best = np.full(len(P), 1e9)
    for side in (1.0, -1.0):
        c, r = G.EYE_L
        c = np.array([c[0] * side, c[1], c[2]])
        d = P - c
        dist = np.linalg.norm(d, axis=1)
        sel = dist < best
        best = np.where(sel, dist, best)
        u = d / np.maximum(dist, 1e-6)[:, None]
        look = np.array([0.18 * side, -1.0, -0.12])
        look /= np.linalg.norm(look)
        a = u @ look
        col = mix(EYE_WHITE[None, :].repeat(len(P), 0), IRIS, gsdf.smoothstep(0.80, 0.84, a))
        col = mix(col, PUPIL, gsdf.smoothstep(0.90, 0.93, a))
        # round 3c: heavy lids painted over the ball, so the eye reads small, deep and scowling as on the
        # sheet (round 3 read round and wide open in game). The upper lid hangs lowest at the inner corner
        # (toward the nose), the lower lid is a thin dark rim; a soft shadow under the upper lid.
        inner = -u[:, 0] * side
        lid_line = 0.24 - 0.40 * inner
        upper = gsdf.smoothstep(-0.03, 0.03, u[:, 2] - lid_line)
        lower = gsdf.smoothstep(0.03, -0.03, u[:, 2] + 0.52)
        shade = gsdf.smoothstep(-0.30, 0.0, u[:, 2] - lid_line) * (1.0 - upper)
        col = mix(col, col * 0.45, 0.8 * shade)
        col = mix(col, LID, np.maximum(upper, lower))
        out[sel] = col[sel]
    return out


def paint_texels(P, N, ao, code):
    kind = np.rint(code[:, 0] * 4.0).astype(np.int64)
    sub = np.rint(code[:, 2] * 4.0).astype(np.int64)
    col = np.zeros((len(P), 3), dtype=np.float32)
    body = kind == 0
    if body.any():
        Pb = P[body]
        hide = paint_hide(Pb, N[body], ao[body])
        belly = G.paint_belly(Pb)
        edge_noise = 0.25 * NOISE.fbm(Pb, 1.2, octaves=2)
        bm = gsdf.smoothstep(0.35, 0.65, belly + edge_noise)
        if bm.any():
            sel = bm > 0.001
            bel = np.zeros_like(hide)
            bel[sel] = paint_belly(Pb[sel], N[body][sel], ao[body][sel])
            hide = mix(hide, bel, bm)
        mm = G.mouth_mask(Pb)
        if (mm > 0).any():
            deep = gsdf.smoothstep(0.2, 0.9, 1.0 - ao[body])
            mcol = mix(MOUTH[None, :].repeat(len(Pb), 0), MOUTH_DARK, deep)
            mcol = mcol * (0.9 + 0.1 * NOISE.value(Pb / 0.15))[:, None]
            hide = mix(hide, mcol, mm)
        col[body] = hide * (0.42 + 0.58 * ao[body])[:, None]
    bone = kind == 1
    if bone.any():
        col[bone] = paint_bone(P[bone], N[bone], ao[bone], sub[bone]) * (0.55 + 0.45 * ao[bone])[:, None]
    fin = kind == 2
    if fin.any():
        col[fin] = paint_fin(P[fin], N[fin], ao[fin]) * (0.65 + 0.35 * ao[fin])[:, None]
    eye = kind == 3
    if eye.any():
        col[eye] = paint_eye(P[eye], N[eye], ao[eye]) * (0.6 + 0.4 * ao[eye])[:, None]
    return np.clip(col, 0.0, 1.0)


def save_png(path, rgb):
    h, w, _ = rgb.shape
    img = bpy.data.images.new(os.path.basename(path), w, h, alpha=False)
    buf = np.ones((h, w, 4), dtype=np.float32)
    buf[:, :, :3] = rgb
    img.pixels.foreach_set(buf.ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


# ---------------------------------------------------------------------------------------------------
# entry
# ---------------------------------------------------------------------------------------------------
def paint(obj, out_dir, texscale, log):
    me = obj.data
    tex_dir = os.path.join(out_dir, "tex")
    os.makedirs(tex_dir, exist_ok=True)
    sheet, dens, kind, band = assign_sheets(obj, log)
    # the part code a bake can read: kind, band, sub (ivory / stone)
    sub = np.zeros(len(me.polygons), dtype=np.int64)
    if "ud_sub" in me.attributes:
        me.attributes["ud_sub"].data.foreach_get("value", sub)
    code = me.color_attributes.new("ud_code", "FLOAT_COLOR", "CORNER")
    cvals = np.zeros((len(me.loops), 4), dtype=np.float32)
    for p in me.polygons:
        cvals[p.loop_start:p.loop_start + p.loop_total] = (kind[p.index] / 4.0, band[p.index] / 8.0, sub[p.index] / 4.0, 1.0)
    code.data.foreach_set("color", cvals.ravel())
    # materials = sheets
    names = sorted(set(sheet))
    me.materials.clear()
    mats = {}
    for s in names:
        mats[s] = make_material(s, band=int(s[7:]) if s.startswith("gar_fin") else 0)
        me.materials.append(mats[s])
    slot = {s: k for k, s in enumerate(names)}
    me.polygons.foreach_set("material_index", [slot[s] for s in sheet])
    me.update()
    sizes, report = layout(obj, sheet, dens, log, texscale)
    pos = bake_pass(obj, mats, sizes, "pos", log)
    nrm = bake_pass(obj, mats, sizes, "nrm", log)
    cod = bake_pass(obj, mats, sizes, "code", log)
    ao = bake_pass(obj, mats, sizes, "ao", log, scale=0.5, samples=24)
    for s in names:
        P = pos[s][:, :, :3] * 50.0 - 25.0
        h, w, _ = P.shape
        valid = pos[s][:, :, 3] > 0.5
        Nn = nrm[s][:, :, :3] * 2.0 - 1.0
        C = cod[s][:, :, :3]
        A = ao[s][:, :, 0]
        # AO was baked at half size: scale it up
        A = np.repeat(np.repeat(A, max(1, h // A.shape[0]), axis=0), max(1, w // A.shape[1]), axis=1)[:h, :w]
        idx = np.nonzero(valid)
        out = np.zeros((h, w, 3), dtype=np.float32)
        P_ = P[idx].astype(np.float64)
        N_ = Nn[idx]
        A_ = A[idx]
        C_ = C[idx]
        CH = 2000000
        cols = []
        for k in range(0, len(P_), CH):
            sl = slice(k, k + CH)
            cols.append(paint_texels(P_[sl], N_[sl], A_[sl], C_[sl]))
        out[idx] = np.concatenate(cols) if cols else 0
        mean = out[idx].mean(axis=0) if len(idx[0]) else np.array([0.3, 0.28, 0.3])
        out[~valid] = mean
        path = os.path.join(tex_dir, s + ".png")
        save_png(path, out)
        log("painted %s (%d px, %d texels)" % (s, w, len(idx[0])))
    # final materials: the painted sheet, the fins able to glow for night views
    for s, mat in mats.items():
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        tex = nt.nodes.new("ShaderNodeTexImage")
        img = bpy.data.images.load(os.path.join(tex_dir, s + ".png"), check_existing=True)
        tex.image = img
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.85
        nt.links.new(bsdf.outputs[0], out.inputs[0])
        if s.startswith("gar_fin"):
            bsdf.inputs["Emission Color"].default_value = (0.70, 0.85, 1.0, 1.0)
            bsdf.inputs["Emission Strength"].default_value = 0.0
    return sizes, report
