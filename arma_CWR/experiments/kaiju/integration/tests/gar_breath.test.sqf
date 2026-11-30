// ============================================================================
//  [garagon] Garagon's breath, fix round 2 (2026-11-26, BREATH lane). WRITTEN BY
//  tests\gen_gar_breath.py: edit that, not this file.
//  The v2 clip's staging (Everon, Morton, 10 June 18:27, the v2 camera): he is
//  planted facing house 174 and given the beam with the mission path 174, the
//  barn 176, 172. The fins pulse three times tail to crown (a hot edge, an
//  afterglow, dark between), the ignition comes on the rise clip's head thrust,
//  the recoil kicks his head and chest, the thick breath lands on each house,
//  each house breaks (destroyed and leaning over), the fires live and die, no
//  fire is lit in the open field under the breath, the cut leaves an afterglow
//  through the roar and the fins dim slowly after it. Soft checks (KJG lines).
//  Quiet: nobody fires. The creature class is KJD_class (default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
setDate [1985, 6, 10, 18, 27]
0 setOvercast 0
0 setFog 0
setViewDistance 2500
showCinemaBorder false
KJR_FLICKER_R = 0
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
KJG_TRACE = true
KJ_finsTrace = []
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [4836.6, 4092.0, 0]
KJD_class createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 181.2; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 25; KJ_beamT_smokeEvery = 0 }; KJB_SPENT = 25; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
// the v3 take's rim light (kjVersion 5)
if (KJ_engineVersion >= 5) then { call compile "kjSet [kaiju, ""rimLight"", 0.9]; kjSet [kaiju, ""rimWidth"", 0.25]" }
// (a preset may carry the timing table of the clips on the mount when the script set's own table is older:
// tests\params\gar_anim_r2.sqf; it is laid over the loaded table before the beam order)
if (!(isNil "KJD_animTable")) then { call KJD_animTable; logInfo format ["KJG timing table from the preset: thrust %1, heaves %2, rise %3", KJ_animGarThrust, KJ_animGarWaves, KJ_animBeamRiseSecs] }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJG CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJG ok: %1", _this select 1] } }
kjgMax = { private ["_m"]; _m = 0; { if (_x > _m) then { _m = _x } } forEach _this; _m }
kjgProbe = "HeliHEmpty" createVehicle [4700, 4320, 0]
kjgGround = { kjgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kjgProbe) select 2 }
// a view: [x, y, eye above the ground, look-at x, y, height above the ground there]
kjgLook = { private ["_g", "_tg", "_dx", "_dy", "_dz", "_l"]; _g = ([_this select 0, _this select 1] call kjgGround) + (_this select 2); _tg = ([_this select 3, _this select 4] call kjgGround) + (_this select 5); _dx = (_this select 3) - (_this select 0); _dy = (_this select 4) - (_this select 1); _dz = _tg - _g; _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz); [_this select 0, _g, _this select 1, _dx / _l, _dz / _l, _dy / _l] }
kjgCam = "camera" camCreate [4940, 4070, 30]
kjgCam cameraEffect ["internal", "back"]
showCinemaBorder false
if (true) then { kjgCam camSetTarget [4821.2, 4053.3, 20]; kjgCam camSetFov 0.75; kjgCam camCommit 0 }
// the v2 camera; his face and arms from his front left (the light of the breath on him); the row close
if (true) then { kjgV2 = [4940, 4070, 8, 4821.2, 4053.3, 27] call kjgLook; kjgFace = [4893, 4044, 26, 4836, 4084, 31] call kjgLook; kjgRow = [4905, 3955, 12, 4848, 3995, 6] call kjgLook }
kjgLogFrame = { logInfo format ["KJG frame at %1: phase %2 charge %3 front %4 strikes %5 fins %6 aim %7 lights %8", time, KJ_beamPhase, KJ_beamCharge, KJ_beamLen, KJ_beamStrikes, KJ_finsNow, if (KJ_native) then { call compile "kjAimGet kaiju" } else { [] }, if (KJ_native) then { kjLightCount kaiju } else { -1 }] }
logInfo format ["KJG start: creature %1, native %2 (version %3), height %4, breath %5 from %6 %7, fx %8, weak spot %9", typeOf kaiju, KJ_native, KJ_engineVersion, KJ_heightM, KJ_breath, KJ_breathPoint, KJ_breathOfs, KJ_fxFile, KJ_weakPoint]
logInfo format ["KJG start: fin bands %1, colour %2, look %3, band scale %4, thrust in the table %5, heaves %6", KJ_glowBands, KJ_glowColor, KJ_finsLook, KJ_finsScale, if (isNil "KJ_animGarThrust") then { -1 } else { KJ_animGarThrust }, if (isNil "KJ_animGarWaves") then { [] } else { KJ_animGarWaves }]
// the row: every building round it, before
kjgList = { private ["_r"]; _r = []; { if (((typeOf _x) != "") && (("Static" countType [_x]) > 0) && (("Man" countType [_x]) == 0) && (("AllVehicles" countType [_x]) == 0) && ((getMass _x) >= 10000)) then { _r = _r + [_x] } } forEach (nearestObjects [[4851, 3995, 0], [], 90]); _r }
kjgB0 = call kjgList
{ logInfo format ["KJG building before: %1 %2 at %3 damage %4", _x, typeOf _x, getPos _x, getDammage _x] } forEach kjgB0
kjgHouseAt = { private ["_b", "_m", "_d", "_p"]; _b = objNull; _m = 9999; { if (((getMass _x) >= 10000) and (("Forest" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0)) then { _p = getPos _x; _d = (((_p select 0) - (_this select 0)) * ((_p select 0) - (_this select 0))) + (((_p select 1) - (_this select 1)) * ((_p select 1) - (_this select 1))); if (_d < _m) then { _b = _x; _m = _d } } } forEach (nearestObjects [[_this select 0, _this select 1, 0], [], 9]); _b }
if (true) then { kjgPath = []; { private ["_h"]; _h = _x call kjgHouseAt; if (isNull _h) then { kjgPath = kjgPath + [[_x select 0, _x select 1]] } else { kjgPath = kjgPath + [_h] } } forEach [[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]] }
logInfo format ["KJG path: %1", kjgPath]
triSetView kjgV2
triSimFrames 8
triScreenshot "00_warmup_discard"

// ---- 0. what he is ---------------------------------------------------------------------------------
[KJ_breath == "spine", "data: his breath is the spine breath (kjBreath)"] call kjChk
[KJ_fxFile == "kj\fx\fins.sqs", "data: his fx loop is the fins (kjFx)"] call kjChk
[KJ_glowBands == 7, "data: seven fin bands (kjGlowBands)"] call kjChk
[(KJ_finsNow call kjgMax) < 0.05, "fins: at rest every fin is unlit stone"] call kjChk
[((count kjgPath) == 3) && (({ (typeOf _x) != "" } count kjgPath) == 3), "setup: the three houses of the v2 path"] call kjChk
triSetView kjgV2
triSimFrames 3
triScreenshot "g01_v2_at_rest"
triSetView kjgFace
triSimFrames 3
triScreenshot "g01b_face_at_rest"

// ---- 1. the order; the beat; the charge with its three pulses -------------------------------------
if (true) then { kjgT = time; kjgRoars0 = KJ_roarCount; KJ_beamPath = kjgPath; KJ_beamPathKeep = true; KJ_brainOrder = ["beam", kjgPath select 0] }
triSimUntil { (KJ_beamPhase == "charge") || (time > kjgT + 60) }
if (true) then { kjgT1 = time }
[KJ_beamPhase == "charge", "charge: the breath began to charge"] call kjChk
logInfo format ["KJG plan: path %1", KJ_beamPathNow]
[(count KJ_beamPathNow) == 3, "plan: the breath takes the mission path (three stops)"] call kjChk
// wait for the first pulse, then frames every 0.15 s up to the ignition (the v2 camera)
triSimUntil { (KJ_finsWaves >= 1) || (KJ_beamPhase != "charge") || (time > kjgT1 + 20) }
triSetView kjgV2
setAccTime 0
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_00"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_01"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_02"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_03"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_04"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_05"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_06"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_07"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_08"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_09"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_10"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_11"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_12"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_13"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_14"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_15"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_16"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_17"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_18"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_19"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_20"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_21"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_22"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_23"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_24"
kjgStepTo = time + 0.15
if (kjgStepTo > (KJ_beamIgnAt - 0.3)) then { kjgStepTo = time }
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g02_pulses_25"
setAccTime 1
triSimUntil { (time > (KJ_beamIgnAt - 0.3)) || (KJ_beamPhase != "charge") || (time > kjgT1 + 30) }
// the last of the charge and the ignition at 1/30 s, the v2 camera
triSetView kjgV2
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_00"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_01"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_02"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_03"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_04"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_05"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_06"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_07"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_08"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_09"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_10"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_11"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_12"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_13"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_14"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g03_ignition_15"
setAccTime 1
if (true) then { kjgTf = KJ_beamFireAt; kjgRise = KJ_beamRiseAt; kjgIgn = KJ_beamIgnAt; kjgKicks = [] + KJ_beamKickLog; kjgAim1 = if (KJ_native) then { call compile "kjAimGet kaiju" } else { [] }; kjgLights1 = if (KJ_native) then { kjLightCount kaiju } else { -1 } }
logInfo format ["KJG ignition: fire at %1, rise clip seen at %2, ignition planned %3, thrust %4, kicks %5, aim %6, lights %7", kjgTf, kjgRise, kjgIgn, if (isNil "KJ_animGarThrust") then { -1 } else { KJ_animGarThrust }, kjgKicks, kjgAim1, kjgLights1]
// the pulses, read off the fins trace: three, a hot edge, dark between, the crown lit in each
if (true) then { kjgW = []; { if (((_x select 1) in ["charge wave 1", "charge wave 2", "charge wave 3"]) && ((_x select 0) >= (kjgT1 - 1))) then { kjgW = kjgW + [_x select 0] } } forEach KJ_finsLog }
if (true) then { kjgEdge = 0; kjgGap = 9; kjgCrown = [0, 0, 0]; { if ((_x select 1) == "charge") then { if ((_x select 4) > kjgEdge) then { kjgEdge = _x select 4 }; if ((count kjgW) == 3) then { if (((_x select 0) > ((kjgW select 1) - 0.35)) && ((_x select 0) < (kjgW select 1))) then { if ((_x select 2) < kjgGap) then { kjgGap = _x select 2 } }; if (((_x select 0) >= (kjgW select 0)) && ((_x select 0) < (kjgW select 1)) && ((_x select 3) > (kjgCrown select 0))) then { kjgCrown set [0, _x select 3] }; if (((_x select 0) >= (kjgW select 1)) && ((_x select 0) < (kjgW select 2)) && ((_x select 3) > (kjgCrown select 1))) then { kjgCrown set [1, _x select 3] }; if (((_x select 0) >= (kjgW select 2)) && ((_x select 3) > (kjgCrown select 2))) then { kjgCrown set [2, _x select 3] } } } } forEach KJ_finsTrace }
logInfo format ["KJG pulses at %1 (charge from %2, fire at %3): hot edge %4, tail band between pulses 1 and 2 down to %5, crown per pulse %6, trace entries %7", kjgW, kjgT1, kjgTf, kjgEdge, kjgGap, kjgCrown, count KJ_finsTrace]
[(count kjgW) == 3, "pulses: three pulses ran up the fins"] call kjChk
if (true) then { kjgRoarW = { ((_x select 1) == "roar wave") && ((_x select 0) >= kjgT) && ((_x select 0) < kjgTf) } count KJ_finsLog; kjgBeatNo = { ((_x select 1) == "beat roar, no wave") && ((_x select 0) >= kjgT) } count KJ_finsLog }
logInfo format ["KJG beat: roar waves between the order and the ignition %1, beat roars without a wave %2", kjgRoarW, kjgBeatNo]
[kjgRoarW == 0, "pulses: the beat's roar sends no fin wave of its own (only the three pulses before the ignition)"] call kjChk
[kjgEdge >= 1.7, "pulses: each has a hot leading edge (1.7 or more, look 5 units)"] call kjChk
[kjgGap < 0.25, "pulses: dark between them (the tail end is under 0.25 in the 0.35 s before the second starts)"] call kjChk
[((kjgCrown select 0) >= 1) && ((kjgCrown select 1) >= 1) && ((kjgCrown select 2) >= 1), "pulses: each reaches the neck and crown band (band 7 at 1 or more)"] call kjChk
[(isNil "KJ_animGarThrust") || ((abs (kjgTf - (kjgRise + KJ_animGarThrust))) < 0.25), "wind-up: the ignition comes on the head thrust of the rise clip (within 0.25 s)"] call kjChk
[(!KJ_beamAimNative) || (((count kjgKicks) >= 1) && (((kjgKicks select 0) select 2) >= 5)), "recoil: a kick up of 5 degrees or more at the ignition"] call kjChk
[(!KJ_native) || (kjgLights1 >= 1), "light: the breath's own light is on him (1 or more: one by design since the v3 take, see fire.sqs KJ_beamT_lights)"] call kjChk
// the burn: frames every 0.5 s from the v2 camera, his face, and each strike
triSetView kjgV2
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_00"
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_01"
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_02"
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_03"
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_04"
kjgStepTo = time + 0.5
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g04_burn_05"
triSetView kjgFace
kjgStepTo = time + 0.3
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_face_00"
kjgStepTo = time + 0.3
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_face_01"
kjgStepTo = time + 0.3
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_face_02"
if (KJ_engineVersion >= 5) then { call compile "kjSet [kaiju, ""lightDay"", 0]" }
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05x_face_lightday_off"
if (KJ_engineVersion >= 5) then { call compile format ["kjSet [kaiju, ""lightDay"", %1]", KJ_beamT_lightDay] }
triSetView kjgV2
if (KJ_engineVersion >= 5) then { call compile "kjSet [kaiju, ""lightDay"", 0]" }
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05y_v3_lightday_off"
if (KJ_engineVersion >= 5) then { call compile format ["kjSet [kaiju, ""lightDay"", %1]", KJ_beamT_lightDay] }
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05z_v3_lightday_on"
setAccTime 1
if (true) then { kjgBurn = [] + KJ_finsNow; kjgKicks2 = count KJ_beamKickLog; kjgLights2 = if (KJ_native) then { kjLightCount kaiju } else { -1 }; kjgLay = KJ_beamH_layers select 0 }
logInfo format ["KJG burn: fins %1, kicks so far %2, lights %3, inner glow %4, shape %5, pieces drawn %6", kjgBurn, kjgKicks2, kjgLights2, kjgLay, KJ_beamH_shape, KJ_beamDrawn]
[((kjgBurn call kjgMax) >= 0.9) && ((kjgBurn call kjgMax) <= 2), "burn: every fin lit while it burns (0.9 to 2)"] call kjChk
[(!KJ_beamAimNative) || (kjgKicks2 >= 3), "recoil: it shoves him while it burns (3 kicks or more)"] call kjChk
[(kjgLay select 2) >= 11, "beam: the glow next to the core is 11 m or more (round 1: 7)"] call kjChk
triSetView kjgV2
triSimUntil { (KJ_beamStrikes >= 2) || (KJ_beamPhase != "fire") || (time > kjgTf + 25) }
triSimFrames 6
triScreenshot "g06_strike_2"
triSimUntil { (KJ_beamStrikes >= 3) || (KJ_beamPhase != "fire") || (time > kjgTf + 25) }
triSimFrames 6
triScreenshot "g07_strike_3"
triSimUntil { time > (((KJ_beamStrikeLog select ((count KJ_beamStrikeLog) - 1)) select 0) + 2.5) }
triSetView kjgRow
triSimFrames 3
triScreenshot "g07b_row_strike_3_plus_2s"
triSetView kjgV2
triSimUntil { (KJ_beamPhase in ["cutoff", "roar", "spent", "idle"]) || (time > kjgTf + 40) }
if (true) then { kjgTc = KJ_beamCutAt }
triSetView kjgV2
setAccTime 0
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_00"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_01"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_02"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_03"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_04"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g08_cut_05"
setAccTime 1
triSimUntil { time > kjgTc + 0.7 }
if (true) then { kjgCutFins = [] + KJ_finsNow; kjgSegsLeft = count KJ_beamSegs }
logInfo format ["KJG cut at %1 (%2 s after the ignition): strikes %3, fins 0.7 s later %4, pieces left %5", kjgTc, kjgTc - kjgTf, KJ_beamStrikeLog, kjgCutFins, kjgSegsLeft]
[(kjgTc - kjgTf) > 4, "sweep: it burned a while before the cut (over 4 s)"] call kjChk
[KJ_beamStrikes >= 3, "sweep: it struck the three houses"] call kjChk
[kjgSegsLeft == 0, "cut: the breath is gone (no piece left)"] call kjChk
[((kjgCutFins call kjgMax) < 0.8) && ((kjgCutFins call kjgMax) > 0.25), "cut: the fins fall fast to an afterglow (0.25 to 0.8 within 0.7 s)"] call kjChk
// the roar, then the closing dim (frames every 2 s from the v2 camera)
triSimUntil { (KJ_beamRoarAt > 0) || (time > kjgTc + 6) }
triSimUntil { time > (KJ_beamRoarAt + 1.5) }
if (true) then { kjgRoarFins = [] + KJ_finsNow }
triSetView kjgV2
triSimFrames 3
triScreenshot "g09_roar"
[(KJ_beamRoarAt > 0) && (KJ_roarCount > kjgRoars0), "roar: he roared after the cut"] call kjChk
[(kjgRoarFins call kjgMax) > 0.2, "roar: the fins keep their afterglow through the roar (over 0.2)"] call kjChk
triSimUntil { (KJ_beamPhase in ["spent", "idle"]) || (time > kjgTc + 30) }
if (true) then { kjgT3 = time; kjgSpent0 = [] + KJ_finsNow }
logInfo format ["KJG spent at %1, fins %2", kjgT3, kjgSpent0]
triSimUntil { time > kjgT3 + 2 }
triScreenshot "g10_close_00"
triSimUntil { time > kjgT3 + 4 }
triScreenshot "g10_close_01"
triSimUntil { time > kjgT3 + 6 }
triScreenshot "g10_close_02"
triSimUntil { time > kjgT3 + 8 }
triScreenshot "g10_close_03"
triSimUntil { time > kjgT3 + 10 }
triScreenshot "g10_close_04"
triSimUntil { time > kjgT3 + 12 }
triScreenshot "g10_close_05"
if (true) then { kjgCloseUp = 0; kjgLastB7 = -1; kjgClose = []; { if (((_x select 0) > kjgT3) && ((_x select 1) == "spent")) then { kjgClose = kjgClose + [_x select 3]; if ((kjgLastB7 >= 0) && ((_x select 3) > (kjgLastB7 + 0.02))) then { kjgCloseUp = kjgCloseUp + 1 }; kjgLastB7 = _x select 3 } } forEach KJ_finsTrace }
logInfo format ["KJG closing dim: %1 samples, band 7 rose %2 times (the last weak pulse), from %3", count kjgClose, kjgCloseUp, kjgSpent0]
[kjgCloseUp >= 2, "close: one last weak pulse runs up the fins as they dim"] call kjChk
triSimUntil { time > kjgT3 + KJG_COOL + 1.5 }
[(KJ_finsNow call kjgMax) < 0.05, "close: the fins are stone again after the slow dim"] call kjChk

// ---- 2. destruction: every house broke, no field fires, the fires live and die -------------------------
triSetView kjgRow
triSimFrames 4
triScreenshot "g11_row_after"
triSetView kjgV2
triSimFrames 3
triScreenshot "g12_v2_after"
if (true) then { kjgDown = { (getDammage _x) >= 1 } count kjgPath; kjgLean = 0; if (!(isNil "KJ_beamBroken")) then { kjgLean = { _x in KJ_beamBroken } count kjgPath } }
logInfo format ["KJG houses: down %1 of 3, leaning (broken) %2 of 3, all broken %3", kjgDown, kjgLean, if (isNil "KJ_beamBroken") then { [] } else { KJ_beamBroken }]
{ logInfo format ["KJG building after: %1 %2 damage %3", _x, typeOf _x, getDammage _x] } forEach kjgB0
[kjgDown == 3, "destruction: all three houses of the path are destroyed"] call kjChk
[kjgLean == 3, "destruction: all three lean over (they read as broken, not standing whole)"] call kjChk
// fires: logged only (owner 2026-11-26: how fires look, move and burn is the fire-spread branch's; the round 1
// fire is kept as it was, so this test no longer checks fire distances or lifetimes)
if (true) then { kjgFar = []; { private ["_p", "_n"]; _p = _x select 1; _n = 1000000; { private ["_q", "_d"]; _q = getPos _x; _d = sqrt ((((_q select 0) - (_p select 0)) ^ 2) + (((_q select 1) - (_p select 1)) ^ 2)); if (_d < _n) then { _n = _d } } forEach kjgPath; if (_n > 30) then { kjgFar = kjgFar + [[_p, _n]] } } forEach KJ_beamSites }
logInfo format ["KJG fires: %1 sites, ignitions %2, far from the houses %3, sites %4", count KJ_beamSites, count KJ_beamIgnitions, kjgFar, KJ_beamSites]
logInfo format ["KJG out: kills %1 wrecks %2 razed %3 fires %4 strikes %5 kicks %6", KJ_beamKills, KJ_beamWrecks, KJ_beamRazed, KJ_beamFires, KJ_beamStrikeLog, KJ_beamKickLog]
triSimFrames 30
logInfo format ["KJG end: states %1, moves %2, band calls %3", KJT_states, KJT_moves, KJ_bandCalls]
logInfo format ["KJG RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
