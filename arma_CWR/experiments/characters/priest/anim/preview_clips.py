"""Render contact sheets of the priest clips (back and three-quarter back, several phases).

    python preview_clips.py [--model <p3d>] [--blend <.blend> --mesh <object> [--extra a,b]]
                            [--tag stock] [--clips priest_raise ...] [--views back,q3] [--silhouette]

Runs bl_preview.py in Blender 4.3 headless, then sheet.py. Sheets land in
<notes>\\anim\\previews\\<tag>_<clip>.png. A .blend is opened read only (never saved).
"""
import argparse
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_priest_anim as G  # noqa: E402
import sheet  # noqa: E402

BLENDER = r"C:\Program Files\Blender Foundation\Blender 4.3\blender.exe"
DLL = r"D:\Arma_CWA_worktrees\video-production\arma_CWR\dist\video-rwdi\PoseidonFormats.dll"
TIMES = {
    "priest_stand": [0, 0.25, 0.42, 0.75],
    "priest_raise": [0, 0.15, 0.27, 0.45, 0.6, 0.75, 0.85, 1.0],
    "priest_orans": [0, 0.25, 0.5, 0.75],
    "priest_cry": [0, 0.18, 0.33, 0.5, 0.65, 0.85, 1.0],
    "priest_slump": [0, 0.13, 0.3, 0.45, 0.6, 0.8, 1.0],
    "priest_slumped": [0, 0.25, 0.42, 0.75],
    "priest_lower": [0, 0.12, 0.3, 0.45, 0.6, 0.8, 1.0],
}


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--model", default=os.path.join(G.NOTES, "ref", "Data3D", "mc civil2stary.p3d"))
    ap.add_argument("--blend")
    ap.add_argument("--mesh")
    ap.add_argument("--extra", default="")
    ap.add_argument("--tag", default="stock")
    ap.add_argument("--clips", nargs="*", default=list(TIMES))
    ap.add_argument("--views", default="back,q3")
    ap.add_argument("--rtm", default=G.DEF_OUT)
    ap.add_argument("--silhouette", action="store_true")
    ap.add_argument("--size", default="400,500")
    args = ap.parse_args(argv)
    prev = os.path.join(G.NOTES, "anim", "previews")
    work = os.path.join(prev, "frames", args.tag)
    views = args.views.split(",")
    job = {
        "model": None if args.blend else args.model,
        "blend": args.blend, "mesh": args.mesh,
        "extra_meshes": [e for e in args.extra.split(",") if e],
        "rest": G.DEF_REST,
        "addon": os.path.dirname(G.ADDON),
        "dll": DLL, "out": work, "size": [int(v) for v in args.size.split(",")],
        "silhouette": args.silhouette,
        "shots": [{"rtm": os.path.join(args.rtm, c + ".rtm"), "label": c, "times": TIMES[c], "views": views}
                  for c in args.clips],
    }
    os.makedirs(work, exist_ok=True)
    jpath = os.path.join(work, "job.json")
    with open(jpath, "w", encoding="utf-8") as f:
        json.dump(job, f, indent=1)
    r = subprocess.run([BLENDER, "-b", "--factory-startup", "--python", os.path.join(HERE, "bl_preview.py"), "--", jpath],
                       capture_output=True, text=True)
    if "PREVIEW_DONE" not in r.stdout:
        print(r.stdout[-3000:], r.stderr[-3000:])
        raise SystemExit("blender preview failed")
    out = []
    for c in args.clips:
        rows = []
        for v in views:
            files = [os.path.join(work, f"{c}_t{t:.3f}_{v}.png") for t in TIMES[c]]
            rows.append(f"{v}|" + ",".join(files))
        path = os.path.join(prev, f"{args.tag}_{c}.png")
        sheet.main([path, f"{c} on {args.tag} (phases {TIMES[c]})"] + rows)
        out.append(path)
    return out


if __name__ == "__main__":
    main()
