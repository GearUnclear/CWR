// ============================================================================
//  Phase 1 of the RELEASED-REMAINS save/reload (issue #55).
//    A civ driver dies, so the next traffic pass releases the hull with his
//    body filed on the row.  A second group member, alive and on foot, makes
//    the group outlive that pass (on foot on purpose: a seated cargo survivor
//    trips the InCargo check of issue #78).  Then he and the hull are deleted
//    and the save is written BEFORE the next pass: the released row is now
//    the only thing that remembers the corpse and the group.
// ============================================================================

triSimUntil { GM_LIB_READY }

gsVil = gmZoneIndex "Village"
triAssertGe [gsVil, 0]
gsPos = (gmZone gsVil) select 8
player setPos [gsPos select 0, (gsPos select 1) - 400, 0]
triSimFrames 5

gsCar = gmTrafficForceSpawn ["civ", gsVil]
triAssertEq [(format ["%1", isNull gsCar]), "false"]
gsDrv = driver gsCar
triAssertEq [(format ["%1", isNull gsDrv]), "false"]
gsGrp = group gsDrv
"Civilian" createUnit [getPos player, gsGrp]
gsMate = ((units gsGrp) - [gsDrv]) select 0
triAssertEq [(format ["%1", isNull gsMate]), "false"]

// -- the driver dies: the pass releases the hull and files his body -------------
gsDrv setDammage 1
triSimUntil { !(gsCar in gmTrafficVehicles) }
gsPass = gmTrafficDiag select 12
triAssertEq [gmTrafficDiag select 4, 1]

// -- the survivor and the hull go, the corpse stays -----------------------------
deleteVehicle gsMate
deleteVehicle gsCar
triSimUntil { isNull gsCar }
triSimUntil { isNull gsMate }
triAssertEq [(format ["%1", isNull gsDrv]), "false"]
triAssertEq [(format ["%1", isNull gsGrp]), "false"]

// -- save inside the same pass window: nothing has swept the row yet ------------
triAssertEq [gmTrafficDiag select 12, gsPass]
triAssertEq [gmTrafficDiag select 4, 1]
triAssertEq [(triSaveGame "trorphan"), "OK"]

triEndTest
