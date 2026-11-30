"""In-game test lines for Garagon's acts (fix round 2, gar_acts.py), and a reader for their logs.

gen_gar_anim_tests.clips_test() calls act_lines(timing) in place of its own beat_lines() when this file is
there. What it plays, filmed from his LEFT side (the v2/v3 clip's camera side) in frame runs, with a GARQ
line every 0.1 s (kjPoint of the head top, mouth, jaw tip, hands and chest: the engine's own pose):

  qi_   the idle in motion (never still)
  qb_   GarBeat straight into DedBeamRise (the short roar, the wind-up, the thrust) and the hold's recoil
  qa_   the aim holds left, centre, right (one queued cycle at a time)
  qe_   GarRoarEnd out of the beam hold, then GarEndHold (queued cycles), then left alone back to the idle
  qr_   GarRoarEnd from the idle

  python gar_acts_tests.py --read <run dir> [timing.json]     the GARQ numbers per move (stillness, jaw, hands)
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

PTS = ("ded_head_top", "ded_mouth", "ded_jaw_tip", "ded_hand_l", "ded_hand_r", "hrudnik")
LOG = ('logInfo format ["GARQ %1 %2 %3", time, getMove ded, [' + ", ".join('kjPoint [ded, "%s"]' % p for p in PTS) + "]]")


class Film:
    """Writes a timed run: a GARQ line every dt, frames at chosen moments, all relative to daT0."""

    def __init__(self, L, view):
        self.L, self.view, self.n = L, view, {}

    def run(self, t0, t1, frames=(), prefix="q_", dt=0.1, view=None):
        marks = sorted(frames)
        t = t0
        while t <= t1 + 1e-6:
            while marks and marks[0] <= t + 1e-6:
                m = marks.pop(0)
                self.shot(prefix, view)
            self.L.append("triSimUntil { time > daT0 + %.2f }" % t)
            self.L.append(LOG)
            t += dt

    def shot(self, prefix, view=None):
        i = self.n.get(prefix, 0)
        self.n[prefix] = i + 1
        T.shot(self.L, "%s%03d" % (prefix, i), view or self.view, settle=1)


def act_lines(timing):
    by = {c["move"]: c for c in timing["clips"]}
    if "GarBeat" not in by:
        return []
    b, r, hold = by["GarBeat"], by["DedBeamRise"], by["DedBeamHold"]
    h = timing["height_m"]
    side = [95, 2.2 * h, 0.06 * h, 0.46 * h]             # his left side (he faces south)
    front34 = [150, 2.1 * h, 0.2 * h, 0.47 * h]
    ahead = [180, 2.3 * h, 0.3 * h, 0.62 * h]
    L = ["// ---- the acts (gar_acts_tests.py): idle, GarBeat into DedBeamRise, the holds, GarRoarEnd, GarEndHold"]
    F = Film(L, side)

    # the idle in motion: 6 s, a frame every 0.5 s
    L += ["call daHold", "triSimFrames 40", 'if (true) then { daT0 = time; ded playMove "DedIdle" }',
          'triAssertEq [getMove ded, "dedidle"]']
    F.run(0.0, 6.0, [0.5 * i for i in range(13)], "qi_")

    # GarBeat straight into DedBeamRise, then the hold: a frame every 0.5 s, every 0.1 s round the thrust
    ev = {e["name"]: e["t"] for e in r["events"]}
    thr = ev.get("thrust", 0.8 * r["secs"])
    t_rise = b["secs"]
    frames = [0.5 * i for i in range(int((t_rise + r["secs"] + 2 * hold["secs"]) / 0.5) + 1)]
    frames += [t_rise + thr - 0.3 + 0.1 * i for i in range(10)]
    frames = sorted(set(round(f, 2) for f in frames))
    L += ["// ---- GarBeat then DedBeamRise then DedBeamHold",
          "call daHold", "triSimFrames 40",
          'if (true) then { daT0 = time; ded playMove "GarBeat"; ded playMove "DedBeamRise" }',
          'logInfo format ["DEDA acts beat+rise %1 from %2", time, getMove ded]']
    F.run(0.0, t_rise + r["secs"] + 2 * hold["secs"], frames, "qb_")
    L.append('logInfo format ["DEDA acts after rise %1 %2", time, getMove ded]')
    L.append('triAssertEq [getMove ded, "dedbeamhold"]')
    T.shot(L, "qx_hold_front34", front34)
    T.shot(L, "qx_hold_ahead", ahead)

    # the aim holds, one queued cycle at a time
    for mv in ("GarBeamHoldL", "GarBeamHoldC", "GarBeamHoldR"):
        L.append('if (true) then { daT1 = time; ded playMove "%s" }' % mv)
        L.append('triSimUntil { (getMove ded == "%s") or (time > daT1 + %.1f) }' % (mv.lower(), 2.0 * hold["secs"] + 1.0))
        L.append('logInfo format ["DEDA aim %s came up after %%1 s: %%2", time - daT1, getMove ded]' % mv)
        L.append('triAssertEq [getMove ded, "%s"]' % mv.lower())
        L.append('if (true) then { daT1 = time; ded playMove "%s" }' % mv)
        L.append("triSimUntil { time > daT1 + 2.1 }")
        T.shot(L, "qx_aim_%s" % mv[-1].lower(), ahead)
    L.append('if (true) then { daT1 = time }')
    L.append('triSimUntil { (getMove ded == "dedbeamhold") or (time > daT1 + %.1f) }' % (3.0 * hold["secs"] + 2.0))
    L.append('triAssertEq [getMove ded, "dedbeamhold"]')

    # the victory roar out of the hold, then the closing hold kept by queued cycles, then let go
    if "GarRoarEnd" in by:
        e = by["GarRoarEnd"]
        eh = by.get("GarEndHold")
        L += ["// ---- GarRoarEnd out of the beam hold, then GarEndHold",
              'if (true) then { daT0 = time; ded playMove "GarRoarEnd" }',
              'logInfo format ["DEDA acts roarend %1 from %2", time, getMove ded]']
        F.run(0.0, 0.6, [0.0, 0.5], "qe_")
        L.append('triAssertEq [getMove ded, "garroarend"]')
        if eh:
            L.append('if (true) then { ded playMove "GarEndHold" }')
        evr = {x["name"]: x["t"] for x in e["events"]}
        F.run(0.7, e["secs"] + 0.3, [0.5 * i for i in range(2, int(e["secs"] / 0.5) + 1)], "qe_")
        T.shot(L, "qx_roarend_front34", front34)
        if eh:
            n_cyc = 2
            t = e["secs"] + 0.3
            for k in range(n_cyc):
                t_end = e["secs"] + (k + 1) * eh["secs"]
                L.append('if (true) then { ded playMove "GarEndHold" }')
                F.run(t + 0.1, t_end, [round(t + 0.5 * j, 2) for j in range(1, int((t_end - t) / 0.5) + 1)], "qe_")
                if k == 0:
                    L.append('logInfo format ["DEDA acts endhold %1 %2", time, getMove ded]')
                    L.append('triAssertEq [getMove ded, "garendhold"]')
                t = t_end
            L.append('logInfo format ["DEDA acts endhold kept %1 %2", time, getMove ded]')
            # left alone: back to the idle within a cycle and the blend
            L.append('if (true) then { daT1 = time }')
            L.append('triSimUntil { (getMove ded == "dedidle") or (time > daT1 + %.1f) }' % (eh["secs"] + 4.0))
            L.append('logInfo format ["DEDA acts endhold let go after %1 s: %2", time - daT1, getMove ded]')
            L.append('triAssertEq [getMove ded, "dedidle"]')
        # and from the idle
        L += ["// ---- GarRoarEnd from the idle", "call daHold", "triSimFrames 40",
              'if (true) then { daT0 = time; ded playMove "GarRoarEnd" }']
        F.run(0.0, e["secs"] + 1.5, [0.5 * i for i in range(int((e["secs"] + 1.5) / 0.5) + 1)], "qr_", dt=0.25)
        L.append('logInfo format ["DEDA acts roarend from idle then %1 %2", time, getMove ded]')
        L.append("triSimUntil { time > daT0 + %.2f }" % (e["secs"] + 2.5))
        L.append('triAssertEq [getMove ded, "dedidle"]')
    return L


# ---------------------------------------------------------------------------------------------------------
# reading a run

def _vec(s):
    return [float(x) for x in re.findall(r"-?\d+(?:\.\d+)?(?:e-?\d+)?", s)]


def read(run, timing_path=""):
    logs = glob.glob(os.path.join(run, "**", "game_stdout.log"), recursive=True)
    if not logs:
        print("no game_stdout.log in", run)
        return 1
    rows = []
    for ln in open(logs[0], encoding="utf-8", errors="replace"):
        m = re.search(r"GARQ (\S+) (\S+) \[(.*)\]\"?\s*$", ln)
        if not m:
            continue
        v = _vec(m.group(3))
        if len(v) != 3 * len(PTS):
            continue
        rows.append((float(m.group(1)), m.group(2), [v[3 * i:3 * i + 3] for i in range(len(PTS))]))
    print("GARQ lines: %d" % len(rows))
    if not rows:
        return 1

    def d(a, b):
        return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))
    # per move: the least movement of the head top and the chest in any 1 s window; jaw tip to mouth; hands
    by = {}
    for t, mv, p in rows:
        by.setdefault(mv, []).append((t, p))
    for mv, seq in by.items():
        least = 9e9
        for i in range(len(seq)):
            j = i
            while j + 1 < len(seq) and seq[j + 1][0] - seq[i][0] <= 1.0 and seq[j + 1][0] > seq[j][0]:
                j += 1
            if seq[j][0] - seq[i][0] < 0.8:
                continue
            mvmt = max(max(d(seq[k][1][0], seq[i][1][0]), d(seq[k][1][5], seq[i][1][5])) for k in range(i, j + 1))
            least = min(least, mvmt)
        jaw = [d(p[2], p[1]) for _t, p in seq]
        hand_below = [p[1][2] - max(p[3][2], p[4][2]) for _t, p in seq]
        print("%-14s %4d samples  least motion in any second (head top or chest) %s  jaw tip to mouth %.2f to %.2f m  "
              "hands below the mouth %.1f to %.1f m"
              % (mv, len(seq), ("%.2f m" % least) if least < 9e8 else "n/a", min(jaw), max(jaw), min(hand_below), max(hand_below)))
    # dead-still stretches anywhere: 0.5 s with the head top and chest moving under 2 cm
    still = []
    for i in range(len(rows)):
        j = i
        while j + 1 < len(rows) and rows[j + 1][0] - rows[i][0] <= 0.5 and rows[j + 1][0] > rows[j][0]:
            j += 1
        if rows[j][0] - rows[i][0] < 0.4:
            continue
        mx = max(max(d(rows[k][2][0], rows[i][2][0]), d(rows[k][2][5], rows[i][2][5])) for k in range(i, j + 1))
        if mx < 0.02:
            still.append((rows[i][0], rows[i][1]))
    print("dead-still half seconds: %d%s" % (len(still), (" (first at %.1f s in %s)" % still[0]) if still else ""))
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--read", default="")
    ap.add_argument("timing", nargs="?", default="")
    a = ap.parse_args()
    if a.read:
        sys.exit(read(a.read, a.timing))


if __name__ == "__main__":
    main()
