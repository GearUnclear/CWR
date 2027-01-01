// ============================================================================
//  Garagon look lane: how the whole-body trait farGlow (0.9 from the creature
//  config) changes Garagon by night at 1 km and 3 km, with the fins unlit and
//  lit. The glow proof (gar_glow_real) showed his hide drawn light grey at 1 km
//  by night, so the lit fins barely stand out there. Frames through a long lens
//  for each farGlow value; numbers are logged (GARFG lines), no checks.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4080, 0]
setDate [1985, 6, 10, 23, 30]
0 setOvercast 0.2
0 setFog 0
setViewDistance 5000
showCinemaBorder false
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4790, 4004, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["GARGLOW CHECK FAILED: %1", _this select 1] } else { logInfo format ["GARGLOW ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4790, 3880, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.7
kgCam camCommit 0
kgFov = { kgCam camSetTarget (getPos kg); kgCam camSetFov _this; kgCam camCommit 0 }
kgProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
// the view from a spot [x, y, eye height] at a point of him [right, forward, up] (default: the middle of his back)
kgAim = [0, -5, 24]
kgView = { private ["_g", "_f"]; kgProbe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL kgProbe) select 2) + (_this select 2); _f = kjPoint [kg, kgAim]; [_this select 0, _g, _this select 1, (_f select 0) - (_this select 0), (_f select 2) - _g, (_f select 1) - (_this select 1)] }
// [half width, half height] of the grid in screen shares -> [brightest, mean]
kgMeasure = { private ["_m", "_s", "_n", "_v", "_u", "_w"]; _m = 0; _s = 0; _n = 0; _w = _this; { _u = _x; { _v = triGetPixelMaxChannel [0.5 + (_w select 0) * _u, 0.5 + (_w select 1) * _x]; if (_v > _m) then { _m = _v }; _s = _s + _v; _n = _n + 1 } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1] } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1]; [_m, _s / _n] }
kgAll = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

// ---- the real model, held still, bands unlit ------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
kgHold = { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
triSetView ([4790, 3004, 1.7] call kgView)
0.1 call kgFov
triSimFrames 60
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 4 }
triScreenshot "00_warmup_discard"
logInfo format ["GARFG start: farGlow %1, far state %2", kjGet [kg, "farGlow"], kjFarState kg]
kjSet [kg, "farGlow", 0.9]
[0, 0] call kgAll
triSimFrames 8
kgU = [0.05, 0.15] call kgMeasure
triScreenshot "fg09_night_1km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 6
kgL = [0.05, 0.15] call kgMeasure
triScreenshot "fg09_night_1km_zoom_lit"
logInfo format ["GARFG farGlow %1 at 1 km by night [brightest, mean]: unlit %2, lit %3; far state %4", kjGet [kg, "farGlow"], kgU, kgL, kjFarState kg]
kjSet [kg, "farGlow", 0.5]
[0, 0] call kgAll
triSimFrames 8
kgU = [0.05, 0.15] call kgMeasure
triScreenshot "fg05_night_1km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 6
kgL = [0.05, 0.15] call kgMeasure
triScreenshot "fg05_night_1km_zoom_lit"
logInfo format ["GARFG farGlow %1 at 1 km by night [brightest, mean]: unlit %2, lit %3; far state %4", kjGet [kg, "farGlow"], kgU, kgL, kjFarState kg]
kjSet [kg, "farGlow", 0.25]
[0, 0] call kgAll
triSimFrames 8
kgU = [0.05, 0.15] call kgMeasure
triScreenshot "fg025_night_1km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 6
kgL = [0.05, 0.15] call kgMeasure
triScreenshot "fg025_night_1km_zoom_lit"
logInfo format ["GARFG farGlow %1 at 1 km by night [brightest, mean]: unlit %2, lit %3; far state %4", kjGet [kg, "farGlow"], kgU, kgL, kjFarState kg]
kjSet [kg, "farGlow", 0.0]
[0, 0] call kgAll
triSimFrames 8
kgU = [0.05, 0.15] call kgMeasure
triScreenshot "fg0_night_1km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 6
kgL = [0.05, 0.15] call kgMeasure
triScreenshot "fg0_night_1km_zoom_lit"
logInfo format ["GARFG farGlow %1 at 1 km by night [brightest, mean]: unlit %2, lit %3; far state %4", kjGet [kg, "farGlow"], kgU, kgL, kjFarState kg]
// the far pass at 3 km (view distance 2 km), farGlow 0.9 and 0
setViewDistance 2000
0.7 call kgFov
triSetView ([4790, 1004, 1.7] call kgView)
0.1 call kgFov
kjSet [kg, "farGlow", 0.9]
[0, 0] call kgAll
triSimFrames 12
triScreenshot "fg09_night_3km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 6
triScreenshot "fg09_night_3km_zoom_lit"
kjSet [kg, "farGlow", 0]
triSimFrames 6
triScreenshot "fg0_night_3km_zoom_lit"
[0, 0] call kgAll
triSimFrames 6
triScreenshot "fg0_night_3km_zoom_unlit"
logInfo format ["GARFG far pass: far state %1", kjFarState kg]
triAssert [alive kg]
triEndTest
