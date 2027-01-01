// ============================================================================
//  Guerrilla Mode - mission-time settlement classification on the synthetic
//  island (issue #178).
//    Boots tests/integration/missions/guerrilla_names.UdIsland, which authors
//    the Camp, the Outpost and Northam and leaves the world's other three
//    Names entries to ZoneRegistry's auto-seed (seedCities absent = Auto) and
//    its LandscapeSettlementProbe: dry land plus three Building objects over
//    4 m within 300 m.
//
//  Both answers are checked, so neither a probe that refuses everything nor
//  one that accepts everything can pass. The zones a template authors are
//  guerrilla_udisland_boot's business, not this test's.
// ============================================================================
triSimUntil { GM_LIB_READY }

// -- accepted: five houses each, and no authored zone behind them. This needs
//    the runtime to have turned the placed house_a shapes into Buildings
//    (class=house property plus a House-derived config class). The marker
//    gmZoneCity_<n> is the one SeedCityZones hands out: it proves where the
//    zone came from -----------------------------------------------------------
gsEast = gmZoneIndex "Eastwick"
triAssertEq [gsEast >= 0, true]
triAssertEq [((gmZone gsEast) select 1), "CITY"]
triAssertEq [((gmZone gsEast) select 7), "gmZoneCity_0"]
gsSouth = gmZoneIndex "Southmere"
triAssertEq [gsSouth >= 0, true]
triAssertEq [((gmZone gsSouth) select 1), "CITY"]
triAssertEq [((gmZone gsSouth) select 7), "gmZoneCity_1"]

// -- refused: Bald Hill is a Names entry like the towns, on dry ground (the
//    dome's 40 m summit) and over 300 m from every zone, so the only thing
//    that can keep it out is the house count ----------------------------------
triAssertEq [(gmZoneIndex "Bald Hill"), -1]
triEndTest
