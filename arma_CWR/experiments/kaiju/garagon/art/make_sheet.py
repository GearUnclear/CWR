"""Garagon's contact sheet (system Python + PIL).

  python make_sheet.py <render dir> <out.png> [<in-game shots dir>]

Row 1: the concept sheet | front | side | three-quarter (Blender, day).
Row 2: black cutouts front, side, three-quarter | night three-quarter with the fins lit | head close-up.
Row 3 (when an in-game shots folder is given): in-game stills, day and night, close-ups.
"""
import os
import sys

from PIL import Image, ImageDraw

from compare import CONCEPT, cutout, fit, label

INGAME = ["d02_q3_left_75m", "d03_side_left_95m", "c01_head_front", "c04_fins_back", "c07_feet_front",
          "n02_night_q3_75m", "n03_night_fins_lit_q3", "n07_night_fins_lit_1km"]


def find_shot(folder, stem):
    for root, _dirs, files in os.walk(folder):
        for f in files:
            if f.lower().endswith(".png") and stem in f:
                return os.path.join(root, f)
    return None


def main():
    rdir, out = sys.argv[1], sys.argv[2]
    shots = sys.argv[3] if len(sys.argv) > 3 else None
    H = 700
    r = lambda v: os.path.join(rdir, v + ".png")  # noqa: E731
    row1 = [label(fit(Image.open(CONCEPT).convert("RGB"), H), "concept sheet (owner)")]
    for v, t in (("day_front", "front"), ("day_side", "side"), ("day_q3", "three-quarter")):
        row1.append(label(fit(Image.open(r(v)).convert("RGB"), H), t + " (Blender)"))
    H2 = 480
    row2 = []
    for v in ("front", "side", "q3"):
        row2.append(label(cutout(r("cut_" + v), H2), "cutout " + v))
    row2.append(label(fit(Image.open(r("night_side")).convert("RGB"), H2), "night, fins lit (Blender)"))
    row2.append(label(fit(Image.open(r("night_back")).convert("RGB"), H2), "night, from behind"))
    row2.append(label(fit(Image.open(r("day_head")).convert("RGB"), H2), "head (Blender)"))
    rows = [row1, row2]
    if shots:
        row3 = []
        for s in INGAME:
            p = find_shot(shots, s)
            if p:
                im = Image.open(p).convert("RGB")
                row3.append(label(fit(im, 300), "in game: " + s))
        if row3:
            rows.append(row3)
    W = max(sum(i.width for i in row) for row in rows)
    Ht = sum(max(i.height for i in row) for row in rows) + 8 * len(rows) + 30
    sheet = Image.new("RGB", (W, Ht), (255, 255, 255))
    d = ImageDraw.Draw(sheet)
    d.text((8, 8), "Garagon, the Quarry Demon: model sheet (art lane). Everything made from nothing by script.", fill=(0, 0, 0))
    y = 30
    for row in rows:
        x = 0
        for im in row:
            sheet.paste(im, (x, y))
            x += im.width
        y += max(i.height for i in row) + 8
    sheet.save(out)
    print("wrote", out, sheet.size)


if __name__ == "__main__":
    main()
