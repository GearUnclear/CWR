"""Garagon's feet test (fix round 2): the walk start, two strides and the stop, the turns on the spot, and a
walk filmed head on. Written for run-gar-anim.ps1 -Test gait (gen_gar_anim_tests.py calls gait_test()).

  python gar_gait_tests.py --read <run dir> <ded_anim_timing.json>

The moves are played the way the brain plays them (playMove queue: GarWalkStart, DedStride, DedStride,
GarWalkStop; turns by gar_turner.sqs, which turns the body only in the clip's window). Frames:
  gs_###  side on, low (eye 2 m, 110 m off, like the v2 clip), every 0.1 s: the feet
  gt_###  the turns, from ahead and to his left, up a little, every 0.2 s
  gf_###  a second walk filmed head on, every 0.2 s
The engine's own pose gives the feet (gar_feet.sqs GARP lines, kjPoint): --read writes gait.txt with every
planted spell (how far the fore foot and the heel wander on the ground) and every swing (how high the fore
foot clears the ground), and contact sheets.

[garagon round 3, MOTION] The test sets the engine trait cleanSwitch on him, as the brain does
(kj\\brain\\start.sqs; on an older binary kjSet answers false and nothing changes; the DEDA cleanSwitch line
says which). Environment GAR_CLEANSWITCH=0 when the test is written leaves it off. --read also prints a
second verdict on the RAW samples (GAIT RAW, no median; limit 0.15 m too) beside the median one; the exit
code still follows the median verdict.
"""
import argparse
import glob
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.normpath(os.path.join(HERE, "..", "..", "features", "anim")))
import gen_ded_anim_tests as T  # noqa: E402

SIDE_DT = 0.1
TURN_DT = 0.2
FRONT_DT = 0.2


def _garagonize(lines, title):
    import gen_gar_anim_tests as GT
    return GT.garagonize(lines, title)


