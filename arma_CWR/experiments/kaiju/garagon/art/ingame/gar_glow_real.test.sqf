// ============================================================================
//  Garagon look lane: the fin glow bands on Garagon's REAL model (UDGaragon from
//  the art lane's scratch mount tmp\@gar_art), with the engine's band commands
//  (kjGlowSel, kjGlowWave, kjGlowSelGet, kjVersion 3). An adapted copy of the
//  engine lane's garagon\engine\tests\gar_glow.test.sqf (which proves the engine
//  on a banded test unit); this one proves the model:
//   1. every visual LOD carries the seven bands: the camera steps back from
//      30 m to 3 km behind him (lodPin on, so the LOD follows distance) and at
//      each step the LOD drawn (kjFarState, 6th element) and the vertices of
//      kj_glow1..7 in it (kjGlowSelGet, 5th element) are logged;
//   2. the wave runs from the tail (kj_glow1) to the neck (kj_glow7): the peak
//      time of each band, sampled every 0.1 s, must rise band by band;
//   3. the pale fins read as lit by day at 1 km and by night (125 m and 1 km).
//  No script set runs (the mount has none): what the frames show is the model
//  and the engine. He faces north; the camera south of him sees his back, the
//  camera east of him his left flank with the whole crest. Soft checks, one
//  GARGLOW RESULT line at the end.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4080, 0]
setDate [1985, 6, 10, 12, 0]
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
// round 5 (2026-11-26): 17 x 17 samples over the same window (was 9 x 9); the rock-slab fins are thinner in
// profile and the 9 x 9 grid sampled almost none of them (dense offline frame diff: more fin pixels lit than round 4)
kgMeasure = { private ["_m", "_s", "_n", "_v", "_u", "_w"]; _m = 0; _s = 0; _n = 0; _w = _this; { _u = _x; { _v = triGetPixelMaxChannel [0.5 + (_w select 0) * _u, 0.5 + (_w select 1) * _x]; if (_v > _m) then { _m = _v }; _s = _s + _v; _n = _n + 1 } forEach [-1, -0.875, -0.75, -0.625, -0.5, -0.375, -0.25, -0.125, 0, 0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875, 1] } forEach [-1, -0.875, -0.75, -0.625, -0.5, -0.375, -0.25, -0.125, 0, 0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875, 1]; [_m, _s / _n] }
kgAll = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }
kgVerts = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands; _r }

// ---- 0. the real model --------------------------------------------------------------
kg = objNull
"UDGaragon" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
triAssertEq [typeOf kg, "UDGaragon"]
kgHold = { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg disableAI "TARGET"; kg disableAI "AUTOTARGET"; kg setBehaviour "CARELESS"; kg stop true }
call kgHold
kjSet [kg, "lodPin", 1]
[kjVersion >= 3, format ["kjVersion >= 3 (got %1)", kjVersion]] call kgChk
triSetView ([4790, 3880, 1.7] call kgView)
triSimFrames 30
triScreenshot "00_warmup_discard"
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
logInfo format ["GARGLOW placed: model %1 pos %2 dir %3 move %4 lodPin %5 glow %6", typeOf kg, getPosASL kg, getDir kg, getMove kg, kjGet [kg, "lodPin"], kjGet [kg, "glow"]]
[((call kgNow) select 3) == 0, "a band is unlit by default"] call kgChk

