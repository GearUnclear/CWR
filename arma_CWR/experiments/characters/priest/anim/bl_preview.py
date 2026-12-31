# Headless Blender preview of RTM clips on a man model (UDPriest anim lane).
#
#   blender.exe -b --factory-startup --python bl_preview.py -- <job.json>
#
# job.json:
#   {"model": "<p3d path>" | null, "blend": "<.blend to open read only>" | null,
#    "mesh": "<object name in the blend>" (blend only), "rest": "<stock_rest.json>",
#    "addon": "<BlenderAddon folder>", "dll": "<PoseidonFormats.dll>",
#    "out": "<folder for the PNGs>", "size": [w, h], "silhouette": false,
#    "shots": [{"rtm": "<path>", "label": "x", "times": [0, 0.5], "views": ["back", "q3"]}]}
#
# Writes <out>/<label>_t<time>_<view>.png. Posed men face Blender -Y, so
# "back" looks from +Y. Nothing is saved back to any .blend.
import json
import math
import os
import sys

import bpy
from mathutils import Vector

job = json.load(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8"))
if job.get("blend"):
    bpy.ops.wm.open_mainfile(filepath=job["blend"])
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
os.environ["POSEIDON_FORMATS_DLL"] = job["dll"]
os.environ["UD_RTM_REST_JSON"] = job["rest"]
sys.path.insert(0, job["addon"])
import io_import_p3d as addon  # noqa: E402

addon.register()
from io_import_p3d import import_p3d, rtm_blender  # noqa: E402

scene = bpy.context.scene
if job.get("blend"):
    mesh = bpy.data.objects[job["mesh"]]
    for o in scene.objects:
        o.hide_render = o is not mesh
        # mesh children (separate cloth pieces) bound to the same groups
    extra = [bpy.data.objects[n] for n in job.get("extra_meshes", [])]
    for o in extra:
        o.hide_render = False
    meshes = [mesh] + extra
else:
    opts = {"lod_filter": "FIRST", "keep_model_space": True, "import_materials": False,
            "import_normals": True, "import_selections": True, "import_proxies": False,
            "import_properties": True, "game_data_dir": ""}
    import_p3d.do_import(bpy.context, job["model"], opts)
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and o.get("cwr_lod_index") == 0]
    mesh = meshes[0]

rig = rtm_blender.build_rig(job["rest"])
rig.hide_render = True
print("bind", rtm_blender.bind_mesh(rig, meshes))

silhouette = bool(job.get("silhouette"))
bpy.ops.mesh.primitive_plane_add(size=6, location=(0, 0, 0))
ground = bpy.context.active_object
gm = bpy.data.materials.new("ground")
gm.diffuse_color = (0.30, 0.30, 0.28, 1)
ground.data.materials.append(gm)
# a ring of 25 cm ticks on the ground helps read foot drift
scene.render.engine = "BLENDER_WORKBENCH"
sh = scene.display.shading
sh.light = "STUDIO" if not silhouette else "FLAT"
sh.color_type = "SINGLE"
sh.single_color = (0.0, 0.0, 0.0) if silhouette else (0.72, 0.68, 0.62)
sh.show_backface_culling = False
sh.show_shadows = not silhouette
sh.show_cavity = False
sh.show_object_outline = False
scene.display.render_aa = "8"
w, h = job.get("size", [480, 600])
scene.render.resolution_x, scene.render.resolution_y = w, h
world = scene.world or bpy.data.worlds.new("w")
scene.world = world
world.color = (0.55, 0.62, 0.72) if silhouette else (0.42, 0.45, 0.50)
sh.background_type = "WORLD"
if silhouette:
    ground.hide_render = True
for m in meshes:
    if not silhouette and not m.data.materials:
        mm = bpy.data.materials.new("skin")
        mm.diffuse_color = (0.62, 0.55, 0.48, 1)
        m.data.materials.append(mm)
cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.lens = 50

VIEWS = {
    "back": (0.0, 1.0, 0.12),
    "q3": (0.75, 0.85, 0.15),      # behind and to his left (posed man's left is Blender +X)
    "q3r": (-0.75, 0.85, 0.15),
    "side": (1.0, 0.0, 0.05),       # his left side
    "front": (0.0, -1.0, 0.1),
    "frontq": (0.6, -1.0, 0.25),
    "top": (0.05, 0.3, 1.0),
}
# fixed framing for every shot so frames compare: a 2.6 m tall box around the man
CENTER = Vector(job.get("center", (0.0, 0.0, 1.05)))
RADIUS = float(job.get("radius", 1.45))


def place(view):
    d = Vector(VIEWS[view]).normalized()
    cam.location = CENTER + d * (RADIUS / math.tan(cam_data.angle / 2))
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()


os.makedirs(job["out"], exist_ok=True)
for shot in job["shots"]:
    act = rtm_blender.import_rtm(rig, shot["rtm"], looped=False)
    fs, fe = act["rtm_frame_start"], act["rtm_frame_end"]
    for t in shot["times"]:
        frame = fs + t * (fe - fs)
        whole = int(math.floor(frame))
        scene.frame_set(whole, subframe=frame - whole)
        for view in shot.get("views", ["back", "q3"]):
            place(view)
            scene.render.filepath = os.path.join(job["out"], f"{shot['label']}_t{t:.3f}_{view}.png")
            bpy.ops.render.render(write_still=True)
print("PREVIEW_DONE")
