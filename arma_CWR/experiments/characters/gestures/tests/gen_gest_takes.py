"""udgest: the in-game checks and the 1x review takes for the cold-open soldier gestures.

    python gen_gest_takes.py [mech] [review] [--tag r1]      (default: both in one take)

One take on the cold-open set (a copy of the everon crew's EvCold.Cain with "udgest" in addOns[], Kolgujev M1 SE
gate, dusk 19:28, the crew's film lights). Part 1, mechanics: four test men 15 m off the set (A with the rifle
slung, B seated through udGestPlace, C seated the crew's way: EffectStandSitDownVer2 + disableAI ANIM, D a
standing rifleman) play every gesture with one GF line per frame (kjPoint feet, hands, head; getMove) and GA
lines on AnimChanged; tests\\grade_gest.py grades them. Part 2, review: the cold-open beat performed by sA and sB
with the gestures on the crew's timeline, recorded at 1x (60 fps) 1920 x 1080 from three cameras.
Staging copied from production\\scenes\\everon\\gen_coldopen_dusk.py (read only there)."""
import math
import os
import sys

sys.path.insert(0, r'D:\Arma_CWA\tmp\trailer-bonfire\production\kit')
import promolib60 as P  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
MISSION = os.path.normpath(os.path.join(HERE, '..', 'mission', 'GestCold.Cain'))
TAKES = os.path.join(HERE, 'takes')
HEN_MOD = 'D:/Arma_CWA_worktrees/kaiju-notes/hen/mount/@udhen'
GEST_MOD = 'D:/Arma_CWA_worktrees/kaiju-notes/soldier-gestures/mount/@udgest'
K = 305.0
HOUR, MIN = 19, 28
C = (7582.0, 4692.0)
RIMK = 3800
KEYC = 'overcast'

args = [a for a in sys.argv[1:] if not a.startswith('--')]
TAG = 'r1'
if '--tag' in sys.argv:
    TAG = sys.argv[sys.argv.index('--tag') + 1]
    args = [a for a in args if a != TAG]
DO_MECH = not args or 'mech' in args
DO_REVIEW = not args or 'review' in args


def v(b, d):
    a = math.radians(b)
    return (d * math.sin(a), d * math.cos(a))


def at(fk, fs, base=C):
    a = v(K, fk); b = v(K + 90, fs)
    return [round(base[0] + a[0] + b[0], 2), round(base[1] + a[1] + b[1], 2)]


def brg(p, q):
    return math.degrees(math.atan2(q[0] - p[0], q[1] - p[1])) % 360


def eye(base, fk, fs, h):
    p = at(fk, fs, base)
    return [p[0], p[1], h]


PA = at(2.0, -2.0)
PB = at(-0.6, -0.45)
PW = at(-0.6, 2.0)
PH = at(-3.4, -0.4)
PH_IN = at(-3.45, -0.9)
ADIR = (K + 165) % 360
BDIR = (K + 270) % 360
BHEAD = 0.85
FAR = at(-40, 2)
FAR2 = at(-25, -6)
BOOTS = at(-0.6, -1.4)
BOOTS2 = at(-0.6, -1.0)
GLOW = [7222.0, 4830.0]
GATE_IN = at(12.0, 0.2)

name = 'gest_' + TAG + ('' if (DO_MECH and DO_REVIEW) else ('_mech' if DO_MECH else '_review'))
t = P.T(name, 'udgest soldier gestures: in-game checks and 1x review on the cold-open set (fl-rwdi)')
P.header(t, HOUR, MIN, overcast=0.15, fog=0.03, seed=47, player_pos=[7520, 4840, 0], view=4000)
t.a('call compile preprocessFile "film_lights.sqf"')
t.c('logInfo format ["filmLightVersion %1", filmLightVersion]')
t.c('prLift = triSetLighting "exposure=1.15"; logInfo format ["PROMO lift %1", prLift]')
t.c('gmTrafficTune ["maxCiv", 0]; gmTrafficTune ["maxPatrols", 0]; gmTrafficTune ["maxConvoys", 0]; gmTrafficTune ["maxParked", 0]')
t.a('call compile preprocessFile "ev_sc01.sqf"')
t.a('call compile preprocessFile "gest_lib.sqf"')
t.c('call compile loadFile "\\udgest\\gest.sqf"; logInfo format ["UDGEST api %1 map %2", UDGEST_VERSION, count UDGEST_MAP]')
t.c('resistance setFriend [east, 1]; east setFriend [resistance, 1]; civilian setFriend [east, 1]; east setFriend [civilian, 1]')
t.c('[] call evClear; CO_GEN = 0')
t.c('_n = 0; { _x setFlagTexture ""; _n = _n + 1 } forEach (nearestObjects [[7450, 4800, 0], ["FlagCarrier"], 1500]); logInfo format ["PROMO flags blanked %1", _n]')
t.c('UDH_READY = false; [] exec "\\udhen\\init.sqs"')
t.a('triSimUntil { UDH_READY }')

