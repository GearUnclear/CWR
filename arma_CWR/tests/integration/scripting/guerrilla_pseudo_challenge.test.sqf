// ============================================================================
//  Pseudo-gangs, CHALLENGE and BLAME (issue #2, pseudogang.sqs).  Boots the
//  SHIPPED Guerrilla.Abel template on the full Remaster:
//    c1  a real resistance patrol answers with the day's countersign;
//    c2  a false one, roll forced low, answers with another word and opens up
//        when the grace runs out;
//    c3  a false one, roll forced high, gives no answer and opens up at once;
//    c4  a companion who has made a false patrol out says so, once;
//    c5  a civilian killed by a false patrol costs the PLAYER support, with no
//        resentment against the occupier.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { not (isNil "GM_PG_READY") }
triSimUntil { not (isNil "GM_CIV_READY") }

GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
GM_SHK_CHANCE = -100
gmEsc_slowEvery = 1000000
GM_PG_CHANCE = -1
GM_PG_INTRO_T = 2
GM_PG_RETRY = 3
GM_PG_ORDERS = 1000000
{deleteVehicle _x} forEach ((units group player) - [player])
pcT0 = time
triSimUntil { time > pcT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])
player allowDammage false
removeAllWeapons player
gmWarLevel = 4

// the first team comes by the normal path, then stands 120 m away
triSimUntil { GM_PG_FIELDED == 1 }
pcG = GM_PSEUDO_GROUPS select 0
doStop (units pcG)

// ---- c1: the real thing -------------------------------------------------------
pcRes = gmResistanceSide call GM_fnSideFromString
pcP = getPos player
pcReal = [pcRes, gmFactionTierClass [gmResistanceSide, 4], 2, [(pcP select 0) + 25, pcP select 1, 0]] call GM_fnSpawnGroup
doStop (units pcReal)
triSimUntil { GM_PG_ACTION >= 0 }
GM_PG_ASK = true
triSimUntil { not GM_PG_ASK }
triAssertEq [(format ["%1", GM_PG_LASTREAL]), "true"]
triAssertEq [GM_PG_LASTSIGN, (GM_PG_COUNTERS select (gmDayCount mod (count GM_PG_SIGNS)))]
{deleteVehicle _x} forEach (units pcReal)

// ---- c2: a wrong word, then the shooting --------------------------------------
{_x setPos [(pcP select 0) + 100, pcP select 1, 0]} forEach (units pcG)
GM_PG_ASKROLL = 0
pcT0 = time
triSimUntil { time > pcT0 + 3 }
GM_PG_ASK = true
triSimUntil { not GM_PG_ASK }
triAssertEq [(format ["%1", GM_PG_LASTREAL]), "false"]
triAssertEq [(format ["%1", GM_PG_LASTSIGN in GM_PG_COUNTERS]), "true"]
triAssertEq [(format ["%1", GM_PG_LASTSIGN == (GM_PG_COUNTERS select (gmDayCount mod (count GM_PG_SIGNS)))]), "false"]
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]
triSimUntil { GM_PG_LOUD select 0 }

// ---- c3: no answer ------------------------------------------------------------
{deleteVehicle _x} forEach (units pcG)
triSimUntil { (count GM_PSEUDO_GROUPS) == 0 }
GM_PG_DUE = true
GM_PG_NEXT = 0
triSimUntil { GM_PG_FIELDED == 2 }
pcG = GM_PSEUDO_GROUPS select 0
doStop (units pcG)
{_x setPos [(pcP select 0) + 100, pcP select 1, 0]} forEach (units pcG)
GM_PG_ASKROLL = 1
gmUndercoverForget
gmUndercover = true
player setCaptive true
pcT0 = time
triSimUntil { time > pcT0 + 3 }
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]
GM_PG_ASK = true
triSimUntil { not GM_PG_ASK }
triAssertEq [GM_PG_LASTSIGN, ""]
triSimUntil { GM_PG_LOUD select 0 }

// ---- c4: the tell ---------------------------------------------------------------
{deleteVehicle _x} forEach (units pcG)
triSimUntil { (count GM_PSEUDO_GROUPS) == 0 }
gmUndercoverForget
gmUndercover = true
player setCaptive true
GM_PG_DUE = true
GM_PG_NEXT = 0
triSimUntil { GM_PG_FIELDED == 3 }
pcG = GM_PSEUDO_GROUPS select 0
doStop (units pcG)
(gmFactionTierClass [gmResistanceSide, 4]) createUnit [pcP, group player, "", 1, "SERGEANT"]
pcMate = ((units group player) - [player]) select 0
pcMate allowDammage false
removeAllWeapons pcMate
triAssertEq [(format ["%1", GM_PG_TOLD select 0]), "false"]
// outside the 80 m they open up at, so he speaks before they shoot.  The
// Camp has sheds and trees round it: try another bearing every 8 s until he
// has a clear look
pcB = -30
pcNext = 0
triSimUntil { if (time > pcNext) then {pcB = pcB + 30; pcNext = time + 8; {_x setPos [(pcP select 0) + 95 * (sin pcB), (pcP select 1) + 95 * (cos pcB), 0]} forEach (units pcG)}; pcMate setDir pcB; GM_PG_TOLD select 0 }
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]

// ---- c5: the blame --------------------------------------------------------------
deleteVehicle pcMate
pcV = gmZoneIndex "Village"
triAssertGe [pcV, 0]
gmZoneSet [pcV, "support", 50]
pcSup = (gmZone pcV) select 4
pcRows = count GM_RESENT_ZONES
gmCivKilled = gmCivKilled + [[objNull, (units pcG) select 0, (gmZone pcV) select 8, pcV]]
triSimUntil { (count gmCivKilled) == 0 }
triSimFrames 5
triAssertGe [(pcSup - 5), ((gmZone pcV) select 4)]
triAssertEq [(count GM_RESENT_ZONES), pcRows]

triEndTest
