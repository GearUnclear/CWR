r"""Changes the addon prefix of every face texture of a built MLOD P3D (SP3X LODs), in place.

    python retex_p3d.py <model.p3d> --from uddedushka\ --to udgaragon\ [--out <other.p3d>]

Why. A model's texture paths name its addon (the pbo prefix), for example
"uddedushka\da_torso.paa". Garagon's stand-in is creature A's finished model packed into
the udgaragon addon, so its faces must name udgaragon\ instead, or no texture resolves.
The real Garagon model is exported with udgaragon\ paths and needs none of this.

How. In an SP3X LOD every face starts with a fixed 32 byte texture name (the layout
lift_geometry.py and mlod_writer.py use). Only names that start with the old prefix
change; a new prefix longer than the old one is refused if a name would no longer fit.
"""
import argparse
import struct
import sys

FACE_SIZE = 32 + 4 + 4 * 16 + 4


def patch(data, old, new):
    buf = bytearray(data)
    if buf[:4] != b"MLOD":
        raise SystemExit("not an MLOD P3D")
    _ver, nlods = struct.unpack_from("<ii", buf, 4)
    pos = 12
    changed = 0
    seen = set()
    o = old.lower().encode("cp1252")
    for li in range(nlods):
        if buf[pos:pos + 4] != b"SP3X":
            raise SystemExit("LOD %d: magic %r, expected SP3X" % (li, bytes(buf[pos:pos + 4])))
        head, _v, npos, nnorm, nface, _fl = struct.unpack_from("<iiiiii", buf, pos + 4)
        pts = pos + max(head, 28)
        faces = pts + 16 * npos + 12 * nnorm
        for fi in range(nface):
            f = faces + FACE_SIZE * fi
            raw = bytes(buf[f:f + 32]).split(b"\0", 1)[0]
            if raw.lower().startswith(o):
                name = new.encode("cp1252") + raw[len(o):]
                if len(name) > 31:
                    raise SystemExit("texture name %r does not fit in 32 bytes" % name)
                buf[f:f + 32] = name + b"\0" * (32 - len(name))
                changed += 1
                seen.add(name.decode("cp1252"))
        p = faces + FACE_SIZE * nface
        if buf[p:p + 4] != b"TAGG":
            raise SystemExit("LOD %d: TAGG not where the layout says (offset %d)" % (li, p))
        p += 4
        while True:
            tname = bytes(buf[p:p + 64]).split(b"\0", 1)[0].decode("cp1252")
            (size,) = struct.unpack_from("<i", buf, p + 64)
            p += 68 + size
            if tname.lower() == "#endoffile#":
                break
        pos = p + 4
    if pos != len(buf):
        raise SystemExit("the file has %d bytes after its last LOD: not patched" % (len(buf) - pos))
    return bytes(buf), changed, sorted(seen)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("p3d")
    ap.add_argument("--from", dest="old", required=True)
    ap.add_argument("--to", dest="new", required=True)
    ap.add_argument("--out", default="")
    a = ap.parse_args()
    out, n, names = patch(open(a.p3d, "rb").read(), a.old, a.new)
    with open(a.out or a.p3d, "wb") as f:
        f.write(out)
    print("RETEX %d faces now name %s (%d textures): %s" % (n, a.new, len(names), ", ".join(names)))


if __name__ == "__main__":
    sys.exit(main())
