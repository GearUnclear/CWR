// ============================================================================
//  Guerrilla Mode deep undercover - an observer who looks the other way must
//  not identify a weapon (issue #135).
//    TrackTargets computes visibility from the line of sight alone. Passed on
//    raw, it let a sentry "see" the rifle of a man standing behind his back.
//    Same stage and isolation as guerrilla_undercover_rules:
//      1. the East observer faces the UNARMED player: known, civilian;
//      2. the observer turns his back, the player takes a rifle 12 m
//         behind him (inside the 20 m notice radius, where slung or in
//         hands both expose): nothing is seen, the status stays clean over a window;
//      3. control: the observer turns round - compromised (status 2).
// ============================================================================

triSimUntil { GM_LIB_READY }
triSimUntil { gmUndercover }
triSimUntil { captive player }

GM_COMP_ALIVE = [false]
GM_QRF_TICK = 999999
{deleteVehicle _x} forEach ((units group player) - [player])
bbT0 = time
triSimUntil { time > bbT0 + 6 }
{deleteVehicle _x} forEach ((units group player) - [player])

player allowDammage false
bbOut = gmZoneIndex "Outpost"
triAssertGe [bbOut, 0]
triSimUntil { gmGarrisonSpawned bbOut }

removeAllWeapons player
bbPos = [7500, 5700, 0]
player setPos bbPos
player setDir 270

// -- observer 12 m west, facing the player -------------------------------------
bbGrp = createGroup east
"SoldierEB" createUnit [[(bbPos select 0) - 12, bbPos select 1, 0], bbGrp, "bbObs = this", 0.5, "PRIVATE"]
triSimUntil { (count units bbGrp) >= 1 }
bbGrp setCombatMode "BLUE"
bbObs disableAI "MOVE"
bbObs stop true
bbObs setDir 90

// ---- phase 1: seen and known, unarmed => civilian ----------------------------
triSimUntil { (bbObs knowsAbout player) >= 1.5 }
triAssertEq [gmUndercoverStatus, 0]

// ---- phase 2: rifle behind his back => nothing seen --------------------------
bbObs setDir 270
bbT0 = time
triSimUntil { time > bbT0 + 3 }
player addMagazine "AK47"
player addWeapon "AK47"
player selectWeapon "AK47"
bbT0 = time
triSimUntil { time > bbT0 + 20 }
// he really did look away all along (within 30 degrees of west)
triAssertLt [abs ((getDir bbObs) - 270), 30]
triAssertEq [gmUndercoverStatus, 0]
triAssertEq [gmUndercoverWitnesses, 0]

// ---- phase 3: he turns round => identified -----------------------------------
bbObs setDir 90
triSimUntil { gmUndercoverStatus == 2 }

player allowDammage true
triEndTest
