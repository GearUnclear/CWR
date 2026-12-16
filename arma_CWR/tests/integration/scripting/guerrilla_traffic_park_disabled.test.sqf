// ============================================================================
//  Guerrilla Mode ambient road traffic - a BROKEN-DOWN civ car parks (found
//  re-pinning the traffic tests for issue #87).
//    The group AI takes a driver off a car that cannot move, so he is already
//    on foot when the park step runs.  The park step used to dismount him a
//    second time (he entered the world twice) and, once the dwell was over, to
//    order him back into the dead car, where the group AI dropped the order
//    halfway.  Both log engine errors, which are fatal under --strict.
//    Now: "parked" fires once, he dwells on foot past every dwell roll
//    (10-20 s in this fixture) and stays there while the car is broken, then
//    boards and departs once it is repaired.
//  Staging as in guerrilla_traffic_park; setDammage 0.95 breaks the wheels and
//  the engine.  A car with a broken engine blows up 2-20 s later; going down to
//  0.94 counts as a repair and resets that fuse, so GT_BROKEN runs in every
//  wait to keep the car broken but whole.
// ============================================================================

triSimUntil { GM_LIB_READY }

gtParked = []
gtDeparted = []
gmTrafficOnEvent ["parked", {gtParked = gtParked + [_this]}]
gmTrafficOnEvent ["departed", {gtDeparted = gtDeparted + [_this]}]

gtVil = gmZoneIndex "Village"
triAssertGe [gtVil, 0]
gtPos = (gmZone gtVil) select 8
player setPos [gtPos select 0, (gtPos select 1) - 400, 0]
// unarmed: an occupier patrol near the destination would blow his cover and
// shoot him mid-test
removeAllWeapons player
triSimFrames 5

gtCar = gmTrafficForceSpawn ["civ", gtVil]
triAssertEq [(format ["%1", isNull gtCar]), "false"]
gtDrv = driver gtCar
triAssertEq [(format ["%1", isNull gtDrv]), "false"]

// -- deterministic arrival: the farthest road segment within 50 m of the
//    destination, the car facing the next segment ------------------------------
gtDest = gmTrafficDest gtCar
triAssertGe [count gtDest, 3]
gtRoads = gmRoadsNear [gtDest, 50]
triAssertGe [count gtRoads, 2]
gtAt = gtDest
{ if ((_x distance gtDest) > (gtAt distance gtDest)) then { gtAt = _x } } forEach gtRoads
gtTo = gtDest
{ if (((_x distance gtAt) > 1) and ((_x distance gtAt) < (gtTo distance gtAt))) then { gtTo = _x } } forEach gtRoads
triAssertGe [gtTo distance gtAt, 1]
gtDir = ((gtTo select 0) - (gtAt select 0)) atan2 ((gtTo select 1) - (gtAt select 1))
gtCar setDir gtDir
gtCar setPos gtAt
player setPos [(gtAt select 0) + (50 * (cos gtDir)), (gtAt select 1) - (50 * (sin gtDir)), 0]

// -- arrived and braking (TSParking, state 5): now it breaks down ---------------
triSimUntil { ((gmTrafficInfo gtCar) select 3) == 5 }
GT_BROKEN = {gtCar setDammage 0.95; gtCar setDammage 0.94; true}
call GT_BROKEN
triAssertEq [(format ["%1|%2", canMove gtCar, alive gtCar]), "false|true"]

// -- the group AI puts him on foot; the park step still files the arrival -------
triSimUntil { (call GT_BROKEN) and (isNull (driver gtCar)) }
triSimUntil { (call GT_BROKEN) and ((count gtParked) >= 1) }
triAssertEq [(format ["%1", ((gtParked select 0) select 0) == gtCar]), "true"]

// -- past two full dwell rolls: still parked, nobody ordered back in ------------
gtT0 = time
triSimUntil { (call GT_BROKEN) and (time > (gtT0 + 45)) }
// tracked | TSDwelling | driver alive | on foot | parked events | departed events
triAssertEq [(format ["%1|%2|%3|%4|%5|%6", gtCar in gmTrafficVehicles, (gmTrafficInfo gtCar) select 3, alive gtDrv, (vehicle gtDrv) == gtDrv, count gtParked, count gtDeparted]), "true|6|true|true|1|0"]

// -- repaired: the next dwell check boards him and the trip goes on -------------
gtCar setDammage 0
triSimUntil { (driver gtCar) == gtDrv }
triSimUntil { (count gtDeparted) >= 1 }
triAssertEq [(format ["%1", ((gtDeparted select 0) select 0) == gtCar]), "true"]

triEndTest
