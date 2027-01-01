// A scripted forward key must walk the first-person player, and the three
// things that hold him still must each be the one we think it is (#226):
//   - a raised weapon does not: he walks at once;
//   - raising the weapon off his back does, for about 2 s. The key stays down
//     through it, so he walks off by himself when the weapon is up;
//   - a mission camera (cameraEffect) does, until it is terminated.
// Film takes follow the same recipe, see "First-person takes" in
// experiments/lebanon80-promo/README.md.
// Scancodes: forward W 26, look-centre numpad 5 93.
triSetLanguage "English"
triSimUntil { alive player }
triSetFixedStep 0.0333333
player setPos [7500, 5700, 0]
triSimFrames 30

// Heading. While the mouse is the turning control the aim stays put in the
// world and the body turns back toward it after a setDir. A tap on look-centre
// makes the keyboard the turning control, and the setDir holds.
triKeyDown 93
triSimFrames 3
triKeyUp 93
triSimFrames 3
player setDir 90
triSimFrames 60
triAssertNear [getDir player, 90, 1]

// Weapon raised: he walks at once.
triAssertEq [getMove player, "combat"]
fpFrom = getPos player
triKeyDown 26
triSimFrames 60
triAssertGt [player distance fpFrom, 4]
triAssertNear [getDir player, 90, 1]
triKeyUp 26
triSimFrames 45

// Weapon on his back, then raised with the key already down.
player action ["WEAPONONBACK", player]
triSimUntil { (getMove player) == "stand" }
triSimFrames 90
player action ["WEAPONINHAND", player]
triSimFrames 3
fpFrom = getPos player
triKeyDown 26
triSimFrames 30
triAssertLt [player distance fpFrom, 0.5]
triSimFrames 90
triAssertEq [getMove player, "combatrunf"]
triAssertGt [player distance fpFrom, 4]
triKeyUp 26
triSimFrames 45

// A mission camera holds him; ending it lets the held key through.
fpCam = "camera" camCreate [7500, 5650, 20]
fpCam cameraEffect ["internal", "back"]
triSimFrames 10
fpFrom = getPos player
triKeyDown 26
triSimFrames 60
triAssertLt [player distance fpFrom, 0.5]
fpCam cameraEffect ["terminate", "back"]
triSimFrames 60
triAssertGt [player distance fpFrom, 4]
triKeyUp 26
triEndTest
