// ============================================================================
//  Guerrilla Mode - the vanilla civilian-class disguise ladder, live
//  (issue #25 M3.3: "the missing fire-exposure integration test").
//
//  A SoldierGFakeC (": Civilian", side=2, accuracy=2 - BIS's own
//  plainclothes fighter) createUnit'd into a GUER-side group exercises the
//  UNMODIFIED side-resolve ladder (Target.cpp; the undercover layer is
//  player-only and never applies to an AI subject). Three claims, each
//  load-bearing for the whole outfit/disguise axis:
//
//    1. DISTANCE DISGUISE: at ~150 m a revealed record reads side CIV -
//       GetType at low accuracy walks up to the Civilian parent and
//       GetTargetSide below sideAccuracy 1.5 returns that coarse type's
//       side (VehicleAIDiag.cpp GetType/GetTargetSide).
//    2. FIRE EXPOSURE (the free vanilla break): an observer group still
//       reading CIV at range flips to resistance the moment the disguised
//       fighter fires on it - the fired-at branch raises side knowledge to
//       the observer's knowledge of what was shot at, and an observer's
//       record of ITSELF is pinned at accuracy 4 (Target.cpp fired-at
//       branch + TargetSeesItself). Asserted as "stays resistance over a
//       settle window", not literal permanence - FadingSideAccuracy decays
//       over minutes once observation stops.
//    3. CLOSE-RANGE ID: once the observer's sideAccuracy crosses 1.5
//       (clear LOS, short range) the record resolves the true instance
//       side - resistance.
//
//  Isolation (issue #141). Two other paths can turn a distant record GUER
//  without the fired-at branch, and the fire phase must not pass on them:
//    - every ordinary EAST group reports its targets to the one EAST center,
//      and every group copies a better side back from it about every 10 s.
//      So no observer may identify the shooter before or during the fire
//      phase: that phase has ONE observer, it runs before the close-range
//      phase, and the close-range phase uses its own fighter and observer.
//    - a bullet that lands on or beside the observer reveals the shooter's
//      side at accuracy 1.5 (EntityAI::HitBy, Landscape::Disclose). The
//      fired-at branch gives 4, so the fire phase asks for 3 or more.
//
//  Staging follows guerrilla_undercover_rules: probe-verified dry ground at
//  [7500,5700], BLUE + disableAI MOVE + stop for every staged unit, the
//  companion roster retired and the QRF director parked. The player (captive
//  via undercover.sqs) is damage-shielded and irrelevant to every record
//  under test.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { gmUndercover }
triSimUntil { captive player }

// -- staging isolation (rationale in guerrilla_undercover_rules): no Petra,
//    no QRF convoys; sweep twice bracketing the companion spawn race --------
GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
{deleteVehicle _x} forEach ((units group player) - [player])
fkT0 = time
triSimUntil { time > fkT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])

player allowDammage false

// -- the native garrison spawn guarantees the EAST center exists -------------
fkOut = gmZoneIndex "Outpost"
triAssertGe [fkOut, 0]
triSimUntil { gmGarrisonSpawned fkOut }

// -- stage: the disguised shooter on the dry corridor, player parked well
//    EAST behind it and out of every line of fire ----------------------------
fkPos = [7500, 5700, 0]
player setPos [(fkPos select 0) + 120, fkPos select 1, 0]

fkGrp = createGroup resistance
"SoldierGFakeC" createUnit [fkPos, fkGrp, "fkFake = this", 0.5, "PRIVATE"]
triSimUntil { (count units fkGrp) >= 1 }
triAssertEq [(typeOf fkFake), "SoldierGFakeC"]
// the instance fights as resistance regardless of what observers read
triAssertEq [(format ["%1", side fkFake]), "GUER"]
fkFake allowDammage false
fkShots = 0
fkFake addEventHandler ["fired", {fkShots = fkShots + 1}]
// hold fire and hold position until phase 2 explicitly unleashes it
fkGrp setCombatMode "BLUE"
fkFake disableAI "MOVE"
fkFake stop true
fkFake setDir 270

// -- a second disguised fighter in its own group, 30 m north. It never fires:
//    it is the control for phase 2 and the subject of phase 3 ----------------
fkGrpQ = createGroup resistance
"SoldierGFakeC" createUnit [[fkPos select 0, (fkPos select 1) + 30, 0], fkGrpQ, "fkQuiet = this", 0.5, "PRIVATE"]
triSimUntil { (count units fkGrpQ) >= 1 }
triAssertEq [(format ["%1", side fkQuiet]), "GUER"]
fkQuiet allowDammage false
fkGrpQ setCombatMode "BLUE"
fkQuiet disableAI "MOVE"
fkQuiet stop true
fkQuiet setDir 270

