// A fresh process: the four survivors come back as the HQ guard, nobody is
// added to them, and they hold a town without being able to win one.
triSimUntil { gmZoneCount > 0 }
triAssertEq [(triLoadGame "hqguards"), "OK"]
triSimFrames 300
hqVil = gmZoneIndex "Village"
triAssertEq [gmHqZone, "Village"]
triAssertEq [gmHqGuardsAlive, (gmHqValue "hqGuardCount") - 1]
triAssertEq [({(side _x) == resistance} count (units gmHqGuards)), gmHqGuardsAlive]
// neutral town: the guard is not resistance presence
player setPos ((gmZone (gmZoneIndex "Camp")) select 8)
triSimFrames 200
triSimFrames 200
triSimFrames 200
triAssertEq [((gmZone hqVil) select 2), "NEUTRAL"]
triAssertEq [((gmZoneSim hqVil) select 1), 0]
// the same men in a town of ours are
gmZoneSet [hqVil, "owner", "GUER"]
triSimUntil { ((gmZoneSim hqVil) select 1) == gmHqGuardsAlive }
triEndTest
