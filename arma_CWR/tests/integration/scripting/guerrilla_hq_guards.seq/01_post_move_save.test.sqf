// The headquarters guard (issue #16 M2): establishing an HQ in a clear neutral
// town posts hqGuardCount armed men in civilian clothes on the resistance
// side; an HQ in an occupier post gets none; moving back brings the living.
triSimUntil { gmZoneCount > 0 }
player setCaptive true
hqVil = gmZoneIndex "Village"
// clear the town of its occupier garrison, stored or already standing
{ {deleteVehicle _x} forEach (units _x) } forEach (gmGarrisonGroups hqVil)
gmZoneSet [hqVil, "garrison", 0]
triAssertEq [gmHqGuardsAlive, 0]
triAssert [isNull gmHqGuards]
triAssert [gmHqEstablish ((gmZone (gmZoneIndex "Village")) select 8)]
triSimUntil { gmHqGuardsAlive > 0 }
triAssertEq [gmHqGuardsAlive, gmHqValue "hqGuardCount"]
hqG = units gmHqGuards
triAssertEq [({(side _x) == resistance} count hqG), count hqG]
triAssertEq [({((typeOf _x) == "SoldierGFakeC") or ((typeOf _x) == "SoldierGFakeC2")} count hqG), count hqG]
triAssertEq [({(primaryWeapon _x) != ""} count hqG), count hqG]
triAssertEq [({(_x distance gmHqPos) < 60} count hqG), count hqG]
// one falls, then the HQ moves into an occupier post: nobody follows there
(hqG select 4) setDammage 1
triSimUntil { gmHqGuardsAlive == ((gmHqValue "hqGuardCount") - 1) }
triAssert [gmHqEstablish ((gmZone (gmZoneIndex "Outpost")) select 8)]
triSimFrames 300
triAssertEq [gmHqGuardsAlive, 0]
// back to the village: the four survivors, not a fresh five
triAssert [gmHqEstablish ((gmZone (gmZoneIndex "Village")) select 8)]
triSimUntil { gmHqGuardsAlive > 0 }
triAssertEq [gmHqGuardsAlive, (gmHqValue "hqGuardCount") - 1]
triAssertEq [(triSaveGame "hqguards"), "OK"]
triEndTest
