"""Reads a run of gar_anim_film: walk speed from the game's own positions, and a strip for the eye.

  python read_film.py <run dir> <ded_anim_timing.json>

From the GARF lines (one per frame: time, move, ASL position, heading, speed) it fits his position
against time over the side film and compares the speed with the clip's (metres per cycle / seconds).
It also crops each side frame round him and lays the crops side by side in time order
(film_side_strip.png): a still camera, so the planted feet must stand still from crop to crop while
the body rolls over them. Writes film.txt in the run dir. Exit 1 if he did not walk at the clip's
speed within 10 percent, or was not in DedWalk for the whole film.
"""
import glob
import json
import os
import re
import sys

import numpy as np

SCRIPT = re.compile(r'\[\S*SCRIPT\S*\]\s+"(.*)"\s*$')
ANSI = re.compile(r"\x1b\[[0-9;]*m")


def nums(text):
    return [float(v) for v in re.findall(r"-?\d+(?:\.\d+)?(?:e-?\d+)?", text)]


def main():
    run, timing_path = sys.argv[1], sys.argv[2]
    timing = json.load(open(timing_path, encoding="utf-8"))
    w = next(c for c in timing["clips"] if c["move"] == "DedWalk")
    want = w["step_m"] / w["secs"]
    logs = glob.glob(os.path.join(run, "**", "game_stdout.log"), recursive=True)
    rep = ["Garagon walk film: %s" % run]
    if not logs:
        rep.append("no game_stdout.log")
        print("\n".join(rep))
        sys.exit(1)
    rows = {"fs": [], "ff": []}
    for line in open(logs[0], encoding="utf-8", errors="replace"):
        m = SCRIPT.search(ANSI.sub("", line.rstrip("\n")))
        if not m:
            continue
        s = m.group(1)
        mm = re.match(r"GARF (f[sf])_(\d+) (\S+) (\S+) (\[[^\]]*\]) (\S+) (\S+)", s)
        if mm:
            t = float(mm.group(3))
            pos = nums(mm.group(5))
            rows[mm.group(1)].append((int(mm.group(2)), t, mm.group(4), pos, float(mm.group(6)), float(mm.group(7))))
    ok = True
    for kind, label in (("fs", "side film"), ("ff", "head-on film")):
        r = rows[kind]
        if len(r) < 4:
            rep.append("%s: %d frames logged" % (label, len(r)))
            ok = False
            continue
        t = np.array([x[1] for x in r])
        xy = np.array([[x[3][0], x[3][1]] for x in r])
        d = np.concatenate([[0.0], np.cumsum(np.linalg.norm(np.diff(xy, axis=0), axis=1))])
        a, b = np.polyfit(t, d, 1)
        moves = sorted(set(x[2] for x in r))
        resid = d - (a * t + b)
        rep.append("%s: %d frames over %.1f s; moves %s; speed by fit %.3f m/s (clip %.3f m/s, %.0f%%); "
                   "engine speed %.2f..%.2f km/h; wobble about the fit +-%.2f m"
                   % (label, len(r), t[-1] - t[0], moves, a, want, 100.0 * a / want, min(x[5] for x in r), max(x[5] for x in r),
                      float(np.max(np.abs(resid)))))
        if kind == "fs":
            if abs(a / want - 1.0) > 0.10:
                ok = False
                rep.append("  FAIL: the walk is not at the clip's speed (within 10 percent)")
            if moves != ["dedwalk"]:
                ok = False
                rep.append("  FAIL: not in DedWalk for the whole side film")
    # the strip: crops round him from the side frames
    try:
        from PIL import Image, ImageDraw, ImageChops
        frames = sorted(glob.glob(os.path.join(run, "**", "*_fs_*.png"), recursive=True))
        if frames:
            ims = [Image.open(p).convert("RGB") for p in frames]
            # where he is: the columns that differ most from the frame median
            arr = np.stack([np.asarray(im, dtype=np.int16) for im in ims[::max(1, len(ims) // 12)]])
            med = np.median(arr, axis=0)
            cw = int(ims[0].width * 0.30)
            crops = []
            for p, im in zip(frames, ims):
                a_ = np.abs(np.asarray(im, dtype=np.int16) - med).sum(axis=2)
                col = a_.sum(axis=0)
                cx = int(np.argmax(np.convolve(col, np.ones(cw // 2), mode="same")))
                x0 = max(0, min(im.width - cw, cx - cw // 2))
                c = im.crop((x0, 0, x0 + cw, im.height)).resize((cw // 2, im.height // 2))
                ImageDraw.Draw(c).text((3, 3), os.path.basename(p).split("_", 1)[1][:-4], fill=(255, 255, 0))
                crops.append(c)
            per = 16
            rows_ = (len(crops) + per - 1) // per
            strip = Image.new("RGB", (crops[0].width * per, crops[0].height * rows_), (0, 0, 0))
            for i, c in enumerate(crops):
                strip.paste(c, ((i % per) * c.width, (i // per) * c.height))
            strip.save(os.path.join(run, "film_side_strip.png"))
            rep.append("strip: %s (%d crops)" % (os.path.join(run, "film_side_strip.png"), len(crops)))
    except Exception as e:  # the numbers above do not depend on the strip
        rep.append("strip failed: %s" % e)
    rep.append("PASS" if ok else "FAIL")
    with open(os.path.join(run, "film.txt"), "w", encoding="utf-8") as fh:
        fh.write("\n".join(rep) + "\n")
    print("\n".join(rep))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
