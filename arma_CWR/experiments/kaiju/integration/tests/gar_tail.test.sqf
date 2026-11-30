// ============================================================================
//  [garagon] Garagon's tail sweep (GarTailSweep, kj\crush\tail.sqs): ordered
//  at an empty car and three men behind him and to his side, then chosen by
//  himself at a crewed tank behind him. What is in front of him is left alone.
//  Soft checks, collected and asserted once at the end (KJT lines in the log).
//  Quiet: nobody fires. The creature class is KJD_class (default UDGaragon).
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4900, 4090, 0]
setDate [1985, 6, 10, 16, 0]
0 setOvercast 0.25
0 setFog 0
setViewDistance 2000
showCinemaBorder false
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDGaragon" }
kjtC = createCenter civilian
kjtG = createGroup civilian
kjtC2 = createCenter east
kjtG2 = createGroup east
kaiju = objNull
kjtAt = [4900, 4004, 0]
KJD_class createUnit [kjtAt, kjtG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 90; kaiju setPos kjtAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
kjFails = []
kjChk = { if (!(_this select 0)) then { kjFails = kjFails + [_this select 1]; logInfo format ["KJT CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJT ok: %1", _this select 1] } }
KJD_probe = "HeliHEmpty" createVehicle [4900, 4100, 0]
kjCamObj = "camera" camCreate [4960, 3960, 3]
kjCamObj cameraEffect ["internal", "back"]
showCinemaBorder false
kjtView = { private ["_g"]; KJD_probe setPos [_this select 0, _this select 1, 0]; _g = ((getPosASL KJD_probe) select 2) + (_this select 2); [_this select 0, _g, _this select 1, ((getPosASL kaiju) select 0) - (_this select 0), ((getPosASL kaiju) select 2) + (_this select 3) - _g, ((getPosASL kaiju) select 1) - (_this select 1)] }
// a point in his frame, on the ground: [forward, right] -> [x, y, 0]
kjtAtFR = { [kaiju, _this select 0, _this select 1] call KJC_fnWorld }
logInfo format ["KJT start: creature %1, native %2, height %3, tail %4 (brain %5, move %6, %7 s), path %8, root %9", typeOf kaiju, KJ_native, KJ_heightM, KJ_hasTail, KJB_hasTail, KJB_mTail, KJB_tailSecs, if (isNil "KJ_animTailPath") then { [] } else { KJ_animTailPath }, if (isNil "KJ_animTailRoot") then { [] } else { KJ_animTailRoot }]
[KJ_hasTail && KJB_hasTail, "data: he has the tail sweep (kjTail, GarTailSweep, a tail path)"] call kjChk
triSetView ([((getPos kaiju) select 0) - 70, ((getPos kaiju) select 1) - 80, 25, 8] call kjtView)
triSimFrames 6
triScreenshot "00_warmup_discard"

// ---- 1. ordered: an empty car behind him, three men behind and to his right, a man in front ---------
kjtCar = "UAZ" createVehicle [4700, 4200, 0]
kjtMen = []
{ "Civilian" createUnit [[4700 + 5 * _x, 4150, 0], kjtG2, "kjtMen = kjtMen + [this]", 0.5, "PRIVATE"] } forEach [0, 1, 2, 3]
triSimFrames 20
if (true) then { kjtCar setPos ([-15, 0] call kjtAtFR); kjtCarP = getPos kjtCar; { _x disableAI "MOVE"; _x stop true; _x allowFleeing 0 } forEach kjtMen }
if (true) then { (kjtMen select 0) setPos ([-9, 9] call kjtAtFR); (kjtMen select 1) setPos ([-11, 12] call kjtAtFR); (kjtMen select 2) setPos ([-6, 13] call kjtAtFR); (kjtMen select 3) setPos ([22, 0] call kjtAtFR) }
triSimFrames 60
if (true) then { kjtT = time; kjtN = KJ_tailCount; kjtP0 = getPos kaiju; KJ_brainOrder = ["tail"] }
triSimUntil { KJ_tailing || (time > kjtT + 30) }
[KJ_tailing, "ordered: the brain started the tail sweep"] call kjChk
if (true) then { kjtT1 = time }
triSimUntil { time > kjtT1 + 3.5 }
triSetView ([((getPos kaiju) select 0) - 70, ((getPos kaiju) select 1) - 80, 25, 8] call kjtView)
triSimFrames 4
triScreenshot "t01_the_tail_comes_round"
triSimUntil { (!KJ_tailing) || (time > kjtT1 + 20) }
triSimFrames 60
logInfo format ["KJT ordered: result %1, struck %2, car damage %3 moved %4 m, men alive %5, men damage %6, front man %7 %8, moves %9", KJ_tailResult, KJ_tailHits, getDammage kjtCar, [getPos kjtCar, kjtCarP] call KJB_fnDist, { alive _x } count kjtMen, [getDammage (kjtMen select 0), getDammage (kjtMen select 1), getDammage (kjtMen select 2)], alive (kjtMen select 3), getDammage (kjtMen select 3), KJT_moves]
triScreenshot "t02_after_the_sweep"
[KJ_tailResult == "hit", "ordered: the tail struck"] call kjChk
[(getDammage kjtCar) >= 0.99, "ordered: the car behind him is wrecked"] call kjChk
[([getPos kjtCar, kjtCarP] call KJB_fnDist) > 3, "ordered: the car was thrown"] call kjChk
[({ (_x select 1) == "man" } count KJ_tailHits) >= 2, "ordered: the men beside and behind him were struck"] call kjChk
[(alive (kjtMen select 3)) && ((getDammage (kjtMen select 3)) < 0.01), "ordered: the man in front of him is untouched"] call kjChk
["gartailsweep" in KJT_moves, "ordered: the tail sweep clip played"] call kjChk
[([getPos kaiju, kjtP0] call KJB_fnDist) < 2, "ordered: he stood his ground"] call kjChk
triSimUntil { ((KJ_state == "idle") && (time > kjtT1 + 6)) || (time > kjtT1 + 30) }
{ deleteVehicle _x } forEach kjtMen
deleteVehicle kjtCar

// ---- 2. by himself: a crewed tank rolls up behind him ------------------------------------------------
kjtTank = "T80" createVehicle [4700, 4290, 0]
kjtDrv = objNull
"SoldierEB" createUnit [[4705, 4290, 0], kjtG2, "kjtDrv = this", 0.5, "PRIVATE"]
triSimFrames 20
kjtDrv moveInDriver kjtTank
kjtTank setFuel 0
triSimFrames 30
if (true) then { kjtTank setPos ([-14, -4] call kjtAtFR); kjtTp = getPos kjtTank; KJB_lastBlow = -1000; kjtT = time; kjtN = KJ_tailCount; KJ_brainOrder = ["auto", true] }
triSimUntil { (KJ_state == "tail") || (time > kjtT + 45) }
logInfo format ["KJT auto: state %1 phase %2, %3 s after he was left to himself, crew %4", KJ_state, KJ_brainPhase, time - kjtT, count (crew kjtTank)]
[KJ_state == "tail", "auto: left to himself he sweeps his tail at the crewed tank behind him"] call kjChk
triSimUntil { (KJ_tailCount > kjtN) || (time > kjtT + 60) }
triSimFrames 60
logInfo format ["KJT auto sweep: result %1, tank damage %2, moved %3 m", KJ_tailResult, getDammage kjtTank, [getPos kjtTank, kjtTp] call KJB_fnDist]
[KJ_tailCount > kjtN, "auto: the sweep struck"] call kjChk
[(getDammage kjtTank) >= 0.69, "auto: the tank is crippled"] call kjChk
KJ_brainOrder = ["auto", false]
triSimUntil { ((KJ_state == "idle") && (KJB_mv == "stand")) || (time > kjtT + 100) }
logInfo format ["KJT end: states %1, crush %2, jumps %3", KJT_states, KJ_crushStats, KJT_jumps]
logInfo format ["KJT RESULT: %1 checks failed: %2", count kjFails, kjFails]
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
