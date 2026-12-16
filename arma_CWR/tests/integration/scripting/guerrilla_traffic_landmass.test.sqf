// ============================================================================
//  Traffic never sends a vehicle across the sea (issue #157).
//  Boots the shipped Guerrilla.Abel.  The Southeast Compound stands on an
//  island of its own, 800 m of sea east of Le Port, so it shares no landmass
//  with any other occupier zone: a patrol or convoy pinned to it has nowhere
//  to go and is not created.  The Harbour, 1.3 km west on the main island,
//  still starts patrols, and none of them is bound for the Compound.
//  gmTrafficForceSpawn skips the odds and the perception gate, not the route
//  pick.  The loop asserts nothing itself: it builds a diagnostic string.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
tlCmp = gmZoneIndex "Southeast Compound"
tlPort = gmZoneIndex "Le Port Harbour"
triAssertGe [tlCmp, 0]
triAssertGe [tlPort, 0]
triAssertEq [(gmZone tlCmp) select 2, gmOccupierSide]
triAssertEq [(gmZone tlPort) select 2, gmOccupierSide]

// ---- the mainland base still starts patrols, never towards the Compound ----
// (first: this is the proof that a spawn can work at all in this setup)
tlPos = (gmZone tlPort) select 8
player setPos [(tlPos select 0) - 450, tlPos select 1, 0]
triSimFrames 5
tlMade = 0
tlBad = ""
tlI = 0
while {tlI < 12} do {tlCar = gmTrafficForceSpawn ["patrol", tlPort]; if (not (isNull tlCar)) then {tlMade = tlMade + 1; if (((gmTrafficInfo tlCar) select 2) == tlCmp) then {tlBad = tlBad + format ["[try %1 to the Compound]", tlI]}}; tlI = tlI + 1}
triAssertGe [tlMade, 1]
triAssertEq [tlBad, ""]

// ---- the Compound starts nothing --------------------------------------------
tlPos = (gmZone tlCmp) select 8
player setPos [(tlPos select 0) + 100, (tlPos select 1) + 400, 0]
triSimFrames 5
tlCar = gmTrafficForceSpawn ["patrol", tlCmp]
triAssertEq [(format ["%1", isNull tlCar]), "true"]
tlCar = gmTrafficForceSpawn ["convoy", tlCmp]
triAssertEq [(format ["%1", isNull tlCar]), "true"]

triEndTest
