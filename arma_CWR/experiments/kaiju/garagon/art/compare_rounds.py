"""Side-by-side sheet: the concept against two model rounds (and optional in-game frames).

  python compare_rounds.py <out.png> <label_a>=<render dir a> <label_b>=<render dir b> [--prefix day]
                           [--game <label>=<front png>,<side png>,<head png>] ...

Columns: front (the sheet's main drawing is three-quarter), side, head. Rows: the concept sheet, then
each render dir (its <prefix>_front.png, <prefix>_side.png, <prefix>_head.png), then each --game row.
Every cell is scaled to the same height; the renders are trimmed to their subject.
"""
import os
import sys

from PIL import Image, ImageDraw

SHEET = r"D:\Arma_CWA_worktrees\kaiju-notes\garagon\ref\garagon-concept.webp"
CROPS = {"front": (0, 230, 700, 1440), "side": (740, 440, 1080, 750), "head": (640, 30, 1062, 412)}
H = 520
BG = (226, 224, 218)


def trim(im):
    rgb = im.convert("RGB")
    px = rgb.load()
    corner = px[2, 2]
    diff = Image.eval(rgb.convert("L"), lambda v: v)
    mask = Image.new("L", rgb.size, 0)
    mp = mask.load()
    w, h = rgb.size
    for y in range(0, h, 2):
        for x in range(0, w, 2):
            c = px[x, y]
            if abs(c[0] - corner[0]) + abs(c[1] - corner[1]) + abs(c[2] - corner[2]) > 30:
                mp[x, y] = 255
    bb = mask.getbbox()
    del diff
    if not bb:
        return rgb
    pad = 12
    return rgb.crop((max(0, bb[0] - pad), max(0, bb[1] - pad), min(w, bb[2] + pad), min(h, bb[3] + pad)))


def fit(im, h=H):
    return im.resize((max(1, int(im.width * h / im.height)), h), Image.LANCZOS)


def main():
    a = sys.argv[1:]
    out = a[0]
    prefix = "day"
    rows = []
    sheet = Image.open(SHEET).convert("RGB")
    rows.append(("concept", [fit(sheet.crop(CROPS[k])) for k in ("front", "side", "head")]))
    i = 1
    while i < len(a):
        if a[i] == "--prefix":
            prefix = a[i + 1]
            i += 2
            continue
        if a[i] == "--game":
            lab, files = a[i + 1].split("=", 1)
            cells = []
            for f in files.split(","):
                cells.append(fit(Image.open(f).convert("RGB")) if f and os.path.exists(f) else Image.new("RGB", (H, H), BG))
            rows.append((lab, cells))
            i += 2
            continue
        lab, d = a[i].split("=", 1)
        cells = []
        for k in ("front", "side", "head"):
            p = os.path.join(d, "%s_%s.png" % (prefix, k))
            cells.append(fit(trim(Image.open(p))) if os.path.exists(p) else Image.new("RGB", (H, H), BG))
        rows.append((lab, cells))
        i += 1
    colw = [max(r[1][c].width for r in rows) for c in range(3)]
    W = sum(colw) + 20 * 4
    out_im = Image.new("RGB", (W, len(rows) * (H + 30) + 10), (250, 250, 248))
    dr = ImageDraw.Draw(out_im)
    y = 10
    for lab, cells in rows:
        x = 20
        for c, cell in enumerate(cells):
            out_im.paste(cell, (x + (colw[c] - cell.width) // 2, y + 22))
            x += colw[c] + 20
        dr.text((22, y + 4), lab, fill=(20, 20, 20))
        y += H + 30
    out_im.save(out)
    print("wrote", out, out_im.size)


if __name__ == "__main__":
    main()
