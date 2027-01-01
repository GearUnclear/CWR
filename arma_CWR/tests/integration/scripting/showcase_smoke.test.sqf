// ============================================================================
//  Showcase.Abel smoke (issue #9, v2): the chapter-based showcase mission
//  boots and every chapter actually drives - and self-verifies - the system
//  it narrates.
//
//  The overlay's SC_QUEUE is driven directly (the exact seam the action menu
//  and the DEMO ALL reel write) with SC_AUTO=true for short narration beats.
//  Per chapter, the test waits on the SC_LASTDONE handshake, asserts the
//  runner's ledger row is PASS, and re-asserts the system-level postcondition
//  independently (treasury delta, unlock set, rank, ownership flip...).
//
//  EVERY MANIFEST ROW RUNS. The sections below are keyed by chapter id, not by
//  row number. A row with no section of its own (a newly added chapter) is
//  still queued, in manifest order, and its ledger row must read PASS like the
//  rest. Add a section only when a chapter has a postcondition worth checking
//  from outside.
//
//  ORDER IS THE MANIFEST/REEL ORDER and it is load-bearing (README.md):
//  alert runs against the live garrison BEFORE capture wipes it; the
//  alert chapter's own epilogue calms the zone (force-despawn kills the
//  perception sources -> GREEN -> qrf.sqs deletes the QRF) so capture can
//  pass its military-clear check.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { alive player }
triSimUntil { !(isNil "SC_READY") }

// menu mounted off the manifest: one action per chapter, non-negative ids
triAssertEq [count SC_ACTS, count SC_CH_IDS]
triAssertGe [SC_ACT_ALL, 0]
triAssertEq [count SC_CH_TITLES, count SC_CH_IDS]
triAssertEq [count SC_RES, count SC_CH_IDS]

// harness mode: short beats
SC_AUTO = true

// ---- manifest driver -------------------------------------------------------
//   scNext             first manifest row not queued yet
//   scRow id           the manifest row of a chapter id, -1 if there is none
//   scIdle             the last queued chapter has reported (SC_LASTDONE)
//   scRun              queue the next row
//   scUpTo row         polled: runs the rows before this one that have no
//                      section, one at a time; true once the row is next
//   scResult id        the ledger entry of a chapter id
//   scNotPassed        "id=result" for every row that is not PASS, "" if none
scNext = 0
scRow = {scRowId = _this; scRowAt = -1; scRowI = 0; while {scRowI < (count SC_CH_IDS)} do {if ((SC_CH_IDS select scRowI) == scRowId) then {scRowAt = scRowI}; scRowI = scRowI + 1}; scRowAt}
scIdle = {SC_LASTDONE == (scNext - 1)}
scRun = {SC_QUEUE = SC_QUEUE + [scNext]; scNext = scNext + 1}
scUpTo = {scTo = _this; if (([] call scIdle) and (scNext < scTo)) then {[] call scRun}; ([] call scIdle) and (scNext == scTo)}
scResult = {SC_RES select (_this call scRow)}
scNotPassed = {scBad = ""; scBadI = 0; while {scBadI < (count SC_CH_IDS)} do {if ((SC_RES select scBadI) != "PASS") then {scBad = scBad + (format ["%1=%2 ", SC_CH_IDS select scBadI, SC_RES select scBadI])}; scBadI = scBadI + 1}; scBad}

// --- tour: zones resolved, teleports verified, group parked at the Camp ----
triSimUntil { ("tour" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["tour" call scResult, "PASS"]
triAssertLe [((getPos player) distance ((gmZone SC_CAMP) select GM_Z_POS)), 120]

// --- economy: the +500 R grant lands (HR clamps at the manpower cap) -------
triSimUntil { ("economy" call scRow) call scUpTo }
scR0 = gmResources
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["economy" call scResult, "PASS"]
triAssertEq [gmResources, scR0 + 500]
triAssertGe [gmManpower, 7]

// --- recruit: a fighter joins through the Camp menu's own request queue ----
triSimUntil { ("recruit" call scRow) call scUpTo }
scN0 = count units (group player)
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["recruit" call scResult, "PASS"]
triAssertGe [count units (group player), scN0 + 1]

// --- loot: organic corpse tally + a full unlock threshold of the rifle -----
triSimUntil { ("loot" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["loot" call scResult, "PASS"]
scLW = gmFactionValue [gmResistanceSide, "lootRiflemanWeapon"]
triAssert [scLW in GM_GEAR_UNLOCKED]

// --- companions: the XP bump crosses a threshold on the manager's tick -----
triSimUntil { ("companions" call scRow) call scUpTo }
scRk0 = GM_COMP_RANK select 0
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["companions" call scResult, "PASS"]
triAssert [(GM_COMP_RANK select 0) != scRk0]

// --- garrison: live -> banked -> live round-trip through the cache ---------
triSimUntil { ("garrison" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["garrison" call scResult, "PASS"]
triSimUntil { gmGarrisonSpawned SC_OUT }

// --- alert: cover break -> YELLOW -> RED -> QRF -> disengage.
//     NEW lifecycle: the break is per-observer now - gmUndercover and the
//     captive baseline PERSIST through it (unseen groups still read the
//     player as a civilian); only the witnesses' native memory changes. ----
triSimUntil { ("alert" call scRow) call scUpTo }
triAssert [gmUndercover]
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["alert" call scResult, "PASS"]
triAssert [gmUndercover]
triAssert [captive player]

// --- capture: garrison wiped in-zone -> native ownership flip --------------
triSimUntil { ("capture" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["capture" call scResult, "PASS"]
triAssertEq [((gmZone SC_OUT) select GM_Z_OWNER), gmResistanceSide]

// --- escalation: the forced War Level is overwritten by the ladder ---------
triSimUntil { ("escalation" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["escalation" call scResult, "PASS"]
triAssertLe [gmWarLevel, 2]

// --- persistence: the Save action's own dispatch path saves ----------------
triSimUntil { ("persistence" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["persistence" call scResult, "PASS"]

// --- status: the report renders and the ledger holds no FAIL rows ----------
triSimUntil { ("status" call scRow) call scUpTo }
[] call scRun
triSimUntil { [] call scIdle }
triAssertEq ["status" call scResult, "PASS"]
triAssert [!("FAIL" in SC_RES)]

// --- every other row: chapters added after the ones above. They share one
//     assert_timeout. --------------------------------------------------------
triSimUntil { (count SC_CH_IDS) call scUpTo }

// --- the whole ledger: no row left at "-", none FAIL or SKIP ---------------
triAssertEq [[] call scNotPassed, ""]

triEndTest
