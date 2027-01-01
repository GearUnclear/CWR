// ============================================================================
//  Phase 1 (issue #106): kill the companion and save BEFORE companions.sqs
//  polls the death. The manager ticks every GM_COMP_TICK (5 s); a survival-XP
//  step marks a tick that has just run, so the kill and the save below land
//  well inside the gap before the next one. The roster must still say alive
//  when the snapshot is written - that is the state phase 2 reloads.
//  A second save, taken while she lives, covers the ordinary restore.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
// the post-load reconciliation overwrites this: phase 2 waits for it to rise
GM_pVer = 0
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triAssertEq [(format ["%1", alive (GM_COMP_OBJ select 0)]), "true"]
cdBodies = count (units (group player))
triAssertEq [(triSaveGame "cdlive"), "OK"]

// -- just after a manager tick -------------------------------------------------
cdXp = GM_COMP_XP select 0
triSimUntil { (GM_COMP_XP select 0) > cdXp }

// -- dead body, roster not told yet ---------------------------------------------
cdBody = GM_COMP_OBJ select 0
cdBody setDammage 1
triSimUntil { not (alive cdBody) }
triAssertEq [(format ["%1", GM_COMP_ALIVE select 0]), "true"]
triAssertEq [(format ["%1", isNull (GM_COMP_OBJ select 0)]), "false"]
triAssertEq [(triSaveGame "cddead"), "OK"]
// still untold after the write: the snapshot caught the gap
triAssertEq [(format ["%1", GM_COMP_ALIVE select 0]), "true"]

triEndTest
