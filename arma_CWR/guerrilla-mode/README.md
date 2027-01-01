# Guerrilla Mode (Uslu dur! / Poseidon)

The flagship game mode of this project's **total game overhaul** of Arma: Cold
War Assault — a persistent, single-player **insurgency / territory-control**
game mode. You are one resistance fighter who liberates an island
zone-by-zone: capture outposts, build a cell (Resources ₽ + Manpower HR),
recruit and train fighters, unlock looted gear, level a named companion, and
hold ground against an escalating occupier that spawns garrisons and QRFs and
runs a graduated alert state machine — all round-tripping through
`saveGame`/`loadGame`.

Master design: [`../mod-plans/13-guerrilla-mode.md`](../mod-plans/13-guerrilla-mode.md).
Architecture: [`ARCHITECTURE.md`](ARCHITECTURE.md) — §A describes the current
hybrid (native core + event-driven scripts); the old all-SQS spine sections
are kept there marked SUPERSEDED.
Modding contracts: [`FACTION-PACKS.md`](FACTION-PACKS.md) (ship a roster) and
[`ISLAND-PACKS.md`](ISLAND-PACKS.md) (ship an island).
Optional town hiring proposal: [`REALISTIC-RECRUITING.md`](REALISTIC-RECRUITING.md)
(design only; includes the Astra critique loop and implementation gates).

**Core requirement (delivered as data, Phase 1.5):** factions and islands are
**swappable at new-game**. Island facts (zones, positions, tuning, the civilian
population) live in the mission's `description.ext` (`CfgGuerrillaZones` /
`CfgGuerrillaFactions`); faction facts (unit tiers, vehicles, officer,
recruit/companion/loot classes) live in the global **faction library** below;
the scripts contain **zero classnames and zero side strings**. The new-game UI
publishes `gmSelOccupier`/`gmSelResistance`; the engine resolves them and hands
scripts the side strings via the `gmOccupierSide`/`gmResistanceSide` nulars
(Demo defaults: EAST vs GUER).

**Characters have names they earn.** A new campaign gives each companion a
first name and surname from the resistance faction's regional `namePool`.
At SERGEANT (250 XP), the companion earns one prefix, describer or title;
at COLONEL (1900 XP), a second, different slot marks Legend status. For
example: `Yazan Barghouti` → `Yazan "The Hawk" Barghouti` →
`Yazan "The Hawk" Barghouti The Brave`. Each award appears as an on-screen
announcement and in the journal. The canonical name is written onto the body,
so labels, rosters, diaries and dossiers agree. Earned names and deeds remain
in the memorial after death.

The campaign seed also generates a history using the island's place names.
Names and prose are resolved once and saved; existing saved characters keep
their identities. Enemy Legends draw personal names from the issue's supplied
`western_evil` bank: `western`, or `british`/`israeli` when the occupier selects
that region. Other occupier regions use `western`. Their nickname words always
come from the hostile bank, and resistance nicknames from the friendly bank.

### Faction library

`CfgGuerrillaFactions` is **not** authored per island. The engine builds the
table as the UNION of a global block and the island template's own, the island
winning on a class-name collision (`Game/Guerrilla/FactionSources.*`), so a
roster ships once and shows up on every island:

- **Vanilla rosters (WEST / EAST / GUER)**:
  [`config/guerrilla-factions.hpp`](config/guerrilla-factions.hpp). The
  installer copies it to `<GameDir>\bin\guerrilla-factions.hpp` and makes sure
  `<GameDir>\bin\config-extra.cpp` `#include`s it; the engine merges that file
  into the global config last. An existing `config-extra.cpp` is appended to,
  never overwritten.
