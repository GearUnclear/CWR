// ============================================================================
//  Vehicle MG depression (UD CfgUDTurretLimits, guerrilla-mode/config/
//  ud-turret-limits.hpp).
//
//  A stock JeepMG's M2 stopped at -5 deg, so men within about 14 m (standing)
//  or 22 m (prone) were under its arc and the gunner fired over their heads.
//  This runs two plain AI fights on flat ground (Malden airfield): a JeepMG,
//  then an M113, each with a lone gunner and nothing scripted on him except
//  COMBAT / RED and a reveal of four unarmed EAST men 8 to 15 m in front.
//  The enemies are held in place (disableAI "MOVE"); two stand, two lie down.
//
//  Every round is measured from the bullet itself (Fired handler): its
//  elevation from its own velocity, and the elevation it needed to reach the
//  enemy nearest its bearing (aim point 1.2 m for a standing man, 0.3 m prone).
//  Lines tagged "MGDEP" go to the game log.
//
//  PASS: the jeep gunner fires rounds steeper than -7 deg and kills at least
//  three of the four men, one of them prone; the M113 gunner fires steeper than
//  -12.5 deg and kills all four. Stock arcs, measured 2026-12-09: the jeep
//  (-5 deg) kills the two standing men and then puts about 245 rounds over the
//  head of the prone man at 8 m, whose line is -9 deg; the M113 (-12 deg)
//  kills three and never engages the prone man at 7 m (line -15 deg).
// ============================================================================

triSimUntil { alive player }
player setCaptive true
createCenter east
createCenter west

MGLOG = []
MGN = 0
MGFOES = []
MGAIMH = []
MGTAG = ""

// One Fired handler body, shared by both vehicles.
MGF = { private ["_o", "_vel", "_h", "_el", "_brg", "_p", "_i", "_best", "_bd", "_need", "_dist", "_q", "_b", "_d", "_dx", "_dy"]; _o = nearestObject [_this select 0, _this select 4]; if (!(isNull _o)) then { _vel = velocity _o; _h = sqrt (((_vel select 0) * (_vel select 0)) + ((_vel select 1) * (_vel select 1))); _el = (_vel select 2) atan2 _h; _brg = (_vel select 0) atan2 (_vel select 1); _p = getPosASL _o; _best = -1; _bd = 1e9; _i = 0; while "_i < count MGFOES" do { if (alive (MGFOES select _i)) then { _q = getPosASL (MGFOES select _i); _b = ((_q select 0) - (_p select 0)) atan2 ((_q select 1) - (_p select 1)); _d = abs (_b - _brg); if (_d > 180) then { _d = 360 - _d }; if (_d < _bd) then { _bd = _d; _best = _i } }; _i = _i + 1 }; _need = -99; _dist = -1; if (_best >= 0) then { _q = getPosASL (MGFOES select _best); _dx = (_q select 0) - (_p select 0); _dy = (_q select 1) - (_p select 1); _dist = sqrt ((_dx * _dx) + (_dy * _dy)); _need = (((_q select 2) + (MGAIMH select _best)) - (_p select 2)) atan2 _dist }; MGN = MGN + 1; MGLOG = MGLOG + [[_el, _need, _dist, _best]]; logInfo format ["MGDEP %1 round %2 t %3 el %4 need %5 dist %6 foe %7 brgErr %8", MGTAG, MGN, time, _el, _need, _dist, _best, _bd] } }

