r"""Dedushka candidate D, iteration 3 (the finishing round): the dog and the lizard
that were forced into one body.

Round 1 was form and gesture, round 2 surface and fire. This round: the lizard's
own dead head modelled as a monitor's skull with its lower jaw gone; the hound's
head carried low and turned so its muzzle shows in the front cutout; feet and hands
with knuckles, pads and hooked claws; a short harsh coat drawn at a man's scale; a
furnace that is a block of light from every side with no lamp; fewer motifs; the
texture layout of features\texres\TEXTURE-BUDGET.md (four 4096 hide sheets and one
2048 fullbright furnace sheet); bones, two-bone weights at every joint loop, a joint
file and named empties for the animator (kaiju features\anim\SKELETON.md).

One re-runnable script. Makes the whole model and all textures from nothing, saves
dedushka_D.blend (Blender 5.2), five PNG sheets, dedushka_rest.json, stats.json and
an OBJ + MTL. The paint is laid out in metres on the body, so it is the same at any
sheet size: work\texdiv.txt holding "4" builds the sheets at a quarter size (a
minute instead of a quarter of an hour), work\quick.flag at a sixteenth (seconds).
Painted sheets are cached in work\cache keyed on this file, so a second run of an
unchanged script takes seconds.

Run (Blender 5.2 LTS, Store install, no console output, so this script logs
to build.log and drops build.done when it is finished):

  & "$env:LOCALAPPDATA\Microsoft\WindowsApps\blender-launcher.exe" -b --factory-startup -P build.py

Space: +Y is forward, +X is the creature's right (the dog side), +Z is up,
1 unit = 1 m, origin on the ground between the feet. (The game wants him facing -Y:
the exporter turns him; the joint file is already in the engine's file space.)
"""
import os, sys, math, time, json, traceback

HERE = os.path.dirname(os.path.abspath(__file__))
LOG = os.path.join(HERE, "build.log")
DONE = os.path.join(HERE, "build.done")
T0 = time.time()


def log(*a):
    with open(LOG, "a", encoding="utf-8") as f:
        f.write("[%6.1f] " % (time.time() - T0) + " ".join(str(x) for x in a) + "\n")


for _p in (LOG, DONE):
    if os.path.exists(_p):
        os.remove(_p)

# work\quick.flag makes a fast low resolution build for checking form (never for delivery)
QUICK = os.path.exists(os.path.join(HERE, "work", "quick.flag"))
NAME = "dedushka_D"
# foot centres by design are at x = +3.9 (dog paw) and x = -9.1 (lizard foot)
ORIGIN_SHIFT = (2.5, -2.0, 0.0)
GLOW_ZONES = ("glow", "core", "ember")
ZONES = ["dried", "pad", "ember", "hide", "glow", "core", "rim", "bone", "tooth", "claw", "mouth", "tongue", "nose",
         "eye_dog", "eye_liz", "steel", "tag", "ear_in", "chain", "wall", "char", "flap", "web", "gum",
         "lid", "drool", "eye_dead", "marrow"]
ZID = {z: i for i, z in enumerate(ZONES)}


