r"""Makes the models and textures of the kjbeam addon from nothing (plain Python, no Blender).

  python gen_kjbeam.py <out_dir>

Writes into <out_dir>:
  kjbeam_seg.p3d    one 50 m piece of the beam, along model Z, centred on its origin: a thin
                    opaque white-hot core (a six sided prism) inside three crossed glow planes
                    whose texture fades to nothing at the edges. Every face is fullbright
                    (FACE_NOLIGHT), so it shows at full strength at night.
  kjbeam_glow.p3d   a single fullbright face: the sprite for `drop` billboards (chest flare,
                    impact flash, sparks). The engine wants exactly one face in a billboard.
  kjbeam_null.p3d   a model with nothing to see (one hair-thin face) and the memory point
                    "kjfire": the body of the light, fire and probe classes.
  kjbeam_breath.p3d [garagon] one 50 m piece of Garagon's breath: only its hot CORE now, a
                    white-blue eight sided prism (radius 1.6 m since fix round 2), opaque and fullbright. The glow
                    round it is drawn by the script as soft particles (kjeamns.sqf,
                    KJ_beam_fnHalo, sprites kjbeam_soft.p3d), not by crossed alpha planes (see the
                    note at build_breath).
  kjbeam_soft.p3d   [garagon] the soft sprite of that particle glow (a falloff with no hot centre).
                    (Dedushka's three files above are written byte for byte as before.)
  [diagnostics, only with the environment variable KJBEAM_DIAG=1] kjbeam_diag_old.p3d (the
                    round 3 breath piece: 2.4 m core, 4 halo planes 15 m, 4 sheath planes 30 m),
                    kjbeam_diag_core.p3d, kjbeam_diag_halo.p3d, kjbeam_diag_sheath.p3d (its parts).
  tex\*.png         the textures; build-kjbeam.ps1 turns each into a PAA.
  kjbeam_gen.json   what was written (sizes, texture formats).

The two textures with soft alpha are ARGB8888, the one alpha format that both the tool
writes correctly and the game loads:
* ARGB4444, ARGB1555, AI88: the PAA that PoseidonTools `image convert` writes is rejected
  by the engine's own loader (Pactext.cpp:478 "Checksum", :910 "LZW Decode error"), in
  the tool and in the game alike.
* DXT5 (and DXT3): the game's loader has no case for them (Pactext.cpp:1354-1359,
  "Texture format"); the face then draws opaque.
"""
import json
import math
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
sys.path.insert(0, os.path.join(ENGINE_ROOT, "apps", "tools", "BlenderAddon", "io_import_p3d"))
import mlod_writer as mw  # noqa: E402  (pure Python, does not import bpy)

ADDON = "kjbeam"
FACE_NOLIGHT = 0x1
FACE_NOSHADOW = 0x10
GLOW_FLAGS = FACE_NOLIGHT | FACE_NOSHADOW

# --- the beam piece ---------------------------------------------------------------------------
SEG_LEN = 50.0          # metres along Z
SEG_OVERLAP = 0.15      # each end reaches this far into its neighbour, so no gap shows
CORE_RADIUS = 0.42      # the opaque white core
HALO_WIDTH = 7.0        # full width of each glow plane
HALO_PLANES = 3


# --- [garagon] the breath piece: thick, slow, theatrical, blue-white --------------------------
# Round 3 (kept for the diagnostics): a 2.4 m opaque core inside crossed alpha planes.
BREATH_CORE_RADIUS = 2.4
BREATH_CORE_SIDES = 8
BREATH_HALO_WIDTH = 15.0
BREATH_HALO_PLANES = 4
BREATH_SHEATH_WIDTH = 30.0
BREATH_SHEATH_PLANES = 4
# Fix round (2026-11-23): only a thin hot core; the glow is particles (no self-hiding planes).
# Fix round 2 (2026-11-26): the core 1.6 m (was 1.1) inside a wider particle glow, so the breath reads 2 to 3
# times thicker than v2 (the glow does most of it: fire.sqs KJ_beamH_layers).
BREATH_CORE2_RADIUS = 1.6


def tex(name):
    return "%s\\%s.paa" % (ADDON, name)


