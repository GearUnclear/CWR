// Vehicles: getPosASL reads the centre of the model's bounding box, getPos
// measures from the land contact (issue #224).
//
// ObjGetPosASL returns the object's position, which for a vehicle is the box
// centre, 1.5 to 3.3 m above the wheels. Bohemia's 3.05 source does the same, so
// this is behaviour to keep: see agent_guidelines/vehicle-asl-heights.md.
//
// Each vehicle is measured in one call {} block, so physics never runs between
// the placement and the reading. Trident evals each statement on its own, so
// everything shared is a global.

triSimUntil { time >= 1 }
triSimUntil { alive player }

// Flat ground, 21.15 m above the sea.
vaX = 8151
vaY = 3148
groundProbe = "HeliHEmpty" createVehicle [0, 0, 0]
wheelsASL = {private ["_p"]; _p = getPos _this; groundProbe setPos [_p select 0, _p select 1, 0]; ((getPosASL groundProbe) select 2) + (_p select 2)}

// class -> [getPosASL above ground, getPos height, wheelsASL above ground, and
// the same three 5 m up, then how far setPosASL (getPosASL) moved it]
vaMeasure = {private ["_v", "_g", "_r", "_a", "_b"]; groundProbe setPos [vaX, vaY, 0]; _g = (getPosASL groundProbe) select 2; _v = _this createVehicle [0, 0, 0]; _v setDir 0; _v setPos [vaX, vaY, 0]; _r = [((getPosASL _v) select 2) - _g, (getPos _v) select 2, (_v call wheelsASL) - _g]; _v setPos [vaX, vaY, 5]; _r = _r + [((getPosASL _v) select 2) - _g, (getPos _v) select 2, (_v call wheelsASL) - _g]; _a = getPosASL _v; _v setPosASL _a; _b = getPosASL _v; _r = _r + [abs ((_a select 0) - (_b select 0)) + abs ((_a select 1) - (_b select 1)) + abs ((_a select 2) - (_b select 2))]; deleteVehicle _v; _r}

// --- control: a soldier's position is at the feet, so both commands agree ------
call {player setPos [vaX, vaY, 0]; groundProbe setPos [vaX, vaY, 0]; vaMan = ((getPosASL player) select 2) - ((getPosASL groundProbe) select 2)}
triAssertNear [vaMan, 0, 0.02]
player setPos [vaX + 60, vaY, 0]

// --- a car, a truck, an APC and a tank ------------------------------------------
vaUaz = "UAZ" call vaMeasure
vaUral = "Ural" call vaMeasure
vaM113 = "M113" call vaMeasure
vaT72 = "T72" call vaMeasure

// getPosASL is the box centre: a fixed height per model.
triAssertNear [vaUaz select 0, 2.16, 0.05]
triAssertNear [vaUral select 0, 1.97, 0.05]
triAssertNear [vaM113 select 0, 2.26, 0.05]
triAssertNear [vaT72 select 0, 2.34, 0.05]

// getPos is 0 with the wheels or tracks on the ground.
triAssertNear [vaUaz select 1, 0, 0.02]
triAssertNear [vaUral select 1, 0, 0.02]
triAssertNear [vaM113 select 1, 0, 0.02]
triAssertNear [vaT72 select 1, 0, 0.02]

// The recipe from the guideline gives the wheel height, on the ground and 5 m up.
triAssertNear [vaUaz select 2, 0, 0.02]
triAssertNear [vaT72 select 2, 0, 0.02]
triAssertNear [vaUaz select 4, 5, 0.02]
triAssertNear [vaUaz select 5, 5, 0.02]
triAssertNear [vaT72 select 5, 5, 0.02]
triAssertNear [(vaUaz select 3) - (vaUaz select 0), 5, 0.02]

// setPosASL writes the point getPosASL reads, so the pair does not move anything.
triAssertNear [vaUaz select 6, 0, 0.002]
triAssertNear [vaT72 select 6, 0, 0.002]

triEndTest
