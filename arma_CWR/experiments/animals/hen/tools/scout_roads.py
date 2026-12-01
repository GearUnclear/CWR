"""Offline road scout for the hen tests on Everon (world Eden), from the scout lane's WRP dumps.

    python scout_roads.py [--near 5300 4075] [--radius 2500] [--top 12] [--json out.json]

Reads (read only) D:\\Arma_CWA\\tmp\\trailer-bonfire\\preprod\\scout\\data\\eden_height.npy (H[iz, ix], 50 m grid)
and eden_objects.csv + model_categories.csv. Terrain height is the engine's own interpolation
(Landscape::SurfaceY: two planar triangles per 50 m cell, split on the x + z = 1 diagonal), so a grade inside
one triangle is exact. For every road piece it estimates the road heading from the neighbouring pieces, samples
the terrain along the heading from -6 m to +6 m, fits the grade, and lists every non-road object whose origin is
within 5 m of the 10 m stretch (houses, walls and other big models within 12 m are counted too).
Prints two candidate lists, flat (|grade| < 1 percent, straight) and sloped (5 to 15 percent), nearest the given
point first. The in-game probe (zz_scout) confirms the picks with kjGround, the road objects' own getDir and
nearestObjects.
"""
import argparse
import csv
import json
import math
import os

import numpy as np

DATA = r'D:\Arma_CWA\tmp\trailer-bonfire\preprod\scout\data'
BIG = ('house', 'church', 'castle', 'ruin', 'building', 'barn', 'factory', 'military', 'tower', 'fuel', 'wall',
       'fence', 'pier', 'lighthouse', 'bridge')
SKIP = ('road',)


def load():
    H = np.load(os.path.join(DATA, 'eden_height.npy'))
    cats = {}
    with open(os.path.join(DATA, 'model_categories.csv'), encoding='utf-8') as f:
        for r in csv.DictReader(f):
            cats[r['model']] = r['category']
    objs = []
    with open(os.path.join(DATA, 'eden_objects.csv'), encoding='utf-8') as f:
        for r in csv.DictReader(f):
            objs.append((r['model'], cats.get(r['model'], 'other'), float(r['x']), float(r['z']), float(r['elev'])))
    return H, objs


def surface(H, x, z, grid=50.0):
    xr, zr = x / grid, z / grid
    xi, zi = int(math.floor(xr)), int(math.floor(zr))
    xin, zin = xr - xi, zr - zi
    y00 = H[zi, xi]
    y01 = H[zi, xi + 1]      # x + 1
    y10 = H[zi + 1, xi]      # z + 1
    y11 = H[zi + 1, xi + 1]
    if xin <= 1 - zin:
        return y00 + (y10 - y00) * zin + (y01 - y00) * xin
    return y11 + (y01 - y11) * (1 - zin) + (y10 - y11) * (1 - xin)


