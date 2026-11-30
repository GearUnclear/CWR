"""Offline judge of the glow band look 3 frames (gar_look3 / gar_look3_real, kjVersion 4).

For every <time>_<view> set it compares each lit frame with the unlit one of the same view: the
pixels that changed (the lit fins) form the mask. Per frame it reports the mask size, the mean
colour, the blue lead over red, the share of masked pixels with a channel at 250 or more ("clipped")
and with all three at 245 or more ("white"), and the spread of brightness inside the mask (p10, p90
and the standard deviation: the facets). It also writes one sheet per set with crops of the fins at
every strength, look 3 and look 2 side by side.

  python look3_frames.py <run folder with the PNG frames> <out folder>
"""

import glob
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

STRENGTHS = ["l3_050", "l3_095", "l3_130", "l3_160", "l3_200", "l2_095", "l2_200"]


def load(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.int16)


def judge(folder, out):
    os.makedirs(out, exist_ok=True)
    lines = []
    sets = sorted({os.path.basename(p)[: -len("_l3_000.png")] for p in glob.glob(os.path.join(folder, "*_l3_000.png"))})
    for s in sets:
        base = load(os.path.join(folder, s + "_l3_000.png"))
        crops = []
        box = None
        masks = {}
        for tag in STRENGTHS:
            p = os.path.join(folder, f"{s}_{tag}.png")
            if not os.path.exists(p):
                continue
            img = load(p)
            diff = np.abs(img - base).max(axis=2)
            mask = diff > 18
            masks[tag] = (img, mask)
            if tag == "l3_095" and mask.sum() > 0:
                ys, xs = np.nonzero(mask)
                box = (max(xs.min() - 20, 0), max(ys.min() - 20, 0), min(xs.max() + 20, img.shape[1]),
                       min(ys.max() + 20, img.shape[0]))
        for tag, (img, mask) in masks.items():
            n = int(mask.sum())
            if n < 20:
                lines.append(f"{s} {tag}: mask {n} px (nothing lit to judge)")
                continue
            px = img[mask]
            lum = 0.3 * px[:, 0] + 0.59 * px[:, 1] + 0.11 * px[:, 2]
            mean = px.mean(axis=0)
            clipped = float((px.max(axis=1) >= 250).mean())
            white = float((px.min(axis=1) >= 245).mean())
            lines.append(
                f"{s} {tag}: mask {n} px, mean RGB {mean[0]:.0f} {mean[1]:.0f} {mean[2]:.0f}, blue-red "
                f"{mean[2] - mean[0]:+.0f}, clipped {clipped * 100:.1f}%, white {white * 100:.1f}%, "
                f"luma p10 {np.percentile(lum, 10):.0f} p90 {np.percentile(lum, 90):.0f} sd {lum.std():.1f}")
        if box and masks:
            w, h = box[2] - box[0], box[3] - box[1]
            scale = max(1, int(260 / max(h, 1)))
            tiles = []
            for tag in ["l3_000"] + list(masks.keys()):
                p = os.path.join(folder, f"{s}_{tag}.png")
                im = Image.open(p).convert("RGB").crop(box)
                if scale > 1:
                    im = im.resize((w * scale, h * scale), Image.NEAREST)
                d = ImageDraw.Draw(im)
                d.rectangle([0, 0, 70, 14], fill=(0, 0, 0))
                d.text((3, 2), tag, fill=(255, 255, 0))
                tiles.append(im)
            sheet = Image.new("RGB", (sum(t.width for t in tiles) + 4 * len(tiles), tiles[0].height), (40, 40, 40))
            x = 0
            for t in tiles:
                sheet.paste(t, (x, 0))
                x += t.width + 4
            sheet.save(os.path.join(out, f"sheet_{s}.png"))
    with open(os.path.join(out, "report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    judge(sys.argv[1], sys.argv[2])
