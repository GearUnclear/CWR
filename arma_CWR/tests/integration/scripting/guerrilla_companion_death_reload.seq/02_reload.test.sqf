// ============================================================================
//  Phase 2 (issue #106): reload both snapshots in a fresh process.
//    * cdlive - the companion was alive: the restored body is kept, no second
//      one is spawned, the roster stays alive;
//    * cddead - the body was dead but the roster still said alive:
//      campaign.sqs must leave the dead handle for companions.sqs, which marks
//      the permadeath. Before the fix the handle was nulled and the next tick
//      spawned a living replacement.
// ============================================================================

triSimUntil { GM_LIB_READY }

// ---- ordinary restore ---------------------------------------------------------
triAssertEq [(triLoadGame "cdlive"), "OK"]
triSimUntil { GM_pVer > 0 }
cdT = time
triSimUntil { time > (cdT + 12) }
triAssertEq [(format ["%1", GM_COMP_ALIVE select 0]), "true"]
triAssertEq [(format ["%1", alive (GM_COMP_OBJ select 0)]), "true"]
triAssertEq [(count (units (group player))), cdBodies]

// ---- death in the polling gap -------------------------------------------------
triAssertEq [(triLoadGame "cddead"), "OK"]
triSimUntil { GM_pVer > 0 }
// the link to the dead body came back with the save
triAssertEq [(format ["%1", isNull cdBody]), "false"]
triAssertEq [(format ["%1", alive cdBody]), "false"]
// at least two companion ticks: the death is recorded and nobody replaces her
cdT = time
triSimUntil { time > (cdT + 12) }
triAssertEq [(format ["%1", GM_COMP_ALIVE select 0]), "false"]
triAssertEq [(format ["%1", isNull (GM_COMP_OBJ select 0)]), "true"]
triAssertEq [({alive _x} count (units (group player))), 1]

triEndTest