def gait_test(timing):
    c = {x["move"]: x for x in timing["clips"]}
    h = timing["height_m"]
    mx, mz = T.WALK_MID
    x0 = mx - 30
    walk, start, stop = c["DedWalk"], c["GarWalkStart"], c["GarWalkStop"]
    travel = start["step_m"] + walk["step_m"] + stop["step_m"]
    secs = start["secs"] + walk["secs"] + stop["secs"]
    title = "Garagon feet: walk start, two strides, stop; the turns; a walk head on"
    L = (T.HEADER % title).splitlines()
    L.append("player setPos [%d, %d, 0]" % (mx - 120, mz + 200))
    L += T.spawn((x0, mz), 90)
    L += (T.VIEW % (mx, mz + 300, mx, mz - 350, mx, mz)).splitlines()
    L.append("0.23 call daFov")
    L.append("triSimFrames 200")
    L.append('triAssertEq [getMove ded, "dedidle"]')
    # [garagon round 3, MOTION] the brain's engine trait for item M6 (no body pop at a move switch)
    if os.environ.get("GAR_CLEANSWITCH", "1") != "0":
        L.append('logInfo format ["DEDA cleanSwitch set %1 now %2", kjSet [ded, "cleanSwitch", 1], kjGet [ded, "cleanSwitch"]]')
    else:
        L.append('logInfo format ["DEDA cleanSwitch off by the test, now %1", kjGet [ded, "cleanSwitch"]]')
    L.append("DEDW_QUIT = false")
    L.append('[ded] exec "gar_feet.sqs"')
    # ---- side on, low: start, two strides, stop
    cx, cz = int(round(x0 + 0.5 * travel)), mz - 110
    L.append("daProbe setPos [%d, %d, 0]" % (cx, cz))
    L.append("daCamY = ((getPosASL daProbe) select 2) + 2.0")
    L.append("daFix = [%d, daCamY, %d, 0, ((getPosASL ded) select 2) + %.1f - daCamY, 110]" % (cx, cz, 0.12 * h))
    L.append("triSetView daFix")
    L.append("triSimFrames 6")
    L.append('triScreenshot "00_warmup_discard"')
    L.append('if (true) then { daT0 = time; daP0 = getPosASL ded; ded stop false; ded playMove "GarWalkStart"; '
             'ded playMove "DedStride"; ded playMove "GarWalkStop" }')
    # GarWalkStop is the last walk cycle coming to rest: start, one stride, then the stop cycle
    L.append('logInfo format ["DEDA walk start %1 %2", time, getPosASL ded]')
    n_side = int(round((secs + 3.5) / SIDE_DT))
    for i in range(n_side):
        L.append("triSimUntil { time >= daT0 + %.2f }" % (i * SIDE_DT))
        L.append('triScreenshot "gs_%03d"' % i)
        L.append('logInfo format ["GARF gs_%03d %%1 %%2 %%3 %%4", time, getMove ded, getPosASL ded, getDir ded]' % i)
    L.append('logInfo format ["DEDA walk stop %1 %2 moved %3 move %4", time, getPosASL ded, (getPosASL ded) distance daP0, getMove ded]')
    L.append('triAssertEq [getMove ded, "dedidle"]')
    L.append("triAssert [((getPosASL ded) distance daP0) > %.1f]" % (0.8 * travel))
    # ---- the turns: two cycles of DedTurnL, then one GarTurnR
    L.append("call daHold")
    L.append("triSimFrames 60")
    view = [55, 1.6 * h, 0.35 * h, 0.15 * h]          # he faces east (90): bearing 55 is ahead and to his left
    L.append("0.7 call daFov")
    L.append("triSetView (%s call daView)" % json.dumps(view))
    L.append("triSimFrames 4")
    k = 0
    for mv, cycles in (("DedTurnL", 2), ("GarTurnR", 1)):
        x = c[mv]
        w0, w1 = x["turn_window_s"]
        L.append('if (true) then { daT1 = time; [ded, "%s", "%s", %.4f, %.4f, %.4f, %.4f, %d] exec "gar_turner.sqs" }'
                 % (mv, mv.lower(), x["secs"], x["turn_deg"], w0, w1, cycles))
        n = int(round((cycles * x["secs"] + 3.0) / TURN_DT))
        for i in range(n):
            L.append("triSimUntil { time >= daT1 + %.2f }" % (i * TURN_DT))
            L.append('triScreenshot "gt_%03d"' % k)
            L.append('logInfo format ["GARF gt_%03d %%1 %%2 %%3 %%4", time, getMove ded, getPosASL ded, getDir ded]' % k)
            k += 1
        L.append('logInfo format ["DEDA after %s %%1 %%2 dir %%3", time, getMove ded, getDir ded]' % mv)
        L.append('triAssertEq [getMove ded, "dedidle"]')
    # ---- head on: the walk again toward a camera on the track ahead of him
    L.append("call daHold")
    L.append("triSimFrames 60")
    L.append("if (true) then { daQ = getPosASL ded; daHx = (daQ select 0) + %.1f; daProbe setPos [daHx, %d, 0]; "
             "daHy = ((getPosASL daProbe) select 2) + 3.0 }" % (3.4 * h, mz))
    L.append("daHead = [daHx, daHy, %d, -100, ((getPosASL ded) select 2) + %.1f - daHy, 0]" % (mz, 0.35 * h))
    L.append("0.45 call daFov")
    L.append("triSetView daHead")
    L.append("triSimFrames 4")
    L.append('if (true) then { daT0 = time; daP0 = getPosASL ded; ded stop false; ded playMove "GarWalkStart"; '
             'ded playMove "DedStride"; ded playMove "GarWalkStop"; ded playMove "GarBeat" }')
    L.append('logInfo format ["DEDA front start %1", time]')
    n_front = int(round((start["secs"] + walk["secs"] + stop["secs"] + c["GarBeat"]["secs"] + 3.0) / FRONT_DT))  # the walk, then straight into the beat
    for i in range(n_front):
        L.append("triSimUntil { time >= daT0 + %.2f }" % (i * FRONT_DT))
        L.append('triScreenshot "gf_%03d"' % i)
        L.append('logInfo format ["GARF gf_%03d %%1 %%2 %%3 %%4", time, getMove ded, getPosASL ded, getDir ded]' % i)
    L.append('logInfo format ["DEDA front end %1 moved %2 move %3", time, (getPosASL ded) distance daP0, getMove ded]')
    L.append('triAssertEq [getMove ded, "dedidle"]')
    L.append("if (true) then { DEDW_QUIT = true }")
    L.append("triAssert [alive ded]")
    L.append("triEndTest")
    return _garagonize(L, title)


