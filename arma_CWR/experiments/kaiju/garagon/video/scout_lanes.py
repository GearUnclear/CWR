"""[garagon] Clear sight lanes from candidate cameras, from a gv_scout inventory (video lane).

    python scout_lanes.py <gv_scout run> --cam 5040,3960 [--cam ...] [--b0 250 --b1 310] [--far 320]
    python scout_lanes.py <gv_scout run> --to 4900,3960 --cam 5040,3960   # what stands on that one line

For each camera, every half degree of bearing from b0 to b1: the nearest static (GVB line) whose disc
(houses 7 m, lighter statics 3 m) the ray crosses, as a strip: '.' clear to --far, 'T' a tree or other
light static first, 'H' a house first, with the distance in tens of metres. A low camera sees a 40 m
creature's feet only down a clear lane.
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scout_map import read  # noqa: E402


def hits(objs, cx, cy, b, far):
    ux, uy = math.sin(math.radians(b)), math.cos(math.radians(b))
    best = None
    for o in objs:
        r = 7.0 if o['mass'] >= 10000 else 3.0
        dx, dy = o['x'] - cx, o['y'] - cy
        t = dx * ux + dy * uy
        if t < 2 or t > far:
            continue
        lat = abs(dx * uy - dy * ux)
        if lat <= r and (best is None or t < best[0]):
            best = (t, o)
    return best


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('run')
    ap.add_argument('--cam', action='append', default=[])
    ap.add_argument('--to', default='')
    ap.add_argument('--b0', type=float, default=250)
    ap.add_argument('--b1', type=float, default=310)
    ap.add_argument('--far', type=float, default=320)
    a = ap.parse_args()
    _, objs = read(a.run)
    objs = [o for o in objs if not o['name'].endswith('pruchozi') and 'les ' not in o['name']]
    for c in a.cam:
        cx, cy = [float(v) for v in c.split(',')]
        if a.to:
            tx, ty = [float(v) for v in a.to.split(',')]
            d = math.hypot(tx - cx, ty - cy)
            b = math.degrees(math.atan2(tx - cx, ty - cy)) % 360
            print('cam %s -> %s: bearing %.1f, %.0f m' % (c, a.to, b, d))
            ux, uy = (tx - cx) / d, (ty - cy) / d
            for o in objs:
                dx, dy = o['x'] - cx, o['y'] - cy
                t = dx * ux + dy * uy
                lat = dx * uy - dy * ux
                if 2 < t < d + 10 and abs(lat) < 15:
                    print('   at %5.0f m, %+5.1f m %s: %s %s (%.0f kg)' % (t, lat, 'right' if lat > 0 else 'left', o['type'] or '-', o['name'].split(': ')[-1], o['mass']))
            continue
        row = []
        b = a.b0
        while b <= a.b1 + 1e-6:
            h = hits(objs, cx, cy, b, a.far)
            if h is None:
                row.append(' .')
            else:
                row.append(('H' if h[1]['mass'] >= 10000 else 'T') + ('%d' % min(9, int(h[0] // 40))))
            b += 1.0
        print('cam %-12s %s' % (c, ''.join(row)))
    if not a.to:
        print('bearings %g..%g every 1 deg; digit = distance of the first hit in 40 m steps (0 = under 40 m)' % (a.b0, a.b1))


if __name__ == '__main__':
    main()
