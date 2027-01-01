// ============================================================================
//  [garagon round 3, GLOW] glow look 6 (glowLook 3: glowing rock), the fin light, the breath's light on
//  his body and the rim light, on Garagon's real model UDGaragon, close cameras, dusk 18:27 and night 22:30.
//  Written by gen_look6_tests.py; edit that, not this. Frames <time>_<view>_<what>[_u].png (_u: the unlit
//  twin of the same frozen instant). Soft checks; one GARL6 RESULT line at the end.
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
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARL6 CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARL6 ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4940, 4070, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.75
kgCam camCommit 0
kgFov = { kgCam camSetFov _this; kgCam camCommit 0 }
kgProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kgGnd = { kgProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kgProbe) select 2 }
// camera [x, y, eye] aimed at a model point of his (a memory point name or [right, forward, up])
kgViewOn = { private ["_c", "_f", "_g0"]; _c = _this select 0; _f = kjPoint [kg, _this select 1]; _g0 = ([_c select 0, _c select 1] call kgGnd) + (_c select 2); [_c select 0, _g0, _c select 1, (_f select 0) - (_c select 0), (_f select 2) - _g0, (_f select 1) - (_c select 1)] }
kgAll = { private ["_s"]; _s = _this; { kjGlowSel [kg, _x, _s, 0] } forEach kgBands }
kgRamp = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }
// a world point (ASL) as his model offset [right, forward, up from his feet]
kgToModel = { private ["_p", "_k", "_d", "_x", "_y"]; _p = _this; _k = getPosASL kg; _d = getDir kg; _x = (_p select 0) - (_k select 0); _y = (_p select 1) - (_k select 1); [_x * (cos _d) - _y * (sin _d), _x * (sin _d) + _y * (cos _d), (_p select 2) - (_k select 2)] }
// the breath's light as fns.sqf KJ_beam_fnLights lays it: [metres ahead along the breath, metres below the
// mouth, colour, brightness]
kgBreathLight = { private ["_e", "_c", "_d", "_l", "_u", "_p"]; _e = _this; _c = kjPoint [kg, "gar_breath"]; _d = kjPoint [kg, "gar_breath_dir"]; _u = [(_d select 0) - (_c select 0), (_d select 1) - (_c select 1), (_d select 2) - (_c select 2)]; _l = sqrt (((_u select 0) ^ 2) + ((_u select 1) ^ 2) + ((_u select 2) ^ 2)); if (_l < 0.01) then { _l = 1 }; _p = [(_c select 0) + (_u select 0) / _l * (_e select 0), (_c select 1) + (_u select 1) / _l * (_e select 0), (_c select 2) + (_u select 2) / _l * (_e select 0) - (_e select 1)]; kjLight [kg, "breath", _p call kgToModel, _e select 2, _e select 3] }
kgLook6 = { kjSet [kg, "glowLook", 3]; kjSet [kg, "glowTex", 0.9]; kjSet [kg, "glowFacet", 0.25]; kjSet [kg, "glowCore", 0.6]; kjSet [kg, "glowEdge", 0.35]; kjSet [kg, "glowHotCore", 0.45]; kjSet [kg, "glowStone", 0.35]; kjSet [kg, "finLight", 0] }