# ---------------------------------------------------------------------------------------------------------------
# part 1: mechanics
if DO_MECH:
    MA, MB, MC, MD = at(-14, 6), at(-14, 9.5), at(-14, 13), at(-14, 16.5)
    t.c('logInfo "GEST part mech"')
    for nm, cls, pos, d in (('tA', 'SoldierEB', MA, ADIR), ('tB', 'SoldierEMG', MB, BDIR), ('tC', 'SoldierEMG', MC, BDIR), ('tD', 'SoldierEB', MD, ADIR)):
        t.c('%s = [east, "%s", [%g, %g, 0], %g] call evMan; logInfo format ["GEST spawned %s %%1 %%2", %s, getMove %s]' % (nm, cls, pos[0], pos[1], d, nm, nm, nm))
        # no setCaptive (a captive counts as a civilian and civclear.sqs deletes him) and no AnimChanged handler
        # (on fl-rwdi an AnimChanged handler that logs hangs the take: proven twice by gest_probe)
        t.c('(group %s) setBehaviour "SAFE"; %s disableAI "MOVE"; %s allowDammage false' % (nm, nm, nm))
    t.a('triSimFrames 60')
    t.c('removeAllWeapons tB; removeAllWeapons tC; [tA, [%g, %g, 0], %g, "stand"] call udGestPlace; [tB, [%g, %g, 0], %g, "sit"] call udGestPlace; '
        '[tD, [%g, %g, 0], %g, "stand"] call udGestPlace; tC switchMove "EffectStandSitDownVer2"; tC disableAI "ANIM"'
        % (MA[0], MA[1], ADIR, MB[0], MB[1], BDIR, MD[0], MD[1], ADIR))
    t.c('logInfo format ["GEST have A %1", [tA, GL_PTS] call glHave]; logInfo format ["GEST have B %1", [tB, GL_PTS] call glHave]')
    U = '[[tA, tB, tC, tD], ["%s_A", "%s_B", "%s_C", "%s_D"], %d] call glFrames'
    t.c(U % ('m0', 'm0', 'm0', 'm0', 120))
    t.c('[tA, "A_point_yell"] call udGestPlay; [tB, "B_deadpan"] call udGestPlay; [tC, "B_deadpan"] call udGestPlay; logInfo "GEST step 1"')
    t.c(U % ('m1', 'm1', 'm1', 'm1', 240))
    t.c('[tA, "A_point"] call udGestPlay; [tB, "B_flick"] call udGestPlay; [tC, "B_flick"] call udGestPlay; logInfo "GEST step 2"')
    t.c(U % ('m2', 'm2', 'm2', 'm2', 528))
    t.c('[tA, "A_point_sink"] call udGestPlay; logInfo "GEST step 3"')
    t.c(U % ('m3', 'm3', 'm3', 'm3', 180))
    t.c('[tA, "A_startle"] call udGestPlay; [tD, "B_startle"] call udGestPlay; [tB, "B_startle_sit"] call udGestPlay; [tC, "B_startle_sit"] call udGestPlay; logInfo "GEST step 4"')
    t.c(U % ('m4', 'm4', 'm4', 'm4', 33))
    RA, RD = at(-40, 6), at(-40, 16.5)
    t.c('tA enableAI "MOVE"; tA stop false; kjSteer [tA, [%g, %g, 0], "fast", 1.5, 1]; (group tD) setBehaviour "AWARE"; tD enableAI "MOVE"; tD stop false; kjSteer [tD, [%g, %g, 0], "fast", 1.5, 1]; logInfo "GEST step 5 run A D"'
        % (RA[0], RA[1], RD[0], RD[1]))
    t.c(U % ('m5', 'm5', 'm5', 'm5', 100))
    RB, RC = at(-40, 9.5), at(-40, 13)
    t.c('tB enableAI "MOVE"; tB stop false; kjSteer [tB, [%g, %g, 0], "fast", 1.5, 1]; tC enableAI "MOVE"; tC stop false; kjSteer [tC, [%g, %g, 0], "fast", 1.5, 1]; logInfo "GEST step 6 run B C"'
        % (RB[0], RB[1], RC[0], RC[1]))
    t.c(U % ('m6', 'm6', 'm6', 'm6', 150))
    t.c('{ kjSteerStop _x; deleteVehicle _x } forEach [tA, tB, tC, tD]; logInfo "GEST mech done"')
    t.a('triSimFrames 30')

