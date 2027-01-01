// ============================================================================
//  Garagon engine lane, kjVersion 5: glow look 5 (glowLook 2) and the rim light
//  (rimLight, rimWidth) on Garagon's real model UDGaragon (mount @udgaragon).
//  Written by gen_look5_tests.py; edit that, not this.
//  He stands where the v2 clip plants him (Morton, facing 181), seen from the
//  clip's camera: C = the clip frame (camera 4940 4070, eye 2 m, fov 0.75),
//  T = the same camera through a long lens on his crest (fov 0.22). Dusk 18:27
//  (the clip), day 12:00, night 22:30. Game time is frozen while a view is shot,
//  so every lit frame <set>_<what> has an unlit twin <set>_<what>_u.
//  Frames: <time>_<view>_<what>[_u].png. what: l3_152 (look 3 at 1.52, as the
//  breath sends 0.95), l5_<strength x 100>, rim<x 100>w<width x 100>_s<strength x 100>.
//  Soft checks; one GARL5 RESULT line at the end.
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
kgAt = [4836.6, 4088.2, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARL5 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARL5 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgFov = { kgCam camSetFov _this; kgCam camCommit 0 }
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
// camera [x, y, eye] aimed at a world point [x, y, height above its ground]
kgViewAt = { private ["_c", "_t", "_g0", "_g1"]; _c = _this select 0; _t = _this select 1; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); _g1 = ([_t select 0, _t select 1] call kgGnd) + (_t select 2); [_c select 0, _g0, _c select 1, (_t select 0) - (_c select 0), _g1 - _g0, (_t select 1) - (_c select 1)] }
// camera [x, y, eye] aimed at a model offset of his
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

// ---- the unit -------------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 181.3; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[kjVersion >= 5, format ["kjVersion >= 5 (got %1)", kjVersion]] call kgChk
[(kjGet [kg, "glowLook"]) == 0, "glowLook is 0 (look 2) by default"] call kgChk
[(kjGet [kg, "rimLight"]) == 0, "rimLight is 0 (off) by default"] call kgChk
[(kjGet [kg, "lightDay"]) == 0, "lightDay is 0 (stock) by default"] call kgChk
[(kjGet [kg, "lightAmb"]) == 1, "lightAmb is 1 (stock) by default"] call kgChk
[kjSet [kg, "glowLook", 2], "kjSet glowLook 2"] call kgChk
[(kjGet [kg, "glowLook"]) == 2, "glowLook reads back 2"] call kgChk
logInfo format ["GARL5 traits: col %1 %2 %3, hot %4 %5 %6, tex %7, facet %8, gain %9", kjGet [kg, "glowColR"], kjGet [kg, "glowColG"], kjGet [kg, "glowColB"], kjGet [kg, "glowHotR"], kjGet [kg, "glowHotG"], kjGet [kg, "glowHotB"], kjGet [kg, "glowTex"], kjGet [kg, "glowFacet"], kjGet [kg, "glowGain"]]
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
triSimFrames 30
triScreenshot "00_warmup_discard"
logInfo format ["GARL5 placed: %1 at %2 dir %3, band vertices %4", typeOf kg, getPosASL kg, getDir kg, call kgVerts]
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk

