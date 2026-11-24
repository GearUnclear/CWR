// ============================================================================
//  [garagon] The brain walks and steers Garagon, and his footfalls. WRITTEN BY
//  gen_gar_steer.py: edit that, not this. Two walks from the same spot to the
//  same goal, 14 degrees off his heading, along open ground north of Morton:
//    walk 1, the OLD way (for the record, not judged): the 3 degree a second
//      steer (KJB_wide off) and the rolling dust ring with the long tremor
//      (KJR_thud off);
//    walk 2, the NEW way: the wide-stance steer (a slide budget for each
//      planted foot, kj\brain\init.sqf KJB_fnWideCap) and the thud footfall
//      (one low dust burst and one short jolt, kj\roar\step.sqs).
//  The feet are read off the engine's pose (kj\brain\feet.sqs, GARP lines for
//  the anim lane's walk_feet.py too). A still camera 150 m off, up the slope
//  north of him, takes frames at a footfall and between footfalls, and the
//  tremor the camera feels is read frame by frame after one footfall of each
//  walk. Soft checks, asserted once at the end (KJS lines). Quiet: nobody
//  fires. Class KJD_class (default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4600, 4300, 0]
setDate [1985, 6, 10, 16, 0]
0 setOvercast 0.25
0 setFog 0
setViewDistance 2000
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjsCtr = createCenter civilian
kjsGrp = createGroup civilian
kaiju = objNull
kjsAt = [4840, 4062, 0]
KJD_class createUnit [kjsAt, kjsGrp, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjsAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
if (true) then { KJF_on = true; [kaiju] exec "kj\brain\feet.sqs" }
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJS CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJS ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4900, 4200, 3]
kjCamObj cameraEffect ["internal", "back"]
showCinemaBorder false
// [x, y, eye above ground, aim height on him] call kjsView : a still camera there, looking at him
kjsView = { private ["_g"]; KJD_probe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL KJD_probe) select 2) + (_this select 2); [_this select 0, _g, _this select 1, ((getPosASL kaiju) select 0) - (_this select 0), ((getPosASL kaiju) select 2) + (_this select 3) - _g, ((getPosASL kaiju) select 1) - (_this select 1)] }
kjsCam = [4900, 4172, 18, 10]
kjsGoal = [(kjsAt select 0) + 110 * (sin 104), (kjsAt select 1) + 110 * (cos 104), 0]
// the spells of one walk: [count, worst fore-foot slide, worst heel slide, worst with a steady heading, spells through a change of move]
kjsJudge = { private ["_n", "_f", "_h", "_s", "_c", "_w"]; _n = 0; _f = 0; _h = 0; _s = 0; _c = 0; _w = _this; { if (((_x select 1) >= (_w select 0)) && ((_x select 2) <= (_w select 1))) then { if ((count (_x select 6)) == 1) then { _n = _n + 1; if ((_x select 3) > _f) then { _f = _x select 3 }; if ((_x select 4) > _h) then { _h = _x select 4 }; if (((abs (_x select 5)) < 0.3) && ((_x select 3) > _s)) then { _s = _x select 3 } } else { _c = _c + 1 } } } forEach KJF_spells; [_n, _f, _h, _s, _c] }
// [[seconds, gain], ...] call kjsGainSum : [peak, seconds from the footfall to the peak, last second above a tenth of the peak, number of swings (sign changes of the slope)]
kjsGainSum = { private ["_pk", "_tp", "_end", "_sw", "_l", "_d", "_ld"]; _pk = 0; _tp = -1; _end = -1; _sw = 0; _l = -1; _ld = 0; { if ((_x select 1) > _pk) then { _pk = _x select 1; _tp = _x select 0 } } forEach _this; { if ((_x select 1) > (0.1 * _pk)) then { _end = _x select 0 } } forEach _this; [_pk, _tp, _end] }
logInfo format ["KJS start: creature %1, native %2 (version %3), height %4, foot points %5, wide stance %6 (feet %7 m out, %8 of his height), thud %9", typeOf kaiju, KJ_native, KJ_engineVersion, KJ_heightM, KJ_hasFootPoints, KJB_wide, KJB_stanceHalf, KJB_stanceHalf / KJB_H, KJR_thud]
[KJB_wide, "data: his stance is wide (the walk puts a foot a quarter of his height out), so the slide-budget steer is his"] call kjChk
[KJR_thud, "data: his footfall is the thud"] call kjChk
triSetView (kjsCam call kjsView)
triSimFrames 6
triScreenshot "00_warmup_discard"
triSimFrames 6
triScreenshot "s00_at_the_start"
if (true) then { logInfo format ["KJS camera %1 m from him", [kjsCam, getPos kaiju] call KJB_fnDist] }

