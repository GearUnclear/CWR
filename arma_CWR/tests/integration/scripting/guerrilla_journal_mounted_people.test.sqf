// ============================================================================
//  Issue #180: boarding a vehicle must not remove people from the journal.
//    The roster (GM_ROSTER) and the "N under arms" count are gathered from the
//    player's group and the other resistance groups. AIUnit::IsUnit() is true
//    for only one person per vehicle (its commanding unit), so a gather that
//    filters on it loses cargo passengers and the rest of the crew.
//    Staged: a squad of five in a truck (driver + four in cargo), a crew of
//    three in a tank (driver, gunner, commander), and the player riding as
//    cargo in a truck driven by one of two fighters in the player's own group.
//    The same roster is read on foot and again after everybody has boarded.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
jmRes = gmResistanceSide call GM_fnSideFromString

triAssertEq [(triOpenMap), "OK"]
triSendKey 16
triSimFrames 10

// walks the roster and its continuation pages (GM_ROSTER_2 ...); a probe that
// misses a page answers the sentinel page GM_MAN_SAVE
jmReadChain = {triBriefingSwitch _this; jmAll = triControlText 56; jmN = 2; jmMore = true; while {jmMore and (jmN < 20)} do {triBriefingSwitch "GM_MAN_SAVE"; jmMore = (triBriefingSwitch format ["%1_%2", _this, jmN]) == format ["%1_%2", _this, jmN]; if (jmMore) then {jmAll = jmAll + " " + (triControlText 56)}; jmN = jmN + 1}; jmAll}

// nothing the mission spawns by itself may look like the staged squads
jmRoster = "GM_ROSTER" call jmReadChain
triAssertExcludes [jmRoster, "x5"]
triAssertExcludes [jmRoster, "x3"]

// -- stage everybody on foot ---------------------------------------------------
jmX = getPos player select 0
jmY = getPos player select 1
jmTruck = "TruckV3SG" createVehicle [jmX - 40, jmY + 40, 0]
jmTank = "T55G" createVehicle [jmX - 70, jmY + 40, 0]
jmRide = "TruckV3SG" createVehicle [jmX - 40, jmY + 70, 0]
jmSquad = [jmRes, "SoldierGB", 5, [jmX - 40, jmY + 30, 0]] call GM_fnSpawnGroup
jmCrew = [jmRes, "SoldierGB", 3, [jmX - 70, jmY + 30, 0]] call GM_fnSpawnGroup
"SoldierGB" createUnit [[jmX - 5, jmY + 5, 0], group player, "jmOne = this", 0.5, "PRIVATE"]
"SoldierGB" createUnit [[jmX - 8, jmY + 5, 0], group player, "jmTwo = this", 0.5, "PRIVATE"]
{_x allowDammage false} forEach ((units jmSquad) + (units jmCrew) + [jmOne, jmTwo])
triAssertEq [(count units jmSquad), 5]
triAssertEq [(count units jmCrew), 3]
triAssertEq [(count units player), 3]

gmJournalNote ["everybody on foot", "Camp", "good"]
triSimFrames 10
jmOnFoot = "GM_ROSTER" call jmReadChain
triAssertIncludes [jmOnFoot, "x5"]
triAssertIncludes [jmOnFoot, "x3"]
triAssertIncludes [jmOnFoot, "You"]
triAssertIncludes [jmOnFoot, name jmOne]
triAssertIncludes [jmOnFoot, name jmTwo]

// -- everybody boards ------------------------------------------------------------
((units jmSquad) select 0) moveInDriver jmTruck
((units jmSquad) select 1) moveInCargo jmTruck
((units jmSquad) select 2) moveInCargo jmTruck
((units jmSquad) select 3) moveInCargo jmTruck
((units jmSquad) select 4) moveInCargo jmTruck
((units jmCrew) select 0) moveInCommander jmTank
((units jmCrew) select 1) moveInGunner jmTank
((units jmCrew) select 2) moveInDriver jmTank
jmOne moveInDriver jmRide
jmTwo moveInCargo jmRide
player moveInCargo jmRide
triSimFrames 5
triAssertEq [({vehicle _x == jmTruck} count units jmSquad), 5]
triAssertEq [({vehicle _x == jmTank} count units jmCrew), 3]
triAssertEq [({vehicle _x == jmRide} count units player), 3]

// the same people, counted from their seats
gmJournalNote ["everybody mounted", "Camp", "good"]
triSimFrames 10
jmMounted = "GM_ROSTER" call jmReadChain
triAssertIncludes [jmMounted, "x5"]
triAssertIncludes [jmMounted, "x3"]
triAssertIncludes [jmMounted, "You"]
triAssertIncludes [jmMounted, name jmOne]
triAssertIncludes [jmMounted, name jmTwo]

triEndTest
