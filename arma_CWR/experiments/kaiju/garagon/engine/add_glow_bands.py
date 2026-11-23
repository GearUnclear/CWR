r"""Adds glow-band named selections (kj_glow1 .. kj_glowN) to a built MLOD P3D, for the engine lane's
test model (not for Garagon: his bands come from the art lane's export).

    python add_glow_bands.py <in.p3d> <out.p3d> [--bands 7] [--flags] [--retex old\=new\]

Every visual LOD (resolution under 1000) gets N selections: a stripe down the middle of his back
(the +z side in the file; checked in game from the side, 2026-11-22), cut into N slices by height,
band 1 the lowest (standing in for Garagon's tail end), band N the highest (his neck). A face is in
a band when its centre is in the slice and in the back-most share of the body there; the selection
holds the points of those faces (weight full) and the faces.

--flags sets the no-light flags of the contract on the band (FACE_NOLIGHT on the band faces,
POINT_NOLIGHT on the points that only band faces use), so the loader makes material 220 there, 200
at the band's edge (shared points): the engine test checks that both draw as ordinary lit faces.

--retex changes a texture prefix of every face (as retex_p3d.py), for a model packed under another
addon prefix. Layout of SP3X LODs: see retex_p3d.py beside garagon\addon.
"""
import argparse
import struct
import sys

FACE_SIZE = 32 + 4 + 4 * 16 + 4
FACE_NOLIGHT = 0x1
POINT_NOLIGHT = 0x10


def parse(buf):
    if buf[:4] != b"MLOD":
        raise SystemExit("not an MLOD P3D")
    _ver, nlods = struct.unpack_from("<ii", buf, 4)
    pos = 12
    lods = []
    for li in range(nlods):
        if buf[pos:pos + 4] != b"SP3X":
            raise SystemExit("LOD %d: magic %r, expected SP3X" % (li, bytes(buf[pos:pos + 4])))
        head, _v, npos, nnorm, nface, _fl = struct.unpack_from("<iiiiii", buf, pos + 4)
        pts = pos + max(head, 28)
        faces = pts + 16 * npos + 12 * nnorm
        tagg = faces + FACE_SIZE * nface
        if buf[tagg:tagg + 4] != b"TAGG":
            raise SystemExit("LOD %d: TAGG not where the layout says" % li)
        p = tagg + 4
        eof = None
        while True:
            tname = bytes(buf[p:p + 64]).split(b"\0", 1)[0].decode("cp1252")
            (size,) = struct.unpack_from("<i", buf, p + 64)
            if tname.lower() == "#endoffile#":
                eof = p
            p += 68 + size
            if eof is not None:
                break
        (res,) = struct.unpack_from("<f", buf, p)
        end = p + 4
        lods.append(dict(start=pos, pts=pts, npos=npos, faces=faces, nface=nface, eof=eof, end=end, res=res))
        pos = end
    if pos != len(buf):
        raise SystemExit("the file has %d bytes after its last LOD" % (len(buf) - pos))
    return lods


