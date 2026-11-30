// ============================================================================
//  [garagon] Fix round 2 (BREATH lane, item 9): which houses the breath leaves
//  standing, and what lights the fires in the field. The v2 clip's staging
//  (Everon, Morton, 10 June 18:27): Garagon planted at the v2 plant point facing
//  house 174, the mission path 174, the barn 176, 172 (KJ_beamPath), at normal
//  speed. Every building within 90 m of the row is listed before and after the
//  breath (class, id, place, damage, height of its origin), every object the
//  breath razed and every fire it lit, with the reason. Frames from the v2
//  camera (4940, 4070, looking WSW, fov 0.75) every 2 s and 11 s after the cut
//  (where v2 showed a house standing in the fire at 54.5 s).
//  Probe, no checks that can fail: KJG RESULT is always 0.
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
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [4836.6, 4088.2, 0]
KJD_class createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 181.3; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 25; KJ_beamT_smokeEvery = 0 }; KJB_SPENT = 25; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kjgGround = { kjgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kjgProbe) select 2 }
kjgCam = "camera" camCreate [4940, 4070, 30]
kjgCam cameraEffect ["internal", "back"]
showCinemaBorder false
if (true) then { kjgCam camSetTarget [4821.2, 4053.3, 20]; kjgCam camSetFov 0.75; kjgCam camCommit 0 }
if (true) then { kjgG0 = [4940, 4070] call kjgGround; kjgGa = [4821.2, 4053.3] call kjgGround; kjgDx = 4821.2 - 4940; kjgDy = 4053.3 - 4070; kjgDz = (kjgGa + 24) - (kjgG0 + 2); kjgL = sqrt (kjgDx * kjgDx + kjgDy * kjgDy + kjgDz * kjgDz); kjgView = [4940, kjgG0 + 2, 4070, kjgDx / kjgL, kjgDz / kjgL, kjgDy / kjgL] }
// the row seen closer, from the field south-east of it (the houses fill the frame)
if (true) then { kjgH0 = [4905, 3955] call kjgGround; kjgHa = [4848, 3995] call kjgGround; kjgDx = 4848 - 4905; kjgDy = 3995 - 3955; kjgDz = (kjgHa + 6) - (kjgH0 + 12); kjgL = sqrt (kjgDx * kjgDx + kjgDy * kjgDy + kjgDz * kjgDz); kjgRowView = [4905, kjgH0 + 12, 3955, kjgDx / kjgL, kjgDz / kjgL, kjgDy / kjgL] }
// the buildings round the row: [object, class, place, damage, origin height above sea level]
kjgList = { private ["_r"]; _r = []; { if (((typeOf _x) != "") && (("Static" countType [_x]) > 0) && (("Man" countType [_x]) == 0) && (("AllVehicles" countType [_x]) == 0) && (!((typeOf _x) in ["KJBreathSeg", "KJBeamProbe", "KJBeamFlame", "KJBeamFlameBig", "KJBeamSmoke", "KJBreathGlowHit", "KJBreathGlowDim", "HeliHEmpty"]))) then { _r = _r + [[_x, typeOf _x, getPos _x, getDammage _x, (getPosASL _x) select 2]] } } forEach (nearestObjects [[4851, 3995, 0], [], 90]); _r }
kjgB0 = call kjgList
logInfo format ["KJG houses before: %1 buildings", count kjgB0]
{ logInfo format ["KJG before: %1", _x] } forEach kjgB0
gvHouseAt = { private ["_b", "_m", "_d", "_p"]; _b = objNull; _m = 9999; { if (((getMass _x) >= 10000) and (("Forest" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0)) then { _p = getPos _x; _d = (((_p select 0) - (_this select 0)) * ((_p select 0) - (_this select 0))) + (((_p select 1) - (_this select 1)) * ((_p select 1) - (_this select 1))); if (_d < _m) then { _b = _x; _m = _d } } } forEach (nearestObjects [[_this select 0, _this select 1, 0], [], 9]); _b }
if (true) then { kjgPath = []; { private ["_h"]; _h = _x call gvHouseAt; if (isNull _h) then { kjgPath = kjgPath + [[_x select 0, _x select 1]] } else { kjgPath = kjgPath + [_h] } } forEach [[4834.5, 3995.1], [4852.3, 3993.5], [4868.1, 3996.0]] }
logInfo format ["KJG path: %1", kjgPath]
triSetView kjgView
triSimFrames 8
triScreenshot "h00_before"
triSetView kjgRowView
triSimFrames 4
triScreenshot "h00b_row_before"
triSetView kjgView
if (true) then { kjgT = time; KJ_beamPath = kjgPath; KJ_beamPathKeep = true; KJ_brainOrder = ["beam", kjgPath select 0] }
triSimUntil { (KJ_beamPhase == "fire") || (time > kjgT + 60) }
kjgTf = time
logInfo format ["KJG fire at %1", kjgTf]
triSimUntil { time > kjgTf + 1 }
triScreenshot "h01_fire_1s"
triSimUntil { time > kjgTf + 3 }
triScreenshot "h02_fire_3s"
triSimUntil { time > kjgTf + 5 }
triScreenshot "h03_fire_5s"
triSimUntil { time > kjgTf + 7 }
triScreenshot "h04_fire_7s"
triSimUntil { (KJ_beamCutAt > 0) || (time > kjgTf + 40) }
kjgTc = KJ_beamCutAt
logInfo format ["KJG cut at %1", kjgTc]
triSimUntil { time > kjgTc + 2 }
triScreenshot "h05_cut_2s"
triSimUntil { time > kjgTc + 6 }
triScreenshot "h06_cut_6s"
triSimUntil { time > kjgTc + 11 }
triScreenshot "h07_cut_11s"
triSetView kjgRowView
triSimFrames 4
triScreenshot "h07b_row_cut_11s"
triSetView kjgView
triSimUntil { time > kjgTc + 20 }
triScreenshot "h08_cut_20s"
triSetView kjgRowView
triSimFrames 4
triScreenshot "h08b_row_cut_20s"
kjgB1 = call kjgList
{ logInfo format ["KJG after: %1 now damage %2 origin height %3 (was %4, sank %5 m)", _x select 1, getDammage (_x select 0), (getPosASL (_x select 0)) select 2, _x select 4, (_x select 4) - ((getPosASL (_x select 0)) select 2)] } forEach kjgB0
logInfo format ["KJG razed by the breath (KJ_beamBurnt): %1", count KJ_beamBurnt]
{ logInfo format ["KJG burnt: %1 %2 at %3 damage %4 mass %5", _x, typeOf _x, getPos _x, getDammage _x, if ((typeOf _x) != "") then { getMass _x } else { -1 }] } forEach KJ_beamBurnt
logInfo format ["KJG ignitions: %1", KJ_beamIgnitions]
{ logInfo format ["KJG fire site: %1 at %2 until %3 smoke %4", typeOf (_x select 0), _x select 1, _x select 2, _x select 3] } forEach KJ_beamSites
logInfo format ["KJG strikes: %1, razed %2, fires %3, path %4", KJ_beamStrikeLog, KJ_beamRazed, KJ_beamFires, KJ_beamPathNow]
logInfo "KJG RESULT: 0 checks failed: []"
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
