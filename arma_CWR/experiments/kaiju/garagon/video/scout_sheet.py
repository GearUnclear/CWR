"""[garagon] Labelled contact sheet of run frames (video lane).

    python scout_sheet.py <folder> <out.jpg> [--match 1845_] [--cols 3] [--w 640]
"""
import argparse
import glob
import os

from PIL import Image, ImageDraw


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('folder')
    ap.add_argument('out')
    ap.add_argument('--match', default='')
    ap.add_argument('--cols', type=int, default=3)
    ap.add_argument('--w', type=int, default=640)
    a = ap.parse_args()
    files = sorted(f for f in glob.glob(os.path.join(a.folder, '**', '*.png'), recursive=True)
                   if a.match in os.path.basename(f) and 'warmup' not in f)
    if not files:
        raise SystemExit('no frames')
    w = a.w
    h = int(w * 9 / 16)
    rows = (len(files) + a.cols - 1) // a.cols
    sheet = Image.new('RGB', (w * a.cols, (h + 16) * rows), (0, 0, 0))
    d = ImageDraw.Draw(sheet)
    for i, f in enumerate(files):
        im = Image.open(f).convert('RGB').resize((w, h))
        x, y = (i % a.cols) * w, (i // a.cols) * (h + 16)
        sheet.paste(im, (x, y + 16))
        d.text((x + 3, y + 2), os.path.basename(f), fill=(255, 255, 0))
    sheet.save(a.out, quality=88)
    print('%d frames -> %s' % (len(files), a.out))


if __name__ == '__main__':
    main()
