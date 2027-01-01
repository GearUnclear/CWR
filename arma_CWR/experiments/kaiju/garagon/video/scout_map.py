"""[garagon] Draws a top-down scout map from a gv_scout run log (video lane).

    python scout_map.py <run folder or game_stdout.log> <out.png> [--x0 4400 --x1 5700 --y0 3500 --y1 4600]
        [--px 1.0] [--mark x,y,label ...] [--sun 294]

Reads the GVH lines (ground height grid, 25 m) and the GVB lines (statics of 20 kg and up) that
gv_scout.test.sqf logs. Draws the height field as grey shading with 5 m contours, buildings (10 t and up)
as numbered red squares, lighter statics (trees, fences, lamps) as small green dots, and an arrow toward
the sun's bearing. Also writes <out>.txt: every building with its number, type, position, heading.
North is up, x grows to the right.
"""
import argparse
import os
import re

import numpy as np
from PIL import Image, ImageDraw

LINE = re.compile(r'"(GV[BH][ |].*)"\s*$')


def read(path):
    if os.path.isdir(path):
        for root, _, files in os.walk(path):
            if 'game_stdout.log' in files:
                path = os.path.join(root, 'game_stdout.log')
                break
    hrows = {}
    objs = []
    with open(path, encoding='utf-8', errors='replace') as f:
        for raw in f:
            m = LINE.search(raw)
            if not m:
                continue
            s = m.group(1)
            if s.startswith('GVH '):
                p = s.split()
                hrows[float(p[1])] = [float(v) for v in p[2:]]
            elif s.startswith('GVB|'):
                p = s.split('|')
                pos = [float(v) for v in p[2].strip('[]').split(',')]
                objs.append(dict(type=p[1], x=pos[0], y=pos[1], z=pos[2], dir=float(p[3]), mass=float(p[4]),
                                 name=p[5], static=p[6]))
    return hrows, objs


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    ap.add_argument('out')
    ap.add_argument('--x0', type=float, default=4400)
    ap.add_argument('--x1', type=float, default=5700)
    ap.add_argument('--y0', type=float, default=3500)
    ap.add_argument('--y1', type=float, default=4600)
    ap.add_argument('--px', type=float, default=1.0, help='pixels per metre')
    ap.add_argument('--hx0', type=float, default=4400)
    ap.add_argument('--hstep', type=float, default=25)
    ap.add_argument('--sun', type=float, default=294)
    ap.add_argument('--mark', nargs='*', default=[])
    a = ap.parse_args()
    hrows, objs = read(a.log)
    W = int((a.x1 - a.x0) * a.px)
    H = int((a.y1 - a.y0) * a.px)

    def P(x, y):
        return ((x - a.x0) * a.px, (a.y1 - y) * a.px)

    img = Image.new('RGB', (W, H), (20, 20, 20))
    if hrows:
        ys = sorted(hrows)
        grid = np.array([hrows[y] for y in ys])
        xs = a.hx0 + a.hstep * np.arange(grid.shape[1])
        hmin, hmax = float(grid.min()), float(grid.max())
        # bilinear sample per pixel
        px = a.x0 + (np.arange(W) + 0.5) / a.px
        py = a.y1 - (np.arange(H) + 0.5) / a.px
        fx = np.clip((px - xs[0]) / a.hstep, 0, len(xs) - 1.001)
        fy = np.clip((py - ys[0]) / a.hstep, 0, len(ys) - 1.001)
        ix, iy = fx.astype(int), fy.astype(int)
        tx, ty = fx - ix, fy - iy
        g00 = grid[np.ix_(iy, ix)]
        g01 = grid[np.ix_(iy, ix + 1)]
        g10 = grid[np.ix_(iy + 1, ix)]
        g11 = grid[np.ix_(iy + 1, ix + 1)]
        txm, tym = tx[None, :], ty[:, None]
        h = (g00 * (1 - txm) + g01 * txm) * (1 - tym) + (g10 * (1 - txm) + g11 * txm) * tym
        shade = 40 + 150 * (h - hmin) / max(1e-3, hmax - hmin)
        rgb = np.stack([shade * 0.85, shade, shade * 0.85], -1)
        band = (np.floor(h / 5) % 2) == 0
        rgb[band] *= 0.88
        sea = h < 0.5
        rgb[sea] = [30, 50, 90]
        img = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
        print('heights %.1f .. %.1f m' % (hmin, hmax))
    d = ImageDraw.Draw(img)
    # grid lines every 100 m
    for gx in range(int(a.x0 // 100 * 100), int(a.x1) + 1, 100):
        x, _ = P(gx, a.y0)
        d.line([(x, 0), (x, H)], fill=(70, 70, 90))
        d.text((x + 2, 2), str(gx), fill=(200, 200, 255))
    for gy in range(int(a.y0 // 100 * 100), int(a.y1) + 1, 100):
        _, y = P(a.x0, gy)
        d.line([(0, y), (W, y)], fill=(70, 70, 90))
        d.text((2, y + 2), str(gy), fill=(200, 200, 255))
    big = [o for o in objs if o['mass'] >= 10000]
    small = [o for o in objs if o['mass'] < 10000]
    for o in small:
        x, y = P(o['x'], o['y'])
        d.ellipse([x - 1.5, y - 1.5, x + 1.5, y + 1.5], fill=(60, 200, 60))
    big.sort(key=lambda o: (-o['y'], o['x']))
    lines = []
    for i, o in enumerate(big):
        x, y = P(o['x'], o['y'])
        r = 5 * a.px
        d.rectangle([x - r, y - r, x + r, y + r], outline=(255, 60, 60), width=2)
        d.text((x + r + 1, y - r), str(i), fill=(255, 230, 120))
        lines.append('%3d %-22s x %7.1f y %7.1f h %6.1f dir %5.0f mass %8.0f %s' % (i, o['type'], o['x'], o['y'], o['z'], o['dir'], o['mass'], o['name']))
    for m in a.mark:
        p = m.split(',')
        x, y = P(float(p[0]), float(p[1]))
        d.ellipse([x - 6, y - 6, x + 6, y + 6], outline=(80, 200, 255), width=3)
        d.text((x + 8, y + 4), p[2] if len(p) > 2 else '', fill=(80, 220, 255))
    # sun arrow from the map centre
    import math
    cx, cy = W / 2, H / 2
    b = math.radians(a.sun)
    d.line([(cx, cy), (cx + 120 * math.sin(b), cy - 120 * math.cos(b))], fill=(255, 180, 40), width=4)
    d.text((cx + 125 * math.sin(b), cy - 125 * math.cos(b)), 'sun %d' % a.sun, fill=(255, 180, 40))
    img.save(a.out)
    with open(os.path.splitext(a.out)[0] + '.txt', 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print('%d buildings, %d small statics -> %s' % (len(big), len(small), a.out))


if __name__ == '__main__':
    main()
