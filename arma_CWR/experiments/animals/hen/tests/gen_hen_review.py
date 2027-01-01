"""Writes the hen review take (hen_review.test.sqf/.toml): every action in a close and a medium shot, at 1x, at dusk
on the cold-open road on Everon, each shot one continuous recording (fixed step 1/30, triRecord).

    python gen_hen_review.py [--hour 19 --minute 28] [--w 1600 --h 900]

Run: tools\\run-hen.ps1 -Test hen_review -Hen (encodes each shot to mp4 and deletes the raw dumps).
Then tools\\make_review.py <run folder> joins the shots into review\\hen-review.mp4 and the contact sheet.
"""
import argparse
import json
import os

import henlib as L
from henlib import SPOTS, T
from gen_hen_tests import at, hen, ref

GEN = 'tests/gen_hen_review.py'
SHOT_SQS = """; hen_review_shot.sqs: [[delay, "code"], ...] exec "hen_review_shot.sqs". Written by gen_hen_review.py.
; Runs each code string (call compile) delay seconds of game time after the previous one; HRS_DONE at the end.
_a = _this
_i = 0
HRS_DONE = false
#l
? _i >= (count _a) : goto "e"
_t0 = time
@ time >= _t0 + ((_a select _i) select 0)
call compile ((_a select _i) select 1)
logInfo format ["HEN review act %1 %2 %3 move %4", _i, time, triFrameCount, getMove hen]
_i = _i + 1
goto "l"
#e
HRS_DONE = true
exit
"""

G = SPOTS['gate']
H = G['hdg']


def sq(s):
    return '"' + s.replace('"', '""') + '"'


def acts(lst):
    return '[' + ', '.join('[%g, %s]' % (d, sq(c)) for d, c in lst) + ']'


def place(t, fwd, right, face):
    t.c('[hen, %s, %g] call udHenPlace' % (at('gate', fwd, right), face % 360))


def cam(t, fwd, right, height, tfwd, tright, theight, fov):
    """the mission camera: eye fwd/right of the mark along the road, height over the ground; target likewise"""
    t.c('private ["_e", "_g"]; _e = %s; _g = %s; HL_CAM camSetPos [_e select 0, _e select 1, %g]; HL_CAM camSetTarget [_g select 0, _g select 1, %g]; HL_CAM camSetFov %g; HL_CAM camCommit 0'
        % (at('gate', fwd, right), at('gate', tfwd, tright), height, theight, fov))


SHOTS = []


