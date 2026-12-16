# `getPos` on a static prop is not the `setPos` point

Verified 2026-12-15 against `main` at `194105cf`, Bohemia's source release 3.05
(`upstream/main`, `ffc61838`) and the official 3.05 `PoseidonGame.exe`. Issue
#232. Paths are relative to `arma_CWR/`.

## Symptom

`prop setPos P` followed by `getPos prop` returns a point some distance from `P`.
The distance and direction differ per model and turn with the prop.

| Class | Distance | Where measured |
| --- | --- | --- |
| `WireFence` (stock) | 0.36 m | Abel, the test below |
| `Wire` (stock) | 0.5 m | Abel, 2026-11-30 |
| `Fence` (stock) | 1.2 m | Abel, 2026-11-30 |
| `MAP_Barrier` (@LoBo) | 1.00 m along local -x | Lebanon80, 2026-11-30, three headings |

Scripts that do maths from `getPos` are off by that much. In the case that led to
the issue, a swinging barrier turned about the wrong point and slid over the road.

## Cause

The two commands use different points of the model.

- When a model loads, its vertices are shifted so the bounding-box centre is at
  zero. The shift is kept as `BoundingCenter()` (`LODShape::CalculateBoundingSphere`,
  `engine/Poseidon/Graphics/Rendering/Shape/ShapeLOD.cpp:225`). The object's
  position is therefore the centre of its box.
- `setPos` calls `PlaceOnSurface`. For a static object this adds
  `orientation * BoundingCenter()` in all three axes, which puts the model's
  **authored origin** on the given point (`Entity::PlaceOnSurface`,
  `engine/Poseidon/World/Simulation/Simul.cpp:1252`).
- `getPos` returns the object's position, the **box centre** (`ObjGetPos`,
  `engine/Poseidon/Game/Commands/GameStateExtGrp.cpp:1586`).

Static here means `Object::Static()`: classes built on `Building`, such as
`simulation="house"`, which covers most fences, walls, barriers and houses.
Soldiers, vehicles and `thing` objects are not static. For them only the height
is adjusted, so x and y read back as given.

## This is Bohemia's behaviour, not ours

The x and y maths is the same in the 3.05 source. The official 3.05 binary, run
with the same test and data, gave the same numbers as our build to every printed
digit. Classic 1.99 was not checked.

Keep it. `createVehicle` and props placed in `mission.sqm` go through the same
`PlaceOnSurface`, so changing `setPos` would move props in existing missions, and
changing `getPos` would break scripts that already allow for the offset.

## What each command means for a static prop

| Command | Point |
| --- | --- |
| `setPos`, `createVehicle` | model origin, seated on the ground |
| `getPos`, `position` | box centre |
| `setPosASL`, `getPosASL` | box centre, height above sea level, no seating |
| `setDir` | turns the prop about its box centre, so `getPos` does not change but the model origin moves |

## What to do

- **Keep the point you passed to `setPos`.** Do not get it back from `getPos`.
- **Set the heading first, then the position.** `setDir` after `setPos` swings the
  model origin off the point.
- **To save and restore a place, use the ASL pair:**
  `_p = getPosASL _o; ... _o setPosASL _p`. It round-trips exactly.
  `_o setPos (getPos _o)` moves the prop by the offset every time it runs.
- **To turn a prop about a hinge,** measure the hinge in the model's own axes from
  the `setPos` point. For a hinge at local `[hx, hy]` that must stay at world
  `[HX, HY]`, on every step with heading `_d`:

  ```
  _o setDir _d
  _o setPos [HX - hx * cos _d - hy * sin _d, HY + hx * sin _d - hy * cos _d, 0]
  ```

  The roadblock helper uses this with `hy = 0` (`rbswing.sqs`, commit `8cf59130`
  on `video-production`).
- **To measure a model's offset:** `_o setDir 0; _o setPos P`, then subtract `P`
  from `getPos _o`. The result is the box centre in the model's local x and y.

Inferred from the source, not measured: on a slope the height from `getPos` can
also differ from the height given to `setPos`, because the ground is sampled
under the box centre for one and under the model origin for the other.

## Test

`tests/integration/scripting/static_prop_setpos_origin.test.sqf` pins all of
this except the hinge formula and the slope note, with the stock `WireFence` on
Abel. It needs the `packages/RemasterUD` junction.
