# Shared setup for the UDPriest Blender scripts (headless Blender 4.3).
# Paths: source in the priest-build scratch worktree, binaries in kaiju-notes\priest.
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ARMA = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
ADDON_PARENT = os.path.join(ARMA, "apps", "tools", "BlenderAddon")
NOTES = r"D:\Arma_CWA_worktrees\kaiju-notes\priest"
REF_P3D = os.path.join(NOTES, "ref", "Data3D", "mc civil2stary.p3d")
MODEL_DIR = os.path.join(NOTES, "model")
TEX_DIR = os.path.join(NOTES, "texture")
TOOLS = r"D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonTools.exe"
os.environ.setdefault("POSEIDON_FORMATS_DLL",
                      r"D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonFormats.dll")
if ADDON_PARENT not in sys.path:
    sys.path.insert(0, ADDON_PARENT)

IMPORT_OPTS = {
    "lod_filter": "ALL",
    "max_lod_resolution": 1e30,
    "import_materials": True,
    "import_normals": True,
    "import_selections": True,
    "import_proxies": True,
    "import_properties": True,
    "game_data_dir": "",
    "keep_model_space": True,
}


def register():
    import io_import_p3d
    try:
        io_import_p3d.register()
    except Exception:
        pass


def import_ref(path=REF_P3D):
    import bpy
    from io_import_p3d import import_p3d
    before = set(bpy.data.collections.keys())
    import_p3d.do_import(bpy.context, path, dict(IMPORT_OPTS))
    new = [bpy.data.collections[n] for n in bpy.data.collections.keys() if n not in before]
    tops = [ch.name for ch in bpy.context.scene.collection.children]
    return [c for c in new if c.name in tops][0]


def lod_objects(root):
    out = {}
    for o in root.all_objects:
        if o.type == "MESH" and "cwr_lod_resolution" in o:
            out[float(o["cwr_lod_resolution"])] = o
    return out