def shot(t, name, seconds, actions, note):
    L.settle(t, 150)
    n = int(round(seconds * 30))
    t.c('HL_ARMF = triFrameCount; HL_ARMED = true; %s exec "hen_review_shot.sqs"; hlRec = triRecord ["%s.raw", %d, 0]; logInfo format ["HEN rec %s %%1 armed %%2 time %%3 daytime %%4", hlRec, HL_ARMF, time, daytime]'
        % (acts(actions), name, n, name))
    t.a('triRecordState')
    t.c('logInfo format ["HEN rec done %s %%1 frame %%2 move %%3", triRecordState, triFrameCount, getMove hen]' % name)
    t.c('HL_ARMED = false')
    SHOTS.append(dict(name=name, seconds=seconds, note=note))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--hour', type=int, default=18)
    ap.add_argument('--minute', type=int, default=55)
    ap.add_argument('--w', type=int, default=1600)
    ap.add_argument('--h', type=int, default=900)
    a = ap.parse_args()
    with open(os.path.join(L.MISSION_DIR, 'HenLab.Eden', 'hen_review_shot.sqs'), 'w', newline='\n') as f:
        f.write(SHOT_SQS)
    t = T('hen_review', 'Hen review take: every action, close and medium, 1x, dusk, the cold-open road (gate mark)')
    date = (1985, 6, 16, a.hour, a.minute)
    L.header(t, 'HenLab.Eden', date=date)
    ref(t, 'gate')
    # preprocessFile cannot read an addon path (FindScript); exec can, so the API comes in as \udhen\init.sqs
    t.c('UDH_READY = false; [] exec "\\udhen\\init.sqs"')
    t.a('triSimUntil { UDH_READY }')
    t.c('logInfo format ["HEN review api %1 place %2 bolt %3", UDH_VERSION, !(isNil "udHenPlace"), !(isNil "udHenBolt")]')
    hen(t, at('gate', 0, -2.2), (H + 90) % 360)
    t.wait(1)
    # the cup on a sandbag wall a few metres up the road, off to the side (the CO-5 insert at the end)
    t.c('HL_FP = %s; fen = "Fence" createVehicle HL_FP; fen setDir %g; fen setPos [HL_FP select 0, HL_FP select 1, 0]' % (at('gate', 6.0, 4.0), (H + 90) % 360))
    # a turned static's setPos is not its model origin (infra): seat the cup over the wall's own origin
    t.c('HL_FP = kjPoint [fen, [0, 0, 0]]; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 1.1]')
    t.c('HL_CUP0 = getPosASL cup')

    # 0. sink probe stills (why the toes vanish on roads): the cup and the hen at the ground, then raised by 1, 2,
    #    3 cm with setPosASL, on the road and on the grass verge, from a level lens 0.03 m over the ground
    for where, right in (('road', 0.0), ('grass', 7.5)):
        t.c('HL_PP = %s; HL_PG = [HL_PP select 0, HL_PP select 1] call hlGnd' % at('gate', 2.0, right))
        t.c('hen setPos [HL_PP select 0, HL_PP select 1, 0]; hen setDir %g; hen switchMove ""; cup setPos [(HL_PP select 0) + 0.25, HL_PP select 1, 0]' % ((H + 90) % 360))
        for dz in (0.0, 0.01, 0.02, 0.03):
            t.c('cup setPosASL [(HL_PP select 0) + 0.25, HL_PP select 1, HL_PG + %g]; hen setPosASL [HL_PP select 0, HL_PP select 1, HL_PG + %g]' % (dz, dz))
            t.c('private ["_e"]; _e = [HL_PP, %g, -0.75, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.035]; HL_CAM camSetTarget [(HL_PP select 0) + 0.12, HL_PP select 1, 0.03]; HL_CAM camSetFov 0.35; HL_CAM camCommit 0' % H)
            t.frames(3)
            t.c('logInfo format ["HEN sinkprobe %s dz %g hen %%1 cup %%2 gnd %%3 foot %%4", getPosASL hen, getPosASL cup, HL_PG, kjPoint [hen, "hen_foot_l"]]' % (where, dz))
            t.shot('sink_%s_%02d' % (where, int(dz * 100)))
    t.c('cup setPos [HL_FP select 0, HL_FP select 1, 1.1]; HL_CUP0 = getPosASL cup')
    # 1. the walk in, medium: from the north verge across to the middle of the road, stops on the mark
    place(t, 0.0, -2.3, H + 90)
    cam(t, -0.4, 2.6, 0.45, 0.0, -1.1, 0.16, 0.62)
    shot(t, 'r01_walk_in_medium', 10.5, [(0.4, '[hen, %s] call udHenWalkTo' % at('gate'))],
         'walk in from the verge, stop on the mark (side-on, 4.6 m, 0.55 m up)')
    # 2. the walk in, close and low, coming towards the lens
    place(t, 0.0, -1.5, H + 90)
    cam(t, 0.25, 1.4, 0.22, 0.0, -0.6, 0.20, 0.36)
    shot(t, 'r02_walk_in_close', 7.0, [(0.3, '[hen, %s] call udHenWalkTo' % at('gate'))],
         'walk towards a low lens and stop (1.4 m, 0.22 m up)')
    # 3. CO-2b: the Leone close-up, lens 0.25 m over the road, 50 mm, the hen at 2.5 m
    place(t, 0.0, 0.0, H + 110)
    cam(t, 0.0, 2.5, 0.25, 0.0, 0.0, 0.25, 0.27)
    shot(t, 'r03_look_close', 7.0, [(0.9, '[hen, "R"] call udHenLook'), (2.6, '[hen, "L"] call udHenLook')],
         'idle, the head bob and look right, then left (CO-2b lens: 2.5 m, 0.25 m up, 50 mm)')
    # 4. the look, medium
    place(t, 0.0, 0.0, H + 60)
    cam(t, -1.6, 1.2, 0.6, 0.0, 0.0, 0.2, 0.55)
    shot(t, 'r04_look_medium', 4.0, [(0.6, '[hen, "L"] call udHenLook')], 'the look, medium (3.9 m, 0.9 m up)')
    # 5. pecks, close and side-on
    place(t, 0.0, 0.0, H)
    cam(t, 0.1, 1.15, 0.18, -0.08, 0.0, 0.12, 0.33)
    shot(t, 'r05_peck_close', 4.6, [(0.5, '[hen, 2] call udHenPeck'), (1.9, '[hen, 1] call udHenPeck')],
         'two pecks, then one (side-on, 1.15 m, 0.18 m up)')
    # 6. a peck, medium
    cam(t, 1.5, 1.4, 0.7, 0.0, 0.0, 0.15, 0.55)
    shot(t, 'r06_peck_medium', 3.0, [(0.5, '[hen, 1] call udHenPeck')], 'a peck, medium (4 m, 1.1 m up)')
    # 7. the idle, close: breathing and small head turns
    place(t, 0.0, 0.0, H + 140)
    cam(t, -0.55, 0.75, 0.32, 0.0, 0.0, 0.24, 0.45)
    shot(t, 'r07_idle_close', 6.5, [], 'the idle: breathing, saccadic head turns, a tail flick (0.9 m)')
    # 8. the bolt with the flap-hop, medium (CO-4): it runs out of frame up the road
    place(t, 0.0, 0.0, H + 140)
    cam(t, -0.8, 3.0, 0.8, 1.2, 0.0, 0.2, 0.7)
    shot(t, 'r08_bolt_hop_medium', 3.6, [(1.0, '[hen, %g, true] call udHenBolt' % H)],
         'the thud: flap-hop and bolt up the road, medium (5.7 m, 1.2 m up, 35 mm)')
    t.c('hen call udHenStop')
    # 9. the bolt, close: startle and run away from a low lens
    place(t, 0.0, 0.0, H + 30)
    cam(t, -1.0, 0.7, 0.3, 0.5, 0.0, 0.2, 0.5)
    shot(t, 'r09_bolt_close', 2.6, [(0.8, '[hen, %g] call udHenBolt' % ((H + 20) % 360))],
         'startle and bolt away from a low lens (1.2 m, 0.3 m up)')
    t.c('hen call udHenStop')
    # 10. the bolt side-on, medium-wide, tracking distance: the run and wing flaps across the frame
    place(t, -2.5, 0.0, H)
    cam(t, 0.0, 3.6, 0.5, 0.0, 0.0, 0.2, 0.9)
    shot(t, 'r10_run_side', 3.0, [(0.5, '[hen, %g] call udHenBolt' % H)], 'the run side-on, across the frame (6 m)')
    t.c('hen call udHenStop')
    # 11. the cup (CO-5): 4 thud hops of 1.5 cm for 2 frames, long lens level with the rim
    t.c('private ["_c", "_e"]; _c = getPosASL cup; _e = [[_c select 0, _c select 1], %g, -0.55, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, (_c select 2) - ([_e select 0, _e select 1] call hlGnd) + 0.07]; HL_CAM camSetTarget [_c select 0, _c select 1, (_c select 2) - ([_c select 0, _c select 1] call hlGnd) + 0.045]; HL_CAM camSetFov 0.12; HL_CAM camCommit 0' % ((H + 150) % 360))
    t.c('[cup, [15, 63, 96, 120], 0.015, 2] exec "hen_hop.sqs"')
    shot(t, 'r11_cup_thuds', 4.6, [], 'CO-5: the cup hops 1.5 cm for 2 frames on each thud (113 mm, 0.55 m)')
    t.c('logInfo format ["HEN review end %1 cup %2 cup0 %3", time, getPosASL cup, HL_CUP0]')
    L.footer(t)
    L.write(t, GEN, timeout=3600, assert_timeout=900, w=a.w, h=a.h)
    with open(os.path.join(L.HERE, 'hen_review.shots.json'), 'w') as f:
        json.dump(dict(take='hen_review', w=a.w, h=a.h, date=list(date), shots=SHOTS), f, indent=1)
    print('shots', len(SHOTS), 'seconds', sum(s['seconds'] for s in SHOTS))


if __name__ == '__main__':
    main()
