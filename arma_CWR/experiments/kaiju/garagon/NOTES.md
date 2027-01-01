# Garagon, the Quarry Demon: source notes

Garagon (class `UDGaragon`, addon `udgaragon`, creature key `g`) is the third kaiju of Uslu dur!.
Each lane keeps its own working notes beside its binaries in `D:\Arma_CWA_worktrees\kaiju-notes\garagon\<lane>\NOTES.md`.
This file holds what belongs with the source.

## The glow colour (lead's choice, kept by the integration lane)

The fins, the throat and the breath glow pale blue-white, about RGB (0.70, 0.85, 1.0), with a
white-hot core. Why:

- It reads against both skies he is shown under. Against the warm orange and pink of a dusk sky a
  cold blue-white stands out where an orange glow would sink into it, and against a dark night sky
  a pale, near-white light carries further than a saturated one.
- It is the opposite of Dedushka's orange furnace, so the two creatures never read alike, even as
  far-off silhouettes with one lit spot.
- It fits a creature of stone: the cold light of quartz and mica glinting in a quarry face, not
  the heat of a fire.

Where it is set: `integration\addon\creatures.json` entry `g` (`cfg`: `kjGlowR`, `kjGlowG`,
`kjGlowB`, read by `integration\kj\init.sqf` as `KJ_glowColor`), the throat light colours in
`integration\kj\fx\fins.sqs`, the breath palette in `integration\kj\beam\fire.sqs` (the `kjBreath
"spine"` lines) and the breath piece's textures in `integration\addon\gen_kjbeam.py` (`kjbeam_bhalo`,
`kjbeam_bsheath`).

## How he is wired into the shared kj\ script set (integration lane)

- Build: `integration\addon\build-kj-dedushka.ps1 -Creatures g` installs the self-contained mount
  `<git root>\tmp\@udgaragon` (udgaragon.pbo, kjbeam.pbo, kj_roar.pbo). Never mount it beside
  `@kj_dedushka`. The creature is the data entry `g` in `creatures.json`.
- His data, read off his class: `kjBreath = "spine"`, `kjFx = "kj\fx\fins.sqs"`, `kjBreathPoint`,
  `kjWeakPoint = "gar_throat"` (+ `kjWeakRight/Fwd/Up`, `kjWeakR`), `kjGlowBands = 7`, `kjTail = 1`.
  No class names are written in the scripts; a creature without the entries runs as Dedushka does.
- Breath: `kj\beam\fire.sqs` with the spine palette (thick `KJBreathSeg`, slower sweep, wider burn);
  the fin waves and the throat light are `kj\fx\fins.sqs` (+ `fins.sqf`), which reads
  `KJ_beamCharge` and `KJ_beamPhase` the way the furnace loop does.
- Weak spot: `kj\combat\init.sqf` takes the throat (`kjWeakPoint`) instead of the furnace; open and
  extra vulnerable while the breath charges and burns.
- Tail sweep: `GarTailSweep` (`garagon\addon\moves_garagon_extra.hpp`), `kj\crush\tail.sqs`, the
  brain's state `tail` and order word `tail`.
- Stand-in: `garagon\addon\make-standin.ps1` (creature A's model in the udgaragon addon) until the
  art lane's model build exists.
- Tests: `integration\tests\gar_breath`, `gar_tail`, and the shared gate tests with `-Params garagon`.