- **Ready-made rebel presets** live in the same file, after the stock rosters.
  The first is `WhiteShirtRebellion` (issue #237): the GUER motor pool with
  every fighter in the stock pale work shirt. Its bodies are in
  [`config/guerrilla-hq.hpp`](config/guerrilla-hq.hpp).
- **@LoBo rosters (IDF, EgyptFrontier, EgyptArmy, Syria, Jordan, Hizballah,
  PLO, PLO_East)**: `guerrilla-mode/config/lobo-factions.hpp`, installed into
  `@LoBo\bin\config.cpp` by `tools/lobo/install-lobo-factions.ps1` (rerun
  after an @LoBo reinstall; the `@lobofixup` test fixture `#include`s the same
  header so the lobo lanes never depend on the install).
- **`class CIV` is island-owned and never global.** It names the population
  models and ambient-traffic hulls of *that island's* data set, so each
  template's `description.ext` keeps exactly that one faction class. A unit
  test pins it.
- **An island override** is a global class redeclared in a template's own
  block. It replaces the whole class (no per-key merge), needs a comment
  saying what differs, and has to be listed in that same test.
  `Guerrilla.Demo`'s `GUER` is the only one today.
- **A mod ships its own** by putting a `class CfgGuerrillaFactions` in an
  addon pbo's config, in its `<mod>\bin\config.cpp`, or in another
  `bin\config-extra.cpp` include - all three land in `Pars` and join the
  table. No template edit and no engine change are involved.

**Authoring one: [`FACTION-PACKS.md`](FACTION-PACKS.md).** It carries the full
key contract (arrays, plain values, which config bank each is probed against),
the `side` / `sideTwin` semantics, the fallback ladder per key family, the
outfit keys, the menu-gating rules, a minimal worked `config.cpp` that is a
committed test fixture, and the three validating tools with their exact
invocations and output grammar:
`PoseidonTools mod doctor`, `guerrilla lint` and `guerrilla probe`. The
annotated reference roster stays `config/guerrilla-factions.hpp`.

---

## What this is (the C++ ↔ script split, Phase 1.5)

The simulation CORE is **native C++** (`engine/Poseidon/Game/Guerrilla/`),
activated only when a mission defines `class CfgGuerrillaZones` — no config,
no overhead, ordinary missions unaffected. The mission scripts are a thin
**event-driven policy layer**.

| Layer | What it owns | Where |
|-------|--------------|-------|
| **ZoneRegistry** (native) | zone table from config, fog-of-war reveal, marker repaint, capture flips, CITY support, heat spikes/income taps, zone events | `engine/Poseidon/Game/Guerrilla/ZoneRegistry.*` |
| **AlertMachine** (native) | per-zone GREEN/YELLOW/RED FSM (knowsAbout bands, disengage window), last-known position, undercover-break detection, alert events | `engine/Poseidon/Game/Guerrilla/AlertMachine.*` |
| **GarrisonCache** (native) | occupier garrison distance-cache (reserve ↔ live groups), officer-first spawn from faction data, survivor write-back, garrison events | `engine/Poseidon/Game/Guerrilla/GarrisonCache.*` |
| **Native persistence** | zones/alert/garrison + registered event handlers serialize; `campaignLoaded` event fires after a load | the three `Serialize` impls + `World::Serialize` |
| **Journal** (native) | the map screen's notepad as the resistance dossier, in the notepad's stock look (Garamond titles, typed Courier reports, short handwritten remarks in ink): Contents (the Notes tab), Dispatches, Operations (the Plan tab: Objectives, Suggested actions, Supplies, Resistance strength), People + The roster, Places + a page per zone, Chronicles + The record, Reference + the handbook chapters; lists paginate at five entries onto `<page>_2` continuations; fed by the scripts through `gmJournal*` (`gmJournalNote` tags a line with its zone and kind), serialized as `GuerrillaJournal` | `engine/Poseidon/Game/Guerrilla/Journal.*` + `UI/Guerrilla/GuerrillaJournalPages.*` (Gather) + `JournalCompose*` / `JournalRender.*` / `JournalManual.*` / `JournalText.*` |
| **Legends** (native) | the campaign's cast: a stable id per character, the EARNED display name a companion grows into (regional first name and surname, then a nickname slot at SERGEANT and a second at COLONEL), the face, a generated biography, the recorded deeds, the three enemy commanders (placed, guarded, marked and killable: see [Enemy Legends](#enemy-legends-the-three-commanders) below), and the seeded campaign HISTORY the journal's History page reads. It observes `GM_COMP_*` and owns identity only: `companions.sqs` still owns XP, rank and permadeath. `gmLegend*`; serialized as `GuerrillaLegends` | `engine/Poseidon/Game/Guerrilla/LegendRegistry.*` + `LegendNames.*` / `LegendPlacement.*` / `FactionHistory.*` |
| **Traffic** (native) | ambient road traffic: civilian cars town-to-town, occupier patrol vehicles between occupier zones, occasional supply convoys; player-distance band spawn/despawn, armed hold-up: surrender (stop, driver bails + flees, hull released) or escape (the driver floors it); unarmed roadblock: wait, civ-driver killed-EH feeding the civilian kill ledger; `gmTraffic*` + the road queries `gmRoadNearest` / `gmRoadPath` / `gmRoadsNear` (`nearestRoads` alias); serialized as `GuerrillaTraffic` | `engine/Poseidon/Game/Guerrilla/Traffic.*` + `TrafficCommands.cpp` |
| **Mission scripts** (policy) | capture reaction (hold garrison), QRF + garrison posture, undercover establish/react, economy, War Level, loot/unlocks, recruiting, companions, Save UX | [`mission/Guerrilla.Demo/`](mission/Guerrilla.Demo/) |

Scripts talk to the core through the `gm*` command surface (`gmZoneCount`,
`gmZone`, `gmZoneSet`, `gmZoneAlert`, `gmZoneLastKnown`, `gmGarrison*`,
`gmFactionTierClass`/`gmFactionVehicle`/`gmFactionValue`, `gmBreakUndercover`,
and the `gm*OnEvent` registrations) — see ARCHITECTURE.md §A.3.

### Enemy Legends (the three commanders)

Three named enemy commanders exist in every campaign from the first tick. They
are wholly native: no mission script places, spawns, watches or kills them, and
nothing under `core/scripts/` changed for them.

**What the player sees.** All three are listed in the journal under
People > Enemy Legends from campaign start, before their bodies exist, each with
a generated name, the role that was resolved for him and the place he stands:

```
Cold Tyler Carter        Sniper, at large.
  near Outpost
```

The dossier page carries the name, that caption, the place line, the generated
biography and a photograph generated locally from the player's assets. The
selected faction roster is prepared before gameplay and cached outside the
installation; unsupported appearances show "Photograph unavailable". See
[local portrait generation](PORTRAIT_IMPLEMENTATION.md). Each also gets a red map
marker named `gmLegend_boss_<n>` reading "<name>, <role>" and an objective
`legend_boss_<n>` ("Eliminate <name>, <role>, near <zone>."). When he dies the
caption turns red and reads "<role>, defeated.", the objective goes DONE, the
marker turns green and reads "<name>, <role> (defeated)", and one diary line is written
and attributed to him, so it appears both in the campaign record and in his own
dossier record. Nothing else about the page changes: the biography and the
place are the ones he had in life, and he stays under Enemy Legends for the rest
of the campaign rather than moving to Memorials.

A defeated marker is GREEN, not black, because black is this mode's own colour
for an unrevealed zone: a black icon would read as unscouted rather than as a
finished job.

**Roles and placement.** Boss 0 asks for Sniper, boss 1 for an elite commander
and boss 2 for a tank commander; equipment is resolved from the occupier's
faction descriptor (the best rung it offers, not the day-1 rung), and a role the
faction cannot field degrades one step to the elite commander with that
faction's own units. Stands are picked once at seeding, from the persisted
campaign seed, on 350 / 550 / 750 / 950 m rings around the occupier's military
zones, off roads, out of the water and at least 400 m from the player's camp and
from each other. If the preferred stands block a complete roster, the picker
searches the remaining legal triples. If the island cannot hold three stands, the ones that could not
be placed keep their identity and their dossier, read "whereabouts unknown", get
no marker and no objective, and are never retried; one diary line says how many
commanders intelligence could name.

**Three rules that are easy to assume the other way round:**

1. **A commander stands OUTSIDE his zone's presence radius** (the inner ring is
   350 m, `zoneArea` is 150 m), so he is not part of the zone's garrison count
   and does not pin its alert. The outpost is capturable while he still lives,
   and killing him is a second, independent objective; take them in either
   order. A template that raises `zoneArea` as far as 350 m reverses this, and
   the engine logs one warning naming the reversal at seeding.
