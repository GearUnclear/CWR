// ============================================================================
//  [garagon] Garagon's breath: the glowing-spine charge and the thick beam.
//  The fins light in waves from the tail end to the neck (three, faster and
//  brighter each time), the throat glows and its light grows, the weak spot
//  (the throat) is open while it builds and burns, then the THICK blue-white
//  breath piece (KJBreathSeg) leaves his mouth and sweeps slowly; spent, the
//  fins cool back to stone. Soft checks, collected and asserted once at the
//  end (KJG lines in the log). Quiet: nobody fires. Dusk, so the glow shows.
//  The creature class is KJD_class (run-kj.ps1 -Params garagon; default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4090, 0]
setDate [1985, 6, 10, 19, 40]
0 setOvercast 0.2
0 setFog 0
setViewDistance 2000
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjgC = createCenter civilian
kjgG = createGroup civilian
kaiju = objNull
kjgAt = [4900, 4004, 0]
KJD_class createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 25 }; KJB_SPENT = 25; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJG CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJG ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4960, 3960, 3]
kjCamObj cameraEffect ["internal", "back"]
showCinemaBorder false
kjgView = { private ["_g"]; KJD_probe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL KJD_probe) select 2) + (_this select 2); [_this select 0, _g, _this select 1, ((getPosASL kaiju) select 0) - (_this select 0), ((getPosASL kaiju) select 2) + (_this select 3) - _g, ((getPosASL kaiju) select 1) - (_this select 1)] }
// the view from behind his left shoulder and out to the side, so the fins and the line both show
kjgSide = { [((getPos kaiju) select 0) - 60, ((getPos kaiju) select 1) - 95, 18, 26] call kjgView }
kjgMax = { private ["_m"]; _m = 0; { if (_x > _m) then { _m = _x } } forEach _this; _m }
logInfo format ["KJG start: creature %1, native %2 (version %3), height %4, breath %5 from %6 %7, fx %8, weak spot %9", typeOf kaiju, KJ_native, KJ_engineVersion, KJ_heightM, KJ_breath, KJ_breathPoint, KJ_breathOfs, KJ_fxFile, KJ_weakPoint]
logInfo format ["KJG start: fin bands %1, colour %2, per-band native %3, whole-unit fallback %4, weak spot at %5 (combat %6 m round %7), fins now %8", KJ_glowBands, KJ_glowColor, KJ_bandNative, KJ_glowNative, KJ_weakOfs, KJCB_weakR, KJCB_weak, KJ_finsNow]
triSetView (call kjgSide)
triSimFrames 6
triScreenshot "00_warmup_discard"

// ---- 0. what he is, read off his class ------------------------------------------------------------
[KJ_breath == "spine", "data: his breath is the spine breath (kjBreath)"] call kjChk
[KJ_fxFile == "kj\fx\fins.sqs", "data: his fx loop is the fins (kjFx)"] call kjChk
[KJ_glowBands == 7, "data: seven fin bands (kjGlowBands)"] call kjChk
[(count KJ_finsNow) == KJ_glowBands, "fins: the fins loop runs"] call kjChk
[(KJ_finsNow call kjgMax) < 0.05, "fins: at rest every fin is unlit stone"] call kjChk
[KJCB_hasWeak && (KJCB_weakPoint == KJ_weakPoint), "weak spot: the combat feature takes the throat as the weak spot"] call kjChk
kjgZ = KJCB_weak call KJCB_fnZone
logInfo format ["KJG zone at rest: the throat %1, the furnace point %2 (%3 m from the throat)", kjgZ, KJ_furnaceOfs call KJCB_fnZone, sqrt (((KJ_weakOfs select 0) - (KJ_furnaceOfs select 0)) ^ 2 + ((KJ_weakOfs select 1) - (KJ_furnaceOfs select 1)) ^ 2 + ((KJ_weakOfs select 2) - (KJ_furnaceOfs select 2)) ^ 2)]
[(kjgZ select 0) == "furnace", "weak spot: a hit on the throat at rest is a weak-spot hit"] call kjChk
triSetView (call kjgSide)
triSimFrames 6
triScreenshot "g01_at_rest_the_fins_are_stone"

