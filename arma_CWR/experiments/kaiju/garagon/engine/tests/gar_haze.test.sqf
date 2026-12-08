// ============================================================================
//  [garagon haze] Garagon's glow 7 fins with and without the glow's blue haze. Written by
//  gen_haze_tests.py; edit that, not this. One GARG7 RESULT line at the end.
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
triEnableShadows
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4836.6, 4092.0, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARG7 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARG7 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
// glow 7's spine light (kjxins.sqs KJG_SPINE_LIGHT), following the strongest band
kgSpine = { private ["_b"]; _b = _this; if (_b > 1.5) then { _b = 1.5 }; if (kg7) then { if (_b > 0.02) then { kjLight [kg, "spine", [0, -16, 20], [0.12, 0.45, 1.1], 0.35 * _b] } else { kjLight [kg, "spine", [0, 0, 0], [0, 0, 0], 0] } } }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands; _s call kgSpine }
kgSet7 = { private ["_i", "_m"]; _i = 0; _m = 0; { kjGlowSel [kg, _x, _this select _i, 0]; if ((_this select _i) > _m) then { _m = _this select _i }; _i = _i + 1 } forEach kgBands; _m call kgSpine }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 181.2; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
if (true) then { kjSet [kg, "glowLook", 3]; kjSet [kg, "glowTex", 0.9]; kjSet [kg, "glowFacet", 0.25]; kjSet [kg, "glowGain", 1.2]; kjSet [kg, "glowCore", 0.6]; kjSet [kg, "glowEdge", 0.35]; kjSet [kg, "glowHotCore", 0.7]; kjSet [kg, "glowStone", 0.35]; kjSet [kg, "finLight", 1.0]; kjSet [kg, "finReach", 5]; kjSet [kg, "lightFlare", 0] }
kg7 = false
kg7 = kjSet [kg, "glowLight", 0]
if (kg7) then { kjSet [kg, "glowLight", 4]; kjSet [kg, "glowColR", 0.12]; kjSet [kg, "glowColG", 0.42]; kjSet [kg, "glowColB", 1]; kjSet [kg, "glowHotR", 0.18]; kjSet [kg, "glowHotG", 0.5]; kjSet [kg, "glowHotB", 1]; kjSet [kg, "glowHotCore", 0.3]; kjSet [kg, "finLight", 3]; kjSet [kg, "finReach", 8]; kjSet [kg, "glowFacet", 0]; kjSet [kg, "glowEdge", 0.75]; kjSet [kg, "glowStone", 0.1] }
logInfo format ["GARG7 glow 7 %1: glowLight %2 finLight %3 finReach %4 gain %5", kg7, kjGet [kg, "glowLight"], kjGet [kg, "finLight"], kjGet [kg, "finReach"], kjGet [kg, "glowGain"]]
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 30
triScreenshot "00_warmup_discard"
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
kgH = false
if (kg7) then { kgH = kjSet [kg, "glowHaze", 1] }
[kgH, "the binary has glowHaze (the kaiju glow haze)"] call kgChk
logInfo format ["GARH haze %1: glowHaze %2", kgH, kjGet [kg, "glowHaze"]]
// ---- day ----
setAccTime 1
setDate [1985, 6, 10, 13, 0]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "day_B_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "day_B_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "day_B_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "day_B_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
triSetView ([[4849.6, 4107.0, 24], [0, -8, 21]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "day_C_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "day_C_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "day_C_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "day_C_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
0 call kgAll
// ---- dusk ----
setAccTime 1
setDate [1985, 6, 10, 18, 27]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "dusk_B_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "dusk_B_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "dusk_B_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "dusk_B_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
triSetView ([[4849.6, 4107.0, 24], [0, -8, 21]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "dusk_C_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "dusk_C_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "dusk_C_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "dusk_C_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
0 call kgAll
// ---- night ----
setAccTime 1
setDate [1985, 6, 10, 22, 30]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "night_B_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "night_B_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "night_B_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "night_B_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
triSetView ([[4849.6, 4107.0, 24], [0, -8, 21]] call kgViewOn)
triSimFrames 20
if (kgH) then { kjSet [kg, "glowHaze", 0] }
if (true) then { 1.0 call kgAll }
triSimFrames 90
triScreenshot "night_C_h000"
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "night_C_h100"
if (kgH) then { kjSet [kg, "glowHaze", 1.6] }
if (true) then { 1.0 call kgAll }
triSimFrames 10
triScreenshot "night_C_h160"
if (kgH) then { kjSet [kg, "glowEdge", 0.35] }
if (kgH) then { kjSet [kg, "glowHaze", 1] }
if (true) then { 1.0 call kgAll }
triSimFrames 20
triScreenshot "night_C_h100e35"
if (kgH) then { kjSet [kg, "glowEdge", 0.75] }
0 call kgAll
0 call kgAll
setAccTime 1
logInfo format ["GARG7 RESULT: %1 checks failed %2", count kgFails, kgFails]
triAssert [(count kgFails) == 0]
triEndTest
