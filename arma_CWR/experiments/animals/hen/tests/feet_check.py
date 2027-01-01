"""Planted-foot and ground-contact check from the HF lines of a hen run (lead's check; the infra grader's stance
finder counts lifting frames as stance).

    python feet_check.py <run folder> [--tags walk,run,...] [--h 0.003]

For every HF tag and every contact point (hen_foot_*, hen_toe_*, hen_heel_*): a stance is a run of at least 3
consecutive frames with the point within --h of the ground under it (kjGround); its slide is the largest
horizontal distance from the stance's first position. Also: the lowest point under the ground (sinking), the body
height band and the ground speed (body point, over the frames in the run or walk move).
"""
import argparse
import glob
import math
import os
import re
from collections import defaultdict

CONTACT = ["hen_foot_l", "hen_foot_r", "hen_toe_l", "hen_toe_r", "hen_heel_l", "hen_heel_r"]


def parse(path):
    data = defaultdict(list)
    rx = re.compile(r'HF\|([^|]+)\|(\d+)\|([\d.]+)\|([^|]*)\|([^|]*)\|([^|]*)\|([^"]*)')
    for line in open(path, encoding="utf-8", errors="replace"):
        m = rx.search(line)
        if not m:
            continue
        tag, fr, t, mv, pos, d, pts = m.groups()
        rec = {"f": int(fr), "t": float(t), "move": mv, "pos": [float(x) for x in pos.split(",")], "pts": {}}
        for kv in pts.split(";"):
            if "=" in kv:
                k, v = kv.split("=", 1)
                if v == "none":
                    continue
                rec["pts"][k] = [float(x) for x in v.split(",")]
        data[tag].append(rec)
    return data


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--h", type=float, default=0.003)
    ap.add_argument("--tags", default="")
    a = ap.parse_args()
    logs = glob.glob(os.path.join(a.run, "**", "game_stdout.log"), recursive=True)
    data = parse(logs[0])
    want = a.tags.split(",") if a.tags else None
    print("%-28s %6s %7s %8s %8s %8s %8s %s" % ("tag", "frames", "stances", "slideMx", "slideP90", "sinkMin", "bodyZ", "speed m/s / moves"))
    for tag, recs in data.items():
        if want and not any(w in tag for w in want):
            continue
        slides = []
        sink = 0.0
        for p in CONTACT:
            run = []
            for r in recs + [None]:
                ok = False
                if r is not None and p in r["pts"]:
                    x, y, z, g = r["pts"][p][:4]
                    sink = min(sink, z - g)
                    ok = (z - g) < a.h
                    if ok:
                        run.append((x, y))
                if not ok:
                    if len(run) >= 3:
                        x0, y0 = run[0]
                        slides.append(max(math.hypot(x - x0, y - y0) for x, y in run))
                    run = []
        bz = [r["pts"]["hen_body"][2] - r["pts"]["hen_body"][3] for r in recs if "hen_body" in r["pts"]]
        moving = [r for r in recs if r["move"] in ("henwalk", "henrun", "henrunlow", "henruncrouch")]
        spd = ""
        if len(moving) > 10:
            r0, r1 = moving[5], moving[-1]
            dt = r1["t"] - r0["t"]
            if dt > 0:
                spd = "%.2f" % (math.hypot(r1["pos"][0] - r0["pos"][0], r1["pos"][1] - r0["pos"][1]) / dt)
        moves = sorted(set(r["move"] for r in recs))
        slides.sort()
        p90 = slides[int(0.9 * (len(slides) - 1))] if slides else 0
        print("%-28s %6d %7d %7.1fmm %7.1fmm %7.1fmm %4.2f-%4.2f %s %s" % (
            tag[:28], len(recs), len(slides), 1000 * (slides[-1] if slides else 0), 1000 * p90, 1000 * sink,
            min(bz) if bz else 0, max(bz) if bz else 0, spd, ",".join(moves)))


if __name__ == "__main__":
    main()