// ---- 1. every visual LOD carries the seven bands --------------------------------------
kgLodSeen = []
kgLodBad = []
kgStepLog = { private ["_d", "_fs", "_lod", "_v", "_ok"]; _d = _this; _fs = kjFarState kg; _lod = _fs select 5; _v = call kgVerts; _ok = ({ _x > 0 } count _v) == 7; logInfo format ["GARGLOW LOD at %1 m: far state %2, LOD %3, band vertices %4, all seven %5", _d, _fs, _lod, _v, _ok]; if (!(_lod in kgLodSeen)) then { kgLodSeen = kgLodSeen + [_lod] }; if (!_ok) then { kgLodBad = kgLodBad + [[_d, _lod, _v]] } }
triSetView ([4790, 3974, 1.7] call kgView)
triSimFrames 8
30 call kgStepLog
triSetView ([4790, 3959, 1.7] call kgView)
triSimFrames 8
45 call kgStepLog
triSetView ([4790, 3944, 1.7] call kgView)
triSimFrames 8
60 call kgStepLog
triSetView ([4790, 3924, 1.7] call kgView)
triSimFrames 8
80 call kgStepLog
triSetView ([4790, 3904, 1.7] call kgView)
triSimFrames 8
100 call kgStepLog
triSetView ([4790, 3874, 1.7] call kgView)
triSimFrames 8
130 call kgStepLog
triSetView ([4790, 3844, 1.7] call kgView)
triSimFrames 8
160 call kgStepLog
triSetView ([4790, 3804, 1.7] call kgView)
triSimFrames 8
200 call kgStepLog
triSetView ([4790, 3754, 1.7] call kgView)
triSimFrames 8
250 call kgStepLog
triSetView ([4790, 3704, 1.7] call kgView)
triSimFrames 8
300 call kgStepLog
triSetView ([4790, 3624, 1.7] call kgView)
triSimFrames 8
380 call kgStepLog
triSetView ([4790, 3544, 1.7] call kgView)
triSimFrames 8
460 call kgStepLog
triSetView ([4790, 3444, 1.7] call kgView)
triSimFrames 8
560 call kgStepLog
triSetView ([4790, 3324, 1.7] call kgView)
triSimFrames 8
680 call kgStepLog
triSetView ([4790, 3184, 1.7] call kgView)
triSimFrames 8
820 call kgStepLog
triSetView ([4790, 3004, 1.7] call kgView)
triSimFrames 8
1000 call kgStepLog
triSetView ([4790, 2804, 1.7] call kgView)
triSimFrames 8
1200 call kgStepLog
triSetView ([4790, 2554, 1.7] call kgView)
triSimFrames 8
1450 call kgStepLog
triSetView ([4790, 2254, 1.7] call kgView)
triSimFrames 8
1750 call kgStepLog
triSetView ([4790, 1904, 1.7] call kgView)
triSimFrames 8
2100 call kgStepLog
triSetView ([4790, 1504, 1.7] call kgView)
triSimFrames 8
2500 call kgStepLog
triSetView ([4790, 1004, 1.7] call kgView)
triSimFrames 8
3000 call kgStepLog
triSetView ([4790, 7504, 80] call kgView)
triSimFrames 8
3500 call kgStepLog
triSetView ([4790, 8004, 80] call kgView)
triSimFrames 8
4000 call kgStepLog
triSetView ([4790, 8504, 80] call kgView)
triSimFrames 8
4500 call kgStepLog
triSetView ([4790, 9004, 80] call kgView)
triSimFrames 8
5000 call kgStepLog
triSetView ([4790, 9604, 80] call kgView)
triSimFrames 8
5600 call kgStepLog
triScreenshot "l01_north_5600m"
logInfo format ["GARGLOW LODs seen: %1; steps with a band missing: %2", kgLodSeen, kgLodBad]
[(count kgLodBad) == 0, format ["every LOD drawn carries kj_glow1..7 (missing: %1)", kgLodBad]] call kgChk
[(0 in kgLodSeen) && (1 in kgLodSeen) && (2 in kgLodSeen) && (3 in kgLodSeen), format ["the sweep drew all four visual LODs 0..3 (seen %1)", kgLodSeen]] call kgChk

