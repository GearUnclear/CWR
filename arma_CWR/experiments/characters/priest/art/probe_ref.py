# Probe the stock civil2stary in Blender model space: LODs, selection bounds, materials,
# and a round-trip export as the stand-in udpriest_rt.p3d.
# blender --background --factory-startup --python probe_ref.py -- out.json
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import priest_common as pc  # noqa: E402
import bpy  # noqa: E402

pc.register()
from io_import_p3d import export_p3d  # noqa: E402

out = sys.argv[sys.argv.index("--") + 1]
root = pc.import_ref()
res = {"root": root.name, "lods": {}}
for r, o in sorted(pc.lod_objects(root).items()):
    me = o.data
    info = {"name": o.name, "coll": [c.name for c in o.users_collection], "verts": len(me.vertices),
            "faces": len(me.polygons), "loc": list(o.location),
            "props": {k: (str(o[k])[:80]) for k in o.keys()},
            "materials": [m.name if m else None for m in me.materials]}
    groups = {}
    for vg in o.vertex_groups:
        pts = [o.matrix_world @ v.co for v in me.vertices if any(g.group == vg.index and g.weight > 0 for g in v.groups)]
        if pts:
            mn = [min(p[i] for p in pts) for i in range(3)]
            mx = [max(p[i] for p in pts) for i in range(3)]
            groups[vg.name] = {"n": len(pts), "min": [round(x, 3) for x in mn], "max": [round(x, 3) for x in mx]}
    info["groups"] = groups
    res["lods"][str(r)] = info
res["collections"] = [c.name for c in root.children_recursive]
summary = export_p3d.export_p3d(os.path.join(pc.MODEL_DIR, "udpriest_rt.p3d"), root)
res["export"] = {k: v for k, v in summary.items() if k != "lods"}
with open(out, "w") as f:
    json.dump(res, f, indent=1, default=str)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(pc.MODEL_DIR, "ref_import.blend"))
print("PROBE-DONE")