def main():
    import bpy
    import numpy as np
    from mathutils import Vector, Matrix

    D2R = math.pi / 180.0

    def lerp(a, b, t):
        return a + (b - a) * t

    def clamp(x, a, b):
        return max(a, min(b, x))

    def smooth(a, b, x):
        t = clamp((x - a) / (b - a), 0.0, 1.0)
        return t * t * (3 - 2 * t)

    def rnd(i, seed=0):
        """Deterministic 0..1 hash."""
        h = (i * 374761393 + seed * 668265263 + 1274126177) & 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0

    # ------------------------------------------------------------------
    # geometry container
    # ------------------------------------------------------------------
    class Geo:
        def __init__(self):
            self.co, self.dog, self.heat, self.grp, self.cav, self.nrm = [], [], [], [], [], []
            self.girth = []
            self.pdim = {}        # part name -> (mean girth, length) in metres
            self.pgirth = {}      # part name -> (v fractions, girth at each ring)
            self.eyes = {}
            self.faces = []
            self.isl = {}
            self.xf = None
            self.shift = Vector(ORIGIN_SHIFT)
            self.decals = []

        def world(self, p):
            p = Vector(p)
            if self.xf is not None:
                p = self.xf @ p
            return p + self.shift

        def wdir(self, d):
            d = Vector(d)
            if self.xf is not None:
                d = self.xf.to_3x3() @ d
            return d.normalized()

        def v(self, p, dog=0.0, heat=0.0, grp="body", cav=0.0, nrm=None, girth=1.0):
            self.co.append(self.world(p))
            self.girth.append(float(girth))
            self.cav.append(float(cav))
            self.nrm.append(nrm)
            self.dog.append(float(dog))
            self.heat.append(float(heat))
            self.grp.append(grp)
            return len(self.co) - 1

        def island(self, name, w, h, tex):
            if name not in self.isl:
                self.isl[name] = [max(w, 0.05), max(h, 0.05), tex]
            if name not in self.pdim:
                self.pdim[name] = (max(w, 0.05), max(h, 0.05))

        def f(self, vs, uvs, zone, away=None, toward=None, smooth=True, puv=None, part=None):
            if len(set(vs)) < 3:
                return
            if puv is None:
                puv = [(u_, v_) for (_, u_, v_) in uvs]
            if part is None:
                part = uvs[0][0]
            pts = [self.co[i] for i in vs]
            n = Vector((0, 0, 0))
            for i in range(len(pts)):
                a, b = pts[i], pts[(i + 1) % len(pts)]
                n.x += (a.y - b.y) * (a.z + b.z)
                n.y += (a.z - b.z) * (a.x + b.x)
                n.z += (a.x - b.x) * (a.y + b.y)
            cen = sum(pts, Vector()) / len(pts)
            flip = False
            if away is not None:
                flip = n.dot(cen - away) < 0
            elif toward is not None:
                flip = n.dot(toward - cen) < 0
            if flip:
                vs, uvs, puv = list(reversed(vs)), list(reversed(uvs)), list(reversed(puv))
            self.faces.append({"v": list(vs), "uv": list(uvs), "zone": zone, "smooth": smooth,
                               "puv": list(puv), "part": part})

        def tris(self):
            return sum(len(f["v"]) - 2 for f in self.faces)

    G = Geo()

    # The skeleton contract (kaiju features\anim\SKELETON.md): the engine binds weights by
    # selection name. Build names on the left, bone names on the right (l = his left, the
    # lizard side; p = his right, the hound side). The hound's hind leg is digitigrade: its
    # long hock bone is the "foot" and the whole paw is the "toes".
    BONES = {"pelvis": "bricho", "belly": "zebra", "ribs": "hrudnik", "chest": "hrudnik", "body": "hrudnik",
             "neck": "krk", "head": "hlava", "jaw": "ded_jaw", "deadhead": "ded_hang1", "chain": "ded_hang2",
             "ribs_dog": "ded_rib_r", "ribs_liz": "ded_rib_l", "tail1": "ded_tail1", "tail2": "ded_tail2",
             "tail3": "ded_tail3",
             "r_upperarm": "pbiceps", "r_forearm": "ploket", "r_hand": "pruka", "r_fingers": "pruka",
             "l_upperarm": "lbiceps", "l_forearm": "lloket", "l_hand": "lruka", "l_fingers": "lruka",
             "r_thigh": "pstehno", "r_shin": "pholen", "r_hock": "pchodidlo", "r_foot": "pprsty", "r_toes": "pprsty",
             "l_thigh": "lstehno", "l_shin": "lholen", "l_foot": "lchodidlo", "l_toes": "lprsty"}
    JD = {}      # joints and points in design space, gathered as the parts are built

    # ------------------------------------------------------------------
    # rings, frames, tubes
    # ------------------------------------------------------------------
    RK = ("rxp", "rxn", "ryp", "ryn")

    def ring(c, rx, ry=None, rxn=None, ryn=None, g=None, dog=None, heat=0.0, sq=2.0):
        """One cross-section. sq is the superellipse exponent: 2 is an ellipse,
        3 to 4 is boxy (flat skulls, palms), below 2 is pinched (keels)."""
        ry = rx if ry is None else ry
        return {"c": Vector(c), "rxp": rx, "rxn": rx if rxn is None else rxn,
                "ryp": ry, "ryn": ry if ryn is None else ryn, "g": g, "dog": dog, "heat": heat, "sq": sq}

    def cr(p0, p1, p2, p3, t):
        return 0.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t
                      + (3 * p1 - p0 - 3 * p2 + p3) * t * t * t)

    def subdivide(rings, n):
        out = []
        for i in range(len(rings) - 1):
            r0, r1 = rings[max(i - 1, 0)], rings[i]
            r2, r3 = rings[i + 1], rings[min(i + 2, len(rings) - 1)]
            a = dict(r1)
            a["key"] = True
            out.append(a)
            for j in range(1, n + 1):
                t = j / (n + 1)
                d = {"c": cr(r0["c"], r1["c"], r2["c"], r3["c"], t)}
                for k in RK:
                    lo, hi = min(r1[k], r2[k]), max(r1[k], r2[k])
                    d[k] = clamp(cr(r0[k], r1[k], r2[k], r3[k], t), lo * 0.92, hi * 1.08)
                d["g"] = r1["g"] if t < 0.5 else r2["g"]
                d["dog"] = None if (r1["dog"] is None or r2["dog"] is None) else lerp(r1["dog"], r2["dog"], t)
                d["heat"] = lerp(r1["heat"], r2["heat"], t)
                d["sq"] = lerp(r1.get("sq", 2.0), r2.get("sq", 2.0), t)
                out.append(d)
        a = dict(rings[-1])
        a["key"] = True
        out.append(a)
        return out

    def frames(rings, ref_u, ref_v):
        cs = [r["c"] for r in rings]
        out, pu, pv = [], None, None
        for i in range(len(cs)):
            a, b = cs[max(i - 1, 0)], cs[min(i + 1, len(cs) - 1)]
            t = b - a
            t = t.normalized() if t.length > 1e-9 else Vector((0, 0, 1))
            ru = Vector(ref_u)
            u = ru - ru.dot(t) * t
            if u.length < 1e-3:
                u = pu.copy() if pu is not None else t.orthogonal()
            u.normalize()
            v = t.cross(u).normalized()
            if pv is None:
                if v.dot(Vector(ref_v)) < 0:
                    v = -v
            elif v.dot(pv) < 0:
                v = -v
            pu, pv = u, v
            out.append((t, u, v))
        return out

    def ring_pt(r, fr, a_deg, scale=1.0):
        t, u, v = fr
        ca, sa = math.cos(a_deg * D2R), math.sin(a_deg * D2R)
        e = 2.0 / r.get("sq", 2.0)
        if e != 1.0:
            ca = math.copysign(abs(ca) ** e, ca)
            sa = math.copysign(abs(sa) ** e, sa)
        rx = r["rxp"] if ca >= 0 else r["rxn"]
        ry = r["ryp"] if sa >= 0 else r["ryn"]
        return r["c"] + u * (rx * ca * scale) + v * (ry * sa * scale)

    # --- sculpting field: capsule brushes that push the lofted surface in or out.
    # They are evaluated on the un-sculpted loft, so the order does not matter and
    # Part.local() can return the same sculpted surface for things that sit on it.
    def B(a, b=None, r=1.0, amt=0.5, r1=None, amt1=None, dir=None, sharp=False, k=1.5):
        a = Vector(a)
        b = a if b is None else Vector(b)
        return {"a": a, "b": b, "r": r, "r1": r if r1 is None else r1, "amt": amt,
                "amt1": amt if amt1 is None else amt1,
                "dir": None if dir is None else Vector(dir).normalized(), "sharp": sharp, "k": k}

    def ridge(pts, r=1.0, amt=0.5, **kw):
        """A polyline of brushes with one radius and strength (ridges, furrows)."""
        return [B(pts[i], pts[i + 1], r=r, amt=amt, **kw) for i in range(len(pts) - 1)]

    def apply_field(field, p, n):
        if not field:
            return p, 0.0
        d = Vector((0, 0, 0))
        cav = 0.0
        for b in field:
            ab = b["b"] - b["a"]
            L2 = ab.length_squared
            t = 0.0 if L2 < 1e-9 else clamp((p - b["a"]).dot(ab) / L2, 0.0, 1.0)
            r = lerp(b["r"], b["r1"], t)
            dist = (p - (b["a"] + ab * t)).length
            if dist >= r:
                continue
            x = dist / r
            w = (1 - x) ** b["k"] if b["sharp"] else (1 - x * x) ** 2
            amt = lerp(b["amt"], b["amt1"], t) * w
            d += (b["dir"] if b["dir"] is not None else n) * amt
            cav += amt
        return p + d, cav

    class Part:
        def __init__(self, rings, F, grid, a0, N, isl, vf, xf, field=None):
            self.rings, self.F, self.grid, self.a0, self.N = rings, F, grid, a0, N
            self.isl, self.vf, self.xf, self.field = isl, vf, xf, field

        def local(self, s, a_deg, off=0.0, raw=False):
            """Point on the lofted (and sculpted) surface at fractional ring index s,
            in the part's own (pre transform) space; off moves it along the outward ray."""
            s = clamp(s, 0.0, len(self.rings) - 1.0)
            i = min(int(math.floor(s)), len(self.rings) - 2)
            f = s - i
            r0, r1 = self.rings[i], self.rings[i + 1]
            r = {"c": r0["c"].lerp(r1["c"], f), "sq": lerp(r0.get("sq", 2.0), r1.get("sq", 2.0), f)}
            for k in RK:
                r[k] = lerp(r0[k], r1[k], f)
            fr = tuple((self.F[i][j].lerp(self.F[i + 1][j], f)).normalized() for j in range(3))
            p = ring_pt(r, fr, a_deg)
            n = (p - r["c"]).normalized()
            if not raw:
                p, _ = apply_field(self.field, p, n)
            return p + n * off, n, r["c"]

        def s_of(self, axis, val):
            cs = [r["c"][axis] for r in self.rings]
            for i in range(len(cs) - 1):
                a, b = cs[i], cs[i + 1]
                if (a - val) * (b - val) <= 0 and abs(b - a) > 1e-9:
                    return i + (val - a) / (b - a)
            return 0.0 if abs(cs[0] - val) < abs(cs[-1] - val) else len(cs) - 1.0

    def loft(rings, sub=0, ref_u=(1, 0, 0), ref_v=(0, 1, 0), a0=0.0):
        """The un-sculpted loft only (no geometry): used to place brushes on a surface."""
        if sub:
            rings = subdivide(rings, sub)
        return Part(rings, frames(rings, ref_u, ref_v), None, a0, 0, None, None, None)

    def tube(name, rings, sides, tex="A", zone="hide", ref_u=(1, 0, 0), ref_v=(0, 1, 0), a0=0.0,
             cap0=False, cap1=False, dome0=0.35, dome1=0.35, dog=0.0, grp="body", zone_fn=None,
             skip_fn=None, sub=0, iscale=1.0, smooth=True, inward=False, cap_zone=None, island=None,
             cap_island=False, field=None, charts=None):
        """charts: [(name, ring0, ring1, side0, sides)] cuts the part into several
        islands so each stretch can get its own share of texels. What the painter
        sees (part name, u round the part, v along it) does not change."""
        if sub:
            rings = subdivide(rings, sub)
        F = frames(rings, ref_u, ref_v)
        isl = island or name
        L = [0.0]
        for i in range(len(rings) - 1):
            L.append(L[-1] + (rings[i + 1]["c"] - rings[i]["c"]).length)
        total = max(L[-1], 1e-3)
        vf = [l / total for l in L]
        sc = 1.0
        if G.xf is not None:
            sc = G.xf.to_scale().x
        per_i = [math.pi / 2 * sum(r[k] for k in RK) * sc for r in rings]
        per = sum(per_i) / len(rings)
        N = sides
        if isl not in G.pdim:
            G.pdim[isl] = (per, total * sc)
            G.pgirth[isl] = (list(vf), list(per_i))
        grid = []
        for i, r in enumerate(rings):
            row = []
            for k in range(N):
                ang = a0 + 360.0 * k / N
                p = ring_pt(r, F[i], ang)
                nn = p - r["c"]
                nn = nn.normalized() if nn.length > 1e-6 else F[i][1]
                p, cav = apply_field(field, p, nn)
                d = r.get("dog")
                if d is None:
                    d = dog(G.world(p), ang % 360.0, i) if callable(dog) else dog
                row.append(G.v(p, d, r.get("heat", 0.0), r.get("g") or grp, cav=cav, nrm=G.wdir(nn),
                               girth=per_i[i]))
            grid.append(row)
        # u in the sheet follows the arc length round the part (averaged over its rings), so
        # texels stay square on flat parts (jaws, palms, soles, the dead skull). What the painter
        # sees (k / N round the part) is unchanged.
        seg = [sum((G.co[grid[i][(k + 1) % N]] - G.co[grid[i][k]]).length for i in range(len(rings))) for k in range(N)]
        tot_ = max(sum(seg), 1e-6)
        UA = [0.0]
        for k in range(N):
            UA.append(UA[-1] + seg[k] / tot_)
        if charts:
            for (cn, i0, i1, k0, kw) in charts:
                pc = sum(per_i[i0:i1 + 1]) / (i1 + 1 - i0)
                fr_ = sum(seg[(k0 + q_) % N] for q_ in range(kw)) / tot_
                if cn not in G.isl:
                    G.isl[cn] = [max(pc * fr_ * iscale, 0.05), max((L[i1] - L[i0]) * sc * iscale, 0.05), tex]
        else:
            G.island(isl, per * iscale, total * iscale * sc, tex)
        # two bones across each joint: the loop on the joint half and half, the loops either
        # side four to one (what the generated clips expect)
        kg = [r.get("g") or grp for r in rings]
        prev = None
        for i in range(len(rings)):
            if sub and not rings[i].get("key"):
                continue
            g_ = kg[i]
            if prev is not None and i > 0 and BONES.get(g_, g_) != BONES.get(prev, prev):
                for ii, wa in ((i - 1, 0.8), (i, 0.5), (i + 1, 0.2)):
                    if 0 <= ii < len(rings):
                        for vi_ in grid[ii]:
                            G.grp[vi_] = {prev: wa, g_: 1.0 - wa}
            prev = g_
        wc = [G.world(r["c"]) for r in rings]
        for i in range(len(rings) - 1):
            ax = (wc[i] + wc[i + 1]) * 0.5
            for k in range(N):
                k1 = (k + 1) % N
                amid = (a0 + 360.0 * (k + 0.5) / N) % 360.0
                if skip_fn and skip_fn(i, k):
                    continue
                z = (zone_fn(i, k, amid, rings) if zone_fn else None) or zone
                vs = [grid[i][k], grid[i][k1], grid[i + 1][k1], grid[i + 1][k]]
                puv = [(k / N, vf[i]), ((k + 1) / N, vf[i]), ((k + 1) / N, vf[i + 1]), (k / N, vf[i + 1])]
                uv = [(isl, UA[k], vf[i]), (isl, UA[k + 1], vf[i]), (isl, UA[k + 1], vf[i + 1]), (isl, UA[k], vf[i + 1])]
                if charts:
                    for (cn, i0, i1, k0, kw) in charts:
                        kk = (k - k0) % N
                        if i0 <= i < i1 and kk < kw:
                            den = max(L[i1] - L[i0], 1e-6)
                            va, vb = (L[i] - L[i0]) / den, (L[i + 1] - L[i0]) / den
                            cw_ = sum(seg[(k0 + q_) % N] for q_ in range(kw))
                            ua_ = sum(seg[(k0 + q_) % N] for q_ in range(kk)) / cw_
                            ub_ = ua_ + seg[k] / cw_
                            uv = [(cn, ua_, va), (cn, ub_, va), (cn, ub_, vb), (cn, ua_, vb)]
                            break
                    else:
                        raise RuntimeError("no chart for %s ring %d side %d" % (name, i, k))
                if inward:
                    G.f(vs, uv, z, toward=ax, smooth=smooth, puv=puv, part=isl)
                else:
                    G.f(vs, uv, z, away=ax, smooth=smooth, puv=puv, part=isl)

        def cap(i, sign, dome):
            r, t = rings[i], F[i][0]
            rm = sum(r[k] for k in RK) / 4
            cpos = r["c"] + t * (sign * dome * rm)
            cpos, cav = apply_field(field, cpos, t * sign)
            d = r.get("dog")
            if d is None:
                d = dog(G.world(cpos), 0.0, i) if callable(dog) else dog
            ci = G.v(cpos, d, r.get("heat", 0.0), r.get("g") or grp, cav=cav, nrm=G.wdir(t * sign),
                     girth=per_i[i])
            inside = G.world(r["c"] - t * (sign * rm))
            j = i - sign if 0 <= i - sign < len(rings) else i
            dv = abs(vf[i] - vf[j]) * 0.5
            cname = name + ("_c0" if sign < 0 else "_c1")
            own = bool(cap_zone) or cap_island or bool(charts)
            if own:
                G.island(cname, 2 * rm * iscale * sc, 2 * rm * iscale * sc, tex)
            for k in range(N):
                k1 = (k + 1) % N
                vs = [grid[i][k], grid[i][k1], ci]
                if own:
                    aa, ab = (a0 + 360.0 * k / N) * D2R, (a0 + 360.0 * (k + 1) / N) * D2R
                    uv = [(cname, 0.5 + 0.5 * math.cos(aa), 0.5 + 0.5 * math.sin(aa)),
                          (cname, 0.5 + 0.5 * math.cos(ab), 0.5 + 0.5 * math.sin(ab)),
                          (cname, 0.5, 0.5)]
                else:
                    uv = [(isl, UA[k], vf[i]), (isl, UA[k + 1], vf[i]),
                          (isl, 0.5 * (UA[k] + UA[k + 1]), vf[i] - sign * dv)]
                G.f(vs, uv, cap_zone or zone, away=inside, smooth=smooth)

        if cap0:
            cap(0, -1, dome0)
        if cap1:
            cap(len(rings) - 1, +1, dome1)
        return Part(rings, F, grid, a0, N, isl, vf, G.xf.copy() if G.xf is not None else None, field)

    def cone(isl, base, tip, r, sides, zone, tex="B", dog=0.0, grp="head", iscale=1.0, flat=1.0, fu=None):
        """A tooth: a pyramid; flat < 1 squeezes it into a blade across fu."""
        base, tip = Vector(base), Vector(tip)
        d = tip - base
        L = d.length
        d.normalize()
        u = Vector(fu) if fu is not None else d.orthogonal()
        u = (u - u.dot(d) * d).normalized()
        v = d.cross(u)
        sc = G.xf.to_scale().x if G.xf is not None else 1.0
        G.island(isl, 2 * math.pi * r * iscale * sc, L * iscale * sc, tex)
        bs = [G.v(base + u * (r * math.cos(2 * math.pi * k / sides)) + v * (r * flat * math.sin(2 * math.pi * k / sides)),
                  dog, 0.0, grp) for k in range(sides)]
        ti = G.v(tip, dog, 0.0, grp)
        ax = G.world(base + d * (L * 0.3))
        for k in range(sides):
            k1 = (k + 1) % sides
            G.f([bs[k], bs[k1], ti], [(isl, k / sides, 0.0), (isl, (k + 1) / sides, 0.0),
                                      (isl, (k + 0.5) / sides, 1.0)], zone, away=ax, smooth=False)

    def claw(isl, base, d, length, r, curl, sides=5, zone="claw", tex="B", dog=-1.0, grp="claw", iscale=1.0,
             flat=1.0):
        base, d, curl = Vector(base), Vector(d).normalized(), Vector(curl)
        rs = []
        for t in (0.0, 0.4, 0.75, 1.0):
            c = base + d * (length * t) + curl * (length * 0.45 * t * t)
            rr = max(r * (1 - t) ** 0.8, 0.03)
            rs.append(ring(c, rr, rr * flat, g=grp))
        ru = d.orthogonal()
        tube(isl, rs, sides, tex=tex, zone=zone, ref_u=ru, ref_v=d.cross(ru), dog=dog, grp=grp,
             cap1=True, dome1=0.5, iscale=iscale, island=isl)

    def digit(isl, pts, radii, claw_len, claw_r, dogv, grp, curl, sides=6, tex="A", flat=0.85,
              claw_isl="claw_liz", iscale=1.0, claw_dog=-1.0, sub=1, claw_sides=5):
        pts = [Vector(p) for p in pts]
        d0 = (pts[1] - pts[0]).normalized()
        ru = d0.orthogonal()
        rs = [ring(p, r, r * flat, g=grp) for p, r in zip(pts, radii)]
        tube(isl, rs, sides, tex=tex, ref_u=ru, ref_v=d0.cross(ru), dog=dogv, grp=grp, cap0=True,
             cap1=True, dome1=0.5, sub=sub, island=isl, iscale=iscale)
        dl = (pts[-1] - pts[-2]).normalized()
        claw(claw_isl, pts[-1] - dl * (radii[-1] * 0.3), dl, claw_len, claw_r, curl, dog=claw_dog, grp=grp,
             sides=claw_sides)

    def plate(isl, pts, uvs, zone, tex="B", grp="chest", dog=0.0, heat=0.0, back=0.05):
        """A thin two-sided sheet (skin flap, mouth web). The back face has its own
        vertices: two faces on the same vertices are dropped as duplicates."""
        pts = [Vector(p) for p in pts]
        n = (pts[1] - pts[0]).cross(pts[2] - pts[0]).normalized()
        fa = [G.v(p, dog, heat, grp) for p in pts]
        fb = [G.v(p - n * back, dog, heat, grp) for p in pts]
        uv = [(isl, u, v) for u, v in uvs]
        pv = [(u, v) for u, v in uvs]
        G.faces.append({"v": fa, "uv": uv, "zone": zone, "smooth": False, "puv": pv, "part": isl})
        G.faces.append({"v": list(reversed(fb)), "uv": list(reversed(uv)), "zone": zone, "smooth": False,
                        "puv": list(reversed(pv)), "part": isl})

    def digit2(isl, J, R, grp, dogv, up, sides=8, flat=0.85, pad=0.25, knuckle=1.16, waist=0.86, tex="A",
               claw_len=1.0, claw_r=0.25, claw_curl=0.5, claw_pitch=0.0, claw_dog=-1.0, claw_sides=6):
        """A finger or toe. J are its knuckles from root to tip and an edge loop sits on
        each of them; the bones between are waisted; the last bone carries a pad on the
        side away from `up`; the claw grows out of the top of the tip, a blade deeper
        than it is wide, hooked toward the pad side."""
        J = [Vector(p) for p in J]
        up = Vector(up).normalized()
        n = len(J)
        rs = []
        for i in range(n):
            last = i == n - 1
            k = 1.0 if i == 0 else (0.94 if last else knuckle)
            pk = pad if i >= n - 2 else 0.0
            rs.append(ring(J[i], R[i] * k, R[i] * k * flat, ryn=R[i] * k * flat * (1.0 + pk), g=grp))
            if not last:
                rm = 0.5 * (R[i] + R[i + 1]) * waist
                pk = pad * 1.2 if i >= n - 2 else 0.0
                rs.append(ring(J[i].lerp(J[i + 1], 0.5), rm, rm * flat, ryn=rm * flat * (1.0 + pk), g=grp))
        d0 = (J[1] - J[0]).normalized()
        ru = d0.cross(up).normalized()
        part = tube(isl, rs, sides, tex=tex, ref_u=ru, ref_v=up, dog=dogv, grp=grp, cap0=True, cap1=True,
                    dome0=0.3, dome1=0.55, island=isl)
        dl = (J[-1] - J[-2]).normalized()
        lat = dl.cross(up).normalized()
        upc = lat.cross(dl).normalized()
        if upc.dot(up) < 0:
            upc = -upc
        cp = claw_pitch * D2R
        cdir = (dl * math.cos(cp) - upc * math.sin(cp)).normalized()
        base = J[-1] + upc * (R[-1] * flat * 0.3) - dl * (R[-1] * 0.3)
        crs = []
        for t in (0.0, 0.25, 0.5, 0.75, 0.9, 1.0):
            c = base + cdir * (claw_len * (t - 0.18 * t * t)) - upc * (claw_curl * claw_len * 0.5 * t ** 2.4)
            rr = max(claw_r * (1.0 - t) ** 0.7, 0.035)
            crs.append(ring(c, rr * 0.62, rr, g=grp))
        tube(isl + "_k", crs, claw_sides, tex=tex, zone="claw", ref_u=lat, ref_v=upc, dog=claw_dog, grp=grp,
             cap1=True, dome1=0.5, island=isl + "_k")
        return part

    # ------------------------------------------------------------------
    # numpy noise
    # ------------------------------------------------------------------
    def h3(ix, iy, iz, seed):
        h = (ix.astype(np.int64) * 374761393 + iy.astype(np.int64) * 668265263
             + iz.astype(np.int64) * 2147483629 + seed * 1274126177) & 0xFFFFFFFF
        h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
        return ((h ^ (h >> 16)) & 0xFFFF).astype(np.float32) / 65535.0

    def vnoise(P, seed):
        fl = np.floor(P)
        fr = P - fl
        fr = fr * fr * (3 - 2 * fr)
        ix, iy, iz = fl[:, 0], fl[:, 1], fl[:, 2]
        out = 0
        for dx in (0, 1):
            wx = fr[:, 0] if dx else 1 - fr[:, 0]
            for dy in (0, 1):
                wy = fr[:, 1] if dy else 1 - fr[:, 1]
                for dz in (0, 1):
                    wz = fr[:, 2] if dz else 1 - fr[:, 2]
                    out = out + wx * wy * wz * h3(ix + dx, iy + dy, iz + dz, seed)
        return out

    def fbm(P, freq, octaves, seed):
        P = P * np.asarray(freq, dtype=np.float32)
        out, amp, tot = 0, 1.0, 0.0
        for o in range(octaves):
            out = out + amp * vnoise(P * (2 ** o) + 17.3 * o, seed + o * 101)
            tot += amp
            amp *= 0.5
        return out / tot

    def hide_field(P, dog):
        """> 0 is hound hide, < 0 is lizard hide, 0 is the unhealed join."""
        n1 = fbm(P, 0.085, 3, 11)
        n2 = fbm(P, 0.45, 2, 23)
        return dog + 0.96 * (n1 - 0.5) * 2.0 + 0.22 * (n2 - 0.5) * 2.0, n1, n2

    # ------------------------------------------------------------------
    # TORSO. One tube. The gesture lives here: the pelvis is tucked under, the
    # back is hunched, and the whole upper body sags forward and toward the dog
    # side (+X), so the dog shoulder hangs about 3 m lower than the lizard one.
    # rxp = right (dog) half width, rxn = left (lizard), ryp = front, ryn = back.
    # "kl" below is the key ring index (0 crotch .. 12 neck root).
    # ------------------------------------------------------------------
    TR = [
        ring((-0.6, -2.4, 14.6), 3.0, 2.4, rxn=3.9, ryn=2.9, g="pelvis"),
        ring((-0.7, -2.8, 16.6), 4.3, 3.0, rxn=5.0, ryn=3.7, g="pelvis"),
        ring((-0.9, -2.6, 18.8), 3.7, 2.5, rxn=4.9, ryn=3.3, g="pelvis"),
        ring((-1.0, -2.0, 20.8), 2.5, 2.3, rxn=4.8, ryn=2.8, g="belly"),      # starved waist
        ring((-0.9, -1.1, 22.7), 2.8, 3.1, rxn=5.1, ryn=3.0, g="ribs"),
        ring((-0.6, 0.0, 24.6), 3.5, 4.7, rxn=5.6, ryn=3.4, g="ribs"),
        ring((-0.1, 1.2, 26.5), 3.9, 5.7, rxn=6.0, ryn=3.8, g="ribs"),
        ring((0.5, 2.5, 28.3), 4.0, 5.9, rxn=6.4, ryn=4.3, g="ribs"),
        ring((1.2, 3.8, 30.0), 3.9, 5.5, rxn=6.8, ryn=4.8, g="chest"),
        ring((1.9, 5.1, 31.5), 3.6, 4.7, rxn=7.0, ryn=5.3, g="chest"),
        ring((2.6, 6.3, 32.7), 3.1, 3.8, rxn=6.8, ryn=5.4, g="chest"),
        ring((3.1, 7.3, 33.5), 2.9, 3.2, rxn=5.6, ryn=4.9, g="chest"),
        ring((3.4, 8.0, 33.9), 2.3, 2.5, rxn=4.0, ryn=3.8, g="chest"),
    ]
    TS = 48          # sides
    TA0 = 270.0      # UV seam down the middle of the back
    TSUB = 2
    KS = TSUB + 1
    tr_sub = subdivide(TR, TSUB)
    TL = loft(tr_sub, 0, a0=TA0)

    def TP(kl, a, off=0.0):
        return TL.local(kl * KS, a, off)[0]

    def seam_f(kl):
        """Angle (0 = right, 90 = front) where dog meets lizard on the front."""
        return 46.0 + 7.4 * kl

    def seam_b(kl):
        """The same on the back: it runs between the two backbones."""
        return 266.0 - 2.4 * kl

    def angd(a, b):
        return (a - b + 180.0) % 360.0 - 180.0

    def torso_dog(pw, ang, i):
        kl = i / KS
        d = min(angd(seam_f(kl), ang), angd(ang, seam_b(kl)))
        return clamp(d / 48.0, -0.95, 0.95)

    # --- anatomy under the hide ---
    TF = []
    # the hound's backbone: a row of knobs right of the join, up into the neck
    for q in range(20):
        kl = 1.3 + q * 0.5
        TF.append(B(TP(kl, 289 + 0.6 * kl), r=0.85, amt=0.42 + 0.12 * (q % 2), sharp=True))
    TF += ridge([TP(k_, 289 + 0.6 * k_) for k_ in (1.0, 3.0, 5.0, 7.0, 9.0, 11.0)], r=1.5, amt=0.35)
    # the lizard's backbone: a smooth heavy ridge that leaves the hound's and
    # veers off to the left shoulder, where its own neck still comes out
    LSP = [(1.2, 258), (3.0, 252), (5.0, 244), (7.0, 234), (8.6, 224), (10.0, 214), (11.0, 206)]
    TF += ridge([TP(k_, a_) for k_, a_ in LSP], r=1.7, amt=0.75)
    # the trough between the two backbones
    TF += ridge([TP(k_, seam_b(k_) + 2) for k_ in (2.0, 4.0, 6.0, 8.0, 10.0)], r=1.1, amt=-0.45)
    # hound shoulder blade tenting the hide: spine of the blade, its top corner, hollows
    TF += ridge([TP(8.5, 338), TP(9.6, 318), TP(10.6, 302)], r=1.0, amt=0.75, sharp=True)
    TF.append(B(TP(10.7, 302), r=2.0, amt=0.8))
    TF.append(B(TP(9.4, 345), TP(10.4, 328), r=1.3, amt=-0.45))
    TF.append(B(TP(8.6, 312), TP(9.8, 298), r=1.2, amt=-0.4))
    TF.append(B(TP(8.7, 10), r=1.5, amt=0.6))                       # point of the shoulder
    # hound ribs showing through the right flank, sloping down to the front
    for q in range(6):
        k_ = 4.9 + 0.72 * q
        TF += ridge([TP(k_ + 0.55, 296), TP(k_ + 0.1, 325), TP(k_ - 0.3, 355), TP(k_ - 0.62, 22)],
                    r=0.62, amt=0.26, sharp=True, k=1.2)
    # hollow flank and tucked belly on the hound side, the costal arch above it
    TF.append(B(TP(3.5, 345), TP(3.6, 20), r=2.3, amt=-0.85))
    TF.append(B(TP(3.2, 55), r=2.4, amt=-0.6))
    TF += ridge([TP(4.7, 300), TP(4.4, 335), TP(4.2, 15)], r=0.9, amt=0.3)
    # point of the hip, the pin bone, the crest between them
    TF.append(B(TP(2.35, 318), r=1.5, amt=1.2, sharp=True, k=1.3))
    TF.append(B(TP(0.8, 296), r=1.2, amt=0.7, sharp=True, k=1.3))
    TF += ridge([TP(2.35, 318), TP(1.6, 306), TP(0.8, 296)], r=0.9, amt=0.35)
    TF.append(B(TP(1.7, 345), r=1.6, amt=-0.5))
    # lizard side: the gut hangs, a fold of loose hide runs along the flank,
    # the shoulder girdle and the root of the dead neck stand up as a hump
    TF.append(B(TP(2.6, 140), TP(2.9, 185), r=3.6, amt=1.5, dir=(-0.35, 0.55, -0.75)))
    TF += ridge([TP(3.4, 205), TP(5.5, 200), TP(7.5, 196)], r=1.0, amt=0.45)
    TF += ridge([TP(3.6, 218), TP(5.6, 213), TP(7.4, 208)], r=0.9, amt=-0.3)
    TF.append(B(TP(10.2, 212), r=4.6, amt=2.0, dir=(-0.35, -0.1, 0.93)))
    TF.append(B(TP(9.4, 160), r=3.0, amt=0.7))                      # pectoral mass
    TF.append(B(TP(8.2, 172), TP(9.0, 150), r=1.4, amt=-0.4))       # crease under it

    # --- the gap: where the two ribcages never knitted ---
    def seam_c(kl):
        return seam_f(kl) + 13.0

    hole = set()
    KL0, KL1 = 2.85, 9.8
    for i in range(len(tr_sub) - 1):
        klc = (i + 0.5) / KS
        if not (KL0 < klc < KL1):
            continue
        f = (klc - KL0) / (KL1 - KL0)
        hw = 52.0 * math.sin(math.pi * f) ** 0.5
        jl = (rnd(i, 3) - 0.5) * 17.0
        jr = (rnd(i, 4) - 0.5) * 17.0
        ac = seam_c(klc)
        for k in range(TS):
            amid = (TA0 + 360.0 * (k + 0.5) / TS) % 360.0
            if ac - hw * 0.9 + jl < amid < ac + hw * 1.1 + jr:
                hole.add((i, k))
    log("hole cells", len(hole))

    # two smaller breaches, so the fire shows from behind and from the lizard
    # side: one where the two backbones part, one low on the lizard flank
    def breach_cells(i0, i1, kc, wmax):
        cells = set()
        for i in range(i0, i1):
            f = (i + 0.5 - i0) / (i1 - i0)
            w = 1 + int(round((wmax - 1) * math.sin(math.pi * f) ** 0.7))
            off = int(round((rnd(i, 71 + kc) - 0.5) * 1.2))
            for q in range(w):
                cells.add((i, (kc + off + q - w // 2) % TS))
        return cells

    def slit_cells(q):
        """A slit burnt through the hound's flank between two of its ribs."""
        k_ = 4.9 + 0.72 * q + 0.36
        cells = set()
        for k in range(6, 12):
            a = 270.0 + 7.5 * (k + 0.5)
            off = 0.55 + (0.1 - 0.55) * (a - 296.0) / 29.0 if a < 325.0 else 0.1 + (-0.3 - 0.1) * (a - 325.0) / 30.0
            cells.add((int(math.floor((k_ + off) * KS)), k))
        return cells

    # the two on the flanks sit at different heights and are different sizes, so that
    # from behind the three do not make a face
    BREACH = {"back": breach_cells(15, 30, 47, 3), "flank": breach_cells(9, 17, 38, 3),
              "dogf": breach_cells(15, 22, 8, 3)}
    pocket_cells = set().union(*BREACH.values())

    torso = tube("torso", tr_sub, TS, tex="A", a0=TA0, dog=torso_dog, cap0=True, cap1=True,
                 dome0=0.3, dome1=0.35, cap_island=True,
                 skip_fn=lambda i, k: (i, k) in hole or (i, k) in pocket_cells, field=TF,
                 charts=[("torso_flo", 0, 15, 8, 32), ("torso_blo", 0, 15, 40, 16),
                         ("torso_fhi", 15, 36, 8, 32), ("torso_bhi", 15, 36, 40, 16)])

    def TS_(kl, a, off=0.0):
        """Point and outward ray on the sculpted chest."""
        p, n, c = torso.local(kl * KS, a, off)
        return p, n

    # --- the furnace: a dark crusted wall, then the fire, then the knot ---
    his = [i for i, k in hole]
    hks = [k for i, k in hole]
    imin, imax, kmin, kmax = min(his), max(his), min(hks), max(hks)
    imid = (imin + imax + 1) // 2

    def back_target(i):
        r, fr = tr_sub[i], torso.F[i]
        rm = tr_sub[imid]
        tm = rm["c"] + torso.F[imid][2] * (-0.55 * rm["ryn"]) - torso.F[imid][1] * 0.8
        t = r["c"] + fr[2] * (-0.55 * r["ryn"]) - fr[1] * 0.8
        return t.lerp(tm, 0.35)

    # the torn edge follows the grid in stair steps; relax it into a ragged curve
    def relax_edge(cells, iters=4, amt=0.65):
        bedges = {}
        for (i, k) in cells:
            k1 = (k + 1) % TS
            for a, b, nb in (((i, k), (i, k1), (i - 1, k)), ((i + 1, k), (i + 1, k1), (i + 1, k)),
                             ((i, k), (i + 1, k), (i, (k - 1) % TS)), ((i, k1), (i + 1, k1), (i, k1))):
                if nb not in cells:
                    bedges.setdefault(a, []).append(b)
                    bedges.setdefault(b, []).append(a)
        for it in range(iters):
            newp = {}
            for nd, nbs in bedges.items():
                if len(nbs) == 2:
                    p = G.co[torso.grid[nd[0]][nd[1]]]
                    q = (G.co[torso.grid[nbs[0][0]][nbs[0][1]]] + G.co[torso.grid[nbs[1][0]][nbs[1][1]]]) * 0.5
                    newp[nd] = p.lerp(q, amt)
            for nd, p in newp.items():
                G.co[torso.grid[nd[0]][nd[1]]] = p
        return list(bedges)

    relax_edge(hole)

    # the two small breaches: shallow glowing pockets behind a scorched lip
    RIM_SMALL = []
    POCKET_L = []
    for bname, cells in BREACH.items():
        slit = bname.startswith("dog")
        enodes = set(relax_edge(cells, iters=1 if slit else 6, amt=0.3 if slit else 0.6))
        nodes = set()
        for (i, k) in cells:
            for di in (0, 1):
                for dk in (0, 1):
                    nodes.add((i + di, (k + dk) % TS))
        cen = sum((G.co[torso.grid[i][k]] for (i, k) in nodes), Vector()) / len(nodes)
        nav = sum((G.nrm[torso.grid[i][k]] for (i, k) in nodes), Vector()).normalized()
        pv = {}
        for (i, k) in nodes:
            gi_ = torso.grid[i][k]
            p = G.co[gi_] - G.shift
            if (i, k) in enodes:
                G.heat[gi_] = 1.0
                RIM_SMALL.append(G.co[gi_].copy())
                pv[(i, k)] = G.v(p - (G.nrm[gi_] * (0.22 if slit else 0.05)), 0.0, 0.45, "chest")
            else:
                dp = 1.25 + 0.5 * rnd(i * 31 + k, 19)
                q = p - nav * dp
                q = q.lerp(cen - G.shift - nav * dp, 0.25)
                pv[(i, k)] = G.v(q, 0.0, 1.0, "chest")
        ii = [i for i, k in nodes]
        kk_ = [((k - min(c[1] for c in cells) + TS // 2) % TS) for i, k in nodes]
        _ni = len(set(i for i, k in cells))
        _nk = max(len([1 for (i, k) in cells if i == i_]) for i_ in set(i for i, k in cells))
        if slit:
            _ni, _nk = 1, len(cells)
        G.island("pocket_" + bname, 0.72 * _nk, 0.66 * _ni, "B")
        i_lo, i_hi = min(ii), max(ii)
        kref = (min(((k + TS // 2) % TS) for i, k in nodes), max(((k + TS // 2) % TS) for i, k in nodes))
        for (i, k) in sorted(cells):
            k1 = (k + 1) % TS
            nds = [(i, k), (i, k1), (i + 1, k1), (i + 1, k)]
            uv = [("pocket_" + bname, (((kq + TS // 2) % TS) - kref[0]) / max(kref[1] - kref[0], 1),
                   (iq - i_lo) / max(i_hi - i_lo, 1)) for (iq, kq) in nds]
            G.f([pv[nd] for nd in nds], uv, "glow", toward=cen + nav * 6.0)
        if not slit:
            POCKET_L.append((cen + nav * 0.25, nav))
        log("breach", bname, "cells", len(cells), "at", tuple(round(c, 1) for c in cen))

    hverts = {}
    for (i, k) in hole:
        for di in (0, 1):
            for dk in (0, 1):
                hverts[(i + di, (k + dk) % TS)] = -1
    # depth of each node from the torn edge (breadth first)
    front = []
    for (i, k) in hverts:
        if not all(((i - 1 + di), (k - 1 + dk) % TS) in hole for di in (0, 1) for dk in (0, 1)):
            hverts[(i, k)] = 0
            front.append((i, k))
    while front:
        nxt = []
        for (i, k) in front:
            for nb in ((i + 1, k), (i - 1, k), (i, (k + 1) % TS), (i, (k - 1) % TS)):
                if nb in hverts and hverts[nb] < 0:
                    hverts[nb] = hverts[(i, k)] + 1
                    nxt.append(nb)
        front = nxt
    DEPTH = {0: 0.14, 1: 0.50, 2: 0.78, 3: 0.92}
    inner = {}
    furn_pts = []
    open_pts = []
    for (i, k), dpt in hverts.items():
        p = G.co[torso.grid[i][k]] - G.shift
        T = back_target(i)
        w = DEPTH.get(dpt, 0.97)
        if dpt >= 1:
            w += 0.07 * (rnd(i * 53 + k, 17) - 0.5)
        q = p.lerp(T, w)
        inner[(i, k)] = G.v(q, 0.0, {0: 0.0, 1: 0.55}.get(dpt, 1.0), "chest")
        if dpt >= 2:
            furn_pts.append(G.world(q))
        if dpt == 0:
            G.heat[torso.grid[i][k]] = 1.0
            open_pts.append(G.world(p))
    FURN = sum(furn_pts, Vector()) / len(furn_pts)        # deep centre
    OPEN = sum(open_pts, Vector()) / len(open_pts)        # centre of the opening
    FCEN = FURN.lerp(OPEN, 0.45)
    log("furnace centre", tuple(round(c, 2) for c in FCEN), "opening", tuple(round(c, 2) for c in OPEN))
    G.island("cavity", 12.0, 13.0, "B")
    G.island("wall", 12.0, 13.0, "B")
    G.island("rim", 9.0, 1.2, "B")
    nrim = 0
    for (i, k) in sorted(hole):
        k1 = (k + 1) % TS
        nodes = [(i, k), (i, k1), (i + 1, k1), (i + 1, k)]
        vs = [inner[nd] for nd in nodes]
        u0, u1 = (k - kmin) / (kmax + 1 - kmin), (k + 1 - kmin) / (kmax + 1 - kmin)
        v0, v1 = (i - imin) / (imax + 1 - imin), (i + 1 - imin) / (imax + 1 - imin)
        wall = False
        nm = "wall" if wall else "cavity"
        G.f(vs, [(nm, u0, v0), (nm, u1, v0), (nm, u1, v1), (nm, u0, v1)],
            "wall" if wall else "glow", toward=FCEN)
        edges = [((i, k), (i, k1), (i - 1, k)), ((i + 1, k), (i + 1, k1), (i + 1, k)),
                 ((i, k), (i + 1, k), (i, (k - 1) % TS)), ((i, k1), (i + 1, k1), (i, k1))]
        for a, b, nb in edges:
            if nb in hole:
                continue
            oa, ob = torso.grid[a[0]][a[1]], torso.grid[b[0]][b[1]]
            j = nrim % 6
            nrim += 1
            G.f([oa, ob, inner[b], inner[a]],
                [("rim", j / 6, 0.0), ((("rim", (j + 1) / 6, 0.0))), ("rim", (j + 1) / 6, 1.0), ("rim", j / 6, 1.0)],
                "rim", toward=FCEN)
            # here and there a strip of torn hide hangs from the edge
            if rnd(nrim, 41) < 0.10:
                pa, pb = G.co[oa] - G.shift, G.co[ob] - G.shift
                nn = (G.nrm[oa] + G.nrm[ob]).normalized()
                mid = (pa + pb) * 0.5
                inw = ((FCEN - G.shift) - mid)
                inw = (inw - inw.dot(nn) * nn).normalized()
                ln = 1.3 + 2.4 * rnd(nrim, 43)
                skew = (pb - pa) * (rnd(nrim, 47) - 0.5) * 0.9
                t1 = mid + inw * (0.2 * ln) + nn * (0.35 + 0.15 * ln) + Vector((0, 0, -0.55 * ln)) + skew
                t2 = t1 + inw * (0.1 * ln) + nn * 0.1 + Vector((0, 0, -0.45 * ln)) + skew * 0.6
                w_ = (pb - pa) * 0.22
                plate("flap", [pa, pb, t1 + w_, t1 - w_], [(0.0, 0.0), (1.0, 0.0), (0.7, 0.6), (0.3, 0.6)], "flap",
                      tex="B", heat=0.5)
                plate("flap", [t1 - w_, t1 + w_, t2], [(0.3, 0.6), (0.7, 0.6), (0.5, 1.0)], "flap", tex="B", heat=0.5)
    G.island("flap", 1.6, 2.0, "B")

    # two backbones stand in the fire, twisted round each other, never joined
    cl = []
    for i in range(imin + 1, imax + 1):
        deep = [G.co[inner[(i, k)]] - G.shift for (ii, k), dpt in hverts.items() if ii == i and dpt >= 2]
        if deep:
            cl.append(sum(deep, Vector()) / len(deep))
    opn = (OPEN - FURN).normalized()
    for which, (rad, ph, bone_r, dogv) in enumerate(((1.0, 0.0, 0.46, 1.0), (1.1, math.pi, 0.62, -1.0))):
        rs = []
        nq = 11
        for q in range(nq):
            t = q / (nq - 1)
            s_ = t * (len(cl) - 1)
            j = min(int(s_), len(cl) - 2)
            c = cl[j].lerp(cl[j + 1], s_ - j) + opn * 1.0
            th = ph + t * 2 * math.pi * 1.15
            c = c + Vector((1, 0, 0)) * (rad * math.cos(th)) + opn * (rad * 0.8 * math.sin(th))
            rr = bone_r * (1.0 + (0.38 if q % 2 == 0 else -0.12))
            rs.append(ring(c, rr, g="chest"))
        tube("fspine%d" % which, rs, 5, tex="B", zone="char", ref_u=(1, 0, 0), ref_v=(0, 1, 0), dog=dogv,
             grp="chest", cap0=True, cap1=True, iscale=1.0)

    # the heart of the furnace: a lumpy white-hot knot caught between the two spines
    hc = FURN.lerp(OPEN, 0.30) - G.shift
    heart = []
    for j, t in enumerate((-1.0, -0.6, 0.0, 0.55, 1.0)):
        rr = 2.0 * math.sqrt(max(1 - t * t, 0.0)) + 0.25
        heart.append(ring(hc + Vector((0.25 * math.sin(j * 2.1), 0.2 * math.cos(j * 1.7), 1.6 * t)),
                          rr * (1.0 + 0.2 * math.sin(j * 3.3)), rr * 0.9, rxn=rr * 1.1, g="chest"))
    tube("heart", heart, 8, tex="B", zone="core", cap0=True, cap1=True, dome0=0.6, dome1=0.6, grp="chest",
         iscale=0.7, sub=1)

    # --- the two ribcages ---
    def edge_ang(kl, side):
        """Angle of the gap's edge at level kl on the dog (+1) or lizard (-1) side."""
        best = None
        for (i, k) in hole:
            if abs((i + 0.5) / KS - kl) < 0.34:
                a0_ = (TA0 + 360.0 * k / TS) % 360.0
                a1_ = a0_ + 360.0 / TS
                if side > 0:
                    best = a0_ if best is None else min(best, a0_)
                else:
                    best = a1_ if best is None else max(best, a1_)
        if best is None:
            best = seam_c(kl) - 22 * side
        return best

    RIB_TIPS = {}

    def rib(name, kl0, kl1, a_from, a_to, w, th, lift, n=9, dogv=1.0, off0=-0.5, sag=0.0, blunt=False):
        rs = []
        p = None
        for j in range(n):
            t = j / (n - 1)
            a = lerp(a_from, a_to, t)
            kl = lerp(kl0, kl1, t)
            off = off0 + (0.7 - off0) * smooth(0.0, 0.3, t) + lift * t ** 1.9
            p, nrm = TS_(kl, a, off)
            p = p + Vector((0, 0, -sag * t * t))
            tp = 1.0 - 0.3 * t ** 2
            rs.append(ring(p, w * tp, th * tp, g="ribs_dog" if dogv > 0 else "ribs_liz"))
        RIB_TIPS[name] = p
        tube(name, rs, 6, tex="B", zone="bone", ref_u=(0, 0, 1), ref_v=(0, 1, 0), dog=dogv,
             cap1=True, dome1=0.25 if blunt else 1.6, iscale=1.0, smooth=True,
             cap_zone="ember" if blunt else None)

    # dog ribs: thin, many, even spacing, sloping down to the front, from the
    # right flank. Most are snapped short and splay out, as if the cage burst.
    DOGR = [  # reach (deg short of or past the middle of the gap), lift, sag
        (-24, 0.5, 0.0), (26, 2.4, 0.3), (-14, 1.2, 0.0), (-28, 3.0, 0.0), (32, 0.6, 0.0),
        (-18, 2.6, 0.4), (-30, 0.6, 0.0), (-24, 1.7, 0.2), (-22, 2.9, 0.5), (-12, 0.7, 0.0),
    ]
    for j, (over, lift, sag) in enumerate(DOGR):
        if j in (3, 6, 9):
            continue
        kl = 9.25 - j * 0.60
        e = edge_ang(kl, +1)
        full = over > 0
        rib("rib_d%d" % j, kl, kl - (0.62 if full else 0.3) - 0.1 * (j % 3), e - 15, seam_c(kl) + over,
            0.26, 0.2, lift, dogv=1.0, sag=sag, blunt=not full, n=9 if full else 6)
    # lizard ribs: fewer, broad, flat, wrong spacing, rising toward the middle;
    # the two that still reach across pass the hound's at the wrong angle and depth
    LIZR = [(-20, 1.6, 0.0), (-26, 0.2, 0.0), (-26, 2.4, 0.0), (-10, 1.3, 0.3),
            (28, 2.6, 0.6), (-22, 0.4, 0.0), (-16, 1.8, 0.0)]
    for j, (over, lift, sag) in enumerate(LIZR):
        if j == 5:
            continue
        kl = 9.1 - j * 0.86
        e = edge_ang(kl, -1)
        full = over > 0
        rib("rib_l%d" % j, kl, kl + [0.45, 0.25, 0.6, 0.3, 0.5, 0.2, 0.4][j] * (1.0 if full else 0.5), e + 15,
            seam_c(kl) - over, 0.34, 0.24, lift, dogv=-1.0, sag=sag, blunt=not full, n=9 if full else 6)

    # the hound's breastbone, snapped off, hanging by gristle in front of the fire
    ta, tb = RIB_TIPS["rib_d0"], RIB_TIPS["rib_d2"]
    top = TS_(8.2, seam_c(8.2) - 6, 1.9)[0]
    sbs = []
    for q in range(9):
        sbs.append(ring(top + Vector((0.1 * math.sin(q * 1.3), 0.03 * q, -0.6 * q)),
                        0.46 if q % 2 == 0 else 0.28, 0.34 if q % 2 == 0 else 0.22, g="ribs_dog"))
    tube("sternum", sbs, 6, tex="B", zone="bone", ref_u=(1, 0, 0), ref_v=(0, 1, 0), dog=1.0,
         cap0=True, cap1=True, dome0=0.6, dome1=1.2, iscale=1.0)
    for q, tp_ in enumerate((ta, tb)):
        tube("gristle", [ring(tp_, 0.13, g="ribs_dog"), ring(tp_.lerp(top, 0.5) + Vector((0, 0, -0.45)), 0.09, g="ribs_dog"),
                         ring(top + Vector((0, 0, 0.1)), 0.13, g="ribs_dog")],
             4, tex="B", zone="gum", ref_u=(1, 0, 0), ref_v=(0, 1, 0), grp="ribs_dog", island="gristle", sub=1)

    # steel staples the station put across the join; they grew with it
    def staple(kl, a_nom, span=7.0):
        s_ = kl * KS
        angs = [a_nom - 50 + 2.0 * q for q in range(51)]
        pts = [torso.local(s_, a)[0] for a in angs]
        Pw = np.array([tuple(G.world(p)) for p in pts], dtype=np.float32)
        dg = np.array([torso_dog(None, a % 360.0, s_) for a in angs], dtype=np.float32)
        hf = hide_field(Pw, dg)[0]
        best = None
        for q in range(len(angs) - 1):
            if hf[q] * hf[q + 1] <= 0:
                am = (angs[q] + angs[q + 1]) * 0.5
                if best is None or abs(am - a_nom) < abs(best - a_nom):
                    best = am
        if best is None:
            return
        pa, na, _ = torso.local(s_ + 0.4, best - span)
        pb, nb, _ = torso.local(s_ - 0.4, best + span)
        rs = [ring(pa - na * 0.6, 0.11, g="chest"), ring(pa + na * 0.2, 0.11, g="chest"),
              ring(pb + nb * 0.2, 0.11, g="chest"), ring(pb - nb * 0.6, 0.11, g="chest")]
        tube("chain", rs, 4, tex="B", zone="chain", ref_u=(0, 0, 1), ref_v=(0, 1, 0), grp="chest",
             island="chain", smooth=False)

    # (round 3: the steel staples are gone; the cord sutures carry the join by themselves)

    # ------------------------------------------------------------------
    # LEGS
    # ------------------------------------------------------------------
    # right: a hound's hind leg, digitigrade, starved. It only toes the ground:
    # the stifle falls inward, the hock is high, the heel pad never comes down.
    RLR = [
        ring((2.1, -2.4, 19.6), 2.0, 2.8, g="r_thigh"),
        ring((3.2, -1.0, 16.3), 1.7, 2.5, ryn=2.3, g="r_thigh"),
        ring((3.5, 2.7, 12.6), 1.1, 1.3, ryn=1.35, g="r_shin"),       # stifle, fallen inward
        ring((3.8, 1.5, 10.4), 0.85, 1.0, ryn=1.25, g="r_shin"),
        ring((4.5, -2.5, 7.4), 0.68, 0.75, ryn=1.35, g="r_hock"),     # point of the hock
        ring((4.4, -1.9, 5.6), 0.56, 0.6, ryn=0.66, g="r_hock"),
        ring((4.15, -0.5, 3.4), 0.56, 0.6, g="r_hock"),
        ring((3.9, 0.75, 1.95), 1.22, 0.78, g="r_foot", sq=2.4),      # the ball of the paw, spread wide
    ]
    RL = loft(RLR, 1, a0=270)

    def RLP(s, a, off=0.0):
        return RL.local(s * 2, a, off)[0]

    RLF = [B(RLP(2, 90), r=1.0, amt=0.42),                                        # kneecap
           B(RLP(0.3, 5), r=1.4, amt=0.5),                                        # trochanter
           B(RLP(0.8, 350), RLP(1.6, 350), r=1.6, amt=-0.42),                     # wasted thigh
           B(RLP(0.8, 190), RLP(1.6, 190), r=1.5, amt=-0.3),
           B(RLP(4, 270), r=0.8, amt=0.35, sharp=True)]                           # point of hock
    RLF += ridge([RLP(2.2, 90), RLP(3.4, 90)], r=0.55, amt=0.18, sharp=True)      # shin crest
    RLF += ridge([RLP(2.9, 270), RLP(3.5, 270), RLP(4.0, 270)], r=0.55, amt=0.32, sharp=True)   # hamstring cord
    RLF += [B(RLP(3.3, 330), RLP(3.9, 325), r=0.7, amt=-0.3), B(RLP(3.3, 210), RLP(3.9, 215), r=0.7, amt=-0.3)]
    rleg = tube("leg_dog", RLR, 14, tex="B", a0=270, dog=0.72, sub=1, cap1=True, dome1=0.4, field=RLF,
                charts=[("leg_dog_hi", 0, 4, 0, 14), ("leg_dog_lo", 4, 14, 0, 14)])
    # the paw: four toes, splayed because the foot is weak, each arched at the
    # knuckle and standing on its pad; the nails long and unworn. The big pad
    # behind them never reaches the ground. A dewclaw on the inside of the hock.
    for j, (ang, dx, ln) in enumerate(((-46, -0.8, 1.6), (-22, -0.28, 1.95), (0, 0.28, 1.95), (24, 0.8, 1.6))):
        d = Vector((math.sin(ang * D2R), math.cos(ang * D2R), 0))
        b = Vector((3.9 + dx, 1.05, 1.72))
        js = [b, b + d * (ln * 0.42) + Vector((0, 0, -0.2)), b + d * (ln * 0.8) + Vector((0, 0, -1.12)),
              b + d * ln + Vector((0, 0, -1.2))]
        digit2("toe_dog%d" % j, js, [0.44, 0.42, 0.40, 0.31], "r_toes", 0.72, up=(0, 0, 1), sides=10, flat=0.92, pad=0.3,
               knuckle=1.08, waist=0.94,
               claw_len=1.0, claw_r=0.21, claw_curl=0.7, claw_pitch=4.0, claw_dog=1.0, claw_sides=5)
    b = Vector((3.72, -0.95, 4.1))
    digit2("toe_dog4", [b, b + Vector((-0.3, 0.2, -0.5)), b + Vector((-0.38, 0.38, -0.95))], [0.27, 0.25, 0.2],
           "r_hock", 0.72, up=(-0.7, 0.7, 0.2), sides=5, pad=0.2, claw_len=0.55, claw_r=0.14, claw_curl=0.9, claw_pitch=10.0,
           claw_dog=1.0, claw_sides=4)
    _c = Vector((3.9, 0.5, 1.2))
    tube("pad_dog", [ring(_c + Vector((0, 0.1, 0.3)), 0.72, 0.6, g="r_foot"), ring(_c, 0.82, 0.68, g="r_foot"),
                     ring(_c + Vector((0, -0.05, -0.28)), 0.6, 0.48, g="r_foot")], 8, tex="A", zone="pad", ref_u=(1, 0, 0),
         ref_v=(0, 1, 0), dog=1.0, grp="r_foot", cap1=True, dome1=0.5, island="pad_dog")

    # left: a lizard's leg, thigh out sideways, knee high, foot splayed. It is the
    # prop the whole thing leans away from.
    LLR = [
        ring((-3.2, -1.9, 16.9), 3.0, 2.8, g="l_thigh"),
        ring((-6.6, -0.9, 16.0), 2.6, 2.4, g="l_thigh"),
        ring((-10.1, 0.6, 13.9), 1.9, 1.8, g="l_shin"),       # knee, thrown out to the side
        ring((-10.6, 0.5, 11.4), 1.85, 1.7, g="l_shin"),
        ring((-9.9, 0.1, 6.2), 1.25, 1.2, g="l_shin"),
        ring((-9.15, -0.25, 2.3), 1.3, 1.25, rxn=1.25, g="l_foot"),          # ankle, over the heel
        ring((-9.4, 0.5, 1.0), 2.2, 1.75, rxn=1.5, g="l_foot", sq=2.4),      # the foot spreads
        ring((-9.4, 0.5, 0.36), 2.35, 1.85, rxn=1.6, g="l_foot", sq=2.6),    # the sole: plantigrade, flat on the ground
    ]
    LLo = loft(LLR, 1, ref_u=(0, 1, 0), ref_v=(1, 0, -1), a0=0)

    def LLP(s, a, off=0.0):
        return LLo.local(s * 2, a, off)[0]

    LLF = [B(LLP(2.0, 270), r=1.5, amt=0.55),                            # knee
           B(LLP(3.0, 180), LLP(3.9, 180), r=1.6, amt=0.55),             # calf
           B(LLP(0.8, 180), LLP(1.6, 180), r=2.0, amt=0.5),              # tail-root muscle on the thigh
           B(LLP(4.6, 180), r=0.8, amt=0.3),                             # heel
           B(LLP(1.3, 90), r=1.6, amt=0.45, dir=(0, 0, -1))]             # loose hide under the thigh
    lleg = tube("leg_liz", LLR, 14, tex="B", a0=0, ref_u=(0, 1, 0), ref_v=(1, 0, -1), dog=-0.72, sub=1, cap1=True,
                dome1=0.1, field=LLF, charts=[("leg_liz_hi", 0, 4, 0, 14), ("leg_liz_lo", 4, 14, 0, 14)])
    # five toes splayed from the front and the outside of the sole, the fourth the
    # longest, the fifth set back and turned out, as a monitor's are; each knuckle
    # is a loop, each toe ends in a pad and a hooked claw with its point in the ground
    LFC = Vector((-9.4, 0.5, 0.0))
    for j, (ang, ln, rb) in enumerate(((-14, 2.5, 1.5), (13, 3.3, 1.75), (40, 3.9, 1.8), (68, 4.2, 1.7), (124, 2.9, 1.35))):
        d = Vector((-math.sin(ang * D2R), math.cos(ang * D2R), 0))
        b = LFC + d * rb + Vector((0, 0, 0.74))
        js = [b, b + d * (ln * 0.36) + Vector((0, 0, 0.22)), b + d * (ln * 0.70) + Vector((0, 0, -0.08)),
              b + d * ln + Vector((0, 0, -0.2))]
        digit2("toe_liz%d" % j, js, [0.64, 0.56, 0.5, 0.42], "l_toes", -0.72, up=(0, 0, 1), sides=10, flat=0.8, pad=0.22,
               claw_len=1.5, claw_r=0.31, claw_curl=1.1, claw_pitch=-6.0)

    # ------------------------------------------------------------------
    # ARMS
    # ------------------------------------------------------------------
    # right: a hound's foreleg hanging dead from a dropped shoulder. The paw is
    # knuckled over, the way a dog's goes when the nerve is gone.
    RAR = [
        ring((5.0, 4.4, 30.0), 1.8, 2.0, g="r_upperarm"),
        ring((6.2, 3.5, 27.4), 1.3, 1.6, ryn=1.7, g="r_upperarm"),
        ring((7.0, 2.0, 23.4), 0.9, 1.05, ryn=1.6, g="r_forearm"),    # elbow, point of elbow back
        ring((7.2, 2.7, 21.8), 0.85, 1.0, g="r_forearm"),
        ring((7.5, 3.9, 18.6), 0.62, 0.68, g="r_forearm"),
        ring((7.7, 4.7, 15.4), 0.82, 0.88, g="r_hand"),               # knobby carpus
        ring((7.75, 4.5, 14.0), 0.56, 0.6, g="r_hand"),
        ring((7.8, 3.8, 12.9), 0.9, 0.62, g="r_hand"),
    ]
    RA = loft(RAR, 1, a0=270)

    def RAP(s, a, off=0.0):
        return RA.local(s * 2, a, off)[0]

    RAF = [B(RAP(2, 270), r=0.8, amt=0.35, sharp=True),                           # point of elbow
           B(RAP(0.7, 0), RAP(1.5, 0), r=1.3, amt=-0.35),                         # wasted upper arm
           B(RAP(5, 270), r=0.6, amt=0.3)]                                        # pisiform
    RAF += ridge([RAP(2.3, 90), RAP(4.6, 90)], r=0.45, amt=0.12, sharp=True)      # radius under the skin
    rarm = tube("arm_dog", RAR, 12, tex="B", a0=270, dog=0.72, sub=1, cap1=True, dome1=0.4, field=RAF,
                charts=[("arm_dog_hi", 0, 4, 0, 12), ("arm_dog_lo", 4, 14, 0, 12)])
    # the paw is knuckled over: the toes hang curled, pads to the rear, the nails
    # overgrown because it has not borne weight in years
    for j, dx in enumerate((-0.72, -0.25, 0.25, 0.72)):
        b = Vector((7.8 + dx, 3.62, 12.85))
        ln = 1.9 if abs(dx) > 0.5 else 2.15
        d1 = Vector((dx * 0.2, -0.42, -1.0)).normalized()
        d2 = Vector((dx * 0.26, -0.8, -0.8)).normalized()
        d3 = Vector((dx * 0.26, -1.0, -0.25)).normalized()
        j1 = b + d1 * (ln * 0.4)
        j2 = j1 + d2 * (ln * 0.34)
        j3 = j2 + d3 * (ln * 0.24)
        digit2("finger_dog%d" % j, [b, j1, j2, j3], [0.43, 0.42, 0.38, 0.31], "r_fingers", 0.72, up=(0, 0.75, -0.65),
               sides=6, pad=0.3, claw_len=0.85, claw_r=0.19, claw_curl=0.7, claw_pitch=10.0, claw_dog=1.0, claw_sides=5)
    # dewclaw on the inside of the wrist, and the pad behind it
    b = Vector((7.2, 4.35, 14.25))
    digit2("finger_dog4", [b, b + Vector((-0.28, 0.1, -0.5)), b + Vector((-0.34, 0.0, -0.95))], [0.26, 0.24, 0.19],
           "r_hand", 0.72, up=(-0.6, 0.8, 0.0), sides=5, pad=0.2, claw_len=0.5, claw_r=0.13, claw_curl=0.9, claw_pitch=10.0,
           claw_dog=1.0, claw_sides=4)
    _c = Vector((7.8, 3.3, 13.35))
    tube("fpad_dog", [ring(_c + Vector((0, 0.25, 0)), 0.62, 0.5, g="r_hand"), ring(_c, 0.7, 0.56, g="r_hand"),
                       ring(_c + Vector((0, -0.24, 0)), 0.5, 0.4, g="r_hand")], 8, tex="A", zone="pad", ref_u=(1, 0, 0),
         ref_v=(0, 0, 1), dog=1.0, grp="r_hand", cap1=True, dome1=0.5, island="fpad_dog")

    # left: the lizard's arm, too long, elbow thrown out, the hand hanging into
    # the gap between the legs with the knuckles near the ground
    LAR = [
        ring((-5.0, 6.0, 32.8), 2.6, 2.6, g="l_upperarm"),
        ring((-7.4, 4.6, 29.4), 2.1, 2.2, g="l_upperarm"),
        ring((-8.9, 2.6, 24.6), 1.45, 1.6, g="l_forearm"),    # elbow
        ring((-8.8, 3.7, 22.4), 1.65, 1.75, g="l_forearm"),
        ring((-7.8, 6.2, 17.6), 1.25, 1.3, g="l_forearm"),
        ring((-6.5, 7.7, 13.0), 0.95, 0.95, g="l_hand"),      # wrist
        ring((-6.0, 8.3, 10.9), 1.7, 0.72, g="l_hand", sq=2.6),     # flat palm
    ]
    LA = loft(LAR, 1, a0=270)

    def LAP(s, a, off=0.0):
        return LA.local(s * 2, a, off)[0]

    LAF = [B(LAP(0.5, 180), LAP(1.2, 180), r=2.0, amt=0.5),                       # shoulder muscle
           B(LAP(2, 225), r=1.1, amt=0.5, sharp=True),                            # elbow
           B(LAP(2.7, 150), LAP(3.6, 150), r=1.3, amt=0.4),                       # forearm belly
           B(LAP(1.2, 300), LAP(1.8, 300), r=1.3, amt=0.35),
           B(LAP(5, 180), r=0.7, amt=0.3)]                                        # wrist bone
    larm = tube("arm_liz", LAR, 12, tex="B", a0=270, dog=-0.72, sub=1, cap1=True, dome1=0.3, field=LAF,
                charts=[("arm_liz_hi", 0, 4, 0, 12), ("arm_liz_lo", 4, 12, 0, 12)])
    # the hand hangs palm to the body, half closed: four fingers and a thumb, every
    # knuckle a loop, the claws hooked back toward the palm
    fingers = [((-1.25, 0.0), (-0.24, 0.1, -1.0), 2.8), ((-0.45, 0.15), (-0.08, 0.16, -1.0), 3.5),
               ((0.4, 0.15), (0.07, 0.18, -1.0), 3.3), ((1.15, 0.0), (0.22, 0.12, -1.0), 2.6)]
    for j, ((ox, oy), dd, ln) in enumerate(fingers):
        b = Vector((-6.0 + ox, 8.4 + oy, 11.05))
        d = Vector(dd).normalized()
        d2 = (d + Vector((0, -0.34 - 0.06 * j, 0))).normalized()
        d3 = (d + Vector((0, -0.85 - 0.1 * j, 0))).normalized()
        j1 = b + d * (ln * 0.36)
        j2 = j1 + d2 * (ln * 0.34)
        j3 = j2 + d3 * (ln * 0.30)
        digit2("finger_liz%d" % j, [b, j1, j2, j3], [0.56, 0.53, 0.46, 0.37], "l_fingers", -0.72, up=(0, 1, 0.1),
               sides=8, pad=0.22, claw_len=1.45, claw_r=0.3, claw_curl=1.1, claw_pitch=0.0)
    b = Vector((-4.75, 8.15, 11.6))
    digit2("finger_liz4", [b, b + Vector((0.55, 0.35, -0.85)), b + Vector((0.85, 0.2, -1.75)), b + Vector((0.9, -0.2, -2.4))],
           [0.5, 0.47, 0.4, 0.33], "l_fingers", -0.72, up=(0.3, 1, 0.1), sides=8, pad=0.22, claw_len=1.2, claw_r=0.27,
           claw_curl=0.75, claw_pitch=8.0)

    # ------------------------------------------------------------------
    # TAIL: a thin dog's tail, broken at a kink, clamped down between the legs
    # ------------------------------------------------------------------
    DOG_TAIL = True      # the art brief says "no tail"; set False to dock it to a stump
    # it is tucked hard against the back of the hound's leg, so from the front it
    # hides behind that leg; from the side and from behind it is a beaten dog's tail
    tail_rings = [
        ring((0.2, -5.4, 17.2), 1.0, g="tail1"),
        ring((1.0, -6.3, 15.6), 0.72, g="tail1"),
        ring((2.2, -6.2, 13.6), 0.55, g="tail1"),
        ring((3.2, -5.3, 12.1), 0.44, g="tail2"),
        ring((3.9, -5.6, 11.1), 0.52, g="tail2"),    # the break: a knot of callus
        ring((4.6, -4.5, 9.9), 0.3, g="tail3"),
        ring((4.9, -3.8, 8.7), 0.2, g="tail3"),
        ring((5.0, -3.4, 7.9), 0.12, g="tail3"),
    ]
    tube("tail", tail_rings if DOG_TAIL else tail_rings[:2], 6, a0=90, ref_u=(1, 0, 0), ref_v=(0, 1, 1), dog=0.6,
         sub=1, cap1=True, dome1=1.0)

    # ------------------------------------------------------------------
    # the lizard's own head never made it into the shared skull. Its neck still
    # comes out of the left shoulder, arcs over and lets the skull hang, jawless.
    # ------------------------------------------------------------------
    # The dead head is modelled as a monitor's: a long flat wedge of a skull with a
    # table on top, brow ridges, orbits, a cheek bar, nostrils well back from the
    # tip, an ear hole behind the jaw corner. The lower jaw is gone (the hound's head
    # wears it), which leaves the palate bare, the two quadrates hanging at the back
    # corners with nothing on them, a stump of gullet and tatters of throat skin.
    # dead-head space: origin at the occiput, +Y down the snout, +Z dorsal.
    DH_ROLL = 35.0       # the skull is turned on its neck: from in front you see it three-quarter
    HR0 = TP(10.3, 210, -1.6)
    NOFF = [(0.0, 0.0, 0.0), (-1.7, 0.5, 1.2), (-3.6, 1.2, 1.5), (-5.5, 2.0, 0.9), (-6.95, 2.72, -0.25),
            (-7.72, 3.2, -1.5)]
    NRAD = [(3.0, 3.0), (1.9, 2.0), (1.22, 1.3), (1.0, 1.12), (0.92, 1.05), (0.9, 1.0)]
    DH_O = HR0 + Vector((-8.0, 3.42, -2.45))
    DH_Y = Vector((-0.20, 0.13, -1.0)).normalized()
    _u = Vector((-math.sin(DH_ROLL * D2R), math.cos(DH_ROLL * D2R), 0.0))
    DH_Z = (_u - _u.dot(DH_Y) * DH_Y).normalized()
    DH_X = DH_Y.cross(DH_Z)

    def dh(p):
        """Dead-head space to design space."""
        return DH_O + DH_X * p[0] + DH_Y * p[1] + DH_Z * p[2]

    # y, half width, height above the centre line (dorsal), depth below it (palate), squareness, centre z
    DSK = [(0.0, 1.70, 1.30, 0.80, 2.4, 0.0),       # occiput
           (0.85, 2.36, 1.52, 0.60, 2.9, 0.0),      # jaw corners: the widest part
           (1.9, 2.32, 1.60, 0.50, 2.9, 0.0),       # behind the orbits
           (2.9, 2.16, 1.62, 0.46, 2.8, 0.0),       # orbits, under the brow
           (3.9, 1.84, 1.26, 0.44, 2.7, -0.06),     # in front of the orbits the skull steps down
           (5.1, 1.50, 0.98, 0.40, 2.6, -0.14),     # the long snout
           (6.3, 1.26, 0.86, 0.36, 2.5, -0.18),
           (7.2, 1.12, 0.80, 0.36, 2.4, -0.18),     # it swells a little at the end
           (7.8, 0.70, 0.50, 0.28, 2.1, -0.2)]
    NNK = len(NOFF)
    HUR = [ring(HR0 + Vector(o_), r_[0], r_[1], g="chest" if j_ == 0 else "deadhead")
           for j_, (o_, r_) in enumerate(zip(NOFF, NRAD))]
    HUR += [ring(dh((0.0, y_, zc_)), up_, hw_, rxn=dn_, g="deadhead", sq=sq_) for (y_, hw_, up_, dn_, sq_, zc_) in DSK]
    DSK_Y = [d_[0] for d_ in DSK]
    HN = 24
    HLo = loft(HUR, 1, ref_u=tuple(DH_Z), ref_v=tuple(DH_X), a0=180)

    def dh_s(y):
        """Ring index (key rings) of a point y metres down the skull."""
        y = clamp(y, DSK_Y[0], DSK_Y[-1])
        for j_ in range(len(DSK_Y) - 1):
            if y <= DSK_Y[j_ + 1]:
                return NNK + j_ + (y - DSK_Y[j_]) / (DSK_Y[j_ + 1] - DSK_Y[j_])
        return NNK + len(DSK_Y) - 1.0

    def HLP(s, a, off=0.0):
        return HLo.local(s * 2, a, off)[0]

    def DHP(y, a, off=0.0):
        return HLo.local(dh_s(y) * 2, a, off)[0]

    def ang_to(part, s2, dirv):
        """The angle round a part at ring s2 that faces most nearly along dirv."""
        best, ba = -9.0, 0.0
        for a_ in range(0, 360, 10):
            p_, n_, c_ = part.local(s2, a_, raw=True)
            d_ = n_.dot(Vector(dirv))
            if d_ > best:
                best, ba = d_, a_
        return ba

    def hump_zone(i, k, amid, rings):
        return "mouth" if (i >= 2 * NNK + 1 and 108 < amid < 252) else None

    HUF = []
    for sgn in (1, -1):
        # the brow: a hard ridge over each orbit, the highest line of the skull
        HUF += ridge([DHP(2.0, sgn * 46), DHP(2.85, sgn * 38), DHP(3.75, sgn * 32)], r=0.7, amt=0.72, sharp=True, k=1.2)
        HUF.append(B(DHP(2.9, sgn * 64), r=1.05, amt=-1.15))                      # the orbit
        HUF.append(B(DHP(2.9, sgn * 64), r=0.55, amt=-0.3))
        # the bar behind the orbit, and the arch from it back along the edge of the table
        HUF += ridge([DHP(2.0, sgn * 46), DHP(1.95, sgn * 70), DHP(2.1, sgn * 88)], r=0.45, amt=0.4, sharp=True)
        HUF += ridge([DHP(0.15, sgn * 36), DHP(1.1, sgn * 38), DHP(2.0, sgn * 46)], r=0.5, amt=0.36, sharp=True)
        HUF.append(B(DHP(1.05, sgn * 64), r=0.95, amt=-0.95))                      # the jaw muscle is gone: a pit behind the eye
        # the cheek bar and the edge of the upper jaw: one hard line from the jaw corner to the snout
        HUF += ridge([DHP(0.7, sgn * 86), DHP(2.4, sgn * 87), DHP(4.2, sgn * 86), DHP(6.0, sgn * 84), DHP(7.6, sgn * 80)],
                     r=0.45, amt=0.26, sharp=True)
        HUF.append(B(DHP(0.75, sgn * 96), r=0.75, amt=0.42))                      # the knob the jaw hung from
        # the snout: a flat top between two soft edges, hollow sides
        HUF += ridge([DHP(3.75, sgn * 32), DHP(5.1, sgn * 36), DHP(6.3, sgn * 40)], r=0.5, amt=0.2)
        HUF.append(B(DHP(4.5, sgn * 64), DHP(5.7, sgn * 64), r=0.7, amt=-0.28))
        HUF.append(B(DHP(6.45, sgn * 52), r=0.38, amt=-0.3))                      # nostril
        HUF.append(B(DHP(6.3, sgn * 30), r=0.45, amt=0.16))
        HUF.append(B(DHP(0.25, sgn * 76), r=0.52, amt=-0.3))                      # the ear hole
    HUF += ridge([DHP(0.4, 0), DHP(1.4, 0), DHP(2.4, 0)], r=0.7, amt=-0.14)       # the table dips along the middle
    HUF.append(B(DHP(0.0, 0), r=0.8, amt=0.22, sharp=True))                       # the crest at the back
    HUF += ridge([DHP(1.2, 180), DHP(3.4, 180), DHP(5.6, 180)], r=1.1, amt=-0.3)  # the vault of the palate
    # the wasted neck: bones through the skin on top, slack skin hanging underneath
    for q in range(7):
        s_ = 1.2 + q * 0.62
        HUF.append(B(HLP(s_, ang_to(HLo, s_ * 2, (0, 0, 1))), r=0.55, amt=0.26, sharp=True))
    _dn = [HLP(s_, ang_to(HLo, s_ * 2, (0, 0, -1))) for s_ in (2.3, 3.1, 3.9, 4.6)]
    HUF += ridge(_dn, r=0.75, amt=0.6, dir=(0, 0, -1))
    HUF += ridge([p_ + Vector((0, 0, -0.5)) for p_ in _dn[1:]], r=0.4, amt=0.35, dir=(0, 0, -1), sharp=True)
    # the station tied the dead neck off with wire so that it would drop. It did
    # not drop. The flesh has swollen over the wire on the living side.
    LIG_S = 1.75
    _lp = [HLP(LIG_S, a_) for a_ in range(0, 361, 40)]
    HUF += ridge(_lp, r=0.5, amt=-0.3)
    HUF += ridge([HLP(LIG_S - 0.32, a_) for a_ in range(0, 361, 40)], r=0.55, amt=0.28)
    hump = tube("hump", HUR, HN, tex="C", a0=180, ref_u=tuple(DH_Z), ref_v=tuple(DH_X), dog=-0.85, sub=1,
                cap1=True, dome1=0.7, zone_fn=hump_zone, field=HUF,
                charts=[("hump_n", 0, 2 * NNK, 0, HN), ("hump_s", 2 * NNK, 2 * (len(HUR) - 1), 0, HN)])
    lig = [hump.local(LIG_S * 2, a_, -0.04)[0] for a_ in range(0, 361, 30)]
    tube("ligature", [ring(p_, 0.085, g="deadhead") for p_ in lig], 4, tex="B", zone="chain",
         ref_u=(0, 0, 1), ref_v=(0, 1, 0), grp="deadhead", island="chain", smooth=False)
    _kp = hump.local(LIG_S * 2, 20, 0.0)[0]
    tube("ligknot", [ring(_kp, 0.11, g="deadhead"), ring(_kp + Vector((-0.25, 0.3, 0.35)), 0.1, g="deadhead"),
                     ring(_kp + Vector((-0.2, 0.75, 0.3)), 0.07, g="deadhead")], 4, tex="B", zone="chain",
         ref_u=(0, 0, 1), ref_v=(1, 0, 0), grp="deadhead", island="chain", smooth=False, cap1=True)
    JUNC = G.world(hump.local(LIG_S * 2, 0, 0.0)[2])

    def DHS(y, a, off=0.0):
        """Point, outward ray on the sculpted dead skull."""
        p_, n_, c_ = hump.local(dh_s(y) * 2, a, off)
        return p_, n_

    # the eyes are still in it: shrunk back into the orbits under a lid that never closed
    DEAD_EYES = []
    for sgn in (1, -1):
        p_, n_ = DHS(2.9, sgn * 64)
        ru_ = (DH_Y - n_ * n_.dot(DH_Y)).normalized()
        rs = [ring(p_ - n_ * 0.16, 0.66, 0.55, g="deadhead"), ring(p_ + n_ * 0.06, 0.58, 0.48, g="deadhead"),
              ring(p_ + n_ * 0.2, 0.36, 0.3, g="deadhead")]
        tube("eye_dead", rs, 8, tex="B", zone="eye_dead", ref_u=ru_, ref_v=n_.cross(ru_), grp="deadhead",
             cap1=True, dome1=0.2, iscale=2.4, island="eye_dead%d" % (0 if sgn > 0 else 1))
        DEAD_EYES.append([G.world(p_ + n_ * 0.06), G.wdir(n_), G.wdir(ru_)])
    # its upper teeth: a monitor's, small and curved back, half of them gone
    for sgn in (1, -1):
        for j in range(11):
            if rnd(j, 61 + sgn) < 0.3:
                continue
            yv = 1.8 + j * 0.55 + 0.12 * (rnd(j, 63 + sgn) - 0.5)
            p_, n_ = DHS(yv, sgn * 101)
            ln = 0.30 + 0.24 * rnd(j, 65 + sgn)
            cone("dtooth", p_ + DH_Z * 0.08, p_ - DH_Z * ln - DH_Y * (0.35 * ln) + n_ * 0.03, 0.11, 4, "tooth",
                 tex="C", dog=-1.0, grp="deadhead")
    # what the missing jaw leaves: the two quadrates, each a bare peg of bone with
    # a strand of dried ligament; the stump of the gullet; tatters of throat skin
    G.island("dtat", 1.2, 2.4, "C")
    for sgn in (1, -1):
        p_, n_ = DHS(0.72, sgn * 100)
        q0 = p_ + DH_Z * 0.15
        q1 = p_ - DH_Z * 0.55 - DH_Y * 0.12 + DH_X * (sgn * 0.05)
        q2 = p_ - DH_Z * 0.98 - DH_Y * 0.05 + DH_X * (sgn * 0.02)
        tube("dquad", [ring(q0, 0.36, 0.3, g="deadhead"), ring(q1, 0.24, 0.2, g="deadhead"),
                       ring(q2, 0.31, 0.24, g="deadhead")], 6, tex="C", zone="bone", ref_u=tuple(DH_X),
             ref_v=tuple(DH_Y), dog=-1.0, grp="deadhead", cap1=True, dome1=0.7, island="dquad", cap_island=False)
        l0 = q2 + DH_X * (sgn * 0.1)
        tube("dlig", [ring(l0, 0.07, g="deadhead"), ring(l0 + Vector((sgn * 0.05, 0.03, -0.5)), 0.045, g="deadhead"),
                      ring(l0 + Vector((sgn * 0.02, 0.05, -1.1 - 0.3 * (sgn > 0))), 0.06, g="deadhead")], 4, tex="C",
             zone="dried", ref_u=(1, 0, 0), ref_v=(0, 1, 0), grp="deadhead", cap1=True, dome1=1.0, island="dlig")
        # a tatter of the skin that ran from the lip to the lost jaw
        t0, t1 = DHS(0.95, sgn * 98)[0], DHS(1.6, sgn * 98)[0]
        ln = 1.9 if sgn < 0 else 1.3
        m0 = t0 + Vector((0.0, 0.0, -0.55 * ln)) - DH_Z * 0.3
        m1 = t1 + Vector((0.0, 0.0, -0.45 * ln)) - DH_Z * 0.3 - DH_Y * 0.1
        plate("dtat", [t0, t1, m1, m0], [(0.0, 1.0), (1.0, 1.0), (0.75, 0.45), (0.2, 0.4)],
              "dried", tex="C", grp="deadhead", dog=-1.0, back=0.04)
        plate("dtat", [m0, m1, m0.lerp(m1, 0.4) + Vector((0.05 * sgn, 0.0, -0.5 * ln))],
              [(0.2, 0.4), (0.75, 0.45), (0.45, 0.0)], "dried", tex="C", grp="deadhead", dog=-1.0, back=0.04)
    # the root of the tongue and the gullet: one shrivelled rope
    g0 = DHS(0.3, 180)[0] + DH_Z * 0.2
    gs = [g0, g0 - DH_Z * 0.45 + DH_Y * 0.1, g0 - DH_Z * 0.6 + Vector((0.08, 0.0, -0.8)),
          g0 - DH_Z * 0.55 + Vector((0.0, 0.06, -1.6)), g0 - DH_Z * 0.6 + Vector((0.1, 0.0, -2.3))]
    tube("dgul", [ring(p_, r_, r_ * 0.7, g="deadhead") for p_, r_ in zip(gs, (0.34, 0.2, 0.15, 0.1, 0.05))], 5, tex="C",
         zone="dried", ref_u=tuple(DH_X), ref_v=tuple(DH_Y), dog=-1.0, grp="deadhead", cap1=True, dome1=1.0,
         island="dgul", sub=0)

    # ------------------------------------------------------------------
    # NECK and COLLAR. The neck does not lift the head: it goes forward and
    # toward the dog side and lets it hang below the line of the back.
    # ------------------------------------------------------------------
    # how the head is carried (the head itself is built further down)
    HEAD_YAW, HEAD_PITCH, HEAD_ROLL = -42.0, -31.0, -28.0
    HEAD_AT = Vector((7.4, 8.6, 31.8))
    _yf = os.path.join(HERE, "work", "pose.txt")       # "yaw pitch roll [dx dy dz]": for testing head carriage as cutouts
    if os.path.exists(_yf):
        _pv = [float(x_) for x_ in open(_yf).read().split()]
        HEAD_YAW, HEAD_PITCH, HEAD_ROLL = _pv[0:3]
        if len(_pv) >= 6:
            HEAD_AT = HEAD_AT + Vector(_pv[3:6])
    _n0, _n1 = Vector((2.8, 6.6, 32.8)), HEAD_AT + Vector((0.1, 0.3, -0.4))
    _nc = _n0.lerp(_n1, 0.5) + Vector((0.4, 1.1, 2.1))
    NK = [(_n0 * (1 - t_) ** 2 + _nc * (2 * t_ * (1 - t_)) + _n1 * t_ ** 2) for t_ in (0.0, 0.3, 0.54, 0.78, 1.0)]
    NKR = [
        ring(NK[0], 2.7, 2.7, g="neck"),
        ring(NK[1], 2.75, 2.75, g="neck"),      # flesh swollen behind the collar
        ring(NK[2], 2.15, 2.15, g="neck"),    # under the collar
        ring(NK[3], 2.6, 2.5, g="neck"),      # swollen in front of it
        ring(NK[4], 2.0, 1.85, g="neck"),
    ]
    NL = loft(NKR, 1, ref_u=(1, 0, 0), ref_v=(0, -0.6, 1), a0=270)
    NKF = ridge([NL.local(0.5, 90)[0], NL.local(3.0, 90)[0]], r=0.9, amt=0.35, sharp=True)     # nape
    NKF += ridge([NL.local(0.5, 270)[0], NL.local(3.0, 270)[0]], r=0.8, amt=0.3)               # windpipe
    NKF += [B(NL.local(1.5, 215)[0], r=1.2, amt=-0.3), B(NL.local(1.5, 325)[0], r=1.2, amt=-0.3)]
    neck = tube("neck", NKR, 14, tex="A", a0=270, ref_u=(1, 0, 0), ref_v=(0, -0.6, 1), sub=1, field=NKF,
                dog=lambda pw, ang, i: clamp(0.2 + 0.8 * math.cos((ang - 20.0) * D2R), -1.0, 1.0))
    cdir = (NK[3] - NK[1]).normalized()
    tube("collar", [ring(NK[2] + cdir * o, r, g="neck") for o, r in
                    ((-0.66, 2.1), (-0.56, 2.5), (0.56, 2.5), (0.66, 2.1))],
         14, tex="A", zone="steel", a0=270, ref_u=(1, 0, 0), ref_v=(0, -0.6, 1), grp="neck", iscale=1.3)
    # broken chain hanging straight down from the collar
    cb = NK[2] + Vector((-0.2, 0.6, -2.5))
    for j in range(3):
        cz = cb + Vector((0.05 * j, 0.04 * j, -0.6 - 1.3 * j))
        side = Vector((1, 0, 0)) if j % 2 == 0 else Vector((0, 1, 0))
        nrm = Vector((0, 1, 0)) if j % 2 == 0 else Vector((1, 0, 0))
        n_end = 9 if j < 2 else 6           # the last link is snapped open
        rs = [ring(cz + Vector((0, 0, 0.9)) * math.cos(th * D2R) + side * (0.55 * math.sin(th * D2R)),
                   0.18, g="neck") for th in [45.0 * q for q in range(n_end)]]
        tube("chain", [dict(r_, g="chain") for r_ in rs], 4, tex="B", zone="chain", ref_u=nrm, ref_v=(0, 0, 1), grp="chain", island="chain",
             smooth=False, cap0=(j == 2), cap1=(j == 2))

    # ------------------------------------------------------------------
    # HEAD: a hound's skull on top, a lizard's jaw below that does not fit.
    # head space: origin at the back of the skull, +Y down the muzzle, +Z up.
    # The head hangs: pitched down, turned away from the dead one, rolled over
    # toward the side the heavy jaw drags on.
    # ------------------------------------------------------------------
    HS = 0.96
    # yaw: negative turns the muzzle toward the dog side. Round 1 had -47, which put
    # the pity eye on the far side of the head from every viewer in front.
    HEAD = (Matrix.Translation(HEAD_AT)
            @ Matrix.Rotation(HEAD_YAW * D2R, 4, "Z") @ Matrix.Rotation(HEAD_PITCH * D2R, 4, "X")
            @ Matrix.Rotation(HEAD_ROLL * D2R, 4, "Y") @ Matrix.Scale(HS, 4))
    G.xf = HEAD

    def head_dog(pw, ang, i):
        q = HEAD.inverted() @ (pw - G.shift)
        # the hound owns the top and the right of the skull outright; the join runs once, low on the left
        return clamp(0.95 + 0.5 * q.x + 0.5 * q.z, -1.0, 1.0)

    def skull_zone(i, k, amid, rings):
        y = (rings[i]["c"].y + rings[i + 1]["c"].y) * 0.5
        if y > 3.0 and 222 < amid < 318:
            return "mouth"
        return None

    SKR = [
        ring((0, -1.1, 0.35), 1.4, 1.45, ryn=1.1, g="head"),
        ring((0, 0.2, 0.7), 2.35, 2.1, ryn=1.4, g="head"),
        ring((0, 1.6, 0.85), 2.6, 2.25, ryn=1.35, g="head"),     # cheekbones, widest
        ring((0, 2.9, 0.7), 2.4, 1.95, ryn=1.15, g="head"),      # orbits
        ring((0, 3.7, 0.2), 1.75, 1.3, ryn=0.95, g="head"),      # the stop
        ring((0, 4.9, -0.1), 1.45, 1.05, ryn=0.85, g="head"),
        ring((0, 6.3, -0.25), 1.32, 0.95, ryn=0.78, g="head"),
        ring((0, 7.4, -0.35), 1.2, 0.88, ryn=0.7, g="head"),
        ring((0, 8.0, -0.42), 0.98, 0.74, ryn=0.6, g="head"),
    ]
    SK = loft(SKR, 1, ref_u=(1, 0, 0), ref_v=(0, 0, 1), a0=270)

    def SP(y, a, off=0.0):
        return SK.local(SK.s_of(1, y), a, off)[0]

    SKF = []
    SKF += ridge([SP(-0.8, 90), SP(1.0, 90), SP(2.6, 90)], r=0.75, amt=0.42, sharp=True)   # crest of a starved skull
    SKF.append(B(SP(-0.95, 90), r=0.9, amt=0.5, sharp=True))                              # occiput
    SKF += [B(SP(1.2, 52), r=1.35, amt=-0.5), B(SP(1.2, 128), r=1.35, amt=-0.5)]          # wasted temples
    SKF += ridge([SP(0.2, 6), SP(1.8, 2), SP(3.2, 8)], r=0.75, amt=0.5)                   # cheekbone, right
    SKF += ridge([SP(0.2, 174), SP(1.8, 178), SP(3.2, 172)], r=0.75, amt=0.5)
    SKF += [B(SP(2.4, 338), r=1.1, amt=-0.4), B(SP(2.4, 202), r=1.1, amt=-0.4)]           # hollow cheeks
    # the dog's brow: inner end high, outer end low; the eye sunk under it
    SKF += ridge([SP(2.6, 68), SP(3.1, 50), SP(3.3, 30)], r=0.62, amt=0.45, sharp=True)
    SKF.append(B(SP(3.3, 43), r=0.95, amt=-0.55))
    # the lizard's eye was too big for the socket; the bone has swollen round it
    SKF.append(B(SP(3.3, 152), r=1.5, amt=0.5))
    SKF += ridge([SP(4.2, 90), SP(7.0, 90)], r=0.55, amt=0.14)                            # bridge of the nose
    # the flew: the hound's upper lip hangs on the right; it is gone on the left
    SKF += ridge([SP(4.3, 322), SP(5.8, 322), SP(7.1, 324)], r=1.0, amt=0.75, dir=(0.25, 0, -1))
    SKF.append(B(SP(7.9, 90), r=0.8, amt=0.28))                                           # the nose leather
    skull = tube("skull", SKR, 22, tex="C", a0=270, ref_u=(1, 0, 0), ref_v=(0, 0, 1), dog=head_dog, sub=1,
                 cap0=True, cap1=True, dome1=0.5, zone_fn=skull_zone, cap_zone="nose", iscale=1.25, field=SKF)

    # upper teeth: a dog's. Small incisors, two fangs, a few cheek teeth; the
    # left row is mostly bare gum
    def upper_tooth(yv, side, ln, r, flat=1.0, lean=0.12):
        s = skull.s_of(1, yv)
        p, n, c = skull.local(s, 270 + side * 50, raw=True)
        tip = p + Vector((side * lean, 0.1, -1.0)) * ln
        cone("tooth", p + Vector((0, 0, 0.15)), tip, r, 4, "tooth", tex="C", dog=1.0, flat=flat, fu=(0, 1, 0))

    for side in (-1, 1):
        for yv, ln, r, fl in ((3.5, 0.45, 0.34, 0.6), (4.2, 0.85, 0.42, 0.55), (4.8, 0.5, 0.3, 0.6),
                              (5.4, 0.4, 0.24, 0.6), (5.9, 0.35, 0.2, 0.7)):
            if side < 0 and yv in (4.8, 5.9, 3.5):
                continue            # gaps where they fell out
            upper_tooth(yv, side, ln, r, flat=fl)
        # the fang
        s = skull.s_of(1, 6.75)
        p, n, c = skull.local(s, 270 + side * 55, raw=True)
        claw("tooth", p + Vector((0, 0, 0.2)), Vector((side * 0.1, 0.12, -1.0)), 1.7 if side > 0 else 1.1,
             0.33, Vector((0, -0.5, 0)), sides=5, zone="tooth", tex="C", dog=1.0, grp="head")
    for dx in (-0.5, -0.3, -0.1, 0.1, 0.3, 0.5):
        upper_tooth(7.8, dx * 1.7, 0.36 + 0.05 * rnd(int(dx * 10), 3), 0.13, lean=0.0)

    # raw gums along the upper tooth rows, swollen, drawn back from the roots
    for side in (-1, 1):
        gp = []
        for yv in (3.2, 4.0, 4.8, 5.6, 6.4, 7.1, 7.7):
            p, n, c = skull.local(skull.s_of(1, yv), 270 + side * 52, raw=True)
            gp.append(ring(p + Vector((0, 0, 0.05)), 0.27 if side < 0 else 0.2, 0.2, g="head"))
        tube("gum", gp, 5, tex="C", zone="gum", ref_u=(1, 0, 0), ref_v=(0, 0, 1), dog=1.0, grp="head",
             island="gum", cap0=True, cap1=True, sub=0)

    # eyes: the dog's (right) small, wet, rolled so the white shows; the lizard's
    # (left) too big, lidless, pushed out of the bone
    def eye(name, s_y, ang, r, bulge, zone, sink=0.25):
        s = skull.s_of(1, s_y)
        p, n, c = skull.local(s, ang)
        ru = n.orthogonal()
        rs = [ring(p - n * (sink * r), r, g="head"), ring(p + n * (bulge * 0.45 - sink * r * 0.5), r * 0.9, g="head"),
              ring(p + n * (bulge * 0.8 - sink * r * 0.5), r * 0.66, g="head"),
              ring(p + n * (bulge - sink * r * 0.5), r * 0.36, g="head")]
        tube(name, rs, 10, tex="C", zone=zone, ref_u=ru, ref_v=n.cross(ru), grp="head", cap1=True,
             dome1=0.2, iscale=2.2)
        G.eyes[zone] = (G.world(p), G.wdir(n), r * HS, G.wdir(Vector((0, 0, 1))))
        return p, n

    ep_, en_ = eye("eye_dog", 3.3, 43, 0.64, 0.32, "eye_dog", sink=0.12)
    eye("eye_liz", 3.25, 150, 0.6, 0.26, "eye_liz", sink=0.55)
    # the hound's lids: the upper one heavy and falling at the outer corner, the
    # lower one slack and hanging away from the eye so the red shows
    ef_ = Vector((0, 1, 0)) - en_ * en_.y
    ef_.normalize()                                  # toward the nose, in the plane of the eye
    eu_ = en_.cross(ef_)
    if eu_.z < 0:
        eu_ = -eu_
    for nm_, a0_, a1_, rad_, lift_, thick_ in (("lid_up", 168, 12, 0.63, 0.25, 0.17), ("lid_lo", 192, 348, 0.7, 0.13, 0.11)):
        lr = []
        for q in range(7):
            aa = lerp(a0_, a1_, q / 6) * D2R
            droop = -0.2 * smooth(0.45, 1.0, abs(math.cos(aa))) * (1 if math.cos(aa) < 0 else 0.3) if nm_ == "lid_up" else -0.1 * math.sin(math.pi * q / 6)
            pp = ep_ + ef_ * (rad_ * math.cos(aa)) + eu_ * (rad_ * math.sin(aa) * (0.62 if nm_ == "lid_up" else 0.8) + droop) + en_ * lift_
            tp_ = 1.0 - 0.45 * abs(q - 3) / 3
            lr.append(ring(pp, thick_ * tp_, thick_ * 0.6 * tp_, g="head"))
        tube(nm_, lr, 5, tex="C", zone="lid", ref_u=en_, ref_v=eu_, dog=1.0 if nm_ == "lid_up" else 0.3, grp="head", island="lid",
             cap0=True, cap1=True, sub=1, iscale=2.0)

    M_HEAD = HEAD.copy()

    def hw(p):
        """Head space to design space."""
        return M_HEAD @ Vector(p)

    # lower jaw: the lizard's. Wider and longer than the muzzle, swung to the
    # left and hanging; it can never close.
    JAW = (Matrix.Translation(Vector((-0.45, 0.6, -1.3))) @ Matrix.Rotation(18 * D2R, 4, "Z")
           @ Matrix.Rotation(-8 * D2R, 4, "X") @ Matrix.Rotation(-13 * D2R, 4, "Y"))
    G.xf = HEAD @ JAW
    M_JAW = HEAD @ JAW

    def jaw_zone(i, k, amid, rings):
        return "mouth" if 26 < amid < 154 else None

    JWR = [
        ring((0, -0.9, 0.1), 2.2, 0.7, ryn=0.9, g="jaw"),
        ring((0, 0.8, 0.0), 2.5, 0.62, ryn=1.3, g="jaw"),
        ring((0, 2.8, 0.0), 2.2, 0.55, ryn=1.15, g="jaw"),
        ring((0, 5.0, 0.0), 1.8, 0.48, ryn=0.9, g="jaw"),
        ring((0, 7.2, 0.0), 1.42, 0.42, ryn=0.74, g="jaw"),
        ring((0, 8.8, 0.05), 1.08, 0.36, ryn=0.55, g="jaw"),
        ring((0, 9.5, 0.1), 0.7, 0.3, ryn=0.42, g="jaw"),
    ]
    JL = loft(JWR, 1, ref_u=(1, 0, 0), ref_v=(0, 0, 1), a0=270)

    def JP(y, a, off=0.0):
        return JL.local(JL.s_of(1, y), a, off)[0]

    JWF = ridge([JP(0.6, 90), JP(4.0, 90), JP(7.4, 90)], r=1.4, amt=-0.95, dir=(0, 0, 1))      # floor of the mouth
    for a_ in (24, 156):                                                                       # the two rami
        JWF += ridge([JP(0.2, a_), JP(3.0, a_), JP(6.0, a_), JP(8.6, a_)], r=0.75, amt=0.3, dir=(0, 0, 1))
    JWF += ridge([JP(5.0, 270), JP(6.8, 270), JP(8.4, 270)], r=0.9, amt=-0.22, dir=(0, 0, -1))   # hollow under the chin
    JWF += ridge([JP(0.2, 270), JP(2.4, 270), JP(4.2, 270)], r=2.3, amt=1.0, dir=(0, 0.2, -1))   # the throat sac hangs
    JWF += [B(JP(-0.6, 10), r=1.0, amt=0.5), B(JP(-0.6, 170), r=1.0, amt=0.5)]                # jaw joints
    jaw = tube("jaw", JWR, 18, tex="C", a0=270, ref_u=(1, 0, 0), ref_v=(0, 0, 1), dog=-0.8, sub=1, cap0=True,
               cap1=True, dome1=0.6, zone_fn=jaw_zone, iscale=1.25, field=JWF)
    # lizard teeth: many, small, uneven, half hidden in the gum
    for side in (-1, 1):
        for j in range(17):
            if rnd(j, 31 + side) < 0.16:
                continue
            yv = 0.9 + j * 0.5 + 0.1 * (rnd(j, 7 + side) - 0.5)
            s = jaw.s_of(1, yv)
            ang = 90 - side * 68
            p, n, c = jaw.local(s, ang, raw=True)
            ln = 0.32 + 0.3 * rnd(j, 11 + side)
            lean = Vector((side * 0.2 * (rnd(j, 5) - 0.3), -0.3, 1.0))
            cone("tooth", p - Vector((0, 0, 0.1)), p + lean * ln, 0.14 + 0.04 * rnd(j, 9), 4, "tooth", tex="C",
                 dog=-1.0)
    for side in (-1, 1):
        gp = []
        for yv in (0.6, 2.0, 3.6, 5.2, 6.8, 8.2, 9.0):
            p, n, c = jaw.local(jaw.s_of(1, yv), 90 - side * 70, raw=True)
            gp.append(ring(p - Vector((0, 0, 0.02)), 0.2, 0.17, g="jaw"))
        tube("gumj", gp, 5, tex="C", zone="gum", ref_u=(1, 0, 0), ref_v=(0, 0, 1), dog=-1.0, grp="jaw",
             island="gum", cap0=True, cap1=True, sub=0)
    for dx in (-0.6, -0.2, 0.2, 0.6):
        p, n, c = jaw.local(len(jaw.rings) - 2.2, 90 - dx * 70, raw=True)
        cone("tooth", p - Vector((0, 0, 0.1)), p + Vector((dx * 0.2, 0.1, 1.0)) * 0.45, 0.14, 4, "tooth", tex="C",
             dog=-1.0)
    G.xf = None

    def jw(p):
        return M_JAW @ Vector(p)

    # skin stretched between the two jaws at the corners of the mouth. On the
    # dog side it is a whole web; on the lizard side it has torn into strings.
    G.island("web", 3.0, 3.0, "C")
    plate("web", [hw(SP(2.6, 318)), hw(SP(3.9, 318)), jw(JP(2.4, 14, 0.0)), jw(JP(0.6, 14, 0.0))],
          [(0, 1), (1, 1), (1, 0), (0, 0)], "web", tex="C", grp="jaw")
    for (ya, yb, wdt) in ((3.0, 1.0, 0.28), (3.9, 2.6, 0.2)):
        a_, b_ = hw(SP(ya, 222)), jw(JP(yb, 166))
        plate("web", [a_, a_ + Vector((0, wdt * 2, 0)), b_ + Vector((0, wdt, 0)), b_],
              [(0.4, 1), (0.6, 1), (0.6, 0), (0.4, 0)], "web", tex="C", grp="jaw")

    # tongue, a dog's: lies in the lizard jaw, slides out over its low side and
    # hangs straight down
    tg = [jw((0.2, 1.4, 0.5)), jw((0.0, 3.6, 0.3)), jw((-0.7, 5.6, 0.3)), jw((-1.75, 6.9, 0.35))]
    tg.append(tg[-1] + Vector((-0.5, 0.25, -0.75)))
    tg.append(tg[-1] + Vector((-0.2, 0.15, -0.9)))
    tg.append(tg[-1] + Vector((0.05, 0.1, -0.65)))
    tg.append(tg[-1] + Vector((0.15, -0.05, -0.3)))
    trad = [(0.7, 0.3), (0.78, 0.27), (0.72, 0.24), (0.66, 0.21), (0.6, 0.19), (0.58, 0.17), (0.5, 0.15), (0.28, 0.1)]
    tdir = (tg[3] - tg[1]).normalized()
    tube("tongue", [ring(p, a_, b_, g="jaw") for p, (a_, b_) in zip(tg, trad)],
         8, tex="C", zone="tongue", a0=270, ref_u=tdir.cross(Vector((0, 0, 1))), ref_v=(0, 0, 1), grp="jaw",
         sub=1, cap1=True, dome1=0.8, iscale=1.2)

    # drool: ropes of it, hanging from whatever is lowest
    def strand(p0, ln, r0=0.07, sway=(0.0, 0.0)):
        p0 = Vector(p0)
        pts = [p0, p0 + Vector((sway[0] * 0.3, sway[1] * 0.3, -0.25 * ln)),
               p0 + Vector((sway[0] * 0.8, sway[1] * 0.8, -0.82 * ln)),
               p0 + Vector((sway[0], sway[1], -0.93 * ln)), p0 + Vector((sway[0], sway[1], -ln))]
        rr = [r0 * 1.5, r0 * 0.6, r0 * 0.45, r0 * 1.35, r0 * 0.5]
        tube("drool", [ring(p_, r_, g="jaw") for p_, r_ in zip(pts, rr)], 4, tex="C", zone="drool",
             ref_u=(1, 0, 0), ref_v=(0, 1, 0), grp="jaw", island="drool", cap0=True, cap1=True, dome1=1.5,
             iscale=2.0)

    strand(tg[-1] + Vector((0, 0, 0.1)), 2.3, 0.075)
    strand(jw(JP(6.4, 172, 0.0)), 2.7, 0.07, (0.0, 0.1))

    # the one ear, on the dog side: it has dropped, and hangs away from the skull
    er = hw(SP(0.9, 40, -0.2))
    eout = (hw((1.0, 0.4, 0.3)) - hw((0, 0.4, 0.3))).normalized()        # head's right, in the world
    eback = (hw((0, -1.0, 0)) - hw((0, 0, 0))).normalized()
    ep = [er, er + eout * 1.0 + Vector((0, 0, 0.45)), er + eout * 1.9 + eback * 0.1 + Vector((0, 0, -0.35)),
          er + eout * 2.25 + eback * 0.3 + Vector((0, 0, -1.9)), er + eout * 2.2 + eback * 0.45 + Vector((0, 0, -3.5)),
          er + eout * 2.05 + eback * 0.55 + Vector((0, 0, -4.7))]
    ewid = [1.4, 1.65, 1.8, 1.65, 1.2, 0.4]
    ear = tube("ear", [ring(p, w_, 0.14, g="head") for p, w_ in zip(ep, ewid)],
               6, tex="C", a0=0, ref_u=eback, ref_v=(0, 0, 1), dog=1.0, grp="head", cap1=True, dome1=1.2, sub=1,
               zone_fn=lambda i, k, a, r: "ear_in" if 180 < a < 360 else None, iscale=1.3)
    # numbered tag punched through the ear, hanging from it
    G.island("tag", 1.7, 1.9, "C")
    pc = ep[3] + eout * 0.16 + Vector((0, 0, 0.2))
    tu = eback
    ta_ = [pc - tu * 0.85, pc + tu * 0.85, pc + tu * 0.85 + Vector((0.0, 0.0, -1.9)),
           pc - tu * 0.85 + Vector((0.0, 0.0, -1.9))]
    plate("tag", ta_, [(1, 1), (0, 1), (0, 0), (1, 0)], "tag", tex="C", grp="head", back=0.04)

    # ------------------------------------------------------------------
    # decals (painted marks placed in 3D): shaved squares, ear hole, blind eye
    # ------------------------------------------------------------------
    def decal(kind, part, s, a, hu, hv, up=(0, 0, 1), depth=1.2, text=None, xf=None):
        p, n, c = part.local(s, a)
        old = G.xf
        G.xf = part.xf
        wp, wn = G.world(p), G.wdir(n)
        G.xf = old
        G.decals.append({"kind": kind, "c": wp, "n": wn, "up": Vector(up), "hu": hu, "hv": hv,
                         "depth": depth, "text": text})

    # old scars on the hound, each one placed: a few, long, where a keeper's hook or a cage door would catch
    decal("scar", rleg, 2.3, 8, 0.10, 1.6, up=(0.1, 0.55, 1.0), depth=1.2, text="s")
    decal("scar", rleg, 2.9, 32, 0.08, 1.0, up=(0.1, 0.5, 1.0), depth=1.2)
    decal("scar", torso, 6.3 * KS, 332, 0.11, 1.9, up=(0.0, 0.7, 1.0), depth=1.5, text="s")
    decal("scar", torso, 5.5 * KS, 318, 0.08, 1.2, up=(0.0, 0.75, 1.0), depth=1.5)
    decal("scar", rarm, 1.6, 15, 0.08, 1.1, up=(0.3, -0.2, 1.0), depth=1.0)
    decal("scar", skull, skull.s_of(1, 5.5), 78, 0.06, 0.85, up=tuple(M_HEAD.to_3x3() @ Vector((1.0, 0.25, 0.0))), depth=0.8)
    decal("earhole", skull, skull.s_of(1, 0.5), 168, 0.34, 0.46, up=(0, 0, 1), depth=0.9)
    for sgn in (1, -1):
        decal("nostril", hump, dh_s(6.45) * 2, sgn * 52, 0.12, 0.2, up=tuple(DH_Y), depth=0.6)
        decal("tympanum", hump, dh_s(0.25) * 2, sgn * 76, 0.24, 0.46, up=tuple(DH_Y), depth=0.6)

    # the join is not a painted line: the hide puckers into it, and the thick
    # lizard skin stands proud of the dog's wherever they meet
    for part in (torso, rleg, lleg, rarm, larm, neck):
        idx = sorted(set(i for row in part.grid for i in row))
        Pw = np.array([tuple(G.co[i]) for i in idx], dtype=np.float32)
        dg = np.array([G.dog[i] for i in idx], dtype=np.float32)
        hf = hide_field(Pw, dg)[0]
        for j, i in enumerate(idx):
            if G.nrm[i] is None or G.heat[i] > 0.5:
                continue
            h_ = float(hf[j])
            ah = abs(h_)
            d = -0.42 * smooth(0.2, 0.0, ah) + 0.2 * smooth(0.12, 0.3, ah) * smooth(0.62, 0.34, ah)
            if h_ < 0:
                d += 0.16 * smooth(0.75, 0.3, ah)
            G.co[i] = G.co[i] + G.nrm[i] * d
            G.cav[i] += d

    # ------------------------------------------------------------------
    # joints for the animator: each is the centre of the edge loop the bone turns about
    # ------------------------------------------------------------------
    def _tc(kl):
        return TL.local(kl * KS, 0.0)[2]

    JD.update({
        "bricho": _tc(1.2), "zebra": _tc(3.0), "hrudnik": _tc(4.0), "krk": NK[0].copy(), "hlava": HEAD_AT.copy(),
        "prameno": Vector((3.6, 4.6, 31.0)), "pbiceps": RAR[0]["c"].copy(), "ploket": RAR[2]["c"].copy(),
        "pruka": RAR[5]["c"].copy(),
        "lrameno": Vector((-3.0, 6.0, 33.0)), "lbiceps": LAR[0]["c"].copy(), "lloket": LAR[2]["c"].copy(),
        "lruka": LAR[5]["c"].copy(),
        "pstehno": RLR[0]["c"].copy(), "pholen": RLR[2]["c"].copy(), "pchodidlo": RLR[4]["c"].copy(),
        "pprsty": RLR[7]["c"].copy(),
        "lstehno": LLR[0]["c"].copy(), "lholen": LLR[2]["c"].copy(), "lchodidlo": LLR[5]["c"].copy(),
        "lprsty": Vector((-10.0, 1.9, 0.7)),
        "ded_jaw": M_JAW @ Vector((0.0, -0.6, 0.25)),
        "ded_rib_r": TP(6.2, 20), "ded_rib_l": TP(6.2, 165),
        "ded_tail1": tail_rings[0]["c"].copy(), "ded_tail2": tail_rings[3]["c"].copy(), "ded_tail3": tail_rings[5]["c"].copy(),
        "ded_hang1": HR0 + Vector(NOFF[1]), "ded_hang2": NK[2] + Vector((-0.2, 0.6, -2.2)),
        # points
        "foot_l": Vector((-9.7, 1.0, 0.0)), "heel_l": Vector((-9.3, -1.1, 0.0)),
        "foot_r": Vector((4.0, 2.3, 0.0)), "heel_r": Vector((3.9, 1.1, 0.0)),
        "hand_l": Vector((-6.0, 8.4, 10.4)), "hand_r": Vector((7.8, 3.5, 12.4)),
        "mouth": M_HEAD @ Vector((0.0, 7.4, -0.9)),
    })

    # ------------------------------------------------------------------
    # ground the model exactly, report
    # ------------------------------------------------------------------
    for c_ in G.co:            # soles, pads and claw points bear on the ground: nothing goes under it
        if c_.z < 0.0:
            c_.z = 0.0
    zmin = min(c.z for c in G.co)
    _low = {}
    for c_, g_ in zip(G.co, G.grp):
        g_ = g_ if isinstance(g_, str) else "+".join(sorted(g_))
        _low[g_] = min(_low.get(g_, 99.0), c_.z)
    log("lowest by group", sorted((round(z_, 2), g_) for g_, z_ in _low.items())[:6])
    EXTRA_LIGHTS = [(c_ + n_ * 0.6 - Vector((0, 0, zmin)), 0.22, 3.5) for c_, n_ in POCKET_L]
    for p_ in RIM_SMALL + open_pts:
        p_.z -= zmin
    JUNC.z -= zmin
    for e_ in DEAD_EYES:
        e_[0].z -= zmin
    for c in G.co:
        c.z -= zmin
    for d in G.decals:
        d["c"].z -= zmin
    FCEN.z -= zmin
    FURN.z -= zmin
    OPEN.z -= zmin
    for e_ in G.eyes.values():
        e_[0].z -= zmin
    HEADC = G.world(M_HEAD @ Vector((0, 4.0, -0.5)))
    HEADC.z -= zmin
    DEADC = G.world(dh((0.0, 3.6, 0.0)))
    DEADC.z -= zmin
    JW = {}
    for k_, p_ in JD.items():
        w_ = G.world(p_)
        w_.z = w_.z - zmin if k_ not in ("foot_l", "heel_l", "foot_r", "heel_r") else 0.0
        JW[k_] = w_
    JW["furnace"] = OPEN.copy()
    JW["furnace_dir"] = OPEN + (OPEN - FURN).normalized()
    JW["pilot"] = G.eyes["eye_dog"][0].copy()
    JW["head_top"] = max((c_ for c_, g_ in zip(G.co, G.grp) if g_ == "head"), key=lambda c_: c_.z).copy()
    zmax = max(c.z for c in G.co)
    rplan = max(math.hypot(c.x, c.y) for c in G.co)
    xs = [c.x for c in G.co]
    ys = [c.y for c in G.co]
    log("verts", len(G.co), "faces", len(G.faces), "tris", G.tris())
    log("height %.2f  plan radius %.2f  x %.2f..%.2f  y %.2f..%.2f  zmin shift %.3f"
        % (zmax, rplan, min(xs), max(xs), min(ys), max(ys), zmin))

    # ------------------------------------------------------------------
    # sheets: which island goes on which texture, and how many texels a metre of
    # it gets relative to the rest of its sheet. Players stand on the ground, so
    # feet, shins, hocks, hands and the underside get the most; the top of the
    # back and the dead head get the least.
    # ------------------------------------------------------------------
    # features\texres\TEXTURE-BUDGET.md: four 4096 hide sheets and one 2048 fullbright
    # furnace sheet. The third column is the target in texels per metre for where a man
    # on the ground can see the part; a sheet is never packed denser than DENS_CAP times
    # its targets, because the engine keeps only 7 mip levels and too dense a sheet shimmers.
    SHEETS = ["legs_r", "legs_l", "torso", "armhead", "furnace"]
    SHEET_PX = {"legs_r": 4096, "legs_l": 4096, "torso": 4096, "armhead": 4096, "furnace": 2048}
    DENS_CAP = 1.5
    RULES = [
        ("torso_flo", "torso", 96), ("torso_c0", "torso", 96), ("torso_blo", "torso", 64),
        ("torso_fhi", "torso", 76), ("torso_bhi", "torso", 46), ("torso_c1", "torso", 32),
        ("rib_", "torso", 64), ("sternum", "torso", 64), ("gristle", "torso", 64), ("rim", "torso", 72),
        ("flap", "torso", 64), ("fspine", "torso", 56), ("wall", "torso", 64), ("chain", "torso", 72),
        ("neck", "torso", 64), ("collar", "torso", 64),
        ("hump", "torso", 84), ("eye_dead", "torso", 96), ("dquad", "torso", 84), ("dlig", "torso", 84),
        ("dgul", "torso", 84), ("dtat", "torso", 84), ("dtooth", "torso", 84),
        ("leg_dog_hi", "legs_r", 96), ("leg_dog", "legs_r", 128), ("toe_dog", "legs_r", 128), ("pad_dog", "legs_r", 128),
        ("tail", "legs_r", 84),
        ("arm_dog_hi", "legs_r", 64), ("arm_dog", "legs_r", 128), ("finger_dog", "legs_r", 128), ("fpad_dog", "legs_r", 128),
        ("leg_liz_hi", "legs_l", 96), ("leg_liz", "legs_l", 128), ("toe_liz", "legs_l", 128),
        ("arm_liz_hi", "armhead", 64), ("arm_liz", "armhead", 128), ("finger_liz", "armhead", 128),
        ("cavity", "furnace", 100), ("pocket_", "furnace", 84), ("heart", "furnace", 84),
    ]

    def rule(nm):
        if nm.startswith("rib_") and nm.endswith("_c1"):
            return "furnace", 72.0 / 128.0  # the snapped ends of the ribs are coals
        for pre, sh, w in RULES:
            if nm.startswith(pre):
                return sh, w / 128.0
        return "armhead", 96.0 / 128.0      # the hound's head: the owner will look at it through the zoom

    for nm_, v_ in G.isl.items():
        sh_, w_ = rule(nm_)
        v_[2] = sh_
        v_[0] *= w_
        v_[1] *= w_
    TEXS = dict(SHEET_PX)
    _ff = os.path.join(HERE, "work", "texdiv.txt")      # a divisor for quick test builds: 4 makes 1024 and 512
    if QUICK:
        TEXS = {sh: max(SHEET_PX[sh] // 16, 128) for sh in SHEETS}
    elif os.path.exists(_ff):
        _dv = int(open(_ff).read().strip())
        TEXS = {sh: SHEET_PX[sh] // _dv for sh in SHEETS}

    def pack(names, S, sheet, pad_px=3):
        """Skyline packer, islands may be turned a quarter. Returns {name: (x, y, w, h, rot)}."""
        pad = max(pad_px / S, 0.0028)
        items = sorted(names, key=lambda n: -max(G.isl[n][0], G.isl[n][1]))

        def attempt(s):
            sky = [[0.0, 0.0, 1.0]]            # x, y, width
            rects = {}
            for n in items:
                best = None
                for rot in (False, True):
                    w, h = G.isl[n][0] * s + 2 * pad, G.isl[n][1] * s + 2 * pad
                    if rot:
                        w, h = h, w
                    if w > 1.0 or h > 1.0:
                        continue
                    for j in range(len(sky)):
                        x = sky[j][0]
                        if x + w > 1.0 + 1e-9:
                            break
                        y, k, rem = 0.0, j, w
                        while rem > 1e-9 and k < len(sky):
                            y = max(y, sky[k][1])
                            rem -= sky[k][2]
                            k += 1
                        if y + h > 1.0:
                            continue
                        key = (y + h, x)
                        if best is None or key < best[0]:
                            best = (key, x, y, w, h, rot)
                if best is None:
                    return None
                _, x, y, w, h, rot = best
                rects[n] = (x + pad, y + pad, w - 2 * pad, h - 2 * pad, rot)
                new, x1 = [], x + w
                for sx, sy, sw in sky:
                    if sx + sw <= x + 1e-9 or sx >= x1 - 1e-9:
                        new.append([sx, sy, sw])
                    else:
                        if sx < x:
                            new.append([sx, sy, x - sx])
                        if sx + sw > x1:
                            new.append([x1, sy, sx + sw - x1])
                new.append([x, y + h, w])
                new.sort()
                sky = new
            return rects

        lo, hi, best = 0.00005, 1.0, None
        for _ in range(44):
            mid = (lo + hi) / 2
            r = attempt(mid)
            if r is None:
                hi = mid
            else:
                lo, best = mid, r
        cap = 128.0 * DENS_CAP / SHEET_PX[sheet]
        if lo > cap:
            r = attempt(cap)
            if r is not None:
                lo, best = cap, r
        return best, lo

    rects = {}
    CH_NAMES = sorted(G.isl)
    CH_ID = {n: i for i, n in enumerate(CH_NAMES)}
    CH_PXL = [0.02] * len(CH_NAMES)            # metres per texel of each island
    DENS = {}
    for sh in SHEETS:
        names = [n for n, v in G.isl.items() if v[2] == sh]
        r, s = pack(names, TEXS[sh], sh)
        rects.update(r)
        for n in names:
            w_ = rule(n)[1]
            CH_PXL[CH_ID[n]] = 1.0 / (s * TEXS[sh] * w_)
            DENS[n] = round(s * SHEET_PX[sh] * w_, 1)          # at delivery size
        log("sheet", sh, TEXS[sh], "px, islands", len(names), "texels per metre at weight 1 (the 128 class), at full size: %.1f"
            % (s * SHEET_PX[sh]))
    CH_PX = np.array(CH_PXL, dtype=np.float32)
    ISL_NAMES = sorted(set(f["part"] for f in G.faces))
    ISL_ID = {n: i for i, n in enumerate(ISL_NAMES)}

    def uvof(t):
        n, lu, lv = t
        x, y, w, h, rot = rects[n]
        if rot:
            return (x + lv * w, y + lu * h)
        return (x + lu * w, y + lv * h)

    # stretch check: for every triangle the two principal scales of the map from
    # texels to metres; their ratio is 1 where texels are square on the surface
    _st = {}
    for f in G.faces:
        nm_ = f["uv"][0][0]
        S_ = float(SHEET_PX[G.isl[nm_][2]])
        for j_ in range(1, len(f["v"]) - 1):
            p0, p1, p2 = (np.array(tuple(G.co[f["v"][q_]])) for q_ in (0, j_, j_ + 1))
            t0, t1, t2 = (np.array(uvof(f["uv"][q_])) * S_ for q_ in (0, j_, j_ + 1))
            U_ = np.array([t1 - t0, t2 - t0]).T
            E_ = np.array([p1 - p0, p2 - p0]).T
            ar_ = 0.5 * np.linalg.norm(np.cross(p1 - p0, p2 - p0))
            if abs(np.linalg.det(U_)) < 1e-6 or ar_ < 1e-4:
                continue
            sv_ = np.linalg.svd(E_ @ np.linalg.inv(U_), compute_uv=False)
            e_ = _st.setdefault(nm_, [0.0, 0.0])
            e_[0] += ar_
            e_[1] += ar_ * float(sv_[0] / max(sv_[1], 1e-9))
    STRETCH = sorted(((round(v_[1] / v_[0], 2), n_) for n_, v_ in _st.items() if v_[0] > 0), reverse=True)
    log("uv stretch (area weighted ratio of the long to the short texel axis), worst:", STRETCH[:14])
    log("uv stretch, hide:", [(r_, n_) for r_, n_ in STRETCH if n_.startswith(("torso", "leg_", "arm_", "skull", "jaw", "hump", "neck", "tail", "toe_liz0", "toe_dog0", "finger_liz0"))])

    # ------------------------------------------------------------------
    # vertex normals (per part, verts are not shared between parts)
    # ------------------------------------------------------------------
    CO = np.array([tuple(c) for c in G.co], dtype=np.float64)
    VN = np.zeros_like(CO)
    for f in G.faces:
        v = f["v"]
        n = np.cross(CO[v[1]] - CO[v[0]], CO[v[2]] - CO[v[0]])
        if len(v) == 4:
            n = n + np.cross(CO[v[2]] - CO[v[0]], CO[v[3]] - CO[v[0]])
        for i in v:
            VN[i] += n
    VN /= np.maximum(np.linalg.norm(VN, axis=1, keepdims=True), 1e-9)
    DOG = np.array(G.dog)
    HEAT = np.array(G.heat)
    CAV = np.array(G.cav)
    GIR = np.array(G.girth)

    # per part: mean girth, length, which way is up along it, and the table that
    # turns v into "girths travelled", so a lattice laid on the part has square
    # cells everywhere and the same number of them round a thigh as round an ankle
    NPART = len(ISL_NAMES)
    PW = np.array([G.pdim.get(n, (1.0, 1.0))[0] for n in ISL_NAMES], dtype=np.float32)
    PH = np.array([G.pdim.get(n, (1.0, 1.0))[1] for n in ISL_NAMES], dtype=np.float32)
    _acc = np.zeros((NPART, 5))
    for f in G.faces:
        pi_ = ISL_ID[f["part"]]
        for vi, (pu_, pv_) in zip(f["v"], f["puv"]):
            z_ = CO[vi][2]
            _acc[pi_] += (1.0, pv_, z_, pv_ * z_, pv_ * pv_)
    _cov = _acc[:, 3] / np.maximum(_acc[:, 0], 1) - (_acc[:, 1] * _acc[:, 2]) / np.maximum(_acc[:, 0], 1) ** 2
    PSGN = np.where(_cov >= 0, 1.0, -1.0).astype(np.float32)
    PTAB = {}
    for n_, (vf_, gi_) in G.pgirth.items():
        if n_ not in ISL_ID:
            continue
        H_ = G.pdim[n_][1]
        cum = [0.0]
        for i in range(len(vf_) - 1):
            cum.append(cum[-1] + (vf_[i + 1] - vf_[i]) * H_ / max(0.5 * (gi_[i] + gi_[i + 1]), 0.05))
        PTAB[ISL_ID[n_]] = (np.array(vf_, dtype=np.float32), np.array(cum, dtype=np.float32))

    # ------------------------------------------------------------------
    # sutures: walk the join on the trunk and lay heavy cord stitches across it,
    # a hand's breadth apart for a man, which on this body is every half metre
    # ------------------------------------------------------------------
    NTI = len(torso.grid)
    VG = np.array([[tuple(G.co[torso.grid[i][k]]) for k in range(TS)] for i in range(NTI)], dtype=np.float32)
    DGG = np.array([[G.dog[torso.grid[i][k]] for k in range(TS)] for i in range(NTI)], dtype=np.float32)
    SUBD = 6
    fi_ = np.linspace(0, NTI - 1, (NTI - 1) * SUBD + 1)
    fk_ = np.arange(TS * SUBD) / float(SUBD)
    i0_ = np.minimum(np.floor(fi_).astype(int), NTI - 2)
    ti_ = (fi_ - i0_)[:, None, None].astype(np.float32)
    k0_ = np.floor(fk_).astype(int) % TS
    k1_ = (k0_ + 1) % TS
    tk_ = (fk_ - np.floor(fk_))[None, :, None].astype(np.float32)

    def bil(V):
        a = V[i0_][:, k0_] * (1 - tk_) + V[i0_][:, k1_] * tk_
        b = V[i0_ + 1][:, k0_] * (1 - tk_) + V[i0_ + 1][:, k1_] * tk_
        return a * (1 - ti_) + b * ti_

    gp_ = bil(VG).astype(np.float32)
    gd_ = bil(DGG[:, :, None])[:, :, 0].astype(np.float32)
    gh_ = hide_field(gp_.reshape(-1, 3), gd_.reshape(-1))[0].reshape(gd_.shape)
    gn_ = np.cross(np.roll(gp_, -1, 1) - gp_, np.concatenate([gp_[1:] - gp_[:-1], gp_[-1:] - gp_[-2:-1]], 0))
    gn_ /= np.maximum(np.linalg.norm(gn_, axis=2, keepdims=True), 1e-6)
    _cen = gp_.mean(axis=1, keepdims=True)
    gn_ *= np.sign(np.sum(gn_ * (gp_ - _cen), axis=2, keepdims=True))
    jj_, qq_ = np.meshgrid(np.arange(gh_.shape[0]), np.arange(gh_.shape[1]), indexing="ij")
    cands = []
    for axis in (0, 1):
        if axis == 1:
            h0, h1, p0, p1, sl = gh_, np.roll(gh_, -1, 1), gp_, np.roll(gp_, -1, 1), slice(None)
        else:
            h0, h1, p0, p1, sl = gh_[:-1], gh_[1:], gp_[:-1], gp_[1:], slice(0, -1)
        m_ = ((h0 * h1) < 0) & (np.abs(gd_[sl]) < 0.62)
        t_ = (h0[m_] / (h0[m_] - h1[m_]))[:, None]
        cands.append(np.concatenate([p0[m_] * (1 - t_) + p1[m_] * t_, gn_[sl][m_], gd_[sl][m_][:, None],
                                     jj_[sl][m_][:, None], qq_[sl][m_][:, None]], axis=1))
    cands = np.concatenate(cands)
    RIMP = np.array([tuple(p_) for p_ in open_pts], dtype=np.float32)
    RIMS = np.array([tuple(p_) for p_ in RIM_SMALL], dtype=np.float32)
    _allrim = np.concatenate([RIMP, RIMS])
    order = sorted(range(len(cands)), key=lambda i: rnd(i, 911))
    taken, ST = {}, []
    SP_ = 0.78
    for ci in order:
        c_ = cands[ci]
        p_ = c_[0:3]
        cell = (int(c_[7] // SUBD), int(c_[8] // SUBD) % TS)
        if cell in hole or cell in pocket_cells:
            continue
        key = (int(p_[0] // SP_), int(p_[1] // SP_), int(p_[2] // SP_))
        ok = True
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    for q_ in taken.get((key[0] + dx, key[1] + dy, key[2] + dz), ()):
                        if float(np.sum((q_ - p_) ** 2)) < SP_ * SP_:
                            ok = False
        if not ok or float(np.min(np.sum((_allrim - p_[None, :]) ** 2, axis=1))) < 1.0:
            continue
        taken.setdefault(key, []).append(p_)
        ST.append(c_)
    ST = np.array(ST, dtype=np.float32)
    _n = ST[:, 3:6]
    _t1 = np.cross(_n, np.array([[0.0, 0.0, 1.0]], dtype=np.float32))
    _t1 /= np.maximum(np.linalg.norm(_t1, axis=1, keepdims=True), 1e-6)
    _t2 = np.cross(_n, _t1)
    _e = 0.15
    _g1 = hide_field(ST[:, 0:3] + _t1 * _e, ST[:, 6])[0] - hide_field(ST[:, 0:3] - _t1 * _e, ST[:, 6])[0]
    _g2 = hide_field(ST[:, 0:3] + _t2 * _e, ST[:, 6])[0] - hide_field(ST[:, 0:3] - _t2 * _e, ST[:, 6])[0]
    _d = _t1 * _g1[:, None] + _t2 * _g2[:, None]
    _d /= np.maximum(np.linalg.norm(_d, axis=1, keepdims=True), 1e-6)
    _sl = np.array([(rnd(i, 921) - 0.5) * 0.9 for i in range(len(ST))], dtype=np.float32)
    ST_C = ST[:, 0:3].copy()
    ST_D = (_d * np.cos(_sl)[:, None] + np.cross(_n, _d) * np.sin(_sl)[:, None]).astype(np.float32)
    ST_L = np.array([0.50 + 0.40 * rnd(i, 923) for i in range(len(ST))], dtype=np.float32)
    ST_K = np.array([1 if rnd(i, 925) < 0.26 else 0 for i in range(len(ST))])      # 1: torn out
    log("sutures", len(ST_C), "of", len(cands), "crossings")

    # ------------------------------------------------------------------
    # rasterise position, normal, dog-ness, heat, part uv, cavity, girth into texel space
    # ------------------------------------------------------------------
    NATT = 12

    def rasterise(sheet, S):
        A = np.zeros((S, S, NATT), dtype=np.float32)
        Zn = np.full((S, S), -1, dtype=np.int16)
        Is = np.full((S, S), -1, dtype=np.int16)
        Ic = np.full((S, S), -1, dtype=np.int16)
        tris = []
        for f in G.faces:
            if G.isl[f["uv"][0][0]][2] != sheet:
                continue
            v, uv, pv = f["v"], f["uv"], f["puv"]
            for j in range(1, len(v) - 1):
                tris.append((v[0], v[j], v[j + 1], uv[0], uv[j], uv[j + 1], pv[0], pv[j], pv[j + 1],
                             ZID[f["zone"]], ISL_ID[f["part"]], CH_ID[uv[0][0]]))
        for margin in (2.0, 0.0):
            for (a, b, c, ta, tb, tc, pa, pb, pc, zid, iid, cid) in tris:
                p = np.array([uvof(ta), uvof(tb), uvof(tc)]) * S
                x0, y0 = p[0]
                x1, y1 = p[1]
                x2, y2 = p[2]
                det = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
                if abs(det) < 1e-7:
                    continue
                bx0 = max(int(math.floor(p[:, 0].min() - margin)), 0)
                bx1 = min(int(math.ceil(p[:, 0].max() + margin)), S - 1)
                by0 = max(int(math.floor(p[:, 1].min() - margin)), 0)
                by1 = min(int(math.ceil(p[:, 1].max() + margin)), S - 1)
                if bx1 < bx0 or by1 < by0:
                    continue
                gx, gy = np.meshgrid(np.arange(bx0, bx1 + 1) + 0.5, np.arange(by0, by1 + 1) + 0.5)
                l0 = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) / det
                l1 = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) / det
                l2 = 1.0 - l0 - l1
                if margin > 0:
                    emax = max(math.hypot(x1 - x0, y1 - y0), math.hypot(x2 - x1, y2 - y1),
                               math.hypot(x0 - x2, y0 - y2))
                    m = min(margin * emax / abs(det), 2.0)
                    mask = (l0 >= -m) & (l1 >= -m) & (l2 >= -m) & (Zn[by0:by1 + 1, bx0:bx1 + 1] < 0)
                else:
                    mask = (l0 >= -1e-5) & (l1 >= -1e-5) & (l2 >= -1e-5)
                if not mask.any():
                    continue
                l0m, l1m, l2m = l0[mask][:, None], l1[mask][:, None], l2[mask][:, None]
                att = np.zeros((3, NATT))
                att[:, 0:3] = CO[[a, b, c]]
                att[:, 3:6] = VN[[a, b, c]]
                att[:, 6] = DOG[[a, b, c]]
                att[:, 7] = HEAT[[a, b, c]]
                att[:, 8] = (pa[0], pb[0], pc[0])
                att[:, 9] = (pa[1], pb[1], pc[1])
                att[:, 10] = CAV[[a, b, c]]
                att[:, 11] = GIR[[a, b, c]]
                val = l0m * att[0] + l1m * att[1] + l2m * att[2]
                A[by0:by1 + 1, bx0:bx1 + 1][mask] = val
                Zn[by0:by1 + 1, bx0:bx1 + 1][mask] = zid
                Is[by0:by1 + 1, bx0:bx1 + 1][mask] = iid
                Ic[by0:by1 + 1, bx0:bx1 + 1][mask] = cid
        return A, Zn, Is, Ic

    def sstep(a, b, x):
        t = np.clip((x - a) / (b - a), 0.0, 1.0)
        return t * t * (3 - 2 * t)

    def mix(a, b, t):
        t = t[:, None] if np.ndim(t) == 1 else t
        return a * (1 - t) + b * t

    def C(*rgb):
        return np.array(rgb, dtype=np.float32)[None, :]

    FONT = {
        "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
        "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
        "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
        "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    }

    def text_mask(txt, u, v):
        ncol = len(txt) * 6 - 1
        bm = np.zeros((7, ncol), dtype=bool)
        for j, ch in enumerate(txt):
            for r in range(7):
                for c in range(5):
                    bm[r, j * 6 + c] = FONT[ch][r][c] == "1"
        cx = np.floor(u * ncol).astype(int)
        cy = np.floor((1 - v) * 7).astype(int)
        ok = (cx >= 0) & (cx < ncol) & (cy >= 0) & (cy < 7)
        out = np.zeros(u.shape, dtype=bool)
        out[ok] = bm[cy[ok], cx[ok]]
        return out

    FC = np.array(tuple(FCEN), dtype=np.float32)
    FU = np.array(tuple(FURN), dtype=np.float32)
    FO = np.array(tuple(OPEN), dtype=np.float32)
    JN = np.array(tuple(JUNC), dtype=np.float32)
    TVF = np.array(torso.vf, dtype=np.float32)
    TKL = np.arange(len(torso.vf), dtype=np.float32) / KS

    # ------------------------------------------------------------------
    # baked light: ambient shadow and the furnace's own light, ray cast against
    # the finished mesh. The engine has no glow and lights by vertex, so the
    # depth of the body and the fire on the limbs have to be in the paint.
    # ------------------------------------------------------------------
    from mathutils.bvhtree import BVHTree
    _cos = [tuple(c) for c in G.co]
    BVH = BVHTree.FromPolygons(_cos, [f["v"] for f in G.faces])
    BVH_L = BVHTree.FromPolygons(_cos, [f["v"] for f in G.faces if f["zone"] not in ("glow", "core", "char")])
    AO_K, AO_R = (24, 7.0) if not QUICK else (12, 7.0)
    AO_DIRS = []
    for i in range(AO_K):
        r_ = math.sqrt((i + 0.5) / AO_K)
        ph_ = i * 2.399963
        AO_DIRS.append((r_ * math.cos(ph_), r_ * math.sin(ph_), math.sqrt(1 - r_ * r_)))
    LIGHTS = [(FO.astype(np.float64), 0.55, 7.0), (FO + np.array((0.0, 0.3, 3.2)), 0.3, 7.0),
              (FO + np.array((0.0, -0.3, -3.2)), 0.3, 7.0), (FC.astype(np.float64), 0.4, 7.0)]
    for lp_, w_, r_ in EXTRA_LIGHTS:
        LIGHTS.append((np.array(tuple(lp_)), w_, r_))

    def cast(Ps, Ns):
        n = len(Ps)
        if n == 0:
            return np.zeros(0, dtype=np.float32), np.zeros(0, dtype=np.float32)
        Ps = Ps.astype(np.float64)
        Ns = Ns.astype(np.float64)
        up = np.where(np.abs(Ns[:, 2:3]) < 0.9, np.array([[0.0, 0.0, 1.0]]), np.array([[1.0, 0.0, 0.0]]))
        T = np.cross(up, Ns)
        T /= np.maximum(np.linalg.norm(T, axis=1, keepdims=True), 1e-9)
        Bt = np.cross(Ns, T)
        O = Ps + Ns * 0.07
        Ol = O.tolist()
        rc = BVH.ray_cast
        occ = np.zeros(n)
        for dx, dy, dz in AO_DIRS:
            Dl = (T * dx + Bt * dy + Ns * dz).tolist()
            o_ = [0.0] * n
            for i in range(n):
                h = rc(Ol[i], Dl[i], AO_R)
                if h[0] is not None:
                    o_[i] = 1.0 - h[3] / AO_R
            occ += np.array(o_)
        ao = 1.0 - occ / AO_K
        fl = np.zeros(n)
        rc = BVH_L.ray_cast
        for lp, wgt, rng in LIGHTS:
            dv = lp[None, :] - O
            dist = np.linalg.norm(dv, axis=1)
            L = dv / np.maximum(dist, 1e-6)[:, None]
            e = np.clip((np.sum(Ns * L, axis=1) + 0.12) / 1.12, 0, 1) * wgt / (1.0 + (dist / rng) ** 2)
            cand = np.nonzero(e > 0.004)[0]
            Ll = L.tolist()
            dl = dist.tolist()
            for i in cand.tolist():
                if rc(Ol[i], Ll[i], max(dl[i] - 0.4, 0.01))[0] is not None:
                    e[i] = 0.0
            fl += e
        return ao.astype(np.float32), fl.astype(np.float32)

    def bake(P, Nn, chart, idx, S):
        """Cast on a coarse grid of texels, then spread inside each island."""
        step = max(S // 256, 2)
        yy, xx = idx
        n = len(yy)
        sel = np.nonzero((yy % step == step // 2) & (xx % step == step // 2))[0]
        ao_s, fl_s = cast(P[sel], Nn[sel])
        gs = S // step
        gv = np.zeros((gs, gs, 2), dtype=np.float32)
        gi = np.full((gs, gs), -1, dtype=np.int32)
        gv[yy[sel] // step, xx[sel] // step, 0] = ao_s
        gv[yy[sel] // step, xx[sel] // step, 1] = fl_s
        gi[yy[sel] // step, xx[sel] // step] = chart[sel]
        fy = (yy - step // 2) / step
        fx = (xx - step // 2) / step
        y0 = np.floor(fy).astype(np.int64)
        x0 = np.floor(fx).astype(np.int64)
        wy = (fy - y0).astype(np.float32)
        wx = (fx - x0).astype(np.float32)
        acc = np.zeros((n, 2), dtype=np.float32)
        ws = np.zeros(n, dtype=np.float32)
        for dy in (0, 1):
            for dx in (0, 1):
                yi = np.clip(y0 + dy, 0, gs - 1)
                xi = np.clip(x0 + dx, 0, gs - 1)
                w = ((wy if dy else 1 - wy) * (wx if dx else 1 - wx) + 1e-3) * (gi[yi, xi] == chart)
                acc += gv[yi, xi] * w[:, None]
                ws += w
        out = acc / np.maximum(ws, 1e-6)[:, None]
        miss = np.nonzero(ws < 1e-6)[0]
        if len(miss):
            sub_ = miss[::max(len(miss) // 40000, 1)]
            a_m, f_m = cast(P[sub_], Nn[sub_])
            out[miss, 0], out[miss, 1] = float(a_m.mean()), float(f_m.mean())
            out[sub_, 0], out[sub_, 1] = a_m, f_m
        log("bake: grid samples", len(sel), "stragglers", len(miss), "ao mean %.2f" % float(out[:, 0].mean()))
        return out[:, 0], out[:, 1]

    # ------------------------------------------------------------------
    # the painter. Everything is laid out in metres on the body (or in cells of
    # a lattice wrapped round a limb), so the same paint comes out at any size.
    # ------------------------------------------------------------------
    FIELDS = ("P", "N", "dog", "heat", "lu", "lv", "cav", "girth", "isl", "ao", "fl", "px")
    PCAP = np.array([n.endswith("_c0") or n.endswith("_c1") for n in ISL_NAMES])
    NXB = np.maximum(np.round(PW / 0.21), 10.0).astype(np.float32)        # scales round each part
    for n_ in ("skull", "jaw", "neck"):
        if n_ in ISL_ID:
            NXB[ISL_ID[n_]] = round(float(NXB[ISL_ID[n_]]) * 1.6)

    def pid_of(*names):
        return [ISL_ID[n] for n in names if n in ISL_ID]

    def is_part(t, *names):
        m = np.zeros(t.n, dtype=bool)
        for i in pid_of(*names):
            m |= t.isl == i
        return m

    def is_pref(t, *prefixes):
        m = np.zeros(t.n, dtype=bool)
        for i, nm in enumerate(ISL_NAMES):
            if nm.startswith(prefixes):
                m |= t.isl == i
        return m

    class Tx:
        """A set of texels and what is known about the surface under each."""

        def __init__(self, **kw):
            for k, v in kw.items():
                setattr(self, k, v)
            self.n = len(self.P)
            self._v1 = None

        def sub(self, m):
            return Tx(**{k: getattr(self, k)[m] for k in FIELDS})

        def v1(self):
            """v along the part, measured in girths."""
            if self._v1 is None:
                out = self.lv * PH[self.isl] / np.maximum(PW[self.isl], 0.05)
                for pid in np.unique(self.isl):
                    tab = PTAB.get(int(pid))
                    if tab is not None:
                        m = self.isl == pid
                        out[m] = np.interp(self.lv[m], tab[0], tab[1])
                self._v1 = out.astype(np.float32)
            return self._v1

        def q(self, twist=None):
            """Seamless metres on a cylinder of the local girth: noise stretched along
            its z runs along the limb."""
            th = 2 * math.pi * self.lu
            R = np.maximum(self.girth, 0.3) / (2 * math.pi)
            if twist is not None:
                th = th + twist / R
            Q = np.stack([R * np.cos(th) + 13.7 * self.isl, R * np.sin(th), self.lv * PH[self.isl]], axis=1)
            cap = PCAP[self.isl]
            if cap.any():
                Q[cap] = self.P[cap]
            return Q.astype(np.float32)

    def lat_raw(lu, v1, pid, nx, seed, jit=0.7, aspect=1.0):
        """A jittered brick lattice wrapped round a part, nx cells round it. Returns
        distance to the cell edge and to its centre (in cells), a random per cell,
        the offset from the centre and the centre itself."""
        n = len(lu)
        nx = np.maximum(np.round(nx), 3.0)
        gx = lu * nx
        gy = v1 * nx / aspect
        ix, iy = np.floor(gx), np.floor(gy)
        f1 = np.full(n, 9.0, dtype=np.float32)
        f2 = f1.copy()
        rr = np.zeros(n, dtype=np.float32)
        ox, oy, ccx, ccy = rr.copy(), rr.copy(), rr.copy(), rr.copy()
        for dy in (-1, 0, 1):
            cy = iy + dy
            sh = 0.5 * np.mod(cy, 2.0)
            for dx in (-2, -1, 0, 1):
                cx = ix + dx
                cxm = np.mod(cx, nx)
                px = cx + sh + 0.5 + jit * (h3(cxm, cy, pid, seed) - 0.5)
                py = cy + 0.5 + jit * (h3(cxm, cy, pid, seed + 3) - 0.5)
                ex, ey = gx - px, gy - py
                dd = np.sqrt(ex * ex + ey * ey)
                cl = dd < f1
                f2 = np.where(cl, f1, np.minimum(f2, dd))
                rr = np.where(cl, h3(cxm, cy, pid, seed + 7), rr)
                ox, oy = np.where(cl, ex, ox), np.where(cl, ey, oy)
                ccx, ccy = np.where(cl, px, ccx), np.where(cl, py, ccy)
                f1 = np.where(cl, dd, f1)
        return (f2 - f1) * 0.5, f1, rr, ox, oy, ccx, ccy

    def lat(t, nx, seed, jit=0.7, aspect=1.0):
        return lat_raw(t.lu, t.v1(), t.isl.astype(np.float32), nx, seed, jit, aspect)

    def cells_m(t, size, seed, jit=0.7):
        """The same lattice with cells about `size` metres across. Returns edge and
        centre distance in metres and the per cell random."""
        nx = np.maximum(np.round(PW[t.isl] / size), 3.0)
        e, f1, rr, ox, oy, cx, cy = lat(t, nx, seed, jit)
        cs = t.girth / nx
        return e * cs, f1 * cs, rr

    def fire(T):
        """Black body ramp, 0 cold crust to 1 white."""
        c = mix(C(0.02, 0.012, 0.01), C(0.30, 0.012, 0.0), sstep(0.0, 0.22, T))
        c = mix(c, C(0.92, 0.17, 0.01), sstep(0.2, 0.45, T))
        c = mix(c, C(1.0, 0.50, 0.04), sstep(0.42, 0.66, T))
        c = mix(c, C(1.0, 0.84, 0.30), sstep(0.64, 0.86, T))
        return mix(c, C(1.0, 0.985, 0.86), sstep(0.84, 1.0, T))

    def ulcers(t, size, seed, frac):
        """Open sores. Returns (crater, scab ring, pale ring, halo) weights."""
        e, d, rr = cells_m(t, size, seed, 0.8)
        on = rr < frac
        r = size * (0.07 + 0.20 * ((rr * 977.0) % 1.0) ** 2)
        x = np.where(on, d / r, 9.0) + 0.9 * (fbm(t.P, 2.2 / size, 3, seed + 1) - 0.5)
        return sstep(0.55, 0.3, x), sstep(0.4, 0.6, x) * sstep(0.95, 0.7, x) * 0.7, \
            sstep(0.8, 0.95, x) * sstep(1.3, 1.0, x) * 0.5, sstep(2.2, 0.9, x) * 0.6

    # ---------------- lizard hide ----------------
    def scale_skin(t, sick):
        P, N = t.P, t.N
        pid = t.isl.astype(np.float32)
        nxb = NXB[t.isl].copy()
        cs = t.girth / nxb
        big = fbm(P, 0.17, 2, 207)
        grain = fbm(P, 20.0, 1, 215)
        dors = (-0.5 * N[:, 1] + 0.35 * N[:, 2] - 0.4 * N[:, 0] + 1.6 * (big - 0.5)
                + 0.5 * np.clip(t.cav, -0.6, 0.6))
        e, f1, rr, ox, oy, ccx, ccy = lat(t, nxb, 5)
        pm = (dors > 0.32) & ~is_pref(t, "toe_", "finger_")
        if pm.any():                    # plates on the back and the outsides of the limbs: three scales wide, keeled
            e2, f12, rr2, ox2, oy2, cx2, cy2 = lat(t.sub(pm), nxb[pm] / 3.0, 15, jit=0.5, aspect=1.25)
            e[pm], f1[pm], rr[pm], ox[pm], oy[pm] = e2, f12, rr2, ox2, oy2
            ccx[pm], ccy[pm] = cx2 * 3.0, cy2 * 3.75
            cs[pm] = cs[pm] * 3.0
        gm = (dors < -0.5) & ~pm
        if gm.any():                    # beads in the folds and underneath
            e2, f12, rr2, ox2, oy2, cx2, cy2 = lat(t.sub(gm), nxb[gm] * 1.9, 25)
            e[gm], f1[gm], rr[gm], ox[gm], oy[gm] = e2, f12, rr2, ox2, oy2
            ccx[gm], ccy[gm] = cx2 / 1.9, cy2 / 1.9
            cs[gm] = cs[gm] / 1.9
        uc, vc = ccx / nxb, ccy / nxb
        W3 = np.stack([np.cos(2 * math.pi * uc) + 7.3 * pid, np.sin(2 * math.pi * uc), vc * 2.2], axis=1).astype(np.float32)
        nb = fbm(W3, 1.3, 2, 211)
        band = np.sin(vc * 2 * math.pi * 1.15 + 5.0 * (nb - 0.5))
        fo = lat_raw(uc, vc, pid, nxb / 6.5, 35, jit=0.55)[1]
        ring = sstep(0.20, 0.25, fo) * sstep(0.42, 0.37, fo) * (band > 0.05)
        tone = np.clip(0.30 + 0.45 * rr + 0.6 * (nb - 0.5) - 0.38 * sstep(0.0, -0.5, band), 0, 1)
        c = mix(C(0.040, 0.052, 0.045), C(0.150, 0.165, 0.105), tone)
        c = mix(c, C(0.56, 0.52, 0.32) * (0.8 + 0.3 * rr)[:, None], ring * 0.85)
        under = sstep(0.1, 0.8, 0.6 * N[:, 1] - 0.5 * N[:, 2] + 0.3 * N[:, 0])
        hd_ = is_part(t, "skull", "jaw", "neck")
        c = mix(c, C(0.34, 0.31, 0.19) * (0.75 + 0.5 * rr)[:, None], under * np.where(hd_, 0.15, 0.5))
        # each scale is a low dome: dark at its edge, lit on its upper side
        sg = PSGN[t.isl]
        rim = sstep(0.0, 0.13, e)
        up = oy * sg
        c = c * ((0.50 + 0.50 * rim) * (1.0 + 0.30 * np.clip(up * 2.2, -1, 1) * (1 - 0.5 * rim)))[:, None]
        sheen = sstep(0.20, 0.05, np.hypot(ox, oy - 0.16 * sg)) * rim
        c = c + (0.07 * sheen)[:, None] * C(0.9, 1.0, 0.8)
        keel = pm * sstep(0.09, 0.02, np.abs(ox)) * sstep(0.45, 0.2, np.abs(oy))
        c = c * (1.0 + 0.3 * keel)[:, None] * (0.88 + 0.24 * grain)[:, None]
        # close to: every scale is pitted, creased and scuffed
        fine = (t.px < 0.014).astype(np.float32)
        e_u = cells_m(t, 0.034, 27, 0.8)[0]
        c = c * (1.0 - 0.30 * fine * sstep(0.006, 0.002, e_u) * rim)[:, None]
        c = c * (1.0 + fine * 0.22 * (fbm(P, 75.0, 1, 29) - 0.5))[:, None]
        scuf = sstep(0.045, 0.015, np.abs(fbm(P, (9.0, 9.0, 2.0), 2, 31) - 0.5)) * sstep(0.5, 0.7, fbm(P, 1.7, 2, 33))
        c = mix(c, c * 1.5 + 0.035, scuf * 0.5 * rim)
        wear = sstep(0.52, 0.75, fbm(P, 1.1, 2, 213)) * sstep(0.34, 0.12, f1) * (dors > 0)
        c = mix(c, C(0.30, 0.30, 0.25), wear * 0.55)
        # the skin between the scales
        gw = np.maximum(0.011, 1.15 * t.px) / cs
        gr = sstep(gw, gw * 0.3, e)
        mudz = sstep(6.0, 1.0, P[:, 2])
        c = mix(c, mix(C(0.012, 0.012, 0.010), C(0.17, 0.13, 0.085), mudz * 0.8), gr)
        # it is not well: it sheds in dead grey sheets, and scales have come away
        shed = sstep(0.57, 0.63, fbm(P, 0.33, 3, 217) + 0.22 * (rr - 0.5) + 0.25 * sick)
        lum = c.mean(axis=1, keepdims=True)
        c = mix(c, lum * C(1.5, 1.5, 1.4) + C(0.10, 0.10, 0.09), shed * 0.7)
        c = c + (shed * sstep(0.10, 0.03, e) * (up > 0) * 0.22)[:, None] * C(1.0, 1.0, 0.9)
        r2 = (rr * 977.0) % 1.0
        gone = r2 > (0.992 - 0.22 * sick)
        raw = mix(C(0.10, 0.02, 0.02), C(0.36, 0.10, 0.09), sstep(0.0, 0.3, e)) * (0.7 + 0.5 * grain)[:, None]
        c = np.where(gone[:, None], raw, c)
        mud = sstep(3.5, 0.6, P[:, 2]) * sstep(0.38, 0.55, fbm(P, 1.2, 3, 219))
        e_m = cells_m(t, 0.13, 63)[0]
        mc = C(0.22, 0.175, 0.115) * (0.8 + 0.4 * grain)[:, None] * (0.55 + 0.45 * rim)[:, None]
        mc = mc * (1.0 + 0.3 * (fbm(P, 60.0, 1, 65) - 0.5))[:, None]
        mc = mix(mc, mc * 0.4, sstep(np.maximum(0.008, 1.1 * t.px), 0.003, e_m))
        c = mix(c, mc, mud * 0.75)
        return c, e, rr, cs

    # ---------------- hound hide ----------------
    def fur_skin(t, bare_bias):
        P, N = t.P, t.N
        Q0 = t.q()
        sw = fbm(Q0, 0.22, 2, 301) - 0.5
        Q = t.q(twist=2.6 * sw)
        # A short, harsh hound coat, drawn at the size a man standing at the foot sees:
        # hairs two texels wide and a hand or two long, lying along the limb; they
        # stick together in spikes a hand wide with the dark skin showing in the
        # partings; the spikes gather into swirls. No lattice anywhere in it.
        fq = np.minimum(56.0, 0.46 / np.maximum(t.px, 1e-4))[:, None]
        s_f = fbm(Q * (fq * np.array([[1.0, 1.0, 0.085]], dtype=np.float32)), 1.0, 2, 303)
        cl_ = fbm(Q, (10.5, 10.5, 1.25), 2, 305)
        s_m = 1.0 - np.abs(2.0 * cl_ - 1.0)                # ridged: the spikes of stuck hair
        s_m = np.clip(s_m * 1.25 + 0.35 * (fbm(Q, (3.2, 3.2, 0.8), 2, 306) - 0.5), 0, 1)
        part_ = sstep(0.30, 0.12, s_m)                   # the partings between them
        s_c = fbm(Q, (1.5, 1.5, 0.45), 2, 307)           # where it is matted and where it is thin
        grain = fbm(P, 20.0, 1, 215)
        v = 0.50 * s_f + 0.50 * s_m
        a1, a2 = sstep(0.26, 0.46, v), sstep(0.46, 0.70, v)
        light = mix(mix(C(0.30, 0.245, 0.185), C(0.56, 0.50, 0.39), a1), C(0.80, 0.76, 0.65), a2)
        dark = mix(mix(C(0.05, 0.04, 0.04), C(0.13, 0.11, 0.095), a1), C(0.25, 0.215, 0.18), a2)
        tone = fbm(P, 0.13, 3, 45)
        c = mix(light, dark, sstep(0.60, 0.65, tone + 0.10 * (s_m - 0.5)))
        c = c * (1.0 - 0.50 * part_)[:, None]
        low = sstep(16.0, 4.0, P[:, 2])
        stain = sstep(0.4, 0.7, fbm(P, 0.5, 2, 309)) * (0.3 + 0.7 * low)
        c = c * mix(C(1.0, 1.0, 1.0), C(0.84, 0.70, 0.50), stain * 0.6)
        mt = sstep(0.56, 0.66, s_c)                      # matted with grease and old blood
        c = mix(c, c * C(0.60, 0.53, 0.45) + (0.10 * sstep(0.62, 0.8, s_f) * sstep(0.5, 0.8, s_m))[:, None], mt * 0.75)
        # the skin under it
        lich = sstep(0.35, 0.65, fbm(P, 0.6, 2, 311))
        sk = mix(C(0.57, 0.46, 0.42), C(0.37, 0.32, 0.31), lich) * (0.9 + 0.2 * grain)[:, None]
        sk = sk * (1.0 + (t.px < 0.014) * 0.2 * (fbm(P, 75.0, 1, 29) - 0.5))[:, None]
        e_c, d_c, r_c = cells_m(t, 0.085, 41, 0.8)
        gw = np.maximum(0.006, 1.1 * t.px)
        crack = sstep(gw, gw * 0.3, e_c)
        sk = mix(sk, sk * C(0.42, 0.34, 0.34), crack * (0.45 + 0.5 * lich))
        sk = mix(sk, C(0.20, 0.11, 0.10), sstep(0.016, 0.008, d_c) * (t.px < 0.012) * 0.6)     # follicles
        fold = sstep(-0.08, -0.5, t.cav)
        sk = sk * (1.0 - 0.3 * fold * (0.5 + 0.5 * np.sin(t.lv * PH[t.isl] * 38.0 + 6.0 * s_c)))[:, None]
        scab = sstep(0.60, 0.66, fbm(P, 1.4, 3, 313))
        sk = mix(sk, mix(C(0.27, 0.15, 0.09), C(0.56, 0.44, 0.22), sstep(0.5, 0.8, grain)), scab * 0.85)
        cr, sr, pr, hl = ulcers(t, 1.6, 51, 0.035)
        sk = mix(sk, C(0.66, 0.34, 0.31), hl * 0.3)
        sk = mix(sk, C(0.70, 0.60, 0.52), pr * 0.35)
        sk = mix(sk, C(0.15, 0.06, 0.04), sr)
        sk = mix(sk, mix(C(0.20, 0.02, 0.02), C(0.52, 0.07, 0.05), grain), cr)
        sk = sk + (cr * sstep(0.78, 0.86, s_f) * 0.5)[:, None] * C(1.0, 0.8, 0.75)                # wet
        cavk = np.where(is_part(t, "skull", "ear"), 0.3, 1.0)       # the head is all ridges: do not skin it for that
        thin = np.clip(sstep(0.44, 0.30, s_c) + 0.7 * cavk * sstep(0.2, 0.7, t.cav), 0, 1)
        c = mix(c, sk * 0.92, thin * (1 - a2) * 0.85)
        bare = sstep(0.50, 0.57, fbm(P, 0.24, 3, 41) + 0.22 * (s_m - 0.5) + 0.22 * cavk * sstep(0.25, 0.8, t.cav)
                     + bare_bias + 0.10 * hl)
        c = mix(c, sk, bare)
        # filth: dried mud to the hocks, cracked where it is thick
        # filth: dried mud to the hocks, caked into the hair, cracked only where it is thick
        mudn = fbm(P, 0.9, 3, 315) + 0.15 * (s_m - 0.5)
        mud = sstep(5.0, 0.9, P[:, 2]) * sstep(0.44, 0.72, mudn)
        e_m = cells_m(t, 0.2, 61)[0]
        mc = C(0.27, 0.215, 0.15) * (0.75 + 0.5 * grain)[:, None] * (0.8 + 0.4 * s_f)[:, None]
        thick = sstep(0.62, 0.8, mudn) * sstep(2.5, 0.8, P[:, 2])
        mc = mix(mc, mc * 0.55, sstep(np.maximum(0.008, 1.1 * t.px), 0.003, e_m) * thick)
        c = mix(c, mc, mud * 0.7)
        # the feet: bare knuckles, and black pads on the side they stand on
        dg = is_pref(t, "toe_dog", "finger_dog")
        if dg.any():
            und = sstep(0.55, 0.62, t.lu) * sstep(0.95, 0.88, t.lu)             # the pad side of each toe
            knk = 0.5 - 0.5 * np.cos(t.lv * 2 * math.pi * 3.0)                 # 0 at each knuckle, 1 on the bones
            wr = sstep(0.25, 0.0, knk) * (1 - und)
            c = mix(c, sk * (0.85 + 0.15 * np.sin(t.lv * PH[t.isl] * 60.0 + 4.0 * s_c)[:, None]), dg[:, None] * (wr * 0.45)[:, None])
            padm = dg * und * sstep(0.42, 0.56, t.lv)
            pc = mix(C(0.07, 0.06, 0.057), C(0.25, 0.21, 0.19), sstep(0.45, 0.8, fbm(P, 2.5, 2, 317)))
            pc = mix(pc, C(0.36, 0.09, 0.08), crack * 0.8)
            c = mix(c, pc * (0.8 + 0.4 * grain)[:, None], padm)
            c = mix(c, C(0.10, 0.07, 0.065), dg * sstep(0.90, 0.99, t.lv) * 0.8)   # the nail bed
        return c, s_f, s_m, bare

    def seam_dist(t, h):
        """Metres from the join, from the slope of the field across the surface."""
        N = t.N
        t1 = np.cross(N, np.array([[0.0, 0.0, 1.0]], dtype=np.float32))
        t1 = t1 / np.maximum(np.linalg.norm(t1, axis=1, keepdims=True), 1e-4)
        t2 = np.cross(N, t1)
        e = 0.12
        h1 = hide_field((t.P + t1 * e).astype(np.float32), t.dog)[0]
        h2 = hide_field((t.P + t2 * e).astype(np.float32), t.dog)[0]
        g = np.sqrt(((h1 - h) / e) ** 2 + ((h2 - h) / e) ** 2)
        return np.abs(h) / np.maximum(g, 0.10)

    HINV = np.array(M_HEAD.inverted(), dtype=np.float64)
    WOFF = np.array((G.shift.x, G.shift.y, G.shift.z - zmin), dtype=np.float64)

    def head_q(P):
        d = P.astype(np.float64) - WOFF[None, :]
        return (d @ HINV[:3, :3].T + HINV[:3, 3][None, :]).astype(np.float32)

    SK_Y = np.array([r_["c"].y for r_ in skull.rings], dtype=np.float32)
    SK_VF = np.array(skull.vf, dtype=np.float32)
    JW_Y = np.array([r_["c"].y for r_ in jaw.rings], dtype=np.float32)
    JW_VF = np.array(jaw.vf, dtype=np.float32)
    HU_VF = np.array(hump.vf, dtype=np.float32)
    HU_S = np.arange(len(hump.vf), dtype=np.float32)
    LIGS = LIG_S * 2.0
    EYE_D = [np.array(tuple(G.eyes[z][0]), dtype=np.float32) for z in ("eye_dog", "eye_liz")]
    EYE_R = [G.eyes[z][2] for z in ("eye_dog", "eye_liz")]
    HFWD = np.array(tuple((M_HEAD.to_3x3() @ Vector((0.0, 1.0, 0.0))).normalized()), dtype=np.float32)
    TEARV = np.array(tuple((M_HEAD.to_3x3() @ Vector((0.30, 0.55, -0.78))).normalized()), dtype=np.float32)
    DEYE = [np.array(tuple(e_[0]), dtype=np.float32) for e_ in DEAD_EYES]

    def P_hide(t):
        P, N = t.P, t.N
        n = t.n
        h, n1, n2 = hide_field(P, t.dog)
        grain = fbm(P, 20.0, 1, 215)
        n3 = fbm(P, 1.6, 2, 37)
        ds = np.full(n, 6.0, dtype=np.float32)
        near = np.abs(h) < 0.62
        if near.any():
            ds[near] = seam_dist(t.sub(near), h[near])
        ds = np.where(near, ds, np.maximum(np.abs(h) / 0.2, 3.0))
        isdog = h > 0
        wv = 0.7 + 2.3 * fbm(P, 0.45, 2, 401)             # how far the wound gapes here
        dw = ds / wv
        # --- the two skins ---
        sick = sstep(1.6, 0.3, ds)
        col = np.zeros((n, 3), dtype=np.float32)
        s_f = np.zeros(n, dtype=np.float32)
        s_m = np.zeros(n, dtype=np.float32)
        e_s = np.ones(n, dtype=np.float32)
        r_s = np.zeros(n, dtype=np.float32)
        fm = isdog | (ds < 1.8)
        lm = (~isdog) | (ds < 1.8)
        furc = np.zeros((n, 3), dtype=np.float32)
        lizc = np.zeros((n, 3), dtype=np.float32)
        if fm.any():
            _hd = is_part(t, "skull", "ear")[fm]
            furc[fm], s_f[fm], s_m[fm], _b = fur_skin(t.sub(fm), 0.30 * sstep(1.5, 0.3, ds[fm]) * (1.0 - 0.6 * _hd) - 0.24 * _hd)
        if lm.any():
            lizc[lm], e_s[lm], r_s[lm], _cs = scale_skin(t.sub(lm), sick[lm])
        col = np.where(isdog[:, None], furc, lizc)
        # --- the two skins fight across the join: scales erupt through the coat,
        # hair comes up between the scales
        r2 = (r_s * 613.0) % 1.0
        erupt = isdog & (ds < 1.8) & (r2 > 0.80 + 0.11 * ds) & (e_s > 0.03)
        ec = lizc * 1.15 + (sstep(0.14, 0.03, e_s) * 0.45)[:, None] * C(0.75, 0.10, 0.08)
        col = np.where(erupt[:, None], ec, col)
        tuft = (~isdog) & (ds < 1.6) & (s_f > 0.60 + 0.07 * ds) & (s_m > 0.5)
        col = np.where(tuft[:, None], furc * 0.9, col)
        # --- the join itself: it never healed ---
        infl = sstep(1.7, 0.3, dw)
        col = mix(col, np.where(isdog[:, None], C(0.66, 0.30, 0.27), C(0.30, 0.10, 0.13)) * (0.85 + 0.3 * grain)[:, None],
                  infl * np.where(isdog, 0.62, 0.45) * (1.0 - 0.45 * is_part(t, "skull")))
        # skin drawn tight toward it
        pull = sstep(0.42, 0.5, np.abs(np.sin(fbm(P, 0.28, 2, 403) * 150.0))) * sstep(1.3, 0.3, dw) * isdog
        col = col * (1.0 - 0.22 * pull)[:, None]
        # the lip: rolled, shiny, proud of the wound
        lip = sstep(0.42, 0.30, dw) * sstep(0.14, 0.22, dw)
        col = mix(col, np.where(isdog[:, None], C(0.80, 0.52, 0.48), C(0.42, 0.40, 0.33)), lip * 0.7)
        heal = sstep(0.52, 0.62, fbm(P, 0.38, 2, 405))        # stretches that closed over as scar
        rej = sstep(0.46, 0.36, fbm(P, 0.31, 2, 407))         # stretches that are rejecting
        raww = sstep(0.22, 0.15, dw)
        fib = 0.5 + 0.5 * np.sin(fbm(P, 0.9, 2, 409) * 90.0 + P[:, 2] * 9.0)
        rawc = mix(C(0.34, 0.035, 0.03), C(0.62, 0.11, 0.08), fib * 0.7 + 0.3 * grain)
        scar = mix(C(0.74, 0.55, 0.52), C(0.56, 0.36, 0.36), fib) * (0.9 + 0.2 * grain)[:, None]
        slough = mix(C(0.66, 0.58, 0.27), C(0.36, 0.33, 0.14), n3)
        wc = mix(rawc, scar, heal)
        wc = mix(wc, slough, rej * (1 - heal) * sstep(0.08, 0.16, dw) * 0.9)
        col = mix(col, wc, raww)
        deep = sstep(0.075, 0.035, dw) * (1 - heal)
        col = mix(col, C(0.07, 0.008, 0.01), deep)
        wetg = sstep(0.80, 0.88, fbm(P, 26.0, 1, 411)) * raww * (1 - heal)
        col = col + (wetg * 0.55)[:, None] * C(1.0, 0.82, 0.78)
        # serum and old blood run down from it
        run = sstep(0.50, 0.66, fbm(P, (3.0, 3.0, 0.16), 2, 413)) * sstep(2.6, 0.2, dw) * (1 - raww)
        col = mix(col, C(0.16, 0.035, 0.03), run * 0.5)
        # --- sutures (the trunk only) ---
        tors = is_part(t, "torso")
        sm = np.nonzero(tors & (ds < 2.2))[0]
        if len(sm) and len(ST_C):
            Ps = P[sm]
            lo_, hi_ = Ps.min(axis=0) - 0.8, Ps.max(axis=0) + 0.8
            cs_ = col[sm]
            for j in np.nonzero(np.all((ST_C > lo_) & (ST_C < hi_), axis=1))[0]:
                dv = Ps - ST_C[j][None, :]
                near_ = np.nonzero(np.sum(dv * dv, axis=1) < (ST_L[j] + 0.22) ** 2)[0]
                if len(near_) == 0:
                    continue
                dvv = dv[near_]
                ta = dvv @ ST_D[j]
                tcl = np.clip(ta, -ST_L[j], ST_L[j])
                dc = np.linalg.norm(dvv - tcl[:, None] * ST_D[j][None, :], axis=1)
                de = np.minimum(np.linalg.norm(dvv - ST_L[j] * ST_D[j][None, :], axis=1),
                                np.linalg.norm(dvv + ST_L[j] * ST_D[j][None, :], axis=1))
                cc = cs_[near_]
                px_ = t.px[sm][near_]
                cc = mix(cc, C(0.62, 0.20, 0.18), sstep(0.26, 0.10, de) * 0.7)          # the punctures are sore
                cc = mix(cc, C(0.05, 0.01, 0.012), sstep(0.09, 0.06, de))
                if ST_K[j] == 0:
                    rw = np.maximum(0.042, 1.2 * px_)
                    cord = sstep(rw, rw * 0.6, dc)
                    tw = 0.5 + 0.5 * np.sin(ta * 170.0 + dc * 120.0)
                    cc = mix(cc, cc * 0.45, sstep(rw * 2.6, rw, dc) * 0.5)                # the shadow it lies in
                    cc = mix(cc, mix(C(0.035, 0.03, 0.035), C(0.30, 0.27, 0.24), tw * 0.8), cord)
                else:                                                                    # torn through: a slit from each hole
                    slit = sstep(0.06, 0.025, dc) * sstep(0.22, 0.34, np.abs(ta) / ST_L[j]) * (np.abs(ta) < ST_L[j])
                    cc = mix(cc, C(0.40, 0.05, 0.045), slit * 0.9)
                cs_[near_] = cc
            col[sm] = cs_
        # --- emaciation on the hound's side of the trunk, painted to agree with the sculpt ---
        ang = (TA0 + 360.0 * t.lu) % 360.0
        klv = np.interp(t.lv, TVF, TKL)
        angu = np.where(ang > 180.0, ang, ang + 360.0)
        rph = (klv - 0.1 + 0.0136 * (angu - 325.0) - 4.9) / 0.72
        ribm = (tors * sstep(-0.6, 0.0, rph) * sstep(5.6, 5.0, rph) * sstep(286.0, 300.0, angu)
                * sstep(392.0, 372.0, angu) * isdog)
        ribl = 0.5 + 0.5 * np.cos(2 * math.pi * rph)
        col = col * (1.0 - 0.30 * ribm * (1 - ribl))[:, None] + (0.05 * ribm * sstep(0.6, 1.0, ribl))[:, None]
        nearb = sstep(6.0, 1.5, np.abs(ang - (289.0 + 0.6 * klv)))
        kph = 0.5 + 0.5 * np.cos(2 * math.pi * (klv - 1.3) / 0.5)
        w = tors * nearb * sstep(1.0, 1.4, klv) * sstep(11.2, 10.6, klv)
        col = col * (1.0 - 0.28 * w * (1 - kph))[:, None] + (0.09 * w * sstep(0.55, 1.0, kph))[:, None]
        col = col * (1.0 - 0.25 * sstep(-0.05, -0.7, t.cav))[:, None]
        thin = sstep(0.25, 0.9, t.cav) * isdog * np.where(is_part(t, "skull"), 0.35, 1.0)
        col = mix(col, col * 1.1 + C(0.10, 0.045, 0.04), thin * 0.45)
        # --- the furnace has cooked everything round it ---
        dF = np.linalg.norm(P - FO[None, :], axis=1)
        rd = np.full(n, 30.0, dtype=np.float32)
        nb_ = np.nonzero(dF < 13.0)[0]
        if len(nb_):
            for c0 in range(0, len(nb_), 20000):
                ii = nb_[c0:c0 + 20000]
                rd[ii] = np.sqrt(np.min(np.sum((P[ii][:, None, :] - RIMP[None, :, :]) ** 2, axis=2), axis=1))
        if len(RIMS):
            cb_ = RIMS.mean(axis=0)
            nb2 = np.nonzero(np.linalg.norm(P - cb_[None, :], axis=1) < 16.0)[0]
            for c0 in range(0, len(nb2), 20000):
                ii = nb2[c0:c0 + 20000]
                dS = np.sqrt(np.min(np.sum((P[ii][:, None, :] - RIMS[None, :, :]) ** 2, axis=2), axis=1))
                rd[ii] = np.minimum(rd[ii], dS * 2.2 + 0.1)
        rdn = rd + 0.9 * (fbm(P, 0.8, 3, 351) - 0.5) + 0.35 * (n3 - 0.5)
        plume = np.clip((P[:, 2] - FO[2]) / 6.0, 0, 1.4)                     # soot climbs
        soot = sstep(5.5 + 3.0 * plume, 1.8, rdn)
        col = col * (1.0 - 0.55 * soot)[:, None]
        cook = sstep(3.2, 1.4, rdn)
        e_b, d_b, r_b = cells_m(t, 0.26, 71, 0.8)
        blis = sstep(0.66, 0.72, fbm(P, 3.4, 3, 73)) * isdog
        ck = np.where(isdog[:, None], mix(C(0.33, 0.13, 0.10), C(0.16, 0.07, 0.06), n3),
                      col * 0.5 + C(0.03, 0.025, 0.02))
        ck = mix(ck, C(0.74, 0.60, 0.42), blis * 0.8)
        ck = mix(ck, C(0.45, 0.07, 0.05), sstep(0.76, 0.80, fbm(P, 3.4, 3, 73)) * isdog)   # burst ones
        col = mix(col, ck, cook * 0.9)
        char = sstep(1.5, 0.7, rdn)
        e_k, d_k, r_k = cells_m(t, 0.14, 81, 0.8)
        kc = mix(C(0.028, 0.024, 0.024), C(0.10, 0.095, 0.09), sstep(0.55, 0.8, r_k) * grain * 1.4)
        gwk = np.maximum(0.008, 1.1 * t.px)
        emb = sstep(gwk, gwk * 0.3, e_k)
        emb = emb * sstep(0.45, 0.7, fbm(P, 1.4, 2, 353))
        kc = mix(kc, mix(C(0.28, 0.02, 0.01), C(1.0, 0.36, 0.03), sstep(0.9, 0.2, rdn)), emb * sstep(1.1, 0.3, rdn))
        col = mix(col, kc, char)
        col = col + C(1.0, 0.42, 0.05) * (sstep(0.72, 1.0, t.heat) * 0.9)[:, None]
        # the light of it through the hound's starved flank, between the ribs
        col = col + C(0.95, 0.20, 0.03) * (0.32 * ribm * (1 - ribl) * sstep(11.0, 3.0, dF))[:, None]
        # --- the wire round the dead neck is poisoning the shoulder ---
        dj = np.linalg.norm(P - JN[None, :], axis=1)
        hu = is_part(t, "hump")
        s_h = np.interp(t.lv, HU_VF, HU_S)
        dead = hu * sstep(LIGS - 0.1, LIGS + 0.5, s_h)
        live = 1.0 - dead
        vein = sstep(0.030, 0.010, np.abs(fbm(P, 0.5, 3, 341) - 0.5)) * sstep(7.5, 2.0, dj) * live
        col = mix(col, C(0.045, 0.03, 0.07), vein * 0.75)
        col = mix(col, C(0.30, 0.11, 0.18), sstep(4.0, 1.2, dj) * live * 0.45)
        if hu.any():
            # the dead head: grey, sunk onto its bones, slipping, blood settled in the snout
            lum = col.mean(axis=1, keepdims=True)
            dc_ = lum * C(1.1, 1.05, 1.1) + C(0.27, 0.25, 0.235)
            bone_ = sstep(0.10, 0.55, t.cav)                                   # skin shrunk tight over every ridge
            dc_ = mix(dc_, C(0.70, 0.66, 0.54) * (0.85 + 0.3 * grain)[:, None], bone_ * 0.8)
            dc_ = dc_ * (1.0 - 0.35 * sstep(0.03, 0.012, np.abs(fbm(P, (2.0, 2.0, 7.0), 3, 333) - 0.5)))[:, None]   # creased like paper
            dc_ = dc_ * (1.0 - 0.72 * sstep(-0.03, -0.5, t.cav))[:, None]       # and fallen into every hollow
            sl_ = fbm(P, 1.25, 3, 331)
            slip = sstep(0.62, 0.66, sl_)
            dc_ = mix(dc_, C(0.33, 0.20, 0.17) * (0.85 + 0.3 * grain)[:, None], slip * 0.75)   # where the skin has slipped off the meat
            dc_ = mix(dc_, C(0.10, 0.07, 0.065), sstep(0.60, 0.62, sl_) * (1 - slip) * 0.8)
            livor = sstep(JN[2] - 3.5, JN[2] - 9.0, P[:, 2])
            dc_ = mix(dc_, C(0.17, 0.08, 0.14), livor * 0.6)                    # the blood has settled in the snout
            sag = 0.5 + 0.5 * np.sin(s_h * 7.0 + 1.6 * np.cos(2 * math.pi * t.lu))       # slack skin hangs in festoons
            dc_ = dc_ * (1.0 - 0.30 * sstep(0.55, 0.9, sag) * sstep(LIGS + 6.0, LIGS + 1.0, s_h))[:, None]
            a_s = ((360.0 * t.lu + 180.0) % 360.0) - 180.0                      # 0 on top of the skull, +-90 at the lip
            y_h = np.interp(s_h * 0.5 - NNK, np.arange(len(DSK_Y)), DSK_Y)      # metres down the skull
            onsk = sstep(-0.2, 0.3, s_h * 0.5 - NNK)
            aa = np.abs(a_s)
            # the lip: one row of long plates along the edge of the upper jaw, then the dried gum
            lab = onsk * sstep(74.0, 80.0, aa) * sstep(98.0, 93.0, aa) * sstep(0.9, 1.3, y_h)
            cellp = (y_h / 0.42 + 0.9 * (fbm(P, (0.2, 0.2, 0.9), 2, 337) - 0.5)) % 1.0        # no two plates the same length
            labc = mix(C(0.50, 0.47, 0.40), C(0.30, 0.285, 0.26), sstep(0.3, 0.8, fbm(P, 2.0, 2, 335)))
            labc = labc * (0.68 + 0.32 * sstep(0.0, 0.09, np.minimum(cellp, 1 - cellp)))[:, None]
            labc = labc * (0.75 + 0.25 * sstep(74.0, 86.0, aa))[:, None]
            dc_ = mix(dc_, labc * (0.85 + 0.3 * grain)[:, None], lab * 0.9)
            gumd = onsk * sstep(93.0, 97.0, aa) * sstep(112.0, 104.0, aa) * sstep(0.9, 1.3, y_h)
            dc_ = mix(dc_, mix(C(0.075, 0.045, 0.04), C(0.26, 0.17, 0.12), grain), gumd * 0.9)   # shrunk back from the roots
            # the table of the skull: skin dried onto the bone, paler along every edge
            tab = onsk * sstep(44.0, 30.0, aa) * sstep(4.4, 3.4, y_h)
            dc_ = mix(dc_, C(0.56, 0.53, 0.46) * (0.8 + 0.4 * grain)[:, None], tab * 0.35)
            for ec_ in DEYE:
                de = np.linalg.norm(P - ec_[None, :], axis=1)
                # lids shrunk into the socket in rings of creases; nothing black, the depth is in the baked shadow
                ringl = 0.5 + 0.5 * np.sin(de * 26.0 + 2.0 * n3)
                dc_ = mix(dc_, C(0.21, 0.165, 0.16), sstep(1.1, 0.5, de) * 0.6)
                dc_ = dc_ * (1.0 - 0.35 * sstep(1.3, 0.5, de) * sstep(0.55, 0.9, ringl))[:, None]
                dc_ = mix(dc_, C(0.40, 0.27, 0.16), sstep(0.62, 0.5, de) * sstep(0.55, 0.7, n3) * 0.5)   # dried matter at the rim
            col = mix(col, dc_, dead)
            # where it joins: tied off, swollen on the living side, black on the dead side
            dl = s_h - LIGS
            sw = hu * sstep(-2.2, -0.2, dl) * sstep(0.1, -0.15, dl)
            col = mix(col, mix(C(0.46, 0.13, 0.17), C(0.62, 0.30, 0.26), grain), sw * 0.8)
            col = col + (sw * sstep(0.74, 0.84, fbm(P, 24.0, 1, 343)) * 0.3)[:, None]
            gang = hu * sstep(-0.05, 0.25, dl) * sstep(2.6, 0.7, dl)
            col = mix(col, C(0.055, 0.045, 0.05), gang * 0.85)
            groove = hu * sstep(0.34, 0.12, np.abs(dl))
            col = mix(col, mix(C(0.30, 0.03, 0.03), C(0.66, 0.58, 0.30), sstep(0.5, 0.7, n3)), groove)
        # --- the face of the hound ---
        skm = is_part(t, "skull")
        if skm.any():
            angs = (270.0 + 360.0 * t.lu) % 360.0
            ys = np.interp(t.lv, SK_VF, SK_Y)
            c0, r0 = EYE_D[0], EYE_R[0]
            de = np.linalg.norm(P - c0[None, :], axis=1) / r0
            # bare, creased skin round the eye; worry lines over it
            dvh = P - c0[None, :]
            ah_ = dvh @ HFWD
            de_al = np.sqrt((ah_ / 1.5) ** 2 + np.maximum(np.sum(dvh * dvh, axis=1) - ah_ * ah_, 0.0)) / r0
            col = mix(col, C(0.46, 0.34, 0.32) * (0.85 + 0.3 * grain)[:, None], skm * sstep(2.0, 1.2, de_al + 0.9 * (n3 - 0.5)) * 0.6)
            dvu = (P - c0[None, :])[:, 2] / r0
            wr = 0.5 + 0.5 * np.sin(de * 15.0 + 2.0 * n3)
            col = col * (1.0 - 0.30 * skm * sstep(2.5, 1.5, de) * sstep(0.6, 0.9, wr) * sstep(0.2, 0.9, dvu))[:, None]
            col = mix(col, C(0.13, 0.07, 0.07), skm * sstep(1.25, 0.95, de_al) * 0.75)
            # the tear track: wet, then crusted
            dv = P - c0[None, :]
            sa = dv @ TEARV
            la = np.linalg.norm(dv - sa[:, None] * TEARV[None, :], axis=1) / r0
            trk = skm * sstep(0.9, 1.4, sa / r0) * sstep(6.5, 2.5, sa / r0) * sstep(0.55, 0.2, la + 0.25 * (n3 - 0.5))
            col = mix(col, C(0.13, 0.075, 0.055), trk * 0.85)
            col = mix(col, C(0.52, 0.40, 0.24), skm * sstep(0.25, 0.4, la) * sstep(0.6, 0.45, la) * sstep(1.2, 2.0, sa / r0)
                      * sstep(6.0, 3.0, sa / r0) * 0.5)
            # the lizard's eye, too big for the socket: the rim split, crusted, weeping
            c1, r1 = EYE_D[1], EYE_R[1]
            d1 = np.linalg.norm(P - c1[None, :], axis=1) / r1
            col = mix(col, mix(C(0.36, 0.10, 0.09), C(0.40, 0.30, 0.18), sstep(0.6, 0.8, n3)), skm * sstep(1.7, 1.2, d1) * 0.8)
            col = mix(col, C(0.07, 0.03, 0.03), skm * sstep(1.3, 1.05, d1))
            rad = 0.5 + 0.5 * np.sin(np.arctan2(dv[:, 2], dv[:, 1] + 1e-6) * 9.0 + 3.0 * n3)
            col = col * (1.0 - 0.4 * skm * sstep(2.3, 1.3, d1) * sstep(0.7, 0.95, rad))[:, None]
            # muzzle: short pale hair, whisker pits, black lip on the dog's side
            mz = skm * sstep(4.0, 5.0, ys) * isdog
            e_w, d_w, r_w = cells_m(t, 0.33, 91, 0.45)
            col = mix(col, C(0.07, 0.045, 0.04), mz * sstep(0.06, 0.035, d_w) * (angs > 300) * 0.8)
            lipd = skm * sstep(309.0, 316.0, angs) * sstep(3.2, 3.8, ys)
            lc = mix(C(0.055, 0.04, 0.045), C(0.55, 0.33, 0.33), sstep(0.55, 0.7, fbm(P, 1.8, 2, 421)))
            col = mix(col, lc + (sstep(0.8, 0.9, fbm(P, 24.0, 1, 423)) * 0.25)[:, None], lipd)
            lipl = skm * sstep(232.0, 224.0, angs) * (angs > 200) * sstep(3.0, 3.6, ys)          # no lip left on this side
            col = mix(col, mix(C(0.50, 0.09, 0.08), C(0.72, 0.42, 0.36), n3), lipl * 0.9)
        # --- the collar has worn the neck raw ---
        nk = is_part(t, "neck")
        if nk.any():
            dcol = np.abs(t.lv - 0.5)
            col = mix(col, C(0.50, 0.38, 0.36) * (0.85 + 0.3 * grain)[:, None], nk * sstep(0.34, 0.2, dcol) * 0.8)
            col = mix(col, mix(C(0.34, 0.07, 0.06), C(0.56, 0.48, 0.28), sstep(0.6, 0.75, n3)),
                      nk * sstep(0.21, 0.165, dcol) * sstep(0.10, 0.135, dcol) * sstep(0.35, 0.6, fbm(P, 0.8, 2, 451)) * 0.9)
        # --- marks placed by hand ---
        for d in G.decals:
            dc = P - np.array(tuple(d["c"]), dtype=np.float32)
            nrm = d["n"]
            f_ = -nrm
            r_ = f_.cross(d["up"]).normalized()
            u_ = r_.cross(f_).normalized()
            if float(np.min(np.sum(dc * dc, axis=1))) > (2.0 * max(d["hu"], d["hv"]) + 1.0) ** 2:
                continue
            du = dc @ np.array(tuple(r_), dtype=np.float32)
            dv = dc @ np.array(tuple(u_), dtype=np.float32)
            dn = dc @ np.array(tuple(nrm), dtype=np.float32)
            ins = (np.abs(dn) < d["depth"])
            uu, vv = du / d["hu"], dv / d["hv"]
            if d["kind"] == "shave":
                wob = 0.06 * (n3 - 0.5)
                box = ins & (np.abs(uu) < 1 + wob) & (np.abs(vv) < 1 + wob)
                sk = mix(C(0.66, 0.52, 0.47), C(0.52, 0.36, 0.34), n2) * (0.9 + 0.2 * grain)[:, None]
                stub = sstep(0.62, 0.7, fbm(P, 30.0, 1, 431))
                sk = mix(sk, C(0.30, 0.24, 0.20), stub * 0.5)                               # stubble
                gu, gv = (uu * 3.0) % 1.0, (vv * 3.0) % 1.0
                dd_ = np.sqrt((gu - 0.5) ** 2 + (gv - 0.5) ** 2)
                sk = mix(sk, C(0.62, 0.22, 0.24), sstep(0.30, 0.12, dd_) * 0.6)             # each needle site bruised
                sk = mix(sk, C(0.16, 0.02, 0.03), sstep(0.07, 0.04, dd_))
                brd = (np.maximum(np.abs(uu), np.abs(vv)) > 0.92)
                sk = np.where(brd[:, None], sk * 0.6 + C(0.10, 0.10, 0.16) * 0.4, sk)
                if d["text"]:
                    tm = text_mask(d["text"], (uu + 0.8) / 1.6, (vv + 0.55) / 1.1)
                    sk = np.where(tm[:, None], sk * 0.3 + C(0.05, 0.05, 0.14), sk)
                col = np.where(box[:, None], sk, col)
            elif d["kind"] == "earhole":
                rr = np.sqrt(uu * uu + vv * vv)
                col = mix(col, C(0.30, 0.13, 0.12), ins * sstep(1.5, 1.0, rr) * 0.7)
                col = mix(col, C(0.02, 0.01, 0.01), ins * sstep(1.05, 0.8, rr))
            elif d["kind"] == "nostril":
                rr = np.sqrt(uu * uu + vv * vv)
                col = mix(col, C(0.02, 0.01, 0.01), ins * sstep(1.1, 0.8, rr))
                col = mix(col, C(0.34, 0.26, 0.17), ins * sstep(1.15, 1.3, rr) * sstep(1.7, 1.4, rr) * 0.5)
            elif d["kind"] == "tympanum":
                # the ear: a sunk drum of thin skin, split, with a dark slot behind it
                rr = np.sqrt(uu * uu + vv * vv)
                rr = rr + 0.35 * (n3 - 0.5)
                col = mix(col, C(0.13, 0.10, 0.095), ins * sstep(1.15, 0.7, rr) * 0.85)
                col = mix(col, C(0.035, 0.025, 0.025), ins * sstep(0.75, 0.3, np.hypot(uu * 1.3 + 0.15, vv)) * 0.9)
            elif d["kind"] == "scar":
                # an old cut that healed without help: a bald margin, a pale shiny ridge, the dots where it was tied
                tap = np.sqrt(np.clip(1.0 - vv * vv, 0.0, 1.0))
                wob = uu + 0.5 * (fbm(P, 1.3, 2, 461) - 0.5)
                au = np.abs(wob)
                on = ins * (np.abs(vv) < 1.0)
                col = mix(col, C(0.52, 0.38, 0.36) * (0.85 + 0.3 * grain)[:, None], on * sstep(1.0, 0.55, au / np.maximum(tap, 0.05)) * 0.85)
                col = mix(col, C(0.80, 0.68, 0.64), on * sstep(0.36, 0.18, au / np.maximum(tap, 0.05)) * 0.9)
                col = mix(col, C(0.36, 0.20, 0.20), on * sstep(0.10, 0.03, au / np.maximum(tap, 0.05)) * 0.6)
                if d["text"]:
                    ph = (vv * d["hv"] / 0.34) % 1.0
                    dot = np.hypot((ph - 0.5) * 0.34, (au - 1.35) * d["hu"])
                    col = mix(col, C(0.16, 0.07, 0.07), on * sstep(0.05, 0.03, dot) * 0.9)
            elif d["kind"] == "plate":
                # a steel plate screwed to the skull where they went in
                rq = np.maximum(np.abs(uu), np.abs(vv))
                col = mix(col, C(0.60, 0.40, 0.38), ins * sstep(1.9, 1.2, rq) * 0.8)        # scalp shaved and scarred round it
                col = mix(col, C(0.20, 0.035, 0.03), ins * sstep(1.25, 1.05, rq))
                pl = mix(C(0.30, 0.31, 0.33), C(0.34, 0.17, 0.08), sstep(0.45, 0.65, fbm(P, 3.0, 3, 441)))
                pl = pl * (0.75 + 0.5 * (0.5 + 0.5 * np.sin(du * 260.0)) * grain)[:, None]
                sd = np.sqrt((np.abs(uu) - 0.72) ** 2 + (np.abs(vv) - 0.68) ** 2)
                pl = mix(pl, C(0.62, 0.60, 0.56), sstep(0.16, 0.12, sd))
                pl = mix(pl, C(0.05, 0.05, 0.05), sstep(0.035, 0.02, np.abs((np.abs(uu) - 0.72) - (np.abs(vv) - 0.68))) * (sd < 0.12))
                pl = mix(pl, C(0.10, 0.03, 0.03), sstep(0.8, 1.0, rq) * 0.6)
                col = np.where((ins & (rq < 1.0))[:, None], pl, col)
        return col

    # ---------------- the furnace ----------------
    HEARTC = np.array(tuple(FURN.lerp(OPEN, 0.30)), dtype=np.float32)

    def P_glow(t):
        P = t.P
        pocket = np.array([ISL_NAMES[i].startswith("pocket_") for i in range(NPART)])[t.isl]
        dF = np.linalg.norm(P - HEARTC[None, :], axis=1)
        hot = np.where(pocket, 0.50 + 0.5 * t.heat, sstep(11.5, 2.0, dF))
        depth = np.where(pocket, sstep(0.15, 0.6, t.heat), sstep(0.0, 0.5, t.heat))
        # slag: dark plates cooling on the walls, the heat showing in the seams between
        # them; fewer and thinner toward the heart, where nothing can crust. Fullbright
        # faces show this paint at face value, with no lamp and no glow to help, so the
        # whole hollow is kept above orange and only the plates and the lip go dark.
        v1 = np.abs(fbm(P, 0.55, 3, 101) - 0.5) * 2.0
        v2 = np.abs(fbm(P, 1.5, 2, 105) - 0.5) * 2.0
        seamf = sstep(0.16, 0.02, v1) + 0.6 * sstep(0.10, 0.01, v2)
        plate = sstep(0.10, 0.34, v1) * (0.6 + 0.4 * sstep(0.3, 0.7, fbm(P, 2.4, 2, 107)))
        flame = fbm(P, (0.9, 0.9, 0.2), 3, 103)                # tongues of it climbing
        T = 0.52 + 0.40 * hot ** 1.2 + 0.30 * (flame - 0.5)
        T = T - 0.30 * plate * (1.0 - 0.85 * hot) + 0.20 * np.clip(seamf, 0, 1) * (1.0 - 0.5 * hot)
        T = T * (0.30 + 0.70 * depth)
        return fire(np.clip(T, 0, 1.1))

    def P_core(t):
        P = t.P
        T = 0.93 + 0.16 * (fbm(P, 1.1, 2, 97) - 0.5) - 0.30 * sstep(0.60, 0.68, fbm(P, 0.8, 3, 99))
        return fire(np.clip(T, 0, 1.1))

    def P_char(t):
        P, N = t.P, t.N
        dv = HEARTC[None, :] - P
        f = np.clip(np.sum(N * dv, axis=1) / np.maximum(np.linalg.norm(dv, axis=1), 1e-3), 0, 1)
        e, d, rr = cells_m(t, 0.3, 111, 0.8)
        c = mix(C(0.022, 0.018, 0.018), C(0.085, 0.07, 0.06), fbm(P, 3.0, 2, 113))
        vv = np.abs(fbm(P, 1.6, 3, 115) - 0.5)
        c = mix(c, fire(0.30 + 0.3 * rr), sstep(0.03, 0.006, vv) * 0.8)
        return mix(c, fire(0.60 * np.ones(t.n, dtype=np.float32)), f ** 2.5 * 0.7)

    def P_rim(t):
        # the cut edge of the body wall: skin, fat, meat, then char and ember
        n3 = fbm(t.P, 1.6, 2, 37)
        g = fbm(t.P, 20.0, 1, 215)
        v = t.lv + 0.12 * (n3 - 0.5)
        c = mix(C(0.20, 0.06, 0.05), C(0.66, 0.52, 0.30), sstep(0.04, 0.12, v) * sstep(0.30, 0.2, v))     # fat
        c = mix(c, mix(C(0.42, 0.07, 0.055), C(0.22, 0.03, 0.03), g), sstep(0.2, 0.32, v))               # meat
        c = mix(c, C(0.03, 0.022, 0.02), sstep(0.38, 0.6, v))                                            # char
        e, d, rr = cells_m(t, 0.2, 121, 0.8)
        vv = np.abs(fbm(t.P, 1.8, 3, 123) - 0.5)
        c = mix(c, fire(0.3 + 0.4 * sstep(0.6, 1.0, v)), sstep(0.035, 0.008, vv) * sstep(0.45, 0.75, v))
        return c + fire(0.5 * np.ones(t.n, dtype=np.float32)) * (0.55 * sstep(0.8, 1.0, v))[:, None]

    def P_flap(t):
        n3 = fbm(t.P, 1.6, 2, 37)
        c = mix(C(0.34, 0.13, 0.11), C(0.035, 0.028, 0.025), sstep(0.2, 0.85, t.lv + 0.2 * (n3 - 0.5)))
        c = c * (0.75 + 0.5 * fbm(t.P, 9.0, 2, 131))[:, None]
        return c + fire(0.45 * np.ones(t.n, dtype=np.float32)) * (0.5 * sstep(0.9, 1.0, t.lv))[:, None]

    def P_web(t):
        n3 = fbm(t.P, 1.6, 2, 37)
        wb = mix(C(0.34, 0.12, 0.11), C(0.16, 0.05, 0.05), sstep(0.3, 0.7, n3))
        wb = wb * (0.70 + 0.30 * np.sin(t.lu * 46.0 + 3.0 * n3))[:, None]
        vn = sstep(0.03, 0.012, np.abs(fbm(t.P, 2.2, 2, 141) - 0.5))
        wb = mix(wb, C(0.10, 0.03, 0.09), vn * 0.7)
        return wb * (0.55 + 0.45 * sstep(0.0, 0.2, np.minimum(t.lv, 1 - t.lv)))[:, None]

    def P_gum(t):
        P = t.P
        n3 = fbm(P, 1.6, 2, 37)
        g = fbm(P, 20.0, 1, 215)
        gris = is_part(t, "gristle")
        c = mix(C(0.66, 0.24, 0.23), C(0.40, 0.06, 0.07), sstep(0.35, 0.7, n3))
        sock = 0.5 + 0.5 * np.sin(t.lv * PH[t.isl] * 2 * math.pi / 0.55)          # swollen between the teeth, dark at each root
        c = mix(c, C(0.16, 0.02, 0.03), sstep(0.25, 0.0, sock) * 0.7)
        c = mix(c, C(0.72, 0.62, 0.34), sstep(0.62, 0.7, fbm(P, 2.6, 2, 151)) * 0.75)                    # pus
        c = c + (sstep(0.80, 0.88, fbm(P, 26.0, 1, 153)) * 0.4)[:, None]
        gc = mix(C(0.70, 0.60, 0.46), C(0.45, 0.14, 0.11), sstep(0.35, 0.7, n3)) * (0.8 + 0.4 * g)[:, None]
        return np.where(gris[:, None], gc, c)

    def P_bone(t):
        P, N = t.P, t.N
        Q = t.q()
        g = fbm(Q, (11.0, 11.0, 0.7), 2, 161)
        n3 = fbm(P, 1.6, 2, 37)
        c = mix(C(0.82, 0.76, 0.60), C(0.60, 0.58, 0.46), (t.dog < 0).astype(np.float32))
        c = c * (0.72 + 0.5 * g)[:, None]
        c = mix(c, C(0.47, 0.36, 0.20), sstep(0.5, 0.75, fbm(P, 0.9, 3, 163)) * 0.5)                     # old fat and smoke
        root = sstep(0.34, 0.06, t.lv + 0.18 * (n3 - 0.5))
        c = mix(c, mix(C(0.36, 0.05, 0.045), C(0.16, 0.03, 0.03), g), root * 0.92)                       # meat still on it
        shred = sstep(0.62, 0.7, fbm(Q, (5.0, 5.0, 0.9), 2, 165)) * sstep(0.7, 0.3, t.lv)
        c = mix(c, C(0.50, 0.16, 0.13), shred * 0.7)
        dv = FC[None, :] - P
        f = np.clip(np.sum(N * dv, axis=1) / np.maximum(np.linalg.norm(dv, axis=1), 1e-3), 0, 1)
        c = mix(c, C(0.05, 0.042, 0.04), sstep(0.15, 0.7, f) * 0.85)                                    # sooted where it faces the fire
        tip = sstep(0.70, 0.86, t.lv + 0.10 * (n3 - 0.5))
        e, d, rr = cells_m(t, 0.13, 171, 0.8)
        kc = mix(C(0.03, 0.025, 0.025), C(0.12, 0.11, 0.10), sstep(0.6, 0.85, rr) * g)
        kc = mix(kc, C(0.02, 0.016, 0.016), sstep(0.02, 0.006, e) * 0.8)                                 # crazed like burnt wood
        vv = np.abs(fbm(P, 2.2, 3, 173) - 0.5)
        kc = mix(kc, fire(0.28 + 0.4 * sstep(0.85, 1.0, t.lv)), sstep(0.03, 0.006, vv) * sstep(0.78, 0.95, t.lv))
        c = mix(c, kc, tip)
        return c

    def P_marrow(t):
        r = np.hypot(t.lu - 0.5, t.lv - 0.5) * 2.0
        n3 = fbm(t.P, 3.0, 2, 181)
        e, d, rr = cells_m(t, 0.07, 183, 0.8)
        c = np.tile(C(0.70, 0.64, 0.50), (t.n, 1)) * (0.8 + 0.4 * n3)[:, None]
        c = mix(c, C(0.045, 0.035, 0.035), sstep(0.80, 0.62, r))                                         # burnt through
        c = mix(c, fire(0.42 + 0.40 * n3), sstep(0.60, 0.35, r) * (0.55 + 0.45 * sstep(0.0, 0.04, e)))   # the marrow is a coal
        return c

    def P_tooth(t):
        P = t.P
        g = fbm(t.q(), (14.0, 14.0, 1.2), 2, 191)
        c = mix(C(0.34, 0.22, 0.10), C(0.88, 0.84, 0.68), sstep(0.05, 0.55, t.lv))
        c = c * (0.8 + 0.35 * g)[:, None]
        c = mix(c, C(0.25, 0.05, 0.04), sstep(0.16, 0.0, t.lv) * 0.6)
        c = mix(c, C(0.20, 0.13, 0.08), sstep(0.035, 0.015, np.abs(fbm(P, 3.5, 2, 193) - 0.5)) * 0.8)    # cracks
        return c

    def P_claw(t):
        P = t.P
        g = fbm(t.q(), (16.0, 16.0, 0.9), 2, 201)
        band = 0.5 + 0.5 * np.sin(t.lv * PH[t.isl] * 19.0 + 3.0 * g)
        liz = mix(C(0.13, 0.105, 0.08), C(0.035, 0.03, 0.03), sstep(0.0, 0.6, t.lv))
        liz = mix(liz, C(0.33, 0.25, 0.15), sstep(0.80, 1.0, t.lv) * 0.6)                                # worn pale at the point
        dg = mix(C(0.40, 0.34, 0.27), C(0.66, 0.60, 0.48), sstep(0.1, 0.8, t.lv))
        dg = mix(dg, C(0.34, 0.16, 0.13), sstep(0.45, 0.1, t.lv) * 0.35)                                 # the quick
        c = np.where((t.dog > 0)[:, None], dg, liz) * (0.72 + 0.5 * g)[:, None] * (0.9 + 0.1 * band)[:, None]
        c = mix(c, C(0.20, 0.155, 0.10), sstep(0.25, 0.0, t.lv) * sstep(4.0, 1.0, P[:, 2]) * 0.8)       # dirt packed at the root
        chip = sstep(0.66, 0.72, fbm(P, 2.4, 2, 203)) * sstep(0.4, 0.9, t.lv)
        return mix(c, C(0.50, 0.44, 0.33), chip * 0.6)

    def P_mouth(t):
        P = t.P
        n3 = fbm(P, 1.6, 2, 37)
        g = fbm(P, 20.0, 1, 215)
        hu = is_part(t, "hump")
        c = mix(C(0.09, 0.02, 0.03), C(0.34, 0.09, 0.10), sstep(0.3, 0.7, n3))
        rug = 0.5 + 0.5 * np.sin(t.lv * PH[t.isl] * 8.5 + 2.2 * np.cos(2 * math.pi * t.lu * 2.0))
        c = c * (0.62 + 0.45 * rug)[:, None]
        c = mix(c, C(0.66, 0.58, 0.38), sstep(0.60, 0.68, fbm(P, 1.7, 3, 211)) * 0.6)                     # thrush
        q = head_q(P)
        thr = sstep(3.4, 0.6, q[:, 1])
        c = c * (1.0 - 0.8 * thr)[:, None] + C(0.60, 0.11, 0.01) * (0.55 * sstep(2.2, 0.0, q[:, 1]))[:, None]   # fire down the gullet
        c = c + (sstep(0.82, 0.90, fbm(P, 26.0, 1, 213)) * 0.35 * (1 - thr))[:, None]
        dry = mix(C(0.13, 0.085, 0.07), C(0.33, 0.27, 0.20), rug * 0.6 + 0.4 * g)
        dry = mix(dry, C(0.05, 0.035, 0.035), sstep(0.5, 0.65, n3) * 0.7)
        return np.where(hu[:, None], dry, c)

    def P_tongue(t):
        P = t.P
        g = fbm(P, 20.0, 1, 215)
        n3 = fbm(P, 1.6, 2, 37)
        top = sstep(0.30, 0.18, np.abs(t.lu - 0.5))
        c = mix(C(0.44, 0.23, 0.24), C(0.25, 0.14, 0.20), sstep(0.25, 1.0, t.lv))                        # going blue toward the tip
        e, d, rr = cells_m(t, 0.05, 221, 0.6)
        c = mix(c, c * 1.35 + 0.04, sstep(0.02, 0.008, d) * top * (t.px < 0.012))                        # papillae
        c = c * (0.82 + 0.3 * g)[:, None]
        c = mix(c, C(0.62, 0.55, 0.36), top * sstep(0.55, 0.2, t.lv) * sstep(0.4, 0.6, n3) * 0.75)       # coated at the back
        c = mix(c, c * 0.5, top * sstep(0.03, 0.012, np.abs(t.lu - 0.5)))                                # the groove
        und = 1 - top
        vn = sstep(0.05, 0.02, np.abs(np.abs(t.lu - 0.5) - 0.42))
        c = mix(c, C(0.16, 0.06, 0.20), und * vn * 0.8)
        cr, sr, pr, hl = ulcers(t, 0.55, 223, 0.3)
        c = mix(c, C(0.60, 0.50, 0.42), pr * 0.6)
        c = mix(c, C(0.20, 0.015, 0.02), cr)                                                             # it bites it
        e2 = cells_m(t, 0.07, 225)[0]
        c = mix(c, c * 0.4, sstep(0.012, 0.004, e2) * sstep(0.7, 0.95, t.lv))                            # dry and split at the tip
        return c + (sstep(0.83, 0.90, fbm(P, 26.0, 1, 227)) * 0.3 * sstep(0.8, 0.3, t.lv))[:, None]

    def P_nose(t):
        x, z = (t.lu - 0.5) * 2.0, (t.lv - 0.5) * 2.0
        P = t.P
        e, d, rr = cells_m(t, 0.045, 231, 0.7)
        c = mix(C(0.035, 0.03, 0.035), C(0.10, 0.09, 0.095), rr) * (0.6 + 0.4 * sstep(0.0, 0.012, e))[:, None]
        for sx in (-1, 1):
            dn = np.hypot((x - sx * 0.40) / 0.21, (z + 0.02) / 0.15)
            tail_ = np.hypot((x - sx * 0.62) / 0.12, (z + 0.22) / 0.20)
            c = mix(c, C(0.005, 0.004, 0.004), np.maximum(sstep(1.0, 0.7, dn), sstep(1.0, 0.7, tail_)))
        c = mix(c, c * 0.4, sstep(0.05, 0.02, np.abs(x)) * (z < 0.15))                                   # philtrum
        c = c + (sstep(0.25, 0.6, z) * sstep(0.74, 0.84, fbm(P, 22.0, 1, 233)) * 0.35)[:, None] * C(0.8, 0.85, 1.0)
        snot = sstep(0.30, 0.12, np.abs(np.abs(x) - 0.44 - 0.1 * (fbm(P, 3.0, 2, 235) - 0.5))) * sstep(-0.1, -0.3, z)
        return mix(c, C(0.56, 0.52, 0.30), snot * 0.7)

    def P_ear_in(t):
        P = t.P
        g = fbm(P, 20.0, 1, 215)
        c = mix(C(0.58, 0.42, 0.40), C(0.34, 0.22, 0.22), fbm(P, 0.9, 2, 241)) * (0.85 + 0.3 * g)[:, None]
        vn = sstep(0.03, 0.012, np.abs(fbm(P, 1.3, 3, 243) - 0.5))
        c = mix(c, C(0.30, 0.10, 0.20), vn * 0.6)
        c = mix(c, mix(C(0.26, 0.15, 0.09), C(0.52, 0.42, 0.22), g), sstep(0.56, 0.64, fbm(P, 1.6, 3, 245)) * 0.85)
        return c

    def eye_xy(t, zname):
        c_, n_, r_, up_ = G.eyes[zname]
        dc = t.P - np.array(tuple(c_), dtype=np.float32)
        rt = n_.cross(up_).normalized()
        upv = rt.cross(n_).normalized()
        return ((dc @ np.array(tuple(rt), dtype=np.float32)) / r_, (dc @ np.array(tuple(upv), dtype=np.float32)) / r_)

    def P_eye_dog(t):
        P = t.P
        ex, ey = eye_xy(t, "eye_dog")
        rr = np.sqrt(ex * ex + ey * ey)
        ix, iy = ex - 0.06, ey - 0.16                       # looking up from under the lid: the white shows below
        di = np.sqrt(ix * ix + iy * iy)
        th = np.arctan2(iy, ix)
        ed = mix(C(0.52, 0.40, 0.36), C(0.40, 0.24, 0.22), sstep(0.4, 1.0, rr))                          # bloodshot, not white
        ed = mix(ed, C(0.80, 0.77, 0.72), sstep(-0.30, -0.55, ey) * sstep(0.95, 0.7, rr) * 0.8)        # the white only below
        vn = sstep(0.045, 0.015, np.abs(fbm(P, 5.0, 3, 171) - 0.5)) * sstep(0.45, 0.9, rr)
        ed = mix(ed, C(0.62, 0.10, 0.09), vn * 0.8)
        ed = mix(ed, C(0.62, 0.16, 0.15), sstep(-0.45, -0.85, ey) * 0.8)                                  # the haw, red and slack
        ed = mix(ed, C(0.70, 0.64, 0.36), sstep(0.35, 0.15, np.hypot(ex - 0.7, ey + 0.35)) * 0.8)        # matter in the corner
        fib = 0.5 + 0.5 * np.sin(th * 26.0 + 5.0 * fbm(P, 6.0, 2, 173))
        iris = mix(C(0.42, 0.24, 0.085), C(0.20, 0.10, 0.04), fib * 0.7)
        iris = mix(iris, C(0.05, 0.03, 0.02), sstep(0.52, 0.66, di))
        iris = mix(iris, C(0.60, 0.40, 0.14), sstep(0.40, 0.30, di) * 0.5)
        ed = mix(ed, iris, sstep(0.68, 0.62, di))
        ed = mix(ed, C(0.012, 0.010, 0.012), sstep(0.31, 0.27, di))
        ed = mix(ed, C(0.36, 0.42, 0.48), 0.22 * sstep(0.45, 0.05, di))                                  # the start of a cataract
        ed = ed * (1.0 - 0.6 * sstep(0.05, 0.75, ey))[:, None]                                           # the lid's shadow
        ed = mix(ed, C(1.0, 1.0, 0.98), sstep(0.115, 0.07, np.hypot((ex + 0.17) * 1.0, (ey - 0.16) * 1.25)))
        ed = mix(ed, C(0.9, 0.92, 0.95), 0.6 * sstep(0.05, 0.025, np.hypot(ex - 0.20, ey + 0.16)))
        men = sstep(0.07, 0.03, np.abs(rr - 0.80)) * (ey < -0.35)                                        # the tear standing on the lid
        ed = mix(ed, C(0.95, 0.93, 0.92), men * 0.55)
        return mix(ed, C(0.20, 0.05, 0.05), sstep(0.90, 1.0, rr))

    def P_eye_liz(t):
        P = t.P
        ex, ey = eye_xy(t, "eye_liz")
        rr = np.sqrt(ex * ex + ey * ey)
        th = np.arctan2(ey, ex)
        el = mix(C(0.30, 0.20, 0.07), C(0.09, 0.05, 0.025), sstep(0.15, 0.8, rr))
        ret = sstep(0.05, 0.02, np.abs(fbm(P, 5.0, 3, 173) - 0.5))
        el = mix(el, C(0.10, 0.05, 0.02), ret * 0.75)
        el = el * (0.8 + 0.4 * (0.5 + 0.5 * np.sin(th * 30.0)) * sstep(0.2, 0.6, rr))[:, None]
        wob = 0.03 * np.sin(ey * 16.0)
        slit = sstep(0.36, 0.30, np.hypot(ex + 0.05, ey + 0.04 + 0.0 * wob))                             # a monitor's pupil is round
        el = mix(el, C(0.008, 0.008, 0.008), slit)
        el = mix(el, C(0.85, 0.87, 0.9), sstep(0.09, 0.05, np.hypot(ex + 0.22, ey - 0.2)) * 0.8)
        el = mix(el, C(0.50, 0.05, 0.045), sstep(0.25, 0.75, fbm(P, 1.5, 2, 175)) * sstep(0.5, 0.95, rr) * 0.85)   # bled into
        el = mix(el, C(0.60, 0.60, 0.52), sstep(0.55, 0.70, fbm(P, 2.4, 3, 177)) * 0.45)                 # drying out: it cannot blink
        el = mix(el, C(0.10, 0.03, 0.03), sstep(0.80, 0.98, rr) * 0.9)                                   # sunk in a raw rim
        return el * (0.85 + 0.3 * fbm(P, 20.0, 1, 215))[:, None]

    def P_eye_dead(t):
        # sunk, half under a lid that dried where it stopped, the ball collapsed and filmed over
        P = t.P
        best = None
        dz_ = Vector(tuple(G.wdir(DH_Z)))
        for (c_, n_, ru_) in DEAD_EYES:
            dc = P - np.array(tuple(c_), dtype=np.float32)
            upv = (dz_ - n_ * n_.dot(dz_)).normalized()
            rt = upv.cross(n_).normalized()
            x_ = (dc @ np.array(tuple(rt), dtype=np.float32)) / 0.62
            y_ = (dc @ np.array(tuple(upv), dtype=np.float32)) / 0.52
            r_ = np.hypot(x_, y_)
            if best is None:
                best = (x_, y_, r_)
            else:
                m = r_ < best[2]
                best = (np.where(m, x_, best[0]), np.where(m, y_, best[1]), np.where(m, r_, best[2]))
        x_, y_, r_ = best
        g = fbm(P, 20.0, 1, 215)
        ball = mix(C(0.66, 0.69, 0.68), C(0.40, 0.42, 0.41), sstep(0.15, 0.9, r_))                      # filmed over
        ball = mix(ball, C(0.13, 0.13, 0.12), sstep(0.13, 0.06, np.abs(x_ - 0.05)) * (np.abs(y_ + 0.25) < 0.34) * 0.75)   # what is left of the pupil
        fold = sstep(0.10, 0.03, np.abs(y_ + 0.42 - 0.35 * x_ * x_))                                     # it has collapsed and creased
        ball = mix(ball, C(0.10, 0.09, 0.085), fold * 0.8)
        ball = mix(ball, C(0.36, 0.28, 0.14), sstep(0.60, 0.7, fbm(P, 4.0, 3, 251)) * 0.6)               # crusted
        ball = ball + (sstep(0.07, 0.03, np.hypot(x_ + 0.25, y_ + 0.18)) * 0.35)[:, None]                # one dull glint
        edge = 0.34 - 0.25 * x_ * x_ + 0.06 * np.sin(x_ * 9.0)                                           # the lid's edge, sagging
        lid = mix(C(0.30, 0.275, 0.26), C(0.17, 0.15, 0.145), 0.5 + 0.5 * np.sin((y_ - edge) * 21.0))
        lid = lid * (0.8 + 0.4 * g)[:, None]
        c = mix(ball * (1.0 - 0.55 * sstep(-0.25, 0.1, y_ - edge))[:, None], lid, sstep(-0.02, 0.03, y_ - edge))
        c = mix(c, C(0.07, 0.045, 0.045), sstep(0.06, 0.02, np.abs(y_ - edge)) * 0.8)                    # the dark line under it
        return mix(c, C(0.11, 0.085, 0.08), sstep(0.82, 1.0, r_))

    def P_lid(t):
        P = t.P
        g = fbm(P, 20.0, 1, 215)
        up = t.dog > 0.7
        cu = mix(C(0.13, 0.075, 0.07), C(0.34, 0.22, 0.20), sstep(0.3, 0.7, fbm(P, 3.0, 2, 261)))
        cu = cu * (0.75 + 0.25 * np.sin(t.lu * 2 * math.pi * 5.0))[:, None]
        cl = mix(C(0.62, 0.17, 0.16), C(0.40, 0.07, 0.07), g) + (sstep(0.78, 0.86, fbm(P, 26.0, 1, 263)) * 0.45)[:, None]
        return np.where(up[:, None], cu, cl) * (0.85 + 0.3 * g)[:, None]

    def P_drool(t):
        P = t.P
        s = fbm(t.q(), (30.0, 30.0, 1.5), 2, 271)
        c = mix(C(0.50, 0.49, 0.42), C(0.93, 0.93, 0.88), sstep(0.5, 0.75, s))
        return mix(c, C(0.62, 0.22, 0.18), sstep(0.5, 0.7, fbm(P, 1.2, 2, 273)) * 0.45)                  # there is blood in it

    def P_steel(t):
        P = t.P
        g = fbm(P, 20.0, 1, 215)
        rust = sstep(0.42, 0.60, fbm(P, 1.4, 3, 121))
        pit = sstep(0.55, 0.75, fbm(P, 9.0, 2, 123))
        stl = mix(C(0.33, 0.35, 0.37), C(0.33, 0.16, 0.075), rust * 0.85)
        stl = mix(stl, C(0.13, 0.065, 0.04), pit * rust * 0.8)
        stl = stl * (0.72 + 0.5 * fbm(t.q(), (2.0, 2.0, 40.0), 2, 125))[:, None]                          # drawn steel, scored
        um = t.lu * PW[t.isl]
        rv = np.hypot((um % 0.9) - 0.45, (np.abs(t.lv - 0.5) - 0.3) * PH[t.isl])
        stl = mix(stl, C(0.50, 0.47, 0.42), sstep(0.085, 0.06, rv))
        stl = mix(stl, C(0.05, 0.04, 0.035), sstep(0.11, 0.085, rv) * sstep(0.06, 0.085, rv))
        edge = np.minimum(t.lv, 1 - t.lv)
        stl = mix(stl, C(0.62, 0.62, 0.60), sstep(0.06, 0.03, edge) * sstep(0.5, 0.7, g) * 0.6)          # worn bright on the edges
        stl = mix(stl, C(0.13, 0.04, 0.035), sstep(0.2, 0.0, edge + 0.25 * (fbm(P, 1.1, 2, 127) - 0.5)) * 0.85)   # what the neck has left on it
        return stl

    def P_chain(t):
        P = t.P
        ch = mix(C(0.15, 0.15, 0.16), C(0.36, 0.16, 0.07), sstep(0.38, 0.6, fbm(P, 2.0, 3, 131)))
        ch = mix(ch, C(0.10, 0.05, 0.035), sstep(0.55, 0.75, fbm(P, 11.0, 2, 133)) * 0.7)
        return ch * (0.8 + 0.4 * fbm(P, 20.0, 1, 215))[:, None]

    def P_tag(t):
        P = t.P
        lu, lv = t.lu, t.lv
        tgc = np.tile(C(0.86, 0.62, 0.06), (t.n, 1)) * (0.8 + 0.3 * fbm(P, 6.0, 2, 281))[:, None]
        brd = (np.minimum(np.minimum(lu, 1 - lu), np.minimum(lv, 1 - lv)) < 0.05)
        tgc = np.where(brd[:, None], C(0.08, 0.07, 0.06), tgc)
        tm = text_mask("17", (lu - 0.14) / 0.72, (lv - 0.12) / 0.56)
        tgc = np.where(tm[:, None], C(0.06, 0.05, 0.05), tgc)
        holem = ((lu - 0.5) ** 2 + (lv - 0.86) ** 2) < 0.004
        tgc = np.where(holem[:, None], C(0.02, 0.02, 0.02), tgc)
        tgc = mix(tgc, C(0.30, 0.12, 0.05), 0.6 * sstep(0.5, 0.7, fbm(P, 2.5, 3, 141)))
        sc = sstep(0.03, 0.012, np.abs(fbm(P, (2.0, 2.0, 18.0), 2, 283) - 0.5))
        return mix(tgc, C(0.75, 0.72, 0.62), sc * 0.5)

    def P_dried(t):
        # what is left where the jaw was torn away: tendon and skin dried to leather
        P = t.P
        g = fbm(t.q(), (9.0, 9.0, 0.8), 2, 291)
        n3 = fbm(P, 1.6, 2, 37)
        c = mix(C(0.11, 0.07, 0.055), C(0.34, 0.25, 0.17), g)
        c = mix(c, C(0.50, 0.42, 0.28), sstep(0.62, 0.75, n3) * 0.5)
        c = mix(c, C(0.05, 0.03, 0.03), sstep(0.035, 0.012, np.abs(fbm(P, 3.0, 2, 293) - 0.5)) * 0.8)
        return c

    def P_pad(t):
        # paw pads: black horn, split, worn pale where they bear, mud in the cracks
        P = t.P
        g = fbm(P, 20.0, 1, 215)
        e, d, rr = cells_m(t, 0.11, 295, 0.8)
        c = mix(C(0.06, 0.052, 0.05), C(0.24, 0.20, 0.18), sstep(0.45, 0.8, fbm(P, 2.5, 2, 317)))
        c = c * (0.8 + 0.4 * g)[:, None]
        gw = np.maximum(0.008, 1.1 * t.px)
        c = mix(c, C(0.34, 0.08, 0.07), sstep(gw, gw * 0.3, e) * 0.85)
        return mix(c, C(0.25, 0.20, 0.135), sstep(0.55, 0.7, fbm(P, 1.3, 2, 297)) * 0.6)

    PAINT = {"dried": P_dried, "pad": P_pad, "hide": P_hide, "glow": P_glow, "core": P_core, "char": P_char, "rim": P_rim, "wall": P_rim,
             "flap": P_flap, "web": P_web, "gum": P_gum, "bone": P_bone, "marrow": P_marrow, "tooth": P_tooth,
             "claw": P_claw, "mouth": P_mouth, "tongue": P_tongue, "nose": P_nose, "ear_in": P_ear_in,
             "eye_dog": P_eye_dog, "eye_liz": P_eye_liz, "eye_dead": P_eye_dead, "lid": P_lid, "drool": P_drool,
             "steel": P_steel, "chain": P_chain, "tag": P_tag, "ember": P_marrow}
    NOSHADE = GLOW_ZONES

    # The furnace light and the ambient shadow are baked in this pose. What is rigid
    # with the chest keeps them in full. What swings (limbs, head, tail) keeps only a
    # share that falls off toward its far end, so a moving arm does not carry a hard
    # patch of orange with it. (start of the part, end of the part)
    def _flk(nm):
        for pre, k in (("torso", (1.0, 1.0)), ("rib_", (1.0, 0.8)), ("sternum", (0.9, 0.9)), ("gristle", (0.9, 0.9)),
                       ("rim", (1.0, 1.0)), ("flap", (1.0, 1.0)), ("fspine", (1.0, 1.0)), ("wall", (1.0, 1.0)),
                       ("neck", (0.6, 0.45)), ("collar", (0.5, 0.5)), ("chain", (0.5, 0.5)), ("hump", (0.7, 0.4)),
                       ("leg_dog", (0.45, 0.10)), ("leg_liz", (0.45, 0.10)), ("arm_dog", (0.45, 0.14)),
                       ("arm_liz", (0.45, 0.14)), ("tail", (0.3, 0.1)), ("toe_", (0.08, 0.08)), ("finger_", (0.12, 0.12)),
                       ("pad_", (0.08, 0.08)), ("fpad", (0.12, 0.12))):
            if nm.startswith(pre):
                return k
        return (0.38, 0.38)            # both heads and what hangs from them

    FLK = np.array([_flk(n_) for n_ in ISL_NAMES], dtype=np.float32)
    AOK = np.array([1.0 if _flk(n_)[0] >= 0.9 else 0.8 for n_ in ISL_NAMES], dtype=np.float32)

    def paint(sheet):
        S = TEXS[sheet]
        A, Zn, Is, Ic = rasterise(sheet, S)
        filled = Zn >= 0
        idx = np.nonzero(filled)
        a = A[idx]
        del A
        n = len(a)
        Nn = a[:, 3:6]
        Nn = Nn / np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-6)
        chart = Ic[idx].astype(np.int32)
        full = Tx(P=np.ascontiguousarray(a[:, 0:3]), N=Nn, dog=a[:, 6].copy(), heat=a[:, 7].copy(), lu=a[:, 8].copy(),
                  lv=a[:, 9].copy(), cav=a[:, 10].copy(), girth=np.maximum(a[:, 11], 0.05), isl=Is[idx].astype(np.int32),
                  ao=np.zeros(n, dtype=np.float32), fl=np.zeros(n, dtype=np.float32), px=CH_PX[chart])
        del a
        zone = Zn[idx]
        log("paint", sheet, S, "texels", n)
        full.ao, full.fl = bake(full.P, full.N, chart, idx, S)
        log("baked", sheet, "%.1fs" % (time.time() - T0))
        col = np.zeros((n, 3), dtype=np.float32)
        CHK = 200000
        for c0 in range(0, n, CHK):
            sl = slice(c0, min(c0 + CHK, n))
            tc = Tx(**{k: getattr(full, k)[sl] for k in FIELDS})
            zc = zone[sl]
            out = np.zeros((tc.n, 3), dtype=np.float32)
            for zid in np.unique(zc):
                m = zc == zid
                zn = ZONES[zid]
                fn = PAINT.get(zn)
                ts = tc.sub(m)
                c = fn(ts).astype(np.float32) if fn else np.full((ts.n, 3), 0.06, dtype=np.float32)
                if zn not in NOSHADE:
                    # baked ambient shadow, a little light from above, and the furnace
                    ao_ = 1.0 - (1.0 - np.clip(ts.ao, 0, 1)) * AOK[ts.isl]
                    if zn in ("eye_dead", "eye_dog", "eye_liz"):
                        ao_ = np.maximum(ao_, 0.62)          # an eye in a socket still catches the light
                    shv = (0.34 + 0.66 * ao_ ** 1.25) * (0.86 + 0.14 * (0.5 + 0.5 * ts.N[:, 2]))
                    c = c * mix(C(0.22, 0.12, 0.12), C(1.0, 1.0, 1.0), shv)
                    fk_ = FLK[ts.isl, 0] + (FLK[ts.isl, 1] - FLK[ts.isl, 0]) * np.clip(ts.lv, 0, 1)
                    c = c + (0.22 + 0.9 * c) * C(1.0, 0.44, 0.07) * (np.clip(ts.fl * 2.3, 0, 1.35) * fk_)[:, None]
                out[m] = c
            col[sl] = out
        log("painted", sheet, "%.1fs" % (time.time() - T0))
        img = np.zeros((S, S, 3), dtype=np.float32)
        img[idx] = np.clip(col, 0, 1)
        # bleed colour into the empty texels so mip maps do not pull in black
        fill = filled.copy()
        for _ in range(6):
            acc = np.zeros_like(img)
            cnt = np.zeros((S, S), dtype=np.float32)
            for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                sh = np.roll(img, (dy, dx), axis=(0, 1))
                sf = np.roll(fill, (dy, dx), axis=(0, 1))
                acc += sh * sf[:, :, None]
                cnt += sf
            new = (~fill) & (cnt > 0)
            img[new] = acc[new] / cnt[new][:, None]
            fill = fill | new
        mean = img[fill].mean(axis=0)
        img[~fill] = mean * 0.6
        return img, float(filled.mean())

    # ------------------------------------------------------------------
    # Blender scene
    # ------------------------------------------------------------------
    bpy.ops.wm.read_factory_settings(use_empty=True)
    images = {}
    # a painted sheet is kept in work\cache under a key made of this script, the sheet and
    # its size: a second run of an unchanged script only rebuilds the mesh (seconds)
    import hashlib
    _src = open(os.path.abspath(__file__), "rb").read()
    os.makedirs(os.path.join(HERE, "work", "cache"), exist_ok=True)
    for sh in SHEETS:
        S_ = TEXS[sh]
        _key = hashlib.sha1(_src + ("%s %d" % (sh, S_)).encode()).hexdigest()[:16]
        _cf = os.path.join(HERE, "work", "cache", "%s_%d_%s.npy" % (sh, S_, _key))
        if os.path.exists(_cf):
            img = np.load(_cf).astype(np.float32) / 255.0
            cov = -1.0
            log("sheet", sh, "from cache")
        else:
            img, cov = paint(sh)
            for _old in os.listdir(os.path.join(HERE, "work", "cache")):
                if _old.startswith("%s_%d_" % (sh, S_)):
                    os.remove(os.path.join(HERE, "work", "cache", _old))
            np.save(_cf, np.clip(img * 255.0 + 0.5, 0, 255).astype(np.uint8))
        log("sheet", sh, "coverage %.2f" % cov)
        im = bpy.data.images.new("%s_%s" % (NAME.lower(), sh), S_, S_, alpha=False)
        px = np.ones((S_, S_, 4), dtype=np.float32)
        px[:, :, 0:3] = img
        im.pixels.foreach_set(px.reshape(-1))
        path = os.path.join(HERE, "%s_%s.png" % (NAME.lower(), sh))
        im.filepath_raw = path
        im.file_format = "PNG"
        im.save()
        im.filepath = "//" + os.path.basename(path)      # relative, so the folder can be moved
        images[sh] = im
        del img, px
        log("saved", path)

    def material(name, im, glow=0.0):
        mt = bpy.data.materials.new(name)
        mt.use_nodes = True
        nt = mt.node_tree
        bsdf = [nd for nd in nt.nodes if nd.bl_idname == "ShaderNodeBsdfPrincipled"][0]
        tx = nt.nodes.new("ShaderNodeTexImage")
        tx.image = im
        tx.interpolation = "Linear"
        nt.links.new(tx.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.92
        bsdf.inputs["Specular IOR Level"].default_value = 0.08
        if glow > 0:
            nt.links.new(tx.outputs["Color"], bsdf.inputs["Emission Color"])
            bsdf.inputs["Emission Strength"].default_value = glow
            mt["cwr_fullbright"] = 1
            mt["p3d_fullbright"] = 1
        # the engine takes texture paths of 31 characters at most
        mt["p3d_texture"] = "uddedushka\\%s.paa" % im.name.replace("dedushka_d_", "dd_")
        return mt

    mats = [material("dedushka_d_" + ("glow" if sh == "furnace" else sh), images[sh], glow=3.0 if sh == "furnace" else 0.0)
            for sh in SHEETS]

    def mat_index(f):
        return SHEETS.index(G.isl[f["uv"][0][0]][2])

    for f in G.faces:       # everything on the furnace sheet is fullbright and nothing else is
        assert (f["zone"] in GLOW_ZONES) == (G.isl[f["uv"][0][0]][2] == "furnace"), (f["zone"], f["uv"][0][0])

    G.faces.sort(key=mat_index)
    me = bpy.data.meshes.new(NAME + "_lod0")
    me.from_pydata([tuple(c) for c in G.co], [], [f["v"] for f in G.faces])
    me.update()
    assert len(me.polygons) == len(G.faces), (len(me.polygons), len(G.faces))
    uvl = me.uv_layers.new(name="UVMap")
    flat = []
    for f in G.faces:
        for t in f["uv"]:
            flat.extend(uvof(t))
    uvl.data.foreach_set("uv", flat)
    for mt in mats:
        me.materials.append(mt)
    me.polygons.foreach_set("material_index", [mat_index(f) for f in G.faces])
    me.polygons.foreach_set("use_smooth", [bool(f["smooth"]) for f in G.faces])
    try:
        me.set_sharp_from_angle(angle=math.radians(80))
    except Exception as ex:
        log("set_sharp_from_angle unavailable:", ex)
    me.update()
    ob = bpy.data.objects.new(NAME + "_lod0", me)
    bpy.context.scene.collection.objects.link(ob)
    groups = {}
    for i, g in enumerate(G.grp):
        bw = {}
        for nm, w in ({g: 1.0} if isinstance(g, str) else g).items():
            bw[BONES[nm]] = bw.get(BONES[nm], 0.0) + w
        for bn, w in bw.items():
            groups.setdefault(bn, {}).setdefault(round(w, 3), []).append(i)
    for g in sorted(groups):
        vg = ob.vertex_groups.new(name=g)
        for w, ids in groups[g].items():
            vg.add(ids, w, "REPLACE")

    def fs(p):
        """Blender as built (facing +Y, +X his right) to file space (x = his left, y = up, z = back)."""
        return [round(-p.x, 3), round(p.z, 3), round(-p.y, 3)]

    def fsd(d):
        d = Vector(d).normalized()
        return [round(-d.x, 4), round(d.z, 4), round(-d.y, 4)]

    PIV = ["zebra", "hrudnik", "krk", "hlava", "lrameno", "lbiceps", "lloket", "lruka", "prameno", "pbiceps", "ploket",
           "pruka", "lstehno", "lholen", "lchodidlo", "lprsty", "pstehno", "pholen", "pchodidlo", "pprsty", "ded_jaw",
           "ded_rib_l", "ded_rib_r", "ded_tail1", "ded_tail2", "ded_tail3", "ded_hang1", "ded_hang2"]
    PTS = ["foot_l", "foot_r", "heel_l", "heel_r", "hand_l", "hand_r", "furnace", "mouth", "head_top"]
    rest = {"format": "ud-rtm-rest/1",
            "note": "Dedushka candidate D iteration 3, measured from the model by build.py. File space: x = his left, "
                    "y = up, z = back, metres. The .blend is built facing +Y with +X his right (turn it 180 degrees "
                    "about Z to rig). His right leg is digitigrade: pchodidlo is the hock joint, pprsty the ball of "
                    "the paw. ded_hang1 is the dead lizard head, ded_hang2 the collar chain.",
            "height_m": round(zmax, 2), "root": fs(JW["bricho"]),
            "pivots": {k: fs(JW[k]) for k in PIV}, "points": {k: fs(JW[k]) for k in PTS},
            "parents": {"ded_hang1": "lrameno"},
            "anim": {"hunch": 0, "swat_arm": "l", "stomp_foot": "l"},
            # not part of the format: the head is carried turned, pitched and rolled, and the jaw
            # hinge is skewed, so here are their own axes in file space for whoever keys them
            "d_axes": {"head_forward": fsd(M_HEAD.to_3x3() @ Vector((0, 1, 0))), "head_up": fsd(M_HEAD.to_3x3() @ Vector((0, 0, 1))),
                       "head_right": fsd(M_HEAD.to_3x3() @ Vector((1, 0, 0))), "jaw_hinge": fsd(M_JAW.to_3x3() @ Vector((1, 0, 0))),
                       "dead_head_snout": fsd(DH_Y), "dead_head_up": fsd(DH_Z),
                       "head_yaw_pitch_roll_deg": [HEAD_YAW, HEAD_PITCH, HEAD_ROLL]}}
    json.dump(rest, open(os.path.join(HERE, "dedushka_rest.json"), "w"), indent=1)
    pcol = bpy.data.collections.new("dedushka_d_points")
    bpy.context.scene.collection.children.link(pcol)
    pcol["ud_rest_json"] = json.dumps(rest)
    ob["ud_rest_json"] = json.dumps(rest)
    mem = {"zamerny": JW["furnace"], "pilot": JW["pilot"], "stopaL": JW["foot_l"], "stopaP": JW["foot_r"],
           "granat": JW["hand_r"], "granat2": JW["hand_l"], "ded_furnace": JW["furnace"],
           "ded_furnace_dir": JW["furnace_dir"], "ded_mouth": JW["mouth"], "heel_l": JW["heel_l"], "heel_r": JW["heel_r"],
           "head_top": JW["head_top"], "joint_bricho": JW["bricho"]}
    mem.update({"joint_" + k: JW[k] for k in PIV})
    for nm, p in sorted(mem.items()):
        e = bpy.data.objects.new(nm, None)
        e.empty_display_type = "PLAIN_AXES"
        e.empty_display_size = 0.6
        e.location = p
        pcol.objects.link(e)
    ob["cwr_lod_index"] = 0
    ob["furnace_centre"] = [float(c) for c in FCEN]
    ob["furnace_open"] = [float(c) for c in OPEN]
    ob["head_centre"] = [float(c) for c in HEADC]
    ob["dead_centre"] = [float(c) for c in DEADC]
    fe = bpy.data.objects.new("furnace_light", None)
    fe.empty_display_size = 2.0
    fe.location = FCEN
    bpy.context.scene.collection.objects.link(fe)

    tri = G.tris()
    stats = {"triangles": tri, "vertices": len(G.co), "faces": len(G.faces),
             "height_m": round(zmax, 2), "plan_radius_m": round(rplan, 2),
             "x": [round(min(xs), 2), round(max(xs), 2)], "y": [round(min(ys), 2), round(max(ys), 2)],
             "furnace_centre": [round(c, 2) for c in FCEN], "blender": bpy.app.version_string,
             "bones": sorted(groups), "two_bone_vertices": sum(1 for g in G.grp if not isinstance(g, str)),
             "joints": PIV, "points": PTS, "texture_size_built": TEXS, "texture_size": SHEET_PX,
             "texels_per_metre": DENS}
    stats["uv_stretch"] = {n_: float(r_) for r_, n_ in STRETCH}
    _dh = [c_ for c_, g_ in zip(G.co, G.grp) if g_ == "deadhead"]
    _ua = [c_ for c_, g_ in zip(G.co, G.grp) if g_ in ("l_upperarm", "l_forearm")]
    stats["dead_head_clear_of_left_arm_m"] = round(min((a_ - b_).length for a_ in _dh[::3] for b_ in _ua), 2)
    stats["lowest_m"] = {"left_hand": round(min(c_.z for c_, g_ in zip(G.co, G.grp) if g_ == "l_fingers"), 2),
                         "right_hand": round(min(c_.z for c_, g_ in zip(G.co, G.grp) if g_ == "r_fingers"), 2),
                         "dead_head": round(min(c_.z for c_ in _dh), 2),
                         "hound_head": round(min(c_.z for c_, g_ in zip(G.co, G.grp) if g_ in ("head", "jaw")), 2)}
    stats["sections"] = 1 + sum(1 for a_, b_ in zip(G.faces, G.faces[1:]) if mat_index(a_) != mat_index(b_))
    by_zone = {}
    for f in G.faces:
        by_zone[f["zone"]] = by_zone.get(f["zone"], 0) + len(f["v"]) - 2
    stats["triangles_by_zone"] = by_zone
    json.dump(stats, open(os.path.join(HERE, "stats.json"), "w"), indent=1)
    log("stats", stats)

    blend = os.path.join(HERE, NAME + ".blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend, compress=True)
    log("saved", blend)
    try:
        bpy.ops.object.select_all(action="DESELECT")
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.wm.obj_export(filepath=os.path.join(HERE, NAME + ".obj"), export_selected_objects=True,
                              export_materials=True, export_uv=True, export_normals=True,
                              export_triangulated_mesh=False, forward_axis="Y", up_axis="Z",
                              path_mode="RELATIVE")
        log("saved obj")
    except Exception:
        log("OBJ EXPORT FAILED\n" + traceback.format_exc())


status = "ok"
try:
    main()
except Exception:
    status = "fail"
    log("FAILED\n" + traceback.format_exc())
with open(DONE, "w") as f:
    f.write(status)
