"""Throwaway engine probes for the hen build (stock units only; the hen does not exist yet).

    python gen_hen_probes.py            writes zz_probe_engine.test.sqf/.toml (HenProbe.Eden) and the missions
    python gen_hen_probes.py --clean    deletes the zz_* files again

Run: tools\\run-hen.ps1 -Test zz_probe_engine -RelativeMission (the relative mission path proves how tri resolves
it). The answers are HP / HF / HH lines in game_stdout.log; read_probes.py summarises them. Findings go to
kaiju-notes\\hen\\infra\\NOTES.md. Never land the zz_* files.
"""
import glob
import os
import sys

import henlib as L
from henlib import SPOTS, T

HERE = L.HERE
STOCK_PTS = ['pilot', 'zamerny', 'stopaL', 'stopaP', 'lfoot_none']
EXTRA_SCOUT = {
    # offline second choices (scout_roads.py), for the record
    'slope_b': dict(pos=(5213.6, 4022.8), hdg=69.4),
    'flat_b': dict(pos=(5157.3, 4011.0), hdg=83.7),
}


def ref(t, spot):
    x, y = SPOTS[spot]['pos']
    t.c('HL_REF = [%g, %g, [%g, %g] call hlGnd]; logInfo format ["HP ref %s %%1", HL_REF]' % (x, y, x, y, spot))


def scout(t, name, pos, hdg):
    x, y = pos
    t.c('logInfo format ["HP near %s %%1", [[%g, %g], 6] call hlNear]' % (name, x, y))
    t.c('private ["_s"]; _s = ""; { _s = _s + format ["%%1@%%2@%%3;", _x, getDir _x, (getPos _x) distance [%g, %g, 0]] } forEach (nearestObjects [[%g, %g, 0], [], 15]); logInfo format ["HP near15 %s %%1", _s]' % (x, y, x, y, name))
    t.c('logInfo format ["HP roads %s %%1", [%g, %g, 0] nearestRoads 30]' % (name, x, y))
    # along-road profile, -8..+8 m, terrain (kjGround) and object-set height (road surface)
    t.c('private ["_s", "_k", "_q"]; _s = ""; _k = -8; while { _k <= 8 } do { _q = [[%g, %g], %g, _k, 0] call hlOff; _s = _s + format ["%%1:%%2:%%3;", _k, [_q select 0, _q select 1] call hlGnd, [_q select 0, _q select 1] call hlRoadZ]; _k = _k + 1 }; logInfo format ["HP prof %s %%1", _s]' % (x, y, hdg, name))
    t.c('private ["_s", "_k", "_q"]; _s = ""; _k = -4; while { _k <= 4 } do { _q = [[%g, %g], %g, 0, _k] call hlOff; _s = _s + format ["%%1:%%2:%%3;", _k, [_q select 0, _q select 1] call hlGnd, [_q select 0, _q select 1] call hlRoadZ]; _k = _k + 1 }; logInfo format ["HP cross %s %%1", _s]' % (x, y, hdg, name))


def unit(t, var, pos, hdg):
    t.c('private ["_g"]; _g = createGroup civilian; "Civilian" createUnit [[%g, %g, 0], _g, "%s = this", 0.5, "PRIVATE"]' % (pos[0], pos[1], var))
    t.c('%s setPos [%g, %g, 0]; %s setDir %g; %s setCaptive true; %s allowDammage false; %s call hlAnimLog' % (var, pos[0], pos[1], var, hdg, var, var, var))


def sample(t, var, tag, n, every):
    t.c('private ["_n", "_p"]; _n = 0; while { _n < %d } do { _p = getPosASL %s; logInfo format ["HP s %s %%1 %%2 %%3 %%4,%%5,%%6 dir %%7 st %%8", time, triFrameCount, getMove %s, (_p select 0) - (HL_REF select 0), (_p select 1) - (HL_REF select 1), (_p select 2) - (HL_REF select 2), getDir %s, kjSteerState %s]; triSimFrames %d; _n = _n + 1 }' % (n, var, tag, var, var, var, every))