class Lod:
    def __init__(self, resolution):
        self.lod = mw.MlodLod(resolution)
        self.lod.normals.append((0.0, 1.0, 0.0))

    def point(self, p):
        self.lod.points.append(tuple(float(v) for v in p))
        return len(self.lod.points) - 1

    def quad(self, pts, uvs, texture, flags, both=True):
        idx = [self.point(p) for p in pts]
        corners = [(i, 0, u, v) for i, (u, v) in zip(idx, uvs)]
        self.lod.faces.append(mw.MlodFace(mw.file_order(corners), texture, flags))
        if both:
            self.lod.faces.append(mw.MlodFace(list(corners), texture, flags))

    def tri(self, pts, texture, flags):
        idx = [self.point(p) for p in pts]
        corners = [(i, 0, 0.5, 0.5) for i in idx]
        self.lod.faces.append(mw.MlodFace(mw.file_order(corners), texture, flags))


def build_seg(path, core_radius, halo_width):
    z0, z1 = -SEG_LEN / 2 - SEG_OVERLAP, SEG_LEN / 2 + SEG_OVERLAP
    v = Lod(1.0)
    # Core: six side quads, both windings (no need to know which one the engine calls front).
    ring = [(core_radius * math.cos(math.radians(60 * i)), core_radius * math.sin(math.radians(60 * i))) for i in range(6)]
    for i in range(6):
        (xa, ya), (xb, yb) = ring[i], ring[(i + 1) % 6]
        v.quad([(xa, ya, z0), (xb, yb, z0), (xb, yb, z1), (xa, ya, z1)],
               [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75)], tex("kjbeam_core"), GLOW_FLAGS)
    # Halo: crossed planes through the axis, U across the width, V along the length.
    h = halo_width / 2
    for i in range(HALO_PLANES):
        a = math.radians(180.0 * i / HALO_PLANES)
        cx, cy = math.cos(a) * h, math.sin(a) * h
        v.quad([(-cx, -cy, z0), (cx, cy, z0), (cx, cy, z1), (-cx, -cy, z1)],
               [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)], tex("kjbeam_halo"), GLOW_FLAGS)
    v.lod.properties.append(("lodnoshadow", "1"))
    return mw.write_mlod_file(path, [v.lod])


def build_breath_round3(path, core=True, halo=True, sheath=True):
    """[garagon] the round 3 breath (diagnostics only): a fat core, a bright inner glow and a wide soft sheath."""
    z0, z1 = -SEG_LEN / 2 - SEG_OVERLAP, SEG_LEN / 2 + SEG_OVERLAP
    v = Lod(1.0)
    n = BREATH_CORE_SIDES
    ring = [(BREATH_CORE_RADIUS * math.cos(math.radians(360.0 * i / n)),
             BREATH_CORE_RADIUS * math.sin(math.radians(360.0 * i / n))) for i in range(n)]
    if core:
        for i in range(n):
            (xa, ya), (xb, yb) = ring[i], ring[(i + 1) % n]
            v.quad([(xa, ya, z0), (xb, yb, z0), (xb, yb, z1), (xa, ya, z1)],
                   [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75)], tex("kjbeam_bcore"), GLOW_FLAGS)
    parts = []
    if halo:
        parts.append((BREATH_HALO_WIDTH, BREATH_HALO_PLANES, 0.0, "kjbeam_bhalo"))
    if sheath:
        parts.append((BREATH_SHEATH_WIDTH, BREATH_SHEATH_PLANES, 0.5, "kjbeam_bsheath"))
    for width, planes, turn, name in parts:
        h = width / 2
        for i in range(planes):
            a = math.radians(180.0 * (i + turn) / planes)
            cx, cy = math.cos(a) * h, math.sin(a) * h
            v.quad([(-cx, -cy, z0), (cx, cy, z0), (cx, cy, z1), (-cx, -cy, z1)],
                   [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)], tex(name), GLOW_FLAGS)
    v.lod.properties.append(("lodnoshadow", "1"))
    return mw.write_mlod_file(path, [v.lod])


