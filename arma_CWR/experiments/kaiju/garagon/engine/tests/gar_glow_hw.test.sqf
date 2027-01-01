// ============================================================================
//  Garagon engine lane: the glow bands on the HARDWARE path ([glow-gpu]).
//  graphics-remaster gives every shape a vertex buffer, also one a script
//  spawns at run time, so a unit is drawn by the remastered object program
//  (per-pixel light, shadows) and never by the software T&L path the bands
//  were first written for. This guard spawns the banded test unit
//  UDGarFinTest at run time (the case that went dark on 2026-11-30), and
//  checks that the bands are found, that they were drawn on the hardware path
//  (the 6th element of kjGlowSelGet, 2), and that they light by day, by night
//  and at 3 km in the far pass. Soft checks, one KJHW RESULT line at the end.
//  Measure: the brightest and the mean of a grid of back-buffer pixels round
//  the screen centre (triGetPixelMaxChannel 0..255), as gar_glow.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4080, 0]
setDate [1985, 6, 10, 12, 0]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2000
showCinemaBorder false
kgC = createCenter civilian
kgG = createGroup civilian
kgAt = [4790, 4004, 0]
kgFails = []
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["KJHW CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJHW ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4790, 3880, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.7
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kgView = { private ["_g", "_f"]; kgProbe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL kgProbe) select 2) + (_this select 2); _f = kjPoint [kg, [0, -5, 24]]; [_this select 0, _g, _this select 1, (_f select 0) - (_this select 0), (_f select 2) - _g, (_f select 1) - (_this select 1)] }
kgMeasure = { private ["_m", "_s", "_n", "_v", "_u", "_w"]; _m = 0; _s = 0; _n = 0; _w = _this; { _u = _x; { _v = triGetPixelMaxChannel [0.5 + (_w select 0) * _u, 0.5 + (_w select 1) * _x]; if (_v > _m) then { _m = _v }; _s = _s + _v; _n = _n + 1 } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1] } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1]; [_m, _s / _n] }
kgAll = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
// [vertices, path] of every band (-2 where the readback is too short: an engine without the path)
kgDrawn = { private ["_r", "_g", "_v", "_p"]; _r = []; { _g = kjGlowSelGet [kg, _x]; _v = -2; _p = -2; if ((count _g) > 4) then { _v = _g select 4 }; if ((count _g) > 5) then { _p = _g select 5 }; _r = _r + [[_v, _p]] } forEach kgBands; _r }
kgAllHw = { private ["_ok"]; _ok = true; { if (((_x select 0) <= 0) || ((_x select 1) != 2)) then { _ok = false } } forEach (call kgDrawn); _ok }

// ---- the plain creature A, for comparison --------------------------------------
kg = objNull
"UDDedushka" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
if (true) then { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg stop true }
triSetView ([4790, 3880, 1.7] call kgView)
triSimFrames 30
triScreenshot "00_warmup_discard"
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
kgPlain = [0.08, 0.2] call kgMeasure
deleteVehicle kg
triSimFrames 5

// ---- the banded unit, spawned at run time ------------------------------------------
kg = objNull
"UDGarFinTest" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
if (true) then { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg stop true }
// the LOD from the distance alone, not the frame load: a busy machine drew the far pass with a LOD
// that has no band (gar_glow, 2026-11-30, three games at once)
kjSet [kg, "lodPin", 1]
triSetView ([4790, 3880, 1.7] call kgView)
triSimFrames 30
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
logInfo format ["KJHW bands [vertices, path] at the first draws: %1", call kgDrawn]
[({ (_x select 0) > 0 } count (call kgDrawn)) == 7, format ["every band is found in the LOD drawn (%1)", call kgDrawn]] call kgChk
[call kgAllHw, format ["every band was drawn on the hardware path (path 2; %1)", call kgDrawn]] call kgChk
kgUnlit = [0.08, 0.2] call kgMeasure
triScreenshot "d0_day_unlit"
kjSet [kg, "glow", -1]
triSimFrames 4
kgUnlitStock = [0.08, 0.2] call kgMeasure
kjSet [kg, "glow", 0.7]
logInfo format ["KJHW day [brightest, mean]: plain A %1, unlit (glow 0.7) %2, unlit (glow stock) %3", kgPlain, kgUnlit, kgUnlitStock]
[abs ((kgUnlit select 1) - (kgUnlitStock select 1)) < 4, format ["unlit bands do not follow the whole-body glow trait (%1, %2)", kgUnlit select 1, kgUnlitStock select 1]] call kgChk
[abs ((kgUnlit select 1) - (kgPlain select 1)) < 12, format ["unlit bands look like the plain model (%1, %2)", kgUnlit select 1, kgPlain select 1]] call kgChk

