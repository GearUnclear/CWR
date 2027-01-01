# The chupacabra

A fast, lethal night creature for Uslu dur!: it stalks through trees, rushes, and kills. It is an experiment:
it runs from its own missions and is not in Guerrilla Mode.

Its model, texture and animations are in the repo, and the creature has its own skeleton, with its joints placed on
its own body, from the long hocks to the hunched neck.

![The chupacabra from the front, side, back and at an angle, with a close-up of its long toothed head](art/chupacabra-views.jpg)

| Class | What it is |
| --- | --- |
| `UDChupacabra` | The creature, with its own model and its own movements |
| `UDChupacabraAnim` | The same creature under its older name, kept for the missions and tests that use it |

## What is here

| Folder | Content |
| --- | --- |
| `art/` | The model (P3D and Blender file), its joints (`chupa_rig.py`), the scripts that build and paint it, and the texture |
| `anim/clips/` | The 19 animation clips |
| `anim/gen_chupa_anim.py`, `anim/gen/` | The generator that makes the clips and measures them |
| `addon/` | Config, moves and build script |
| `anim/check_moves.py` | Checks a moves class against the engine's rules, without the game |
| `Cryptid.Eden`, `ChupaModel.Eden`, `video/` | Missions, behaviour scripts and tests |

## Build

With an engine build of this repo (for `PoseidonTools.exe`), from the repo root:

    powershell -NoProfile -File arma_CWR\experiments\cryptid\addon\build-udchupa.ps1

This makes `tmp\@udchupa` from the files here and nothing else.

To change the creature, edit the scripts and add `-Rebuild`. That builds the model again in Blender 4.3 and the
clips in Python (with numpy and scipy). For a new skin, also run `art/paint/bake_texel_data.py` in Blender and
then `art/paint/paint_chupa.py`, and convert the PNG with `PoseidonTools image convert`.

## Try the behaviour without the model

    .\arma_CWR\run-game.ps1 -SkipBuild -Mission "$PWD\arma_CWR\experiments\cryptid\Cryptid.Eden"

Then run `[] exec "demo.sqs"` from the developer console. It puts the creature's behaviour on a plain civilian in
the trees, with another civilian in the field as the victim.

## Origin and licence

| Files | Origin |
| --- | --- |
| `art/chupacabra.p3d`, `chupacabra.blend`, `chupacabra_rest.json` | Built in Blender by our Python scripts (`art/build_chupacabra.py`) on joints set by hand in `art/chupa_rig.py` |
| `art/textures/` | Painted by `art/paint/paint_chupa.py`, with no outside images |
| `anim/clips/*.rtm` | Keyed by `anim/gen_chupa_anim.py` on the same joints, from poses and timings written for this creature |
| Configs, scripts, missions | Written for this project. They refer to stock game classes by name. |

The bones carry the names the engine looks for in a man. All of it is under the same licence as the rest of the
repo (`arma_CWR/LICENSE`). The project claims no rights in Bohemia Interactive's names.

## Still experimental

- Under the AI it never uses its slow gaits.
- It has no pursuit steering of its own, so it can lose a victim that turns sharply.
- Its toes dip up to 6 mm into the ground when it crawls.
- When it dies, the body comes to rest with one leg in the air.
- Its eyes do not glow in the dark yet.
