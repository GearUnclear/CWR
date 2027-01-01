# Renders the built UDPriest (LOD 0 of udpriest.blend, opened read only) posed by priest RTMs, with the atlas
# texture and BACKFACE CULLING ON (an inside-out part shows hollow), for the model's look and clip checks.
#   blender -b --factory-startup --python render_priest.py -- <out_dir> <tag> [lod_index] [silhouette]
# Writes <out_dir>/<tag>_<clip>_t<t>_<view>.png and prints RENDER-DONE.
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import priest_common as pc  # noqa: E402

argv = sys.argv[sys.argv.index("--") + 1:]
OUT, TAG = argv[0], argv[1]
LODI = int(argv[2]) if len(argv) > 2 else 0
SIL = len(argv) > 3 and argv[3] == "silhouette"
bpy.ops.wm.open_mainfile(filepath=os.path.join(pc.MODEL_DIR, "udpriest.blend"))
os.environ["UD_RTM_REST_JSON"] = os.path.join(pc.NOTES, "anim", "stock_rest.json")
pc.register()
from io_import_p3d import rtm_blender  # noqa: E402

scene = bpy.context.scene
target = [o for o in bpy.data.objects if o.type == "MESH" and o.get("cwr_lod_index") == LODI][0]


def walk(lc):
    lc.exclude = False
    lc.hide_viewport = False
    for ch in lc.children:
        walk(ch)


walk(bpy.context.view_layer.layer_collection)
for o in scene.objects:
    o.hide_render = o is not target
    o.hide_viewport = False
target.location = (0, 0, 0)

# material colours for the stock parts; the atlas for ours
for m in target.data.materials:
    if m is None:
        continue
    n = m.name.lower()
    if n.startswith("priest_co"):
        continue
    if "bota" in n or "blck" in n:
        m.diffuse_color = (0.05, 0.04, 0.035, 1)
    else:
        m.diffuse_color = (0.62, 0.50, 0.42, 1)
img = bpy.data.images.get("priest_co.png")
if img is None:
    img = bpy.data.images.load(os.path.join(pc.TEX_DIR, "priest_co.png"))
img.reload()

rig = rtm_blender.build_rig(os.environ["UD_RTM_REST_JSON"])
rig.hide_render = True
print("bind", rtm_blender.bind_mesh(rig, [target]))

bpy.ops.mesh.primitive_plane_add(size=8, location=(0, 0, 0))
ground = bpy.context.active_object
gm = bpy.data.materials.new("ground")
gm.diffuse_color = (0.33, 0.33, 0.30, 1)
ground.data.materials.append(gm)
scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light = "FLAT" if SIL else "STUDIO"
sh.color_type = "SINGLE" if SIL else "TEXTURE"
sh.single_color = (0.0, 0.0, 0.0)
sh.show_backface_culling = True
sh.show_shadows = not SIL
sh.show_cavity = False
scene.display.render_aa = "8"
scene.render.resolution_x, scene.render.resolution_y = 520, 680
world = scene.world or bpy.data.worlds.new("w")
scene.world = world
world.color = (0.55, 0.62, 0.72) if SIL else (0.45, 0.48, 0.54)
sh.background_type = "WORLD"
if SIL:
    ground.hide_render = True
cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.lens = 50
VIEWS = {"back": (0.0, 1.0, 0.12), "q3": (0.75, 0.85, 0.15), "q3r": (-0.75, 0.85, 0.15),
         "side": (1.0, 0.0, 0.05), "front": (0.0, -1.0, 0.1), "below": (0.3, 0.8, -0.25),
         "headq": (0.8, 0.6, 0.2)}
CENTER = Vector((0.0, 0.0, 1.05))


def place(view, radius=1.45, center=CENTER):
    d = Vector(VIEWS[view]).normalized()
    cam.location = center + d * (radius / math.tan(cam_data.angle / 2))
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()


SHOTS = [("priest_stand", [0.0], ["back", "q3", "side", "front", "below"]),
         ("priest_raise", [0.45, 1.0], ["back", "q3", "side"]),
         ("priest_cry", [0.4], ["back", "q3"]),
         ("priest_slump", [0.5], ["back"]),
         ("priest_slumped", [0.0], ["back", "q3", "side"])]
os.makedirs(OUT, exist_ok=True)
for clip, times, views in SHOTS:
    act = rtm_blender.import_rtm(rig, os.path.join(pc.NOTES, "anim", "rtm", clip + ".rtm"), looped=False)
    fs, fe = act["rtm_frame_start"], act["rtm_frame_end"]
    for t in times:
        frame = fs + t * (fe - fs)
        whole = int(math.floor(frame))
        scene.frame_set(whole, subframe=frame - whole)
        for view in views:
            place(view)
            scene.render.filepath = os.path.join(OUT, f"{TAG}_{clip}_t{t:.2f}_{view}.png")
            bpy.ops.render.render(write_still=True)
        if clip == "priest_stand":
            for vw in ("back", "q3"):
                place(vw, radius=0.55, center=Vector((0.0, 0.0, 1.0)))
                scene.render.filepath = os.path.join(OUT, f"{TAG}_{clip}_t{t:.2f}_waist{vw}.png")
                bpy.ops.render.render(write_still=True)
        if clip in ("priest_stand", "priest_slumped"):
            place("headq", radius=0.45, center=Vector((0.0, 0.0, 1.55)))
            scene.render.filepath = os.path.join(OUT, f"{TAG}_{clip}_t{t:.2f}_headq.png")
            bpy.ops.render.render(write_still=True)
print("RENDER-DONE")
