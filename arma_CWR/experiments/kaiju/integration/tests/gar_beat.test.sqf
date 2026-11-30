// ============================================================================
//  [garagon] The beat before Garagon's breath (no dead time). WRITTEN BY
//  gen_gar_beat.py: edit that, not this. Three breaths, each cut short once it
//  burns:
//    1. walking, the target dead ahead: he plants at the end of the stride he
//       is in (fix round 2: the stride is decided late, so the order costs
//       only the rest of it), the beat clip follows the walk clip straight on
//       (no idle between), the rise clip follows the beat, and the charge
//       begins with the rise. Frames every 0.4 s from the plant.
//    2. standing, the target 40 degrees to his right: the turn clip plays the
//       turn (fix round 2: in whole clip cycles, 51 degrees; the aim layer
//       takes the rest), then the beat. Frames every 0.5 s from the order.
//    3. the order "beamnow": no beat, the charge within a few seconds; the
//       breath runs to its own end (the roar clip GarRoarEnd), then the
//       closing hold follows it (when the moves class has one), no lower.
//  Times read from kj\brain\feet.sqs (moves and phases as they change). Soft
//  checks, asserted once at the end (KJBT lines). Quiet: nobody fires. Afternoon (frames to be read).
//  The creature class is KJD_class (default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4300, 0]
setDate [1985, 6, 10, 16, 0]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2000
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjbCtr = createCenter civilian
kjbG = createGroup civilian
kaiju = objNull
kjbAt = [4760, 4004, 0]
KJD_class createUnit [kjbAt, kjbG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjbAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 20 }; KJB_SPENT = 20; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
if (true) then { KJF_on = true; [kaiju] exec "kj\brain\feet.sqs" }
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJBT CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJBT ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4960, 3960, 3]
kjCamObj cameraEffect ["internal", "back"]
showCinemaBorder false
kjbView = { private ["_g"]; KJD_probe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL KJD_probe) select 2) + (_this select 2); [_this select 0, _g, _this select 1, ((getPosASL kaiju) select 0) - (_this select 0), ((getPosASL kaiju) select 2) + (_this select 3) - _g, ((getPosASL kaiju) select 1) - (_this select 1)] }
kjbAim = []
// the first time a move (lower case name) began at or after a time: -1 when not
kjbMoveAt = { private ["_t", "_m", "_r"]; _t = _this select 0; _m = _this select 1; _r = -1; { if ((_r < 0) && ((_x select 0) >= _t) && ((format ["%1", _x select 1]) == _m)) then { _r = _x select 0 } } forEach KJF_moves; _r }
// the first time the beam phase was this at or after a time
kjbPhaseAt = { private ["_t", "_m", "_r"]; _t = _this select 0; _m = _this select 1; _r = -1; { if ((_r < 0) && ((_x select 0) >= _t) && ((_x select 1) == _m)) then { _r = _x select 0 } } forEach KJF_beam; _r }
// the moves he played from a time on, with the seconds since it
kjbMovesFrom = { private ["_t", "_r"]; _t = _this; _r = []; { if ((_x select 0) >= (_t - 0.01)) then { _r = _r + [[(_x select 0) - _t, _x select 1]] } } forEach KJF_moves; _r }
kjbPhasesFrom = { private ["_t", "_r"]; _t = _this; _r = []; { if ((_x select 0) >= (_t - 0.01)) then { _r = _r + [[(_x select 0) - _t, _x select 1, _x select 2]] } } forEach KJF_beam; _r }
// the time the move after the one that began at t began (when it ended): -1 when none
kjbNextAfter = { private ["_t", "_r"]; _t = _this; _r = -1; { if ((_r < 0) && ((_x select 0) > (_t + 0.01))) then { _r = _x select 0 } } forEach KJF_moves; _r }
kjbBeatMv = ""
logInfo format ["KJBT start: creature %1, native %2, height %3, breath %4, beat %5 (clip %6, %7 s, roar heard %8 s in), roar clip %9", typeOf kaiju, KJ_native, KJ_heightM, KJ_breath, KJB_beatOn, KJB_mBeat, KJB_beatSecs, KJB_beatRoar, KJB_mRoar]
[KJB_beatOn, "data: the beat before the breath is his (spine breath or a beat clip)"] call kjChk
if (true) then { kjbBeatMv = KJB_mBeat; if (kjbBeatMv == "") then { kjbBeatMv = KJB_mRoar } }
if (true) then { kjbAim = [4860, 4170, 5, 22] call kjbView }
triSetView kjbAim
triSimFrames 6
triScreenshot "00_warmup_discard"

