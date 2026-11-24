// ============================================================================
//  [garagon] Garagon's breath: the glowing-spine charge and the breath that lands.
//  Fix round 2026-11-23 (BREATH lane). He stands north of Morton's main row of
//  houses, facing it. The fins light in waves from the tail end to the neck
//  (three, then one last fast wave right before the ignition), icy blue and
//  never past white; the throat (the weak spot) is open while it builds and
//  burns. The breath leaves his mouth with one strong flash, travels out to the
//  first house in a few frames, the house goes up (fire, debris, smoke, it
//  collapses), the breath sweeps along the row and takes more houses, is cut
//  (it draws back into his mouth, the fins drain) and he roars. Spent, the fins
//  are stone again. Soft checks, collected and asserted once at the end (KJG
//  lines in the log); frames at 1/30 s steps round the ignition and the cut.
//  Quiet: nobody fires. Dusk, so the glow shows.
//  The creature class is KJD_class (run-kj.ps1 -Params garagon; default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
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
kjgAt = [5060, 4250, 0]
KJD_class createUnit [kjgAt, kjgG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 180; kaiju setPos kjgAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 25 }; KJB_SPENT = 25; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJG CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJG ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4960, 3960, 3]
kjCamObj cameraEffect ["internal", "back"]
showCinemaBorder false
kjgGround = { KJD_probe setPos [_this select 0, _this select 1, 0]; (getPosASL KJD_probe) select 2 }
// a view: [x, y, height above the ground, look-at x, y, height above the ground]
kjgLook = { private ["_g", "_tg", "_dx", "_dy", "_dz", "_l"]; _g = ([_this select 0, _this select 1] call kjgGround) + (_this select 2); _tg = ([_this select 3, _this select 4] call kjgGround) + (_this select 5); _dx = (_this select 3) - (_this select 0); _dy = (_this select 4) - (_this select 1); _dz = _tg - _g; _l = sqrt (_dx * _dx + _dy * _dy + _dz * _dz); [_this select 0, _g, _this select 1, _dx / _l, _dz / _l, _dy / _l] }
// [right, forward, up] from him in his own frame -> [x, y, up]
kjgRel = { private ["_d", "_p"]; _d = getDir kaiju; _p = getPos kaiju; [(_p select 0) + (_this select 0) * (cos _d) + (_this select 1) * (sin _d), (_p select 1) - (_this select 0) * (sin _d) + (_this select 1) * (cos _d), _this select 2] }
// off his left flank and a little ahead, high: the fins, the open mouth and the start of the line
kjgSide = { private ["_e", "_m"]; _e = [-85, 26, 0] call kjgRel; _m = [0, 20, 0] call kjgRel; [_e select 0, _e select 1, 36, _m select 0, _m select 1, 31] call kjgLook }
// behind him to his left, high: his back and fins, the breath running out over the slope to the row
kjgBack = { private ["_e", "_m"]; _e = [-70, -110, 0] call kjgRel; _m = [0, 140, 0] call kjgRel; [_e select 0, _e select 1, 55, _m select 0, _m select 1, 5] call kjgLook }
// wide, from the west: him on the left, the row of houses on the right
kjgWide = { [4740, 4120, 26, 5080, 4110, 18] call kjgLook }
// over the row from the south-west, above the trees: the houses in front, the breath coming down on them, him behind on the hill
kjgRow = { [4990, 3920, 30, 5040, 4020, 10] call kjgLook }
// one stepped frame: the world held still between frames (setAccTime 0), each frame a fixed step of game time
// (a sim frame lasts as long as the real frame, which is long while frames are written, so each step
// is run out by the clock at a low time rate; kjgLogFrame logs the clock of each frame)
kjgLogFrame = { logInfo format ["KJG frame at %1: phase %2 charge %3 front %4 strikes %5 fins %6", time, KJ_beamPhase, KJ_beamCharge, KJ_beamLen, KJ_beamStrikes, KJ_finsNow] }
kjgMax = { private ["_m"]; _m = 0; { if (_x > _m) then { _m = _x } } forEach _this; _m }
logInfo format ["KJG start: creature %1, native %2 (version %3), height %4, breath %5 from %6 %7, fx %8, weak spot %9", typeOf kaiju, KJ_native, KJ_engineVersion, KJ_heightM, KJ_breath, KJ_breathPoint, KJ_breathOfs, KJ_fxFile, KJ_weakPoint]
logInfo format ["KJG start: fin bands %1, colour %2, per-band native %3, whole-unit fallback %4, weak spot at %5 (combat %6 m round %7), fins now %8, band scale %9", KJ_glowBands, KJ_glowColor, KJ_bandNative, KJ_glowNative, KJ_weakOfs, KJCB_weakR, KJCB_weak, KJ_finsNow, KJ_finsScale]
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
[(kjgZ select 0) == "furnace", "weak spot: a hit on the throat at rest is a weak-spot hit"] call kjChk
triSetView (call kjgSide)
triSimFrames 6
triScreenshot "g01_at_rest_the_fins_are_stone"
triSetView (call kjgWide)
triSimFrames 6
triScreenshot "g01b_wide_the_row_before"

