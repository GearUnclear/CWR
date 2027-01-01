"""Reads a priest run's game_stdout.log (PF / PA / AS lines) and reports, per segment, the moves seen,
the largest frame-to-frame jump of each tracked point (a pop shows as a spike far above its neighbours),
and the foot drift.

    python analyze_anim_seq.py <game_stdout.log | run folder> [--points lruka,pruka,hlava]
"""
import glob
import math
import os
import re
import sys

ANSI = re.compile(r"\x1b\[[0-9;]*m")


def find_log(p):
    if os.path.isdir(p):
        hits = glob.glob(os.path.join(p, "**", "game_stdout.log"), recursive=True)
        if not hits:
            raise SystemExit(f"no game_stdout.log under {p}")
        return hits
    return [p]


def parse(path):
    frames, events = [], []
    for raw in open(path, encoding="utf-8", errors="replace"):
        line = ANSI.sub("", raw)
        i = line.find("PF|")
        if i >= 0:
            f = line[i:].rstrip().split("|")
            # PF|tag|frame|time|move|x,y,z|dir|pts
            pts = {}
            for kv in f[7].split(";"):
                if "=" not in kv:
                    continue
                k, v = kv.split("=", 1)
                if v == "none":
                    continue
                pts[k] = [float(c) for c in v.split(",")]
            frames.append({"tag": f[1], "frame": int(f[2]), "time": float(f[3]), "move": f[4],
                           "dir": float(f[6]), "pts": pts})
            continue
        for key in ("PA|", "AS|", "PRIEST "):
            i = line.find(key)
            if i >= 0:
                events.append(line[i:].rstrip())
                break
    return frames, events


def main(argv):
    pts_want = ["lruka", "pruka", "hlava", "priest_hand_l", "priest_hand_r", "priest_head"]
    for a in argv[1:]:
        if a.startswith("--points="):
            pts_want = a.split("=", 1)[1].split(",")
    for log in find_log(argv[0]):
        frames, events = parse(log)
        print(f"== {log}: {len(frames)} PF frames")
        for e in events:
            if e.startswith(("PA|", "AS|")) or "placed" in e or "final" in e or "api" in e:
                print("  " + e[:160])
        segs = {}
        for fr in frames:
            segs.setdefault(fr["tag"], []).append(fr)
        print(f"  {'seg':4s} {'n':>4s} moves -> per point: max jump mm @frame (median mm); feet drift mm; dir range")
        for tag, fs in segs.items():
            moves = []
            for fr in fs:
                if not moves or moves[-1] != fr["move"]:
                    moves.append(fr["move"])
            out = []
            for p in pts_want:
                d = []
                for a, b in zip(fs, fs[1:]):
                    if p in a["pts"] and p in b["pts"]:
                        d.append((math.dist(a["pts"][p][:3], b["pts"][p][:3]) * 1000, b["frame"]))
                if d:
                    srt = sorted(x for x, _ in d)
                    mx = max(d)
                    out.append(f"{p} {mx[0]:.0f}@{mx[1]} ({srt[len(srt) // 2]:.1f})")
            drift = []
            for foot in ("stopal", "stopap", "priest_foot_l", "priest_foot_r"):
                ps = [fr["pts"][foot] for fr in fs if foot in fr["pts"]]
                if ps:
                    drift.append(f"{foot} {max(math.dist(ps[0][:3], q[:3]) for q in ps) * 1000:.1f}")
            dirs = [fr["dir"] for fr in fs]
            print(f"  {tag:4s} {len(fs):4d} {' > '.join(moves)}")
            print(f"        {'; '.join(out)}")
            print(f"        drift {'; '.join(drift)}; dir {min(dirs):.2f}..{max(dirs):.2f}")


if __name__ == "__main__":
    main(sys.argv[1:])
