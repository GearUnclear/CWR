"""Splits the planted-foot drift a walk test measured into what the body's turning explains and the rest.

  python walk_yaw.py <walk run dir> [--half 10.04]

analyze_anim.py (Dedushka's walk analysis, unchanged) measures how far each planted foot's toe edge moves
along the track while it is down. When the AI turns him while a foot is planted, the engine swings that
foot round with the body: along the track it moves by (half the foot spacing) x (heading change). That is
the engine's (it has no foot lock; features\\anim\\ENGINE-WISHES.md item 3), not the clip's. This reads the
toe-edge lines of analysis.txt and the heading log (DEDW lines) and prints, per planted foot: the measured
drift, the heading change while it was down, the drift that turn explains, and what is left. Only a
reading aid: the verdict stays analyze_anim.py's.
"""
import argparse
import glob
import os
import re


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--half", type=float, default=0.0, help="half the foot spacing, m (default: from timing.json)")
    a = ap.parse_args()
    half = a.half
    if not half:
        import json
        t = json.load(open(os.path.join(a.run, "timing.json"), encoding="utf-8"))
        w = next(c for c in t["clips"] if c["move"] == "DedWalk")
        half = max(abs(e["pos"][0]) for e in w["events"] if e["name"].endswith("_down"))
    log = glob.glob(os.path.join(a.run, "**", "game_stdout.log"), recursive=True)[0]
    head, marks = [], {}
    for ln in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r'"DEDW ([\d.]+) (\S*) \[[^\]]*\] \S+ ([\d.\-]+)"', ln)
        if m:
            head.append((float(m.group(1)), float(m.group(3))))
        m = re.search(r'"DEDA (walk start|back start|turn start) ([\d.]+)', ln)
        if m:
            marks[m.group(1)] = float(m.group(2))

    def heading(t):
        best = min(head, key=lambda h: abs(h[0] - t))
        return best[1]

    seg, t_a = None, 0.0
    print("half foot spacing %.2f m; drift explained = half x |heading change| while the foot is down" % half)
    for ln in open(os.path.join(a.run, "analysis.txt"), encoding="utf-8"):
        if ln.startswith("WALK EAST"):
            seg, t_a = "east", marks.get("walk start", 0.0)
            print(ln.rstrip())
        elif ln.startswith("WALK WEST"):
            seg, t_a = "west", marks.get("back start", 0.0)
            print(ln.rstrip())
        elif ln.startswith("TURN"):
            seg = None
        m = re.search(r"toe edge at\s+([\d.]+) m east, on the ground from\s+([\d.\-]+) to\s+([\d.\-]+) s .*drift ([\d.]+) m(.*)", ln)
        if m and seg:
            t0, t1, drift = t_a + float(m.group(2)), t_a + float(m.group(3)), float(m.group(4))
            d = heading(t1) - heading(t0)
            d = (d + 180.0) % 360.0 - 180.0
            yaw = half * abs(d) * 3.14159265 / 180.0
            print("    foot at %8.2f: drift %.3f m, heading %+.2f deg while down -> turn explains %.3f m, left %+.3f m%s"
                  % (float(m.group(1)), drift, d, yaw, drift - yaw, m.group(5).rstrip()))


if __name__ == "__main__":
    main()