# ---------------------------------------------------------------------------------------------------------
ARR = r"\[([^\]]*)\]"


def read(run, timing_path):
    import numpy as np
    log = glob.glob(os.path.join(run, "**", "game_stdout.log"), recursive=True)[0]
    rows, anims, marks = [], [], []
    pat = re.compile(r'"GARP ([\d.]+) (\S*) ([\d.\-e]+) ' + ARR + " " + ARR + " " + ARR + " " + ARR)
    for ln in open(log, encoding="utf-8", errors="replace"):
        m = pat.search(ln)
        if m:
            pts = []
            for g in range(4, 8):
                v = [float(x) for x in m.group(g).split(",") if x.strip()]
                pts.append(v if len(v) == 3 else None)
            if all(p is not None for p in pts):
                rows.append((float(m.group(1)), m.group(2).lower(), float(m.group(3)), pts))
            continue
        m = re.search(r'"DEDA anim ([\d.]+) (\S+)"', ln)
        if m:
            anims.append((float(m.group(1)), m.group(2)))
            continue
        m = re.search(r'"DEDA ((?:walk|front|turn) (?:start|stop|end)[^"]*|(?:keepLastKey|cleanSwitch)[^"]*)"', ln)
        if m:
            marks.append(m.group(1))
    out = ["Garagon gait test, feet from the engine's pose (kjPoint), run %s" % os.path.abspath(run)]
    if not rows:
        out.append("no GARP lines: not read")
        print("\n".join(out))
        return 2
    out += ["marks: " + "; ".join(marks)]
    t = np.array([r[0] for r in rows])
    hd = np.unwrap(np.radians([r[2] for r in rows]))
    ground = min(min(r[3][0][2], r[3][1][2]) for r in rows) - 0.05
    out.append("ground %.2f m ASL (lowest fore-foot point less 0.05); %d samples over %.1f s" % (ground, len(rows), t[-1] - t[0]))
    ok = True
    worst = 0.0
    # [garagon round 3, MOTION] the raw reading: the same spells, no median
    ok_raw = True
    worst_raw = 0.0
    stops = []
    for side, fi, hi in (("left", 0, 2), ("right", 1, 3)):
        fore = np.array([r[3][fi] for r in rows])
        heel = np.array([r[3][hi] for r in rows])
        down = fore[:, 2] - ground < 0.15
        # the test puts him back at his start between its parts (setPos): a spell ends at such a jump
        jump = np.zeros(len(rows), dtype=bool)
        jump[1:] = np.linalg.norm(fore[1:, :2] - fore[:-1, :2], axis=1) > 1.5
        i = 0
        while i < len(rows):
            j = i
            while j + 1 < len(rows) and down[j + 1] == down[i] and not jump[j + 1]:
                j += 1
            moves = []
            for r in rows[i:j + 1]:
                if not moves or moves[-1] != r[1]:
                    moves.append(r[1])
            if down[i] and t[j] - t[i] >= 0.5:
                # Single-sample spikes: the script reads the pose of one frame against the position of the
                # next (kjPoint), so where the body's speed changes (a clip ending, a turn window opening)
                # one sample is off by about speed x frame time and the next is back (anim runs
                # gait-1126-224852: +0.19 m for one sample at the stop's last frame, then 0.00 again). A
                # foot that slides stays moved. The slide is judged on the track with each lone sample
                # replaced by the middle of it and its neighbours; the raw largest move and every spike
                # over 0.05 m are listed beside it.
                fr = fore[i:j + 1, :2].copy()
                fm = fr.copy()
                for q in range(1, len(fr) - 1):
                    fm[q] = np.median(fr[q - 1:q + 2], axis=0)
                raw = float(np.linalg.norm(fr - fr[0], axis=1).max())
                f = float(np.linalg.norm(fm - fm[0], axis=1).max())
                spikes = ["%.2f s %+.2f m" % (t[i + q], float(np.linalg.norm(fr[q] - fm[q])))
                          for q in range(len(fr)) if float(np.linalg.norm(fr[q] - fm[q])) > 0.05]
                hh = float(np.linalg.norm(heel[i:j + 1, :2] - heel[i, :2], axis=1).max())
                turn = math.degrees(hd[j] - hd[i])
                idle_only = moves == ["dedidle"]
                bad = (not idle_only) and f > 0.15
                ok = ok and not bad
                if not idle_only:
                    worst = max(worst, f)
                    # [garagon round 3, MOTION] raw verdict beside the median one
                    worst_raw = max(worst_raw, raw)
                    ok_raw = ok_raw and raw <= 0.15
                    if "garwalkstop" in moves and moves.index("garwalkstop") + 1 < len(moves):
                        stops.append("%s %s raw %.3f (median %.3f)" % (" > ".join(moves), side, raw, f))
                out.append("%-5s DOWN %6.2f..%6.2f s (%4.1f s) %-40s fore foot %.3f m (raw %.3f), heel %.3f m, heading %+.1f deg%s%s"
                           % (side, t[i], t[j], t[j] - t[i], " > ".join(moves)[:40], f, raw, hh, turn, "  OVER 0.15" if bad else "",
                              ("  one-sample spikes: " + ", ".join(spikes)) if spikes else ""))
            elif not down[i]:
                top = float((fore[i:j + 1, 2] - ground).max())
                topheel = float((heel[i:j + 1, 2] - ground).max())
                out.append("%-5s UP   %6.2f..%6.2f s (%4.1f s) %-40s fore foot up to %.2f m, heel up to %.2f m"
                           % (side, t[i], t[j], t[j] - t[i], " > ".join(moves)[:40], top, topheel))
            i = j + 1
    out.append("moves: " + ", ".join("%.2f %s" % a for a in anims))
    out.append("GAIT %s: worst planted fore-foot slide %.3f m outside the plain idle (limit 0.15 m)" % ("PASS" if ok else "FAIL", worst))
    # [garagon round 3, MOTION] the same spells on the raw samples (no median); the exit code stays the median's
    out.append("STOPS RAW: " + ("; ".join(stops) if stops else "none read"))
    out.append("GAIT RAW %s: worst planted fore-foot move %.3f m on the raw samples outside the plain idle (limit 0.15 m)"
               % ("PASS" if ok_raw else "FAIL", worst_raw))
    text = "\n".join(out) + "\n"
    with open(os.path.join(run, "gait.txt"), "w", encoding="utf-8") as fh:
        fh.write(text)
    print(text)
    for prefix, cols in (("gs_", 10), ("gt_", 8), ("gf_", 8)):
        sheet(run, prefix, cols)
    return 0 if ok else 1


