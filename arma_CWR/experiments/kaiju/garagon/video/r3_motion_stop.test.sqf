// ============================================================================
//  [garagon] The review clip: one still camera, one continuous take at 1x.
//  Written by gen_gvclip.py (stage r3_motion_stop; edit that, not this file).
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
if (isNil "GV_hour") then { GV_hour = 9.5 }
if (isNil "GV_day") then { GV_day = 10 }
if (isNil "GV_month") then { GV_month = 6 }
if (isNil "GV_oc") then { GV_oc = 0 }
if (isNil "GV_fog") then { GV_fog = 0 }
if (isNil "GV_vd") then { GV_vd = 2500 }
if (isNil "GV_start") then { GV_start = [4837, 4110.6] }
if (isNil "GV_dir0") then { GV_dir0 = 181.2 }
if (isNil "GV_plant") then { GV_plant = [4836.6, 4092] }
if (isNil "GV_recFrom") then { GV_recFrom = 14.5 }
if (isNil "GV_stopEarly") then { GV_stopEarly = 15.6 }
if (isNil "GV_tgt") then { GV_tgt = [4834.5, 3995.1, 6] }
if (isNil "GV_path") then { GV_path = [[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996]] }
if (isNil "GV_cam") then { GV_cam = [4914.8, 4075.4, 8, 4836.6, 4091, 4] }
if (isNil "GV_fov") then { GV_fov = 0.24 }
if (isNil "GV_skipRoar") then { GV_skipRoar = false }
if (isNil "GV_shake") then { GV_shake = false }
if (isNil "GV_smokeEvery") then { GV_smokeEvery = 0 }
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
setAccTime 1
logInfo format ["GV end: states %1, fins log %2, waves %3, peak %4, band calls %5, clock top-up ticks %6, last wait %7", KJT_states, KJ_finsLog, KJ_finsWaves, KJ_finsPeak, KJ_bandCalls, gvTopUps, gvW]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false; KJ_beamAbort = true }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
