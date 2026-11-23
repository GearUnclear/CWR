"""Views of Garagon for judging against the concept sheet (Blender 4.3, headless; called by
build_garagon.py or run on a saved .blend:

  blender -b --factory-startup garagon.blend --python render_garagon.py -- <out_dir> [engine] [views]

Cameras: front and side are orthographic (the side looks at his left flank, so he faces left as on
the sheet); `q3` is a low perspective from his front left like the sheet's main drawing; `head` is a
close-up of the head from the same side; `back` looks from behind his right.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

VIEWS = {
    #        location               look at              lens/ortho  ortho?  size
    "front": ((0.0, -140.0, 20.5), (0.0, 0.0, 20.5), 46.0, True, (768, 1024)),
    "side": ((140.0, 1.2, 20.5), (0.0, 1.2, 20.5), 53.0, True, (768, 1024)),
    "q3": ((30.0, -50.0, 21.0), (0.5, -2.0, 19.0), 32.0, False, (768, 1024)),
    "head": ((9.0, -30.0, 37.0), (0.4, -11.5, 34.2), 50.0, False, (768, 768)),
    "back": ((-44.0, 52.0, 14.0), (0.0, 3.0, 18.0), 32.0, False, (768, 1024)),
    "feet": ((6.0, -24.0, 1.7), (7.0, -2.0, 6.0), 22.0, False, (768, 768)),
    "headfront": ((3.0, -38.0, 37.5), (0.0, -12.0, 35.0), 60.0, False, (768, 768)),
    "headside": ((30.0, -12.0, 36.0), (0.0, -10.0, 34.5), 55.0, False, (768, 768)),
    "finsback": ((-26.0, 34.0, 44.0), (0.0, 4.0, 30.0), 35.0, False, (768, 768)),
}


def _look(cam, target):
    d = Vector(target) - cam.location
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()


def setup_camera(name):
    loc, target, lens, ortho, size = VIEWS[name]
    sc = bpy.context.scene
    cam = sc.camera
    if cam is None:
        cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        sc.collection.objects.link(cam)
        sc.camera = cam
    cam.location = Vector(loc)
    _look(cam, target)
    cam.data.type = "ORTHO" if ortho else "PERSP"
    if ortho:
        cam.data.ortho_scale = lens
    else:
        cam.data.lens = lens
    cam.data.clip_start = 0.5
    cam.data.clip_end = 600.0
    sc.render.resolution_x, sc.render.resolution_y = size
    sc.render.resolution_percentage = 100


def setup_workbench(color="VERTEX"):
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"
    sh = sc.display.shading
    sh.light = "STUDIO"
    sh.color_type = color
    sh.show_cavity = True
    sh.cavity_type = "BOTH"
    sh.curvature_ridge_factor = 0.6
    sh.curvature_valley_factor = 1.0
    sh.show_shadows = True
    sh.shadow_intensity = 0.45
    sc.display.light_direction = (-0.45, -0.55, 0.7)
    sc.render.film_transparent = True


def setup_eevee(night=False):
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.eevee.taa_render_samples = 24
    sc.render.film_transparent = False
    world = sc.world or bpy.data.worlds.new("world")
    sc.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    for o in [o for o in bpy.data.objects if o.name.startswith("ud_light")]:
        bpy.data.objects.remove(o)
    if night:
        bg.inputs[0].default_value = (0.010, 0.013, 0.025, 1.0)
        bg.inputs[1].default_value = 1.0
        sun = bpy.data.lights.new("ud_light_moon", "SUN")
        sun.energy = 0.25
        sun.color = (0.55, 0.65, 1.0)
    else:
        bg.inputs[0].default_value = (0.78, 0.80, 0.84, 1.0)
        bg.inputs[1].default_value = 0.9
        sun = bpy.data.lights.new("ud_light_sun", "SUN")
        sun.energy = 3.2
        sun.color = (1.0, 0.97, 0.92)
        sun.angle = math.radians(3.0)
    ob = bpy.data.objects.new(sun.name, sun)
    sc.collection.objects.link(ob)
    ob.rotation_euler = (math.radians(50), math.radians(-12), math.radians(-35))
    for mat in bpy.data.materials:
        if mat.get("ud_band") and mat.use_nodes:
            for nd in mat.node_tree.nodes:
                if nd.type == "BSDF_PRINCIPLED":
                    nd.inputs["Emission Strength"].default_value = 0.75 if night else 0.0
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"


def render(views, out_dir, prefix, engine="WORKBENCH", night=False, transparent=None):
    os.makedirs(out_dir, exist_ok=True)
    if engine == "WORKBENCH":
        setup_workbench()
    elif engine == "WORKBENCH_TEX":
        setup_workbench("TEXTURE")
    else:
        setup_eevee(night)
    sc = bpy.context.scene
    if transparent is not None:
        sc.render.film_transparent = transparent
    out = []
    for v in views:
        setup_camera(v)
        path = os.path.join(out_dir, "%s_%s.png" % (prefix, v))
        sc.render.filepath = path
        sc.render.image_settings.file_format = "PNG"
        sc.render.image_settings.color_mode = "RGBA"
        bpy.ops.render.render(write_still=True)
        out.append(path)
        print("[render] %s" % path, flush=True)
    return out


if __name__ == "__main__" and "--" in sys.argv:
    a = sys.argv[sys.argv.index("--") + 1:]
    out_dir = a[0]
    engine = a[1] if len(a) > 1 else "EEVEE"
    views = a[2].split(",") if len(a) > 2 else ["front", "side", "q3", "head", "back"]
    night = engine == "NIGHT"
    render(views, out_dir, "night" if night else "day", "EEVEE" if engine in ("EEVEE", "NIGHT") else engine, night)
