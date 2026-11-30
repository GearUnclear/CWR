"""Unlit against lit frames of the fin glow run: what changed on screen, and how much brighter it got.

  python glow_frames.py <frame dir> <unlit.png>:<lit.png>[@x0,y0,x1,y1] [...] [--out report.txt]

An optional box (shares of the frame width and height) keeps the count to the creature's part of the
frame (a far shot over moving water).

Per pair: the pixels where the lit frame is brighter than the unlit one by more than 15 in luma (the lit
fins; the rest of the frame is the same still scene, and moving water changes both ways), their count, the mean luma of those pixels
unlit and lit, the lit mean colour (blue-white reads as B >= G >= R), and the brightest lit pixel. A
crop around the changed pixels (both frames side by side, 4x) is written beside the report for the eye.
"""
import argparse
import os

import numpy as np
from PIL import Image


def luma(a):
    return a[..., 0] * 0.299 + a[..., 1] * 0.587 + a[..., 2] * 0.114


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("dir")
    ap.add_argument("pairs", nargs="+")
    ap.add_argument("--out", default="")
    a = ap.parse_args()
    rep = []
    for pair in a.pairs:
        box = None
        if "@" in pair:
            pair, b = pair.split("@")
            box = [float(x) for x in b.split(",")]
        u_name, l_name = pair.split(":")
        u = np.asarray(Image.open(os.path.join(a.dir, u_name)).convert("RGB")).astype(np.float64)
        l_ = np.asarray(Image.open(os.path.join(a.dir, l_name)).convert("RGB")).astype(np.float64)
        m = (luma(l_) - luma(u)) > 15
        if box:
            h, w = m.shape
            keep = np.zeros_like(m)
            keep[int(box[1] * h):int(box[3] * h), int(box[0] * w):int(box[2] * w)] = True
            m &= keep
        n = int(m.sum())
        if n == 0:
            rep.append("%s -> %s: no pixel changed" % (u_name, l_name))
            continue
        lu, ll = luma(u)[m].mean(), luma(l_)[m].mean()
        col = l_[m].mean(axis=0)
        rep.append("%s -> %s: %d pixels changed (%.3f%% of the frame); luma there %.0f unlit, %.0f lit (+%.0f); "
                   "lit mean RGB %.0f %.0f %.0f; brightest lit luma %.0f" % (
                       u_name, l_name, n, 100.0 * n / m.size, lu, ll, ll - lu, col[0], col[1], col[2], luma(l_)[m].max()))
        ys, xs = np.nonzero(m)
        pad = 12
        y0, y1 = max(0, ys.min() - pad), min(m.shape[0], ys.max() + pad)
        x0, x1 = max(0, xs.min() - pad), min(m.shape[1], xs.max() + pad)
        cu = Image.fromarray(u[y0:y1, x0:x1].astype(np.uint8))
        cl = Image.fromarray(l_[y0:y1, x0:x1].astype(np.uint8))
        k = max(1, min(4, 600 // max(1, y1 - y0)))
        cu = cu.resize((cu.width * k, cu.height * k), Image.NEAREST)
        cl = cl.resize((cl.width * k, cl.height * k), Image.NEAREST)
        s = Image.new("RGB", (cu.width * 2 + 8, cu.height), (255, 0, 255))
        s.paste(cu, (0, 0))
        s.paste(cl, (cu.width + 8, 0))
        s.save(os.path.join(a.out and os.path.dirname(a.out) or a.dir,
                            "crop_" + os.path.splitext(l_name)[0] + ".png"))
    text = "\n".join(rep)
    print(text)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as fh:
            fh.write(text + "\n")


if __name__ == "__main__":
    main()
