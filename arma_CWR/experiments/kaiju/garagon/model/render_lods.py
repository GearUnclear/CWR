"""A look at a finished Garagon P3D as the game would read it: every visual LOD, the collision shape
and the hit shape, read back with the add-on's importer and drawn with back faces culled (so a face
that is inside out shows as a hole). Fins are tinted by band (kj_glow1 blue .. kj_glow7 white).

  blender --background --factory-startup --python render_lods.py -- <garagon.p3d> <out.png> [--px 420] [--view q3|side|front|back]

Workbench, no lights to set up. Not a judgement of the paint: the sheets are shown flat.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE_ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
ADDON_DIR = os.path.join(ENGINE_ROOT, "apps", "tools", "BlenderAddon")
sys.path.insert(0, ADDON_DIR)
os.environ.setdefault("POSEIDON_FORMATS_DLL", r"D:\Arma_CWA\arma_CWR\dist\x64-win-rwdi\PoseidonFormats.dll")
import io_import_p3d as addon  # noqa: E402
from io_import_p3d import import_p3d  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:]
P3D, OUT = os.path.abspath(argv[0]), os.path.abspath(argv[1])
PX = int(argv[argv.index("--px") + 1]) if "--px" in argv else 420
VIEW = argv[argv.index("--view") + 1] if "--view" in argv else "q3"
addon.register()
bpy.ops.wm.read_factory_settings(use_empty=True)
import_p3d.do_import(bpy.context, P3D, {"import_materials": False, "import_selections": True, "import_normals": True,
                                        "import_proxies": False, "import_properties": False, "lod_filter": "ALL",
                                        "keep_model_space": True})
scene = bpy.context.scene
for lc in scene.view_layers[0].layer_collection.children:
    def unexclude(l):
        l.exclude = False
        for c in l.children:
            unexclude(c)
    unexclude(lc)
objs = sorted([o for o in bpy.data.objects if o.type == "MESH" and "cwr_lod_resolution" in o.keys()], key=lambda o: o["cwr_lod_index"])
visual = [o for o in objs if float(o["cwr_lod_resolution"]) < 1000.0]
geo = [o for o in objs if abs(float(o["cwr_lod_resolution"]) - 1e13) / 1e13 < 1e-3]
fire = [o for o in objs if abs(float(o["cwr_lod_resolution"]) - 7e15) / 7e15 < 1e-3]

BAND_RGB = {n: (0.25 + 0.11 * n, 0.45 + 0.08 * n, 1.0, 1.0) for n in range(1, 8)}


def colour(o, tint_bands=True, base=(0.42, 0.38, 0.45, 1.0)):
    me = o.data
    attr = me.color_attributes.new("show", "BYTE_COLOR", "CORNER")
    vg = {g.name.lower(): g.index for g in o.vertex_groups}
    member = {}
    for v in me.vertices:
        for g in v.groups:
            member.setdefault(g.group, set()).add(v.index)
    band_of_face = np.zeros(len(me.polygons), dtype=np.int32)
    for n in range(1, 8):
        idx = vg.get("kj_glow%d" % n)
        if idx is None:
            continue
        s = member.get(idx, set())
        for p in me.polygons:
            if all(v in s for v in p.vertices):
                band_of_face[p.index] = n
    for p in me.polygons:
        c = BAND_RGB[band_of_face[p.index]] if (tint_bands and band_of_face[p.index]) else base
        for li in p.loop_indices:
            attr.data[li].color = c
    me.color_attributes.active_color = attr


for o in visual:
    colour(o)
for o in geo:
    colour(o, False, (0.9, 0.35, 0.2, 1.0))
for o in fire:
    colour(o, False, (0.2, 0.8, 0.4, 1.0))

shade = scene.display.shading
scene.render.engine = "BLENDER_WORKBENCH"
shade.light = "STUDIO"
shade.color_type = "VERTEX"
shade.show_backface_culling = True
shade.show_xray = False
scene.render.resolution_x = PX
scene.render.resolution_y = int(PX * 1.25)
scene.render.film_transparent = False
scene.world = bpy.data.worlds.new("w")
scene.world.color = (0.08, 0.08, 0.09)
cam_data = bpy.data.cameras.new("cam")
cam_data.type = "ORTHO"
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
# Blender space of the import: x = his left, y = back (keep_model_space maps game z to Blender y), z = up
yaw = {"q3": -35.0, "side": -90.0, "front": 0.0, "back": 180.0}[VIEW]
d = Vector((math.sin(math.radians(yaw)), -math.cos(math.radians(yaw)), 0.25)).normalized()


def render(show, path):
    for o in objs:
        o.hide_render = o not in show
    pts = [o.matrix_world @ Vector(c) for o in show for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    c = (lo + hi) * 0.5
    cam.location = c + 120.0 * d
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    cam_data.ortho_scale = 1.15 * max((hi - lo).length * 0.8, 10.0)
    cam_data.clip_end = 400.0
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(path)
    w, h = img.size
    buf = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(buf)
    bpy.data.images.remove(img)
    os.remove(path)
    return buf.reshape(h, w, 4)


tiles = []
tmp = OUT + ".tile.png"
for o in visual:
    tiles.append(render([o], tmp))
if geo:
    tiles.append(render(geo, tmp))
if fire:
    tiles.append(render(fire, tmp))
sheet = np.concatenate(tiles, axis=1)
h, w, _ = sheet.shape
img = bpy.data.images.new("sheet", w, h, alpha=False)
img.pixels.foreach_set(sheet.ravel())
img.filepath_raw = OUT
img.file_format = "PNG"
img.save()
print("[render] %s: LODs %s + geometry + firegeometry, view %s" % (OUT, [round(float(o["cwr_lod_resolution"]), 1) for o in visual], VIEW))
