// Pseudo-gangs across a save (issue #2), phase 1: one team out, its rows and
// the campaign flags in the snapshot.
triSimUntil { GM_LIB_READY }
triSimUntil { not (isNil "GM_PG_READY") }
GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
gmEsc_slowEvery = 1000000
GM_PG_CHANCE = -1
GM_PG_INTRO_T = 2
GM_PG_RETRY = 3
{deleteVehicle _x} forEach ((units group player) - [player])
pvT0 = time
triSimUntil { time > pvT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])
player allowDammage false
gmWarLevel = 4
triSimUntil { GM_PG_FIELDED == 1 }
pvG = GM_PSEUDO_GROUPS select 0
doStop (units pvG)
GM_PG_ORDERS = 1000000
pvRes = gmResistanceSide call GM_fnSideFromString
pvReal = [pvRes, gmFactionTierClass [gmResistanceSide, 4], 1, [((getPos player) select 0) + 20, (getPos player) select 1, 0]] call GM_fnSpawnGroup
doStop (units pvReal)
triSimUntil { GM_PG_ACTION >= 0 }
triAssertEq [(triSaveGame "pseudogang"), "OK"]
triEndTest
