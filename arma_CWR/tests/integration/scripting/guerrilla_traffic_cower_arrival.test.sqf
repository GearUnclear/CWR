// ============================================================================
//  Guerrilla Mode ambient road traffic - a COWER must not lose the ARRIVAL
//  (issue #167).
//    The danger tier runs before the arrival ladder. A civ car whose first
//    pass inside its arrival radius rolls a cower stops there with the arrived
//    event and the park roll still owed. Once the shooting stops it must get
//    both, exactly once.
//  Staging: the player fires one round 45 m from the destination, THEN the car
//  is teleported onto it, so the first pass that sees the car inside the
//  radius also sees the gunfire (no race with the 5 s pass). The reaction is
//  a roll (cower is half of the close band), so up to six cars are tried and
//  the first one that cowers is followed.
//  The fixture pins trafficParkChance to 1, so the owed park roll always wins.
// ============================================================================

triSimUntil { GM_LIB_READY }

gtCar = objNull
gtReact = ""
gtArrived = 0
gtParked = 0
gmTrafficOnEvent ["panicked", {if ((_this select 0) == gtCar) then {gtReact = _this select 2}}]
gmTrafficOnEvent ["arrived", {if ((_this select 0) == gtCar) then {gtArrived = gtArrived + 1}}]
gmTrafficOnEvent ["parked", {if ((_this select 0) == gtCar) then {gtParked = gtParked + 1}}]

gtVil = gmZoneIndex "Village"
triAssertGe [gtVil, 0]
gtPos = (gmZone gtVil) select 8
guWeap = primaryWeapon player
triAssertNe [guWeap, ""]
// an occupier patrol in the destination town may answer the shots
player setCaptive true
player allowDammage false
gtAmmo = player ammo guWeap

// one try = three steps, each a no-op once a car has cowered: drop the last
// car and spawn a new one; fire beside its destination; put the car there
// (on the ground: the height gmTrafficDest reports can be far below it)
gtSpawn = {if (gtReact != "cower") then {if (!(isNull gtCar)) then {deleteVehicle gtCar}; gtReact = ""; gtArrived = 0; gtParked = 0; player setPos [gtPos select 0, (gtPos select 1) - 400, 0]; gtCar = gmTrafficForceSpawn ["civ", gtVil]; gtDest = gmTrafficDest gtCar; gtDest = [gtDest select 0, gtDest select 1, 0]}}
gtShoot = {if (gtReact != "cower") then {player setPos [(gtDest select 0) + 45, gtDest select 1, 0]; player setDir 90; gtAmmo = player ammo guWeap; player fire guWeap}}
gtPlace = {if (gtReact != "cower") then {gtCar setPos gtDest}}

call gtSpawn
triSimFrames 5
triAssertEq [(format ["%1", isNull gtCar]), "false"]
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

call gtSpawn
triSimFrames 5
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

call gtSpawn
triSimFrames 5
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

call gtSpawn
triSimFrames 5
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

call gtSpawn
triSimFrames 5
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

call gtSpawn
triSimFrames 5
call gtShoot
triSimUntil { (gtReact == "cower") or ((player ammo guWeap) < gtAmmo) }
call gtPlace
triSimUntil { (gtReact != "") or (!(gtCar in gmTrafficVehicles)) }

// -- cowering (state 9) at the destination, the arrival still owed -------------
triAssertEq [gtReact, "cower"]
triAssertEq [(gmTrafficInfo gtCar) select 3, 9]
triAssertGe [60, gtCar distance gtDest]
triAssertEq [gtArrived, 0]

// out of the way, so nobody keeps shooting at the player beside the car
player setPos [(gtDest select 0) + 250, gtDest select 1, 0]

// -- the shooting is over: past the cower hold (state 9) and the resume
//    (state 3) the car has arrived and parks (5, then 6). The bug drove it on
//    to another town instead (0), with no event and no park roll ---------------
triSimUntil { (((gmTrafficInfo gtCar) select 3) != 9) and (((gmTrafficInfo gtCar) select 3) != 3) }
triAssertEq [gtArrived, 1]
triSimUntil { gtParked >= 1 }
triAssertEq [(gmTrafficInfo gtCar) select 3, 6]
triAssertEq [gtArrived, 1]
triAssertEq [gtParked, 1]

triEndTest
