// Phase 1: main menu -> GUERRILLA -> Abel -> pick UDUnlistedSoldier on the
// character screen -> launch. Its owner addon is not preloaded and Abel does
// not list it, so only the launch grant can make it active. Let the mission
// settle, then save for phase 2.

triSetLanguage "English"
triSimUntil { triGameMode == 2 }
triAssertEq [(triDisplay), 0]

triAssertEq [(triClick 120), true]
triAssertEq [(triDisplay), 76]
triAssertEq [(triSelectListByData [101, "Abel"]), true]
triAssertEq [(triControlText 155), "CHARACTER: (match outfit)"]
triClick 155
triAssertEq [(triDisplay), 77]
triAssertEq [(triSelectListByData [160, "udunlistedsoldier"]), true]
triClick 1
triAssertEq [(triDisplay), 76]
triAssertEq [(triControlText 155), "CHARACTER: UD Unlisted Soldier"]
triClick 1
triSimUntil { alive player }

// -- the body and its grant landed ---------------------------------------------
triAssertEq [(format ["%1 || %2", (typeOf player), (side player)]), "UDUnlistedSoldier || GUER"]
triAssertEq [(triAddonActive "udunlistedfixture"), true]

// -- settle, then save ---------------------------------------------------------
triSimUntil { GM_LIB_READY }
player allowDammage false
ubF0 = triFrameCount
triSimUntil { triFrameCount > ubF0 + 300 }
triAssertEq [(triSaveGame "gunlisted"), "OK"]

triEndTest