# ---------------------------------------------------------------------------------------------------------------
# part 2: the review performance
if DO_REVIEW:
    t.c('fenB = "Fence" createVehicle [%g, %g, 0]; fenB setDir %g; fenB setPos [%g, %g, 0]' % (PW[0], PW[1], (K + 90) % 360, PW[0], PW[1]))
    t.c('HL_FP = kjPoint [fenB, [0, 0, 0]]; cup = "UDCanteenCup" createVehicle HL_FP; cup setDir 30; cup setPos [HL_FP select 0, HL_FP select 1, 0.95]; CUP0 = getPosASL cup')
    t.c('sA = [east, "SoldierEB", [%g, %g, 0], %g] call evMan; sB = [east, "SoldierEMG", [%g, %g, 0], %g] call evMan; '
        '{ (group _x) setBehaviour "SAFE"; _x disableAI "MOVE"; _x allowDammage false } forEach [sA, sB]; sB setUnitPos "UP"'
        % (PA[0], PA[1], ADIR, PB[0], PB[1], BDIR))
    t.a('triSimFrames 60')
    t.c('removeAllWeapons sB; [sB, [%g, %g, 0], %g, "sit"] call udGestPlace' % (PB[0], PB[1], BDIR))
    t.a('triSimFrames 120')
    t.c('logInfo format ["PROMO sB move %1", getMove sB]')
    t.c('coMark = [[%g, %g, 0]] call flMark' % C)
    t.c('createCenter civilian; private ["_g"]; _g = createGroup civilian; hen = objNull; "UDHen" createUnit [[%g, %g, 0], _g, "hen = this", 0.5, "PRIVATE"]; hen setCaptive true; CC_KEEP set [count CC_KEEP, hen]' % tuple(PH_IN))

    RESET = ('kjSteerStop sA; kjSteerStop sB; [sA, [%g, %g, 0], %g, "stand"] call udGestPlace; sA setMimic "Normal"; sA doWatch [%g, %g, 1.6]; '
             '[sB, [%g, %g, 0], %g, "sit"] call udGestPlace; sB setMimic "Normal"; sB doWatch [%g, %g, 0]; '
             'hen switchMove ""; [hen, [%g, %g, 0], %g] call udHenPlace; cup setPosASL CUP0'
             % (PA[0], PA[1], ADIR, PH[0], PH[1], PB[0], PB[1], BDIR, BOOTS[0], BOOTS[1], PH_IN[0], PH_IN[1], brg(PH_IN, PH)))
    LA_RUN = [at(4.0, -0.6), GATE_IN, at(30, -1.0)]
    LB_RUN = [at(3.5, 0.9), GATE_IN, at(28, 0.6)]
    TL = [
        (0.6, '[hen, [%g, %g, 0]] call udHenWalkTo' % tuple(PH)),
        (0.8, 'sB doWatch [%g, %g, 0]' % tuple(BOOTS2)),
        (1.9, '[hen, "R"] call udHenLook'),
        (1.9, 'logInfo format ["GEST dir A %1 B %2 hen %3", getDir sA, getDir sB, getPos hen]'),
        (1.97, '[sA, "A_point"] call udGestPlay'),
        (2.3, 'sA setMimic "Smile"'),
        (2.42, 'sA say "co_a_jockey"'),
        (3.42, '[hen, 2] call udHenPeck'),
        (4.2, '[sB, "B_deadpan"] call udGestPlay'),
        (4.9, '[hen, 1] call udHenPeck'),
        (5.05, 'sB say "co_b_shutup"'),
        (6.0, '[hen, 2] call udHenPeck'),
        (6.35, 'sA setMimic "Normal"; sA doWatch [%g, %g, 0.8]; [sA, "A_point_sink"] call udGestPlay' % tuple(PB)),
        (7.4, '[] exec "cup_hop.sqs"'),
        (7.5, '[hen, %g] call udHenBolt' % ((K + 150) % 360)),
        (7.6, 'sB doWatch [%g, %g, 1.0]' % tuple(at(-6, 1.0))),
        (9.0, '[] exec "cup_hop.sqs"'),
        (10.1, '[] exec "cup_hop.sqs"'),
        (10.15, 'sA setMimic "Surprised"; sA doWatch [%g, %g, 8]' % tuple(GLOW)),
        (10.55, 'sB setMimic "Surprised"; sB doWatch [%g, %g, 8]' % tuple(GLOW)),
        (10.9, '[] exec "cup_hop.sqs"'),
        (11.5, '[sA, "A_startle"] call udGestPlay'),
        (11.52, 'sA say "co_a_scream"'),
        (11.58, '[sB, "B_startle_sit"] call udGestPlay'),
        (11.7, 'sB say "co_b_yelp"'),
        (12.4, 'sB say "co_b_go"'),
    ]
    PRE_RUN = ('[sA, 0.2, %s, "fast", 1.0, "SAFE"] exec "go.sqs"; [sB, 2.6, %s, "fast", 0.92, "SAFE"] exec "go.sqs"'
               % (P.q([[p[0], p[1], 0] for p in LA_RUN]), P.q([[p[0], p[1], 0] for p in LB_RUN])))

    def tlq(s0, extra=()):
        tl = [(tt, c) for tt, c in TL + list(extra) if tt >= s0 or (('doWatch' in c or 'setMimic' in c) and 'udGest' not in c)]
        tl.sort(key=lambda x: x[0])
        return P.q([[tt, '"' + code.replace('"', '""') + '"'] for tt, code in tl])

    def RIM(s, stops, aimh, side=1, kd=2.5, col=RIMK):
        return '[%s, PC_CAM, %g, %s, [%d, false, %g, false, %g]] call flRim' % (s, stops, col if isinstance(col, int) else '"%s"' % col, side, kd, aimh)

    def KICK(s, stops, aimh, side=1, kd=2.2, col=RIMK):
        return '[%s, PC_CAM, %g, %s, [%d, false, %g, false, %g]] call flKicker' % (s, stops, col if isinstance(col, int) else '"%s"' % col, side, kd, aimh)

    def SKEY(s, stops, aimh, side=1, ang=65, d=2.4, up=0.5, cone=26, col=KEYC):
        return ('_w = [[(getPos %s select 0), (getPos %s select 1), 0], ([getPos %s, getPos PC_CAM] call flAz) + %g, %g, %g] call flPlace; '
                '[%s, _w, %g, "%s", %g, 0.8, 0.5, false, false, %g, 1.25] call flSpot'
                % (s, s, s, side * ang, d, aimh + up, s, stops, col, cone, aimh))

    def lights(*parts):
        return '[] call flClear; ' + '; '.join(parts) + '; logInfo format ["PROMO fl count %1 meter %2 err %3", filmLightCount, filmLightMeter, filmLightError]'

    LA = [SKEY('sA', -1.5, 1.55, 1), RIM('sA', 0.5, 1.55, 1), KICK('sA', -0.5, 1.55, 1)]
    LB = [SKEY('sB', -1.5, BHEAD, -1, d=2.0, up=0.4), RIM('sB', 0.5, BHEAD, -1, kd=2.0), KICK('sB', -0.5, BHEAD, -1, kd=1.8)]
    LA3 = [SKEY('sA', -1.0, 1.55, 1, ang=55), RIM('sA', 0.5, 1.55, 1), KICK('sA', 0, 1.55, 1)]

    # (clip, video in, video out, camera, lights, extra timeline, settle-after video second)
    # A near profile from his right (75 deg off his facing), chest high: the arm crosses the frame under his face
    A3Q_E = [PA[0] + v(ADIR + 75, 3.3)[0], PA[1] + v(ADIR + 75, 3.3)[1], 1.2]
    # the two-shot from A's right side: A's point in profile in front, B seated beyond him
    MID = [(PA[0] + PB[0]) / 2, (PA[1] + PB[1]) / 2]
    TWO_E = [MID[0] + v(ADIR + 80, 5.5)[0], MID[1] + v(ADIR + 80, 5.5)[1], 1.15]
    # (clip, video in, video out, camera, lights, settle-after video second)
    CLIPS = [
        ('GEST__%s_a3q' % TAG, 1.5, 6.6, dict(e0=A3Q_E, e1=[A3Q_E[0], A3Q_E[1], 1.22], g0=[PA[0] + v(ADIR, 0.5)[0], PA[1] + v(ADIR, 0.5)[1], 1.35], mm=35), LA3, 9.3),
        # the two-shot (the crew's CO-4 camera): B's deadpan large in front, A beyond (his point aims near this lens)
        ('GEST__%s_two' % TAG, 1.5, 9.3, dict(e0=eye(C, -3.3, -1.55, 0.9), e1=eye(C, -3.3, -1.65, 0.9), g0=eye(C, 1.6, -1.2, 1.15), mm=24), LA + LB, None),
        # the startle (the crew's CO-4 camera): B jolts in front, A flinches and steps back behind him, both run
        ('GEST__%s_start' % TAG, 10.0, 14.8, dict(e0=eye(C, -3.3, -1.55, 0.9), e1=eye(C, -3.3, -1.6, 0.9), g0=eye(C, 1.6, -1.2, 1.15), mm=24), LA + LB, None),
    ]
    for clip, s0, s1, cm, L, settle_to in CLIPS:
        t.c(RESET)
        if s0 < 7.5:
            t.c('[hen, [%g, %g, 0], %g] call udHenPlace' % (PH_IN[0], PH_IN[1], brg(PH_IN, PH)) if s0 < 0.6 else
                '[hen, [%g, %g, 0], %g] call udHenPlace' % (PH[0], PH[1], (K + 180 - 30) % 360))
        else:
            t.c('hen setPos [%g, %g, 0]' % tuple(at(-40, 40)))
        t.a('triSimFrames 150')
        P.cam(t, 'lerp', e0=cm['e0'], e1=cm.get('e1', cm['e0']), g0=cm['g0'], fov0=P.fov(cm['mm']))
        t.a('triSimFrames 4')
        t.c(lights(*L))
        extra = [(11.6, PRE_RUN)] if s1 > 11.6 else []
        pre = 'CO_GEN = CO_GEN + 1; CO_OFF = %g; CO_T0 = time + PC_HEAD; %s exec "co_tl.sqs"' % (s0, tlq(s0, extra))
        P.record(t, clip, round(s1 - s0, 2), pre=pre, note='gestures %s video %.2f to %.2f' % (clip, s0, s1), gate=dict(x='any'))
        t.c('logInfo format ["GEST after %s A %%1 B %%2", getMove sA, getMove sB]' % clip)
        if settle_to:
            # let the performance run on past the arm sink so the next reset starts from the plain stand
            t.c('CO_SET = CO_T0 + %g' % (settle_to - s0))
            t.a('triSimUntil { time > CO_SET }')
            t.c('CO_GEN = CO_GEN + 1; logInfo format ["GEST settled A %1 B %2", getMove sA, getMove sB]')
        else:
            # stop this clip's timeline now: left running, its later events (the startles) fire into the next reset
            t.c('CO_GEN = CO_GEN + 1')

P.footer(t)
out = P.write(t, TAKES, mission=MISSION, mods=['@kj_dedushka;' + HEN_MOD + ';' + GEST_MOD], w=1920, h=1080)
print(out)
