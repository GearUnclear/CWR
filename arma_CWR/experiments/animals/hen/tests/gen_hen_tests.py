"""Writes the hen tests (experiment, not a regression lane) and the two test missions.

    python gen_hen_tests.py [--w 1920 --h 1080]

Tests (each NAME.test.sqf + NAME.test.toml here; mission HenLab.Eden, which needs the @udhen mount):
  hen_spawn       UDHen and UDCanteenCup spawn, alive, settle in HenIdle; idle frames; stills near, far, dusk
  hen_clips       every CfgMovesHen state forced (switchMove), the one-shots also played from idle (playMove);
                  per-frame points for loop wraps; a still of each
  hen_feet_flat   walk and run straight along Morton main street (kjSteer, rate 1); every frame the foot, toe,
                  heel and body points with kjGround (and the road surface) under each
  hen_feet_slope  the same up and down the cold-open road (14 percent)
  hen_bolt        idle, then bolt orders (kjSteer fast; udHenBolt; udHenBolt with the hop); per-frame body track
  hen_api         the cold-open order through the scripting API at the cold-open mark (hen_coldopen.sqs),
                  recorded as a 1920x1080 clip (fixed step 1/30), plus stills
  cup_hop         UDCanteenCup at 1.1 m on a stock Fence sandbag wall, hopped 1.5 cm for 2 frames on the four
                  thud frames (timing.json intervals), every frame logged, recorded at the CO-5 lens
Run one: tools\\run-hen.ps1 -Test <name> -Hen. Run all and grade: tools\\run-hen-suite.ps1.
Grade: grade_hen_runs.py <run folder>. Log line formats: henlib.py.
"""
import argparse

import henlib as L
from henlib import SPOTS, T

GEN = 'tests/gen_hen_tests.py'
FEET = ['hen_foot_l', 'hen_foot_r', 'hen_toe_l', 'hen_toe_r', 'hen_heel_l', 'hen_heel_r', 'hen_body']
HEAD = ['hen_head', 'hen_beak', 'hen_body', 'hen_tail', 'hen_foot_l', 'hen_foot_r']
LOOPS = ['HenIdle', 'HenWalk', 'HenRun', 'HenTurnL', 'HenTurnR']
ONESHOTS = ['HenStop', 'HenLookL', 'HenLookR', 'HenPeck', 'HenPeck2', 'HenStartle', 'HenFlapHop']
# timing.json thud_intervals_s 1.6, 1.1, 0.8: thuds at video 7.40, 9.00, 10.10, 10.90 = frames 0, 48, 81, 105
THUD_FRAMES = [0, 48, 81, 105]


def q(pts):
    return '[' + ', '.join('"%s"' % p for p in pts) + ']'


def ref(t, spot):
    x, y = SPOTS[spot]['pos']
    t.c('HL_REF = [%g, %g, [%g, %g] call hlGnd]; logInfo format ["HEN ref %s %%1 heading %g", HL_REF]' % (x, y, x, y, spot, SPOTS[spot]['hdg']))


def at(spot, fwd=0.0, right=0.0, hdg=None):
    """SQF expression: a point fwd m along the spot's road heading and right m to its right"""
    x, y = SPOTS[spot]['pos']
    return '([[%g, %g], %g, %g, %g] call hlOff)' % (x, y, SPOTS[spot]['hdg'] if hdg is None else hdg, fwd, right)


def hen(t, pos_expr, hdg, var='hen'):
    t.c('private ["_g"]; _g = createGroup civilian; %s = objNull; "UDHen" createUnit [%s, _g, "%s = this", 0.5, "PRIVATE"]' % (var, pos_expr, var))
    t.c('if (!(isNull %s)) then { %s setPos %s; %s setDir %g; %s setCaptive true; %s call hlAnimLog }; logInfo format ["HEN spawn %%1 type %%2 alive %%3 move %%4 pos %%5", time, typeOf %s, alive %s, getMove %s, getPosASL %s]'
        % (var, var, pos_expr, var, hdg, var, var, var, var, var, var))


TAGP = ['']  # HF tag prefix: hen_all prefixes every section's tags ("clips:c_HenWalk")