// ---- 1. the charge: three waves from the tail end to the neck, then the last fast one -------------
// the first target: the house of the row nearest [5000, 4000] (the breath picks the rest of the row)
kjgHouse = objNull
if (true) then { private ["_d", "_b"]; _b = 1000000; { if (((typeOf _x) != "") && (("Static" countType [_x]) > 0) && ((getMass _x) >= 10000) && ((getDammage _x) < 1)) then { _d = sqrt (((((getPos _x) select 0) - 5000) ^ 2) + ((((getPos _x) select 1) - 4000) ^ 2)); if (_d < _b) then { _b = _d; kjgHouse = _x } } } forEach (nearestObjects [[5000, 4000, 0], [], 60]) }
logInfo format ["KJG target: %1 at %2", typeOf kjgHouse, getPos kjgHouse]
[!(isNull kjgHouse), "setup: a house of the row to aim at"] call kjChk
if (true) then { kjgT = time; kjgW0 = KJ_finsWaves; kjgRoars0 = KJ_roarCount; KJ_brainOrder = ["beam", kjgHouse] }
triSimUntil { (KJ_beamPhase == "charge") || (time > kjgT + 60) }
[KJ_beamPhase == "charge", "charge: the breath began to charge"] call kjChk
[KJ_beamC_seg == "KJBreathSeg", "charge: the breath uses its own piece (KJBreathSeg)"] call kjChk
logInfo format ["KJG plan: path %1", KJ_beamPathNow]
[(count KJ_beamPathNow) >= 3, "plan: the breath's path runs on along the row (three stops or more)"] call kjChk
if (true) then { kjgT1 = time; kjgEarly = []; kjgOpen = ""; kjgLights = -1 }
triSimUntil { (KJ_beamCharge > 0.22) || (time > kjgT1 + 20) }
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
triSimUntil { (KJ_beamCharge > 0.75) || (time > kjgT1 + 40) }
if (true) then { kjgLate = [] + KJ_finsNow; kjgThroat = KJ_furnaceNow select 0 }
logInfo format ["KJG charge %1: fins %2, waves %3, peak %4, throat %5, band calls %6", KJ_beamCharge, kjgLate, KJ_finsWaves - kjgW0, KJ_finsPeak, KJ_furnaceNow, KJ_bandCalls]
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g04_charge_the_third_wave_holds"
// the last fast wave (0.1 s steps from charge 0.8), then the ignition and the travel at 1/30 s, from behind
triSimUntil { (KJ_beamCharge > 0.8) || (time > kjgT1 + 40) }
triSetView (call kjgSide)
setAccTime 0
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_00"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_01"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_02"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_03"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_04"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_05"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_06"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_07"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g05_last_wave_08"
triSetView (call kjgBack)
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_00"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_01"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_02"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_03"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_04"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_05"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_06"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_07"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_08"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_09"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_10"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_11"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_12"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_13"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_14"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_15"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_16"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_17"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_18"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_19"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_20"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_21"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_22"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_23"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_24"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_25"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_26"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_27"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_28"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_29"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_30"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_31"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_32"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_33"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_34"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g06_ignition_35"
setAccTime 1
triSimUntil { (KJ_beamPhase == "fire") || (time > kjgT1 + 40) }
if (true) then { kjgT2 = time; kjgPk = KJ_finsPeak; kjgSc = KJ_finsScale; if ((count KJ_beamFrontLog) > 0) then { kjgT2 = (KJ_beamFrontLog select 0) select 0 } }
kjgLog = []
{ if ((_x select 1) != "burn") then { kjgLog = kjgLog + [[_x select 0, _x select 1]] } } forEach KJ_finsLog
logInfo format ["KJG fins log: %1", kjgLog]
kjgW = []
{ if (((_x select 1) in ["charge wave 1", "charge wave 2", "charge wave 3", "charge wave 4"]) && ((_x select 0) >= (kjgT1 - 1))) then { kjgW = kjgW + [_x select 0] } } forEach KJ_finsLog
logInfo format ["KJG waves at %1 (fire at %2), peak %3 (bands sent at %4 times), throat at 0.75 %5", kjgW, kjgT2, kjgPk, kjgSc, kjgThroat]
[(count kjgW) == 4, "charge: four waves ran up the fins (three, then the last fast one)"] call kjChk
[((count kjgW) == 4) && ((kjgT2 - (kjgW select 3)) < 1.3) && ((kjgT2 - (kjgW select 3)) > 0.2), "charge: the last wave starts just before the ignition (0.2 to 1.3 s)"] call kjChk
[(kjgPk <= (1.05 * kjgSc)) && (kjgPk >= (0.85 * kjgSc)), "charge: the fins peak icy blue, below white (0.85 to 1.05, times the look's scale)"] call kjChk
[(kjgLate call kjgMax) >= 0.5, "charge: the waves leave the fins lit behind them"] call kjChk
[(kjgThroat > 0.2) && (kjgThroat < 1), "charge: the throat light has grown, and stays soft (it no longer washes his torso)"] call kjChk
[KJ_bandCalls > 20, "charge: the bands were driven (the engine's per-band glow or the whole-unit fallback)"] call kjChk

