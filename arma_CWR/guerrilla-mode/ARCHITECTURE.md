# Guerrilla Mode Architecture Spine

This is the **canonical structure every build agent conforms to.** As of the
Phase-1.5 pass it describes a **hybrid architecture**: the simulation core is
**native C++** (`engine/Poseidon/Game/Guerrilla/`), and the mission scripts are
a thin **event-driven policy layer** on top of it. The all-SQS Phase-1 spine
this file used to bind is retired; its sections are kept below, marked
**SUPERSEDED**, because they document decisions (naming, ownership discipline,
SQS idioms) that still shape the script layer.

Master design: `mod-plans/13-guerrilla-mode.md`. The Phase-1.5 engine rewrite
landed all six issue-#1 targets (evaluator QoL, ZoneRegistry, GarrisonCache,
AlertMachine, native persistence, guerrilla game module); issue #3 moved the
island/faction data out of the scripts.

---

## A. Native systems + event-driven script layer (Phase 1.5: CURRENT)

### A.1 Activation and data (the per-island file)

Everything activates only when the mission's `description.ext` defines
`class CfgGuerrillaZones`. No class → the engine systems are inert and the
mission is an ordinary mission.

`description.ext` is now **the per-island data file** (issue #3 item 3). It
carries:

- **`CfgGuerrillaZones`**: engine tuning (all optional; defaults:
  `tickInterval=3; zoneArea=150; revealRadius=1500; cacheRadius=800;
  supportRate=5; supportFlip=60; heatCapSpike=40; defaultIncome=25;
  captureRate=6; captureCrewCap=3; captureDecayDefended=10;
  captureDecayAbandoned=2; supportDecayOccupied=0.5; supportDecayFloor=20;
  contestOutnumberRatio=4; remoteTick=1; garrisonRecoverInterval=600;
  simDiagInterval=60; budgetLiveBodies=130; budgetSideGroups=40;
  cacheInterval=5; groupSize=12; alertInterval=5; alertYellowKnows=0.5;
  alertRedKnows=1.5; alertWindowSeconds=20; alertHeatYellow=4; alertHeatRed=15;
  alertHeatBreak=25; undercoverNoticeRadius=20; undercoverBackArcCos=-0.2;
  undercoverInHandsBoost=2.0; undercoverSlungBoost=1.4;
  undercoverIdentifyAccuracy=1.5; undercoverMinVisibility=0.02;
  undercoverWarDetectScale=0.5; undercoverForgetSeconds=0;
  undercoverHeatWitness=8; undercoverBoardWitnessSeconds=10;
  trafficAmbushWindow=120; trafficAmbushRadius=1500; trafficAmbushHeat=4`), the `class Zones` seed (each zone may carry its own
  `captureRate` override; `captureRate=100` restores the legacy instant flip),
  and the town auto-seed (`seedCities=1; seedCitySupport=20`: CITY zones
  generated from the world's named towns, markers `gmZoneCity_<n>`).
- **`CfgGuerrillaFactions`**: one descriptor class per faction. The zone
  `owner` field accepts generic tokens `"OCCUPIER"`/`"RESISTANCE"`/`"NEUTRAL"`;
  the new-game UI publishes `gmSelOccupier`/`gmSelResistance` and the engine
  resolves them against the faction classes. Scripts get the resolved side
  strings from the nulars **`gmOccupierSide` / `gmResistanceSide`** (defaults
  `"EAST"`/`"GUER"`).

  **This class is NOT authored per island (issue #54 A1/A4).** The table the
  engine reads is the UNION of a GLOBAL block and the island template's own,
  the island winning on a class-name collision (whole-class replacement, never
  a per-key merge) - `Game/Guerrilla/FactionSources.*`, the one code path all
  three consumers (new-game menu, `ZoneRegistry::LoadFromConfig`, the outfit
  seam) go through. The global block is whatever lands in `Pars`: an addon
  pbo's config, a mod folder's `bin\config.cpp`, or the data dir's
  `bin\config-extra.cpp` (merged last). A war roster is not an island fact, so
  it belongs there: the vanilla WEST/EAST/GUER rosters live in
  `guerrilla-mode/config/guerrilla-factions.hpp`, installed to
  `<GameDir>\bin\`, and the @LoBo rosters in
  `guerrilla-mode/config/lobo-factions.hpp`, installed into `@LoBo\bin\config.cpp`
  by `tools/lobo/install-lobo-factions.ps1` and `#include`d by the
  `@lobofixup` test fixture (issue #56 task 2). What an island
  template's own block keeps is **`class CIV`**: the population models and
  ambient-traffic hulls of that island's data set, which *is* an island fact -
  plus any deliberate override of a global class. A unit test pins that
  (`test_guerrilla_module.cpp`, "a shipped template's own faction block holds
  only CIV"). `defaultOccupier`/`defaultResistance` name classes from the
  merged table, so they may name a class the template never declares.

**Coordinate contract (moved from init.sqs to config):** zone `position[]` is
authored in **script/getPos order `[easting, northing, elevation]`**, *not*
the `mission.sqm` `position[]` order `[easting, elevation, northing]`. The
engine (`ZoneRegistry::LoadZones`) converts to engine axes internally and every
script-facing array (gmZone tuple index 8, `gmZoneLastKnown`) is emitted back
in getPos order. Author config positions from `getPos` output, never by
copying `mission.sqm`.

### A.2 What the engine owns (deleted script loops)

| Native system | Replaces | Behavior |
|---|---|---|
| `ZoneRegistry` | `zones.sqs` | zone table from config; fog-of-war reveal; marker recolor/label with capture/support progress text - ColorGmNeutral (dark amber) for neutral and ColorGmContested (purple) while contested, both from the CfgMarkerColors block in the installed guerrilla-factions.hpp overlay, stock ColorYellow/ColorWhite without it (only repaints markers that already exist in `markersMap`: the mission still **creates** them); military **consolidation capture** (a 0..100 capture meter: climbs per tick per attacker (crew-capped) while resistance units hold the zone area with no live occupier unit inside it: positional presence per side, NOT the `liveOccupiers` bookkeeping; frozen while contested, decays when defended/abandoned; `contestOutnumberRatio` lets overwhelming defenders re-secure past a lone straggler; flip at 100; outside `cacheRadius` a zone ticks only while resistance units stand in it or its meter is above 0 (issue #71 D1, `remoteTick`; see [OFFSCREEN-CONTRACT.md](OFFSCREEN-CONTRACT.md)) and remote towns never lose support to intimidation); CITY support accrual (occupier-free town only) / intimidation decay (occupier-only presence, floored at `supportDecayFloor`) / decoupled ready-threshold + flip (needs fighters in an occupier-free town; the undercover player counts for neither); capture heat spike + income tap |
| `AlertMachine` | `alert.sqs` | per-zone GREEN/YELLOW/RED FSM from garrison `knowsAbout`, disengage window, heat spikes on escalation edges, last-known player position; drains the `UndercoverSystem`'s compromise-notification queue each tick: the first-ever compromise of the campaign (from any source) fires `undercoverBroken` + `alertHeatBreak` Heat on the zone nearest the WITNESS, later witness groups add `undercoverHeatWitness` Heat quietly with no event (the old global vehicle-mount break and its `playerInVehicle` input are deleted); also drains the `Traffic` service's violent patrol/convoy ends (`TrafficAmbush`) into a per-zone knowsAbout floor (patrol holds YELLOW, convoy pins RED, decaying over `trafficAmbushWindow`, `trafficAmbushHeat` per wreck, lastKnown = the wreck; nearest occupier zone within `trafficAmbushRadius`, else the still-occupier-held origin zone, else dropped) and attributes live traffic crews between zones to the nearest occupier zone within the same radius |
| `UndercoverSystem` | *(new 2026-07-16; replaces the global binary cover break)* | per-observer undercover perception for the player subject (SP; self-disables without a real player): each occupier group independently resolves the disguised player's perceived side at the engine's target-tracking side-resolution sites, as civilian (`TCivilian`) / suspect (`TSideUnknown`, the AI investigates) / exposed (real side), from weapon state, facing, distance, visibility and that group's own compromise memory; compromise is a serialized flag on the group's `Target` record, permanent per group by default (`undercoverForgetSeconds=0` is the decay knob); `gmUndercover` + `setCaptive` stay the script-owned baseline and are never dropped on a break |
| `GarrisonCache` | `spawning.sqs` (cache half) | occupier garrison distance-cache: integer reserve ↔ live groups across `cacheRadius` (+50 m despawn hysteresis), survivor write-back, officer-first groups (faction `officer` key), SENTRY/GUARD posture, reads script global `gmWarLevel`; D2 reserve recovery (issue #71: a distant, calm, untouched post regains 1 body per `garrisonRecoverInterval` up to the zone's `garrisonMax`, default its authored `garrison`; the per-zone clock is saved on the zone row) |
| native persistence | `persistence.sqs` | zones, alert FSM, garrison bookkeeping and **event handlers** serialize; script globals always did (GGameState); `campaignLoaded` event replaces the GM_SAVED sentinel + poll |
| `Journal` + `GuerrillaJournalPages` (Gather) / `JournalCompose*` / `JournalRender` | *(new, no script ancestor)* | the resistance dossier behind the map screen's notepad. `Game/Guerrilla/Journal` holds three plain tables fed only through `gmJournal*`: capped diary entries (stamp "Day N HH:MM" from the clock + the script `gmDayCount`, an optional zone tag and a kind plain/good/warn/danger), keyed objectives ACTIVE/DONE/FAILED/HIDDEN, keyed status lines. The pages are built in three pure stages whenever `DisplayMap::ReloadBriefingContent` runs with the ZoneRegistry active: **Gather** (`UI/Guerrilla/GuerrillaJournalPages`: `GatherGuerrillaJournalInputs` is the only world read, incl. the UI aspect from `Width2D/Height2D`; `BuildGuerrillaJournalPages` = Compose then Render), **Compose** (`JournalCompose.cpp` + `JournalComposeOps.cpp` + `JournalComposePeoplePlaces.cpp` over `JournalComposeInternal.hpp`: `(Journal, inputs) -> JournalDocument`, ordered pages of blocks of runs in the voices Title / Serif / Head / Type / SmallType / Hand / Spacer; never measures pixels; limits: dynamic lists five entries a page, a narrative hand block <= 25 words and at most two a page, one-line hand annotations exempt from the two-block cap; the prose helpers shared with Gather live in `JournalText`, the ten handbook chapters in `JournalManual`) and **Render** (`JournalRender`: binds the slots, lays each page, measures the rows with `FormatSectionRows`, keeps the leading whole blocks that fit `GetPageHeight() - 3.5 x P` less the footer, `TruncateSection`s the rest onto continuation pages named `<base>_2`, `<base>_3` (each with its own `names[0]`; `<name>/<n>` remains SplitSection's never-triggered safety net), and attaches the legacy aliases after formatting through `FindSection` + `AddName`). Page map (aliases in brackets): `Main` [`GM_CONTENTS`; the Notes tab `__BRIEFING`] Contents: the title "Resistance Dossier", the campaign line, six link entries each with a one-line serif description; `GM_DISPATCH` Dispatches: typed Threat / Objective / Latest rows + at most one hand line (the cover state, red when blown); `Plan` [`GM_OPERATIONS`; copied whole into `__PLAN`] Operations hub -> `GM_OBJECTIVES` (open, then failed in red, then done in faded hand), `GM_ACTIONS` (the moves in the hand, urgent first), `GM_SUPPLY` (treasury, manpower, income, caches, garage, dealers), `GM_FACTION` (war-level ladder 20/40/55/70/85, ground held, occupier order of battle, the `gmDoctrine` / `gmOutsideSupport` / `gmAlliedCells` stubs); `GM_PEOPLE` [`GM_CELL`] People index -> `GM_ROSTER` (per-fighter typed rows, the name a wrapping field never a fixed cell, then the Arms block from the loot manager's `Standard issue` / `Next pattern` status lines); `GM_PLACES` [`GM_ZONES`] Places index (five zone rows a page) -> `GM_ZONE_<i>` (typed facts, last seen from `seenDay/seenMinute`, what the cell has there, the zone's latest ten record lines and "N earlier lines in the record" linking `GM_RECORD`); `GM_CHRONICLES` hub (the History link appears only once the campaign has a generated history, A.8) -> `GM_RECORD` [`GM_LOG`] (every entry in the hand, newest first, a day head on each day change and atop every continuation); `GM_REFERENCE` [`GM_MAN_INDEX`] -> `GM_MAN_*` (typed; the Undercover chapter shows the live cover state and, being the longest authored chapter, is the one page the height budget continues, onto `GM_MAN_UNDERCOVER_2`). Footer on every page, bottom-pinned in P: `Contents` (once; the six top-level pages carry no separate parent link), then the parent, then `prev` / `next` inside a chain; on Contents the single pencil word. Typography in the stock RscHTML look, bound by exact CfgFonts row name (size set unconditionally, the face only when the loaded font has a height, else the configured face stays and one WARN names the slot): P = the typed Courier body, engine-shared, never rebound (small type is P in pencil); H3 = `garamond` at 1.45 x P (titles); H4 = `couriernewb` at 1.15 x P (heads); H5 = `garamond` at 1.1 x P (narrative serif); H6 = `cwrpen` at 1.6 x P (the hand, the heavier stroke). Inks: black type, blue-black hand, red for RED alert / cover blown / loss, pencil for stamps, labels and the footer's own entry. A field that carries an href and no ink of its own is inked in the same blue-black hand, footer links included: the control's stock link colour is a pale lavender that reads at 1.6:1 on the paper, and navigation labels are the most important text on a page. One `CHTMLContainer::FieldDrawColor` helper resolves the draw colour for both draw paths, precedence active link > per-field colour > link > bold > text, so a link composed with an ink of its own (red, pencil) keeps it and a field with no colour draws exactly as stock. Rebuilt on every map-key open (`DisplayMap::ResetHUD`), on a journal change while the map is open (revision compare in `OnSimulate`; the page being read keeps its own name, continuations included), on a Notes/Plan tab press and after an in-place load; with no surviving section the restore chain lands on `__BRIEFING` (Contents) before `__PLAN`. Test hooks `triBriefingMetrics` (notepad rect, scale, page width/height in page units) and `triBriefingSlot <n>` ("face,size" per slot) back the two capture lanes under `tests/integration/ui/`. Serializes as `GuerrillaJournal` (save-gated on non-empty, presence-tolerant on load; zone/kind default to plain on old saves). No `briefing.html` is needed; an authored one is appended to, never replaced |
| `LegendRegistry` | *(new 2026-09, issue #57; no script ancestor)* | the campaign's cast list: one row per character with a stable id (`comp_<index>_<slug>` / `boss_<n>`), the earned five-slot display name, a face token, a generated biography, the recorded deeds and (Change 3) the three enemy commanders' placement. It observes `GM_COMP_*` once a second and owns only the IDENTITY half: `companions.sqs` keeps XP, rank, skill, spawning and permadeath. The canonical name is written onto the body's `Person::GetInfo()._name`, which every surface reads, so the HUD, the cursor label, the group bar, the briefing roster and the journal always agree. It also holds the campaign HISTORY (a seeded, template-driven three-beat account of the occupation, generated once from a single persisted draw and stored as resolved prose, so nothing rerolls on reopen or load). Names come from the faction descriptor's `namePool` region plus an allegiance-chosen nickname bank (A.5). Diary lines it writes carry the character's id (A.3, `charId`). Serializes as `GuerrillaLegends`; a save written before the registry existed rebuilds read-only DERIVED rows instead and never writes a diary line. See A.8 |
| `TownFlags` | *(new, no script ancestor)* | one physical `FlagCarrier` pole per CITY zone flying the owner's flag (in-world counterpart of the flag-icon map marker): deterministic off-road placement (`GRoadNet::IsOnRoad` hard reject, 6 m clearance) scored toward high ground + town outskirts so the flag reads from outside town; texture = faction descriptor `flag` key > per-side default (`usa`/`ussr`/`fia` from `Flags.pbo`) > generic white flag; repainted on owner flip; placement + pole refs serialize (`GuerrillaFlags` subclass), the pole object rides the world's building serializer; a package without `FlagCarrier` degrades to markers-only (logged, non-fatal) |
| `Traffic` | *(new, no script ancestor)* | ambient road traffic (2026-08-22): the road net carries civilian cars between CITY zones, occupier patrol hulls (`vehicles[0]`) between occupier-held zones and, rarely and war-level-scaled, a truck + escort supply convoy (`vehicles[1]` + `vehicles[0]`, one group, column). Pure core (one-roll rarest-first spawn decision with per-kind caps 3/1/1, route picker, farthest-in-band spawn-point selection over `GRoadNet` link centres within 700 m of the origin, the encounter predicates and step, despawn/stall rules) under a world layer: group on the CIV / occupier center, hull via `NewNonAIVehicle` on a road link oriented toward the destination, crew seated through `NativeMoveIn`, route = Command::Move to the DRIVERS via `IssueCommand` (the doMove idiom; arcade waypoints / `AIGroup::Move` deliver through SendCommand and never moved a seated crew in probes) under CARELESS (civ) / SAFE (occupier) so `AIUnit::CreatePath` keeps the road net; arrival re-dispatches up to `trafficMaxLegs` while the player watches, stalls tear down only out of sight, never teleport. Encounters (issue #66, `TrafficEncounter.*`, a 0.5 s sub-tick that runs whenever civ traffic exists): a weapon-in-hands aim (pose-based `ClassifyWeaponShow`, horizontal facing within 15 deg) inside 25 m is an armed threat and the driver rolls ONCE per encounter (`trafficCommandeerSurrenderChance`=0.5): surrender = a Stop, 2.5 s of the player staying near, then the driver is unassigned, `OrderGetIn(false)` + `AllowGetIn(false)`, `DoGetOut`, sent sprinting 150 m (deleted beyond 300 m / 60 s) and the hull moves to the released table, deleted only when the player is far and nobody ever boarded; escape = the driver stays seated and floors it along the current leg (`SpeedFull` on his real subgroup, kept through the blocked-route retry/U-turn and the re-leg, no arrival park roll; at the destination a new leg or home). An unarmed player ahead in the lane (20 deg, 4 m) is a roadblock: the car brakes, the stall ladder freezes, and it drives on after 1 s of clear lane (no timeout). The encounter clears after 5 s with the player beyond max(60 m, radius + 15 m) (a pending stop is called off, an escape returns to normal speed). Fresh in-band ring gunfire takes an encounter over (before the roll, before the bail, over an escape) through the shared danger decision; player-caused wrecks never count for that precedence. A danger reaction already under way (a rush or U-turn inside its cooldown) is never overwritten by a hold-up or a roadblock; a cowering, braked car held at gunpoint still makes the choice. The choice, the danger takeover, the lane wait and the elapsed surrender delay serialize; the restoring order is re-issued on the first post-load sub-tick, never a reroll. Every civ driver carries the `driverKilled` killed-EH expression (init.sqs routes it into `GM_fnCivKilledEH`, so road murders land in `gmCivKilled`). Live rows (hull/escort/group/driver refs + zone names), released hulls, fleeing drivers and handlers serialize as `GuerrillaTraffic`; zone indices re-resolve by name. Missing `civVehicles[]` (plan-15 probe) leaves civ traffic inert; fewer than two occupier vehicle rungs skip convoys. Patrol/convoy traffic feeds the AlertMachine (2026-09-01): violent ends (destroyed/crewDead) queue `TrafficAmbush` stimuli (serialized as `Ambushes`) the alert tick drains, and `IsTrafficGroup` crews between zones stay attributable - see the AlertMachine row |
| `GuerrillaBase` | *(new 2026-08-22, issues #16 M1+M4 / #28; no script ancestor)* | the player's headquarters: one per campaign, elected either by the new-game START TOWN cycler (`gmSelStartTown`; the first `Simulate` tick resolves the name through `FindZoneIndex`, establishes and relocates the real player beside the garage - one shot, `autoTried` serialized) or by `gmHqEstablish [pos]` from the action menu (scripts/market.sqs), in ANY zone whose area contains the position. Siting: the best enterable building inside the zone (Paths LOD, `NPos() >= hqMinPos`, standing; most AI positions, then nearest the centre - `PickHqBuilding`) gets a map desk and single crate at two validated indoor floor positions (roadway support, overhead cover, wall clearance; terrain buildings are scanned again after reload) and a garage spot on 20/35/50 m rings beside it; no such building (a CAMP, a hamlet) = edge-of-town fallback on the 0.6/0.75/0.45/0.9 x zoneArea rings (`PickSpot`: off-road via `GRoadNet::IsOnRoad`, dry, then an AI free-position nudge re-checked), an open tent 12/16/20 m from the garage and a camouflaged crate stack 4.5 m beside the tent. `guerrilla-hq.hpp` supplies empty `WeaponHolder` subclasses using stock crate models; campaign scripts alone supply cargo. Both layouts are flagged keep-when-empty and registered with the StashRegistry; re-establishing moves the cache or replaces its class when changing layouts, preserving weapons and individual magazine ammo counts, bumps `moveCount` (the script debits `hqMoveCost`) and releases garage rows left beyond 1.5 x `garageRadius` of the new ring. Garage: `GarageLock(veh, lock)` on any Transport inside `garageRadius` not carrying the real player - `SetLock(LSLocked)` + `SetAllowDammage(false)` (knob `garageInvulnerable`), both re-asserted every 2 s tick and on the load pass since neither is serialized for us; rows prune dead/deleted hulls and release the ones that left the ring; the lock cue is the hull's own horn muzzle (a magazine-less muzzle with a `drySound`, Car/Motorcycle only) played as two short `OpenAndPlayOnce` bursts, silent on horn-less hulls / headless. Missing cache/prop objects are self-healed at the serialized spots. Older invisible caches migrate to the new layout without a move charge or cargo refill. Serializes as `GuerrillaBase` (election scalars, `SerializeRef` building/cache/prop/rows and layout positions; gated on the registry being active; a block-less save reloads its config on the first tick). Tuning keys in `CfgGuerrillaZones`: `hqMinPos=4`, `garageRadius=100`, `garageInvulnerable=1` |
| `Market` | *(new 2026-08-22, issue #27; no script ancestor)* | the dealer market behind `class CfgGuerrillaMarket` (description.ext): tuning `dealerShare=0.34`, `dealerRespawnSeconds=600`, `hqMoveCost=500`, `dealerClass` (else the CIV descriptor's `civClass1`, else `Civilian`, each rung package-probed), optional `weaponDealers[]`/`vehicleDealers[]` (zone names that override the draw), `class Weapons { class X { weapon=; magazine=; mags=; price=; }; }` (weapon + magazines, weapon alone, or a magazine-only bundle; OFP magazines are CfgWeapons classes, a CfgMagazines bank is accepted too) and `class Vehicles { class Y { vehicle=; price=; }; }`; rows are probed against the package at load and dropped non-fatally, display names come from the package config (localized). On the first tick (`_assigned`, serialized, so a load never re-draws) each kind is planned over the CITY zones: `DealerQuota = max(1, round(n * share))` towns from a seeded, salted, per-kind-independent order (`ShuffleOrder`, pure; `_seed` drawn once and serialized); each row gets a deterministic off-road dry spot on the 0.3/0.4/0.5 x zoneArea rings (weapon dealers on the cardinal bearings, vehicle dealers on the diagonals, the vehicle dealer's LOT = the next acceptable sample >= 15 m away) and a CIV NPC (`CreateUnit` into a CIV group from the shared `EnsureSideCenter`/`CreateSideGroup` helpers, `DAMove|DATarget|DAAutoTarget`), respawned after `dealerRespawnSeconds` when dead. The purchase itself is script policy (market.sqs). Serializes as `GuerrillaMarket` (rows by zone name + NPC refs, groups, seed, assigned; gated on the class being configured) |

**Heat direction contract is now engine-enforced:** there is no direct `heat`
setter: `gmZoneSet` exposes only `"heatRaise"` (+=, clamped 100) and
`"heatDecay"` (−=, clamped 0). The old OWNS-table raise/decay split survives
as API shape.

**Markers on load (verified):** dynamically created markers live in
`markersMap`, which `World::Serialize` saves (`AIGlobalSerialize`,
`AICenterImpl.cpp`). They **survive a load intact**; the old persistence.sqs
marker rebuild was defensive and is gone. `init.sqs` creates each zone's
marker exactly once per campaign.

**Undercover perception rules (2026-07-16).** On foot: a weapon **in hands**
multiplies the observer's side accuracy by `undercoverInHandsBoost` (2.0,
war-level scaled: `1 + undercoverWarDetectScale * warDetect`, reading the
script global `gmWarLevel` directly) toward the existing 1.5 identification
threshold, so the player reads suspect until identified, exposed after (a
beat at range, instant up close). A **slung rifle** is exposed within
`undercoverNoticeRadius` (20 m) and suspect/exposed only when the observer
sees the target's back (`cosFacing < undercoverBackArcCos`, boost x1.4);
front-on beyond 20 m the rifle stays hidden behind the torso. **Unarmed**
reads civilian unless THIS group is already compromised. Suspicion
(`TSideUnknown`) fades with side accuracy (~4 min); compromise does not.
In vehicles: a **civilian vehicle** is anonymous, the vehicular equivalent
of walking unarmed; a **stolen occupier military vehicle** reads friendly at
range (the theft IS the disguise), suspect at observation accuracy >= 1.35
(the vanilla stolen-vehicle idiom, kept active), and exposed within
`undercoverNoticeRadius` (the driver is recognized), which also marks the
vehicle's own `Target` record compromised. A group whose person-record is
already compromised and that watched the boarding (last seen within
`undercoverBoardWitnessSeconds`, 10 s) or sees the vehicle close marks the
VEHICLE compromised: the getaway car is hot for its witnesses while every
other group still sees a civilian car. Cover re-establishment is emergent,
not a command: stow the weapon, break contact, or eliminate the witness
groups; group knowledge never propagates between groups, so unseen
garrisons keep reading a civilian. Everything serializes with the campaign:
per-group flags ride the existing `Target` records, system state (campaign
first-compromise latch + pending notifications) nests as an `"Undercover"`
subclass in the ZoneRegistry save block.

### A.3 Script command surface

Zone registry: `gmZoneCount` (nular→scalar), `gmZone <i>` (→ 10-tuple
`[name, type, owner, garrison, support, income, heat, marker, [x,y,z],
capture]`, the `GM_Z_*` indices 0..9), `gmZoneIndex "<name>"` (→ index or −1),
`gmZoneSet [i, "field", v]` (fields `owner|garrison|support|income|
liveOccupiers|capture|garrisonMax|recoverClock|heatRaise|heatDecay`;
`capture` clamps 0..100; an `owner` write resets the capture meter:
ownership discontinuity), `gmZoneSim <i>` (issue #71: `[inBubble, guer,
occ, seenDay, seenMinute, contested, lastRemote, garrisonMax,
recoverClock]` as of the last zone tick), `gmSimDiag` / `gmSimDiagLog`
(the live-entity and timing sample behind the `[gmsim]` log line; layout in
[OFFSCREEN-CONTRACT.md](OFFSCREEN-CONTRACT.md) section 6),
`gmZoneOnEvent ["<event>", handler]`
(`captured`/`supportThreshold`/`revealed`/`captureStarted`/`contested`/
`captureLost` with `_this=[zoneIndex, zoneName, ownerString]`;
`campaignLoaded` with `_this=[saveVersion]`). `supportThreshold` is
decoupled from the flip: it announces a town crossed `supportFlip` and is
READY; `captured` fires on the actual flip.

Factions: `gmFactionTierClass [side, warLevel]`, `gmFactionVehicle [side,
warLevel]`, `gmFactionValue [side, "key"]` (any plain key), `gmFactionSquad
[side, warLevel, count]` (→ array of classnames from the plan-15 role
template: leader slot first, MG/AT/medic/sniper slots interleaved with
riflemen, roles the tier does not field come back as riflemen; `[]` when the
faction has no tiers), `gmClassExists "<class>"` (→ bool, the CfgVehicles
probe the descriptor-resolution pass uses), and the side nulars
`gmOccupierSide`/`gmResistanceSide`.

Alert: `gmZoneAlert <i>` (0/1/2), `gmZoneLastKnown <i>` (`[x,y,z]` or `[]`),
`gmAlertOnEvent ["alertChanged"|"undercoverBroken", h]`
(`_this=[zoneIndex, zoneName, oldState, newState]` / `_this=[reason, zoneName]`,
the zone nearest the witness).
`undercoverBroken` fires ONCE per campaign, on the first compromise from
any source.

Undercover: `gmUndercoverStatus` (nular scalar: 0 clean / 1 suspected, an
occupier group holds a `TSideUnknown` record of the player / 2 compromised),
`gmUndercoverWitnesses` (nular scalar: count of occupier groups holding a
compromised record), `gmUndercoverForget` (clears every compromised record
plus the campaign latch; test aid + future disguise-swap hook), and
`gmBreakUndercover "<reason>"`, whose semantics changed with the
per-observer rework: it marks every occupier group that currently knows the
player as compromised; with zero witnesses it latches silently (no event,
no Heat). The global `gmUndercover` is **script-owned**; the engine reads it
each tick and the undercover layer is armed only while it is `true` or a
nonzero number (and the player is captive). The old `gmUndercoverDetect` global is gone: the
engine reads `gmWarLevel` directly for war-level detection scaling.

Garrison: `gmGarrisonSpawned <i>`, `gmGarrisonLive <i>`, `gmGarrisonGroups <i>`
(array of live groups), `gmGarrisonOnEvent ["garrisonSpawned"|
"garrisonDespawned", h]` (`_this=[zoneIndex, zoneName, count]`),
`gmGarrisonForceDespawn <i>`.

Stashes: `gmStashRegister <obj>` (flags a supply object, typically a
WeaponHolder, keep-when-empty so emptying it no longer self-deletes it, and
tracks it; idempotent, no-op on non-supply objects), `gmStashUnregister <obj>`
(reverts to stock behavior: the holder self-deletes on the next removal that
leaves it empty), `gmStashCount` (nular → scalar), `gmStash <i>` (→
`[object, [x,y,z]]`, `[]` out of range). Registered stashes serialize
(`GuerrillaStashes`) and, unlike the other gm* systems, work outside
Guerrilla missions too.

Journal (the map-screen notepad): `gmJournalLog "<text>"` (untagged diary
entry) and `gmJournalNote [text, zone, kind]` (the same, tagged with the zone
it is about and a kind `"plain"|"good"|"warn"|"danger"` that colours the
tag; zone/kind optional), both stamped "Day N HH:MM" from the clock +
`gmDayCount`; the diary keeps the newest 200. `gmJournalObjective [id, text,
"ACTIVE"|"DONE"|"FAILED"|"HIDDEN"]` (upsert by id; `""` text keeps the
existing text, so a state flip is `["firstZone", "", "DONE"]`),
`gmJournalStatus [key, text]` (a keyed line; `""` removes. The renderer
routes `Standard issue` and `Next pattern` to the roster's Arms block; other
keys are kept but not rendered since the dossier redesign), and the queries `gmJournalCount`
(nular), `gmJournalEntry <i>` (→ `[stamp, text, zone, kind]`, 0 = oldest,
`[]` out of range), `gmJournalObjectiveState "<id>"` (→ state name or `""`),
`gmJournalStatusText "<key>"` (→ text or `""`), plus `gmIslandName` (nular →
the world's CfgWorlds `description`, e.g. "Malden"; the only sanctioned
island-name source for script text) and `gmDisplayName "<class>"` (→ the
package's displayName for a weapon / magazine / vehicle class, the class
name when none; the loot and market managers use it so the journal never
shows a classname). Diary voice is the commander's own log: short, zone
first, no game-system words. All three tables serialize as `GuerrillaJournal`.

A diary line may also name the CHARACTER it is about: `gmJournalNote` takes an
optional fourth element `charId` (`[text, zone, kind, charId]`, the Legend
registry's stable row id from `gmLegendId`), read back with
`gmJournalEntryChar <i>` (→ the id or `""`). `gmJournalEntry` stays four
elements wide on purpose, because the shipped scripts index that array. An
attributed line is what lets the record link to a dossier; older saves carry
no ids and read back unattributed. The scripts write no `charId` themselves:
the promotion, name and death lines that carry one are written natively by the
Legend registry (A.8).

The engine never writes the diary itself except through that registry: the
managers do (see A.6); the engine-derived Dispatches / Supplies / Resistance
strength / Suggested actions content is computed at render time and needs no
script.

Traffic: `gmTrafficCount "civ"|"patrol"|"convoy"|"all"`, `gmTrafficVehicles`
(nular -> live hulls), `gmTrafficInfo <veh>` (-> `[kind, originIdx, destIdx,
state]`, `[]` when untracked), `gmTrafficOnEvent ["spawned"|"despawned"|
"commandeered"|"arrived"|"driverKilled"|"parked"|"departed"|"bailed"|
"panicked", h]` (`spawned` `_this=[veh, kind, originIdx, destIdx]`,
`despawned` `[kind, reason]`, `commandeered` `[veh, driver]`,
`arrived`/`parked`/`departed` `[veh, kind, destIdx]`, `bailed` `[veh, kind,
destIdx]` - escort lost under fire, the truck crew abandons the load;
`panicked` `[veh, kind, reaction]` with reaction
`"cower"|"uturn"|"rush"|"bail"`, fired again within the cooldown when a
materially louder danger escalates past the one the car reacted to (issue
#55); `driverKilled` is the killed-EH
EXPRESSION attached to every civ driver, `_this=[victim, killer]`),
`gmTrafficRelease <veh>` (registry half of a commandeer), `gmTrafficForceSpawn
[kind, zoneIdx]` (-> OBJECT; test aid, bypasses chance/caps, not the road
placement), `gmTrafficEncounter <veh>` (issue #66 test aid -> `[choice,
dangerOwned, laneWait, surrenderTime, clearHold, playerArmed, armedThreat,
laneObstruction]`, choice `"none"|"surrender"|"escape"`, bools as 0/1, the
last three a live observation; `[]` when untracked), `gmTrafficSurrenderChance
<n>` (-> the effective chance; overrides the config value until the next
config load, i.e. mission start or a save load), `gmTrafficDiag` (slot 16 =
surrender/escape rolls drawn). Roads (issue #33, first half): `gmRoadNearest <pos>` (-> road
point within 20 m or `[]`), `gmRoadPath [from, to]` (-> positions; the
engine's short-hop A*, empty on failure), `gmRoadsNear [pos, radius]` and its
binary alias `<pos> nearestRoads <radius>` (-> unlocked road-segment centre
positions). All positions in getPos order with height above ground.

Headquarters (GuerrillaBase): `gmHqCanEstablish [x,y,z]` (-> bool, a zone's
area contains the position), `gmHqEstablish [x,y,z]` (-> bool; establish, or
MOVE when one stands - the cache travels, `gmHqMoveCount` bumps, far garage
rows release), the nulars `gmHqEstablished`, `gmHqZone` (name or `""`),
`gmHqPos` / `gmHqGaragePos` / `gmHqCachePos` (`[x,y,z]`, `[]` while none),
`gmHqBuilding` / `gmHqCache` / `gmHqProp` (objects, objNull while none / gone;
the prop is the indoor map desk or outdoor open tent),
`gmHqMoveCount`, `gmHqIndoors`, and `gmHqValue "hqMinPos"|"garageRadius"|
"garageInvulnerable"`. Garage: `gmGarageLock [veh, bool]` (-> bool; lock
refuses a non-Transport, a hull outside the ring or one carrying the real
player; lock = beep-beep), `gmGarageCount`, `gmGarageVehicle <i>`,
`gmGarageHas <veh>`, `gmGarageInRange [x,y,z]`.

Market: `gmMarketActive` (nular; CfgGuerrillaMarket present + zones active),
`gmMarketValue "dealerShare"|"dealerRespawnSeconds"|"hqMoveCost"`,
`gmDealerCount`, `gmDealer <i>` (-> `[zoneName, "WEAPON"|"VEHICLE", [x,y,z],
npc, [lotx,loty,lotz]]`, `[]` out of range; npc objNull while dead /
unspawned), `gmDealerNearest ["WEAPON"|"VEHICLE", [x,y,z]]` (-> index or -1),
`gmDealerStock "WEAPON"` (-> `[[class, displayName, price, magazine, mags],
...]`; class `""` = magazine-only bundle, magazine `""` = weapon alone) and
`gmDealerStock "VEHICLE"` (-> `[[class, displayName, price], ...]`). The
purchase is the script's: market.sqs debits `gmResources` and does the
`addWeaponCargo` / `createVehicle` / `gmGarageLock`.

Legends (the character registry, A.8): `gmLegendName <i>` (→ the companion's
display name, the earned five-slot one once it exists, falling back to
`GM_COMP_NAMES select i`, so it is never `""` while the roster has the index),
`gmLegendFace <i>` and `gmLegendId <i>` (→ face token / stable row id, `""`
when the registry has not seen that companion), `gmLegendBind [i, obj]` (→
bool; stamp the registry identity onto a freshly created body, creating the
row when the poll has not reached it yet), `gmLegendCount` (nular → ROWS),
`gmLegendInfo <row>` (→ `[id, displayName, kind, role, zone, alive, legend,
awardMask]`, `[]` out of range), `gmLegendHistory` (nular → `[version, seed,
opening1, opening2]`) and `gmLegendHistoryEvent <k>` (→ `[title, text,
place]`, `[]` out of range). INDEX CONVENTION: name/face/id take a COMPANION
index (the `GM_COMP_*` index the scripts already carry); `gmLegendInfo` takes
a ROW index, because that is the only way to reach the enemy Legend rows.
Rows are kept companions-first, so `gmLegendInfo 0` is the first companion for
the life of the campaign. The whole table serializes as `GuerrillaLegends`.

Modernized evaluator (usable everywhere now): `compile`, `isNil`,
`setVariable`/`getVariable` (objects), `nearestObjects`, `distance` on
position arrays, `setRank`/`rank`, `private`, `doMove`/`commandMove`,
`weaponCargo`/`magazineCargo` (→ classnames / `[classname, ammo]` pairs) and
`removeWeaponCargo`/`removeMagazineCargo` (one instance by classname).

### A.4 The event-queue pattern (binding for the script layer)

Native event handlers execute **synchronously inside the engine tick**: they
cannot `~` wait. Every handler registered by `init.sqs` is therefore ONE line
that appends its `_this` tuple to a `gmEvt*` queue global:

```
gmZoneOnEvent ["captured", {gmEvtCaptured = gmEvtCaptured + [_this]}]
```

Exactly **one manager consumes each queue** inside its own `~` loop, draining
it with an atomic swap on a single SQS line (one evaluated unit: the sim
cannot interleave a handler between the copy and the reset):

```
GM_cBatch = gmEvtCaptured + []; gmEvtCaptured = []
```

Queues are plain globals (serialize free) and handlers are serialized by the
engine, so the whole event plumbing survives save/load with no re-arm.

Queue → consumer map: `gmEvtCaptured`/`gmEvtSupport`/`gmEvtRevealed`/
`gmEvtCapStart`/`gmEvtContested`/`gmEvtCapLost` → `capture.sqs`;
`gmEvtAlert` → `qrf.sqs`; `gmEvtUcBroken` → `undercover.sqs`;
`gmEvtLoaded` → `campaign.sqs`; `gmEvtGarSpawned`/`gmEvtGarDespawned` →
`loot.sqs`.

The `gmEvtTr*` traffic queues are the exception: no manager consumes them.
They are a short record of recent events that the traffic tests read, so each
handler caps its own queue. A queue that has reached `GM_TR_EVT_MAX` (32) rows
is emptied before the next event is appended, which keeps long campaigns and
their saves from collecting every traffic event ever fired (issue #155). A
manager that starts to consume one drains it with the swap above.

### A.5 Faction keys (the naming scheme)

`gmFactionValue` reads any plain (non-array, non-class) key off a faction
class. The scripts use, on the **occupier**: `officer` (+ the structured
`tiers[]`/`tierThresholds[]`/`vehicles[]`/`vehicleThreshold` via the dedicated
commands). On the **resistance**: `holdClass`, `holdCount`, `recruitFighter`,
`recruitSpecialist`, `companionClass`, `baseWeapon`, `baseMagazine`, and the
loot-role loadouts `loot<Role>Weapon` / `loot<Role>Mag` for
`Role ∈ {Rifleman, Medic, MG, AT, Sniper}`. Numeric keys (e.g. `holdCount`)
are fetched with the lib helper `GM_fnFactionNum` (`gmFactionValue` +
`compile`).

**Legend name pool (issue #57, both sides, optional):** `namePool` names the
REGIONAL first/last name bank the Legend registry (A.8) draws a character's
generated surname from: `"levant"`, `"israeli"`, `"balkans"`, `"western"` and
the rest of the 35 pools, which include `"afghan"` and a `"female"` pool that
is not tied to a region. The nickname TONE bank (prefixes, describers,
titles) is chosen by campaign allegiance instead, so the key is about where
the roster's people are from and not about whose side they are on. A missing
or unknown token falls back by side (WEST `western`, EAST `eastern_europe`,
GUER `levant`) with one RptF warn per faction, so a pack that never heard of
the key still gets plausible names.

**Plan-15 extensions (both sides, all optional):** per-tier role arrays
`tiersMG[]` / `tiersAT[]` / `tiersMedic[]` / `tiersSniper[]` parallel to
`tiers[]` (`""` or a short/missing array = the tier fields no such role; the
squad composer substitutes the tier rifleman), the full escalation ladder
`vehicleThresholds[]` (mirrors `tierThresholds[]`; supersedes the legacy
2-step `vehicleThreshold` scalar), and `fallbackClass` (probed first by the
resolution pass's side-fallback chain).

**Descriptor resolution pass (plan 15, engine path only):** at campaign
load, after side resolution, every classname-valued key is probed against
the loaded data package (`Pars >> CfgVehicles` / `CfgWeapons`) and
unresolvable entries are substituted per a fixed table: tiers fall back to
the nearest resolved tier then the per-side fallback list (`WEST SoldierWB`,
`EAST SoldierEB`, `GUER SoldierGB → SoldierGFakeE → SoldierEB → SoldierWB`,
`CIV Civilian → SoldierWCaptive`); roles blank to the tier rifleman;
vehicle rungs drop and the ladder compacts onto its authored war-level
gates; weapon/mag keys fall back to `baseWeapon` / their weapon sibling; a
fully-unresolvable CIV roster forces `civClassCount=0` (the managers'
no-CIV-layer path). Every substitution is RptF-logged. This is the
"missing SoldierG* posture" for the Demo [Remaster] package (#13): a
descriptor authored for one package degrades on another instead of
boot-failing or silently spawning nothing.

**Occupier forces hulls (OCCUPIER-FORCES.md 6.5, occupier-side, all
optional, engine-read):** seven plain keys name the hulls of the occupier
forces packages: `forcesTruck`, `forcesArmedCar`, `forcesApc`, `forcesTank`,
`forcesTransportHeli`, `forcesAttackHeli`, `forcesJet`. No script reads them;
`OccupierForces::BuildEngineCatalogue` fetches them from the occupier's
descriptor (`ZoneRegistry::FactionValue`) and `ForcePackages::BuildCatalogue`
turns them into the package catalogue. The four ground keys override the
classification of the `vehicles[]` ladder (APC, tank, armed car, truck,
first match wins; a key naming no vehicle class is WARN-logged and ignored);
the three air keys are the only source of aircraft, since air is never
classified from the ladder, so a faction that authors none is never offered
a helicopter insertion or a strike. Shipped air: EAST Mi17 / Mi24 / Su25,
WEST UH60 / Cobra / A10, and the @LoBo IDF, Egypt (EgyptFrontier and
EgyptArmy), Syria and Jordan rosters; none for GUER, Hizballah or PLO. The
plan-15 resolution pass does not probe these keys. Full table and classes:
FACTION-PACKS.md section 4, "Occupier forces keys".

**Character outfit family (issue #25, all optional, resistance-side):** the
warrior/civilian outfit axis picked on the new-game screen (`gmSelOutfit`,
cycler idc 153; `WARRIOR` is defined as "the authored class" so publishing it
equals publishing nothing). Per-role scalars `playerClassWarrior` /
`playerClassCiv` (the engine substitutes the player's `mission.sqm` class at
`InitVehicles` when the selection is civilian: `World/WorldInit.cpp` →
`Game/Guerrilla/OutfitSelect.cpp`, raw-config lookup because the registry
loads later; probe failure keeps the authored class), and
`recruitFighterCiv` / `recruitSpecialistCiv` / `companionClassCiv` /
`holdClassCiv` (the managers pick them over their base keys when
`GM_OUTFIT_CIV`, which `init.sqs` folds once from `gmSelOutfit`; hold squads
under the civilian outfit bypass `gmFactionSquad` and spawn the
`holdClassCiv` monoculture, no `tiersCiv[]` role arrays exist). The array
`civTier[]` is the civilian-outfit ladder for AI garrison/guard/militia
rungs (served by `gmFactionCivTier`, same `tierThresholds[]` gates, clamped
to its own length; issue #16's guard surface). Scalar Civ keys ride the
plan-15 unit-key resolution (missing class → warrior fallback); `civTier[]`
has its OWN ladder `SoldierGFakeC → SoldierGFakeC2 → Civilian → tiers[0]`
(never the CIV-side `SoldierWCaptive` list). Disguised fighters never enter
the ambience layer (`GM_CIV_GROUPS`): binding refusal documented in
`civilians.sqs`. Presence policy: civ-outfit units COUNT toward zone
presence like warriors (decided in issue #25 M3.4; rationale at
`ZoneRegistry.cpp CountSidePresence`).

**Player-body BODY browser (the class-driven answer to issue #25's open
vocabulary question, player-only):** the new-game screen's BODY cycler (idc
155) enumerates every creatable Man-derived `CfgVehicles` class of the
loaded package, no descriptor key involved, grouped `WEST/EAST/GUER/CIV`
(`GuerrillaListPlayerBodies`: `scope > 0`, deduped by displayName+model,
capped per side, config scan order; classes whose shape the package lacks
are skipped). A pick publishes `gmSelPlayerClass` (exact classname) and
beats the `gmSelOutfit` token for the PLAYER BODY ONLY at the same
`OutfitSelect` seam; squad matching (recruits/companions/hold) stays on the
outfit family and its `*Civ` keys. The browser's `(match outfit)` default
publishes nothing, keeping the untouched screen byte-identical to before. A
pick that fails the package probe keeps the AUTHORED class (never the token
body, never a substitute). Accepted emergent gameplay, not a bug: the body
keeps its CONFIG side for distant identification (vanilla side-resolve
ladder, stolen-uniform band at 1.35× the id range, real identity at 1.5×),
so an occupier-roster body reads as occupier at range while the instance
side stays the mission side: any body fights as GUER. The undercover layer
is untouched.

**Island/faction-agnostic rule (definition of done for issue #3):** the
core's `scripts/` directory contains **zero classnames and zero side-string
literals**: sides come from `gmOccupierSide`/`gmResistanceSide` (converted to
side *values* by the generic `GM_fnSideFromString`, which matches by
formatting the engine side nulars), classes come from `gmFaction*`. Engine
enum words (`"SAFE"`, `"MOVE"`, `"SENTRY"`, `"Flag"`, `"RoadSegment"`,
`"CITY"`, rank names) are engine facts, not island data, and stay in scripts.

### A.6 Script layer file map

`assailants.sqs` owns the single global eligible-time incident clock and installs
the admission callback after the civilian interaction library is ready.

The native `AssailantSystem` admits at most eight live assailants, including
at most two spontaneous rogues. Each uses a private group on the computed
spare war side; conversion updates both group membership and the body's
stored target side while preserving its civilian class. Observer-specific
hostility distinguishes retaliation (including the living extorter's current
vehicle) from indiscriminate rogue attacks without changing civilian diplomacy.
A dead extorter passenger does not make an innocent vehicle driver hostile.
Death handlers capture classification synchronously. Retirement then detaches
the dead brain and releases its group slot while retaining the corpse.

Save restoration reconciles assailants in the final world-load phase, after
AI centers and group links resolve. This also repairs the civilian target side
stored by the unfinished #42 checkpoint. Restoring a record does not re-equip
its body or restart its incident clock. The focused tests cover transactions,
candidate/clock policy, actual fire and counterfire, Classic/LoBo side pairings,
cross-process persistence, and 70 deaths with immediate empty-group cleanup.


**One core, many missions (issue #54 step B1).** The island-agnostic script
layer exists exactly ONCE in the repo, at `guerrilla-mode/core/`. No mission
template carries a `scripts/` directory any more, and there is no copy to
keep in sync.

```
guerrilla-mode/core/          <- THE core. One copy. Edit here.
  init.sqs                    THIN bootstrap: script-state seed, zone markers,
                              native handler registration, exec managers
  scripts/                    the 18 managers + helpers (manifest below)

guerrilla-mode/config/        <- THE global faction library. One copy.
  guerrilla-hq.hpp            Empty cache classes and HQ desk/tent using Classic models
  guerrilla-factions.hpp      CfgGuerrillaFactions: the vanilla WEST/EAST/GUER
                              rosters -> <GameDir>\bin\guerrilla-factions.hpp
  config-extra.cpp            the seed <GameDir>\bin\config-extra.cpp that
                              #includes it (created only if none exists)

guerrilla-mode/mission/Guerrilla.<World>/
  description.ext             island data: CfgGuerrillaZones (+seedCities),
                              CfgGuerrillaFactions (CIV + any override),
                              CfgGuerrillaMarket
  mission.sqm                 one resistance player at the Camp
  init.sqs                    TWO LINES: a comment + [] exec "\gmcore\init.sqs"
```

**Install location and path convention.** `guerrilla-mode/install-missions.ps1`
mirrors `guerrilla-mode/core` to the loose directory `<GameDir>\gmcore\`, a
sibling of `<GameDir>\Missions\`, before it installs any template. A mission
reaches it with a LEADING BACKSLASH:

```
[] exec "\gmcore\init.sqs"
```

`OpenScript` (`engine/Poseidon/Game/Scripting/Scripts.cpp`) strips that
backslash and resolves the rest against the game data root, checking mounted
pbo banks first (so a `gmcore.pbo` in any `addons\` dir would serve as well)
and then a loose file on disk. Without the backslash the name goes through
`FindScript`, which looks inside the MISSION folder: that is the old
per-mission copy path and it now resolves to nothing. So:

- every core script that execs a sibling core script, and every `addAction`
  that dispatches back into one (`campaign.sqs`, `market.sqs`, `recruit.sqs`),
  spells the full `"\gmcore\scripts\<x>.sqs"`. `addAction` script paths go
  through the same `OpenScript`, so the backslash form works there too;
- MISSION-LOCAL scripts keep their relative paths and still resolve inside
  the mission folder: `Showcase.<World>`'s `showcase/` overlay, the reference
  slices' `hud.sqs` / `act_*.sqs` / `patrol.sqs`;
- `#include` and `preprocessFile` do NOT strip a leading backslash. The core
  uses neither.

**Manifest (`guerrilla-mode/core/scripts/`, 21 files).** This list is the
contract: `tests/unit/.../test_mission_script_core.cpp` asserts the directory
holds exactly these names and that this section names them all, so a script
added or retired without a doc edit fails the unit lane.

| Script | Role |
|--------|------|
| `lib.sqs` | helpers: `GM_fnRandPosNear` / `SpawnGroup` / `SpawnSquad` / `SideFromString` / `CountOwnedBy` / `ZoneOfType` / `FactionNum` / `BumpGear`, then raises `GM_LIB_READY` |
| `capture.sqs` | capture-event reactions: hold garrison (`holdClass` x `holdCount`) on "captured", hints for the whole arc (started / contested / lost / town-ready / liberated), throttled in-field `titleText` progress ticker (`GM_Z_CAPTURE`) |
| `qrf.sqs` | alert POLICY: garrison posture on `alertChanged` edges, YELLOW investigate moves to `gmZoneLastKnown`, RED QRF convoy (officer + tier squad + faction vehicle, road-snap, teleport-on-stall fallback, stand-down cleanup) |
| `undercover.sqs` | cover establish (`gmUndercover=true` + `setCaptive`, kept for the whole campaign, never dropped on a break) + "fired" EH -> `gmBreakUndercover` + ADVISORY `undercoverBroken` hint (`gmUndercoverWitnesses`) |
| `campaign.sqs` | Save `addAction` (self-dispatching via `"\gmcore\scripts\campaign.sqs"`) + `campaignLoaded` reconciliation (companion handles, `GM_PLAYER_GROUPS`, action); journal: "campaign begins" (`gmIslandName`) / saved / restored diary lines |
| `economy.sqs` | income tick (unchanged formulas; reads `gmZone` tuples) |
| `escalation.sqs` | War Level ladder (unchanged) + Heat decay via `gmZoneSet`, gated on native GREEN |
| `loot.sqs` | loot-on-kill + unlocks (unchanged logic; bodies from `gmGarrisonGroups`; classnames from faction keys) |
| `recruit.sqs` | Camp menu (unchanged flow; anchor = first CAMP-type zone; classes from faction keys) |
| `recruit_action.sqs` | thin `addAction` dispatcher (unchanged) |
| `market.sqs` | HQ / cache / garage / dealer action menus over the native `GuerrillaBase` + `Market` facts (issues #16/#27/#28): the Establish/Move HQ action (debits `hqMoveCost` on a move), Stash \<weapon\> at the cache (`removeWeapon` + cargo; retrieval = the holder's own TAKE actions), Lock/Unlock the nearest vehicle inside the garage ring, the BUY menu beside a live dealer (<=8 rows + a here/HQ delivery toggle: `WeaponHolder` at your feet or the HQ cache; the dealer's lot or the HQ garage locked); one-time map markers (dealers, HQ flag); `hqEstablish` objective + diary lines. The SECOND "-" writer of `gmResources` |
| `civilian_interaction.sqs` | #41: stable nearby civilian selection, mood/financial/preview/cooldown menus (at most three actions), one pending request, bounded visit-local profile pruning and post-load remount |
| `civilian_interaction_action.sqs` | captures target/caller/verb from addAction into the one-slot request |
| `civilian_interaction_lib.sqs` | synchronous opinion/fear service, free assessment, cooldown/recovery, one payment per visit, support nudge and atomic payout; preview/cancel router and #42 resistance callback. See CIVILIAN-INTERACTIONS.md for the campaign contract and descriptor keys |
| `market_action.sqs` | thin `addAction` dispatcher (`gmMktReq*`), `recruit_action` twin |
| `companions.sqs` | XP/rank/permadeath (unchanged model; `companionClass` from faction key; live `setRank` on promotion). Every player-visible NAME comes from `gmLegendName i`, never from `GM_COMP_NAMES`; `GM_fnCompSpawn` calls `gmLegendBind` on the new body; the promotion and death diary lines are written natively by the Legend registry (A.8) and no longer here |
| `civilians.sqs` | town population cache + kill-queue consumer + panic FSM |
| `shakedown.sqs` | occupier street-theatre director + resentment ticker |
| `aid.sqs` | issue #52: two aid posts per campaign (occupier-held towns drawn first), each a stationed CIV aid worker plus the camp named by the CIV descriptor (`aidPropCount`, `aidProp<N>`; absent = no camp). Consignments are a counter (cap 3, lost on death; free until the treasury is flush). Handing them out in another town, weapon stowed, is a timed abstract scene that raises support by need (occupier-held and terrorised towns pay more), with a per-town cooldown; occupier soldiers nearby raise the town's Heat and may break cover. A killed aid worker closes his post for good: the player's side pays in EVERY town and skips the local ledger, anyone else posts one ordinary `gmCivKilled` record |
| `aid_action.sqs` | thin `addAction` dispatcher (`gmAidReq`) |

*(journal writes)* every manager above also feeds the native Journal
(`gmJournalLog` / `gmJournalObjective` / `gmJournalStatus`; A.3): capture =
ready/lost/liberated lines + `firstZone`/`firstTown` objectives; qrf = QRF
launch; undercover = cover blown; companions = the "Companions" status line
(`GM_fnCompStatus`) only, since the promotion and death lines moved to the
Legend registry (A.8); loot = unlock + "Unlocked gear"
status line (`GM_fnLootStatus`) + `firstUnlock` objective; escalation = War
Level edges (`gmEsc_prevWL`); recruit = recruit/train + `firstRecruit`
objective. No script renders anything: the map pages are native
(`UI/Guerrilla/GuerrillaJournalPages` gathers, `JournalCompose*` composes,
`JournalRender` lays the paper; see the Journal row in A.2).

**Full-core missions** (two-line `init.sqs`, whole core): the playable
templates `Guerrilla.{Abel,Demo,Lebanon80,Sinai}`, the showcase
`Showcase.Abel` (which adds only its mission-local `showcase/` overlay, exec'd
from `mission.sqm`), and the integration missions
`tests/integration/missions/guerrilla_{native.abel,capture.Demo,persist.Demo}`.

**Reference slices** `Qrf.<World>`, `Market.<World>` and `Undercover.<World>`
keep their OWN bootstrap `init.sqs` (props, debug action menu, HUD) and exec
only `\gmcore\scripts\lib.sqs` plus the one core policy script they exist to
demonstrate (`qrf.sqs` / `market.sqs` / `undercover.sqs`). They too carry no
`scripts/` directory: each sandbox runs the campaign's real policy script by
construction, so drift is not possible rather than merely detected.

Deleted: `zones.sqs`, `spawning.sqs`, `alert.sqs`, `persistence.sqs` (their
loops are native; see A.2).

### A.7 What still binds from the Phase-1 spine

- **Naming:** `GM_*` data / `gm*` scalars / `GM_fn*` helpers / `GM_tmp*`
  scratch, plus `gmEvt*` for the native-event queues.
- **Single-writer ownership** per global (§4 below, updated by the file map
  above: each `gmEvt*` queue has one consumer; `gmResources` credits use atomic `GM_fnResourcesAdd` calls from economy and
  civilian interactions, with atomic market/recruit debits; `gmManpower` keeps
  its direction split; heat direction is engine-enforced).
- **SQS dialect rules:** one statement per line, `~N`, `@cond`,
  `#label`/`goto`, `? cond : stmt`; `call` bodies are strings and may not
  wait. Managers still gate on `@GM_LIB_READY` (kept over `isNil` polling for
  simplicity: one flag, one gate).

### A.8 Legends: characters, earned names and the campaign history

The Legend registry (`Game/Guerrilla/LegendRegistry`, issue #57) is the
campaign's cast list: a stable id per character, the earned display name, the
face, a generated biography, the deeds that name says were earned, and the
three enemy commanders. It also holds the campaign's generated HISTORY, the
three-beat account of how this occupation began that the journal's History
page reads.

**The ownership boundary.** The registry owns no progression. `companions.sqs`
still owns XP, rank, skill, spawning and permadeath, exactly as before; the
registry OBSERVES the `GM_COMP_*` arrays once a second and owns the identity
half: the display name, the face, the deeds and the diary lines that name a
character. That split is what keeps the whole thing swappable, and it is why
the script edits for #57 were a name substitution and two deletions rather
than a rewrite.

One write makes every surface agree. The canonical name is written onto the
body's `Person::GetInfo()._name`, which is what the HUD, the cursor label, the
group bar, the briefing roster and the journal all read, so a companion who
earns a name is renamed everywhere at once.

**Earned names.** A new companion receives both personal names from the
resistance faction's `namePool`; `GM_COMP_NAMES` remains the stable script key.
A nickname slot is awarded at SERGEANT and a second, different slot at COLONEL.
The native poll emits the promotion/award hint after resolving the name, so
`companions.sqs` cannot announce the old name or overwrite the award hint.
The enemy personal-name pool is restricted to the original attachment's
`western_evil` regions (`western`, `british`, `israeli`), with `western` as
the fallback for other occupier regions. Nickname tone follows allegiance.
Names use separate deterministic draw channels and are serialized as resolved
strings. Loading a save preserves existing first names and surnames, including
identities produced by earlier builds.

**Script surface:** the `gmLegend*` commands in A.3. `gmLegendName` is the one
every script should use for a companion's name; it falls back to
`GM_COMP_NAMES select i` while no row exists yet, which is the case for the
boot-time `GM_fnCompStatus` call, and is correct rather than a gap.

**Diary lines.** With `_progression` on, the registry writes exactly four
kinds of line, each carrying the character's id as `charId` (A.3): the first
award ("<Previous display> is now known as <Display>."), the second ("<Display> has become
a legend of the resistance."), any rank-ladder step ("<Display> promoted to
<RANK>.") and death ("<Display> fell near <Zone>."). Each is filed under the
row's cached zone, refreshed from the live body (nearest zone, else the
player's) BEFORE the poll looks at the ladder, the awards or the death latch,
so the place named in the prose and the entry's own zone column are one string
and the line reaches that zone's Record page. Survival milestones are
deeds only, never diary lines, so the record does not fill with bookkeeping.
`companions.sqs` correspondingly writes none of these itself; keeping its old
`gmJournalNote` calls would simply double every line.

**Two modes, decided once per campaign and serialized.** A campaign seeded by
this build is PROGRESSION: it has a seed, a history, three pre-rolled enemy
Legends, earned names and those four diary lines. A save written before the
registry existed is DERIVED: rows are rebuilt from `GM_COMP_*` so the dossiers
still work, but the registry writes ZERO diary lines and ZERO objectives for
that campaign's life, because the serialized `companions.sqs` still running
inside that save writes its own.

**Caveat: `GM_COMP_NAMES` must not be reordered mid-campaign.** The companion
index is part of the stable id (`comp_<index>_<slug>`), and the id is what the
generated surname, the face, the awarded nickname and every attributed diary
line hang off. Adding a companion at the END of the array is safe; inserting
one, removing one or reordering the array in a running campaign re-points
already-created rows and is unsupported. Island templates share one core
`GM_COMP_NAMES` (`core/init.sqs`), so this is a rule for template authors, not
only for save migrations.

---

## 0. Dialect decision: **SQS**, with SQF code-strings as synchronous helpers

> **PARTLY SUPERSEDED (Phase 1.5).** The dialect choice (SQS managers,
> code-string helpers) still stands. The "confirmed-absent" list below does
> **not**: `compile`, `isNil`, `setVariable`/`getVariable`, `nearestObjects`,
> `rank`/`setRank`, `private`, `doMove`/`commandMove` and array `distance`
> all exist in the modernized evaluator and the scripts use them freely.

**Managers and bootstrap are SQS (`.sqs`).** Evidence:

- `init.sqs` is auto-loaded by `RunInitScript` (`engine/Poseidon/UI/DisplayUI.cpp:155-162`); `init.sqf`, if present, is loaded *after* but runs **unscheduled**: it has no `~` scheduler, so it cannot host the timed tick-loops the meta-game needs.
- SQS gives the three primitives the loops require: `~N` waits, `@cond` wait-until, and `goto "label"` + `#label` (`ScriptGoto`, `GameStateExt.cpp`).
- `[args] exec "file.sqs"` spawns a script asynchronously.

**Helpers are SQF code-strings.** In this evaluator a `{ … }` literal **is a
`GameString`**, and the body operands of `call` / `while` / `do` / `then` /
`else` / `forEach` are strings (`engine/Evaluator/express.cpp`). So
`[args] call GM_fnX` runs the string with `_this` bound and returns the last
expression's value: synchronous, no `~` inside.

---

## 1. Mission directory layout

> **SUPERSEDED (Phase 1.5).** See §A.6 for the current layout. The world
> still comes from the mission folder's final suffix (`.Demo`).

---

## 2. Naming convention (binding)

| Prefix    | Meaning                                              | Persisted? | Examples |
|-----------|------------------------------------------------------|-----------|----------|
| `GM_*`    | constants / tunables / structured data (UPPER words) | yes (data) | `GM_GEAR_THRESHOLD`, `GM_COMP_NAMES` |
| `gm*`     | mutable scalar faction state                         | yes        | `gmResources`, `gmManpower`, `gmWarLevel` |
| `gmEvt*`  | native-event queues (handler appends, one consumer)  | yes        | `gmEvtCaptured`, `gmEvtAlert` |
| `GM_fn*`  | code-string helpers (defined in `lib.sqs`)           | no (redefined each load) | `GM_fnSpawnGroup`, `GM_fnSideFromString` |
| `GM_tmp*` | scratch globals used inside helpers                  | no (never read) | `GM_tmpG`, `GM_tmpI` |
| `GM_*OBJ`/`GM_PLAYER_GROUPS`/`GM_LOOT_TAGGED` | live handles | reconciled on load | `GM_COMP_OBJ` |

**Persistence rule, updated:** script globals, including object/group
references, serialize with GGameState. Live-handle globals are still
*verified* after a load (`campaign.sqs`: a link that came back null/dead is
rebuilt from the persisted rows; a valid link is kept). Zone/alert/garrison
state is native and needs nothing.

---

## 3. Global-variable schema

> **SUPERSEDED for zones/alert/cache (Phase 1.5).** `GM_ZONES`,
> `GM_ALERT_STATE`, `GM_ALERT_TIMER`, `GM_CACHE_GROUPS`, `GM_CACHE_ZONEIDX`
> and `GM_CACHE_RADIUS` no longer exist: zone state lives in the native
> `ZoneRegistry` (read via `gmZone`, written via `gmZoneSet`), alert state in
> the `AlertMachine` (`gmZoneAlert`), garrison bookkeeping in the
> `GarrisonCache` (`gmGarrison*`). The `GM_Z_*` index constants (0..8) are
> kept in `init.sqs` purely to make `gmZone` tuple reads legible.
>
> Still live and script-owned, as seeded by `init.sqs`: the faction scalars
> (`gmResources`, `gmManpower`, `gmWarLevel`, `gmHeatDecay`, `gmUndercover`),
> the gear arrays (`GM_GEAR_*`, sole writer `GM_fnBumpGear`), the companion
> roster (`GM_COMP_*`), `GM_PLAYER_GROUPS`, and the `gmEvt*` queues.

---

## 4. Manager API contract (read / write / owns)

> **SUPERSEDED table (Phase 1.5)**, replaced by:

| Script            | OWNS (exclusive write)                                   | Reads (native surface + globals) |
|-------------------|----------------------------------------------------------|----------------------------------|
| `lib.sqs`         | `GM_fn*`, `GM_LIB_READY`, `GM_tmp*`                       | none |
| `capture.sqs`     | consumes `gmEvtCaptured`/`gmEvtSupport`/`gmEvtRevealed`/`gmEvtCapStart`/`gmEvtContested`/`gmEvtCapLost`; `GM_HOLD_*`, `GM_TT_*` | `gmZone`, faction hold keys |
| `qrf.sqs`         | consumes `gmEvtAlert`; `GM_QRF_*` (QRF group/vehicle transient) | `gmZoneAlert`, `gmZoneLastKnown`, `gmGarrison*`, `gmWarLevel`, occupier faction keys |
| `undercover.sqs`  | `gmUndercover`, consumes `gmEvtUcBroken`, player fired-EH | `gmUndercoverWitnesses` (advisory hint only) |
| `campaign.sqs`    | consumes `gmEvtLoaded`; `GM_pSaveAct`; reconciles `GM_COMP_OBJ` nulls, `GM_PLAYER_GROUPS` reseed | companion rows |
| `economy.sqs`     | zone income via atomic `GM_fnResourcesAdd`, `gmManpower`, `GM_ECON_*`          | `gmZone` tuples, `gmResistanceSide` |
| `civilian_interaction*.sqs` | `GM_CI_*`, `gmCi*`, one pending action request; credits through `GM_fnResourcesAdd`, support nudges through `GM_fnSupportAdd` | ambient group roster, native zones, CIV descriptor, panic/shakedown state; emits synchronous result/resistance callbacks |
| `escalation.sqs`  | `gmWarLevel`, heat **decay** (`gmZoneSet heatDecay`) | `gmZone` owners, `gmZoneAlert` |
| `loot.sqs`        | `GM_GEAR_*` (via `GM_fnBumpGear`), consumes `gmEvtGar*`   | `gmGarrisonSpawned/Groups`, resistance loot keys |
| `recruit.sqs`     | `GM_PLAYER_GROUPS`, `gmAct*`/`gmReq*` (consumer), `gmResources`/`gmManpower` (−) | `gmZone` (CAMP anchor), faction recruit keys |
| `market.sqs`      | `gmMkt*` / `GM_MKT_*` (menus, request queue consumer, markers), `gmResources` (−: purchases + HQ moves; the second debit writer next to recruit.sqs; `aid.sqs` is the third), the HQ election / garage lock / cache stash CALLS (`gmHqEstablish`, `gmGarageLock`, cargo moves), `hqEstablish` objective | `gmHq*` / `gmGarage*` (GuerrillaBase), `gmMarket*` / `gmDealer*` (Market), the player's weapons / magazines |
| `companions.sqs`  | `GM_COMP_XP/RANK/SKILL/ALIVE/OBJ`, `GM_fnComp*`           | `GM_COMP_NAMES/LOADOUT`, companionClass key |
| `aid.sqs`         | `GM_AID_*` / `gmAid*` (posts, carried consignments, cooldown ledger, `gmAidKilled` consumer), `gmResources` (−: the consignment fee once flush), one `gmCivKilled` record per aid worker not killed by the player's side; support through `GM_fnSupportAdd`, Heat through `gmZoneSet heatRaise` | `gmZone` tuples, `gmPlayerPresence`, ambient group roster, `GM_PANIC_ZONES`, CIV descriptor |

Heat raising is native (capture, alert edges, undercover compromise on the
witness's nearest zone) with one scripted exception: `aid.sqs` raises it when
occupier soldiers notice aid being handed out. `escalation.sqs` holds the
sole scripted decay verb.

CITY `support` has exactly two sanctioned writers: the scripts'
`GM_fnSupportAdd` (civilian-kill deltas + delayed resentment + #41
personal-opinion losses + the #52 supply run: aid handed over, and the
island-wide loss for an aid worker killed by the player's side; clamps 0–100,
lands regardless of presence) and the **native channel** in
`ZoneRegistry::EvaluateTick` (presence-gated accrual while a town is
occupier-free; intimidation decay while occupier-only, floored at
`supportDecayFloor`: the floor applies to the native decay ONLY, so a
script-authored value below it is never raised).

---

## 5. Bootstrap contract (`init.sqs`)

> **SUPERSEDED (Phase 1.5).** The bootstrap is THIN now: single-run guard
> (`isNil "GM_BOOTED"`), script-state seed (§3 note above), one marker per
> zone (`createMarker [name, pos]`, size-2 form; the engine only repaints
> existing markers), the eight one-line native handler registrations, then
> lib + managers. No `GM_ZONES`, no trigger objects, no marker rebuild logic.

### SQS idioms used (all confirmed, unchanged)
- one statement per line; `~N` to wait N seconds; `@cond` to wait-until.
- `#label` + `goto "label"` for tick loops; `? cond : stmt` conditionals.
- `[args] exec "file.sqs"` to spawn; `[args] call GM_fn` for synchronous helpers.

---

## 6. `lib.sqs` helper surface

> **UPDATED (Phase 1.5).** Pruned: `GM_fnDist2D` (binary `distance` works on
> position arrays), `GM_fnZoneIndex` (native `gmZoneIndex`), `GM_fnPickTier`
> (native `gmFactionTierClass`).

| Helper                | Signature → result                  | Notes |
|-----------------------|-------------------------------------|-------|
| `GM_fnRandPosNear`    | `[center,radius] → [x,y,0]`         | square jitter, getPos order |
| `GM_fnSpawnGroup`     | `[sideVALUE,class,count,pos] → group` | callers split above the 12-cap |
| `GM_fnSpawnSquad`     | `[sideVALUE,classes[],pos] → group` | one unit per array entry (from `gmFactionSquad`) |
| `GM_fnSideFromString` | `sideString → side value`           | matches by formatting the side nulars; no side literals |
| `GM_fnCountOwnedBy`   | `ownerString → scalar`              | scans `gmZone` tuples |
| `GM_fnZoneOfType`     | `typeString → first index (−1)`     | e.g. the CAMP anchor |
| `GM_fnFactionNum`     | `[side,key,default] → scalar`       | `gmFactionValue` + `compile` |
| `GM_fnBumpGear`       | `[class,amount] → newCount`         | sole `GM_GEAR_*` writer |

**`createMarker` reminder:** size-2 `createMarker [name, pos]`.

---

## 7. `mission.sqm` (minimal valid)

Unchanged: `version=11`, one resistance player unit at the Camp
`[6519.04, 149.66, 6473.68]` (sqm order: easting, **elevation**, northing;
see the coordinate contract in §A.1). `.sqm` parsing tolerates no `//`
comments, so notes live here.

---

## 8. What the build agents inherit (do / don't)

- **DO** read zone/alert/garrison state ONLY through the `gm*` native
  commands; write heat only through `gmZoneSet heatRaise/heatDecay` (and only
  in the direction your script owns).
- **DO** keep every classname and side string out of `scripts/`: faction
  keys + `gmOccupierSide`/`gmResistanceSide` are the only sources; grep before
  you ship.
- **DO** follow the event-queue pattern (§A.4): handlers enqueue one line,
  managers drain-swap atomically and react in their own loop.
- **DON'T** re-register native handlers on load, rebuild markers on load, or
  reintroduce a `GM_SAVED`-style sentinel: persistence is native
  (`campaignLoaded` is the load signal).
- **DON'T** put `~` waits inside a `call`'d helper or an event handler.
