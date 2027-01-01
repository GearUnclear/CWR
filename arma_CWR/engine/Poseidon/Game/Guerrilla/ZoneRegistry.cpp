#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/Game/Guerrilla/Journal.hpp> // JournalClockNow (zone intel age)

#include <Poseidon/Core/Global.hpp>      // Glob.header.worldname
#include <Poseidon/Core/SaveVersion.hpp> // GuerrillaSaveVersion
#include <Poseidon/Game/Guerrilla/AlertMachine.hpp>
#include <Poseidon/Game/Guerrilla/CampaignEnd.hpp>    // the win latch freezes reverts (OCCUPIER-FORCES.md 7.4)
#include <Poseidon/Game/Guerrilla/OccupierForces.hpp> // the pool-funded revert refill (5.3)
#include <Poseidon/Game/Guerrilla/CounterAttack.hpp>  // flip hook + abstract presence (issue #79)
#include <Poseidon/Game/Guerrilla/GarrisonCache.hpp>  // GatherSimDiag census
#include <Poseidon/Game/Guerrilla/Traffic.hpp>        // GatherSimDiag census
#include <Poseidon/Dev/Diag/FrameProfiler.hpp>        // GatherSimDiag gm/frame timings
#include <Poseidon/Asset/Addon/AddonClosure.hpp>      // faction addon closure (issue #54 C1)
#include <Poseidon/Game/Guerrilla/FactionSources.hpp> // global U island faction table (issue #54 A1)
#include <Poseidon/Game/Guerrilla/FactionTwins.hpp>   // sideTwin resolution (shared with the new-game UI)
#include <Poseidon/Game/Guerrilla/OutfitSelect.hpp>   // PlayerBodyModelIssue (shape gate, issue #46 seam 4b)
#include <Poseidon/Game/Guerrilla/Undercover.hpp>
#include <Poseidon/IO/ParamFileExt.hpp>     // Pars / ExtParsMission
#include <Poseidon/IO/Streams/QBStream.hpp> // QIFStreamB::FileExist (shape gate)
#include <Poseidon/IO/Serialization/ParamArchive.hpp>

#include <Evaluator/express.hpp> // GameState / GameValue (event dispatch)

#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp> // Man (D1 weapon-show classifier)
#include <Poseidon/World/Entities/Vehicles/House.hpp>      // Building (settlement classifier, issue #54 C3)
#include <Poseidon/World/Terrain/Landscape.hpp>            // GLandscape->WaterDepth
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AICore.hpp>              // markersMap
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp> // ArcadeMarkerInfo
#include <Poseidon/Network/Network.hpp>        // GetNetworkManager (center creation)

#include <Poseidon/Foundation/Enums/EnumNames.hpp> // GetEnumValue<TargetSide>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/platform.hpp>

#include <chrono> // the base detection timing (issue #76)
#include <math.h> // floorf (whole-body reserves, U3)
#include <stdio.h>
#include <string.h>

