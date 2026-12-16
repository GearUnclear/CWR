// ============================================================================
//  Dedushka integration: the walk-and-crush pass through a village with the
//  final models (GitHub #218). The final models collide with one box per bone,
//  and those boxes threw the DEAD body out of Morton's houses; this walks the
//  LIVING creature through the same houses. The brain walks him (the order
//  "drawn"), nobody is armed, nobody fires.
//
//      run-kj.ps1 -Name kj_walk                      UDDedushka
//      run-kj.ps1 -Name kj_walk -Params hound        UDDedushkaHound
//      run-kj.ps1 -Name kj_walk -Params garagon      UDGaragon
//
//  Three legs, about 390 m: in along the main row (the demo's line), across the
//  row to the green, and south through the houses below the road.
//  Every frame: no step longer than the walk can make (over 1 m more than 6 m/s
//  gives), his feet on the terrain (the houses do not lift him), and no house
//  still standing in his legs. At the end: he arrived each time, houses fell,
//  he is alive and unhurt.
//  Soft checks; the verdict is the KJW RESULT line.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [5200, 4160, 0]
setDate [1985, 6, 10, 12, 0]
0 setOvercast 0.2
0 setFog 0
setViewDistance 1500
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDDedushka" }
kjwC = createCenter civilian
kjwG = createGroup civilian
kaiju = objNull
kjwAt = [4790, 4004, 0]
KJD_class createUnit [kjwAt, kjwG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjwAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJW CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJW ok: %1", _this select 1] } }
[KJ_native, "the kaiju binary (the per-frame ground reading needs it)"] call kjChk
kjwProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjwCam = "camera" camCreate [4960, 3960, 3]
kjwCam cameraEffect ["internal", "back"]
showCinemaBorder false
enableRadio false
// [east, north, up, aim height] of the eye, from his feet
kjwView = { private ["_p", "_g"]; _p = getPosASL kaiju; kjwProbe setPos [(_p select 0) + (_this select 0), (_p select 1) + (_this select 1), 0]; _g = ((getPosASL kjwProbe) select 2) + (_this select 2); triSetView [(_p select 0) + (_this select 0), _g, (_p select 1) + (_this select 1), 0 - (_this select 0), (_p select 2) + (_this select 3) - _g, 0 - (_this select 1)] }
logInfo format ["KJW start: creature %1, native %2, height %3, at %4, unkillable %5", typeOf kaiju, KJ_native, KJ_heightM, getPosASL kaiju, KJ_unkillable]
[60, -60, 6, 16] call kjwView
triSimFrames 6
triScreenshot "00_warmup_discard"

// ---- the watch, frame by frame (a test line like triSimUntil only looks every few frames) --
if (true) then { KJFW_on = true; [kaiju] exec "kj\brain\framewatch.sqs" }
kjwGo = { kjwTo = _this; kjwLegT = time; kjwFell0 = KJ_crushStats select 0; KJ_brainOrder = ["drawn", _this] }
kjwOver = { ((KJ_state == "idle") && (time > (kjwLegT + 3))) || (time > (kjwLegT + 200)) }
kjwSay = { logInfo format ["KJW leg %1: %2 s, at %3, %4 m from %5, buildings felled %6, crush %7, jumps %8, feet over the terrain %9 m", _this, time - kjwLegT, getPosASL kaiju, [getPos kaiju, kjwTo] call KJB_fnDist, kjwTo, (KJ_crushStats select 0) - kjwFell0, KJ_crushStats, KJFW_jumps, [KJFW_down, KJFW_up]] }

// ---- leg 1: in along the main row -----------------------------------------------------
[5003, 4004, 0] call kjwGo
triSimUntil { (((getPos kaiju) select 0) > 4965) || (call kjwOver) }
[60, -60, 6, 16] call kjwView
triSimFrames 2
triScreenshot "01_in_the_row"
triSimUntil { call kjwOver }
"1 (the row)" call kjwSay
[([getPos kaiju, kjwTo] call KJB_fnDist) < 14, "leg 1: he arrived"] call kjChk
[(KJ_crushStats select 0) > kjwFell0, "leg 1: houses fell in his way"] call kjChk
[60, -60, 6, 16] call kjwView
triSimFrames 2
triScreenshot "02_at_the_end_of_the_row"

// ---- leg 2: across to the green -------------------------------------------------------
[5036, 3925, 0] call kjwGo
triSimUntil { call kjwOver }
"2 (the green)" call kjwSay
[([getPos kaiju, kjwTo] call KJB_fnDist) < 14, "leg 2: he arrived"] call kjChk

// ---- leg 3: south through the houses below the road -----------------------------------
[5036, 3825, 0] call kjwGo
triSimUntil { (((getPos kaiju) select 1) < 3868) || (call kjwOver) }
[70, 20, 6, 14] call kjwView
triSimFrames 2
triScreenshot "03_into_the_houses_below_the_road"
triSimUntil { call kjwOver }
"3 (below the road)" call kjwSay
[([getPos kaiju, kjwTo] call KJB_fnDist) < 14, "leg 3: he arrived"] call kjChk
[(KJ_crushStats select 0) > kjwFell0, "leg 3: houses fell in his way"] call kjChk
[70, 20, 6, 14] call kjwView
triSimFrames 2
triScreenshot "04_the_end_of_the_walk"

// ---- what the walk was ----------------------------------------------------------------
KJFW_on = false
triSimUntil { KJFW_done }
logInfo format ["KJW end: recorder jumps %1, crush %2, pushes %3, footfalls %4, top speed %5, damage %6, revived %7", KJT_jumps, KJ_crushStats, KJ_crushPushes, KJ_footfall select 0, KJT_maxSpeed, getDammage kaiju, KJ_revived]
[(KJFW_frames / KJFW_secs) > 10, format ["watched frame by frame (%1 frames in %2 s, longest %3 s)", KJFW_frames, KJFW_secs, KJFW_gap]] call kjChk
[KJFW_path > 350, format ["he covered the way (%1 m)", KJFW_path]] call kjChk
[(count KJFW_jumps) == 0, format ["nothing threw or shoved him (%1 frames did)", count KJFW_jumps]] call kjChk
[(count KJT_jumps) == 0, "the recorder saw no jump either"] call kjChk
[KJFW_up < 1, format ["no house lifted him (%1 m over the terrain at most)", KJFW_up]] call kjChk
[KJFW_down > -1, format ["he was not set into the ground (%1 m at the lowest)", KJFW_down]] call kjChk
[(count KJFW_in) == 0, "no house still stood in his legs"] call kjChk
[(KJ_crushStats select 0) >= 5, "five houses or more fell on the way"] call kjChk
[(alive kaiju) && ((getDammage kaiju) < 0.05) && (KJ_revived == 0), "he is alive and unhurt"] call kjChk
logInfo format ["KJW RESULT: %1 checks failed: %2", count kjFails, kjFails]
// the engine's light and emitter must be gone before the game exits (integration NOTES, engine request 1)
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
// The verdict is the RESULT line above, read by run-kj.ps1 from the game's log (not a failing triAssert).
triEndTest