// ---- walk 1: the OLD way (3 degrees a second, dust ring, long tremor): the record to compare ----
if (true) then { KJB_wide = false; KJR_thud = false; KJB_steerLog = [0, 0, 0, 0]; KJB_wfDown = [false, false]; KJB_wfSpent = [0, 0]; kjsD0 = getDir kaiju; kjsT0 = time; logInfo format ["DEDA walk start %1", time]; KJ_brainOrder = ["drawn", kjsGoal] }
triSimUntil { ((KJ_footfall select 1) > (kjsT0 + 8)) || (time > kjsT0 + 40) }
if (true) then { kjsFT = KJ_footfall select 1 }
triSimUntil { time > kjsFT + 0.15 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_0.15s"
triSimUntil { time > kjsFT + 0.80 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_0.80s"
triSimUntil { time > kjsFT + 1.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_1.60s"
triSimUntil { time > kjsFT + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1a_at_2.50s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT + 1)) || (time > kjsFT + 12) }
if (true) then { kjsFT2 = KJ_footfall select 1 }
triSimUntil { time > kjsFT2 + 0.15 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_0.15s"
triSimUntil { time > kjsFT2 + 1.20 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_1.20s"
triSimUntil { time > kjsFT2 + 2.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w1b_at_2.60s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT2 + 1)) || (time > kjsFT2 + 12) }
if (true) then { kjsG1T = KJ_footfall select 1; kjsG1 = [] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
triSetView (kjsCam call kjsView)
triSimFrames 1
if (true) then { kjsG1 = kjsG1 + [[time - kjsG1T, kjShakeGain]] }
logInfo format ["KJS tremor kjsG1 [seconds after the footfall, gain at the camera]: %1", kjsG1]
triSimUntil { ((KJ_state == "idle") && (KJB_mv == "stand") && (time > kjsT0 + 10)) || (time > kjsT0 + 150) }
if (true) then { kjsT1 = time; logInfo format ["DEDA walk stop %1", time]; kjsW1 = [kjsT0, kjsT1] call kjsJudge; kjsDir1 = getDir kaiju; kjsEnd1 = [getPos kaiju, kjsGoal] call KJB_fnDist; kjsGS1 = kjsG1 call kjsGainSum }
triSetView (kjsCam call kjsView)
triSimFrames 3
triScreenshot "w1_end"
logInfo format ["KJS walk 1 (old steer, ring): %1 s, heading %2 to %3, %4 m from the goal; planted spells %5, worst fore foot %6 m, heel %7 m, worst with a steady heading %8 m, spells through a stop or start %9", kjsT1 - kjsT0, kjsD0, kjsDir1, kjsEnd1, kjsW1 select 0, kjsW1 select 1, kjsW1 select 2, kjsW1 select 3, kjsW1 select 4]
logInfo format ["KJS walk 1 steer log [degrees, ticks wanted, ticks held back, largest budget spent on a foot]: %1; tremor [peak, at s, last s over a tenth]: %2", KJB_steerLog, kjsGS1]
kjsS = []
{ if (((_x select 1) >= kjsT0) && ((_x select 2) <= kjsT1)) then { kjsS = kjsS + [[_x select 0, _x select 1, _x select 3, _x select 4, _x select 5]] } } forEach KJF_spells
logInfo format ["KJS walk 1 spells [foot, down, slide, heel, turned]: %1", kjsS]
kjsF = []
{ if (((_x select 1) >= kjsT0) && ((_x select 1) <= kjsT1)) then { kjsF = kjsF + [[_x select 1, _x select 4, _x select 5]] } } forEach KJ_stepLog
logInfo format ["KJS walk 1 footfalls [time, shake, puffs]: %1", kjsF]

// ---- walk 2: the NEW way ----
if (true) then { KJT_skip = true; kaiju setPos kjsAt; kaiju setDir 90; KJ_brainOrder = ["idle"] }
triSimFrames 60
triSimUntil { (KJB_mv == "stand") || (time > kjsT1 + 20) }
if (true) then { KJT_skip = false }
triSimFrames 30
if (true) then { KJB_wide = true; KJR_thud = true; KJB_steerLog = [0, 0, 0, 0]; KJB_wfDown = [false, false]; KJB_wfSpent = [0, 0]; kjsD0 = getDir kaiju; kjsT0 = time; logInfo format ["DEDA back start %1", time]; KJ_brainOrder = ["drawn", kjsGoal] }
triSimUntil { ((KJ_footfall select 1) > (kjsT0 + 8)) || (time > kjsT0 + 40) }
if (true) then { kjsFT = KJ_footfall select 1 }
triSimUntil { time > kjsFT + 0.15 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_0.15s"
triSimUntil { time > kjsFT + 0.80 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_0.80s"
triSimUntil { time > kjsFT + 1.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_1.60s"
triSimUntil { time > kjsFT + 2.50 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2a_at_2.50s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT + 1)) || (time > kjsFT + 12) }
if (true) then { kjsFT2 = KJ_footfall select 1 }
triSimUntil { time > kjsFT2 + 0.15 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_0.15s"
triSimUntil { time > kjsFT2 + 1.20 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_1.20s"
triSimUntil { time > kjsFT2 + 2.60 }
triSetView (kjsCam call kjsView)
triSimFrames 1
triScreenshot "w2b_at_2.60s"
triSimUntil { ((KJ_footfall select 1) > (kjsFT2 + 1)) || (time > kjsFT2 + 12) }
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
if (true) then { kjsT1 = time; logInfo format ["DEDA back end %1", time]; kjsW2 = [kjsT0, kjsT1] call kjsJudge; kjsDir2 = getDir kaiju; kjsEnd2 = [getPos kaiju, kjsGoal] call KJB_fnDist; kjsGS2 = kjsG2 call kjsGainSum }
triSetView (kjsCam call kjsView)
triSimFrames 3
triScreenshot "w2_end"
logInfo format ["KJS walk 2 (wide steer, thud): %1 s, heading %2 to %3, %4 m from the goal; planted spells %5, worst fore foot %6 m, heel %7 m, worst with a steady heading %8 m, spells through a stop or start %9", kjsT1 - kjsT0, kjsD0, kjsDir2, kjsEnd2, kjsW2 select 0, kjsW2 select 1, kjsW2 select 2, kjsW2 select 3, kjsW2 select 4]
logInfo format ["KJS walk 2 steer log [degrees, ticks wanted, ticks held back, largest budget spent on a foot]: %1; tremor [peak, at s, last s over a tenth]: %2", KJB_steerLog, kjsGS2]
kjsS = []
{ if (((_x select 1) >= kjsT0) && ((_x select 2) <= kjsT1)) then { kjsS = kjsS + [[_x select 0, _x select 1, _x select 3, _x select 4, _x select 5]] } } forEach KJF_spells
logInfo format ["KJS walk 2 spells [foot, down, slide, heel, turned]: %1", kjsS]
kjsF = []
{ if (((_x select 1) >= kjsT0) && ((_x select 1) <= kjsT1)) then { kjsF = kjsF + [[_x select 1, _x select 4, _x select 5]] } } forEach KJ_stepLog
logInfo format ["KJS walk 2 footfalls [time, shake, puffs]: %1", kjsF]
kjsF2 = [] + kjsF
kjsSteer2 = [] + KJB_steerLog

[(kjsW2 select 0) >= 6, "walk 2: at least six planted spells were read"] call kjChk
[(kjsW2 select 1) < 0.25, "walk 2: no planted fore foot slid 0.25 m or more while the brain walked and steered him"] call kjChk
[(kjsW2 select 2) < 0.25, "walk 2: no planted heel slid 0.25 m or more"] call kjChk
[(kjsSteer2 select 0) >= 8, "walk 2: the brain turned him while he walked (8 degrees or more)"] call kjChk
[(abs ([kjsDir2, 104] call KJB_fnAng)) < 8, "walk 2: he ends up heading for the goal (within 8 degrees of its bearing)"] call kjChk
[({ (_x select 2) == (KJR_THUD_N + KJR_THUD_UP) } count kjsF2) >= 4, "footfall: each one throws one burst of dust"] call kjChk
[((kjsGS2 select 0) > 0.15) && ((kjsGS2 select 2) >= 0) && (((kjsGS2 select 2) - (kjsGS2 select 1)) < 0.6), "footfall: the camera 110 m off feels one short jolt (over within 0.6 s of its peak)"] call kjChk
logInfo format ["KJS end: states %1, moves %2, jumps %3", KJT_states, KJT_moves, KJT_jumps]
logInfo format ["KJS RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJF_on = false; KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
