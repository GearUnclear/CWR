// ============================================================================
//  Garagon engine lane: the glow bands (kjGlowSel, kjGlowWave, kjGlowSelGet).
//  The test unit UDGarFinTest is creature A with seven bands kj_glow1 (low,
//  Garagon's tail end) .. kj_glow7 (high, his neck) down its back, flagged
//  no-light like the contract asks (add_glow_bands.py --flags). It inherits
//  A's config traits, so the whole-body glow trait is 0.7 (his furnace shines)
//  and farGlow is 0.9. No script set runs: what the frames show is the engine.
//
//  He faces north, the camera is south of him: it sees his back. Frames:
//  a0 the plain creature A (no bands) for comparison; d* by day, n* by night,
//  w* the wave. Soft checks, one KJGE RESULT line at the end.
//  Measure: the brightest of a grid of back-buffer pixels round the screen
//  centre (triGetPixelMaxChannel 0..255) and their mean.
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
kgChk = { if (!(_this select 0)) then { kgFails = kgFails + [_this select 1]; logInfo format ["KJGE CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJGE ok: %1", _this select 1] } }
kgBands = ["kj_glow1", "kj_glow2", "kj_glow3", "kj_glow4", "kj_glow5", "kj_glow6", "kj_glow7"]
kgCam = "camera" camCreate [4790, 3880, 3]
kgCam cameraEffect ["internal", "back"]
kgCam camSetFov 0.7
kgCam camCommit 0
kgProbe = "HeliHEmpty" createVehicle [4900, 4100, 0]
// the view from a spot [x, y, eye height] at the middle of his back
kgView = { private ["_g", "_f"]; kgProbe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL kgProbe) select 2) + (_this select 2); _f = kjPoint [kg, [0, -5, 24]]; [_this select 0, _g, _this select 1, (_f select 0) - (_this select 0), (_f select 2) - _g, (_f select 1) - (_this select 1)] }
// [half width, half height] of the grid in screen shares -> [brightest, mean]
kgMeasure = { private ["_m", "_s", "_n", "_v", "_u", "_w"]; _m = 0; _s = 0; _n = 0; _w = _this; { _u = _x; { _v = triGetPixelMaxChannel [0.5 + (_w select 0) * _u, 0.5 + (_w select 1) * _x]; if (_v > _m) then { _m = _v }; _s = _s + _v; _n = _n + 1 } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1] } forEach [-1, -0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75, 1]; [_m, _s / _n] }
// every band to one strength over some seconds
kgAll = { private ["_s", "_t"]; _s = _this select 0; _t = _this select 1; { kjGlowSel [kg, _x, _s, _t] } forEach kgBands }
// the strengths of every band now
kgNow = { private ["_r"]; _r = []; { _r = _r + [(kjGlowSelGet [kg, _x]) select 0] } forEach kgBands; _r }

// ---- 0. the plain creature A, for comparison (no bands) -----------------------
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
triScreenshot "a0_day_plain_creature_a"
[(count (kjGlowSelGet [kg, "kj_glow1"])) == 0, "the plain model has no band"] call kgChk
deleteVehicle kg
triSimFrames 5

