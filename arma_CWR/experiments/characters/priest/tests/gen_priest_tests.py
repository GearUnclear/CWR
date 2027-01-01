"""Writes the priest tests (experiment, not a regression lane) and the two test missions.

    python gen_priest_tests.py [--w 1920 --h 1080] [--verb play|switch|api] [--blue 19:30] [--mark x,y,hdg]

Tests (each NAME.test.sqf + NAME.test.toml here):
  priest_spawn     UDPriest at the flat spot and at the ST-1 mark: created, alive, typeOf; which memory points exist;
                   settled frames of every point; stills (PriestLab.Eden, needs -Priest)
  priest_moves     A: the chain through playMove (Stand, Raise, Orans, Cry, Orans, Slump, Slumped; Orans, Lower,
                   Stand) with a PF line every frame; B: each state forced (switchMove) with stills from the side and
                   from behind; C: the pbo API (\\udpriest\\priest.sqf) if it defines udPriestPlace (PriestLab.Eden)
  priest_fxangel   stock FXangel on a stock Civilian2, then on a UDPriest, at the flat spot: frames and stills from
                   behind and three-quarter behind, day and blue hour, for the anim lane's FXangel verdict
  priest_review    the review takes at the mark at blue hour, 1920x1080, fixed step 1/30, triRecord, 1x real time:
                   BACK (7 m behind, a little to his left, lens at his chest, 40 deg across) and THREE-QUARTER
                   (5 m, 40 deg off his back on his left); Stand 1.5 s, Raise, Orans, Cry, Orans, Slump, Slumped,
                   16 s after 15 head frames; stills at key phases (PriestLab.Eden)
  zz_priest_probe  stock only (PriestProbe.Eden): kjGround grids and objects at the mark and the flat spot,
                   daylight stills of the mark, the blue-hour sweep (19:00 to 19:55, a stock Civilian2 in FXangel on
                   the mark, the back view), overcast variants, stock FXangel frames on Civilian2, a 2 s recording
  --stock          also writes zz_stock_priest_moves and zz_stock_priest_review: the same with Civilian2 and stock
                   stand-in moves on PriestProbe.Eden, to smoke-test the mechanics before the mount exists
Run: tools\\run-priest.ps1 -Test <name>[,<name>] [-Priest]. Grade: grade_priest_runs.py <run folder>.
Log line formats: priestlib.py.
"""
import argparse

import priestlib as L
from priestlib import SPOTS, T

GEN = 'tests/gen_priest_tests.py'
WATCH_PTS = ['priest_hand_l', 'priest_hand_r', 'priest_head', 'priest_hat_top', 'priest_foot_l', 'priest_foot_r',
             'lruka', 'pruka', 'hlava', 'stopal', 'stopap']
FOV = 0.273      # camSetFov: 40 degrees across at 16:9 (Hor+: tan(half across) = fov * 4/3), 23 degrees up
FOV34 = 0.33     # the three-quarter take: 46 degrees across, the whole figure with raised arms at 6 m
CHEST = 1.35     # lens height over his feet
HEAD = 15        # head frames held on the first pose before a take's clock starts (dropped by review_export.py)
# the review sequence on the take clock (s): SCENE.md / timing.json cries: 0.60-4.34, 5.44-8.44, 9.64-11.98
SEQ = [(1.5, 'PriestRaise'), (5.44, 'PriestCry'), (9.64, 'PriestSlump')]
TAKE_S = 16.0
# after switchMove "PriestPlace" (static stand frame 0) the AI blends him into PriestStand and the next playMove
# starts within a frame (anim lane 11:50); 2 s of stand before the take. (A switchMove straight into the PriestStand
# LOOP held the first playMove up to one 6 s cycle: scratch1, Raise 1.77 s late.)
STAND_CYCLE = 2.0
BLUE_SWEEP = [(19, 0), (19, 10), (19, 15), (19, 20), (19, 25), (19, 30), (19, 35), (19, 40), (19, 45), (19, 50), (19, 55)]


