<h1 align="center">Uslu dur!</h1>

<p align="center"><strong>A single-player guerrilla war mod for <em>Arma: Cold War Assault</em></strong></p>

<p align="center">
  <img src="site/assets/img/readme/beach-helicopters.jpg" alt="A guerrilla fighter with a shotgun on his back watches two attack helicopters come in over the sea at sunset in Uslu dur!" width="100%">
</p>

**Uslu dur!** (UD) is a free, unofficial mod that turns *Arma: Cold War Assault*, the game first released in 2001 as *Operation Flashpoint*, into an open-world guerrilla war. An army has occupied the island, and you start a resistance against it with one companion, a little money and hardly any weapons. There is no fixed story to follow. You decide where to strike and which towns to win over, and a saved campaign remembers what you have taken and lost.

The engine is open source and much of it has been reworked, with new lighting, volumetric clouds and an enemy army that plans its own attacks. The name is Turkish and means something like "Behave yourself!"

> **Status:** UD is in active development and there is no download yet, but a packaged release is planned. You will need your own copy of the [Remaster on Steam](https://store.steampowered.com/app/65790). You can already [build UD from source](#getting-started), although setup also needs *LoBo Reloaded*, which is coming soon. To hear when a release is out, press **Watch** at the top of this page, then **Custom**, then **Releases**.

<p align="center">
  <a href="#guerrilla-mode">Guerrilla Mode</a> |
  <a href="#graphics">Graphics</a> |
  <a href="#coming-soon">Coming soon</a> |
  <a href="#for-modders">For modders</a> |
  <a href="#full-feature-list">All features</a> |
  <a href="#getting-started">Getting started</a>
</p>

## Guerrilla Mode

At the start of a campaign you choose the island, the army that occupies it and the people who resist, and then you try to take the whole island back. **Malden** and **Everon** are in the base game, and LoBo Reloaded adds **Sinai** and **South Lebanon**. You win when you hold every main enemy base at the same time, and you lose when you have no headquarters, base or town left.

### Hiding among civilians

<img src="site/assets/img/readme/undercover-guard.jpg" alt="Undercover in Guerrilla Mode: an unarmed man in a white shirt walks down a village street past a soldier with a rifle on his back" width="100%">

In civilian clothes and without a weapon, you can walk through an occupied town and the soldiers will leave you alone, unless they already know your face. You can even try it with a rifle on your back, as long as nobody sees you from behind or comes too close. If you are caught, the soldiers who saw you will remember your face, but every squad has to find out for itself. The next patrol down the road may still take you for a local.

### Winning over the towns

<img src="site/assets/img/readme/rifles-from-the-hay.gif" alt="Villagers bent over in a hay field stand up one after another with rifles in their hands" width="100%">

The manpower for new fighters comes from the towns, so you need the people who live there on your side. You can win a town over by bringing it food and medicine, and once enough people support you, it will rise up when your fighters come in and clear out the last soldiers.

The army also turns people against itself. Its soldiers stop civilians in the street to check their papers, and sometimes they shoot one in front of everyone. The town is frightened at first, but later that anger turns into support for you.

### When the army comes back

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/street-patrol.jpg" alt="Three soldiers walk up a village street with civilians on both sides of the road" width="100%">
    </td>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/rocket-ambush.jpg" alt="Guerrilla fighters lie on a slope above the sea as a rocket hits an army truck and it bursts into flames" width="100%">
    </td>
  </tr>
</table>

The army wants its ground back. When you take a town it may return on foot, in trucks or by helicopter, and the more of the island it loses, the harder it hits back. It plans these attacks from what its soldiers have seen and what people have told them, so it helps to stay out of sight and on good terms with the locals. Hunting down its named commanders, such as "The Land Thief", takes them out of the war for good.

You can lose people for good too. Your companion is with you from the first day, gains rank and earns nicknames along the way, and if they die, nobody replaces them.

## Graphics

![Large white and grey clouds over green fields, trees and a small farmhouse in low sunlight](site/assets/img/readme/volumetric-clouds.jpg)

UD keeps the original models and textures and changes the light around them. The clouds are volumetric and cast shadows that drift over the ground, mist settles in the valleys, and nights are lit by the moon, headlights and muzzle flashes. It matters in a fight as well, because enemies cannot see through fog that you cannot see through. If you prefer the original look, you can switch back in the options.

All pictures on this page are in-game, from UD.

## Coming soon

### Creatures

![A giant tusked kaiju stands on a hillside at sunset, with a tank on the slope below it](site/assets/img/readme/kaiju-and-tank.jpg)

Yes, that is a kaiju. His name is Garagon, and he is one of three. The other two are Dedushka, a starved bear with a furnace burning inside his ribs, and the Hound, who shares the fire but has the skull of a dog. They walk through towns, crush buildings and fight tanks and aircraft. Their models, textures, animations and sounds are [in this repository](arma_CWR/experiments/kaiju/README.md), and for now they run in their own test missions.

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/dedushka.jpg" alt="Dedushka, a giant skeletal bear with fire burning inside his open ribcage, stands over a village church" width="100%">
    </td>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/chupacabra-at-dusk.jpg" alt="The chupacabra, a thin creature with a long toothed snout and a spiked back, creeps past trees under a dark red sky" width="100%">
    </td>
  </tr>
</table>

There is also a chupacabra, which is much smaller and hunts at night between the trees. All of them will come to the game in some capacity.

### Wildfire

![Soldiers fight beside burning trucks at night while a tall blaze consumes the forest behind them](site/assets/img/readme/wildfire-and-convoy.jpg)

Fires spread with the wind through grass, brush and trees. Soldiers are hurt by the flames and afraid of them, and the smoke blocks the enemy's view. Wildfire is already in the source but switched off by default. To try it, set the environment variable `POSEIDON_XP_FIRESPREAD=1` before you start the game.

## LoBo Reloaded: coming soon

**LoBo Reloaded** is our new version of *Lost Brothers* (LoBo), the original mod from Israel. We have settled its home, declared it ours and given it a new name. It takes the war to the Sinai and South Lebanon, with the forces of the IDF, Egypt, Syria and Jordan.

> **Where we stand:** Uslu dur! supports the BDS movement and opposes the State of Israel's occupation of Palestinian land. The IDF appears in this mod as a side in the conflict, and we do not endorse it.

## For modders

Factions and islands are described in data files, so you can add your own without touching the engine. A [faction pack](arma_CWR/guerrilla-mode/FACTION-PACKS.md) shows up in the new campaign menu on every installed island, and an [island pack](arma_CWR/guerrilla-mode/ISLAND-PACKS.md) turns a world into a full campaign. If you want to go further, the whole engine is here under the GPL.

## Full feature list

Everything in this list is in the source today.

<details>
<summary>Campaigns, saves and the journal</summary>

- Choose the island, the occupier, the resistance and your start town. Any available faction works on any available island, on either side.
- Choose your character from a list with a 3D preview, and dress your side as fighters or as civilians.
- A saved campaign keeps its zones, troops, companion, money and history.
- The main menu has short practice missions: a guided tour, undercover, enemy reaction forces and the market.
- The map screen has a journal with events, goals, supplies, people, places and a handbook.
- Each campaign writes its own history of the occupation, using the real place names of the island. Your companion and the enemy commanders get faces and life stories.

</details>

<details>
<summary>Undercover</summary>

- Each enemy squad decides for itself whether you look like a civilian, a suspect or an enemy. It looks at your weapon, your distance and which way you face.
- A squad that has identified you does not forget while you are around.
- The first time you are caught, the game says "Your face is known" and counts the enemy groups that can identify you.
- A civilian car hides you from squads that do not know you. If they do know you, do not let them see you get in.
- A stolen military vehicle passes at a distance. Up close it does not.

</details>

<details>
<summary>Towns, posts, roads and the people on them</summary>

- To take a military post, clear it and stand in it. One fighter needs about 50 seconds and three need about 18, but one living enemy inside stops it.
- You can see who holds a town from its map marker, and from the flag on a pole near it.
- A town you hold can go back to the occupier if its support falls and soldiers walk in.
- Enemy posts keep their losses while you are away, and slowly recover if left alone.
- Civilians walk the streets and panic when shooting starts. Kill one and the town turns against you.
- Ask a civilian for 25 roubles, or threaten them for 50. Somebody who is not afraid of you may pull a gun.
- Carry food and medicine from two aid workers to other towns. Soldiers who see you hand it out may work out who you are.
- Now and then an armed civilian attacks both sides.
- Point a gun at the driver of a civilian car. About half of them stop and run, and the rest drive off.
- Civilian cars drive between towns and park. Late in the war they stop leaving occupied towns after dark.
- Occupier patrols and rare supply convoys use the same roads.

</details>

<details>
<summary>What the army can do to you</summary>

- Squads go from unaware to searching to full alarm, and nearby bases send help.
- It has one limited pool of troops, which needs about four hours of play to refill from empty.
- It can attack and destroy your headquarters.
- It comes back for lost towns and bases on foot, in trucks, with armour and by helicopter.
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
- Your companion gains rank and skill as you fight. You only get one.
- Your headquarters has a weapon cache and a garage. You can pay to move it.
- A vehicle locked in the garage takes no damage while the headquarters stands, but it is wrecked if the headquarters falls.
- Dealers in the towns sell weapons and vehicles, and can deliver to your headquarters.

</details>

<details>
<summary>Controls and display</summary>

- Q and E lean your whole upper body left and right, in single player.
- Hold the right mouse button to zoom, or tap it to use the sights.
- While you drive or fly, the mouse looks around and the keys steer.
- If you come from Arma 3, there is a control preset in its style.
- Lamps and headlights are lit per pixel, and calm water has reflections.
- Remastered lighting and volumetric clouds are on by default. For the original look, set *Options > Graphics > Lighting* to *Classic*. Clouds have their own setting.
- Many community islands used to load with no houses or trees. That bug is fixed.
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
- Companions can be captured and put in prison, and you can rescue them.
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
- New animations, such as guards who smoke and leaders who wave their squad forward. These are in progress.
- Arma 3 style keyboard controls for aircraft.
- Leaning in multiplayer.

</details>

<details>
<summary>Your side, and the rest of the island</summary>

- Your own rebel faction with its own name, look and flag. A ready-made one is called the White Shirt Rebellion.
- A strategy screen to recruit, train, assign and spend.
- Guards at your headquarters.
- When you die, you return to your headquarters and it costs you manpower.
- Recruits take their weapons from your real stashes.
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
| **The game** | The full official [*Arma: Cold War Assault* Remaster](https://store.steampowered.com/app/65790) on Steam, in its `Remastered` folder. Classic 1.99 and the free demo are not supported. |
| **LoBo Reloaded** | The mod folder, named `@LoBo`. Not released yet. Setup stops without it, even for Malden and Everon. |
| **Tools** | PowerShell 7, Git, CMake, Clang, Ninja, ccache and vcpkg. On Windows, also the Windows SDK and the Visual Studio C++ build tools. |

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

[Engine](arma_CWR/README.md), [Guerrilla Mode](arma_CWR/guerrilla-mode/README.md), [Remastered lighting](arma_CWR/docs/graphics-remaster/README.md), [Design plans](arma_CWR/mod-plans/README.md), [Website](site/).

Found a bug in UD? [Open an issue here](https://github.com/GearUnclear/CWR/issues), not with Bohemia Interactive.

## Licence and credits

UD is built on the engine source, codenamed *Poseidon*, that [Bohemia Interactive released](https://github.com/BohemiaInteractive/CWR). UD is a modified version. It is not an official Bohemia Interactive product and is not affiliated with the company.

- **Source code:** GNU GPL v3.0 or later, with additional terms under Section 7. See [LICENSE](arma_CWR/LICENSE).
- **Third-party code and fonts:** under their own licences, in the [third-party notices](arma_CWR/THIRD_PARTY_NOTICES.md).
- **Game data:** not included and not covered by the GPL. Bohemia Interactive releases it separately under the [Arma Public License Share Alike](https://www.bohemia.net/community/licenses/arma-public-license-share-alike).
- **Pictures:** the game's own models and textures belong to Bohemia Interactive ([usage rules](https://www.bohemia.net/en/community/game-content-usage-rules)).
- **Names:** "ARMA" is a registered trademark of BOHEMIA INTERACTIVE a.s. "OPERATION FLASHPOINT" is a registered trademark of Electronic Arts Inc. The licence gives no right to use them.

Thanks to the original Operation Flashpoint team, to Bohemia Interactive for opening the source, and to everyone who still plays and patches the game. Full list: [CREDITS](arma_CWR/CREDITS.md). LoBo Reloaded builds on the work of the original *Lost Brothers* team. Community work on the original game continues at [CWR-CE](https://github.com/ofpisnotdead-com/CWR-CE).