// ---- the unit -------------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 181.2; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[kjVersion >= 5, format ["kjVersion >= 5 (got %1)", kjVersion]] call kgChk
[(kjGet [kg, "finLight"]) == 0, "finLight is 0 (off) by default"] call kgChk
[(kjGet [kg, "lightFlare"]) == 1, "lightFlare is 1 (stock) by default"] call kgChk
[kjSet [kg, "glowCore", 0.6], "kjSet glowCore (look 6 traits are known)"] call kgChk
[kjSet [kg, "glowLook", 3], "kjSet glowLook 3"] call kgChk
[(kjGet [kg, "glowLook"]) == 3, "glowLook reads back 3"] call kgChk
call kgLook6
logInfo format ["GARL6 traits: core %1 edge %2 hotCore %3 stone %4 tex %5 facet %6 finLight %7 finReach %8 flare %9", kjGet [kg, "glowCore"], kjGet [kg, "glowEdge"], kjGet [kg, "glowHotCore"], kjGet [kg, "glowStone"], kjGet [kg, "glowTex"], kjGet [kg, "glowFacet"], kjGet [kg, "finLight"], kjGet [kg, "finReach"], kjGet [kg, "lightFlare"]]
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
triSimFrames 30
triScreenshot "00_warmup_discard"
logInfo format ["GARL6 placed: %1 at %2 dir %3, band vertices %4", typeOf kg, getPosASL kg, getDir kg, call kgVerts]
[({ _x > 0 } count (call kgVerts)) == 7, "every band is on the model"] call kgChk
kgPath = kjGlowSelGet [kg, "kj_glow1"]; if ((count kgPath) > 5) then { [(kgPath select 5) == 2, format ["the bands are drawn on the hardware path (path %1: 1 software, 2 hardware)", kgPath select 5]] call kgChk } else { logInfo "GARL6 path: this binary does not report the draw path" }

