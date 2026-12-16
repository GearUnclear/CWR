// ============================================================================
//  A car locked in the headquarters garage leaves traffic's cleanup (#158).
//    Traffic keeps a row for every hull it lets go of and deletes the hull
//    once the player is far away, unless somebody sat in it.  Locking such a
//    car in the garage without ever boarding it must count as taking it.
//  Two ways in, plus a control:
//    gcRel  - released with a dead driver, never boarded, then locked;
//    gcPark - a live parked entry (driver on foot, dwelling) that is locked:
//             it leaves the live table and its driver stays alive;
//    gcCtl  - released like gcRel but never garaged.  It must still be
//             deleted, which also proves the cleanup pass really ran.
// ============================================================================

triSimUntil { GM_LIB_READY }
player allowDammage false

gcVil = gmZoneIndex "Village"
triAssertGe [gcVil, 0]
gcPos = (gmZone gcVil) select 8
triAssert [gmHqEstablish [gcPos select 0, gcPos select 1, 0]]
triAssert [gmHqEstablished]
gcGar = gmHqGaragePos
player setPos [gcPos select 0, (gcPos select 1) - 400, 0]
triSimFrames 5

// -- a parked live car: teleport it onto its own destination, let it park ------
gcPark = gmTrafficForceSpawn ["civ", gcVil]
triAssertEq [(format ["%1", isNull gcPark]), "false"]
gcDrv = driver gcPark
gcDest = gmTrafficDest gcPark
triAssertGe [count gcDest, 3]
gcPark setPos gcDest
player setPos [(gcDest select 0) + 50, gcDest select 1, 0]
triSimUntil { isNull (driver gcPark) }
triAssertEq [(format ["%1", gcPark in gmTrafficVehicles]), "true"]
gcPark setPos [(gcGar select 0) + 8, gcGar select 1, 0]
triAssert [gmGarageLock [gcPark, true]]
triAssertEq [(format ["%1", gcPark in gmTrafficVehicles]), "false"]
triAssertEq [(format ["%1", alive gcDrv]), "true"]

// -- two released cars: the driver dies, traffic lets go of the hull -----------
player setPos [gcPos select 0, (gcPos select 1) - 400, 0]
triSimFrames 5
gcRel = gmTrafficForceSpawn ["civ", gcVil]
triAssertEq [(format ["%1", isNull gcRel]), "false"]
gcCtl = gmTrafficForceSpawn ["civ", gcVil]
triAssertEq [(format ["%1", isNull gcCtl]), "false"]
(driver gcRel) setDammage 1
(driver gcCtl) setDammage 1
// a quiet release, so neither row gets the longer edge of a player-made wreck
gmTrafficRelease gcRel
gmTrafficRelease gcCtl
triAssertEq [(format ["%1", gcRel in gmTrafficVehicles]), "false"]
triAssertEq [(format ["%1", gcCtl in gmTrafficVehicles]), "false"]
triAssertEq [(format ["%1", isNull gcRel]), "false"]
triAssertEq [(format ["%1", isNull gcCtl]), "false"]
gcRel setPos [(gcGar select 0) - 8, gcGar select 1, 0]
triAssert [gmGarageLock [gcRel, true]]
triAssertEq [gmGarageCount, 2]

// -- leave: the far point, 3.5 km away.  The control car is cleared ------------
player setPos [7922, 9590, 0]
// face north, away from the town: cleanup never deletes inside the view
player setDir 0
triSimUntil { isNull gcCtl }
gcT = time
triSimUntil { time > gcT + 15 }
triAssertEq [(format ["%1", isNull gcRel]), "false"]
triAssertEq [(format ["%1", isNull gcPark]), "false"]
triAssertEq [gmGarageCount, 2]
triAssert [locked gcRel]
triAssert [locked gcPark]

triEndTest