def frames(t, var, tag, pts, n, chunk=150):
    """n frames of HF lines, in statements of at most chunk frames"""
    tag = TAGP[0] + tag
    while n > 0:
        k = min(n, chunk)
        t.c('[%s, "%s", %s, %d] call hlFrames' % (var, tag, q(pts), k))
        n -= k


def view_on(t, var, dist, bearing, eye, aim, rel=False):
    t.c('HL_V = [%s, %g, %g, %g, %g] call %s' % (var, dist, bearing, eye, aim, 'hlViewRel' if rel else 'hlViewOn'))
    t.a('triSetView HL_V')


def still(t, var, label, dist, bearing, eye, aim, settle=False, rel=False, fov=None, point=None):
    """one still through triSetView; fov sets the mission camera's lens first (triSetView keeps the camera's
    fov); point aims at a memory point from dist m (eye = eye m over the point)"""
    if fov is not None:
        t.c('HL_CAM camSetFov %g; HL_CAM camCommit 0' % fov)
    if point:
        t.c('HL_V = [%s, "%s", %g, %g, %g] call hlViewPt' % (var, point, dist, bearing, eye))
        t.a('triSetView HL_V')
    else:
        view_on(t, var, dist, bearing, eye, aim, rel)
    if settle:
        L.settle(t, 120)
        t.a('triSetView HL_V')
    t.frames(4)
    if fov is not None:
        t.c('logInfo format ["HEN still %s fov %%1", triCamFov]' % label)
    t.shot(label)
    if fov is not None:
        t.c('HL_CAM camSetFov 0.7; HL_CAM camCommit 0')


def load_api(t):
    """the API: preprocessFile cannot read an addon path (FindScript searches the mission and scripts only), so
    the mount ships \\udhen\\init.sqs, which exec can open; it sets UDH_READY"""
    t.c('UDH_READY = false; [] exec "\\udhen\\init.sqs"; HL_T0 = time')
    t.a('triSimUntil { UDH_READY || (time > HL_T0 + 10) }')
    t.c('logInfo format ["HEN api ready %1 at %2", UDH_READY, time]')


def anchor(t, var='hen'):
    t.c('%s disableAI "MOVE"; %s disableAI "ANIM"; %s stop true' % (var, var, var))


