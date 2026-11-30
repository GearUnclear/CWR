# w2-2-wide-instanced-runs: widen instanced runs with exact draw-state rules (status: built and unit-tested, not landed, exactness unconfirmed)

Perf squad item W2-2 (PERF-PLAN wave 2, issue #216). Patch: `w2-2-wide-instanced-runs.patch`.

## What it does
Today an instanced run only takes objects within a +-5% distance band of its head. W2-2 replaces the band with the draw state the band stood for: the FogDisabled switch, the ClipUser0 software-path flag, the material, the object kind, the (empty) light list and the texture binding.
- `InstancedRunRules.hpp`: DrawState, Refusal, the old band rule kept as CommonRefusal/BandRefusal/CanJoin, PlanBaseRuns (the old run loop replayed without drawing), WideRefusal and PlanWideRunEnd.
- `SceneDraw.cpp` Pass1 run loop: plans the band runs, then builds wide runs, and before a wide head draws, replays the texture requests the band runs would have made (PrepareRunMemberTextures).
- `PerfCounters.hpp/.cpp`: three refusal counters (refuseFog, refuseState, refuseCap; `refuse=` grows from 9 to 12 values, the old prefix unchanged).
- `test_instanced_run_rules.cpp`: 6 new cases.

Exactness argument: each object is compared by its state as drawn before (its band head's when its band run was instanced, else its own) with the wide head's, and texture requests keep the per-texture minimum per frame, so the frame's request set is unchanged. Three corners are not exact: instance-order ties between coplanar same-shape duplicates that sat in different band runs; static classes whose Draw adds to Object::Draw (Building and friends) lose those extras as members (the band runs had the same hazard); replayed requests come earlier in the frame, so a texture still loading a finer level can bind it a few draws earlier. The 256 cap is not raised, and the plan's nearest-member mip request is not done.

## Measured result
Counts and quick timing (2 rounds, ring mode) against the W3-11 build on the same base:

| view | draws | runs | cpu_work |
|---|---|---|---|
| valley_0515 | 5242 to 4638 | 226 to 53 | -0.30 ms |
| broken_high | 5479 to 4916 | | -0.05 ms (noise) |
| sunrise_ridge | 1904 to 1743 | 55 to 26 | +0.01 ms (noise) |
| town_night_rain | | | +0.41 ms, void: the rain views do not repeat (objects 617 against 832) |

GPU frame unchanged on every row. Build green, unit gate green apart from the six known external-data failures (3522/3532).

## Why it was not landed
Exactness was never confirmed: the stills job (20261101-000906) came back with an empty table. The board left W2-2 "queued" with the step "read the results" never done, and no landing decision was recorded. The gain is small (about 0.3 ms CPU on the valley view only).

## Base
Applies with `git apply` to graphics-remaster `43907724` (W3-11; checked). On newer graphics-remaster tips `SceneDraw.cpp` has moved and on graphics-experimental `PerfCounters.hpp` conflicts with the xp counters: use `git apply -3` and resolve.

## Where it came from
The leftover worktree `sq-w2-2` and the perf squad's item folder (`tmp/perf-squad/items/W2-2/patch.diff`, sha256 a1c3d90f...). Results: `items/W2-2/results/20261101-000905-counts`, `-000906-stills`, `-000907-quick`.
