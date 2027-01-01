<h1 align="center">Uslu dur!</h1>

<p align="center"><strong>A single-player guerrilla war mod for <em>Arma: Cold War Assault</em></strong></p>

<p align="center">
  <img src="site/assets/img/readme/beach-helicopters.jpg" alt="A guerrilla fighter with a shotgun on his back watches two attack helicopters come in over the sea at sunset in Uslu dur!" width="100%">
</p>

**Uslu dur!** (UD) is a free, unofficial mod for *Arma: Cold War Assault Remastered*, the new edition of the game first released in 2001 as *Operation Flashpoint*. It adds a persistent open-world guerrilla campaign for one player. An army has occupied the island, and you start a resistance against it with one companion, a little money and hardly any weapons. There is no fixed story to follow. You decide where to strike and which towns to win over, and a saved campaign remembers what you have taken and lost.

The engine is open source and much of it has been reworked, with new lighting, volumetric clouds and an enemy army that plans its own attacks. The name is Turkish and means something like "Behave yourself!"

> **Status:** UD is in active development and there is no download yet, but a packaged release is planned. You will need your own copy of the [full Remaster on Steam](https://store.steampowered.com/app/65790). You can already [build UD from source](#getting-started), although setup also needs *LoBo Reloaded*, which is coming soon. To hear when a release is out, press **Watch** at the top of this page, then **Custom**, then **Releases**.

<p align="center">
  <a href="#guerrilla-mode-a-single-player-resistance-campaign">Guerrilla Mode</a> |
  <a href="#graphics-new-lighting-and-volumetric-clouds">Graphics</a> |
  <a href="#coming-soon">Coming soon</a> |
  <a href="#for-modders-add-your-own-factions-and-islands">For modders</a> |
  <a href="#full-feature-list">All features</a> |
  <a href="#getting-started">Getting started</a> |
  <a href="#questions-people-ask">Questions</a>
</p>

## Guerrilla Mode: a single-player resistance campaign

Guerrilla Mode is an insurgency that you run from the ground, as one of the fighters. At the start of a campaign you choose the island, the army that occupies it and the people who resist, and then you try to take the whole island back. **Malden** and **Everon** are in the base game, and LoBo Reloaded adds **Sinai** and **South Lebanon**. You win when you hold every main enemy base at the same time, and you lose when you have no headquarters, base or town left.

### Going undercover among civilians

<img src="site/assets/img/readme/undercover-guard.jpg" alt="Undercover in Guerrilla Mode: an unarmed man in a white shirt walks down a village street past a soldier with a rifle on his back" width="100%">

In civilian clothes and without a weapon, you can walk through an occupied town and the soldiers will leave you alone, unless they already know your face. You can even try it with a rifle on your back, as long as nobody sees you from behind or comes too close. If you are caught, the soldiers who saw you will remember your face, but every squad has to find out for itself. A squad that is wiped out can no longer point you out to anyone, so you have to decide quickly whether to run or to finish the fight. The next patrol down the road may still take you for a local.

### Winning over the towns

<img src="site/assets/img/readme/rifles-from-the-hay.gif" alt="Villagers working in a hay field stand up one after another with rifles in their hands" width="100%">

The manpower for new fighters comes from the towns, so you need the people who live there on your side. You can win a town over by bringing it food and medicine. To hand them out you have to stand among the people there for a while with your weapon put away, and any soldier who sees you may work out who you are. Once enough people support you, it will rise up when your fighters come in and clear out the last soldiers.

The army also turns people against itself. Its soldiers stop civilians in the street to check their papers, and sometimes they shoot one in front of everyone. The town is frightened at first, but later that anger turns into support for you.

### When the army comes back

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/street-patrol.jpg" alt="Three soldiers of the occupying army patrol a village street with civilians on both sides of the road" width="100%">
    </td>
    <td width="50%" valign="top">
      <img src="site/assets/img/readme/rocket-ambush.jpg" alt="Guerrilla fighters on a slope above the sea ambush an army truck, which bursts into flames as a rocket hits it" width="100%">
    </td>
  </tr>
</table>

To take a military post, you have to clear out the soldiers and then stay inside until it is yours. A single one left alive in there is enough to stop you, so you may be searching for him while nearby bases are already sending help.

The army wants its ground back as well. When you take a town it may return on foot, in trucks or by helicopter, and the more of the island it loses, the harder it hits back. It plans these attacks from what its soldiers have seen and what people have told them, so it helps to stay out of sight and on good terms with the locals. Hunting down its named commanders, such as "The Land Thief", takes them out of the war for good.

You can lose people for good too. Your companion is with you from the first day, gains rank and earns nicknames along the way, and if they die, nobody replaces them.

## Graphics: new lighting and volumetric clouds

![Volumetric clouds, white and grey, over green fields, trees and a small farmhouse in low sunlight](site/assets/img/readme/volumetric-clouds.jpg)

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

## For modders: add your own factions and islands

Factions and islands are described in data files, so you can add your own without touching the engine. A [faction pack](arma_CWR/guerrilla-mode/FACTION-PACKS.md) shows up in the new campaign menu on every installed island, and an [island pack](arma_CWR/guerrilla-mode/ISLAND-PACKS.md) turns a world into a full campaign. If you want to go further, the whole engine is here as well. It is a C++ engine for military simulation, with soldiers, vehicles and aircraft on large open islands, and you can study and change it under the GPL.

## Full feature list

Everything in this list is in the source today. Open a group to read more about it.

<details>
<summary>Campaigns, saves and the journal</summary>

Every new campaign starts with a few choices. You pick the island, the army that occupies it, the people who resist and the town you start in, and any available faction works on any available island, on either side. You also choose your own character from a list with a 3D preview, and decide whether your side dresses as fighters or as civilians.

When you save, the campaign keeps its zones, troops, companion, money and history, so you can come back to the same war later. The map screen has a journal where you can look up events, goals, supplies, people and places, and it includes a handbook for when you forget how something works. Each campaign also writes its own history of the occupation with the real place names of the island, and gives your companion and the enemy commanders faces and life stories.

If you want to practise first, the main menu has short missions:

- a guided tour
- going undercover
- enemy reaction forces
- the market

</details>

<details>
<summary>Undercover</summary>

Each enemy squad decides for itself whether you look like a civilian, a suspect or an enemy. It judges you by your weapon, how far away you are and which way you are facing. The first time you are caught, the game tells you "Your face is known" and counts the enemy groups that can now identify you. Those squads do not forget you while you are around, so it is often better to go where nobody has seen you yet.

Vehicles can help you move around. A civilian car hides you from squads that do not know you, but if a squad does know you, make sure it does not see you get in. A stolen military vehicle also works as long as you keep your distance, because soldiers who see it up close will not be fooled.

</details>

<details>
<summary>Towns, posts, roads and the people on them</summary>

To take a military post, you clear out the soldiers and then stay inside until it is yours. This goes faster with more fighters, but a single living enemy in the post stops it. Posts keep their losses while you are away, so you can wear one down over several visits, although it slowly recovers if you leave it alone.

Map markers show who holds each town, and so does the flag on a pole near it. A town you have won is not safe forever, because it can go back to the occupier if its support falls and soldiers walk in.

Civilians walk the streets and panic when shooting starts, and if you kill one, the town turns against you. You can ask people for money or threaten them for more, but somebody who is not afraid of you may pull a gun. Two aid workers have food and medicine that you can carry to other towns, and soldiers who see you hand it out may work out who you are. Now and then an armed civilian attacks both sides.

The roads are busy too. Civilian cars drive between towns and park there, until late in the war, when they stop leaving occupied towns after dark. If you need a car, you can point a gun at the driver, and about half of them stop and run while the rest drive off. Occupier patrols use the same roads, and so do its rare supply convoys.

</details>

<details>
<summary>What the army can do to you</summary>

Enemy squads start out unaware of you, begin to search when something seems wrong, and go to full alarm when they are sure. Nearby bases then send help. People in a town that does not hate the army may also tell it where your fighters are.

The army comes back for the towns and bases it has lost, and it can attack and destroy your headquarters. All of these attacks use one limited pool of troops that takes hours of play to refill, so the soldiers it loses against you are not replaced quickly. What it can send against you:

- soldiers on foot, in trucks, with armour and by helicopter
- jets and attack helicopters that strike your fighters and your towns
- up to three large waves of reinforcements as it loses the island
- better troops and vehicles as the war grows

An air strike also costs the army something, because the town that was hit supports both sides less afterwards and its people talk to the army less.

Its named commanders are a sniper, an elite officer and a tank commander, if that army can field them, and each one stays dead once killed.

</details>

<details>
<summary>Money, recruits and your headquarters</summary>

The ground you hold brings in money, and your towns give you manpower. You spend both at your headquarters, where you can recruit fighters and specialists, and you can also pay to train your squad. Your one companion gains rank and skill as you fight.

Many of your weapons will come from the enemy. Once you have taken enough of one weapon from dead garrison soldiers, your fighters can use it freely. Dealers in the towns sell weapons and vehicles as well, and can deliver them to your headquarters.

The headquarters has a weapon cache and a garage, and you can pay to move it somewhere else. A vehicle locked in the garage takes no damage while the headquarters stands, but if the headquarters falls, the vehicle is wrecked with it.

</details>

<details>
<summary>Controls and display</summary>

On foot, Q and E lean your whole upper body left and right in single player, so you can look and shoot around a corner. You can hold the right mouse button to zoom or tap it to use the sights. While you drive or fly, the mouse looks around and the keys steer. If you come from Arma 3, there is a control preset in its style.

Remastered lighting and volumetric clouds are on by default. Lamps and headlights are lit per pixel, and calm water has reflections. For the original look, set *Options > Graphics > Lighting* to *Classic*. Clouds have their own setting.

Two old problems are also fixed. Many community islands used to load with no houses or trees, and the machine gun on a jeep could not aim down at a man lying close by.

</details>

## Roadmap

This is what we are working on or plan to add. Plans can change, and the [detailed roadmap](roadmap/README.md) shows where each part stands.

<details>
<summary>First packaged release</summary>

The first release will come with an installer, so you will no longer have to build UD from source to play it. Before that, we want the game to run faster, mostly in long views with Remastered lighting, and we want to test a full campaign from start to finish.

</details>

<details>
<summary>The occupation gets worse</summary>

Moving around the island will take more planning. Guards at roadblocks will stop, question and search drivers while the cars queue up behind them, and temporary roadblocks will appear after an attack. Curfews and papers checks will apply to you as well as to the civilians. Some roads will be cut off with walls and wire.

The towns will suffer more too. The army will close them off, destroy houses in raids and move whole villages into fenced camps. Its guards will be better placed in the towns it holds, and it will set up new posts in areas you leave alone.

It will also have new ways to get at your resistance:

- Trackers will follow your trail after a fight.
- Informers will work against you, and you will be able to find them and deal with them.
- Fake guerrilla squads will work for the occupier, and you will get the blame for what they do.
- Companions can be captured and put in prison, and you will be able to rescue them.

</details>

<details>
<summary>Soldiers, animations and controls</summary>

Firefights should feel less predictable, because soldiers will react more to what happens around them. They will duck and take cover when bullets pass close by. Their morale will drop when they lose men and rise when friends are near, and squads will retreat toward cover. They will also pick better targets, such as leaders and machine gunners.

Staying hidden will depend more on how you move, since standing, crouching, lying down and hiding in cover will matter more for being seen. Squads will share what they have seen by radio, and forget it over time.

New animations are in progress, such as guards who smoke and leaders who wave their squad forward. We also plan Arma 3 style keyboard controls for aircraft, and leaning in multiplayer.

</details>

<details>
<summary>Your side, and the rest of the island</summary>

You will be able to create your own rebel faction with its own name, look and flag, or play a ready-made one called the White Shirt Rebellion. A faction pack with the British Army and the IRA is planned as well.

Running the resistance will become a bigger part of the game. A strategy screen will let you recruit, train, assign and spend in one place, and guards will protect your headquarters. Recruits will take their weapons from your real stashes, so what you collect decides what they carry. As an option, you will be able to recruit from each town's own people, with hiring fees and wages. When you die, you will return to your headquarters and it will cost you manpower.

Going undercover will change too. You will be able to wear disguises, but enemies will pass on your description to each other.

There will also be more going on across the island:

- crash sites with loot, where the enemy sends a search team for it too
- special rewards for holding airfields and seaports
- buses that pick up and drop off passengers
- an easier way to find a vehicle dealer
- journal news about what the occupier is doing
- creatures in the game, and wildfire in normal play
- possibly a third armed side

</details>

## Getting started

For now, playing UD means building it from source. You need the items below first, including LoBo Reloaded, which is not out yet. After that there are four steps.

### What you need

| Item | Details |
|---|---|
| **The game** | The full official [*Arma: Cold War Assault* Remaster](https://store.steampowered.com/app/65790) on Steam, in its `Remastered` folder. Classic 1.99 and the free demo are not supported. |
| **LoBo Reloaded** | The mod folder, named `@LoBo`. Not released yet. Setup stops without it, even for Malden and Everon. |
| **Tools** | PowerShell 7, Git, CMake, Clang, Ninja, ccache and vcpkg. On Windows, also the Windows SDK and the Visual Studio C++ build tools. |

### Build and install

These steps are for Windows. If you use Linux or want more detail, follow the [full setup guide for Windows and Linux](arma_CWR/guerrilla-mode/FRESH-INSTALL.md) instead.

> **Never run setup on your Steam folder.** Step 2 makes a separate game folder for UD.

Before you start, set `VCPKG_ROOT` to your vcpkg folder. Run every command from the `arma_CWR` folder, and replace the example paths with your own.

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

## Questions people ask

### Do I need the original game?

Yes. UD does not include the game's data, so you need your own copy of the full [Remaster on Steam](https://store.steampowered.com/app/65790). The older 1.99 version and the free demo do not work with UD.

### Can I download it now?

Not yet. UD is free, and a packaged release with an installer is planned. Until then you have to build UD from source, and you also need LoBo Reloaded, which is not out yet.

### Is it single-player or multiplayer?

Guerrilla Mode is made for one player. You fight beside a companion and recruits that the computer controls. The game's own multiplayer menu is still there, but the guerrilla campaign does not use it.

### Does it run on Linux?

The engine can be built on Linux, and the [setup guide](arma_CWR/guerrilla-mode/FRESH-INSTALL.md) covers it. We have not yet confirmed that everything works there with the full game, so expect to solve some problems yourself.

### Is this an official release?

No. UD is an unofficial, modified version, built on engine source that was released under the GPL. The [licence section](#licence-and-credits) explains what belongs to whom.

### Can I add my own faction or island?

Yes, and you do not have to change the engine for it. A faction is a data file that lists its soldiers, vehicles, weapons and flag, and it can use units from other addons. For an island, a tool in this repository makes a first version of the campaign from the map, and you then adjust it by hand. The guides for [factions](arma_CWR/guerrilla-mode/FACTION-PACKS.md) and [islands](arma_CWR/guerrilla-mode/ISLAND-PACKS.md) take you through it.

## Documentation

If you want to know how UD works inside, start with the page for the part you are interested in:

- [Guerrilla Mode](arma_CWR/guerrilla-mode/README.md)
- [Engine](arma_CWR/README.md)
- [Remastered lighting](arma_CWR/docs/graphics-remaster/README.md)
- [Design plans](arma_CWR/mod-plans/README.md)
- [Website](site/)

If you find a bug in UD, please [open an issue here](https://github.com/GearUnclear/CWR/issues) and not with Bohemia Interactive.

## Licence and credits

UD is built on the engine source, codenamed *Poseidon*, that [Bohemia Interactive released](https://github.com/BohemiaInteractive/CWR). UD is a modified version. It is not an official Bohemia Interactive product and is not affiliated with the company.

- **Source code:** GNU GPL v3.0 or later, with additional terms under Section 7. See [LICENSE](arma_CWR/LICENSE).
- **Third-party code and fonts:** under their own licences, in the [third-party notices](arma_CWR/THIRD_PARTY_NOTICES.md).
- **Game data:** not included and not covered by the GPL. Bohemia Interactive releases it separately under the [Arma Public License Share Alike](https://www.bohemia.net/community/licenses/arma-public-license-share-alike).
- **Pictures:** the game's own models and textures belong to Bohemia Interactive ([usage rules](https://www.bohemia.net/en/community/game-content-usage-rules)).
- **Names:** "ARMA" is a registered trademark of BOHEMIA INTERACTIVE a.s. "OPERATION FLASHPOINT" is a registered trademark of Electronic Arts Inc. The licence gives no right to use them.

Thanks to the original Operation Flashpoint team, to Bohemia Interactive for opening the source, and to everyone who still plays and patches the game. Thanks also to the original *Lost Brothers* team, whose work LoBo Reloaded builds on. The full list is in the [CREDITS](arma_CWR/CREDITS.md), and community work on the original game continues at [CWR-CE](https://github.com/ofpisnotdead-com/CWR-CE).
