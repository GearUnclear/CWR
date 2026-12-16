// ============================================================================
//  Guerrilla Legends: a companion's death is filed where he fell (issue #188).
//    The registry's roster digest says nothing about movement. With the XP
//    heartbeat stopped, crossing into another zone changes nothing it hashes,
//    so a cached place that only refreshes on a changed digest stays at the
//    zone he left, and his death entry names that one.
//    He makes the move in a vehicle: a passenger's own transform stays where
//    he boarded, so this also pins that the vehicle's position is what counts.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triSimUntil { (gmLegendId 0) != "" }

// no XP heartbeat, so nothing in the digest moves from here on
GM_COMP_XP_SURV = 0
GM_COMP_XP_KILL = 0

gmDpBody = GM_COMP_OBJ select 0
triSimUntil { ((gmLegendInfo 0) select 4) == "Camp" }
// let the last heartbeat that was already under way reach the registry
triSimFrames 600
triAssertEq [((gmLegendInfo 0) select 4), "Camp"]

gmDpJeep = "Jeep" createVehicle [7117, 6069, 0]
triAssert [not (isNull gmDpJeep)]
gmDpBody moveInCargo gmDpJeep
triSimUntil { (vehicle gmDpBody) == gmDpJeep }
gmDpXp = GM_COMP_XP select 0
triSimUntil { ((gmLegendInfo 0) select 4) == "Village" }
triAssertEq [(GM_COMP_XP select 0), gmDpXp]

gmDpBody setDammage 1
triSimUntil { not ((gmLegendInfo 0) select 5) }
gmDpId = gmLegendId 0
gmDpLines = 0
gmDpText = ""
gmDpZone = ""
gmDpI = 0
while {gmDpI < gmJournalCount} do {gmDpE = gmJournalEntry gmDpI; if (((gmJournalEntryChar gmDpI) == gmDpId) and ((gmDpE select 3) == 3)) then {gmDpLines = gmDpLines + 1; gmDpText = gmDpE select 1; gmDpZone = gmDpE select 2}; gmDpI = gmDpI + 1}
triAssertEq [gmDpLines, 1]
triAssertIncludes [gmDpText, "fell near Village"]
triAssertEq [gmDpZone, "Village"]
triEndTest