def build_breath(path):
    """[garagon] the breath piece of the fix round: only the hot core, an opaque white-blue prism.

    Why no glow planes any more: the round 3 piece drew a dark stair-stepped sliver along one edge.
    The engine draws a face with an alpha texture blended, with an alpha test at 1/255 and WITH depth
    writes (Graphics/Rendering/BuildRenderPassDescriptor.hpp, the IsAlpha path; a model face cannot ask
    for NoZWrite). Crossed planes cross on the beam's axis, so on one side of the axis the plane drawn
    first lies in front of the others; its nearly clear outer part writes depth there and hides the
    glow of every plane behind it. That side of the beam loses its glow (a dark band), and each 50 m
    piece is drawn in its own order, so the band steps at every piece. The glow is now soft particles
    (no depth writes, sorted), which cannot hide each other."""
    z0, z1 = -SEG_LEN / 2 - SEG_OVERLAP, SEG_LEN / 2 + SEG_OVERLAP
    v = Lod(1.0)
    n = BREATH_CORE_SIDES
    ring = [(BREATH_CORE2_RADIUS * math.cos(math.radians(360.0 * i / n)),
             BREATH_CORE2_RADIUS * math.sin(math.radians(360.0 * i / n))) for i in range(n)]
    for i in range(n):
        (xa, ya), (xb, yb) = ring[i], ring[(i + 1) % n]
        v.quad([(xa, ya, z0), (xb, yb, z0), (xb, yb, z1), (xa, ya, z1)],
               [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75), (0.25, 0.75)], tex("kjbeam_bcore"), GLOW_FLAGS)
    v.lod.properties.append(("lodnoshadow", "1"))
    return mw.write_mlod_file(path, [v.lod])


def png_bcore(path):
    """[garagon] the breath's core: white with the faintest blue."""
    Image.new("RGB", (8, 8), (238, 246, 255)).save(path)


def png_bhalo(path):
    """[garagon] across the width: a white-hot centre fading out through pale blue-white (0.70, 0.85, 1)."""
    w, hgt = 128, 16
    img = Image.new("RGBA", (w, hgt))
    px = img.load()
    for x in range(w):
        d = abs((x + 0.5) / w - 0.5) * 2.0
        a = 0.95 * math.exp(-((d / 0.22) ** 2)) + 0.6 * math.exp(-d / 0.35) * (1.0 - d) ** 1.1
        a = max(0.0, min(1.0, a))
        heat = math.exp(-d / 0.22)
        r, g, b = int(179 + 76 * heat), int(217 + 38 * heat), 255
        for y in range(hgt):
            px[x, y] = (r, g, b, int(round(a * 255)))
    img.save(path)


def png_bsheath(path):
    """[garagon] the wide soft sheath round the breath: faint pale blue, gone at the edges."""
    w, hgt = 128, 16
    img = Image.new("RGBA", (w, hgt))
    px = img.load()
    for x in range(w):
        d = abs((x + 0.5) / w - 0.5) * 2.0
        a = 0.42 * math.exp(-((d / 0.5) ** 2)) * (1.0 - d) ** 1.5
        a = max(0.0, min(1.0, a))
        for y in range(hgt):
            px[x, y] = (150, 200, 255, int(round(a * 255)))
    img.save(path)


def build_glow(path):
    v = Lod(1.0)
    v.quad([(-0.5, -0.5, 0), (0.5, -0.5, 0), (0.5, 0.5, 0), (-0.5, 0.5, 0)],
           [(0, 1), (1, 1), (1, 0), (0, 0)], tex("kjbeam_glow"), GLOW_FLAGS, both=False)
    v.lod.properties.append(("lodnoshadow", "1"))
    return mw.write_mlod_file(path, [v.lod])


def build_soft(path):
    """[garagon] the sprite of the breath's particle glow: like kjbeam_glow, with a soft texture."""
    v = Lod(1.0)
    v.quad([(-0.5, -0.5, 0), (0.5, -0.5, 0), (0.5, 0.5, 0), (-0.5, 0.5, 0)],
           [(0, 1), (1, 1), (1, 0), (0, 0)], tex("kjbeam_soft"), GLOW_FLAGS, both=False)
    v.lod.properties.append(("lodnoshadow", "1"))
    return mw.write_mlod_file(path, [v.lod])


def build_null(path):
    v = Lod(1.0)
    v.tri([(-0.001, 0, 0), (0.001, 0, 0), (0, 0.001, 0)], tex("kjbeam_core"), GLOW_FLAGS)
    v.lod.properties.append(("lodnoshadow", "1"))
    mem = mw.MlodLod(mw.MEMORY_SPEC)
    mem.points.append((0.0, 0.0, 0.0))
    sel = mem.get_or_add_selection("kjfire")
    sel.points[0] = 1.0
    return mw.write_mlod_file(path, [v.lod, mem])


def png_core(path):
    Image.new("RGB", (8, 8), (255, 250, 236)).save(path)


