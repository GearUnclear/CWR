# The kaiju: Dedushka, the Hound and Garagon

Three giant creatures for Uslu dur!, with everything needed to build and mount them. They are experiments:
they run from their own missions and are not in Guerrilla Mode.

| Creature | Class | Key | What it is |
| --- | --- | --- | --- |
| Dedushka | `UDDedushka` | `a` | A starved, upright bear about 40 m tall, from a closed Soviet research station. A furnace burns in his split ribcage and feeds a thin beam. |
| The Hound | `UDDedushkaHound` | `d` | The same beast with a dog's skull and a lizard's jaw and tail. Shares Dedushka's behaviour. |
| Garagon | `UDGaragon` | `g` | A 40 m quarry demon, 44 m with his fins. The fins light up in a wave before he breathes a blue-white beam, and he sweeps his tail. |

They walk, crush buildings, fight armour and aircraft, roar, and can be killed. The engine side is
`engine/Poseidon/Game/Kaiju/`; it stays off until a config or script asks for it.

## Build

You need Windows PowerShell 5.1, Python 3 and an engine build of this repo (for `PoseidonTools.exe`).
No Blender and no game data. From the repo root:

    powershell -NoProfile -File arma_CWR\experiments\kaiju\integration\addon\build-kj-dedushka.ps1
    powershell -NoProfile -File arma_CWR\experiments\kaiju\integration\addon\build-kj-dedushka.ps1 -Creatures g

The first line makes `tmp\@kj_dedushka` (Dedushka and the Hound), the second `tmp\@udgaragon`. Each mod folder
holds the creature addon, the beam addon and the sounds. Mount only one of the two at a time: they share
addon names.

When a Remaster data folder is found (`-DataDir`, default `tmp\remaster-shadow-kaiju`) the build also checks
that the configs merge onto the game's and that every creature's move graph is sound.

`-RegenClips` runs the animation generators again in place of the finished clips.

## Try it

    powershell -NoProfile -File arma_CWR\experiments\kaiju\integration\play-demo.ps1 -Creature A
    powershell -NoProfile -File arma_CWR\experiments\kaiju\integration\play-demo.ps1 -Creature G -Time night

This opens `DedushkaDemo.Eden` in a window. Use the action menu to wake him, walk him in, make him roar or fire
the beam. `-Creature` is `A`, `D` or `G`; `-Time` is `dusk`, `day` or `night`. `-GameDir` and `-DataDir` point it
at another engine build or Remaster folder, and `-DryRun` only prints the command line.

## What is here

| Folder | Content |
| --- | --- |
| `models/<creature>/` | The model (P3D), its joint file, the exporter's summary, textures (`stage/`), 14 to 24 animation clips (`anim/`) and the Blender file |
| `models/halve_paa.py` | Drops the largest level of a texture |
| `art/dedushka`, `art/hound`, `garagon/art` | The scripts that build each model and paint its textures from nothing |
| `features/roar/addon/kj_roar/` | The sounds and the script that synthesises them (`synth_sounds.py`, one folder up) |
| `integration/` | The behaviour scripts (`kj/`), the addon build, the demo missions and the tests |
| `features/`, `garagon/`, `video/` | One folder per feature, Garagon's own sources, and the shoot missions |

The Blender files name PNG textures that are not in the repo, so they open untextured. The build scripts in
`art/` and `garagon/art` paint those PNGs again at full size. Dedushka's and the Hound's body textures are here
at 2048 x 2048; the painted originals are 4096. Garagon's are at 4096.

## Origin and licence

Every model, texture, animation and sound in this folder is original work by the Uslu dur! project, made with its
own scripts. It is under the same licence as the rest of the repo (`arma_CWR/LICENSE`). No file here contains
Bohemia Interactive, mod, downloaded or stock-library data.

| Files | Origin |
| --- | --- |
| `models/*/*.p3d`, `*.blend`, `stage/*.paa` | Built and painted in Blender by our Python scripts (`art/`, `garagon/art`). Garagon follows a concept sheet supplied by the project owner. |
| `models/*/anim/*.rtm` | Keyed by `integration/addon/gen_ded_anim.py` and `garagon/anim/gen_gar_anim.py` on joints measured from our own models |
| `features/roar/addon/kj_roar/snd/*.wss` | Synthesised by `features/roar/addon/synth_sounds.py`, with no recordings |

The bones use the names the engine looks for, and the configs and missions refer to stock game classes and files by
name; neither copies them. This project claims no rights in Bohemia Interactive's names or anyone else's, and the
creatures are not connected to any film studio's.

A second sound set, played on commercial software instruments, is left out because the terms for sharing it have
not been checked. `-Sound vst` uses it where it exists. Without it every creature uses the shared roar and has no
hurt cry.

## Still experimental

- Dedushka: a body that falls among houses can be thrown or propped up in the air. The death fall is stiff.
- The Hound cannot wade out of 11 m of water.
- The light on the ground jumps when the furnace light changes.
- Garagon: on slopes his tail can hang above the ground and his body can drop up to 3 m. He turns slowly on
  the spot.
- The box stand-in of the first tests (`proxy`) is not included; `proxy/build_proxy.py` makes it.