def sheet(run, prefix, cols, w=384):
    from PIL import Image, ImageDraw
    shots = []
    for p in glob.glob(os.path.join(run, "**", "*.png"), recursive=True):
        m = re.match(r"^\d+_(%s\d+)\.png$" % re.escape(prefix), os.path.basename(p))
        if m:
            shots.append((m.group(1), p))
    shots.sort()
    if not shots:
        return
    for part in range(0, len(shots), cols * 8):
        chunk = shots[part:part + cols * 8]
        ims = []
        for label, p in chunk:
            im = Image.open(p).convert("RGB")
            im = im.resize((w, int(im.height * w / im.width)))
            ImageDraw.Draw(im).text((4, 4), label, fill=(255, 255, 0))
            ims.append(im)
        rows = (len(ims) + cols - 1) // cols
        hh = ims[0].height
        img = Image.new("RGB", (cols * w, rows * hh), (0, 0, 0))
        for i, im in enumerate(ims):
            img.paste(im, ((i % cols) * w, (i // cols) * hh))
        out = os.path.join(run, "sheet_%s%d.jpg" % (prefix, part // (cols * 8)))
        img.save(out, quality=85)
        print("sheet", out, len(ims))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--read", nargs=2, metavar=("RUN", "TIMING"))
    a = ap.parse_args()
    if a.read:
        raise SystemExit(read(a.read[0], a.read[1]))


if __name__ == "__main__":
    main()
