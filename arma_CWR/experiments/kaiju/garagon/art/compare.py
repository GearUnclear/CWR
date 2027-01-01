"""Side-by-side compare of Garagon's renders with the owner's concept sheet (system Python + PIL).

  python compare.py <render dir> <prefix> <out.png> [concept.webp]

Top row: the sheet's main drawing | our three-quarter view | the sheet's side view | our side | our
front. Bottom row: the sheet's head close-up | our head | black cutouts of our front, side and
three-quarter views (from the render's alpha, or from the background colour when it has none).
"""
import os
import sys

from PIL import Image, ImageDraw, ImageOps

CONCEPT = r"D:\Arma_CWA_worktrees\kaiju-notes\garagon\ref\garagon-concept.webp"


def fit(im, h):
    w = int(round(im.width * h / im.height))
    return im.resize((w, h), Image.LANCZOS)


def cutout(path, h):
    im = Image.open(path).convert("RGBA")
    a = im.split()[3]
    if a.getextrema()[0] == 255:
        # no alpha: anything that differs from the corner colour is the creature
        rgb = im.convert("RGB")
        bg = rgb.getpixel((2, 2))
        diff = Image.eval(rgb.convert("L"), lambda v: 0)
        px = rgb.load()
        d = diff.load()
        for y in range(rgb.height):
            for x in range(rgb.width):
                p = px[x, y]
                d[x, y] = 255 if sum(abs(p[i] - bg[i]) for i in range(3)) > 24 else 0
        a = diff
    out = Image.new("RGB", im.size, (236, 232, 222))
    out.paste((0, 0, 0), mask=a.point(lambda v: 255 if v > 100 else 0))
    return fit(out, h)


def label(im, text):
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 8 * len(text) + 10, 18), fill=(255, 255, 255))
    d.text((5, 3), text, fill=(0, 0, 0))
    return im


def main():
    rdir, prefix, out = sys.argv[1], sys.argv[2], sys.argv[3]
    concept = Image.open(sys.argv[4] if len(sys.argv) > 4 else CONCEPT).convert("RGB")
    main_c = concept.crop((0, 220, 880, 1448))
    side_c = concept.crop((740, 440, 1080, 760))
    side_c = ImageOps.expand(side_c, border=(0, 30, 0, 30), fill=side_c.getpixel((2, 2)))
    head_c = concept.crop((640, 25, 1065, 415))
    H = 720
    r = lambda v: os.path.join(rdir, "%s_%s.png" % (prefix, v))  # noqa: E731
    row1 = [label(fit(main_c, H), "sheet"), label(fit(Image.open(r("q3")).convert("RGB"), H), "ours 3/4"),
            label(fit(side_c, H), "sheet side"), label(fit(Image.open(r("side")).convert("RGB"), H), "ours side"),
            label(fit(Image.open(r("front")).convert("RGB"), H), "ours front")]
    H2 = 420
    cut_pref = "cut" if os.path.isfile(os.path.join(rdir, "cut_front.png")) else prefix
    row2 = [label(fit(head_c, H2), "sheet head"), label(fit(Image.open(r("head")).convert("RGB"), H2), "ours head")]
    for v in ("front", "side", "q3"):
        row2.append(label(cutout(os.path.join(rdir, "%s_%s.png" % (cut_pref, v)), H2), "cutout " + v))
    W = max(sum(i.width for i in row1), sum(i.width for i in row2))
    sheet = Image.new("RGB", (W, H + H2 + 8), (255, 255, 255))
    x = 0
    for im in row1:
        sheet.paste(im, (x, 0))
        x += im.width
    x = 0
    for im in row2:
        sheet.paste(im, (x, H + 8))
        x += im.width
    sheet.save(out)
    print("wrote", out, sheet.size)


if __name__ == "__main__":
    main()