// ---- dusk 18:27, the clip's light ------------------------------------------
setAccTime 1
setDate [1985, 6, 10, 18, 27]
call kgHold
if (true) then { kgT0 = time }
// the eye's accommodation needs most of a minute of game time to settle
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
triSimFrames 3
triScreenshot "dusk_C_l3_152_u"
if (true) then { kjSet [kg, "glowLook", 1]; 1.52 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l3_152"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_030"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_060_u"
if (true) then { 0.6 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_060"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_140_u"
if (true) then { 1.4 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_140"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_l5_200"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim070w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 0.7]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim070w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim200w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 2.0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim200w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w020_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.2]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w020_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w090_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.9]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w090_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w050_s100_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 1.4]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_C_rim140w050_s100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
kjSet [kg, "rimWidth", 0.5]
0.22 call kgFov
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
triSimFrames 3
triScreenshot "dusk_T_l3_152_u"
if (true) then { kjSet [kg, "glowLook", 1]; 1.52 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l3_152"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_030"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_060_u"
if (true) then { 0.6 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_060"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_140_u"
if (true) then { 1.4 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_140"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_l5_200"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim070w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 0.7]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim070w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim200w050_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 2.0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim200w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w020_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.2]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w020_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w090_s000_u"
if (true) then { kjSet [kg, "rimWidth", 0.9]; kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w090_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w050_s100_u"
if (true) then { kjSet [kg, "rimWidth", 0.5]; kjSet [kg, "rimLight", 1.4]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_T_rim140w050_s100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
kjSet [kg, "rimWidth", 0.5]
0.22 call kgFov
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 6
setAccTime 1
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 4
triScreenshot "dusk_T_wave_u"
[(kjGlowWave [kg, kgBands, 2.0, 0.3, 0.25, 0.1, 0.6, 0.7]) == 7, "kjGlowWave queues 7 bands in look 5"] call kgChk
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "dusk_T_wave_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "dusk_T_wave_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "dusk_T_wave_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "dusk_T_wave_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "dusk_T_wave_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "dusk_T_wave_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "dusk_T_wave_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "dusk_T_wave_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "dusk_T_wave_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "dusk_T_wave_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "dusk_T_wave_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "dusk_T_wave_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "dusk_T_wave_13"
triSimUntil { time > kgT0 + 2.8 }
triScreenshot "dusk_T_wave_14"
triSimUntil { time > kgT0 + 3.0 }
triScreenshot "dusk_T_wave_15"
triSimUntil { time > kgT0 + 3.2 }
triScreenshot "dusk_T_wave_16"
triSimUntil { time > kgT0 + 3.4 }
triScreenshot "dusk_T_wave_17"
logInfo format ["GARL5 dusk T wave at the end: %1", call kgNow]
[((call kgNow) select 6) > 0.6, "the wave leaves the afterglow (rest 0.7) on the neck band"] call kgChk
{ kjGlowSel [kg, _x, 0, 1.5] } forEach kgBands
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 0.75 }
triScreenshot "dusk_T_wave_drain"
triSimUntil { time > kgT0 + 2 }
[((call kgNow) select 6) < 0.01, "after the drain every band is back to 0"] call kgChk
setAccTime 0
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
setAccTime 1
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 4
triScreenshot "dusk_C_wave_u"
[(kjGlowWave [kg, kgBands, 2.0, 0.3, 0.25, 0.1, 0.6, 0.7]) == 7, "kjGlowWave queues 7 bands in look 5"] call kgChk
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "dusk_C_wave_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "dusk_C_wave_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "dusk_C_wave_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "dusk_C_wave_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "dusk_C_wave_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "dusk_C_wave_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "dusk_C_wave_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "dusk_C_wave_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "dusk_C_wave_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "dusk_C_wave_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "dusk_C_wave_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "dusk_C_wave_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "dusk_C_wave_13"
triSimUntil { time > kgT0 + 2.8 }
triScreenshot "dusk_C_wave_14"
triSimUntil { time > kgT0 + 3.0 }
triScreenshot "dusk_C_wave_15"
triSimUntil { time > kgT0 + 3.2 }
triScreenshot "dusk_C_wave_16"
triSimUntil { time > kgT0 + 3.4 }
triScreenshot "dusk_C_wave_17"
logInfo format ["GARL5 dusk C wave at the end: %1", call kgNow]
[((call kgNow) select 6) > 0.6, "the wave leaves the afterglow (rest 0.7) on the neck band"] call kgChk
{ kjGlowSel [kg, _x, 0, 1.5] } forEach kgBands
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 0.75 }
triScreenshot "dusk_C_wave_drain"
triSimUntil { time > kgT0 + 2 }
[((call kgNow) select 6) < 0.01, "after the drain every band is back to 0"] call kgChk
setAccTime 0
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0.5] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0] }
triSimFrames 3
triScreenshot "dusk_C_lightday100_u"
if (true) then { kjSet [kg, "lightDay", 1] }
triSimFrames 3
triScreenshot "dusk_C_lightday100"
if (true) then { kjSet [kg, "lightDay", 0] }
if (true) then { kjLight [kg, "l5test", [0, 6, 30], [0.1, 0.35, 1.0], 0.2] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "dusk_C_ld060_amb100_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "dusk_C_ld060_amb100"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "dusk_C_ld060_amb000_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "dusk_C_ld060_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "dusk_C_ld000_amb000_u"
if (true) then { kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "dusk_C_ld000_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
logInfo format ["GARL5 dusk C lightDay: lights on him %1, night %2", kjLightCount kg, kjGet [kg, "lightDay"]]
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0] }