2. **A commander never respawns.** The spawn latch is persisted and set before
   the actors are created. A killed or deleted commander is never rebuilt. A
   failed creation that leaves no actors retries at the same stand after 30
   ticks, so temporary group exhaustion does not permanently remove a boss.
3. **Destroying a tank commander's tank does not complete the objective.** The
   hull link is pruned and the kill is not credited; the marker and the
   objective stay, and he fights on foot if he lives. He often survives a hull
   kill but not always, since the engine damages the crew when the hull dies.
   Only his death completes it, and killing him inside an intact tank completes
   it with the tank left standing.

**Script surface (read-only, all by row index).** `gmLegendPos i` returns
`[x, y, z]` (`[]` out of range), `gmLegendBody i` and `gmLegendVehicle i` return
the commander and his hull (`objNull` when never spawned or gone),
`gmLegendDefeated i` returns the latch, and `gmLegendMarker i` returns
`[name, type, color, text]` for his map marker (`[]` when he has none; there is
no stock `markerText` reader, which is why this one exists). `gmLegendInfo`
keeps its eight-element shape from Change 2.

**A campaign saved before this landed** keeps its three Legends with their
names, faces, biographies and dossiers, but they are never placed: placement
runs only in the seeding tick and a loaded save is already seeded, so such a
campaign reads "whereabouts unknown" against all three for the rest of its life.
Start a new campaign to hunt them.

