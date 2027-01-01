// Phase 2: a fresh process launches the same mission with the character screen
// untouched, then loads phase 1's save. Same mod mounted both times: mounting
// an addon does not activate it, so the addon reads inactive until the load.

triSetLanguage "English"
triSimUntil { triGameMode == 2 }
triAssertEq [(triDisplay), 0]

triAssertEq [(triClick 120), true]
triAssertEq [(triDisplay), 76]
triAssertEq [(triSelectListByData [101, "Abel"]), true]
triAssertEq [(triControlText 155), "CHARACTER: (match outfit)"]
triClick 1
triSimUntil { alive player }

// -- control: the authored body, and the addon is NOT active -------------------
triAssertEq [(typeOf player), "SoldierGB"]
triAssertEq [(triAddonActive "udunlistedfixture"), false]

triAssertEq [(triLoadGame "gunlisted"), "OK"]
triSimFrames 3

// -- the body came back. This alone proves nothing about the grant: it is also
//    true with the restore removed ---------------------------------------------
triAssertEq [(format ["%1 || %2", (typeOf player), (side player)]), "UDUnlistedSoldier || GUER"]

// -- the grant came back with the save -----------------------------------------
triAssertEq [(triAddonActive "udunlistedfixture"), true]

// -- and it is still there once the restored world has run on, with gear from
//    the addon that the saved body never carried. The gear checks alone would
//    pass without the grant: a denied owner only warns on screen and
//    CheckAccessCreate lets the weapon through. SQF cannot read that warning,
//    so the addon list, which is what decides it, is asserted on both sides ----
ubR0 = triFrameCount
triSimUntil { triFrameCount > ubR0 + 600 }
triAssertEq [(triAddonActive "udunlistedfixture"), true]
removeAllWeapons player
player addMagazine "UDUnlistedRifle"
player addWeapon "UDUnlistedRifle"
triSimFrames 3
triAssertEq [(primaryWeapon player), "UDUnlistedRifle"]
triAssertEq [((magazines player) select 0), "UDUnlistedRifle"]
triAssertEq [(triAddonActive "udunlistedfixture"), true]

triEndTest
