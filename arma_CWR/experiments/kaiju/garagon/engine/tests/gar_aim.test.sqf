// ============================================================================
//  Garagon engine lane, kjVersion 4: the aim layer (kjAim, kjAimBones,
//  kjAimGet) on Garagon's real model (UDGaragon, mount @udgaragon, read only).
//  The head, neck and upper body turn on top of the playing clip, and the
//  memory points in the head (gar_breath, gar_breath_dir, ded_mouth and
//  ded_furnace, which sits at the mouth on Garagon) turn with them, so the
//  breath can leave from where the head really points.
//  He faces north and plays his own standing clip; no script set runs. Views:
//  A = from ahead on his right (north east) at about 110 m, eye height 30 m;
//  T = from high above and a little behind, looking down on his head;
//  S = from his right side. Soft checks, one GARAIM RESULT line at the end.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4080, 0]
setDate [1985, 6, 10, 11, 0]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2000
showCinemaBorder false
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4790, 4004, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARAIM CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARAIM ok: %1", _this select 1] } }
kgCam = "camera" camCreate [4790, 3880, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.7
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kgAim = [0, 0, 30]
// the view from a spot [x, y, eye height above the ground] at a point of him [right, forward, up]
kgView = { private ["_g", "_f"]; kgProbe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL kgProbe) select 2) + (_this select 2); _f = kjPoint [kg, kgAim]; [_this select 0, _g, _this select 1, (_f select 0) - (_this select 0), (_f select 2) - _g, (_f select 1) - (_this select 1)] }
// heading (degrees, from north, clockwise) and pitch of the breath: gar_breath to gar_breath_dir
kgBeam = { private ["_a", "_b", "_dx", "_dy", "_dz"]; _a = kjPoint [kg, "gar_breath"]; _b = kjPoint [kg, "gar_breath_dir"]; _dx = (_b select 0) - (_a select 0); _dy = (_b select 1) - (_a select 1); _dz = (_b select 2) - (_a select 2); [_dx atan2 _dy, _dz atan2 (sqrt (_dx * _dx + _dy * _dy)), _a] }
kgDist = { private ["_a", "_b"]; _a = _this select 0; _b = _this select 1; sqrt (((_a select 0) - (_b select 0)) ^ 2 + ((_a select 1) - (_b select 1)) ^ 2 + ((_a select 2) - (_b select 2)) ^ 2) }
kgHdiff = { private ["_d"]; _d = (_this select 0) - (_this select 1); if (_d > 180) then { _d = _d - 360 }; if (_d < -180) then { _d = _d + 360 }; _d }
kgPts = { [kjPoint [kg, "gar_breath"], kjPoint [kg, "ded_mouth"], kjPoint [kg, "ded_furnace"], kjPoint [kg, "gar_throat"], kjPoint [kg, "ded_head"]] }

// ---- the unit -------------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[(format ["%1", kjVersion]) == (format ["%1", 4]), format ["kjVersion == 4 (got %1)", kjVersion]] call kgChk
triSetView ([4870, 4090, 30] call kgView)
triSimFrames 30
triScreenshot "00_warmup_discard"
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
[(count (kjAimGet kg)) == 0, "no aim layer before kjAim"] call kgChk
[(count (kjPoint [kg, "gar_breath"])) == 3, "gar_breath is a memory point of the model"] call kgChk
[(count (kjPoint [kg, "gar_breath_dir"])) == 3, "gar_breath_dir is a memory point of the model"] call kgChk

// ---- rest ----------------------------------------------------------------------------
kgB0 = call kgBeam
kgP0 = call kgPts
logInfo format ["GARAIM rest: move %1, dir %2, beam [heading, pitch, origin] %3, points [breath, mouth, furnace, throat, head] %4", getMove kg, getDir kg, kgB0, kgP0]
triSetView ([4870, 4090, 30] call kgView)
triSimFrames 4
triScreenshot "a0_front_rest"
triSetView ([4800, 3980, 140] call kgView)
triSimFrames 4
triScreenshot "t0_top_rest"
triSetView ([4900, 4020, 25] call kgView)
triSimFrames 4
triScreenshot "s0_side_rest"