def probe_engine():
    t = T('zz_probe_engine', 'Hen infra probe: kjPoint, kjGround, kjSteer, statement frames, static hop, triRecord, scout')
    L.header(t, 'HenProbe.Eden (stock)', date=L.DAY)
    # (4) the lib came in through call compile preprocessFile in header(); HEN lib line carries HL_VERSION
    # statement gaps: frames between consecutive top-level statements
    t.c('HP_F0 = triFrameCount')
    t.c('HP_F1 = triFrameCount')
    t.c('HP_F2 = triFrameCount')
    t.c('HP_F3 = triFrameCount; HP_T3 = time; triSimFrames 3; logInfo format ["HP stmtgap %1 %2 %3 %4 in-statement triSimFrames 3: %5 time %6", HP_F0, HP_F1, HP_F2, HP_F3, triFrameCount - HP_F3, time - HP_T3]')
    # D: scout the spots
    for name, s in list(SPOTS.items()) + list(EXTRA_SCOUT.items()):
        scout(t, name, s['pos'], s['hdg'])
    # (1)(2) kjPoint / kjGround on a stock civilian on the flat road
    fx, fy = SPOTS['flat']['pos']
    fh = SPOTS['flat']['hdg']
    ref(t, 'flat')
    t.c('HP_S0 = [[%g, %g], %g, -6, 0] call hlOff; HP_S1 = [[%g, %g], %g, 8, 0] call hlOff' % (fx, fy, fh, fx, fy, fh))
    t.c('private ["_g"]; _g = createGroup civilian; "Civilian" createUnit [HP_S0, _g, "c1 = this", 0.5, "PRIVATE"]')
    t.c('c1 setPos HP_S0; c1 setDir %g; c1 setCaptive true; c1 allowDammage false; c1 call hlAnimLog' % fh)
    t.frames(45)
    t.c('private ["_p"]; _p = getPosASL c1; logInfo format ["HP kjp pilot %1 zamerny %2 nopoint %3 stopaL %4 stopaP %5 posASL %6 kjGround %7 roadZ %8 getPos %9", kjPoint [c1, "pilot"], kjPoint [c1, "zamerny"], kjPoint [c1, "nopoint"], kjPoint [c1, "stopaL"], kjPoint [c1, "stopaP"], _p, kjGround [_p select 0, _p select 1], [_p select 0, _p select 1] call hlRoadZ, getPos c1]')
    t.c('logInfo format ["HP kjg probes %1 %2 %3 %4", kjGround [5178.5, 4014.0], kjGround [5311.0, 4068.8], kjGround [5300, 4075], kjGround [5305.4, 4065.6]]')
    t.c('logInfo format ["HP kjp offset %1 bad %2 null %3", kjPoint [c1, [0, 0, 1]], kjPoint [c1, 5], kjPoint [objNull, "pilot"]]')
    # idle frames: does the pilot point move (breathing) while standing
    t.c('[c1, "c1idle", %s, 30] call hlFrames' % L_q(STOCK_PTS))
    # (3) steer walk with a per-frame log (in-statement triSimFrames 1 loop)
    t.c('hpOk = kjSteer [c1, HP_S1, "walk", 1, 1]; logInfo format ["HP steer c1 go %1 %2", hpOk, kjSteerState c1]')
    t.c('[c1, "c1walk", %s, 150] call hlFrames' % L_q(STOCK_PTS))
    # the sqs per-frame logger, 30 frames, for comparison
    t.c('HW_ON = true; [c1, "c1sqs", ["pilot", "stopaL", "stopaP"]] exec "hen_watch.sqs"')
    t.frames(30)
    t.c('HW_ON = false')
    t.c('HL_T0 = time')
    t.a('triSimUntil { ((kjSteerState c1) select 1) || (time > HL_T0 + 15) }')
    t.c('logInfo format ["HP steer c1 arrived %1 state %2 pos %3 to %4", time, kjSteerState c1, getPosASL c1, HP_S1]')
    sample(t, 'c1', 'c1_hold_active', 8, 15)
    t.c('kjSteerStop c1; logInfo format ["HP steer c1 stopped %1 %2", time, kjSteerState c1]')
    sample(t, 'c1', 'c1_after_stop', 16, 15)
    t.c('deleteVehicle c1')
    # (3) variants: one fresh unit each, -5 m to +5 m along the flat street
    t.c('HP_V0 = [[%g, %g], %g, -5, 0] call hlOff; HP_V1 = [[%g, %g], %g, 5, 0] call hlOff' % (fx, fy, fh, fx, fy, fh))
    variants = [
        ('stoponly', None, 'kjSteerStop cv'),
        ('dostop', None, 'kjSteerStop cv; doStop cv'),
        ('stoptrue', None, 'cv stop true; kjSteerStop cv'),
        ('disablemove', 'cv disableAI "MOVE"', 'kjSteerStop cv'),
        ('dostop_first', 'doStop cv', 'kjSteerStop cv'),
        ('stoptrue_first', 'cv stop true', 'kjSteerStop cv'),
        ('keep', None, 'cv setDir (getDir cv)'),
    ]
    for name, before, after in variants:
        t.c('private ["_g"]; _g = createGroup civilian; "Civilian" createUnit [HP_V0, _g, "cv = this", 0.5, "PRIVATE"]')
        t.c('cv setPos HP_V0; cv setDir %g; cv setCaptive true; cv allowDammage false' % fh)
        t.frames(30)
        if before:
            t.c(before)
            t.frames(30)
        t.c('hpOk = kjSteer [cv, HP_V1, "walk", 1, 1]; HL_T0 = time; logInfo format ["HP var %s go %%1 %%2 move %%3", hpOk, kjSteerState cv, getMove cv]' % name)
        sample(t, 'cv', name + '_walk', 4, 15)
        t.a('triSimUntil { ((kjSteerState cv) select 1) || (time > HL_T0 + 14) }')
        t.c('private ["_p"]; _p = getPosASL cv; logInfo format ["HP var %s arrived %%1 st %%2 at %%3 target %%4 miss %%5", time - HL_T0, kjSteerState cv, _p, HP_V1, [_p select 0, _p select 1, 0] distance [HP_V1 select 0, HP_V1 select 1, 0]]' % name)
        t.c(after)
        sample(t, 'cv', name + '_after', 16, 15)
        t.c('deleteVehicle cv')
        t.frames(5)
    # run gaits: speeds of "slow" and "fast" (rate 1) on the flat street
    for gait in ('slow', 'fast'):
        t.c('private ["_g"]; _g = createGroup civilian; "Civilian" createUnit [HP_V0, _g, "cv = this", 0.5, "PRIVATE"]')
        t.c('cv setPos ([[%g, %g], %g, -12, 0] call hlOff); cv setDir %g; cv setCaptive true; cv allowDammage false' % (fx, fy, fh, fh))
        t.frames(30)
        t.c('kjSteer [cv, ([[%g, %g], %g, 14, 0] call hlOff), "%s", 1, 1]' % (fx, fy, fh, gait))
        sample(t, 'cv', 'gait_' + gait, 16, 5)
        t.c('deleteVehicle cv')
    # (5) a stock Fence (NonStrategic) at 1.1 m, and frame-exact 2-frame hops
    t.c('HP_FP = [[%g, %g], %g, 20, 4] call hlOff' % (fx, fy, fh))
    t.c('f1 = "Fence" createVehicle HP_FP; f1 setDir %g; f1 setPos [HP_FP select 0, HP_FP select 1, 1.1]; logInfo format ["HP fence placed %%1 asl %%2 gnd %%3 road %%4 type %%5 sim %%6", getPos f1, getPosASL f1, [HP_FP select 0, HP_FP select 1] call hlGnd, [HP_FP select 0, HP_FP select 1] call hlRoadZ, typeOf f1, f1]' % fh)
    t.frames(90)
    t.c('logInfo format ["HP fence after90 %1 asl %2", getPos f1, getPosASL f1]')
    t.c('private ["_p", "_a", "_b", "_c", "_d", "_e", "_f"]; _p = getPos f1; _a = [triFrameCount, time, getPosASL f1]; f1 setPos [_p select 0, _p select 1, 1.115]; _b = [triFrameCount, time, getPosASL f1]; triSimFrames 1; _c = [triFrameCount, time, getPosASL f1]; triSimFrames 1; _d = [triFrameCount, time, getPosASL f1]; f1 setPos _p; _e = [triFrameCount, time, getPosASL f1]; triSimFrames 1; _f = [triFrameCount, time, getPosASL f1]; logInfo format ["HP hop setPos %1 | %2 | %3 | %4 | %5 | %6", _a, _b, _c, _d, _e, _f]')
    t.c('private ["_p", "_a", "_b", "_c", "_d"]; _p = getPosASL f1; _a = [triFrameCount, getPosASL f1]; f1 setPosASL [_p select 0, _p select 1, (_p select 2) + 0.015]; triSimFrames 2; _b = [triFrameCount, getPosASL f1]; f1 setPosASL _p; _c = [triFrameCount, getPosASL f1]; triSimFrames 30; _d = [triFrameCount, getPosASL f1]; logInfo format ["HP hop setPosASL %1 | %2 | %3 | %4", _a, _b, _c, _d]')
    # (6) a 3 s triRecord clip at 1920x1080: a civilian walks past the fence, the fence hops 10 cm for 2 frames at
    # armed frames 45 and 75 (hen_hop.sqs); the encoded clip shows which video frames carry the hop
    t.c('private ["_g"]; _g = createGroup civilian; "Civilian" createUnit [HP_V0, _g, "c7 = this", 0.5, "PRIVATE"]')
    t.c('c7 setPos ([[%g, %g], %g, 12, 1] call hlOff); c7 setDir %g; c7 setCaptive true; c7 allowDammage false' % (fx, fy, fh, fh))
    t.c('private ["_e"]; _e = [[%g, %g], %g, 20, -6] call hlOff; HL_CAM camSetPos [_e select 0, _e select 1, 1.6]; HL_CAM camSetTarget [HP_FP select 0, HP_FP select 1, 0.8]; HL_CAM camSetFov 0.7; HL_CAM camCommit 0' % (fx, fy, fh))
    t.c('[f1, [45, 75], 0.10, 2] exec "hen_hop.sqs"')
    t.frames(10)
    L.settle(t)
    t.c('HL_ARMF = triFrameCount; HL_ARMED = true; kjSteer [c7, ([[%g, %g], %g, 28, 1] call hlOff), "walk", 1, 1]; hlRec = triRecord ["zz_clip.raw", 105, 0]; logInfo format ["HP rec %%1 armed frame %%2 time %%3", hlRec, HL_ARMF, time]' % (fx, fy, fh))
    t.a('triRecordState')
    t.c('logInfo format ["HP rec done %1 frame %2", triRecordState, triFrameCount]')
    # D(3): the cold-open mark at dusk (19:40, sun 4 degrees under), two stills
    gx, gy = SPOTS['gate']['pos']
    t.c('setDate [%d, %d, %d, %d, %d]' % L.DUSK)
    t.c('HP_G = [%g, %g]; HP_GZ = HP_G call hlGnd' % (gx, gy))
    # south shoulder, looking NNW across the road at the mark (CO-1 side)
    t.c('private ["_e"]; _e = [HP_G, %g, -14, 10] call hlOff; HP_V = [[_e select 0, _e select 1, ([_e select 0, _e select 1] call hlGnd) + 1.2], [HP_G select 0, HP_G select 1, HP_GZ + 1.0]] call hlView' % SPOTS['gate']['hdg'])
    t.a('triSetView HP_V')
    L.settle(t)
    t.a('triSetView HP_V')
    t.frames(6)
    t.shot('scout_gate_dusk_wide')
    # CO-2b: lens 0.25 m above the road, 2.5 m from the mark, looking up the road
    t.c('private ["_e"]; _e = [HP_G, %g, -2.5, 0] call hlOff; HP_V = [[_e select 0, _e select 1, ([_e select 0, _e select 1] call hlGnd) + 0.25], [HP_G select 0, HP_G select 1, HP_GZ + 0.2]] call hlView' % SPOTS['gate']['hdg'])
    t.a('triSetView HP_V')
    L.settle(t)
    t.a('triSetView HP_V')
    t.frames(6)
    t.shot('scout_gate_dusk_low')
    L.footer(t)
    return t


def L_q(pts):
    return '[' + ', '.join('"%s"' % p for p in pts) + ']'


def main():
    if '--clean' in sys.argv:
        for f in glob.glob(os.path.join(HERE, 'zz_*.test.*')):
            os.remove(f)
            print('deleted', f)
        return
    L.write_missions()
    t = probe_engine()
    L.write(t, 'tests/gen_hen_probes.py', mission='HenProbe.Eden', timeout=1500, assert_timeout=400)


if __name__ == '__main__':
    main()
