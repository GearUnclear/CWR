"""Offline judge of the glow look 5 and rim light frames (gar_look5_real, kjVersion 5).

Every lit frame <name>.png has an unlit twin <name>_u.png shot at the same frozen instant. The pixels
that changed (any channel by more than 18) are the mask: the lit fins, or the rim. Per frame:

- mask size, mean RGB of the masked pixels lit and unlit;
- saturation (HSV, 0..1) of the masked pixels lit and unlit;
- the sky: the median colour of a strip just above the mask's bounding box in the unlit frame
  (rows 6 to 40 px above it), pixels that are not in the mask;
- contrast against the sky, lit and unlit: the RGB distance of the mean fin colour from the sky
  colour, and the luma difference. The critique's fault was lit fins closer to the sky than the
  unlit stone fins; the "gain" column is (lit distance) / (unlit distance);
- clipped (a channel at 250 or more) and white (all three at 245 or more) shares.

It also writes a sheet per <time>_<view> with crops (unlit, look 3 at 1.52, look 5 at each
strength) and one with the rim shots, and a strip of the wave frames.

  python look5_frames.py <run folder with the PNG frames> <out folder>
"""

import glob
import os
import sys

import numpy as np
from PIL import Image, ImageDraw


def load(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.float32)


def sat(px):
    hi = px.max(axis=1)
    lo = px.min(axis=1)
    return np.where(hi > 1, (hi - lo) / np.maximum(hi, 1), 0)


def luma(c):
    return 0.3 * c[..., 0] + 0.59 * c[..., 1] + 0.11 * c[..., 2]


def judge_pair(folder, name):
    lit = load(os.path.join(folder, name + ".png"))
    un = load(os.path.join(folder, name + "_u.png"))
    mask = np.abs(lit - un).max(axis=2) > 18
    n = int(mask.sum())
    if n < 20:
        return None, f"{name}: mask {n} px (nothing changed)"
    ys, xs = np.nonzero(mask)
    box = (int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1)
    top = box[1]
    y0, y1 = max(top - 40, 0), max(top - 6, 0)
    sky = None
    if y1 > y0:
        strip = un[y0:y1, box[0]:box[2]]
        smask = ~mask[y0:y1, box[0]:box[2]]
        if smask.sum() > 10:
            sky = np.median(strip[smask], axis=0)
    pl, pu = lit[mask], un[mask]
    ml, mu = pl.mean(axis=0), pu.mean(axis=0)
    sl, su = float(sat(pl).mean()), float(sat(pu).mean())
    clipped = float((pl.max(axis=1) >= 250).mean())
    white = float((pl.min(axis=1) >= 245).mean())
    line = (f"{name}: mask {n} px, lit RGB {ml[0]:.0f} {ml[1]:.0f} {ml[2]:.0f} (unlit {mu[0]:.0f} {mu[1]:.0f} {mu[2]:.0f}), "
            f"sat {sl:.2f} (unlit {su:.2f}), clipped {clipped * 100:.1f}%, white {white * 100:.1f}%")
    res = dict(n=n, ml=ml, mu=mu, sl=sl, su=su, box=box)
    if sky is not None:
        dl = float(np.linalg.norm(ml - sky))
        du = float(np.linalg.norm(mu - sky))
        line += (f"; sky RGB {sky[0]:.0f} {sky[1]:.0f} {sky[2]:.0f}, distance to sky lit {dl:.0f} unlit {du:.0f} "
                 f"(gain {dl / max(du, 1):.2f}), luma lit-sky {luma(ml) - luma(sky):+.0f} unlit-sky {luma(mu) - luma(sky):+.0f}")
        res.update(sky=sky, dl=dl, du=du)
    return res, line


def tile(folder, name, box, scale, label):
    im = Image.open(os.path.join(folder, name + ".png")).convert("RGB").crop(box)
    if scale > 1:
        im = im.resize((im.width * scale, im.height * scale), Image.NEAREST)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, 8 * len(label) + 6, 14], fill=(0, 0, 0))
    d.text((3, 2), label, fill=(255, 255, 0))
    return im


