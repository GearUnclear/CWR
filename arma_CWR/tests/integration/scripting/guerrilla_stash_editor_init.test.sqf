// A stash registered from an editor init field stays registered (issue #132).
//
// World::InitVehicles used to clear the StashRegistry after it had run the
// object init expressions, so `gmStashRegister this` in an init field set the
// keep-when-empty flag but lost its row before the first frame. The registry
// is now cleared before any unit or object is created.
//
// Broken-state delta: stashInitCount reads 1 (the row was there while the init
// field ran) and gmStashCount reads 0.

triSimUntil { time >= 1 }

// the init field ran and the command accepted the holder
triAssert [not (isNil "stashInitCount")]
triAssertEq [stashInitCount, 1]
triAssert [not (isNull stashInitObj)]

// mission init kept the row, and it points at that holder
triAssertEq [gmStashCount, 1]
triAssert [((gmStash 0) select 0) == stashInitObj]

// the flag and the registry agree: emptying the holder keeps both
triAssert ["M16" in (weaponCargo stashInitObj)]
stashInitObj removeWeaponCargo "M16"
triSimFrames 10
triAssertEq [(count (weaponCargo stashInitObj)), 0]
triAssert [not (isNull stashInitObj)]
triAssertEq [gmStashCount, 1]

triEndTest