// ---- 1. the banded unit: bands found, unlit by default --------------------------
kg = objNull
"UDGarFinTest" createUnit [kgAt, kgG, "kg = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kg)]
if (true) then { kg setDir 0; kg setPos kgAt; kg setCaptive true; kg disableAI "MOVE"; kg stop true }
[(format ["%1", kjVersion]) == (format ["%1", 3]), format ["kjVersion == 3 (got %1)", kjVersion]] call kgChk
triSetView ([4790, 3880, 1.7] call kgView)
triSimFrames 30
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
logInfo format ["KJGE traits from the config: glow %1 farGlow %2", kjGet [kg, "glow"], kjGet [kg, "farGlow"]]
kgVerts = []
if (true) then { { kgVerts = kgVerts + [(kjGlowSelGet [kg, _x]) select 4] } forEach kgBands }
logInfo format ["KJGE bands found at the first draw (vertices in the LOD drawn): %1, readback of kj_glow4 %2", kgVerts, kjGlowSelGet [kg, "kj_glow4"]]
[({ _x > 0 } count kgVerts) == 7, format ["every band kj_glow1..7 is found in the LOD drawn, with no command (%1)", kgVerts]] call kgChk
[((call kgNow) select 3) == 0, "a band is unlit by default"] call kgChk
kgUnlit = [0.08, 0.2] call kgMeasure
triScreenshot "d0_day_bands_unlit_glow_trait_07"
kjSet [kg, "glow", -1]
triSimFrames 4
kgUnlitStock = [0.08, 0.2] call kgMeasure
triScreenshot "d0b_day_bands_unlit_glow_trait_stock"
kjSet [kg, "glow", 0.7]
logInfo format ["KJGE day at 125 m [brightest, mean]: plain A %1, bands unlit (glow 0.7) %2, bands unlit (glow stock) %3", kgPlain, kgUnlit, kgUnlitStock]
[abs ((kgUnlit select 1) - (kgUnlitStock select 1)) < 4, format ["unlit bands do not follow the whole-body glow trait (means %1 and %2)", kgUnlit select 1, kgUnlitStock select 1]] call kgChk
[abs ((kgUnlit select 1) - (kgPlain select 1)) < 12, format ["unlit bands look like the plain model (means %1 and %2)", kgUnlit select 1, kgPlain select 1]] call kgChk

// ---- 2. command forms and the ramp ------------------------------------------------
[!(kjGlowSel [kg]), "kjGlowSel with a short argument answers false"] call kgChk
[!(kjGlowSel [kg, "kj_glow1", "x"]), "kjGlowSel with a bad strength answers false"] call kgChk
[!(kjGlowSel [kg, "kj_glow1", 1, 0, [1, 0]]), "kjGlowSel with a bad colour answers false"] call kgChk
[(kjGlowWave [kg, "kj_glow1", 1, 0.3, 0.4, 0.2, 0.6]) == 0, "kjGlowWave with no band list answers 0"] call kgChk
[(count (kjGlowSelGet [kg, "noSuchBand"])) == 0, "kjGlowSelGet of an unknown band answers []"] call kgChk
[kjGlowSel [kg, "kj_glow4", 1, 2], "kjGlowSel ramp to 1 over 2 s"] call kgChk
kgR0 = kjGlowSelGet [kg, "kj_glow4"]
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 1 }
kgR1 = kjGlowSelGet [kg, "kj_glow4"]
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 1.3 }
kgR2 = kjGlowSelGet [kg, "kj_glow4"]
logInfo format ["KJGE ramp of kj_glow4: at once %1, after 1 s %2, after 2.3 s %3", kgR0, kgR1, kgR2]
[((kgR0 select 0) < 0.05) && ((kgR0 select 1) == 1), "the ramp starts at 0 aiming at 1"] call kgChk
[((kgR1 select 0) > 0.2) && ((kgR1 select 0) < 0.8), format ["half way the band is between (%1)", kgR1 select 0]] call kgChk
[(kgR2 select 0) == 1, "at the end it is 1"] call kgChk
// queued: a later ramp to red at 0.3 waits its time
[kjGlowSel [kg, "kj_glow4", 0.3, 0.5, [1, 0.2, 0.1], 1], "kjGlowSel queued 1 s ahead"] call kgChk
kgQ0 = kjGlowSelGet [kg, "kj_glow4"]
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 2 }
kgQ1 = kjGlowSelGet [kg, "kj_glow4"]
logInfo format ["KJGE queue of kj_glow4: just queued %1, 2 s later %2", kgQ0, kgQ1]
[((kgQ0 select 3) == 1) && ((kgQ0 select 0) == 1), "the queued ramp waits (1 queued, still 1)"] call kgChk
[(abs ((kgQ1 select 0) - 0.3) < 0.01) && (((kgQ1 select 2) select 0) > 0.99) && ((kgQ1 select 3) == 0), "the queued ramp ran: 0.3, red"] call kgChk
// delay 0 drops the queue
kjGlowSel [kg, "kj_glow4", 1, 0, [1, 1, 1], 5]
kjGlowSel [kg, "kj_glow4", 0, 0]
[((kjGlowSelGet [kg, "kj_glow4"]) select 3) == 0, "a ramp with no delay drops the queue"] call kgChk
[0, 0] call kgAll

