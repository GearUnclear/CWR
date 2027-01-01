// ============================================================================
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

// ---- walk 1: the v2 line, down the slope to the plateau, past the v2 camera spot (the dust where it is filmed; the slope logged, not judged) ----
if (true) then { KJT_skip = true; kjsAt1 = [4837.5, 4150, 0]; kaiju setPos kjsAt1; kaiju setDir 181.3; kjsCam = [4940, 4070, 2, 12]; kjsGoal1 = [(4837.5) + 105 * (sin 195.3), 4150 + 105 * (cos 195.3), 0]; KJ_brainOrder = ["idle"] }
triSimFrames 60
triSimUntil { KJB_mv == "stand" }
if (true) then { KJT_skip = false }
triSimFrames 30
if (true) then { KJB_steerLog = [0, 0, 0, 0]; KJB_wfDown = [false, false]; KJB_wfSpent = [0, 0]; kjsD0 = getDir kaiju; kjsT0 = time; KJF_cut = time; logInfo format ["DEDA w1 start %1, camera %2 m off", time, [kjsCam, getPos kaiju] call KJB_fnDist]; KJ_brainOrder = ["drawn", kjsGoal1] }
triSimUntil { ((KJ_footfall select 1) > (kjsT0 + 8)) || (time > kjsT0 + 40) }
if (true) then { kjsFT = KJ_footfall select 1 }
triSimUntil { time > kjsFT + 0.10 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_0.10s"
triSimUntil { time > kjsFT + 0.30 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_0.30s"
triSimUntil { time > kjsFT + 0.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_0.60s"
triSimUntil { time > kjsFT + 1.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_1.00s"
triSimUntil { time > kjsFT + 1.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_1.50s"
triSimUntil { time > kjsFT + 2.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_2.00s"
triSimUntil { time > kjsFT + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_2.50s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT + 1)) || (time > kjsFT + 12) }
if (true) then { kjsFT2 = KJ_footfall select 1 }
triSimUntil { time > kjsFT2 + 0.10 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_0.10s"
triSimUntil { time > kjsFT2 + 0.30 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_0.30s"
triSimUntil { time > kjsFT2 + 0.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_0.60s"
triSimUntil { time > kjsFT2 + 1.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_1.00s"
triSimUntil { time > kjsFT2 + 1.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_1.50s"
triSimUntil { time > kjsFT2 + 2.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_2.00s"
triSimUntil { time > kjsFT2 + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_2.50s"
triSimUntil { ((KJ_state == "idle") && (KJB_mv == "stand") && (time > kjsT0 + 10)) || (time > kjsT0 + 150) }
if (true) then { kjsT1 = time; kjsTW = time; KJF_cut = time; logInfo format ["DEDA w1 stop %1", time]; kjsW1 = [kjsT0, kjsT1] call kjsJudge; kjsDir1 = getDir kaiju; kjsEnd1 = [getPos kaiju, kjsGoal1] call KJB_fnDist }
triSetView (kjsCam call kjsView)
triSimFrames 3
triScreenshot "w1_end"
logInfo format ["KJS walk 1 (the v2 line, down the slope to the plateau, past the v2 camera spot (the dust where it is filmed; the slope logged, not judged)): %1 s, heading %2 to %3, %4 m from the goal; planted spells %5, worst fore foot %6 m, heel %7 m, worst with a steady heading %8 m; spells through a stop or start [count, fore foot, heel] %9", kjsT1 - kjsT0, kjsD0, kjsDir1, kjsEnd1, kjsW1 select 0, kjsW1 select 1, kjsW1 select 2, kjsW1 select 3, [kjsW1 select 4, kjsW1 select 5, kjsW1 select 6]]
logInfo format ["KJS walk 1 steer log [degrees, ticks wanted, ticks held back, largest budget spent on a foot]: %1", KJB_steerLog]
kjsS = []
{ if (((_x select 1) >= kjsT0) && ((_x select 2) <= kjsT1)) then { kjsS = kjsS + [[_x select 0, _x select 1, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS walk 1 spells [foot, down, slide, heel, turned, moves]: %1", kjsS]
kjsF = []
{ if (((_x select 1) >= kjsT0) && ((_x select 1) <= kjsT1)) then { kjsF = kjsF + [[_x select 1, _x select 4, _x select 5]] } } forEach KJ_stepLog
logInfo format ["KJS walk 1 footfalls [time, shake, puffs]: %1", kjsF]
kjsF1 = [] + kjsF
kjsSteer1 = [] + KJB_steerLog
triSimFrames 60

// ---- walk 2: the flat line north of Morton (the steer and the planted feet judged; the dust from 120 m, eye 6 m) ----
if (true) then { KJT_skip = true; kjsAt2 = [4840, 4062, 0]; kaiju setPos kjsAt2; kaiju setDir 90; kjsCam = [4900, 4172, 6, 12]; kjsGoal2 = [4840 + 110 * (sin 104), 4062 + 110 * (cos 104), 0]; KJ_brainOrder = ["idle"] }
triSimFrames 60
triSimUntil { (KJB_mv == "stand") || (time > kjsTW + 20) }
if (true) then { KJT_skip = false }
triSimFrames 30
if (true) then { KJB_steerLog = [0, 0, 0, 0]; KJB_wfDown = [false, false]; KJB_wfSpent = [0, 0]; kjsD0 = getDir kaiju; kjsT0 = time; KJF_cut = time; logInfo format ["DEDA w2 start %1, camera %2 m off", time, [kjsCam, getPos kaiju] call KJB_fnDist]; KJ_brainOrder = ["drawn", kjsGoal2] }
triSimUntil { ((KJ_footfall select 1) > (kjsT0 + 8)) || (time > kjsT0 + 40) }
if (true) then { kjsFT = KJ_footfall select 1 }
triSimUntil { time > kjsFT + 0.10 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_0.10s"
triSimUntil { time > kjsFT + 0.30 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_0.30s"
triSimUntil { time > kjsFT + 0.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_0.60s"
triSimUntil { time > kjsFT + 1.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_1.00s"
triSimUntil { time > kjsFT + 1.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_1.50s"
triSimUntil { time > kjsFT + 2.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_2.00s"
triSimUntil { time > kjsFT + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_2.50s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT + 1)) || (time > kjsFT + 12) }
if (true) then { kjsFT2 = KJ_footfall select 1 }
triSimUntil { time > kjsFT2 + 0.10 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_0.10s"
triSimUntil { time > kjsFT2 + 0.30 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_0.30s"
triSimUntil { time > kjsFT2 + 0.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_0.60s"
triSimUntil { time > kjsFT2 + 1.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_1.00s"
triSimUntil { time > kjsFT2 + 1.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_1.50s"
triSimUntil { time > kjsFT2 + 2.00 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_2.00s"
triSimUntil { time > kjsFT2 + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_2.50s"
if (true) then { kjsG2W = time }
triSimUntil { (((KJ_footfall select 1) > (kjsFT2 + 1)) && ((KJ_footfall select 1) > kjsG2W)) || (time > kjsFT2 + 12) }
if (true) then { kjsG2T = KJ_footfall select 1; kjsG2 = [] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG2 = kjsG2 + [[time - kjsG2T, kjShakeGain]] }
logInfo format ["KJS tremor kjsG2 [seconds after the footfall, gain at the camera]: %1", kjsG2]
triSimUntil { ((KJ_state == "idle") && (KJB_mv == "stand") && (time > kjsT0 + 10)) || (time > kjsT0 + 150) }
if (true) then { kjsT1 = time; kjsTW = time; KJF_cut = time; logInfo format ["DEDA w2 stop %1", time]; kjsW2 = [kjsT0, kjsT1] call kjsJudge; kjsDir2 = getDir kaiju; kjsEnd2 = [getPos kaiju, kjsGoal2] call KJB_fnDist }
if (true) then { kjsGS2 = kjsG2 call kjsGainSum }
triSetView (kjsCam call kjsView)
triSimFrames 3
triScreenshot "w2_end"
logInfo format ["KJS walk 2 (the flat line north of Morton (the steer and the planted feet judged; the dust from 120 m, eye 6 m)): %1 s, heading %2 to %3, %4 m from the goal; planted spells %5, worst fore foot %6 m, heel %7 m, worst with a steady heading %8 m; spells through a stop or start [count, fore foot, heel] %9", kjsT1 - kjsT0, kjsD0, kjsDir2, kjsEnd2, kjsW2 select 0, kjsW2 select 1, kjsW2 select 2, kjsW2 select 3, [kjsW2 select 4, kjsW2 select 5, kjsW2 select 6]]
logInfo format ["KJS walk 2 steer log [degrees, ticks wanted, ticks held back, largest budget spent on a foot]: %1", KJB_steerLog]
kjsS = []
{ if (((_x select 1) >= kjsT0) && ((_x select 2) <= kjsT1)) then { kjsS = kjsS + [[_x select 0, _x select 1, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS walk 2 spells [foot, down, slide, heel, turned, moves]: %1", kjsS]
kjsF = []
{ if (((_x select 1) >= kjsT0) && ((_x select 1) <= kjsT1)) then { kjsF = kjsF + [[_x select 1, _x select 4, _x select 5]] } } forEach KJ_stepLog
logInfo format ["KJS walk 2 footfalls [time, shake, puffs]: %1", kjsF]
kjsF2 = [] + kjsF
kjsSteer2 = [] + KJB_steerLog
triSimFrames 60

// ---- t1: the OLD turn, 60 degrees at a constant rate over the clip cycles (the record) ----
triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 300) }
triSimFrames 40
if (true) then { kjsGT = KJB_gTurn; KJB_gTurn = []; KJB_turnMatch = false; kjst1D0 = getDir kaiju; kjst1T0 = time; KJF_cut = time; KJB_faceQuant = false; KJB_face = ((getDir kaiju) + (60) + 720) mod 360; KJB_faced = false }
triSimUntil { ((KJB_mv == "settle") && (time > kjst1T0 + 2)) || (time > kjst1T0 + 40) }
triSimUntil { (KJB_mv == "stand") || (time > kjst1T0 + 45) }
triSimFrames 30
if (true) then { kjst1T1 = time; KJF_cut = time; KJB_gTurn = kjsGT; KJB_turnMatch = true }
triSimFrames 3
if (true) then { kjst1J = [kjst1T0, kjst1T1] call kjsIn; kjst1Got = [getDir kaiju, kjst1D0] call KJB_fnAng }
triSetView (kjsCam call kjsView)
triScreenshot "t1_end"
logInfo format ["KJS turn t1 (the OLD turn, 60 degrees at a constant rate over the clip cycles (the record)): asked %1 deg, turned %2 deg in %3 s; planted spells [count, worst fore foot, worst heel, inside the clip, worst inside]: %4; moves %5", 60, kjst1Got, kjst1T1 - kjst1T0, kjst1J, kjst1T0 call kjsMovesFrom]
kjsS = []
{ if (((_x select 1) >= (kjst1T0 - 0.01)) && ((_x select 1) < kjst1T1)) then { kjsS = kjsS + [[_x select 0, (_x select 1) - kjst1T0, (_x select 2) - kjst1T0, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS turn t1 spells [foot, down, up (s from the order), slide, heel, turned, moves]: %1", kjsS]

// ---- t2: the anim lane steps, 60 degrees (two 30 degree steps) ----
triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 300) }
triSimFrames 40
if (true) then { KJB_turnMatch = true; kjst2D0 = getDir kaiju; kjst2T0 = time; KJF_cut = time; KJB_faceQuant = false; KJB_face = ((getDir kaiju) + (60) + 720) mod 360; KJB_faced = false }
triSimUntil { ((KJB_mv == "settle") && (time > kjst2T0 + 2)) || (time > kjst2T0 + 40) }
triSimUntil { (KJB_mv == "stand") || (time > kjst2T0 + 45) }
triSimFrames 30
if (true) then { kjst2T1 = time; KJF_cut = time }
triSimFrames 3
if (true) then { kjst2J = [kjst2T0, kjst2T1] call kjsIn; kjst2Got = [getDir kaiju, kjst2D0] call KJB_fnAng }
triSetView (kjsCam call kjsView)
triScreenshot "t2_end"
logInfo format ["KJS turn t2 (the anim lane steps, 60 degrees (two 30 degree steps)): asked %1 deg, turned %2 deg in %3 s; planted spells [count, worst fore foot, worst heel, inside the clip, worst inside]: %4; moves %5", 60, kjst2Got, kjst2T1 - kjst2T0, kjst2J, kjst2T0 call kjsMovesFrom]
kjsS = []
{ if (((_x select 1) >= (kjst2T0 - 0.01)) && ((_x select 1) < kjst2T1)) then { kjsS = kjsS + [[_x select 0, (_x select 1) - kjst2T0, (_x select 2) - kjst2T0, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS turn t2 spells [foot, down, up (s from the order), slide, heel, turned, moves]: %1", kjsS]

// ---- t3: the anim lane steps, 45 degrees (a 30 and a 15) ----
triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 300) }
triSimFrames 40
if (true) then { KJB_turnMatch = true; kjst3D0 = getDir kaiju; kjst3T0 = time; KJF_cut = time; KJB_faceQuant = false; KJB_face = ((getDir kaiju) + (-45) + 720) mod 360; KJB_faced = false }
triSimUntil { ((KJB_mv == "settle") && (time > kjst3T0 + 2)) || (time > kjst3T0 + 40) }
triSimUntil { (KJB_mv == "stand") || (time > kjst3T0 + 45) }
triSimFrames 30
if (true) then { kjst3T1 = time; KJF_cut = time }
triSimFrames 3
if (true) then { kjst3J = [kjst3T0, kjst3T1] call kjsIn; kjst3Got = [getDir kaiju, kjst3D0] call KJB_fnAng }
triSetView (kjsCam call kjsView)
triScreenshot "t3_end"
logInfo format ["KJS turn t3 (the anim lane steps, 45 degrees (a 30 and a 15)): asked %1 deg, turned %2 deg in %3 s; planted spells [count, worst fore foot, worst heel, inside the clip, worst inside]: %4; moves %5", -45, kjst3Got, kjst3T1 - kjst3T0, kjst3J, kjst3T0 call kjsMovesFrom]
kjsS = []
{ if (((_x select 1) >= (kjst3T0 - 0.01)) && ((_x select 1) < kjst3T1)) then { kjsS = kjsS + [[_x select 0, (_x select 1) - kjst3T0, (_x select 2) - kjst3T0, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS turn t3 spells [foot, down, up (s from the order), slide, heel, turned, moves]: %1", kjsS]

// ---- t4: a breath turn, 40 degrees asked (whole steps: 45) ----
triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 300) }
triSimFrames 40
if (true) then { KJB_turnMatch = true; kjst4D0 = getDir kaiju; kjst4T0 = time; KJF_cut = time; KJB_faceQuant = true; KJB_face = ((getDir kaiju) + (-40) + 720) mod 360; KJB_faced = false }
triSimUntil { ((KJB_mv == "settle") && (time > kjst4T0 + 2)) || (time > kjst4T0 + 40) }
triSimUntil { (KJB_mv == "stand") || (time > kjst4T0 + 45) }
triSimFrames 30
if (true) then { kjst4T1 = time; KJF_cut = time }
triSimFrames 3
if (true) then { kjst4J = [kjst4T0, kjst4T1] call kjsIn; kjst4Got = [getDir kaiju, kjst4D0] call KJB_fnAng }
triSetView (kjsCam call kjsView)
triScreenshot "t4_end"
logInfo format ["KJS turn t4 (a breath turn, 40 degrees asked (whole steps: 45)): asked %1 deg, turned %2 deg in %3 s; planted spells [count, worst fore foot, worst heel, inside the clip, worst inside]: %4; moves %5", -40, kjst4Got, kjst4T1 - kjst4T0, kjst4J, kjst4T0 call kjsMovesFrom]
kjsS = []
{ if (((_x select 1) >= (kjst4T0 - 0.01)) && ((_x select 1) < kjst4T1)) then { kjsS = kjsS + [[_x select 0, (_x select 1) - kjst4T0, (_x select 2) - kjst4T0, _x select 3, _x select 4, _x select 5, _x select 6]] } } forEach KJF_spells
logInfo format ["KJS turn t4 spells [foot, down, up (s from the order), slide, heel, turned, moves]: %1", kjsS]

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
