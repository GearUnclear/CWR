# Uslu dur!

**Uslu dur!** (UD for short) is a total overhaul of *Arma: Cold War Assault*, the 2001 game first released as *Operation Flashpoint*. It has two halves:

- **A reworked engine**, built on the game's open C++ source, with new lighting, weather, controls and game systems.
- **Guerrilla Mode**, a persistent single-player campaign where you start with a small resistance and try to free an occupied island.

![A man with a shotgun on his back stands on a beach at sunset as two attack helicopters fly in over the sea](site/assets/img/readme/beach-helicopters.jpg)

> **This is a work in progress.** There is no ready-made download yet: you build the engine yourself and need your own copy of the game. Guerrilla Mode runs and has many automated tests, but it has had little real playtesting.

**On this page:** [Guerrilla Mode](#guerrilla-mode) | [Graphics](#graphics) | [All gameplay features](#gameplay-features-in-the-mod-now) | [Planned gameplay](#planned-gameplay) | [What you need](#what-you-need) | [Build and play](#build-install-and-play) | [Licence and credits](#licence-and-credits)

The pictures come from the game engine. They are staged scenes and test views with a free camera, mostly shot for our videos, not moments from a normal play session.

## Guerrilla Mode

You pick an island, an occupier and a resistance faction, then play one saved campaign. Campaigns are ready for Malden and Everon from the base game, and for Sinai and South Lebanon with the *Lost Brothers* (LoBo) mod. You win by taking every main enemy base. You lose if you have no headquarters and hold no base or town.

### Hide in plain sight

Each enemy squad judges you for itself. A rifle in your hands, a rifle on your back and no weapon at all mean different things to them, and squads that saw you fight remember it.

![An unarmed man in a white shirt walks down a village street past a soldier with a rifle on his back](site/assets/img/readme/undercover-guard.jpg)

*An unarmed civilian walks past a guard.*

### Build a resistance

Win towns over, take enemy posts, earn money and manpower, and spend them on fighters and gear. Companions have names, get better with experience, and stay dead if they die.

![Seen over the shoulder of a man with a shotgun, a group of men run up a hill toward him in hazy orange light](site/assets/img/readme/recruits-at-dusk.jpg)

*Men run up to join a fighter, in a scene staged for a video. In the game you recruit from an action menu.*

### Face an occupier that answers

The occupier has a limited pool of troops and decides where to send them. It acts on what its men have seen or been told, not on where you really are.

![Three soldiers with rifles on their backs walk up a village street with civilians on both sides of the road](site/assets/img/readme/street-patrol.jpg)

*Soldiers on a village street.*

## Graphics

**Remastered lighting** is on by default. It adds soft shadows, fog and mist, moonlight, per-pixel lamps and headlights, and reflections on calm water, using the models and textures the game already has. To go back to the original look, set *Options > Graphics > Lighting* to *Classic*.

![A man lies in tall grass at night, aiming a shotgun, lit by a beam of light from a watchtower](site/assets/img/readme/night-searchlight.jpg)

*Night lighting, in a scene staged for a video.*

**Volumetric clouds** stand in the world instead of being painted on the sky. They are also on by default and have their own row in the graphics options.

![Large white and grey clouds over green fields, trees and a small farmhouse, with low sun from the right](site/assets/img/readme/volumetric-clouds.jpg)

*Afternoon clouds over Everon.*

## Gameplay features in the mod now

Everything here is built and in the source. Some of it still needs more testing, as noted.

**Starting a campaign**

- Choose the island, the occupier, the resistance and your start town.
- Put any available faction on any available island, on either side.
- Choose your character from a list with a 3D preview, and dress your side as fighters or as civilians.
- Save and load a campaign that keeps its zones, troops, companions, money and history.
- Play short practice missions from the main menu: a guided tour of the systems, undercover, enemy reaction forces, and the market.

**Taking ground**

- Capture a military post by clearing it and holding it. Any live enemy inside stops your progress.
- Win a town by raising its support, then standing in it with no occupier troops around.
- See who holds a town from its map marker and from the flag flying near it.
- Enemy posts keep their losses while you are away, and slowly recover if left alone.

**Undercover**

- Each enemy squad decides for itself whether you look like a civilian, a suspect or an enemy.
- It looks at your weapon (in hand, on your back or none), your distance and which way you face.
- Squads that saw you fight remember you. Others can still be fooled.
- A civilian car hides you. A stolen military vehicle passes at a distance but not up close.

**People and money**

- Earn money from the ground you hold, and manpower from your towns.
- Recruit fighters and specialists at your headquarters, and pay to train your squad.
- Collect weapons from fallen enemies. Enough of one type unlocks it for your fighters.
- Lead named companions who gain rank and skill, earn nicknames and die for good.
- Set up a headquarters with a weapon cache and a garage, and pay to move it.
- Buy weapons and vehicles from dealers in the towns, and have them delivered to your headquarters.
- Lock captured or bought vehicles in the garage to keep them.

**Life in the towns**

- Civilians walk the streets, panic when shooting starts, and turn against whoever kills them.
- Ask civilians for money, or threaten them for it and lose their goodwill. Some fight back.
- Now and then an armed civilian turns on both sides.
- Occupier soldiers harass civilians and sometimes kill them in public. Anger at this can later turn into support for you.
- Carry aid from two relief posts to other towns to gain support without a shot. *Some game tests for this are still to be run.*

**Roads**

- Civilian cars drive between towns, park and react to danger.
- Occupier patrols and rare supply convoys use the same roads.
- Stop a car at gunpoint. The driver gives it up or tries to escape.

**The occupier**

- It has a limited pool of troops that refills slowly.
- Squads move from unaware to searching to full alarm, and nearby bases send help.
- It sends soldiers on foot, in trucks, with armour and by helicopter to retake towns and bases.
- Jets and attack helicopters strike your fighters and the towns you hold. Strikes also turn people against the occupier.
- Three large waves of reinforcements arrive as it loses control of the island.
- People in towns that favour the occupier may tell it where your fighters are.
- It can attack and destroy your headquarters.
- It brings out better troops and vehicles as the war grows.
- Three named enemy commanders are on the island for you to hunt. Each stays dead once killed.

**Journal**

- The map screen has a journal with events, goals, supplies, people, places and a handbook.
- Your companions and the enemy commanders have names, faces and life stories, and each campaign has its own history.

**Soldiers, vehicles and controls**

- Lean left and right with Q and E in single player.
- Hold the right mouse button to zoom, or tap it to use the sights.
- Look around freely with the mouse while you drive or fly. The keys steer.
- Use the Arma 3 style control preset.
- Aim the machine guns on jeeps and similar vehicles lower, at enemies close by. *In progress.*
- Fog hides you: enemies do not see through fog that you cannot see through.

**For modders**

- Add your own factions and islands as data. See [faction packs](arma_CWR/guerrilla-mode/FACTION-PACKS.md) and [island packs](arma_CWR/guerrilla-mode/ISLAND-PACKS.md).

### Experiments

These are in the source but are not part of a normal game.

**Wildfire is off by default.** Fire can spread through grass, brush and trees with the wind, hurt and scare soldiers, and block enemy sight with smoke. It only runs if you set the environment variable `POSEIDON_XP_FIRESPREAD=1` before you start the game.

![A man runs across a field beside a long wall of burning grass, with smoke over the houses behind it](site/assets/img/readme/grass-fire.jpg)

*The wildfire experiment, switched on.*

**Creatures** do not appear in Guerrilla Mode. Their finished model files are not in this repository, so you cannot play with them from a fresh clone.

![A thin green creature with a long snout, back spines and long claws runs along a grassy cliff by the sea](site/assets/img/readme/creature-experiment.jpg)

*One of the creature experiments.*

## Planned gameplay

None of this is finished, and plans can change. The [roadmap](roadmap/README.md) and the [issue list](https://github.com/GearUnclear/CWR/issues) have the details.

**Smarter soldiers**

- Soldiers who duck and take cover when bullets pass close by.
- Morale that drops with losses and rises with friends nearby.
- Squads that retreat toward cover, not just away.
- Better choice of targets, such as leaders and machine gunners.
- Squads that share what they have seen by radio, and forget it over time.
- Standing, crouching, lying down and hiding in cover matter more for being seen.

**A tighter occupation**

- Roadblocks with guards who stop, question and search drivers, with queues of cars.
- Curfews, papers checks and temporary roadblocks after an attack.
- Town closures, raids that destroy houses, and villages moved into fenced camps.
- Roads cut off with walls and wire.
- Fake guerrilla squads that work for the occupier.
- Tracker teams that follow your trail after a fight.
- Companions who can be captured, held in prison and rescued.
- Informers you can find and deal with.
- New enemy posts in areas you leave alone.
- Guards placed in towns in ways that make more sense.

**Your resistance**

- A strategy screen to recruit, train, assign and spend.
- Your own rebel faction with its own name, look and flag.
- Guards at your headquarters.
- Coming back at your headquarters after death, for a cost in manpower.
- Recruits who take their weapons from your real stashes.
- Optional recruiting from each town's own people, with hiring fees and wages.
- An easier way to find a vehicle dealer.
- Disguises, and enemies who pass on your description.
- Journal news about what the occupier is doing.

**The world**

- Crash sites with loot, and enemy search teams that come for them.
- Buses that pick up and drop off passengers.
- Special rewards for holding airfields and seaports.
- A faction pack with the British Army and the IRA.
- Possibly a third armed side.

**Animations and controls**

- New animations, such as guards who smoke and leaders who wave their squad forward. *Partly made, not in Guerrilla Mode yet.*
- Arma 3 style keyboard controls for aircraft.
- Leaning in multiplayer.

**Before a first release**

- A full campaign played through and signed off by people.
- Better speed, mostly for long views with Remastered lighting.
- An installer, so you do not have to build from source.

## What you need

- **The full official *Arma: Cold War Assault* Remaster** on Steam (app 65790, in its `Remastered` folder). The game's models, sounds, islands and missions are **not** in this repository.
- **The LoBo mod folder.** The setup script currently asks for it even if you only want to play Malden or Everon. It is not included here either, and we do not have a public download to point you to yet, so for now you can only finish setup if you already have it.
- **PowerShell 7** for the setup and launch scripts, and the build tools listed below.

The old Classic 1.99 version and the [free Remaster demo](https://store.steampowered.com/app/4819000) will not work. Setup refuses both.

## Build, install and play

These are the short steps for Windows. The [full setup guide](arma_CWR/guerrilla-mode/FRESH-INSTALL.md) has more detail and also covers Linux.

**1. Build.** Install Git, CMake, Clang, Ninja, ccache and vcpkg, plus the Windows SDK and the Visual Studio C++ build tools. Set `VCPKG_ROOT` to your vcpkg folder. Then, from the `arma_CWR` folder:

```powershell
cmake --preset win-x64-clang-rwdi
cmake --build build/win-x64-clang-rwdi --target PoseidonGame PoseidonTools
```

The first run is slow because vcpkg builds the libraries.

**2. Make a separate game folder.** Never run setup on your Steam folder. This script copies the files setup will change and links to the large ones. Replace the example paths with your own:

```powershell
pwsh -File tools/runtime/new-remaster-shadow.ps1 `
  -Source 'C:/Games/Steam/steamapps/common/ARMA Cold War Assault/Remastered' `
  -Destination 'C:/Games/ud-game' `
  -LoBoSource 'C:/Games/@LoBo'
```

**3. Install UD into it.** Add `-CheckOnly` first if you want to test your paths without changing anything.

```powershell
pwsh -File ./setup-guerrilla.ps1 -GameDir 'C:/Games/ud-game' -LoBoDir 'C:/Games/ud-game/@LoBo' -Tools './dist/x64-win-rwdi/PoseidonTools.exe'
```

**4. Play.** Choose **GUERRILLA WARFIGHTER** in the main menu.

```powershell
pwsh -File ./play-guerrilla.ps1 -GameDir 'C:/Games/ud-game' -LoBoDir 'C:/Games/ud-game/@LoBo' -GameExe './dist/x64-win-rwdi/PoseidonGame.exe'
```

Leave out `-LoBoDir` in this last step to play the base game islands without the mod.

To delete this game folder later, first remove the folder links inside it with `cmd /c rmdir <link>`. A delete that follows a link would reach your Steam files.

## Find your way around

| Where | What |
|---|---|
| [arma_CWR/](arma_CWR/README.md) | The engine, game mode, tools and tests |
| [Guerrilla Mode docs](arma_CWR/guerrilla-mode/README.md) | How the mode works and how its missions are installed |
| [Remastered lighting](arma_CWR/docs/graphics-remaster/README.md) | What it changes and how it works |
| [Mod plans](arma_CWR/mod-plans/README.md) | Design drafts for the AI and the occupation |
| [site/](site/index.html) | The website, as plain HTML. Open `site/index.html` from your clone in a browser |
| [roadmap/](roadmap/README.md) | What is done, in progress and planned |

Found a bug in UD? [Open an issue here](https://github.com/GearUnclear/CWR/issues). Please do not report UD bugs to Bohemia Interactive.

## Licence and credits

UD is built on the engine source, codenamed *Poseidon*, that [Bohemia Interactive released](https://github.com/BohemiaInteractive/CWR) to the community. UD is a modified version. It is not an official Bohemia Interactive product and is not affiliated with the company.

- **Source code:** GNU GPL v3.0 or later, with additional terms under Section 7. See [LICENSE](arma_CWR/LICENSE).
- **Third-party code and fonts:** under their own licences. See the [third-party notices](arma_CWR/THIRD_PARTY_NOTICES.md).
- **Game data:** not included and not covered by the GPL. Bohemia Interactive releases it separately under the [Arma Public License Share Alike](https://www.bohemia.net/community/licenses/arma-public-license-share-alike).
- **Names:** "ARMA" is a registered trademark of BOHEMIA INTERACTIVE a.s. "OPERATION FLASHPOINT" is a registered trademark of Electronic Arts Inc. The licence gives no right to use them.

Thanks to the original Operation Flashpoint team, to Bohemia Interactive for opening the source, and to the community that has kept the game alive. The full list is in [CREDITS](arma_CWR/CREDITS.md). Community work on the original game continues at [CWR-CE](https://github.com/ofpisnotdead-com/CWR-CE).