// ---- day 12:00 ------------------------------------------------------------
setAccTime 1
setDate [1985, 6, 10, 12, 0]
call kgHold
if (true) then { kgT0 = time }
// the eye's accommodation needs most of a minute of game time to settle
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
triSimFrames 3
triScreenshot "day_C_l3_152_u"
if (true) then { kjSet [kg, "glowLook", 1]; 1.52 call kgAll }
triSimFrames 3
triScreenshot "day_C_l3_152"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_030"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_060_u"
if (true) then { 0.6 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_060"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_140_u"
if (true) then { 1.4 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_140"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "day_C_l5_200"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
0.22 call kgFov
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
triSimFrames 3
triScreenshot "day_T_l3_152_u"
if (true) then { kjSet [kg, "glowLook", 1]; 1.52 call kgAll }
triSimFrames 3
triScreenshot "day_T_l3_152"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_030"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_060_u"
if (true) then { 0.6 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_060"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_140_u"
if (true) then { 1.4 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_140"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "day_T_l5_200"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
0.22 call kgFov
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_rim140w050_s000_u"
if (true) then { kjSet [kg, "rimLight", 1.4]; 0 call kgAll }
triSimFrames 3
triScreenshot "day_T_rim140w050_s000"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0.5] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0] }
triSimFrames 3
triScreenshot "day_C_lightday100_u"
if (true) then { kjSet [kg, "lightDay", 1] }
triSimFrames 3
triScreenshot "day_C_lightday100"
if (true) then { kjSet [kg, "lightDay", 0] }
if (true) then { kjLight [kg, "l5test", [0, 6, 30], [0.1, 0.35, 1.0], 0.2] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "day_C_ld060_amb100_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "day_C_ld060_amb100"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "day_C_ld060_amb000_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "day_C_ld060_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "day_C_ld000_amb000_u"
if (true) then { kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "day_C_ld000_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
logInfo format ["GARL5 day C lightDay: lights on him %1, night %2", kjLightCount kg, kjGet [kg, "lightDay"]]
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0] }

// ---- night 22:30 ----------------------------------------------------------
setAccTime 1
setDate [1985, 6, 10, 22, 30]
call kgHold
if (true) then { kgT0 = time }
// the eye's accommodation needs most of a minute of game time to settle
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
0.75 call kgFov
triSetView ([[4940, 4070, 2], [4821.2, 4053.3, 24]] call kgViewAt)
0.75 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
triSimFrames 3
triScreenshot "night_C_l3_152_u"
if (true) then { kjSet [kg, "glowLook", 1]; 1.52 call kgAll }
triSimFrames 3
triScreenshot "night_C_l3_152"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll; kjSet [kg, "glowLook", 2] }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_030"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_060_u"
if (true) then { 0.6 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_060"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_140_u"
if (true) then { 1.4 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_140"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "night_C_l5_200"
if (true) then { kjSet [kg, "rimLight", 0]; 0 call kgAll }
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0.5] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0] }
triSimFrames 3
triScreenshot "night_C_lightday100_u"
if (true) then { kjSet [kg, "lightDay", 1] }
triSimFrames 3
triScreenshot "night_C_lightday100"
if (true) then { kjSet [kg, "lightDay", 0] }
if (true) then { kjLight [kg, "l5test", [0, 6, 30], [0.1, 0.35, 1.0], 0.2] }
triSimFrames 3
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "night_C_ld060_amb100_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "night_C_ld060_amb100"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "night_C_ld060_amb000_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "night_C_ld060_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
triSimFrames 3
triScreenshot "night_C_ld000_amb000_u"
if (true) then { kjSet [kg, "lightAmb", 0] }
triSimFrames 3
triScreenshot "night_C_ld000_amb000"
if (true) then { kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
logInfo format ["GARL5 night C lightDay: lights on him %1, night %2", kjLightCount kg, kjGet [kg, "lightDay"]]
if (true) then { kjLight [kg, "l5test", [0, 12, 26], [0.5, 0.8, 2], 0] }

// ---- traits read through, and off again ------------------------------------------
setAccTime 1
kjSet [kg, "glowColR", 1]
kjSet [kg, "glowColG", 0.4]
kjSet [kg, "glowColB", 0.1]
[abs ((kjGet [kg, "glowColG"]) - 0.4) < 0.001, "glowColG reads back 0.4"] call kgChk
setDate [1985, 6, 10, 18, 27]
call kgHold
triSetView ([[4940, 4070, 2], [0, -3, 24]] call kgViewOn)
0.22 call kgFov
triSimFrames 30
1 call kgAll
triSimFrames 4
triScreenshot "dusk_T_orange_l5_100"
0 call kgAll
kjSet [kg, "glowLook", 0]
kjSet [kg, "rimLight", 0]
[(kjGet [kg, "glowLook"]) == 0, "glowLook back to 0"] call kgChk
kjClear kg
logInfo format ["GARL5 RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
