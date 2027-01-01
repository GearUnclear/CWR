// ============================================================================
//  Aid supply run, issue #52: the posts, the consignments, the hand-over, the
//  cooldown, the witness risk and the two ways an aid worker's death is paid.
//  Every action goes through the real addAction dispatcher (aid_action.sqs).
// ============================================================================
triSimUntil { not (isNil "GM_AID_READY") }
triSimUntil { not (isNil "gmShkTicks") }
triSimUntil { not (isNil "gmCivTicks") }
GM_SHK_CHANCE = -100
GM_AID_BREAK = 0
GM_AID_SCENE_T = 4
// nobody else on the stage: no companion, no QRF
GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
player allowDammage false
saTowns = ["Houdan", "Dourdan", "Arudy", "Saint Louis"]
saSup = {(gmZone (gmZoneIndex _this)) select GM_Z_SUPPORT}

// -- two posts, in the two occupier-held towns, never the same one -------------
triAssertEq [count GM_AID_ZONES, 2]
triAssert ["Dourdan" in GM_AID_ZONES]
triAssert ["Arudy" in GM_AID_ZONES]
triSimUntil { (not (isNull (GM_AID_NPC select 0))) and (not (isNull (GM_AID_NPC select 1))) }
saA = GM_AID_NPC select 0
saB = GM_AID_NPC select 1
saBad = 0
{if (((getPosASL _x) select 2) < 2) then {saBad = saBad + 1}; if ((format ["%1", side _x]) != "CIV") then {saBad = saBad + 1}; if ((group _x) in GM_CIV_GROUPS) then {saBad = saBad + 1}} forEach [saA, saB]
triAssertEq [saBad, 0]
saC = (gmZone (gmZoneIndex (GM_AID_ZONES select 0))) select GM_Z_POS
triAssertGe [100, (getPos saA) distance [saC select 0, saC select 1, 0]]
// the camp stands beside him
triAssertGe [count (nearestObjects [getPos saA, ["MASH"], 30]), 1]

// -- at the post with the rifle in hand: nothing is offered ---------------------
player setPos [((getPos saA) select 0) + 2, (getPos saA) select 1, 0]
saT = gmAidTicks
triSimUntil { gmAidTicks > saT + 2 }
triAssert [gmPlayerPresence select 3]
triAssertEq [gmAidTakeLbl, ""]
// the visit put the post on the map
triAssert [GM_AID_SEEN select 0]

