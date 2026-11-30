// ============================================================================
//  [garagon] The review clip: one still camera, one continuous take at 1x.
//  Written by gen_gvclip.py (stage v3; edit that, not this file).
//  Garagon walks from GV_start toward GV_plant, plants, gets the beam order
//  (the brain's beat, the fin waves, the breath along GV_path). Stepped
//  capture, 0.033 s of game time a frame. Quiet: nobody fires, --nosound.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
call compile preprocessFile "kjd_params.sqf"
if (isNil "GV_hour") then { GV_hour = 18.45 }
if (isNil "GV_day") then { GV_day = 10 }
if (isNil "GV_month") then { GV_month = 6 }
if (isNil "GV_oc") then { GV_oc = 0 }
if (isNil "GV_fog") then { GV_fog = 0 }
if (isNil "GV_vd") then { GV_vd = 2500 }
if (isNil "GV_start") then { GV_start = [4837, 4110.6] }
if (isNil "GV_dir0") then { GV_dir0 = 181.2 }
if (isNil "GV_plant") then { GV_plant = [4836.6, 4092] }
if (isNil "GV_recFrom") then { GV_recFrom = 8.9 }
if (isNil "GV_stopEarly") then { GV_stopEarly = 15.6 }
if (isNil "GV_tgt") then { GV_tgt = [4834.5, 3995.1, 6] }
if (isNil "GV_path") then { GV_path = [[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996]] }
if (isNil "GV_cam") then { GV_cam = [4940, 4070, 8, 4821.2, 4053.3, 27] }
if (isNil "GV_fov") then { GV_fov = 0.75 }
if (isNil "GV_skipRoar") then { GV_skipRoar = false }
if (isNil "GV_shake") then { GV_shake = true }
if (isNil "GV_smokeEvery") then { GV_smokeEvery = 0 }
if (isNil "GV_rim") then { GV_rim = 0.9 }
if (isNil "GV_rimW") then { GV_rimW = 0.25 }
setDate [1985, GV_month, GV_day, GV_hour - (GV_hour mod 1), (GV_hour mod 1) * 60]
0 setOvercast GV_oc
0 setFog GV_fog
setViewDistance GV_vd
showCinemaBorder false
triEnableShadows
triCaptureAtPresent true
if (!GV_shake) then { KJR_SHAKE_FULL = 0.01; KJR_SHAKE_R = 0.02 }
// the street lamps stutter while he is near (KJR_FLICKER_R): on film each stutter steps the whole ground
// 20 to 46 of 255 in one frame (clip1). Off, as the Dedushka shoot did.
KJR_FLICKER_R = 0
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [GV_start select 0, GV_start select 1, 0]
"UDGaragon" createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
gvOverride = { if (!GV_shake) then { KJ_beamT_shake = [0, 0, 0, 0] }; if (!(isNil "GV_still")) then { KJ_beamT_still = GV_still }; if (!(isNil "GV_smokeEvery")) then { KJ_beamT_smokeEvery = GV_smokeEvery }; if (!(isNil "GV_lightDay")) then { KJ_beamT_lightDay = GV_lightDay } }
if (true) then { kaiju setDir GV_dir0; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = gvOverride; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
// [v3] the engine's rim light (kjVersion 5): a warm rim from the sun behind him, narrow so the hide stays grey-purple
if ((!(isNil "GV_rim")) && KJ_native && (KJ_engineVersion >= 5)) then { call compile format ["kjSet [kaiju, ""rimLight"", %1]; kjSet [kaiju, ""rimWidth"", %2]", GV_rim, GV_rimW] }
if (!(isNil "GV_rim")) then { logInfo format ["GV rim: %1 width %2 (engine %3)", GV_rim, GV_rimW, KJ_engineVersion] }
[kaiju] exec "kj\brain\watch.sqs"
// the eye's accommodation starts from the mission's 11:00 and needs most of a minute of game time to settle
if (isNil "GV_settle") then { GV_settle = 60 }
triSimUntil { time > GV_settle }
gvProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
gvGnd = { gvProbe setPos [_this select 0, _this select 1, 0]; (getPosASL gvProbe) select 2 }
// the houses of the path: the heaviest static within 9 m of each place (a house is 10 t and up)
gvHouseAt = { private ["_b", "_m", "_d", "_p"]; _b = objNull; _m = 9999; { if (((getMass _x) >= 10000) and (("Forest" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0)) then { _p = getPos _x; _d = (((_p select 0) - (_this select 0)) * ((_p select 0) - (_this select 0))) + (((_p select 1) - (_this select 1)) * ((_p select 1) - (_this select 1))); if (_d < _m) then { _b = _x; _m = _d } } } forEach (nearestObjects [[_this select 0, _this select 1, 0], [], 9]); _b }
if (true) then { gvPathObjs = []; { private ["_h"]; _h = _x call gvHouseAt; if (isNull _h) then { gvPathObjs = gvPathObjs + [[_x select 0, _x select 1]] } else { gvPathObjs = gvPathObjs + [_h] } } forEach GV_path }
logInfo format ["GV path: %1 -> %2", GV_path, gvPathObjs]

gvCam = "camera" camCreate [GV_cam select 0, GV_cam select 1, 30]
gvCam cameraEffect ["internal", "back"]
showCinemaBorder false
enableRadio false
if (true) then { gvCam camSetTarget [GV_cam select 3, GV_cam select 4, 20]; gvCam camSetFov GV_fov; gvCam camCommit 0 }
if (true) then { gvG0 = [GV_cam select 0, GV_cam select 1] call gvGnd; gvGa = [GV_cam select 3, GV_cam select 4] call gvGnd; gvView = [GV_cam select 0, gvG0 + (GV_cam select 2), GV_cam select 1, (GV_cam select 3) - (GV_cam select 0), (gvGa + (GV_cam select 5)) - (gvG0 + (GV_cam select 2)), (GV_cam select 4) - (GV_cam select 1)] }
if (isNil "KJ_beamPhase") then { KJ_beamPhase = "" }
if (isNil "KJ_beamCharge") then { KJ_beamCharge = 0 }
if (isNil "KJ_finsNow") then { KJ_finsNow = [] }
if (isNil "KJ_finsWaves") then { KJ_finsWaves = 0 }
// the walk line: unit vector from the start to the plant point, its length, the goal 200 m past it
if (true) then { gvDx = (GV_plant select 0) - (GV_start select 0); gvDy = (GV_plant select 1) - (GV_start select 1); gvL = sqrt (gvDx * gvDx + gvDy * gvDy); gvUx = gvDx / gvL; gvUy = gvDy / gvL; gvGoal = [(GV_plant select 0) + 200 * gvUx, (GV_plant select 1) + 200 * gvUy, 0] }
gvProg = { (((getPos kaiju) select 0) - (GV_start select 0)) * gvUx + (((getPos kaiju) select 1) - (GV_start select 1)) * gvUy }
logInfo format ["GV start: creature %1, native %2 (version %3), hour %4, at %5, cam %6 view %7 fov %8, walk %9 m to %10, take from %11 m", typeOf kaiju, KJ_native, KJ_engineVersion, daytime, getPos kaiju, GV_cam, gvView, GV_fov, gvL, GV_plant, GV_recFrom]
triSetView gvView
triSimFrames 8
triScreenshot "0000_warmup_discard"
// ---- he walks: the order is given at normal speed, the take starts once he is under way
gvOrdered = false
if (true) then { KJ_brainOrder = ["drawn", gvGoal] }
if (true) then { gvT0 = time }
// [v3] the beam order may fall in the pre-roll (BRAIN's recipe: in stride 1, before the take starts in stride 2)
if (true) then { gvPre = GV_recFrom; if ((gvL - GV_stopEarly) < gvPre) then { gvPre = gvL - GV_stopEarly } }
triSimUntil { ((call gvProg) > gvPre) || (time > gvT0 + 90) }
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame pre, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triSimUntil { ((call gvProg) > GV_recFrom) || (time > gvT0 + 90) }
logInfo format ["GV under way: %1 m after %2 s, at %3, move %4, state %5", call gvProg, time - gvT0, getPos kaiju, getMove kaiju, KJ_state]
triSetView gvView
call { gvNop = 0; setAccTime 0 }
// the stepped clock: every frame advances game time by exactly GV_dt. AppIdle's step is the wall time since
// its last call, capped at 0.3 s, times the acc time. A tick at acc (missing / 0.3) therefore never passes
// the goal; when the wall wait was under 0.3 s it falls short, the wait (gvW frames of the render-only pump)
// is doubled and another tick tops the frame up. Clear-only wait frames ran anywhere from about 1000 to
// 6300 fps on 2026-11-23 (clipv2, clipv2b), so no fixed wait is safe. Game time counts whole ms and a tick's
// share is rounded (steptest2: asking half a ms extra gave 0.032 / 0.034 pairs), so the tick asks for exactly what
// is missing.
if (isNil "GV_dt") then { GV_dt = 0.033 }
gvW = 60
gvTopUps = 0
gvWait = { private ["_n"]; _n = gvW; while { _n > 0 } do { if (_n > 600) then { triWaitFrames 600 } else { triWaitFrames _n }; _n = _n - 600 } }
gvStep = { private ["_goal", "_i"]; gvK = gvK + 1; _goal = gvClock + gvK * GV_dt; _i = 0; while { ((_goal - time) > 0.0005) && (_i < 12) } do { call gvWait; setAccTime ((_goal - time) / 0.3); triSimFrames 1; setAccTime 0; _i = _i + 1; if ((_goal - time) > 0.0005) then { gvW = gvW * 2; if (gvW > 6000) then { gvW = 6000 }; gvTopUps = gvTopUps + 1 } }; if (_i == 1) then { gvW = gvW * 0.98; if (gvW < 30) then { gvW = 30 } } }
gvClock = time
gvK = 0
call gvStep
logInfo format ["GVF 0 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 0, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0000"
call gvStep
logInfo format ["GVF 1 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0001"
call gvStep
logInfo format ["GVF 2 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 2, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0002"
call gvStep
logInfo format ["GVF 3 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 3, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0003"
call gvStep
logInfo format ["GVF 4 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 4, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0004"
call gvStep
logInfo format ["GVF 5 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 5, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0005"
call gvStep
logInfo format ["GVF 6 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 6, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0006"
call gvStep
logInfo format ["GVF 7 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 7, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0007"
call gvStep
logInfo format ["GVF 8 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 8, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0008"
call gvStep
logInfo format ["GVF 9 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 9, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0009"
call gvStep
logInfo format ["GVF 10 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 10, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0010"
call gvStep
logInfo format ["GVF 11 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 11, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0011"
call gvStep
logInfo format ["GVF 12 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 12, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0012"
call gvStep
logInfo format ["GVF 13 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 13, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0013"
call gvStep
logInfo format ["GVF 14 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 14, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0014"
call gvStep
logInfo format ["GVF 15 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 15, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0015"
call gvStep
logInfo format ["GVF 16 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 16, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0016"
call gvStep
logInfo format ["GVF 17 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 17, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0017"
call gvStep
logInfo format ["GVF 18 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 18, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0018"
call gvStep
logInfo format ["GVF 19 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 19, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0019"
call gvStep
logInfo format ["GVF 20 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 20, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0020"
call gvStep
logInfo format ["GVF 21 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 21, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0021"
call gvStep
logInfo format ["GVF 22 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 22, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0022"
call gvStep
logInfo format ["GVF 23 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 23, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0023"
call gvStep
logInfo format ["GVF 24 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 24, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0024"
call gvStep
logInfo format ["GVF 25 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 25, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0025"
call gvStep
logInfo format ["GVF 26 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 26, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0026"
call gvStep
logInfo format ["GVF 27 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 27, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0027"
call gvStep
logInfo format ["GVF 28 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 28, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0028"
call gvStep
logInfo format ["GVF 29 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 29, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0029"
call gvStep
logInfo format ["GVF 30 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 30, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0030"
call gvStep
logInfo format ["GVF 31 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 31, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0031"
call gvStep
logInfo format ["GVF 32 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 32, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0032"
call gvStep
logInfo format ["GVF 33 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 33, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0033"
call gvStep
logInfo format ["GVF 34 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 34, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0034"
call gvStep
logInfo format ["GVF 35 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 35, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0035"
call gvStep
logInfo format ["GVF 36 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 36, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0036"
call gvStep
logInfo format ["GVF 37 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 37, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0037"
call gvStep
logInfo format ["GVF 38 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 38, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0038"
call gvStep
logInfo format ["GVF 39 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 39, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0039"
call gvStep
logInfo format ["GVF 40 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 40, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0040"
call gvStep
logInfo format ["GVF 41 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 41, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0041"
call gvStep
logInfo format ["GVF 42 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 42, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0042"
call gvStep
logInfo format ["GVF 43 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 43, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0043"
call gvStep
logInfo format ["GVF 44 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 44, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0044"
call gvStep
logInfo format ["GVF 45 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 45, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0045"
call gvStep
logInfo format ["GVF 46 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 46, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0046"
call gvStep
logInfo format ["GVF 47 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 47, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0047"
call gvStep
logInfo format ["GVF 48 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 48, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0048"
call gvStep
logInfo format ["GVF 49 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 49, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0049"
call gvStep
logInfo format ["GVF 50 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 50, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0050"
call gvStep
logInfo format ["GVF 51 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 51, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0051"
call gvStep
logInfo format ["GVF 52 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 52, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0052"
call gvStep
logInfo format ["GVF 53 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 53, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0053"
call gvStep
logInfo format ["GVF 54 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 54, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0054"
call gvStep
logInfo format ["GVF 55 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 55, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0055"
call gvStep
logInfo format ["GVF 56 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 56, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0056"
call gvStep
logInfo format ["GVF 57 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 57, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0057"
call gvStep
logInfo format ["GVF 58 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 58, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0058"
call gvStep
logInfo format ["GVF 59 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 59, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0059"
call gvStep
logInfo format ["GVF 60 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 60, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0060"
call gvStep
logInfo format ["GVF 61 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 61, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0061"
call gvStep
logInfo format ["GVF 62 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 62, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0062"
call gvStep
logInfo format ["GVF 63 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 63, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0063"
call gvStep
logInfo format ["GVF 64 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 64, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0064"
call gvStep
logInfo format ["GVF 65 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 65, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0065"
call gvStep
logInfo format ["GVF 66 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 66, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0066"
call gvStep
logInfo format ["GVF 67 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 67, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0067"
call gvStep
logInfo format ["GVF 68 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 68, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0068"
call gvStep
logInfo format ["GVF 69 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 69, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0069"
call gvStep
logInfo format ["GVF 70 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 70, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0070"
call gvStep
logInfo format ["GVF 71 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 71, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0071"
call gvStep
logInfo format ["GVF 72 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 72, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0072"
call gvStep
logInfo format ["GVF 73 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 73, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0073"
call gvStep
logInfo format ["GVF 74 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 74, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0074"
call gvStep
logInfo format ["GVF 75 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 75, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0075"
call gvStep
logInfo format ["GVF 76 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 76, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0076"
call gvStep
logInfo format ["GVF 77 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 77, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0077"
call gvStep
logInfo format ["GVF 78 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 78, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0078"
call gvStep
logInfo format ["GVF 79 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 79, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0079"
call gvStep
logInfo format ["GVF 80 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 80, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0080"
call gvStep
logInfo format ["GVF 81 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 81, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0081"
call gvStep
logInfo format ["GVF 82 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 82, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0082"
call gvStep
logInfo format ["GVF 83 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 83, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0083"
call gvStep
logInfo format ["GVF 84 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 84, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0084"
call gvStep
logInfo format ["GVF 85 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 85, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0085"
call gvStep
logInfo format ["GVF 86 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 86, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0086"
call gvStep
logInfo format ["GVF 87 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 87, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0087"
call gvStep
logInfo format ["GVF 88 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 88, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0088"
call gvStep
logInfo format ["GVF 89 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 89, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0089"
call gvStep
logInfo format ["GVF 90 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 90, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0090"
call gvStep
logInfo format ["GVF 91 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 91, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0091"
call gvStep
logInfo format ["GVF 92 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 92, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0092"
call gvStep
logInfo format ["GVF 93 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 93, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0093"
call gvStep
logInfo format ["GVF 94 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 94, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0094"
call gvStep
logInfo format ["GVF 95 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 95, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0095"
call gvStep
logInfo format ["GVF 96 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 96, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0096"
call gvStep
logInfo format ["GVF 97 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 97, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0097"
call gvStep
logInfo format ["GVF 98 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 98, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0098"
call gvStep
logInfo format ["GVF 99 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 99, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0099"
call gvStep
logInfo format ["GVF 100 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 100, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0100"
call gvStep
logInfo format ["GVF 101 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 101, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0101"
call gvStep
logInfo format ["GVF 102 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 102, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0102"
call gvStep
logInfo format ["GVF 103 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 103, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0103"
call gvStep
logInfo format ["GVF 104 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 104, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0104"
call gvStep
logInfo format ["GVF 105 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 105, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0105"
call gvStep
logInfo format ["GVF 106 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 106, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0106"
call gvStep
logInfo format ["GVF 107 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 107, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0107"
call gvStep
logInfo format ["GVF 108 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 108, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0108"
call gvStep
logInfo format ["GVF 109 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 109, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0109"
call gvStep
logInfo format ["GVF 110 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 110, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0110"
call gvStep
logInfo format ["GVF 111 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 111, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0111"
call gvStep
logInfo format ["GVF 112 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 112, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0112"
call gvStep
logInfo format ["GVF 113 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 113, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0113"
call gvStep
logInfo format ["GVF 114 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 114, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0114"
call gvStep
logInfo format ["GVF 115 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 115, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0115"
call gvStep
logInfo format ["GVF 116 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 116, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0116"
call gvStep
logInfo format ["GVF 117 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 117, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0117"
call gvStep
logInfo format ["GVF 118 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 118, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0118"
call gvStep
logInfo format ["GVF 119 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 119, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0119"
call gvStep
logInfo format ["GVF 120 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 120, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0120"
call gvStep
logInfo format ["GVF 121 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 121, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0121"
call gvStep
logInfo format ["GVF 122 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 122, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0122"
call gvStep
logInfo format ["GVF 123 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 123, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0123"
call gvStep
logInfo format ["GVF 124 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 124, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0124"
call gvStep
logInfo format ["GVF 125 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 125, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0125"
call gvStep
logInfo format ["GVF 126 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 126, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0126"
call gvStep
logInfo format ["GVF 127 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 127, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0127"
call gvStep
logInfo format ["GVF 128 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 128, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0128"
call gvStep
logInfo format ["GVF 129 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 129, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0129"
call gvStep
logInfo format ["GVF 130 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 130, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0130"
call gvStep
logInfo format ["GVF 131 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 131, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0131"
call gvStep
logInfo format ["GVF 132 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 132, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0132"
call gvStep
logInfo format ["GVF 133 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 133, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0133"
call gvStep
logInfo format ["GVF 134 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 134, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0134"
call gvStep
logInfo format ["GVF 135 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 135, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0135"
call gvStep
logInfo format ["GVF 136 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 136, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0136"
call gvStep
logInfo format ["GVF 137 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 137, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0137"
call gvStep
logInfo format ["GVF 138 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 138, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0138"
call gvStep
logInfo format ["GVF 139 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 139, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0139"
call gvStep
logInfo format ["GVF 140 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 140, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0140"
call gvStep
logInfo format ["GVF 141 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 141, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0141"
call gvStep
logInfo format ["GVF 142 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 142, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0142"
call gvStep
logInfo format ["GVF 143 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 143, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0143"
call gvStep
logInfo format ["GVF 144 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 144, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0144"
call gvStep
logInfo format ["GVF 145 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 145, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0145"
call gvStep
logInfo format ["GVF 146 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 146, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0146"
call gvStep
logInfo format ["GVF 147 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 147, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0147"
call gvStep
logInfo format ["GVF 148 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 148, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0148"
call gvStep
logInfo format ["GVF 149 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 149, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0149"
call gvStep
logInfo format ["GVF 150 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 150, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0150"
call gvStep
logInfo format ["GVF 151 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 151, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0151"
call gvStep
logInfo format ["GVF 152 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 152, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0152"
call gvStep
logInfo format ["GVF 153 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 153, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0153"
call gvStep
logInfo format ["GVF 154 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 154, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0154"
call gvStep
logInfo format ["GVF 155 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 155, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0155"
call gvStep
logInfo format ["GVF 156 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 156, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0156"
call gvStep
logInfo format ["GVF 157 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 157, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0157"
call gvStep
logInfo format ["GVF 158 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 158, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0158"
call gvStep
logInfo format ["GVF 159 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 159, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0159"
call gvStep
logInfo format ["GVF 160 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 160, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0160"
call gvStep
logInfo format ["GVF 161 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 161, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0161"
call gvStep
logInfo format ["GVF 162 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 162, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0162"
call gvStep
logInfo format ["GVF 163 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 163, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0163"
call gvStep
logInfo format ["GVF 164 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 164, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0164"
call gvStep
logInfo format ["GVF 165 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 165, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0165"
call gvStep
logInfo format ["GVF 166 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 166, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0166"
call gvStep
logInfo format ["GVF 167 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 167, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0167"
call gvStep
logInfo format ["GVF 168 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 168, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0168"
call gvStep
logInfo format ["GVF 169 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 169, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0169"
call gvStep
logInfo format ["GVF 170 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 170, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0170"
call gvStep
logInfo format ["GVF 171 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 171, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0171"
call gvStep
logInfo format ["GVF 172 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 172, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0172"
call gvStep
logInfo format ["GVF 173 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 173, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0173"
call gvStep
logInfo format ["GVF 174 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 174, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0174"
call gvStep
logInfo format ["GVF 175 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 175, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0175"
call gvStep
logInfo format ["GVF 176 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 176, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0176"
call gvStep
logInfo format ["GVF 177 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 177, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0177"
call gvStep
logInfo format ["GVF 178 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 178, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0178"
call gvStep
logInfo format ["GVF 179 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 179, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0179"
call gvStep
logInfo format ["GVF 180 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 180, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0180"
call gvStep
logInfo format ["GVF 181 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 181, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0181"
call gvStep
logInfo format ["GVF 182 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 182, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0182"
call gvStep
logInfo format ["GVF 183 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 183, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0183"
call gvStep
logInfo format ["GVF 184 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 184, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0184"
call gvStep
logInfo format ["GVF 185 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 185, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0185"
call gvStep
logInfo format ["GVF 186 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 186, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0186"
call gvStep
logInfo format ["GVF 187 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 187, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0187"
call gvStep
logInfo format ["GVF 188 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 188, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0188"
call gvStep
logInfo format ["GVF 189 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 189, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0189"
call gvStep
logInfo format ["GVF 190 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 190, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0190"
call gvStep
logInfo format ["GVF 191 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 191, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0191"
call gvStep
logInfo format ["GVF 192 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 192, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0192"
call gvStep
logInfo format ["GVF 193 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 193, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0193"
call gvStep
logInfo format ["GVF 194 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 194, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0194"
call gvStep
logInfo format ["GVF 195 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 195, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0195"
call gvStep
logInfo format ["GVF 196 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 196, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0196"
call gvStep
logInfo format ["GVF 197 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 197, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0197"
call gvStep
logInfo format ["GVF 198 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 198, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0198"
call gvStep
logInfo format ["GVF 199 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 199, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0199"
call gvStep
logInfo format ["GVF 200 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 200, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0200"
call gvStep
logInfo format ["GVF 201 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 201, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0201"
call gvStep
logInfo format ["GVF 202 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 202, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0202"
call gvStep
logInfo format ["GVF 203 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 203, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0203"
call gvStep
logInfo format ["GVF 204 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 204, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0204"
call gvStep
logInfo format ["GVF 205 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 205, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0205"
call gvStep
logInfo format ["GVF 206 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 206, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0206"
call gvStep
logInfo format ["GVF 207 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 207, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0207"
call gvStep
logInfo format ["GVF 208 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 208, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0208"
call gvStep
logInfo format ["GVF 209 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 209, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0209"
call gvStep
logInfo format ["GVF 210 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 210, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0210"
call gvStep
logInfo format ["GVF 211 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 211, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0211"
call gvStep
logInfo format ["GVF 212 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 212, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0212"
call gvStep
logInfo format ["GVF 213 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 213, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0213"
call gvStep
logInfo format ["GVF 214 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 214, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0214"
call gvStep
logInfo format ["GVF 215 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 215, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0215"
call gvStep
logInfo format ["GVF 216 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 216, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0216"
call gvStep
logInfo format ["GVF 217 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 217, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0217"
call gvStep
logInfo format ["GVF 218 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 218, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0218"
call gvStep
logInfo format ["GVF 219 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 219, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0219"
call gvStep
logInfo format ["GVF 220 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 220, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0220"
call gvStep
logInfo format ["GVF 221 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 221, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0221"
call gvStep
logInfo format ["GVF 222 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 222, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0222"
call gvStep
logInfo format ["GVF 223 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 223, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0223"
call gvStep
logInfo format ["GVF 224 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 224, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0224"
call gvStep
logInfo format ["GVF 225 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 225, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0225"
call gvStep
logInfo format ["GVF 226 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 226, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0226"
call gvStep
logInfo format ["GVF 227 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 227, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0227"
call gvStep
logInfo format ["GVF 228 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 228, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0228"
call gvStep
logInfo format ["GVF 229 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 229, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0229"
call gvStep
logInfo format ["GVF 230 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 230, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0230"
call gvStep
logInfo format ["GVF 231 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 231, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0231"
call gvStep
logInfo format ["GVF 232 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 232, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0232"
call gvStep
logInfo format ["GVF 233 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 233, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0233"
call gvStep
logInfo format ["GVF 234 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 234, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0234"
call gvStep
logInfo format ["GVF 235 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 235, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0235"
call gvStep
logInfo format ["GVF 236 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 236, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0236"
call gvStep
logInfo format ["GVF 237 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 237, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0237"
call gvStep
logInfo format ["GVF 238 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 238, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0238"
call gvStep
logInfo format ["GVF 239 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 239, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0239"
call gvStep
logInfo format ["GVF 240 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 240, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0240"
call gvStep
logInfo format ["GVF 241 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 241, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0241"
call gvStep
logInfo format ["GVF 242 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 242, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0242"
call gvStep
logInfo format ["GVF 243 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 243, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0243"
call gvStep
logInfo format ["GVF 244 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 244, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0244"
call gvStep
logInfo format ["GVF 245 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 245, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0245"
call gvStep
logInfo format ["GVF 246 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 246, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0246"
call gvStep
logInfo format ["GVF 247 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 247, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0247"
call gvStep
logInfo format ["GVF 248 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 248, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0248"
call gvStep
logInfo format ["GVF 249 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 249, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0249"
call gvStep
logInfo format ["GVF 250 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 250, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0250"
call gvStep
logInfo format ["GVF 251 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 251, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0251"
call gvStep
logInfo format ["GVF 252 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 252, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0252"
call gvStep
logInfo format ["GVF 253 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 253, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0253"
call gvStep
logInfo format ["GVF 254 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 254, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0254"
call gvStep
logInfo format ["GVF 255 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 255, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0255"
call gvStep
logInfo format ["GVF 256 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 256, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0256"
call gvStep
logInfo format ["GVF 257 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 257, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0257"
call gvStep
logInfo format ["GVF 258 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 258, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0258"
call gvStep
logInfo format ["GVF 259 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 259, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0259"
call gvStep
logInfo format ["GVF 260 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 260, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0260"
call gvStep
logInfo format ["GVF 261 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 261, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0261"
call gvStep
logInfo format ["GVF 262 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 262, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0262"
call gvStep
logInfo format ["GVF 263 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 263, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0263"
call gvStep
logInfo format ["GVF 264 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 264, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0264"
call gvStep
logInfo format ["GVF 265 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 265, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0265"
call gvStep
logInfo format ["GVF 266 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 266, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0266"
call gvStep
logInfo format ["GVF 267 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 267, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0267"
call gvStep
logInfo format ["GVF 268 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 268, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0268"
call gvStep
logInfo format ["GVF 269 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 269, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0269"
call gvStep
logInfo format ["GVF 270 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 270, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0270"
call gvStep
logInfo format ["GVF 271 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 271, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0271"
call gvStep
logInfo format ["GVF 272 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 272, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0272"
call gvStep
logInfo format ["GVF 273 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 273, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0273"
call gvStep
logInfo format ["GVF 274 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 274, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0274"
call gvStep
logInfo format ["GVF 275 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 275, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0275"
call gvStep
logInfo format ["GVF 276 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 276, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0276"
call gvStep
logInfo format ["GVF 277 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 277, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0277"
call gvStep
logInfo format ["GVF 278 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 278, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0278"
call gvStep
logInfo format ["GVF 279 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 279, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0279"
call gvStep
logInfo format ["GVF 280 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 280, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0280"
call gvStep
logInfo format ["GVF 281 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 281, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0281"
call gvStep
logInfo format ["GVF 282 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 282, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0282"
call gvStep
logInfo format ["GVF 283 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 283, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0283"
call gvStep
logInfo format ["GVF 284 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 284, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0284"
call gvStep
logInfo format ["GVF 285 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 285, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0285"
call gvStep
logInfo format ["GVF 286 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 286, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0286"
call gvStep
logInfo format ["GVF 287 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 287, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0287"
call gvStep
logInfo format ["GVF 288 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 288, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0288"
call gvStep
logInfo format ["GVF 289 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 289, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0289"
call gvStep
logInfo format ["GVF 290 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 290, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0290"
call gvStep
logInfo format ["GVF 291 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 291, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0291"
call gvStep
logInfo format ["GVF 292 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 292, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0292"
call gvStep
logInfo format ["GVF 293 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 293, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0293"
call gvStep
logInfo format ["GVF 294 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 294, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0294"
call gvStep
logInfo format ["GVF 295 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 295, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0295"
call gvStep
logInfo format ["GVF 296 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 296, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0296"
call gvStep
logInfo format ["GVF 297 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 297, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0297"
call gvStep
logInfo format ["GVF 298 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 298, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0298"
call gvStep
logInfo format ["GVF 299 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 299, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0299"
call gvStep
logInfo format ["GVF 300 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 300, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0300"
call gvStep
logInfo format ["GVF 301 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 301, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0301"
call gvStep
logInfo format ["GVF 302 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 302, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0302"
call gvStep
logInfo format ["GVF 303 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 303, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0303"
call gvStep
logInfo format ["GVF 304 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 304, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0304"
call gvStep
logInfo format ["GVF 305 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 305, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0305"
call gvStep
logInfo format ["GVF 306 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 306, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0306"
call gvStep
logInfo format ["GVF 307 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 307, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0307"
call gvStep
logInfo format ["GVF 308 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 308, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0308"
call gvStep
logInfo format ["GVF 309 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 309, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0309"
call gvStep
logInfo format ["GVF 310 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 310, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0310"
call gvStep
logInfo format ["GVF 311 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 311, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0311"
call gvStep
logInfo format ["GVF 312 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 312, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0312"
call gvStep
logInfo format ["GVF 313 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 313, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0313"
call gvStep
logInfo format ["GVF 314 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 314, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0314"
call gvStep
logInfo format ["GVF 315 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 315, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0315"
call gvStep
logInfo format ["GVF 316 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 316, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0316"
call gvStep
logInfo format ["GVF 317 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 317, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0317"
call gvStep
logInfo format ["GVF 318 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 318, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0318"
call gvStep
logInfo format ["GVF 319 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 319, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0319"
call gvStep
logInfo format ["GVF 320 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 320, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0320"
call gvStep
logInfo format ["GVF 321 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 321, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0321"
call gvStep
logInfo format ["GVF 322 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 322, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0322"
call gvStep
logInfo format ["GVF 323 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 323, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0323"
call gvStep
logInfo format ["GVF 324 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 324, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0324"
call gvStep
logInfo format ["GVF 325 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 325, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0325"
call gvStep
logInfo format ["GVF 326 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 326, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0326"
call gvStep
logInfo format ["GVF 327 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 327, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0327"
call gvStep
logInfo format ["GVF 328 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 328, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0328"
call gvStep
logInfo format ["GVF 329 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 329, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0329"
call gvStep
logInfo format ["GVF 330 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 330, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0330"
call gvStep
logInfo format ["GVF 331 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 331, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0331"
call gvStep
logInfo format ["GVF 332 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 332, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0332"
call gvStep
logInfo format ["GVF 333 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 333, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0333"
call gvStep
logInfo format ["GVF 334 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 334, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0334"
call gvStep
logInfo format ["GVF 335 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 335, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0335"
call gvStep
logInfo format ["GVF 336 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 336, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0336"
call gvStep
logInfo format ["GVF 337 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 337, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0337"
call gvStep
logInfo format ["GVF 338 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 338, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0338"
call gvStep
logInfo format ["GVF 339 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 339, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0339"
call gvStep
logInfo format ["GVF 340 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 340, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0340"
call gvStep
logInfo format ["GVF 341 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 341, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0341"
call gvStep
logInfo format ["GVF 342 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 342, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0342"
call gvStep
logInfo format ["GVF 343 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 343, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0343"
call gvStep
logInfo format ["GVF 344 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 344, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0344"
call gvStep
logInfo format ["GVF 345 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 345, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0345"
call gvStep
logInfo format ["GVF 346 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 346, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0346"
call gvStep
logInfo format ["GVF 347 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 347, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0347"
call gvStep
logInfo format ["GVF 348 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 348, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0348"
call gvStep
logInfo format ["GVF 349 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 349, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0349"
call gvStep
logInfo format ["GVF 350 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 350, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0350"
call gvStep
logInfo format ["GVF 351 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 351, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0351"
call gvStep
logInfo format ["GVF 352 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 352, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0352"
call gvStep
logInfo format ["GVF 353 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 353, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0353"
call gvStep
logInfo format ["GVF 354 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 354, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0354"
call gvStep
logInfo format ["GVF 355 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 355, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0355"
call gvStep
logInfo format ["GVF 356 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 356, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0356"
call gvStep
logInfo format ["GVF 357 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 357, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0357"
call gvStep
logInfo format ["GVF 358 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 358, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0358"
call gvStep
logInfo format ["GVF 359 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 359, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0359"
call gvStep
logInfo format ["GVF 360 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 360, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0360"
call gvStep
logInfo format ["GVF 361 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 361, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0361"
call gvStep
logInfo format ["GVF 362 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 362, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0362"
call gvStep
logInfo format ["GVF 363 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 363, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0363"
call gvStep
logInfo format ["GVF 364 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 364, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0364"
call gvStep
logInfo format ["GVF 365 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 365, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0365"
call gvStep
logInfo format ["GVF 366 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 366, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0366"
call gvStep
logInfo format ["GVF 367 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 367, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0367"
call gvStep
logInfo format ["GVF 368 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 368, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0368"
call gvStep
logInfo format ["GVF 369 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 369, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0369"
call gvStep
logInfo format ["GVF 370 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 370, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0370"
call gvStep
logInfo format ["GVF 371 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 371, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0371"
call gvStep
logInfo format ["GVF 372 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 372, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0372"
call gvStep
logInfo format ["GVF 373 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 373, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0373"
call gvStep
logInfo format ["GVF 374 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 374, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0374"
call gvStep
logInfo format ["GVF 375 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 375, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0375"
call gvStep
logInfo format ["GVF 376 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 376, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0376"
call gvStep
logInfo format ["GVF 377 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 377, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0377"
call gvStep
logInfo format ["GVF 378 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 378, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0378"
call gvStep
logInfo format ["GVF 379 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 379, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0379"
call gvStep
logInfo format ["GVF 380 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 380, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0380"
call gvStep
logInfo format ["GVF 381 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 381, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0381"
call gvStep
logInfo format ["GVF 382 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 382, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0382"
call gvStep
logInfo format ["GVF 383 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 383, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0383"
call gvStep
logInfo format ["GVF 384 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 384, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0384"
call gvStep
logInfo format ["GVF 385 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 385, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0385"
call gvStep
logInfo format ["GVF 386 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 386, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0386"
call gvStep
logInfo format ["GVF 387 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 387, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0387"
call gvStep
logInfo format ["GVF 388 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 388, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0388"
call gvStep
logInfo format ["GVF 389 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 389, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0389"
call gvStep
logInfo format ["GVF 390 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 390, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0390"
call gvStep
logInfo format ["GVF 391 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 391, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0391"
call gvStep
logInfo format ["GVF 392 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 392, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0392"
call gvStep
logInfo format ["GVF 393 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 393, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0393"
call gvStep
logInfo format ["GVF 394 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 394, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0394"
call gvStep
logInfo format ["GVF 395 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 395, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0395"
call gvStep
logInfo format ["GVF 396 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 396, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0396"
call gvStep
logInfo format ["GVF 397 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 397, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0397"
call gvStep
logInfo format ["GVF 398 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 398, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0398"
call gvStep
logInfo format ["GVF 399 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 399, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0399"
call gvStep
logInfo format ["GVF 400 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 400, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0400"
call gvStep
logInfo format ["GVF 401 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 401, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0401"
call gvStep
logInfo format ["GVF 402 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 402, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0402"
call gvStep
logInfo format ["GVF 403 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 403, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0403"
call gvStep
logInfo format ["GVF 404 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 404, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0404"
call gvStep
logInfo format ["GVF 405 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 405, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0405"
call gvStep
logInfo format ["GVF 406 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 406, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0406"
call gvStep
logInfo format ["GVF 407 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 407, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0407"
call gvStep
logInfo format ["GVF 408 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 408, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0408"
call gvStep
logInfo format ["GVF 409 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 409, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0409"
call gvStep
logInfo format ["GVF 410 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 410, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0410"
call gvStep
logInfo format ["GVF 411 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 411, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0411"
call gvStep
logInfo format ["GVF 412 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 412, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0412"
call gvStep
logInfo format ["GVF 413 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 413, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0413"
call gvStep
logInfo format ["GVF 414 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 414, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0414"
call gvStep
logInfo format ["GVF 415 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 415, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0415"
call gvStep
logInfo format ["GVF 416 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 416, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0416"
call gvStep
logInfo format ["GVF 417 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 417, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0417"
call gvStep
logInfo format ["GVF 418 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 418, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0418"
call gvStep
logInfo format ["GVF 419 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 419, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0419"
call gvStep
logInfo format ["GVF 420 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 420, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0420"
call gvStep
logInfo format ["GVF 421 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 421, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0421"
call gvStep
logInfo format ["GVF 422 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 422, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0422"
call gvStep
logInfo format ["GVF 423 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 423, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0423"
call gvStep
logInfo format ["GVF 424 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 424, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0424"
call gvStep
logInfo format ["GVF 425 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 425, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0425"
call gvStep
logInfo format ["GVF 426 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 426, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0426"
call gvStep
logInfo format ["GVF 427 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 427, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0427"
call gvStep
logInfo format ["GVF 428 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 428, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0428"
call gvStep
logInfo format ["GVF 429 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 429, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0429"
call gvStep
logInfo format ["GVF 430 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 430, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0430"
call gvStep
logInfo format ["GVF 431 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 431, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0431"
call gvStep
logInfo format ["GVF 432 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 432, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0432"
call gvStep
logInfo format ["GVF 433 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 433, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0433"
call gvStep
logInfo format ["GVF 434 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 434, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0434"
call gvStep
logInfo format ["GVF 435 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 435, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0435"
call gvStep
logInfo format ["GVF 436 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 436, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0436"
call gvStep
logInfo format ["GVF 437 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 437, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0437"
call gvStep
logInfo format ["GVF 438 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 438, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0438"
call gvStep
logInfo format ["GVF 439 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 439, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0439"
call gvStep
logInfo format ["GVF 440 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 440, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0440"
call gvStep
logInfo format ["GVF 441 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 441, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0441"
call gvStep
logInfo format ["GVF 442 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 442, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0442"
call gvStep
logInfo format ["GVF 443 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 443, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0443"
call gvStep
logInfo format ["GVF 444 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 444, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0444"
call gvStep
logInfo format ["GVF 445 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 445, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0445"
call gvStep
logInfo format ["GVF 446 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 446, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0446"
call gvStep
logInfo format ["GVF 447 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 447, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0447"
call gvStep
logInfo format ["GVF 448 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 448, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0448"
call gvStep
logInfo format ["GVF 449 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 449, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0449"
call gvStep
logInfo format ["GVF 450 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 450, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0450"
call gvStep
logInfo format ["GVF 451 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 451, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0451"
call gvStep
logInfo format ["GVF 452 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 452, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0452"
call gvStep
logInfo format ["GVF 453 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 453, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0453"
call gvStep
logInfo format ["GVF 454 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 454, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0454"
call gvStep
logInfo format ["GVF 455 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 455, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0455"
call gvStep
logInfo format ["GVF 456 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 456, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0456"
call gvStep
logInfo format ["GVF 457 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 457, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0457"
call gvStep
logInfo format ["GVF 458 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 458, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0458"
call gvStep
logInfo format ["GVF 459 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 459, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0459"
call gvStep
logInfo format ["GVF 460 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 460, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0460"
call gvStep
logInfo format ["GVF 461 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 461, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0461"
call gvStep
logInfo format ["GVF 462 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 462, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0462"
call gvStep
logInfo format ["GVF 463 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 463, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0463"
call gvStep
logInfo format ["GVF 464 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 464, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0464"
call gvStep
logInfo format ["GVF 465 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 465, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0465"
call gvStep
logInfo format ["GVF 466 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 466, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0466"
call gvStep
logInfo format ["GVF 467 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 467, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0467"
call gvStep
logInfo format ["GVF 468 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 468, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0468"
call gvStep
logInfo format ["GVF 469 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 469, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0469"
call gvStep
logInfo format ["GVF 470 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 470, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0470"
call gvStep
logInfo format ["GVF 471 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 471, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0471"
call gvStep
logInfo format ["GVF 472 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 472, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0472"
call gvStep
logInfo format ["GVF 473 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 473, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0473"
call gvStep
logInfo format ["GVF 474 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 474, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0474"
call gvStep
logInfo format ["GVF 475 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 475, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0475"
call gvStep
logInfo format ["GVF 476 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 476, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0476"
call gvStep
logInfo format ["GVF 477 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 477, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0477"
call gvStep
logInfo format ["GVF 478 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 478, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0478"
call gvStep
logInfo format ["GVF 479 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 479, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0479"
call gvStep
logInfo format ["GVF 480 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 480, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0480"
call gvStep
logInfo format ["GVF 481 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 481, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0481"
call gvStep
logInfo format ["GVF 482 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 482, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0482"
call gvStep
logInfo format ["GVF 483 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 483, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0483"
call gvStep
logInfo format ["GVF 484 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 484, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0484"
call gvStep
logInfo format ["GVF 485 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 485, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0485"
call gvStep
logInfo format ["GVF 486 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 486, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0486"
call gvStep
logInfo format ["GVF 487 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 487, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0487"
call gvStep
logInfo format ["GVF 488 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 488, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0488"
call gvStep
logInfo format ["GVF 489 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 489, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0489"
call gvStep
logInfo format ["GVF 490 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 490, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0490"
call gvStep
logInfo format ["GVF 491 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 491, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0491"
call gvStep
logInfo format ["GVF 492 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 492, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0492"
call gvStep
logInfo format ["GVF 493 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 493, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0493"
call gvStep
logInfo format ["GVF 494 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 494, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0494"
call gvStep
logInfo format ["GVF 495 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 495, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0495"
call gvStep
logInfo format ["GVF 496 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 496, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0496"
call gvStep
logInfo format ["GVF 497 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 497, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0497"
call gvStep
logInfo format ["GVF 498 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 498, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0498"
call gvStep
logInfo format ["GVF 499 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 499, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0499"
call gvStep
logInfo format ["GVF 500 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 500, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0500"
call gvStep
logInfo format ["GVF 501 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 501, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0501"
call gvStep
logInfo format ["GVF 502 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 502, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0502"
call gvStep
logInfo format ["GVF 503 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 503, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0503"
call gvStep
logInfo format ["GVF 504 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 504, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0504"
call gvStep
logInfo format ["GVF 505 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 505, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0505"
call gvStep
logInfo format ["GVF 506 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 506, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0506"
call gvStep
logInfo format ["GVF 507 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 507, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0507"
call gvStep
logInfo format ["GVF 508 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 508, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0508"
call gvStep
logInfo format ["GVF 509 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 509, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0509"
call gvStep
logInfo format ["GVF 510 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 510, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0510"
call gvStep
logInfo format ["GVF 511 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 511, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0511"
call gvStep
logInfo format ["GVF 512 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 512, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0512"
call gvStep
logInfo format ["GVF 513 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 513, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0513"
call gvStep
logInfo format ["GVF 514 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 514, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0514"
call gvStep
logInfo format ["GVF 515 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 515, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0515"
call gvStep
logInfo format ["GVF 516 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 516, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0516"
call gvStep
logInfo format ["GVF 517 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 517, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0517"
call gvStep
logInfo format ["GVF 518 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 518, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0518"
call gvStep
logInfo format ["GVF 519 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 519, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0519"
call gvStep
logInfo format ["GVF 520 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 520, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0520"
call gvStep
logInfo format ["GVF 521 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 521, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0521"
call gvStep
logInfo format ["GVF 522 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 522, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0522"
call gvStep
logInfo format ["GVF 523 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 523, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0523"
call gvStep
logInfo format ["GVF 524 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 524, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0524"
call gvStep
logInfo format ["GVF 525 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 525, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0525"
call gvStep
logInfo format ["GVF 526 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 526, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0526"
call gvStep
logInfo format ["GVF 527 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 527, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0527"
call gvStep
logInfo format ["GVF 528 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 528, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0528"
call gvStep
logInfo format ["GVF 529 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 529, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0529"
call gvStep
logInfo format ["GVF 530 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 530, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0530"
call gvStep
logInfo format ["GVF 531 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 531, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0531"
call gvStep
logInfo format ["GVF 532 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 532, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0532"
call gvStep
logInfo format ["GVF 533 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 533, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0533"
call gvStep
logInfo format ["GVF 534 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 534, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0534"
call gvStep
logInfo format ["GVF 535 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 535, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0535"
call gvStep
logInfo format ["GVF 536 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 536, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0536"
call gvStep
logInfo format ["GVF 537 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 537, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0537"
call gvStep
logInfo format ["GVF 538 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 538, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0538"
call gvStep
logInfo format ["GVF 539 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 539, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0539"
call gvStep
logInfo format ["GVF 540 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 540, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0540"
call gvStep
logInfo format ["GVF 541 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 541, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0541"
call gvStep
logInfo format ["GVF 542 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 542, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0542"
call gvStep
logInfo format ["GVF 543 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 543, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0543"
call gvStep
logInfo format ["GVF 544 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 544, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0544"
call gvStep
logInfo format ["GVF 545 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 545, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0545"
call gvStep
logInfo format ["GVF 546 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 546, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0546"
call gvStep
logInfo format ["GVF 547 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 547, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0547"
call gvStep
logInfo format ["GVF 548 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 548, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0548"
call gvStep
logInfo format ["GVF 549 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 549, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0549"
call gvStep
logInfo format ["GVF 550 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 550, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0550"
call gvStep
logInfo format ["GVF 551 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 551, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0551"
call gvStep
logInfo format ["GVF 552 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 552, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0552"
call gvStep
logInfo format ["GVF 553 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 553, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0553"
call gvStep
logInfo format ["GVF 554 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 554, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0554"
call gvStep
logInfo format ["GVF 555 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 555, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0555"
call gvStep
logInfo format ["GVF 556 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 556, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0556"
call gvStep
logInfo format ["GVF 557 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 557, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0557"
call gvStep
logInfo format ["GVF 558 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 558, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0558"
call gvStep
logInfo format ["GVF 559 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 559, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0559"
call gvStep
logInfo format ["GVF 560 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 560, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0560"
call gvStep
logInfo format ["GVF 561 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 561, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0561"
call gvStep
logInfo format ["GVF 562 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 562, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0562"
call gvStep
logInfo format ["GVF 563 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 563, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0563"
call gvStep
logInfo format ["GVF 564 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 564, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0564"
call gvStep
logInfo format ["GVF 565 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 565, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0565"
call gvStep
logInfo format ["GVF 566 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 566, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0566"
call gvStep
logInfo format ["GVF 567 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 567, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0567"
call gvStep
logInfo format ["GVF 568 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 568, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0568"
call gvStep
logInfo format ["GVF 569 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 569, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0569"
call gvStep
logInfo format ["GVF 570 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 570, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0570"
call gvStep
logInfo format ["GVF 571 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 571, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0571"
call gvStep
logInfo format ["GVF 572 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 572, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0572"
call gvStep
logInfo format ["GVF 573 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 573, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0573"
call gvStep
logInfo format ["GVF 574 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 574, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0574"
call gvStep
logInfo format ["GVF 575 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 575, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0575"
call gvStep
logInfo format ["GVF 576 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 576, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0576"
call gvStep
logInfo format ["GVF 577 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 577, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0577"
call gvStep
logInfo format ["GVF 578 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 578, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0578"
call gvStep
logInfo format ["GVF 579 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 579, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0579"
call gvStep
logInfo format ["GVF 580 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 580, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0580"
call gvStep
logInfo format ["GVF 581 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 581, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0581"
call gvStep
logInfo format ["GVF 582 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 582, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0582"
call gvStep
logInfo format ["GVF 583 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 583, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0583"
call gvStep
logInfo format ["GVF 584 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 584, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0584"
call gvStep
logInfo format ["GVF 585 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 585, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0585"
call gvStep
logInfo format ["GVF 586 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 586, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0586"
call gvStep
logInfo format ["GVF 587 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 587, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0587"
call gvStep
logInfo format ["GVF 588 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 588, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0588"
call gvStep
logInfo format ["GVF 589 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 589, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0589"
call gvStep
logInfo format ["GVF 590 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 590, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0590"
call gvStep
logInfo format ["GVF 591 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 591, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0591"
call gvStep
logInfo format ["GVF 592 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 592, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0592"
call gvStep
logInfo format ["GVF 593 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 593, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0593"
call gvStep
logInfo format ["GVF 594 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 594, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0594"
call gvStep
logInfo format ["GVF 595 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 595, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0595"
call gvStep
logInfo format ["GVF 596 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 596, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0596"
call gvStep
logInfo format ["GVF 597 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 597, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0597"
call gvStep
logInfo format ["GVF 598 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 598, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0598"
call gvStep
logInfo format ["GVF 599 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 599, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0599"
call gvStep
logInfo format ["GVF 600 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 600, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0600"
call gvStep
logInfo format ["GVF 601 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 601, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0601"
call gvStep
logInfo format ["GVF 602 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 602, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0602"
call gvStep
logInfo format ["GVF 603 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 603, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0603"
call gvStep
logInfo format ["GVF 604 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 604, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0604"
call gvStep
logInfo format ["GVF 605 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 605, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0605"
call gvStep
logInfo format ["GVF 606 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 606, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0606"
call gvStep
logInfo format ["GVF 607 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 607, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0607"
call gvStep
logInfo format ["GVF 608 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 608, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0608"
call gvStep
logInfo format ["GVF 609 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 609, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0609"
call gvStep
logInfo format ["GVF 610 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 610, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0610"
call gvStep
logInfo format ["GVF 611 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 611, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0611"
call gvStep
logInfo format ["GVF 612 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 612, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0612"
call gvStep
logInfo format ["GVF 613 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 613, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0613"
call gvStep
logInfo format ["GVF 614 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 614, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0614"
call gvStep
logInfo format ["GVF 615 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 615, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0615"
call gvStep
logInfo format ["GVF 616 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 616, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0616"
call gvStep
logInfo format ["GVF 617 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 617, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0617"
call gvStep
logInfo format ["GVF 618 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 618, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0618"
call gvStep
logInfo format ["GVF 619 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 619, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0619"
call gvStep
logInfo format ["GVF 620 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 620, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0620"
call gvStep
logInfo format ["GVF 621 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 621, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0621"
call gvStep
logInfo format ["GVF 622 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 622, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0622"
call gvStep
logInfo format ["GVF 623 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 623, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0623"
call gvStep
logInfo format ["GVF 624 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 624, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0624"
call gvStep
logInfo format ["GVF 625 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 625, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0625"
call gvStep
logInfo format ["GVF 626 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 626, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0626"
call gvStep
logInfo format ["GVF 627 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 627, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0627"
call gvStep
logInfo format ["GVF 628 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 628, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0628"
call gvStep
logInfo format ["GVF 629 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 629, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0629"
call gvStep
logInfo format ["GVF 630 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 630, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0630"
call gvStep
logInfo format ["GVF 631 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 631, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0631"
call gvStep
logInfo format ["GVF 632 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 632, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0632"
call gvStep
logInfo format ["GVF 633 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 633, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0633"
call gvStep
logInfo format ["GVF 634 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 634, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0634"
call gvStep
logInfo format ["GVF 635 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 635, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0635"
call gvStep
logInfo format ["GVF 636 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 636, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0636"
call gvStep
logInfo format ["GVF 637 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 637, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0637"
call gvStep
logInfo format ["GVF 638 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 638, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0638"
call gvStep
logInfo format ["GVF 639 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 639, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0639"
call gvStep
logInfo format ["GVF 640 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 640, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0640"
call gvStep
logInfo format ["GVF 641 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 641, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0641"
call gvStep
logInfo format ["GVF 642 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 642, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0642"
call gvStep
logInfo format ["GVF 643 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 643, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0643"
call gvStep
logInfo format ["GVF 644 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 644, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0644"
call gvStep
logInfo format ["GVF 645 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 645, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0645"
call gvStep
logInfo format ["GVF 646 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 646, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0646"
call gvStep
logInfo format ["GVF 647 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 647, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0647"
call gvStep
logInfo format ["GVF 648 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 648, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0648"
call gvStep
logInfo format ["GVF 649 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 649, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0649"
call gvStep
logInfo format ["GVF 650 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 650, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0650"
call gvStep
logInfo format ["GVF 651 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 651, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0651"
call gvStep
logInfo format ["GVF 652 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 652, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0652"
call gvStep
logInfo format ["GVF 653 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 653, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0653"
call gvStep
logInfo format ["GVF 654 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 654, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0654"
call gvStep
logInfo format ["GVF 655 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 655, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0655"
call gvStep
logInfo format ["GVF 656 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 656, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0656"
call gvStep
logInfo format ["GVF 657 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 657, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0657"
call gvStep
logInfo format ["GVF 658 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 658, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0658"
call gvStep
logInfo format ["GVF 659 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 659, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0659"
call gvStep
logInfo format ["GVF 660 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 660, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0660"
call gvStep
logInfo format ["GVF 661 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 661, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0661"
call gvStep
logInfo format ["GVF 662 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 662, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0662"
call gvStep
logInfo format ["GVF 663 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 663, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0663"
call gvStep
logInfo format ["GVF 664 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 664, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0664"
call gvStep
logInfo format ["GVF 665 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 665, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0665"
call gvStep
logInfo format ["GVF 666 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 666, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0666"
call gvStep
logInfo format ["GVF 667 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 667, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0667"
call gvStep
logInfo format ["GVF 668 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 668, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0668"
call gvStep
logInfo format ["GVF 669 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 669, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0669"
call gvStep
logInfo format ["GVF 670 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 670, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0670"
call gvStep
logInfo format ["GVF 671 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 671, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0671"
call gvStep
logInfo format ["GVF 672 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 672, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0672"
call gvStep
logInfo format ["GVF 673 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 673, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0673"
call gvStep
logInfo format ["GVF 674 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 674, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0674"
call gvStep
logInfo format ["GVF 675 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 675, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0675"
call gvStep
logInfo format ["GVF 676 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 676, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0676"
call gvStep
logInfo format ["GVF 677 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 677, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0677"
call gvStep
logInfo format ["GVF 678 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 678, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0678"
call gvStep
logInfo format ["GVF 679 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 679, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0679"
call gvStep
logInfo format ["GVF 680 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 680, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0680"
call gvStep
logInfo format ["GVF 681 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 681, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0681"
call gvStep
logInfo format ["GVF 682 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 682, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0682"
call gvStep
logInfo format ["GVF 683 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 683, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0683"
call gvStep
logInfo format ["GVF 684 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 684, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0684"
call gvStep
logInfo format ["GVF 685 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 685, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0685"
call gvStep
logInfo format ["GVF 686 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 686, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0686"
call gvStep
logInfo format ["GVF 687 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 687, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0687"
call gvStep
logInfo format ["GVF 688 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 688, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0688"
call gvStep
logInfo format ["GVF 689 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 689, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0689"
call gvStep
logInfo format ["GVF 690 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 690, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0690"
call gvStep
logInfo format ["GVF 691 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 691, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0691"
call gvStep
logInfo format ["GVF 692 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 692, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0692"
call gvStep
logInfo format ["GVF 693 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 693, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0693"
call gvStep
logInfo format ["GVF 694 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 694, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0694"
call gvStep
logInfo format ["GVF 695 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 695, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0695"
call gvStep
logInfo format ["GVF 696 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 696, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0696"
call gvStep
logInfo format ["GVF 697 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 697, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0697"
call gvStep
logInfo format ["GVF 698 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 698, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0698"
call gvStep
logInfo format ["GVF 699 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 699, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0699"
call gvStep
logInfo format ["GVF 700 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 700, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0700"
call gvStep
logInfo format ["GVF 701 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 701, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0701"
call gvStep
logInfo format ["GVF 702 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 702, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0702"
call gvStep
logInfo format ["GVF 703 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 703, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0703"
call gvStep
logInfo format ["GVF 704 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 704, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0704"
call gvStep
logInfo format ["GVF 705 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 705, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0705"
call gvStep
logInfo format ["GVF 706 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 706, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0706"
call gvStep
logInfo format ["GVF 707 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 707, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0707"
call gvStep
logInfo format ["GVF 708 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 708, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0708"
call gvStep
logInfo format ["GVF 709 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 709, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0709"
call gvStep
logInfo format ["GVF 710 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 710, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0710"
call gvStep
logInfo format ["GVF 711 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 711, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0711"
call gvStep
logInfo format ["GVF 712 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 712, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0712"
call gvStep
logInfo format ["GVF 713 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 713, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0713"
call gvStep
logInfo format ["GVF 714 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 714, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0714"
call gvStep
logInfo format ["GVF 715 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 715, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0715"
call gvStep
logInfo format ["GVF 716 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 716, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0716"
call gvStep
logInfo format ["GVF 717 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 717, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0717"
call gvStep
logInfo format ["GVF 718 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 718, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0718"
call gvStep
logInfo format ["GVF 719 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 719, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0719"
call gvStep
logInfo format ["GVF 720 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 720, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0720"
call gvStep
logInfo format ["GVF 721 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 721, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0721"
call gvStep
logInfo format ["GVF 722 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 722, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0722"
call gvStep
logInfo format ["GVF 723 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 723, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0723"
call gvStep
logInfo format ["GVF 724 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 724, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0724"
call gvStep
logInfo format ["GVF 725 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 725, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0725"
call gvStep
logInfo format ["GVF 726 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 726, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0726"
call gvStep
logInfo format ["GVF 727 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 727, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0727"
call gvStep
logInfo format ["GVF 728 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 728, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0728"
call gvStep
logInfo format ["GVF 729 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 729, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0729"
call gvStep
logInfo format ["GVF 730 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 730, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0730"
call gvStep
logInfo format ["GVF 731 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 731, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0731"
call gvStep
logInfo format ["GVF 732 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 732, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0732"
call gvStep
logInfo format ["GVF 733 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 733, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0733"
call gvStep
logInfo format ["GVF 734 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 734, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0734"
call gvStep
logInfo format ["GVF 735 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 735, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0735"
call gvStep
logInfo format ["GVF 736 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 736, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0736"
call gvStep
logInfo format ["GVF 737 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 737, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0737"
call gvStep
logInfo format ["GVF 738 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 738, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0738"
call gvStep
logInfo format ["GVF 739 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 739, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0739"
call gvStep
logInfo format ["GVF 740 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 740, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0740"
call gvStep
logInfo format ["GVF 741 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 741, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0741"
call gvStep
logInfo format ["GVF 742 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 742, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0742"
call gvStep
logInfo format ["GVF 743 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 743, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0743"
call gvStep
logInfo format ["GVF 744 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 744, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0744"
call gvStep
logInfo format ["GVF 745 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 745, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0745"
call gvStep
logInfo format ["GVF 746 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 746, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0746"
call gvStep
logInfo format ["GVF 747 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 747, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0747"
call gvStep
logInfo format ["GVF 748 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 748, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0748"
call gvStep
logInfo format ["GVF 749 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 749, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0749"
call gvStep
logInfo format ["GVF 750 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 750, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0750"
call gvStep
logInfo format ["GVF 751 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 751, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0751"
call gvStep
logInfo format ["GVF 752 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 752, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0752"
call gvStep
logInfo format ["GVF 753 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 753, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0753"
call gvStep
logInfo format ["GVF 754 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 754, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0754"
call gvStep
logInfo format ["GVF 755 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 755, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0755"
call gvStep
logInfo format ["GVF 756 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 756, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0756"
call gvStep
logInfo format ["GVF 757 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 757, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0757"
call gvStep
logInfo format ["GVF 758 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 758, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0758"
call gvStep
logInfo format ["GVF 759 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 759, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0759"
call gvStep
logInfo format ["GVF 760 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 760, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0760"
call gvStep
logInfo format ["GVF 761 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 761, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0761"
call gvStep
logInfo format ["GVF 762 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 762, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0762"
call gvStep
logInfo format ["GVF 763 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 763, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0763"
call gvStep
logInfo format ["GVF 764 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 764, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0764"
call gvStep
logInfo format ["GVF 765 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 765, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0765"
call gvStep
logInfo format ["GVF 766 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 766, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0766"
call gvStep
logInfo format ["GVF 767 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 767, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0767"
call gvStep
logInfo format ["GVF 768 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 768, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0768"
call gvStep
logInfo format ["GVF 769 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 769, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0769"
call gvStep
logInfo format ["GVF 770 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 770, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0770"
call gvStep
logInfo format ["GVF 771 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 771, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0771"
call gvStep
logInfo format ["GVF 772 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 772, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0772"
call gvStep
logInfo format ["GVF 773 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 773, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0773"
call gvStep
logInfo format ["GVF 774 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 774, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0774"
call gvStep
logInfo format ["GVF 775 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 775, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0775"
call gvStep
logInfo format ["GVF 776 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 776, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0776"
call gvStep
logInfo format ["GVF 777 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 777, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0777"
call gvStep
logInfo format ["GVF 778 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 778, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0778"
call gvStep
logInfo format ["GVF 779 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 779, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0779"
call gvStep
logInfo format ["GVF 780 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 780, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0780"
call gvStep
logInfo format ["GVF 781 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 781, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0781"
call gvStep
logInfo format ["GVF 782 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 782, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0782"
call gvStep
logInfo format ["GVF 783 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 783, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0783"
call gvStep
logInfo format ["GVF 784 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 784, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0784"
call gvStep
logInfo format ["GVF 785 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 785, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0785"
call gvStep
logInfo format ["GVF 786 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 786, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0786"
call gvStep
logInfo format ["GVF 787 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 787, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0787"
call gvStep
logInfo format ["GVF 788 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 788, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0788"
call gvStep
logInfo format ["GVF 789 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 789, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0789"
call gvStep
logInfo format ["GVF 790 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 790, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0790"
call gvStep
logInfo format ["GVF 791 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 791, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0791"
call gvStep
logInfo format ["GVF 792 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 792, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0792"
call gvStep
logInfo format ["GVF 793 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 793, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0793"
call gvStep
logInfo format ["GVF 794 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 794, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0794"
call gvStep
logInfo format ["GVF 795 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 795, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0795"
call gvStep
logInfo format ["GVF 796 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 796, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0796"
call gvStep
logInfo format ["GVF 797 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 797, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0797"
call gvStep
logInfo format ["GVF 798 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 798, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0798"
call gvStep
logInfo format ["GVF 799 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 799, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0799"
call gvStep
logInfo format ["GVF 800 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 800, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0800"
call gvStep
logInfo format ["GVF 801 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 801, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0801"
call gvStep
logInfo format ["GVF 802 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 802, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0802"
call gvStep
logInfo format ["GVF 803 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 803, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0803"
call gvStep
logInfo format ["GVF 804 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 804, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0804"
call gvStep
logInfo format ["GVF 805 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 805, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0805"
call gvStep
logInfo format ["GVF 806 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 806, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0806"
call gvStep
logInfo format ["GVF 807 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 807, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0807"
call gvStep
logInfo format ["GVF 808 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 808, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0808"
call gvStep
logInfo format ["GVF 809 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 809, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0809"
call gvStep
logInfo format ["GVF 810 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 810, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0810"
call gvStep
logInfo format ["GVF 811 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 811, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0811"
call gvStep
logInfo format ["GVF 812 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 812, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0812"
call gvStep
logInfo format ["GVF 813 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 813, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0813"
call gvStep
logInfo format ["GVF 814 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 814, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0814"
call gvStep
logInfo format ["GVF 815 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 815, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0815"
call gvStep
logInfo format ["GVF 816 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 816, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0816"
call gvStep
logInfo format ["GVF 817 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 817, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0817"
call gvStep
logInfo format ["GVF 818 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 818, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0818"
call gvStep
logInfo format ["GVF 819 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 819, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0819"
call gvStep
logInfo format ["GVF 820 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 820, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0820"
call gvStep
logInfo format ["GVF 821 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 821, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0821"
call gvStep
logInfo format ["GVF 822 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 822, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0822"
call gvStep
logInfo format ["GVF 823 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 823, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0823"
call gvStep
logInfo format ["GVF 824 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 824, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0824"
call gvStep
logInfo format ["GVF 825 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 825, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0825"
call gvStep
logInfo format ["GVF 826 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 826, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0826"
call gvStep
logInfo format ["GVF 827 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 827, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0827"
call gvStep
logInfo format ["GVF 828 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 828, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0828"
call gvStep
logInfo format ["GVF 829 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 829, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0829"
call gvStep
logInfo format ["GVF 830 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 830, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0830"
call gvStep
logInfo format ["GVF 831 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 831, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0831"
call gvStep
logInfo format ["GVF 832 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 832, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0832"
call gvStep
logInfo format ["GVF 833 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 833, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0833"
call gvStep
logInfo format ["GVF 834 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 834, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0834"
call gvStep
logInfo format ["GVF 835 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 835, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0835"
call gvStep
logInfo format ["GVF 836 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 836, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0836"
call gvStep
logInfo format ["GVF 837 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 837, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0837"
call gvStep
logInfo format ["GVF 838 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 838, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0838"
call gvStep
logInfo format ["GVF 839 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 839, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0839"
call gvStep
logInfo format ["GVF 840 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 840, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0840"
call gvStep
logInfo format ["GVF 841 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 841, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0841"
call gvStep
logInfo format ["GVF 842 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 842, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0842"
call gvStep
logInfo format ["GVF 843 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 843, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0843"
call gvStep
logInfo format ["GVF 844 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 844, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0844"
call gvStep
logInfo format ["GVF 845 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 845, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0845"
call gvStep
logInfo format ["GVF 846 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 846, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0846"
call gvStep
logInfo format ["GVF 847 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 847, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0847"
call gvStep
logInfo format ["GVF 848 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 848, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0848"
call gvStep
logInfo format ["GVF 849 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 849, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0849"
call gvStep
logInfo format ["GVF 850 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 850, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0850"
call gvStep
logInfo format ["GVF 851 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 851, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0851"
call gvStep
logInfo format ["GVF 852 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 852, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0852"
call gvStep
logInfo format ["GVF 853 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 853, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0853"
call gvStep
logInfo format ["GVF 854 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 854, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0854"
call gvStep
logInfo format ["GVF 855 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 855, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0855"
call gvStep
logInfo format ["GVF 856 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 856, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0856"
call gvStep
logInfo format ["GVF 857 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 857, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0857"
call gvStep
logInfo format ["GVF 858 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 858, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0858"
call gvStep
logInfo format ["GVF 859 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 859, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0859"
call gvStep
logInfo format ["GVF 860 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 860, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0860"
call gvStep
logInfo format ["GVF 861 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 861, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0861"
call gvStep
logInfo format ["GVF 862 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 862, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0862"
call gvStep
logInfo format ["GVF 863 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 863, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0863"
call gvStep
logInfo format ["GVF 864 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 864, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0864"
call gvStep
logInfo format ["GVF 865 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 865, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0865"
call gvStep
logInfo format ["GVF 866 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 866, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0866"
call gvStep
logInfo format ["GVF 867 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 867, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0867"
call gvStep
logInfo format ["GVF 868 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 868, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0868"
call gvStep
logInfo format ["GVF 869 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 869, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0869"
call gvStep
logInfo format ["GVF 870 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 870, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0870"
call gvStep
logInfo format ["GVF 871 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 871, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0871"
call gvStep
logInfo format ["GVF 872 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 872, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0872"
call gvStep
logInfo format ["GVF 873 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 873, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0873"
call gvStep
logInfo format ["GVF 874 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 874, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0874"
call gvStep
logInfo format ["GVF 875 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 875, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0875"
call gvStep
logInfo format ["GVF 876 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 876, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0876"
call gvStep
logInfo format ["GVF 877 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 877, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0877"
call gvStep
logInfo format ["GVF 878 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 878, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0878"
call gvStep
logInfo format ["GVF 879 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 879, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0879"
call gvStep
logInfo format ["GVF 880 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 880, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0880"
call gvStep
logInfo format ["GVF 881 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 881, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0881"
call gvStep
logInfo format ["GVF 882 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 882, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0882"
call gvStep
logInfo format ["GVF 883 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 883, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0883"
call gvStep
logInfo format ["GVF 884 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 884, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0884"
call gvStep
logInfo format ["GVF 885 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 885, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0885"
call gvStep
logInfo format ["GVF 886 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 886, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0886"
call gvStep
logInfo format ["GVF 887 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 887, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0887"
call gvStep
logInfo format ["GVF 888 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 888, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0888"
call gvStep
logInfo format ["GVF 889 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 889, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0889"
call gvStep
logInfo format ["GVF 890 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 890, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0890"
call gvStep
logInfo format ["GVF 891 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 891, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0891"
call gvStep
logInfo format ["GVF 892 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 892, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0892"
call gvStep
logInfo format ["GVF 893 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 893, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0893"
call gvStep
logInfo format ["GVF 894 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 894, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0894"
call gvStep
logInfo format ["GVF 895 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 895, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0895"
call gvStep
logInfo format ["GVF 896 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 896, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0896"
call gvStep
logInfo format ["GVF 897 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 897, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0897"
call gvStep
logInfo format ["GVF 898 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 898, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0898"
call gvStep
logInfo format ["GVF 899 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 899, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0899"
call gvStep
logInfo format ["GVF 900 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 900, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0900"
call gvStep
logInfo format ["GVF 901 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 901, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0901"
call gvStep
logInfo format ["GVF 902 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 902, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0902"
call gvStep
logInfo format ["GVF 903 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 903, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0903"
call gvStep
logInfo format ["GVF 904 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 904, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0904"
call gvStep
logInfo format ["GVF 905 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 905, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0905"
call gvStep
logInfo format ["GVF 906 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 906, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0906"
call gvStep
logInfo format ["GVF 907 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 907, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0907"
call gvStep
logInfo format ["GVF 908 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 908, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0908"
call gvStep
logInfo format ["GVF 909 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 909, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0909"
call gvStep
logInfo format ["GVF 910 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 910, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0910"
call gvStep
logInfo format ["GVF 911 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 911, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0911"
call gvStep
logInfo format ["GVF 912 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 912, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0912"
call gvStep
logInfo format ["GVF 913 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 913, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0913"
call gvStep
logInfo format ["GVF 914 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 914, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0914"
call gvStep
logInfo format ["GVF 915 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 915, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0915"
call gvStep
logInfo format ["GVF 916 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 916, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0916"
call gvStep
logInfo format ["GVF 917 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 917, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0917"
call gvStep
logInfo format ["GVF 918 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 918, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0918"
call gvStep
logInfo format ["GVF 919 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 919, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0919"
call gvStep
logInfo format ["GVF 920 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 920, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0920"
call gvStep
logInfo format ["GVF 921 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 921, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0921"
call gvStep
logInfo format ["GVF 922 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 922, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0922"
call gvStep
logInfo format ["GVF 923 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 923, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0923"
call gvStep
logInfo format ["GVF 924 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 924, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0924"
call gvStep
logInfo format ["GVF 925 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 925, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0925"
call gvStep
logInfo format ["GVF 926 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 926, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0926"
call gvStep
logInfo format ["GVF 927 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 927, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0927"
call gvStep
logInfo format ["GVF 928 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 928, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0928"
call gvStep
logInfo format ["GVF 929 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 929, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0929"
call gvStep
logInfo format ["GVF 930 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 930, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0930"
call gvStep
logInfo format ["GVF 931 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 931, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0931"
call gvStep
logInfo format ["GVF 932 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 932, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0932"
call gvStep
logInfo format ["GVF 933 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 933, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0933"
call gvStep
logInfo format ["GVF 934 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 934, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0934"
call gvStep
logInfo format ["GVF 935 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 935, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0935"
call gvStep
logInfo format ["GVF 936 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 936, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0936"
call gvStep
logInfo format ["GVF 937 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 937, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0937"
call gvStep
logInfo format ["GVF 938 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 938, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0938"
call gvStep
logInfo format ["GVF 939 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 939, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0939"
call gvStep
logInfo format ["GVF 940 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 940, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0940"
call gvStep
logInfo format ["GVF 941 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 941, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0941"
call gvStep
logInfo format ["GVF 942 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 942, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0942"
call gvStep
logInfo format ["GVF 943 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 943, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0943"
call gvStep
logInfo format ["GVF 944 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 944, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0944"
call gvStep
logInfo format ["GVF 945 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 945, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0945"
call gvStep
logInfo format ["GVF 946 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 946, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0946"
call gvStep
logInfo format ["GVF 947 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 947, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0947"
call gvStep
logInfo format ["GVF 948 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 948, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0948"
call gvStep
logInfo format ["GVF 949 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 949, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0949"
call gvStep
logInfo format ["GVF 950 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 950, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0950"
call gvStep
logInfo format ["GVF 951 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 951, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0951"
call gvStep
logInfo format ["GVF 952 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 952, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0952"
call gvStep
logInfo format ["GVF 953 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 953, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0953"
call gvStep
logInfo format ["GVF 954 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 954, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0954"
call gvStep
logInfo format ["GVF 955 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 955, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0955"
call gvStep
logInfo format ["GVF 956 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 956, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0956"
call gvStep
logInfo format ["GVF 957 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 957, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0957"
call gvStep
logInfo format ["GVF 958 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 958, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0958"
call gvStep
logInfo format ["GVF 959 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 959, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0959"
call gvStep
logInfo format ["GVF 960 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 960, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0960"
call gvStep
logInfo format ["GVF 961 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 961, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0961"
call gvStep
logInfo format ["GVF 962 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 962, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0962"
call gvStep
logInfo format ["GVF 963 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 963, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0963"
call gvStep
logInfo format ["GVF 964 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 964, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0964"
call gvStep
logInfo format ["GVF 965 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 965, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0965"
call gvStep
logInfo format ["GVF 966 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 966, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0966"
call gvStep
logInfo format ["GVF 967 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 967, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0967"
call gvStep
logInfo format ["GVF 968 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 968, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0968"
call gvStep
logInfo format ["GVF 969 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 969, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0969"
call gvStep
logInfo format ["GVF 970 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 970, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0970"
call gvStep
logInfo format ["GVF 971 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 971, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0971"
call gvStep
logInfo format ["GVF 972 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 972, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0972"
call gvStep
logInfo format ["GVF 973 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 973, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0973"
call gvStep
logInfo format ["GVF 974 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 974, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0974"
call gvStep
logInfo format ["GVF 975 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 975, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0975"
call gvStep
logInfo format ["GVF 976 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 976, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0976"
call gvStep
logInfo format ["GVF 977 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 977, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0977"
call gvStep
logInfo format ["GVF 978 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 978, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0978"
call gvStep
logInfo format ["GVF 979 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 979, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0979"
call gvStep
logInfo format ["GVF 980 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 980, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0980"
call gvStep
logInfo format ["GVF 981 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 981, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0981"
call gvStep
logInfo format ["GVF 982 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 982, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0982"
call gvStep
logInfo format ["GVF 983 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 983, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0983"
call gvStep
logInfo format ["GVF 984 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 984, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0984"
call gvStep
logInfo format ["GVF 985 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 985, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0985"
call gvStep
logInfo format ["GVF 986 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 986, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0986"
call gvStep
logInfo format ["GVF 987 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 987, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0987"
call gvStep
logInfo format ["GVF 988 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 988, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0988"
call gvStep
logInfo format ["GVF 989 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 989, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0989"
call gvStep
logInfo format ["GVF 990 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 990, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0990"
call gvStep
logInfo format ["GVF 991 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 991, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0991"
call gvStep
logInfo format ["GVF 992 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 992, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0992"
call gvStep
logInfo format ["GVF 993 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 993, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0993"
call gvStep
logInfo format ["GVF 994 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 994, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0994"
call gvStep
logInfo format ["GVF 995 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 995, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0995"
call gvStep
logInfo format ["GVF 996 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 996, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0996"
call gvStep
logInfo format ["GVF 997 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 997, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0997"
call gvStep
logInfo format ["GVF 998 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 998, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0998"
call gvStep
logInfo format ["GVF 999 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 999, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0999"
call gvStep
logInfo format ["GVF 1000 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1000, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1000"
call gvStep
logInfo format ["GVF 1001 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1001, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1001"
call gvStep
logInfo format ["GVF 1002 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1002, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1002"
call gvStep
logInfo format ["GVF 1003 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1003, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1003"
call gvStep
logInfo format ["GVF 1004 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1004, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1004"
call gvStep
logInfo format ["GVF 1005 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1005, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1005"
call gvStep
logInfo format ["GVF 1006 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1006, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1006"
call gvStep
logInfo format ["GVF 1007 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1007, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1007"
call gvStep
logInfo format ["GVF 1008 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1008, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1008"
call gvStep
logInfo format ["GVF 1009 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1009, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1009"
call gvStep
logInfo format ["GVF 1010 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1010, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1010"
call gvStep
logInfo format ["GVF 1011 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1011, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1011"
call gvStep
logInfo format ["GVF 1012 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1012, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1012"
call gvStep
logInfo format ["GVF 1013 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1013, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1013"
call gvStep
logInfo format ["GVF 1014 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1014, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1014"
call gvStep
logInfo format ["GVF 1015 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1015, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1015"
call gvStep
logInfo format ["GVF 1016 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1016, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1016"
call gvStep
logInfo format ["GVF 1017 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1017, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1017"
call gvStep
logInfo format ["GVF 1018 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1018, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1018"
call gvStep
logInfo format ["GVF 1019 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1019, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1019"
call gvStep
logInfo format ["GVF 1020 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1020, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1020"
call gvStep
logInfo format ["GVF 1021 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1021, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1021"
call gvStep
logInfo format ["GVF 1022 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1022, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1022"
call gvStep
logInfo format ["GVF 1023 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1023, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1023"
call gvStep
logInfo format ["GVF 1024 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1024, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1024"
call gvStep
logInfo format ["GVF 1025 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1025, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1025"
call gvStep
logInfo format ["GVF 1026 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1026, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1026"
call gvStep
logInfo format ["GVF 1027 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1027, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1027"
call gvStep
logInfo format ["GVF 1028 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1028, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1028"
call gvStep
logInfo format ["GVF 1029 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1029, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1029"
call gvStep
logInfo format ["GVF 1030 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1030, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1030"
call gvStep
logInfo format ["GVF 1031 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1031, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1031"
call gvStep
logInfo format ["GVF 1032 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1032, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1032"
call gvStep
logInfo format ["GVF 1033 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1033, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1033"
call gvStep
logInfo format ["GVF 1034 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1034, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1034"
call gvStep
logInfo format ["GVF 1035 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1035, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1035"
call gvStep
logInfo format ["GVF 1036 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1036, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1036"
call gvStep
logInfo format ["GVF 1037 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1037, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1037"
call gvStep
logInfo format ["GVF 1038 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1038, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1038"
call gvStep
logInfo format ["GVF 1039 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1039, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1039"
call gvStep
logInfo format ["GVF 1040 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1040, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1040"
call gvStep
logInfo format ["GVF 1041 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1041, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1041"
call gvStep
logInfo format ["GVF 1042 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1042, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1042"
call gvStep
logInfo format ["GVF 1043 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1043, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1043"
call gvStep
logInfo format ["GVF 1044 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1044, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1044"
call gvStep
logInfo format ["GVF 1045 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1045, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1045"
call gvStep
logInfo format ["GVF 1046 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1046, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1046"
call gvStep
logInfo format ["GVF 1047 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1047, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1047"
call gvStep
logInfo format ["GVF 1048 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1048, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1048"
call gvStep
logInfo format ["GVF 1049 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1049, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1049"
call gvStep
logInfo format ["GVF 1050 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1050, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1050"
call gvStep
logInfo format ["GVF 1051 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1051, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1051"
call gvStep
logInfo format ["GVF 1052 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1052, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1052"
call gvStep
logInfo format ["GVF 1053 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1053, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1053"
call gvStep
logInfo format ["GVF 1054 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1054, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1054"
call gvStep
logInfo format ["GVF 1055 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1055, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1055"
call gvStep
logInfo format ["GVF 1056 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1056, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1056"
call gvStep
logInfo format ["GVF 1057 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1057, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1057"
call gvStep
logInfo format ["GVF 1058 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1058, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1058"
call gvStep
logInfo format ["GVF 1059 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1059, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1059"
call gvStep
logInfo format ["GVF 1060 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1060, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1060"
call gvStep
logInfo format ["GVF 1061 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1061, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1061"
call gvStep
logInfo format ["GVF 1062 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1062, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1062"
call gvStep
logInfo format ["GVF 1063 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1063, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1063"
call gvStep
logInfo format ["GVF 1064 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1064, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1064"
call gvStep
logInfo format ["GVF 1065 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1065, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1065"
call gvStep
logInfo format ["GVF 1066 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1066, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1066"
call gvStep
logInfo format ["GVF 1067 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1067, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1067"
call gvStep
logInfo format ["GVF 1068 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1068, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1068"
call gvStep
logInfo format ["GVF 1069 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1069, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1069"
call gvStep
logInfo format ["GVF 1070 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1070, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1070"
call gvStep
logInfo format ["GVF 1071 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1071, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1071"
call gvStep
logInfo format ["GVF 1072 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1072, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1072"
call gvStep
logInfo format ["GVF 1073 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1073, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1073"
call gvStep
logInfo format ["GVF 1074 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1074, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1074"
call gvStep
logInfo format ["GVF 1075 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1075, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1075"
call gvStep
logInfo format ["GVF 1076 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1076, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1076"
call gvStep
logInfo format ["GVF 1077 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1077, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1077"
call gvStep
logInfo format ["GVF 1078 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1078, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1078"
call gvStep
logInfo format ["GVF 1079 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1079, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1079"
call gvStep
logInfo format ["GVF 1080 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1080, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1080"
call gvStep
logInfo format ["GVF 1081 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1081, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1081"
call gvStep
logInfo format ["GVF 1082 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1082, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1082"
call gvStep
logInfo format ["GVF 1083 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1083, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1083"
call gvStep
logInfo format ["GVF 1084 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1084, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1084"
call gvStep
logInfo format ["GVF 1085 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1085, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1085"
call gvStep
logInfo format ["GVF 1086 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1086, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1086"
call gvStep
logInfo format ["GVF 1087 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1087, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1087"
call gvStep
logInfo format ["GVF 1088 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1088, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1088"
call gvStep
logInfo format ["GVF 1089 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1089, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1089"
call gvStep
logInfo format ["GVF 1090 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1090, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1090"
call gvStep
logInfo format ["GVF 1091 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1091, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1091"
call gvStep
logInfo format ["GVF 1092 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1092, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1092"
call gvStep
logInfo format ["GVF 1093 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1093, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1093"
call gvStep
logInfo format ["GVF 1094 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1094, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1094"
call gvStep
logInfo format ["GVF 1095 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1095, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1095"
call gvStep
logInfo format ["GVF 1096 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1096, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1096"
call gvStep
logInfo format ["GVF 1097 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1097, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1097"
call gvStep
logInfo format ["GVF 1098 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1098, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1098"
call gvStep
logInfo format ["GVF 1099 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1099, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1099"
call gvStep
logInfo format ["GVF 1100 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1100, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1100"
call gvStep
logInfo format ["GVF 1101 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1101, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1101"
call gvStep
logInfo format ["GVF 1102 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1102, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1102"
call gvStep
logInfo format ["GVF 1103 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1103, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1103"
call gvStep
logInfo format ["GVF 1104 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1104, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1104"
call gvStep
logInfo format ["GVF 1105 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1105, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1105"
call gvStep
logInfo format ["GVF 1106 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1106, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1106"
call gvStep
logInfo format ["GVF 1107 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1107, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1107"
call gvStep
logInfo format ["GVF 1108 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1108, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1108"
call gvStep
logInfo format ["GVF 1109 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1109, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1109"
call gvStep
logInfo format ["GVF 1110 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1110, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1110"
call gvStep
logInfo format ["GVF 1111 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1111, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1111"
call gvStep
logInfo format ["GVF 1112 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1112, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1112"
call gvStep
logInfo format ["GVF 1113 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1113, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1113"
call gvStep
logInfo format ["GVF 1114 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1114, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1114"
call gvStep
logInfo format ["GVF 1115 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1115, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1115"
call gvStep
logInfo format ["GVF 1116 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1116, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1116"
call gvStep
logInfo format ["GVF 1117 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1117, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1117"
call gvStep
logInfo format ["GVF 1118 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1118, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1118"
call gvStep
logInfo format ["GVF 1119 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1119, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1119"
call gvStep
logInfo format ["GVF 1120 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1120, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1120"
call gvStep
logInfo format ["GVF 1121 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1121, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1121"
call gvStep
logInfo format ["GVF 1122 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1122, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1122"
call gvStep
logInfo format ["GVF 1123 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1123, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1123"
call gvStep
logInfo format ["GVF 1124 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1124, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1124"
call gvStep
logInfo format ["GVF 1125 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1125, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1125"
call gvStep
logInfo format ["GVF 1126 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1126, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1126"
call gvStep
logInfo format ["GVF 1127 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1127, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1127"
call gvStep
logInfo format ["GVF 1128 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1128, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1128"
call gvStep
logInfo format ["GVF 1129 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1129, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1129"
call gvStep
logInfo format ["GVF 1130 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1130, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1130"
call gvStep
logInfo format ["GVF 1131 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1131, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1131"
call gvStep
logInfo format ["GVF 1132 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1132, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1132"
call gvStep
logInfo format ["GVF 1133 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1133, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1133"
call gvStep
logInfo format ["GVF 1134 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1134, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1134"
call gvStep
logInfo format ["GVF 1135 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1135, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1135"
call gvStep
logInfo format ["GVF 1136 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1136, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1136"
call gvStep
logInfo format ["GVF 1137 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1137, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1137"
call gvStep
logInfo format ["GVF 1138 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1138, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1138"
call gvStep
logInfo format ["GVF 1139 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1139, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1139"
call gvStep
logInfo format ["GVF 1140 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1140, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1140"
call gvStep
logInfo format ["GVF 1141 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1141, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1141"
call gvStep
logInfo format ["GVF 1142 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1142, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1142"
call gvStep
logInfo format ["GVF 1143 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1143, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1143"
call gvStep
logInfo format ["GVF 1144 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1144, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1144"
call gvStep
logInfo format ["GVF 1145 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1145, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1145"
call gvStep
logInfo format ["GVF 1146 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1146, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1146"
call gvStep
logInfo format ["GVF 1147 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1147, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1147"
call gvStep
logInfo format ["GVF 1148 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1148, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1148"
call gvStep
logInfo format ["GVF 1149 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1149, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1149"
call gvStep
logInfo format ["GVF 1150 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1150, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1150"
call gvStep
logInfo format ["GVF 1151 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1151, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1151"
call gvStep
logInfo format ["GVF 1152 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1152, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1152"
call gvStep
logInfo format ["GVF 1153 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1153, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1153"
call gvStep
logInfo format ["GVF 1154 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1154, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1154"
call gvStep
logInfo format ["GVF 1155 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1155, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1155"
call gvStep
logInfo format ["GVF 1156 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1156, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1156"
call gvStep
logInfo format ["GVF 1157 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1157, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1157"
call gvStep
logInfo format ["GVF 1158 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1158, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1158"
call gvStep
logInfo format ["GVF 1159 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1159, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1159"
call gvStep
logInfo format ["GVF 1160 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1160, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1160"
call gvStep
logInfo format ["GVF 1161 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1161, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1161"
call gvStep
logInfo format ["GVF 1162 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1162, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1162"
call gvStep
logInfo format ["GVF 1163 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1163, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1163"
call gvStep
logInfo format ["GVF 1164 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1164, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1164"
call gvStep
logInfo format ["GVF 1165 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1165, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1165"
call gvStep
logInfo format ["GVF 1166 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1166, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1166"
call gvStep
logInfo format ["GVF 1167 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1167, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1167"
call gvStep
logInfo format ["GVF 1168 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1168, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1168"
call gvStep
logInfo format ["GVF 1169 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1169, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1169"
call gvStep
logInfo format ["GVF 1170 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1170, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1170"
call gvStep
logInfo format ["GVF 1171 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1171, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1171"
call gvStep
logInfo format ["GVF 1172 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1172, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1172"
call gvStep
logInfo format ["GVF 1173 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1173, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1173"
call gvStep
logInfo format ["GVF 1174 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1174, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1174"
call gvStep
logInfo format ["GVF 1175 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1175, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1175"
call gvStep
logInfo format ["GVF 1176 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1176, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1176"
call gvStep
logInfo format ["GVF 1177 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1177, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1177"
call gvStep
logInfo format ["GVF 1178 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1178, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1178"
call gvStep
logInfo format ["GVF 1179 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1179, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1179"
call gvStep
logInfo format ["GVF 1180 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1180, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1180"
call gvStep
logInfo format ["GVF 1181 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1181, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1181"
call gvStep
logInfo format ["GVF 1182 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1182, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1182"
call gvStep
logInfo format ["GVF 1183 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1183, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1183"
call gvStep
logInfo format ["GVF 1184 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1184, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1184"
call gvStep
logInfo format ["GVF 1185 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1185, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1185"
call gvStep
logInfo format ["GVF 1186 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1186, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1186"
call gvStep
logInfo format ["GVF 1187 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1187, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1187"
call gvStep
logInfo format ["GVF 1188 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1188, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1188"
call gvStep
logInfo format ["GVF 1189 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1189, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1189"
call gvStep
logInfo format ["GVF 1190 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1190, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1190"
call gvStep
logInfo format ["GVF 1191 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1191, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1191"
call gvStep
logInfo format ["GVF 1192 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1192, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1192"
call gvStep
logInfo format ["GVF 1193 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1193, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1193"
call gvStep
logInfo format ["GVF 1194 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1194, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1194"
call gvStep
logInfo format ["GVF 1195 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1195, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1195"
call gvStep
logInfo format ["GVF 1196 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1196, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1196"
call gvStep
logInfo format ["GVF 1197 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1197, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1197"
call gvStep
logInfo format ["GVF 1198 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1198, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1198"
call gvStep
logInfo format ["GVF 1199 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1199, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1199"
call gvStep
logInfo format ["GVF 1200 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1200, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1200"
call gvStep
logInfo format ["GVF 1201 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1201, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1201"
call gvStep
logInfo format ["GVF 1202 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1202, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1202"
call gvStep
logInfo format ["GVF 1203 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1203, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1203"
call gvStep
logInfo format ["GVF 1204 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1204, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1204"
call gvStep
logInfo format ["GVF 1205 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1205, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1205"
call gvStep
logInfo format ["GVF 1206 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1206, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1206"
call gvStep
logInfo format ["GVF 1207 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1207, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1207"
call gvStep
logInfo format ["GVF 1208 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1208, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1208"
call gvStep
logInfo format ["GVF 1209 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1209, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1209"
call gvStep
logInfo format ["GVF 1210 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1210, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1210"
call gvStep
logInfo format ["GVF 1211 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1211, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1211"
call gvStep
logInfo format ["GVF 1212 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1212, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1212"
call gvStep
logInfo format ["GVF 1213 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1213, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1213"
call gvStep
logInfo format ["GVF 1214 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1214, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1214"
call gvStep
logInfo format ["GVF 1215 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1215, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1215"
call gvStep
logInfo format ["GVF 1216 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1216, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1216"
call gvStep
logInfo format ["GVF 1217 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1217, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1217"
call gvStep
logInfo format ["GVF 1218 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1218, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1218"
call gvStep
logInfo format ["GVF 1219 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1219, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1219"
call gvStep
logInfo format ["GVF 1220 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1220, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1220"
call gvStep
logInfo format ["GVF 1221 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1221, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1221"
call gvStep
logInfo format ["GVF 1222 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1222, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1222"
call gvStep
logInfo format ["GVF 1223 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1223, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1223"
call gvStep
logInfo format ["GVF 1224 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1224, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1224"
call gvStep
logInfo format ["GVF 1225 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1225, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1225"
call gvStep
logInfo format ["GVF 1226 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1226, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1226"
call gvStep
logInfo format ["GVF 1227 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1227, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1227"
call gvStep
logInfo format ["GVF 1228 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1228, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1228"
call gvStep
logInfo format ["GVF 1229 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1229, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1229"
call gvStep
logInfo format ["GVF 1230 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1230, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1230"
call gvStep
logInfo format ["GVF 1231 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1231, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1231"
call gvStep
logInfo format ["GVF 1232 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1232, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1232"
call gvStep
logInfo format ["GVF 1233 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1233, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1233"
call gvStep
logInfo format ["GVF 1234 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1234, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1234"
call gvStep
logInfo format ["GVF 1235 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1235, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1235"
call gvStep
logInfo format ["GVF 1236 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1236, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1236"
call gvStep
logInfo format ["GVF 1237 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1237, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1237"
call gvStep
logInfo format ["GVF 1238 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1238, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1238"
call gvStep
logInfo format ["GVF 1239 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1239, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1239"
call gvStep
logInfo format ["GVF 1240 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1240, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1240"
call gvStep
logInfo format ["GVF 1241 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1241, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1241"
call gvStep
logInfo format ["GVF 1242 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1242, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1242"
call gvStep
logInfo format ["GVF 1243 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1243, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1243"
call gvStep
logInfo format ["GVF 1244 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1244, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1244"
call gvStep
logInfo format ["GVF 1245 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1245, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1245"
call gvStep
logInfo format ["GVF 1246 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1246, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1246"
call gvStep
logInfo format ["GVF 1247 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1247, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1247"
call gvStep
logInfo format ["GVF 1248 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1248, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1248"
call gvStep
logInfo format ["GVF 1249 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1249, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1249"
call gvStep
logInfo format ["GVF 1250 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1250, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1250"
call gvStep
logInfo format ["GVF 1251 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1251, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1251"
call gvStep
logInfo format ["GVF 1252 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1252, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1252"
call gvStep
logInfo format ["GVF 1253 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1253, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1253"
call gvStep
logInfo format ["GVF 1254 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1254, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1254"
call gvStep
logInfo format ["GVF 1255 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1255, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1255"
call gvStep
logInfo format ["GVF 1256 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1256, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1256"
call gvStep
logInfo format ["GVF 1257 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1257, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1257"
call gvStep
logInfo format ["GVF 1258 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1258, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1258"
call gvStep
logInfo format ["GVF 1259 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1259, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1259"
call gvStep
logInfo format ["GVF 1260 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1260, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1260"
call gvStep
logInfo format ["GVF 1261 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1261, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1261"
call gvStep
logInfo format ["GVF 1262 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1262, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1262"
call gvStep
logInfo format ["GVF 1263 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1263, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1263"
call gvStep
logInfo format ["GVF 1264 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1264, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1264"
call gvStep
logInfo format ["GVF 1265 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1265, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1265"
call gvStep
logInfo format ["GVF 1266 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1266, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1266"
call gvStep
logInfo format ["GVF 1267 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1267, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1267"
call gvStep
logInfo format ["GVF 1268 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1268, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1268"
call gvStep
logInfo format ["GVF 1269 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1269, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1269"
call gvStep
logInfo format ["GVF 1270 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1270, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1270"
call gvStep
logInfo format ["GVF 1271 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1271, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1271"
call gvStep
logInfo format ["GVF 1272 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1272, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1272"
call gvStep
logInfo format ["GVF 1273 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1273, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1273"
call gvStep
logInfo format ["GVF 1274 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1274, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1274"
call gvStep
logInfo format ["GVF 1275 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1275, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1275"
call gvStep
logInfo format ["GVF 1276 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1276, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1276"
call gvStep
logInfo format ["GVF 1277 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1277, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1277"
call gvStep
logInfo format ["GVF 1278 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1278, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1278"
call gvStep
logInfo format ["GVF 1279 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1279, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1279"
call gvStep
logInfo format ["GVF 1280 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1280, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1280"
call gvStep
logInfo format ["GVF 1281 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1281, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1281"
call gvStep
logInfo format ["GVF 1282 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1282, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1282"
call gvStep
logInfo format ["GVF 1283 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1283, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1283"
call gvStep
logInfo format ["GVF 1284 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1284, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1284"
call gvStep
logInfo format ["GVF 1285 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1285, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1285"
call gvStep
logInfo format ["GVF 1286 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1286, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1286"
call gvStep
logInfo format ["GVF 1287 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1287, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1287"
call gvStep
logInfo format ["GVF 1288 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1288, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1288"
call gvStep
logInfo format ["GVF 1289 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1289, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1289"
call gvStep
logInfo format ["GVF 1290 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1290, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1290"
call gvStep
logInfo format ["GVF 1291 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1291, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1291"
call gvStep
logInfo format ["GVF 1292 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1292, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1292"
call gvStep
logInfo format ["GVF 1293 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1293, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1293"
call gvStep
logInfo format ["GVF 1294 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1294, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1294"
call gvStep
logInfo format ["GVF 1295 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1295, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1295"
call gvStep
logInfo format ["GVF 1296 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1296, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1296"
call gvStep
logInfo format ["GVF 1297 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1297, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1297"
call gvStep
logInfo format ["GVF 1298 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1298, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1298"
call gvStep
logInfo format ["GVF 1299 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1299, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1299"
call gvStep
logInfo format ["GVF 1300 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1300, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1300"
call gvStep
logInfo format ["GVF 1301 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1301, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1301"
call gvStep
logInfo format ["GVF 1302 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1302, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1302"
call gvStep
logInfo format ["GVF 1303 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1303, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1303"
call gvStep
logInfo format ["GVF 1304 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1304, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1304"
call gvStep
logInfo format ["GVF 1305 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1305, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1305"
call gvStep
logInfo format ["GVF 1306 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1306, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1306"
call gvStep
logInfo format ["GVF 1307 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1307, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1307"
call gvStep
logInfo format ["GVF 1308 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1308, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1308"
call gvStep
logInfo format ["GVF 1309 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1309, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1309"
call gvStep
logInfo format ["GVF 1310 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1310, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1310"
call gvStep
logInfo format ["GVF 1311 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1311, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1311"
call gvStep
logInfo format ["GVF 1312 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1312, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1312"
call gvStep
logInfo format ["GVF 1313 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1313, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1313"
call gvStep
logInfo format ["GVF 1314 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1314, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1314"
call gvStep
logInfo format ["GVF 1315 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1315, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1315"
call gvStep
logInfo format ["GVF 1316 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1316, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1316"
call gvStep
logInfo format ["GVF 1317 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1317, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1317"
call gvStep
logInfo format ["GVF 1318 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1318, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1318"
call gvStep
logInfo format ["GVF 1319 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1319, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1319"
call gvStep
logInfo format ["GVF 1320 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1320, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1320"
call gvStep
logInfo format ["GVF 1321 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1321, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1321"
call gvStep
logInfo format ["GVF 1322 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1322, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1322"
call gvStep
logInfo format ["GVF 1323 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1323, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1323"
call gvStep
logInfo format ["GVF 1324 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1324, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1324"
call gvStep
logInfo format ["GVF 1325 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1325, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1325"
call gvStep
logInfo format ["GVF 1326 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1326, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1326"
call gvStep
logInfo format ["GVF 1327 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1327, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1327"
call gvStep
logInfo format ["GVF 1328 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1328, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1328"
call gvStep
logInfo format ["GVF 1329 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1329, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1329"
call gvStep
logInfo format ["GVF 1330 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1330, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1330"
call gvStep
logInfo format ["GVF 1331 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1331, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1331"
call gvStep
logInfo format ["GVF 1332 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1332, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1332"
call gvStep
logInfo format ["GVF 1333 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1333, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1333"
call gvStep
logInfo format ["GVF 1334 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1334, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1334"
call gvStep
logInfo format ["GVF 1335 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1335, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1335"
call gvStep
logInfo format ["GVF 1336 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1336, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1336"
call gvStep
logInfo format ["GVF 1337 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1337, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1337"
call gvStep
logInfo format ["GVF 1338 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1338, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1338"
call gvStep
logInfo format ["GVF 1339 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1339, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1339"
call gvStep
logInfo format ["GVF 1340 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1340, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1340"
call gvStep
logInfo format ["GVF 1341 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1341, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1341"
call gvStep
logInfo format ["GVF 1342 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1342, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1342"
call gvStep
logInfo format ["GVF 1343 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1343, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1343"
call gvStep
logInfo format ["GVF 1344 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1344, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1344"
call gvStep
logInfo format ["GVF 1345 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1345, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1345"
call gvStep
logInfo format ["GVF 1346 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1346, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1346"
call gvStep
logInfo format ["GVF 1347 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1347, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1347"
call gvStep
logInfo format ["GVF 1348 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1348, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1348"
call gvStep
logInfo format ["GVF 1349 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1349, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1349"
call gvStep
logInfo format ["GVF 1350 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1350, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1350"
call gvStep
logInfo format ["GVF 1351 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1351, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1351"
call gvStep
logInfo format ["GVF 1352 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1352, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1352"
call gvStep
logInfo format ["GVF 1353 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1353, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1353"
call gvStep
logInfo format ["GVF 1354 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1354, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1354"
call gvStep
logInfo format ["GVF 1355 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1355, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1355"
call gvStep
logInfo format ["GVF 1356 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1356, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1356"
call gvStep
logInfo format ["GVF 1357 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1357, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1357"
call gvStep
logInfo format ["GVF 1358 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1358, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1358"
call gvStep
logInfo format ["GVF 1359 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1359, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1359"
call gvStep
logInfo format ["GVF 1360 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1360, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1360"
call gvStep
logInfo format ["GVF 1361 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1361, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1361"
call gvStep
logInfo format ["GVF 1362 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1362, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1362"
call gvStep
logInfo format ["GVF 1363 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1363, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1363"
call gvStep
logInfo format ["GVF 1364 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1364, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1364"
call gvStep
logInfo format ["GVF 1365 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1365, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1365"
call gvStep
logInfo format ["GVF 1366 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1366, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1366"
call gvStep
logInfo format ["GVF 1367 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1367, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1367"
call gvStep
logInfo format ["GVF 1368 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1368, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1368"
call gvStep
logInfo format ["GVF 1369 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1369, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1369"
call gvStep
logInfo format ["GVF 1370 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1370, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1370"
call gvStep
logInfo format ["GVF 1371 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1371, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1371"
call gvStep
logInfo format ["GVF 1372 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1372, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1372"
call gvStep
logInfo format ["GVF 1373 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1373, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1373"
call gvStep
logInfo format ["GVF 1374 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1374, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1374"
call gvStep
logInfo format ["GVF 1375 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1375, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1375"
call gvStep
logInfo format ["GVF 1376 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1376, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1376"
call gvStep
logInfo format ["GVF 1377 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1377, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1377"
call gvStep
logInfo format ["GVF 1378 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1378, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1378"
call gvStep
logInfo format ["GVF 1379 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1379, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1379"
call gvStep
logInfo format ["GVF 1380 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1380, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1380"
call gvStep
logInfo format ["GVF 1381 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1381, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1381"
call gvStep
logInfo format ["GVF 1382 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1382, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1382"
call gvStep
logInfo format ["GVF 1383 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1383, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1383"
call gvStep
logInfo format ["GVF 1384 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1384, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1384"
call gvStep
logInfo format ["GVF 1385 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1385, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1385"
call gvStep
logInfo format ["GVF 1386 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1386, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1386"
call gvStep
logInfo format ["GVF 1387 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1387, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1387"
call gvStep
logInfo format ["GVF 1388 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1388, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1388"
call gvStep
logInfo format ["GVF 1389 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1389, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1389"
call gvStep
logInfo format ["GVF 1390 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1390, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1390"
call gvStep
logInfo format ["GVF 1391 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1391, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1391"
call gvStep
logInfo format ["GVF 1392 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1392, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1392"
call gvStep
logInfo format ["GVF 1393 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1393, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1393"
call gvStep
logInfo format ["GVF 1394 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1394, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1394"
call gvStep
logInfo format ["GVF 1395 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1395, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1395"
call gvStep
logInfo format ["GVF 1396 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1396, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1396"
call gvStep
logInfo format ["GVF 1397 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1397, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1397"
call gvStep
logInfo format ["GVF 1398 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1398, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1398"
call gvStep
logInfo format ["GVF 1399 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1399, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1399"
call gvStep
logInfo format ["GVF 1400 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1400, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1400"
call gvStep
logInfo format ["GVF 1401 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1401, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1401"
call gvStep
logInfo format ["GVF 1402 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1402, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1402"
call gvStep
logInfo format ["GVF 1403 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1403, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1403"
call gvStep
logInfo format ["GVF 1404 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1404, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1404"
call gvStep
logInfo format ["GVF 1405 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1405, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1405"
call gvStep
logInfo format ["GVF 1406 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1406, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1406"
call gvStep
logInfo format ["GVF 1407 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1407, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1407"
call gvStep
logInfo format ["GVF 1408 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1408, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1408"
call gvStep
logInfo format ["GVF 1409 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1409, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1409"
call gvStep
logInfo format ["GVF 1410 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1410, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1410"
call gvStep
logInfo format ["GVF 1411 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1411, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1411"
call gvStep
logInfo format ["GVF 1412 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1412, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1412"
call gvStep
logInfo format ["GVF 1413 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1413, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1413"
call gvStep
logInfo format ["GVF 1414 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1414, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1414"
call gvStep
logInfo format ["GVF 1415 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1415, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1415"
call gvStep
logInfo format ["GVF 1416 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1416, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1416"
call gvStep
logInfo format ["GVF 1417 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1417, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1417"
call gvStep
logInfo format ["GVF 1418 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1418, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1418"
call gvStep
logInfo format ["GVF 1419 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1419, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1419"
call gvStep
logInfo format ["GVF 1420 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1420, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1420"
call gvStep
logInfo format ["GVF 1421 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1421, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1421"
call gvStep
logInfo format ["GVF 1422 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1422, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1422"
call gvStep
logInfo format ["GVF 1423 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1423, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1423"
call gvStep
logInfo format ["GVF 1424 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1424, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1424"
call gvStep
logInfo format ["GVF 1425 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1425, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1425"
call gvStep
logInfo format ["GVF 1426 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1426, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1426"
call gvStep
logInfo format ["GVF 1427 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1427, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1427"
call gvStep
logInfo format ["GVF 1428 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1428, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1428"
call gvStep
logInfo format ["GVF 1429 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1429, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1429"
call gvStep
logInfo format ["GVF 1430 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1430, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1430"
call gvStep
logInfo format ["GVF 1431 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1431, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1431"
call gvStep
logInfo format ["GVF 1432 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1432, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1432"
call gvStep
logInfo format ["GVF 1433 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1433, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1433"
call gvStep
logInfo format ["GVF 1434 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1434, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1434"
call gvStep
logInfo format ["GVF 1435 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1435, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1435"
call gvStep
logInfo format ["GVF 1436 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1436, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1436"
call gvStep
logInfo format ["GVF 1437 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1437, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1437"
call gvStep
logInfo format ["GVF 1438 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1438, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1438"
call gvStep
logInfo format ["GVF 1439 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1439, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1439"
call gvStep
logInfo format ["GVF 1440 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1440, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1440"
call gvStep
logInfo format ["GVF 1441 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1441, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1441"
call gvStep
logInfo format ["GVF 1442 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1442, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1442"
call gvStep
logInfo format ["GVF 1443 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1443, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1443"
call gvStep
logInfo format ["GVF 1444 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1444, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1444"
call gvStep
logInfo format ["GVF 1445 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1445, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1445"
call gvStep
logInfo format ["GVF 1446 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1446, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1446"
call gvStep
logInfo format ["GVF 1447 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1447, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1447"
call gvStep
logInfo format ["GVF 1448 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1448, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1448"
call gvStep
logInfo format ["GVF 1449 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1449, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1449"
call gvStep
logInfo format ["GVF 1450 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1450, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1450"
call gvStep
logInfo format ["GVF 1451 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1451, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1451"
call gvStep
logInfo format ["GVF 1452 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1452, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1452"
call gvStep
logInfo format ["GVF 1453 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1453, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1453"
call gvStep
logInfo format ["GVF 1454 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1454, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1454"
call gvStep
logInfo format ["GVF 1455 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1455, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1455"
call gvStep
logInfo format ["GVF 1456 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1456, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1456"
call gvStep
logInfo format ["GVF 1457 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1457, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1457"
call gvStep
logInfo format ["GVF 1458 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1458, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1458"
call gvStep
logInfo format ["GVF 1459 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1459, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1459"
call gvStep
logInfo format ["GVF 1460 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1460, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1460"
call gvStep
logInfo format ["GVF 1461 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1461, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1461"
call gvStep
logInfo format ["GVF 1462 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1462, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1462"
call gvStep
logInfo format ["GVF 1463 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1463, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1463"
call gvStep
logInfo format ["GVF 1464 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1464, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1464"
call gvStep
logInfo format ["GVF 1465 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1465, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1465"
call gvStep
logInfo format ["GVF 1466 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1466, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1466"
call gvStep
logInfo format ["GVF 1467 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1467, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1467"
call gvStep
logInfo format ["GVF 1468 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1468, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1468"
call gvStep
logInfo format ["GVF 1469 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1469, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1469"
call gvStep
logInfo format ["GVF 1470 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1470, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1470"
call gvStep
logInfo format ["GVF 1471 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1471, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1471"
call gvStep
logInfo format ["GVF 1472 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1472, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1472"
call gvStep
logInfo format ["GVF 1473 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1473, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1473"
call gvStep
logInfo format ["GVF 1474 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1474, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1474"
call gvStep
logInfo format ["GVF 1475 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1475, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1475"
call gvStep
logInfo format ["GVF 1476 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1476, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1476"
call gvStep
logInfo format ["GVF 1477 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1477, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1477"
call gvStep
logInfo format ["GVF 1478 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1478, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1478"
call gvStep
logInfo format ["GVF 1479 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1479, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1479"
call gvStep
logInfo format ["GVF 1480 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1480, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1480"
call gvStep
logInfo format ["GVF 1481 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1481, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1481"
call gvStep
logInfo format ["GVF 1482 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1482, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1482"
call gvStep
logInfo format ["GVF 1483 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1483, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1483"
call gvStep
logInfo format ["GVF 1484 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1484, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1484"
call gvStep
logInfo format ["GVF 1485 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1485, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1485"
call gvStep
logInfo format ["GVF 1486 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1486, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1486"
call gvStep
logInfo format ["GVF 1487 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1487, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1487"
call gvStep
logInfo format ["GVF 1488 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1488, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1488"
call gvStep
logInfo format ["GVF 1489 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1489, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1489"
call gvStep
logInfo format ["GVF 1490 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1490, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1490"
call gvStep
logInfo format ["GVF 1491 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1491, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1491"
call gvStep
logInfo format ["GVF 1492 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1492, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1492"
call gvStep
logInfo format ["GVF 1493 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1493, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1493"
call gvStep
logInfo format ["GVF 1494 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1494, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1494"
call gvStep
logInfo format ["GVF 1495 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1495, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1495"
call gvStep
logInfo format ["GVF 1496 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1496, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1496"
call gvStep
logInfo format ["GVF 1497 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1497, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1497"
call gvStep
logInfo format ["GVF 1498 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1498, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1498"
call gvStep
logInfo format ["GVF 1499 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1499, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1499"
call gvStep
logInfo format ["GVF 1500 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1500, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1500"
call gvStep
logInfo format ["GVF 1501 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1501, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1501"
call gvStep
logInfo format ["GVF 1502 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1502, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1502"
call gvStep
logInfo format ["GVF 1503 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1503, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1503"
call gvStep
logInfo format ["GVF 1504 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1504, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1504"
call gvStep
logInfo format ["GVF 1505 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1505, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1505"
call gvStep
logInfo format ["GVF 1506 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1506, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1506"
call gvStep
logInfo format ["GVF 1507 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1507, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1507"
call gvStep
logInfo format ["GVF 1508 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1508, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1508"
call gvStep
logInfo format ["GVF 1509 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1509, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1509"
call gvStep
logInfo format ["GVF 1510 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1510, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1510"
call gvStep
logInfo format ["GVF 1511 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1511, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1511"
call gvStep
logInfo format ["GVF 1512 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1512, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1512"
call gvStep
logInfo format ["GVF 1513 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1513, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1513"
call gvStep
logInfo format ["GVF 1514 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1514, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1514"
call gvStep
logInfo format ["GVF 1515 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1515, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1515"
call gvStep
logInfo format ["GVF 1516 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1516, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1516"
call gvStep
logInfo format ["GVF 1517 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1517, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1517"
call gvStep
logInfo format ["GVF 1518 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1518, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1518"
call gvStep
logInfo format ["GVF 1519 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1519, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f1519"
setAccTime 1
logInfo format ["GV end: states %1, fins log %2, waves %3, peak %4, band calls %5, clock top-up ticks %6, last wait %7", KJT_states, KJ_finsLog, KJ_finsWaves, KJ_finsPeak, KJ_bandCalls, gvTopUps, gvW]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false; KJ_beamAbort = true }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
