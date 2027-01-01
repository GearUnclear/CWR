// Issue #244: a hard ground contact arms a timed explosion 0.5 to 3 s ahead on
// an aircraft. That explosion used to ignore allowDammage false, so a protected
// plane or helicopter still blew up.
//
// All four aircraft are driven into the ground again and again, the way a script
// that keys setVelocity does it. The unprotected one of each pair is the control:
// it must die, which proves the contacts really were fatal crashes.

triSimUntil { alive player }

udSafeJet = "Su25" createVehicle [7500, 5700, 0]
udControlJet = "Su25" createVehicle [7500, 5900, 0]
udSafeHeli = "UH60" createVehicle [7500, 6100, 0]
udControlHeli = "UH60" createVehicle [7500, 6300, 0]
udAll = [udSafeJet, udControlJet, udSafeHeli, udControlHeli]
triSimUntil { ({alive _x} count udAll) == 4 }
udSafeJet allowDammage false
udSafeHeli allowDammage false
triSimFrames 60

triSimUntil { {_x setVelocity [0, 0, -60]} forEach udAll; !(alive udControlJet) && !(alive udControlHeli) }

// the longest crash fuse is 3 s
udCrashTime = time
triSimUntil { time > (udCrashTime + 4) }
triAssertEq [(alive udSafeJet), true]
triAssertEq [(getDammage udSafeJet), 0]
triAssertEq [(alive udSafeHeli), true]
triAssertEq [(getDammage udSafeHeli), 0]

triEndTest