def tag(name, data):
    nb = name.encode("cp1252")
    return nb + b"\0" * (64 - len(nb)) + struct.pack("<i", len(data)) + data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("src")
    ap.add_argument("out")
    ap.add_argument("--bands", type=int, default=7)
    ap.add_argument("--flags", action="store_true")
    ap.add_argument("--retex", default="")
    ap.add_argument("--low", type=float, default=0.30, help="lowest band starts at this share of the height")
    ap.add_argument("--high", type=float, default=0.93, help="highest band ends at this share of the height")
    ap.add_argument("--back", type=float, default=0.22, help="share of the body depth, from the back, in a band")
    a = ap.parse_args()
    buf = bytearray(open(a.src, "rb").read())
    lods = parse(buf)
    old = new = None
    if a.retex:
        old, new = a.retex.split("=", 1)
    out = bytearray(buf[:12])
    for li, L in enumerate(lods):
        lod = bytearray(buf[L["start"]:L["end"]])
        base = L["start"]
        visual = L["res"] < 1000
        # retexture
        if old:
            o = old.lower().encode("cp1252")
            for fi in range(L["nface"]):
                f = L["faces"] - base + FACE_SIZE * fi
                raw = bytes(lod[f:f + 32]).split(b"\0", 1)[0]
                if raw.lower().startswith(o):
                    name = new.encode("cp1252") + raw[len(o):]
                    if len(name) > 31:
                        raise SystemExit("texture name %r does not fit" % name)
                    lod[f:f + 32] = name + b"\0" * (32 - len(name))
        if not visual or L["nface"] == 0:
            out += lod
            continue
        npos, nface = L["npos"], L["nface"]
        P = []
        for i in range(npos):
            x, y, z, _f = struct.unpack_from("<fffI", lod, L["pts"] - base + 16 * i)
            P.append((x, y, z))
        ys = [p[1] for p in P]
        ymin, ymax = min(ys), max(ys)
        H = ymax - ymin
        F = []
        for fi in range(nface):
            f = L["faces"] - base + FACE_SIZE * fi
            (n,) = struct.unpack_from("<i", lod, f + 32)
            idx = [struct.unpack_from("<i", lod, f + 36 + 16 * k)[0] for k in range(n)]
            F.append(idx)
        cent = [tuple(sum(P[i][c] for i in idx) / len(idx) for c in range(3)) for idx in F]
        band_of_face = [0] * nface
        counts = []
        for b in range(a.bands):
            y0 = ymin + H * (a.low + (a.high - a.low) * b / a.bands)
            y1 = ymin + H * (a.low + (a.high - a.low) * (b + 1) / a.bands)
            inside = [fi for fi in range(nface) if y0 <= cent[fi][1] < y1]
            if not inside:
                counts.append(0)
                continue
            # in the file the creatures face -z (the loader turns the model round), so the back is +z
            zs = [cent[fi][2] for fi in inside]
            zf, zb = min(zs), max(zs)  # front (-z) .. back (+z)
            xs = [cent[fi][0] for fi in inside]
            xm = 0.5 * (min(xs) + max(xs))
            hw = 0.5 * (max(xs) - min(xs))
            lim = zb - a.back * (zb - zf)
            n = 0
            for fi in inside:
                c = cent[fi]
                if c[2] >= lim and abs(c[0] - xm) <= 0.45 * hw:
                    band_of_face[fi] = b + 1
                    n += 1
            counts.append(n)
        # points: union of the band faces' points; a point in two bands keeps the lower band
        band_of_point = [0] * npos
        used_other = [False] * npos
        for fi in range(nface):
            for i in F[fi]:
                if band_of_face[fi]:
                    if not band_of_point[i]:
                        band_of_point[i] = band_of_face[fi]
                else:
                    used_other[i] = True
        if a.flags:
            for fi in range(nface):
                if band_of_face[fi]:
                    off = L["faces"] - base + FACE_SIZE * fi + 36 + 64
                    (fl,) = struct.unpack_from("<I", lod, off)
                    struct.pack_into("<I", lod, off, fl | FACE_NOLIGHT)
            for i in range(npos):
                if band_of_point[i] and not used_other[i]:
                    off = L["pts"] - base + 16 * i + 12
                    (fl,) = struct.unpack_from("<I", lod, off)
                    struct.pack_into("<I", lod, off, fl | POINT_NOLIGHT)
        tags = b""
        for b in range(a.bands):
            pw = bytes(1 if band_of_point[i] == b + 1 else 0 for i in range(npos))
            fw = bytes(1 if band_of_face[fi] == b + 1 else 0 for fi in range(nface))
            tags += tag("kj_glow%d" % (b + 1), pw + fw)
        e = L["eof"] - base
        lod = lod[:e] + tags + lod[e:]
        out += lod
        print("LOD %d res %g: %d points %d faces, band faces %s" % (li, L["res"], npos, nface, counts))
    open(a.out, "wb").write(bytes(out))
    print("written", a.out)


if __name__ == "__main__":
    sys.exit(main())
