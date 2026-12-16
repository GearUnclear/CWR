// Static props: setPos places the model's authored origin, getPos reads the
// centre of its bounding box (issue #232).
//
// Entity::PlaceOnSurface (Simul.cpp) adds orientation * BoundingCenter() to the
// setPos point for a Static() object, and Object::WorldPosition is that centre.
// The official Remaster 3.05 PoseidonGame.exe passes this test too, so this is
// behaviour to keep: see agent_guidelines/static-prop-positions.md.
// WireFence is a stock fence whose origin is not its centre.
//
// Trident evals each statement on its own, so everything shared is a global.

triSimUntil { time >= 1 }
triSimUntil { alive player }

spX = 8151
spY = 3148
spFence = "WireFence" createVehicle [spX, spY, 0]

// --- getPos is off the setPos point by a per-model offset ---------------------
spFence setDir 0
spFence setPos [spX, spY, 0]
spDx = (getPos spFence select 0) - spX
spDy = (getPos spFence select 1) - spY
triAssertGt [(spDx * spDx) + (spDy * spDy), 0.09]

// --- setDir turns the prop about that centre, so getPos does not move ---------
spFence setDir 90
triAssertNear [(getPos spFence select 0) - spX, spDx, 0.01]
triAssertNear [(getPos spFence select 1) - spY, spDy, 0.01]

// --- setPos at the new heading: the offset is fixed in the model's own axes ---
// Local (x, y) points at (x, y) for heading 0 and at (y, -x) for heading 90.
spFence setPos [spX, spY, 0]
triAssertNear [(getPos spFence select 0) - spX, spDy, 0.01]
triAssertNear [(getPos spFence select 1) - spY, 0 - spDx, 0.01]

// --- feeding getPos back to setPos moves the prop by the offset again ---------
spFence setPos (getPos spFence)
triAssertNear [(getPos spFence select 0) - spX, 2 * spDy, 0.02]
triAssertNear [(getPos spFence select 1) - spY, 0 - (2 * spDx), 0.02]

// --- the ASL pair uses the centre on both sides, so it round-trips ------------
spAsl = getPosASL spFence
spFence setPosASL spAsl
triAssertNear [getPosASL spFence select 0, spAsl select 0, 0.001]
triAssertNear [getPosASL spFence select 1, spAsl select 1, 0.001]
triAssertNear [getPosASL spFence select 2, spAsl select 2, 0.001]

// --- control: a soldier is not static and reads back where it was put ---------
player setPos [spX, spY + 40, 0]
triAssertNear [getPos player select 0, spX, 0.05]
triAssertNear [getPos player select 1, spY + 40, 0.05]

triEndTest