def q(pts):
    return '[' + ', '.join('"%s"' % p for p in pts) + ']'


def ref(t, spot):
    x, y = SPOTS[spot]['pos']
    t.c('PL_REF = [%g, %g, [%g, %g] call plGnd]; logInfo format ["PRIEST ref %s %%1 heading %g", PL_REF]' % (x, y, x, y, spot, SPOTS[spot]['hdg']))


def at(spot, fwd=0.0, right=0.0):
    x, y = SPOTS[spot]['pos']
    return '([[%g, %g], %g, %g, %g] call plOff)' % (x, y, SPOTS[spot]['hdg'], fwd, right)


def unit(t, cls, pos_expr, hdg, var='priest'):
    """spawns and anchors a man. The priest keeps the AI's animation choice on (disableAI "MOVE" only, as
    udPriestPlace does): with "ANIM" off the engine's DisabledPilot only plays the playMove queue and a one-shot
    never hands over to its loop (anim lane, SoldierOldAI.cpp). Stock men get "ANIM" off too so a forced stock
    pose (FXangel) is not replaced by the civilian AI's own stand."""
    anim = '' if cls == 'UDPriest' else ' %s disableAI "ANIM";' % var
    t.c('private ["_g"]; _g = createGroup civilian; %s = objNull; "%s" createUnit [%s, _g, "%s = this", 0.5, "PRIVATE"]' % (var, cls, pos_expr, var))
    t.c('if (!(isNull %s)) then { %s setPos %s; %s setDir %g; %s setCaptive true; %s allowDammage false; %s disableAI "MOVE";%s %s call plAnimLog }; logInfo format ["PRIEST spawn %s %%1 type %%2 alive %%3 move %%4 pos %%5 dir %%6", time, typeOf %s, alive %s, getMove %s, getPosASL %s, getDir %s]'
        % (var, var, pos_expr, var, hdg, var, var, var, anim, var, var, var, var, var, var, var))


def have(t, var='priest'):
    t.c('logInfo format ["PRIEST have %s %%1", [%s, %s] call plHave]' % (var, var, q(L.ALL_PTS)))


def frames(t, var, tag, pts, n, chunk=150):
    """n frames of PF lines, in statements of at most chunk frames"""
    while n > 0:
        k = min(n, chunk)
        t.c('[%s, "%s", %s, %d] call plFrames' % (var, tag, q(pts), k))
        n -= k


def cam(t, var, dist, bearing, eye=CHEST, pitch=-3.0, fov=FOV):
    t.c('PL_EYE = [%s, %g, %g, %g, %g, %g] call plCamOn' % (var, dist, bearing, eye, pitch, fov))


def still(t, var, label, dist, bearing, eye=CHEST, pitch=-3.0, fov=FOV, settle=False, note=''):
    cam(t, var, dist, bearing, eye, pitch, fov)
    if settle:
        L.settle(t, 120)
    t.frames(4)
    t.shot(label, note)


def mv(t, var, verb, state, tag=''):
    """one move through switchMove / playMove, logged"""
    t.c('%s %s "%s"; logInfo format ["PRIEST %s %s %%1 %%2 move %%3 %s", time, triFrameCount, getMove %s]' % (var, verb, state, verb, state, tag, var))


def secs(s):
    return int(round(s * 30))


