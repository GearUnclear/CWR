// ============================================================================
//  Issue #40, phase 1 of 2: recruit and train through the Camp menu's own
//  dispatcher (recruit_action.sqs), then save.  The rules themselves are unit
//  tested (test_manager_scripts.cpp) against fake units; this proves them on
//  real ones: the engine's skill values, group handles and object handles.
//    1. a specialist (0.6) above the War Level 1 cap (0.45) keeps her skill,
//       a fighter (0.35) is raised to the cap, and 30 R are paid once;
//    2. with nobody left to raise, a second session is refused and free;
//    3. at War Level 6 Petra, the named companion, is trained past her rank.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
rtNear = { (abs ((_this select 0) - (_this select 1))) < 0.001 }

player setPos gmCampPos
triSimUntil { gmRecruitActive }
gmManpower = 4
gmResources = 200

rtPre = units (group player)
[player, player, gmActRecruit] exec "\gmcore\scripts\recruit_action.sqs"
triSimUntil { gmManpower == 3 }
rtFighter = ((units (group player)) - rtPre) select 0
rtPre = units (group player)
[player, player, gmActSpec] exec "\gmcore\scripts\recruit_action.sqs"
triSimUntil { gmManpower == 2 }
rtSpec = ((units (group player)) - rtPre) select 0
triAssertEq [gmResources, 160]
triAssert [[skill rtFighter, 0.35] call rtNear]
triAssert [[skill rtSpec, 0.6] call rtNear]

// -- 1. the cap never lowers anybody ------------------------------------------
[player, player, gmActTrain] exec "\gmcore\scripts\recruit_action.sqs"
triSimUntil { gmResources == 130 }
triAssert [[skill rtFighter, 0.45] call rtNear]
triAssert [[skill rtSpec, 0.6] call rtNear]
triAssert [[GM_COMP_SKILL select 0, 0.45] call rtNear]

// -- 2. nobody to raise: the request is consumed and costs nothing -------------
[player, player, gmActTrain] exec "\gmcore\scripts\recruit_action.sqs"
triSimUntil { gmReqPending }
triSimUntil { not gmReqPending }
triSimFrames 30
triAssertEq [gmResources, 130]

// -- 3. train the companion past her rank, then save ---------------------------
gmWarLevel = 6
[player, player, gmActTrain] exec "\gmcore\scripts\recruit_action.sqs"
triSimUntil { gmResources == 100 }
triAssert [[skill (GM_COMP_OBJ select 0), 0.55] call rtNear]
triAssert [[GM_COMP_SKILL select 0, 0.55] call rtNear]

// the reload pass overwrites this: phase 2 waits for it
GM_pVer = 0
triAssertEq [(triSaveGame "recruittrain"), "OK"]

triEndTest