// -- observer B (phases 1-2): 150 m west, facing the fighters; BLUE + stopped
//    (belt and suspenders per the rules test: disableAI MOVE alone does not
//    stop danger-mode bounding). The only staged EAST unit until phase 3 -----
fkGrpB = createGroup east
"SoldierEB" createUnit [[(fkPos select 0) - 150, fkPos select 1, 0], fkGrpB, "fkObsB = this", 0.5, "PRIVATE"]
triSimUntil { (count units fkGrpB) >= 1 }
fkGrpB setCombatMode "BLUE"
fkObsB disableAI "MOVE"
fkObsB stop true
fkObsB setDir 90
fkObsB allowDammage false

// -- knownTargets probe: side string of grp's record of tgt, "NONE" if no
//    known record ([grp, tgt] call fkSideOf) ---------------------------------
fkSideOf = {fkKT = knownTargets (_this select 0); fkTgt = _this select 1; fkR = "NONE"; fkI = 0; while {fkI < (count fkKT)} do {fkE = fkKT select fkI; if ((fkE select 0) == fkTgt) then {fkR = format ["%1", fkE select 1]}; fkI = fkI + 1}; fkR}

// ---- phase 1: DISTANCE DISGUISE --------------------------------------------
// seed both records (reveal = accuracy 1 / sideAccuracy 1: known, not
// identified - GetTargetSide(1) walks the coarse type to the Civilian
// parent), then hold a window: B keeps reading both as CIV at 150 m
fkGrpB reveal fkFake
fkGrpB reveal fkQuiet
triSimUntil { ([fkGrpB, fkFake] call fkSideOf) == "CIV" }
triSimUntil { ([fkGrpB, fkQuiet] call fkSideOf) == "CIV" }
fkT0 = time
triSimUntil { time > fkT0 + 30 }
triAssertEq [([fkGrpB, fkFake] call fkSideOf), "CIV"]
triAssertEq [([fkGrpB, fkQuiet] call fkSideOf), "CIV"]
// identification confidence stayed under the 1.35 suspicion band at range
triAssertLt [(fkObsB knowsAbout fkFake), 1.35]
triAssertLt [(fkObsB knowsAbout fkQuiet), 1.35]

// ---- phase 2: FIRE EXPOSURE ------------------------------------------------
// the disguised shooter opens fire ON observer B. B's record of itself is
// pinned at accuracy 4, so the fired-at branch raises B's side knowledge of
// the shooter to 4 -> the record flips to the real side without B ever
// closing the distance.
triAssertEq [fkShots, 0]
// both stand: combat mode drops them prone, the line of sight goes, and the
// shooter then never fires. MOVE stays off so the shot comes from 150 m
fkFake setUnitPos "UP"
fkObsB setUnitPos "UP"
fkGrp reveal fkObsB
fkGrp setCombatMode "RED"
fkFake stop false
fkFake doTarget fkObsB
fkFake doFire fkObsB
triSimUntil { fkShots > 0 }
// 3 or more comes only from the fired-at branch: a hit or near miss gives
// 1.5, and nobody in the EAST center has identified this fighter
triSimUntil { (fkObsB knowsAbout fkFake) >= 3 }
triAssertEq [([fkGrpB, fkFake] call fkSideOf), "GUER"]
triAssertGt [(fkObsB distance fkFake), 100]

// the exposure holds across a settle window while the engagement stands
fkT0 = time
triSimUntil { time > fkT0 + 20 }
triAssertEq [([fkGrpB, fkFake] call fkSideOf), "GUER"]
// control: the fighter that held fire beside the shooter is still a civilian
triAssertEq [([fkGrpB, fkQuiet] call fkSideOf), "CIV"]
triAssertLt [(fkObsB knowsAbout fkQuiet), 1.35]

// ---- phase 3: CLOSE-RANGE ID -----------------------------------------------
// the shooter is done; a new observer A reads the quiet fighter as CIV at
// 150 m, then moves inside conversational range: sideAccuracy builds past
// 1.5 and the record resolves the true instance side
deleteVehicle fkFake
fkGrpA = createGroup east
"SoldierEB" createUnit [[(fkPos select 0) - 150, (fkPos select 1) + 30, 0], fkGrpA, "fkObsA = this", 0.5, "PRIVATE"]
triSimUntil { (count units fkGrpA) >= 1 }
fkGrpA setCombatMode "BLUE"
fkObsA disableAI "MOVE"
fkObsA stop true
fkObsA setDir 90
fkObsA allowDammage false
fkObsA setUnitPos "UP"
fkQuiet setUnitPos "UP"
fkGrpA reveal fkQuiet
triSimUntil { ([fkGrpA, fkQuiet] call fkSideOf) == "CIV" }
fkObsA setPos [(fkPos select 0) - 15, (fkPos select 1) + 30, 0]
fkObsA setDir 90
triSimUntil { (fkObsA knowsAbout fkQuiet) >= 1.5 }
triSimUntil { ([fkGrpA, fkQuiet] call fkSideOf) == "GUER" }

player allowDammage true
triEndTest
