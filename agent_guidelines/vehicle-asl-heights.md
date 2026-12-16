# `getPosASL` on a vehicle is the model centre, not the wheels

Verified 2026-12-15 against `main` at `194105cf`, Bohemia's source release 3.05
(`upstream/main`) and the official 3.05 `PoseidonGame.exe`. Issue #224.
Paths are relative to `arma_CWR/`.

## Symptom

`(getPosASL vehicle) select 2` is about 1.5 to 3.3 m above the ground while the
vehicle stands on its wheels and `getPos` gives a height of 0. A camera aimed at
that height looks over the vehicle. For soldiers the two agree.

It was first seen on @LoBo vehicles, but stock ones do the same. Measured on flat
ground on Abel at `[8151, 3148]`, as `getPosASL` height minus ground height.
`getPos` height was 0.000 for every row.

| Stock class | Height | @LoBo class | Height |
| --- | --- | --- | --- |
| `Jeep` | 1.46 m | `LoBo_EToymg` | 1.87 m |
| `SkodaBlue` | 1.50 m | `LoBoHMWV_Mag_Patrol` | 1.93 m |
| `Ural` | 1.97 m | `LoBo_Ural_egy` | 1.97 m |
| `UAZ` | 2.16 m | `LoBo_BTR60` | 2.17 m |
| `M113` | 2.26 m | `LoBo_bmp_syr` | 2.34 m |
| `T72` | 2.34 m | `LoBo_T55_EGY_1` | 2.37 m |
| `BMP` | 2.49 m | `LoBoM60A1` | 2.61 m |
| `ZSU` | 2.75 m | `LoBo_Zelda` (M113) | 2.70 m |
| `M60` | 3.28 m | `LoBo_Centurion2` | 2.91 m |
| `SoldierWB` | 0.00 m | `LoBo_ural_Hizbal_zsu23` | 2.94 m |

So the @LoBo models are not broken and need no repair.

## Cause

- When a model loads, its vertices are shifted so the bounding-box centre is at
  zero (`LODShape::CalculateBoundingSphere`,
  `engine/Poseidon/Graphics/Rendering/Shape/ShapeLOD.cpp:225`). A vehicle's
  position is therefore the centre of its box. Antennas and guns count, which is
  why a UAZ (two whip antennas) sits higher than its body suggests.
- `getPosASL` returns that position unchanged (`ObjGetPosASL`,
  `engine/Poseidon/Game/Commands/GameStateExtGrp.cpp:1646`).
- `getPos` subtracts the height the vehicle would have if it were seated on the
  ground by its LandContact LOD (`ObjGetPos`, same file, and
  `Transport::PlaceOnSurface`,
  `engine/Poseidon/World/Entities/Vehicles/TransportCore.cpp:58`), so it reads 0
  at wheel contact.
- A soldier's position is already at the feet (`Man::PlaceOnSurface`,
  `engine/Poseidon/World/Entities/Infantry/SoldierOldSim.cpp:482`).

## This is Bohemia's behaviour, not ours

`ObjGetPosASL` is the same, line for line, in the 3.05 source, and the official
3.05 binary passes the test below. Keep it.
`setPosASL` writes the same point, so `_o setPosASL (getPosASL _o)` leaves the
object where it is. Moving only `getPosASL` to the wheels would break that round
trip, and would lower everything in scripts that already allow for the centre.

## What to do

- **Height of the wheels above sea level:** ground height plus `getPos` height.
  There is no command for ground height, so read it from an empty probe object,
  whose own offset is zero:

  ```
  groundProbe = "HeliHEmpty" createVehicle [0, 0, 0]
  wheelsASL = {private ["_p"]; _p = getPos _this; groundProbe setPos [_p select 0, _p select 1, 0]; ((getPosASL groundProbe) select 2) + (_p select 2)}
  _z = _veh call wheelsASL
  ```

- **To aim a camera at the body,** `getPosASL` is a fair middle of the model, but
  remember that tall antennas pull it up.
- **Do not lower a vehicle by this offset.** `setPos [x, y, 0]` already puts the
  wheels on the ground. If a grounded vehicle looks as if it floats, that is the
  missing contact shadow, issue #238.

On a slope the vehicle tilts about its wheels, so its centre also moves sideways
(up to 1.3 m for a UAZ on a steep hill at `[6000, 7000]`), and the `getPos`
height just after `setPos` was off zero by up to 0.53 m there. Treat the wheel
height as exact on flat ground only.

## Test

`tests/integration/scripting/vehicle_getpos_asl_centre.test.sqf` pins this with
stock vehicles on Abel. It needs the `packages/RemasterUD` junction.