// ---- 1. walking: the target dead ahead ----------------------------------------------------------
if (true) then { KJ_brainOrder = ["drawn", [5150, 4004, 0]] }
triSimUntil { KJB_mv == "walk" }
if (true) then { kjbW = time }
triSimUntil { time > kjbW + 9 }
if (true) then { kjbR0 = KJ_roarCount; kjbT = time; kjbPh = ((([KJB_legStart, getPos kaiju] call KJB_fnDist) + KJB_legLoss) / KJB_stride) - KJB_cyc + 1; kjbCycS = KJB_stride / 1.6; KJ_brainOrder = ["beam", [5200, 4010, 0]] }
triSimUntil { (KJB_mv != "walk") || (time > kjbT + 15) }
if (true) then { kjbP = time; kjbAim = [((getPos kaiju) select 0) + 30, ((getPos kaiju) select 1) + 120, 18, 18] call kjbView }
triSimUntil { time > kjbP + 0.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_000"
triSimUntil { time > kjbP + 0.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_001"
triSimUntil { time > kjbP + 0.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_002"
triSimUntil { time > kjbP + 1.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_003"
triSimUntil { time > kjbP + 1.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_004"
triSimUntil { time > kjbP + 2.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_005"
triSimUntil { time > kjbP + 2.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_006"
triSimUntil { time > kjbP + 2.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_007"
triSimUntil { time > kjbP + 3.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_008"
triSimUntil { time > kjbP + 3.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_009"
triSimUntil { time > kjbP + 4.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_010"
triSimUntil { time > kjbP + 4.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_011"
triSimUntil { time > kjbP + 4.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_012"
triSimUntil { time > kjbP + 5.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_013"
triSimUntil { time > kjbP + 5.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_014"
triSimUntil { time > kjbP + 6.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_015"
triSimUntil { time > kjbP + 6.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_016"
triSimUntil { time > kjbP + 6.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_017"
triSimUntil { time > kjbP + 7.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_018"
triSimUntil { time > kjbP + 7.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_019"
triSimUntil { time > kjbP + 8.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_020"
triSimUntil { time > kjbP + 8.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_021"
triSimUntil { time > kjbP + 8.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_022"
triSimUntil { time > kjbP + 9.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_023"
triSimUntil { time > kjbP + 9.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_024"
triSimUntil { time > kjbP + 10.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_025"
triSimUntil { time > kjbP + 10.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_026"
triSimUntil { time > kjbP + 10.80 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_027"
triSimUntil { time > kjbP + 11.20 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_028"
triSimUntil { time > kjbP + 11.60 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_029"
triSimUntil { time > kjbP + 12.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_030"
triSimUntil { time > kjbP + 12.40 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_031"
triSimUntil { (KJ_beamPhase == "charge") || (time > kjbP + 30) }
if (true) then { kjbC = time }
triSimUntil { (KJ_beamPhase == "fire") || (time > kjbC + 20) }
triSimUntil { time > kjbC + 0.1 }
if (true) then { kjbF = time }
triSetView kjbAim
triSimFrames 1
triScreenshot "b1_z_the_breath"
triSimUntil { time > kjbF + 3 }
if (true) then { KJ_beamAbort = true }
triSimUntil { (KJ_state == "spent") || (time > kjbF + 30) }
if (true) then { kjbStrideEnd = -1; { if ((kjbStrideEnd < 0) && ((_x select 0) >= kjbT) && (!((format ["%1", _x select 1]) in ["dedstride", "dedwalk"]))) then { kjbStrideEnd = _x select 0 } } forEach KJF_moves; kjbWalkEnd = -1; { if ((kjbWalkEnd < 0) && ((_x select 0) >= kjbT) && (!((format ["%1", _x select 1]) in ["dedstride", "dedwalk", "garwalkstop"]))) then { kjbWalkEnd = _x select 0 } } forEach KJF_moves; kjbB1 = [] + KJ_brainBeat; kjbClip1 = [kjbT, kjbBeatMv] call kjbMoveAt; kjbClipEnd1 = kjbClip1 call kjbNextAfter; kjbRise1 = [kjbT, "dedbeamrise"] call kjbMoveAt; kjbStill1 = [kjbT, "still"] call kjbPhaseAt; kjbC1 = [kjbT, "charge"] call kjbPhaseAt }
logInfo format ["KJBT beat 1: order %1, walk clip let go %2, beat clip %3 to %4, brain beat %5, still %6, charge %7, rise clip %8, fire %9", kjbT, kjbWalkEnd, kjbClip1, kjbClipEnd1, kjbB1, kjbStill1, kjbC1, kjbRise1, kjbF]
logInfo format ["KJBT beat 1 moves from the order [s, move]: %1", kjbT call kjbMovesFrom]
logInfo format ["KJBT beat 1 phases from the order [s, beam, brain]: %1", kjbT call kjbPhasesFrom]
[(kjbB1 select 0) > 0, "beat 1: the beat played"] call kjChk
[(KJ_roarCount - kjbR0) >= 1, "beat 1: he roared (the roar's sound and fear)"] call kjChk
[(abs (kjbB1 select 2)) < 0.01, "beat 1: facing the target already, he did not turn first"] call kjChk
// (with the stop clip GarWalkStop, a connectFrom edge, getMove names it at the end of the order's stride and it plays
// after one more stride: that stride is the one already under way when the order came, see anim NOTES fix round 2)
if (true) then { kjbWant1 = (1 - kjbPh) * kjbCycS; if (kjbPh > (1 - KJB_decideLeft)) then { kjbWant1 = kjbWant1 + kjbCycS }; kjbIdle1 = false; { if (((_x select 0) > (kjbT + 0.01)) && ((kjbRise1 < 0) || ((_x select 0) < kjbRise1)) && ((format ["%1", _x select 1]) == "dedidle")) then { kjbIdle1 = true } } forEach KJF_moves }
logInfo format ["KJBT beat 1: the order came at %1 of the stride (decided at %2), the stride let go %3 s after it (the rest of the stride %4 s), the stop clip %5 played %6 s", kjbPh, 1 - KJB_decideLeft, kjbStrideEnd - kjbT, kjbWant1, KJB_mStop, kjbWalkEnd - kjbStrideEnd]
[(kjbStrideEnd >= 0) && ((kjbStrideEnd - kjbT) < (kjbWant1 + 0.8)), "beat 1: he planted at the end of the stride the order came in (or the next one when it came after the decision)"] call kjChk
[(kjbClip1 >= 0) && ((kjbClip1 - kjbWalkEnd) < 0.3), "beat 1: the beat clip followed the walk (its stop clip when there is one) straight on (under 0.3 s between)"] call kjChk
[!kjbIdle1, "beat 1: no idle between the walk, the beat and the rise"] call kjChk
[(kjbRise1 >= 0) && (kjbClipEnd1 >= 0) && ((kjbRise1 - kjbClipEnd1) < 0.3), "beat 1: the rise clip (the chest heaves) followed the beat clip straight on (under 0.3 s between)"] call kjChk
[(kjbC1 >= 0) && (kjbC1 < (kjbRise1 + 0.3)) && (kjbC1 > (kjbRise1 - 1.6)), "beat 1: the charge began with the rise clip or a little before it (the breath times its ignition from the rise clip)"] call kjChk
triSimUntil { (KJB_mv == "stand") && (KJ_state == "spent") }
if (true) then { KJ_brainOrder = ["idle"]; KJ_beamIgnoreSpent = true }
triSimFrames 60
triSimUntil { (KJB_mv == "stand") && (!KJ_beamActive) && ((getMove kaiju) != "dedbeamlower") }
triSimFrames 30

// ---- 2. standing, the target 40 degrees to his right -----------------------------------------
if (true) then { kjbD0 = getDir kaiju; kjbTg = [((getPos kaiju) select 0) + 300 * (sin (kjbD0 + 40)), ((getPos kaiju) select 1) + 300 * (cos (kjbD0 + 40)), 0]; kjbAim = [((getPos kaiju) select 0) - 30, ((getPos kaiju) select 1) + 120, 18, 18] call kjbView; kjbR0 = KJ_roarCount; kjbT = time; KJ_brainOrder = ["beam", kjbTg] }
triSimUntil { time > kjbT + 0.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_000"
triSimUntil { time > kjbT + 0.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_001"
triSimUntil { time > kjbT + 1.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_002"
triSimUntil { time > kjbT + 1.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_003"
triSimUntil { time > kjbT + 2.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_004"
triSimUntil { time > kjbT + 2.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_005"
triSimUntil { time > kjbT + 3.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_006"
triSimUntil { time > kjbT + 3.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_007"
triSimUntil { time > kjbT + 4.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_008"
triSimUntil { time > kjbT + 4.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_009"
triSimUntil { time > kjbT + 5.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_010"
triSimUntil { time > kjbT + 5.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_011"
triSimUntil { time > kjbT + 6.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_012"
triSimUntil { time > kjbT + 6.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_013"
triSimUntil { time > kjbT + 7.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_014"
triSimUntil { time > kjbT + 7.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_015"
triSimUntil { time > kjbT + 8.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_016"
triSimUntil { time > kjbT + 8.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_017"
triSimUntil { time > kjbT + 9.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_018"
triSimUntil { time > kjbT + 9.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_019"
triSimUntil { time > kjbT + 10.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_020"
triSimUntil { time > kjbT + 10.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_021"
triSimUntil { time > kjbT + 11.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_022"
triSimUntil { time > kjbT + 11.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_023"
triSimUntil { time > kjbT + 12.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_024"
triSimUntil { time > kjbT + 12.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_025"
triSimUntil { time > kjbT + 13.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_026"
triSimUntil { time > kjbT + 13.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_027"
triSimUntil { time > kjbT + 14.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_028"
triSimUntil { time > kjbT + 14.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_029"
triSimUntil { time > kjbT + 15.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_030"
triSimUntil { time > kjbT + 15.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_031"
triSimUntil { time > kjbT + 16.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_032"
triSimUntil { time > kjbT + 16.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_033"
triSimUntil { time > kjbT + 17.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_034"
triSimUntil { time > kjbT + 17.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_035"
triSimUntil { time > kjbT + 18.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_036"
triSimUntil { time > kjbT + 18.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_037"
triSimUntil { time > kjbT + 19.00 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_038"
triSimUntil { time > kjbT + 19.50 }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_039"
triSimUntil { (KJ_beamPhase == "charge") || (time > kjbT + 40) }
if (true) then { kjbC = time }
triSimUntil { (KJ_beamPhase == "fire") || (time > kjbC + 20) }
triSimUntil { time > kjbC + 0.1 }
if (true) then { kjbF = time }
triSetView kjbAim
triSimFrames 1
triScreenshot "b2_z_the_breath"
triSimUntil { time > kjbF + 3 }
if (true) then { KJ_beamAbort = true }
triSimUntil { (KJ_state == "spent") || (time > kjbF + 30) }
if (true) then { kjbB2 = [] + KJ_brainBeat; kjbTurn2 = [kjbT, "dedturnr"] call kjbMoveAt; kjbTurnEnd2 = -1; { if ((kjbTurnEnd2 < 0) && (kjbTurn2 >= 0) && ((_x select 0) > (kjbTurn2 + 0.01)) && (!((format ["%1", _x select 1]) in ["dedturnr", "garturnr", "dedturnl", "garturnl"]))) then { kjbTurnEnd2 = _x select 0 } } forEach KJF_moves; kjbClip2 = [kjbT, kjbBeatMv] call kjbMoveAt; kjbClipEnd2 = kjbClip2 call kjbNextAfter; kjbRise2 = [kjbT, "dedbeamrise"] call kjbMoveAt; kjbC2 = [kjbT, "charge"] call kjbPhaseAt; kjbD2 = getDir kaiju; kjbOff2 = [[getPos kaiju, kjbTg] call KJB_fnBear, kjbD2] call KJB_fnAng }
logInfo format ["KJBT beat 2: order %1, turn clip %2 to %3, beat clip %4 to %5, rise %6, charge %7, brain beat %8, heading %9", kjbT, kjbTurn2, kjbTurnEnd2, kjbClip2, kjbClipEnd2, kjbRise2, kjbC2, kjbB2, [kjbD0, kjbD2, kjbOff2]]
logInfo format ["KJBT beat 2 moves from the order [s, move]: %1", kjbT call kjbMovesFrom]
logInfo format ["KJBT beat 2 phases from the order [s, beam, brain]: %1", kjbT call kjbPhasesFrom]
[(kjbB2 select 2) > 30, "beat 2: 40 degrees off, he turned first"] call kjChk
if (true) then { kjbHeadAtTurn2 = -1000; { if ((kjbHeadAtTurn2 < -999) && ((_x select 0) >= kjbT) && ((format ["%1", _x select 1]) == "dedturnr")) then { kjbHeadAtTurn2 = _x select 2 } } forEach KJF_moves }
logInfo format ["KJBT beat 2: heading %1 when the order came, %2 when the turn clip began (%3 s after the order)", kjbD0, kjbHeadAtTurn2, kjbTurn2 - kjbT]
[kjbTurn2 >= 0, "beat 2: the turn clip played the turn (DedTurnR)"] call kjChk
[(abs ([kjbHeadAtTurn2, kjbD0] call KJB_fnAng)) < 2, "beat 2: the body did not turn before the turn clip began (under 2 deg)"] call kjChk
[(kjbClip2 >= 0) && (kjbTurnEnd2 >= 0) && ((kjbClip2 - kjbTurnEnd2) < 1.6), "beat 2: then the beat clip (under 1.6 s after the last turn step let go)"] call kjChk
if (true) then { kjbPlan2 = 0; if ((count KJ_brainTurns) > 0) then { kjbPlan2 = (KJ_brainTurns select ((count KJ_brainTurns) - 1)) select 3 } }
logInfo format ["KJBT beat 2: the turn [time, asked, turned, planned, steps]: %1; within %2 deg he does not turn", KJ_brainTurns, KJB_turnHalf]
[(abs kjbOff2) < (KJB_turnHalf + 2), "beat 2: he faces the target within half his smallest turn step (the aim layer takes the rest)"] call kjChk
[(abs (([kjbD2, kjbD0] call KJB_fnAng) - kjbPlan2)) < 3, "beat 2: he turned exactly his planned whole steps (so no planted foot slid)"] call kjChk
[(KJ_roarCount - kjbR0) >= 1, "beat 2: he roared"] call kjChk
[(kjbRise2 >= 0) && (kjbClipEnd2 >= 0) && ((kjbRise2 - kjbClipEnd2) < 0.3) && (kjbC2 >= 0) && (kjbC2 < (kjbRise2 + 0.3)) && (kjbC2 > (kjbRise2 - 1.6)), "beat 2: the rise clip and the charge followed the beat with no wait"] call kjChk
triSimUntil { (KJB_mv == "stand") && (KJ_state == "spent") }
if (true) then { KJ_brainOrder = ["idle"] }
triSimFrames 60
triSimUntil { (KJB_mv == "stand") && (!KJ_beamActive) && ((getMove kaiju) != "dedbeamlower") }
triSimFrames 30

// ---- 3. the order "beamnow": the breath at once --------------------------------------------------
if (true) then { kjbD0 = getDir kaiju; kjbTg = [((getPos kaiju) select 0) + 300 * (sin kjbD0), ((getPos kaiju) select 1) + 300 * (cos kjbD0), 0]; kjbR0 = KJ_roarCount; kjbT = time; KJ_brainOrder = ["beamnow", kjbTg] }
triSimUntil { (KJ_beamPhase == "charge") || (time > kjbT + 30) }
if (true) then { kjbC = time }
logInfo format ["KJBT beamnow: order %1, charge %2 (%3 s later), roars %4, phases %5", kjbT, kjbC, kjbC - kjbT, KJ_roarCount - kjbR0, kjbT call kjbPhasesFrom]
[(kjbC - kjbT) < 4, "beamnow: the charge began within 4 s of the order"] call kjChk
[(KJ_roarCount - kjbR0) == 0, "beamnow: no beat, no roar"] call kjChk
triSimUntil { (KJ_beamPhase == "fire") || (time > kjbC + 20) }
triSimUntil { (KJ_beamPhase == "roar") || (time > kjbC + 60) }
if (true) then { kjbRoar3 = time }
triSimUntil { (KJ_state == "spent") || (time > kjbRoar3 + 30) }
triSimUntil { time > kjbRoar3 + 14 }
if (true) then { kjbRE3 = [kjbT, "garroarend"] call kjbMoveAt; kjbLow3 = [kjbT, "dedbeamlower"] call kjbMoveAt; kjbHold3 = -1; if (KJB_mHold != "") then { kjbHold3 = [kjbT, KJB_mHold] call kjbMoveAt }; kjbIdle3 = [kjbT, "dedidle"] call kjbMoveAt }
logInfo format ["KJBT beat 3 end: roar phase %1, GarRoarEnd %2, lower %3, closing hold '%4' %5, idle %6, moves %7", kjbRoar3, kjbRE3, kjbLow3, KJB_mHold, kjbHold3, kjbIdle3, kjbT call kjbMovesFrom]
[(kjbRE3 >= 0) && (kjbLow3 < 0), "beat 3: the breath ended on the roar clip, no lower after it"] call kjChk
if (KJB_mHold != "") then { [(kjbHold3 >= 0) && ((kjbIdle3 < 0) || (kjbIdle3 > kjbHold3)), "beat 3: the closing hold followed the roar clip with no idle between"] call kjChk }
logInfo format ["KJBT end: states %1, moves %2, jumps %3", KJT_states, KJT_moves, KJT_jumps]
logInfo format ["KJBT brain log: %1", KJ_brainLog]
logInfo format ["KJBT RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJF_on = false; KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