// ---- 2. the wave, tail to neck, from his left flank by day ----------------------------
kgAim = [0, 0, 26]
triSetView ([4900, 4004, 14] call kgView)
[0, 0] call kgAll
triSimFrames 10
triScreenshot "w00_day_side_unlit"
kgWaveN = kjGlowWave [kg, kgBands, 1.6, 0.3, 0.45, 0.25, 0.9]
[kgWaveN == 7, format ["kjGlowWave queued 7 bands (%1)", kgWaveN]] call kgChk
kgW0 = time
kgWaveLog = []
triSimUntil { time > kgW0 + 0.1 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.2 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w11_day_wave"
triSimUntil { time > kgW0 + 0.3 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.4 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w12_day_wave"
triSimUntil { time > kgW0 + 0.5 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.6 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w13_day_wave"
triSimUntil { time > kgW0 + 0.7 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.8 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w14_day_wave"
triSimUntil { time > kgW0 + 0.9 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.0 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w15_day_wave"
triSimUntil { time > kgW0 + 1.1 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.2 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w16_day_wave"
triSimUntil { time > kgW0 + 1.3 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.4 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w17_day_wave"
triSimUntil { time > kgW0 + 1.5 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.6 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w18_day_wave"
triSimUntil { time > kgW0 + 1.7 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.8 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w19_day_wave"
triSimUntil { time > kgW0 + 1.9 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.0 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w20_day_wave"
triSimUntil { time > kgW0 + 2.1 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.2 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w21_day_wave"
triSimUntil { time > kgW0 + 2.3 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.4 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w22_day_wave"
triSimUntil { time > kgW0 + 2.5 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.6 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w23_day_wave"
triSimUntil { time > kgW0 + 2.7 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.8 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w24_day_wave"
triSimUntil { time > kgW0 + 2.9 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.0 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triScreenshot "w25_day_wave"
triSimUntil { time > kgW0 + 3.1 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.2 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.3 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.4 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.5 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.6 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.7 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.8 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.9 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 4.0 }
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
logInfo format ["GARGLOW wave by day [seconds, strengths of bands 1..7]: %1", kgWaveLog]
kgPeakAt = { private ["_b", "_best", "_at"]; _b = _this; _best = -1; _at = -1; { if (((_x select 1) select _b) > _best) then { _best = (_x select 1) select _b; _at = _x select 0 } } forEach kgWaveLog; [_at, _best] }
kgPeaks = []
if (true) then { { kgPeaks = kgPeaks + [_x call kgPeakAt] } forEach [0, 1, 2, 3, 4, 5, 6] }
logInfo format ["GARGLOW wave peaks [time, strength] bands 1..7: %1", kgPeaks]
kgOrder = true
if (true) then { { if (_x > 0) then { if (((kgPeaks select _x) select 0) <= ((kgPeaks select (_x - 1)) select 0)) then { kgOrder = false } } } forEach [1, 2, 3, 4, 5, 6] }
[kgOrder, "the wave peaks band by band from kj_glow1 (tail) to kj_glow7 (neck)"] call kgChk
[({ (_x select 1) > 1.4 } count kgPeaks) == 7, "every band reaches the peak"] call kgChk
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
[((call kgNow) select 6) < 0.01, "after the wave every band is back to 0"] call kgChk

// ---- 3. by day at 125 m and at 1 km ------------------------------------------------------
// frames from behind; the numbers from the flank, where the crest stands out in profile (from behind
// the fins are a thin strip the grid misses)
kgAim = [0, -5, 24]
triSetView ([4790, 3880, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 6
triScreenshot "d1_day_125m_unlit"
[1, 0] call kgAll
triSimFrames 4
triScreenshot "d2_day_125m_lit"
kgAim = [0, 0, 26]
triSetView ([4900, 4004, 14] call kgView)
[0, 0] call kgAll
triSimFrames 6
kgD0 = [0.2, 0.35] call kgMeasure
triScreenshot "d1b_day_110m_side_unlit"
[1, 0] call kgAll
triSimFrames 4
kgD1 = [0.2, 0.35] call kgMeasure
triScreenshot "d2b_day_110m_side_lit"
logInfo format ["GARGLOW day at 110 m flank [brightest, mean]: unlit %1, lit 1 %2", kgD0, kgD1]
[((kgD1 select 1) > ((kgD0 select 1) + 2)) || ((kgD1 select 0) > ((kgD0 select 0) + 10)), format ["by day at 110 m lit fins are brighter (unlit %1, lit %2)", kgD0, kgD1]] call kgChk
kgAim = [0, -5, 24]
triSetView ([4790, 3004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 10
kgK0 = [0.006, 0.02] call kgMeasure
triScreenshot "d3_day_1km_unlit"
[1, 0] call kgAll
triSimFrames 4
kgK1 = [0.006, 0.02] call kgMeasure
kgKfs = kjFarState kg
triScreenshot "d4_day_1km_lit"
logInfo format ["GARGLOW day at 1 km behind [brightest, mean]: unlit %1, lit 1 %2; far state %3; band vertices %4", kgK0, kgK1, kgKfs, call kgVerts]
[(kgK1 select 1) > ((kgK0 select 1) + 6), format ["by day at 1 km lit fins read (means %1 against %2)", kgK1 select 1, kgK0 select 1]] call kgChk
// the same at 1 km through a long lens (for the eye; the LOD may change with the lens)
0.1 call kgFov
[0, 0] call kgAll
triSimFrames 8
kgZ0 = [0.05, 0.15] call kgMeasure
triScreenshot "d5_day_1km_zoom_unlit"
[1, 0] call kgAll
triSimFrames 4
kgZ1 = [0.05, 0.15] call kgMeasure
triScreenshot "d6_day_1km_zoom_lit"
logInfo format ["GARGLOW day at 1 km zoomed [brightest, mean]: unlit %1, lit 1 %2; far state %3", kgZ0, kgZ1, kjFarState kg]
0.7 call kgFov
// from the side at 1 km (the crest against the sky)
kgAim = [0, 0, 26]
triSetView ([5790, 4004, 60] call kgView)
[0, 0] call kgAll
triSimFrames 10
kgS0 = [0.006, 0.02] call kgMeasure
triScreenshot "d7_day_1km_side_unlit"
[1, 0] call kgAll
triSimFrames 4
kgS1 = [0.006, 0.02] call kgMeasure
triScreenshot "d8_day_1km_side_lit"
logInfo format ["GARGLOW day at 1 km side [brightest, mean]: unlit %1, lit 1 %2", kgS0, kgS1]
0.1 call kgFov
[0, 0] call kgAll
triSimFrames 6
triScreenshot "d9_day_1km_side_zoom_unlit"
[1, 0] call kgAll
triSimFrames 4
triScreenshot "d10_day_1km_side_zoom_lit"
0.7 call kgFov
kgAim = [0, -5, 24]

// ---- 4. by night at 125 m and at 1 km ---------------------------------------------------
setDate [1985, 6, 10, 23, 30]
triSimFrames 60
triSetView ([4790, 3880, 1.7] call kgView)
[0, 0] call kgAll
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 4 }
triScreenshot "n1_night_125m_unlit"
[1, 0] call kgAll
triSimFrames 4
triScreenshot "n2_night_125m_lit"
kgAim = [0, 0, 26]
triSetView ([4900, 4004, 14] call kgView)
[0, 0] call kgAll
triSimFrames 6
kgN0 = [0.2, 0.35] call kgMeasure
triScreenshot "n1b_night_110m_side_unlit"
[1, 0] call kgAll
triSimFrames 4
kgN1 = [0.2, 0.35] call kgMeasure
triScreenshot "n2b_night_110m_side_lit"
logInfo format ["GARGLOW night at 110 m flank [brightest, mean]: unlit %1, lit 1 %2", kgN0, kgN1]
[(kgN1 select 0) >= 150, format ["by night lit fins shine with no light near (brightest %1)", kgN1 select 0]] call kgChk
[(kgN1 select 1) > ((kgN0 select 1) + 2), format ["by night lit fins are brighter than unlit (means %1 against %2)", kgN1 select 1, kgN0 select 1]] call kgChk
kgAim = [0, -5, 24]
// the wave by night from the flank
kgAim = [0, 0, 26]
triSetView ([4900, 4004, 14] call kgView)
[0, 0] call kgAll
triSimFrames 6
kjGlowWave [kg, kgBands, 1.6, 0.3, 0.45, 0.25, 0.9]
kgW0 = time
triSimUntil { time > kgW0 + 0.2 }
triScreenshot "w51_night_wave"
triSimUntil { time > kgW0 + 0.4 }
triScreenshot "w52_night_wave"
triSimUntil { time > kgW0 + 0.6 }
triScreenshot "w53_night_wave"
triSimUntil { time > kgW0 + 0.8 }
triScreenshot "w54_night_wave"
triSimUntil { time > kgW0 + 1.0 }
triScreenshot "w55_night_wave"
triSimUntil { time > kgW0 + 1.2 }
triScreenshot "w56_night_wave"
triSimUntil { time > kgW0 + 1.4 }
triScreenshot "w57_night_wave"
triSimUntil { time > kgW0 + 1.6 }
triScreenshot "w58_night_wave"
triSimUntil { time > kgW0 + 1.8 }
triScreenshot "w59_night_wave"
triSimUntil { time > kgW0 + 2.0 }
triScreenshot "w60_night_wave"
triSimUntil { time > kgW0 + 2.2 }
triScreenshot "w61_night_wave"
triSimUntil { time > kgW0 + 2.4 }
triScreenshot "w62_night_wave"
triSimUntil { time > kgW0 + 2.6 }
triScreenshot "w63_night_wave"
triSimUntil { time > kgW0 + 2.8 }
triScreenshot "w64_night_wave"
triSimUntil { time > kgW0 + 3.0 }
triScreenshot "w65_night_wave"
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
kgAim = [0, -5, 24]
triSetView ([4790, 3004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 10
kgNK0 = [0.006, 0.02] call kgMeasure
triScreenshot "n3_night_1km_unlit"
[1, 0] call kgAll
triSimFrames 4
kgNK1 = [0.006, 0.02] call kgMeasure
triScreenshot "n4_night_1km_lit"
logInfo format ["GARGLOW night at 1 km [brightest, mean]: unlit %1, lit 1 %2; far state %3; band vertices %4", kgNK0, kgNK1, kjFarState kg, call kgVerts]
[(kgNK1 select 0) > ((kgNK0 select 0) + 30), format ["by night at 1 km lit fins read (brightest %1 against %2)", kgNK1 select 0, kgNK0 select 0]] call kgChk
0.1 call kgFov
triSimFrames 6
triScreenshot "n5_night_1km_zoom_lit"
[0, 0] call kgAll
triSimFrames 6
triScreenshot "n5b_night_1km_zoom_unlit"
0.7 call kgFov

// ---- 5. the far pass (past the view distance) carries the bands too -----------------------
setViewDistance 2000
triSetView ([4790, 1004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 12
kgF0 = [0.012, 0.03] call kgMeasure
[1, 0] call kgAll
triSimFrames 6
kgF1 = [0.012, 0.03] call kgMeasure
kgFs = kjFarState kg
triScreenshot "n6_night_3km_far_pass_lit"
logInfo format ["GARGLOW night at 3 km [brightest, mean]: unlit %1, lit 1 %2; far state %3; band vertices %4", kgF0, kgF1, kgFs, call kgVerts]
[((kgFs select 0) != 2) || (({ _x > 0 } count (call kgVerts)) == 7), "the far pass LOD carries the seven bands"] call kgChk

logInfo format ["GARGLOW RESULT: %1 checks failed: %2", count kgFails, kgFails]
triAssert [alive kg]
triEndTest
