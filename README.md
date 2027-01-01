<h1 align="center">Uslu dur!</h1>

<p align="center"><strong>A single-player guerrilla war mod for <em>Arma: Cold War Assault</em></strong></p>

<p align="center">
  <img src="site/assets/img/readme/beach-helicopters.jpg" alt="A guerrilla fighter with a shotgun on his back watches two attack helicopters come in over the sea at sunset in Uslu dur!" width="100%">
</p>

**Uslu dur!** (UD) is a free, unofficial mod that adds a persistent single-player guerrilla campaign to *Arma: Cold War Assault*, first released in 2001 as *Operation Flashpoint*. You need the Remaster on Steam. The engine is reworked and open source.

An army holds the island. You have one named companion, enough manpower for two recruits, and 100 roubles. On Malden, an AK-47 costs 220. Leave your gun behind and you can walk past the soldiers, if none of them knows your face.

> **Status:** in active development, [built from source](#getting-started) today. A packaged release is planned. Setup needs *LoBo Reloaded*, which is coming soon. For release news, press **Watch** above, then **Custom**, then **Releases**.

<p align="center">
  <a href="#guerrilla-mode">Guerrilla Mode</a> |
  <a href="#coming-soon">Coming soon</a> |
  <a href="#for-modders">For modders</a> |
  <a href="#getting-started">Getting started</a>
</p>

## Guerrilla Mode

Pick the island, the occupier and the resistance. **Malden** and **Everon** come with the game, and LoBo Reloaded adds **Sinai** and **South Lebanon**. To win, hold every main enemy base at once.

<img src="site/assets/img/readme/undercover-guard.jpg" alt="Undercover in Guerrilla Mode: an unarmed man in a white shirt walks down a village street past a soldier with a rifle on his back" width="100%">

Sling your rifle and a soldier in front of you will not see it from afar. A soldier behind you can. Within 20 metres, nobody who sees you is fooled. A squad that knows you does not forget while you are around, but what it knows dies with its men.

Soldiers stop people in the street and say "Papers." About one stop in twelve ends with a public killing. The town's support for you drops at once. Twenty minutes later it comes back higher.

Point a gun at a driver and it is a coin toss. You get the car or you watch it leave.

When the game says a town is "ready to rise", get fighters into it and clear out the last soldiers.

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/street-patrol.jpg" alt="Three soldiers walk up a village street with civilians on both sides of the road" width="100%">
    </td>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/recruits-at-dusk.jpg" alt="Seen over a guerrilla fighter's shoulder, a group of men run up a hill in hazy orange light" width="100%">
    </td>
  </tr>
</table>

Take a town and expect the army back, on foot, in trucks or by helicopter. It plans from what its men have seen or been told. As it loses the island, up to three large waves of reinforcements arrive.

Lock a stolen truck in your garage and the game says "Beep beep." If your headquarters falls, that truck is wrecked. You lose when you have no headquarters, base or town left.

Up to three enemy commanders are out there, with names like "The Land Thief". Blowing up a commander's tank does not count as a kill. Your companion can earn a name too. If they die, the game says "Gone for good."

## Graphics

![Large white and grey clouds over green fields, trees and a small farmhouse in low sunlight](site/assets/img/readme/volumetric-clouds.jpg)

The clouds are volumetric now, and their shadows drift over the ground. The remastered lighting adds valley mist, moonlight, and muzzle flashes that light the ground. Enemies cannot see through fog that you cannot see through.

Every picture here was taken in UD.

## Coming soon

### Creatures

![A giant tusked kaiju stands on a hillside at sunset, with a tank on the slope below it](site/assets/img/readme/kaiju-and-tank.jpg)

That is a kaiju, and that is a tank at the bottom of the hill. The chupacabra is smaller and looks no friendlier. Their files are being added to this repository, and will come to the game in some capacity.

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/chupacabra-at-dusk.jpg" alt="The chupacabra, a thin creature with a long toothed snout and a spiked back, creeps past trees under a dark red sky" width="100%">
    </td>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/wildfire-and-convoy.jpg" alt="Soldiers fight beside burning trucks at night while a tall blaze consumes the forest behind them" width="100%">
    </td>
  </tr>
</table>

### Wildfire

Fire runs with the wind, and grass, brush and trees burn differently. It hurts and scares soldiers, and its smoke blocks enemy sight. It is in the source, off by default. To try it, set the environment variable `POSEIDON_XP_FIRESPREAD=1` before you start the game.

## LoBo Reloaded: coming soon

**LoBo Reloaded** is our new version of *Lost Brothers* (LoBo), the original mod from Israel. We have settled its home, declared it ours and given it a new name. It takes the war to the Sinai and South Lebanon, with the forces of the IDF, Egypt, Syria and Jordan.

> **Where we stand:** Uslu dur! supports the BDS movement and opposes the State of Israel's occupation of Palestinian land. The IDF appears in this mod as a side in the conflict, and we do not endorse it.

## For modders

Factions and islands are data. Write a [faction pack](arma_CWR/guerrilla-mode/FACTION-PACKS.md) and it appears in the new campaign menu on every installed island. An [island pack](arma_CWR/guerrilla-mode/ISLAND-PACKS.md) turns a world into a campaign. UD fixes a bug that made many community islands load with no houses or trees.

## Full feature list

All in the source now.

<details>
<summary>Campaigns, saves and the journal</summary>

- Choose the island, the occupier, the resistance and your start town. Any available faction works on any available island, on either side.
- Choose your character from a list with a 3D preview, and dress your side as fighters or as civilians.
- A saved campaign keeps its zones, troops, companion, money and history.
- Short practice missions in the main menu: a guided tour, undercover, enemy reaction forces, and the market.
- The map screen has a journal with events, goals, supplies, people, places and a handbook.
- Each campaign writes its own history of the occupation, using the real place names of the island. Your companion and the enemy commanders get faces and life stories.

</details>

<details>
<summary>Undercover</summary>

- Each enemy squad decides for itself whether you look like a civilian, a suspect or an enemy. It looks at your weapon, your distance and which way you face.
- The first time you are caught, the game says "Your face is known" and counts the enemy groups that can identify you.
- A civilian car hides you from squads that do not know you. If they do know you, do not let them see you get in.
- A stolen military vehicle passes at a distance. Up close it does not.

</details>

<details>
<summary>Towns, posts, roads and the people on them</summary>

- Clear a military post and hold it. One fighter needs about 50 seconds, three need about 18, and one living enemy inside stops it.
- Raise a town's support until it is "ready to rise", then stand in it with no occupier troops left.
- You can see who holds a town from its map marker, and from the flag on a pole near it.
- Towns you hold can go back to the occupier if support falls and its soldiers walk in.
- Enemy posts keep their losses while you are away, and slowly recover if left alone.
- Civilians walk the streets and panic when shooting starts. Kill one and the town turns against you.
- Ask a civilian for 25 roubles, or threaten them for 50. Somebody who is not afraid of you may pull a gun.
- Carry food and medicine from two aid workers to other towns. Soldiers who see you hand it out may work out who you are.
- Soldiers harass civilians, and the anger can later turn into support for you.
- Now and then an armed civilian attacks both sides.
- Civilian cars drive between towns and park. Late in the war they stop leaving occupied towns after dark.
- Point a gun at a driver. Half of them stop and run, the rest drive for it.
- Occupier patrols and rare supply convoys use the same roads.

</details>

<details>
<summary>What the army can do to you</summary>

- Squads go from unaware to searching to full alarm, and nearby bases send help.
- It has one limited pool of troops, which needs about four hours of play to refill from empty.
- It can attack and destroy your headquarters. You keep fighting as long as you hold a base or a town.
- It comes back for towns and bases on foot, in trucks, with armour and by helicopter.
- Jets and attack helicopters strike your fighters and your towns. After a strike the town supports both sides less, and people talk to the army less.
- Up to three large waves of reinforcements arrive as it loses the island.
- Better troops and vehicles appear as the war grows.
- The named commanders are a sniper, an elite officer and a tank commander, if that army can field them. Each stays dead once killed.
- People in a town that does not hate the army may tell it where your fighters are.

</details>

<details>
<summary>Money, recruits and your headquarters</summary>

- Money comes from the ground you hold, and manpower from your towns.
- Recruit fighters and specialists at your headquarters, and pay to train your squad.
- Take 25 of one weapon from dead garrison soldiers and your fighters can use it freely.
- Your one named companion gains rank and skill, earns nicknames and dies for good.
- Your headquarters has a weapon cache and a garage. You can pay to move it.
- A vehicle locked in the garage takes no damage while the headquarters stands. If the headquarters falls, every locked vehicle is wrecked.
- Dealers in the towns sell weapons and vehicles, and can deliver to your headquarters.

</details>

<details>
<summary>Controls and display</summary>

- Q and E lean your whole upper body left and right, in single player.
- Hold the right mouse button to zoom, or tap it to use the sights.
- While you drive or fly, the mouse looks around and the keys steer.
- There is an Arma 3 style control preset.
- Lamps and headlights are lit per pixel, and calm water has reflections.
- Remastered lighting and volumetric clouds are on by default. For the original look, set *Options > Graphics > Lighting* to *Classic*. Clouds have their own setting.
- The machine gun on a jeep can now aim down at a man lying close by.

</details>

## Roadmap

Planned or in progress. Plans can change. See the [detailed roadmap](roadmap/README.md).

<details>
<summary>First packaged release</summary>

- An installer, so you do not have to build from source.
- Faster rendering, mostly for long views with Remastered lighting.
- A full campaign test from start to finish.

</details>

<details>
<summary>The occupation gets worse</summary>

- Roadblocks with guards who stop, question and search drivers while the cars queue up.
- Curfews and papers checks that apply to you, and temporary roadblocks after an attack.
- Town closures, raids that destroy houses, and villages moved into fenced camps.
- Roads cut off with walls and wire.
- Fake guerrilla squads that work for the occupier. You get the blame for what they do.
- Trackers who follow your trail after a fight.
- Companions can be captured, held in prison and rescued.
- Informers you can find and deal with.
- New enemy posts in areas you leave alone.
- Better placement of guards in towns.

</details>

<details>
<summary>Soldiers, animations and controls</summary>

- Soldiers duck and take cover when bullets pass close by.
- Morale drops with losses and rises with friends nearby.
- Squads retreat toward cover.
- Soldiers pick better targets, such as leaders and machine gunners.
- Squads share what they have seen by radio, and forget it over time.
- Standing, crouching, lying down and hiding in cover matter more for being seen.
- New animations, such as guards who smoke and leaders who wave their squad forward. In progress.
- Arma 3 style keyboard controls for aircraft.
- Leaning in multiplayer.

</details>

<details>
<summary>Your side, and the rest of the island</summary>

- Your own rebel faction with its own name, look and flag. A ready-made one is called the White Shirt Rebellion.
- A strategy screen to recruit, train, assign and spend.
- Guards at your headquarters.
- A return to your headquarters after death, for a cost in manpower.
- Recruits who take their weapons from your real stashes.
- Optional recruiting from each town's own people, with hiring fees and wages.
- Disguises, and enemies who pass on your description.
- An easier way to find a vehicle dealer.
- Journal news about what the occupier is doing.
- Crash sites with loot. The enemy sends a search team for it too.
- Buses that pick up and drop off passengers.
- Special rewards for holding airfields and seaports.
- A faction pack with the British Army and the IRA.
- Creatures in the game, and wildfire in normal play.
- Possibly a third armed side.

</details>

## Getting started

### What you need

| Item | Details |
|---|---|
| **The game** | The full official [*Arma: Cold War Assault* Remaster](https://store.steampowered.com/app/65790) on Steam, in its `Remastered` folder. Classic 1.99 and the free Remaster demo are not supported. |
| **LoBo Reloaded** | The mod folder, named `@LoBo`. Not released yet. Setup stops without it, even for Malden and Everon. |
| **Tools** | PowerShell 7, Git, CMake, Clang, Ninja, ccache and vcpkg. On Windows, also the Windows SDK and the Visual Studio C++ build tools. |

The game's files and LoBo Reloaded are not in this repository.

### Build and install

These are the steps for Windows. The [full setup guide](arma_CWR/guerrilla-mode/FRESH-INSTALL.md) has more detail and covers Linux.

> **Never run setup on your Steam folder.** Step 2 makes a separate game folder for UD.

Set `VCPKG_ROOT` to your vcpkg folder, run every command from the `arma_CWR` folder, and replace the example paths with your own.

**1. Build UD.** The first build takes longer because vcpkg also builds the libraries.

```powershell
cmake --preset win-x64-clang-rwdi
cmake --build build/win-x64-clang-rwdi --target PoseidonGame PoseidonTools
```

**2. Make a separate game folder.** The script copies the files setup will change and links to the large ones.

```powershell
pwsh -File tools/runtime/new-remaster-shadow.ps1 `
  -Source 'C:/Games/Steam/steamapps/common/ARMA Cold War Assault/Remastered' `
  -Destination 'C:/Games/ud-game' `
  -LoBoSource 'C:/Games/@LoBo'
```

**3. Install UD into it.** Add `-CheckOnly` to check your paths first without changing anything.

```powershell
pwsh -File ./setup-guerrilla.ps1 `
  -GameDir 'C:/Games/ud-game' `
  -LoBoDir 'C:/Games/ud-game/@LoBo' `
  -Tools './dist/x64-win-rwdi/PoseidonTools.exe'
```

**4. Play.** Choose **GUERRILLA WARFIGHTER** in the main menu. After setup, you can leave out `-LoBoDir` here to play without LoBo Reloaded.

```powershell
pwsh -File ./play-guerrilla.ps1 `
  -GameDir 'C:/Games/ud-game' `
  -LoBoDir 'C:/Games/ud-game/@LoBo' `
  -GameExe './dist/x64-win-rwdi/PoseidonGame.exe'
```

> **Before you delete this game folder,** remove the folder links inside it with `cmd /c rmdir <link>`. A delete that follows a link would reach your Steam files.

## Documentation

See [the engine](arma_CWR/README.md), [Guerrilla Mode](arma_CWR/guerrilla-mode/README.md), [remastered lighting](arma_CWR/docs/graphics-remaster/README.md), the [design plans](arma_CWR/mod-plans/README.md) and the [website source](site/).

Found a bug in UD? [Open an issue here](https://github.com/GearUnclear/CWR/issues), not with Bohemia Interactive.

## Licence and credits

UD is built on the engine source, codenamed *Poseidon*, that [Bohemia Interactive released](https://github.com/BohemiaInteractive/CWR). UD is a modified version. It is not an official Bohemia Interactive product and is not affiliated with the company.

- **Source code:** GNU GPL v3.0 or later, with additional terms under Section 7. See [LICENSE](arma_CWR/LICENSE).
- **Third-party code and fonts:** under their own licences, in the [third-party notices](arma_CWR/THIRD_PARTY_NOTICES.md).
- **Game data:** not included and not covered by the GPL. Bohemia Interactive releases it separately under the [Arma Public License Share Alike](https://www.bohemia.net/community/licenses/arma-public-license-share-alike).
- **Pictures:** the game's own models and textures belong to Bohemia Interactive ([usage rules](https://www.bohemia.net/en/community/game-content-usage-rules)).
- **Names:** "ARMA" is a registered trademark of BOHEMIA INTERACTIVE a.s. "OPERATION FLASHPOINT" is a registered trademark of Electronic Arts Inc. The licence gives no right to use them.

Thanks to the original Operation Flashpoint team, to Bohemia Interactive for opening the source, and to everyone who still plays and patches the game. Full list: [CREDITS](arma_CWR/CREDITS.md). LoBo Reloaded builds on the work of the original *Lost Brothers* team. Community work on the original game continues at [CWR-CE](https://github.com/ofpisnotdead-com/CWR-CE).
