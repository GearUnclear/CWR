// ============================================================================
//  Town posts (issue #72), phase 2 of 2: a fresh process loads the save. The
//  same 4 bodies in the same 2 groups, the guards still the guards of the same
//  post; then the town is cached out and back in and mans the same approach.
// ============================================================================

triSimUntil { GM_LIB_READY }
triAssertEq [(triLoadGame "townposts"), "OK"]
triSimFrames 5
player allowDammage false
triAssertEq [(gmGarrisonLive tpV), 4]
triAssertEq [(count (gmGarrisonGroups tpV)), 2]
triAssertEq [(count (gmGarrisonPosts tpV)), 1]
triAssertEq [(count (gmGarrisonResponders tpV)), 1]
triAssertGe [1, ([(((gmGarrisonPosts tpV) select 0) select 1), tpPost] call tpDist)]

gmGarrisonForceDespawn tpV
triAssertEq [(count (gmGarrisonPosts tpV)), 0]
triSimUntil { gmGarrisonSpawned tpV }
triAssertEq [(gmGarrisonLive tpV), 4]
triAssertGe [1, ([(((gmGarrisonPosts tpV) select 0) select 1), tpPost] call tpDist)]

triEndTest
