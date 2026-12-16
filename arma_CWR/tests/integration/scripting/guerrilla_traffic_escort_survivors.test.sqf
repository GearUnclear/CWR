// ============================================================================
//  Guerrilla Mode ambient road traffic - an escort that loses only its DRIVER
//  (issue #166).
//    The quiet loss of guerrilla_traffic_convoy wrecks the whole escort.  Here
//    only the driver dies, so the convoy releases an intact hull with its own
//    riflemen still alive in the back.  They are not new owners: the cleanup
//    row has to stay until somebody else boards the hull (then it is his), or
//    until the player is far away (then hull and crew go together).
//  gmTrafficDiag select 4 is the number of released rows.
// ============================================================================

triSimUntil { GM_LIB_READY }

gtOut = gmZoneIndex "Outpost"
gtCamp = gmZoneIndex "Camp"
gtVil = gmZoneIndex "Village"
triAssertGe [gtOut, 0]
triAssertGe [gtCamp, 0]
triAssertGe [gtVil, 0]
gmZoneSet [gtCamp, "owner", gmOccupierSide]
gtPos = (gmZone gtVil) select 8
player setPos [gtPos select 0, gtPos select 1, 0]
triSimFrames 5

// -- the driver dies, his riflemen live: released, and the row stays ---------
gtTruck = gmTrafficForceSpawn ["convoy", gtOut]
triAssertEq [(format ["%1", isNull gtTruck]), "false"]
gtEsc = gmTrafficEscort gtTruck
triAssertEq [(format ["%1", isNull gtEsc]), "false"]
triAssertEq [(gmTrafficDiag) select 4, 0]
gtMates = (crew gtEsc) - [driver gtEsc]
triAssertGe [count gtMates, 1]
// die just before a traffic pass: a few seconds without a driver and the
// riflemen dismount by themselves
gtN = (gmTrafficDiag) select 12
triSimUntil { ((gmTrafficDiag) select 12) > gtN }
gtT0 = time
triSimUntil { time > gtT0 + 4 }
(driver gtEsc) setDammage 1
triSimUntil { isNull (gmTrafficEscort gtTruck) }
triAssertEq [(format ["%1", alive gtEsc]), "true"]
triAssertGe [{(alive _x) and ((vehicle _x) == gtEsc)} count gtMates, 1]
// the cleanup runs in the same pass as the release and used to drop the row
triAssertEq [(gmTrafficDiag) select 4, 1]

// -- the player climbs in: a real takeover gives the hull up -----------------
// (the riflemen leave the mission first, so only the player can be aboard)
{deleteVehicle _x} forEach gtMates
player moveInCargo gtEsc
triSimUntil { ((gmTrafficDiag) select 4) == 0 }
triAssertEq [(format ["%1", (vehicle player) == gtEsc]), "true"]

triEndTest
