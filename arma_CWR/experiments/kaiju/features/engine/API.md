# Engine support for the giant creature: script and config contract

Written by the engine agent. Source: `arma_CWR\engine\Poseidon\Game\Kaiju\` (plus small hooks in the
engine, listed in `kaiju-notes\features\engine\NOTES.md`). Everything here is off until a script
command or a config block switches it on for one unit, so stock content is unchanged.

Status, 2026-11-11. Proven in game on the proxy by `kj_engine.test.sqf` (3 runs of 3 on the final binary, about 90 checks each): far draw, camera
shake, light, emitter, steer, obstacle-blind planning, wading (the drowning check), damage ceiling,
hit reports, scripted damage, knockback, footfalls, memory points, the roar's reveal and flight,
detection, the lamp fix. Built but not proven in game: `gridRadius`, `noSpeedDamage`, `nearMip`,
the planner half of `wadeDepth`, the roar's late sound (every run is silent), the gaits other than
`walk`, `kjLight` with a memory point name, far draw on anything that is not a Man, and traits
given through the `class Kaiju` config block. Evidence and
limits: `D:\Arma_CWA_worktrees\kaiju-notes\features\engine\NOTES.md` and its `wip\` folder.

## The binary

- Game dir: `D:\Arma_CWA_worktrees\kaiju\arma_CWR\dist\kaiju-rwdi` (`PoseidonGame.exe`). Built from the
  kaiju worktree (origin/main `3df39c30` plus the uncommitted engine changes).
- Since 2026-11-23 11:51 it is the Garagon engine lane's build 15 (kjVersion 4, built in
  `build\gar-rwdi`); the exe before it (kjVersion 3) is kept in `kaiju-notes\garagon\engine\backup\1123-114206\`,
  the one before that (kjVersion 2) in `backup\1122-205037\`.
- Run a test on it by pointing the pipeline runner at it:
  `run-tri.ps1 -Test <test> -Tag <tag> -GameDir D:\Arma_CWA_worktrees\kaiju\arma_CWR\dist\kaiju-rwdi`
- The engine agent rebuilds this folder while it works. A build cannot replace an exe that is running,
  and a run started during a relink can pick up either build. If a run behaves oddly, run it again.

## Detecting it from script

A script cannot test for a command, and naming an unknown command is a script error on the stock
binary. The check below never names a command in a way the stock binary has to parse as one:

```
KJ_native = (format ["%1", kjVersion]) != (format ["%1", KJ_noSuchVariable_])
```

On the stock binary `kjVersion` is only an undefined variable, and `format` prints every undefined
value the same way, so the two sides are equal and `KJ_native` is false. On this binary it prints
`1`. Checked on both binaries (the stock run printed `scalar bool array string 0xfcffffef` for both
sides). `kj\engine\detect.sqs` beside this file does the same and also sets `KJ_engineVersion`.

Then guard every use. Both forms below are safe on the stock binary, because the engine keeps a
guarded statement and a `{ }` block as text and only parses it when it runs
(`Game/Scripting/Scripts.cpp:292-316`, `Evaluator/express.cpp:258`):

```
? KJ_native : kjShake [_pos, 1.5, 60, 400, 2.5]
if (KJ_native) then { kjShake [_pos, 1.5, 60, 400, 2.5] } else { [_pos] exec "kj\roar\shake.sqs" }
```

Never put a kaiju command on an unguarded line, or in a line whose guard is evaluated after the
command is parsed (for example as an argument of another command on the same line).

`kjVersion` is 5 in the Garagon fix round 2 build (`dist\gar-rwdi5`, 2026-11-26: glow look 5 with `glowLook` 2 and the traits `glowColR/G/B`, `glowHotR/G/B`, `glowTex`, `glowFacet`, `glowGain`, the rim light `rimLight`, `rimWidth`, and `lightDay`; see "Version 5" below). It is 4 since 2026-11-23 (Garagon fix round: the glow band look 3 with the traits `glowLook` and `glowShade`, and the aim layer `kjAim`, `kjAimBones`, `kjAimGet`, config `aimBones[]`; see "Version 4" below). It was 3 from the glow bands of 2026-11-22 (Garagon's fins: `kjGlowSel`, `kjGlowWave`,
`kjGlowSelGet`; see "Glow bands" below). It was 2 from the finishing round of 2026-11-12 (1 before): 2 adds the traits `glow`,
`farGlow`, `plantBlend`, `pace`, `bodySink` and `lodPin`, the rate of `kjSteer`, `kjGround`, the LOD in
`kjFarState`, and the church collapse. A
script that needs one of them asks `kjVersion >= 2` inside a block the stock binary never runs. On
a version 1 binary `kjSet` answers false for the unknown trait and raises no error, so a script may
also simply set it.

## Rules that hold for every command

- Every command takes one argument (an array, or one object) and returns `false`, `-1`, `0` or `[]`
  on a malformed argument. None raises a script error, so a fallback path stays quiet.
- Positions given to a command are the usual `[x, y, z]` with z above the ground, or an object.
  Positions returned are `[x, y, z above sea level]`, the layout of `getPosASL`.
- Model-space offsets are `[right, forward, up]` in metres from the model origin (his feet).
- State is kept per object and dropped when the object is deleted. It is NOT saved with a save game:
  after a load, script-set traits, lights, emitters and steer orders are gone. Traits set from the
  config block come back by themselves, because the config is read when the unit is created.

## Traits: `kjSet [unit, "name", value]`, `kjGet [unit, "name"]`, `kjClear unit`

`kjSet` returns true, or false for an unknown name. `kjGet` returns the value, or -1 for an unknown
name. `kjClear` removes every trait, light, emitter and steer order of the unit.

| Trait | Value | What it does |
|---|---|---|
| `farDraw` | metres, 0 = off | The unit is drawn out to this distance, past the object distance and past the view distance, fogged down to a silhouette that thins toward the limit. It also keeps animating there. Works on any object, not only a Man. |
| `farContrast` | 0..1, default 0.5 | How strong the silhouette is at the edge of the fog. 1 = unfogged, 0 = invisible. |
| `wadeDepth` | metres, 0 = stock | Water depth the unit stands in without taking drowning damage (stock: 1.2 m, 0.6 m lying). The planner also lets it cross water: cells down to 2.5 m when `wadeDepth` is 2.5 or more, deeper cells when it is 10 or more (the planner grid does not know real depths past 2.5 m). |
| `obstacleBlind` | 0 or 1 | The path planner treats houses, trees, bushes and fully built or wooded cells as open ground for this unit. |
| `noSpeedDamage` | 0 or 1 | No crash damage for moving faster than 10 m/s on the ground. |
| `damageCeiling` | 0..1, negative = none | Total damage and every hit zone are held at or under this value, whatever hits. Scripted `setDammage 1` still kills at once; the ceiling catches weapons, explosions and `kjDamage`. |
| `hitReport` | 0 or 1 | Every hit is queued for `kjHits`, however small (the stock `Hit` event needs 0.05 total damage from one hit). |
| `stepShake` | strength, 0 = off | Every footfall starts a camera tremor at the foot (full within one body radius, gone at ten). |
| `aiEngage` | 0..1, default 0 (stock) | Hostile AI fires every weapon it carries at the unit. The stock AI refuses a weapon whose hit is under 0.1 of the target's armor, or whose estimated damage per hit (hit squared over armor, times (0.27 / geometry radius) squared) is under 0.004 (`Target.cpp` `EntityAI::WhatShootResult`); at armor 700 and a 21 m radius that silences rifles, machine guns, grenades and light cannon, even under `doFire`. With the trait a refused weapon is credited a burst of up to 15 hits worth `aiEngage` x 0.004 in all (less for rounds under the first gate; none for rounds under 0.005 of the armor, such as flares), so it is still chosen, below any weapon that passes the stock gates (tank guns and launchers stay the first choice). Only the AI's estimate changes, not the damage a round does. Added after kjVersion 5 without a version bump: detect it with the return of `kjSet [_k, "aiEngage", 1]`. Unit test `test_kaiju_math.cpp` [engage]. |
| `gridRadius` | metres, 0 = stock | Widens every object-grid query from the stock 25 m margin to this radius while the unit exists, so parts further than 25 m from his origin (a tail, a reaching arm) can be hit and found. It makes every grid query on the map wider, so set it only as large as the model needs. |

| `nearMip` | 0 or 1 | Texture mip levels for the unit are asked for by the distance to the nearest point of its bounding sphere, not to its origin (his feet), as the landscape does for its own shapes. Standing at his chest then loads the sharp levels of the chest sheet. Built for the texture study; it replaces the hidden mip anchor triangles. NOT yet measured in game: the engine test only checks that the switch reads back. Measure it with `texres_charts` on this binary. |

Added in version 2 (the finishing round; evidence in `kaiju-notes\finishing\engine\NOTES.md`):

| Trait | Value | What it does |
|---|---|---|
| `glow` | 0..2, negative = stock (default) | Scale of the unit's shining (fullbright, "no light") faces, in the near pass and the far pass alike: 0 is black, 1 the painted colour at full brightness whatever the light (so it shows at night with no light near), above 1 the faces go white hot (added on top of the texture, to 2). With the trait set the unit also treats material 220 as shining: that is what the model loader makes of a face flagged "no light" whose points are flagged "no light" too, and the stock material table lights it like any face (the furnace of both final models is built that way, so without the trait it only LOOKS lit, by the sun or a light beside it). Stock units, and a unit with the trait at its default, are untouched. PROVEN: `kj_glow`. |
| `farGlow` | 0..1, default 0 | By night the fog floor of the far draw is raised toward this value (in step with the night, 0 by day), so the unit keeps its own colours past the view distance: an unlit hide stays black against the night, a lit furnace stays lit. The fade over the last 15 percent of `farDraw` is kept. PROVEN: `kj_glow` (from 2.3 km at a view distance of 2 km the furnace reads 229 of 255 with 0.9, 117 without). |
| `plantBlend` | 0 or 1 | While a move that starts at its first frame (`interpolationRestart = 1`) blends in from a move with no step (a stand), the body advances by the share of the step that keeps the standing foot where it is. Stock: the pose blend drags that foot back by about half the distance walked during the blend (1.03 m measured on creature A, 0.10 m with the trait). The same can be asked for one move with `plantBlend = 1;` in the move's class (it then holds for any unit that has a kaiju record). PROVEN: `kj_probe`. |
| `pace` | 0.2..2, default 1 | Rate of every move of the unit that travels (after the move's own `relSpeedMin` / `relSpeedMax`), so a walk can be slowed without a second clip. PROVEN under `kjSteer` only (`kj_probe`: 1.17 m/s at 0.5 against 2.34); the script set does not use it yet. |
| `bodySink` | metres, default 0 | The dead body is set this far into the ground (it falls there under the engine's own gravity). For a fall clip that leaves the trunk hanging above the ground; `kj\combat\settle.sqs` works the number out from the pose. No effect on a living unit. PROVEN: `kj_body`. |
| `lodPin` | 0 or 1 | The LOD the unit is drawn at follows distance alone: it is chosen at the finest LOD scale the scene allows, whatever the frame load has done to the current one. Stock: the scene's LOD scale grows with the frame time, which put the giant on his coarsest LOD a few hundred metres off in a busy town fight (the model round measured the far LODs coming in at 150 to 340 m on heavy frames, 1.0 to 2.4 km on light ones). Built and running in every gate run; NOT proven under a heavy frame (no test can make one on demand): on a light frame the two scales are the same. `kjFarState` now tells the LOD chosen (sixth element), so a recording can be checked. |

The same traits can be given in the unit's config, read when the unit is created:

```
class UDDedushka : Civilian
{
    class Kaiju
    {
        farDraw = 6000;
        farContrast = 0.5;
        wadeDepth = 30;
        obstacleBlind = 1;
        noSpeedDamage = 1;
        damageCeiling = 0.6;
        hitReport = 1;
        stepShake = 1.5;
        gridRadius = 40;
        nearMip = 1;
        // version 2, all optional:
        glow = 0.7;
        farGlow = 0.9;
        plantBlend = 1;
    };
};
```

On the stock binary the block is ignored (an unread class is not an error). The config path is
built but NOT yet proven in game: the pipeline's creature addon has no such block, and every trait
in the engine test was set with `kjSet`. If you build your own creature addon with the block, check
it with `kjGet` after creating the unit.

## Far draw

- `kjSet [unit, "farDraw", 6000]` and optionally `"farContrast"`. Nothing else is needed.
- `kjFarState unit` returns `[mode, distance, floor, framesNormal, framesFar, lod]` (`lod`, version 2: the
  LOD last chosen for drawing the unit, in the normal pass or the far pass; -1 before the first frame). Mode 0: off or past the
  limit. 1: inside the camera far plane, drawn by the normal pass, exempt from the object distance,
  with a fog floor. 2: past the far plane, drawn by the far pass. 3: past the far plane and off screen.
  `floor` is the lowest fog visibility the unit is allowed at that distance. The two frame counters
  count frames drawn each way, for tests.
- What it is not: the unit casts no shadow past the shadow distance, its proxies (weapons) still stop
  at the object distance, and nothing else is drawn out there. Terrain past the view distance is not
  drawn, so past it he is drawn in front of the sky and the horizon band and behind everything the
  scene does draw, with a band of ground haze over his legs: solid to just above his feet, gone at
  half his height. He rises out of the haze instead of standing in the air.
- By day the silhouette is his lit colour mixed toward the fog colour. At night it is dark on dark:
  only self-lit texture shows at a distance.
- The limit fades in: nothing pops at `farDraw` metres.

## Camera shake

- `kjShake [positionOrObject, strength, fullRadius, zeroRadius, seconds]`, optional sixth element: the
  rate in Hz (default 7; 4 to 5 reads heavier). Full strength inside `fullRadius` of the source,
  falling to nothing at `zeroRadius`; a 30 ms attack and a decay that ends when the time is up.
- Strength 1 is a firm shake (a few centimetres and about half a degree at the peak). Tremors add up;
  the total is capped at 3.
- It moves the camera, never the player: every camera is affected (first and third person, vehicles,
  optics, cutscene cameras, `triSetView`), and nothing in the simulation moves.
- `kjShakeGain` returns the total strength the camera feels right now (0 when calm).
- The roar feature's `kj\roar\shake.sqs` already calls it as `kjShake [pos, strength, fullRadius,
  zeroRadius, seconds]`: that matches, nothing to adapt.

## Light and particle emitter bound to a unit

- `kjLight [unit, "slot", point, [r, g, b], brightness]`. `point` is a memory point name (followed in
  the current pose) or a model offset `[right, forward, up]`. The colour may go above 1.
  `brightness` 1 lights at full strength out to 50 m and falls off with the square of the distance
  out to 500 m; the reach scales with it. Calling it again with the same slot changes the light in
  place (brighten it during the charge by calling it each frame or each step). `brightness` 0
  removes the slot. Returns true.
- `kjLightCount unit` returns the number of lights on the unit.
- It is a real point light: it lights the ground, buildings and units around it, at night only, the
  same as a campfire (the engine uses no lights by day). Terrain is lit per vertex, so the pool of
  light on open ground shows the facets of the 50 m terrain grid. Limits: 16 lights a scene, 7 an
  object, and a light further than the horizon distance plus 500 m from the camera is ignored.
- `kjEmitter [unit, "slot", dropArray, particlesPerSecond]`. `dropArray` is exactly what the `drop`
  command takes, in its 19 element form with the unit last, so the position may be a memory point
  name or a model offset and the velocity is in model space. The engine then drops that particle at
  the given rate (up to 200 a second) for as long as the unit lives and is within 3 km of the camera.
  A rate of 0 removes the slot (pass `[]` as the array).

## Steer and gait

- `kjSteer [unit, target, "walk" | "slow" | "fast" | "stop", arriveRadius, rate]`. `target` is a position or
  an object (walk there in a straight line) or a number (a heading in degrees, walk that way until
  told otherwise). `arriveRadius` is optional (default a quarter of his radius; 0 means the default).
  `rate` is optional (version 2, default 1): the rate the gait's clip plays at, 1 being the clip's own
  speed, held inside the move's `relSpeedMin` and `relSpeedMax`.
- It overrides the AI pilot: no path planning, no formation, no collision avoidance, no speed mode.
  It works with `disableAI "MOVE"` and `stop true` set, which is the cleanest way to use it. The unit
  turns at the turn rate of its moves class and walks only once it faces within 45 degrees.
- The gait picks the action of the moves class directly: `walk` is `walkF`, `slow` is `slowF`, `fast`
  is `fastF`. Ground speed comes from the clip at the order's rate. (Version 1 asked the pilot for
  1 m/s in the `walk` gait, so the walk clip played at its slowest allowed rate: 1.35 m/s measured
  where the clip's own speed is 2.35. Version 2, measured on creature A: `walk` 2.34 m/s, `slow`
  2.35 m/s, `walk` at rate 0.7 1.64 m/s.)
- `kjSteerState unit` returns `[active, arrived, metresLeft]` (`metresLeft` is -1 for a heading).
  After arrival the unit stands; the order stays until `kjSteerStop unit` or a new `kjSteer`.

## Damage

- `kjDamage [victim, owner, position, hit, range]`: explosion-style damage through the engine's own
  damage path, with no projectile and no effects. Armour, hit zones, `Hit`, `Dammaged` and `Killed`
  events all run, and `owner` (an object, or anything else for nobody) is credited. `position` is a
  position, an object, or `0` for the victim's own centre. `hit` and `range` mean what they mean in
  CfgAmmo (`indirectHit`, `indirectHitRange`). It works on map buildings and trees too, and does not
  log the "SetDammage applied on non-EntityAI" line.
- `kjHits unit` returns every hit since the last call, oldest first, and empties the queue (64 hits
  are kept). Each is `[attacker, "ammo class", modelPosition, damage, time, worldPosition]`. `damage`
  is what the hit added to total damage before the ceiling; `ammo class` is `""` for damage with no
  projectile. Needs the `hitReport` trait.
- `kjImpulse [object, [x, y, z]]`: a velocity change in m/s (world axes, z up), applied as an impulse
  through the physics, so a vehicle tumbles and a man is thrown. No projectile is involved.

## Footfalls, memory points, roar

- `kjSteps unit` returns `[count, lastWasLeft, position]`. The count goes up each time the playing
  move crosses one of its two sound edges (`soundEdge1`, `soundEdge2` in the move's config), whether
  or not the move plays a step sound. The engine reports edge 1 as the left foot. The position is the
  foot memory point (`stopaL` / `stopaP`) when the model has it, else the unit's position. Needs any
  trait set on the unit (for example `kjSet [unit, "stepShake", 0]`).
- `kjGround [x, y]` (version 2) returns `[height of the ground above sea level, metres of water over
  it]`, or `[]` on a malformed argument. The ground is the terrain itself, also under the sea: a
  script can otherwise only read the surface there (an object set on the sea floats), so wading had
  to feel its way a stride late. The brain reads the sea bed ahead with it on a retreat, and
  `kj\combat\settle.sqs` the ground under the chest of the falling body.
- `kjPoint [object, "memoryPoint"]` returns the world position of the point in the current pose, or
  `[]` when the model has no such point. `kjPoint [object, [right, forward, up]]` does the same for a
  model offset.
- `kjRoar [unit, "CfgSounds class", revealRadius, fearRadius, fearSeconds]` returns
  `[groupsRevealedTo, groupsFleeing]`. `fearSeconds` is optional (default 45). The sound (pass `""`
  for none) leaves his centre and arrives late with distance, as gunfire does. Every group whose
  leader is inside `revealRadius` learns exactly where he is (the same as `reveal`, at full
  accuracy). Every group whose leader is inside `fearRadius`, the player's own group excepted,
  breaks and runs away from him at once and stays in flight for `fearSeconds`, whatever its
  strength and courage; after that the engine's own rule decides again. It works on groups made by
  script too (the stock strength rule never lets those flee). To do that it moves the group's
  first waypoint to a point away from him, because that waypoint is where the engine flees to; a
  mission that needs the group's first waypoint afterwards must put it back.

## Stock crash fixed in this binary

- `lightIsOn` and `switchLight` on an object that is not a street lamp. On the stock binary every
  entity passed as a lamp (`StreetLamp` had no casting id of its own), `lightIsOn` of a soldier
  answered `"OFF"`, and `switchLight` wrote lamp state into him and crashed the game a frame later
  (found by the roar feature). Here `lightIsOn` answers `"ERROR"` for anything that is not a lamp
  and `switchLight` leaves it alone. The fix is in the binary, not in a command, so a script that
  must also run on the stock binary still has to recognise lamps by class name first.

## Crash at exit fixed (added by the integration, 2026-11-12)

- The game died on its way out (access violation, exit code -1073741819, after "Shutdown
  complete") whenever a `kjLight` was still bound to a unit: the static list of kaiju records was
  destroyed by the C runtime at exit, after the world its lights detach from was gone
  (`s_units` -> `Unit::~Unit` -> `KaijuLight::~KaijuLight` -> `World::RemoveAttachment`). Found by
  the integration's probe and reproduced three runs of three by the combat feature.
- Fix: `Kaiju::Shutdown()` (`Kaiju.hpp`, `KaijuService.cpp`) drops every record, and with it every
  light and emitter, and is called at the top of `World::~World` (`World\WorldSetup.cpp`) while the
  world still exists. Nothing changes for a script: no command was added.
- Proof: `experiments\kaiju\integration\tests\kj_exit` ends on purpose with the furnace light, the
  embers and every loop of the set still running; it exits cleanly on the rebuilt binary. A
  script no longer has to call `kjClear` before the mission ends (the tests still do, so that
  they also pass on a binary built before this).

## Finishing round, 2026-11-12 (version 2): what else changed

- **A destroyed church shows its collapse.** `Church::Animate` turned the clock hands and never
  called the base, where a destroyed object is morphed to its collapsed shape. With a kaiju record
  in the world a destroyed church now takes the base path (and leaves its hands alone); with none
  the stock behaviour is kept exactly. `World\Entities\Vehicles\House.cpp`. Proof: `kj_church`.
- **The far haze comes at once.** The band of ground haze in front of a unit drawn by the far pass
  grew from nothing at the far plane to full size over a third of a view distance, so just past the
  view distance his feet hung above the last drawn ridge. It now grows over a tenth of a view
  distance and is solid to his shins (`FarHazeBand`, `KaijuMath.hpp`).
- **Night.** See `glow` and `farGlow` above. The far pass itself was never at fault: the furnace
  faces were lit faces.

## Glow bands (version 3, Garagon's fins, 2026-11-22)

Named selections of a unit's model that light on their own, one strength and colour each, ramped by
the engine, so a script can run a glow wave down a creature with no script running at frame rate.
Built for Garagon's dorsal fins: `kj_glow1` (tail end) .. `kj_glow7` (neck). Source:
`Game\Kaiju\KaijuGlow.cpp`, the hook in `Object::DoLight` (`World\Scene\Object.cpp`). Evidence and
limits: `kaiju-notes\garagon\engine\NOTES.md`.

- `kjGlowSel [unit, "selection", strength, seconds, [r, g, b], delay]` returns true, or false on a
  malformed argument or an object with no model. `selection` is any named selection of the model,
  matched without case (16 bands a unit at most). `strength` 0..2: 0 unlit, 1 clearly lit, 2 white
  hot. `seconds` (optional, default 0 = at once): the ramp time, eased in and out. `[r, g, b]`
  (optional, default `[0.70, 0.85, 1.0]`, pale blue-white): the colour, each 0..1, which ramps with
  the strength. `delay` (optional, default 0): seconds from now when the ramp starts. With delay 0
  every ramp still queued for the band is dropped and this one starts now from the value the band
  shows; with a delay the ramp is queued (16 a band, the earliest dropped when full) and starts at
  its time from the value the band shows then. Game time: a paused game holds the ramps.
- `kjGlowWave [unit, ["sel1", "sel2", ...], peak, step, rise, hold, fall, rest, [r, g, b], delay]`
  returns the number of bands queued (0 on a malformed argument). Band i (from 0) starts to rise at
  `delay + i * step`: to `peak` over `rise`, holds `hold`, to `rest` over `fall`. `rest` (default 0),
  the colour and `delay` (default 0) are optional. It only adds to the queues; to stop a wave, give
  each band a `kjGlowSel` with no delay.
- `kjGlowSelGet [unit, "selection"]` returns `[now, target, [r, g, b], queued, vertices, path]` or `[]` for
  a band the unit does not have. `vertices`: vertices of the selection in the LOD last drawn (-1
  before the first draw, 0 when that LOD lacks the selection). `path` (added without a version bump,
  scripts that read 0..4 are unchanged): how the unit was last drawn, 0 not yet, 1 the software T&L
  path, 2 the hardware path (a shape with a vertex buffer: the remastered programs light it per pixel
  and lay the band glow, rim, kaiju day light and glow heat over that light from a per-vertex stream).
- A selection named `kj_glow...` is a band from the first frame the unit is drawn (strength 0), as
  long as the unit has a kaiju record (a trait from its `class Kaiju` block or any `kj*` command).
  `kjClear` drops the bands.
- How a band is drawn. Strength 0: as an ordinary lit face (sun, lights), also when its faces are
  flagged no-light (material 200 or 220) and also when the unit has the `glow` trait, which keeps
  scaling every other shining face as before. Lit: the lit colour of the band is drawn toward the
  band colour by the strength (at 1 the band is self-lit, unshaded and tinted, so it shows at night
  with no light near), half the colour is also added on top of the texture so it reads in sunlight,
  and white on top above 1. The band's fog is lifted with its strength (a share of 0.45 by day, 0.85
  by night at strength 1), so it reads further off than the body. The near pass
  and the far pass alike; `farGlow` still sets the night floor of the whole body. The selection
  weight of a vertex scales its band (full weight is the usual).
- Only the software T&L path is hooked. That is the path a skinned Man takes in every pass
  (Dedushka, the Hound, Garagon), so creatures are covered; a non-skinned object drawn by the
  hardware path (a static model) does not glow per band.
- Stock content, Dedushka and the Hound are untouched: a unit with no band on its model takes the
  stock lighting after one look-up per draw call.
- PROVEN in game (2026-11-22, `gar_glow` 0 of 27 checks failed; `kj_engine` and `kj_glow` still pass
  on the binary): bands found with no command, unlit bands drawn as the plain model whatever the
  glow trait, the ramp, the queue, the wave tail to head, by day at 125 m and 1 km, by night at
  125 m and at 3 km in the far pass. NOT proven: Garagon's own model (not built yet), a static
  model (not built), motion judged as video. Details: "Where it stands" in
  `kaiju-notes\garagon\engine\NOTES.md` (the test is
  `experiments\kaiju\garagon\engine\tests\gar_glow.test.sqf` on the test unit `UDGarFinTest`, mount
  `tmp\@gar_engine`, built by `garagon\engine\build-gar-engine.ps1`).

## Version 4 (Garagon fix round, 2026-11-23): glow look 3 and the aim layer

Both are off by default. A unit that never sets `glowLook` draws its bands exactly as in version 3 (look 2),
and a unit that never calls `kjAim` / `kjAimBones` (and has no `aimBones[]` in its `class Kaiju`) is never
touched by the aim layer. Dedushka, the Hound and stock content are unchanged. Source:
`Game\Kaiju\KaijuGlow.cpp` (look 3), `Game\Kaiju\KaijuAim.cpp` and `KaijuAim.hpp` (aim), the hooks in
`Man::Animate` (`SoldierOldSimProxy.cpp`), `Man::AnimatePoint` and `Man::AnimateMatrix` (`SoldierOld.cpp`).
Evidence and limits: `kaiju-notes\garagon\engine\NOTES.md`.

PROVEN in game on `dist\gar-rwdi` (2026-11-23): `gar_aim` on Garagon's real model, 0 checks failed (read at
the same clip moment: yaw 25 turns the breath 25.0 degrees to his right, -25 with pitch -12 gives -25.2 and
-11.9, pitch 15 gives 14.9, at 0 `gar_breath` is exactly where the clip has it, `gar_throat` in the neck turns
too, a 4 s sweep tracks); `gar_look3_real` (Garagon) and `gar_look3` (the banded test unit) by day, at dusk
and by night, at 110 m and 1 km, 0 checks failed, frames judged by eye: every strength 0.5 to 2 is icy blue
with facets, never white; `gar_glow` (look 2 numbers unchanged) and `kj_engine` (with the version 4 checks)
pass. NOT proven: the `aimBones[]` config path, a memory point name as a pivot.

### Glow look 3: `kjSet [unit, "glowLook", 1]`, `kjSet [unit, "glowShade", 0..1]`

| Trait | Value | What it does |
|---|---|---|
| `glowLook` | 0 (default) or 1 | 0: look 2, as in version 3 (at strength 1 the band is self-lit and unshaded, white is added above 1). 1: look 3. |
| `glowShade` | 0..1, default 0.55 | Look 3 only: the share of facet shading a lit band keeps. 0 is flat (every face alike), 1 is full (a face turned from the light goes dark). |

Look 3, per band vertex:

- A facet term from the main light (the sun, or the moon at night) against the face's normal, half Lambert,
  so the faces of a fin differ at any time of day, also at night with no light near.
- The colour the texture is multiplied by goes from the engine's own lit colour toward the band colour
  times the facet term (80 percent of the way at strength 1 and above, so the sun's own shading still shows).
- The band colour saturates as the strength rises: the default `[0.70, 0.85, 1.0]` becomes about
  `[0.61, 0.80, 1.0]` at 1 and `[0.46, 0.73, 1.0]` at 2. It never moves toward white.
- The band colour times the facet term is added on top of the texture (0.32 of it at 1, 0.62 at 2, before the cap), scaled
  once per band so that the brightest facet of a pale texture (channels up to 0.74) facing the sun stays at
  or under 0.94 (240 of 255). The darker facets keep their share: the cap scales them all alike.
- The fog lift of version 3 is kept (a lit band reads further off than the body).
- The ramps, the queue, `kjGlowWave`, `kjGlowSelGet` and the far pass are as in version 3; `glowLook` only
  changes how a lit band is drawn.

No halo is drawn by the engine. A soft halo needs an extra additive pass or geometry the model does not
have; neither is cheap and safe on the software T&L path, so it is left to script particles (`kjEmitter`
or `drop`) if the breath lane wants one.

The `class Kaiju` block takes both: `glowLook = 1; glowShade = 0.55;`.

### The aim layer: `kjAim`, `kjAimBones`, `kjAimGet`

A yaw and pitch laid over whatever clip is playing, shared out over a chain of bones, so the head, neck and
upper body turn toward the beam while the clip plays on underneath. The skin of every LOD (visual, geometry,
fire geometry, shadow) and every memory point follow it: `kjPoint`, `kjLight` and `kjEmitter` on a head
point (`gar_breath`, `gar_breath_dir`, `ded_mouth`, `ded_furnace` on Garagon) turn with the head.

- `kjAim [unit, yawDeg, pitchDeg, seconds]` returns true, or false on a malformed argument or an object that
  is not a Man. Yaw + = to his right, pitch + = up, in degrees relative to the clip's own pose (not to the
  world). `seconds` (optional, default 0 = at once) is an eased ramp from the angle shown now; game time.
  Yaw is held to +-90, pitch to +-60. `kjAim [unit, 0, 0, s]` brings him back to the clip's pose. When no
  bones were set, the first `kjAim` uses `zebra` 0.15, `hrudnik` 0.25, `krk` 0.3, `hlava` 0.3 (sum 1: the
  head turns the full angle).
- `kjAimBones [unit, [entry, ...]]` returns the number of bones kept (0 on a malformed argument). Each entry
  is `["bone", share]`, `["bone", share, pivot]` or `["bone", share, pivot, "parent"]`:
  - `bone`: a bone of the unit's skeleton (SKELETON.md names), at most 16. `share`: the part of the angle it
    turns by, about its own joint (-2..2). The head's total turn is the sum of the shares on its way up.
  - `pivot` (optional): `[]` = found from the skin (below), a rest model offset `[right, forward, up]` in
    metres from his feet (the `kjPoint` convention), or a memory point name (its rest position).
  - `parent` (optional): the bone it hangs from, when that is not the skeleton table's.
  - An empty list removes the aim layer.
  - Every bone below an aim bone is carried by it: the arms ride on `hrudnik`, the jaw on `hlava`. The
    parent table is SKELETON.md's chain (`bricho` > `zebra` > `hrudnik` > `krk` > `hlava` > `ded_jaw`;
    `hrudnik` > `lrameno`/`prameno` > arms; `hrudnik` > `ded_rib_l/r`, `ded_hang1`, `roura`; `krk` >
    `ded_hang2`; legs and tail from `bricho`).
- `kjAimGet unit` returns `[yawNow, pitchNow, yawTarget, pitchTarget, secondsLeft, bones]` or `[]` when the
  unit has no aim layer. `bones`: `[["bone", share, skeletonIndex, [right, forward, up], pivotFrom], ...]`;
  `skeletonIndex` -1 = no such bone in his skeleton (the entry does nothing); `pivotFrom` 1 given, 2 the
  joint ring of the skin (vertices weighted to the bone and a bone above it), 3 the seam (a model weighted
  one bone a vertex: the bone's vertices nearest its parent's), 4 the bone's centre, 0 none.
- Config: `class Kaiju { aimBones[] = {"zebra", 0.15, "hrudnik", 0.25, "krk", 0.3, "hlava", 0.3}; };`
  (pairs of name and share, pivots from the skin). Then `kjAim` alone is enough. Built, not proven in game
  (no creature addon has the block yet).
- How: each aim bone turns by its share about its joint where the clip has put it this frame, and that
  move is laid on the bone and every bone below it, root first, so a joint further up carries the ones
  below and nothing comes apart. The engine's own head and weapon aiming (`_headTrans`, `_gunTrans`) is
  not reused: it blends one matrix toward identity per bone about one axis point (which shears a body this
  size), it is driven by the AI's look direction every frame, and the creature move classes leave its bone
  lists empty.
- State is per unit and dropped by `kjClear`; it is not saved with a game.

Use from a script (the breath lane), inside a block the stock binary never parses:

```
if (kjVersion >= 4) then { kjAim [_g, _yaw, _pitch, 0.6] }
_o = kjPoint [_g, "gar_breath"]; _d = kjPoint [_g, "gar_breath_dir"]   // fire along _d minus _o
```

## Version 5 (Garagon fix round 2, 2026-11-26): glow look 5, the rim light, kaiju lights by day

Both are off by default. A unit that never sets `glowLook` 2 draws its bands exactly as in version 4, and a
unit whose `rimLight` is 0 (the default) is lit exactly as before. Dedushka, the Hound and stock content are
unchanged. Source: `Game\Kaiju\KaijuGlow.cpp` (`LightBandRun5`, `ApplyRim`), the curves in `KaijuMath.hpp`
(`GlowLook5At`, `GlowLook5Vertex`, `Glow5Facet`, `RimTerm`), the traits in `Kaiju.hpp` and
`KaijuService.cpp`. Evidence and limits: `kaiju-notes\garagon\engine\NOTES.md`, "Fix round 2".

PROVEN in game on `dist\gar-rwdi5` (2026-11-26) on Garagon's real model (round 4, mount `@udgaragon`) in the review
clip's light (Everon, 10 June 18:27, the clip camera), by day and by night: `gar_look5_real` 0 checks failed
(runs `garlook5real-2` and `-4` in `kaiju-notes\garagon\engine\runs`, offline judge `judge\l5r2`, `l5r4`). At dusk the
lit fins at strength 1 are 47 110 204 (saturation 0.77) against a 141 144 146 sky, as far from the sky as the
unlit tan stone and three times further than look 3 at 1.52 (36 to 43, the pale ice of the v2 clip); a wave
with peak 2 and rest 0.7 climbs tail to neck with a pale hot front and a blue afterglow. The rim and `lightDay`
show in the frames (sheets `judge\l5r2\sheet_dusk_*_rim.png`, `judge\l5r4\lightday_pairs.png`). `kj_engine`,
`gar_glow`, `gar_look3_real` and `kj_glow` (Dedushka) pass on the same binary. NOT proven: the `class Kaiju`
config path for these traits, the rim on a far LOD at 1 km and more.

### Glow look 5: `kjSet [unit, "glowLook", 2]`

Look 3 (version 4) stays close to the stone's own lit colour, so a pale fin against a pale dusk sky read as
pale see-through ice. Look 5 makes the fin a light source:

| Trait | Value | What it does |
|---|---|---|
| `glowLook` | 0 (default), 1, 2 | 0: look 2. 1: look 3. 2: look 5. |
| `glowColR`, `glowColG`, `glowColB` | 0..1, default 0.20, 0.50, 1.00 | The saturated glow colour, reached at strength 1. |
| `glowHotR`, `glowHotG`, `glowHotB` | 0..1, default 0.60, 0.85, 1.00 | The hot colour, reached at strength 2 (the leading edge of a wave). |
| `glowTex` | 0..1, default 0.45 | Share of the glow the fin texture shades. 0: flat colour. 1: fully shaded by the texture's light and dark. |
| `glowFacet` | 0..1, default 0.25 | How much darker a face seen edge-on is than one seen square-on (keeps the slabs' form). 0: none. |
| `glowGain` | 0..2, default 1 | Scales the glow colour (above 1 a channel that is already at 1 stays there, the others grow, so it also pales). |

Per band vertex, at strength `s` (0..2), with `e` = s up to 1 and `h` = s - 1 from 1 to 2:

- The glow colour is `gain * (col * (1 - h) + hot * h)`: the colour trait up to strength 1, then a mix toward
  the hot colour from 1 to 2.
- The pixel is `(1 - e)^2 * the stone as the engine lit it + e * glow * facet * texture shading`. So 0 is plain
  lit stone, 0.5 is a quarter of the stone and half the glow (a dim band is a darker blue, not a grey mix of tan
  and blue), 1 is the glow colour alone. It is emissive: the sun does not light
  it, so it reads the same with the sun behind him, in front, by day and by night.
- Texture shading: per channel the texel is divided by the band texture's own average colour (read once
  from the texture), and `glowTex` of the glow is shaded by that ratio; the rest is added flat. A pale or a
  dark, a warm or a cold fin sheet gives the same colour; only its light and dark facets show.
- `glowFacet` darkens faces seen edge-on (either side of a fin).
- The band colour given to `kjGlowSel` / `kjGlowWave` is NOT used in look 5: the traits set the colour, for
  the whole unit. Change a trait at any time (it takes effect on the next frame, not ramped).
- The fog lift of version 3 is kept and is a little stronger (0.55 by day, 0.9 by night at strength 1), so a
  lit band reads further off than the body.
- The ramps, the queue, `kjGlowWave`, `kjGlowSelGet` and the far pass are as in version 3.

A hot leading edge with an afterglow is one wave: `kjGlowWave [u, bands, 2, step, rise, hold, fall, 0.7]`
(peak 2 is the hot colour, rest 0.7 a dimmer saturated blue that stays), then `kjGlowSel` to 0 to drain.

### Rim light: `kjSet [unit, "rimLight", 0..2]`, `kjSet [unit, "rimWidth", 0..1]`

| Trait | Value | What it does |
|---|---|---|
| `rimLight` | 0..2, default 0 (off) | Strength of a rim from the main light (the sun, the moon at night) when it is behind the unit as seen from the camera. |
| `rimWidth` | 0..1, default 0.5 | 0 a thin line on the outline, 1 a broad band reaching onto the body. |

Per vertex of the unit (every LOD, near and far pass): rim = `rimLight * back * edge^p * side`, where `back` is
how much the light travels toward the camera (0 when the sun is behind the camera), `edge` is 1 for a face
seen edge-on and 0 for one seen square-on, `p` goes from 8 (width 0) to 1.5 (width 1), and `side` favours
the edges on the sun's side. The rim colour is the sun's own colour (warm at dusk) with its strongest
channel at 1, dimmed when the sun is weak. It is added to the lit colour (it lights the texture) and 0.3 of
it on top of the texture. Band vertices whose band is lit are left to the glow.

Only drawn on the software T&L path (a skinned Man, which is every creature here). The Garagon skin has
smooth normals per vertex, so the rim follows the vertex grid: on a coarse far LOD it is blotchier.

### Kaiju lights by day: `kjSet [unit, "lightDay", 0..1]`, `kjSet [unit, "lightAmb", 0..1]`

| Trait | Value | What it does |
|---|---|---|
| `lightDay` | 0..1, default 0 (stock) | The engine lights a face with point lights only as far as the night has come (the main light's night factor, 0 while the sun is over about 5 degrees), so by day and at dusk a `kjLight` casts nothing. With `lightDay` the kaiju lights (the `kjLight` slots of any unit) are laid on THIS unit's own vertices again for the share the night left out, `max(0, lightDay - night)`. So the breath's mouth and beam lights light his face, arms and body. |
| `lightAmb` | 0..1, default 1 (stock) | A `kjLight` carries a flat term (its ambient, 0.15 of its colour) that the engine lays on every vertex it reaches, whatever the facing, so a light strong enough to show on his face tints his whole hide. `lightAmb` scales that flat term on THIS unit's own mesh: in the `lightDay` share, and by night (what the engine's own light pass laid on is taken off again for `1 - lightAmb`). 0 leaves only the part that faces the light and falls off with distance. Added in build 5-05; `kjVersion` stays 5: detect it with the return of `kjSet [_g, "lightAmb", 0]` (false on an older version 5 build, which refuses the unknown trait harmlessly). |

Not built: the same for the terrain and other objects (that is the engine's global light path for every
object; not cheap or safe here). Light on the ground near him stays a job for particles. Band vertices whose
band is lit are left to the glow.

The `class Kaiju` block takes every version 5 trait by the same names (`glowLook = 2; glowColR = 0.2; ...
rimLight = 1;`).

Use from a script, inside a block the stock binary never parses:

```
if (kjVersion >= 5) then { kjSet [_g, "glowLook", 2]; kjSet [_g, "rimLight", 1] } else { if (kjVersion >= 4) then { kjSet [_g, "glowLook", 1] } }
```

## Version 6 (2026-11-30): the beam's fire through the native fire lane

`kjVersion` is 6 on occupier-graphics since the fire-spread merge. Two commands let the beam hand its
fires to the engine's native fire lane (`World/Simulation/FireSpreadWorld.hpp`, on only with the
environment variable `POSEIDON_XP_FIRESPREAD` set):

- `kjFireLane` (nular) is true while the fire lane is on.
- `kjBeamFire [x, y, why, strength, burnRadius]` hands one ignition point to the lane and returns the
  number of fuel cells it lit (0 or more), or -1 while the lane is off or on a malformed argument (the
  caller then lights its own fire). `why` is `"trail"` (the line burnt into the ground: its cells within
  2 m plus 6 m at full strength), `"razed"` (the ground under a building or tree that fell: the same
  cells), `"heat"` (the beam's heat on a building about to fall: a fireball's pass over the buildings
  within `burnRadius`, before the fall, since the lane never lights a destroyed building) or `"wreck"`
  (nothing: the lane lights a wreck from its own fuel). The plan is `Game/Kaiju/KaijuMath.hpp`
  `PlanBeamFire`; the lane's entry points are `firespread::NotifyIgniteArea` (added for this) and
  `firespread::NotifyBuildingHeat`. Whether anything catches, spreads and burns out is the lane's.

The beam's one ignition place `kjeamns.sqf` `KJ_beam_fnIgnite` uses them while `kjFireLane` is true
(asked once, `KJ_beam_fnFireLane`), and then spawns none of its own fire objects (`KJBeamFlame`,
`KJBeamFlameBig`, `KJBeamSmoke`). `KJ_beamLaneCells` counts the cells the lane lit.
## Garagon round 3 (2026-11-30, GLOW lane): glow look 6, the fin light, the light flares

`kjVersion` stays 5 on monsters&creatures (on occupier-graphics it is 8 and the same traits are there). Detect
with the return of `kjSet [_g, "glowCore", 0.6]` (false on an older binary, which refuses the unknown trait
harmlessly). Everything is off by default; Dedushka and the Hound are unchanged. On the hardware draw path
(occupier-graphics, glow-gpu) look 6 and the fin light go through the same glow stream as looks 2, 3 and 5
(`KaijuMath.hpp` `GlowAffineLook6`, `KaijuGlow.cpp` `BeginHardwareGlow`); there the kept stone tints the
light's own colour instead of its luma (exact under a grey light).

### Glow look 6: `kjSet [unit, "glowLook", 3]` (glowing rock)

Look 5 lays one flat emissive colour over a whole band and fades the lit stone evenly, so a lit fin reads as a
flat blue cut-out and a fading one as a grey lavender. Look 6 gives every band vertex a core weight c, computed
once per shape when the band map is built: the band's vertices are split into connected pieces (a fin; joined by
the band's faces and by copies of one point), and c is the vertex's distance from the piece's best-fit middle
plane over the piece's largest such distance (0 on the thin outer edge, 1 in the thick middle). Then:

| trait | range, default | what it does |
|---|---|---|
| `glowCore` | 0..1, 0.6 | as the strength falls the glow retreats into the core: a vertex lights from strength (1 - c) x glowCore and is fully lit 1 - glowCore later, so the edges are rock again first (no even tan and blue mix) |
| `glowEdge` | 0..1, 0.35 | brightness of the thin edge against the core when fully lit (soft edge falloff) |
| `glowHotCore` | 0..1, 0.45 | share of the way the core goes to the hot colour at strength 1 (all of it hot at 2) |
| `glowStone` | 0..1, 0.35 | share of the stone's own lit brightness kept under a full glow, in the glow's hue (the rock's relief) |

Look 6 also reads look 5's `glowColR/G/B`, `glowHotR/G/B`, `glowTex` (send about 0.9: the rock texture shades
nearly all of the glow), `glowFacet` and `glowGain`. Strength 0 is the plain lit stone exactly; drive the bands as
for look 5 (0..1 the colour, 1..2 toward the hot colour).

### Glow 7: `kjSet [unit, "glowLight", 0..4]` (the fins as a light)

Look 6 caps the glow at the texel's own colour, so the fins read as blue paint (owner, 2026-12-07). With
`glowLight` above 0 (default 0: look 6 exactly) the hardware path holds the textured glow at a mid blue (no flat
spill onto the top) and lays a core light on top of the texture: glowLight x coverage x c cubed x sqrt(strength)
x (1 + strength over 1), in the glow colour itself (never white), above display white, so a fin's thick middle is
an intense blue that blooms and its thin edges stay deeper blue rock. The fin light (below) then goes straight
into the hardware map in the glow's own hue (no 8-bit clip that turned a strong blue grey). The software path
clamps all of it at 1. Detect it by the return of `kjSet [unit, "glowLight", 0]`.

### Glow haze: `kjSet [unit, "glowHaze", 0..4]` (the blue haze past the fins)

A glowLight glow (above) also spreads a blue haze past the fin edge, fed by the glow alone (owner, 2026-12-07: "Yes,
add haze", "blue blue blue"). The band's own glow is written into a separate target during his draws only; the
post pass holds it against the frame's depth (a tree in front of a fin hides its haze), blurs it over a
seven-level chain and lays it on the finished frame like light on a screen, never above 1: past the fin in the
glow's hue (red and green held back a little), on the fin itself blue only (no pale core). glowHaze scales it:
default 1 (on whenever glowLight is above 0, so fins.sqs needs no change), 0 = glow 7 exactly, up to 4. The haze
is display light after the camera: the exposure anchor and the meter never see it. The software path has none.
A frame with no hazing kaiju runs none of it. Detect it by the return of `kjSet [unit, "glowHaze", 1]`.

### Fin light: `kjSet [unit, "finLight", 0..4]`, `kjSet [unit, "finReach", 0.5..30]` (0..2 before glow 7)

The lit bands light the hide round them. Every vertex in no band gets, once per shape (the first time the fin
light is on), its nearest band vertex within 30 m; each frame it takes finLight x that band's level x (1 - d /
finReach) squared x a soft facing term (0.4 to 1) of the band's colour, 0.7 of it lighting the texture and 0.3
added on top. Default finLight 0 (off), finReach 7 m. Works on every look (looks 5 and 6 use the colour traits).

### Light flares: `kjSet [unit, "lightFlare", 0..1]`

By night (the main light's night factor 0.2 and over) the engine draws a lens flare sprite on every point light
seen from the front (Scene::DrawFlares). `lightFlare` scales it for the unit's own `kjLight` lights (1 = stock,
0 = none); a light made later takes the unit's current value.

## What the beam touches (kjBeamTouch)

- `kjBeamTouchVersion` (nular, 1) tells a script the command is there. It is asked for by itself, not by
  `kjVersion`, because it lands on more than one branch.
- `kjBeamTouch [owner, mouth, dir, drawnLen, coreR, splashR, prev, airOnly]` returns
  `[visible length, [x, y, z] where the core first meets the ground or [], [[object, [x, y, z] its point
  nearest the beam, gap m], ...]]` (or `[]` on a malformed argument). mouth, dir, drawnLen are the beam
  `kj\beam\fns.sqf` `KJ_beam_fnDraw` laid this frame (`KJ_beamGeo`); the drawn core is cut at its first
  terrain or sea contact (the visible beam); an object is touched when its own box (geometry level, in its
  own frame) comes within `coreR` of the visible core, or within `splashR` of the ground contact; `prev`
  (`[]` or the last pass's `[mouth, dir, drawnLen]`) sweeps the lines between two passes; `airOnly` tests
  aircraft only. The owner is never listed. The maths is `Game/Kaiju/KaijuBeamMath.hpp` (unit test
  `test_kaiju_beam.cpp`); `KJ_beam_fnBurn` and `KJ_beam_fnStrike` take nothing else.

## A particle the giant can hide (kjDrop)

- `kjDropVersion` (nular, 1) tells a script the command is there, asked for by itself like `kjBeamTouchVersion`.
- `kjDrop [metres, ParticleArray]` is `drop ParticleArray` with the billboard's depth pull capped. The engine
  tests a dropped billboard as if it stood one full size nearer the camera, so smoke is not cut by the ground
  it rises from; a 70 m flash at his mouth was tested 70 m nearer and drew over his whole body from behind
  (#247). Here it comes at most `metres` nearer (0: tested at its centre). A glow `m` metres ahead of his mouth
  given `m` never passes the mouth, whatever the view. Returns false, and drops nothing, on a malformed
  argument. The maths is `Graphics/Rendering/Effects/DecalDepth.hpp` (unit test `test_smokes.cpp`).

## A building the beam touches burns (kjBeamIgnite, version 7)

- `kjBeamIgnite [building, "ignite" | "state"]` returns 1 when the building is alight (caught), 0 when it
  is lit and about to catch (or, for `"state"`, not alight), -1 while the fire lane is off, for an object
  the lane never burns, or for one destroyed before it caught. `"ignite"` sets it alight now with
  certainty, never a roll: the lane lights it as a big fireball's catch would (a shed's or barn's
  timber; a house's windows blown in and the room behind alight, fast), through the lane's entry point
  `firespread::NotifyIgniteBuilding` (added for this). With heat physics it catches at the lane's next
  heat step (0.5 s), and the lane never catches a building that is destroyed first, so the beam holds the
  building's fall until this says 1 (`kjeamns.sqf` `KJ_beam_fnDue`, at most `KJ_beamT_igniteWait`).
  From there it burns, spreads and falls in by the lane's own rules, also after the beam destroys it.
  The beam's devastation (`KJ_beamT_devastate`, on for every kaiju) uses it for every building its
  drawn core touches.

## The beam is a 99999 degree heat source (kjBeamHeat, version 8)

- `kjBeamHeat [object, [x, y, z] contact point (world, z up), core radius m, dwell s]` returns 2 when a
  building blew out and is fully involved, 1 when the thing took the heat (a building alight, a
  vehicle's tank flash-boiled, a man burnt), -1 while the fire lane is off, on a malformed argument, for
  a thing it does not heat or one already destroyed. The owner's model (2026-11-30): the beam is an
  object at about 99999 degrees, and burning at once is only the effect of that heat. The lane's entry
  `firespread::NotifyBeamHeat` gives the touched object (only that one) a black body's radiance (sigma T^4,
  about 5.7e9 kW/m2) over the core's cross section for the dwell, and its own laws answer
  (`FireHeat.hpp` `DoseHouseExtreme`): the room it entered past flashover, and with what is left a
  structural blast (every pane out, the roof's covering lifted, every room and the attic flashed over at
  once, a fireball of 1% of its fuel and its burning debris), caught at once; a vehicle's whole fuel load
  in its fireball when it is wrecked (a pressure vessel's, a tanker's load ripped open); a man's burn
  ledger past the lethal line (his clothing alight). `kjeamns.sqf` `KJ_beam_fnHeatThing` calls it for
  everything the drawn core (and its ground splash) touches, before the kill; `KJ_beamT_heatDwell` 0.1 s.

## Not built

- A beam primitive, burning objects, heat haze, looping sounds, object scale.
- A detail texture layer for the creature (the texture study's wish). Not built, and it is larger
  than the study's 8 lines for him: a skinned Man is drawn through the software T&L path (measured
  here: a state trace in the mesh draw call printed nothing for him while his 17 sections were
  drawn), so the mesh vertex shader that makes the landscape's detail UV set never sees his
  vertices. A detail layer for him has to fill the second UV set on the software path as well.
  Not verified further.
- Fear of size as a perception rule (the roar's fear radius is the scripted stand-in).
- An event handler for footfalls and hits (the two queues above are polled instead).