// ---- 1. the charge: three waves from the tail end to the neck -------------------------------------
kjgTgt = [(kjgAt select 0) + 320, (kjgAt select 1) + 30, 0]
if (true) then { kjgT = time; kjgW0 = KJ_finsWaves; KJ_brainOrder = ["beam", kjgTgt] }
triSimUntil { (KJ_beamPhase == "charge") || (time > kjgT + 60) }
[KJ_beamPhase == "charge", "charge: the breath began to charge"] call kjChk
[KJ_beamC_seg == "KJBreathSeg", "charge: the breath uses the thick piece"] call kjChk
if (true) then { kjgT1 = time; kjgEarly = []; kjgOpen = ""; kjgLights = -1 }
// early in the first wave: the tail end is lit and the neck is not yet
triSimUntil { (KJ_beamCharge > 0.17) || (time > kjgT1 + 20) }
if (true) then { kjgEarly = [] + KJ_finsNow; kjgOpen = (KJCB_weak call KJCB_fnZone) select 0; if (KJ_native) then { kjgLights = kjLightCount kaiju } }
logInfo format ["KJG charge %1: fins %2, weak zone %3, lights %4, throat %5", KJ_beamCharge, kjgEarly, kjgOpen, kjgLights, KJ_furnaceNow]
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g02_charge_the_first_wave_runs_up_the_tail"
[(kjgEarly select 0) > ((kjgEarly select 6) + 0.2), "charge: the first wave starts at the tail end (band 1 lit before band 7)"] call kjChk
[kjgOpen == "open furnace", "weak spot: the throat is open while the breath charges"] call kjChk
[(!KJ_native) || (kjgLights >= 1), "charge: the throat light is on him"] call kjChk
triSimUntil { (KJ_beamCharge > 0.5) || (time > kjgT1 + 30) }
logInfo format ["KJG charge %1: fins %2, waves %3, throat %4", KJ_beamCharge, KJ_finsNow, KJ_finsWaves - kjgW0, KJ_furnaceNow]
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g03_charge_the_second_wave"
triSimUntil { (KJ_beamCharge > 0.9) || (time > kjgT1 + 40) }
if (true) then { kjgLate = [] + KJ_finsNow; kjgThroat = KJ_furnaceNow select 0 }
logInfo format ["KJG charge %1: fins %2, waves %3, peak %4, throat %5, band calls %6, glow trait %7", KJ_beamCharge, kjgLate, KJ_finsWaves - kjgW0, KJ_finsPeak, KJ_furnaceNow, KJ_bandCalls, if (KJ_native) then { kjGet [kaiju, "glow"] } else { -1 }]
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g04_charge_the_third_wave_the_neck"
[({ ((_x select 1) in ["charge wave 1", "charge wave 2", "charge wave 3"]) && ((_x select 0) >= (kjgT1 - 1)) } count KJ_finsLog) == 3, "charge: three waves ran up the fins"] call kjChk
[KJ_finsPeak >= 1.5, "charge: the third wave ran up the fins bright (peak strength 1.5 or more)"] call kjChk
[(kjgLate call kjgMax) >= 0.8, "charge: the waves leave the fins lit behind them"] call kjChk
[kjgThroat > 2, "charge: the throat light has grown"] call kjChk
[KJ_bandCalls > 20, "charge: the bands were driven (the engine's per-band glow or the whole-unit fallback)"] call kjChk
kjgLog = []
{ if ((_x select 1) != "burn") then { kjgLog = kjgLog + [[_x select 0, _x select 1]] } } forEach KJ_finsLog
logInfo format ["KJG fins log: %1", kjgLog]

