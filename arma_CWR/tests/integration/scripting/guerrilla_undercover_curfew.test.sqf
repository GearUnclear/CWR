// ============================================================================
//  Guerrilla Mode - the curfew as the occupier's eyes apply it (issue #35).
//  From war level 3, after dark, an unarmed man outside a town is a suspect.
//  Against a staged East observer on Abel:
//      1. war level 5 by day, and night at war level 1: no curfew;
//      2. both together: in force, the player is abroad (gmUndercoverCurfew 2)
//         and the observer suspects him without ever making him out;
//      3. in Houdan he is sheltered (1) and reads as a civilian again;
//      4. at daylight it is over (0).
//  Staging follows guerrilla_undercover_rules: BLUE observer, MOVE disabled,
//  dry open ground at [7500,5700], more than 300 m from Houdan's centre.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { gmUndercover }
triSimUntil { captive player }

// -- staging isolation: no companions, no QRF, and the war level is ours -------
GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
gmEsc_slowEvery = 999999
{deleteVehicle _x} forEach ((units group player) - [player])
cuT0 = time
triSimUntil { time > cuT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])

player allowDammage false
removeAllWeapons player

cuOut = gmZoneIndex "Outpost"
triAssertGe [cuOut, 0]
triSimUntil { gmGarrisonSpawned cuOut }

cuPos = [7500, 5700, 0]
player setPos cuPos
player setDir 270

// -- 1: each half alone is no curfew --------------------------------------------
skipTime (12 - daytime)
gmWarLevel = 5
cuT0 = time
triSimUntil { time > cuT0 + 3 }
triAssertEq [gmUndercoverCurfew, 0]
gmWarLevel = 1
skipTime (24 - daytime)
cuT0 = time
triSimUntil { time > cuT0 + 3 }
triAssertEq [gmUndercoverCurfew, 0]

// -- 2: late in the war, after dark, abroad ---------------------------------------
gmWarLevel = 5
triSimUntil { gmUndercoverCurfew == 2 }
triSimUntil { GM_ucCurfewTold } // undercover.sqs told the player
cuGrp = createGroup east
"SoldierEB" createUnit [[(cuPos select 0) - 15, cuPos select 1, 0], cuGrp, "cuObs = this", 0.5, "PRIVATE"]
triSimUntil { (count units cuGrp) >= 1 }
cuGrp setCombatMode "BLUE"
cuObs disableAI "MOVE"
cuObs stop true
cuObs setDir 90
triSimUntil { gmUndercoverStatus == 1 }
cuT0 = time
triSimUntil { time > cuT0 + 20 }
triAssertEq [gmUndercoverStatus, 1]
triAssertEq [gmUndercoverWitnesses, 0]

// -- 3: the same two men in the middle of Houdan -------------------------------
cuTown = (gmZone (gmZoneIndex "Village")) select 8
player setPos [cuTown select 0, cuTown select 1, 0]
cuObs setPos [(cuTown select 0) - 8, cuTown select 1, 0]
cuObs setDir 90
triSimUntil { gmUndercoverCurfew == 1 }
triSimUntil { gmUndercoverStatus == 0 }

// -- 4: daylight ends it, out in the open too ------------------------------------
player setPos cuPos
triSimUntil { gmUndercoverCurfew == 2 }
skipTime 12
triSimUntil { gmUndercoverCurfew == 0 }
triSimUntil { !GM_ucCurfewTold }

player allowDammage true
triEndTest