// ---- yaw 25 to his right, default bones, over 2 s ------------------------------------
[kjAim [kg, 25, 0, 2], "kjAim [kg, 25, 0, 2]"] call kgChk
kgAg = kjAimGet kg
logInfo format ["GARAIM aim set: %1", kgAg]
[(count (kgAg select 5)) == 4, "four default bones"] call kgChk
[({ ((_x select 2) >= 0) && ((_x select 4) > 0) } count (kgAg select 5)) == 4, format ["every default bone is in his skeleton and has a pivot (%1)", kgAg select 5]] call kgChk
triSetView ([4870, 4090, 30] call kgView)
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 0.5 }
logInfo format ["GARAIM ramp 0.5 s: aim %1 beam %2", kjAimGet kg, call kgBeam]
triScreenshot "a1_front_yaw25_t05"
triSimUntil { time > kgT0 + 1.0 }
logInfo format ["GARAIM ramp 1.0 s: aim %1 beam %2", kjAimGet kg, call kgBeam]
triScreenshot "a1_front_yaw25_t10"
triSimUntil { time > kgT0 + 1.5 }
logInfo format ["GARAIM ramp 1.5 s: aim %1 beam %2", kjAimGet kg, call kgBeam]
triScreenshot "a1_front_yaw25_t15"
triSimUntil { time > kgT0 + 2.5 }
kgB1 = call kgBeam
kgP1 = call kgPts
logInfo format ["GARAIM yaw 25: aim %1, beam %2, points %3", kjAimGet kg, kgB1, kgP1]
triScreenshot "a1_front_yaw25"
triSetView ([4800, 3980, 140] call kgView)
triSimFrames 4
triScreenshot "t1_top_yaw25"
triSetView ([4900, 4020, 25] call kgView)
triSimFrames 4
triScreenshot "s1_side_yaw25"
kgTurn = [kgB1 select 0, kgB0 select 0] call kgHdiff
logInfo format ["GARAIM breath heading against the rest frame (the idle clip sways the head too): %1", kgTurn]
[(([kgP0 select 0, kgP1 select 0] call kgDist)) > 2, format ["gar_breath moved with the head (%1 m)", [kgP0 select 0, kgP1 select 0] call kgDist]] call kgChk
[(([kgP0 select 1, kgP1 select 1] call kgDist)) > 2, format ["ded_mouth moved with the head (%1 m)", [kgP0 select 1, kgP1 select 1] call kgDist]] call kgChk
[(([kgP0 select 2, kgP1 select 2] call kgDist)) > 2, format ["ded_furnace (at the mouth) moved with the head (%1 m)", [kgP0 select 2, kgP1 select 2] call kgDist]] call kgChk

// ---- yaw 25 to his left and 12 down, over 3 s ------------------------------------------
[kjAim [kg, -25, -12, 3], "kjAim [kg, -25, -12, 3]"] call kgChk
triSetView ([4870, 4090, 30] call kgView)
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 1.5 }
triScreenshot "a2_front_left_mid"
triSimUntil { time > kgT0 + 3.5 }
kgB2 = call kgBeam
logInfo format ["GARAIM yaw -25 pitch -12: aim %1, beam %2", kjAimGet kg, kgB2]
triScreenshot "a2_front_left_down"
triSetView ([4800, 3980, 140] call kgView)
triSimFrames 4
triScreenshot "t2_top_left_down"
triSetView ([4900, 4020, 25] call kgView)
triSimFrames 4
triScreenshot "s2_side_left_down"
kgTurn2 = [kgB2 select 0, kgB0 select 0] call kgHdiff
logInfo format ["GARAIM breath against the rest frame: heading %1, pitch %2", kgTurn2, (kgB2 select 1) - (kgB0 select 1)]