// ---- 2. the breath: out of the mouth, travels, lands, sweeps the row --------------------------------
if (true) then { kjgFront = [] + KJ_beamFrontLog; kjgStr1 = KJ_beamStrikes }
logInfo format ["KJG travel: front steps %1", kjgFront]
[(count kjgFront) >= 4, "travel: the breath ran out to its target over several frames (4 or more)"] call kjChk
[((count kjgFront) >= 2) && ((((kjgFront select 0) select 1) / ((kjgFront select 0) select 2)) < 0.4), "travel: its first frame reached less than 40% of the way"] call kjChk
[((count kjgFront) >= 2) && ((((kjgFront select ((count kjgFront) - 1)) select 0) - ((kjgFront select 0) select 0)) > 0.15) && ((((kjgFront select ((count kjgFront) - 1)) select 0) - ((kjgFront select 0) select 0)) < 0.6), "travel: it took 0.15 to 0.6 s"] call kjChk
// the first house: frames every 0.1 s while it goes up, from the street
triSetView (call kjgRow)
setAccTime 0
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_00"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_01"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_02"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_03"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_04"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_05"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_06"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_07"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_08"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_09"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_10"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_11"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_12"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_13"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_14"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g07_hit_15"
setAccTime 1
if (true) then { kjgFat = count (nearestObjects [kaiju, ["KJBreathSeg"], 1000]); kjgThin = { (typeOf _x) == "KJBeamSeg" } count (nearestObjects [kaiju, ["KJBeamSeg"], 1000]); kjgBurn = [] + KJ_finsNow; kjgOpen = (KJCB_weak call KJCB_fnZone) select 0; kjgC = kaiju call KJ_beam_fnChest; kjgMouth = kaiju call KJ_beam_fnMouth; kjgHouseDmg = getDammage kjgHouse }
logInfo format ["KJG fire: pieces %1, thin %2, drawn %3, fins %4, weak zone %5, origin %6 (%7 m above his feet), move %8, strikes %9", kjgFat, kjgThin, KJ_beamDrawn, kjgBurn, kjgOpen, kjgC, (kjgC select 2) - ((getPosASL kaiju) select 2), getMove kaiju, KJ_beamStrikeLog]
if (true) then { kjgDot = ((kjgMouth select 1) select 0) * (KJ_beamDir select 0) + ((kjgMouth select 1) select 1) * (KJ_beamDir select 1) + ((kjgMouth select 1) select 2) * (KJ_beamDir select 2); if (kjgDot > 1) then { kjgDot = 1 }; kjgOff = acos kjgDot }
logInfo format ["KJG head: the breath leaves %1 deg off the line of his head (mouth direction %2, breath %3), aim %4, aim log %5", kjgOff, kjgMouth select 1, KJ_beamDir, KJ_beamAimNow, KJ_beamAimLog]
[KJ_beamPhase == "fire", "fire: the breath burns"] call kjChk
[(kjgFat > 0) && (kjgThin == 0), "fire: the breath is its own piece, not Dedushka's thin beam"] call kjChk
[((kjgBurn call kjgMax) >= 0.8) && ((kjgBurn call kjgMax) <= 1.0), "fire: the fins burn icy blue while it burns (0.8 to 1.0, never white)"] call kjChk
[kjgOpen == "open furnace", "weak spot: the throat is open while the breath burns"] call kjChk
[((kjgC select 2) - ((getPosASL kaiju) select 2)) > (0.6 * KJ_heightM), "fire: the breath leaves him high up (the mouth)"] call kjChk
[kjgStr1 >= 1, "hit: the breath landed on its target"] call kjChk
[kjgHouseDmg >= 1, "hit: the first house is destroyed on the spot"] call kjChk
[(!KJ_beamAimNative) || (kjgOff < 20), "head: with the aim layer the breath leaves along the line of his head (under 20 deg)"] call kjChk
// the sweep: a frame from the side at each later strike
triSetView (call kjgWide)
kjgN = 2
triSimUntil { (KJ_beamStrikes >= 2) || (KJ_beamPhase != "fire") || (time > kjgT2 + 25) }
triSimFrames 8
triScreenshot "g08_sweep_strike_2"
triSimUntil { (KJ_beamStrikes >= 3) || (KJ_beamPhase != "fire") || (time > kjgT2 + 25) }
triSetView (call kjgRow)
triSimFrames 8
triScreenshot "g09_sweep_strike_3_from_the_row"
triSimUntil { (KJ_beamStrikes >= 4) || (KJ_beamPhase != "fire") || (time > kjgT2 + 25) }
triSetView (call kjgSide)
triSimFrames 8
triScreenshot "g10_sweep_strike_4_side"
// the cut, frame by frame: from the last strike (the breath rests on it, then draws back)
triSimUntil { (KJ_beamStrikes >= ((count KJ_beamPathNow) - 1)) || (KJ_beamPhase in ["cutoff", "roar", "spent", "idle"]) || (time > kjgT2 + 40) }
triSetView (call kjgBack)
setAccTime 0
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_00"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_01"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_02"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_03"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_04"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_05"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_06"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_07"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_08"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_09"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_10"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_11"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_12"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_13"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_14"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_15"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_16"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_17"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_18"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_19"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_20"
kjgStepTo = time + 0.1
setAccTime 0.25
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g10b_last_rest_21"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_00"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_01"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_02"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_03"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_04"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_05"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_06"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_07"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_08"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_09"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_10"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_11"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_12"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_13"
kjgStepTo = time + 0.033
setAccTime 0.1
triSimUntil { time >= kjgStepTo }
setAccTime 0
triWaitFrames 2
call kjgLogFrame
triScreenshot "g11_cut_14"
setAccTime 1
triSimUntil { (KJ_beamPhase in ["cutoff", "roar", "spent", "idle"]) || (time > kjgT2 + 40) }
if (true) then { kjgTc = KJ_beamCutAt; kjgStrikes = KJ_beamStrikes; kjgRazedHouses = { (getDammage (_x select 2)) >= 1 } count KJ_beamPathNow }
triSimUntil { time > kjgTc + 0.6 }
if (true) then { kjgCutFins = [] + KJ_finsNow; kjgSegsLeft = count KJ_beamSegs }
logInfo format ["KJG cut at %1 (%2 s after the ignition): strikes %3, houses of the path down %4 of %5, fins 0.6 s later %6, pieces left %7", kjgTc, kjgTc - kjgT2, kjgStrikes, kjgRazedHouses, count KJ_beamPathNow, kjgCutFins, kjgSegsLeft]
[(kjgTc - kjgT2) > 4, "sweep: the breath swept for a while before it was cut (over 4 s)"] call kjChk
[kjgStrikes >= 3, "sweep: the breath took three targets or more along the row"] call kjChk
[kjgRazedHouses >= 3, "sweep: three houses of its path or more are down"] call kjChk
[kjgSegsLeft == 0, "cut: the breath is gone (no piece left)"] call kjChk
[(kjgCutFins call kjgMax) < 0.4, "cut: the fins drained fast (under 0.4 within 0.6 s)"] call kjChk
// the roar
triSimUntil { (KJ_beamRoarAt > 0) || (time > kjgTc + 6) }
triSimUntil { time > (KJ_beamRoarAt + 0.8) }
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g12_the_roar"
triSetView (call kjgWide)
triSimFrames 3
triScreenshot "g13_the_roar_wide"
[(KJ_beamRoarAt > 0) && (KJ_roarCount > kjgRoars0), "roar: he roared after the cut"] call kjChk
triSimUntil { (KJ_beamPhase in ["spent", "idle"]) || (time > kjgTc + 30) }
if (true) then { kjgT3 = time; kjgDur = kjgT3 - kjgT2 }
logInfo format ["KJG out: the breath sequence took %1 s; kills %2 wrecks %3 razed %4 fires %5 queued %6 strikes %7", kjgDur, KJ_beamKills, KJ_beamWrecks, KJ_beamRazed, KJ_beamFires, count KJ_beamQueue, KJ_beamStrikeLog]

// ---- 3. spent: the fins cool back to stone ------------------------------------------------------
triSimUntil { time > kjgT3 + 3 }
triSetView (call kjgSide)
triSimFrames 3
triScreenshot "g14_spent_the_fins_cool"
triSetView (call kjgRow)
triSimFrames 3
triScreenshot "g15_the_row_after"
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