// ---- by day ----------------------------------------------------------------------
[1, 0] call kgAll
triSimFrames 4
kgDay1 = [0.08, 0.2] call kgMeasure
triScreenshot "d1_day_bands_1"
[2, 0] call kgAll
triSimFrames 4
kgDay2 = [0.08, 0.2] call kgMeasure
triScreenshot "d2_day_bands_2"
logInfo format ["KJHW day [brightest, mean]: unlit %1, 1 %2, 2 %3", kgUnlit, kgDay1, kgDay2]
// +5, not gar_glow's +8: with the LOD pinned (lodPin) this grid read +8.3 and +7.2 in two runs (gar_glow,
// unpinned, +10); with no glow on the hardware path the gain is 0
[(kgDay1 select 1) > ((kgUnlit select 1) + 5), format ["by day lit bands are brighter than unlit (%1 against %2)", kgDay1 select 1, kgUnlit select 1]] call kgChk
[(kgDay2 select 1) > ((kgDay1 select 1) + 4), format ["by day 2 is hotter than 1 (%1 against %2)", kgDay2 select 1, kgDay1 select 1]] call kgChk
[call kgAllHw, "lit bands are drawn on the hardware path"] call kgChk

// ---- by night ----------------------------------------------------------------------
setDate [1985, 6, 10, 23, 30]
triSimFrames 60
[0, 0] call kgAll
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 4 }
kgN0 = [0.08, 0.2] call kgMeasure
triScreenshot "n0_night_unlit"
[1, 0] call kgAll
triSimFrames 4
kgN1 = [0.08, 0.2] call kgMeasure
triScreenshot "n1_night_bands_1"
logInfo format ["KJHW night [brightest, mean]: unlit %1, 1 %2", kgN0, kgN1]
[(kgN1 select 0) >= 150, format ["by night lit bands glow with no light near (brightest %1)", kgN1 select 0]] call kgChk
[(kgN1 select 1) > ((kgN0 select 1) + 8), format ["by night lit bands are brighter than unlit (%1 against %2)", kgN1 select 1, kgN0 select 1]] call kgChk

// ---- by night at 3 km: the far pass ---------------------------------------------------
triSetView ([4790, 1004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 12
kgF0 = [0.012, 0.03] call kgMeasure
triScreenshot "n4_night_3km_unlit"
[1, 0] call kgAll
triSimFrames 6
kgF1 = [0.012, 0.03] call kgMeasure
triScreenshot "n5_night_3km_bands_1"
logInfo format ["KJHW night at 3 km [brightest, mean]: unlit %1, 1 %2; far state %3; bands %4", kgF0, kgF1, kjFarState kg, call kgDrawn]
[((kjFarState kg) select 0) == 2, "at 3 km he is drawn by the far pass"] call kgChk
[call kgAllHw, "the far pass draws the bands on the hardware path"] call kgChk
[(kgF1 select 0) > ((kgF0 select 0) + 30), format ["by night at 3 km lit bands read (brightest %1 against %2)", kgF1 select 0, kgF0 select 0]] call kgChk

kjClear kg
logInfo format ["KJHW RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
