// ============================================================================
//  gmRoadPath and Traffic on LoBo Lebanon80 (issue #221).
//  The coast highway is laid with 62.5 m pieces (lobo_ob asf50_125), longer
//  than a 50 m land square: the road net used to break every fourth piece, so
//  the highway was a string of 250 m stubs.
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { alive player }

// -- the Ghajar east road -----------------------------------------------------
rlEast = gmRoadPath [[14111, 11097, 0], [14536, 11097, 0]]
triAssertGe [count rlEast, 10]

// -- the coast highway, about 4.5 km ------------------------------------------
rlFrom = [7835, 6874, 0]
rlTo = [9601, 10716, 0]
rlCoast = gmRoadPath [rlFrom, rlTo]
triAssertGe [count rlCoast, 50]
triAssertGe [25, (rlCoast select 0) distance rlFrom]
triAssertGe [25, (rlCoast select ((count rlCoast) - 1)) distance rlTo]

// -- Ghajar to Marjayoun, past the AI's 100-link hop ----------------------------
triAssertGe [count (gmRoadPath [[14121, 11260, 0], [13044, 12173, 0]]), 100]

// -- Traffic: a civilian car from Tyre gets on the highway and drives -----------
rlTyre = gmZoneIndex "Tyre"
triAssertGe [rlTyre, 0]
rlPos = (gmZone rlTyre) select 8
player setPos [rlPos select 0, (rlPos select 1) - 400, 0]
triSimFrames 5
rlCar = gmTrafficForceSpawn ["civ", rlTyre]
logInfo format ["road path: Tyre car %1 diag %2", rlCar, gmTrafficDiag]
triAssertEq [(format ["%1", isNull rlCar]), "false"]
triAssertGe [count (gmRoadNearest (getPos rlCar)), 3]
rlP0 = getPos rlCar
triSimUntil { ((getPos rlCar) distance rlP0) >= 15 }

triEndTest