// ---- dusk ------------------------------------------
setAccTime 1
setDate [1985, 6, 10, 18, 27]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l5_100_u"
if (true) then { kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_003_u"
if (true) then { 0.03 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_003"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_015_u"
if (true) then { 0.15 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_015"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_030"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_050_u"
if (true) then { 0.5 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_075_u"
if (true) then { 0.75 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_075"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_150_u"
if (true) then { 1.5 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_150"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6_200"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_tex045_u"
if (true) then { kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_tex045"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_stone000_u"
if (true) then { kjSet [kg, "glowStone", 0]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_stone000"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_stone060_u"
if (true) then { kjSet [kg, "glowStone", 0.6]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_stone060"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_edge015_u"
if (true) then { kjSet [kg, "glowEdge", 0.15]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_edge015"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_hot080_u"
if (true) then { kjSet [kg, "glowHotCore", 0.8]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_hot080"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_l6v_facet050_u"
if (true) then { kjSet [kg, "glowFacet", 0.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_l6v_facet050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 1
if (true) then { kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 4
if (true) then { [0, 2.4] call kgRamp; kgT0 = time }
triSimUntil { time > kgT0 + 0.0 }
triScreenshot "dusk_N_fade5_00"
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "dusk_N_fade5_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "dusk_N_fade5_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "dusk_N_fade5_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "dusk_N_fade5_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "dusk_N_fade5_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "dusk_N_fade5_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "dusk_N_fade5_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "dusk_N_fade5_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "dusk_N_fade5_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "dusk_N_fade5_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "dusk_N_fade5_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "dusk_N_fade5_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "dusk_N_fade5_13"
logInfo format ["GARL6 dusk N fade look 5 at the end: %1", call kgNow]
[((call kgNow) select 6) < 0.01, "after the fade every band is back to 0"] call kgChk
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
setAccTime 1
if (true) then { call kgLook6; 1.0 call kgAll }
triSimFrames 4
if (true) then { [0, 2.4] call kgRamp; kgT0 = time }
triSimUntil { time > kgT0 + 0.0 }
triScreenshot "dusk_N_fade6_00"
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "dusk_N_fade6_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "dusk_N_fade6_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "dusk_N_fade6_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "dusk_N_fade6_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "dusk_N_fade6_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "dusk_N_fade6_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "dusk_N_fade6_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "dusk_N_fade6_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "dusk_N_fade6_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "dusk_N_fade6_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "dusk_N_fade6_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "dusk_N_fade6_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "dusk_N_fade6_13"
logInfo format ["GARL6 dusk N fade look 6 at the end: %1", call kgNow]
[((call kgNow) select 6) < 0.01, "after the fade every band is back to 0"] call kgChk
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_rim060w025_u"
if (true) then { kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 0.6] }
triSimFrames 3
triScreenshot "dusk_N_rim060w025"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_rim090w025_u"
if (true) then { kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 0.9] }
triSimFrames 3
triScreenshot "dusk_N_rim090w025"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_rim120w025_u"
if (true) then { kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 1.2] }
triSimFrames 3
triScreenshot "dusk_N_rim120w025"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_rim160w025_u"
if (true) then { kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 1.6] }
triSimFrames 3
triScreenshot "dusk_N_rim160w025"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_N_rim090w025_s100_u"
if (true) then { kjSet [kg, "rimWidth", 0.25]; kjSet [kg, "rimLight", 0.9]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_N_rim090w025_s100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
0.55 call kgFov
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
0.55 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_B_fin080r07_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 0.8]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_B_fin080r07"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_B_fin150r07_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 1.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_B_fin150r07"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_B_fin150r12_u"
if (true) then { kjSet [kg, "finReach", 12]; kjSet [kg, "finLight", 1.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_B_fin150r12"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_B_fin150r07_s050_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 1.5]; 0.5 call kgAll }
triSimFrames 3
triScreenshot "dusk_B_fin150r07_s050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_B_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_B_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
0.5 call kgFov
triSetView ([[4880.6, 4082.6, 24], "gar_breath"] call kgViewOn)
0.5 call kgFov
triSimFrames 6
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_r2_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [5, 4, [0.1, 0.35, 1.0], 0.2] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_r2"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_a_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_a"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_b_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [3, 2, [0.6, 1.6, 4.5], 0.08] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_b"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_c_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight; if (true) then { private ["_c"]; _c = kjPoint [kg, "gar_breath"]; kjLight [kg, "breathmid", ([(_c select 0), (_c select 1), (_c select 2) - 10] call kgToModel), [0.3, 0.8, 2.4], 0.1] }; 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_bl_c"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "dusk_H_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "dusk_H_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }

// ---- night ------------------------------------------
setAccTime 1
setDate [1985, 6, 10, 22, 30]
call kgHold
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 60 }
call kgHold
triSimFrames 10
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l5_100_u"
if (true) then { kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l5_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_003_u"
if (true) then { 0.03 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_003"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_015_u"
if (true) then { 0.15 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_015"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_030_u"
if (true) then { 0.3 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_030"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_050_u"
if (true) then { 0.5 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_075_u"
if (true) then { 0.75 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_075"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_150_u"
if (true) then { 1.5 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_150"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6_200_u"
if (true) then { 2.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6_200"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_tex045_u"
if (true) then { kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_tex045"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_stone000_u"
if (true) then { kjSet [kg, "glowStone", 0]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_stone000"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_stone060_u"
if (true) then { kjSet [kg, "glowStone", 0.6]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_stone060"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_edge015_u"
if (true) then { kjSet [kg, "glowEdge", 0.15]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_edge015"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_hot080_u"
if (true) then { kjSet [kg, "glowHotCore", 0.8]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_hot080"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_N_l6v_facet050_u"
if (true) then { kjSet [kg, "glowFacet", 0.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_N_l6v_facet050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 1
if (true) then { kjSet [kg, "glowLook", 2]; kjSet [kg, "glowTex", 0.45]; 1.0 call kgAll }
triSimFrames 4
if (true) then { [0, 2.4] call kgRamp; kgT0 = time }
triSimUntil { time > kgT0 + 0.0 }
triScreenshot "night_N_fade5_00"
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "night_N_fade5_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "night_N_fade5_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "night_N_fade5_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "night_N_fade5_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "night_N_fade5_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "night_N_fade5_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "night_N_fade5_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "night_N_fade5_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "night_N_fade5_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "night_N_fade5_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "night_N_fade5_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "night_N_fade5_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "night_N_fade5_13"
logInfo format ["GARL6 night N fade look 5 at the end: %1", call kgNow]
[((call kgNow) select 6) < 0.01, "after the fade every band is back to 0"] call kgChk
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
setAccTime 1
if (true) then { call kgLook6; 1.0 call kgAll }
triSimFrames 4
if (true) then { [0, 2.4] call kgRamp; kgT0 = time }
triSimUntil { time > kgT0 + 0.0 }
triScreenshot "night_N_fade6_00"
triSimUntil { time > kgT0 + 0.2 }
triScreenshot "night_N_fade6_01"
triSimUntil { time > kgT0 + 0.4 }
triScreenshot "night_N_fade6_02"
triSimUntil { time > kgT0 + 0.6 }
triScreenshot "night_N_fade6_03"
triSimUntil { time > kgT0 + 0.8 }
triScreenshot "night_N_fade6_04"
triSimUntil { time > kgT0 + 1.0 }
triScreenshot "night_N_fade6_05"
triSimUntil { time > kgT0 + 1.2 }
triScreenshot "night_N_fade6_06"
triSimUntil { time > kgT0 + 1.4 }
triScreenshot "night_N_fade6_07"
triSimUntil { time > kgT0 + 1.6 }
triScreenshot "night_N_fade6_08"
triSimUntil { time > kgT0 + 1.8 }
triScreenshot "night_N_fade6_09"
triSimUntil { time > kgT0 + 2.0 }
triScreenshot "night_N_fade6_10"
triSimUntil { time > kgT0 + 2.2 }
triScreenshot "night_N_fade6_11"
triSimUntil { time > kgT0 + 2.4 }
triScreenshot "night_N_fade6_12"
triSimUntil { time > kgT0 + 2.6 }
triScreenshot "night_N_fade6_13"
logInfo format ["GARL6 night N fade look 6 at the end: %1", call kgNow]
[((call kgNow) select 6) < 0.01, "after the fade every band is back to 0"] call kgChk
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 0
0.5 call kgFov
triSetView ([[4890.4, 4080.6, 14], [0, -3, 24]] call kgViewOn)
0.5 call kgFov
triSimFrames 6
0.55 call kgFov
triSetView ([[4866.6, 4122.0, 20], [0, -6, 22]] call kgViewOn)
0.55 call kgFov
triSimFrames 6
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_B_fin080r07_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 0.8]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_B_fin080r07"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_B_fin150r07_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 1.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_B_fin150r07"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_B_fin150r12_u"
if (true) then { kjSet [kg, "finReach", 12]; kjSet [kg, "finLight", 1.5]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_B_fin150r12"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_B_fin150r07_s050_u"
if (true) then { kjSet [kg, "finReach", 7]; kjSet [kg, "finLight", 1.5]; 0.5 call kgAll }
triSimFrames 3
triScreenshot "night_B_fin150r07_s050"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_B_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_B_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
0.5 call kgFov
triSetView ([[4880.6, 4082.6, 24], "gar_breath"] call kgViewOn)
0.5 call kgFov
triSimFrames 6
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_r2_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [5, 4, [0.1, 0.35, 1.0], 0.2] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_r2"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_a_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_a"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_b_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [3, 2, [0.6, 1.6, 4.5], 0.08] call kgBreathLight; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_b"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_c_u"
if (true) then { kjSet [kg, "lightDay", 0.6]; kjSet [kg, "lightAmb", 0]; [4, 3, [0.4, 1.1, 3.2], 0.12] call kgBreathLight; if (true) then { private ["_c"]; _c = kjPoint [kg, "gar_breath"]; kjLight [kg, "breathmid", ([(_c select 0), (_c select 1), (_c select 2) - 10] call kgToModel), [0.3, 0.8, 2.4], 0.1] }; 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_bl_c"
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1]; 1.0 call kgAll }
if (true) then { kjLight [kg, "breath", [0, 0, 0], [0, 0, 0], 0]; kjLight [kg, "breathmid", [0, 0, 0], [0, 0, 0], 0]; kjSet [kg, "lightDay", 0]; kjSet [kg, "lightAmb", 1] }
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
triSimFrames 3
triScreenshot "night_H_l6_100_u"
if (true) then { 1.0 call kgAll }
triSimFrames 3
triScreenshot "night_H_l6_100"
if (true) then { kjSet [kg, "rimLight", 0]; kjSet [kg, "finLight", 0]; 0 call kgAll; call kgLook6 }
setAccTime 1
logInfo format ["GARL6 RESULT: %1 checks failed %2", count kgFails, kgFails]
triAssert [(count kgFails) == 0]
triEndTest
