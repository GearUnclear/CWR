# ex9-gpu-autodetect: GPU-aware first-boot preset (status: not landed, waits on owner question O-8a, never built on its own)

Explore lane EX9-WEAK, plan item Q-5 (issue #216). Patch: `ex9-gpu-autodetect.patch`.

## What it does
Behind `POSEIDON_XP_GPUDETECT=1`, off by default. At first boot the engine reads the video memory (`GL_NVX_gpu_memory_info` or `GL_ATI_meminfo`) and runs a short GPU probe (6 fullscreen passes of 8 texture taps and 48 maths steps into a 1920x1080 RGBA16F target, timed with `GL_TIME_ELAPSED`, best of 3 after a warm-up). The preset is the lower of the RAM class and the GPU class. With a graphics.cfg already present the probe only logs what a first boot would pick.

Class table (probe ratio against the 0.95 ms reference measured here): up to 1.5 Ultra, up to 2.5 High, up to 5 Medium, slower Low. Video memory under 2 GB Low, under 3 GB Medium, under 5 GB High. An unknown reading sets no limit (Intel exposes no video memory, so the probe decides there).

Files: `Engine.hpp` (ProbeGpu, GpuProbeResult), `EngineGL33.hpp`, new `EngineGL33_XpGpuProbe.cpp`, `GraphicsConfig.hpp/.cpp` (PickPresetFromGpu, PickPreset), `GameApplication.cpp` (the first-boot path), `test_graphicsConfig.cpp` (class table test).

## Measured result
On the RTX 4060 Ti here: probe 0.937 to 0.975 ms over 9 boots, 16380 MB, RAM 98 GB: Ultra. First-boot bench: 6 of 6 boots wrote Ultra with the switch on; switch off as today. The probe adds 7 to 22 ms to the first boot. Weaker cards were not measured; their picks are estimates from published relative speeds. AMD's extension reads free memory, not total.

## Why it was not landed
EX9-WEAK had two halves. The render-scale half (Q-4) landed on graphics-remaster as `ec0771a8` (the Render Scale row with 85%). The autodetect was not approved at that landing and was dropped from it; it waits on owner question O-8a ("On first start, should the game pick a lower preset by itself on a weaker graphics card?") and on a check on at least one weaker card.

## Base
Applies with `git apply` to graphics-remaster `1b007a91`, to `982e23a5` and to the graphics-experimental tip `eb5279e3` (all checked).

**This patch was never built or tested on its own.** It was cut out of the full EX9-WEAK lane diff (which also held the render-scale code) after the lane ended. The lane's builds of the whole diff passed the unit gate, including the class table test, but this extract needs a build and the unit gate before anyone relies on it. PoseidonGL33 sources are globbed, so the new file needs no CMake change.

## Where it came from
The leftover worktree `sq-ex9-weak` (perf squad item folder `tmp/perf-squad/items/EX9-WEAK`, REPORT.txt section "Q-5 AUTODETECT"). The Q-5 pieces were extracted into this patch by the 2026-11-30 leftover audit.
