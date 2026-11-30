# surf-b-shore-distance-field: shore surf from a shore distance field (status: finished, not chosen)

Surf squad lane B, 2026-11-13 (issue #216). Patch: `surf-b-shore-distance-field.patch`.

## What it does
Once per island, on the terrain lighting worker right after the terrain horizon map, the engine builds a signed distance to the waterline for six sea levels (0 to 5 m, the tide's range), measured on the landscape's own triangles, so its zero line is the drawn waterline. Abel: 512 x 512 texels at 25 m, 6 layers, 3 MB on the GPU (16-bit), built in 74 to 84 ms and logged. The tide needs no rebuild: the shader mixes the two layers either side of it.

The sea and land programs use it (behind the Shore Water option):
- Crests are lines parallel to the coast that come in and slow down near the beach at the shallow-water speed, and turn white where the water is about as shallow as the wave is high: a white front with a foam trail thinning to lace.
- On the sand each wave runs up as a thin sheet with a foam lip, slides back, and leaves lace and wet sand that dries over a few seconds; the run-up is measured in height, so it reaches less far up a steep beach.
- One wave about every 8.5 s, shifted along the coast by slow drifting plane waves (roughly 7 to 11 s per stretch), each wave its own strength with a bigger set every six or seven, cusps about every 10 m. Nothing loops.
- The surf uses the tide's sea level without the engine's 12.5 s heave, so it does not move in step along the shore (the drawn water edge still heaves).

`POSEIDON_XP_SURF_FIELD=0` turns the field surf off at run time for A/B. Files: new `ShoreField.hpp/.cpp` and `test_shore_field.cpp`, plus `TerrainHorizon.hpp`, `TerrainLighting.cpp`, `EngineGL33.hpp`, `EngineGL33_Lighting.{hpp,cpp}`, `EngineGL33_LightingShaders.cpp`, `EngineGL33_Sea.cpp`, `test_remaster_lighting.cpp`, `test_gl_state_cache_audit.cpp`, the unit CMakeLists.

## Measured result
Quiet machine, quick set, 3 rounds, GPU frame p50 / p95 change against the tip, both with Shore Water on: coastline_sunset +0.11 / +0.10, bay_offshore +0.16 / +0.16, sea_noon +0.17 / +0.17, surf_stand_noon +0.09 / +0.00. This lane alone against the SHORE-FOAM round 1 build it starts from: sea_noon +0.15 / +0.15, surf_stand_noon +0.09 / +0.09, noon_vista no change. So inside the +0.15 ms budget on the beach view and coastline_sunset, at or just over it on sea_noon and bay_offshore. No per-frame CPU work beyond one uniform slot and one texture bind.

Shore Water off: coastline_sunset, sea_noon, noon_fields, bay_offshore byte-identical to the tip. In-step measure along the shore (sunset hold): today 0.29 to 0.83, this lane -0.23 to 0.58, mostly near 0. Motion screens: travel and ghost fire as intended; flicker in the lower region on noon and drift at the rule's edge (0.084 and 0.082 against 0.08, the wet sheet drying). Build green, no new warnings, unit gate green apart from the six known localization failures; the new `[ShoreField]` tests and the glslang compile pass.

Limits: only Abel was looked at; the lace is value noise and can look blobby up close (no foam texture); past 1 km the fronts show as a steady band and the swash fades out 250 to 500 m from the eye.

## Why it was not landed
The owner compared the surf lanes on 2026-11-15 and chose lanes A and E ("let the user choose between a and e"); they landed on graphics-remaster as the Surf option (`2dec06eb`, `4b9f5004`, `982e23a5`). Lane B is kept as research: the distance field is reusable infrastructure if surf is revisited, and its cost sat at the budget's edge.

## Base
Applies with `git apply` to graphics-remaster `1b007a91` (checked). It includes the SHORE-FOAM round 1 patch, which is now on graphics-remaster as `fe4e026c`, so it does not apply to the current tip without `git apply -3` and resolving.

## Where it came from
The leftover worktree `sq-surf-b` and the perf squad's item folder (`tmp/perf-squad/items/SURF-B/patch.diff`, sha256 4d728d64..., copied byte for byte; REPORT.txt condensed here). Owner clips and time slices: `items/SURF-B/owner`.