def png_halo(path):
    """Across the width: a hot narrow centre, then a long soft orange skirt."""
    w, hgt = 128, 16
    img = Image.new("RGBA", (w, hgt))
    px = img.load()
    for x in range(w):
        d = abs((x + 0.5) / w - 0.5) * 2.0          # 0 at the axis, 1 at the edge
        a = 0.95 * math.exp(-((d / 0.10) ** 2)) + 0.55 * math.exp(-d / 0.22) * (1.0 - d) ** 1.2
        a = max(0.0, min(1.0, a))
        heat = math.exp(-d / 0.18)                   # white at the axis, orange outside
        r, g, b = 255, int(140 + 110 * heat), int(40 + 190 * heat)
        for y in range(hgt):
            px[x, y] = (r, g, b, int(round(a * 255)))
    img.save(path)


def png_glow(path):
    """Radial falloff, white: the particle colour tints it."""
    n = 64
    img = Image.new("RGBA", (n, n))
    px = img.load()
    for y in range(n):
        for x in range(n):
            d = math.hypot((x + 0.5) / n - 0.5, (y + 0.5) / n - 0.5) * 2.0
            a = 0.0 if d >= 1.0 else (0.9 * math.exp(-((d / 0.22) ** 2)) + 0.5 * (1.0 - d) ** 2.2)
            px[x, y] = (255, 255, 255, int(round(max(0.0, min(1.0, a)) * 255)))
    img.save(path)


def png_soft(path):
    """[garagon] a soft round falloff with no hot centre (the glow sprite's hot centre made a row of
    them read as beads along the breath): the overlapping sprites melt into one smooth glow."""
    n = 64
    img = Image.new("RGBA", (n, n))
    px = img.load()
    for y in range(n):
        for x in range(n):
            d = math.hypot((x + 0.5) / n - 0.5, (y + 0.5) / n - 0.5) * 2.0
            a = 0.0 if d >= 1.0 else 0.85 * math.exp(-((d / 0.5) ** 2)) * (1.0 - d) ** 0.8
            px[x, y] = (255, 255, 255, int(round(max(0.0, min(1.0, a)) * 255)))
    img.save(path)


def main():
    if len(sys.argv) < 2:
        raise SystemExit("usage: python gen_kjbeam.py <out_dir>")
    out = os.path.abspath(sys.argv[1])
    os.makedirs(os.path.join(out, "tex"), exist_ok=True)
    summary = {"models": {}, "textures": []}
    summary["models"]["kjbeam_seg.p3d"] = build_seg(os.path.join(out, "kjbeam_seg.p3d"), CORE_RADIUS, HALO_WIDTH)
    summary["models"]["kjbeam_glow.p3d"] = build_glow(os.path.join(out, "kjbeam_glow.p3d"))
    summary["models"]["kjbeam_null.p3d"] = build_null(os.path.join(out, "kjbeam_null.p3d"))
    summary["models"]["kjbeam_breath.p3d"] = build_breath(os.path.join(out, "kjbeam_breath.p3d"))
    summary["models"]["kjbeam_soft.p3d"] = build_soft(os.path.join(out, "kjbeam_soft.p3d"))
    if os.environ.get("KJBEAM_DIAG") == "1":
        for name, parts in (("old", (True, True, True)), ("core", (True, False, False)),
                            ("halo", (False, True, False)), ("sheath", (False, False, True))):
            fn = "kjbeam_diag_%s.p3d" % name
            summary["models"][fn] = build_breath_round3(os.path.join(out, fn), *parts)
    for name, fn, fmt in (("kjbeam_core", png_core, "DXT1"), ("kjbeam_halo", png_halo, "ARGB8888"),
                          ("kjbeam_glow", png_glow, "ARGB8888"),
                          ("kjbeam_bcore", png_bcore, "DXT1"), ("kjbeam_bhalo", png_bhalo, "ARGB8888"),
                          ("kjbeam_bsheath", png_bsheath, "ARGB8888"), ("kjbeam_soft", png_soft, "ARGB8888")):
        p = os.path.join(out, "tex", name + ".png")
        fn(p)
        summary["textures"].append({"png": p, "paa": name + ".paa", "format": fmt})
    summary["seg_len_m"] = SEG_LEN
    summary["core_radius_m"] = CORE_RADIUS
    summary["halo_width_m"] = HALO_WIDTH
    with open(os.path.join(out, "kjbeam_gen.json"), "w") as f:
        json.dump(summary, f, indent=1)
    print("[kjbeam] wrote", ", ".join("%s (%d bytes)" % kv for kv in summary["models"].items()))


if __name__ == "__main__":
    main()
