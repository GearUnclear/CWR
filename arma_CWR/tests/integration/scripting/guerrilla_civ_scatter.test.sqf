// ============================================================================
//  Guerrilla Mode civilian layer - town-panic scatter reaches every civilian
//  (issue #122).
//    The scatter phase used to doMove only the LEADER of each civ group, so
//    the rest of an intact group never took part in the town-wide scatter.
//    Proven on full CWA data (Abel):
//      1. the Village is fully populated (GM_CIV_PER_TOWN groups);
//      2. the wander pass is parked and every civilian is doStop'ed, so only
//         a direct doMove can get a non-leader walking again;
//      3. the town panics with nobody killed (both groups stay intact);
//      4. both non-leaders of BOTH groups leave the spot they were halted on
//         while the scatter phase is still running.
//
//  The scatter phase is stretched far past the assert timeout, so the
//  empty-phase despawn cannot end it early. Run distances are not pinned:
//  each tick re-rolls the direction, so leaving the spot is the observable.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { not (isNil "GM_CIV_READY") }
triSimUntil { not (isNil "gmCivTicks") }

gcVil = gmZoneIndex "Village"
triAssertGe [gcVil, 0]
GM_PANIC_SCATTER_T = 2000

// -- populate the Village with both of its groups -------------------------------
gcPos = (gmZone gcVil) select 8
player setPos [gcPos select 0, gcPos select 1, 0]
gcRows = { gcN = 0; { if (_x == "Village") then { gcN = gcN + 1 } } forEach GM_CIV_GROUP_ZONE; gcN }
triSimUntil { (call gcRows) >= GM_CIV_PER_TOWN }
gcGroups = []
gcI = 0
while { gcI < (count GM_CIV_GROUPS) } do { if ((GM_CIV_GROUP_ZONE select gcI) == "Village") then { gcGroups = gcGroups + [GM_CIV_GROUPS select gcI] }; gcI = gcI + 1 }

// -- park the wander pass, halt everybody -----------------------------------------
gmCvWanderAt = time + 100000
{ { doStop _x } forEach (units _x) } forEach gcGroups
gcT0 = gmCivTicks
triSimUntil { gmCivTicks > (gcT0 + 1) }

// -- the non-leaders, and where they stand -----------------------------------------
gcMen = []
{ gcL = leader _x; { if (not (_x == gcL)) then { gcMen = gcMen + [_x] } } forEach (units _x) } forEach gcGroups
triAssertEq [count gcMen, GM_CIV_PER_TOWN * (GM_CIV_GROUP_SIZE - 1)]
gcSpot = []
{ gcSpot = gcSpot + [getPos _x] } forEach gcMen

// -- panic the town, nobody hurt -----------------------------------------------------
[gcVil] call GM_fnPanicStart
triAssertEq [(["Village"] call GM_fnZonePanicPhase), 1]

// -- every non-leader gets going, in both groups ---------------------------------------
triSimUntil { ((getPos (gcMen select 0)) distance (gcSpot select 0)) > 5 }
triSimUntil { ((getPos (gcMen select 1)) distance (gcSpot select 1)) > 5 }
triSimUntil { ((getPos (gcMen select 2)) distance (gcSpot select 2)) > 5 }
triSimUntil { ((getPos (gcMen select 3)) distance (gcSpot select 3)) > 5 }
triAssertEq [(["Village"] call GM_fnZonePanicPhase), 1]

triEndTest
