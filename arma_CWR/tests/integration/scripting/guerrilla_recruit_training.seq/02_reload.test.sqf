// ============================================================================
//  Issue #40, phase 2 of 2: a fresh process loads the save.  campaign.sqs
//  pushes the roster row back onto Petra's body, so the row has to hold the
//  training the player paid for (it used to hold the old 0.45).
// ============================================================================

triSimUntil { GM_LIB_READY }
triAssertEq [(triLoadGame "recruittrain"), "OK"]
triSimFrames 5
player allowDammage false

// wait for campaign.sqs's post-load pass (campaignLoaded event, 2 s loop)
triSimUntil { GM_pVer > 0 }
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triAssert [(abs ((GM_COMP_SKILL select 0) - 0.55)) < 0.001]
triAssert [(abs ((skill (GM_COMP_OBJ select 0)) - 0.55)) < 0.001]
triAssertEq [gmResources, 100]

triEndTest
