// ============================================================================
//  Probe (not a gate), part 2 of combat_engage: why the ZSU never sees or
//  shoots him. aiEngage 1. A ZSU and a BMP 240 m in front of him, default
//  behaviour: 30 s alone, 30 s after reveal, 30 s after doTarget + doFire.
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

kjSet [kjtDed, "aiEngage", 1]
kjzG = east call kjtGroup
kjzG2 = east call kjtGroup
kjzZ = ["ZSU", [240, -60] call kjtRel, 180, kjzG, "SoldierECrew", ["driver", "gunner", "commander"]] call kjtVehicle
kjzB = ["BMP", [240, 40] call kjtRel, 180, kjzG2, "SoldierECrew", ["driver", "gunner", "commander"]] call kjtVehicle
triSimFrames 20
call kjtMount
triSimFrames 30
logInfo format ["KJZ zsu %1 alive %2 crew %3 driver %4 gunner %5 commander %6 weapons %7 mags %8 leader %9", typeOf kjzZ, alive kjzZ, crew kjzZ, driver kjzZ, gunner kjzZ, commander kjzZ, weapons kjzZ, magazines kjzZ, leader kjzG]
logInfo format ["KJZ bmp %1 crew %2 weapons %3 mags %4", typeOf kjzB, crew kjzB, weapons kjzB, magazines kjzB]
kjzLog = { logInfo format ["KJZ %1 t+%2: rounds %3 rows %4 | zsu knows %5 crew %6 | bmp knows %7 | zsu dir %8 him dist %9", kjzPhase, time - kjzT0, kjtShotCount, kjtShots, kjzG knowsAbout kjtDed, [(driver kjzZ) knowsAbout kjtDed, (gunner kjzZ) knowsAbout kjtDed, (commander kjzZ) knowsAbout kjtDed], kjzG2 knowsAbout kjtDed, getDir kjzZ, kjzZ distance kjtDed] }
if (true) then { kjzPhase = "alone"; kjtShotCount = 0; kjtShots = []; kjzT0 = time; kjzTick = 0 }
triSimUntil { if (time > kjzT0 + kjzTick) then { kjzTick = kjzTick + 10; call kjzLog }; time > kjzT0 + 30 }
triScreenshot "z01_alone"
if (true) then { kjzPhase = "revealed"; kjzG reveal kjtDed; kjzG2 reveal kjtDed; kjzT0 = time; kjzTick = 0 }
triSimUntil { if (time > kjzT0 + kjzTick) then { kjzTick = kjzTick + 10; call kjzLog }; time > kjzT0 + 30 }
if (true) then { kjzPhase = "doFire"; (gunner kjzZ) doTarget kjtDed; (gunner kjzZ) doFire kjtDed; kjzG setCombatMode "RED"; kjzT0 = time; kjzTick = 0 }
triSimUntil { if (time > kjzT0 + kjzTick) then { kjzTick = kjzTick + 10; call kjzLog }; time > kjzT0 + 30 }
call kjzLog
triScreenshot "z02_end"
"combat_engage_zsu" call kjtVerdict
triEndTest