# ---------------------------------------------------------------------------------------------------------------
def t_spawn(cls='UDPriest'):
    t = T('priest_spawn', 'Priest spawn: UDPriest at the flat spot and at the ST-1 mark; points present; settled frames; stills')
    L.header(t, 'PriestLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    unit(t, cls, at('flat'), h)
    have(t)
    for s in (1, 2, 3):
        t.wait(1)
        t.c('logInfo format ["PRIEST settle%d %%1 move %%2 alive %%3 pos %%4 gnd %%5", time, getMove priest, alive priest, getPosASL priest, PL_REF select 2]' % s)
    frames(t, 'priest', 'spawn_flat', L.ALL_PTS, 60)
    still(t, 'priest', 'spawn_flat_front', 4, h, 1.2, -6, settle=True)
    still(t, 'priest', 'spawn_flat_side', 4, h + 90, 1.2, -6)
    still(t, 'priest', 'spawn_flat_back', 4, h + 180, 1.2, -6)
    still(t, 'priest', 'spawn_flat_34back', 4, h + 220, 1.2, -6)
    still(t, 'priest', 'spawn_flat_feet', 2.2, h + 90, 0.15, 0, note='feet and hem against the ground')
    # a second priest spawned straight onto the mark (sloped lip)
    ref(t, 'mark')
    hm = SPOTS['mark']['hdg']
    unit(t, cls, at('mark'), hm, var='priest2')
    have(t, 'priest2')
    t.wait(3)
    t.c('logInfo format ["PRIEST settle_mark %1 move %2 alive %3 pos %4 gnd %5", time, getMove priest2, alive priest2, getPosASL priest2, PL_REF select 2]')
    frames(t, 'priest2', 'spawn_mark', L.ALL_PTS, 60)
    still(t, 'priest2', 'spawn_mark_back', 7, hm + 192, settle=True)
    still(t, 'priest2', 'spawn_mark_side', 4, hm + 90, 1.0, -6)
    still(t, 'priest2', 'spawn_mark_feet', 2.2, hm + 90, 0.15, 0, note='feet and hem on the slope')
    t.c('logInfo format ["PRIEST final %1 type %2 alive %3 move %4 type2 %5 alive2 %6 move2 %7", time, typeOf priest, alive priest, getMove priest, typeOf priest2, alive priest2, getMove priest2]')
    t.a('triAssert [!(isNull priest)]')
    t.a('triAssertEq [typeOf priest, "%s"]' % cls)
    t.a('triAssert [alive priest]')
    t.a('triAssert [!(isNull priest2)]')
    t.a('triAssert [alive priest2]')
    L.footer(t)
    return t


def t_moves(cls='UDPriest', states=None):
    """states maps a priest state to the move actually issued (identity for the real test, stock moves for zz_stock)"""
    S = states or dict({s: s for s in L.STATES}, PriestPlace='PriestPlace', PriestOransIn='PriestOransIn')
    t = T('priest_moves', 'Priest moves: the playMove chain with per-frame points, each state forced with stills, the pbo API')
    L.header(t, 'PriestLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    unit(t, cls, at('flat'), h)
    have(t)
    t.wait(2)
    P = L.ALL_PTS
    # ---- A: the chain
    t.log('part A chain %1', 'time')
    mv(t, 'priest', 'switchMove', S['PriestPlace'], 'A')
    frames(t, 'priest', 'A_PriestStand', P, secs(2 * L.LENGTH['PriestStand'] + 0.5))
    mv(t, 'priest', 'playMove', S['PriestRaise'], 'A')
    frames(t, 'priest', 'A_PriestRaise', P, secs(L.LENGTH['PriestRaise'] + 1.5))
    frames(t, 'priest', 'A_PriestOrans', P, secs(2 * L.LENGTH['PriestOrans'] + 0.5))
    mv(t, 'priest', 'playMove', S['PriestCry'], 'A')
    frames(t, 'priest', 'A_PriestCry', P, secs(L.LENGTH['PriestCry'] + 1.5))
    frames(t, 'priest', 'A_PriestOrans2', P, secs(2.0))
    mv(t, 'priest', 'playMove', S['PriestSlump'], 'A')
    frames(t, 'priest', 'A_PriestSlump', P, secs(L.LENGTH['PriestSlump'] + 1.5))
    frames(t, 'priest', 'A_PriestSlumped', P, secs(2 * L.LENGTH['PriestSlumped'] + 0.5))
    mv(t, 'priest', 'switchMove', S['PriestOransIn'], 'A')
    frames(t, 'priest', 'A_PriestOrans3', P, secs(1.0))
    mv(t, 'priest', 'playMove', S['PriestLower'], 'A')
    # a playMove out of a loop can wait up to the loop's cycle (5 s orans) before it starts: log long enough
    frames(t, 'priest', 'A_PriestLower', P, secs(L.LENGTH['PriestOrans'] + L.LENGTH['PriestLower'] + 1.0))
    frames(t, 'priest', 'A_PriestStand2', P, secs(3.0))
    # ---- B: each state forced, stills (the anim lane's pose check)
    t.log('part B forced %1', 'time')
    for st in L.STATES:
        t.c('priest setPos %s; priest setDir %g' % (at('flat'), h))
        mv(t, 'priest', 'switchMove', S[st], 'B')
        frames(t, 'priest', 'B_' + st, P, 20)
        still(t, 'priest', 'pose_%s_side' % st, 4.5, h + 90, 1.2, -4)
        still(t, 'priest', 'pose_%s_back' % st, 4.5, h + 180, 1.3, -4)
        still(t, 'priest', 'pose_%s_34back' % st, 4.5, h + 220, 1.3, -4)
        frames(t, 'priest', 'B_' + st, P, 40 if st not in L.CONNECT else 40 + secs(L.LENGTH[st]))
    # ---- C: the pbo API, if the pbo defines it
    t.log('part C api %1', 'time')
    t.c('call compile loadFile "\\udpriest\\priest.sqf"; PL_API = !(isNil "udPriestPlace"); logInfo format ["PRIEST api defined place %1 raise %2 cry %3 slump %4 lower %5", !(isNil "udPriestPlace"), !(isNil "udPriestRaise"), !(isNil "udPriestCry"), !(isNil "udPriestSlump"), !(isNil "udPriestLower")]')
    t.c('if (PL_API) then { PL_R = [priest, %s, %g] call udPriestPlace; logInfo format ["PRIEST api place %%1 %%2 ret %%3 move %%4 pos %%5 dir %%6", time, triFrameCount, PL_R, getMove priest, getPosASL priest, getDir priest] }' % (at('flat'), h))
    frames(t, 'priest', 'C_place', P, secs(1.5))
    for fn, n in (('udPriestRaise', 4.5), ('udPriestCry', 4.5), ('udPriestSlump', 5.0), ('udPriestLower', 4.0)):
        t.c('if (PL_API) then { PL_R = priest call %s; logInfo format ["PRIEST api %s %%1 %%2 ret %%3 move %%4", time, triFrameCount, PL_R, getMove priest] }' % (fn, fn))
        frames(t, 'priest', 'C_' + fn, P, secs(n))
    t.c('logInfo format ["PRIEST final %1 type %2 alive %3 move %4", time, typeOf priest, alive priest, getMove priest]')
    t.a('triAssert [alive priest]')
    L.footer(t)
    return t


def t_fxangel():
    t = T('priest_fxangel', 'Priest FXangel: the stock FXangel on a stock Civilian2 and on a UDPriest, frames and stills from behind')
    L.header(t, 'PriestLab.Eden')
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    for cls, var in (('Civilian2', 'civ'), ('UDPriest', 'priest')):
        unit(t, cls, at('flat'), h, var=var)
        have(t, var)
        t.wait(1.5)
        mv(t, var, 'switchMove', 'Civil', 'ref')
        frames(t, var, 'fx_%s_stand' % cls, L.ALL_PTS, 20)
        mv(t, var, 'switchMove', 'FXangel', 'fx')
        frames(t, var, 'fx_%s_FXangel' % cls, L.ALL_PTS, 45)
        still(t, var, 'fx_%s_back_day' % cls, 6, h + 180, CHEST, -3, settle=True)
        still(t, var, 'fx_%s_34back_day' % cls, 5, h + 220, CHEST, -3)
        still(t, var, 'fx_%s_side_day' % cls, 5, h + 90, 1.2, -4)
        still(t, var, 'fx_%s_front_day' % cls, 5, h, 1.2, -4)
        mv(t, var, 'switchMove', 'FXangel2', 'fx2')
        frames(t, var, 'fx_%s_FXangel2' % cls, L.ALL_PTS, 30)
        still(t, var, 'fx_%s_FXangel2_back_day' % cls, 6, h + 180, CHEST, -3)
        still(t, var, 'fx_%s_FXangel2_34back_day' % cls, 5, h + 220, CHEST, -3)
        mv(t, var, 'switchMove', 'FXangel', 'fx')
        t.c('setDate [%d, %d, %d, %d, %d]' % L.BLUE)
        still(t, var, 'fx_%s_back_blue' % cls, 6, h + 180, CHEST, -3, settle=True)
        still(t, var, 'fx_%s_34back_blue' % cls, 5, h + 220, CHEST, -3)
        t.c('setDate [%d, %d, %d, %d, %d]' % L.DAY)
        t.c('logInfo format ["PRIEST fx_done %s %%1 type %%2 alive %%3 move %%4", time, typeOf %s, alive %s, getMove %s]' % (cls, var, var, var))
        t.c('deleteVehicle %s' % var)
        t.frames(10)
    L.footer(t)
    return t


def take(t, var, label, dist, bearing, pitch, fov=FOV, states=None):
    S = states or dict({s: s for s in L.STATES}, PriestPlace='PriestPlace')
    t.c('%s setPos %s; %s setDir %g; %s switchMove "%s"' % (var, at('mark'), var, SPOTS['mark']['hdg'], var, S['PriestPlace']))
    # proven (scratch1): the first playMove after a switchMove into a loop waits for that loop's first cycle to end
    # (PriestStand 6 s), later ones start at once; so the stand runs one whole cycle before the take
    t.wait(STAND_CYCLE)
    cam(t, var, dist, bearing, CHEST, pitch, fov)
    t.a('triClearView')
    t.c('PW_ON = true; PW_QUIT = false; [%s, "%s", %s] exec "priest_watch.sqs"' % (var, label, q(WATCH_PTS)))
    seq = '[' + ', '.join('[%d, "%s"]' % (HEAD + secs(s), S[m]) for s, m in SEQ) + ']'
    t.c('PL_ARMED = false; PL_SEQDONE = false; [%s, %s] exec "priest_seq.sqs"' % (var, seq))
    t.c('plPz = triPauseGame; plSet = triSettleScene [300, 30, 2]; plSS = triSceneStats; plPz = triUnpauseGame; logInfo format ["PRIEST settle take %%1 %%2 %%3", "%s", plSet, plSS]' % label)
    n = HEAD + secs(TAKE_S)
    t.c('PL_ARMF = triFrameCount; PL_ARMED = true; plRec = triRecord ["%s.raw", %d, 0]; logInfo format ["PRIEST rec %s %%1 armed %%2 time %%3 daytime %%4 overcast %%5 vd %%6 head %d seq %s", plRec, PL_ARMF, time, daytime, PL_OC, PL_VD]' % (label, n, label, HEAD, seq.replace('"', "'")))
    t.a('triRecordState')
    t.c('PW_ON = false; PW_QUIT = true; logInfo format ["PRIEST rec done %s %%1 frame %%2 seqdone %%3 move %%4", triRecordState, triFrameCount - PL_ARMF, PL_SEQDONE, getMove %s]' % (label, var))
    t.frames(5)


def phase_stills(t, var, prefix, dist, bearing, pitch, states=None, fov=None):
    """the key phases as lossless stills: stand, mid raise, orans, cry peak, orans after, slumped"""
    S = states or dict({s: s for s in L.STATES}, PriestPlace='PriestPlace')
    t.c('%s setPos %s; %s setDir %g; %s switchMove "%s"' % (var, at('mark'), var, SPOTS['mark']['hdg'], var, S['PriestPlace']))
    cam(t, var, dist, bearing, CHEST, pitch, fov or FOV)
    L.settle(t, 120)
    t.wait(STAND_CYCLE)
    t.shot('%s_1_stand' % prefix)
    t.c('[%s, "%s"] call PL_DO' % (var, S['PriestRaise']))
    t.wait(1.5)
    t.shot('%s_2_raise_mid' % prefix)
    t.wait(2.5)
    t.shot('%s_3_orans' % prefix)
    t.c('[%s, "%s"] call PL_DO' % (var, S['PriestCry']))
    t.wait(1.3)
    t.shot('%s_4_cry_peak' % prefix)
    t.wait(2.5)
    t.shot('%s_5_orans_after' % prefix)
    t.c('[%s, "%s"] call PL_DO' % (var, S['PriestSlump']))
    t.wait(1.6)
    t.shot('%s_6_slump_mid' % prefix)
    t.wait(3.0)
    t.shot('%s_7_slumped' % prefix)


def t_review(cls='UDPriest', states=None, verb='play', name='priest_review'):
    t = T(name, 'Priest review: BACK and THREE-QUARTER takes at the mark at blue hour, 1x, 1920x1080, fixed step, plus phase stills')
    L.header(t, 'PriestLab.Eden', date=L.BLUE, view=3500)
    ref(t, 'mark')
    hm = SPOTS['mark']['hdg']
    unit(t, cls, at('mark'), hm)
    have(t)
    if verb == 'switch':
        t.c('PL_DO = { (_this select 0) switchMove (_this select 1) }')
    elif verb == 'api':
        t.c('call compile loadFile "\\udpriest\\priest.sqf"; if (!(isNil "udPriestCry")) then { PL_DO = { private ["_m"]; _m = _this select 1; if (_m == "PriestRaise") then { (_this select 0) call udPriestRaise }; if (_m == "PriestCry") then { (_this select 0) call udPriestCry }; if (_m == "PriestSlump") then { (_this select 0) call udPriestSlump } } }; logInfo format ["PRIEST verb api defined %1", !(isNil "udPriestCry")]')
    t.c('logInfo format ["PRIEST review verb %s daytime %%1 overcast %%2 vd %%3", daytime, PL_OC, PL_VD]' % verb)
    t.wait(2)
    # BACK: 7 m behind, 12 degrees to his left of straight behind, lens at his chest, 3 degrees down
    take(t, 'priest', 'priest_review_back', 7.0, hm + 180 + 12, -3.0, states=states)
    # THREE-QUARTER: 6 m, 40 degrees off his back on his left (the camera looks SSW, toward the afterglow side),
    # camSetFov 0.33 (46 degrees across): at 5 m and 0.273 the stock smoke cut him at the knees
    take(t, 'priest', 'priest_review_34', 6.0, hm + 180 + 40, -4.0, fov=FOV34, states=states)
    phase_stills(t, 'priest', 'rv_back', 7.0, hm + 180 + 12, -3.0, states)
    phase_stills(t, 'priest', 'rv_34', 6.0, hm + 180 + 40, -4.0, states, fov=FOV34)
    # the orans from behind at other times around the pick, for the light choice
    for hh, mi in L.TIME_COMPARE:
        t.c('setDate [1985, 6, 16, %d, %d]; priest switchMove "%s"' % (hh, mi, (states or {}).get('PriestOrans', 'PriestOrans')))
        still(t, 'priest', 'rv_time_%02d%02d_back_orans' % (hh, mi), 7.0, hm + 192, settle=True, note='time compare')
    # the same two frames in daylight, for the model read (not part of the take)
    t.c('setDate [%d, %d, %d, %d, %d]' % L.DAY)
    t.c('priest switchMove "%s"' % (states or {}).get('PriestOrans', 'PriestOrans'))
    still(t, 'priest', 'rv_day_back_orans', 7.0, hm + 192, settle=True)
    still(t, 'priest', 'rv_day_34_orans', 6.0, hm + 220, CHEST, -4, fov=FOV34)
    t.c('logInfo format ["PRIEST final %1 type %2 alive %3 move %4", time, typeOf priest, alive priest, getMove priest]')
    t.a('triAssert [alive priest]')
    L.footer(t)
    return t


def t_probe():
    t = T('zz_priest_probe', 'Priest probe (stock): the mark and flat spot measured, the blue-hour sweep, stock FXangel, a short recording')
    L.header(t, 'PriestProbe.Eden', view=3500)
    ref(t, 'mark')
    mx, my = SPOTS['mark']['pos']
    hm = SPOTS['mark']['hdg']
    fx, fy = SPOTS['flat']['pos']
    # ---- terrain and objects
    t.c('["mark", %g, %g, 2.5, 41, 37] call plGrid' % (mx - 50, my - 45))
    t.c('["flat", %g, %g, 1, 21, 21] call plGrid' % (fx - 10, fy - 10))
    t.c('["tower", %g, %g, 5, 9, 9] call plGrid' % (L.TOWER[0] - 20, L.TOWER[1] - 20))
    t.c('["mark", [%g, %g], 60] call plNear' % (mx, my))
    t.c('["front", %s, 70] call plNear' % at('mark', 90))
    t.c('["flat", [%g, %g], 30] call plNear' % (fx, fy))
    t.c('["tower", [%g, %g], 8] call plNear' % L.TOWER)
    # ---- a stock man on the mark in FXangel (the fallback figure and the light sweep's subject)
    unit(t, 'Civilian2', at('mark'), hm, var='man')
    have(t, 'man')
    t.wait(2)
    t.c('logInfo format ["PRIEST man_on_mark %1 pos %2 gnd %3 dir %4 move %5", time, getPosASL man, [(getPosASL man) select 0, (getPosASL man) select 1] call plGnd, getDir man, getMove man]')
    frames(t, 'man', 'probe_mark_civil', L.ALL_PTS, 15)
    mv(t, 'man', 'switchMove', 'FXangel', 'probe')
    frames(t, 'man', 'probe_mark_FXangel', L.ALL_PTS, 30)
    # daylight look at the mark: back, three-quarter, from in front looking back at him (tower behind), his own
    # eye looking out (what is in front of him), overhead
    still(t, 'man', 'mark_day_back', 7, hm + 192, settle=True)
    still(t, 'man', 'mark_day_34', 5, hm + 220, CHEST, -2)
    still(t, 'man', 'mark_day_front', 12, hm, 1.6, 1)
    still(t, 'man', 'mark_day_side', 12, hm + 90, 1.6, -2)
    t.c('[man, 0.3, %g, 1.7, -4, 0.75] call plCamOn' % (hm + 180))
    t.frames(4)
    t.shot('mark_day_his_view', 'from his eye looking out, wide')
    t.c('[man, 2, %g, 40, -80, 0.75] call plCamOn' % (hm + 180))
    t.frames(4)
    t.shot('mark_day_overhead', 'about 40 m over him, north up roughly')
    t.c('[man, 60, %g, 25, -12, 0.5] call plCamOn' % (hm + 180))
    t.frames(4)
    t.shot('mark_day_high_back', 'crane end-ish, 60 m back 25 m up')
    # ---- the blue-hour sweep: the back view at each time
    for hh, mm in BLUE_SWEEP:
        t.c('setDate [1985, 6, 16, %d, %d]' % (hh, mm))
        cam(t, 'man', 7, hm + 192, CHEST, -3)
        L.settle(t, 120)
        t.frames(4)
        t.shot('blue_%02d%02d_back' % (hh, mm), 'overcast %g' % L.OVERCAST)
        if (hh, mm) in ((19, 20), (19, 30), (19, 40)):
            cam(t, 'man', 5, hm + 220, CHEST, -2)
            t.frames(4)
            t.shot('blue_%02d%02d_34' % (hh, mm), 'overcast %g' % L.OVERCAST)
    for oc in (0.0, 0.4):
        t.c('setDate [1985, 6, 16, 19, 30]; 0 setOvercast %g; PL_OC = %g' % (oc, oc))
        cam(t, 'man', 7, hm + 192, CHEST, -3)
        L.settle(t, 120)
        t.frames(4)
        t.shot('blue_1930_back_oc%02d' % int(oc * 10), 'overcast %g' % oc)
    t.c('0 setOvercast %g; PL_OC = %g' % (L.OVERCAST, L.OVERCAST))
    # ---- a short recording (the launcher's encode path) at 19:30
    t.c('setDate [1985, 6, 16, 19, 30]')
    cam(t, 'man', 7, hm + 192, CHEST, -3)
    t.a('triClearView')
    L.settle(t, 120)
    t.c('PL_ARMF = triFrameCount; plRec = triRecord ["zz_probe_rec.raw", 60, 0]; logInfo format ["PRIEST rec zz_probe_rec %1 armed %2", plRec, PL_ARMF]')
    t.a('triRecordState')
    t.c('logInfo format ["PRIEST rec done zz_probe_rec %1", triRecordState]')
    t.c('deleteVehicle man')
    # ---- stock FXangel on Civilian2 at the flat spot, daylight (numbers for the anim lane)
    t.c('setDate [%d, %d, %d, %d, %d]' % L.DAY)
    ref(t, 'flat')
    h = SPOTS['flat']['hdg']
    unit(t, 'Civilian2', at('flat'), h, var='civ')
    t.wait(1.5)
    for st in ('Civil', 'FXangel', 'FXangel2'):
        mv(t, 'civ', 'switchMove', st, 'flat')
        frames(t, 'civ', 'probe_flat_' + st, L.ALL_PTS, 30)
        still(t, 'civ', 'flat_%s_back' % st, 6, h + 180, CHEST, -3, settle=(st == 'Civil'))
        still(t, 'civ', 'flat_%s_34back' % st, 5, h + 220, CHEST, -3)
    t.a('triAssert [alive civ]')
    L.footer(t)
    return t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--w', type=int, default=1920)
    ap.add_argument('--h', type=int, default=1080)
    ap.add_argument('--verb', default='play', choices=['play', 'switch', 'api'])
    ap.add_argument('--blue', help='HH:MM for the review takes (default priestlib.BLUE)')
    ap.add_argument('--mark', help='x,y,hdg of the mark (default priestlib.SPOTS)')
    ap.add_argument('--stock', action='store_true')
    a = ap.parse_args()
    if a.blue:
        hh, mm = a.blue.split(':')
        L.BLUE = (1985, 6, 16, int(hh), int(mm))
    if a.mark:
        x, y, hd = (float(v) for v in a.mark.split(','))
        SPOTS['mark'] = dict(pos=(x, y), hdg=hd)
    L.write_missions()
    for t, timeout in ((t_spawn(), 900), (t_moves(), 2400), (t_fxangel(), 1200), (t_review(verb=a.verb), 2400)):
        L.write(t, GEN, timeout=timeout, w=a.w, h=a.h)
    L.write(t_probe(), GEN, mission='PriestProbe.Eden', timeout=2400, w=a.w, h=a.h)
    if a.stock:
        sm = L.STOCK_MOVES
        t = t_moves('Civilian2', sm)
        t.name = 'zz_stock_priest_moves'
        t.lines = [x.replace('call compile loadFile "\\udpriest\\priest.sqf"; ', '') for x in t.lines]
        L.write(t, GEN + ' --stock', mission='PriestProbe.Eden', timeout=2400, w=a.w, h=a.h)
        t = t_review('Civilian2', sm, 'play', 'zz_stock_priest_review')
        t.lines = [x.replace('priest_review_back', 'zz_stock_review_back').replace('priest_review_34', 'zz_stock_review_34') for x in t.lines]
        L.write(t, GEN + ' --stock', mission='PriestProbe.Eden', timeout=2400, w=a.w, h=a.h)


if __name__ == '__main__':
    main()
