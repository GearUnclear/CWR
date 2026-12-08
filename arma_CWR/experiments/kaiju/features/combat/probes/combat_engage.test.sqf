// ============================================================================
//  Probe (not a gate): does hostile AI engage a kaiju ON ITS OWN, with every
//  weapon? Trait aiEngage (Target.cpp EntityAI::WhatShootResult).
//
//  Garagon (UDGaragon, its own config: side 2, armor 700, class Kaiju) stands
//  on the Everon airfield in a Resistance group, NOT captive, no kj scripts.
//  East is hostile to Resistance. Twice, each time a FRESH East force 250 m
//  in front of him, default behaviour, no reveal, no doTarget / doFire:
//    a rifle section (4 rifles, 2 PK, a sniper, a LAW man), a T-80, a ZSU.
//    1. aiEngage 0 (stock rules), 60 s.
//    2. aiEngage 1, 60 s.
//  Logged every 10 s: who fired what (Fired events), knowsAbout per group.
//  Run: run-tri.ps1 -Test experiments/kaiju/features/combat/probes/combat_engage.test.sqf
//       -Tag engage -GameDir <kaiju dist>   (mount tmp\@udgaragon_r6, see the toml)
// ============================================================================
triSimUntil { alive player }
player allowDammage false
player setCaptive true
removeAllWeapons player
setDate [1985, 6, 10, 12, 0]
0 setOvercast 0.3
0 setFog 0
setViewDistance 2000
showCinemaBorder false
player setPos [4690, 11120, 0]
call compile preprocessFile "kjt.sqf"
{ deleteVehicle _x } forEach [kjcF1, kjcF2, kjcF3]
east setFriend [resistance, 0]
resistance setFriend [east, 0]
["UDGaragon", 0] call kjtSpawn
triSimFrames 5
triAssert [!(isNull kjtDed)]
call kjtHold
triSimFrames 30
logInfo format ["KJE him: %1 side %2 captive %3 dmg %4 aiEngage %5 damageCeiling %6 kjVersion %7", typeOf kjtDed, side kjtDed, captive kjtDed, getDammage kjtDed, kjGet [kjtDed, "aiEngage"], kjGet [kjtDed, "damageCeiling"], kjVersion]
kjeCam = "camera" camCreate [4900, 11000, 30]
kjeCam cameraEffect ["internal", "back"]
if (true) then { kjeCam camSetTarget kjtDed; kjeCam camSetFov 0.7; kjeCam camCommit 0 }

// [label] call kjeForce : a fresh East force in front of him, default behaviour
kjeForce = { kjeGa = east call kjtGroup; kjeGb = east call kjtGroup; kjeGc = east call kjtGroup; [["SoldierEB", "SoldierEB", "SoldierEB", "SoldierEB", "SoldierEMG", "SoldierEMG", "SoldierESniper", "SoldierELAW"], [250, -14] call kjtRel, kjeGa] call kjtMen; ["T80", [260, 50] call kjtRel, 180, kjeGb, "SoldierECrew", ["driver", "gunner", "commander"]] call kjtVehicle; ["ZSU", [240, -60] call kjtRel, 180, kjeGc, "SoldierECrew", ["driver", "gunner", "commander"]] call kjtVehicle; true };
// one log line: rounds by ammo and shooter, what each group knows
kjeLog = { logInfo format ["KJE %1 t+%2: rounds %3 rows %4 | knows rifles %5 tank %6 zsu %7 | mode %8 %9 %10 | him dmg %11 alive %12", kjePhase, time - kjeT0, kjtShotCount, kjtShots, (leader kjeGa) knowsAbout kjtDed, (leader kjeGb) knowsAbout kjtDed, (leader kjeGc) knowsAbout kjtDed, behaviour (leader kjeGa), behaviour (leader kjeGb), behaviour (leader kjeGc), getDammage kjtDed, alive kjtDed] };

// ---- 1. stock rules -----------------------------------------------------------------
kjePhase = "stock"
kjSet [kjtDed, "aiEngage", 0]
call kjeForce
triSimFrames 20
call kjtMount
triSimFrames 30
logInfo format ["KJE %1 force: %2 vehicles %3, crew %4 of %5, men %6; aiEngage %7", kjePhase, count kjtVehAll, kjtVehAll, count kjtCrewAll, kjtCrewAsked, count kjtMenAll, kjGet [kjtDed, "aiEngage"]]
if (true) then { kjtShotCount = 0; kjtShots = []; kjeT0 = time; kjeTick = 0 }
triSimUntil { if (time > kjeT0 + kjeTick) then { kjeTick = kjeTick + 10; call kjeLog }; time > kjeT0 + 60 }
call kjeLog
triScreenshot "e01_stock"
kjeStockRows = kjtShots
kjeStockCount = kjtShotCount

// ---- clear the field -------------------------------------------------------------------
if (true) then { { { deleteVehicle _x } forEach (crew _x); deleteVehicle _x } forEach kjtVehAll; { deleteVehicle _x } forEach kjtMenAll }
if (true) then { kjtVehAll = []; kjtMenAll = []; kjtCrewAll = []; kjtCrewAsked = 0; kjtPending = [] }
triSimFrames 60
call kjtHold

// ---- 2. aiEngage 1 --------------------------------------------------------------------
kjePhase = "engage"
kjSet [kjtDed, "aiEngage", 1]
call kjeForce
triSimFrames 20
call kjtMount
triSimFrames 30
logInfo format ["KJE %1 force: %2 vehicles %3, crew %4 of %5, men %6; aiEngage %7", kjePhase, count kjtVehAll, kjtVehAll, count kjtCrewAll, kjtCrewAsked, count kjtMenAll, kjGet [kjtDed, "aiEngage"]]
if (true) then { kjtShotCount = 0; kjtShots = []; kjeT0 = time; kjeTick = 0 }
triSimUntil { if (time > kjeT0 + kjeTick) then { kjeTick = kjeTick + 10; call kjeLog }; time > kjeT0 + 60 }
call kjeLog
triScreenshot "e02_engage"
logInfo format ["KJE SUMMARY stock rounds %1 rows %2 || engage rounds %3 rows %4", kjeStockCount, kjeStockRows, kjtShotCount, kjtShots]
[kjtShotCount > 0, "engage: rounds > 0"] call kjtCheck
"combat_engage" call kjtVerdict
triEndTest
