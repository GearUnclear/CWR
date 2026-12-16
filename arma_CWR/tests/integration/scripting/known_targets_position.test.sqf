// ============================================================================
//  knownTargets positions (issue #105)
//  t1  right after `reveal`, in the same script tick, the entry holds the
//      position the group remembers. It used to read [0,0,0] until the first
//      radio report.
//  t2  the target moves away while the group cannot see it: the entry keeps
//      the remembered position and never follows the live object.
//  Full fog keeps the observer from sighting the player. The player stays a few
//  hundred metres away because a group forgets targets beyond tactical range.
// ============================================================================

triSimUntil { alive player }
player allowDammage false
0 setFog 1
player setPos [7600, 6200, 0]

ktGrp = createGroup east
"SoldierEB" createUnit [[7515, 5790, 0], ktGrp, "ktObs = this", 0.2, "PRIVATE"]
triSimUntil { !(isNil "ktObs") }
ktObs stop true
triSimFrames 20

// [x, y] of grp's entry for tgt, [-1, -1] without one
ktPosOf = {ktL = knownTargets (_this select 0); ktR = [-1, -1]; ktI = 0; while {ktI < (count ktL)} do {ktE = ktL select ktI; if ((ktE select 0) == (_this select 1)) then {ktR = [(ktE select 3) select 0, (ktE select 3) select 1]}; ktI = ktI + 1}; ktR}
ktDist = {(abs (((_this select 0) select 0) - ((_this select 1) select 0))) + (abs (((_this select 0) select 1) - ((_this select 1) select 1)))}

// ---- t1: same tick as the reveal --------------------------------------------
triAssertEq [(([ktGrp, player] call ktPosOf) select 0), -1]
call {ktOld = getPos player; ktGrp reveal player; ktNow = [ktGrp, player] call ktPosOf}
triAssertLt [([ktNow, ktOld] call ktDist), 5]

// ---- t2: moved out of sight, the memory stays -------------------------------
player setPos [7600, 6500, 0]
triAssertGt [([getPos player, ktOld] call ktDist), 250]
triAssertLt [([[ktGrp, player] call ktPosOf, ktOld] call ktDist), 5]
ktT0 = time
triSimUntil { time > ktT0 + 10 }
triAssertLt [([[ktGrp, player] call ktPosOf, ktOld] call ktDist), 5]

triEndTest
