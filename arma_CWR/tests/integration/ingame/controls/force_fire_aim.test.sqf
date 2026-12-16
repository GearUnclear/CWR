// A pending scripted `fire` request for a weapon that is NOT selected must not
// take the mouse aim away from the player (issue #140).
//
// The in-game UI stops its cursor aim while a forced shot is raising the gun.
// Only the selected weapon is ever serviced, so a request for another weapon
// used to block the cursor aim for as long as the mismatch lasted. With the
// mouse driving the gun, aiming far to the side turns the whole body, so the
// body heading shows whether the cursor aim still reaches the soldier.

triSimUntil { alive player }
triSimFrames 10
triAssertEq [triCamView, "INTERNAL"]

// The default kit fills every magazine slot, so start from an empty one.
ffKit = { removeAllWeapons player; player addMagazine "M16"; player addMagazine "LAWLauncher"; player addWeapon "M16"; player addWeapon "LAWLauncher" }
call ffKit
player selectWeapon "M16"
triSimFrames 60
ffRifle = player ammo "M16"
triAssertGt [ffRifle, 0]
triAssertEq [player ammo "LAWLauncher", 1]

// Degrees between the stored heading and the current one, 0..180.
ffTurned = { ffD = abs ((getDir player) - ffDir0); if (ffD > 180) then { 360 - ffD } else { ffD } }

// Each push turns a free-aiming soldier about 12 degrees, so four give about 48.
// More than about 14 would pass half a circle and make the result meaningless.

// ---- control: no request, the mouse turns the soldier
ffDir0 = getDir player
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triSimFrames 60
ffTurnControl = call ffTurned
triAssertGt [ffTurnControl, 30]

// ---- 1. request for the loaded weapon that is not selected
player fire "LAWLauncher"
triSimFrames 60
triAssertEq [player ammo "LAWLauncher", 1]
ffDir0 = getDir player
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triSimFrames 60
ffTurnUnselected = call ffTurned
triAssertGt [ffTurnUnselected, 30]
triAssertEq [player ammo "M16", ffRifle]
triAssertEq [player ammo "LAWLauncher", 1]

// ---- 2. the request is kept: selecting its weapon fires it
player selectWeapon "LAWLauncher"
triSimUntil { (player ammo "LAWLauncher") == 0 }

// ---- 3. switch away from the weapon while its request is pending
call ffKit
player selectWeapon "LAWLauncher"
triSimFrames 60
triAssertEq [player ammo "LAWLauncher", 1]
call { player fire "LAWLauncher"; player selectWeapon "M16" }
triSimFrames 60
triAssertEq [player ammo "LAWLauncher", 1]
ffDir0 = getDir player
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triMouseDelta [60, 0]
triSimFrames 10
triSimFrames 60
ffTurnSwitched = call ffTurned
triAssertGt [ffTurnSwitched, 30]
triAssertEq [player ammo "LAWLauncher", 1]

triEndTest
