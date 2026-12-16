// GUERRILLA -> Abel -> the WhiteShirtRebellion preset as the resistance
// (issue #237), on the official Remaster with UD installed, no mod mounted.
// The preset is plain data, so this proves that picking it is enough: the
// menu offers it, the player wears its body, recruits and companions come out
// of it, and every one of its bodies spawns armed on Remaster data.

triSetLanguage "English"
triSimUntil { triGameMode == 2 }
triAssertEq [(triDisplay), 0]

triAssertEq [(triClick 120), true]
triAssertEq [(triDisplay), 76]
triAssertEq [(triSelectListByData [101, "Abel"]), true]
triAssertEq [(triControlText 151), "RESISTANCE: GUER"]
triClick 151
// a greyed row would carry the suffix " (not in loaded data)"
triAssertEq [(triControlText 151), "RESISTANCE: WhiteShirtRebellion"]
// the preview mannequin found the body's model
triAssertEq [(triGetControlVisible 154), "1"]
triScreenshot "01_new_game_white_shirts"
triClick 1
triSimUntil { alive player }

triAssertEq [gmSelResistance, "WhiteShirtRebellion"]
triAssertEq [(gmResistanceSide), "GUER"]
triAssertEq [(gmFactionValue ["GUER", "displayName"]), "White Shirt Rebellion"]
triAssertEq [(typeOf player), "UDWhiteShirtFighter"]
triAssertEq [(format ["%1", side player]), "GUER"]
triAssertEq [(gmFactionTierClass ["GUER", 1]), "UDWhiteShirtFighter"]
triAssertEq [(gmFactionTierClass ["GUER", 4]), "UDWhiteShirtVeteran"]

// the shared core hands the preset's bodies out with no special case
triSimUntil { GM_LIB_READY }
triSimUntil { format ["%1", GM_RECRUIT_FIGHTER] == "UDWhiteShirtFighter" }
triSimUntil { format ["%1", GM_RECRUIT_SPEC] == "UDWhiteShirtMG" }
triSimUntil { format ["%1", GM_COMP_CLASS] == "UDWhiteShirtFighter" }
triSimUntil { not (isNull (GM_COMP_OBJ select 0)) }
triAssertEq [(typeOf (GM_COMP_OBJ select 0)), "UDWhiteShirtFighter"]

// every body of the preset spawns, with its own gun in hand
WS_POS = getPos player
WS_FN = { _this createUnit [WS_POS, group player, "WS_U = this"]; primaryWeapon WS_U }
triAssertEq [("UDWhiteShirtFighter" call WS_FN), "AK47CZ"]
triAssertEq [("UDWhiteShirtVeteran" call WS_FN), "FAL"]
triAssertEq [("UDWhiteShirtHunter" call WS_FN), "Kozlice"]
triAssertEq [("UDWhiteShirtLeader" call WS_FN), "AK47"]
triAssertEq [("UDWhiteShirtMG" call WS_FN), "PK"]
triAssertEq [("UDWhiteShirtMedic" call WS_FN), "AK47CZ"]
triAssertEq [("UDWhiteShirtAT" call WS_FN), "AK47CZ"]
triAssertEq [(secondaryWeapon WS_U), "RPGLauncher"]
// the slots hold the whole load: four rifle magazines and three rockets
triAssertEq [(count (magazines WS_U)), 7]
triSimFrames 60
triScreenshot "02_white_shirts_in_mission"

triEndTest
