// ============================================================================
//  Guerrilla Mode ambient road traffic - a called-off HOLD-UP must not lose
//  the ARRIVAL either (issue #167, the sibling of
//  guerrilla_traffic_cower_arrival).
//    A pending surrender that is called off at the destination resumes the
//    same way a cower does. If the car had not arrived before the hold-up it
//    still owes the arrived event and the park roll, exactly once.
//  Staging: surrender chance 1 and the surrender pose of
//  guerrilla_traffic_commandeer. Once the stop is pending the car is put on
//  its own destination and the player leaves, so the stop is called off there.
//  The fixture pins trafficParkChance to 1, so the owed park roll always wins.
// ============================================================================

triSimUntil { GM_LIB_READY }

gtVil = gmZoneIndex "Village"
triAssertGe [gtVil, 0]
gtPos = (gmZone gtVil) select 8
player setPos [gtPos select 0, (gtPos select 1) - 400, 0]
triSimFrames 5
triAssertEq [(gmTrafficSurrenderChance 1), 1]
player setCaptive true
player allowDammage false

gtCar = gmTrafficForceSpawn ["civ", gtVil]
triAssertEq [(format ["%1", isNull gtCar]), "false"]
gtDest = gmTrafficDest gtCar
triAssertGe [count gtDest, 3]
// on the ground: the height gmTrafficDest reports can be far below it
gtDest = [gtDest select 0, gtDest select 1, 0]
gtArrived = 0
gtParked = 0
gmTrafficOnEvent ["arrived", {if ((_this select 0) == gtCar) then {gtArrived = gtArrived + 1}}]
gmTrafficOnEvent ["parked", {if ((_this select 0) == gtCar) then {gtParked = gtParked + 1}}]

// 20 m ahead of the car, facing it; taken up again on every poll, so a car that
// rolls round a bend cannot drive out of the aim
gtHold = {gtD = getDir gtCar; gtCp = getPos gtCar; player setPos [(gtCp select 0) + (20 * (sin gtD)), (gtCp select 1) + (20 * (cos gtD)), 0]; player setDir (gtD + 180)}
call gtHold
triSimUntil { if (((gmTrafficInfo gtCar) select 3) != 1) then {call gtHold}; ((gmTrafficInfo gtCar) select 3) == 1 }

// -- inside the 2.5 s stop delay: the car to its destination, the player away --
gtCar setPos gtDest; player setPos [(gtDest select 0) + 100, gtDest select 1, 0]; player setDir 90
triAssertEq [gtArrived, 0]

// -- called off after 5 s: the arrival runs and the car parks (5, then 6). The
//    bug drove it on to another town (0) with no event and no park roll --------
triSimUntil { (((gmTrafficInfo gtCar) select 3) != 1) and (((gmTrafficInfo gtCar) select 3) != 3) }
triAssertEq [gtArrived, 1]
triSimUntil { gtParked >= 1 }
triAssertEq [(gmTrafficInfo gtCar) select 3, 6]
triAssertEq [gtArrived, 1]
triAssertEq [gtParked, 1]

triEndTest
