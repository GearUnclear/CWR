# surf-d-vertex-swash: real moving water at the shore, in the vertex stage (status: finished, not chosen)

Surf squad lane D, 2026-11-13 (issue #216). Patch: `surf-d-vertex-swash.patch`.

## What it does
The landscape's sea is drawn as 50 m squares, too coarse to move a waterline. Near the camera, when a shore is within reach, this lane draws the sea with a fine patch of its own: 160 x 160 squares of 2 m (320 m, centred on the camera and snapped to 2 m so its vertices never swim), drawn from `gl_VertexID` alone with the stock water fragment program. Its vertex shader moves the water:
- swells grow as the water shoals (Green's law) until they are 0.55 of the depth, then break; they lean shoreward, travel in at the shallow-water speed and tilt the surface (the tilt feeds the water program's wave normal);
- at the waterline each bore runs up the beach as a thin sheet and slides back, so the waterline really advances up the sand and retreats (0.2 to 0.45 m above still water by beach slope, times a per-wave size of 0.4 to 1.6);
- the sea level's 12.5 s heave gives way to the surf near the shore; from 4.5 m deep and toward the patch edge (96 to 144 m) the patch is the old flat sea again and meets the landscape's faces seamlessly.

Timing: a mean period of 9 s wandering between about 7 and 12 s per stretch of shore, arrival shifted along the shore by up to two waves, a size per wave and place; nothing moves in step or repeats. On the same clock the water program draws foam on breaking crests and the round 1 fringe on the moving swash edge, and the land program wets the sand where the swash reached (drying over about 10 s) with a lace line at the last reach. Shore Water option only (part 16 of its parts mask; parts 7 gives the round 1 shore). Boats and the simulated sea level are untouched: only the drawn surface moves.

Files: `LookOptions.hpp`, `EngineGL33.hpp`, `EngineGL33_Lighting.hpp`, `EngineGL33_LightingShaders.cpp`, `EngineGL33_Queue.cpp`, `EngineGL33_Sea.cpp`, `EngineGL33_Shaders.cpp`, `test_look_options.cpp`, `test_remaster_lighting.cpp`.

## Measured result
Quiet job (3 rounds, against the tip, both with Shore Water on), GPU frame p50 / p95: coastline_sunset +0.17 / +0.16, sea_noon +0.15 / +0.15, bay_offshore +0.03 / +0.03; views without a shore unchanged within noise. So at the +0.15 ms limit on sea_noon and 0.01 over on coastline_sunset. The per-pixel work (wet sand and foam) is only +0.02 to 0.04 of it; most of the remaining ~0.1 ms is the patch pass itself, and shrinking the patch changed it little. CPU: a few uniforms, plus about 64 height reads when the camera enters a new 50 m square. The patch program links in about 10 ms at load. Views without a shore draw no patch and give stills identical to round 1.

Limits: swash and swells only within about 100 to 140 m of the camera (farther shores keep round 1's static fringe); the swash sheet is a flat level, so low ground under 0.7 m above the sea inside the patch could take a thin sheet; night local lights are not applied to the patch; one still under the sea motion fix (bay_dawn) showed no patch, not explained.

## Why it was not landed
The owner compared the surf lanes on 2026-11-15 and chose lanes A and E, which landed on graphics-remaster as the Surf option (`2dec06eb`, `4b9f5004`, `982e23a5`). Lane D is kept as research: it is the only lane that moves the real water surface, and its cost sits at the budget's edge.

## Base
Applies with `git apply` to graphics-remaster `1b007a91` (checked). It includes the SHORE-FOAM round 1 patch, which is now on graphics-remaster as `fe4e026c`, so it does not apply to the current tip without `git apply -3` and resolving.

## Where it came from
The leftover worktree `sq-surf-d` and the perf squad's item folder (`tmp/perf-squad/items/SURF-D/patch.diff`, sha256 49e2dfb3..., copied byte for byte; REPORT.txt condensed here). Owner clips and time slices: `items/SURF-D/owner` and `showcase`.
