// Issue #222: infantry ordered at speed mode LIMITED walks, as a group.
//
//   iwA  a mission.sqm group on a group `move` (worked before, the control)
//   iwB  a createGroup/createUnit group on a group `move`
//   iwC  a createGroup/createUnit group on a runtime waypoint
//   iwD  LIMITED, then doMove to every man
//   iwE  doMove to every man, then LIMITED
//   iwF  doMove at the default speed: still jogs
//
// iwB and iwC used to stand still: createUnit never selected a leader for the group's main
// subgroup, and orders steer only a selected leader. iwD and iwE used to jog at about
// 2.8 m/s: doMove puts the men in a fresh subgroup, which started at speed NORMAL.
//
// The ground is the flat airfield apron on Malden, lanes 20 m apart, 200 m straight north.

iwMake = { private ["_g", "_x0", "_i"]; _x0 = _this; _g = createGroup west; _i = 0; while {_i < 4} do {"SoldierWB" createUnit [[_x0 + 3 * _i, 9600 - 3 * _i, 0], _g, "", 0.6, "PRIVATE"]; _i = _i + 1}; _g }
iwA = group iwA1
iwB = 7920 call iwMake
iwC = 7940 call iwMake
iwD = 7960 call iwMake
iwE = 7980 call iwMake
iwF = 8000 call iwMake
triAssertEq [({(count (units _x)) == 4} count [iwA, iwB, iwC, iwD, iwE, iwF]), 6]

{ _x setBehaviour "SAFE" } forEach [iwA, iwB, iwC, iwD, iwE, iwF]
{ _x setSpeedMode "LIMITED" } forEach [iwA, iwB, iwC, iwD]
iwA move [7900, 9800, 0]
iwB move [7920, 9800, 0]
iwW = iwC addWaypoint [[7940, 9800, 0], 0]; iwW setWaypointSpeed "LIMITED"; iwW setWaypointBehaviour "SAFE"; iwW setWaypointType "MOVE"
{ _x doMove [7960, 9800, 0] } forEach (units iwD)
{ _x doMove [7980, 9800, 0] } forEach (units iwE)
iwE setSpeedMode "LIMITED"
{ _x doMove [8000, 9800, 0] } forEach (units iwF)

// -- measure 20 s of steady going, after the men have started and formed up -------------
iwT = time
triSimUntil { time > iwT + 15 }
iwMen = []; iwPos = []; { { iwMen = iwMen + [_x]; iwPos = iwPos + [getPos _x] } forEach (units _x) } forEach [iwA, iwB, iwC, iwD, iwE, iwF]
iwT = time
triSimUntil { time > iwT + 20 }
iwSec = time - iwT
iwPace = []; iwI = 0; while {iwI < (count iwMen)} do {iwPace = iwPace + [((getPos (iwMen select iwI)) distance (iwPos select iwI)) / iwSec]; iwI = iwI + 1}
logInfo format ["infantry walk: pace in m/s, four men per group: %1", iwPace]

// walking is about 1.46 m/s, the jog about 2.83 m/s; a man closing up in formation may jog a little
iwWalks = { private ["_n", "_i"]; _n = 0; _i = 4 * _this; while {_i < 4 * _this + 4} do {if (((iwPace select _i) > 1.0) and ((iwPace select _i) < 2.0)) then {_n = _n + 1}; _i = _i + 1}; _n }
triAssertEq [(0 call iwWalks), 4]
triAssertEq [(1 call iwWalks), 4]
triAssertEq [(2 call iwWalks), 4]
triAssertEq [(3 call iwWalks), 4]
triAssertEq [(4 call iwWalks), 4]
triAssertGe [(iwPace select 20), 2.3]

triEndTest