// ---- 3. by day, lit and white hot, at 125 m ---------------------------------------
[1, 0] call kgAll
triSimFrames 4
kgDay1 = [0.08, 0.2] call kgMeasure
triScreenshot "d1_day_bands_1"
[2, 0] call kgAll
triSimFrames 4
kgDay2 = [0.08, 0.2] call kgMeasure
triScreenshot "d2_day_bands_2_white_hot"
[0.5, 0] call kgAll
triSimFrames 4
kgDayHalf = [0.08, 0.2] call kgMeasure
triScreenshot "d3_day_bands_05"
// one band alone: kj_glow5
[0, 0] call kgAll
kjGlowSel [kg, "kj_glow5", 1, 0]
triSimFrames 4
triScreenshot "d4_day_band5_alone"
// from the side, the sun on one flank
triSetView ([4930, 4004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 6
triScreenshot "d5_day_side_unlit"
[1, 0] call kgAll
triSimFrames 4
triScreenshot "d6_day_side_bands_1"
logInfo format ["KJGE day at 125 m [brightest, mean]: unlit %1, 0.5 %2, 1 %3, 2 %4", kgUnlit, kgDayHalf, kgDay1, kgDay2]
[(kgDay1 select 1) > ((kgUnlit select 1) + 8), format ["by day bands at 1 are brighter than unlit (means %1 against %2)", kgDay1 select 1, kgUnlit select 1]] call kgChk
[(kgDay2 select 1) > ((kgDay1 select 1) + 4), format ["by day bands at 2 are hotter than at 1 (means %1 against %2)", kgDay2 select 1, kgDay1 select 1]] call kgChk
[((kgDayHalf select 1) > (kgUnlit select 1)) && ((kgDayHalf select 1) < (kgDay1 select 1)), "by day 0.5 lies between"] call kgChk

// ---- 4. the wave by day, tail to head, played by the engine ------------------------
triSetView ([4790, 3880, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 4
kgWaveN = kjGlowWave [kg, kgBands, 1.6, 0.3, 0.45, 0.25, 0.9]
[kgWaveN == 7, format ["kjGlowWave queued 7 bands (%1)", kgWaveN]] call kgChk
kgW0 = time
kgWaveLog = []
triSimUntil { time > kgW0 + 0.14 }
triScreenshot "w10_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.28 }
triScreenshot "w11_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.42 }
triScreenshot "w12_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.56 }
triScreenshot "w13_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.70 }
triScreenshot "w14_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.84 }
triScreenshot "w15_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 0.98 }
triScreenshot "w16_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.12 }
triScreenshot "w17_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.26 }
triScreenshot "w18_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.40 }
triScreenshot "w19_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.54 }
triScreenshot "w20_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.68 }
triScreenshot "w21_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.82 }
triScreenshot "w22_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 1.96 }
triScreenshot "w23_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.10 }
triScreenshot "w24_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.24 }
triScreenshot "w25_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.38 }
triScreenshot "w26_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.52 }
triScreenshot "w27_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.66 }
triScreenshot "w28_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.80 }
triScreenshot "w29_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 2.94 }
triScreenshot "w30_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.08 }
triScreenshot "w31_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.22 }
triScreenshot "w32_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.36 }
triScreenshot "w33_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.50 }
triScreenshot "w34_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
triSimUntil { time > kgW0 + 3.64 }
triScreenshot "w35_day_wave"
kgWaveLog = kgWaveLog + [[time - kgW0, call kgNow]]
logInfo format ["KJGE wave by day [seconds, strengths of bands 1..7]: %1", kgWaveLog]
// tail first: band 1 peaks before band 7 does
kgPeakAt = { private ["_b", "_best", "_at"]; _b = _this; _best = -1; _at = -1; { if (((_x select 1) select _b) > _best) then { _best = (_x select 1) select _b; _at = _x select 0 } } forEach kgWaveLog; [_at, _best] }
kgP1 = 0 call kgPeakAt
kgP7 = 6 call kgPeakAt
logInfo format ["KJGE wave peaks [time, strength]: band 1 %1, band 7 %2", kgP1, kgP7]
[((kgP1 select 0) < (kgP7 select 0)) && ((kgP1 select 1) > 1.4) && ((kgP7 select 1) > 1.4), "the wave runs from band 1 to band 7 and reaches its peak"] call kgChk
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }
[((call kgNow) select 6) < 0.01, "after the wave every band is back to 0"] call kgChk

// ---- 5. by day at 1 km -------------------------------------------------------------
triSetView ([4790, 3004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 10
kgK0 = [0.006, 0.02] call kgMeasure
triScreenshot "d7_day_1km_unlit"
[1, 0] call kgAll
triSimFrames 4
kgK1 = [0.006, 0.02] call kgMeasure
triScreenshot "d8_day_1km_bands_1"
logInfo format ["KJGE day at 1 km [brightest, mean]: unlit %1, bands 1 %2; far state %3, band 4 %4", kgK0, kgK1, kjFarState kg, kjGlowSelGet [kg, "kj_glow4"]]
[(kgK1 select 1) > ((kgK0 select 1) + 6), format ["by day at 1 km lit bands read (means %1 against %2)", kgK1 select 1, kgK0 select 1]] call kgChk

// ---- 6. by night at 125 m ------------------------------------------------------------
setDate [1985, 6, 10, 23, 30]
triSimFrames 60
triSetView ([4790, 3880, 1.7] call kgView)
[0, 0] call kgAll
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 4 }
kgN0 = [0.08, 0.2] call kgMeasure
triScreenshot "n0_night_unlit"
[1, 0] call kgAll
triSimFrames 4
kgN1 = [0.08, 0.2] call kgMeasure
triScreenshot "n1_night_bands_1"
[2, 0] call kgAll
triSimFrames 4
kgN2 = [0.08, 0.2] call kgMeasure
triScreenshot "n2_night_bands_2_white_hot"
logInfo format ["KJGE night at 125 m [brightest, mean]: unlit %1, 1 %2, 2 %3", kgN0, kgN1, kgN2]
[(kgN1 select 0) >= 150, format ["by night bands at 1 are lit with no light near (brightest %1)", kgN1 select 0]] call kgChk
[(kgN1 select 1) > ((kgN0 select 1) + 8), format ["by night lit bands are brighter than unlit (means %1 against %2)", kgN1 select 1, kgN0 select 1]] call kgChk
[(kgN2 select 1) > (kgN1 select 1), "by night 2 is hotter than 1"] call kgChk
// the wave by night
[0, 0] call kgAll
triSimFrames 4
kjGlowWave [kg, kgBands, 1.6, 0.3, 0.45, 0.25, 0.9]
if (true) then { kgW0 = time }
triSimUntil { time > kgW0 + 0.20 }
triScreenshot "w50_night_wave"
triSimUntil { time > kgW0 + 0.40 }
triScreenshot "w51_night_wave"
triSimUntil { time > kgW0 + 0.60 }
triScreenshot "w52_night_wave"
triSimUntil { time > kgW0 + 0.80 }
triScreenshot "w53_night_wave"
triSimUntil { time > kgW0 + 1.00 }
triScreenshot "w54_night_wave"
triSimUntil { time > kgW0 + 1.20 }
triScreenshot "w55_night_wave"
triSimUntil { time > kgW0 + 1.40 }
triScreenshot "w56_night_wave"
triSimUntil { time > kgW0 + 1.60 }
triScreenshot "w57_night_wave"
triSimUntil { time > kgW0 + 1.80 }
triScreenshot "w58_night_wave"
triSimUntil { time > kgW0 + 2.00 }
triScreenshot "w59_night_wave"
triSimUntil { time > kgW0 + 2.20 }
triScreenshot "w60_night_wave"
triSimUntil { time > kgW0 + 2.40 }
triScreenshot "w61_night_wave"
triSimUntil { time > kgW0 + 2.60 }
triScreenshot "w62_night_wave"
triSimUntil { time > kgW0 + 2.80 }
triScreenshot "w63_night_wave"
triSimUntil { time > kgW0 + 3.00 }
triScreenshot "w64_night_wave"
triSimUntil { time > kgW0 + 3.20 }
triScreenshot "w65_night_wave"
triSimUntil { time > kgW0 + 3.40 }
triScreenshot "w66_night_wave"
triSimUntil { time > kgW0 + 3.60 }
triScreenshot "w67_night_wave"
if (true) then { kgT0 = time }
triSimUntil { time > kgT0 + 3 }

// ---- 7. by night at 1 km and 3 km (3 km is past the view distance: the far pass) -----
triSetView ([4790, 3004, 1.7] call kgView)
[1, 0] call kgAll
triSimFrames 10
triScreenshot "n3_night_1km_bands_1"
triSetView ([4790, 1004, 1.7] call kgView)
[0, 0] call kgAll
triSimFrames 12
kgF0 = [0.012, 0.03] call kgMeasure
triScreenshot "n4_night_3km_unlit"
[1, 0] call kgAll
triSimFrames 6
kgF1 = [0.012, 0.03] call kgMeasure
kgFs = kjFarState kg
triScreenshot "n5_night_3km_bands_1"
logInfo format ["KJGE night at 3 km [brightest, mean]: unlit %1, bands 1 %2 ; far state %3; band 4 %4", kgF0, kgF1, kgFs, kjGlowSelGet [kg, "kj_glow4"]]
[(kgFs select 0) == 2, "at 3 km he is drawn by the far pass"] call kgChk
[(kgF1 select 0) > ((kgF0 select 0) + 30), format ["by night at 3 km lit bands read (brightest %1 against %2)", kgF1 select 0, kgF0 select 0]] call kgChk
[((kjGlowSelGet [kg, "kj_glow4"]) select 4) > 0, "the far LOD carries the band too"] call kgChk

// ---- 8. clean removal -------------------------------------------------------------------
kjClear kg
[(count (kjGlowSelGet [kg, "kj_glow4"])) == 0, "kjClear drops the bands"] call kgChk
logInfo format ["KJGE RESULT: %1 checks failed: %2", count kgFails, kgFails]
triEndTest
