# Winding check of the exported udpriest.p3d (agent_guidelines/p3d-texturing-reminders.md, "What to do" 2):
# per face, cross(p1 - p0, p2 - p0) . (centroid - part centre) with the corners in REVERSED file order;
# the stock head gives "+" for about 95 % of its faces, an inside-out part gives mostly "-".
#   python check_winding.py [udpriest.p3d]
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "..", "apps", "tools", "BlenderAddon", "io_import_p3d"))
import mlod_writer as mw  # noqa: E402

path = sys.argv[1] if len(sys.argv) > 1 else r"D:\Arma_CWA_worktrees\kaiju-notes\priest\model\udpriest.p3d"
_, lods, warn = mw.read_mlod(open(path, "rb").read())


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def score(lod, faces, centre_fn):
    plus = 0
    for f in faces:
        c = [lod.points[k[0]] for k in reversed(f.corners)]
        n = cross(sub(c[1], c[0]), sub(c[2], c[0]))
        cen = tuple(sum(p[i] for p in c) / len(c) for i in range(3))
        if dot(n, sub(cen, centre_fn(cen))) > 0:
            plus += 1
    return plus, len(faces)


ok = True
for lod in lods:
    if lod.resolution > 10:
        continue
    pts = lod.points
    ours = [f for f in lod.faces if f.texture.lower().endswith("priest_co.paa")]
    stock_head = lod.selection("hlava")
    sh = [f for i, f in enumerate(lod.faces) if stock_head and i in stock_head.faces
          and not f.texture.lower().endswith("priest_co.paa")]

    def ys(f):
        return [pts[k[0]][1] for k in f.corners]

    def xs(f):
        return [pts[k[0]][0] for k in f.corners]

    hat = [f for f in ours if min(ys(f)) > 0.635]
    beard = [f for f in ours if 0.28 < min(ys(f)) and max(ys(f)) < 0.575 and min(xs(f)) > 0.0
             and max(abs(pts[k[0]][2]) for k in f.corners) < 0.1]
    rows = []
    if sh:
        hc = tuple(sum(pts[k[0]][i] for f in sh for k in f.corners) / sum(len(f.corners) for f in sh) for i in range(3))
        rows.append(("stock head", score(lod, sh, lambda c: hc)))
    if hat:
        cx = sum(pts[k[0]][0] for f in hat for k in f.corners) / sum(len(f.corners) for f in hat)
        cz = sum(pts[k[0]][2] for f in hat for k in f.corners) / sum(len(f.corners) for f in hat)
        rows.append(("kamilavka", score(lod, hat, lambda c: (cx, 0.73, cz))))
    if beard:
        rows.append(("beard (axis)", score(lod, beard, lambda c: (c[0] - 0.02, c[1], 0.0))))
    for name, (p, n) in rows:
        frac = p / n if n else 0
        flag = "OK" if frac > 0.8 else "INSIDE OUT?"
        if frac <= 0.8 and name != "beard (axis)":
            ok = False
        print("LOD %-8s %-14s %4d / %4d plus (%.0f%%) %s" % (mw.lod_name(lod.resolution), name, p, n, 100 * frac, flag))
print("warnings:", warn)
print("WINDING", "OK" if ok else "CHECK")
