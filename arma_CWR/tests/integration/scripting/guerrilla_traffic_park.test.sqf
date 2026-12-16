// ============================================================================
//  Guerrilla Mode ambient road traffic - civ PARK / DWELL / DEPART cycle.
//    A civilian car that ARRIVES at its destination rolls trafficParkChance
//    (pinned to 1 in this fixture): the crew gets a Stop, the driver
//    dismounts after the brake delay ("parked" fires, the hull STAYS a live
//    entry), dwells 10-20 s near the car (fixture-pinned; stock 60-180 s),
//    then re-boards via the stock GetIn and departs to a fresh destination
//    ("departed" fires).
//  Determinism: force-spawn from the Village, then teleport the car to the
//  farthest road segment within 50 m of its own destination (gmTrafficDest),
//  facing along the road, so the arrival tick (60 m radius) is immediate.
//  Dropping it on the destination point itself with the heading it had in the
//  Village wrecked it in Chapoi and Le Port and wedged it in Vigny.  The
//  player watches from 50 m to the side (inside trafficMinSpawnDist, so the
//  arrival never despawns; outside the 25 m commandeer radius).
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

// -- park: TEArrived, Stop, then the driver dismounts (arrival tick + one
//    5 s tick past the 2.5 s brake delay) -------------------------------------
triSimUntil { isNull (driver gtCar) }
triAssertGe [count gtParked, 1]
triAssertEq [(format ["%1", ((gtParked select 0) select 0) == gtCar]), "true"]
// STILL a live entry, now TSDwelling (state 6)
triAssertEq [(format ["%1", gtCar in gmTrafficVehicles]), "true"]
triAssertEq [(gmTrafficInfo gtCar) select 3, 6]
// driver alive, on foot, dwelling near the car
triAssertEq [(format ["%1", alive gtDrv]), "true"]
triAssertEq [(format ["%1", (vehicle gtDrv) == gtDrv]), "true"]
triAssertGe [40, gtDrv distance gtCar]

// -- depart: dwell 10-20 s, the stock GetIn re-seats the driver ----------------
triSimUntil { (driver gtCar) == gtDrv }
gtP0 = getPos gtCar
triSimUntil { ((getPos gtCar) distance gtP0) >= 15 }
triAssertGe [count gtDeparted, 1]
triAssertEq [(format ["%1", ((gtDeparted select 0) select 0) == gtCar]), "true"]

triEndTest