// Spawns [class, x, y]: the vehicle facing north with a lone WEST gunner, and
// four unarmed EAST men in front of it, held in place.
MGSETUP = { private ["_cls", "_x0", "_y0", "_g", "_e", "_offs", "_i", "_o"]; _cls = _this select 0; _x0 = _this select 1; _y0 = _this select 2; MGTAG = _cls; MGLOG = []; MGN = 0; MGVEH = _cls createVehicle [_x0, _y0, 0]; MGVEH setDir 0; MGVEH setPos [_x0, _y0, 0]; _g = createGroup west; "SoldierWB" createUnit [[_x0 - 4, _y0 - 4, 0], _g, "", 0.7, "SERGEANT"]; MGGUN = (units _g) select 0; MGGUN moveInGunner MGVEH; _e = createGroup east; _offs = [[0, 8, "UP", 1.2], [4, 9, "DOWN", 0.3], [-5, 11, "UP", 1.2], [2, 14.5, "DOWN", 0.3]]; _i = 0; while "_i < 4" do { _o = _offs select _i; "SoldierEB" createUnit [[_x0 + (_o select 0), _y0 + (_o select 1), 0], _e, "", 0.5, "PRIVATE"]; _i = _i + 1 }; MGFOES = units _e; MGAIMH = []; _i = 0; while "_i < 4" do { _o = _offs select _i; removeAllWeapons (MGFOES select _i); (MGFOES select _i) disableAI "MOVE"; (MGFOES select _i) setUnitPos (_o select 2); (MGFOES select _i) setDir 180; MGAIMH = MGAIMH + [_o select 3]; _i = _i + 1 } }

MGGO = { MGVEH addEventHandler ["Fired", { _this call MGF }]; (group MGGUN) setBehaviour "COMBAT"; (group MGGUN) setCombatMode "RED"; { MGGUN reveal _x } forEach MGFOES; MGT0 = time }

// Summary: rounds, steepest round, rounds that went more than 2 deg above the
// line they needed (over the man's head), kills. Then clear the stage.
MGSUM = { MGMIN = 99; MGHIGH = 0; { if ((_x select 0) < MGMIN) then { MGMIN = _x select 0 }; if ((_x select 1) > -90 && ((_x select 0) > ((_x select 1) + 2))) then { MGHIGH = MGHIGH + 1 } } forEach MGLOG; MGKILLS = "!(alive _x)" count MGFOES; MGPRONE = ("!(alive _x)" count [MGFOES select 1, MGFOES select 3]); logInfo format ["MGDEP %1 summary rounds %2 minEl %3 overHead %4 kills %5 of 4 proneKills %6 of 2 gunnerAlive %7", MGTAG, MGN, MGMIN, MGHIGH, MGKILLS, MGPRONE, alive MGGUN] }

MGCLEAR = { { deleteVehicle _x } forEach (crew MGVEH); deleteVehicle MGVEH; { deleteVehicle _x } forEach MGFOES }

// ---- 1. JeepMG -------------------------------------------------------------
["JeepMG", 7900, 10450] call MGSETUP
triSimUntil { (count MGFOES) == 4 && (gunner MGVEH) == MGGUN }
triSimFrames 30
call MGGO
triSimUntil { (time > MGT0 + 40) || (("alive _x" count MGFOES) == 0) }
call MGSUM
MGJEEP = [MGN, MGMIN, MGKILLS, MGPRONE]
call MGCLEAR
triSimFrames 10
triAssertGe [MGJEEP select 0, 1]
triAssertLe [MGJEEP select 1, -7]
triAssertGe [MGJEEP select 2, 3]
triAssertGe [MGJEEP select 3, 1]

// ---- 2. M113 (tracked, cupola .50) -----------------------------------------
["M113", 7900, 10800] call MGSETUP
triSimUntil { (count MGFOES) == 4 && (gunner MGVEH) == MGGUN }
triSimFrames 30
call MGGO
triSimUntil { (time > MGT0 + 40) || (("alive _x" count MGFOES) == 0) }
call MGSUM
MGM113 = [MGN, MGMIN, MGKILLS, MGPRONE]
call MGCLEAR
triSimFrames 10
triAssertGe [MGM113 select 0, 1]
triAssertLe [MGM113 select 1, -12.5]
triAssertGe [MGM113 select 2, 4]
triAssertGe [MGM113 select 3, 2]

triEndTest