### Dialect
SQS for the bootstrap + manager loops (`init.sqs` auto-loads; `~N`, `@cond`,
`#label`/`goto`). Synchronous helpers are `{…}` code values. The modernized
evaluator also provides `compile`, `isNil`, `setVariable`/`getVariable`,
`nearestObjects`, `distance` on position arrays, `setRank` and
`doMove`/`commandMove`. Native event handlers cannot wait, so every handler is
one line that enqueues into a `gmEvt*` global; each queue has exactly one
consuming manager (the pattern is documented in `init.sqs` and
ARCHITECTURE.md §A.4).

### Mission layout

The script core exists ONCE, in `core/`. A mission template is data plus a
two-line bootstrap; no template carries a `scripts/` directory.

```
core/                 THE shared script core (installed to <GameDir>\gmcore)
  init.sqs            THIN bootstrap: script-state seed, zone markers,
                      native event-handler registration, exec managers
  scripts/
    lib.sqs           helpers + GM_LIB_READY handshake
    capture.sqs       "captured" event -> hold garrison + notify
    qrf.sqs           alert policy: posture edges, YELLOW investigate, RED QRF
    undercover.sqs    cover establish + fired-EH + break reaction
    campaign.sqs      Save action + campaignLoaded reconciliation
    economy.sqs       ₽/HR income tick
    escalation.sqs    War Level ladder + Heat decay (GREEN-gated)
    loot.sqs          loot-on-kill stash + gear unlocks
    recruit.sqs       Camp action menu (+ recruit_action.sqs dispatcher)
    market.sqs        HQ / cache / garage / dealer action menus + the purchase
                      debit (+ market_action.sqs dispatcher); the native
                      GuerrillaBase + Market own the facts (CfgGuerrillaMarket
                      in description.ext = the dealer stock)
    companions.sqs    companion XP -> rank/skill + permadeath
    civilians.sqs     town population cache + kill queue + panic FSM
    civilian_interaction*.sqs  solicit/extort actions + visit-local opinion/fear
    shakedown.sqs     occupier street theatre + resentment ticker
    aid.sqs           aid posts + the supply run (+ aid_action.sqs dispatcher)

config/               THE global faction library (installed to <GameDir>\bin)
  guerrilla-factions.hpp  CfgGuerrillaFactions: the vanilla WEST/EAST/GUER
  config-extra.cpp        the seed bin\config-extra.cpp that #includes it

mission/Guerrilla.Demo/
  mission.sqm         one resistance player (SoldierGB) at the Camp
  description.ext     THE per-island data file: CfgGuerrillaZones (tuning +
                      zone seed + seedCities=1), CfgGuerrillaFactions (CIV +
                      any island override) and CfgGuerrillaMarket
  init.sqs            TWO LINES: a comment + [] exec "\gmcore\init.sqs"
```

