"""Contact sheet of a folder of frames (or a list of images): python sheet.py <out.png> <dir or files...>
[--cols 5] [--w 320] [--label]."""
import argparse
import os

from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("src", nargs="+")
    ap.add_argument("--cols", type=int, default=5)
    ap.add_argument("--w", type=int, default=320)
    ap.add_argument("--label", action="store_true")
    a = ap.parse_args()
    files = []
    for s in a.src:
        if os.path.isdir(s):
            files += [os.path.join(s, f) for f in sorted(os.listdir(s)) if f.lower().endswith((".png", ".jpg"))]
        else:
            files.append(s)
    ims = [Image.open(f).convert("RGB") for f in files]
    h = int(ims[0].height * a.w / ims[0].width)
    rows = (len(ims) + a.cols - 1) // a.cols
    sheet = Image.new("RGB", (a.cols * a.w, rows * h), (20, 20, 20))
    d = ImageDraw.Draw(sheet)
    for k, (im, f) in enumerate(zip(ims, files)):
        x, y = (k % a.cols) * a.w, (k // a.cols) * h
        sheet.paste(im.resize((a.w, h)), (x, y))
        if a.label:
            d.text((x + 4, y + 4), os.path.splitext(os.path.basename(f))[0], fill=(255, 255, 0))
    sheet.save(a.out)
    print("sheet", a.out, len(ims), "frames")


if __name__ == "__main__":
    main()
