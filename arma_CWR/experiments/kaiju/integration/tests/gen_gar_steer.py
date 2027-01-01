"""Writes gar_steer.test.sqf + .toml (the brain walks, steers, stops and turns Garagon; his footfalls).

    python gen_gar_steer.py

A tri test is a flat list of steps (one screenshot per top-level statement), so the frame and the
per-frame tremor blocks are written out here. Edit this, not the .sqf.

Fix round 2 (2026-11-26): the old-way walk (round 1's record, runs gsteer4/gsteer5) is gone; the walk now
runs at the v2 clip's dusk (10 June 1985, 18:25 to 18:30) past a camera of the v2 family (the v2 camera
spot (4940, 4070), eye 2 m, fov 0.75, 100 to 140 m off, a profile walk right to left) so the footfall dust
is judged where it is filmed; the walk's start and stop are logged (planted spells through a change of
move: the anim lane's blends); four turns on the spot are measured (the old turn, the wide turn of one
whole cycle, an angle that is not a whole cycle, and a breath's turn in whole cycles). kj\brain\feet.sqs
KJF_cut cuts the planted spells at the start and end of each turn, so each turn is judged on its own.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))

HEAD = r'''// ============================================================================
//  [garagon] The brain walks, steers, stops and turns Garagon, and his
//  footfalls. WRITTEN BY gen_gar_steer.py: edit that, not this.
//  Fix round 2 (2026-11-26):
//    the walk: from a stand, south down the open slope north of Morton to a
//      goal 14 degrees off his heading (the wide-stance steer, a slide budget
//      for each planted foot), at the v2 clip's dusk past a still camera of
//      the v2 family (eye 2 m, fov 0.75, 100 to 140 m off, profile, right to
//      left). Frames after two footfalls judge the dust burst (it must read
//      at his scale and be gone before the next footfall). The start and the
//      stop are logged: the planted spells through a change of move.
//    four turns on the spot (planted feet read off the pose, each judged on
//    its own: kj\brain\feet.sqs KJF_cut):
//      t1 the OLD turn (the body at the asked rate from the first frame of
//         the clip, the record), 51 degrees;
//      t2 the wide turn (the body at the clip's own rate, ramped with its
//         blend), 51 degrees (one whole cycle);
//      t3 the wide turn, 35 degrees (not a whole cycle: spread over one,
//         the record);
//      t4 a breath's turn, 40 degrees asked (whole cycles: one, 51; the
//         rest is the aim layer's).
//  Soft checks, asserted once at the end (KJS lines). Quiet: nobody fires.
//  Class KJD_class (default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4600, 4300, 0]
setDate [1985, 6, 10, 18, 25]
0 setOvercast 0
0 setFog 0
setViewDistance 2500
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjsCtr = createCenter civilian
kjsGrp = createGroup civilian
kaiju = objNull
kjsAt = [4837.5, 4150, 0]
KJD_class createUnit [kjsAt, kjsGrp, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 181.3; kaiju setPos kjsAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
if (true) then { KJF_on = true; KJF_cut = -1; [kaiju] exec "kj\brain\feet.sqs" }
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJS CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJS ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4940, 4070, 3]
kjCamObj cameraEffect ["internal", "back"]
kjCamObj camSetFov 0.75
kjCamObj camCommit 0
showCinemaBorder false
// [x, y, eye above ground, aim height on him] call kjsView : a still camera there, looking at him
kjsView = { private ["_g"]; KJD_probe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL KJD_probe) select 2) + (_this select 2); [_this select 0, _g, _this select 1, ((getPosASL kaiju) select 0) - (_this select 0), ((getPosASL kaiju) select 2) + (_this select 3) - _g, ((getPosASL kaiju) select 1) - (_this select 1)] }
// the v2 clip's camera spot (4940, 4070), eye 2 m; aimed at his knees so his feet and the dust sit low in the frame
kjsCam = [4940, 4070, 2, 12]
kjsGoal = [(kjsAt select 0) + 105 * (sin 195.3), (kjsAt select 1) + 105 * (cos 195.3), 0]
// the spells between two times: [count, worst fore-foot slide, worst heel slide, worst with a steady heading, spells through a change of move, worst fore foot of those, worst heel of those]
kjsJudge = { private ["_n", "_f", "_h", "_s", "_c", "_w", "_cf", "_ch"]; _n = 0; _f = 0; _h = 0; _s = 0; _c = 0; _cf = 0; _ch = 0; _w = _this; { if (((_x select 1) >= (_w select 0)) && ((_x select 2) <= (_w select 1))) then { if ((count (_x select 6)) == 1) then { _n = _n + 1; if ((_x select 3) > _f) then { _f = _x select 3 }; if ((_x select 4) > _h) then { _h = _x select 4 }; if (((abs (_x select 5)) < 0.3) && ((_x select 3) > _s)) then { _s = _x select 3 } } else { _c = _c + 1; if ((_x select 3) > _cf) then { _cf = _x select 3 }; if ((_x select 4) > _ch) then { _ch = _x select 4 } } } } forEach KJF_spells; [_n, _f, _h, _s, _c, _cf, _ch] }
// the spells that began between two times (KJF_cut cut them at both ends): [count, worst fore foot, worst heel, spells inside the turn clip alone, worst fore foot of those]
kjsIn = { private ["_n", "_f", "_h", "_w", "_ni", "_fi", "_tc", "_sp"]; _n = 0; _f = 0; _h = 0; _ni = 0; _fi = 0; _w = _this; { _sp = _x; if (((_sp select 1) >= ((_w select 0) - 0.01)) && ((_sp select 1) < (_w select 1))) then { _n = _n + 1; if ((_sp select 3) > _f) then { _f = _sp select 3 }; if ((_sp select 4) > _h) then { _h = _sp select 4 }; _tc = true; { if (!(((format ["%1", _x]) == "dedturnl") || ((format ["%1", _x]) == "dedturnr"))) then { _tc = false } } forEach (_sp select 6); if (_tc) then { _ni = _ni + 1; if ((_sp select 3) > _fi) then { _fi = _sp select 3 } } } } forEach KJF_spells; [_n, _f, _h, _ni, _fi] }
// [[seconds, gain], ...] call kjsGainSum : [peak, seconds from the footfall to the peak, last second above a tenth of the peak]
// (only the 2 s after the footfall: a slow game reaches the next footfall, 2.9 s later, inside the 50 frames)
kjsGainSum = { private ["_pk", "_tp", "_end"]; _pk = 0; _tp = -1; _end = -1; { if (((_x select 0) < 2) && ((_x select 1) > _pk)) then { _pk = _x select 1; _tp = _x select 0 } } forEach _this; { if (((_x select 0) < 2) && ((_x select 1) > (0.1 * _pk))) then { _end = _x select 0 } } forEach _this; [_pk, _tp, _end] }
kjsMovesFrom = { private ["_t", "_r"]; _t = _this; _r = []; { if ((_x select 0) >= (_t - 0.01)) then { _r = _r + [[(_x select 0) - _t, _x select 1, _x select 2]] } } forEach KJF_moves; _r }
logInfo format ["KJS start: creature %1, native %2 (version %3), height %4, foot points %5, wide stance %6 (feet %7 m out, %8 of his height), thud %9", typeOf kaiju, KJ_native, KJ_engineVersion, KJ_heightM, KJ_hasFootPoints, KJB_wide, KJB_stanceHalf, KJB_stanceHalf / KJB_H, KJR_thud]
logInfo format ["KJS fix round 2: decide %1 of the cycle before its end, wide turn %2 (%3 deg a cycle in %4 s, blend %5 s), stop clip '%6', hour %7", KJB_decideLeft, KJB_turnMatch, KJB_turnDeg, KJB_turnSecs, 1 / KJB_turnBlend, KJB_mStop, daytime]
[KJB_wide, "data: his stance is wide (the walk puts a foot a quarter of his height out), so the slide-budget steer is his"] call kjChk
[KJR_thud, "data: his footfall is the thud"] call kjChk
[KJB_turnMatch, "data: his turns on the spot follow the turn clip (the wide turn)"] call kjChk
[KJB_decideLeft < 0.3, "data: he decides on another stride late in the cycle"] call kjChk
triSetView (kjsCam call kjsView)
triSimFrames 6
triScreenshot "00_warmup_discard"
triSimFrames 6
triScreenshot "s00_at_the_start"
if (true) then { logInfo format ["KJS camera %1 m from him", [kjsCam, getPos kaiju] call KJB_fnDist] }
'''


def shots(tag, ftvar, offsets):
    out = []
    for o in offsets:
        out.append('triSimUntil { time > %s + %.2f }' % (ftvar, o))
        out.append('triSetView (kjsCam call kjsView)')
        out.append('triSimFrames 1')
        out.append('triScreenshot "%s_at_%.2fs"' % (tag, o))
    return out


def gain_block(var, ftvar, frames):
    """Waits for the next footfall, then reads the tremor the still camera feels frame by frame.
    [garagon round 3, MOTION] the next footfall AFTER this block starts (%sW): with M5's walk a footfall comes
    every 2.4 s, so the one after ftvar + 1 had already landed during the last 'b' shot (ftvar + 2.5 s) and the
    reading began 0.6 s after it, past its 0.45 s jolt (run w-steer1-1130-072838)."""
    out = ['if (true) then { %sW = time }' % var,
           'triSimUntil { (((KJ_footfall select 1) > (%s + 1)) && ((KJ_footfall select 1) > %sW)) || (time > %s + 12) }' % (ftvar, var, ftvar),
           'if (true) then { %sT = KJ_footfall select 1; %s = [] }' % (var, var)]
    for _ in range(frames):
        out.append('triSetView (kjsCam call kjsView)')
        out.append('triSimFrames 1')
        out.append('if (true) then { %s = %s + [[time - %sT, kjShakeGain]] }' % (var, var, var))
    out.append('logInfo format ["KJS tremor %s [seconds after the footfall, gain at the camera]: %%1", %s]' % (var, var))
    return out


def walk(n, what, at, dir0, goal, cam):
    """Walk n from at (heading dir0) to goal, filmed from cam; walk 1 is the v2 line (the dust where the clip
    is shot, its slope logged), walk 2 the flat line north of Morton (the steer and the slides judged)."""
    tag = 'w%d' % n
    lines = ['', '// ---- walk %d: %s ----' % (n, what)]
    lines.append('if (true) then { KJT_skip = true; kjsAt%d = %s; kaiju setPos kjsAt%d; kaiju setDir %s; kjsCam = %s; kjsGoal%d = %s; KJ_brainOrder = ["idle"] }' % (n, at, n, dir0, cam, n, goal))
    lines.append('triSimFrames 60')
    lines.append('triSimUntil { (KJB_mv == "stand") || (time > kjsTW + 20) }' if n > 1 else 'triSimUntil { KJB_mv == "stand" }')
    lines.append('if (true) then { KJT_skip = false }')
    lines.append('triSimFrames 30')
    lines.append('if (true) then { KJB_steerLog = [0, 0, 0, 0]; KJB_wfDown = [false, false]; KJB_wfSpent = [0, 0]; kjsD0 = getDir kaiju; kjsT0 = time; KJF_cut = time; logInfo format ["DEDA %s start %%1, camera %%2 m off", time, [kjsCam, getPos kaiju] call KJB_fnDist]; KJ_brainOrder = ["drawn", kjsGoal%d] }' % (tag, n))
    lines.append('triSimUntil { ((KJ_footfall select 1) > (kjsT0 + 8)) || (time > kjsT0 + 40) }')
    lines.append('if (true) then { kjsFT = KJ_footfall select 1 }')
    lines += shots(tag + 'a', 'kjsFT', [0.1, 0.3, 0.6, 1.0, 1.5, 2.0, 2.5])
    lines.append('triSimUntil { ((KJ_footfall select 1) > (kjsFT + 1)) || (time > kjsFT + 12) }')
    lines.append('if (true) then { kjsFT2 = KJ_footfall select 1 }')
    lines += shots(tag + 'b', 'kjsFT2', [0.1, 0.3, 0.6, 1.0, 1.5, 2.0, 2.5])
    if n == 2:
        lines += gain_block('kjsG2', 'kjsFT2', 50)
    lines.append('triSimUntil { ((KJ_state == "idle") && (KJB_mv == "stand") && (time > kjsT0 + 10)) || (time > kjsT0 + 150) }')
    lines.append('if (true) then { kjsT1 = time; kjsTW = time; KJF_cut = time; logInfo format ["DEDA %s stop %%1", time]; kjsW%d = [kjsT0, kjsT1] call kjsJudge; kjsDir%d = getDir kaiju; kjsEnd%d = [getPos kaiju, kjsGoal%d] call KJB_fnDist }' % (tag, n, n, n, n))
    if n == 2:
        lines.append('if (true) then { kjsGS2 = kjsG2 call kjsGainSum }')
    lines.append('triSetView (kjsCam call kjsView)')
    lines.append('triSimFrames 3')
    lines.append('triScreenshot "%s_end"' % tag)
    lines.append('logInfo format ["KJS walk %d (%s): %%1 s, heading %%2 to %%3, %%4 m from the goal; planted spells %%5, worst fore foot %%6 m, heel %%7 m, worst with a steady heading %%8 m; spells through a stop or start [count, fore foot, heel] %%9", kjsT1 - kjsT0, kjsD0, kjsDir%d, kjsEnd%d, kjsW%d select 0, kjsW%d select 1, kjsW%d select 2, kjsW%d select 3, [kjsW%d select 4, kjsW%d select 5, kjsW%d select 6]]' % ((n, what) + (n,) * 9))
    lines.append('logInfo format ["KJS walk %d steer log [degrees, ticks wanted, ticks held back, largest budget spent on a foot]: %%1", KJB_steerLog]' % n)
    lines.append('kjsS = []')
    lines.append('{ if (((_x select 1) >= kjsT0) && ((_x select 2) <= kjsT1)) then { kjsS = kjsS + [[_x select 0, _x select 1, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells')
    lines.append('logInfo format ["KJS walk %d spells [foot, down, slide, heel, turned, moves]: %%1", kjsS]' % n)
    lines.append('kjsF = []')
    lines.append('{ if (((_x select 1) >= kjsT0) && ((_x select 1) <= kjsT1)) then { kjsF = kjsF + [[_x select 1, _x select 4, _x select 5]] } } forEach KJ_stepLog')
    lines.append('logInfo format ["KJS walk %d footfalls [time, shake, puffs]: %%1", kjsF]' % n)
    lines.append('kjsF%d = [] + kjsF' % n)
    lines.append('kjsSteer%d = [] + KJB_steerLog' % n)
    lines.append('triSimFrames 60')
    return lines


def turn(tag, deg, match, quant, what):
    """A turn on the spot by deg (plus is clockwise), the old way (match false) or the wide turn."""
    lines = ['', '// ---- %s: %s ----' % (tag, what)]
    lines.append('triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 300) }')
    lines.append('triSimFrames 40')
    old = '' if match else 'kjsGT = KJB_gTurn; KJB_gTurn = []; '
    lines.append('if (true) then { %sKJB_turnMatch = %s; kjs%sD0 = getDir kaiju; kjs%sT0 = time; KJF_cut = time; KJB_faceQuant = %s; KJB_face = ((getDir kaiju) + (%s) + 720) mod 360; KJB_faced = false }'
                 % (old, 'true' if match else 'false', tag, tag, 'true' if quant else 'false', deg))
    lines.append('triSimUntil { ((KJB_mv == "settle") && (time > kjs%sT0 + 2)) || (time > kjs%sT0 + 40) }' % (tag, tag))
    lines.append('triSimUntil { (KJB_mv == "stand") || (time > kjs%sT0 + 45) }' % tag)
    lines.append('triSimFrames 30')
    lines.append('if (true) then { kjs%sT1 = time; KJF_cut = time%s }' % (tag, '' if match else '; KJB_gTurn = kjsGT; KJB_turnMatch = true'))
    lines.append('triSimFrames 3')
    lines.append('if (true) then { kjs%sJ = [kjs%sT0, kjs%sT1] call kjsIn; kjs%sGot = [getDir kaiju, kjs%sD0] call KJB_fnAng }' % ((tag,) * 5))
    lines.append('triSetView (kjsCam call kjsView)')
    lines.append('triScreenshot "%s_end"' % tag)
    lines.append('logInfo format ["KJS turn %s (%s): asked %%1 deg, turned %%2 deg in %%3 s; planted spells [count, worst fore foot, worst heel, inside the clip, worst inside]: %%4; moves %%5", %s, kjs%sGot, kjs%sT1 - kjs%sT0, kjs%sJ, kjs%sT0 call kjsMovesFrom]'
                 % (tag, what, deg, tag, tag, tag, tag, tag))
    lines.append('kjsS = []')
    lines.append('{ if (((_x select 1) >= (kjs%sT0 - 0.01)) && ((_x select 1) < kjs%sT1)) then { kjsS = kjsS + [[_x select 0, (_x select 1) - kjs%sT0, (_x select 2) - kjs%sT0, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells' % ((tag,) * 4))
    lines.append('logInfo format ["KJS turn %s spells [foot, down, up (s from the order), slide, heel, turned, moves]: %%1", kjsS]' % tag)
    return lines


TAIL = r'''
if (true) then { KJB_turnMatch = true; KJB_faceQuant = false }
logInfo format ["KJS wide turns [time, asked, turned, cycles, whole cycles]: %1", KJ_brainTurns]
[(kjsW2 select 0) >= 6, "walk 2: at least six planted spells were read"] call kjChk
[(kjsW2 select 1) < 0.25, "walk 2: no planted fore foot slid 0.25 m or more while the brain walked and steered him"] call kjChk
[(kjsW2 select 2) < 0.25, "walk 2: no planted heel slid 0.25 m or more"] call kjChk
[(kjsSteer2 select 0) >= 8, "walk 2: the brain turned him while he walked (8 degrees or more)"] call kjChk
[kjsEnd2 < (1.2 * KJB_stride), "walk 2: he reached the goal (within 1.2 strides)"] call kjChk
[({ (_x select 2) == (KJR_THUD_N + KJR_THUD_UP) } count kjsF2) >= 4, "footfall: each one throws one burst of dust"] call kjChk
[((kjsGS2 select 0) > 0.05) && ((kjsGS2 select 2) >= 0) && (((kjsGS2 select 2) - (kjsGS2 select 1)) < 0.6), "footfall: the camera feels one short jolt (over within 0.6 s of its peak)"] call kjChk
[(abs (kjst2Got - 60)) < 2, "t2: 60 degrees asked, two whole 30 degree steps turned (within 2)"] call kjChk
[((kjst2J select 0) >= 2) && ((kjst2J select 1) < 0.25), "t2: no planted fore foot slid 0.25 m or more in the turn, the blends in and out included"] call kjChk
[(abs (kjst3Got + 45)) < 2, "t3: 45 degrees asked, a 30 and a 15 degree step turned (within 2)"] call kjChk
[((kjst3J select 0) >= 2) && ((kjst3J select 1) < 0.25), "t3: no planted fore foot slid 0.25 m or more in the two-step turn"] call kjChk
[(abs (kjst4Got + 45)) < 2, "t4: a breath turn of 40 degrees asked is 45 in whole steps (the aim layer takes 5)"] call kjChk
[((kjst4J select 0) >= 2) && ((kjst4J select 1) < 0.25), "t4: no planted fore foot slid 0.25 m or more in the breath turn"] call kjChk
logInfo format ["KJS start and stop of the walk [spells through a change of move, worst fore foot, worst heel]: %1 (the record: the anim lane's blends; the brain stops at the end of the cycle)", [kjsW2 select 4, kjsW2 select 5, kjsW2 select 6]]
logInfo format ["KJS turns [turned, [spells, worst fore foot, worst heel, spells inside the turn clip, worst of those]] t1 old, t2 wide whole, t3 wide 35, t4 breath: %1", [[kjst1Got, kjst1J], [kjst2Got, kjst2J], [kjst3Got, kjst3J], [kjst4Got, kjst4J]]]
logInfo format ["KJS end: states %1, moves %2, jumps %3", KJT_states, KJT_moves, KJT_jumps]
logInfo format ["KJS RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJF_on = false; KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
'''


def main():
    lines = [HEAD.rstrip('\n')]
    lines += walk(1, 'the v2 line, down the slope to the plateau, past the v2 camera spot (the dust where it is filmed; the slope logged, not judged)',
                  '[4837.5, 4150, 0]', '181.3', '[(4837.5) + 105 * (sin 195.3), 4150 + 105 * (cos 195.3), 0]', '[4940, 4070, 2, 12]')
    lines += walk(2, 'the flat line north of Morton (the steer and the planted feet judged; the dust from 120 m, eye 6 m)',
                  '[4840, 4062, 0]', '90', '[4840 + 110 * (sin 104), 4062 + 110 * (cos 104), 0]', '[4900, 4172, 6, 12]')
    lines += turn('t1', 60, False, False, 'the OLD turn, 60 degrees at a constant rate over the clip cycles (the record)')
    lines += turn('t2', 60, True, False, 'the anim lane steps, 60 degrees (two 30 degree steps)')
    lines += turn('t3', -45, True, False, 'the anim lane steps, 45 degrees (a 30 and a 15)')
    lines += turn('t4', -40, True, True, 'a breath turn, 40 degrees asked (whole steps: 45)')
    lines += [TAIL]
    with open(os.path.join(HERE, 'gar_steer.test.sqf'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write('\n'.join(lines))
    toml = '''# [garagon] Garagon's brain walks, steers, stops and turns him (planted feet read off the pose) and his thud
# footfalls at the v2 clip's dusk. Written with gen_gar_steer.py. Experiment, kept out of tests/integration.
# Needs the mount tmp/@udgaragon (or -Mount). Quiet: nobody fires.
#   integration/run-kj.ps1 -Name gar_steer -Params garagon
tags = ["kaiju", "experiment", "integration", "garagon"]
binary = "PoseidonGame"
mission = "experiments/kaiju/integration/DedushkaLab.Eden"
timeout = 1500
assert_timeout = 400
extra_args = ["--nosound", "--no-strict", "--width", "1600", "--height", "900", "--mods-dir", "..", "--mod", "@udgaragon"]
'''
    with open(os.path.join(HERE, 'gar_steer.test.toml'), 'w', encoding='utf-8', newline='\n') as fh:
        fh.write(toml)
    print('wrote gar_steer.test.sqf, gar_steer.test.toml')


if __name__ == '__main__':
    main()