The leading backslash is load-bearing: `OpenScript` strips it and resolves the
rest against the game data root (pbo banks first, then a loose file), so the
mission reaches `<GameDir>\gmcore` instead of its own folder. Core scripts
name their siblings the same way, `"\gmcore\scripts\<x>.sqs"`, including the
`addAction` dispatch paths. Mission-local scripts keep relative paths. See
ARCHITECTURE.md A.6.

Reference slices next to the templates: `Qrf.Abel` (alert -> QRF),
`Undercover.Abel` (disguise) and `Market.Abel` (HQ / cache / garage /
dealers, a 50000 R treasury and teleport debug actions) - each runs its own
bootstrap that execs the ONE core policy script it demonstrates, and each has
a direct main-menu button once installed.

**Coordinate order note:** zone `position[]` in `description.ext` is authored
in **getPos order `[easting, northing, elevation]`** — the engine documents
and converts this (`ZoneRegistry::LoadZones`). Do **not** copy positions from
`mission.sqm`, whose `position[]` middle element is the *elevation*.

---

## Build

Toolchain (Clang-only, Ninja, vcpkg, ccache) is described in the repo root
[`CLAUDE.md`](../CLAUDE.md). On this machine everything is already installed.

```sh
cmake --preset win-x64-clang-rwdi           # configure (Linux: linux-x64-clang-rwdi)
cmake --build build/win-x64-clang-rwdi      # build the engine + game + tools
```

Compiled apps stage into `dist/x64-win-rwdi/`.

