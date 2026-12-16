// Issue #250: a parked Su25 crewed by an AI pilot with disableAI "MOVE" and
// the engine on must stay where it is. Before the fix the plane's own ground
// state machine (TaxiIn -> Takeoff) never read the disabled-AI mask, so the
// pilot taxied off anyway. A second, identical jet WITHOUT disableAI "MOVE"
// is the control: it must start moving, or the hold assert proves nothing.
//
// Stage: the Abel (Malden) airfield parking row at x 8000. It is flat; on a
// slope even a braked jet creeps a little.
// Positions are read after a 3 s settle, so the drop from createVehicle onto
// the gear does not count. Moves are measured on the map (x, y) only: object
// "distance" to a getPos array mixes in the jet's height above ground. Pilots
// are BLUE / CARELESS so nobody fires.

ppMoved = {sqrt ((((getPos (_this select 0)) select 0) - ((_this select 1) select 0)) ^ 2 + (((getPos (_this select 0)) select 1) - ((_this select 1) select 1)) ^ 2)}

ppGrpHeld = createGroup east
"SoldierEPilot" createUnit [[8010, 9995, 0], ppGrpHeld]
ppPilotHeld = (units ppGrpHeld) select 0
ppHeld = "Su25" createVehicle [8000, 9995, 0]
ppHeld setDir 270
ppPilotHeld moveInDriver ppHeld
ppPilotHeld disableAI "MOVE"
ppPilotHeld setBehaviour "CARELESS"
ppPilotHeld setCombatMode "BLUE"
ppHeld engineOn true

ppGrpFree = createGroup east
"SoldierEPilot" createUnit [[8010, 10049, 0], ppGrpFree]
ppPilotFree = (units ppGrpFree) select 0
ppFree = "Su25" createVehicle [8000, 10049, 0]
ppFree setDir 270
ppPilotFree moveInDriver ppFree
ppPilotFree setBehaviour "CARELESS"
ppPilotFree setCombatMode "BLUE"
ppFree engineOn true

triSimFrames 5
triAssertEq [count crew ppHeld, 1]
triAssertEq [count crew ppFree, 1]

ppT0 = time
triSimUntil { time > ppT0 + 3 }
ppHeld0 = getPos ppHeld
ppFree0 = getPos ppFree

ppT0 = time
triSimUntil { time > ppT0 + 20 }

// control: the free jet's pilot taxis off on his own
triAssertGt [[ppFree, ppFree0] call ppMoved, 3]
// the held jet stays parked
triAssertLt [[ppHeld, ppHeld0] call ppMoved, 1]
triAssertLt [abs (speed ppHeld), 1]
triEndTest
