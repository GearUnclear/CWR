// ============================================================================
//  The beam's fire through the native fire lane (kjVersion 6, kjBeamFire).
//  Everon, Morton's north row, 20 July 14:00, clear: the kaiju planted north of
//  the row (the Garagon v2 plant point, facing south) breathes at the row's
//  first house (Garagon: the house, then a stop in the field between him and
//  the row). With POSEIDON_XP_FIRESPREAD set, every fire the beam starts must be
//  the fire lane's: the grass it cuts is lit by the lane (KJ_beamLaneCells), the
//  house it hits is caught by the lane before it falls (since kjVersion 8 the
//  beam's heat sets it alight directly, caught=1; before that a fireball pass,
//  passes in fireSpreadBuilding's state), some ignition point is burning or burnt in
//  the lane (fireSpreadState), nothing is lit at [0, 0], and none of the beam's
//  own Fire objects (KJBeamFlame, KJBeamFlameBig, KJBeamSmoke) exists.
//  Soft checks, summed in one line: "KJF RESULT: n checks failed: [...]".
//  Every fireSpread* command is compiled from a string: the game knows them
//  only while the lane is on.
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
player setPos [4700, 4300, 0]
setDate [1985, 7, 20, 14, 0]
0 setOvercast 0
0 setFog 0
setViewDistance 2500
showCinemaBorder false
KJR_FLICKER_R = 0
kjbFails = []
kjbChk = { if (!(_this select 0)) then { kjbFails = kjbFails + [_this select 1]; logInfo format ["KJF CHECK FAILED: %1", _this select 1] } else { logInfo format ["KJF ok: %1", _this select 1] } }
kjbHas = { private ["_s", "_n", "_ls", "_ln", "_i", "_f"]; _s = _this select 0; _n = _this select 1; _ls = sizeofstr _s; _ln = sizeofstr _n; _f = false; _i = 0; while { (!_f) && (_i <= _ls - _ln) } do { if ((substr [_s, _i, _i + _ln]) == _n) then { _f = true }; _i = _i + 1 }; _f }
call compile preprocessFile "kjd_params.sqf"
if (isNil "KJD_class") then { KJD_class = "UDDedushka" }
kjbC = createCenter civilian
kjbG = createGroup civilian
kaiju = objNull
kjbAt = [4836.6, 4088.2, 0]
KJD_class createUnit [kjbAt, kjbG, "kaiju = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull kaiju)]
if (true) then { kaiju setDir 181.3; kaiju setPos kjbAt; kaiju setCaptive true; KJ_brainAuto = false; KJ_ready = false; KJT_on = true; KJ_beamOverride = { KJ_beamT_spent = 25 }; KJB_SPENT = 25; [kaiju, "idle"] exec "kj\start.sqs" }
triSimUntil { KJ_ready }
triSimFrames 120
[kaiju] exec "kj\brain\watch.sqs"
// -- the engine and the lane are there -----------------------------------------
kjbVer = 0
if (KJ_native) then { kjbVer = kjVersion }
[KJ_native && (kjbVer >= 6), format ["F1 the kaiju binary at kjVersion 6 or later (native %1, version %2)", KJ_native, kjbVer]] call kjbChk
kjbLane = false
if (KJ_native && (kjbVer >= 6)) then { kjbLane = call compile "kjFireLane" }
[kjbLane, "F2 kjFireLane is true (POSEIDON_XP_FIRESPREAD=1 in the game's environment)"] call kjbChk
// -- the house and a stop in the field (Garagon's path) ---------------------------
kjbProbe = "HeliHEmpty" createVehicle [4900, 3800, 0]
kjbGround = { kjbProbe setPos [_this select 0, _this select 1, 0]; (getPosASL kjbProbe) select 2 }
kjbHouseAt = { private ["_b", "_m", "_d", "_p"]; _b = objNull; _m = 9999; { if (((typeOf _x) != "") and ((getMass _x) >= 10000) and (("Forest" countType [_x]) == 0) and (("AllVehicles" countType [_x]) == 0) and (("Man" countType [_x]) == 0)) then { _p = getPos _x; _d = (((_p select 0) - (_this select 0)) * ((_p select 0) - (_this select 0))) + (((_p select 1) - (_this select 1)) * ((_p select 1) - (_this select 1))); if (_d < _m) then { _b = _x; _m = _d } } } forEach (nearestObjects [[_this select 0, _this select 1, 0], [], 12]); _b }
kjbHouse = [4834.5, 3995.1] call kjbHouseAt
kjbHp = [4834.5, 3995.1]
if (!(isNull kjbHouse)) then { kjbHp = [(getPos kjbHouse) select 0, (getPos kjbHouse) select 1] }
logInfo format ["KJF house %1 %2 at %3", kjbHouse, typeOf kjbHouse, kjbHp]
[!(isNull kjbHouse), "F3 the row's first house is found (Morton north row, 4834.5 3995.1)"] call kjbChk
// a field stop with grass in the lane's fuel map (fuel models 1 to 3), between him and the row
kjbField = [4851, 4040]
kjbFieldModel = -1
if (kjbLane) then { { if (kjbFieldModel < 1) then { kjbM = call compile format ["fireSpreadFuel [%1, %2]", _x select 0, _x select 1]; kjbM = kjbM mod 100; if ((kjbM >= 1) && (kjbM <= 3)) then { kjbField = _x; kjbFieldModel = kjbM } } } forEach [[4851, 4040], [4830, 4040], [4870, 4040], [4851, 4025], [4830, 4025], [4870, 4025], [4851, 4055], [4810, 4040], [4890, 4040]] }
logInfo format ["KJF field stop %1 (fuel model %2)", kjbField, kjbFieldModel]
if (kjbLane) then { logInfo format ["KJF house before: %1", call compile format ["fireSpreadBuilding [[%1, %2], ""state""]", kjbHp select 0, kjbHp select 1]] }
// -- the view: from the field south-east of the row, toward him -------------------
kjbCam = "camera" camCreate [4940, 4070, 30]
kjbCam cameraEffect ["internal", "back"]
showCinemaBorder false
if (true) then { kjbCam camSetTarget [4821.2, 4053.3, 20]; kjbCam camSetFov 0.75; kjbCam camCommit 0 }
if (true) then { kjbG0 = [4940, 4070] call kjbGround; kjbGa = [4821.2, 4053.3] call kjbGround; kjbDx = 4821.2 - 4940; kjbDy = 4053.3 - 4070; kjbDz = (kjbGa + 24) - (kjbG0 + 2); kjbL = sqrt (kjbDx * kjbDx + kjbDy * kjbDy + kjbDz * kjbDz); kjbView = [4940, kjbG0 + 2, 4070, kjbDx / kjbL, kjbDz / kjbL, kjbDy / kjbL] }
if (true) then { kjbH0 = [4905, 3955] call kjbGround; kjbHa = [4848, 3995] call kjbGround; kjbDx = 4848 - 4905; kjbDy = 3995 - 3955; kjbDz = (kjbHa + 6) - (kjbH0 + 12); kjbL = sqrt (kjbDx * kjbDx + kjbDy * kjbDy + kjbDz * kjbDz); kjbRowView = [4905, kjbH0 + 12, 3955, kjbDx / kjbL, kjbDz / kjbL, kjbDy / kjbL] }
triSetView kjbView
triSimFrames 8
triScreenshot "f00_before"
// -- the breath ---------------------------------------------------------------
kjbSpine = (format ["%1", (typeOf kaiju) GetVehicleParam "kjBreath"]) == "spine"
if (kjbSpine) then { KJ_beamPath = [kjbHouse, kjbField]; KJ_beamPathKeep = true }
if (true) then { kjbT = time; KJ_brainOrder = ["beam", kjbHouse] }
triSimUntil { (KJ_beamPhase == "fire") || (time > kjbT + 90) }
kjbTf = time
logInfo format ["KJF fire at %1 (spine %2)", kjbTf, kjbSpine]
[KJ_beamPhase == "fire", "F4 the beam fires within 90 s of the order"] call kjbChk
triSimUntil { time > kjbTf + 3 }
triScreenshot "f01_fire_3s"
triSimUntil { time > kjbTf + 8 }
triScreenshot "f02_fire_8s"
triSimUntil { (!KJ_beamActive) || (KJ_beamPhase == "spent") || (time > kjbTf + 90) }
kjbTo = time
logInfo format ["KJF beam out at %1 (phase %2)", kjbTo, KJ_beamPhase]
triSimUntil { time > kjbTo + 10 }
triScreenshot "f03_after_10s"
triSetView kjbRowView
triSimFrames 4
triScreenshot "f03b_row_after_10s"
triSetView kjbView
triSimUntil { time > kjbTo + 30 }
triScreenshot "f04_after_30s"
// -- what the lane did ----------------------------------------------------------
logInfo format ["KJF ignitions: %1", KJ_beamIgnitions]
logInfo format ["KJF lane cells %1, scripted fires %2, sites %3, razed %4, burnt %5", KJ_beamLaneCells, KJ_beamFires, count KJ_beamSites, KJ_beamRazed, count KJ_beamBurnt]
[KJ_beamLaneCells > 0, format ["F5 the fire lane lit fuel cells for the beam (KJ_beamLaneCells %1)", KJ_beamLaneCells]] call kjbChk
[(count KJ_beamSites) == 0, format ["F6 the beam lit none of its own fires (KJ_beamSites %1)", count KJ_beamSites]] call kjbChk
kjbOwn = 0
{ if ((typeOf _x) in ["KJBeamFlame", "KJBeamFlameBig", "KJBeamSmoke"]) then { kjbOwn = kjbOwn + 1 } } forEach (nearestObjects [[4840, 4040, 0], [], 600])
[kjbOwn == 0, format ["F7 no KJBeamFlame, KJBeamFlameBig or KJBeamSmoke object stands (found %1)", kjbOwn]] call kjbChk
kjbZero = 0
{ if (((_x select 0) == 0) && ((_x select 1) == 0)) then { kjbZero = kjbZero + 1 } } forEach KJ_beamIgnitions
[kjbZero == 0, format ["F8 no ignition point at [0, 0] (found %1)", kjbZero]] call kjbChk
kjbLit = 0
if (kjbLane) then { { kjbS = call compile format ["fireSpreadState [%1, %2]", _x select 0, _x select 1]; if (kjbS in ["burning", "burnt"]) then { kjbLit = kjbLit + 1 } } forEach KJ_beamIgnitions }
[kjbLit > 0, format ["F9 the lane burns (or burnt) at %1 of the beam's %2 ignition points", kjbLit, count KJ_beamIgnitions]] call kjbChk
[kjbHouse in KJ_beamBurnt, "F10 the beam touched the house"] call kjbChk
kjbHs = ""
if (kjbLane) then { kjbHs = call compile format ["fireSpreadBuilding [[%1, %2], ""state""]", kjbHp select 0, kjbHp select 1] }
logInfo format ["KJF house after: %1 (damage %2)", kjbHs, getDammage kjbHouse]
[([kjbHs, "caught=1"] call kjbHas) || (([kjbHs, "passes="] call kjbHas) && !([kjbHs, "passes=0;"] call kjbHas)), "F11 the house took the beam's heat in the fire lane (caught by it since kjVersion 8, or passes 1 or more)"] call kjbChk
if (kjbLane) then { logInfo format ["KJF stats: %1", call compile "fireSpreadStats"] }
logInfo format ["KJF RESULT: %1 checks failed: %2", count kjbFails, kjbFails]
if (true) then { KJT_on = false; KJ_brainOn = false; KJ_furnaceOn = false; KJ_presenceOn = false; KJ_crushOn = false; KJ_combatOn = false }
triSimFrames 30
if (KJ_native) then { kjClear kaiju }
triSimFrames 5
triEndTest