### Game data
Game data is **not** in this repo. UD targets the full official Remaster
(Steam app 65790), used through a setup-prepared *shadow* copy, never the Steam
folder itself: `tools/runtime/new-remaster-shadow.ps1` builds one from the
Steam `Remastered` install, then `setup-guerrilla.ps1` prepares it (see
[`FRESH-INSTALL.md`](FRESH-INSTALL.md)). The launch and install scripts find
it through `Get-UDDefaultDataDir` in `tools/runtime/UDDataDir.psm1`:
`$env:UD_DATA_DIR`, else the target of `packages\RemasterUD`, else
`tmp\remaster-shadow-67` (the one on this machine) or `tmp\remaster-shadow`.
The Classic 1.99 install `D:\Arma_CWA\ARMA Cold War Assault [Classic]` is
unsupported: setup and the launchers refuse it, and existing `.trident.env`
files are not rewritten, so replace a Classic path explicitly. The official remaster
Demo at `D:\Arma_CWA\Arma Cold War Assault Demo [Remaster]` is not a gameplay
target; it stays for the stock-menu and multiplayer test pins and as a
reference binary (see the Tests section for why the Demo-world Guerrilla tests
don't run on it).

---

## Run the mode

**Unpacked (dev / testing — no packing needed).** The engine and the Trident
harness both load a mission straight from its folder. Copy
`guerrilla-mode/mission/Guerrilla.Abel` into the prepared shadow's `Missions/` directory
(or point the game's `--test-mission` at it) and launch it. It needs the
shared core beside it: `guerrilla-mode/core` copied to `<GameDir>\gmcore`, or
just run the installer below, which does both.

**Packaging to a `.pbo` (distribution only).** A CWA mission is a directory;
the `.pbo` is just that directory archived — pack with any standard OFP/CWA
`MakePbo` (the in-repo `TcPbo` WCX plugin covers the read/verify side inside
Total Commander). For everything in this repo the **unpacked folder is what
runs**, so packing is optional.

### Install the new-game templates

The GUERRILLA button on the main menu launches the template mission
`missions\Guerrilla.<island>` resolved **relative to the game data dir**
(either `Missions\Guerrilla.<island>.pbo` or the unpacked
`Missions\Guerrilla.<island>\mission.sqm` — `DisplayMain::OnChildDestroyed`,
`IDD_GUERRILLA_NEW_GAME` case in `UI/OptionsUIApp.cpp`). Install every
`mission/*` template there, plus the global faction library at `<GameDir>\bin`
and the shared script core at `<GameDir>\gmcore` (both go first: a template
without the core boots into a mission with no managers, and without the
library the cyclers offer only what that island declares itself):

```powershell
guerrilla-mode\install-missions.ps1                 # default: the prepared Remaster shadow (Get-UDDefaultDataDir)
guerrilla-mode\install-missions.ps1 -GameDir <dir>  # another prepared full Remaster shadow
```

Idempotent: re-run it after editing a template, the core **or the faction
library**.

**A template installs when its world is there, and the installer finds the
world itself.** It looks for `<World>.wrp` in `<GameDir>\Worlds`, then in the
entry tables of every `*.pbo` under `AddOns\`, `Dta\` and each mod folder's
`addons\` (mod folders = every `@*` beside the game dir and inside it, or
whatever `-ModDir` names). Only the pbo *header* is read, never the body, so
scanning a full install costs a second. That is why worlds shipped inside a
mod pbo - @LoBo's Sinai and Lebanon80 - no longer need `-IncludeWorld`; the
flag survives as a manual override. Each installed template prints where its
world was found; a template whose world is nowhere is skipped, and a stale
install of it is removed (a mission on a missing world silently keeps the
current island and drowns the player at sea).

### Start a Sinai campaign (@LoBo)

[`mission/Guerrilla.Sinai/`](mission/Guerrilla.Sinai/) is the second island
pack and the **reference for authoring new ones**: the same two-line
`init.sqs` into the one shared core, all island facts in its
`description.ext`, its war rosters in the @LoBo faction library. It
deliberately flips the sides:
**occupier = IDF (WEST), resistance = Egyptian Frontier Corps (EAST)** — to
prove nothing in the core assumes who resists (`defaultOccupier="IDF"` /
`defaultResistance="EgyptFrontier"` cover direct launches with no UI
selection).

1. Install the templates (above).
2. Enable the **@LoBo** mod (Sinai world + IDF/Egypt classes;
   `D:\Arma_CWA\@LoBo` on this machine) and run
   `tools/lobo/install-lobo-factions.ps1` once: it writes the eight @LoBo
   war rosters into `@LoBo\bin\config.cpp` (their blocks moved out of the
   templates' `description.ext` in issue #54 A4, so without it the Sinai and
   Lebanon80 templates have no war factions at all). The malformed
   `tracerColor` floats are tolerated by the config reader and repaired by
   `mod doctor --fix`; the addons the template spawns from are activated by
   the transitive addon walk. The `@lobofixup` test fixture is no longer part
   of the play setup.
3. Main menu → **GUERRILLA** → pick *Southern Sinai* in the island list,
   cycle OCCUPIER/RESISTANCE, OK. You spawn as a lone Frontier Corps
   rifleman at the Camp, with an IDF checkpoint 500 m east.

**Authoring a new island pack = run the scaffold**, then edit what it marks as
placeholders. [`ISLAND-PACKS.md`](ISLAND-PACKS.md) is the full contract; the
short form is:

```powershell
dist\x64-win-rwdi\PoseidonTools.exe guerrilla scaffold `
  --world <CfgWorlds class> --data-dir <package> [--mod <folder>] `
  --out guerrilla-mode\mission\Guerrilla.<class>
```

It reads the world's `CfgWorlds` entry and `.wrp`, seeds CITY zones from the
`Names` entries that pass the engine's own settlement test, places a CAMP and N
OUTPOSTs on flat dry off-road ground, samples every elevation from the
heightmap, and writes the three files a template consists of: `description.ext`,
`mission.sqm` and the two-line `init.sqs`. Re-run with `--keep-zones` to keep
hand-edited zones. Afterwards: point `defaultOccupier` / `defaultResistance` at
real faction classes, replace the `class CIV` stub if your data set ships its
own civilians, walk the placed zones in the editor, and add a
`CfgGuerrillaMarket` block if the island should have dealers. `mission.sqm`
needs only its world and the player's own addon in `addOns[]` (the engine walks
the rest at launch), and the `init.sqs` bootstrap is never edited.

Integration coverage: `tests/integration/scripting/guerrilla_sinai_swap.test.*`
(direct template launch on Sinai: flipped sides, town auto-seed, native
garrison spawn, marker colors) and
`tests/integration/ui/guerrilla_new_game_e2e.test.*` (the full menu flow
above, asserting the `gmSel*` publication and side resolution in-mission).
Both need the full CWA install + @LoBo (tags `full_cwa`, `lobo`) and the
templates installed.

### Start a Lebanon campaign (@LoBo)

[`mission/Guerrilla.Lebanon80/`](mission/Guerrilla.Lebanon80/) is the third
island pack: South Lebanon on the @LoBo *Lebanon (80's)* world
(`Lebanon80`, inside `@LoBo\addons\LoBo_Leb.pbo`), **occupier = IDF (WEST),
resistance = Hizballah (EAST)**. You spawn as a lone Hizballah rifleman at a
hill camp north of the Litani, with an IDF checkpoint 500 m east and the
Marjayoun barracks beyond it. Unlike Sinai it sets `seedCities=0`: the
Lebanon80 `Names` block is a theater map (seas, countries, mountain ranges),
not a town list, so the towns in play (Tyre, Saida, Ghajar) are explicit
hand-placed zones instead. Setup is identical to Sinai (install templates,
mount @LoBo, run the roster install); the world's `.wrp` also lives inside a mod pbo,
which the installer's world gate now detects on its own.
Integration coverage:
`tests/integration/scripting/guerrilla_lebanon80_boot.test.*` (direct
template boot: side resolution, exact 6-zone seed, native garrison spawn,
marker colors).

---

## Tests

The [human gameplay test suite](HUMAN-TESTS.md) provides 44 guided cases in
Showcase, using the same runtime core and Abel configuration as Guerrilla.
It includes civilian interactions, occupation incidents, assailants, traffic,
logistics, soldier/AI behavior and campaign persistence. Select **HUMAN TESTS**
before running staged demos; see the guide for prerequisites, separate test
sessions, the explicit enemy-road fixture and the new-game content matrix.
Its automated runner tests verify the suite plumbing, not human acceptance.
The planned Malden test lab for the Gate-Zero blockers is in
[`GATE-ZERO-TEST-MISSION-PLAN.md`](GATE-ZERO-TEST-MISSION-PLAN.md) (plan only;
the mission is not built yet).

The native systems carry unit coverage over their pure cores
(`ZoneRegistry::EvaluateTick`, `AlertMachine::EvaluateAlert`,
`GarrisonCache::Decide`/`PlanGroups`):

```sh
ctest --test-dir build/win-x64-clang-rwdi -R PoseidonTests --output-on-failure
```

The Trident integration suite is fully migrated to the `gm*` command surface
(the retired `GM_ZONES`/`zones.sqs` spine survives only in comments). The
`guerrilla_native_*` twins retain the `full_cwa` tag and should use the prepared
full Remaster shadow (execution on that data is still pending), and
`guerrilla_sinai_swap` + `ui/guerrilla_new_game_e2e` additionally need @LoBo
(`lobo`, repaired once with `PoseidonTools mod doctor <@LoBo> --fix`) and the
`install-missions.ps1` install. `guerrilla_sinai_swap` mounts @LoBo alone and
needs `tools/lobo/install-lobo-factions.ps1`; the e2e also mounts the
`@lobofixup` fixture for its `bin/config.cpp` roster, not for patched pbos.

The three Demo-world tests (`guerrilla_capture_flip`, `guerrilla_spawn_domove`,
`guerrilla_save_reload.seq`) bind to the `demo` world and their player +
resistance units are GUER classes (`SoldierGB`, …). The local remaster Demo
package (`Arma Cold War Assault Demo [Remaster]`) supplies the world
(`demo\demo.wrp`, byte-identical to `abel.wrp`) but **not** the GUER roster —
its `CONFIG.BIN` has no `SoldierG*` except `SoldierGFakeE` (issue #13) — so a
`tri --data-dir "…Demo [Remaster]"` run boot-fails on `SoldierGB` (strict-mode
fatal within ~60 ms; verified 2026-07-08). They become runnable once a
Demo-package faction descriptor remaps the resistance onto Demo's EAST/WEST
classes, or the missions' Gate-Zero class substitution lands. See
[`STATUS.md`](STATUS.md) for the full table.

---

## What is verified vs. what still needs an in-game run

**Verified by reading engine source (this pass):**
- Every native command the scripts use is registered
  (`ZoneRegistryCommands.cpp`, `GarrisonCacheCommands.cpp`; evaluator
  additions in `express.cpp`/`GameStateExt.cpp`).
- Event payloads and dispatch (`_this` binding) match the handlers
  `init.sqs` registers; handlers and queues both serialize, so the event
  plumbing survives save/load with no re-arm.
- **Created markers survive a load** (markersMap is saved by
  `World::Serialize` → `AIGlobalSerialize`) — the old on-load marker rebuild
  is correctly gone.
- `core/scripts/` is island/faction-agnostic: grep for classnames /
  side-string literals returns only comments.

**Still needs a human at the controls (the money moment):** boot
`Guerrilla.Demo`, walk to the Outpost, clear the ~8-man garrison, watch the
marker flip green and a hold garrison appear, see income tick, recruit at the
Camp, loot toward the AK unlock, trip a YELLOW→RED alert and meet the QRF,
take Petra through a promotion — then Save, reload, and confirm the campaign
resumes (zones/alert/garrisons native, companion rebuilt, one Save action).

**Known limitations (documented, not bugs):**
- The Demo faction classnames in `description.ext` are stock OFP/CWA names;
  confirm against the actual Demo `CfgVehicles`/`CfgWeapons` during the
  acceptance run and fix them **in the config** (scripts need no change).
- `seedCities=1` makes town income and the War-Level denominator scale with
  the island's town count — retune `GM_ECON_*` / the ladder there if the Demo
  world over- or under-pays.
- Undercover re-establishment after a break (disguise swap) remains a
  Phase-2 hook, as in Phase 1.

Civilian solicitation/extortion, campaign persistence and extension hooks are
documented in [CIVILIAN-INTERACTIONS.md](CIVILIAN-INTERACTIONS.md).
