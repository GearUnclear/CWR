"""Writes Garagon's in-game anim tests from a timing table (the clip set the mount carries).

  python gen_gar_anim_tests.py <ded_anim_timing.json> --out <dir>
  python gen_gar_anim_tests.py --sheet <run dir> [--prefix f_] [--cols 8]

Tests written to <dir> (sqf only; run-gar-anim.ps1 writes the toml and the mission copy):
  gar_anim_clips.test.sqf   every move, GarTailSweep included, played on UDGaragon and photographed at
                            its key moments (Dedushka's clips test, features\\anim\\gen_ded_anim_tests.py,
                            with Garagon's class and his extra move)
  gar_anim_walk.test.sqf    speed, foot slide, footfalls and the turn on the spot from a fixed side camera
                            at 300 m (Dedushka's walk test; analyze_anim.py --kind walk reads it)
  gar_anim_film.test.sqf    the walk filmed from still cameras for judging by eye: side on from 150 m with
                            the whole body in frame (a frame every 0.2 s over two cycles), then head on as
                            he comes towards a camera ahead of him; his position and move logged per frame
                            (GARF lines) so speed comes from the game

--sheet makes contact sheets of a run's frames (film_side.png, film_front.png).
Dedushka's test writer is imported, never edited.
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

FILM_DIST = 150.0      # side camera distance south of the track
FILM_FOV = 0.23        # about 90 m of track across a 16:9 frame at 150 m
FILM_DT = 0.2


def garagonize(lines, title):
    out = []
    for ln in lines:
        ln = ln.replace('"UDDedushka"', '"UDGaragon"')
        ln = ln.replace("Needs @kj_anim (features/anim/build-kj-anim.ps1)", "Needs @gar_anim or @udgaragon (garagon/anim/run-gar-anim.ps1)")
        ln = ln.replace("Written by gen_ded_anim_tests.py (edit that, not this file).",
                        "Written by garagon/anim/gen_gar_anim_tests.py (edit that, not this file).")
        out.append(ln)
    for i, ln in enumerate(out[:4]):
        if ln.startswith("//  ") and "====" not in ln:
            out[i] = "//  " + title
            break
    return out


def tail_sweep_lines(timing):
    """GarTailSweep in the clips test: played from the idle, photographed from behind his left, up high."""
    c = next(c for c in timing["clips"] if c["move"] == "GarTailSweep")
    h = timing["height_m"]
    ev = {e["name"]: e["t"] for e in c["events"]}
    behind = [25, 2.3 * h, 0.55 * h, 0.15 * h]       # he faces south: bearing 25 is behind him, off his left
    side = [95, 2.2 * h, 0.06 * h, 0.46 * h]
    L = ["// ---- GarTailSweep (%.1f s): Garagon's extra move" % c["secs"],
         "call daHold", "triSimFrames 40",
         'if (true) then { daT0 = time; daP0 = getPosASL ded; ded playMove "GarTailSweep" }',
         'logInfo format ["DEDA play GarTailSweep %1 from %2", time, getMove ded]',
         "triSimUntil { time > daT0 + 0.5 }",
         'triAssertEq [getMove ded, "gartailsweep"]']
    names = [n for n in ("tail_wound", "tail_03", "tail_05", "tail_07", "tail_10") if n in ev]
    for i, n in enumerate(names):
        L.append("triSimUntil { time > daT0 + %.2f }" % ev[n])
        T.shot(L, "tailsweep_%d_%s" % (i + 1, n), behind)
    L.append("triSimUntil { time > daT0 + %.2f }" % (ev.get("tail_05", 3.5) + 0.05))
    T.shot(L, "tailsweep_6_side", side)
    L.append("triSimUntil { time > daT0 + %.2f }" % (c["secs"] + 1.8))
    L.append('logInfo format ["DEDA after GarTailSweep %1 %2", time, getMove ded]')
    L.append('triAssertEq [getMove ded, "dedidle"]')
    return L


def beat_lines(timing):
    """GarBeat (fix round) from the idle, photographed at its beats; then GarBeat chained straight into
    DedBeamRise; then the aim holds left, centre and right, each kept by queued cycles; then the lower."""
    by = {c["move"]: c for c in timing["clips"]}
    if "GarBeat" not in by:
        return []
    b, r, hold, low = by["GarBeat"], by["DedBeamRise"], by["DedBeamHold"], by["DedBeamLower"]
    h = timing["height_m"]
    ev = {e["name"]: e["t"] for e in b["events"]}
    front34 = [150, 2.1 * h, 0.2 * h, 0.47 * h]
    ahead = [180, 2.3 * h, 0.3 * h, 0.62 * h]            # he faces south: bearing 180 is dead ahead of him
    side = [95, 2.2 * h, 0.06 * h, 0.46 * h]
    L = ["// ---- GarBeat (%.1f s): plant, roar, head sweep left to right, chest heave" % b["secs"],
         "call daHold", "triSimFrames 40",
         'if (true) then { daT0 = time; daP0 = getPosASL ded; ded playMove "GarBeat" }',
         'logInfo format ["DEDA play GarBeat %1 from %2", time, getMove ded]',
         "triSimUntil { time > daT0 + 0.5 }",
         'triAssertEq [getMove ded, "garbeat"]']
    for i, (name, label, view) in enumerate((("planted", "planted", front34), ("roar_full", "roar", front34),
                                             ("look_left", "look_left", ahead), ("look_right", "look_right", ahead),
                                             ("heave", "heave_side", side))):
        L.append("triSimUntil { time > daT0 + %.2f }" % ev[name])
        T.shot(L, "beat_%d_%s" % (i + 1, label), view)
    L.append("triSimUntil { time > daT0 + %.2f }" % (b["secs"] + 1.8))
    L.append('logInfo format ["DEDA after GarBeat %1 %2 moved %3", time, getMove ded, (getPosASL ded) distance daP0]')
    L.append('triAssertEq [getMove ded, "dedidle"]')
    # chained: the beat runs straight on into the rise (the move graph has the edge), then the aim holds
    L += ["// ---- GarBeat then DedBeamRise, then the aim holds (GarBeamHoldL / C / R, queued cycles)",
          "call daHold", "triSimFrames 40",
          'if (true) then { daT0 = time; ded playMove "GarBeat"; ded playMove "DedBeamRise" }',
          "triSimUntil { time > daT0 + %.2f }" % (b["secs"] + 1.2),
          'logInfo format ["DEDA beat then %1 at %2", getMove ded, time]',
          'triAssertEq [getMove ded, "dedbeamrise"]',
          "triSimUntil { time > daT0 + %.2f }" % (b["secs"] + r["secs"] + 1.5),
          'triAssertEq [getMove ded, "dedbeamhold"]']
    T.shot(L, "aim_1_centre", ahead)
    # one queued cycle at a time (a playMove queue is first in, first out): wait for the move to come up,
    # let the 2 s aim blend finish, photograph, queue one more cycle so he stays, then the next aim
    for i, (mv, label) in enumerate((("GarBeamHoldL", "left"), ("GarBeamHoldC", "centre_again"), ("GarBeamHoldR", "right"))):
        L.append('if (true) then { daT1 = time; ded playMove "%s" }' % mv)
        L.append('triSimUntil { (getMove ded == "%s") or (time > daT1 + %.1f) }' % (mv.lower(), 2.0 * hold["secs"] + 1.0))
        L.append('logInfo format ["DEDA aim %s came up after %%1 s: %%2", time - daT1, getMove ded]' % mv)
        L.append('triAssertEq [getMove ded, "%s"]' % mv.lower())
        L.append('if (true) then { daT1 = time; ded playMove "%s" }' % mv)
        L.append("triSimUntil { time > daT1 + 2.1 }")
        T.shot(L, "aim_%d_%s" % (i + 2, label), ahead)
        if mv == "GarBeamHoldR":
            T.shot(L, "aim_%d_%s_side" % (i + 3, label), front34)
    # left alone he falls back to the centre hold (DedBeamActions), then the lower takes him home
    L.append('if (true) then { daT1 = time }')
    L.append('triSimUntil { (getMove ded == "dedbeamhold") or (time > daT1 + %.1f) }' % (3.0 * hold["secs"] + 2.0))
    L.append('logInfo format ["DEDA aim fallback after %1 s: %2", time - daT1, getMove ded]')
    L.append('triAssertEq [getMove ded, "dedbeamhold"]')
    L.append('if (true) then { daT1 = time; ded playMove "DedBeamLower" }')
    L.append("triSimUntil { time > daT1 + %.2f }" % (low["secs"] + 2.5))
    L.append('triAssertEq [getMove ded, "dedidle"]')
    return L


def clips_test(timing):
    L = T.clips_test(timing)
    at = next(i for i, ln in enumerate(L) if ln.startswith("// ---- death"))
    # fix round 2: the acts module's test lines (gar_acts_tests.act_lines) replace beat_lines when present
    acts = beat_lines
    try:
        import gar_acts_tests
        acts = getattr(gar_acts_tests, "act_lines", beat_lines)
    except ImportError:
        pass
    L = L[:at] + tail_sweep_lines(timing) + acts(timing) + L[at:]
    return garagonize(L, "Garagon clips: every move played on the creature and photographed at its key moments")


def walk_test(timing):
    # Dedushka's test gives the half turn 20 s (80 frames), enough at his 0.2 rad/s. At Garagon's slower
    # rate (0.14) a half turn takes 22.4 s, so he was still 20 degrees short when the walk back began and
    # the AI turned him while he walked (run walk-1122-204631). Give the turn what it needs, plus 4 s.
    keep = T.TURN_SHOTS
    T.TURN_SHOTS = max(keep, int(math.ceil((math.pi / timing["turn_rate_rad_s"] + 4.0) / T.BURST_DT)))
    try:
        L = T.walk_test(timing)
    finally:
        T.TURN_SHOTS = keep
    # The feet from the engine's pose as well (kjPoint, gar_feet.sqs; read by walk_feet.py): the side camera
    # cannot tell his near and far feet apart, 20 m apart across the line of sight.
    at = next(i for i, ln in enumerate(L) if 'exec "ded_watch.sqs"' in ln)
    L.insert(at + 1, '[ded] exec "gar_feet.sqs"')
    # The walk back goes to a point straight behind him, not back onto the track line: the AI walks every
    # big model east at about 85 deg, not 90 (A, D and Garagon alike; the proxy went straight), so he ends
    # the first walk 3 to 4 m north of the line and the old goal asked for a 5 deg turn in the first step.
    old = "ded doMove [((getPosASL ded) select 0) - 45, %d, 0]" % T.WALK_MID[1]
    for i, ln in enumerate(L):
        if old in ln:
            L[i] = ln.replace(old, "ded doMove [((getPosASL ded) select 0) - 45, (getPosASL ded) select 1, 0]")
    return garagonize(L, "Garagon walk: speed, foot slide, footfalls and the turn on the spot, from a fixed side camera")


def film_test(timing):
    """The walk filmed from still cameras: side on, then head on."""
    w = next(c for c in timing["clips"] if c["move"] == "DedWalk")
    h = timing["height_m"]
    mx, mz = T.WALK_MID
    start = mx - 70
    L = (T.HEADER % "Garagon walk film: still cameras, side on then head on, a frame every 0.2 s").splitlines()
    L.append("player setPos [%d, %d, 0]" % (mx - 120, mz + 200))
    L += T.spawn((start, mz), 90)
    L += (T.VIEW % (mx, mz + 300, mx, mz - 350, mx, mz)).splitlines()
    L.append("%s call daFov" % FILM_FOV)
    L.append("triSimFrames 200")
    L.append('triAssertEq [getMove ded, "dedidle"]')
    # side camera, fixed: south of the track, opposite where he is halfway through the side film
    t0 = 1.5 * w["secs"]
    n_side = int(round(2.0 * w["secs"] / FILM_DT))
    cx = int(round(start + w["speed_m_s"] * (t0 - 1.0 + 0.5 * n_side * FILM_DT)))
    L.append("daProbe setPos [%d, %d, 0]" % (cx, mz - int(FILM_DIST)))
    L.append("daCamY = ((getPosASL daProbe) select 2) + 4.0")
    L.append("daFix = [%d, daCamY, %d, 0, ((getPosASL ded) select 2) + %.1f - daCamY, %d]" % (cx, mz - int(FILM_DIST), 0.5 * h, int(FILM_DIST)))
    L.append('logInfo format ["GARC side cam %1 fov %2", daFix, ' + str(FILM_FOV) + "]")
    L.append("triSetView daFix")
    L.append("triSimFrames 6")
    L.append('triScreenshot "00_warmup_discard"')
    L.append('[ded, 0.05] exec "ded_watch.sqs"')
    L.append("DEDW_ON = true")
    L.append("DEDW_QUIT = false")
    L.append('if (true) then { daT0 = time; daP0 = getPosASL ded; ded stop false; ded enableAI "MOVE"; ded doMove [%d, %d, 0] }' % (mx + 400, mz))
    L.append('logInfo format ["GARF walk start %1 %2", time, getPosASL ded]')
    # into his stride before the film starts: 1.5 cycles
    for i in range(n_side):
        L.append("triSimUntil { time >= daT0 + %.2f }" % (t0 + i * FILM_DT))
        L.append('triScreenshot "fs_%03d"' % i)
        L.append('logInfo format ["GARF fs_%03d %%1 %%2 %%3 %%4 %%5", time, getMove ded, getPosASL ded, getDir ded, speed ded]' % i)
    # head on: a camera on the track ahead of him, looking back west at him as he comes on
    L.append("if (true) then { daQ = getPosASL ded; daHx = (daQ select 0) + %.1f; daProbe setPos [daHx, %d, 0]; daHy = ((getPosASL daProbe) select 2) + 4.0 }" % (4.2 * h, mz))
    L.append("daHead = [daHx, daHy, %d, -100, ((getPosASL ded) select 2) + %.1f - daHy, 0]" % (mz, 0.5 * h))
    L.append('logInfo format ["GARC head cam %1", daHead]')
    L.append("triSetView daHead")
    L.append("triSimFrames 2")
    t1 = t0 + n_side * FILM_DT + 0.4
    n_front = int(round(1.0 * w["secs"] / FILM_DT))
    for i in range(n_front):
        L.append("triSimUntil { time >= daT0 + %.2f }" % (t1 + i * FILM_DT))
        L.append("triSetView [daHx, daHy, %d, ((getPosASL ded) select 0) - daHx, ((getPosASL ded) select 2) + %.1f - daHy, 0]" % (mz, 0.5 * h))
        L.append('triScreenshot "ff_%03d"' % i)
        L.append('logInfo format ["GARF ff_%03d %%1 %%2 %%3 %%4 %%5", time, getMove ded, getPosASL ded, getDir ded, speed ded]' % i)
    L.append('logInfo format ["GARF walk end %1 %2 moved %3 move %4", time, getPosASL ded, (getPosASL ded) distance daP0, getMove ded]')
    L.append("if (true) then { DEDW_QUIT = true }")
    L.append("triAssert [alive ded]")
    L.append('triAssertEq [getMove ded, "dedwalk"]')
    L.append("triEndTest")
    return garagonize(L, "Garagon walk film: still cameras, side on then head on, a frame every 0.2 s")


def sheet(run, prefix, out, cols, w=360):
    from PIL import Image, ImageDraw
    shots = []
    for p in glob.glob(os.path.join(run, "**", "*.png"), recursive=True):
        m = re.match(r"^\d+_(%s\d+)\.png$" % re.escape(prefix), os.path.basename(p))
        if m:
            shots.append((m.group(1), p))
    shots.sort()
    if not shots:
        print("no frames %s* in %s" % (prefix, run))
        return
    ims = []
    for label, p in shots:
        im = Image.open(p).convert("RGB")
        im = im.resize((w, int(im.height * w / im.width)))
        ImageDraw.Draw(im).text((4, 4), label, fill=(255, 255, 0))
        ims.append(im)
    rows = (len(ims) + cols - 1) // cols
    hh = ims[0].height
    img = Image.new("RGB", (cols * w, rows * hh), (0, 0, 0))
    for i, im in enumerate(ims):
        img.paste(im, ((i % cols) * w, (i // cols) * hh))
    img.save(out)
    print("sheet", out, len(ims), "frames")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("timing", nargs="?")
    ap.add_argument("--out", default="")
    ap.add_argument("--sheet", default="")
    ap.add_argument("--prefix", default="fs_")
    ap.add_argument("--cols", type=int, default=8)
    ap.add_argument("--sheet-out", default="")
    args = ap.parse_args()
    if args.sheet:
        sheet(args.sheet, args.prefix, args.sheet_out or os.path.join(args.sheet, "sheet_%s.png" % args.prefix.rstrip("_")), args.cols)
        return
    timing = json.load(open(args.timing, encoding="utf-8"))
    os.makedirs(args.out, exist_ok=True)
    tests = [("gar_anim_clips", clips_test(timing)), ("gar_anim_walk", walk_test(timing)), ("gar_anim_film", film_test(timing))]
    # fix round 2: the feet test (gar_gait_tests.gait_test: start, strides, stop, turns, filmed close)
    try:
        import gar_gait_tests
        tests.append(("gar_anim_gait", gar_gait_tests.gait_test(timing)))
    except ImportError:
        pass
    for name, lines in tests:
        with open(os.path.join(args.out, name + ".test.sqf"), "w", encoding="ascii", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")
        print("%s: %d lines, %d screenshots" % (name, len(lines), sum(1 for l in lines if l.startswith("triScreenshot"))))


if __name__ == "__main__":
    main()
