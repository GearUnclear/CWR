"""Grades the udgest mechanics part of a run (GF / GA lines from gest_lib.sqf).

    python grade_gest.py <run folder> [--out <md>]

Per test man (A rifle slung, B seated via udGestPlace, C seated the crew's way, D standing rifleman):
- the state sequence (GA lines) and whether every gesture hands over where it should;
- feet: the largest move of each foot point (stopal/stopap, else lchodidlo/pchodidlo) from where it was when the
  state began, per state (planted states must stay under 2 cm; A's startle steps its right foot on purpose);
- pops: the largest one-frame move of the hands and head per state, at every state change and at every loop wrap
  of the two loops (GestAPointHold 3 s, GestBSit 5 s); a pop is a one-frame move over 3 cm that is more than
  2.5 times both neighbouring frames' moves.
"""
import argparse
import glob
import math
import os
import re
from collections import defaultdict

PLANTED = {"gestapointyell", "gestapoint", "gestapointhold", "gestapointsink", "gestbstartle", "gestbsit", "gestbsitin",
           "gestbdeadpan", "gestbflick", "stand", "effectstandsitdownver2"}
EXPECT = {  # gesture -> states that may follow it
    "gestapointyell": {"stand", "standvar2"},
    "gestapoint": {"gestapointhold"},
    "gestapointsink": {"stand", "standvar2"},
    "gestastartle": {"standrunf", "standwalkf", "stand", "civilrunf", "combatsprintf", "standtocombat", "combat", "combatrunf"},
    "gestbstartle": {"standrunf", "standwalkf", "stand", "civilrunf", "combatsprintf", "standtocombat", "combat", "combatrunf"},
    "gestbdeadpan": {"gestbsit", "gestbflick"},  # a queued next gesture follows directly
    "gestbflick": {"gestbsit"},
    "gestbstartlesit": {"gestbscramble"},
    "gestbscramble": {"stand", "standrunf", "civilrunf", "standwalkf", "civil", "standvar2"},
}
LOOPS = {"gestapointhold": 3.0, "gestbsit": 5.0}


def parse(log):
    gf = defaultdict(list)
    ga = defaultdict(list)
    for ln in open(log, encoding="utf-8", errors="replace"):
        i = ln.find("GF|")
        if i >= 0:
            parts = ln[i:].strip().strip('"').split("|")
            if len(parts) < 8:
                continue
            tag, frame, tm, move = parts[1], int(parts[2]), float(parts[3]), parts[4].lower()
            unit = tag.split("_")[-1]
            pts = {}
            for kv in parts[7].split(";"):
                if "=" not in kv:
                    continue
                k, v = kv.split("=", 1)
                if v != "none":
                    pts[k] = tuple(float(x) for x in v.split(","))
            gf[unit].append((frame, tm, move, tag, pts))
            continue
        i = ln.find("GA|")
        if i >= 0:
            parts = ln[i:].strip().strip('"').split("|")
            if len(parts) >= 5:
                ga[parts[3]].append((float(parts[1]), int(parts[2]), parts[4].lower()))
    return gf, ga


def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


def segments(rows):
    seg = []
    for r in rows:
        if not seg or seg[-1][0] != r[2]:
            seg.append([r[2], []])
        seg[-1][1].append(r)
    return seg


