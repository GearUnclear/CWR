# h2-program-registry: one GPU program registry with parallel link (status: built and unit-tested, not landed, no measured gain)

Perf squad item H-2 (PERF-PLAN wave H, issue #216). Patch: `h2-program-registry.patch`.

## What it does
One registry for every non-world GPU program, all compiled at load:
- `GL33/GL33ProgramRegistry.{hpp,cpp}` (new): a ProgramBatch issues every compile, link and binary restore first and checks results only in Finish, so the driver can work on them in parallel. ChooseParallelCompile picks `GL_KHR_parallel_shader_compile`, then the ARB extension, else none; `POSEIDON_GL_PARALLEL_COMPILE=0` forces the serial path.
- `EngineGL33_Shaders.cpp`: the world programs are built through two batches (restores plus links of missing keys, then the binaries the driver refused); the PS UBO setup and InitLightingResources run between issue and check; the program cache file is written on a worker (`.tmp` then rename).
- Tests: new `test_program_registry.cpp` (6 `[ProgramRegistry]` cases), the W1-4 audit lines in `test_world_program_dedupe.cpp` updated, one CMakeLists line.

## Measured result
Built green (only the 5 baseline Network warnings). Unit gate green apart from the six known external-data failures (3511/3521 on the ddac9367 rebase).

Boot-cache jobs on the same base, side A the tip, side B H-2 ("InitGL to next step", ms):

| job | A cold | A warm | B cold | B warm |
|---|---|---|---|---|
| boot cache (parallel link) | 116 | 93 | 115 | 94 |
| boot cache, `POSEIDON_GL_PARALLEL_COMPILE=0` | 115 | 94 | 111 | 94 |

Stills (T1, deterministic, claim exact): four views byte-identical, three differ by at most 3 levels on at most one pixel over 2, the wet town 2 levels (rain view, perceptual only).

## Why it was not landed
No gain to land. W1-4 had already cut the program restores at boot from 144 to 36, so by the time H-2 was measured the boot step it targets was about 115 ms cold and 93 ms warm on both sides. The item stayed "queued" on the board and no landing decision was recorded.

## Base
Applies with `git apply` to graphics-remaster `ddac9367` (checked). It does not apply to the current graphics-remaster tip (`tests/unit/engine/Poseidon/CMakeLists.txt` has moved); use `git apply -3` there.

## Where it came from
The leftover worktree `sq-h-2` and the perf squad's item folder (`tmp/perf-squad/items/H-2/patch.diff`, sha256 a72ee3b6...; the worktree diff plus its three untracked files equals it). Results: `items/H-2/results/20261101-000408-hitch-boot-cache`, `-000409-stills-t1`, `-000410-hitch-boot-cache-serial`.