// ---- a sweep: left to right over 4 s, frames every 0.5 s from the front ---------------
[kjAim [kg, 20, -8, 4], "kjAim [kg, 20, -8, 4] (the sweep)"] call kgChk
triSetView ([4870, 4090, 30] call kgView)
if (true) then { kgT0 = time; kgSweep = [] }
triSimUntil { time > kgT0 + 0.5 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w1_sweep"
triSimUntil { time > kgT0 + 1.0 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w2_sweep"
triSimUntil { time > kgT0 + 1.5 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w3_sweep"
triSimUntil { time > kgT0 + 2.0 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w4_sweep"
triSimUntil { time > kgT0 + 2.5 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w5_sweep"
triSimUntil { time > kgT0 + 3.0 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w6_sweep"
triSimUntil { time > kgT0 + 3.5 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w7_sweep"
triSimUntil { time > kgT0 + 4.2 }
kgSweep = kgSweep + [[time - kgT0, (kjAimGet kg) select 0, (call kgBeam) select 0]]
triScreenshot "w8_sweep"
logInfo format ["GARAIM sweep [seconds, aim yaw, breath heading]: %1", kgSweep]
[(((kgSweep select 7) select 2) - ((kgSweep select 0) select 2)) > 25, "the breath heading tracked the sweep from left to right"] call kgChk

// ---- head only: kjAimBones with one bone and a given parent -----------------------------
[(kjAimBones [kg, [["hlava", 1]]]) == 1, "kjAimBones [kg, [[hlava, 1]]]"] call kgChk
[kjAim [kg, 30, 0, 0], "kjAim at once to 30, head only"] call kgChk
triSimFrames 3
triSetView ([4800, 3980, 140] call kgView)
triSimFrames 3
triScreenshot "t3_top_head_only_30"
kgB3 = call kgBeam
// the same clip moment with and without the aim (both read in one frame)
if (true) then { kjAim [kg, 0, 0, 0]; kgI0 = call kgBeam; kjAim [kg, 30, 0, 0]; kgI1 = call kgBeam }
logInfo format ["GARAIM head only 30: aim %1, beam %2; same moment unaimed %3 aimed %4", kjAimGet kg, kgB3, kgI0, kgI1]
[abs (([kgI1 select 0, kgI0 select 0] call kgHdiff) - 30) < 1.5, format ["head only: the breath turned 30 (%1)", [kgI1 select 0, kgI0 select 0] call kgHdiff]] call kgChk

// ---- back to the clip's own pose ---------------------------------------------------------
[(kjAimBones [kg, [["zebra", 0.15], ["hrudnik", 0.25], ["krk", 0.3], ["hlava", 0.3]]]) == 4, "kjAimBones back to the default four"] call kgChk
// the same clip moment unaimed, turned right, turned left and down, turned up: all read in one frame
if (true) then { kjAim [kg, 0, 0, 0]; kgI0 = call kgBeam; kgJ0 = call kgPts; kjAim [kg, 25, 0, 0]; kgI1 = call kgBeam; kgJ1 = call kgPts; kjAim [kg, -25, -12, 0]; kgI2 = call kgBeam; kjAim [kg, 0, 15, 0]; kgI3 = call kgBeam; kjAim [kg, 0, 0, 0]; kgI4 = call kgBeam; kgJ4 = call kgPts }
logInfo format ["GARAIM same moment: unaimed %1, right 25 %2, left 25 down 12 %3, up 15 %4, back %5; points unaimed %6 right %7", kgI0, kgI1, kgI2, kgI3, kgI4, kgJ0, kgJ1]
[abs (([kgI1 select 0, kgI0 select 0] call kgHdiff) - 25) < 1.5, format ["the breath turns 25 to his right (%1)", [kgI1 select 0, kgI0 select 0] call kgHdiff]] call kgChk
[abs (([kgI2 select 0, kgI0 select 0] call kgHdiff) + 25) < 2.5, format ["the breath turns 25 to his left (%1)", [kgI2 select 0, kgI0 select 0] call kgHdiff]] call kgChk
[abs (((kgI2 select 1) - (kgI0 select 1)) + 12) < 2.5, format ["the breath pitches 12 down (%1)", (kgI2 select 1) - (kgI0 select 1)]] call kgChk
[abs (((kgI3 select 1) - (kgI0 select 1)) - 15) < 2.5, format ["the breath pitches 15 up (%1)", (kgI3 select 1) - (kgI0 select 1)]] call kgChk
[([kgJ0 select 0, kgJ4 select 0] call kgDist) < 0.01, format ["at 0 gar_breath is exactly where the clip has it (%1 m)", [kgJ0 select 0, kgJ4 select 0] call kgDist]] call kgChk
[([kgJ0 select 3, kgJ1 select 3] call kgDist) > 0.5, format ["gar_throat (in the neck) turns too (%1 m)", [kgJ0 select 3, kgJ1 select 3] call kgDist]] call kgChk
kjAim [kg, 25, 0, 0]
triSimFrames 2
kjAim [kg, 25, 0, 0]
[kjAim [kg, 0, 0, 1.5], "kjAim [kg, 0, 0, 1.5]"] call kgChk
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 2 }
kgB4 = call kgBeam
kgP4 = call kgPts
logInfo format ["GARAIM back to 0: aim %1, beam %2, points %3", kjAimGet kg, kgB4, kgP4]
triSetView ([4870, 4090, 30] call kgView)
triSimFrames 4
triScreenshot "a4_front_back_to_rest"
[((kjAimGet kg) select 0) == 0, "the ramp back ends at 0"] call kgChk
[(kjAimBones [kg, []]) == 0, "an empty list removes the aim layer"] call kgChk

kjClear kg
logInfo format ["GARAIM RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
