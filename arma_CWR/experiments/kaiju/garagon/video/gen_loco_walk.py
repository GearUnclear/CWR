r"""[garagon loco] (crew garagon-loco, Lead 4, 2026-12-08): writes loco_walk.test.sqf / .toml from r3_motion_walk.
The same stepped 1x capture, plus his feet against the ground every frame (GARF lines: kjPoint of stopaL, stopaP,
ded_heel_l, ded_heel_r, his origin, and kjGround under each; read by the trailer set's tools\loco_feet.py) and
footGround from GV_footGround after KJ_ready. 1280 x 720, mount @udgaragon_r5. Run with run-loco.ps1.
    python gen_loco_walk.py
"""
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, 'r3_motion_walk.test.sqf'), encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in src else '\n'
out = ['// [garagon loco] (crew garagon-loco, Lead 4, 2026-12-08): r3_motion_walk with his feet logged against the ground',
       '// every frame (GARF lines) and footGround set from GV_footGround. Written by gen_loco_walk.py; run with run-loco.ps1.']
GARF = ('if (true) then { gfA = kjPoint [kaiju, "stopaL"]; gfB = kjPoint [kaiju, "stopaP"]; gfC = kjPoint [kaiju, "ded_heel_l"]; '
        'gfD = kjPoint [kaiju, "ded_heel_r"]; gfP = getPosASL kaiju; logInfo format ["GARF %1 %2 %3 %4 %5 %6 %7 %8 %9 %10 %11 %12 %13 %14", '
        'time, getMove kaiju, getDir kaiju, gfA, gfB, gfC, gfD, gfP, (kjGround [gfA select 0, gfA select 1]) select 0, '
        '(kjGround [gfB select 0, gfB select 1]) select 0, (kjGround [gfC select 0, gfC select 1]) select 0, '
        '(kjGround [gfD select 0, gfD select 1]) select 0, (kjGround [gfP select 0, gfP select 1]) select 0, FRAME] }')
for ln in src.split(nl):
    out.append(ln)
    if ln.strip() == 'triSimUntil { KJ_ready }':
        out.append('if (!(isNil "GV_footGround")) then { kjSet [kaiju, "footGround", GV_footGround] }')
        out.append('logInfo format ["GV footGround %1", kjGet [kaiju, "footGround"]]')
    m = re.match(r'logInfo format \["GVF (\d+) ', ln)
    if m:
        out.append(GARF.replace('FRAME', m.group(1)))
open(os.path.join(HERE, 'loco_walk.test.sqf'), 'w', encoding='utf-8', newline='').write(nl.join(out))
t = open(os.path.join(HERE, 'r3_motion_walk.test.toml'), encoding='utf-8', newline='').read()
t = t.replace('"1920", "--height", "1080"', '"1280", "--height", "720"').replace('"--mod", "@udgaragon"', '"--mod", "@udgaragon_r5"')
open(os.path.join(HERE, 'loco_walk.test.toml'), 'w', encoding='utf-8', newline='').write(t)
print('loco_walk.test.sqf', len(out), 'lines;', 'toml mount r5' if '@udgaragon_r5' in t else 'toml MOUNT NOT SET', '720p' if '1280' in t else 'SIZE NOT SET')
