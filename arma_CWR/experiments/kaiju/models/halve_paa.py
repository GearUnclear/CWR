"""Drops the largest level of a DXT1 PAA, so a 4096 sheet becomes the same sheet at 2048.

  python halve_paa.py <in.paa> <out.paa>

Nothing is decoded or compressed again: the levels that stay are the file's own bytes, the ones the
engine draws for the big sheet from a little further away.
"""
import struct
import sys


def halve(data):
    kind, palette = struct.unpack_from("<HH", data, 0)
    if kind != 0xFF01 or palette != 0:
        raise SystemExit("not a plain DXT1 PAA (type %04x, palette %d)" % (kind, palette))
    w, h = struct.unpack_from("<HH", data, 4)
    size = int.from_bytes(data[8:11], "little")
    if size != w * h // 2:
        raise SystemExit("the first level is %d bytes, expected %d for %d x %d" % (size, w * h // 2, w, h))
    rest = data[11 + size:]
    w2, h2 = struct.unpack_from("<HH", rest, 0)
    if (w2 * 2, h2 * 2) != (w, h):
        raise SystemExit("the second level is %d x %d" % (w2, h2))
    return data[:4] + rest


if __name__ == "__main__":
    with open(sys.argv[1], "rb") as f:
        out = halve(f.read())
    with open(sys.argv[2], "wb") as f:
        f.write(out)
