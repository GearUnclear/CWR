// ============================================================================
//  Phase 2 of the RELEASED-REMAINS save/reload (issue #55).
//    Fresh launch, load phase 1's save.  The corpse and its group come back
//    without a hull; the released row must come back with them and let the
//    first simulated pass delete the body and hand the group slot back.  A
//    row pruned for its missing hull leaks both for the rest of the campaign.
// ============================================================================

triSimUntil { GM_LIB_READY }

// start right after a traffic pass, so the reads below come before the next
gsP0 = gmTrafficDiag select 12
triSimUntil { (gmTrafficDiag select 12) > gsP0 }

triAssertEq [(triLoadGame "trorphan"), "OK"]
triSimFrames 1

// -- the remains came back, and so did the row that cleans them up --------------
triAssertEq [(format ["%1", isNull gsCar]), "true"]
triAssertEq [(format ["%1", isNull gsDrv]), "false"]
triAssertEq [(format ["%1", isNull gsGrp]), "false"]
triAssertEq [gmTrafficDiag select 4, 1]

// -- the sweep: corpse deleted, group slot returned, row gone -------------------
triSimUntil { isNull gsDrv }
triSimUntil { isNull gsGrp }
triSimUntil { (gmTrafficDiag select 4) == 0 }

triEndTest