def sheet(folder, out, fname, names, box):
    if not names or box is None:
        return
    w, h = box[2] - box[0], box[3] - box[1]
    scale = max(1, min(4, int(320 / max(h, 1))))
    tiles = [tile(folder, n, box, scale, lab) for n, lab in names if os.path.exists(os.path.join(folder, n + ".png"))]
    if not tiles:
        return
    per = 5
    rows = [tiles[i:i + per] for i in range(0, len(tiles), per)]
    W = max(sum(t.width for t in r) + 4 * len(r) for r in rows)
    H = sum(max(t.height for t in r) + 4 for r in rows)
    sh = Image.new("RGB", (W, H), (40, 40, 40))
    y = 0
    for r in rows:
        x = 0
        for t in r:
            sh.paste(t, (x, y))
            x += t.width + 4
        y += max(t.height for t in r) + 4
    sh.save(os.path.join(out, fname))


def judge(folder, out):
    os.makedirs(out, exist_ok=True)
    lines = []
    names = sorted(os.path.basename(p)[:-6] for p in glob.glob(os.path.join(folder, "*_u.png")))
    sets = {}
    for name in names:
        if "_wave" in name:
            continue
        res, line = judge_pair(folder, name)
        lines.append(line)
        tv = "_".join(name.split("_")[:2])
        sets.setdefault(tv, []).append((name, res))
    for tv, items in sets.items():
        # crop box: the look 5 at 1.0 mask, padded
        ref = next((r for n, r in items if n.endswith("l5_100") and r), None) or next((r for n, r in items if r), None)
        if not ref:
            continue
        b = ref["box"]
        img = Image.open(os.path.join(folder, items[0][0] + ".png"))
        pad = max(20, (b[3] - b[1]) // 4)
        box = (max(b[0] - pad, 0), max(b[1] - pad, 0), min(b[2] + pad, img.width), min(b[3] + pad, img.height))
        look = [(f"{tv}_l5_030_u", "unlit")] + [(n, n[len(tv) + 1:]) for n, _ in items if "rim" not in n and "orange" not in n]
        sheet(folder, out, f"sheet_{tv}_look.png", look, box)
        rim = [(f"{tv}_l5_030_u", "unlit")] + [(n, n[len(tv) + 1:]) for n, _ in items if "rim" in n]
        if len(rim) > 1:
            # the rim lives on the whole outline: crop around his whole body instead
            rr = [r for n, r in items if "rim" in n and r]
            if rr:
                xs0 = min(r["box"][0] for r in rr)
                ys0 = min(r["box"][1] for r in rr)
                xs1 = max(r["box"][2] for r in rr)
                ys1 = max(r["box"][3] for r in rr)
                rbox = (max(xs0 - 20, 0), max(ys0 - 20, 0), min(xs1 + 20, img.width), min(ys1 + 20, img.height))
                sheet(folder, out, f"sheet_{tv}_rim.png", rim, rbox)
    # wave strips
    for tv in sorted({"_".join(os.path.basename(p).split("_")[:2]) for p in glob.glob(os.path.join(folder, "*_wave_01.png"))}):
        frames = [(f"{tv}_wave_u", "unlit")] + [(f"{tv}_wave_{k:02d}", f"{k * 0.2:.1f}s") for k in range(1, 18)]
        frames.append((f"{tv}_wave_drain", "drain"))
        res, _ = judge_pair(folder, f"{tv}_wave_drain") if os.path.exists(os.path.join(folder, f"{tv}_wave_drain_u.png")) else (None, "")
        lit = load(os.path.join(folder, f"{tv}_wave_08.png"))
        un = load(os.path.join(folder, f"{tv}_wave_u.png"))
        m = np.abs(lit - un).max(axis=2) > 18
        for k in range(1, 18):
            p = os.path.join(folder, f"{tv}_wave_{k:02d}.png")
            if os.path.exists(p):
                m |= np.abs(load(p) - un).max(axis=2) > 18
        if m.sum() < 20:
            continue
        ys, xs = np.nonzero(m)
        pad = 20
        box = (max(int(xs.min()) - pad, 0), max(int(ys.min()) - pad, 0), min(int(xs.max()) + pad, lit.shape[1]),
               min(int(ys.max()) + pad, lit.shape[0]))
        sheet(folder, out, f"strip_{tv}_wave.png", frames, box)
        for k in (3, 6, 9, 12, 17):
            p = os.path.join(folder, f"{tv}_wave_{k:02d}.png")
            if os.path.exists(p):
                px = load(p)[m]
                lines.append(f"{tv} wave {k * 0.2:.1f}s: fin area mean RGB {px.mean(axis=0).round(0)}, sat {sat(px).mean():.2f}")
    with open(os.path.join(out, "report.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    judge(sys.argv[1], sys.argv[2])
