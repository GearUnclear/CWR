# The chupacabra

A fast, lethal night creature for Uslu dur!: it stalks through trees, rushes, and kills. It is an experiment:
it runs from its own missions and is not in Guerrilla Mode.

**The model and its 19 animations are not in the repo.** They are our own work, but they are fitted to the joint
positions of the game's soldier, which were measured from Bohemia Interactive's data. Until it is settled how
that may be shared, only the parts that owe nothing to that data are here.

| Class | What it is |
| --- | --- |
| `UDChupacabra` | The model on the game's own movements |
| `UDChupacabraAnim` | The same with its own animations (only in a build with `-CustomMoves`) |

## What is here

| Folder | Content |
| --- | --- |
| `art/textures/` | The creature's texture, PNG and PAA |
| `addon/` | Config, moves and build script |
| `anim/check_moves.py` | Checks a moves class against the engine's rules, without the game |
| `Cryptid.Eden`, `ChupaModel.Eden`, `video/` | Missions, behaviour scripts and tests |

## Build

With the model and clips at hand, and an engine build of this repo (for `PoseidonTools.exe`), from the repo root:

    powershell -NoProfile -File arma_CWR\experiments\cryptid\addon\build-udchupa.ps1 -CustomMoves -ArtDir <folder> -AnimDir <folder>

`-ArtDir` holds `chupacabra.p3d` and `textures\chupa_co.paa`; `-AnimDir` holds the `.rtm` files. This makes
`tmp\@udchupa`.

## Try the behaviour without the model

    .\arma_CWR\run-game.ps1 -SkipBuild -Mission "$PWD\arma_CWR\experiments\cryptid\Cryptid.Eden"

Then run `[] exec "demo.sqs"` from the developer console. It puts the creature's behaviour on a plain civilian in
the trees, with another civilian in the field as the victim.

## Origin and licence

The texture is original work by the Uslu dur! project, painted by its own Python script with no outside images. The
configs and scripts were written for this project and refer to stock game classes by name. All of it is under the
same licence as the rest of the repo (`arma_CWR/LICENSE`). The project claims no rights in Bohemia Interactive's
names.

## Still experimental

- Under the AI it never uses its slow gaits.
- It has no pursuit steering of its own, so it can lose a victim that turns sharply.
