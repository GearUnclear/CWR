# Paints the UDPriest atlas (512 x 512) procedurally and converts it to PAA (DXT1).
#   python paint_priest_texture.py [out_dir]
# Regions match build_priest.py (Blender UV space, v up; image rows run top down):
#   cloth  u 0..0.75,     v 0..1     black wool with vertical folds and a faint sheen
#   lining u 0.75..0.875, v 0..0.5   darker cloth (inside of skirt and sleeves)
#   beard  u 0.875..1,    v 0..0.5   grey and white strands, darker at the roots (top)
#   hat    u 0.75..1,     v 0.5..0.75 black felt, a soft light band near the top edge
#   silver u 0.75..0.875, v 0.75..1  polished silver
#   hair   u 0.875..1,    v 0.75..1  grey hair strands
import os
import subprocess
import sys

import numpy as np
from PIL import Image, ImageFilter

N = 512
OUT = sys.argv[1] if len(sys.argv) > 1 else r"D:\Arma_CWA_worktrees\kaiju-notes\priest\texture"
TOOLS = r"D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonTools.exe"
rng = np.random.default_rng(1054)


def region(u0, v0, u1, v1):
    x0, x1 = int(u0 * N), int(u1 * N)
    y0, y1 = int((1 - v1) * N), int((1 - v0) * N)
    return slice(y0, y1), slice(x0, x1), (y1 - y0, x1 - x0)


def noise(shape, blur):
    a = rng.normal(0, 1, shape).astype(np.float32)
    im = Image.fromarray(((a - a.min()) / (np.ptp(a) + 1e-6) * 255).astype(np.uint8))
    im = im.filter(ImageFilter.GaussianBlur(blur))
    b = np.asarray(im).astype(np.float32) / 255.0
    return (b - b.mean()) / (b.std() + 1e-6)


img = np.zeros((N, N, 3), np.float32)

# cloth: vertical folds (low frequency along u, stretched along v), weave grain, a faint cool sheen on fold crests
ys, xs, shp = region(0.0, 0.0, 0.75, 1.0)
h, w = shp
u = np.linspace(0, 1, w)[None, :]
v = np.linspace(0, 1, h)[:, None]
folds = (0.55 * np.sin(2 * np.pi * (u * 9 + 0.15 * np.sin(2 * np.pi * v * 1.3)))
         + 0.35 * np.sin(2 * np.pi * (u * 23 + 0.3)) * (0.6 + 0.4 * v)
         + 0.25 * np.sin(2 * np.pi * (u * 4 + 0.6)))
folds = folds + 0.35 * noise((h // 8 + 1, w), 1.5).repeat(8, axis=0)[:h, :]  # stretched along v: vertical
folds = folds / np.abs(folds).max()
grain = noise((h, w), 0.6) * 0.5 + noise((h, w), 2.5) * 0.5
base = 30 + 15 * folds + 2.5 * grain
crest = np.clip(folds - 0.55, 0, 1) * 18
cloth = np.stack([base + crest * 0.9, base + crest * 0.95, base * 1.08 + crest * 1.1], -1)
img[ys, xs] = cloth

# lining
ys, xs, shp = region(0.75, 0.0, 0.875, 0.5)
g = noise(shp, 1.0)
img[ys, xs] = np.stack([16 + 3 * g, 16 + 3 * g, 18 + 3 * g], -1)

# beard: strands (high frequency along u, long along v), roots darker, tips lighter
ys, xs, shp = region(0.875, 0.0, 1.0, 0.5)
h, w = shp
strands = noise((h // 10 + 1, w), 0.7).repeat(10, axis=0)[:h]
strands = Image.fromarray(np.uint8(np.clip(strands * 40 + 128, 0, 255))).filter(ImageFilter.GaussianBlur((0.4)))
strands = (np.asarray(strands).astype(np.float32) - 128) / 40
vv = np.linspace(0, 1, h)[:, None]  # 0 at the top of the region = beard root (v high)
tone = 150 + 45 * vv + 28 * strands
img[ys, xs] = np.stack([tone * 0.98, tone * 0.98, tone * 1.0], -1)

# hair (back of the head): greyer, a bit darker
ys, xs, shp = region(0.875, 0.75, 1.0, 1.0)
h, w = shp
st = noise((h // 8 + 1, w), 0.7).repeat(8, axis=0)[:h]
tone = 120 + 20 * np.linspace(0, 1, h)[:, None] + 24 * st
img[ys, xs] = np.stack([tone, tone, tone * 1.02], -1)

# hat: black felt, a soft light band near the top (the rim catches the sky)
ys, xs, shp = region(0.75, 0.5, 1.0, 0.75)
h, w = shp
vv = np.linspace(1, 0, h)[:, None]  # 1 at the top edge
felt = 24 + 3 * noise(shp, 1.2) + 14 * np.exp(-((vv - 0.93) / 0.05) ** 2) + 5 * vv
img[ys, xs] = np.stack([felt, felt, felt * 1.06], -1)

# silver
ys, xs, shp = region(0.75, 0.75, 0.875, 1.0)
h, w = shp
yy, xx = np.mgrid[0:h, 0:w]
d = np.hypot((xx - w * 0.4) / w, (yy - h * 0.35) / h)
sil = 175 + 70 * np.exp(-(d / 0.25) ** 2) + 6 * noise(shp, 1.0)
img[ys, xs] = np.stack([sil * 0.97, sil * 0.98, sil * 1.0], -1)

img = np.clip(img, 0, 255).astype(np.uint8)
os.makedirs(OUT, exist_ok=True)
png = os.path.join(OUT, "priest_co.png")
Image.fromarray(img).save(png)
paa = os.path.join(OUT, "priest_co.paa")
r = subprocess.run([TOOLS, "image", "convert", png, paa, "-f", "DXT1"], capture_output=True, text=True)
print(r.stdout[-400:], r.stderr[-400:])
print("TEXTURE-DONE", png, paa, os.path.exists(paa))