// ---- 2. the breath: the thick piece out of his mouth, slow ---------------------------------------
triSimUntil { (KJ_beamPhase == "fire") || (time > kjgT1 + 40) }
if (true) then { kjgT2 = time }
triSimUntil { time > kjgT2 + 2.5 }
if (true) then { kjgFat = count (nearestObjects [kaiju, ["KJBreathSeg"], 1000]); kjgThin = { (typeOf _x) == "KJBeamSeg" } count (nearestObjects [kaiju, ["KJBeamSeg"], 1000]); kjgBurn = [] + KJ_finsNow; kjgOpen = (KJCB_weak call KJCB_fnZone) select 0; kjgC = kaiju call KJ_beam_fnChest }
logInfo format ["KJG fire: thick pieces %1, thin pieces %2, drawn %3, fins %4, weak zone %5, origin %6 (%7 m above his feet), glow trait %8, move %9", kjgFat, kjgThin, KJ_beamDrawn, kjgBurn, kjgOpen, kjgC, (kjgC select 2) - ((getPosASL kaiju) select 2), if (KJ_native) then { kjGet [kaiju, "glow"] } else { -1 }, getMove kaiju]
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g05_the_breath_side"
triSetView ([((getPos kaiju) select 0) + 140, ((getPos kaiju) select 1) - 260, 40, 20] call kjgView)
triSimFrames 3
triScreenshot "g06_the_breath_wide"
[KJ_beamPhase == "fire", "fire: the breath burns"] call kjChk
[(kjgFat > 0) && (kjgThin == 0), "fire: the breath is the thick piece, not Dedushka's thin beam"] call kjChk
[(kjgBurn call kjgMax) >= 1.3, "fire: the fins burn bright while it burns (1.3 or more)"] call kjChk
[kjgOpen == "open furnace", "weak spot: the throat is open while the breath burns"] call kjChk
[((kjgC select 2) - ((getPosASL kaiju) select 2)) > (0.6 * KJ_heightM), "fire: the breath leaves him high up (mouth or chest, not his feet)"] call kjChk
triSimUntil { (KJ_beamPhase in ["spent", "idle"]) || (time > kjgT2 + 60) }
if (true) then { kjgT3 = time; kjgDur = kjgT3 - kjgT2 }
logInfo format ["KJG out: the breath burned %1 s; kills %2 wrecks %3 razed %4 fires %5 queued %6", kjgDur, KJ_beamKills, KJ_beamWrecks, KJ_beamRazed, KJ_beamFires, count KJ_beamQueue]
[kjgDur > 10, "fire: the sweep is slow (it burned for longer than Dedushka's 7 s least)"] call kjChk

// ---- 3. spent: the fins cool back to stone ------------------------------------------------------
triSimUntil { time > kjgT3 + 3 }
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g07_spent_the_fins_cool"
triSimUntil { time > kjgT3 + KJG_COOL + 2.5 }
logInfo format ["KJG spent: fins %1, throat %2, word %3, glow trait %4", KJ_finsNow, KJ_furnaceNow, KJ_furnaceNow select 2, if (KJ_native) then { kjGet [kaiju, "glow"] } else { -1 }]
[(KJ_finsNow call kjgMax) < 0.05, "spent: the fins are stone again"] call kjChk
[((KJCB_weak call KJCB_fnZone) select 0) == "furnace", "weak spot: the throat is closed again"] call kjChk
[(!KJ_native) || (!KJ_glowNative) || KJ_bandNative || ((kjGet [kaiju, "glow"]) < 0), "spent: the whole-unit glow is back at its stock value (lit like stone)"] call kjChk
triSimFrames 30
logInfo format ["KJG end: states %1, moves %2, fins log entries %3, band calls %4", KJT_states, KJT_moves, count KJ_finsLog, KJ_bandCalls]
logInfo format ["KJG RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
