r"""Garagon's textures as PAA under <build>\stage\udgaragon (DXT1, mips by the repo's own tool).
Copied from integration\addon\models\stage_build.py (which stays Dedushka's, prefix uddedushka).

  python stage_garagon.py <build dir> [--cache <dir of PAAs already converted>]... [--tools <PoseidonTools.exe>]

The build's dedushka_export.json names every sheet (PNG and PAA name). A sheet whose PAA is in a cache
folder (or already in the stage folder) and is newer than its PNG is copied or kept; anything else
is converted. The kaiju worktree has no PoseidonTools of its own, so the main checkout's binary is
run (read only). Every PAA written is checked to be DXT1, a power of two and at most 4096.
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import sys

TOOLS = r"D:\Arma_CWA\arma_CWR\dist\x64-win-rwdi\PoseidonTools.exe"
ADDON = "udgaragon"


def paa_info(path):
    with open(path, "rb") as fh:
        data = fh.read()
    magic = struct.unpack_from("<H", data, 0)[0]
    pos = 2
    while data[pos:pos + 4] == b"GGAT":
        size = struct.unpack_from("<I", data, pos + 8)[0]
        pos += 12 + size
    pos += 2
    w, h = struct.unpack_from("<HH", data, pos)
    return magic, w, h


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build")
    ap.add_argument("--cache", action="append", default=[])
    ap.add_argument("--tools", default=TOOLS)
    a = ap.parse_args()
    summary = json.load(open(os.path.join(a.build, "dedushka_export.json"), encoding="utf-8"))
    stage = os.path.join(a.build, "stage", ADDON)
    os.makedirs(stage, exist_ok=True)
    wanted = {t["paa"].lower() for t in summary["textures"]}
    for old in os.listdir(stage):
        if old.lower().endswith(".paa") and old.lower() not in wanted:
            os.remove(os.path.join(stage, old))
    bad = []
    for t in summary["textures"]:
        dst = os.path.join(stage, t["paa"])
        done = False
        for c in a.cache + [stage]:
            srcp = os.path.join(c, t["paa"])
            if os.path.isfile(srcp) and os.path.getmtime(srcp) >= os.path.getmtime(t["png"]):
                if os.path.abspath(srcp) != os.path.abspath(dst):
                    shutil.copyfile(srcp, dst)
                print("kept      %s" % t["paa"])
                done = True
                break
        if not done:
            if os.path.isfile(dst):
                os.remove(dst)
            r = subprocess.run([a.tools, "image", "convert", t["png"], dst, "-f", "DXT1"], capture_output=True, text=True)
            if r.returncode != 0 or not os.path.isfile(dst):
                print(r.stdout, r.stderr)
                raise SystemExit("could not convert %s" % t["png"])
            print("converted %s (%d bytes)" % (t["paa"], os.path.getsize(dst)))
        magic, w, h = paa_info(dst)
        if magic != 0xFF01 or w > 4096 or h > 4096 or (w & (w - 1)) or (h & (h - 1)):
            bad.append("%s: magic 0x%04x, %d x %d" % (t["paa"], magic, w, h))
    if bad:
        raise SystemExit("not DXT1 power-of-two 4096 at most: %s" % bad)
    print("staged %d textures in %s, all DXT1" % (len(summary["textures"]), stage))


if __name__ == "__main__":
    sys.exit(main())