# ---------------------------------------------------------------------------------------------------------------
def t_spawn():
    t = T('hen_spawn', 'Hen spawn: UDHen and UDCanteenCup create, alive, settle in HenIdle; stills')
    L.header(t, 'HenLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    hen(t, at('flat'), h)
    t.c('cup = objNull; cup = "UDCanteenCup" createVehicle %s; cup setPos [(%s select 0), (%s select 1), 0]; logInfo format ["HEN cup %%1 type %%2 pos %%3 asl %%4", time, typeOf cup, getPos cup, getPosASL cup]'
        % (at('flat', 0.6, 0.8), at('flat', 0.6, 0.8), at('flat', 0.6, 0.8)))
    for s in (1, 2, 3):
        t.wait(1)
        t.c('logInfo format ["HEN settle%d %%1 move %%2 alive %%3 pos %%4", time, getMove hen, alive hen, getPosASL hen]' % s)
    frames(t, 'hen', 'idle', FEET + ['hen_head', 'hen_beak'], 90)
    still(t, 'hen', 'spawn_near_side', 1.6, h + 90, 0.3, 0.2, settle=True)
    still(t, 'hen', 'spawn_near_34front', 1.4, h + 40, 0.35, 0.2)
    still(t, 'hen', 'spawn_near_front_low', 1.2, h, 0.15, 0.18)
    still(t, 'hen', 'spawn_far', 12, h + 100, 1.6, 0.2)
    still(t, 'cup', 'spawn_cup_close', 0.45, h + 70, 0.2, 0.04, rel=True)
    look_stills(t, h, 'day')
    t.c('setDate [%d, %d, %d, %d, %d]' % L.DUSK)
    still(t, 'hen', 'spawn_dusk_near', 2.5, h + 160, 0.25, 0.2, settle=True)
    look_stills(t, h, 'dusk')
    t.c('logInfo format ["HEN final %1 move %2 alive %3 type %4 cup %5", time, getMove hen, alive hen, typeOf hen, typeOf cup]')
    t.a('triAssert [!(isNull hen)]')
    t.a('triAssertEq [typeOf hen, "UDHen"]')
    t.a('triAssert [alive hen]')
    t.a('triAssert [(getMove hen) == "HenIdle"]')
    t.a('triAssert [!(isNull cup)]')
    t.a('triAssertEq [typeOf cup, "UDCanteenCup"]')
    L.footer(t)
    return t


def look_stills(t, h, when):
    """the close-ups for the look: the head from 0.35 m, a 3/4 front at 1 m, and the CO-2b frame (lens 0.25 m
    over the road, 2.5 m in front, 50 mm = camSetFov 0.27)"""
    still(t, 'hen', 'look_head_035_%s' % when, 0.35, h + 60, 0.02, 0, point='hen_head', settle=True)
    still(t, 'hen', 'look_34front_1m_%s' % when, 1.0, h + 40, 0.12, 0, point='hen_body')
    # through the mission camera itself (triSetView ignores the camera's fov): eye and target heights over the ground
    t.c('private ["_p", "_e"]; _p = getPos hen; _e = [_p, %g, 2.5, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 0.25]; HL_CAM camSetTarget [_p select 0, _p select 1, 0.3]; HL_CAM camSetFov 0.27; HL_CAM camCommit 0' % h)
    t.a('triClearView')
    t.frames(4)
    t.c('logInfo format ["HEN still look_co2b_low_%s fov %%1 cam %%2", triCamFov, getPos HL_CAM]' % when)
    t.shot('look_co2b_low_%s' % when)
    t.c('HL_CAM camSetFov 0.7; HL_CAM camCommit 0')


def t_clips():
    t = T('hen_clips', 'Hen clips: every CfgMovesHen state forced and played; loop wraps; stills')
    L.header(t, 'HenLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    hen(t, at('flat'), h)
    t.wait(1.5)
    anchor(t)
    for st in LOOPS:
        t.c('hen setPos %s; hen setDir %g; hen switchMove "%s"; logInfo format ["HEN force %s %%1 %%2 move %%3", time, triFrameCount, getMove hen]' % (at('flat'), h, st, st))
        frames(t, 'hen', 'c_' + st, HEAD + ['hen_toe_l', 'hen_toe_r'], 20)
        still(t, 'hen', 'clip_' + st, 1.6, h + 90, 0.3, 0.2)
        frames(t, 'hen', 'c_' + st, HEAD + ['hen_toe_l', 'hen_toe_r'], 100)
    for st in ONESHOTS:
        # forced in at frame 0
        t.c('hen setPos %s; hen setDir %g; hen switchMove "%s"; logInfo format ["HEN force %s %%1 %%2 move %%3", time, triFrameCount, getMove hen]' % (at('flat'), h, st, st))
        frames(t, 'hen', 'c_' + st, HEAD, 12)
        still(t, 'hen', 'clip_' + st, 1.4, h + 60, 0.3, 0.2)
        frames(t, 'hen', 'c_' + st, HEAD, 60)
        # played from idle (the queue path)
        t.c('hen setPos %s; hen setDir %g; hen switchMove ""' % (at('flat'), h))
        frames(t, 'hen', 'i_' + st, HEAD, 15)
        # the AI's animation choice on for the played path (with ANIM off a one-shot never hands back to the idle)
        t.c('hen enableAI "ANIM"; hen playMove "%s"; logInfo format ["HEN play %s %%1 %%2 move %%3", time, triFrameCount, getMove hen]' % (st, st))
        frames(t, 'hen', 'p_' + st, HEAD, 240)
        t.c('hen disableAI "ANIM"')
    # death last, the AI's animation choice back on
    t.c('hen setPos %s; hen setDir %g; hen enableAI "ANIM"; hen switchMove ""' % (at('flat'), h))
    t.wait(1)
    t.c('hen setDammage 1; logInfo format ["HEN kill %1 %2 move %3", time, triFrameCount, getMove hen]')
    frames(t, 'hen', 'c_HenDying', HEAD, 30)
    still(t, 'hen', 'clip_HenDying', 1.6, h + 90, 0.3, 0.15)
    frames(t, 'hen', 'c_HenDying', HEAD, 90)
    still(t, 'hen', 'clip_HenDead', 1.6, h + 90, 0.3, 0.1)
    t.c('logInfo format ["HEN dead %1 move %2 alive %3", time, getMove hen, alive hen]')
    t.a('triAssert [!(alive hen)]')
    L.footer(t)
    return t


def walk_runs(t, spot, legs):
    """legs: (label, gait, from m, to m, heading offset 0 or 180, frames to log)"""
    h0 = SPOTS[spot]['hdg']
    for label, gait, f0, f1, back, n in legs:
        h = (h0 + back) % 360
        t.c('hen enableAI "MOVE"; hen stop false; hen setPos %s; hen setDir %g; hen switchMove ""' % (at(spot, f0), h))
        t.wait(1.5)
        frames(t, 'hen', 'idle_' + label, FEET, 30)
        t.c('hlOk = kjSteer [hen, %s, "%s", 1, 1]; logInfo format ["HEN order %s %%1 %%2 gait %s ok %%3 to %%4", time, triFrameCount, hlOk, %s]'
            % (at(spot, f1), gait, label, gait, at(spot, f1)))
        frames(t, 'hen', label, FEET, n // 2)
        view_on(t, 'hen', 1.8, h + 90, 0.12, 0.08)
        t.frames(2)
        t.shot('feet_%s_side' % label)
        frames(t, 'hen', label, FEET, n - n // 2)
        t.c('kjSteerStop hen; logInfo format ["HEN steerstop %s %%1 %%2 move %%3 pos %%4", time, triFrameCount, getMove hen, getPosASL hen]' % label)
        frames(t, 'hen', 'stop_' + label, FEET, 45)


def t_feet(spot, name, title):
    t = T(name, title)
    L.header(t, 'HenLab.Eden')
    ref(t, spot)
    hen(t, at(spot, -5), SPOTS[spot]['hdg'])
    t.wait(2)
    # walk about 0.35 m/s: 7 m in 20 s; run about 4 m/s: 20 m in 5 s
    legs = [('walk_up', 'walk', -4, 4, 0, 600), ('run_up', 'fast', -12, 12, 0, 180)]
    if spot == 'slope':
        legs += [('walk_down', 'walk', 4, -4, 180, 600), ('run_down', 'fast', 12, -12, 180, 180)]
    walk_runs(t, spot, legs)
    if spot == 'slope':
        # the real cold-open road (17 percent, steeper than the contract's 5 to 15 percent band): graded the same
        ref(t, 'gate')
        walk_runs(t, 'gate', [('walk_gate_down', 'walk', 4, -4, 180, 450), ('walk_gate_up', 'walk', -4, 4, 0, 450),
                              ('run_gate_up', 'fast', -12, 12, 0, 180)])
    t.a('triAssert [alive hen]')
    L.footer(t)
    return t


def t_bolt():
    t = T('hen_bolt', 'Hen bolt: speed from position over time after the bolt order (steer, API, API with hop)')
    L.header(t, 'HenLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    load_api(t)
    t.c('logInfo format ["HEN api defined bolt %1 place %2", !(isNil "udHenBolt"), !(isNil "udHenPlace")]')
    hen(t, at('flat', -14), h)
    orders = [
        ('steer_fast', 'kjSteer [hen, %g, "fast", 1, 1]' % h),
        ('api_bolt', '[hen, %g] call udHenBolt' % h),
        ('api_bolt_hop', '[hen, %g, true] call udHenBolt' % h),
    ]
    for label, order in orders:
        t.c('kjSteerStop hen; hen setPos %s; hen setDir %g; hen switchMove ""' % (at('flat', -14), h))
        t.wait(2)
        frames(t, 'hen', 'pre_' + label, ['hen_body'], 10)
        t.c('hlR = %s; logInfo format ["HEN bolt_order %s %%1 %%2 ret %%3 move %%4", time, triFrameCount, hlR, getMove hen]' % (order, label))
        frames(t, 'hen', label, ['hen_body', 'hen_foot_l', 'hen_foot_r'], 210)
        t.c('logInfo format ["HEN bolt_end %s %%1 %%2 move %%3 pos %%4", time, triFrameCount, getMove hen, getPosASL hen]' % label)
    t.c('kjSteerStop hen')
    t.a('triAssert [alive hen]')
    L.footer(t)
    return t


def t_api():
    t = T('hen_api', 'Hen API: the cold-open order (place, walk to the mark, stop, look, peck twice, bolt with hop), recorded')
    L.header(t, 'HenLab.Eden', date=L.DUSK)
    ref(t, 'gate')
    g = SPOTS['gate']
    load_api(t)
    t.c('logInfo format ["HEN api defined place %1 walkto %2 arrived %3 stop %4 peck %5 look %6 bolt %7 hop %8", !(isNil "udHenPlace"), !(isNil "udHenWalkTo"), !(isNil "udHenArrived"), !(isNil "udHenStop"), !(isNil "udHenPeck"), !(isNil "udHenLook"), !(isNil "udHenBolt"), !(isNil "udHenHop")]')
    # start on the far (north) verge 3 m up the road (frame right from the south shoulder), mark = the road middle
    t.c('HL_START = %s; HL_MARK = %s' % (at('gate', 3.0, -2.0), at('gate')))
    hen(t, 'HL_START', (g['hdg'] + 180) % 360)
    t.wait(1)
    # camera: CO-4-like, static on the south shoulder, the hen small in the road (35 mm, 0.39)
    t.c('private ["_e"]; _e = [[%g, %g], %g, -7, 7] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 1.2]; HL_CAM camSetTarget [HL_MARK select 0, HL_MARK select 1, 0.3]; HL_CAM camSetFov 0.39; HL_CAM camCommit 0' % (g['pos'][0], g['pos'][1], g['hdg']))
    t.c('HW_ON = true; [hen, "%sapi", %s] exec "hen_watch.sqs"' % (TAGP[0], q(['hen_body', 'hen_head', 'hen_foot_l', 'hen_foot_r'])))
    L.settle(t)
    # 18 s clip: the whole order runs in hen_coldopen.sqs on sim time while the recorder takes every frame
    t.c('HL_ARMF = triFrameCount; HL_ARMED = true; [hen, HL_START, HL_MARK, %g, "L"] exec "hen_coldopen.sqs"; hlRec = triRecord ["hen_api_coldopen.raw", %d, 0]; logInfo format ["HEN rec %%1 armed %%2 time %%3", hlRec, HL_ARMF, time]' % (g['hdg'], 18 * 30 + 15))
    t.a('triRecordState')
    t.c('logInfo format ["HEN rec done %1 frame %2", triRecordState, triFrameCount]')
    t.c('HL_T0 = time')
    t.a('triSimUntil { HCO_DONE || (time > HL_T0 + 40) }')
    t.c('HW_ON = false')
    # stills of the order again, sequenced by statements this time: arrival low (CO-2b), look, peck
    t.c('[hen, HL_START, ((HL_MARK select 0) - (HL_START select 0)) atan2 ((HL_MARK select 1) - (HL_START select 1))] call udHenPlace; [hen, HL_MARK] call udHenWalkTo; HL_T0 = time')
    t.a('triSimUntil { (hen call udHenArrived) || (time > HL_T0 + 30) }')
    t.c('logInfo format ["HEN api2 arrived %1 ok %2 miss %3", time, hen call udHenArrived, [(getPos hen) select 0, (getPos hen) select 1, 0] distance [HL_MARK select 0, HL_MARK select 1, 0]]')
    still(t, 'hen', 'api_arrived_co2b', 2.5, g['hdg'] + 180, 0.25, 0.2, settle=True)
    t.c('[hen, "L"] call udHenLook')
    t.wait(0.6)
    still(t, 'hen', 'api_look', 1.2, g['hdg'] + 120, 0.25, 0.25)
    t.c('[hen, 2] call udHenPeck')
    t.wait(0.5)
    still(t, 'hen', 'api_peck', 1.4, g['hdg'] + 90, 0.3, 0.15)
    t.wait(2.5)
    t.c('[hen, %g, true] call udHenBolt; HL_T0 = time' % g['hdg'])
    t.wait(0.35)
    still(t, 'hen', 'api_bolt', 4, g['hdg'] + 90, 0.6, 0.2)
    t.c('hen call udHenStop')
    t.a('triAssert [alive hen]')
    L.footer(t)
    return t


def t_cup():
    t = T('cup_hop', 'Canteen cup: 1.1 m on a Fence sandbag wall, 1.5 cm hops for 2 frames on the four thud frames, recorded')
    L.header(t, 'HenLab.Eden', date=L.DUSK)
    ref(t, 'gate')
    g = SPOTS['gate']
    # the sandbag wall across the south half of the road, 2 m up the road from the mark
    t.c('HL_FP = %s; fen = "Fence" createVehicle HL_FP; fen setDir %g; fen setPos [HL_FP select 0, HL_FP select 1, 0]; logInfo format ["HEN fence %%1 asl %%2 type %%3", getPos fen, getPosASL fen, typeOf fen]' % (at('gate', 2.0, 2.5), (g['hdg'] + 90) % 360))
    # the wall's own model origin (createVehicle may shift it; getPos of a turned static is another point): the cup
    # goes over THAT, 1.1 m up (SCENE.md's height; check the cup_on_bags stills for the seat)
    t.c('HL_FP = kjPoint [fen, [0, 0, 0]]; logInfo format ["HEN fence origin %1 getPos %2", HL_FP, getPos fen]')
    t.c('cup = objNull; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 1.1]; logInfo format ["HEN cup placed %1 pos %2 asl %3 gnd %4 road %5 type %6", time, getPos cup, getPosASL cup, [HL_FP select 0, HL_FP select 1] call hlGnd, [HL_FP select 0, HL_FP select 1] call hlRoadZ, typeOf cup]')
    # the top of the sandbags where an object set at [x, y, 0] lands (the wall's roadway, if the model has one),
    # sampled along the wall; the grader compares the cup's height with it
    t.c('private ["_s", "_k", "_q"]; _s = ""; _k = -1; while { _k <= 1 } do { _q = [HL_FP, %g, _k, 0] call hlOff; _s = _s + format ["%%1:%%2:%%3;", _k, ([_q select 0, _q select 1] call hlRoadZ) - ([_q select 0, _q select 1] call hlGnd), [_q select 0, _q select 1] call hlRoadZ]; _k = _k + 0.25 }; logInfo format ["HEN bagtop %%1", _s]' % ((g['hdg'] + 90) % 360))
    t.frames(60)
    t.c('logInfo format ["HEN cup after60 %1 pos %2 asl %3", time, getPos cup, getPosASL cup]')
    # stills: the cup on the bags (float check) and the CO-5 frame
    still(t, 'cup', 'cup_on_bags', 1.2, g['hdg'] + 180, 0.35, 0.0, settle=True, rel=True)
    still(t, 'cup', 'cup_on_bags_level', 0.5, g['hdg'] + 150, 0.03, 0.03, rel=True)
    # CO-5: lens 0.55 m from the cup, level with the rim, 113 mm (camSetFov 0.12), B's shoulder side behind
    t.c('private ["_c", "_e"]; _c = getPosASL cup; _e = [[_c select 0, _c select 1], %g, -0.55, 0] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, (_c select 2) - ([_e select 0, _e select 1] call hlGnd) + 0.06]; HL_CAM camSetTarget [_c select 0, _c select 1, (_c select 2) - ([_c select 0, _c select 1] call hlGnd) + 0.04]; HL_CAM camSetFov 0.12; HL_CAM camCommit 0' % ((g['hdg'] + 150) % 360))
    t.a('triClearView')
    t.c('HW_ON = true; [cup, "cup"] exec "hen_objwatch.sqs"; [fen, "fence"] exec "hen_objwatch.sqs"')
    ks = [15 + 30 + f for f in THUD_FRAMES]
    t.c('[cup, %s, 0.015, 2] exec "hen_hop.sqs"' % ('[' + ', '.join(str(k) for k in ks) + ']'))
    L.settle(t)
    n = ks[-1] + 60
    t.c('HL_ARMF = triFrameCount; HL_ARMED = true; hlRec = triRecord ["cup_hop_co5.raw", %d, 0]; logInfo format ["HEN rec %%1 armed %%2 time %%3 thud frames %s", hlRec, HL_ARMF, time]' % (n, ks))
    t.a('triRecordState')
    t.c('logInfo format ["HEN rec done %1 frame %2", triRecordState, triFrameCount]')
    t.frames(10)
    t.c('HW_ON = false; logInfo format ["HEN cup final %1 pos %2 asl %3", time, getPos cup, getPosASL cup]')
    t.a('triAssert [!(isNull cup)]')
    L.footer(t)
    return t


SECTIONS = [('spawn', 't_spawn'), ('clips', 't_clips'), ('flat', 'feet_flat'), ('slope', 'feet_slope'),
            ('bolt', 't_bolt'), ('api', 't_api'), ('cup', 't_cup')]


def t_all():
    """every test in ONE boot (slots are scarce): one header, then each test's body in order, its HF tags
    prefixed '<section>:', with a cleanup between sections; no assert until the very end"""
    t = T('hen_all', 'Hen suite in one boot: spawn, clips, feet flat and slope, bolt, API, cup hop')
    L.header(t, 'HenLab.Eden')
    t.c('hen = objNull; cup = objNull; fen = objNull; HCO_DONE = false; HA_SPAWN = []')
    builders = dict(t_spawn=t_spawn, t_clips=t_clips, t_bolt=t_bolt, t_api=t_api, t_cup=t_cup,
                    feet_flat=lambda: t_feet('flat', 'hen_feet_flat', 'Hen feet flat'),
                    feet_slope=lambda: t_feet('slope', 'hen_feet_slope', 'Hen feet slope'))
    for sec, b in SECTIONS:
        TAGP[0] = sec + ':'
        s = builders[b]()
        TAGP[0] = ''
        body = s.lines[s.body_start:-4]
        t.c('HW_ON = false; HL_ARMED = false; HCO_DONE = false; { if (!(isNull _x)) then { deleteVehicle _x } } forEach [hen, cup, fen]; hen = objNull; cup = objNull; fen = objNull; HL_CAM camSetFov 0.7; HL_CAM camCommit 0')
        t.a('triClearView')
        t.frames(10)
        t.c('setDate [%d, %d, %d, %d, %d]; logInfo format ["HEN section %s %%1 %%2", time, triFrameCount]' % (s.date + (sec,)))
        for ln in body:
            if ln.startswith('triAssert'):
                continue
            t.a(ln)
        if sec == 'spawn':
            t.c('HA_SPAWN = [!(isNull hen), typeOf hen, alive hen, getMove hen, typeOf cup]; logInfo format ["HEN spawncheck %1", HA_SPAWN]')
        t.c('logInfo format ["HEN section_end %s %%1 %%2 hen %%3 alive %%4 move %%5", time, triFrameCount, typeOf hen, alive hen, getMove hen]' % sec)
    t.c('HW_QUIT = true')
    t.c('hlStep = triSetFixedStep 0')
    t.log('END %1', 'time')
    # the only asserts, at the very end
    t.a('triAssert [HA_SPAWN select 0]')
    t.a('triAssertEq [HA_SPAWN select 1, "UDHen"]')
    t.a('triAssert [HA_SPAWN select 2]')
    t.a('triAssertEq [HA_SPAWN select 4, "UDCanteenCup"]')
    t.a('triEndTest')
    return t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--w', type=int, default=1920)
    ap.add_argument('--h', type=int, default=1080)
    ap.add_argument('--stock', action='store_true',
                    help='throwaway smoke copies zz_stock_<name> on HenProbe.Eden with Civilian / Barrel1 stand-ins')
    a = ap.parse_args()
    L.write_missions()
    a_all = t_all()
    L.write(a_all, GEN, timeout=7200, assert_timeout=900, w=a.w, h=a.h)
    if a.stock:
        for t, timeout in ((t_feet('slope', 'hen_feet_slope', 'Hen feet (stock smoke)'), 2400), (t_cup(), 1200)):
            t.name = 'zz_stock_' + t.name
            t.lines = [x.replace('"UDHen"', '"Civilian"').replace('"UDCanteenCup"', '"Barrel1"') for x in t.lines]
            L.write(t, GEN + ' --stock', mission='HenProbe.Eden', timeout=timeout, assert_timeout=600, w=a.w, h=a.h)
        return
    for t, timeout in ((t_spawn(), 900), (t_clips(), 1800), (t_feet('flat', 'hen_feet_flat', 'Hen feet on the flat road: walk and run, every frame'), 1800),
                       (t_feet('slope', 'hen_feet_slope', 'Hen feet on the 14 percent road: walk and run up and down, every frame'), 2400),
                       (t_bolt(), 1200), (t_api(), 1800), (t_cup(), 1200)):
        L.write(t, GEN, timeout=timeout, assert_timeout=600, w=a.w, h=a.h)


if __name__ == '__main__':
    main()
