// ============================================================================
//  [garagon] The review clip: one still camera, one continuous take at 1x.
//  Written by gen_gvclip.py (stage r3_motion_walk; edit that, not this file).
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
if (isNil "GV_start") then { GV_start = [4850, 4043] }
if (isNil "GV_dir0") then { GV_dir0 = 97 }
if (isNil "GV_plant") then { GV_plant = [4899.6, 4036.9] }
if (isNil "GV_recFrom") then { GV_recFrom = 0.2 }
if (isNil "GV_stopEarly") then { GV_stopEarly = -1000 }
if (isNil "GV_tgt") then { GV_tgt = [4834.5, 3995.1, 6] }
if (isNil "GV_path") then { GV_path = [] }
if (isNil "GV_cam") then { GV_cam = [4933, 4093.3, 3, 4865.9, 4041, 15] }
if (isNil "GV_fov") then { GV_fov = 0.45 }
if (isNil "GV_skipRoar") then { GV_skipRoar = true }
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
gvTp = time
// the stepped clock: every frame advances game time by exactly GV_dt. AppIdle's step is the wall time since
// its last call, capped at 0.3 s, times the acc time. A tick at acc (missing / 0.3) therefore never passes
// the goal; when the wall wait was under 0.3 s it falls short, the wait (gvW frames of the render-only pump)
// is doubled and another tick tops the frame up. Clear-only wait frames ran anywhere from about 1000 to
// 6300 fps on 2026-11-23 (clipv2, clipv2b), so no fixed wait is safe. Game time counts whole ms and a tick's
// share is rounded (steptest2: asking half a ms extra gave 0.032 / 0.034 pairs), so the tick asks for exactly what
// is missing.
if (isNil "GV_dt") then { GV_dt = 0.033 }
gvW = 3000
gvTopUps = 0
gvWait = { private ["_n"]; _n = gvW; while { _n > 0 } do { if (_n > 600) then { triWaitFrames 600 } else { triWaitFrames _n }; _n = _n - 600 } }
gvStep = { private ["_goal", "_i"]; gvK = gvK + 1; _goal = gvClock + gvK * GV_dt; _i = 0; while { ((_goal - time) > 0.0005) && (_i < 12) } do { call gvWait; setAccTime ((_goal - time) / 0.3); triSimFrames 1; setAccTime 0; _i = _i + 1; if ((_goal - time) > 0.0005) then { gvW = gvW * 2; if (gvW > 6000) then { gvW = 6000 }; gvTopUps = gvTopUps + 1 } }; if (_i == 1) then { gvW = gvW * 0.98; if (gvW < 30) then { gvW = 30 } } }
gvClock = time
gvK = 0
triSimUntil { time > gvTp + 0.4 }
logInfo format ["GVF 0 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 0, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0000"
triSimUntil { time > gvTp + 0.8 }
logInfo format ["GVF 1 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 1, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0001"
triSimUntil { time > gvTp + 1.2 }
logInfo format ["GVF 2 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 2, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0002"
triSimUntil { time > gvTp + 1.6 }
logInfo format ["GVF 3 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 3, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0003"
triSimUntil { time > gvTp + 2 }
logInfo format ["GVF 4 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 4, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0004"
triSimUntil { time > gvTp + 2.4 }
logInfo format ["GVF 5 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 5, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0005"
triSimUntil { time > gvTp + 2.8 }
logInfo format ["GVF 6 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 6, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0006"
triSimUntil { time > gvTp + 3.2 }
logInfo format ["GVF 7 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 7, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0007"
triSimUntil { time > gvTp + 3.6 }
logInfo format ["GVF 8 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 8, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0008"
triSimUntil { time > gvTp + 4 }
logInfo format ["GVF 9 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 9, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0009"
triSimUntil { time > gvTp + 4.4 }
logInfo format ["GVF 10 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 10, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0010"
triSimUntil { time > gvTp + 4.8 }
logInfo format ["GVF 11 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 11, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0011"
triSimUntil { time > gvTp + 5.2 }
logInfo format ["GVF 12 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 12, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0012"
triSimUntil { time > gvTp + 5.6 }
logInfo format ["GVF 13 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 13, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0013"
triSimUntil { time > gvTp + 6 }
logInfo format ["GVF 14 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 14, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0014"
triSimUntil { time > gvTp + 6.4 }
logInfo format ["GVF 15 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 15, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0015"
triSimUntil { time > gvTp + 6.8 }
logInfo format ["GVF 16 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 16, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0016"
triSimUntil { time > gvTp + 7.2 }
logInfo format ["GVF 17 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 17, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0017"
triSimUntil { time > gvTp + 7.6 }
logInfo format ["GVF 18 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 18, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0018"
triSimUntil { time > gvTp + 8 }
logInfo format ["GVF 19 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 19, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0019"
triSimUntil { time > gvTp + 8.4 }
logInfo format ["GVF 20 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 20, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0020"
triSimUntil { time > gvTp + 8.8 }
logInfo format ["GVF 21 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 21, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0021"
triSimUntil { time > gvTp + 9.2 }
logInfo format ["GVF 22 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 22, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0022"
triSimUntil { time > gvTp + 9.6 }
logInfo format ["GVF 23 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 23, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0023"
triSimUntil { time > gvTp + 10 }
logInfo format ["GVF 24 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 24, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0024"
triSimUntil { time > gvTp + 10.4 }
logInfo format ["GVF 25 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 25, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0025"
triSimUntil { time > gvTp + 10.8 }
logInfo format ["GVF 26 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 26, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0026"
triSimUntil { time > gvTp + 11.2 }
logInfo format ["GVF 27 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 27, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0027"
triSimUntil { time > gvTp + 11.6 }
logInfo format ["GVF 28 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 28, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0028"
triSimUntil { time > gvTp + 12 }
logInfo format ["GVF 29 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 29, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0029"
triSimUntil { time > gvTp + 12.4 }
logInfo format ["GVF 30 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 30, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0030"
triSimUntil { time > gvTp + 12.8 }
logInfo format ["GVF 31 %1 %2 %3 %4 %5 %6 %7 %8 %9", time, getPosASL kaiju, getDir kaiju, KJ_state, KJ_brainPhase, getMove kaiju, KJ_beamPhase, KJ_beamCharge, KJ_finsNow]
if ((!gvOrdered) && ((call gvProg) > (gvL - GV_stopEarly))) then { gvOrdered = true; if (GV_skipRoar) then { KJB_lastRoar = time }; if ((count gvPathObjs) > 0) then { KJ_beamPath = gvPathObjs; KJ_beamPathKeep = true }; KJ_brainOrder = ["beam", GV_tgt]; logInfo format ["GV order beam at frame 31, time %1, at %2, path %3", time, getPos kaiju, gvPathObjs] }
triScreenshot "f0031"
setAccTime 1
logInfo format ["GV end: states %1, fins log %2, waves %3, peak %4, band calls %5, clock top-up ticks %6, last wait %7", KJT_states, KJ_finsLog, KJ_finsWaves, KJ_finsPeak, KJ_bandCalls, gvTopUps, gvW]
logInfo "GV END"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false; KJ_beamAbort = true }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
