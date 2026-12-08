// ============================================================================
//  Probe (not a gate), control for combat_engage_zsu: does a stock ZSU engage
//  ordinary GROUND targets (West riflemen and an M113) on its own? No kaiju.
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
east setFriend [west, 0]
west setFriend [east, 0]
kjzW = west call kjtGroup
kjzW2 = west call kjtGroup
kjzG = east call kjtGroup
if (true) then { kjzI = 0; { _x createUnit [[4790 + 4 * kjzI, 11260, 0], kjzW, "this allowDammage false; this disableAI ""MOVE""", 0.5, "PRIVATE"]; kjzI = kjzI + 1 } forEach ["SoldierWB", "SoldierWB", "SoldierWB"] }
kjzM = ["M113", [4830, 11260], 0, kjzW2, "SoldierWCrew", ["driver", "gunner"]] call kjtVehicle
kjzZ = ["ZSU", [4800, 11500], 180, kjzG, "SoldierECrew", ["driver", "gunner", "commander"]] call kjtVehicle
triSimFrames 20
call kjtMount
triSimFrames 30
if (true) then { kjzM allowDammage false; { _x allowDammage false } forEach (crew kjzM); { _x disableAI "MOVE" } forEach (crew kjzM) }
logInfo format ["KJC zsu %1 crew %2 weapons %3 mags %4 m113 %5 crew %6 west men %7", typeOf kjzZ, crew kjzZ, weapons kjzZ, magazines kjzZ, typeOf kjzM, crew kjzM, units kjzW]
kjzLog = { logInfo format ["KJC %1 t+%2: rounds %3 rows %4 | zsu knows men %5 m113 %6", kjzPhase, time - kjzT0, kjtShotCount, kjtShots, kjzG knowsAbout (leader kjzW), kjzG knowsAbout kjzM] }
if (true) then { kjzPhase = "alone"; kjtShotCount = 0; kjtShots = []; kjzT0 = time; kjzTick = 0 }
triSimUntil { if (time > kjzT0 + kjzTick) then { kjzTick = kjzTick + 10; call kjzLog }; time > kjzT0 + 40 }
if (true) then { kjzPhase = "revealed"; kjzG reveal kjzM; kjzG reveal (leader kjzW); kjzT0 = time; kjzTick = 0 }
triSimUntil { if (time > kjzT0 + kjzTick) then { kjzTick = kjzTick + 10; call kjzLog }; time > kjzT0 + 30 }
call kjzLog
triScreenshot "c01_end"
"combat_engage_zsuctl" call kjtVerdict
triEndTest
