"""Compose preview PNGs (from bl_preview.py) into a labelled contact sheet.

    python sheet.py <out.png> <title> <rows spec> ...

Each row spec is "<label>|<png>,<png>,...". Images are placed left to right,
rows top to bottom, each cell captioned with its file stem.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont


def main(argv):
    out, title, rows = argv[0], argv[1], argv[2:]
    grid = []
    for spec in rows:
        label, files = spec.split("|", 1)
        grid.append((label, [f for f in files.split(",") if f]))
    ims = [[Image.open(f).convert("RGB") for f in files] for _, files in grid]
    cw = max(im.width for row in ims for im in row)
    ch = max(im.height for row in ims for im in row)
    ncol = max(len(r) for r in ims)
    cap = 18
    head = 30
    W = ncol * cw
    H = head + len(ims) * (ch + cap)
    sheet = Image.new("RGB", (W, H), (20, 20, 22))
    d = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("arial.ttf", 14)
        tfont = ImageFont.truetype("arial.ttf", 18)
    except OSError:
        font = tfont = ImageFont.load_default()
    d.text((8, 5), title, fill=(230, 230, 230), font=tfont)
    for r, ((label, files), row) in enumerate(zip(grid, ims)):
        y = head + r * (ch + cap)
        for c, (f, im) in enumerate(zip(files, row)):
            x = c * cw
            sheet.paste(im, (x, y + cap))
            stem = os.path.splitext(os.path.basename(f))[0]
            d.text((x + 4, y + 2), f"{label}  {stem}", fill=(200, 200, 200), font=font)
    sheet.save(out)
    print(out, sheet.size)


if __name__ == "__main__":
    main(sys.argv[1:])