def heading_of(road, i):
    """road heading (0..180) from the road pieces within 30 m: principal axis of their centres"""
    x0, z0 = road[i][2], road[i][3]
    pts = [(r[2], r[3]) for r in road if (r[2] - x0) ** 2 + (r[3] - z0) ** 2 < 30 ** 2]
    if len(pts) < 2:
        return None, 0.0
    a = np.array(pts) - np.mean(pts, axis=0)
    w, v = np.linalg.eigh(a.T @ a)
    d = v[:, 1]
    h = math.degrees(math.atan2(d[0], d[1])) % 180.0
    straight = 1.0 - (w[0] / w[1] if w[1] > 0 else 1.0)  # 1 = all on one line
    return h, straight


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--near', nargs=2, type=float, default=[5300.0, 4075.0])
    ap.add_argument('--radius', type=float, default=2500.0)
    ap.add_argument('--top', type=int, default=12)
    ap.add_argument('--json')
    a = ap.parse_args()
    H, objs = load()
    nx, nz = a.near
    road = [o for o in objs if o[1] == 'road' and (o[2] - nx) ** 2 + (o[3] - nz) ** 2 < (a.radius + 50) ** 2]
    other = [o for o in objs if o[1] not in SKIP and (o[2] - nx) ** 2 + (o[3] - nz) ** 2 < (a.radius + 80) ** 2]
    other_xy = np.array([(o[2], o[3]) for o in other]) if other else np.zeros((0, 2))
    out = []
    for i, r in enumerate(road):
        h, straight = heading_of(road, i)
        if h is None:
            continue
        x0, z0 = r[2], r[3]
        dx, dz = math.sin(math.radians(h)), math.cos(math.radians(h))
        s = np.arange(-6.0, 6.01, 1.0)
        y = np.array([surface(H, x0 + k * dx, z0 + k * dz) for k in s])
        g, c = np.polyfit(s, y, 1)
        dev = float(np.max(np.abs(y - (g * s + c))))
        # cross slope
        cy = [surface(H, x0 + k * dz, z0 - k * dx) for k in (-2.0, 2.0)]
        cross = (cy[1] - cy[0]) / 4.0
        # clutter: distance from each object to the stretch [-5, +5] m along the heading
        rel = other_xy - np.array([x0, z0])
        along = np.clip(rel[:, 0] * dx + rel[:, 1] * dz, -5.0, 5.0)
        dist = np.hypot(rel[:, 0] - along * dx, rel[:, 1] - along * dz)
        near = []
        for j in np.nonzero(dist < 12.0)[0]:
            o = other[j]
            lim = 12.0 if o[1] in BIG else 5.0
            if dist[j] < lim:
                near.append('%s %.1fm' % (os.path.basename(o[0]).replace('.p3d', ''), dist[j]))
        out.append(dict(model=os.path.basename(r[0]), x=round(x0, 1), z=round(z0, 1), heading=round(h, 1),
                        straight=round(float(straight), 4), grade_pct=round(100 * float(g), 2), dev_m=round(dev, 3),
                        cross_pct=round(100 * float(cross), 2), ground=round(float(surface(H, x0, z0)), 2),
                        dist=round(math.hypot(x0 - nx, z0 - nz)), clutter=near))
    flat = [o for o in out if abs(o['grade_pct']) < 1.0 and not o['clutter'] and o['straight'] > 0.97 and o['dev_m'] < 0.02]
    slope = [o for o in out if 5.0 <= abs(o['grade_pct']) <= 15.0 and not o['clutter'] and o['straight'] > 0.97 and o['dev_m'] < 0.05]
    flat.sort(key=lambda o: o['dist'])
    slope.sort(key=lambda o: o['dist'])
    print('%d road pieces within %.0f m of %s' % (len(out), a.radius, a.near))
    for name, lst in (('FLAT', flat), ('SLOPE', slope)):
        print('== %s (%d)' % (name, len(lst)))
        for o in lst[:a.top]:
            print('  [%7.1f, %7.1f] hdg %5.1f grade %+6.2f%% cross %+6.2f%% dev %.3f straight %.3f %s dist %d' % (
                o['x'], o['z'], o['heading'], o['grade_pct'], o['cross_pct'], o['dev_m'], o['straight'], o['model'], o['dist']))
    gate = sorted(out, key=lambda o: (o['x'] - nx) ** 2 + (o['z'] - nz) ** 2)[:6]
    print('== nearest pieces to the given point')
    for o in gate:
        print('  [%7.1f, %7.1f] hdg %5.1f grade %+6.2f%% cross %+6.2f%% %s clutter %s' % (
            o['x'], o['z'], o['heading'], o['grade_pct'], o['cross_pct'], o['model'], o['clutter'][:4]))
    if a.json:
        with open(a.json, 'w', encoding='utf-8') as f:
            json.dump(dict(flat=flat[:a.top], slope=slope[:a.top], gate=gate), f, indent=1)


if __name__ == '__main__':
    main()
