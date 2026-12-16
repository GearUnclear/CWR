// Issue #251. Two stock civilians, each in his own group, facing north.
//   ksA: switchMove "EffectStandTalk", released with switchMove "", then 0.9 s
//        later kjSteer to a point 2.5 m ahead (radius 0.4, rate 0.3, as the
//        whoiswho scene asked). Before the fix the released talk move went
//        back to the head of the external queue and the AI pilot (where
//        kjSteer is applied) never ran for him.
//   ksB: never in a scripted move; kjSteer to a point 1.5 m ahead with the
//        same radius. Before the fix the asked radius was floored at 1 m
//        and he stopped 0.67 m short.
triSimUntil { alive player }
player allowDammage false
player setCaptive true
player setPos [7500, 5690, 0]
createCenter civilian
ksGa = createGroup civilian
ksGb = createGroup civilian
ksA = objNull
ksB = objNull
"Civilian" createUnit [[7500, 5700, 0], ksGa, "ksA = this", 0.5, "PRIVATE"]
"Civilian" createUnit [[7510, 5700, 0], ksGb, "ksB = this", 0.5, "PRIVATE"]
triSimFrames 5
triAssert [!(isNull ksA)]
triAssert [!(isNull ksB)]
ksA setDir 0
ksB setDir 0
ksA setPos [7500, 5700, 0]
ksB setPos [7510, 5700, 0]
ksT = time
triSimUntil { time > ksT + 2 }
ksA switchMove "EffectStandTalk"
ksT = time
triSimUntil { time > ksT + 3 }
logInfo format ["KJSR talk move %1", getMove ksA]
ksA switchMove ""
ksT = time
triSimUntil { time > ksT + 0.9 }
ksA0 = getPos ksA
ksB0 = getPos ksB
ksDist = { sqrt ((((_this select 0) select 0) - ((_this select 1) select 0)) ^ 2 + (((_this select 0) select 1) - ((_this select 1) select 1)) ^ 2) }
logInfo format ["KJSR released move %1 at %2", getMove ksA, ksA0]
triAssert [kjSteer [ksA, [ksA0 select 0, (ksA0 select 1) + 2.5, 0], "walk", 0.4, 0.3]]
triAssert [kjSteer [ksB, [ksB0 select 0, (ksB0 select 1) + 1.5, 0], "walk", 0.4, 0.3]]
ksT = time
triSimUntil { (((kjSteerState ksA) select 1) && ((kjSteerState ksB) select 1)) || (time > ksT + 15) }
ksMovedA = [getPos ksA, ksA0] call ksDist
ksMovedB = [getPos ksB, ksB0] call ksDist
logInfo format ["KJSR after %1 s: A moved %2 state %3 move %4; B moved %5 state %6", time - ksT, ksMovedA, kjSteerState ksA, getMove ksA, ksMovedB, kjSteerState ksB]
triAssertGt [ksMovedA, 1.5]
triAssertGt [ksMovedB, 1.1]
triAssert [(kjSteerState ksA) select 1]
triAssert [(kjSteerState ksB) select 1]
kjSteerStop ksA
kjSteerStop ksB
triEndTest