namespace Poseidon::Guerrilla
{

// Defined in ZoneRegistryCommands.cpp.  Referencing it from here forces the
// command TU (whose only other content is an INIT_MODULE registration) into
// the link - same pattern as EnsureGameStateExtTestGettersLinked.
void EnsureZoneRegistryCommandsLinked();

// Process-lifetime singleton - no global constructor (see express.hpp's
// GGameState for the convention).
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wexit-time-destructors"
ZoneRegistry& ZoneRegistry::Instance()
{
    EnsureZoneRegistryCommandsLinked();
    static ZoneRegistry instance;
    return instance;
}
#pragma clang diagnostic pop

static float Dist2DSq(float ax, float az, float bx, float bz)
{
    float dx = ax - bx;
    float dz = az - bz;
    return dx * dx + dz * dz;
}

AICenter* FindSideCenter(const char* sideName)
{
    using Poseidon::Foundation::GetEnumValue;
    if (!sideName || !GWorld)
    {
        return nullptr;
    }
    TargetSide side = GetEnumValue<TargetSide>(sideName);
    if ((int)side < 0)
    {
        // unknown side name: Foundation's GetEnumValue returns -1 (NOT the
        // legacy INT_MIN sentinel). GetCenter would also fall through to
        // null for any unmatched value; the explicit check documents it.
        return nullptr;
    }
    return GWorld->GetCenter(side);
}

AICenter* EnsureSideCenter(const char* sideName)
{
    using Poseidon::Foundation::GetEnumValue;
    if (!sideName || !GWorld)
    {
        return nullptr;
    }
    TargetSide side = GetEnumValue<TargetSide>(sideName);
    // same -1 (not INT_MIN) contract FindSideCenter documents; the upper bound
    // keeps the TSideUnknown..TEmpty tail out of CreateCenter, which would
    // otherwise build a center for a non-side
    if ((int)side < 0 || side >= TSideUnknown)
    {
        return nullptr;
    }
    AICenter* center = GWorld->GetCenter(side);
    if (!center)
    {
        center = GWorld->CreateCenter(side);
        if (center)
        {
            GetNetworkManager().CreateObject(center);
        }
    }
    return center;
}

// mirrors GroupCreate (GameStateExtWorldConfig.cpp:693): a fresh group with
// its first waypoint at the origin and an Arcade mission, announced to the
// network layer.  Hoisted out of GarrisonCache/Traffic so every Guerrilla
// spawner (garrisons, traffic crews, dealers) builds groups the same way.
AIGroup* CreateSideGroup(AICenter* center)
{
    if (!center || center->NGroups() >= MaxGroups)
    {
        return nullptr;
    }
    Ref<AIGroup> group = new AIGroup();
    center->AddGroup(group);
    group->AddFirstWaypoint(VZero);

    Mission mis;
    mis._action = Mission::Arcade;
    center->SendMission(group, mis);

    GetNetworkManager().CreateObject(group);
    return group;
}

// script-owned war level; 1 when undefined (matches the init.sqs default)
float ReadWarLevel()
{
    if (!GWorld)
    {
        return 1.0f;
    }
    GameState* gstate = GWorld->GetGameState();
    if (!gstate)
    {
        return 1.0f;
    }
    GameValue value = gstate->VarGet("gmwarlevel");
    if (value.GetType() != GameScalar)
    {
        return 1.0f;
    }
    return (float)value;
}

// script/campaign global published by the new-game UI (OptionsUIApp VarSets
// kGuerrillaVarOccupier / kGuerrillaVarResistance); read like ReadWarLevel -
// VarGet with the lowercased name, nil tolerated
static RString ReadSideSelection(const char* lowercaseName)
{
    if (!GWorld)
    {
        return RString();
    }
    GameState* gstate = GWorld->GetGameState();
    if (!gstate)
    {
        return RString();
    }
    GameValue value = gstate->VarGet(lowercaseName);
    if (value.GetType() != GameString)
    {
        return RString();
    }
    return (RString)value;
}

// the engine's ClassProbe (declared in the header - shared with the outfit
// seam): a classname exists when the merged game config (Pars, i.e. the
// loaded data package + addons) carries it under the bank
bool ParsClassProbe::Exists(const char* bank, const char* className) const
{
    if (!bank || !className || !*className)
    {
        return false;
    }
    const ParamEntry* bankEntry = Pars.FindEntry(bank);
    return bankEntry && bankEntry->FindEntry(className) != nullptr;
}

// the shape gate on top of existence (issue #46 seam 4b): the same pair the
// CHARACTER roster and the launch seam use, so the registry can never keep a
// class the menu would have refused
bool ParsClassProbe::Spawnable(const char* className) const
{
    if (!Exists("CfgVehicles", className))
    {
        return false;
    }
    RString issue = PlayerBodyModelIssue(Pars.FindEntry("CfgVehicles"), RString(className),
                                         [](RString path) { return QIFStreamB::FileExist(path); });
    if (issue.GetLength() > 0)
    {
        LOG_WARN(Core, "ZoneRegistry: class '{}' is in the config but cannot be rendered ({}) - treating as absent",
                 className, (const char*)issue);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// lifecycle / config
// ---------------------------------------------------------------------------

void ZoneRegistry::Clear()
{
    _zones.Clear();
    _factions.Clear();
    _detectedBases.clear();
    _seededBases.clear();
    _baseDetectionRan = false;
    _baseProbeOverride = nullptr;
    _detectedOutposts.clear();
    _generated.Clear();
    _genDecided = false;
    _genOldSave = false;
    _siteProbeOverride = nullptr;
    _pendingGenerated.Clear();
    _pendingGenVersion = 0;
    _tuning = ZoneTuning();
    _occupierSide = "EAST";
    _resistanceSide = "GUER";
    _occupierFaction = RString();
    _resistanceFaction = RString();
    for (int i = 0; i < NZoneEventTypes; i++)
    {
        _handlers[i] = RString();
    }
    _accum = 0;
    _simDiagAccum = 0;
    _emptyClock = 0;
    _emptyWatch.clear();
    _emptyReleased = 0;
    _lastTickInBubble = 0;
    _lastTickRemote = 0;
    _tickPlayerValid = false;
    _tickSeen = false;
    _tickPlayerX = 0;
    _tickPlayerZ = 0;
    _pending.Clear();
    _queued.Clear();
    _pendingOccupierSide = RString();
    _pendingResistanceSide = RString();
    _pendingOccupierFaction = RString();
    _pendingResistanceFaction = RString();
    _pendingLoaded = false;
    _loadedSaveVersion = 0;
    _friendshipApplied = false;
    // the alert and undercover layers live and die with the zone registry
    AlertMachine::Instance().Clear();
    UndercoverSystem::Instance().Clear();
}

void ZoneRegistry::InitMission()
{
    Clear();
    LoadFromConfig();
    ActivateFactionAddons();
}

// Engine wrapper over CollectFactionAddons: the additive World::ActivateAddon
// grant (the same runtime-only visibility the player-body seam uses, never
// written into the template's addOns[]), logged once at INFO so a missing
// pbo shows up as "activated X" or does not show up at all.
void ZoneRegistry::ActivateFactionAddons() const
{
    if (!GWorld || !IsActive())
    {
        return;
    }
    FindArrayRStringCI addons;
    CollectFactionAddons(Pars.FindEntry("CfgVehicles"), Pars.FindEntry("CfgWeapons"), Pars.FindEntry("CfgMagazines"),
                         addons);
    RString added;
    int nAdded = 0;
    for (int i = 0; i < addons.Size(); i++)
    {
        if (GWorld->IsAddonActive(addons[i]))
        {
            continue;
        }
        GWorld->ActivateAddon(addons[i]);
        added = added + (nAdded > 0 ? RString(", ") : RString()) + addons[i];
        nAdded++;
    }
    if (nAdded > 0)
    {
        LOG_INFO(Core,
                 "ZoneRegistry: activated {} addon(s) the faction descriptors need beyond the mission's addOns[]: {}",
                 nAdded, (const char*)added);
    }
}

const FactionRecord* ZoneRegistry::GetFaction(int index) const
{
    if (index < 0 || index >= _factions.Size())
    {
        return nullptr;
    }
    return &_factions[index];
}

void ZoneRegistry::LoadFromConfig()
{
    const ParamEntry* zones = ExtParsMission.FindEntry("CfgGuerrillaZones");
    if (!zones)
    {
        zones = Pars.FindEntry("CfgGuerrillaZones");
    }
    // the faction table is the UNION of the global config (addon faction
    // packs, bin/config-extra.cpp) and the mission's own description.ext
    // block, island winning on a name collision (issue #54 A1). Built here
    // and consumed by LoadFromParams, which copies what it needs into
    // FactionRecords, so the merged ParamFile may die with this frame.
    FactionSources factionSources;
    BuildFactionSourcesFromEngine(factionSources);
    const ParamEntry* factions = factionSources.Factions();
    // new-game faction selections (nil outside a Guerrilla campaign)
    RString selOccupier = ReadSideSelection("gmseloccupier");
    RString selResistance = ReadSideSelection("gmselresistance");
    // the active world's named locations, for the optional CITY auto-seed
    // (same lookup the map drawing uses - Pars >> "CfgWorlds" >> worldname)
    const ParamEntry* names = nullptr;
    if (const ParamEntry* worlds = Pars.FindEntry("CfgWorlds"))
    {
        if (const ParamEntry* world = worlds->FindEntry(Glob.header.worldname))
        {
            names = world->FindEntry("Names");
        }
    }
    // the engine path always resolves descriptor classnames against the
    // loaded data package (plan 15) - a descriptor authored for one package
    // degrades with a logged substitution on another instead of producing
    // fatal or silently-sterile spawns
    ParsClassProbe probe;
    // the CITY auto-seed classifies Names entries against the loaded
    // landscape (dry land, buildings around) unless the template forces the
    // legacy seed-everything or seed-nothing (issue #54 C3)
    LandscapeSettlementProbe settlement;
    // the AIRFIELD / SEAPORT detector reads the loaded landscape (issue #76);
    // headless (no landscape) it detects nothing
    LandscapeBaseProbe landscapeBases;
    const BaseWorldProbe* bases = _baseProbeOverride ? _baseProbeOverride : &landscapeBases;
    LoadFromParams(zones, factions, selOccupier, selResistance, names, &probe, &settlement, bases);
    // alert and undercover tunables share the CfgGuerrillaZones class;
    // loading here (not in LoadFromParams) keeps the testable core free of
    // singleton side effects
    AlertMachine::Instance().LoadFromParams(zones);
    UndercoverSystem::Instance().LoadFromParams(zones);
}

void ZoneRegistry::LoadFromParams(const ParamEntry* zonesCfg, const ParamEntry* factionsCfg, const char* selOccupier,
                                  const char* selResistance, const ParamEntry* worldNamesCfg, const ClassProbe* probe,
                                  const SettlementProbe* settlement, const BaseWorldProbe* bases)
{
    // rebuilds the config-derived tables only; event handlers and any
    // pending savegame rows are preserved (see Serialize)
    _zones.Clear();
    _factions.Clear();
    _detectedBases.clear();
    _seededBases.clear();
    _detectedOutposts.clear();
    _baseDetectionRan = false;
    _tuning = ZoneTuning();
    _occupierSide = "EAST";
    _resistanceSide = "GUER";
    _occupierFaction = RString();
    _resistanceFaction = RString();
    _accum = 0;

    // factions first: the zone table's OCCUPIER/RESISTANCE owner tokens
    // resolve against the sides picked out of the faction table
    if (factionsCfg)
    {
        LoadFactions(*factionsCfg);
    }
    // side precedence: gmSel* selections (new-game UI) > the mission's
    // defaultOccupier/defaultResistance config keys (direct launches, no
    // UI) > the built-in EAST/GUER defaults.  ResolveSides overwrites only
    // on a faction match, so applying the config keys first and the
    // selections on top yields exactly that order.
    if (zonesCfg)
    {
        RString defOccupier = zonesCfg->ReadValue("defaultOccupier", RString());
        RString defResistance = zonesCfg->ReadValue("defaultResistance", RString());
        ResolveSides(defOccupier, defResistance);
        // read here, not with the rest of the tuning in LoadZones: LoadZones
        // runs below, AFTER the pass this key gates
        _tuning.playerSide = zonesCfg->ReadValue("playerSide", _tuning.playerSide);
    }
    ResolveSides(selOccupier, selResistance);
    // strictly after the precedence chain above (the sides it resolves are
    // this pass's input) and strictly before both of the passes below:
    // ResolveFactionClasses keys its fallback list off FactionRecord::side,
    // and LoadZones resolves each zone's owner token off the campaign sides -
    // either one running first would see pre-rebase sides
    ResolveSideCollisions(factionsCfg);
    if (probe)
    {
        ResolveFactionClasses(*probe);
    }
    if (zonesCfg)
    {
        LoadZones(*zonesCfg);
    }
    // issue #76: the AIRFIELD / SEAPORT seed runs BEFORE the CITY seed, so a
    // Names label sitting on an airfield or a harbour (Sinai's "Egyptian
    // Airbase") falls to the city seed's 300 m dedup instead of becoming a
    // CITY.  Only a Guerrilla mission (a zones config) pays for detection.
    if (zonesCfg && bases)
    {
        SeedBaseZones(worldNamesCfg, *bases);
    }
    if (_tuning.seedCities != ZoneTuning::SeedCities::Off && worldNamesCfg)
    {
        SeedCityZones(*worldNamesCfg, settlement);
    }
    // generated occupier bases (OCCUPIER-FORCES.md 5.7): AFTER the CITY seed,
    // so the density rule sees every town and the 300 m city dedup can never
    // delete a town a generated base stands near; behind generateBases (a new
    // game), or the stored rows (a load)
    if (zonesCfg)
    {
        GenerateBaseZones(*zonesCfg, settlement);
    }
}

void ZoneRegistry::ResolveSides(const char* selOccupier, const char* selResistance)
{
    // a selection is a CfgGuerrillaFactions class name or a side string;
    // either way the resolved side is the matched faction's side field.
    // Unmatched or empty selections keep the current (default) sides.
    if (selOccupier && *selOccupier)
    {
        if (const FactionRecord* f = FindFaction(selOccupier))
        {
            _occupierSide = f->side;
            _occupierFaction = f->className;
        }
    }
    if (selResistance && *selResistance)
    {
        if (const FactionRecord* f = FindFaction(selResistance))
        {
            _resistanceSide = f->side;
            _resistanceFaction = f->className;
        }
    }
}

// "Auto-rebase the resistance", aimed at the thing that can actually move.
//
// The player's unit is authored into the template's mission.sqm on ONE side,
// and GatherInputs counts the resistance out of THAT side's center - so a
// resistance side that walks away from the player is a resistance the player
// is not part of, and nothing he does captures anything.  The resistance side
// is a per-template constant; what a faction pick chooses is the ROSTER.  So:
// pin the picked resistance roster onto playerSide, and move the occupier off
// that side if the two collide.  Prefer the config-clean path (a sideTwin: the
// same roster the author already re-declared on the other side) and override a
// descriptor's side only where the data offers no twin.
//
// Idempotent by construction - a pure function of (playerSide, selections,
// faction table) - which matters because LoadFromConfig re-runs on every
// savegame load pass.
void ZoneRegistry::ResolveSideCollisions(const ParamEntry* factionsCfg)
{
    // legacy templates: no pin, no rebase, behaviour exactly as before.  The
    // new-game UI blocks a same-side pair for these instead.
    if (_tuning.playerSide.GetLength() == 0)
    {
        return;
    }

    // ---- resistance: pin to the player's side
    if (stricmp(_resistanceSide, _tuning.playerSide) != 0)
    {
        RString twin = TwinOnSide(factionsCfg, _resistanceFaction, _tuning.playerSide);
        if (twin.GetLength() > 0)
        {
            _resistanceFaction = twin; // already declared on that side: no override needed
        }
        else
        {
            LOG_INFO(Core, "Guerrilla: resistance faction '{}' rebased from side {} to {} (no sideTwin on that side)",
                     (const char*)_resistanceFaction, (const char*)_resistanceSide, (const char*)_tuning.playerSide);
        }
        _resistanceSide = _tuning.playerSide;
    }

    // ---- occupier: step off the resistance's side
    if (stricmp(_occupierSide, _resistanceSide) == 0)
    {
        RString twin = TwinOffSide(factionsCfg, _occupierFaction, _resistanceSide);
        if (twin.GetLength() > 0)
        {
            _occupierFaction = twin;
            _occupierSide = FactionSideOf(factionsCfg, twin);
        }
        else
        {
            RString freeSide = FirstFreeWarSide(_resistanceSide);
            if (freeSide.GetLength() == 0)
            {
                // unreachable with three war sides and one pinned; kept as the
                // honest floor.  Degrade to the pre-existing contested
                // deadlock rather than inventing a side or aborting a load.
                LOG_WARN(Core, "Guerrilla: occupier '{}' shares side {} with the resistance and no war side is free",
                         (const char*)_occupierFaction, (const char*)_occupierSide);
            }
            else
            {
                LOG_INFO(Core,
                         "Guerrilla: occupier faction '{}' rebased from side {} to {} (no sideTwin off that side)",
                         (const char*)_occupierFaction, (const char*)_occupierSide, (const char*)freeSide);
                _occupierSide = freeSide;
            }
        }
    }

    RebindFactionSides();
}

// The faction table has to agree with the resolved sides: FindFaction matches
// side BEFORE class name, so a record left on its authored side after a rebase
// makes FindFaction(newSide) miss the descriptor the player picked while
// FindFaction(oldSide) still hands it to the other pick.  It also silently
// drops the descriptor's authored `flag` key, which TownFlags looks up by SIDE
// string (registry.FactionValue(z->owner, "flag")).
//
// Doing every side mutation here rather than inline keeps the twin path
// override-free for free: a twin already declares the side being forced onto
// it, so this writes back what the config says.
void ZoneRegistry::RebindFactionSides()
{
    // ...but only ONE record per pick, or the second write eats the first
    DivergeAliasedFactions();
    if (FactionRecord* f = FindFactionByClassMutable(_occupierFaction))
    {
        f->side = _occupierSide;
    }
    if (FactionRecord* f = FindFactionByClassMutable(_resistanceFaction))
    {
        f->side = _resistanceSide;
    }
}

// A mirror match - the same faction picked for both cyclers, or a template
// whose defaultOccupier and defaultResistance name one descriptor - leaves
// _occupierFaction == _resistanceFaction.  ResolveSideCollisions still steps
// the occupier onto a free side, so the two picks want that ONE FactionRecord
// to be on two sides at once.  Without this the occupier's `side` write in
// RebindFactionSides is immediately clobbered by the resistance's: the record
// ends on the resistance's side, ResolveFactionClasses resolves the occupier's
// roster against FallbackListForSide(the WRONG side), and
// FindFaction(_occupierSide) finds no record at all.
//
// The roster is what a faction pick chooses and the side is a separate axis
// (see ResolveSideCollisions), so hand the occupier its own copy of the roster
// on its own side rather than refusing the pair.  Both sides then field the
// identical order of battle, which is exactly what a mirror match is.
//
// The clone's name is a pure function of (class, side), so an identical clone
// reappears on every LoadFromConfig - that is what lets Serialize restore
// _occupierFaction by name across a save/load.  Idempotent: the second call
// finds the clone already there, and once _occupierFaction points at the clone
// the alias test no longer fires.
void ZoneRegistry::DivergeAliasedFactions()
{
    if (_occupierFaction.GetLength() == 0 || stricmp(_occupierFaction, _resistanceFaction) != 0)
    {
        return;
    }
    if (stricmp(_occupierSide, _resistanceSide) == 0)
    {
        // an unresolved collision (ResolveSideCollisions' honest floor, or a
        // legacy template with no playerSide): one side, one record, nothing
        // to split - splitting here would invent a side nobody resolved
        return;
    }
    const FactionRecord* src = FindFactionByClass(_occupierFaction);
    if (!src)
    {
        return;
    }
    RString cloneName = _occupierFaction + RString("@") + _occupierSide;
    if (!FindFactionByClass(cloneName))
    {
        FactionRecord clone = *src; // by value: _factions.Add may reallocate
        clone.className = cloneName;
        clone.side = _occupierSide;
        _factions.Add(clone);
        LOG_INFO(
            Core,
            "Guerrilla: occupier and resistance both picked '{}'; occupier fields a copy of that roster on side {}",
            (const char*)_occupierFaction, (const char*)_occupierSide);
    }
    _occupierFaction = cloneName;
}

// WEST and GUER are ALLIES out of the box: ArcadeIntel::Init seeds
// friends[TWest][TGuerrila] = friends[TGuerrila][TWest] = 1.0 and
// AICenter::IsEnemy is `_friends[side] < 0.6`.  Both Guerrilla templates ship
// an empty `class Intel {}`, so those defaults apply verbatim - an Abel
// campaign with a WEST occupier against the GUER resistance would be a
// permanent ceasefire: two armies coexisting peacefully, campaign unwinnable,
// nothing logged anywhere.  Sinai only works today because IDF(WEST) vs
// EgyptFrontier(EAST) happens to default to 0.0.
//
// Runs once per campaign load (Simulate), not per tick, so a mission script's
// setFriend stays authoritative afterwards.  The third war side is left
// exactly as the template set it.
//
// The return is "settled", not "succeeded": the caller latches on true, so the
// two refusals below - which no later tick can un-refuse, since both are pure
// functions of sides fixed at load - must report true and say why ONCE, or the
// guarded call re-runs two string->enum lookups every tick for the life of the
// campaign.  Only a world that has not finished building returns false.
bool ZoneRegistry::ApplyCampaignFriendship()
{
    using Poseidon::Foundation::GetEnumValue;
    if (!GWorld)
    {
        return false; // transient: no world yet
    }
    // (const char*), not the RString: GetEnumValue overloads on const char* AND
    // const RStringB&, and RString converts to both: the raw call is ambiguous
    TargetSide occ = GetEnumValue<TargetSide>((const char*)_occupierSide);
    TargetSide res = GetEnumValue<TargetSide>((const char*)_resistanceSide);
    if ((int)occ < 0 || (int)res < 0 || occ >= TSideUnknown || res >= TSideUnknown)
    {
        LOG_WARN(Core,
                 "Guerrilla: campaign sides '{}'/'{}' do not both name a war side; friendship left at the "
                 "template's defaults",
                 (const char*)_occupierSide, (const char*)_resistanceSide);
        return true; // permanent: the strings will not change under us
    }
    if (occ == res)
    {
        // unresolved collision: never weld a side as its own enemy
        LOG_WARN(Core,
                 "Guerrilla: occupier and resistance are both side {}; friendship left at the template's defaults",
                 (const char*)_occupierSide);
        return true; // permanent
    }
    AICenter* occCenter = EnsureSideCenter(_occupierSide);
    AICenter* resCenter = EnsureSideCenter(_resistanceSide);
    if (!occCenter || !resCenter)
    {
        return false;
    }
    occCenter->SetFriendship(res, 0.0f);
    occCenter->SetFriendship(occ, 1.0f);
    occCenter->SetFriendship(TCivilian, 1.0f);
    resCenter->SetFriendship(occ, 0.0f);
    resCenter->SetFriendship(res, 1.0f);
    resCenter->SetFriendship(TCivilian, 1.0f);
    // the population is nobody's enemy; the ambience layer's civilians are not
    // a third army
    if (AICenter* civCenter = GWorld->GetCenter(TCivilian))
    {
        civCenter->SetFriendship(occ, 1.0f);
        civCenter->SetFriendship(res, 1.0f);
        civCenter->SetFriendship(TCivilian, 1.0f);
    }
    return true;
}

RString ZoneRegistry::ResolveOwnerToken(const RString& owner) const
{
    if (stricmp(owner, "OCCUPIER") == 0)
    {
        return _occupierSide;
    }
    if (stricmp(owner, "RESISTANCE") == 0)
    {
        return _resistanceSide;
    }
    return owner;
}

void ZoneRegistry::ApplyOwnerTokens()
{
    for (int i = 0; i < _zones.Size(); i++)
    {
        _zones[i].owner = ResolveOwnerToken(_zones[i].ownerConfig);
    }
}

// Range check for a town garrison size (cityGarrison, a CITY's garrison
// override): a whole number of bodies in 0..MaxCityGarrison.  Anything else
// is repaired and logged rather than silently fielding a fractional or
// negative reserve, or a town that alone fills two garrison groups.
static int ReadTownGarrison(float value, const char* key, const char* where)
{
    int bodies = (int)value;
    if ((float)bodies != value || bodies < 0 || bodies > ZoneTuning::MaxCityGarrison)
    {
        int fixed = bodies < 0 ? 0 : (bodies > ZoneTuning::MaxCityGarrison ? ZoneTuning::MaxCityGarrison : bodies);
        LOG_WARN(Core, "ZoneRegistry: {} = {} in '{}' repaired to {} (a whole number of bodies, 0..{})", key,
                 (double)value, where, fixed, ZoneTuning::MaxCityGarrison);
        return fixed;
    }
    return bodies;
}

// U3 (OCCUPIER-FORCES.md 5.5): a reserve is a count of whole soldiers.  An
// authored garrison / garrisonMax that is fractional or negative is floored
// to whole bodies (at least 0), with one WARN naming the key and the zone.
static float ReadWholeBodies(float value, const char* key, const char* where)
{
    float bodies = floorf(value);
    if (bodies < 0)
    {
        bodies = 0;
    }
    if (bodies != value)
    {
        LOG_WARN(Core, "ZoneRegistry: {} = {} in '{}' repaired to {} (whole bodies, floored, at least 0)", key,
                 (double)value, where, (double)bodies);
    }
    return bodies;
}

void ZoneRegistry::LoadZones(const ParamEntry& cfg)
{
    _tuning.tickInterval = cfg.ReadValue("tickInterval", _tuning.tickInterval);
    _tuning.zoneArea = cfg.ReadValue("zoneArea", _tuning.zoneArea);
    _tuning.revealRadius = cfg.ReadValue("revealRadius", _tuning.revealRadius);
    _tuning.cacheRadius = cfg.ReadValue("cacheRadius", _tuning.cacheRadius);
    _tuning.supportRate = cfg.ReadValue("supportRate", _tuning.supportRate);
    _tuning.supportFlip = cfg.ReadValue("supportFlip", _tuning.supportFlip);
    // 40 / forcesAggression (OccupierForcesLevers.hpp); an authored heatCapSpike is an expert override
    _tuning.heatCapSpike = ZoneHeatCapSpike(cfg, _tuning.heatCapSpike);
    _tuning.defaultIncome = cfg.ReadValue("defaultIncome", _tuning.defaultIncome);
    _tuning.holdCount = cfg.ReadValue("holdCount", _tuning.holdCount);
    _tuning.seedCities = ReadSeedCitiesMode(&cfg);
    _tuning.seedCitySupport = cfg.ReadValue("seedCitySupport", _tuning.seedCitySupport);
    // issue #76: the AIRFIELD / SEAPORT seed and the play region
    _tuning.seedBases = ReadSeedBases(&cfg);
    _tuning.playRegion = ReadPlayRegion(&cfg, true);
    _tuning.captureRate = cfg.ReadValue("captureRate", _tuning.captureRate);
    _tuning.captureCrewCap = cfg.ReadValue("captureCrewCap", _tuning.captureCrewCap);
    _tuning.captureDecayDefended = cfg.ReadValue("captureDecayDefended", _tuning.captureDecayDefended);
    _tuning.captureDecayAbandoned = cfg.ReadValue("captureDecayAbandoned", _tuning.captureDecayAbandoned);
    _tuning.supportDecayOccupied = cfg.ReadValue("supportDecayOccupied", _tuning.supportDecayOccupied);
    _tuning.supportDecayFloor = cfg.ReadValue("supportDecayFloor", _tuning.supportDecayFloor);
    _tuning.contestOutnumberRatio = cfg.ReadValue("contestOutnumberRatio", _tuning.contestOutnumberRatio);
    // off-screen contract (issue #71): D1 remote tick and the [gmsim] budgets
    _tuning.remoteTick = cfg.ReadValue("remoteTick", _tuning.remoteTick ? 1.0f : 0.0f) != 0.0f;
    _tuning.simDiagInterval = cfg.ReadValue("simDiagInterval", _tuning.simDiagInterval);
    _tuning.budgetLiveBodies = (int)cfg.ReadValue("budgetLiveBodies", (float)_tuning.budgetLiveBodies);
    _tuning.budgetSideGroups = (int)cfg.ReadValue("budgetSideGroups", (float)_tuning.budgetSideGroups);
    _tuning.emptyGroupRelease = cfg.ReadValue("emptyGroupRelease", _tuning.emptyGroupRelease);
    // town defenders (issue #79 B2) and the town retake
    _tuning.cityGarrison = ReadTownGarrison(cfg.ReadValue("cityGarrison", (float)_tuning.cityGarrison), "cityGarrison",
                                            "CfgGuerrillaZones");
    _tuning.townRetake = cfg.ReadValue("townRetake", _tuning.townRetake ? 1.0f : 0.0f) != 0.0f;
    // base recapture (OCCUPIER-FORCES.md 7.2): follows the occupier forces
    // layer key unless authored on its own
    _tuning.baseRetake =
        cfg.ReadValue("baseRetake", cfg.ReadValue("occupierForces", OccupierForcesTuning::KeyDefault)) != 0.0f;
    // retake hysteresis: revert below townRevertSupport, never above the flip
    // line (a value above it would hand a town back the tick it rose)
    _tuning.townRevertSupport = cfg.ReadValue("townRevertSupport", _tuning.townRevertSupport);
    if (_tuning.townRevertSupport < 0 || _tuning.townRevertSupport > _tuning.supportFlip)
    {
        const float fixed = _tuning.townRevertSupport < 0 ? 0.0f : _tuning.supportFlip;
        LOG_WARN(Core, "ZoneRegistry: townRevertSupport = {} repaired to {} (0..supportFlip {})",
                 (double)_tuning.townRevertSupport, (double)fixed, (double)_tuning.supportFlip);
        _tuning.townRevertSupport = fixed;
    }
    // already read (and acted on) in LoadFromParams; re-read so the tuning
    // struct is complete for anyone inspecting it
    _tuning.playerSide = cfg.ReadValue("playerSide", _tuning.playerSide);
    _tuning.islandPhrase = cfg.ReadValue("islandPhrase", _tuning.islandPhrase);

    const ParamEntry* zones = cfg.FindEntry("Zones");
    if (!zones)
    {
        return;
    }
    for (int i = 0; i < zones->GetEntryCount(); i++)
    {
        const ParamEntry& e = zones->GetEntry(i);
        if (!e.IsClass())
        {
            continue;
        }
        ZoneRecord z;
        z.name = e.ReadValue("name", RString(e.GetName()));
        z.type = e.ReadValue("type", RString("OUTPOST"));
        // owner accepts the generic "OCCUPIER"/"RESISTANCE" tokens next to
        // literal side strings; the raw value is kept for re-resolution
        z.ownerConfig = e.ReadValue("owner", RString("NEUTRAL"));
        z.owner = ResolveOwnerToken(z.ownerConfig);
        if (stricmp(z.type, "CITY") == 0)
        {
            // town defenders (issue #79 B2): the town's strength is the
            // per-zone garrison override, else cityGarrison.  It is the
            // refill/recovery ceiling (garrisonMax) whatever the start owner;
            // the live reserve starts at it only while the town is
            // occupier-administered (a resistance-held town starts empty).
            const float strength = e.FindEntry("garrison") ? (float)ReadTownGarrison(e.ReadValue("garrison", 0.0f),
                                                                                     "garrison", (const char*)z.name)
                                                           : (float)_tuning.cityGarrison;
            z.garrisonMax = ReadWholeBodies(e.ReadValue("garrisonMax", strength), "garrisonMax", (const char*)z.name);
            z.garrison = IsAdministeredTown(z) ? strength : 0.0f;
        }
        else
        {
            z.garrison = ReadWholeBodies(e.ReadValue("garrison", 0.0f), "garrison", (const char*)z.name);
            // D2 recovery ceiling: the authored strength unless stated
            z.garrisonMax = ReadWholeBodies(e.ReadValue("garrisonMax", z.garrison), "garrisonMax", (const char*)z.name);
        }
        z.support = e.ReadValue("support", 0.0f);
        z.income = e.ReadValue("income", 0.0f);
        z.heat = e.ReadValue("heat", 0.0f);
        z.marker = e.ReadValue("marker", RString());
        // per-zone pacing: big installations author a slower rate (0 = tuning)
        z.captureRateOverride = e.ReadValue("captureRate", 0.0f);
        // occupier standing (OCCUPIER-FORCES.md 7.3, D21): an authored
        // per-CITY start value, default 50, clamped to 0..100; the save
        // overlays the live value
        if (stricmp(z.type, "CITY") == 0)
        {
            const float standing = e.ReadValue("standing", 50.0f);
            z.standing = standing < 0 ? 0.0f : (standing > 100 ? 100.0f : standing);
        }
        const ParamEntry* pos = e.FindEntry("position");
        if (pos && pos->IsArray() && pos->GetSize() >= 2)
        {
            float easting = (*pos)[0];
            float northing = (*pos)[1];
            float elevation = pos->GetSize() >= 3 ? (float)(*pos)[2] : 0.0f;
            // position[] is getPos order [easting, northing, elevation];
            // engine Vector3 is (X=easting, Y=elevation, Z=northing)
            z.pos = Vector3(easting, elevation, northing);
        }
        _zones.Add(z);
    }
}

void ZoneRegistry::LoadFactions(const ParamEntry& cfg)
{
    for (int i = 0; i < cfg.GetEntryCount(); i++)
    {
        const ParamEntry& e = cfg.GetEntry(i);
        if (!e.IsClass())
        {
            continue;
        }
        FactionRecord f;
        f.className = e.GetName();
        f.side = e.ReadValue("side", RString(e.GetName()));
        f.vehicleThreshold = e.ReadValue("vehicleThreshold", f.vehicleThreshold);

        auto readStringArray = [&e](const char* key, AutoArray<RString>& out)
        {
            const ParamEntry* arr = e.FindEntry(key);
            if (arr && arr->IsArray())
            {
                for (int k = 0; k < arr->GetSize(); k++)
                {
                    out.Add(RString((RStringB)(*arr)[k]));
                }
            }
        };
        readStringArray("tiers", f.tiers);
        // per-tier role variants (plan 15); optional, parallel to tiers[]
        readStringArray("tiersMG", f.tiersMG);
        readStringArray("tiersAT", f.tiersAT);
        readStringArray("tiersMedic", f.tiersMedic);
        readStringArray("tiersSniper", f.tiersSniper);
        // civilian-outfit ladder (issue #25): the rung for AI garrisons,
        // guards, town militia and part-time fighters; optional, indexed by
        // the same tierThresholds[] as tiers[] (clamped to its own length)
        readStringArray("civTier", f.civTiers);
        const ParamEntry* thresholds = e.FindEntry("tierThresholds");
        if (thresholds && thresholds->IsArray())
        {
            for (int k = 0; k < thresholds->GetSize(); k++)
            {
                f.tierThresholds.Add((*thresholds)[k]);
            }
        }
        readStringArray("vehicles", f.vehicles);
        // civilian traffic hulls (Traffic): optional, CIV descriptor only in
        // practice, no ladder / thresholds
        readStringArray("civVehicles", f.civVehicles);
        const ParamEntry* vehThresholds = e.FindEntry("vehicleThresholds");
        if (vehThresholds && vehThresholds->IsArray())
        {
            for (int k = 0; k < vehThresholds->GetSize(); k++)
            {
                f.vehicleThresholds.Add((*vehThresholds)[k]);
            }
        }

        // all remaining plain values (officer, holdClass, recruitFighter,
        // recruitSpecialist, companionClass, baseWeapon, baseMagazine, ...)
        for (int k = 0; k < e.GetEntryCount(); k++)
        {
            const ParamEntry& v = e.GetEntry(k);
            if (v.IsClass() || v.IsArray())
            {
                continue;
            }
            FactionRecord::NamedValue nv;
            nv.key = v.GetName();
            nv.value = v.GetValue();
            f.values.Add(nv);
        }
        _factions.Add(f);
    }
}

// ---------------------------------------------------------------------------
// plan-15 descriptor resolution: unknown incoming faction data never reaches
// a spawn path.  Substitutions are logged; ABSENT keys keep their semantics
// (only present-but-unresolvable values are rewritten).
// ---------------------------------------------------------------------------

namespace
{

// built-in last-resort candidates per side, probed in order.  The lists are
// verified against the three local data packages (tmp/class-survey/): every
// name is scope-accessible and model-complete in the package that ships it.
// GUER degrades cross-side on GUER-less packages (Demo [Remaster], #13):
// bodies spawned into GUER-side groups fight as resistance regardless of
// their config side (the civilians.sqs side-comes-from-group mechanism).
const char* const kFallbackWest[] = {"SoldierWB", nullptr};
const char* const kFallbackEast[] = {"SoldierEB", nullptr};
const char* const kFallbackGuer[] = {"SoldierGB", "SoldierGFakeE", "SoldierEB", "SoldierWB", nullptr};
const char* const kFallbackCiv[] = {"Civilian", "SoldierWCaptive", nullptr};
// the civilian-OUTFIT ladder (issue #25): armed-fighter-in-civilian-clothes
// bodies for the civTier[] rung.  Deliberately NOT kFallbackCiv - its
// SoldierWCaptive entry is a WEST-side unarmed captive class.  BIS's own
// plainclothes pair first; plain Civilian last (it costs the civilian-kill
// stat line and has Man-grade weapon slots, but it is a spawnable body).
const char* const kFallbackCivOutfit[] = {"SoldierGFakeC", "SoldierGFakeC2", "Civilian", nullptr};

const char* const* FallbackListForSide(const char* side)
{
    if (stricmp(side, "WEST") == 0)
    {
        return kFallbackWest;
    }
    if (stricmp(side, "EAST") == 0)
    {
        return kFallbackEast;
    }
    if (stricmp(side, "GUER") == 0)
    {
        return kFallbackGuer;
    }
    if (stricmp(side, "CIV") == 0)
    {
        return kFallbackCiv;
    }
    return nullptr;
}

// keys valued with a CfgVehicles unit classname
bool IsUnitClassKey(const char* key)
{
    if (stricmp(key, "officer") == 0 || stricmp(key, "holdClass") == 0 || stricmp(key, "recruitFighter") == 0 ||
        stricmp(key, "recruitSpecialist") == 0 || stricmp(key, "companionClass") == 0 ||
        stricmp(key, "fallbackClass") == 0)
    {
        return true;
    }
    // the Civ outfit-family scalars (issue #25): the civilian-outfit bodies
    // for the player and the player-adjacent AI. They ride the same plan-15
    // resolution; a missing class degrades to the warrior-side fallback
    // (tier 0 / sideFallback), so gmFactionValue hands scripts a spawnable
    // warrior body automatically (accepted trade-off, issue #25 Part 4).
    // The player seam is unaffected: it reads raw config before the registry
    // loads and keeps the authored class on probe failure.
    if (stricmp(key, "playerClassWarrior") == 0 || stricmp(key, "playerClassCiv") == 0 ||
        stricmp(key, "recruitFighterCiv") == 0 || stricmp(key, "recruitSpecialistCiv") == 0 ||
        stricmp(key, "companionClassCiv") == 0 || stricmp(key, "holdClassCiv") == 0)
    {
        return true;
    }
    // civClass1..civClassN (civClassCount is numeric, not a classname)
    if (strnicmp(key, "civClass", 8) == 0 && key[8] >= '0' && key[8] <= '9')
    {
        return true;
    }
    return false;
}

// keys valued with a CfgVehicles HULL classname: the occupier force package
// overrides (OCCUPIER-FORCES.md 6.5, ForcePackages::OverrideKey).  Unlike a
// unit key a missing hull has no sensible substitute (a soldier is not a
// truck), so the resolution pass clears it and the package falls back to the
// vehicles[] ladder, or is not offered (air is never derived from the ladder).
bool IsForceHullKey(const char* key)
{
    static const char* const kKeys[] = {"forcesTruck",         "forcesArmedCar",   "forcesApc", "forcesTank",
                                        "forcesTransportHeli", "forcesAttackHeli", "forcesJet"};
    for (const char* k : kKeys)
    {
        if (stricmp(key, k) == 0)
        {
            return true;
        }
    }
    return false;
}

// keys valued with a CfgWeapons classname (OFP-era magazines are CfgWeapons
// entries too, so both kinds probe the same bank)
bool IsWeaponKey(const char* key)
{
    if (stricmp(key, "baseWeapon") == 0 || stricmp(key, "baseMagazine") == 0)
    {
        return true;
    }
    if (strnicmp(key, "loot", 4) != 0)
    {
        return false;
    }
    size_t len = strlen(key);
    return (len > 6 && stricmp(key + len - 6, "Weapon") == 0) || (len > 3 && stricmp(key + len - 3, "Mag") == 0);
}

} // namespace

void ZoneRegistry::CollectFactionAddons(const ParamEntry* vehiclesCfg, const ParamEntry* weaponsCfg,
                                        const ParamEntry* magazinesCfg, FindArrayRStringCI& addons) const
{
    for (int fi = 0; fi < _factions.Size(); fi++)
    {
        const FactionRecord& f = _factions[fi];
        const AutoArray<RString>* unitLadders[] = {&f.tiers,       &f.tiersMG,  &f.tiersAT,  &f.tiersMedic,
                                                   &f.tiersSniper, &f.civTiers, &f.vehicles, &f.civVehicles};
        for (const AutoArray<RString>* ladder : unitLadders)
        {
            for (int i = 0; i < ladder->Size(); i++)
            {
                CollectVehicleClassAddons(vehiclesCfg, weaponsCfg, magazinesCfg, (*ladder)[i], addons);
            }
        }
        for (int k = 0; k < f.values.Size(); k++)
        {
            const char* key = f.values[k].key;
            const RString& value = f.values[k].value;
            if (value.GetLength() == 0)
            {
                continue;
            }
            // the *Civ twins of the unit keys (recruitFighterCiv, holdClassCiv,
            // ...) and the CIV descriptor's civClass1..N are unit classes too
            size_t len = strlen(key);
            bool civUnit = (len > 3 && stricmp(key + len - 3, "Civ") == 0) ||
                           (len > 8 && strnicmp(key, "civClass", 8) == 0 && stricmp(key, "civClassCount") != 0);
            if (IsUnitClassKey(key) || civUnit || IsForceHullKey(key) || stricmp(key, "playerClassWarrior") == 0 ||
                stricmp(key, "playerClassCiv") == 0)
            {
                CollectVehicleClassAddons(vehiclesCfg, weaponsCfg, magazinesCfg, value, addons);
            }
            else if (IsWeaponKey(key))
            {
                // "...Mag" keys are CfgMagazines classes, the rest CfgWeapons
                if (len > 3 && stricmp(key + len - 3, "Mag") == 0)
                {
                    CollectMagazineAddons(magazinesCfg, value, addons);
                }
                else
                {
                    CollectWeaponAddons(weaponsCfg, magazinesCfg, value, addons);
                }
            }
        }
    }
}

void ZoneRegistry::ResolveFactionClasses(const ClassProbe& probe)
{
    const char* kVeh = "CfgVehicles";
    const char* kWpn = "CfgWeapons";
    for (int fi = 0; fi < _factions.Size(); fi++)
    {
        FactionRecord& f = _factions[fi];

        // side fallback: the descriptor's own fallbackClass key first, then
        // the built-in per-side candidate list; "" when nothing resolves
        RString sideFallback;
        for (int k = 0; k < f.values.Size() && sideFallback.GetLength() == 0; k++)
        {
            if (stricmp(f.values[k].key, "fallbackClass") == 0 && probe.Spawnable(f.values[k].value))
            {
                sideFallback = f.values[k].value;
            }
        }
        if (const char* const* candidates = FallbackListForSide(f.side))
        {
            for (int k = 0; candidates[k] && sideFallback.GetLength() == 0; k++)
            {
                if (probe.Spawnable(candidates[k]))
                {
                    sideFallback = candidates[k];
                }
            }
        }

        // substitutions must be visible in release logs, so route through
        // the real logger (LOG_WARN)
        auto logSub = [&f](const char* key, const char* bad, const char* sub)
        {
            LOG_WARN(Core,
                     "ZoneRegistry: faction '{}' key '{}': class '{}' not in the loaded data package - using '{}'",
                     (const char*)f.className, key, bad, (sub && *sub) ? sub : "<none>");
        };

        // ---- tiers[]: nearest lower resolved tier, then higher, then the
        // side fallback (an all-unresolved ladder collapses to the fallback
        // or, failing that, empties - FactionTierClass "" = systems inert)
        AutoArray<bool> ok;
        ok.Resize(f.tiers.Size());
        bool anyTier = false;
        for (int i = 0; i < f.tiers.Size(); i++)
        {
            ok[i] = f.tiers[i].GetLength() > 0 && probe.Spawnable(f.tiers[i]);
            anyTier |= ok[i];
        }
        for (int i = 0; i < f.tiers.Size(); i++)
        {
            if (ok[i])
            {
                continue;
            }
            RString sub;
            for (int j = i - 1; j >= 0 && sub.GetLength() == 0; j--)
            {
                if (ok[j])
                {
                    sub = f.tiers[j];
                }
            }
            for (int j = i + 1; j < f.tiers.Size() && sub.GetLength() == 0; j++)
            {
                if (ok[j])
                {
                    sub = f.tiers[j];
                }
            }
            if (sub.GetLength() == 0)
            {
                sub = sideFallback;
            }
            logSub("tiers[]", f.tiers[i], sub);
            f.tiers[i] = sub;
        }
        if (!anyTier && f.tiers.Size() > 0 && sideFallback.GetLength() == 0)
        {
            f.tiers.Clear(); // nothing spawnable: honest inert beats sterile retry loops
        }

        // ---- civTier[] (issue #25): nearest lower resolved civ tier, then
        // higher, then the civilian-OUTFIT ladder (kFallbackCivOutfit), then
        // the (already resolved) tiers[0] warrior rung.  An all-unresolved
        // ladder with no candidate empties - "" = the rung is inert, callers
        // keep their warrior classes.
        {
            AutoArray<bool> civOk;
            civOk.Resize(f.civTiers.Size());
            bool anyCivTier = false;
            for (int i = 0; i < f.civTiers.Size(); i++)
            {
                civOk[i] = f.civTiers[i].GetLength() > 0 && probe.Spawnable(f.civTiers[i]);
                anyCivTier |= civOk[i];
            }
            RString civOutfitFallback;
            if (f.civTiers.Size() > 0 && !anyCivTier)
            {
                for (int k = 0; kFallbackCivOutfit[k] && civOutfitFallback.GetLength() == 0; k++)
                {
                    if (probe.Spawnable(kFallbackCivOutfit[k]))
                    {
                        civOutfitFallback = kFallbackCivOutfit[k];
                    }
                }
                if (civOutfitFallback.GetLength() == 0 && f.tiers.Size() > 0)
                {
                    civOutfitFallback = f.tiers[0];
                }
            }
            bool anyKept = false;
            for (int i = 0; i < f.civTiers.Size(); i++)
            {
                if (civOk[i])
                {
                    anyKept = true;
                    continue;
                }
                RString sub;
                for (int j = i - 1; j >= 0 && sub.GetLength() == 0; j--)
                {
                    if (civOk[j])
                    {
                        sub = f.civTiers[j];
                    }
                }
                for (int j = i + 1; j < f.civTiers.Size() && sub.GetLength() == 0; j++)
                {
                    if (civOk[j])
                    {
                        sub = f.civTiers[j];
                    }
                }
                if (sub.GetLength() == 0)
                {
                    sub = civOutfitFallback;
                }
                logSub("civTier[]", f.civTiers[i], sub);
                f.civTiers[i] = sub;
                anyKept |= sub.GetLength() > 0;
            }
            if (!anyKept)
            {
                f.civTiers.Clear(); // honest inert beats sterile spawns
            }
        }

        // ---- role tiers: an unresolvable entry blanks to "" (query-time
        // fallback to the tier rifleman keeps the no-probe path identical)
        AutoArray<RString>* roleArrays[] = {&f.tiersMG, &f.tiersAT, &f.tiersMedic, &f.tiersSniper};
        const char* roleNames[] = {"tiersMG[]", "tiersAT[]", "tiersMedic[]", "tiersSniper[]"};
        for (int r = 0; r < 4; r++)
        {
            AutoArray<RString>& arr = *roleArrays[r];
            for (int i = 0; i < arr.Size(); i++)
            {
                if (arr[i].GetLength() > 0 && !probe.Spawnable(arr[i]))
                {
                    logSub(roleNames[r], arr[i], "<tier rifleman>");
                    arr[i] = RString();
                }
            }
        }

        // ---- vehicles[]: drop unresolvable rungs and compact the ladder.
        // The thresholds are the LADDER's escalation gates (rung k>0 unlocks
        // at vehicleThresholds[k-1]), not properties of a specific hull - so
        // the surviving vehicles slide down into the dropped rungs and the
        // pacing stays authored (at WL6 SOMETHING still upgrades)
        {
            AutoArray<RString> keptVehicles;
            for (int i = 0; i < f.vehicles.Size(); i++)
            {
                bool exists = f.vehicles[i].GetLength() > 0 && probe.Spawnable(f.vehicles[i]);
                if (!exists)
                {
                    logSub("vehicles[]", f.vehicles[i], "<dropped>");
                    continue;
                }
                keptVehicles.Add(f.vehicles[i]);
            }
            if (keptVehicles.Size() != f.vehicles.Size())
            {
                f.vehicles = keptVehicles;
                int gates = keptVehicles.Size() > 0 ? keptVehicles.Size() - 1 : 0;
                if (f.vehicleThresholds.Size() > gates)
                {
                    f.vehicleThresholds.Resize(gates);
                }
            }
        }

        // ---- civVehicles[]: drop unresolvable hulls (no ladder, no
        // thresholds - an empty result simply leaves civilian traffic inert)
        {
            AutoArray<RString> keptCiv;
            for (int i = 0; i < f.civVehicles.Size(); i++)
            {
                bool exists = f.civVehicles[i].GetLength() > 0 && probe.Spawnable(f.civVehicles[i]);
                if (!exists)
                {
                    logSub("civVehicles[]", f.civVehicles[i], "<dropped>");
                    continue;
                }
                keptCiv.Add(f.civVehicles[i]);
            }
            if (keptCiv.Size() != f.civVehicles.Size())
            {
                f.civVehicles = keptCiv;
            }
        }

        // ---- plain keys: units fall back to tier 0 / the side fallback;
        // weapon keys fall back to the (resolved) baseWeapon; mag keys to
        // their weapon sibling (the OFP self-magazine convention).  Resolve
        // baseWeapon first - it anchors the rest.
        RString baseWeapon;
        for (int k = 0; k < f.values.Size(); k++)
        {
            FactionRecord::NamedValue& v = f.values[k];
            if (stricmp(v.key, "baseWeapon") != 0)
            {
                continue;
            }
            if (v.value.GetLength() > 0 && !probe.Exists(kWpn, v.value))
            {
                logSub(v.key, v.value, "");
                v.value = RString();
            }
            baseWeapon = v.value;
        }
        int civResolved = 0;
        RString civSub; // first resolvable civClass value, for sibling substitution
        for (int k = 0; k < f.values.Size(); k++)
        {
            const FactionRecord::NamedValue& v = f.values[k];
            bool isCiv = strnicmp(v.key, "civClass", 8) == 0 && v.key[8] >= '0' && v.key[8] <= '9';
            if (isCiv && v.value.GetLength() > 0 && probe.Spawnable(v.value))
            {
                civResolved++;
                if (civSub.GetLength() == 0)
                {
                    civSub = v.value;
                }
            }
        }
        for (int k = 0; k < f.values.Size(); k++)
        {
            FactionRecord::NamedValue& v = f.values[k];
            if (v.value.GetLength() == 0)
            {
                continue;
            }
            if (IsForceHullKey(v.key))
            {
                if (probe.Spawnable(v.value))
                {
                    continue;
                }
                logSub(v.key, v.value, "");
                v.value = RString(); // the package uses the vehicles[] ladder, or is not offered
            }
            else if (IsUnitClassKey(v.key))
            {
                if (probe.Spawnable(v.value))
                {
                    continue;
                }
                bool isCiv = strnicmp(v.key, "civClass", 8) == 0 && v.key[8] >= '0' && v.key[8] <= '9';
                RString sub = isCiv ? civSub : (f.tiers.Size() > 0 ? f.tiers[0] : RString());
                if (sub.GetLength() == 0)
                {
                    sub = sideFallback;
                }
                logSub(v.key, v.value, sub);
                v.value = sub;
                if (isCiv && sub.GetLength() > 0)
                {
                    civResolved++;
                }
            }
            else if (IsWeaponKey(v.key) && stricmp(v.key, "baseWeapon") != 0)
            {
                if (probe.Exists(kWpn, v.value))
                {
                    continue;
                }
                // a mag key first tries its weapon sibling (lootXMag ->
                // lootXWeapon, baseMagazine -> baseWeapon), then baseWeapon
                RString sub;
                size_t len = strlen(v.key);
                bool isMag = stricmp(v.key, "baseMagazine") == 0 || (len > 3 && stricmp(v.key + len - 3, "Mag") == 0);
                if (isMag)
                {
                    char weaponKey[64];
                    if (stricmp(v.key, "baseMagazine") == 0)
                    {
                        snprintf(weaponKey, sizeof(weaponKey), "baseWeapon");
                    }
                    else
                    {
                        snprintf(weaponKey, sizeof(weaponKey), "%.*sWeapon", (int)(len - 3), (const char*)v.key);
                    }
                    for (int m = 0; m < f.values.Size() && sub.GetLength() == 0; m++)
                    {
                        if (stricmp(f.values[m].key, weaponKey) == 0 && f.values[m].value.GetLength() > 0 &&
                            probe.Exists(kWpn, f.values[m].value))
                        {
                            sub = f.values[m].value;
                        }
                    }
                }
                if (sub.GetLength() == 0)
                {
                    sub = baseWeapon;
                }
                logSub(v.key, v.value, sub);
                v.value = sub;
            }
        }
        // a CIV roster that resolved to nothing soft-disables the ambience
        // layer: civilians.sqs treats civClassCount 0 / "" as "no CIV layer"
        if (civResolved == 0)
        {
            for (int k = 0; k < f.values.Size(); k++)
            {
                if (stricmp(f.values[k].key, "civClassCount") == 0 && f.values[k].value.GetLength() > 0 &&
                    stricmp(f.values[k].value, "0") != 0)
                {
                    LOG_WARN(Core, "ZoneRegistry: faction '{}': no civClass<N> resolved - civClassCount forced to 0",
                             (const char*)f.className);
                    f.values[k].value = "0";
                }
            }
        }
    }
}

// CITY auto-seed from the world's named locations (CfgWorlds >> <world> >>
// Names).  OFP-era Names entries carry only name + a 2D position[] {x,z}
// (see CStaticMap::DrawName) - every entry is a town, so type-less entries
// are accepted; an Arma-style type entry, when present, must be a city-like
// location type.
// the 300 m dedup radius shared by SeedCityZones and CollectTownNames
static constexpr float SeedDedupDistSq = 300.0f * 300.0f;

bool ZoneRegistry::NamesEntryIsTown(const ParamEntry& e, RString& name, Vector3& pos)
{
    if (!e.IsClass())
    {
        return false;
    }
    RString type = e.ReadValue("type", RString());
    if (type.GetLength() > 0 && stricmp(type, "NameCity") != 0 && stricmp(type, "NameCityCapital") != 0 &&
        stricmp(type, "NameVillage") != 0)
    {
        return false; // typed non-town location (rocks, hills, ...)
    }
    const ParamEntry* position = e.FindEntry("position");
    if (!position || !position->IsArray() || position->GetSize() < 2)
    {
        return false;
    }
    float easting = (*position)[0];
    float northing = (*position)[1];
    float elevation = position->GetSize() >= 3 ? (float)(*position)[2] : 0.0f;
    name = e.ReadValue("name", RString(e.GetName()));
    if (name.GetLength() == 0)
    {
        name = e.GetName(); // Names entries often ship name=""
    }
    pos = Vector3(easting, elevation, northing);
    return true;
}

ZoneTuning::SeedCities ZoneRegistry::ReadSeedCitiesMode(const ParamEntry* zonesCfg)
{
    if (!zonesCfg || !zonesCfg->FindEntry("seedCities"))
    {
        return ZoneTuning::SeedCities::Auto;
    }
    return zonesCfg->ReadValue("seedCities", 0.0f) != 0.0f ? ZoneTuning::SeedCities::All : ZoneTuning::SeedCities::Off;
}

bool ZoneRegistry::ReadSeedBases(const ParamEntry* zonesCfg)
{
    if (!zonesCfg)
    {
        return false;
    }
    if (zonesCfg->FindEntry("seedBases"))
    {
        return zonesCfg->ReadValue("seedBases", 0.0f) != 0.0f;
    }
    // auto: on unless the template authors an AIRFIELD or a SEAPORT itself
    // (the same type default LoadZones applies)
    if (const ParamEntry* zones = zonesCfg->FindEntry("Zones"))
    {
        for (int i = 0; i < zones->GetEntryCount(); i++)
        {
            const ParamEntry& e = zones->GetEntry(i);
            if (!e.IsClass())
            {
                continue;
            }
            const RString type = e.ReadValue("type", RString("OUTPOST"));
            if (stricmp(type, "AIRFIELD") == 0 || stricmp(type, "SEAPORT") == 0)
            {
                return false;
            }
        }
    }
    return true;
}

RString ZoneRegistry::PlayRegionInfo(const ZoneTuning::PlayRegion& r)
{
    if (!r.valid)
    {
        return "no playRegion (whole map)";
    }
    char buf[160];
    snprintf(buf, sizeof(buf), "%s [%.0f, %.0f, %.0f, %.0f]",
             r.authored ? "playRegion authored" : "default box for bases only", (double)r.minX, (double)r.minZ,
             (double)r.maxX, (double)r.maxZ);
    return buf;
}

ZoneTuning::PlayRegion ZoneRegistry::ReadPlayRegion(const ParamEntry* zonesCfg, bool warn)
{
    ZoneTuning::PlayRegion r;
    const ParamEntry* e = zonesCfg ? zonesCfg->FindEntry("playRegion") : nullptr;
    // the default when nothing (usable) is authored: the bounding box of the
    // authored zones' positions, padded by DefaultRegionPad on every side; no
    // positioned zone = no region (the whole map)
    auto byDefault = [zonesCfg]() {
        ZoneTuning::PlayRegion d;
        const ParamEntry* zones = zonesCfg ? zonesCfg->FindEntry("Zones") : nullptr;
        for (int i = 0; zones && i < zones->GetEntryCount(); i++)
        {
            const ParamEntry& z = zones->GetEntry(i);
            const ParamEntry* pos = z.IsClass() ? z.FindEntry("position") : nullptr;
            if (!pos || !pos->IsArray() || pos->GetSize() < 2)
            {
                continue;
            }
            const float x = (*pos)[0];
            const float n = (*pos)[1];
            if (!d.valid)
            {
                d.valid = true;
                d.minX = d.maxX = x;
                d.minZ = d.maxZ = n;
                continue;
            }
            d.minX = x < d.minX ? x : d.minX;
            d.maxX = x > d.maxX ? x : d.maxX;
            d.minZ = n < d.minZ ? n : d.minZ;
            d.maxZ = n > d.maxZ ? n : d.maxZ;
        }
        if (d.valid)
        {
            d.minX -= ZoneTuning::DefaultRegionPad;
            d.minZ -= ZoneTuning::DefaultRegionPad;
            d.maxX += ZoneTuning::DefaultRegionPad;
            d.maxZ += ZoneTuning::DefaultRegionPad;
        }
        return d;
    };
    if (!e)
    {
        return byDefault();
    }
    if (!e->IsArray() || e->GetSize() != 4)
    {
        if (warn)
        {
            LOG_WARN(Core, "ZoneRegistry: playRegion[] ignored - it needs 4 numbers {{minX, minZ, maxX, maxZ}}; "
                           "the authored zones' box + {} m stands",
                     (int)ZoneTuning::DefaultRegionPad);
        }
        return byDefault();
    }
    const float minX = (*e)[0];
    const float minZ = (*e)[1];
    const float maxX = (*e)[2];
    const float maxZ = (*e)[3];
    if (!(minX < maxX) || !(minZ < maxZ))
    {
        if (warn)
        {
            LOG_WARN(Core,
                     "ZoneRegistry: playRegion[] = {{{}, {}, {}, {}}} ignored - min must be below max; the authored "
                     "zones' box + {} m stands",
                     (double)minX, (double)minZ, (double)maxX, (double)maxZ, (int)ZoneTuning::DefaultRegionPad);
        }
        return byDefault();
    }
    r.valid = true;
    r.authored = true;
    r.minX = minX;
    r.minZ = minZ;
    r.maxX = maxX;
    r.maxZ = maxZ;
    return r;
}

bool ZoneRegistry::NamesEntryIsSettlement(const ParamEntry& e, ZoneTuning::SeedCities mode,
                                          const SettlementProbe* probe, RString& name, Vector3& pos)
{
    if (mode == ZoneTuning::SeedCities::Off || !NamesEntryIsTown(e, name, pos))
    {
        return false;
    }
    if (mode == ZoneTuning::SeedCities::All || !probe)
    {
        return true; // the legacy override, or nothing to classify against
    }
    return probe->IsSettlement(name, pos);
}

bool LandscapeSettlementProbe::IsSettlement(const char* name, const Vector3& pos) const
{
    if (!GLandscape || !GWorld)
    {
        return true; // nothing loaded to classify against: keep the pre-C3 answer
    }
    // sea level is Y = 0 (Landscape::WaterDepth is a stub that returns 0, so
    // the surface height is the water test; the same rule GuerrillaBase's
    // spot sampler applies, with its margin against the wash)
    if (GLandscape->SurfaceY(pos.X(), pos.Z()) < 0.1f)
    {
        if (log)
        {
            LOG_INFO(Core, "ZoneRegistry: Names entry '{}' not seeded - it is in the water", name);
        }
        else
        {
            LOG_INFO(Core, "ZoneRegistry: seeded town '{}' is not a settlement: it is in the water", name);
        }
        return false;
    }
    int buildings = 0;
    const float radiusSq = kRadius * kRadius;
    for (int i = 0; i < GWorld->NBuildings() && buildings < kMinBuildings; i++)
    {
        Poseidon::Building* b = dyn_cast<Poseidon::Building>(GWorld->GetBuilding(i));
        if (!b)
        {
            continue;
        }
        LODShapeWithShadow* shape = b->GetShape();
        if (!shape || shape->BoundingSphere() <= kMinBuildingRadius)
        {
            continue;
        }
        if (Dist2DSq(b->Position().X(), b->Position().Z(), pos.X(), pos.Z()) <= radiusSq)
        {
            buildings++;
        }
    }
    if (buildings < kMinBuildings)
    {
        if (log)
        {
            LOG_INFO(Core, "ZoneRegistry: Names entry '{}' not seeded - {} building(s) within {} m, a town needs {}",
                     name, buildings, (int)kRadius, kMinBuildings);
        }
        else
        {
            LOG_INFO(Core,
                     "ZoneRegistry: seeded town '{}' is not a settlement: {} building(s) within {} m, a town needs {}",
                     name, buildings, (int)kRadius, kMinBuildings);
        }
        return false;
    }
    return true;
}

void ZoneRegistry::SeedCityZones(const ParamEntry& namesCfg, const SettlementProbe* settlement)
{
    int seeded = 0;
    for (int i = 0; i < namesCfg.GetEntryCount(); i++)
    {
        RString name;
        Vector3 pos;
        // an authored play region first (issue #76): a town off the played
        // part of the map is not even put to the settlement probe; the
        // default box bounds bases only
        if (!NamesEntryIsTown(namesCfg.GetEntry(i), name, pos) || !_tuning.playRegion.ContainsTown(pos.X(), pos.Z()))
        {
            continue;
        }
        if (!NamesEntryIsSettlement(namesCfg.GetEntry(i), _tuning.seedCities, settlement, name, pos))
        {
            continue;
        }
        // dedup: a location on top of a configured (or already seeded) zone
        // stays that zone's business; a name clash would break the name-keyed
        // savegame matching
        bool skip = FindZoneIndex(name) >= 0;
        for (int j = 0; j < _zones.Size() && !skip; j++)
        {
            skip = Dist2DSq(pos.X(), pos.Z(), _zones[j].pos.X(), _zones[j].pos.Z()) < SeedDedupDistSq;
        }
        if (skip)
        {
            continue;
        }
        if (_zones.Size() >= MaxZones)
        {
            LOG_WARN(Core, "ZoneRegistry: zone cap ({}) reached seeding cities - remaining Names entries skipped",
                     MaxZones);
            return;
        }

        ZoneRecord z;
        z.name = name;
        z.type = "CITY";
        z.ownerConfig = "NEUTRAL";
        z.owner = "NEUTRAL";
        z.support = _tuning.seedCitySupport;
        // occupier-administered from the start: the town defenders (B2)
        z.garrison = (float)_tuning.cityGarrison;
        z.garrisonMax = z.garrison;
        z.seeded = true;
        char marker[32];
        snprintf(marker, sizeof(marker), "gmZoneCity_%d", seeded);
        z.marker = marker;
        z.pos = pos;
        _zones.Add(z);
        seeded++;
    }
}

// ---------------------------------------------------------------------------
// AIRFIELD / SEAPORT seed (issue #76)
// ---------------------------------------------------------------------------

float LandscapeBaseProbe::SurfaceHeight::Height(float x, float z) const
{
    // sea level is Y = 0 (Landscape::WaterDepth is a stub)
    return GLandscape ? GLandscape->SurfaceY(x, z) : 0.0f;
}

bool LandscapeBaseProbe::Gather(BaseDetectInputs& in) const
{
    if (!GLandscape || !GWorld)
    {
        return false; // headless: nothing to detect on
    }
    in.worldClass = Glob.header.worldname;
    if (const ParamEntry* worlds = Pars.FindEntry("CfgWorlds"))
    {
        if (const ParamEntry* world = worlds->FindEntry(Glob.header.worldname))
        {
            in.worldDisplay = world->ReadValue("description", RString());
            ReadIlsEntries(*world, in.ils);
        }
    }
    in.height = &height;
    const int range = GLandscape->GetLandRange();
    in.worldSize = (float)range * GLandscape->GetLandGrid();
    // every object the detector may weigh: a harbour / military model, or a
    // house-sized building (the water-edge evidence)
    for (int x = 0; x < range; x++)
    {
        for (int z = 0; z < range; z++)
        {
            const ObjectList& list = GLandscape->GetObjects(z, x);
            for (int i = 0; i < list.Size(); i++)
            {
                Object* obj = list[i];
                if (!obj)
                {
                    continue;
                }
                LODShapeWithShadow* shape = obj->GetShape();
                if (!shape)
                {
                    continue;
                }
                const char* model = shape->Name();
                const BaseModelClass cls = ClassifyBaseModel(model ? model : "");
                const float radius = shape->BoundingSphere();
                if (cls.harbour <= 0 && cls.military <= 0 &&
                    !(radius > LandscapeSettlementProbe::kMinBuildingRadius && dyn_cast<Poseidon::Building>(obj)))
                {
                    continue;
                }
                DetectObject o;
                o.x = obj->Position().X();
                o.z = obj->Position().Z();
                o.model = model ? model : "";
                o.radius = radius;
                in.objects.push_back(o);
            }
        }
    }
    return true;
}

void ZoneRegistry::SeedBaseZones(const ParamEntry* namesCfg, const BaseWorldProbe& probe)
{
    const auto start = std::chrono::steady_clock::now();
    BaseDetectInputs in;
    if (!probe.Gather(in) || !in.height)
    {
        return; // no world loaded: no detection, gmDetectedBases stays []
    }
    // the registry's half of the inputs: the Names towns (they name the
    // harbours), the authored zones (every zone loaded so far: the seed runs
    // before SeedCityZones) and the play region
    if (namesCfg)
    {
        for (int i = 0; i < namesCfg->GetEntryCount(); i++)
        {
            RString name;
            Vector3 pos;
            if (NamesEntryIsTown(namesCfg->GetEntry(i), name, pos))
            {
                DetectPlace p;
                p.name = name;
                p.x = pos.X();
                p.z = pos.Z();
                in.towns.push_back(p);
            }
        }
    }
    for (int i = 0; i < _zones.Size(); i++)
    {
        DetectAuthoredZone a;
        a.name = _zones[i].name;
        a.type = _zones[i].type;
        a.x = _zones[i].pos.X();
        a.z = _zones[i].pos.Z();
        in.authored.push_back(a);
    }
    if (_tuning.playRegion.valid)
    {
        in.hasRegion = true;
        in.regionMinX = _tuning.playRegion.minX;
        in.regionMinZ = _tuning.playRegion.minZ;
        in.regionMaxX = _tuning.playRegion.maxX;
        in.regionMaxZ = _tuning.playRegion.maxZ;
    }
    BaseDetectOptions opt;
    // plan 13 yields are not implemented: a base pays like an OUTPOST
    opt.income = (int)_tuning.defaultIncome;
    // the cover distance for a non-military authored zone is its presence
    // circle, and the spawn square is a third of it (BaseDetect.hpp)
    opt.coverAnyDist = _tuning.zoneArea;
    opt.spawnHalfSize = _tuning.zoneArea / 6.0f;
    BaseDetectResult result;
    DetectBases(in, opt, result);
    _baseDetectionRan = true;
    for (const BaseCandidate& c : result.candidates)
    {
        if (stricmp(c.type, "AIRFIELD") == 0 || stricmp(c.type, "SEAPORT") == 0)
        {
            _detectedBases.push_back(c);
        }
        else if (stricmp(c.type, "OUTPOST") == 0)
        {
            // never seeded here: the generated bases prefer them as sites
            // (OCCUPIER-FORCES.md 5.7, the owner's 2026-10-16 reversal of #76)
            _detectedOutposts.push_back(c);
        }
    }
    for (const std::string& note : result.notes)
    {
        LOG_INFO(Core, "ZoneRegistry: base detection: {}", note);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    LOG_INFO(Core, "ZoneRegistry: base detection on '{}': {} object(s), {} ILS entr{}, {} AIRFIELD/SEAPORT candidate(s) in "
                   "{:.1f} ms; seedBases {}; {}",
             (const char*)in.worldClass, (int)in.objects.size(), (int)in.ils.size(), in.ils.size() == 1 ? "y" : "ies",
             (int)_detectedBases.size(), ms, _tuning.seedBases ? "on" : "off",
             (const char*)PlayRegionInfo(_tuning.playRegion));

    for (int i = 0; i < (int)_detectedBases.size(); i++)
    {
        const BaseCandidate& c = _detectedBases[i];
        if (c.status != BaseStatus::Seed)
        {
            LOG_INFO(Core, "ZoneRegistry: detected {} '{}' at [{:.0f}, {:.0f}] not seeded ({}{}{})", (const char*)c.type,
                     (const char*)c.name, (double)c.x, (double)c.z, BaseStatusName(c.status),
                     c.coveredBy.GetLength() > 0 ? " by " : "", (const char*)c.coveredBy);
            continue;
        }
        if (!_tuning.seedBases)
        {
            continue;
        }
        // authored zones and earlier seeds keep their names (the save key)
        if (FindZoneIndex(c.name) >= 0)
        {
            LOG_INFO(Core, "ZoneRegistry: detected {} '{}' not seeded - a zone of that name exists",
                     (const char*)c.type, (const char*)c.name);
            continue;
        }
        if (_zones.Size() >= MaxZones)
        {
            LOG_WARN(Core, "ZoneRegistry: zone cap ({}) reached seeding bases - remaining candidates skipped", MaxZones);
            break;
        }
        ZoneRecord z;
        z.name = c.name;
        z.type = c.type;
        // an occupier base, resolved like an authored OCCUPIER zone (the token
        // is kept for re-resolution on a save load)
        z.ownerConfig = "OCCUPIER";
        z.owner = ResolveOwnerToken(z.ownerConfig);
        z.garrison = c.garrison > 0 ? (float)c.garrison : 0.0f;
        z.garrisonMax = z.garrison;
        z.income = (float)c.income;
        z.seeded = true;
        char marker[32];
        snprintf(marker, sizeof(marker), "gmZoneBase_%d", (int)_seededBases.size());
        z.marker = marker;
        z.pos = Vector3(c.x, c.y, c.z);
        _zones.Add(z);
        _seededBases.push_back(i);
        LOG_INFO(Core, "ZoneRegistry: seeded {} '{}' at [{:.0f}, {:.0f}] (garrison {}, confidence {:.2f})",
                 (const char*)c.type, (const char*)c.name, (double)c.x, (double)c.z, c.garrison,
                 (double)c.confidence);
    }
}

void ZoneRegistry::CollectTownNames(const ParamEntry* zonesCfg, const ParamEntry* namesCfg, AutoArray<RString>& out)
{
    out.Clear();
    // every authored zone counts for the dedup (a Names town on top of an
    // authored OUTPOST is skipped by SeedCityZones too); only CITY ones are
    // towns the player can start in
    AutoArray<RString> zoneNames;
    AutoArray<Vector3> zonePos;
    // menu time: no landscape is loaded, so the classifier cannot run here.
    // Auto lists every town-typed / type-less entry (the mission may seed
    // fewer; a START TOWN pick that becomes no zone falls back to the camp,
    // GuerrillaBase); Off lists none; All lists them all.
    ZoneTuning::SeedCities mode = ReadSeedCitiesMode(zonesCfg);
    bool seedCities = mode != ZoneTuning::SeedCities::Off;
    // the same town bound SeedCityZones honours (issue #76: an authored
    // region only); the mission load warns about a malformed one, the menu
    // stays quiet
    const ZoneTuning::PlayRegion region = ReadPlayRegion(zonesCfg, false);
    if (zonesCfg)
    {
        if (const ParamEntry* zones = zonesCfg->FindEntry("Zones"))
        {
            for (int i = 0; i < zones->GetEntryCount(); i++)
            {
                const ParamEntry& e = zones->GetEntry(i);
                if (!e.IsClass())
                {
                    continue;
                }
                RString name = e.ReadValue("name", RString(e.GetName()));
                RString type = e.ReadValue("type", RString("OUTPOST"));
                Vector3 pos = VZero;
                const ParamEntry* position = e.FindEntry("position");
                if (position && position->IsArray() && position->GetSize() >= 2)
                {
                    pos = Vector3((float)(*position)[0], 0.0f, (float)(*position)[1]);
                }
                zoneNames.Add(name);
                zonePos.Add(pos);
                if (stricmp(type, "CITY") == 0)
                {
                    out.Add(name);
                }
            }
        }
    }
    if (!seedCities || !namesCfg)
    {
        return;
    }
    for (int i = 0; i < namesCfg->GetEntryCount(); i++)
    {
        RString name;
        Vector3 pos;
        if (!NamesEntryIsTown(namesCfg->GetEntry(i), name, pos) || !region.ContainsTown(pos.X(), pos.Z()))
        {
            continue;
        }
        bool skip = false;
        for (int j = 0; j < zoneNames.Size() && !skip; j++)
        {
            skip = stricmp(zoneNames[j], name) == 0 ||
                   Dist2DSq(pos.X(), pos.Z(), zonePos[j].X(), zonePos[j].Z()) < SeedDedupDistSq;
        }
        if (skip)
        {
            continue;
        }
        if (zoneNames.Size() >= MaxZones)
        {
            return; // SeedCityZones stops here too
        }
        zoneNames.Add(name);
        zonePos.Add(pos);
        out.Add(name);
    }
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

const ZoneRecord* ZoneRegistry::GetZone(int index) const
{
    if (index < 0 || index >= _zones.Size())
    {
        return nullptr;
    }
    return &_zones[index];
}

ZoneRecord* ZoneRegistry::GetZoneMutable(int index)
{
    if (index < 0 || index >= _zones.Size())
    {
        return nullptr;
    }
    return &_zones[index];
}

int ZoneRegistry::FindZoneIndex(const char* name) const
{
    if (!name)
    {
        return -1;
    }
    for (int i = 0; i < _zones.Size(); i++)
    {
        if (stricmp(_zones[i].name, name) == 0)
        {
            return i;
        }
    }
    return -1;
}

void ZoneRegistry::HeatRaise(int index, float amount)
{
    ZoneRecord* z = GetZoneMutable(index);
    if (!z)
    {
        return;
    }
    z->heat += amount;
    if (z->heat > 100)
    {
        z->heat = 100;
    }
}

int ZoneRegistry::ApplyStrike(int index, Vector3Par pos, float now, AutoArray<ZoneEventRecord>& fired)
{
    ZoneRecord* struck = GetZoneMutable(index);
    // the ring is measured from the struck town (7.3: "every town within
    // 2 km"), from the strike point when no town was struck
    Vector3 centre = pos;
    if (struck && ((centre.X() == 0 && centre.Z() == 0) || stricmp(struck->type, "CITY") == 0))
    {
        centre = struck->pos;
    }
    if (!struck && centre.X() == 0 && centre.Z() == 0)
    {
        return 0; // nowhere to strike
    }
    auto cut = [](float v, float amount) {
        v -= amount;
        return v < 0 ? 0.0f : v;
    };
    if (struck && stricmp(struck->type, "CITY") == 0)
    {
        struck->support = cut(struck->support, StrikeCut);
        struck->standing = cut(struck->standing, StrikeCut);
        struck->heat += StrikeHeat;
        if (struck->heat > 100)
        {
            struck->heat = 100;
        }
        struck->struckUntil = now + StrikeStampSeconds;
        ZoneEventRecord ev;
        ev.type = ZETownStruck;
        ev.zoneIndex = index;
        fired.Add(ev);
    }
    int ring = 0;
    const float r2 = StrikeRingRadius * StrikeRingRadius;
    for (int i = 0; i < _zones.Size(); i++)
    {
        if (i == index)
        {
            continue;
        }
        ZoneRecord& z = _zones[i];
        if (stricmp(z.type, "CITY") != 0)
        {
            continue;
        }
        const float dx = z.pos.X() - centre.X();
        const float dz = z.pos.Z() - centre.Z();
        if (dx * dx + dz * dz > r2)
        {
            continue;
        }
        // fear spreads; no panic, no stamp (7.3)
        z.support = cut(z.support, StrikeRingCut);
        z.standing = cut(z.standing, StrikeRingCut);
        ring++;
    }
    return ring;
}

bool ZoneRegistry::IsStruck(int index, float now) const
{
    const ZoneRecord* z = GetZone(index);
    return z && stricmp(z->type, "CITY") == 0 && z->struckUntil > 0 && now < z->struckUntil;
}

void ZoneRegistry::HeatDecay(int index, float amount)
{
    ZoneRecord* z = GetZoneMutable(index);
    if (!z)
    {
        return;
    }
    z->heat -= amount;
    if (z->heat < 0)
    {
        z->heat = 0;
    }
}

// ---------------------------------------------------------------------------
// town defenders and the town retake (issue #79 B2 + scope addition)
// ---------------------------------------------------------------------------
//
// THE TOWN MODEL.  Ownership tokens keep their meaning: a CITY is NEUTRAL
// (or occupier-owned when a template authors it so) until it rises, and the
// resistance side once it has.  What changed is that every CITY the
// resistance does not hold is occupier-ADMINISTERED and carries a standing
// occupier garrison on its zone record (garrison, refill ceiling
// garrisonMax), sized by cityGarrison or a per-zone garrison override.  The
// production GarrisonCache materializes it inside cacheRadius, writes
// survivors back on leaving, accounts casualties and saves it, exactly as
// for a military post (IsGarrisonable).  Support then follows the gate in
// EvaluateTick:
//   * administered town: resistance presence raises support only while the
//     town has NO defenders - no occupier unit inside zoneArea, no stored
//     reserve, and no live body of its own garrison anywhere (garrisonLive).
//     A remote town with a stored reserve and a resistance squad is
//     therefore a frozen standoff (the off-screen contract's D1).  Once the
//     garrison is wiped, support rises +supportRate per tick and the town
//     flips at supportFlip with fighters present.
//   * resistance-held town (townRetake): the mirror image.  Living occupier
//     units inside zoneArea with no resistance presence drain supportRate
//     per tick; below townRevertSupport (default 30, under the flip line
//     supportFlip 60: hysteresis) the town reverts to administration and its
//     garrison is refilled (RevertTown).  Resistance presence with no
//     occupier presence consolidates it, +supportRate per tick up to 100.
//     Both present: frozen.  This runs off-screen too while occupier units
//     stand in a remote held town (they are live entities, so the abstract
//     tick only reads their presence; with resistance also present it is a
//     standoff).
// cityGarrison = 0 restores the legacy free towns; townRetake = 0 the
// permanent, inert liberated towns.
bool ZoneRegistry::IsAdministeredTown(const ZoneRecord& z) const
{
    return stricmp(z.type, "CITY") == 0 && (stricmp(z.owner, "NEUTRAL") == 0 || stricmp(z.owner, _occupierSide) == 0);
}

bool ZoneRegistry::IsGarrisonable(const ZoneRecord& z) const
{
    bool post = stricmp(z.type, "CITY") != 0 && stricmp(z.owner, _occupierSide) == 0;
    bool town = IsAdministeredTown(z) && !z.garrisonExempt;
    if (!post && !town)
    {
        return false;
    }
    // the occupier must field spawn tiers (the data-driven spawning.sqs
    // owner == "EAST" rule); NEUTRAL has no roster, the occupier garrisons it
    return FactionTierClass(_occupierSide, 1.0f).GetLength() > 0;
}

bool ZoneRegistry::RevertTown(int index, AutoArray<ZoneEventRecord>& fired, int settled)
{
    ZoneRecord* z = GetZoneMutable(index);
    if (!z || stricmp(z->type, "CITY") != 0 || stricmp(z->owner, _resistanceSide) != 0)
    {
        return false;
    }
    if (CampaignEnd::Instance().Won() || CampaignEnd::Instance().Lost())
    {
        return false; // OCCUPIER-FORCES.md 7.4: once the win (or lose) latches nothing reverts
    }
    // back to the authored administration; a town authored as the
    // resistance's own falls to plain NEUTRAL administration
    RString owner = ResolveOwnerToken(z->ownerConfig);
    if (stricmp(owner, _resistanceSide) == 0)
    {
        owner = RString("NEUTRAL");
    }
    z->owner = owner;
    // the refill: whole bodies up to garrisonMax (U3), counting what the
    // record already carries (reserve and pending), never overwriting it.
    // Inside the player's deposit bubble it is a PENDING deposit (S5): the
    // garrison appears when its spawn points are hidden or he leaves, not
    // beside him.  No origin: with no pool (phase 1) it comes from nothing.
    z->garrison = floorf(z->garrison);
    int room = 0;
    if (!z->garrisonExempt)
    {
        const float missing = floorf(z->garrisonMax) - z->garrison - (float)z->pending;
        room = missing > 0 ? (int)missing : 0;
    }
    // occupier forces (5.4): the holding force's bodies are the new garrison
    // first; what does not fit goes to the pool
    const int settle = settled > 0 ? (settled < room ? settled : room) : 0;
    if (settled > settle)
    {
        OccupierForces::Instance().Refund(settled - settle, "surplus");
    }
    // the rest of the room is a pool-funded deposit (5.3): with the pool
    // inactive it passes through (from nothing, as before); SPENT grants
    // nothing and the town is left hollow
    const int refill = room > settle ? OccupierForces::Instance().Deposit(room - settle, "revert") : 0;
    const bool pending = AddReserveNow(index, settle + refill, -1);
    z->revertRefill = refill;
    z->liveOccupiers = 0;
    z->capture = 0;
    z->recoverClock = 0;
    z->contestedLastTick = false;
    z->supportReadyNotified = z->support >= _tuning.supportFlip;
    z->lostCount++;
    LOG_INFO(Core,
             "Guerrilla: town {} retaken by the occupier (support {}, garrison refill {}{}{}; reserve {}, pending {})",
             (const char*)z->name, z->support, settle + refill, pending ? " pending" : "",
             settle > 0 ? " (the holding force settled)" : "", z->garrison, z->pending);
    ZoneEventRecord ev;
    ev.type = ZETownLost;
    ev.zoneIndex = index;
    fired.Add(ev);
    return true;
}

bool ZoneRegistry::AddReserveNow(int zone, int bodies, int originZone)
{
    if (bodies < 1 || !GetZone(zone))
    {
        return false;
    }
    float px = _tickPlayerX;
    float pz = _tickPlayerZ;
    bool valid = _tickPlayerValid;
    if (!_tickSeen)
    {
        // no tick since the load: the player where he stands now
        bool known = false;
        if (this == &Instance() && GWorld)
        {
            Person* player = GWorld->GetRealPlayer();
            if (player)
            {
                known = true;
                valid = !player->IsDammageDestroyed();
                px = player->Position().X();
                pz = player->Position().Z();
            }
        }
        if (!known)
        {
            // nobody to ask: pending, never a body beside an unknown player
            GarrisonCache::Deposit(*this, zone, bodies, originZone);
            return true;
        }
    }
    return GarrisonCache::AddReserve(*this, zone, bodies, originZone, valid, px, pz);
}

bool ZoneRegistry::IsHeldBase(const ZoneRecord& z) const
{
    return CampaignEnd::IsMilitaryType(z.type) && stricmp(z.owner, _resistanceSide) == 0;
}

bool ZoneRegistry::RevertBase(int index, AutoArray<ZoneEventRecord>& fired, int settled)
{
    ZoneRecord* z = GetZoneMutable(index);
    if (!z || !IsHeldBase(*z))
    {
        return false;
    }
    if (CampaignEnd::Instance().Won() || CampaignEnd::Instance().Lost())
    {
        return false; // 7.4: once the win (or lose) latches nothing reverts
    }
    // back to the authored owner; a base authored as the resistance's own
    // (or as nobody's) goes to the occupier that took it
    RString owner = ResolveOwnerToken(z->ownerConfig);
    if (stricmp(owner, _resistanceSide) == 0 || stricmp(owner, "NEUTRAL") == 0 || owner.GetLength() == 0)
    {
        owner = _occupierSide;
    }
    z->owner = owner;
    // 5.4: the capturing record's holding bodies are the new garrison first
    // (up to garrisonMax, the surplus to the pool); the rest of the room is
    // a pool-funded deposit, a pending one inside the player's deposit
    // bubble (S5).  A live squad standing there is adopted by CounterAttack
    // and comes off the pool-funded part (revertRefill, U2).
    z->garrison = floorf(z->garrison > 0 ? z->garrison : 0);
    const float missing = floorf(z->garrisonMax) - z->garrison - (float)z->pending;
    const int room = missing > 0 ? (int)missing : 0;
    const int settle = settled > 0 ? (settled < room ? settled : room) : 0;
    if (settled > settle)
    {
        OccupierForces::Instance().Refund(settled - settle, "surplus");
    }
    const int refill = room > settle ? OccupierForces::Instance().Deposit(room - settle, "base retaken") : 0;
    const bool pending = AddReserveNow(index, settle + refill, -1);
    z->revertRefill = refill;
    // the income tap closes with the base (economy.sqs pays only while held)
    z->income = 0;
    z->liveOccupiers = 0;
    z->capture = 0;
    z->occCapture = 0;
    z->recoverClock = 0;
    z->contestedLastTick = false;
    z->lostCount++;
    LOG_INFO(Core, "Guerrilla: base {} retaken by the occupier (garrison {}{}{}; reserve {}, pending {})",
             (const char*)z->name, settle + refill, pending ? " pending" : "",
             settle > 0 ? " (the holding force settled)" : "", z->garrison, z->pending);
    ZoneEventRecord ev;
    ev.type = ZEBaseLost;
    ev.zoneIndex = index;
    fired.Add(ev);
    return true;
}

int ZoneRegistry::ProbeSeededSettlements(const SettlementProbe& probe)
{
    int probed = 0;
    for (int i = 0; i < _zones.Size(); i++)
    {
        ZoneRecord& z = _zones[i];
        if (!z.seeded || z.settlement != 0 || stricmp(z.type, "CITY") != 0)
        {
            continue;
        }
        z.settlement = probe.IsSettlement(z.name, z.pos) ? 1 : -1;
        probed++;
    }
    return probed;
}

void ZoneRegistry::ExemptTownGarrison(int index)
{
    ZoneRecord* z = GetZoneMutable(index);
    if (!z || stricmp(z->type, "CITY") != 0)
    {
        return;
    }
    z->garrisonExempt = true;
    z->garrison = 0;
    z->pending = 0;
    z->pendingOrigin = -1;
    z->recoverClock = 0;
}

int ZoneRegistry::LiberatedTownCount() const
{
    int count = 0;
    for (int i = 0; i < _zones.Size(); i++)
    {
        if (stricmp(_zones[i].type, "CITY") == 0 && stricmp(_zones[i].owner, _resistanceSide) == 0)
        {
            count++;
        }
    }
    return count;
}

bool ZoneRegistry::IsCivilianOutfitClass(const char* className) const
{
    if (!className || !*className)
    {
        return false;
    }
    const FactionRecord* f = FindFactionForSide(_resistanceSide);
    if (!f)
    {
        return false;
    }
    static const char* const kCivKeys[] = {"playerClassCiv",       "companionClassCiv", "recruitFighterCiv",
                                           "recruitSpecialistCiv", "holdClassCiv",      nullptr};
    for (int k = 0; kCivKeys[k]; k++)
    {
        for (int v = 0; v < f->values.Size(); v++)
        {
            if (stricmp(f->values[v].key, kCivKeys[k]) == 0 && stricmp(f->values[v].value, className) == 0)
            {
                return true;
            }
        }
    }
    for (int i = 0; i < f->civTiers.Size(); i++)
    {
        if (stricmp(f->civTiers[i], className) == 0)
        {
            return true;
        }
    }
    return false;
}

bool PlayerHoldsPresence(const PlayerPresenceInput& in)
{
    // D23: not undercover, or a uniform, holds whatever the weapon does; D11:
    // a civilian outfit holds only exposed, armed, or with the weapon seen
    if (!in.undercover || in.warriorOutfit)
    {
        return true;
    }
    return in.exposed || in.weaponInHands || in.weaponSeen;
}

bool PlayerCapturesPresence(const PlayerPresenceInput& in)
{
    // issue #86: exposed or a weapon in hands; the outfit alone never counts
    if (!in.undercover)
    {
        return true;
    }
    return in.exposed || in.weaponInHands;
}

const FactionRecord* ZoneRegistry::FindFaction(const char* sideOrClass) const
{
    if (!sideOrClass)
    {
        return nullptr;
    }
    // CLASS NAME first, then side (issue #54: the order was the other way
    // round, which was safe only while the faction table was per-island).
    // Now that a global faction library merges into every island's table, a
    // template whose defaultOccupier is the SIDE STRING "EAST" would match
    // whichever EAST-side faction was declared first across the whole merged
    // table - with @LoBo mounted that is EgyptFrontier, not the class
    // literally named EAST, so Guerrilla.Abel silently fielded an Egyptian
    // frontier roster. A name that IS a class is never ambiguous, so it wins;
    // the side rung still resolves a pure side string (and the vanilla
    // classes are named after their sides, so nothing else moves).
    for (int i = 0; i < _factions.Size(); i++)
    {
        if (stricmp(_factions[i].className, sideOrClass) == 0)
        {
            return &_factions[i];
        }
    }
    for (int i = 0; i < _factions.Size(); i++)
    {
        if (stricmp(_factions[i].side, sideOrClass) == 0)
        {
            return &_factions[i];
        }
    }
    return nullptr;
}

const FactionRecord* ZoneRegistry::FindFactionByClass(const char* className) const
{
    if (!className || !*className)
    {
        return nullptr;
    }
    for (int i = 0; i < _factions.Size(); i++)
    {
        if (stricmp(_factions[i].className, className) == 0)
        {
            return &_factions[i];
        }
    }
    return nullptr;
}

FactionRecord* ZoneRegistry::FindFactionByClassMutable(const char* className)
{
    return const_cast<FactionRecord*>(FindFactionByClass(className));
}

const FactionRecord* ZoneRegistry::FindFactionForSide(const char* side) const
{
    if (side)
    {
        if (_occupierFaction.GetLength() > 0 && stricmp(side, _occupierSide) == 0)
        {
            if (const FactionRecord* f = FindFactionByClass(_occupierFaction))
            {
                return f;
            }
        }
        if (_resistanceFaction.GetLength() > 0 && stricmp(side, _resistanceSide) == 0)
        {
            if (const FactionRecord* f = FindFactionByClass(_resistanceFaction))
            {
                return f;
            }
        }
    }
    return FindFaction(side);
}

int ZoneRegistry::TierIndex(const FactionRecord& f, float warLevel)
{
    int tier = 0;
    for (int i = 0; i < f.tierThresholds.Size(); i++)
    {
        if (warLevel >= f.tierThresholds[i])
        {
            tier++;
        }
    }
    if (tier >= f.tiers.Size())
    {
        tier = f.tiers.Size() - 1;
    }
    return tier;
}

RString ZoneRegistry::FactionTierClass(const char* side, float warLevel) const
{
    const FactionRecord* f = FindFactionForSide(side);
    if (!f || f->tiers.Size() == 0)
    {
        return RString();
    }
    return f->tiers[TierIndex(*f, warLevel)];
}

RString ZoneRegistry::FactionCivTierClass(const char* side, float warLevel) const
{
    const FactionRecord* f = FindFactionForSide(side);
    if (!f || f->civTiers.Size() == 0)
    {
        return RString();
    }
    // the same threshold walk as TierIndex, clamped to the CIV ladder's own
    // length (civTier[] may author fewer rungs than tiers[])
    int tier = 0;
    for (int i = 0; i < f->tierThresholds.Size(); i++)
    {
        if (warLevel >= f->tierThresholds[i])
        {
            tier++;
        }
    }
    if (tier >= f->civTiers.Size())
    {
        tier = f->civTiers.Size() - 1;
    }
    return f->civTiers[tier];
}

void ZoneRegistry::FactionSquad(const char* side, float warLevel, int count, AutoArray<RString>& out) const
{
    out.Clear();
    const FactionRecord* f = FindFactionForSide(side);
    if (!f || f->tiers.Size() == 0 || count <= 0)
    {
        return;
    }
    int tier = TierIndex(*f, warLevel);
    const RString& rifleman = f->tiers[tier];
    // a tier fields a role only when its slot is authored non-empty; every
    // absent role becomes a rifleman ("only as makes realistic sense" - the
    // template never invents a specialist the faction does not have)
    auto role = [tier, &rifleman](const AutoArray<RString>& arr) -> const RString&
    { return (tier < arr.Size() && arr[tier].GetLength() > 0) ? arr[tier] : rifleman; };

    // deterministic military template (no RNG: same inputs, same squad -
    // save/load and test friendly).  Gates by squad size:
    //   MG     1 from 3 men, 2 from 9
    //   AT     1 from 5 men, 2 from 11
    //   medic  1 from 6 men
    //   sniper 1 from 10 men, only when the tier authors one
    int mg = count >= 3 ? (count >= 9 ? 2 : 1) : 0;
    int at = count >= 5 ? (count >= 11 ? 2 : 1) : 0;
    int medic = count >= 6 ? 1 : 0;
    bool tierHasSniper = tier < f->tiersSniper.Size() && f->tiersSniper[tier].GetLength() > 0;
    int sniper = (count >= 10 && tierHasSniper) ? 1 : 0;

    // slot 0 is the leader slot (spawned as a rifleman here; garrison/QRF
    // callers substitute the faction officer); specials interleave with
    // riflemen so partial groups still come out mixed
    AutoArray<RString> specials;
    if (mg >= 1)
    {
        specials.Add(role(f->tiersMG));
    }
    if (at >= 1)
    {
        specials.Add(role(f->tiersAT));
    }
    if (medic >= 1)
    {
        specials.Add(role(f->tiersMedic));
    }
    if (mg >= 2)
    {
        specials.Add(role(f->tiersMG));
    }
    if (at >= 2)
    {
        specials.Add(role(f->tiersAT));
    }
    if (sniper >= 1)
    {
        specials.Add(role(f->tiersSniper));
    }

    out.Add(rifleman); // leader slot
    int nextSpecial = 0;
    while (out.Size() < count)
    {
        if (nextSpecial < specials.Size())
        {
            out.Add(specials[nextSpecial]);
            nextSpecial++;
            // breathing room between specialists, but only from slots the
            // remaining specialists do not need (11 men field 6 specials, one
            // slot short of spacing them all)
            int specialsLeft = specials.Size() - nextSpecial;
            if (specialsLeft > 0 && count - out.Size() > specialsLeft)
            {
                out.Add(rifleman);
            }
        }
        else
        {
            out.Add(rifleman);
        }
    }
}

RString ZoneRegistry::FactionVehicle(const char* side, float warLevel) const
{
    const FactionRecord* f = FindFactionForSide(side);
    if (!f || f->vehicles.Size() == 0)
    {
        return RString();
    }
    int index = 0;
    if (f->vehicleThresholds.Size() > 0)
    {
        // vehicleThresholds[] mirrors tierThresholds[]: ascending war levels,
        // vehicle i+1 unlocks at thresholds[i]
        for (int i = 0; i < f->vehicleThresholds.Size(); i++)
        {
            if (warLevel >= f->vehicleThresholds[i])
            {
                index++;
            }
        }
    }
    else
    {
        // legacy scalar key: a two-step ladder (vehicles[] past index 1 is
        // unreachable without vehicleThresholds[])
        index = warLevel >= f->vehicleThreshold ? 1 : 0;
    }
    if (index >= f->vehicles.Size())
    {
        index = f->vehicles.Size() - 1;
    }
    return f->vehicles[index];
}

void ZoneRegistry::FactionCivVehicles(const char* side, AutoArray<RString>& out) const
{
    out.Clear();
    const FactionRecord* f = FindFactionForSide(side);
    if (!f)
    {
        return;
    }
    for (int i = 0; i < f->civVehicles.Size(); i++)
    {
        out.Add(f->civVehicles[i]);
    }
}

RString ZoneRegistry::FactionValue(const char* side, const char* key) const
{
    const FactionRecord* f = FindFactionForSide(side);
    if (!f || !key)
    {
        return RString();
    }
    for (int i = 0; i < f->values.Size(); i++)
    {
        if (stricmp(f->values[i].key, key) == 0)
        {
            return f->values[i].value;
        }
    }
    return RString();
}

// ---------------------------------------------------------------------------
// events
// ---------------------------------------------------------------------------

void ZoneRegistry::SetEventHandler(ZoneEventType type, RString handler)
{
    if (type < 0 || type >= NZoneEventTypes)
    {
        return;
    }
    _handlers[type] = handler;
}

RString ZoneRegistry::GetEventHandler(ZoneEventType type) const
{
    if (type < 0 || type >= NZoneEventTypes)
    {
        return RString();
    }
    return _handlers[type];
}

int ZoneRegistry::EventTypeFromName(const char* name)
{
    if (!name)
    {
        return -1;
    }
    if (stricmp(name, "captured") == 0)
    {
        return ZECaptured;
    }
    if (stricmp(name, "supportThreshold") == 0)
    {
        return ZESupportThreshold;
    }
    if (stricmp(name, "revealed") == 0)
    {
        return ZERevealed;
    }
    if (stricmp(name, "campaignLoaded") == 0)
    {
        return ZECampaignLoaded;
    }
    if (stricmp(name, "captureStarted") == 0)
    {
        return ZECaptureStarted;
    }
    if (stricmp(name, "contested") == 0)
    {
        return ZEContested;
    }
    if (stricmp(name, "captureLost") == 0)
    {
        return ZECaptureLost;
    }
    if (stricmp(name, "townLost") == 0)
    {
        return ZETownLost;
    }
    if (stricmp(name, "counterAttack") == 0)
    {
        return ZECounterAttack;
    }
    if (stricmp(name, "counterRepelled") == 0)
    {
        return ZECounterRepelled;
    }
    if (stricmp(name, "baseLost") == 0)
    {
        return ZEBaseLost;
    }
    if (stricmp(name, "hqLost") == 0)
    {
        return ZEHqLost;
    }
    if (stricmp(name, "townStruck") == 0)
    {
        return ZETownStruck;
    }
    return -1;
}

void ZoneRegistry::MarkCampaignLoaded(int loadedVersion)
{
    _pendingLoaded = true;
    _loadedSaveVersion = loadedVersion;
}

bool ZoneRegistry::ConsumeCampaignLoaded(int& loadedVersion)
{
    if (!_pendingLoaded)
    {
        return false;
    }
    _pendingLoaded = false;
    loadedVersion = _loadedSaveVersion;
    return true;
}

// ---------------------------------------------------------------------------
// simulation
// ---------------------------------------------------------------------------

void ZoneRegistry::Simulate(float deltaT)
{
    if (!IsActive())
    {
        return;
    }
    // once per campaign load, as soon as the world has centers to weld: the
    // two campaign sides are allies by default on half the possible pairings
    // (see ApplyCampaignFriendship).  It returns true once the question is
    // SETTLED - welded, or permanently unweldable - so this latches either way
    // and only a still-building world is retried.
    if (!_friendshipApplied && ApplyCampaignFriendship())
    {
        _friendshipApplied = true;
    }
    // fire the queued campaignLoaded notification on the first tick after a
    // load - by now every guerrilla subsystem has finished deserializing
    int loadedVersion = 0;
    if (ConsumeCampaignLoaded(loadedVersion) && GWorld)
    {
        RString handler = GetEventHandler(ZECampaignLoaded);
        GameState* gstate = GWorld->GetGameState();
        if (gstate && handler.GetLength() > 0)
        {
            GameArrayType pars;
            pars.Resize(1);
            pars[0] = (float)loadedVersion;
            GameVarSpace local;
            gstate->BeginContext(&local);
            gstate->VarSetLocal("_this", GameValue(pars), true);
            gstate->Execute(handler);
            gstate->EndContext();
        }
    }
    // the alert layer runs on its own cadence (alertInterval), so it ticks
    // ahead of this registry's coarser throttle
    AlertMachine::Instance().Simulate(deltaT);
    // [gmsim] off-screen contract diagnostics (issue #71): one sample line
    // per simDiagInterval, WARN on a breached live-entity budget
    _simDiagAccum += deltaT;
    if (_tuning.simDiagInterval > 0 && _simDiagAccum >= _tuning.simDiagInterval)
    {
        _simDiagAccum = 0;
        LogSimDiag();
    }
    _accum += deltaT;
    if (_accum < _tuning.tickInterval)
    {
        return;
    }
    // the empty-group sweep runs on the zone tick, with the tick's elapsed
    // mission time
    SweepEmptyGroups(_accum);
    _accum = 0;

    ZoneTickInputs in;
    GatherInputs(in);

    AutoArray<ZoneEventRecord> fired;
    // events other services queued since the last tick (QueueEvent: the
    // HQ's hqLost) go out first, through the same native listeners and
    // script handlers as the registry's own
    for (int i = 0; i < _queued.Size(); i++)
    {
        fired.Add(_queued[i]);
    }
    _queued.Clear();
    EvaluateTick(in, fired);
    UpdateMarkers();
    // the counter-attack service (issue #79) schedules a retake force on a
    // town's flip and adopts a live force as the garrison of a town it
    // retook; native, so it sees every flip whatever the script handlers do
    CounterAttack::Instance().OnZoneEvents(fired);
    // handlers run only after the registry's own state mutation completed
    DispatchEvents(fired);
}

void ZoneRegistry::EvaluateTick(const ZoneTickInputs& in, AutoArray<ZoneEventRecord>& fired)
{
    const int n = _zones.Size();
    const float revealSq = _tuning.revealRadius * _tuning.revealRadius;
    const float cacheSq = _tuning.cacheRadius * _tuning.cacheRadius;

    // fog-of-war: resistance-owned, or within revealRadius of a
    // resistance-owned zone
    for (int i = 0; i < n; i++)
    {
        ZoneRecord& z = _zones[i];
        bool revealed = stricmp(z.owner, _resistanceSide) == 0;
        for (int j = 0; !revealed && j < n; j++)
        {
            const ZoneRecord& other = _zones[j];
            if (stricmp(other.owner, _resistanceSide) != 0)
            {
                continue;
            }
            if (Dist2DSq(z.pos.X(), z.pos.Z(), other.pos.X(), other.pos.Z()) < revealSq)
            {
                revealed = true;
            }
        }
        if (revealed && !z.revealed)
        {
            ZoneEventRecord ev;
            ev.type = ZERevealed;
            ev.zoneIndex = i;
            fired.Add(ev);
        }
        z.revealed = revealed;
    }

    // presence census for every zone (gmZoneSim, D2 eligibility); the
    // counts themselves are island-wide, only the meter update is gated
    _lastTickInBubble = 0;
    _lastTickRemote = 0;
    // the player as this tick sees him: RevertTown's S5 deposit bubble
    NoteTickPlayer(in.playerValid, in.playerX, in.playerZ);
    for (int i = 0; i < n; i++)
    {
        ZoneRecord& z = _zones[i];
        z.lastGuer = i < in.guerCount.Size() ? in.guerCount[i] : 0;
        // HOLD presence: the capture count when the caller gives no separate one
        z.lastGuerHold = i < in.guerHold.Size() ? in.guerHold[i] : z.lastGuer;
        z.lastOcc = i < in.occCount.Size() ? in.occCount[i] : 0;
        z.lastGarrisonLive = i < in.garrisonLive.Size() ? in.garrisonLive[i] : 0;
        z.lastGarrisonNear = i < in.garrisonNear.Size() ? in.garrisonNear[i] : 0;
        z.lastInBubble = false;
        z.lastRemote = false;
        // a refill from an earlier tick is no longer the adoption's to cut
        z.revertRefill = 0;
    }

    // nothing ticks while the player is dead (the SQS-era gate)
    if (!in.playerValid)
    {
        return;
    }

    // intel age: every zone inside the bubble is "seen" now (one clock read
    // per tick; the journal's zone ledger shows it as SEEN)
    int seenDay = 0;
    int seenMinute = 0;
    const bool haveClock = JournalClockNow(seenDay, seenMinute);

    for (int i = 0; i < n; i++)
    {
        ZoneRecord& z = _zones[i];
        // CAPTURE presence (military meter, administered-town rise) and HOLD
        // presence (the town retake), OCCUPIER-FORCES.md 8.1
        int guer = z.lastGuer;
        const int guerHold = z.lastGuerHold;
        int occ = z.lastOcc;
        bool isCity = stricmp(z.type, "CITY") == 0;
        bool milEligible = !isCity && stricmp(z.owner, _occupierSide) == 0;
        // an occupier-ADMINISTERED town accrues underground support like a
        // neutral one (administration collapse, not assault); third-party
        // towns stay out of reach (IsAdministeredTown)
        bool cityEligible = IsAdministeredTown(z);
        // a resistance-held town can be retaken (townRetake)
        bool retakeEligible = _tuning.townRetake && isCity && stricmp(z.owner, _resistanceSide) == 0;
        // a resistance-held military zone can be retaken (baseRetake, 7.2)
        const bool baseEligible = _tuning.baseRetake && IsHeldBase(z);
        // an off-screen counter-attack force holding this town (or base)
        // counts as occupier presence for the retake (and only for it)
        if ((retakeEligible || baseEligible) && i < in.abstractOcc.Size())
        {
            occ += in.abstractOcc[i];
        }
        const bool inBubble = Dist2DSq(z.pos.X(), z.pos.Z(), in.playerX, in.playerZ) <= cacheSq;
        z.lastInBubble = inBubble;
        if (inBubble)
        {
            _lastTickInBubble++;
            if (haveClock)
            {
                z.seenDay = seenDay;
                z.seenMinute = seenMinute;
            }
        }
        else if (!_tuning.remoteTick || (guer == 0 && guerHold == 0 && z.capture <= 0 && !(retakeEligible && occ > 0) &&
                                         !(baseEligible && (occ > 0 || z.occCapture > 0))))
        {
            // Off-screen contract D1 (issue #71): outside the bubble a zone
            // holds still UNLESS live resistance units stand in it (fighters
            // the player left behind keep securing or organizing) or its
            // capture meter is above 0 (an unheld half-capture decays).  The
            // same rules as in the bubble apply, with the despawned reserve
            // still defending, so troops against a stored reserve are a
            // frozen standoff.  Remote towns gain support but never lose it
            // to intimidation (below).  The town retake (issue #79) adds one
            // trigger: live occupier units standing in a resistance-held
            // town (a dispatched counter-attack) work it remotely too, and
            // the base recapture (7.2) the same for a held base, plus a held
            // base whose occCapture is above 0 (it decays).
            continue;
        }

        // the base recapture works only while occupiers stand in the base or
        // its meter is above 0 (a held base with only its hold squad is not
        // ticked, as before: no remote count, no contested state)
        const bool baseActive = baseEligible && (occ > 0 || z.occCapture > 0);
        if (!milEligible && !cityEligible && !retakeEligible && !baseActive)
        {
            z.contestedLastTick = false;
            continue;
        }
        if (!inBubble)
        {
            z.lastRemote = true;
            _lastTickRemote++;
        }

        bool milCap = false;
        bool cityCap = false;

        if (baseActive)
        {
            // THE BASE RECAPTURE (OCCUPIER-FORCES.md 7.2, D19): the mirror of
            // the player's military meter, in its own field (occCapture), so
            // nothing script-side reads it as the player's progress.  Any
            // occupier unit counts (positional occCount: patrols, columns,
            // counter-attack squads alike, plus an abstract BASE / HQ_ASSAULT
            // force holding the zone); the resistance counts by its HOLD
            // presence (hold squads, recruits, the player under the HOLD
            // rule).  No ZECaptureStarted / ZEContested / ZECaptureLost: the
            // player's own events stay his.
            const bool occHere = occ > 0;
            const bool guerHere = guerHold > 0;
            if (occHere && !guerHere)
            {
                const float rate = z.captureRateOverride > 0 ? z.captureRateOverride : _tuning.captureRate;
                const float crew = (float)occ > _tuning.captureCrewCap ? _tuning.captureCrewCap : (float)occ;
                z.occCapture += rate * crew;
                if (z.occCapture > 100)
                {
                    z.occCapture = 100;
                }
            }
            else if (!occHere)
            {
                // the resistance re-secures fast; an abandoned base fades slowly
                z.occCapture -= guerHere ? _tuning.captureDecayDefended : _tuning.captureDecayAbandoned;
                if (z.occCapture < 0)
                {
                    z.occCapture = 0;
                }
            }
            // both present: frozen (the firefight decides it)
            z.contestedLastTick = occHere && guerHere;
            if (z.occCapture >= 100)
            {
                RevertBase(i, fired, i < in.settleOcc.Size() ? in.settleOcc[i] : 0);
            }
            continue;
        }

        if (milEligible)
        {
            // military: a consolidation hold, not a touch.  The capture meter
            // climbs only while resistance units hold the zone area with NO
            // live occupier unit inside it - positional presence (occCount)
            // covers garrison, QRF, patrols and mission-placed troops alike;
            // the bookkeeping mirror liveOccupiers decides nothing.  An
            // unspawned reserve (garrison) also defends: within the bubble
            // GarrisonCache materializes it within one pass.  U4
            // (OCCUPIER-FORCES.md 5.5): so does a live body of the post's own
            // garrison within cacheRadius (800 m) of it, wherever he stepped
            // to fight.  A pending deposit (S5) never defends.
            bool attackers = guer > 0;
            const bool ownGarrisonNear = z.lastGarrisonNear > 0;
            bool defenders = occ > 0 || z.garrison >= 1 || ownGarrisonNear;
            bool contested = attackers && defenders;
            // straggler mitigation: overwhelming defenders re-secure their
            // post instead of being held hostage by one hidden attacker.
            // Applies only toward DEFENDED - a single live defender always
            // blocks SECURING, whatever the attacker superiority.
            if (contested && _tuning.contestOutnumberRatio > 0 &&
                (float)occ >= _tuning.contestOutnumberRatio * (float)guer)
            {
                contested = false;
                attackers = false;
            }

            float before = z.capture;
            if (attackers && !defenders)
            {
                // SECURING: rate scales with crew up to the cap
                float rate = z.captureRateOverride > 0 ? z.captureRateOverride : _tuning.captureRate;
                float crew = (float)guer;
                if (crew > _tuning.captureCrewCap)
                {
                    crew = _tuning.captureCrewCap;
                }
                z.capture += rate * crew;
                if (z.capture > 100)
                {
                    z.capture = 100;
                }
                if (before <= 0 && z.capture > 0)
                {
                    ZoneEventRecord ev;
                    ev.type = ZECaptureStarted;
                    ev.zoneIndex = i;
                    fired.Add(ev);
                }
                milCap = z.capture >= 100;
            }
            else if (contested)
            {
                // CONTESTED: frozen - the firefight resolves it; standing to
                // fight is never punished with decay
                if (!z.contestedLastTick && z.capture > 0)
                {
                    ZoneEventRecord ev;
                    ev.type = ZEContested;
                    ev.zoneIndex = i;
                    fired.Add(ev);
                }
            }
            else
            {
                // DEFENDED (occupiers re-secure fast) or ABANDONED (slow fade)
                float decay = (occ > 0 || z.garrison >= 1 || ownGarrisonNear) ? _tuning.captureDecayDefended
                                                                               : _tuning.captureDecayAbandoned;
                z.capture -= decay;
                if (z.capture < 0)
                {
                    z.capture = 0;
                }
                if (before > 0 && z.capture <= 0)
                {
                    ZoneEventRecord ev;
                    ev.type = ZECaptureLost;
                    ev.zoneIndex = i;
                    fired.Add(ev);
                }
            }
            z.contestedLastTick = contested;
        }

        if (cityEligible)
        {
            // city: support, not force - and never while the occupier is
            // watching.  Occupier-only presence intimidates support back
            // toward the floor (it can suppress expression, not erase the
            // sentiment), but only inside the bubble: a remote town never
            // loses support to intimidation (issue #71 D1); script-side
            // writers (GM_fnSupportAdd) are separate and unfloored.
            //
            // THE SUPPORT GATE (town defenders, issue #79 B2): a town is
            // defended while ANY of these holds, and resistance presence
            // then raises no support:
            //   - a live occupier unit inside zoneArea (garrison, QRF,
            //     patrol, shakedown pair: positional presence);
            //   - an unspawned garrison reserve (z.garrison >= 1), mirroring
            //     the military predicate: the zone tick runs before
            //     GarrisonCache materializes it, and off-screen the stored
            //     reserve is a frozen standoff (contract D1);
            //   - a live body of the town's own cache garrison anywhere
            //     (garrisonLive): a defender who stepped outside the 150 m
            //     circle still holds the town; he has to be killed.
            // Wipe all three and support rises as before; the town flips at
            // supportFlip with fighters present.
            bool guerHere = guer > 0;
            bool occHere = occ > 0 || z.garrison >= 1 || z.lastGarrisonLive > 0;
            if (guerHere && !occHere)
            {
                z.support += _tuning.supportRate;
                if (z.support > 100)
                {
                    z.support = 100;
                }
            }
            else if (inBubble && occHere && !guerHere && z.support > _tuning.supportDecayFloor)
            {
                z.support -= _tuning.supportDecayOccupied;
                if (z.support < _tuning.supportDecayFloor)
                {
                    z.support = _tuning.supportDecayFloor;
                }
            }
            z.contestedLastTick = guerHere && occHere;

            // threshold decoupled from flip: crossing supportFlip announces
            // the town is READY; the flip itself needs resistance fighters
            // standing in an occupier-free town on the same tick
            if (z.support >= _tuning.supportFlip)
            {
                if (!z.supportReadyNotified)
                {
                    z.supportReadyNotified = true;
                    ZoneEventRecord ev;
                    ev.type = ZESupportThreshold;
                    ev.zoneIndex = i;
                    fired.Add(ev);
                }
                cityCap = guerHere && !occHere;
            }
            else
            {
                z.supportReadyNotified = false; // re-arm if support fell back
            }
        }

        if (retakeEligible)
        {
            // THE TOWN RETAKE (issue #79 scope addition), the support gate
            // mirrored.  Occupier presence is positional only: any living
            // occupier unit inside zoneArea (a re-sent garrison, a QRF, a
            // patrol, a dispatched counter-attack, a column passing through:
            // any enemy drains, D5); a held town has no reserve of its own.
            // Resistance HOLD presence (the player counted by
            // PlayerHoldsPresence: a uniform always holds, D23; a disguised
            // player only exposed, armed or with his weapon seen, D11)
            // blocks the drain exactly as occupier presence blocks the rise,
            // and consolidates the town while unopposed (D18).  Inside or
            // outside the bubble alike (the remote gate above lets a held
            // town tick while occupiers stand in it).
            bool guerHere = guerHold > 0;
            bool occHere = occ > 0;
            if (guerHere && !occHere)
            {
                z.support += _tuning.supportRate;
                if (z.support > 100)
                {
                    z.support = 100;
                }
            }
            else if (occHere && !guerHere)
            {
                z.support -= _tuning.supportRate;
                if (z.support < 0)
                {
                    z.support = 0;
                }
            }
            z.contestedLastTick = guerHere && occHere;
            // hysteresis: the revert line sits below the flip line
            // (townRevertSupport), so a town just taken survives the first
            // occupier ticks after the fighters walk out
            if (occHere && !guerHere && z.support < _tuning.townRevertSupport)
            {
                // a holding force on the town settles as its garrison (5.4)
                RevertTown(i, fired, i < in.settleOcc.Size() ? in.settleOcc[i] : 0);
            }
            continue;
        }

        if (!milCap && !cityCap)
        {
            continue;
        }

        // the counter-attack seam: when this zone last went over
        if (haveClock)
        {
            z.flipDay = seenDay;
            z.flipMinute = seenMinute;
        }
        z.owner = _resistanceSide;
        z.heat += _tuning.heatCapSpike;
        if (z.heat > 100)
        {
            z.heat = 100;
        }
        z.capture = 0;
        z.contestedLastTick = false;
        // the occupier presence is gone either way; only military zones open
        // the income tap (CITY income stays with the economy script)
        z.garrison = 0;
        z.liveOccupiers = 0;
        // S5: a deposit still pending when the occupier loses the zone is
        // refunded (to its origin if the occupier still holds it) or
        // discarded, never handed to the new owner
        GarrisonCache::RefundPending(*this, i, in.playerValid, in.playerX, in.playerZ);
        if (milCap && z.income < 1)
        {
            z.income = _tuning.defaultIncome;
        }
        ZoneEventRecord ev;
        ev.type = ZECaptured;
        ev.zoneIndex = i;
        fired.Add(ev);
    }
}

// count one side's live units within areaSq of each zone center - the
// positional presence signal both capture directions run on.  excludePerson
// (may be null) is not counted in out: the real player, whose presence is
// decided by the HOLD / CAPTURE predicates instead.  When excludedOut is
// non-null (pre-sized and zeroed like out) the excluded person's zone hits
// are written there, so the caller can add him back per predicate.  out
// must be pre-sized and zeroed by the caller; a null center leaves it
// untouched (no units).
//
// Civilian-OUTFIT policy (issue #25 M3.4, decided 2026-07-29): units whose
// class came through a Civ-family key (playerClassCiv, recruit*Civ,
// holdClassCiv, civTier[]) COUNT here, exactly like warrior bodies.  The
// undercover-player rationale does not transfer: the AI can and does engage
// a disguised AI fighter once the vanilla side-resolve identifies him
// (~27 m, or instantly when he fires - Target.cpp fired-at branch), unlike
// the gmUndercover player whom the AI can never engage.  Excluding the
// family would also make zone capture impossible for a civilian-outfit
// campaign (the player's whole force wears Civ bodies) and would break
// issue #16's militia-holds-its-own-town case.  The "count only while not
// currently reading civilian to any occupier observer" position stays
// infeasible until the Phase-3 N-subject undercover generalization
// (#19/#20/#21) exists; revisit there.
//
// The occupier census counts every living occupier unit in the zone it
// stands in, with no ownership or target filter (OCCUPIER-FORCES.md D5,
// D24): a live counter-attack squad passing another held town drains it
// like any patrol, and the town the player's HQ stands in is counted like
// any other.
static void CountSidePresence(AICenter* center, const AutoArray<ZoneRecord>& zones, float areaSq,
                              const Person* excludePerson, AutoArray<int>& out, AutoArray<int>* excludedOut = nullptr)
{
    if (!center)
    {
        return;
    }
    for (int g = 0; g < center->NGroups(); g++)
    {
        AIGroup* grp = center->GetGroup(g);
        if (!grp)
        {
            continue;
        }
        for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
        {
            AIUnit* unit = grp->UnitWithID(u + 1);
            if (!unit || unit->GetLifeState() != AIUnit::LSAlive)
            {
                continue;
            }
            const bool excluded = excludePerson && unit->GetPerson() == excludePerson;
            if (excluded && !excludedOut)
            {
                continue;
            }
            AutoArray<int>& into = excluded ? *excludedOut : out;
            Vector3 pos = unit->Position();
            for (int i = 0; i < zones.Size(); i++)
            {
                if (Dist2DSq(pos.X(), pos.Z(), zones[i].pos.X(), zones[i].pos.Z()) < areaSq)
                {
                    into[i]++;
                }
            }
        }
    }
}

void ZoneRegistry::GatherInputs(ZoneTickInputs& in) const
{
    const int n = _zones.Size();
    in.guerCount.Resize(n);
    in.occCount.Resize(n);
    for (int i = 0; i < n; i++)
    {
        in.guerCount[i] = 0;
        in.occCount[i] = 0;
    }

    World* world = GWorld;
    if (!world)
    {
        return;
    }

    Person* player = world->GetRealPlayer();
    if (player && !player->IsDammageDestroyed())
    {
        in.playerValid = true;
        in.playerX = player->Position().X();
        in.playerZ = player->Position().Z();
    }

    // undercover global is script-owned; nil (mission never set it) == false
    // (same read as AlertMachine::GatherInputs)
    if (GameState* gstate = world->GetGameState())
    {
        in.playerUndercover = ReadUndercoverGlobal(*gstate);
    }

    // enumerate each side's live units.  The real player is counted apart
    // and added back per predicate (OCCUPIER-FORCES.md 8.1): into guerCount
    // (CAPTURE) while PlayerCapturesPresence holds, into guerHold (HOLD)
    // while PlayerHoldsPresence holds; recruits, companions and hold squads
    // count in both.  No center yet == no units (do NOT create one here -
    // GarrisonCache::EnsureCenter is the creating path)
    const float areaSq = _tuning.zoneArea * _tuning.zoneArea;
    const bool playerAlive = player && !player->IsDammageDestroyed();
    PlayerPresenceInput presence;
    if (playerAlive)
    {
        SamplePlayerPresence(player, presence);
    }
    const bool playerCaptures = playerAlive && PlayerCapturesPresence(presence);
    const bool playerHolds = playerAlive && PlayerHoldsPresence(presence);
    AutoArray<int> playerHits;
    playerHits.Resize(n);
    for (int i = 0; i < n; i++)
    {
        playerHits[i] = 0;
    }
    CountSidePresence(FindSideCenter(_resistanceSide), _zones, areaSq, playerAlive ? player : nullptr, in.guerCount,
                      &playerHits);
    in.guerHold.Resize(n);
    for (int i = 0; i < n; i++)
    {
        in.guerHold[i] = in.guerCount[i] + (playerHolds ? playerHits[i] : 0);
        in.guerCount[i] += playerCaptures ? playerHits[i] : 0;
    }
    CountSidePresence(FindSideCenter(_occupierSide), _zones, areaSq, nullptr, in.occCount);

    // each zone's own garrison bodies, wherever they stand (town support
    // gate), and within cacheRadius of the zone (U4, the military defenders)
    const GarrisonCache& cache = GarrisonCache::Instance();
    in.garrisonLive.Resize(n);
    in.garrisonNear.Resize(n);
    for (int i = 0; i < n; i++)
    {
        in.garrisonLive[i] = cache.LiveCount(i);
        in.garrisonNear[i] = cache.LiveCountWithin(i, _zones[i].pos, _tuning.cacheRadius);
    }

    // abstract counter-attack forces holding a held town off-screen
    const CounterAttack& counter = CounterAttack::Instance();
    CounterAttackView currentView;
    currentView.playerValid = in.playerValid;
    currentView.playerX = in.playerX;
    currentView.playerZ = in.playerZ;
    in.abstractOcc.Resize(n);
    in.settleOcc.Resize(n);
    for (int i = 0; i < n; i++)
    {
        in.abstractOcc[i] = counter.AbstractPresence(*this, i, &currentView);
        in.settleOcc[i] = counter.SettlePresence(*this, i);
    }
}

void ZoneRegistry::SamplePlayerPresence(Person* player, PlayerPresenceInput& out) const
{
    out = PlayerPresenceInput();
    if (!GWorld || !player)
    {
        return;
    }
    if (GameState* gstate = GWorld->GetGameState())
    {
        out.undercover = ReadUndercoverGlobal(*gstate);
    }
    // (a) a living occupier observer holds an exposed verdict on him
    out.exposed = UndercoverSystem::Instance().LivingWitnessCount() > 0;
    // (a2) a living occupier observer rates him suspect or exposed because
    // of a visible weapon right now (the HOLD-only weapon-seen clause, D11)
    out.weaponSeen = UndercoverSystem::Instance().WeaponSeenCount() > 0;
    // (b) overtly a fighter: weapon in hands (the undercover classifier) ...
    if (const Man* man = dyn_cast<Man>(player))
    {
        out.weaponInHands = ClassifyWeaponShow(*man) == UCWInHands;
    }
    // ... or a warrior body: neither a civilian-side class nor one of the
    // resistance descriptor's civilian-outfit (Civ-family) classes
    bool civilianBody =
        player->GetType()->GetTypicalSide() == TCivilian || IsCivilianOutfitClass(player->GetType()->GetName());
    out.warriorOutfit = !civilianBody;
}

// ---------------------------------------------------------------------------
// off-screen contract diagnostics (issue #71 section 6)
// ---------------------------------------------------------------------------

int SimBudgetBreaches(const SimDiag& d, const ZoneTuning& t)
{
    int bits = 0;
    if (t.budgetLiveBodies > 0 && d.liveTotal > t.budgetLiveBodies)
    {
        bits |= SBLiveBodies;
    }
    if (t.budgetSideGroups > 0 && d.grpMaxSide > t.budgetSideGroups)
    {
        bits |= SBSideGroups;
    }
    return bits;
}

int SimBudgetAdmit(const LiveCensus& census, int bodies, int groups, const ZoneTuning& t)
{
    int bits = 0;
    if (t.budgetLiveBodies > 0 && census.liveTotal + bodies > t.budgetLiveBodies)
    {
        bits |= SBLiveBodies;
    }
    if (t.budgetSideGroups > 0 && census.sideGroups + groups > t.budgetSideGroups)
    {
        bits |= SBSideGroups;
    }
    return bits;
}

void CensusTallyGroup(int aliveMembers, CenterCensus& tally)
{
    if (aliveMembers > 0)
    {
        tally.bodies += aliveMembers;
        tally.groups++;
    }
    else
    {
        tally.emptyGroups++;
    }
}

// living members of one group (dead bodies stay members until deleted)
static int AliveMembers(const AIGroup* grp)
{
    int alive = 0;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (unit && unit->GetLifeState() == AIUnit::LSAlive)
        {
            alive++;
        }
    }
    return alive;
}

// live bodies, groups with a living member and empty groups on one side
// center (null: none).  The video 4 trace (2026-10-16) is why the empty ones
// are kept apart: a scenario that deleteVehicle'd its squads but not their
// groups ran the resistance group count from 1 to 14 with 11 bodies, and the
// engine has no empty-group sweep of its own (GroupRemoved runs only from
// deleteGroup, join and the services' own RemoveFromCenter).
static CenterCensus CensusCenter(AICenter* center)
{
    CenterCensus tally;
    if (!center)
    {
        return tally;
    }
    for (int g = 0; g < center->NGroups(); g++)
    {
        AIGroup* grp = center->GetGroup(g);
        if (!grp)
        {
            continue;
        }
        CensusTallyGroup(AliveMembers(grp), tally);
    }
    return tally;
}

void GatherLiveCensus(const char* sideName, LiveCensus& out)
{
    out = LiveCensus();
    if (!GWorld)
    {
        return;
    }
    // the same side centers and the same per-center count as GatherSimDiag,
    // so a spawner's admission and the [gmsim] total= never disagree
    static const TargetSide kSides[] = {TEast, TWest, TGuerrila, TCivilian};
    AICenter* own = FindSideCenter(sideName);
    for (TargetSide side : kSides)
    {
        AICenter* center = GWorld->GetCenter(side);
        const CenterCensus tally = CensusCenter(center);
        out.liveTotal += tally.bodies;
        if (center && center == own)
        {
            out.sideGroups = tally.groups;
        }
    }
}

void GatherSimDiag(SimDiag& out)
{
    out = SimDiag();
    const ZoneRegistry& registry = ZoneRegistry::Instance();
    out.zonesInBubble = registry.LastTickInBubble();
    out.zonesRemoteTicked = registry.LastTickRemote();
    if (GWorld)
    {
        static const TargetSide kSides[] = {TEast, TWest, TGuerrila, TCivilian};
        AICenter* occCenter = FindSideCenter(registry.OccupierSide());
        AICenter* resCenter = FindSideCenter(registry.ResistanceSide());
        for (TargetSide side : kSides)
        {
            AICenter* center = GWorld->GetCenter(side);
            const CenterCensus tally = CensusCenter(center);
            const int bodies = tally.bodies;
            const int groups = tally.groups;
            out.liveTotal += bodies;
            out.grpEmpty += tally.emptyGroups;
            if (groups > out.grpMaxSide)
            {
                out.grpMaxSide = groups;
            }
            if (center && center == occCenter)
            {
                out.liveOcc = bodies;
                out.grpOcc = groups;
            }
            else if (center && center == resCenter)
            {
                out.liveRes = bodies;
                out.grpRes = groups;
            }
            else if (side == TCivilian)
            {
                out.liveCiv = bodies;
                out.grpCiv = groups;
            }
        }
    }
    out.grpReleased = registry.EmptyGroupsReleased();
    const GarrisonCache& cache = GarrisonCache::Instance();
    for (int i = 0; i < registry.NZones(); i++)
    {
        if (cache.IsSpawned(i))
        {
            out.garrisonSpawnedZones++;
            out.garrisonLiveBodies += cache.LiveCount(i);
        }
    }
    const Traffic& traffic = Traffic::Instance();
    out.trafficCiv = traffic.Count(TKCiv);
    out.trafficParked = traffic.CountParked();
    out.trafficPatrol = traffic.Count(TKPatrol);
    out.trafficConvoy = traffic.Count(TKConvoy);
    out.trafficSkippedBudget = traffic.Diag().skippedBudget;
    const Dev::FrameProfiler& perf = Dev::GFrameProfiler();
    const Dev::FrameProfiler::PhaseStats gm = perf.Stats(Dev::FrameProfiler::PhaseGuerrilla);
    const Dev::FrameProfiler::PhaseStats frame = perf.TotalStats();
    out.gmAvg = gm.avgMs;
    out.gmP95 = gm.p95Ms;
    out.gmMax = gm.maxMs;
    out.frameAvg = frame.avgMs;
    out.frameP95 = frame.p95Ms;
    out.frameMax = frame.maxMs;
    CounterAttackFarCensus far;
    CounterAttack::Instance().GatherFarCensus(far);
    out.farOcc = far.Total();
    out.farArrival = far.arrival;
    out.farMarch = far.march;
    out.farLeftover = far.leftover;
    out.farHomeHull = far.homeHull;
    out.farAir = far.air;
}

int ZoneRegistry::LogSimDiag()
{
    SimDiag d;
    GatherSimDiag(d);
    LOG_INFO(Core,
             "[gmsim] zones bubble={} remote={} live occ={} res={} civ={} total={} groups occ={} res={} civ={} "
             "maxSide={} emptyGroups={} released={} garrison zones={} bodies={} traffic civ={} parked={} patrol={} "
             "convoy={} skippedBudget={} gm={:.2f}/{:.2f}/{:.2f}ms frame={:.2f}/{:.2f}/{:.2f}ms "
             "far occ={} arrival={} march={} leftover={} home={} air={}",
             d.zonesInBubble, d.zonesRemoteTicked, d.liveOcc, d.liveRes, d.liveCiv, d.liveTotal, d.grpOcc, d.grpRes,
             d.grpCiv, d.grpMaxSide, d.grpEmpty, d.grpReleased, d.garrisonSpawnedZones, d.garrisonLiveBodies,
             d.trafficCiv, d.trafficParked, d.trafficPatrol, d.trafficConvoy, d.trafficSkippedBudget, d.gmAvg, d.gmP95,
             d.gmMax, d.frameAvg, d.frameP95, d.frameMax, d.farOcc, d.farArrival, d.farMarch, d.farLeftover,
             d.farHomeHull, d.farAir);
    const int bits = SimBudgetBreaches(d, _tuning);
    if (bits & SBLiveBodies)
    {
        LOG_WARN(Core, "[gmsim] budget: {} live AI bodies exceeds budgetLiveBodies {}", d.liveTotal,
                 _tuning.budgetLiveBodies);
    }
    if (bits & SBSideGroups)
    {
        LOG_WARN(Core, "[gmsim] budget: {} groups on one side exceeds budgetSideGroups {}", d.grpMaxSide,
                 _tuning.budgetSideGroups);
    }
    return bits;
}

int EmptyGroupReleaseVerdict(const EmptyGroupFacts& facts, float idleFor, float hold)
{
    if (hold <= 0)
    {
        return EGVKeep;
    }
    // a dead body keeps its group (RemoveFromCenter requires no members);
    // a remote group is its owner's; a player's group is never touched
    if (facts.members > 0 || !facts.local || facts.playerGroup || facts.networkSession)
    {
        return EGVKeep;
    }
    // a script handle (createGroup's result in a variable, GM_PLAYER_GROUPS),
    // a service record (Traffic, CounterAttack, GarrisonCache, Market, ...),
    // a waypoint or a queued radio message can still refill or read it
    if (facts.foreignLinks > 0)
    {
        return EGVKeep;
    }
    return idleFor > hold ? EGVRelease : EGVWait;
}

int ForeignGroupLinks(const AIGroup* group, int expectedRefs)
{
    if (!group)
    {
        return 0;
    }
    int foreign = group->RefCounter() - expectedRefs;
    if (foreign < 0)
    {
        foreign = 0;
    }
    const auto* track = group->Track();
    if (track)
    {
        // the group's own: its radio channel (RadioChannel::_object, set by
        // AIGroup's constructor), each of its subgroups' back link, and each
        // Target of its own target list (Target::group names the group that
        // tracks it; an emptied group keeps the list its units last built,
        // 45 entries on a Guerrilla.Abel squad, and frees it with itself)
        int own = 1;
        for (int i = 0; i < group->NSubgroups(); i++)
        {
            const AISubgroup* sub = group->GetSubgroup(i);
            if (sub && sub->GetGroup() == group)
            {
                own++;
            }
        }
        const TargetList& targets = group->GetTargetList();
        for (int i = 0; i < targets.Size(); i++)
        {
            const Target* target = targets[i];
            if (target && target->group == group)
            {
                own++;
            }
        }
        const int links = track->RefCounter() - own;
        if (links > 0)
        {
            foreign += links;
        }
    }
    return foreign;
}

int ZoneRegistry::SweepEmptyGroups(float deltaT)
{
    _emptyClock += deltaT;
    if (!GWorld || _tuning.emptyGroupRelease <= 0)
    {
        _emptyWatch.clear();
        return 0;
    }
    const bool network = GWorld->GetMode() == GModeNetware;
    Person* player = GWorld->GetRealPlayer();
    AIUnit* playerBrain = player ? player->Brain() : nullptr;
    const AIGroup* playerGroup = playerBrain ? playerBrain->GetGroup() : nullptr;
    std::vector<EmptyGroupWatch> next;
    int released = 0;
    int releasedBySide[4] = {0, 0, 0, 0};
    static const TargetSide kSides[] = {TEast, TWest, TGuerrila, TCivilian};
    for (int s = 0; s < 4; s++)
    {
        AICenter* center = GWorld->GetCenter(kSides[s]);
        if (!center)
        {
            continue;
        }
        // backwards: a release deletes the center's entry in place
        for (int g = center->NGroups() - 1; g >= 0; g--)
        {
            AIGroup* grp = center->GetGroup(g);
            if (!grp)
            {
                continue;
            }
            EmptyGroupFacts facts;
            facts.members = grp->NUnits();
            facts.local = grp->IsLocal();
            facts.playerGroup = grp == playerGroup || grp->IsAnyPlayerGroup();
            facts.networkSession = network;
            // 1: the center's RefArray entry
            facts.foreignLinks = facts.members > 0 ? 0 : ForeignGroupLinks(grp, 1);
            float since = _emptyClock;
            for (const EmptyGroupWatch& w : _emptyWatch)
            {
                if (w.group == grp && w.id == grp->ID())
                {
                    since = w.since;
                    break;
                }
            }
            const int verdict = EmptyGroupReleaseVerdict(facts, _emptyClock - since, _tuning.emptyGroupRelease);
            if (verdict == EGVWait)
            {
                EmptyGroupWatch w;
                w.group = grp;
                w.id = grp->ID();
                w.since = since;
                next.push_back(w);
            }
            else if (verdict == EGVRelease)
            {
                // the deleteGroup path (GroupDelete): nobody links the group,
                // so the center's ref was the last and it is destroyed here
                grp->RemoveFromCenter();
                released++;
                releasedBySide[s]++;
            }
        }
    }
    _emptyWatch.swap(next);
    if (released > 0)
    {
        _emptyReleased += released;
        LOG_INFO(Core,
                 "[gmsim] released {} empty group(s) idle over {:.0f}s with no members and no links (east {} west {} "
                 "guer {} civ {}); {} since mission start",
                 released, _tuning.emptyGroupRelease, releasedBySide[0], releasedBySide[1], releasedBySide[2],
                 releasedBySide[3], _emptyReleased);
    }
    return released;
}

// a CfgMarkerColors class the installed config overlay defines, else the stock
// 1.99 colour of the same role (OnColorChanged hard-reads the class)
static const char* MarkerColorOrStock(const char* preferred, const char* stock)
{
    const ParamEntry* colors = Pars.FindEntry("CfgMarkerColors");
    return colors && colors->FindEntry(preferred) ? preferred : stock;
}

void ZoneRegistry::UpdateMarkers()
{
    // mimics setMarkerColor / setMarkerText (GameStateExtWorld.cpp:569,
    // GameStateExtWorldConfig.cpp:773) - repaint only on change because
    // OnColorChanged re-reads CfgMarkerColors
    for (int i = 0; i < _zones.Size(); i++)
    {
        const ZoneRecord& z = _zones[i];
        if (z.marker.GetLength() == 0)
        {
            continue;
        }
        const char* color = "ColorBlack";
        RString text = "";
        if (z.revealed)
        {
            if (z.contestedLastTick)
            {
                // one stable contested state - no flashing.  The stock 1.99
                // palette has no legible choice for text on the map paper
                // (ColorWhite is near-invisible, ColorOrange does not exist),
                // so the UD config overlay (guerrilla-factions.hpp) adds dark
                // variants; fall back to the stock names without it
                color = MarkerColorOrStock("ColorGmContested", "ColorWhite");
            }
            else if (stricmp(z.owner, _resistanceSide) == 0)
            {
                color = "ColorGreen";
            }
            else if (stricmp(z.owner, _occupierSide) == 0)
            {
                color = "ColorRed";
            }
            else
            {
                // NEUTRAL and third parties (ColorYellow is amber-on-paper)
                color = MarkerColorOrStock("ColorGmNeutral", "ColorYellow");
            }

            // progress feedback on the map label; capture % quantized to 10s
            // so a full solo capture rewrites the text ~10 times, not 17
            bool isCity = stricmp(z.type, "CITY") == 0;
            char label[256];
            if (z.contestedLastTick)
            {
                snprintf(label, sizeof(label), "%s - CONTESTED", (const char*)z.name);
                text = label;
            }
            else if (!isCity && z.capture > 0 && stricmp(z.owner, _occupierSide) == 0)
            {
                // 10%-quantized, clamped away from the lying edges: never
                // "0%" on a moving meter, never "100%" before the flip
                int pct = (int)((z.capture + 5.0f) / 10.0f) * 10;
                if (pct < 10)
                {
                    pct = 10;
                }
                if (pct > 90)
                {
                    pct = 90;
                }
                snprintf(label, sizeof(label), "%s - securing %d%%", (const char*)z.name, pct);
                text = label;
            }
            else if (isCity && (stricmp(z.owner, "NEUTRAL") == 0 || stricmp(z.owner, _occupierSide) == 0) &&
                     z.support >= _tuning.supportFlip)
            {
                snprintf(label, sizeof(label), "%s - READY", (const char*)z.name);
                text = label;
            }
            else if (isCity && (stricmp(z.owner, "NEUTRAL") == 0 || stricmp(z.owner, _occupierSide) == 0) &&
                     z.support > _tuning.seedCitySupport)
            {
                snprintf(label, sizeof(label), "%s - support %d/%d", (const char*)z.name, (int)z.support,
                         (int)_tuning.supportFlip);
                text = label;
            }
            else
            {
                text = z.name;
            }
        }

        for (int m = 0; m < markersMap.Size(); m++)
        {
            ArcadeMarkerInfo& mInfo = markersMap[m];
            if (stricmp(mInfo.name, z.marker) != 0)
            {
                continue;
            }
            if (stricmp(mInfo.colorName, color) != 0)
            {
                mInfo.colorName = color;
                mInfo.OnColorChanged();
            }
            if (strcmp(mInfo.text, text) != 0)
            {
                mInfo.text = text;
            }
            break;
        }
        // marker not in markersMap -> skip silently
    }
}

void ZoneRegistry::DispatchEvents(const AutoArray<ZoneEventRecord>& fired)
{
    if (fired.Size() == 0 || !GWorld)
    {
        return;
    }
    GameState* gstate = GWorld->GetGameState();
    if (!gstate)
    {
        return;
    }
    for (int i = 0; i < fired.Size(); i++)
    {
        const ZoneEventRecord& ev = fired[i];
        RString handler = GetEventHandler(ev.type);
        if (handler.GetLength() == 0)
        {
            continue;
        }
        const ZoneRecord* z = GetZone(ev.zoneIndex);
        if (!z)
        {
            continue;
        }

        GameArrayType pars;
        pars.Resize(3);
        pars[0] = (float)ev.zoneIndex;
        pars[1] = GameStringType(z->name);
        pars[2] = GameStringType(z->owner);

        // dispatch idiom copied from EntityAI::OnEvent (VehicleAIPilot.cpp)
        GameVarSpace local;
        gstate->BeginContext(&local);
        gstate->VarSetLocal("_this", GameValue(pars), true);
        gstate->Execute(handler);
        gstate->EndContext();
    }
}

// ---------------------------------------------------------------------------
// serialization
// ---------------------------------------------------------------------------

LSError ZoneRegistry::ZoneSaveState::Serialize(ParamArchive& ar)
{
    PARAM_CHECK(ar.Serialize("name", name, 1, RString()))
    PARAM_CHECK(ar.Serialize("owner", owner, 1, RString("NEUTRAL")))
    PARAM_CHECK(ar.Serialize("garrison", garrison, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("support", support, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("income", income, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("heat", heat, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("liveOccupiers", liveOccupiers, 1, 0.0f))
    // presence-tolerant: absent in pre-consolidation saves, defaulting to
    // "no capture in progress" - semantically correct, no version bump
    PARAM_CHECK(ar.Serialize("capture", capture, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("revealed", revealed, 1, false))
    // journal intel age (2026-09); absent in older saves = never seen
    PARAM_CHECK(ar.Serialize("seenDay", seenDay, 1, 0))
    PARAM_CHECK(ar.Serialize("seenMinute", seenMinute, 1, 0))
    // D2 recovery clock (issue #71); absent in older saves = a fresh clock
    PARAM_CHECK(ar.Serialize("recoverClock", recoverClock, 1, 0.0f))
    // town defenders (issue #79): absent in older saves = not exempt, never
    // flipped.  A pre-#79 save keeps the garrison its rows carry (0 for every
    // town), so its towns stay free until D2 recovery regrows an
    // administered town's reserve (one body per garrisonRecoverInterval
    // while the player is away); liberated towns are never repopulated.
    PARAM_CHECK(ar.Serialize("garrisonExempt", garrisonExempt, 1, false))
    PARAM_CHECK(ar.Serialize("flipDay", flipDay, 1, 0))
    PARAM_CHECK(ar.Serialize("flipMinute", flipMinute, 1, 0))
    // S5 pending deposit (OCCUPIER-FORCES.md 3.3): absent in older saves =
    // nothing pending; the origin is a zone NAME (empty = none or mixed)
    PARAM_CHECK(ar.Serialize("pending", pending, 1, 0))
    // occupier forces phase 4 (OCCUPIER-FORCES.md 7.2, 7.3, 11): absent in
    // older saves = no base recapture in progress, the default standing,
    // never struck, never lost
    PARAM_CHECK(ar.Serialize("occCapture", occCapture, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("standing", standing, 1, -1.0f))
    PARAM_CHECK(ar.Serialize("struckUntil", struckUntil, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("lostCount", lostCount, 1, 0))
    PARAM_CHECK(ar.Serialize("pendingOrigin", pendingOrigin, 1, RString()))
    // the settlement probe's verdict on a seeded town (OCCUPIER-FORCES.md
    // 5.1): absent in older saves = not probed yet
    PARAM_CHECK(ar.Serialize("settlement", settlement, 1, 0))
    return LSOK;
}

void ZoneRegistry::ApplyPendingLoad()
{
    for (int i = 0; i < _pending.Size(); i++)
    {
        const ZoneSaveState& row = _pending[i];
        // saved rows are matched to the config table by zone NAME; rows
        // without a config zone are dropped, config zones without a row
        // keep their defaults.  Seeded zones (Names towns, detected bases,
        // issue #76) are rebuilt by LoadFromConfig like authored ones, so a
        // row for a base the detector no longer produces is dropped here.
        int index = FindZoneIndex(row.name);
        if (index < 0)
        {
            continue;
        }
        ZoneRecord& z = _zones[index];
        z.owner = row.owner;
        // whole bodies (U3): an older save may carry a fractional reserve
        z.garrison = row.garrison > 0 ? floorf(row.garrison) : 0.0f;
        z.pending = row.pending > 0 ? row.pending : 0;
        z.pendingOrigin = z.pending > 0 && row.pendingOrigin.GetLength() > 0 ? FindZoneIndex(row.pendingOrigin) : -1;
        z.support = row.support;
        z.income = row.income;
        z.heat = row.heat;
        z.liveOccupiers = row.liveOccupiers;
        z.capture = row.capture;
        z.revealed = row.revealed;
        z.seenDay = row.seenDay;
        z.seenMinute = row.seenMinute;
        z.recoverClock = row.recoverClock;
        z.garrisonExempt = row.garrisonExempt;
        z.flipDay = row.flipDay;
        z.flipMinute = row.flipMinute;
        z.occCapture = row.occCapture < 0 ? 0.0f : (row.occCapture > 100 ? 100.0f : row.occCapture);
        // an older save carries no standing (-1): the config value stays
        if (row.standing >= 0)
        {
            z.standing = row.standing > 100 ? 100.0f : row.standing;
        }
        z.struckUntil = row.struckUntil;
        z.lostCount = row.lostCount > 0 ? row.lostCount : 0;
        // a stored verdict wins; 0 (an older save, or never probed) keeps
        // the row's own value
        if (row.settlement != 0)
        {
            z.settlement = row.settlement > 0 ? 1 : -1;
        }
        // reconstruct the one-shot threshold edge from the loaded value: a
        // town saved in the READY-waiting state must not re-announce itself
        // on every reload
        z.supportReadyNotified = z.support >= _tuning.supportFlip;
    }
}

LSError ZoneRegistry::Serialize(ParamArchive& ar)
{
    if (ar.IsSaving())
    {
        _pending.Clear();
        for (int i = 0; i < _zones.Size(); i++)
        {
            const ZoneRecord& z = _zones[i];
            ZoneSaveState row;
            row.name = z.name;
            row.owner = z.owner;
            row.garrison = z.garrison;
            row.support = z.support;
            row.income = z.income;
            row.heat = z.heat;
            row.liveOccupiers = z.liveOccupiers;
            row.capture = z.capture;
            row.revealed = z.revealed;
            row.seenDay = z.seenDay;
            row.seenMinute = z.seenMinute;
            row.recoverClock = z.recoverClock;
            row.garrisonExempt = z.garrisonExempt;
            row.flipDay = z.flipDay;
            row.flipMinute = z.flipMinute;
            row.occCapture = z.occCapture;
            row.standing = z.standing;
            row.struckUntil = z.struckUntil;
            row.lostCount = z.lostCount;
            row.settlement = z.settlement;
            row.pending = z.pending;
            const ZoneRecord* origin = GetZone(z.pendingOrigin);
            row.pendingOrigin = z.pending > 0 && origin ? origin->name : RString();
            _pending.Add(row);
        }
    }

    // campaign save format version - handed to the campaignLoaded script
    // event so mission scripts can migrate old campaign state
    int saveVersion = GuerrillaSaveVersion;
    PARAM_CHECK(ar.Serialize("guerrillaSaveVersion", saveVersion, 1, GuerrillaSaveVersion))

    // campaign faction sides - additive, presence-tolerant fields (no
    // GuerrillaSaveVersion bump): absent in older saves, which then keep
    // the config/var-resolved values applied by LoadFromConfig below.
    // Parked in members because scalar reads happen on the first load pass
    // only, while application must wait for the second (like _pending).
    if (ar.IsSaving())
    {
        _pendingOccupierSide = _occupierSide;
        _pendingResistanceSide = _resistanceSide;
        _pendingOccupierFaction = _occupierFaction;
        _pendingResistanceFaction = _resistanceFaction;
    }
    PARAM_CHECK(ar.Serialize("occupierSide", _pendingOccupierSide, 1, RString()))
    PARAM_CHECK(ar.Serialize("resistanceSide", _pendingResistanceSide, 1, RString()))
    // the sides alone no longer name the campaign's picks: several rosters may
    // share a side, and a rebased one is not on its authored side at all.
    // Same additive, presence-tolerant contract as the two above.
    PARAM_CHECK(ar.Serialize("occupierFaction", _pendingOccupierFaction, 1, RString()))
    PARAM_CHECK(ar.Serialize("resistanceFaction", _pendingResistanceFaction, 1, RString()))

    PARAM_CHECK(ar.Serialize("onCaptured", _handlers[ZECaptured], 1, RString()))
    PARAM_CHECK(ar.Serialize("onSupportThreshold", _handlers[ZESupportThreshold], 1, RString()))
    PARAM_CHECK(ar.Serialize("onRevealed", _handlers[ZERevealed], 1, RString()))
    PARAM_CHECK(ar.Serialize("onCampaignLoaded", _handlers[ZECampaignLoaded], 1, RString()))
    // absent in pre-consolidation saves: the slots load empty and the events
    // fire into nothing (SQS scripts resume their serialized text, so no
    // script-side re-arm can reach an old campaign - accepted degradation:
    // mechanics apply, the extra narration does not)
    PARAM_CHECK(ar.Serialize("onCaptureStarted", _handlers[ZECaptureStarted], 1, RString()))
    PARAM_CHECK(ar.Serialize("onContested", _handlers[ZEContested], 1, RString()))
    PARAM_CHECK(ar.Serialize("onCaptureLost", _handlers[ZECaptureLost], 1, RString()))
    // town retake (issue #79): absent in older saves, same degradation
    PARAM_CHECK(ar.Serialize("onTownLost", _handlers[ZETownLost], 1, RString()))
    // counter-attack narration (issue #79): absent in older saves, same
    // degradation
    PARAM_CHECK(ar.Serialize("onCounterAttack", _handlers[ZECounterAttack], 1, RString()))
    PARAM_CHECK(ar.Serialize("onCounterRepelled", _handlers[ZECounterRepelled], 1, RString()))
    // occupier forces phase 4 (OCCUPIER-FORCES.md 7.2, 9.1): absent in older
    // saves, same degradation
    PARAM_CHECK(ar.Serialize("onBaseLost", _handlers[ZEBaseLost], 1, RString()))
    PARAM_CHECK(ar.Serialize("onHqLost", _handlers[ZEHqLost], 1, RString()))
    // occupier forces phase 6 (OCCUPIER-FORCES.md 7.3): absent in older
    // saves, same degradation
    PARAM_CHECK(ar.Serialize("onTownStruck", _handlers[ZETownStruck], 1, RString()))
    PARAM_CHECK(ar.Serialize("Zones", _pending, 1))

    // generated bases (OCCUPIER-FORCES.md 5.7): STORED, never re-derived.  A
    // save carries the version marker and the campaign's rows (none when the
    // campaign generated none); a save without the marker predates the
    // feature and generates nothing.  The rows are read on the first pass and
    // applied on the second, before the zone table is rebuilt.
    int genVersion = GeneratedBasesVersion;
    if (ar.IsSaving())
    {
        _pendingGenerated = _generated;
    }
    PARAM_CHECK(ar.Serialize("generatedBasesVersion", genVersion, 1, 0))
    if (!ar.IsSaving() && ar.GetPass() == ParamArchive::PassFirst)
    {
        _pendingGenVersion = genVersion;
    }
    PARAM_CHECK(ar.Serialize("GeneratedBases", _pendingGenerated, 1))

    if (ar.IsSaving())
    {
        _pendingGenerated.Clear();
        _pending.Clear();
        _pendingOccupierSide = RString();
        _pendingResistanceSide = RString();
        _pendingOccupierFaction = RString();
        _pendingResistanceFaction = RString();
    }
    else if (ar.GetPass() == ParamArchive::PassSecond)
    {
        // The mission config was reparsed during the load's first pass
        // (SetMission at the end of World::Serialize), so the static zone
        // table can be rebuilt now; the saved dynamic state then overlays
        // it.  Doing this on the first pass would read a stale or empty
        // ExtParsMission.
        // The stored generated bases replace whatever this session decided
        // (GenerateBaseZones re-injects them inside LoadFromConfig).
        _generated = _pendingGenerated;
        _genDecided = true;
        _genOldSave = _pendingGenVersion <= 0;
        _pendingGenerated.Clear();
        _pendingGenVersion = 0;
        LoadFromConfig();
        // a campaign remembers its factions: the saved sides win over the
        // config/var-resolved ones, and the zone table's OCCUPIER/RESISTANCE
        // tokens are re-mapped before the dynamic state overlays it
        if (_pendingOccupierSide.GetLength() > 0)
        {
            _occupierSide = _pendingOccupierSide;
        }
        if (_pendingResistanceSide.GetLength() > 0)
        {
            _resistanceSide = _pendingResistanceSide;
        }
        if (_pendingOccupierFaction.GetLength() > 0)
        {
            _occupierFaction = _pendingOccupierFaction;
        }
        if (_pendingResistanceFaction.GetLength() > 0)
        {
            _resistanceFaction = _pendingResistanceFaction;
        }
        // the faction table above came from a FRESH LoadFromConfig, so its
        // side fields describe the config's idea of the campaign, not the
        // save's - re-point them at the restored picks before anything reads
        // a roster off a side
        RebindFactionSides();
        ApplyOwnerTokens();
        _pendingOccupierSide = RString();
        _pendingResistanceSide = RString();
        _pendingOccupierFaction = RString();
        _pendingResistanceFaction = RString();
        ApplyPendingLoad();
        _pending.Clear();
        _friendshipApplied = false; // world state: re-welded on the next tick
        // queue the post-load script notification; the serialized handler
        // means no script has to re-arm anything - this replaces the
        // GM_SAVED sentinel + poll (and the Save action that re-execs its
        // own file as its handler)
        MarkCampaignLoaded(saveVersion);
    }

    // Alert layer state: optional nested subclass, absent both in saves
    // written before the AlertMachine existed and while loading them - the
    // IsSubclass gate keeps such saves loading.  Placed after the zone-table
    // rebuild above so the machine's second-pass name matching works.
    if (ar.IsSubclass("Alert"))
    {
        ParamArchive arAlert;
        if (ar.OpenSubclass("Alert", arAlert))
        {
            PARAM_CHECK(AlertMachine::Instance().Serialize(arAlert, *this))
            ar.CloseSubclass(arAlert);
        }
    }

    // Undercover layer state: same optional-subclass contract as "Alert"
    // (absent in saves written before the UndercoverSystem existed)
    if (ar.IsSubclass("Undercover"))
    {
        ParamArchive arUndercover;
        if (ar.OpenSubclass("Undercover", arUndercover))
        {
            PARAM_CHECK(UndercoverSystem::Instance().Serialize(arUndercover))
            ar.CloseSubclass(arUndercover);
        }
    }
    return LSOK;
}

} // namespace Poseidon::Guerrilla