// -- unarmed: take to the cap; free while poor, a fee once the treasury is full --
removeAllWeapons player
triSimUntil { gmAidTakeLbl == "Take aid consignment (free)" }
saR = gmResources
[player, player, gmAidTakeAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { gmAidCarried == 1 }
triAssertEq [gmResources, saR]
gmResources = 500
triSimUntil { gmAidTakeLbl == "Take aid consignment (10 R)" }
[player, player, gmAidTakeAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { gmAidCarried == 2 }
triAssertEq [gmResources, 490]
triSimUntil { gmAidTakeLbl == "Take aid consignment (free)" }
saOld = gmAidTakeAct
[player, player, gmAidTakeAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { gmAidCarried == 3 }
triSimUntil { gmAidTakeLbl == "" }
// a stale click cannot pass the cap
[player, player, saOld] exec "\gmcore\scripts\aid_action.sqs"
saT = gmAidTicks
triSimUntil { gmAidTicks > saT + 2 }
triAssertEq [gmAidCarried, 3]

// -- the post's own town is served already -------------------------------------
player setPos [saC select 0, saC select 1, 0]
saT = gmAidTicks
triSimUntil { gmAidTicks > saT + 2 }
triAssertEq [gmAidGiveLbl, ""]

// -- need scale: occupier-held 1.5, held 0.5, neutral 1, terrorised +0.5 ----------
saH = gmZoneIndex "Houdan"
triAssertEq [[saH, 1] call GM_AID_fnGain, 5]
gmZoneSet [saH, "owner", gmResistanceSide]
triAssertEq [[saH, 1] call GM_AID_fnGain, 2.5]
gmZoneSet [saH, "owner", gmOccupierSide]
triAssertEq [[saH, 1] call GM_AID_fnGain, 7.5]
GM_PANIC_ZONES = ["Houdan"]
GM_PANIC_UNTIL = [time + 1000]
triAssertEq [[saH, 1] call GM_AID_fnGain, 10]
GM_PANIC_ZONES = []
GM_PANIC_UNTIL = []

// -- hand over in an occupier-held town, an occupier soldier looking on -----------
saPos = (gmZone saH) select GM_Z_POS
player setPos [saPos select 0, saPos select 1, 0]
saGrp = createGroup east
"SoldierEB" createUnit [[(saPos select 0) - 40, saPos select 1, 0], saGrp, "saObs = this", 0.5, "PRIVATE"]
saGrp setCombatMode "BLUE"
saObs disableAI "MOVE"
saObs stop true
triSimUntil { gmAidGiveLbl == "Distribute aid (3 carried)" }
saHeat = (gmZone saH) select GM_Z_HEAT
saJ = gmJournalCount
[player, player, gmAidGiveAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { GM_AID_SCENE }
triAssertEq ["Houdan" call saSup, 50]
triSimUntil { not GM_AID_SCENE }
triAssertEq ["Houdan" call saSup, 72.5]
triAssertEq [gmAidCarried, 0]
triAssertGe [((gmZone saH) select GM_Z_HEAT), saHeat + 5]
triAssertGe [gmJournalCount, saJ + 1]
deleteVehicle saObs

// -- the cooldown blocks a second hand-over and keeps the consignment --------------
gmAidCarried = 1
triSimUntil { gmAidGiveLbl == "Distribute aid (1 carried)" }
[player, player, gmAidGiveAct] exec "\gmcore\scripts\aid_action.sqs"
saT = gmAidTicks
triSimUntil { gmAidTicks > saT + 6 }
triAssert [not GM_AID_SCENE]
triAssertEq ["Houdan" call saSup, 72.5]
triAssertEq [gmAidCarried, 1]

// -- cooldown over, but walking off stops the scene: nothing given, nothing lost ---
GM_AID_CD_UNTIL set [0, 0]
[player, player, gmAidGiveAct] exec "\gmcore\scripts\aid_action.sqs"
triSimUntil { GM_AID_SCENE }
player setPos [(saPos select 0) + 20, saPos select 1, 0]
triSimUntil { not GM_AID_SCENE }
triAssertEq ["Houdan" call saSup, 72.5]
triAssertEq [gmAidCarried, 1]

// -- someone else kills an aid worker: one ordinary LOCAL civilian death -----------
gmZoneSet [saH, "support", 50]
saB setDammage 1
triSimUntil { GM_AID_DEAD select 1 }
saT = gmCivTicks
triSimUntil { gmCivTicks > saT + 2 }
triAssertEq [(GM_AID_ZONES select 1) call saSup, 48]
triAssertEq [(GM_AID_ZONES select 0) call saSup, 50]
triAssertEq ["Houdan" call saSup, 50]
triAssertEq ["Saint Louis" call saSup, 50]

// -- the player kills the other one: EVERY town pays, once. The real killed-EH
//    fires again from setDammage, so this also proves the second record is free --
[saA, player] call GM_AID_fnKilledEH
saA setDammage 1
triSimUntil { GM_AID_DEAD select 0 }
saT = gmCivTicks
triSimUntil { gmCivTicks > saT + 2 }
triAssertEq [(GM_AID_ZONES select 1) call saSup, 38]
triAssertEq [(GM_AID_ZONES select 0) call saSup, 40]
triAssertEq ["Houdan" call saSup, 40]
triAssertEq ["Saint Louis" call saSup, 40]
triAssert [(GM_AID_ZONES select 0) in GM_PANIC_ZONES]
triEndTest