def grade_unit(u, rows):
    out = []
    fails = []
    seq = [s for s, _ in segments(rows)]
    out.append(f"- states: {' > '.join(seq)}")
    for i, s in enumerate(seq[:-1]):
        if s in EXPECT and seq[i + 1] not in EXPECT[s]:
            fails.append(f"{u}: {s} handed to {seq[i + 1]} (expected {sorted(EXPECT[s])})")
    pops_total = 0
    STOCK_MOVING = ('run', 'walk', 'turn', 'civil', 'sprint', 'combat')
    for name, rr in segments(rows):
        if len(rr) < 2:
            continue
        if rr[0][3].startswith('m0_'):
            out.append(f'  - {name} (setup, not graded)')
            continue
        line = f"  - {name} {len(rr)} frames ({rr[0][1]:.2f} to {rr[-1][1]:.2f} s):"
        for foot in (("stopal", "lchodidlo"), ("stopap", "pchodidlo")):
            key = foot[0] if foot[0] in rr[0][4] else foot[1]
            if key not in rr[0][4]:
                continue
            p0 = rr[0][4][key]
            dmax = max(dist(r[4][key], p0) for r in rr if key in r[4])
            line += f" {key} {dmax * 100:.1f} cm"
            if name in PLANTED and dmax > 0.02 and not (name == "gestastartle" and key in ("stopap", "pchodidlo")):
                fails.append(f"{u}: {name} {key} moved {dmax * 100:.1f} cm (planted, limit 2 cm)")
        steps = []
        for a, b in zip(rr, rr[1:]):
            m = 0.0
            for k in ("lruka", "pruka", "hlava"):
                if k in a[4] and k in b[4]:
                    m = max(m, dist(a[4][k], b[4][k]))
            steps.append(m)
        if steps:
            line += f" | hands/head max step {max(steps) * 100:.1f} cm/frame"
        # pops inside the state
        for j in range(1, len(steps) - 1):
            if any(k in name for k in STOCK_MOVING):
                continue
            if steps[j] > 0.03 and steps[j] > 2.5 * steps[j - 1] and steps[j] > 2.5 * steps[j + 1]:
                if name == 'gestbscramble':
                    # Bohemia's bezvztava.rtm itself has uneven phases (the hand plant: 54 and 63 cm steps between
                    # neighbouring phases), so its spikes are reported, not failed
                    out.append(f'  - info: stock stand-up phase step in {name} at {rr[j + 1][1]:.3f} s: {steps[j] * 100:.1f} cm')
                    continue
                pops_total += 1
                fails.append(f"{u}: pop in {name} at {rr[j + 1][1]:.3f} s: {steps[j] * 100:.1f} cm (neighbours {steps[j - 1] * 100:.1f}, {steps[j + 1] * 100:.1f})")
        out.append(line)
    # steps across every state change
    for a, b in zip(rows, rows[1:]):
        if a[2] != b[2]:
            m = 0.0
            for k in ("lruka", "pruka", "hlava"):
                if k in a[4] and k in b[4]:
                    m = max(m, dist(a[4][k], b[4][k]))
            out.append(f"  - change {a[2]} > {b[2]} at {b[1]:.3f} s: hands/head step {m * 100:.1f} cm")
            if m > 0.04 and (a[2].startswith('gest') or b[2].startswith('gest')) and a[2] not in ("gestbscramble",) and b[2] not in ("standrunf", "civilrunf", "combatsprintf"):
                fails.append(f"{u}: jump at {a[2]} > {b[2]}: {m * 100:.1f} cm")
    return out, fails


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("run")
    ap.add_argument("--out")
    a = ap.parse_args()
    logs = glob.glob(os.path.join(a.run, "**", "game_stdout.log"), recursive=True) or \
        glob.glob(os.path.join(a.run, "**", "*.log"), recursive=True)
    logs = [l for l in logs if os.path.getsize(l) > 0]
    log = max(logs, key=os.path.getsize)
    gf, ga = parse(log)
    lines = [f"# udgest mechanics grade: {os.path.basename(a.run.rstrip('/\\'))}", "", f"log: {log}", ""]
    allfails = []
    names = {"A": "A (SoldierEB, rifle slung)", "B": "B (SoldierEMG weaponless, udGestPlace sit)",
             "C": "C (SoldierEMG weaponless, crew sit: EffectStandSitDownVer2 + disableAI ANIM)", "D": "D (SoldierEB, B_startle)"}
    for u in sorted(gf):
        lines.append(f"## {names.get(u, u)}")
        out, fails = grade_unit(u, gf[u])
        lines += out
        if u == 'C':
            # the crew's old sit (switchMove a loop + ANIM off) is graded for information only: udGestPlace replaces it
            lines += ['  - info (crew sit path): ' + f for f in fails]
        else:
            allfails += fails
        lines.append("")
    lines.append("## AnimChanged (GA) per unit")
    for k, v in ga.items():
        lines.append(f"- {k}: " + " > ".join(f"{m}@{t:.2f}" for t, _, m in v[:40]))
    lines.append("")
    lines.append("## Verdict")
    lines.append("PASS" if not allfails else "FAIL")
    lines += [f"- {f}" for f in allfails]
    text = "\n".join(lines) + "\n"
    print(text)
    if a.out:
        with open(a.out, "w", encoding="utf-8") as f:
            f.write(text)


if __name__ == "__main__":
    main()
