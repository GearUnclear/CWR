// Pseudo-gangs across a save (issue #2), phase 2, a fresh process: the team is
// still the same occupier team, still quiet; the HQ warning is not repeated,
// no second team is owed, and the challenge still works.
triSimUntil { not (isNil "GM_PG_READY") }
triAssertEq [GM_PG_FIELDED, 0]
triAssertEq [(triLoadGame "pseudogang"), "OK"]
triSimFrames 3
triAssertEq [(format ["%1", GM_PG_INTRO_DONE]), "true"]
triAssertEq [(format ["%1", GM_PG_DUE]), "false"]
triAssertEq [GM_PG_FIELDED, 1]
pvT0 = time
triSimUntil { time > pvT0 + 8 }
triAssertEq [(format ["%1", GM_PG_REMOUNT]), "false"]
triAssertEq [(count GM_PSEUDO_GROUPS), 1]
triAssertEq [(count GM_PG_STR), 1]
triAssertEq [(count (units (GM_PSEUDO_GROUPS select 0))), 5]
triAssertEq [(format ["%1", side (leader (GM_PSEUDO_GROUPS select 0))]), gmOccupierSide]
triAssertEq [(format ["%1", GM_PG_LOUD select 0]), "false"]
triAssertEq [GM_PG_FIELDED, 1]
triSimUntil { GM_PG_ACTION >= 0 }
GM_PG_ASK = true
triSimUntil { not GM_PG_ASK }
triAssertEq [(format ["%1", GM_PG_LASTREAL]), "true"]
triEndTest
