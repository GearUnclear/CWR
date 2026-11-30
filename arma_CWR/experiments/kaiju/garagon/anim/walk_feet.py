"""Planted-foot slide in a Garagon walk test, read from the engine's own pose (gar_feet.sqs GARP lines).

  python walk_feet.py <walk run dir> [--limit 0.25] [--turn-limit 0.5]

A reading aid beside analyze_anim.py (whose verdict stands): the side camera's toe edges cannot tell his
near and far feet apart (20 m apart across the line of sight, both in the band it watches), so this reads
the four foot memory points (stopaL, stopaP, ded_heel_l, ded_heel_r) that kjPoint gives every 0.05 s.

A foot is planted while its fore-foot point is within 0.15 m of the ground (the point sits 0.05 m above
the sole). For every planted spell of 1 s or more: how far the fore-foot point and the heel point wander
on the ground (largest distance from where they were when the spell began), and how far his heading
turned meanwhile (a turn of the body swings a planted foot round with it: the engine has no foot lock).
Spells are grouped by the test's phases: the walk east, the turn on the spot, the walk back west.
"""
import argparse
import glob
import math
import os
import re

import numpy as np

ARR = r"\[([^\]]*)\]"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--limit", type=float, default=0.25)
    ap.add_argument("--turn-limit", type=float, default=0.5)
    a = ap.parse_args()
    log = glob.glob(os.path.join(a.run, "**", "game_stdout.log"), recursive=True)[0]
    rows, marks = [], {}
    pat = re.compile(r'"GARP ([\d.]+) (\S*) ([\d.\-e]+) ' + ARR + " " + ARR + " " + ARR + " " + ARR)
    for ln in open(log, encoding="utf-8", errors="replace"):
        m = pat.search(ln)
        if m:
            pts = []
            for g in range(4, 8):
                v = [float(x) for x in m.group(g).split(",") if x.strip()]
                pts.append(v if len(v) == 3 else None)
            rows.append((float(m.group(1)), m.group(2).lower(), float(m.group(3)), pts))
        m = re.search(r'"DEDA (walk start|walk stop|walk end|turn start|turn end|back start|back end) ([\d.]+)', ln)
        if m:
            marks[m.group(1)] = float(m.group(2))
    out = ["walk feet from the engine's pose (kjPoint), run %s" % os.path.abspath(a.run)]
    if not rows or rows[0][3][0] is None:
        out.append("no GARP lines with foot points: not read")
        print("\n".join(out))
        return 2
    t = np.array([r[0] for r in rows])
    hd = np.unwrap(np.radians([r[2] for r in rows]))
    ground = min(min(r[3][0][2], r[3][1][2]) for r in rows) - 0.05
    out.append("ground %.2f m ASL (from the lowest fore-foot point); %d samples over %.1f s" % (ground, len(rows), t[-1] - t[0]))
    phases = [("walk east", marks.get("walk start"), marks.get("walk stop")),
              ("turn", marks.get("turn start"), marks.get("turn end")),
              ("walk west", marks.get("back start"), marks.get("back end"))]
    ok = True
    for side, fi, hi in (("left", 0, 2), ("right", 1, 3)):
        fore = np.array([r[3][fi] for r in rows])
        heel = np.array([r[3][hi] if r[3][hi] is not None else r[3][fi] for r in rows])
        down = fore[:, 2] - ground < 0.15
        i = 0
        while i < len(rows):
            if not down[i]:
                i += 1
                continue
            j = i
            while j + 1 < len(rows) and down[j + 1]:
                j += 1
            if t[j] - t[i] >= 1.0:
                ph = next((n for n, s, e in phases if s is not None and e is not None and s - 0.5 <= t[i] <= e), "standing")
                f = np.linalg.norm(fore[i:j + 1, :2] - fore[i, :2], axis=1).max()
                h = np.linalg.norm(heel[i:j + 1, :2] - heel[i, :2], axis=1).max()
                turn = math.degrees(hd[j] - hd[i])
                lim = a.turn_limit if ph == "turn" else a.limit
                steady = abs(turn) < 0.3
                moves = []
                for r in rows[i:j + 1]:
                    if not moves or moves[-1] != r[1]:
                        moves.append(r[1])
                # a spell through a change of move is a stop or a start: the blend pulls the feet from where
                # the clip has them to the next move's (no foot lock). Reported, not judged, as analyze_anim
                # leaves out "the stop" and the ends of the turn.
                stop = len(moves) > 1
                bad = ph != "standing" and not stop and (steady or ph == "turn") and max(f, h) > lim
                if bad:
                    ok = False
                note = ""
                if stop:
                    note = " (through %s: a stop or start)" % " > ".join(moves)
                elif not steady and ph != "turn":
                    note = " (body turned: half spacing x turn = %.2f m)" % (10.04 * abs(math.radians(turn)))
                out.append("%-9s %-5s foot down %6.2f..%6.2f s (%4.1f s, %s): fore foot %.3f m, heel %.3f m; heading %+.2f deg%s%s"
                           % (ph, side, t[i], t[j], t[j] - t[i], rows[i][1], f, h, turn, note,
                              "  OVER %.2f m" % lim if bad else ""))
            i = j + 1
    out.append("FEET %s (limit %.2f m walking with a steady heading, %.2f m in the turn; a spell where the AI turned him is reported, not judged)"
               % ("PASS" if ok else "FAIL", a.limit, a.turn_limit))
    text = "\n".join(out) + "\n"
    with open(os.path.join(a.run, "feet.txt"), "w", encoding="utf-8") as fh:
        fh.write(text)
    print(text)
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
