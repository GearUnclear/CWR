// ============================================================================
//  Guerrilla Mode - Names-block classification (issue #54 C3).
//    Boots tests/integration/missions/guerrilla_names.Lebanon80: a copy of
//    the Guerrilla.Lebanon80 template with the seedCities key REMOVED, so the
//    CITY auto-seed runs in Auto mode over Lebanon80's theatre-map Names
//    block through the engine's LandscapeSettlementProbe (dry land + at
//    least three house-sized buildings within 300 m).
//
//  What the classifier must do with the 28 Names entries of this world (every
//  refusal is one "not seeded" INFO line in the engine log):
//    * refuse the 13 label entries: Mediterranean Sea and Sea of Galilee
//      (water), Lebanon / Israel / Syria / Jordan (country labels), Golan
//      Heights, Bekaa Valley, Mt. Dov (terrain), Arik Bridge, Bnot Yaakov
//      Bridge and the two UNDOF entries (water or no houses around them);
//    * refuse Haifa, a real town whose label sits in the water;
//    * accept the eight places that have buildings modelled: Ramat David
//      Airbase, Beirut, Sabra, Damascus, Mt. Hermon (the summit carries a
//      modelled post), Beriut International Airport (the mod's spelling),
//      Shaaba Farms and Aley. They are real even though the shipped template
//      excludes them from its play area with seedCities = 0;
//    * dedup Tyre / Saida / Ghajar against the authored zones by name,
//      Marjayoun and Litani River against the authored Marjayoun Barracks by
//      distance, and Shatila against Sabra (264 m away, inside the 300 m).
//  6 authored zones + 8 classified settlements = 14. Every member is asserted
//  by name below. The names are all different, so with the exact count they
//  pin the whole zone list: a label that leaks in while a town drops out
//  keeps the count at 14 but still fails (issue #177).
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { gmZoneCount >= 6 }

// -- the labels stay out ------------------------------------------------------
triAssertEq [(gmZoneIndex "Mediterranean Sea"), -1]
triAssertEq [(gmZoneIndex "Sea of Galilee"), -1]
triAssertEq [(gmZoneIndex "Lebanon"), -1]
triAssertEq [(gmZoneIndex "Israel"), -1]
triAssertEq [(gmZoneIndex "Syria"), -1]
triAssertEq [(gmZoneIndex "Jordan"), -1]
triAssertEq [(gmZoneIndex "Golan Heights"), -1]
triAssertEq [(gmZoneIndex "Bekaa Valley"), -1]
triAssertEq [(gmZoneIndex "Mt. Dov"), -1]
triAssertEq [(gmZoneIndex "Arik Bridge"), -1]
triAssertEq [(gmZoneIndex "Bnot Yaakov Bridge"), -1]
triAssertEq [(gmZoneIndex "UNDOF"), -1]

// -- Haifa's label is in the water ---------------------------------------------
triAssertEq [(gmZoneIndex "Haifa"), -1]

// -- entries on top of another zone stay that zone's business -----------------
triAssertEq [(gmZoneIndex "Shatila"), -1]
triAssertEq [(gmZoneIndex "Marjayoun"), -1]
triAssertEq [(gmZoneIndex "Litani River"), -1]

// -- the 6 authored zones ------------------------------------------------------
triAssertEq [((gmZone (gmZoneIndex "Camp")) select 0), "Camp"]
triAssertEq [((gmZone (gmZoneIndex "Camp")) select 1), "CAMP"]
triAssertEq [((gmZone (gmZoneIndex "Litani Checkpoint")) select 0), "Litani Checkpoint"]
triAssertEq [((gmZone (gmZoneIndex "Litani Checkpoint")) select 1), "OUTPOST"]
triAssertEq [((gmZone (gmZoneIndex "Marjayoun Barracks")) select 0), "Marjayoun Barracks"]
triAssertEq [((gmZone (gmZoneIndex "Marjayoun Barracks")) select 1), "OUTPOST"]
triAssertEq [((gmZone (gmZoneIndex "Tyre")) select 0), "Tyre"]
triAssertEq [((gmZone (gmZoneIndex "Tyre")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Saida")) select 0), "Saida"]
triAssertEq [((gmZone (gmZoneIndex "Saida")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Ghajar")) select 0), "Ghajar"]
triAssertEq [((gmZone (gmZoneIndex "Ghajar")) select 1), "CITY"]

// -- the 8 classified settlements ----------------------------------------------
triAssertEq [((gmZone (gmZoneIndex "Ramat David Airbase")) select 0), "Ramat David Airbase"]
triAssertEq [((gmZone (gmZoneIndex "Ramat David Airbase")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Beirut")) select 0), "Beirut"]
triAssertEq [((gmZone (gmZoneIndex "Beirut")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Sabra")) select 0), "Sabra"]
triAssertEq [((gmZone (gmZoneIndex "Sabra")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Damascus")) select 0), "Damascus"]
triAssertEq [((gmZone (gmZoneIndex "Damascus")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Mt. Hermon")) select 0), "Mt. Hermon"]
triAssertEq [((gmZone (gmZoneIndex "Mt. Hermon")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Beriut International Airport")) select 0), "Beriut International Airport"]
triAssertEq [((gmZone (gmZoneIndex "Beriut International Airport")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Shaaba Farms")) select 0), "Shaaba Farms"]
triAssertEq [((gmZone (gmZoneIndex "Shaaba Farms")) select 1), "CITY"]
triAssertEq [((gmZone (gmZoneIndex "Aley")) select 0), "Aley"]
triAssertEq [((gmZone (gmZoneIndex "Aley")) select 1), "CITY"]

// -- and nothing else ----------------------------------------------------------
triAssertEq [(gmZoneCount), 14]

triEndTest
