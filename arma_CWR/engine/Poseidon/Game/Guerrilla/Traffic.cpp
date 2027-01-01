#include <Poseidon/Game/Guerrilla/Traffic.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/Game/Guerrilla/AlertMachine.hpp> // GetZoneState (modulation)
#include <Poseidon/Game/Guerrilla/OccupierForces.hpp> // the occupier-side war level (7.1)
#include <Poseidon/Game/Guerrilla/RoadRoute.hpp>      // Landmass: no leg across the sea
#include <Poseidon/Game/Guerrilla/Undercover.hpp>   // ClassifyWeaponShow

#include <Poseidon/IO/ParamFileExt.hpp> // Pars / ExtParsMission
#include <Poseidon/IO/Serialization/ParamArchive.hpp>

#include <Evaluator/express.hpp>                   // GameState / GameValue (event dispatch, war level)
#include <Poseidon/Game/Commands/GameStateExt.hpp> // GameValueExt

#include <Poseidon/Core/Global.hpp> // Glob.clock (wall-clock modulation)

#include <Poseidon/Core/Application.hpp>          // GApp (ENGINE_CONFIG)
#include <Poseidon/Core/Config/EngineConfig.hpp>  // ENGINE_CONFIG.objectsZ / horizontZ (perception gate)
#include <Poseidon/World/Scene/Camera/Camera.hpp> // camera position/heading (perception gate)

#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Scene/Scene.hpp>                  // GScene (sun darkness, camera)
#include <Poseidon/World/Terrain/Landscape.hpp>            // GLOB_LAND surface Y, rain
#include <Poseidon/World/Terrain/Roads.hpp>                // GRoadNet
#include <Poseidon/Graphics/Rendering/Lighting/Lights.hpp> // LightSun::NightEffect
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp> // Man
#include <Poseidon/World/Entities/Vehicles/Transport.hpp>
#include <Poseidon/World/Entities/Weapons/Weapons.hpp> // AmmoType (danger severity)
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AICore.hpp>              // MaxGroups
#include <Poseidon/AI/VehicleAI.hpp>           // Rank
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp> // ArcadeWaypointInfo / CombatMode / SpeedMode
#include <Poseidon/Network/Network.hpp>        // GetNetworkManager / GetInPosition

#include <Random/randomGen.hpp>

#include <Poseidon/Foundation/Common/FltOpts.hpp> // toInt / Square
#include <Poseidon/Foundation/Containers/BoolArray.hpp>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Strings/StrFormat.hpp> // Format (config warnings)
#include <Poseidon/Foundation/platform.hpp>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Shared command internals (Game/Commands) - the bodies of createUnit /
// deleteVehicle / moveInXxx without the script-value parsing.  Global
// namespace, same forward-declaration idiom as GarrisonCache.cpp.
void CreateUnit(AIGroup* group, RString type, Vector3Par position, RString init, float skill, Rank rank);
void DeleteVehicle(Entity* veh);
// Game/Commands/GameStateExtUi.cpp: seat a local person into a transport
// (driver / gunner / cargo by position); false when refused
bool NativeMoveIn(Poseidon::Person* soldier, Poseidon::Transport* veh, GetInPosition position);

namespace Poseidon::Guerrilla
{

// Defined in TrafficCommands.cpp.  Referencing it from here forces the
// command TU into the link - same pattern as EnsureGarrisonCacheCommandsLinked.
void EnsureTrafficCommandsLinked();

// Fast gate for the frozen-core danger hooks (the GUndercoverActive
// precedent): FireWeaponEffects fires per round from every entity, so the
// inactive case must cost one bool read.  Synced by Simulate and Clear.
bool GTrafficDangerArmed = false;

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wexit-time-destructors"
Traffic& Traffic::Instance()
{
    EnsureTrafficCommandsLinked();
    static Traffic instance;
    return instance;
}
#pragma clang diagnostic pop

static float Dist2DSq(float ax, float az, float bx, float bz)
{
    float dx = ax - bx;
    float dz = az - bz;
    return dx * dx + dz * dz;
}

static float Dist2DSq(Vector3Par a, Vector3Par b)
{
    return Dist2DSq(a.X(), a.Z(), b.X(), b.Z());
}

// ---------------------------------------------------------------------------
// lifecycle / config
// ---------------------------------------------------------------------------

void Traffic::Clear()
{
    _tuning = TrafficTuning();
    _entries.Clear();
    _released.Clear();
    _fleeing.Clear();
    for (int i = 0; i < NTrafficEventTypes; i++)
    {
        _handlers[i] = RString();
    }
    _accum = 0;
    _subAccum = 0;
    _percept = Perception();
    _diag = TrafficDiag();
    _budgetWarnAge = BudgetWarnInterval;
    for (int k = 0; k < NTrafficKinds; k++)
    {
        _lastLogged[k] = TSFNone;
    }
    _roadCache.Clear();
    _roadCacheNet = nullptr;
    _configWarnings.Clear();
    _ambushes.Clear();
    _danger.Clear();
    _dangerNow.Clear();
    GTrafficDangerArmed = false;
    _pending.Clear();
}

void Traffic::InitMission()
{
    Clear();
    LoadFromConfig();
}

void Traffic::LoadFromConfig()
{
    const ParamEntry* zones = ExtParsMission.FindEntry("CfgGuerrillaZones");
    if (!zones)
    {
        zones = Pars.FindEntry("CfgGuerrillaZones");
    }
    LoadFromParams(zones);
}

// one config repair: logged at WARN and kept for gmTrafficDiag / the unit
// tests.  The message names the key and both values so the author can find
// the transposed figure.
static void ConfigRepair(AutoArray<RString>& warnings, const char* key, float was, float now, const char* why)
{
    RString msg = Foundation::Format("trafficConfig: %s = %g repaired to %g (%s)", key, (double)was, (double)now, why);
    warnings.Add(msg);
    LOG_WARN(Core, "Traffic: {}", (const char*)msg);
}

void Traffic::LoadFromParams(const ParamEntry* zonesCfg)
{
    _tuning = TrafficTuning();
    _configWarnings.Clear();
    _accum = 0;
    _subAccum = 0;
    if (!zonesCfg)
    {
        return;
    }
    TrafficTuning& t = _tuning;
    const TrafficTuning def; // the defaults the repairs fall back to
    t.enabled = zonesCfg->ReadValue("trafficEnabled", t.enabled ? 1.0f : 0.0f) != 0.0f;
    t.interval = zonesCfg->ReadValue("trafficInterval", t.interval);
    t.radius = zonesCfg->ReadValue("trafficRadius", t.radius);
    t.minSpawnDist = zonesCfg->ReadValue("trafficMinSpawnDist", t.minSpawnDist);
    t.despawnHysteresis = zonesCfg->ReadValue("trafficDespawnHysteresis", t.despawnHysteresis);
    t.maxCiv = toInt(zonesCfg->ReadValue("trafficMaxCiv", (float)t.maxCiv));
    t.maxPatrols = toInt(zonesCfg->ReadValue("trafficMaxPatrols", (float)t.maxPatrols));
    t.maxConvoys = toInt(zonesCfg->ReadValue("trafficMaxConvoys", (float)t.maxConvoys));
    t.civChance = zonesCfg->ReadValue("trafficCivChance", t.civChance);
    t.patrolChance = zonesCfg->ReadValue("trafficPatrolChance", t.patrolChance);
    t.convoyChance = zonesCfg->ReadValue("trafficConvoyChance", t.convoyChance);
    t.convoyWarScale = zonesCfg->ReadValue("trafficConvoyWarScale", t.convoyWarScale);
    t.civNightScale = zonesCfg->ReadValue("trafficCivNightScale", t.civNightScale);
    t.dayStart = zonesCfg->ReadValue("trafficDayStart", t.dayStart);
    t.dayEnd = zonesCfg->ReadValue("trafficDayEnd", t.dayEnd);
    t.alertPatrolBoost = zonesCfg->ReadValue("trafficAlertPatrolBoost", t.alertPatrolBoost);
    t.curfewWarLevel = zonesCfg->ReadValue("trafficCurfewWarLevel", t.curfewWarLevel);
    t.curfewPatrolBoost = zonesCfg->ReadValue("trafficCurfewPatrolBoost", t.curfewPatrolBoost);
    t.rainCivFade = zonesCfg->ReadValue("trafficRainCivFade", t.rainCivFade);
    t.stallTimeout = zonesCfg->ReadValue("trafficStallTimeout", t.stallTimeout);
    t.arriveRadius = zonesCfg->ReadValue("trafficArriveRadius", t.arriveRadius);
    t.maxLegs = toInt(zonesCfg->ReadValue("trafficMaxLegs", (float)t.maxLegs));
    t.commandeerRadius = zonesCfg->ReadValue("trafficCommandeerRadius", t.commandeerRadius);
    t.commandeerLaneHalfWidth = zonesCfg->ReadValue("trafficCommandeerLaneHalfWidth", t.commandeerLaneHalfWidth);
    t.commandeerStopDelay = zonesCfg->ReadValue("trafficCommandeerStopDelay", t.commandeerStopDelay);
    t.fleeDist = zonesCfg->ReadValue("trafficFleeDist", t.fleeDist);
    t.commandeerSurrenderChance = zonesCfg->ReadValue("trafficCommandeerSurrenderChance", t.commandeerSurrenderChance);
    t.parkChance = zonesCfg->ReadValue("trafficParkChance", t.parkChance);
    t.parkDwellMin = zonesCfg->ReadValue("trafficParkDwellMin", t.parkDwellMin);
    t.parkDwellMax = zonesCfg->ReadValue("trafficParkDwellMax", t.parkDwellMax);
    t.maxParked = toInt(zonesCfg->ReadValue("trafficMaxParked", (float)t.maxParked));
    t.wreckClearAfter = zonesCfg->ReadValue("trafficWreckClearAfter", t.wreckClearAfter);
    t.exposeMargin = zonesCfg->ReadValue("trafficExposeMargin", t.exposeMargin);
    t.despawnDeferMax = zonesCfg->ReadValue("trafficDespawnDeferMax", t.despawnDeferMax);
    t.scaleCaps = zonesCfg->ReadValue("trafficScaleCaps", t.scaleCaps ? 1.0f : 0.0f) != 0.0f;
    t.combatStaleAfter = zonesCfg->ReadValue("trafficCombatStaleAfter", t.combatStaleAfter);
    t.combatHoldMax = zonesCfg->ReadValue("trafficCombatHoldMax", t.combatHoldMax);
    t.bailCombatWindow = zonesCfg->ReadValue("trafficBailCombatWindow", t.bailCombatWindow);
    t.dangerRadius = zonesCfg->ReadValue("trafficDangerRadius", t.dangerRadius);
    t.dangerCloseRadius = zonesCfg->ReadValue("trafficDangerCloseRadius", t.dangerCloseRadius);
    t.dangerCooldown = zonesCfg->ReadValue("trafficDangerCooldown", t.dangerCooldown);
    t.dangerTtl = zonesCfg->ReadValue("trafficDangerTtl", t.dangerTtl);
    // the ordinances are read before they are obeyed (issue #55).  Every
    // repair is logged with both figures; the repaired value is the one
    // that still yields traffic, never a silent "nothing ever spawns".
    AutoArray<RString>& w = _configWarnings;
    auto floorAt = [&w](float& v, float floor, const char* key, const char* why)
    {
        if (v < floor)
        {
            ConfigRepair(w, key, v, floor, why);
            v = floor;
        }
    };
    auto floorInt = [&w](int& v, int floor, const char* key, const char* why)
    {
        if (v < floor)
        {
            ConfigRepair(w, key, (float)v, (float)floor, why);
            v = floor;
        }
    };
    auto unitInterval = [&w](float& v, const char* key)
    {
        if (v < 0)
        {
            ConfigRepair(w, key, v, 0, "a probability, clamped to [0,1]");
            v = 0;
        }
        else if (v > 1)
        {
            ConfigRepair(w, key, v, 1, "a probability, clamped to [0,1]");
            v = 1;
        }
    };

    // the pass clock: a zero interval would tick every frame
    floorAt(t.interval, 0.5f, "trafficInterval", "the pass clock cannot run faster than twice a second");

    // the band: the transposed-figures case.  A radius at or under the
    // spawn floor is an EMPTY band - every highway on the island falls
    // silent with no error announced.  Repaired to the floor plus the
    // default width so the island keeps its traffic
    floorAt(t.minSpawnDist, 0, "trafficMinSpawnDist", "a distance");
    if (t.radius <= t.minSpawnDist)
    {
        float fixed = t.minSpawnDist + (def.radius - def.minSpawnDist);
        ConfigRepair(w, "trafficRadius", t.radius, fixed,
                     "must exceed trafficMinSpawnDist or the spawn band is empty and no traffic can ever spawn");
        t.radius = fixed;
    }
    floorAt(t.despawnHysteresis, 0, "trafficDespawnHysteresis",
            "a negative hysteresis puts the despawn edge inside the spawn band");

    // caps: negative reads as "nothing ever spawns", which 0 already says
    floorInt(t.maxCiv, 0, "trafficMaxCiv", "a cap");
    floorInt(t.maxPatrols, 0, "trafficMaxPatrols", "a cap");
    floorInt(t.maxConvoys, 0, "trafficMaxConvoys", "a cap");
    floorInt(t.maxParked, 0, "trafficMaxParked", "a cap");
    floorInt(t.maxLegs, 0, "trafficMaxLegs", "a count");

    // chances and scales
    unitInterval(t.civChance, "trafficCivChance");
    unitInterval(t.patrolChance, "trafficPatrolChance");
    unitInterval(t.convoyChance, "trafficConvoyChance");
    floorAt(t.convoyWarScale, 0, "trafficConvoyWarScale", "a growth factor");
    unitInterval(t.civNightScale, "trafficCivNightScale");
    floorAt(t.alertPatrolBoost, 0, "trafficAlertPatrolBoost", "a boost");
    floorAt(t.curfewPatrolBoost, 0, "trafficCurfewPatrolBoost", "a factor");
    unitInterval(t.rainCivFade, "trafficRainCivFade");

    // the day window is written in DAY FRACTIONS (0.25 = 06:00).  An author
    // writing hours (6 / 21) would otherwise collapse civ traffic to the
    // night scale around the clock; read anything past 1 as hours
    if (t.dayStart > 1.0f)
    {
        float hours = t.dayStart;
        t.dayStart = hours / 24.0f;
        ConfigRepair(w, "trafficDayStart", hours, t.dayStart, "read as hours; the key is a day fraction");
    }
    if (t.dayEnd > 1.0f)
    {
        float hours = t.dayEnd;
        t.dayEnd = hours / 24.0f;
        ConfigRepair(w, "trafficDayEnd", hours, t.dayEnd, "read as hours; the key is a day fraction");
    }
    floorAt(t.dayStart, 0, "trafficDayStart", "a day fraction");
    floorAt(t.dayEnd, 0, "trafficDayEnd", "a day fraction");
    if (t.dayStart >= t.dayEnd)
    {
        ConfigRepair(w, "trafficDayStart", t.dayStart, def.dayStart, "the day window must open before it closes");
        ConfigRepair(w, "trafficDayEnd", t.dayEnd, def.dayEnd, "the day window must open before it closes");
        t.dayStart = def.dayStart;
        t.dayEnd = def.dayEnd;
    }

    // trip ladder: a non-positive arrival radius means no car ever arrives
    // (it stalls at its destination instead)
    if (t.arriveRadius <= 0)
    {
        ConfigRepair(w, "trafficArriveRadius", t.arriveRadius, def.arriveRadius,
                     "must be positive or no car ever arrives");
        t.arriveRadius = def.arriveRadius;
    }
    floorAt(t.stallTimeout, 0, "trafficStallTimeout", "a duration (0 disables the stall ladder)");
    floorAt(t.commandeerRadius, 0, "trafficCommandeerRadius", "a distance");
    floorAt(t.commandeerLaneHalfWidth, 0, "trafficCommandeerLaneHalfWidth", "a distance");
    floorAt(t.commandeerStopDelay, 0, "trafficCommandeerStopDelay", "a duration");
    floorAt(t.fleeDist, 0, "trafficFleeDist", "a distance");
    unitInterval(t.commandeerSurrenderChance, "trafficCommandeerSurrenderChance");

    // park cycle
    unitInterval(t.parkChance, "trafficParkChance");
    floorAt(t.parkDwellMin, 0, "trafficParkDwellMin", "a duration");
    if (t.parkDwellMax < t.parkDwellMin)
    {
        ConfigRepair(w, "trafficParkDwellMax", t.parkDwellMax, t.parkDwellMin, "pinned to trafficParkDwellMin");
        t.parkDwellMax = t.parkDwellMin;
    }
    floorAt(t.wreckClearAfter, 0, "trafficWreckClearAfter", "a duration (0 = never)");

    // perception gate
    floorAt(t.exposeMargin, 0, "trafficExposeMargin", "a distance");
    floorAt(t.despawnDeferMax, 0, "trafficDespawnDeferMax", "a duration (0 = no defer)");

    // convoy discipline
    floorAt(t.combatStaleAfter, 0, "trafficCombatStaleAfter", "a duration");
    floorAt(t.combatHoldMax, 0, "trafficCombatHoldMax", "a duration (0 = gate off)");
    floorAt(t.bailCombatWindow, 0, "trafficBailCombatWindow", "a duration (0 = never)");

    // danger response: 0 (and below) = off
    floorAt(t.dangerRadius, 0, "trafficDangerRadius", "a distance (0 = danger response off)");
    floorAt(t.dangerCloseRadius, 0, "trafficDangerCloseRadius", "a distance");
    if (t.dangerCloseRadius > t.dangerRadius)
    {
        ConfigRepair(w, "trafficDangerCloseRadius", t.dangerCloseRadius, t.dangerRadius,
                     "the close band lives inside the reaction band");
        t.dangerCloseRadius = t.dangerRadius;
    }
    floorAt(t.dangerCooldown, 0, "trafficDangerCooldown", "a duration");
    floorAt(t.dangerTtl, 0, "trafficDangerTtl", "a duration");
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

bool Traffic::IsActive() const
{
    return _tuning.enabled && ZoneRegistry::Instance().IsActive();
}

int Traffic::Count(int kind) const
{
    int n = 0;
    for (int i = 0; i < _entries.Size(); i++)
    {
        if (kind < 0 || _entries[i].kind == kind)
        {
            n++;
        }
    }
    return n;
}

int Traffic::CountParked() const
{
    int n = 0;
    for (int i = 0; i < _entries.Size(); i++)
    {
        const TrafficEntry& e = _entries[i];
        if (e.kind == TKCiv && (e.state == TSParking || e.state == TSDwelling || e.state == TSDeparting))
        {
            n++;
        }
    }
    return n;
}

Transport* Traffic::EntryVehicle(int i) const
{
    if (i < 0 || i >= _entries.Size())
    {
        return nullptr;
    }
    return _entries[i].vehicle;
}

Transport* Traffic::EntryEscort(const Transport* veh) const
{
    if (!veh)
    {
        return nullptr;
    }
    for (int i = 0; i < _entries.Size(); i++)
    {
        if (_entries[i].vehicle.GetLink() == veh)
        {
            return _entries[i].escort;
        }
    }
    return nullptr;
}

const char* Traffic::SpawnFailureName(int failure)
{
    switch (failure)
    {
        case TSFNone:
            return "none";
        case TSFNoRoute:
            return "noRoute";
        case TSFZoneMissing:
            return "zoneMissing";
        case TSFNoRoadNet:
            return "noRoadNet";
        case TSFNoRoadSpots:
            return "noRoadSpots";
        case TSFNoSpawnPoint:
            return "noSpawnPoint";
        case TSFNoCivVehicles:
            return "noCivVehicles";
        case TSFNoCivClass:
            return "noCivClass";
        case TSFNoFaction:
            return "noFaction";
        case TSFNoCrewClass:
            return "noCrewClass";
        case TSFConvoyRungs:
            return "convoyRungs";
        case TSFGroupBudget:
            return "groupBudget";
        case TSFHullCreate:
            return "hullCreate";
        case TSFDriverSeat:
            return "driverSeat";
        case TSFLiveBudget:
            return "liveBudget";
        default:
            return "unknown";
    }
}

bool Traffic::FindEntry(const Transport* veh, TrafficKind& kind, int& originIndex, int& destIndex,
                        TrafficState& state) const
{
    if (!veh)
    {
        return false;
    }
    for (int i = 0; i < _entries.Size(); i++)
    {
        const TrafficEntry& e = _entries[i];
        if (e.vehicle.GetLink() == veh || e.escort.GetLink() == veh)
        {
            kind = e.kind;
            originIndex = e.originIndex;
            destIndex = e.destIndex;
            state = e.state;
            return true;
        }
    }
    return false;
}

bool Traffic::EntryDest(const Transport* veh, Vector3& out) const
{
    if (!veh)
    {
        return false;
    }
    for (int i = 0; i < _entries.Size(); i++)
    {
        const TrafficEntry& e = _entries[i];
        if (e.vehicle.GetLink() == veh || e.escort.GetLink() == veh)
        {
            out = e.dest;
            return true;
        }
    }
    return false;
}

bool Traffic::IsTrafficGroup(const AIGroup* grp, int kind) const
{
    if (!grp)
    {
        return false;
    }
    for (int i = 0; i < _entries.Size(); i++)
    {
        const TrafficEntry& e = _entries[i];
        if (e.group.GetLink() == grp && (kind < 0 || e.kind == kind))
        {
            return true;
        }
    }
    return false;
}

const char* Traffic::KindName(int kind)
{
    switch (kind)
    {
        case TKCiv:
            return "civ";
        case TKPatrol:
            return "patrol";
        case TKConvoy:
            return "convoy";
        default:
            return "all";
    }
}

int Traffic::KindFromName(const char* name)
{
    if (!name)
    {
        return -1;
    }
    if (stricmp(name, "civ") == 0)
    {
        return TKCiv;
    }
    if (stricmp(name, "patrol") == 0)
    {
        return TKPatrol;
    }
    if (stricmp(name, "convoy") == 0)
    {
        return TKConvoy;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// events
// ---------------------------------------------------------------------------

void Traffic::SetEventHandler(TrafficEventType type, RString handler)
{
    if (type < 0 || type >= NTrafficEventTypes)
    {
        return;
    }
    _handlers[type] = handler;
}

RString Traffic::GetEventHandler(TrafficEventType type) const
{
    if (type < 0 || type >= NTrafficEventTypes)
    {
        return RString();
    }
    return _handlers[type];
}

int Traffic::EventTypeFromName(const char* name)
{
    if (!name)
    {
        return -1;
    }
    if (stricmp(name, "spawned") == 0)
    {
        return TESpawned;
    }
    if (stricmp(name, "despawned") == 0)
    {
        return TEDespawned;
    }
    if (stricmp(name, "commandeered") == 0)
    {
        return TECommandeered;
    }
    if (stricmp(name, "arrived") == 0)
    {
        return TEArrived;
    }
    if (stricmp(name, "driverKilled") == 0)
    {
        return TEDriverKilled;
    }
    if (stricmp(name, "parked") == 0)
    {
        return TEParked;
    }
    if (stricmp(name, "departed") == 0)
    {
        return TEDeparted;
    }
    if (stricmp(name, "bailed") == 0)
    {
        return TEBailed;
    }
    if (stricmp(name, "panicked") == 0)
    {
        return TEPanicked;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// pure logic (unit-tested)
// ---------------------------------------------------------------------------

float Traffic::ConvoyChance(const TrafficTuning& tuning, float warLevel)
{
    float over = warLevel - 1.0f;
    if (over < 0)
    {
        over = 0;
    }
    float chance = tuning.convoyChance * (1.0f + tuning.convoyWarScale * over);
    if (chance < 0)
    {
        chance = 0;
    }
    if (chance > ConvoyChanceCap)
    {
        chance = ConvoyChanceCap;
    }
    return chance;
}

// time-of-day trapezoid: civNightScale outside [dayStart, dayEnd], a linear
// ramp just inside each edge, 1 on the plateau between the ramps
static float DayTrapezoid(float dayFraction, const TrafficTuning& tuning)
{
    if (dayFraction <= tuning.dayStart || dayFraction >= tuning.dayEnd)
    {
        return tuning.civNightScale;
    }
    float s = 1.0f;
    float rise = (dayFraction - tuning.dayStart) / Traffic::DayRampFraction;
    if (rise < s)
    {
        s = rise;
    }
    float fall = (tuning.dayEnd - dayFraction) / Traffic::DayRampFraction;
    if (fall < s)
    {
        s = fall;
    }
    return tuning.civNightScale + (1.0f - tuning.civNightScale) * s;
}

void Traffic::ModulationFactors(const TrafficModulationInput& in, const TrafficTuning& tuning, float& civScale,
                                float& patrolScale)
{
    civScale = DayTrapezoid(in.dayFraction, tuning);
    patrolScale = 1.0f;

    // alert on the civ route origin: RED empties the roads, YELLOW thins
    // them; either boosts the patrols
    if (in.originAlertCiv >= ASRed)
    {
        civScale = 0;
    }
    else if (in.originAlertCiv == ASYellow)
    {
        civScale *= AlertYellowCivScale;
    }
    if (in.originAlertCiv >= ASYellow)
    {
        patrolScale *= 1.0f + tuning.alertPatrolBoost;
    }

    // curfew: an occupied origin, after dark, late in the war.  Darkness is
    // NightEffect, not the wall clock, so curfew and the AI headlights agree
    // on what "night" is.
    if (in.warLevel >= tuning.curfewWarLevel && in.nightEffect > CurfewNightEffect && in.originOccupied)
    {
        civScale = 0;
        patrolScale *= tuning.curfewPatrolBoost;
    }

    // rain thins the civilians
    civScale *= 1.0f - tuning.rainCivFade * in.rain;

    if (civScale < 0)
    {
        civScale = 0;
    }
    if (civScale > 1)
    {
        civScale = 1;
    }
    if (patrolScale < 0)
    {
        patrolScale = 0;
    }
}

// one modulated band: chance * scale kept inside [0,1] so the roll shifting
// below stays exact
static float ScaledChance(float chance, float scale)
{
    float c = chance * scale;
    if (c < 0)
    {
        c = 0;
    }
    if (c > 1)
    {
        c = 1;
    }
    return c;
}

int Traffic::DecideSpawn(const TrafficDecisionInput& in, const TrafficTuning& tuning)
{
    if (!in.enabled || !tuning.enabled || !in.playerValid)
    {
        return -1;
    }
    float roll = in.roll;
    // rarest first; each eligible kind consumes its band of the roll
    if (in.hasConvoyRoute && in.liveConvoys < tuning.maxConvoys)
    {
        float chance = ConvoyChance(tuning, in.warLevel);
        if (roll < chance)
        {
            return TKConvoy;
        }
        roll -= chance;
    }
    if (in.hasPatrolRoute && in.livePatrols < tuning.maxPatrols)
    {
        float chance = ScaledChance(tuning.patrolChance, in.patrolScale);
        if (roll < chance)
        {
            return TKPatrol;
        }
        roll -= chance;
    }
    if (in.hasCivRoute && in.liveCiv < tuning.maxCiv)
    {
        if (roll < ScaledChance(tuning.civChance, in.civScale))
        {
            return TKCiv;
        }
    }
    return -1;
}

bool Traffic::ShouldDespawn(float playerDistSq, const TrafficTuning& tuning)
{
    float edge = tuning.radius + tuning.despawnHysteresis;
    return playerDistSq > edge * edge;
}

bool Traffic::ShouldDespawn(float playerDistSq, const TrafficEffectiveBand& band)
{
    return playerDistSq > Square(band.despawnEdge);
}

TrafficEffectiveBand Traffic::ConfigBand(const TrafficTuning& tuning)
{
    TrafficEffectiveBand b;
    b.minSpawn = tuning.minSpawnDist;
    b.radius = tuning.radius;
    b.despawnEdge = tuning.radius + tuning.despawnHysteresis;
    b.closeHold = tuning.minSpawnDist;
    return b;
}

TrafficEffectiveBand Traffic::EffectiveBand(const TrafficTuning& tuning, float objectsZ, bool lightsOn, float horizontZ)
{
    // the cull that actually hides things: the object mesh cull, raised to
    // the night light bound when the vehicle would show headlights (lights
    // draw out to horizontZ + NightLightCullMargin, farther than the mesh)
    float cull = objectsZ;
    if (lightsOn)
    {
        float lightCull = horizontZ + NightLightCullMargin;
        if (lightCull > cull)
        {
            cull = lightCull;
        }
    }
    float safe = cull + tuning.exposeMargin;
    TrafficEffectiveBand b = ConfigBand(tuning);
    if (safe > b.minSpawn)
    {
        b.minSpawn = safe;
    }
    // a pushed-out floor first NARROWS the band (the radius and despawn edge
    // stay at their config values, preserving the pre-#53 behaviour at the
    // daytime default view distance); the band only widens once less than a
    // usable width remains above the floor - never past the config width,
    // never past a road-scan radius (candidates come from SpawnScanRadius
    // scans, a thinner annulus starves the spawn pick), and never empty, or
    // high view distances get zero traffic
    float width = tuning.radius - tuning.minSpawnDist;
    if (width < 0)
    {
        width = 0;
    }
    if (width > SpawnScanRadius)
    {
        width = SpawnScanRadius;
    }
    if (b.minSpawn + width > b.radius)
    {
        b.radius = b.minSpawn + width;
    }
    // the despawn edge follows the (possibly widened) band so a fresh spawn
    // at the band cap is never instantly beyond it, and never sits inside
    // the always-safe distance
    b.despawnEdge = b.radius + tuning.despawnHysteresis;
    if (b.despawnEdge < safe)
    {
        b.despawnEdge = safe;
    }
    return b;
}

bool Traffic::CanExposeSpawn(float dist2, bool losBlocked, bool inFrustum, const TrafficEffectiveBand& band)
{
    return dist2 >= Square(band.minSpawn) || losBlocked || !inFrustum;
}

bool Traffic::CanExposeDespawn(float dist2, bool losBlocked, bool inFrustum, const TrafficEffectiveBand& band)
{
    if (inFrustum)
    {
        // never delete out of the player's forward view: even a car the
        // terrain hides right now is one crest away from being missed
        return false;
    }
    if (dist2 < Square(band.closeHold))
    {
        // inside the config minSpawnDist an idling engine is audible even
        // hidden: the pre-#53 close-range hold, kept
        return false;
    }
    // the distance leg is the imperceptibility bound (band.minSpawn: past
    // the cull + margin nothing is drawn), NOT the far-despawn edge - an
    // in-band ending (arrival, stall, linger) must be able to tear down on
    // open terrain once the car is beyond draw range, or invisible lingerers
    // pin the spawn caps
    return losBlocked || dist2 >= Square(band.minSpawn);
}

// origin eligibility per kind
static bool OriginEligible(int kind, const TrafficZoneCandidate& z)
{
    switch (kind)
    {
        case TKCiv:
            return z.isCity;
        case TKPatrol:
            return z.occupierOwned;
        case TKConvoy:
            return z.occupierOwned && !z.isCity;
        default:
            return false;
    }
}

static bool DestEligible(int kind, const TrafficZoneCandidate& z)
{
    switch (kind)
    {
        case TKCiv:
            return z.isCity;
        case TKPatrol:
        case TKConvoy:
            return z.occupierOwned;
        default:
            return false;
    }
}

static int PickDest(int kind, const AutoArray<TrafficZoneCandidate>& zones, int originIndex, float roll)
{
    const TrafficZoneCandidate* origin = nullptr;
    for (int i = 0; i < zones.Size(); i++)
    {
        if (zones[i].index == originIndex)
        {
            origin = &zones[i];
            break;
        }
    }
    if (!origin)
    {
        return -1;
    }
    AutoArray<int> preferred;
    AutoArray<int> fallback;
    for (int i = 0; i < zones.Size(); i++)
    {
        const TrafficZoneCandidate& z = zones[i];
        if (z.index == originIndex || !DestEligible(kind, z))
        {
            continue;
        }
        // a car never drives across the sea (Malden's Southeast Compound is
        // an island of its own: its patrols and convoys stalled at the shore)
        if (origin->landmass >= 0 && z.landmass >= 0 && z.landmass != origin->landmass)
        {
            continue;
        }
        if (kind == TKCiv)
        {
            float d2 = Dist2DSq(z.x, z.z, origin->x, origin->z);
            if (d2 >= Square(Traffic::CivRouteMinDist) && d2 <= Square(Traffic::CivRouteMaxDist))
            {
                preferred.Add(z.index);
            }
            else
            {
                fallback.Add(z.index);
            }
        }
        else
        {
            preferred.Add(z.index);
        }
    }
    const AutoArray<int>& pool = preferred.Size() > 0 ? preferred : fallback;
    if (pool.Size() == 0)
    {
        return -1;
    }
    int pick = toIntFloor(roll * pool.Size());
    if (pick < 0)
    {
        pick = 0;
    }
    if (pick >= pool.Size())
    {
        pick = pool.Size() - 1;
    }
    return pool[pick];
}

bool Traffic::PickRoute(int kind, const AutoArray<TrafficZoneCandidate>& zones, float playerX, float playerZ,
                        const TrafficTuning& tuning, float roll, int& originIndex, int& destIndex, int originZone,
                        const TrafficEffectiveBand* band)
{
    originIndex = -1;
    destIndex = -1;
    if (kind < 0 || kind >= NTrafficKinds)
    {
        return false;
    }
    if (roll < 0)
    {
        roll = 0;
    }
    if (roll >= 1.0f)
    {
        roll = 0.999999f;
    }
    if (originZone >= 0)
    {
        // pinned origin (force spawn): only the destination is rolled
        for (int i = 0; i < zones.Size(); i++)
        {
            if (zones[i].index == originZone && OriginEligible(kind, zones[i]))
            {
                destIndex = PickDest(kind, zones, originZone, roll);
                if (destIndex >= 0)
                {
                    originIndex = originZone;
                    return true;
                }
            }
        }
        return false;
    }

    // origins: eligible zones within the player radius (the live band's when
    // the perception gate pushed it out - the origin gate, the spawn band and
    // the despawn edge must move together), each of which must have at least
    // one destination
    AutoArray<int> origins;
    float r2 = Square(band ? band->radius : tuning.radius);
    for (int i = 0; i < zones.Size(); i++)
    {
        const TrafficZoneCandidate& z = zones[i];
        if (!OriginEligible(kind, z))
        {
            continue;
        }
        if (Dist2DSq(z.x, z.z, playerX, playerZ) > r2)
        {
            continue;
        }
        if (PickDest(kind, zones, z.index, 0.0f) < 0)
        {
            continue;
        }
        origins.Add(z.index);
    }
    if (origins.Size() == 0)
    {
        return false;
    }
    float scaled = roll * origins.Size();
    int pick = toIntFloor(scaled);
    if (pick >= origins.Size())
    {
        pick = origins.Size() - 1;
    }
    float destRoll = scaled - (float)pick; // the fractional part re-rolls the destination
    originIndex = origins[pick];
    destIndex = PickDest(kind, zones, originIndex, destRoll);
    return destIndex >= 0;
}

int Traffic::SelectSpawnPoint(const AutoArray<Vector3>& roadPts, Vector3Par playerPos, const TrafficTuning& tuning)
{
    int best = -1;
    float bestD2 = -1;
    float minD2 = Square(tuning.minSpawnDist);
    float maxD2 = Square(tuning.radius);
    for (int i = 0; i < roadPts.Size(); i++)
    {
        float d2 = Dist2DSq(roadPts[i], playerPos);
        if (d2 < minD2 || d2 > maxD2)
        {
            continue;
        }
        if (d2 > bestD2)
        {
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}

int Traffic::SelectSpawnPoint(const AutoArray<Vector3>& roadPts, Vector3Par playerPos, const TrafficTuning& tuning,
                              const TrafficEffectiveBand& band, const AutoArray<TrafficExposeObs>* obs,
                              const Vector3* originPos, bool preferOrigin)
{
    int best = -1;
    int bestTier = -1;
    float bestD2 = -1;
    // the CONFIG minSpawnDist stays a hard floor - a close spawn is audible
    // even unseen; the cap and the exposure floor come from the live band
    float minD2 = Square(tuning.minSpawnDist);
    float maxD2 = Square(band.radius);
    float floor2 = Square(band.minSpawn);
    float origin2 = Square(AlibiOriginRadius);
    for (int i = 0; i < roadPts.Size(); i++)
    {
        float d2 = Dist2DSq(roadPts[i], playerPos);
        if (d2 < minD2 || d2 > maxD2)
        {
            continue;
        }
        TrafficExposeObs o;
        if (obs && i < obs->Size())
        {
            o = (*obs)[i];
        }
        // the exposure distance leg measures from the CAMERA when known (a
        // scripted camera can sit far from the player, and it is the viewer);
        // the band membership above stays the player's gameplay bubble
        float exposeD2 = o.camDist2 >= 0 ? o.camDist2 : d2;
        if (!CanExposeSpawn(exposeD2, o.losBlocked, o.inFrustum, band))
        {
            continue;
        }
        // tiered scoring (issue #53 T2): a pass that survives an immediate
        // turn-around (beyond the exposure floor, or terrain-hidden - both
        // hold whichever way the camera swings) beats a cone-only pass; an
        // in-zone candidate beats both for the kinds that plausibly pull out
        // of their own base.  Farthest from the player within a tier.
        int tier = (exposeD2 >= floor2 || o.losBlocked) ? 1 : 0;
        if (preferOrigin && originPos && Dist2DSq(roadPts[i], *originPos) <= origin2)
        {
            tier += 2;
        }
        if (tier > bestTier || (tier == bestTier && d2 > bestD2))
        {
            bestTier = tier;
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}

int Traffic::SelectAlibiPoint(const AutoArray<Vector3>& roadPts, Vector3Par playerPos, Vector3Par originPos,
                              const TrafficTuning& tuning, const AutoArray<TrafficExposeObs>* obs)
{
    int best = -1;
    int bestTier = -1;
    float bestD2 = -1;
    float minD2 = Square(tuning.minSpawnDist); // still the audible hard floor
    float origin2 = Square(AlibiOriginRadius);
    for (int i = 0; i < roadPts.Size(); i++)
    {
        if (Dist2DSq(roadPts[i], originPos) > origin2)
        {
            continue; // the alibi only works inside the town
        }
        float d2 = Dist2DSq(roadPts[i], playerPos);
        if (d2 < minD2)
        {
            continue;
        }
        // a curb pull-out is plausible even watched, so visibility only
        // ranks: hidden (terrain or cone) over visible, then farthest
        TrafficExposeObs o;
        if (obs && i < obs->Size())
        {
            o = (*obs)[i];
        }
        int tier = (o.losBlocked || !o.inFrustum) ? 1 : 0;
        if (tier > bestTier || (tier == bestTier && d2 > bestD2))
        {
            bestTier = tier;
            bestD2 = d2;
            best = i;
        }
    }
    return best;
}

int Traffic::ScaleCap(int cap, float effRadius, float configRadius)
{
    if (cap <= 0 || configRadius <= 0 || effRadius <= configRadius)
    {
        return cap; // identity at (or below) the config band; 0 stays "never"
    }
    int scaled = toIntFloor((float)cap * (effRadius / configRadius) + 0.5f);
    return scaled > cap ? scaled : cap;
}

bool Traffic::StallExpired(float stalledSeconds, const TrafficTuning& tuning)
{
    return tuning.stallTimeout > 0 && stalledSeconds >= tuning.stallTimeout;
}

TrafficBlockedAction Traffic::DecideBlocked(float stalledSeconds, int retries, bool nearStopped,
                                            const TrafficTuning& tuning)
{
    if (tuning.stallTimeout <= 0 || !nearStopped || retries >= MaxBlockedRetries)
    {
        return TBlockNone;
    }
    float threshold = tuning.stallTimeout * (float)(retries + 1) / 3.0f;
    if (stalledSeconds < threshold)
    {
        return TBlockNone;
    }
    return retries == 0 ? TBlockRetryLeg : TBlockUTurn;
}

// ---------------------------------------------------------------------------
// danger response (civ danger response) - pure core
// ---------------------------------------------------------------------------

void Traffic::AddDangerEvent(AutoArray<TrafficDangerEvent>& buf, Vector3Par pos, float severity, bool playerCaused)
{
    // coalesce first: automatic fire must collapse into one refreshed
    // episode, not fill the ring one round at a time
    for (int i = 0; i < buf.Size(); i++)
    {
        if (Dist2DSq(buf[i].pos, pos) <= Square(DangerCoalesceRadius))
        {
            if (severity > buf[i].severity)
            {
                buf[i].severity = severity;
            }
            buf[i].playerCaused = buf[i].playerCaused || playerCaused;
            buf[i].age = 0; // the episode is fresh again
            return;
        }
    }
    TrafficDangerEvent e;
    e.pos = pos;
    e.severity = severity;
    e.playerCaused = playerCaused;
    e.age = 0;
    if (buf.Size() >= MaxDangerEvents)
    {
        // full ring: the oldest episode makes room
        int oldest = 0;
        for (int i = 1; i < buf.Size(); i++)
        {
            if (buf[i].age > buf[oldest].age)
            {
                oldest = i;
            }
        }
        buf[oldest] = e;
        return;
    }
    buf.Add(e);
}

void Traffic::AgeDangerEvents(AutoArray<TrafficDangerEvent>& buf, float dt, float ttl)
{
    for (int i = buf.Size() - 1; i >= 0; i--)
    {
        buf[i].age += dt;
        if (buf[i].age >= ttl)
        {
            buf.Delete(i);
        }
    }
}

int Traffic::NearestDanger(const AutoArray<TrafficDangerEvent>& buf, Vector3Par pos, float& outDist)
{
    int best = -1;
    float bestD2 = 0;
    for (int i = 0; i < buf.Size(); i++)
    {
        float d2 = Dist2DSq(buf[i].pos, pos);
        if (best < 0 || d2 < bestD2)
        {
            best = i;
            bestD2 = d2;
        }
    }
    outDist = best >= 0 ? sqrtf(bestD2) : -1.0f;
    return best;
}

float Traffic::DangerBandScale(float severity)
{
    float scale = sqrtf(severity > 0 ? severity : 0.0f);
    saturate(scale, DangerScaleMin, DangerScaleMax);
    return scale;
}

int Traffic::LoudestDanger(const AutoArray<TrafficDangerEvent>& buf, Vector3Par pos, float& outDist)
{
    // rank = (distance / bandScale)^2: how deep inside its own reaction
    // band each source sits, the same sqrt(severity) model
    // DecideDangerReaction bands with - a source is in band iff its rank
    // <= dangerRadius^2, so the loudest is in band whenever any source is
    int best = -1;
    float bestD2 = 0;
    float bestRank = 0;
    for (int i = 0; i < buf.Size(); i++)
    {
        float d2 = Dist2DSq(buf[i].pos, pos);
        float rank = d2 / Square(DangerBandScale(buf[i].severity));
        if (best < 0 || rank < bestRank)
        {
            best = i;
            bestD2 = d2;
            bestRank = rank;
        }
    }
    outDist = best >= 0 ? sqrtf(bestD2) : -1.0f;
    return best;
}

bool Traffic::DangerEscalates(float latchedSeverity, float severity)
{
    return latchedSeverity > 0 && severity >= latchedSeverity * DangerEscalationRatio;
}

bool Traffic::DangerLatchHolds(float cooldownLeft, bool cowering, float latchedSeverity, float severity)
{
    if (DangerEscalates(latchedSeverity, severity))
    {
        return false; // louder than what armed the latch: the decision re-opens
    }
    // a cowering car is latched for as long as it cowers (the clock never
    // re-rolls it against the same fight); anything else waits the cooldown
    return cowering || cooldownLeft > 0;
}

TrafficDangerReaction Traffic::DecideDangerReaction(float distance, float severity, int kind, TrafficState state,
                                                    float cooldownLeft, float roll, const TrafficTuning& tuning)
{
    if (tuning.dangerRadius <= 0 || severity <= 0 || kind != TKCiv || cooldownLeft > 0)
    {
        return TDRNone;
    }
    // TSStopping/TSExiting/TSPanicked arrive here only raw: the world layer
    // maps a pending surrender or a cowering car through DangerDecideState
    // first; everything else is eligible
    bool parked = state == TSParking || state == TSDwelling || state == TSDeparting;
    bool ended = state == TSStalled || state == TSLingering;
    bool driving = state == TSDriving || state == TSArrived;
    if (!parked && !ended && !driving)
    {
        return TDRNone;
    }
    float scale = DangerBandScale(severity);
    if (distance > tuning.dangerRadius * scale)
    {
        return TDRNone;
    }
    if (parked || ended)
    {
        // no live leg left to drive: the driver wants nothing more to do
        // with the car
        return TDRBail;
    }
    if (distance <= tuning.dangerCloseRadius * scale)
    {
        // point-blank: slam the brakes and duck, abandon the car outright,
        // or floor it back the way it came
        if (roll < DangerCloseCowerBand)
        {
            return TDRCower;
        }
        if (roll < DangerCloseBailBand)
        {
            return TDRBail;
        }
        return TDRUTurn;
    }
    // audible but not on top of the car: turn for home, speed past, or freeze
    if (roll < DangerFarUTurnBand)
    {
        return TDRUTurn;
    }
    if (roll < DangerFarRushBand && state != TSArrived)
    {
        // rushing is meaningless at the destination (the arrival ladder
        // overrides the same-leg re-issue): an arrived car freezes instead
        return TDRRush;
    }
    return TDRCower;
}

float Traffic::DangerSeverityFromAudible(float audibleFire)
{
    // the one-constant recalibration point: DangerRifleAudibleFire is the
    // audibleFire that reads as severity 1 (CfgAmmo magnitudes are not
    // readable offline; the in-game probe retunes the constant, nothing
    // else moves)
    return audibleFire * (1.0f / DangerRifleAudibleFire);
}

float Traffic::DangerSeverityFromBlast(bool explosive, float indirectHit, float indirectHitRange)
{
    // ExplosionDammage runs for EVERY projectile impact (ShotShell ground
    // and object hits included), not just detonations: only a real
    // explosive with meaningful indirect damage registers an episode
    if (!explosive || indirectHit * indirectHitRange < DangerBlastPowerMin)
    {
        return 0;
    }
    return DangerExplosionSeverity;
}

bool Traffic::WreckDangerLive(float wreckAge, const TrafficTuning& tuning)
{
    return tuning.dangerTtl > 0 && wreckAge < tuning.dangerTtl * WreckDangerTtlScale;
}

const char* Traffic::DangerReactionName(int reaction)
{
    switch (reaction)
    {
        case TDRCower:
            return "cower";
        case TDRUTurn:
            return "uturn";
        case TDRRush:
            return "rush";
        case TDRBail:
            return "bail";
        default:
            return "none";
    }
}

bool Traffic::DecidePark(float roll, const TrafficTuning& tuning)
{
    return DecidePark(roll, 0, tuning);
}

bool Traffic::DecidePark(float roll, int parked, const TrafficTuning& tuning)
{
    // the parked census (issue #55): a town at its parked cap keeps its
    // through-traffic flowing - the roll loses and the arrival ladder
    // (re-leg / linger / despawn) takes the car instead
    if (parked >= tuning.maxParked)
    {
        return false;
    }
    return tuning.parkChance > 0 && roll < tuning.parkChance;
}

bool Traffic::ReleasedStale(float age, const TrafficTuning& tuning)
{
    return tuning.wreckClearAfter > 0 && age >= tuning.wreckClearAfter;
}

bool Traffic::KeepLoadedReleased(bool hullLoaded, int bodiesLoaded, bool groupLoaded)
{
    return hullLoaded || bodiesLoaded > 0 || groupLoaded;
}

TrafficState Traffic::LoadedParkState(TrafficState saved, bool driverSeated)
{
    switch (saved)
    {
        case TSParking:
            return driverSeated ? TSParking : TSDwelling;
        case TSDwelling:
            return driverSeated ? TSParking : TSDwelling; // seated dweller = degenerate row, re-park
        case TSDeparting:
            // on foot: re-dwell - the get-in flags cannot be assumed to have
            // survived the load, so the depart transition re-issues them
            return driverSeated ? TSDeparting : TSDwelling;
        case TSLingering:
            // the crew never dismounts while lingering, so seated is the
            // invariant; an on-foot driver is a degenerate row - restart it
            // driving and let the shared guards reconcile it
            return driverSeated ? TSLingering : TSDriving;
        default:
            return saved;
    }
}

TrafficEndAction Traffic::ArrivedEndAction(bool despawnSafe, int legs, int maxLegs, bool escaping)
{
    if (despawnSafe)
    {
        return TEndDespawn; // unobserved: the pre-#53 semantics unchanged
    }
    if (legs < maxLegs || escaping)
    {
        return TEndReLeg; // the player is watching: drive on to another zone
    }
    return TEndLinger; // legs spent: pull over and wait to be unobserved
}

TrafficEndAction Traffic::StalledEndAction(bool despawnSafe, int kind)
{
    if (despawnSafe)
    {
        return TEndDespawn;
    }
    // the walk-off machinery is single-driver-shaped (the commandeer bail);
    // patrol and convoy crews stay seated instead of dismounting sentries
    return kind == TKCiv ? TEndAbandon : TEndLinger;
}

TrafficCombatGate Traffic::CombatGateAction(bool inCombat, float sinceDisclosed, float heldTime,
                                            const TrafficTuning& tuning)
{
    if (tuning.combatHoldMax <= 0)
    {
        return TCGClear; // gate disabled
    }
    // negative = a raw Time underflow slipped past the world layer's
    // never-disclosed mapping: treat as stale, never as recent
    if (!inCombat && (sinceDisclosed < 0 || sinceDisclosed >= tuning.combatStaleAfter))
    {
        return TCGClear; // the episode is over: nothing hot, nothing recent
    }
    if (heldTime >= tuning.combatHoldMax)
    {
        // bounded escape: the budget stays spent until the episode clears,
        // so an exhausted gate never flips back to holding
        return TCGExhausted;
    }
    return TCGHold;
}

bool Traffic::ConvoyBailTriggered(bool escortExisted, bool escortDead, float sinceDisclosed,
                                  const TrafficTuning& tuning)
{
    if (!escortExisted || !escortDead)
    {
        return false;
    }
    // a quiet loss (a crash, a hit long forgotten) is not a rout; negative
    // sinceDisclosed (a raw Time underflow for never-disclosed) is not recent
    return tuning.bailCombatWindow > 0 && sinceDisclosed >= 0 && sinceDisclosed <= tuning.bailCombatWindow;
}

TrafficCrewDisposal Traffic::CrewDisposal(bool personDead, bool seated)
{
    if (personDead)
    {
        return TCDBody; // only the actual dead ride the bodies table
    }
    return seated ? TCDDismountFlee : TCDFlee;
}

// ---------------------------------------------------------------------------
// the live-AI budget gate (round 3 A, OFFSCREEN-CONTRACT.md section 6)
// ---------------------------------------------------------------------------

int Traffic::SpawnBodiesMax(int kind)
{
    switch (kind)
    {
        case TKCiv:
            return 1; // the driver
        case TKPatrol:
            return 3; // driver, gunner on a turret, one passenger on a cargo hull
        case TKConvoy:
            return 7; // the truck's three, the escort's driver, gunner and two riflemen
        default:
            return 0;
    }
}

int Traffic::BudgetVerdict(bool forced, const LiveCensus& census, int bodies, int groups, const ZoneTuning& zoneTuning)
{
    if (forced)
    {
        return 0; // test levers place deliberately, as they bypass the chance roll
    }
    return SimBudgetAdmit(census, bodies, groups, zoneTuning);
}

bool Traffic::AdmitAmbientSpawn(int kind, const LiveCensus& census, const ZoneTuning& zoneTuning)
{
    const int bodies = SpawnBodiesMax(kind);
    const int bits = BudgetVerdict(false, census, bodies, SpawnGroups, zoneTuning);
    if (bits == 0)
    {
        return true;
    }
    _diag.skippedBudget++;
    if (bits & SBLiveBodies)
    {
        _diag.skippedBudgetBodies++;
    }
    if (bits & SBSideGroups)
    {
        _diag.skippedBudgetGroups++;
    }
    // the coroner's line names the verdict (gmTrafficDiag), but it is not a
    // failed attempt: the road is silent by design until there is room
    _diag.lastFailKind = kind;
    _diag.lastFail = TSFLiveBudget;
    _diag.lastFailDetail = (bits & SBLiveBodies) ? "budgetLiveBodies" : "budgetSideGroups";
    if (_budgetWarnAge >= BudgetWarnInterval)
    {
        _budgetWarnAge = 0;
        _diag.budgetWarnings++;
        LOG_WARN(Core,
                 "Traffic: {} spawn skipped for the live-AI budget (live AI {}+{}/{}, side groups {}+{}/{}); {} "
                 "ambient spawns skipped so far, next WARN in {:.0f}s at the earliest",
                 KindName(kind), census.liveTotal, bodies, zoneTuning.budgetLiveBodies, census.sideGroups, SpawnGroups,
                 zoneTuning.budgetSideGroups, _diag.skippedBudget, BudgetWarnInterval);
    }
    return false;
}

bool Traffic::SetTuneValue(const char* key, float value)
{
    if (!key)
    {
        return false;
    }
    auto prob = [](float v) { return v < 0 ? 0.0f : (v > 1 ? 1.0f : v); };
    auto cap = [](float v) { return v < 0 ? 0 : toInt(v); };
    if (stricmp(key, "interval") == 0)
    {
        _tuning.interval = value < 0.5f ? 0.5f : value; // the config floor
    }
    else if (stricmp(key, "civChance") == 0)
    {
        _tuning.civChance = prob(value);
    }
    else if (stricmp(key, "patrolChance") == 0)
    {
        _tuning.patrolChance = prob(value);
    }
    else if (stricmp(key, "convoyChance") == 0)
    {
        _tuning.convoyChance = prob(value);
    }
    else if (stricmp(key, "parkChance") == 0)
    {
        _tuning.parkChance = prob(value);
    }
    else if (stricmp(key, "maxCiv") == 0)
    {
        _tuning.maxCiv = cap(value);
    }
    else if (stricmp(key, "maxPatrols") == 0)
    {
        _tuning.maxPatrols = cap(value);
    }
    else if (stricmp(key, "maxConvoys") == 0)
    {
        _tuning.maxConvoys = cap(value);
    }
    else if (stricmp(key, "maxParked") == 0)
    {
        _tuning.maxParked = cap(value);
    }
    else
    {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// world-touching internals (engine path only)
// ---------------------------------------------------------------------------

void Traffic::BuildZoneCandidates(AutoArray<TrafficZoneCandidate>& out) const
{
    out.Clear();
    const ZoneRegistry& registry = ZoneRegistry::Instance();
    RString occ = registry.OccupierSide();
    for (int i = 0; i < registry.NZones(); i++)
    {
        const ZoneRecord* z = registry.GetZone(i);
        if (!z)
        {
            continue;
        }
        TrafficZoneCandidate c;
        c.index = i;
        c.x = z->pos.X();
        c.z = z->pos.Z();
        c.isCity = stricmp(z->type, "CITY") == 0;
        c.occupierOwned = stricmp(z->owner, occ) == 0;
        c.landmass = RoadRoute::Landmass(z->pos);
        out.Add(c);
    }
}

int Traffic::DestForOrigin(int kind, const AutoArray<TrafficZoneCandidate>& zones, int originIndex, float roll) const
{
    return PickDest(kind, zones, originIndex, roll);
}

// every unlocked road link centre within SpawnScanRadius of the zone centre,
// with the link's travel direction (unit, either sign).  The survey itself
// runs once per origin zone per mission (issue #55: the roads have not moved
// since the island rose from the sea); only the lock filter is re-read,
// because stopped hulls lock their links and wrecks unlock when cleared.
bool Traffic::CollectRoadSpots(int zoneIndex, Vector3Par center, AutoArray<Vector3>& pts,
                               AutoArray<Vector3>& dirs) const
{
    pts.Clear();
    dirs.Clear();
    if (!GRoadNet || !GLandscape)
    {
        return false;
    }
    const RoadNet* net = GRoadNet;
    if (_roadCacheNet != net)
    {
        // a different road net (a world change without a Clear, or the
        // first survey): every cached pointer is dead
        _roadCache.Clear();
        _roadCacheNet = net;
    }
    const RoadSpotCache* cache = nullptr;
    RoadSpotCache once;
    if (zoneIndex >= 0)
    {
        for (int i = 0; i < _roadCache.Size(); i++)
        {
            const RoadSpotCache& c = _roadCache[i];
            if (c.zoneIndex == zoneIndex && Dist2DSq(c.center, center) < 1.0f)
            {
                cache = &c;
                break;
            }
        }
        if (!cache)
        {
            RoadSpotCache fresh;
            fresh.zoneIndex = zoneIndex;
            fresh.center = center;
            SurveyRoadSpots(center, fresh);
            int idx = _roadCache.Add(fresh);
            cache = &_roadCache[idx];
        }
    }
    else
    {
        SurveyRoadSpots(center, once);
        cache = &once;
    }
    for (int i = 0; i < cache->links.Size(); i++)
    {
        if (cache->links[i]->IsLocked())
        {
            continue; // dynamic: a stopped hull or a wreck sits on this link right now
        }
        pts.Add(cache->pts[i]);
        dirs.Add(cache->dirs[i]);
    }
    return pts.Size() > 0;
}

// the one-time survey: every road link centre within SpawnScanRadius of
// center (locked or not - the lock state is the caller's per-use filter)
void Traffic::SurveyRoadSpots(Vector3Par center, RoadSpotCache& out) const
{
    out.links.Clear();
    out.pts.Clear();
    out.dirs.Clear();
    if (!GRoadNet || !GLandscape)
    {
        return;
    }
    const float r2 = Square(SpawnScanRadius);
    int cells = toIntCeil(SpawnScanRadius * InvLandGrid);
    int cx = toIntFloor(center.X() * InvLandGrid);
    int cz = toIntFloor(center.Z() * InvLandGrid);
    for (int zz = cz - cells; zz <= cz + cells; zz++)
    {
        for (int xx = cx - cells; xx <= cx + cells; xx++)
        {
            if (!InRange(zz, xx))
            {
                continue;
            }
            const RoadList& list = GRoadNet->GetRoadList(xx, zz);
            for (int i = 0; i < list.Size(); i++)
            {
                const RoadLink* link = list[i];
                if (!link)
                {
                    continue;
                }
                Vector3 c = link->GetCenter();
                if (Dist2DSq(c, center) > r2)
                {
                    continue;
                }
                Vector3 dir = VForward;
                if (link->NConnections() >= 2)
                {
                    const Vector3* con = link->PosConnections();
                    Vector3 d = con[1] - con[0];
                    d[1] = 0;
                    if (d.SquareSize() > 1e-4f)
                    {
                        dir = d.Normalized();
                    }
                }
                out.links.Add(link);
                out.pts.Add(c);
                out.dirs.Add(dir);
            }
        }
    }
}

// mirrors VehCreate (GameStateExtWorld.cpp) minus the script-value parsing;
// the hull is oriented along dir and dropped on the road surface
Transport* Traffic::CreateTrafficVehicle(RString type, Vector3Par where, Vector3Par dir) const
{
    if (!GWorld || !GLandscape)
    {
        return nullptr;
    }
    Ref<Entity> veh = NewNonAIVehicle(type, nullptr);
    if (!veh)
    {
        return nullptr;
    }
    Transport* transport = dyn_cast<Transport>(veh.GetRef());
    if (!transport)
    {
        LOG_WARN(Core, "Traffic: class '{}' is not a Transport - skipped", (const char*)type);
        return nullptr;
    }
    if (veh->GetNonAIType()->IsKindOf(GWorld->Preloaded(VTypeStatic)))
    {
        return nullptr;
    }

    Vector3 pos = where;
    Vector3 normal = VUp;
    if (AIUnit::FindFreePosition(pos, normal, false, transport))
    {
        float dx, dz;
        pos[1] = GLOB_LAND->RoadSurfaceYAboveWater(pos[0], pos[2]);
        GLOB_LAND->SurfaceYAboveWater(pos[0], pos[2], &dx, &dz);
        normal = Vector3(-dx, 1, -dz);
    }
    Vector3 heading = dir;
    heading[1] = 0;
    if (heading.SquareSize() < 1e-4f)
    {
        heading = VForward;
    }

    Matrix3 orient;
    Matrix4 transform;
    transform.SetPosition(pos);
    orient.SetUpAndDirection(normal, heading.Normalized());
    transform.SetOrientation(orient);

    veh->PlaceOnSurface(transform);
    veh->SetTransform(transform);
    veh->Init(transform);

    GWorld->AddVehicle(veh);
    if (GWorld->GetMode() == GModeNetware)
    {
        GetNetworkManager().CreateVehicle(veh, VLTVehicle, "", -1);
    }
    return transport;
}

// the shared Guerrilla group helper (ZoneRegistry.hpp) on the side's center,
// created on demand - mirrors GroupCreate (GameStateExtWorldConfig.cpp:693)
AIGroup* Traffic::CreateTrafficGroup(const char* sideName) const
{
    return CreateSideGroup(EnsureSideCenter(sideName));
}

// create one crewman in grp next to the hull and seat him; null when the
// class refused to materialize or the seat was refused
Person* Traffic::CreateCrewman(AIGroup* grp, RString type, Vector3Par near, Transport* veh, int position) const
{
    if (!grp || type.GetLength() == 0)
    {
        return nullptr;
    }
    // snapshot so the new unit can be told apart
    AIUnit* before[MAX_UNITS_PER_GROUP];
    for (int i = 0; i < MAX_UNITS_PER_GROUP; i++)
    {
        before[i] = grp->UnitWithID(i + 1);
    }
    ::CreateUnit(grp, type, near, RString(), 0.5f, RankPrivate);
    AIUnit* unit = nullptr;
    for (int i = 0; i < MAX_UNITS_PER_GROUP; i++)
    {
        AIUnit* u = grp->UnitWithID(i + 1);
        if (u && u != before[i])
        {
            unit = u;
            break;
        }
    }
    if (!unit)
    {
        return nullptr;
    }
    Person* person = unit->GetPerson();
    if (!person)
    {
        return nullptr;
    }
    if (veh)
    {
        if (!::NativeMoveIn(person, veh, (GetInPosition)position))
        {
            // seat refused: the body stays on foot next to the hull (the
            // caller decides whether that is acceptable)
            return person;
        }
    }
    return person;
}

// the one route leg.  Behaviour/speed/formation are set on the group, then
// a Command::Move goes to the DRIVERS through IssueCommand - the doMove idiom
// (GameStateExtGrp.cpp VehMove, silent=true).  NOT an arcade waypoint and NOT
// AIGroup::Move: both deliver through SendCommand (the radio channel), and
// that never reached a seated crew in probes (the car sat with unitReady
// false and speed 0 forever), while the direct issue drove at once.  CARELESS
// / SAFE keep the unit path planner on the road net (AIUnit::CreatePath ->
// CreateRoadPath when !IsCautious); gunners and cargo stay seated because
// only the drivers are addressed.
void Traffic::IssueRoute(TrafficEntry& e, Vector3Par dest, int combatMode, int speedMode, bool column)
{
    AIGroup* grp = e.group;
    if (!grp)
    {
        return;
    }
    grp->SetCombatModeMajor((CombatMode)combatMode);
    if (grp->MainSubgroup())
    {
        grp->MainSubgroup()->SetSpeedMode((SpeedMode)speedMode);
        if (column)
        {
            grp->MainSubgroup()->SetFormation(AI::FormColumn);
        }
    }
    Command cmd;
    cmd._message = Command::Move;
    cmd._destination = dest;
    cmd._discretion = Command::Undefined;
    cmd._context = Command::CtxMission;
    cmd._id = grp->GetNextCmdId();
    PackedBoolArray drivers;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (!unit)
        {
            continue;
        }
        Transport* in = unit->GetVehicleIn();
        if (in && in->DriverBrain() == unit)
        {
            drivers.Set(u, true);
        }
    }
    grp->IssueCommand(cmd, drivers);
    // IssueCommand pulled the addressed drivers (and, via AddUnitWithCargo,
    // their whole crews) into a command subgroup; a fresh one constructs as
    // FormWedge + SpeedNormal, so the MainSubgroup settings above never
    // reach a crew that was split off - every convoy, from its first leg.
    // Apply them to the subgroup the drivers actually live in, so convoys
    // really drive SpeedLimited in column (FormationPilot's follow branch
    // then tails GetFormationPrevious with the don't-overtake clamp).
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        if (!drivers.Get(u))
        {
            continue;
        }
        AIUnit* unit = grp->UnitWithID(u + 1);
        AISubgroup* sub = unit ? unit->GetSubgroup() : nullptr;
        if (!sub || sub == grp->MainSubgroup())
        {
            continue; // main already set above
        }
        sub->SetSpeedMode((SpeedMode)speedMode);
        if (column)
        {
            sub->SetFormation(AI::FormColumn);
        }
    }
    GetNetworkManager().UpdateObject(grp);
    e.dest = dest;
}

// Seated-man deletion (the CounterAttack EngineOps idiom, 37e24ba).
// ::DeleteVehicle only flags a man sitting in a vehicle: he stays in the
// world's out-vehicle list, which never purges deleted entries, so every
// crewman, rider or corpse deleted in his seat lived on as an invisible
// object (and was written into every save).  Every traffic deletion of a
// person therefore moves him out of his seat first (no sound, where the hull
// stands; the caller deletes him and the hull unseen), and every hull
// deletion empties its seats first.

// the seat test against one hull
static bool SitsIn(const Person* person, const Transport* veh)
{
    if (!person || !veh)
    {
        return false;
    }
    if (veh->Driver() == person || veh->Gunner() == person || veh->Commander() == person)
    {
        return true;
    }
    const ManCargo& cargo = veh->GetManCargo();
    for (int m = 0; m < cargo.Size(); m++)
    {
        if (cargo[m] == person)
        {
            return true;
        }
    }
    return false;
}

// the hull a man sits in: his brain's vehicle, else (a corpse whose brain is
// gone still sits in his seat) the first of the candidate hulls holding him
static Transport* SeatHull(Person* person, Transport* const* hulls, int nHulls)
{
    AIUnit* unit = person ? person->Brain() : nullptr;
    Transport* veh = unit ? unit->GetVehicleIn() : nullptr;
    if (veh && SitsIn(person, veh))
    {
        return veh;
    }
    for (int h = 0; h < nHulls; h++)
    {
        if (SitsIn(person, hulls[h]))
        {
            return hulls[h];
        }
    }
    return nullptr;
}

static void LeaveSeat(Person* person, Transport* veh)
{
    if (!person || !veh || !person->IsLocal())
    {
        return;
    }
    const Matrix4 at = veh->WorldTransform();
    if (veh->Driver() == person)
    {
        veh->GetOutDriver(at, false);
    }
    else if (veh->Gunner() == person)
    {
        veh->GetOutGunner(at, false);
    }
    else if (veh->Commander() == person)
    {
        veh->GetOutCommander(at, false);
    }
    else
    {
        veh->GetOutCargo(person, at, false);
    }
}

// delete one traffic person (living or dead), out of his seat first
static void DeleteTrafficPerson(Person* person, Transport* const* hulls = nullptr, int nHulls = 0)
{
    if (!person)
    {
        return;
    }
    LeaveSeat(person, SeatHull(person, hulls, nHulls));
    if (person->IsLocal())
    {
        ::DeleteVehicle(person);
    }
    else
    {
        GetNetworkManager().AskForDeleteVehicle(person);
    }
}

// delete a traffic hull with its seats emptied first: the dead, the
// brainless and members of the traffic group 'own' are deleted with it; any
// other living man (somebody else who climbed in) only steps out, which is
// what the engine's own hull deletion does for him
static void DeleteTrafficHull(Transport* veh, AIGroup* own)
{
    if (!veh)
    {
        return;
    }
    AutoArray<Person*> seated;
    Person* seats[3] = {veh->Driver(), veh->Gunner(), veh->Commander()};
    for (int s = 0; s < 3; s++)
    {
        if (seats[s])
        {
            seated.Add(seats[s]);
        }
    }
    const ManCargo& cargo = veh->GetManCargo();
    for (int m = 0; m < cargo.Size(); m++)
    {
        if (cargo[m])
        {
            seated.Add(cargo[m]);
        }
    }
    for (int i = 0; i < seated.Size(); i++)
    {
        Person* person = seated[i];
        AIUnit* unit = person->Brain();
        if (unit && unit->IsAnyPlayer())
        {
            LeaveSeat(person, veh);
            continue;
        }
        bool ours = !unit || person->IsDammageDestroyed() || (own && unit->GetGroup() == own);
        if (ours)
        {
            DeleteTrafficPerson(person, &veh, 1);
        }
        else
        {
            LeaveSeat(person, veh);
        }
    }
    ::DeleteVehicle(veh);
}

// extra crew (gunner / cargo / escort seats): a refused seat leaves a body on
// foot next to the hull that no route ever addresses - delete it instead
static void SeatOrDelete(Person* person, Transport* veh)
{
    if (!person)
    {
        return;
    }
    AIUnit* unit = person->Brain();
    if (!unit || unit->GetVehicleIn() != veh)
    {
        DeleteTrafficPerson(person, &veh, 1);
    }
}

bool Traffic::SpawnEntry(int kind, int originIndex, int destIndex, Vector3Par playerPos, Transport*& outVeh,
                         AutoArray<TrafficEventRecord>& fired, bool forced, TrafficSpawnFailure& why)
{
    outVeh = nullptr;
    why = TSFNone;
    ZoneRegistry& registry = ZoneRegistry::Instance();
    const ZoneRecord* origin = registry.GetZone(originIndex);
    const ZoneRecord* dest = registry.GetZone(destIndex);
    if (!origin || !dest)
    {
        why = TSFZoneMissing;
        return false;
    }
    if (!GRoadNet)
    {
        why = TSFNoRoadNet;
        return false;
    }

    // road placement near the origin, inside the player band
    AutoArray<Vector3> pts;
    AutoArray<Vector3> dirs;
    if (!CollectRoadSpots(originIndex, origin->pos, pts, dirs))
    {
        why = TSFNoRoadSpots;
        return false;
    }
    int spot;
    bool alibi = false;
    if (forced)
    {
        // gmTrafficForceSpawn: config band, no perception gate (mirrors the
        // chance-roll bypass - the tests spawn deliberately close)
        spot = SelectSpawnPoint(pts, playerPos, _tuning);
    }
    else
    {
        AutoArray<TrafficExposeObs> obs;
        BuildExposeObs(pts, playerPos, obs);
        // patrols/convoys prefer a point inside their origin zone (a car
        // appearing inside its own base is a plausible birth, watched or not)
        spot = SelectSpawnPoint(pts, playerPos, _tuning, _percept.band, &obs, &origin->pos, kind != TKCiv);
        if (spot < 0 && kind == TKCiv)
        {
            // alibi fallback (issue #53 T2): the origin town is near the
            // player and no hidden point exists - spawn PARKED at a curb
            // inside the town and pull out via the depart machinery (the
            // machinery is civ-shaped: the steal watch reads any gunner as
            // a theft, so the military kinds skip the fallback)
            spot = SelectAlibiPoint(pts, playerPos, origin->pos, _tuning, &obs);
            alibi = spot >= 0;
        }
    }
    if (spot < 0)
    {
        why = TSFNoSpawnPoint;
        return false;
    }
    Vector3 spawnPos = pts[spot];
    Vector3 destPt = GRoadNet->GetNearestRoadPoint(dest->pos);
    // face the way that leads toward the destination (an alibi car is parked
    // at the curb - its destination is re-rolled at the pull-out, so the
    // road direction as scanned is the honest heading)
    Vector3 heading = dirs[spot];
    if (!alibi)
    {
        Vector3 toDest = destPt - spawnPos;
        toDest[1] = 0;
        if (heading.DotProduct(toDest) < 0)
        {
            heading = -heading;
        }
    }

    // classes ---------------------------------------------------------------
    RString hullType;
    RString escortType;
    RString crewType;
    const char* sideName = nullptr;
    const float warLevel = OccupierForces::Instance().OccupierWarLevel();
    RString occ = registry.OccupierSide();
    if (kind == TKCiv)
    {
        AutoArray<RString> civVehicles;
        registry.FactionCivVehicles("CIV", civVehicles);
        if (civVehicles.Size() == 0)
        {
            why = TSFNoCivVehicles; // no civilian hulls in this data package: civ traffic inert
            return false;
        }
        int pick = toIntFloor(GRandGen.RandomValue() * civVehicles.Size());
        if (pick >= civVehicles.Size())
        {
            pick = civVehicles.Size() - 1;
        }
        hullType = civVehicles[pick];
        int nClasses = atoi((const char*)registry.FactionValue("CIV", "civClassCount"));
        if (nClasses > 0)
        {
            int c = toIntFloor(GRandGen.RandomValue() * nClasses) + 1;
            if (c > nClasses)
            {
                c = nClasses;
            }
            char key[32];
            snprintf(key, sizeof(key), "civClass%d", c);
            crewType = registry.FactionValue("CIV", key);
        }
        if (crewType.GetLength() == 0)
        {
            why = TSFNoCivClass; // no civ driver class
            return false;
        }
        sideName = "CIV";
    }
    else
    {
        const FactionRecord* f = registry.FindFactionForSide(occ);
        if (!f || f->vehicles.Size() == 0)
        {
            why = TSFNoFaction;
            return false;
        }
        crewType = registry.FactionTierClass(occ, warLevel);
        if (crewType.GetLength() == 0)
        {
            why = TSFNoCrewClass;
            return false;
        }
        if (kind == TKPatrol)
        {
            hullType = f->vehicles[0]; // the light rung, war-level independent
        }
        else
        {
            if (f->vehicles.Size() < 2)
            {
                why = TSFConvoyRungs; // convoy needs a truck rung and an escort rung
                return false;
            }
            hullType = f->vehicles[1];
            escortType = f->vehicles[0];
        }
        sideName = occ;
    }

    // group + hull(s) + crew ------------------------------------------------
    AIGroup* grp = CreateTrafficGroup(sideName);
    if (!grp)
    {
        // the register of names is full (MaxGroups on this side's center);
        // the coroner's line (RecordSpawnFailure) says how much of it the
        // roadside remains still hold
        why = TSFGroupBudget;
        return false;
    }
    Transport* veh = CreateTrafficVehicle(hullType, spawnPos, heading);
    if (!veh)
    {
        grp->RemoveFromCenter();
        why = TSFHullCreate;
        LOG_WARN(Core, "Traffic: could not create hull '{}' for {} traffic", (const char*)hullType, KindName(kind));
        return false;
    }
    Vector3 footPos = spawnPos + heading * 4.0f;
    Person* driver = CreateCrewman(grp, crewType, footPos, veh, GIPDriver);
    if (!driver || veh->Driver() != driver)
    {
        // no driver = no traffic; tear the hull down again
        DeleteCrew(grp);
        grp->RemoveFromCenter();
        DeleteTrafficHull(veh, grp);
        why = TSFDriverSeat;
        LOG_WARN(Core, "Traffic: could not seat a '{}' driver into '{}'", (const char*)crewType, (const char*)hullType);
        return false;
    }
    Transport* escort = nullptr;
    if (kind == TKCiv)
    {
        // the kill ledger: the same expression civilians.sqs attaches to town
        // civilians, so a road murder writes the same [victim, killer, pos,
        // zoneIdx] tuple
        if (_handlers[TEDriverKilled].GetLength() > 0)
        {
            driver->AddEventHandler(EEKilled, _handlers[TEDriverKilled]);
        }
    }
    else
    {
        // minimal military crew: gunner when the hull has a turret, one
        // passenger when it has cargo
        if (veh->Type()->HasGunner())
        {
            SeatOrDelete(CreateCrewman(grp, crewType, footPos, veh, GIPGunner), veh);
        }
        if (veh->Type()->HasCargo())
        {
            SeatOrDelete(CreateCrewman(grp, crewType, footPos, veh, GIPCargo), veh);
        }
        if (kind == TKConvoy)
        {
            // escort behind the truck, its own driver + gunner, same group
            Vector3 escortPos = spawnPos - heading * 14.0f;
            escort = CreateTrafficVehicle(escortType, escortPos, heading);
            if (escort)
            {
                SeatOrDelete(CreateCrewman(grp, crewType, escortPos + heading * 4.0f, escort, GIPDriver), escort);
                if (escort->Type()->HasGunner())
                {
                    SeatOrDelete(CreateCrewman(grp, crewType, escortPos + heading * 4.0f, escort, GIPGunner), escort);
                }
                // 1-2 cargo riflemen, so the combat dismount (AIGroup::
                // Disclose orders unloadInCombat cargo out) has bodies to
                // fight with; gated on the hull actually having cargo seats
                int riflemen = escort->GetMaxManCargo();
                if (riflemen > 2)
                {
                    riflemen = 2;
                }
                for (int c = 0; c < riflemen; c++)
                {
                    SeatOrDelete(CreateCrewman(grp, crewType, escortPos + heading * 4.0f, escort, GIPCargo), escort);
                }
                if (!escort->Driver())
                {
                    DeleteTrafficHull(escort, grp); // its seated gunner and riflemen go with it
                    escort = nullptr;
                }
            }
        }
    }

    TrafficEntry e;
    e.kind = (TrafficKind)kind;
    e.state = TSDriving;
    e.vehicle = veh;
    e.escort = escort;
    e.group = grp;
    e.driver = driver;
    e.originZone = origin->name;
    e.destZone = dest->name;
    e.originIndex = originIndex;
    e.destIndex = destIndex;
    e.legs = 1;
    e.lastPos = veh->Position();
    if (alibi)
    {
        // parked at the curb, about to leave: enter the 911b724 depart
        // machinery directly.  destIndex is pinned to the ORIGIN so the
        // depart transition (which advances origin := dest and rolls a fresh
        // destination FROM it) departs from the town the car is actually in
        e.state = TSDeparting;
        e.stateTime = 0;
        e.destIndex = originIndex;
        e.destZone = origin->name;
        e.dest = spawnPos;
    }
    else
    {
        int combat = kind == TKCiv ? CMCareless : CMSafe;
        int speed = kind == TKPatrol ? SpeedNormal : SpeedLimited;
        IssueRoute(e, destPt, combat, speed, kind == TKConvoy);
    }
    _entries.Add(e);
    outVeh = veh;

    TrafficEventRecord ev;
    ev.type = TESpawned;
    ev.kind = kind;
    ev.originIndex = originIndex;
    ev.destIndex = destIndex;
    ev.vehicle = veh;
    ev.driver = driver;
    fired.Add(ev);
    _diag.spawned++;
    _lastLogged[kind] = TSFNone; // the next failure of this kind is news again
    LOG_INFO(Core, "Traffic: spawned {} '{}' {} -> {}", KindName(kind), (const char*)hullType,
             (const char*)origin->name, (const char*)dest->name);
    return true;
}

// the coroner sits (issue #55): every failed attempt leaves one line of
// explanation - in the diag block for gmTrafficDiag, and in the log once per
// distinct verdict per kind (a stuck verdict repeating every pass would be
// noise; a new verdict is news).  The group-budget line also reports how
// much of the register the roadside remains and walkers still hold.
void Traffic::RecordSpawnFailure(int kind, TrafficSpawnFailure why, const char* detail)
{
    if (why == TSFNone)
    {
        return;
    }
    _diag.failed++;
    _diag.lastFailKind = kind;
    _diag.lastFail = why;
    _diag.lastFailDetail = detail ? detail : "";
    if (kind < 0 || kind >= NTrafficKinds || _lastLogged[kind] == why)
    {
        return;
    }
    _lastLogged[kind] = why;
    if (why == TSFGroupBudget)
    {
        int heldByRemains = 0;
        for (int i = 0; i < _released.Size(); i++)
        {
            if (_released[i].group.GetLink())
            {
                heldByRemains++;
            }
        }
        LOG_WARN(Core,
                 "Traffic: no {} traffic - {} ({}); the side's group register is full: {} live entries, {} "
                 "released hulls still holding a group, {} fleeing walkers",
                 KindName(kind), SpawnFailureName(why), (const char*)_diag.lastFailDetail, _entries.Size(),
                 heldByRemains, _fleeing.Size());
        return;
    }
    LOG_INFO(Core, "Traffic: no {} traffic - {} ({})", KindName(kind), SpawnFailureName(why),
             (const char*)_diag.lastFailDetail);
}

// delete every body of a traffic group (mirrors GarrisonCache::DespawnGarrison)
void Traffic::DeleteCrew(AIGroup* grp) const
{
    if (!grp)
    {
        return;
    }
    AutoArray<Person*> bodies;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (!unit)
        {
            continue;
        }
        Person* person = unit->GetPerson();
        if (person)
        {
            bodies.Add(person);
        }
    }
    for (int b = 0; b < bodies.Size(); b++)
    {
        DeleteTrafficPerson(bodies[b]); // a seated man (or corpse) leaves his seat first
    }
}

static void IssueSoloMove(AIGroup* grp, AIUnit* unit, Vector3 tgt); // defined with the park logic below

void Traffic::DespawnEntry(int index, const char* reason, bool keepHull, AutoArray<TrafficEventRecord>& fired)
{
    if (index < 0 || index >= _entries.Size())
    {
        return;
    }
    TrafficEntry e = _entries[index];
    _entries.Delete(index);

    AIGroup* grp = e.group;
    Transport* veh = e.vehicle;
    Transport* escort = e.escort;
    // a violent end (wreck, murdered crew, a bail under fire) is
    // player-caused in practice - ambient traffic has no other enemies - and
    // its remains get the longer memory (issue #53 T4); the quiet releases
    // (abandon, script release) stay ambient set dressing
    bool violent = strcmp(reason, "destroyed") == 0 || strcmp(reason, "crewDead") == 0 || strcmp(reason, "bailed") == 0;
    if (violent && e.kind != TKCiv)
    {
        // a wiped patrol or convoy is an alert stimulus: queue for the
        // AlertMachine tick (ConsumeAmbushes), which floors the attributed
        // zone's knowledge and points its lastKnown at the wreck ("bailed"
        // qualifies too - a convoy only bails after losing its escort to
        // recent combat)
        TrafficAmbush am;
        am.pos = veh ? veh->Position() : e.lastPos;
        am.kind = e.kind;
        am.originZone = e.originZone;
        _ambushes.Add(am);
    }
    if (keepHull)
    {
        // the hull (and whatever is left of the crew) outlives the entry;
        // cleanup deletes it once the player is far, unless somebody boarded
        ReleasedEntry r;
        r.vehicle = veh;
        r.group = grp;
        r.playerCaused = violent;
        if (grp)
        {
            // revoke standing re-board orders once, for both hulls - a
            // crewman dismounted from the ESCORT must not be ordered back
            // aboard either
            if (veh)
            {
                grp->UnassignVehicle(veh);
            }
            if (escort)
            {
                grp->UnassignVehicle(escort);
            }
            for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
            {
                AIUnit* unit = grp->UnitWithID(u + 1);
                if (!unit || !unit->GetPerson())
                {
                    continue;
                }
                Person* person = unit->GetPerson();
                Transport* seat = unit->GetVehicleIn();
                TrafficCrewDisposal d = CrewDisposal(person->IsDammageDestroyed(), seat != nullptr);
                if (d == TCDBody)
                {
                    r.bodies.Add(person);
                    continue;
                }
                // a LIVING person (a park-state driver on foot, or a seated
                // survivor of the truck's end) must not be filed as a
                // corpse - ReleasedEntry::bodies is deleted wholesale.  Hand
                // him to the fleeing table, which respects life, with a walk
                // away from the (likely burning) hull; a seated survivor
                // steps out first
                unit->OrderGetIn(false);
                unit->AllowGetIn(false);
                if (d == TCDDismountFlee)
                {
                    unit->DoGetOut(seat, false);
                }
                Transport* hull = seat ? seat : veh;
                if (hull)
                {
                    Vector3 away = person->Position() - hull->Position();
                    away[1] = 0;
                    if (away.SquareSize() < 1e-2f)
                    {
                        away = -hull->Direction();
                        away[1] = 0;
                    }
                    if (away.SquareSize() < 1e-2f)
                    {
                        away = VForward;
                    }
                    IssueSoloMove(grp, unit, person->Position() + away.Normalized() * (2.0f * ParkWanderRadius));
                }
                FleeingDriver fd;
                fd.person = person;
                fd.group = grp;
                fd.age = 0;
                _fleeing.Add(fd);
            }
        }
        _released.Add(r);
        if (escort)
        {
            ReleasedEntry r2;
            r2.vehicle = escort;
            r2.playerCaused = violent;
            _released.Add(r2);
        }
    }
    else
    {
        DeleteCrew(grp);
        if (grp && grp->NUnits() == 0)
        {
            grp->RemoveFromCenter();
        }
        // seats emptied first (a corpse no longer in the group still sits)
        DeleteTrafficHull(veh, grp);
        DeleteTrafficHull(escort, grp);
    }

    TrafficEventRecord ev;
    ev.type = TEDespawned;
    ev.kind = e.kind;
    ev.originIndex = e.originIndex;
    ev.destIndex = e.destIndex;
    ev.reason = reason;
    fired.Add(ev);
    LOG_INFO(Core, "Traffic: despawned {} ({})", KindName(e.kind), reason);
}

static bool DriverAlive(const Traffic* /*self*/, Transport* veh)
{
    if (!veh)
    {
        return false;
    }
    Person* d = veh->Driver();
    return d && !d->IsDammageDestroyed();
}

// seconds since the group's last AIGroup::Disclose.  Never disclosed is
// TIME_MIN, where raw Time subtraction underflows to a large NEGATIVE float
// (and asserts in debug builds) - map it to huge-positive = stale instead
static float SinceDisclosed(const AIGroup* grp)
{
    if (!grp)
    {
        return 1e9f;
    }
    Foundation::Time disc = grp->GetDisclosed();
    if (disc == TIME_MIN)
    {
        return 1e9f;
    }
    return Glob.time - disc;
}

// brake the whole crew to a stop: Stop to every unit (the doStop idiom, like
// VehStop silent) + SpeedLimited; shared by the park roll, the encounter
// stops (surrender, roadblock) and the linger transition
void Traffic::IssueGroupStop(AIGroup* grp)
{
    if (!grp)
    {
        return;
    }
    Command cmd;
    cmd._message = Command::Stop;
    cmd._discretion = Command::Undefined;
    cmd._context = Command::CtxMission;
    cmd._id = grp->GetNextCmdId();
    PackedBoolArray all;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        if (grp->UnitWithID(u + 1))
        {
            all.Set(u, true);
        }
    }
    grp->IssueCommand(cmd, all);
    if (grp->MainSubgroup())
    {
        grp->MainSubgroup()->SetSpeedMode(SpeedLimited);
    }
}

TrafficDangerReaction Traffic::DecideEntryDanger(const TrafficEntry& e, Transport* veh,
                                                 const AutoArray<TrafficDangerEvent>& sources, bool atDest, int& src)
{
    src = -1;
    if (e.kind != TKCiv || sources.Size() == 0)
    {
        return TDRNone;
    }
    float dangerDist = -1;
    src = LoudestDanger(sources, veh->Position(), dangerDist);
    if (src < 0 || DangerLatchHolds(e.dangerCooldown, e.state == TSPanicked, e.latchSeverity, sources[src].severity))
    {
        return TDRNone;
    }
    return DecideDangerReaction(dangerDist, sources[src].severity, e.kind, DangerDecideState(e.state, atDest), 0.0f,
                                GRandGen.RandomValue(), _tuning);
}

bool Traffic::ApplyDangerReaction(int index, TrafficDangerReaction react, TrafficDangerEvent source, bool /*atDest*/,
                                  AutoArray<TrafficEventRecord>& fired)
{
    TrafficEntry& e = _entries[index];
    Transport* veh = e.vehicle;
    bool cowering = e.state == TSPanicked;
    bool wasStopping = e.state == TSStopping || e.state == TSExiting;
    // a reaction ends any roadblock wait; one that lands on an armed
    // encounter (or a pending surrender) takes it over until it clears
    e.encounter.laneWait = false;
    e.encounter.laneClear = -1;
    if (e.encounter.choice != EncNone || wasStopping)
    {
        e.encounter.dangerOwned = true;
    }
    e.dangerCooldown = _tuning.dangerCooldown;
    e.latchSeverity = source.severity;
    if (cowering)
    {
        LOG_INFO(Core, "Traffic: cowering civ car escalates to {}", DangerReactionName(react));
    }
    Vector3 dangerPos = source.pos;
    TrafficEventRecord ev;
    ev.type = TEPanicked;
    ev.kind = e.kind;
    ev.originIndex = e.originIndex;
    ev.destIndex = e.destIndex;
    ev.vehicle = veh;
    ev.driver = e.driver;
    if (react == TDRBail)
    {
        // the driver brakes, abandons the car and runs from the danger; the
        // panicked event precedes the abandon's despawned one.  The hull
        // keeps the at-gunpoint memory only when the player's own fire
        // forced the bail (the commandeer-bail precedent: playerCaused = the
        // player made this happen, intact hull or not)
        ev.reason = DangerReactionName(TDRBail);
        fired.Add(ev);
        IssueGroupStop(e.group); // brake before the bail, the commandeer shape
        AbandonEntry(index, "panicked", fired, false, &dangerPos, source.playerCaused);
        LOG_INFO(Core, "Traffic: civ driver panicked and bailed");
        return true;
    }
    if (react == TDRUTurn)
    {
        // the blocked-recovery U-turn at flee pace: swap the endpoints and
        // run for home; an unresolvable origin downgrades to the cower
        const ZoneRecord* back = e.originIndex >= 0 ? ZoneRegistry::Instance().GetZone(e.originIndex) : nullptr;
        if (back && GRoadNet)
        {
            int backIndex = e.originIndex;
            RString backZone = e.originZone;
            e.originIndex = e.destIndex;
            e.originZone = e.destZone;
            e.destIndex = backIndex;
            e.destZone = backZone;
            e.legs++;
            e.state = TSDriving;
            e.stateTime = 0;
            // a panic U-turn is a fresh leg: the stall clock and the blocked
            // retries restart with it, the depart/re-leg convention
            e.stallTime = 0;
            e.blockedRetries = 0;
            IssueRoute(e, GRoadNet->GetNearestRoadPoint(back->pos), CMCareless, SpeedFull, false);
            // the TEDeparted convention: destIdx = the NEW destination
            ev.originIndex = e.originIndex;
            ev.destIndex = e.destIndex;
            LOG_INFO(Core, "Traffic: civ car panicked, U-turning to {}", (const char*)backZone);
        }
        else
        {
            react = TDRCower;
        }
    }
    if (react == TDRRush)
    {
        // same leg, floored; the fresh command restarts the stall clock, and
        // a cowering car (or a pending surrender, which must leave
        // TSStopping or the encounter sub-tick would still bail it) is back
        // on the road (the rush is never rolled for TSArrived, so TSDriving
        // is the state it stopped from).  Whether a CMCareless driver really
        // accelerates is probe-gated (see DangerFarRushBand)
        if (cowering || wasStopping)
        {
            e.state = TSDriving;
            e.stateTime = 0;
            e.blockedRetries = 0;
            e.lastPos = veh->Position();
        }
        e.stallTime = 0;
        IssueRoute(e, e.dest, CMCareless, SpeedFull, false);
        LOG_INFO(Core, "Traffic: civ car panicked, speeding past");
    }
    else if (react == TDRCower)
    {
        IssueGroupStop(e.group);
        e.state = TSPanicked;
        e.stateTime = 0;
        e.stallTime = 0;
        LOG_INFO(Core, "Traffic: civ car panicked, cowering");
    }
    ev.reason = DangerReactionName(react);
    fired.Add(ev);
    return false;
}

void Traffic::UpdateEntries(Vector3Par playerPos, bool playerValid, float dt, AutoArray<TrafficEventRecord>& fired)
{
    AutoArray<TrafficZoneCandidate> zones;
    for (int i = _entries.Size() - 1; i >= 0; i--)
    {
        TrafficEntry& e = _entries[i];
        Transport* veh = e.vehicle;
        if (!veh)
        {
            DespawnEntry(i, "vanished", false, fired);
            continue;
        }
        if (veh->IsDammageDestroyed())
        {
            DespawnEntry(i, "destroyed", true, fired); // wreck stays until the player is far
            continue;
        }
        // the one-reaction-per-episode danger latch ticks in EVERY state
        // (cowering, commandeer-owned, parked, headless) on the pass clock:
        // 45 s means 45 s of sim time, however long the passes ran
        if (e.dangerCooldown > 0)
        {
            e.dangerCooldown -= dt;
            if (e.dangerCooldown < 0)
            {
                e.dangerCooldown = 0;
            }
        }
        // escort watch: the truck checks above have no eyes on the escort
        // hull.  An escort lost while the fight is still fresh breaks the
        // crew - they bail and the load is the player's for the taking (the
        // loot moment).  A quiet loss (a crash, a hit long forgotten) just
        // releases the escort hull and the truck drives on unescorted; its
        // dead crew stays with the shared group and is filed when the entry
        // itself ends.
        if (e.kind == TKConvoy)
        {
            Transport* esc = e.escort;
            bool escortDead = esc && (esc->IsDammageDestroyed() || !DriverAlive(this, esc));
            if (ConvoyBailTriggered(esc != nullptr, escortDead, SinceDisclosed(e.group), _tuning))
            {
                AbandonEntry(i, "bailed", fired, true);
                continue;
            }
            if (escortDead)
            {
                ReleasedEntry r;
                r.vehicle = esc;
                r.playerCaused = true; // a dead escort is a violent end
                // file the escort's own dead, still seated in it, with its
                // hull so the cleanup deletes them together (and the
                // boarded probe is not fooled by corpses); crew that died
                // outside stays with the group and is filed when the entry
                // itself ends
                Person* seats[3] = {esc->Driver(), esc->Gunner(), esc->Commander()};
                for (int s = 0; s < 3; s++)
                {
                    if (seats[s] && seats[s]->IsDammageDestroyed())
                    {
                        r.bodies.Add(seats[s]);
                    }
                }
                const ManCargo& cargo = esc->GetManCargo();
                for (int m = 0; m < cargo.Size(); m++)
                {
                    Person* p = cargo[m];
                    if (p && p->IsDammageDestroyed())
                    {
                        r.bodies.Add(p);
                    }
                }
                _released.Add(r);
                e.escort = nullptr;
            }
        }
        if (e.state == TSParking || e.state == TSDwelling || e.state == TSDeparting)
        {
            if (zones.Size() == 0)
            {
                BuildZoneCandidates(zones); // cheap, reused by the depart leg
            }
            UpdateParked(i, playerPos, playerValid, dt, zones, fired);
            // gates the DriverAlive check (driver is on foot), the stall
            // accrual/expiry (a parked car never moves), the arrival branch
            // (it sits inside arriveRadius permanently) and the shared
            // far-despawn (re-run inside UpdateParked)
            continue;
        }
        if (!DriverAlive(this, veh))
        {
            // road murder (or a crash): the hull is the player's for the
            // taking; bodies stay until the player is far
            DespawnEntry(i, "crewDead", true, fired);
            continue;
        }
        if (!playerValid)
        {
            continue;
        }
        float playerD2 = Dist2DSq(veh->Position(), playerPos);
        if (ShouldDespawn(playerD2, _percept.band))
        {
            if (GateDespawn(e, veh->Position(), playerD2, _tuning.radius + _tuning.despawnHysteresis, dt))
            {
                DespawnEntry(i, "far", false, fired);
                continue;
            }
        }
        else
        {
            // back inside the band: the defer budget is per-episode, stale
            // blocked seconds must not carry into a later wanted despawn
            e.exposeDefer = 0;
        }
        // danger-reaction tier (civ only).  One reaction per cooldown
        // episode, decided against the LOUDEST per-pass source (issue #55:
        // the one deepest inside its own band, so a nearer wreck no longer
        // shadows a grenade fight), and the latch yields to a danger that
        // escalates past the one it was armed against - a car that cowered
        // at a wreck still jumps at rifle fire.  A cowering car re-decides
        // for an escalation only, as the driving/arrived car it was; its
        // hold runs on below otherwise.  Armed encounters (issue #66): the
        // encounter sub-tick runs first and executes a fresh-danger takeover
        // itself (dangerOwned, the shared latch); here a pending surrender
        // (TSStopping) decides as the car it was, and every encounter row
        // consults the RING only - a player-caused wreck must not turn a
        // hold-up into a danger roll.  Escalations stay with this tier
        bool cowering = e.state == TSPanicked;
        bool atDest = Dist2DSq(veh->Position(), e.dest) <= Square(_tuning.arriveRadius);
        const AutoArray<TrafficDangerEvent>& sources =
            EncounterDangerRingOnly(e.encounter, e.state) ? _danger : _dangerNow;
        int src = -1;
        TrafficDangerReaction react = DecideEntryDanger(e, veh, sources, atDest, src);
        if (cowering && react == TDRNone)
        {
            // cower hold: braked with the crew ducked; drive on once the
            // hold ran out AND the ring has gone quiet nearby (a re-CHECK,
            // never a re-roll - the cooldown latch stops order ping-pong).
            // Deliberately the RING only, not the wreck sources: a static
            // wreck would pin the car (and the maxCiv cap) here forever
            e.stateTime += dt;
            if (e.stateTime >= DangerCowerHold)
            {
                float quietDist = -1;
                int near = NearestDanger(_danger, veh->Position(), quietDist);
                if (near < 0 || quietDist > _tuning.dangerRadius * DangerScaleMax)
                {
                    // resume where the trip left off; a car that cowered
                    // inside its arrival radius returns to TSArrived so the
                    // arrival ladder is not re-armed (no duplicate arrived
                    // event, no second park roll)
                    e.state = atDest ? TSArrived : TSDriving;
                    e.stateTime = 0;
                    e.stallTime = 0;
                    e.blockedRetries = 0;
                    e.lastPos = veh->Position();
                    if (!atDest)
                    {
                        IssueRoute(e, e.dest, CMCareless, SpeedLimited, false);
                    }
                }
            }
            continue; // no stall accrual, no arrival: a cowering car holds in place
        }
        if (react != TDRNone)
        {
            ApplyDangerReaction(i, react, sources[src], atDest, fired); // may remove the entry (the bail)
            continue;
        }
        if (e.state == TSStopping || e.state == TSExiting)
        {
            continue; // the encounter sub-tick owns the surrender delay and its call-off
        }
        if (e.encounter.laneWait)
        {
            // a deliberate roadblock wait (issue #66): no stall accrual, no
            // recovery, no arrival, no expiry - the sub-tick resumes the leg
            // once the lane clears
            e.lastPos = veh->Position();
            continue;
        }
        if (e.state == TSLingering)
        {
            // observed ending, parked in place with the crew seated: stable
            // set dressing, no defer timeout - tear down the moment the
            // player genuinely cannot perceive it (or, headless, is beyond
            // the old close-range hold)
            if (DespawnSafe(veh->Position(), playerD2, _tuning.minSpawnDist))
            {
                RString why = e.lingerReason.GetLength() > 0 ? e.lingerReason : RString("arrived");
                DespawnEntry(i, why, false, fired);
            }
            continue; // no stall accrual, no arrival re-trigger for a held car
        }

        // combat gate (convoy discipline under fire): while a patrol/convoy
        // group is fighting or was disclosed moments ago, the native AI owns
        // the vehicles - it halts, dismounts unloadInCombat cargo and fights,
        // and going cautious breaks convoy-follow into combat formation - so
        // the trip ladder below (stall accrual, arrival/stall endings,
        // re-legs) must neither issue orders over the fight nor tear it
        // down.  Bounded: a stale disclosure clears the gate, the hold
        // budget caps a pathologically hot group, and a dead crew never
        // reaches here (the destroyed/DriverAlive guards above run every
        // pass).  The far-despawn and its perception gate above stay live.
        if (e.kind == TKPatrol || e.kind == TKConvoy)
        {
            AIGroup* g = e.group;
            bool inCombat = g && g->GetCombatModeMinor() >= CMCombat;
            TrafficCombatGate gate = CombatGateAction(inCombat, SinceDisclosed(g), e.combatHold, _tuning);
            if (gate == TCGHold)
            {
                e.combatHold += dt;          // the pass clock, like stallTime
                e.lastPos = veh->Position(); // keep the stall baseline honest for the release
                continue;
            }
            if (gate == TCGClear)
            {
                e.combatHold = 0; // a fresh budget for the next episode
            }
            // TCGExhausted: still hot but the budget ran out - fall through,
            // the normal ladder is the bounded escape (a linger order landing
            // mid-fight beats a leaked entry)
        }

        // stall bookkeeping (never teleports)
        float moved2 = Dist2DSq(veh->Position(), e.lastPos);
        e.lastPos = veh->Position();
        if (moved2 < Square(StallMoveEpsilon))
        {
            e.stallTime += dt;
        }
        else
        {
            e.stallTime = 0;
            e.blockedRetries = 0; // a later blockage gets its own recovery attempts
            if (e.state == TSStalled)
            {
                e.state = TSDriving;
            }
        }

        float destD2 = Dist2DSq(veh->Position(), e.dest);
        if (destD2 <= Square(_tuning.arriveRadius))
        {
            if (e.state != TSArrived)
            {
                e.state = TSArrived;
                TrafficEventRecord ev;
                ev.type = TEArrived;
                ev.kind = e.kind;
                ev.originIndex = e.originIndex;
                ev.destIndex = e.destIndex;
                ev.vehicle = veh;
                fired.Add(ev);
                // civ arrival: roll park-vs-drive-on regardless of playerNear
                // (towns accumulate parked cars while the player is 300-1800 m
                // out - the stated payoff) against the parked census (issue
                // #55: at trafficMaxParked the roll loses and the road keeps
                // flowing); the losing roll and the other kinds fall through
                // to the pre-park code untouched.  An escaping driver (issue
                // #66) never parks with the gunman near: no roll at all
                AIGroup* pgrp = e.group;
                if (ArrivalParkEligible(e.kind, e.encounter.EscapeOwnsMovement()) && pgrp &&
                    DecidePark(GRandGen.RandomValue(), CountParked(), _tuning))
                {
                    // brake exactly like the commandeer stop
                    IssueGroupStop(pgrp);
                    e.state = TSParking;
                    e.stateTime = 0;
                    continue;
                }
            }
            // losing (or no) park roll: the observed-endings ladder (#53) -
            // unobserved teardown, re-leg while legs remain (or while an
            // escape owns the car, issue #66), else linger
            TrafficEndAction act = ArrivedEndAction(DespawnSafe(veh->Position(), playerD2, _tuning.minSpawnDist),
                                                    e.legs, _tuning.maxLegs, e.encounter.EscapeOwnsMovement());
            if (act == TEndDespawn)
            {
                DespawnEntry(i, "arrived", false, fired);
                continue;
            }
            if (act == TEndReLeg)
            {
                // the player is watching: drive on to another zone
                if (zones.Size() == 0)
                {
                    BuildZoneCandidates(zones);
                }
                int next = DestForOrigin(e.kind, zones, e.destIndex, GRandGen.RandomValue());
                const ZoneRecord* z = next >= 0 ? ZoneRegistry::Instance().GetZone(next) : nullptr;
                if (z && GRoadNet)
                {
                    e.originIndex = e.destIndex;
                    e.originZone = e.destZone;
                    e.destIndex = next;
                    e.destZone = z->name;
                    e.legs++;
                    e.state = TSDriving;
                    e.stallTime = 0;
                    e.blockedRetries = 0;
                    e.exposeDefer = 0; // the story continues: a fresh defer budget for the next ending
                    int combat = e.kind == TKCiv ? CMCareless : CMSafe;
                    int speed = RouteSpeed(e.kind, e.encounter.EscapeOwnsMovement());
                    IssueRoute(e, GRoadNet->GetNearestRoadPoint(z->pos), combat, speed, e.kind == TKConvoy);
                    continue;
                }
                // no destination left anywhere: fall through to the linger
                // ending rather than idling exposed in TSArrived
            }
            EnterLinger(e, "arrived");
            continue;
        }

        // blocked-reaction tier (before the expiry ladder): a car boxed in
        // mid-leg first re-plans the same leg - stopped hulls lock their
        // road links and the planner detours around locked links, so this
        // alone clears most blockages - then U-turns for home; only a car
        // that defeats both retries reaches the stallTimeout ladder, at the
        // unchanged timeout.  The speed guard keeps slow-but-moving cars
        // (crawling detours, queues behind a car that is recovering) out
        bool nearStopped = veh->Speed().SquareSize() < Square(BlockedSpeedEpsilon);
        TrafficBlockedAction blocked = DecideBlocked(e.stallTime, e.blockedRetries, nearStopped, _tuning);
        if (blocked != TBlockNone)
        {
            e.blockedRetries++;
            int combat = e.kind == TKCiv ? CMCareless : CMSafe;
            int speed = RouteSpeed(e.kind, e.encounter.EscapeOwnsMovement()); // an escape recovers at SpeedFull
            if (blocked == TBlockRetryLeg)
            {
                LOG_INFO(Core, "Traffic: {} blocked, re-planning its leg", KindName(e.kind));
                IssueRoute(e, e.dest, combat, speed, e.kind == TKConvoy);
                continue;
            }
            // TBlockUTurn: swap the endpoints and drive back where it came
            // from; a row whose origin no longer resolves just spends the
            // retry and leaves the expiry ladder to finish the story
            const ZoneRecord* back = e.originIndex >= 0 ? ZoneRegistry::Instance().GetZone(e.originIndex) : nullptr;
            if (back && GRoadNet)
            {
                int backIndex = e.originIndex;
                RString backZone = e.originZone;
                e.originIndex = e.destIndex;
                e.originZone = e.destZone;
                e.destIndex = backIndex;
                e.destZone = backZone;
                e.legs++;
                LOG_INFO(Core, "Traffic: {} still blocked, U-turning to {}", KindName(e.kind), (const char*)backZone);
                IssueRoute(e, GRoadNet->GetNearestRoadPoint(back->pos), combat, speed, e.kind == TKConvoy);
                continue;
            }
        }

        if (StallExpired(e.stallTime, _tuning))
        {
            e.state = TSStalled;
            TrafficEndAction act =
                StalledEndAction(DespawnSafe(veh->Position(), playerD2, _tuning.minSpawnDist), e.kind);
            if (act == TEndDespawn)
            {
                DespawnEntry(i, "stalled", false, fired);
                continue;
            }
            if (act == TEndAbandon)
            {
                // observed civ stall: the driver steps out, has a look and
                // walks off; the hull stays behind as set dressing
                AbandonEntry(i, "abandoned", fired);
                continue;
            }
            EnterLinger(e, "stalled");
            continue;
        }
    }
}

// one Move to a single unit through IssueCommand - the doMove idiom (never
// arcade waypoints / AIGroup::Move, which a seated or freshly seated crew
// ignores); shared by the dwell stroll and the steal walk-off
static void IssueSoloMove(AIGroup* grp, AIUnit* unit, Vector3 tgt)
{
    if (!grp || !unit)
    {
        return;
    }
    if (GLandscape)
    {
        float dx, dz;
        tgt[1] = GLOB_LAND->SurfaceYAboveWater(tgt[0], tgt[2], &dx, &dz);
    }
    Command mv;
    mv._message = Command::Move;
    mv._destination = tgt;
    mv._discretion = Command::Undefined;
    mv._context = Command::CtxMission;
    mv._id = grp->GetNextCmdId();
    PackedBoolArray one;
    one.Set(unit->ID() - 1, true);
    grp->IssueCommand(mv, one);
}

// observed trip end for a crew that stays seated (issue #53): brake to a
// stop and hold in TSLingering; UpdateEntries tears the entry down on the
// first pass DespawnSafe allows.  Deliberately indefinite - a stopped car
// with its crew aboard is stable set dressing, and the far-despawn edge
// still applies through the shared gate.
void Traffic::EnterLinger(TrafficEntry& e, const char* reason)
{
    IssueGroupStop(e.group);
    e.state = TSLingering;
    e.stateTime = 0;
    e.stallTime = 0;
    e.exposeDefer = 0;
    e.lingerReason = reason;
}

// observed civ stall (issue #53): the living crew dismounts and walks off -
// the commandeer bail at walking pace - the hull joins the released set
// dressing, and the perception-gated cleanups delete both once unobserved.
// panic is the under-fire flavor (escort lost): everyone RUNS from the
// player at full speed, the remains keep the player-caused memory, and
// TEBailed marks the loot moment for scripts.
// NOT DespawnEntry(keepHull): that would file the living driver as a corpse.
// With fleeFrom (the danger bail) the crew RUNS fleeDist away from the
// danger instead, and playerCaused marks the released hull's memory.
void Traffic::AbandonEntry(int index, const char* reason, AutoArray<TrafficEventRecord>& fired, bool panic,
                           const Vector3* fleeFrom, bool playerCaused)
{
    if (index < 0 || index >= _entries.Size())
    {
        return;
    }
    TrafficEntry e = _entries[index];
    Transport* veh = e.vehicle;
    AIGroup* grp = e.group;
    Person* driver = e.driver;
    bool sprint = panic || fleeFrom != nullptr; // both bail flavors run, the stall walk-off walks
    bool caused = panic || playerCaused;
    if (!veh || !grp || !driver || driver->IsDammageDestroyed())
    {
        // nobody left to walk off: the plain released teardown (which hands
        // any other living crew to the fleeing table itself).  The loot
        // moment still fires first - a bail with the driver already dead is
        // still a bail, and "bailed" rides DespawnEntry's violent set
        if (panic && veh)
        {
            TrafficEventRecord bail;
            bail.type = TEBailed;
            bail.kind = e.kind;
            bail.originIndex = e.originIndex;
            bail.destIndex = e.destIndex;
            bail.vehicle = veh;
            bail.driver = driver;
            fired.Add(bail);
        }
        DespawnEntry(index, reason, true, fired);
        return;
    }
    Transport* escort = e.escort;
    grp->UnassignVehicle(veh);
    if (escort)
    {
        grp->UnassignVehicle(escort);
    }
    // the point everyone flees FROM: the danger when one is given, the
    // player when he caused this, else the (likely burning) hull itself
    Vector3 threat = veh->Position();
    if (fleeFrom)
    {
        threat = *fleeFrom;
    }
    else if (panic && GWorld)
    {
        Person* player = GWorld->GetRealPlayer();
        if (player && !player->IsDammageDestroyed())
        {
            threat = player->Position();
        }
    }
    float fleeDist = sprint ? _tuning.fleeDist : 2.0f * ParkWanderRadius;
    ReleasedEntry r;
    r.vehicle = veh;
    r.group = grp;
    r.playerCaused = caused;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (!unit || !unit->GetPerson())
        {
            continue;
        }
        Person* person = unit->GetPerson();
        Transport* seat = unit->GetVehicleIn();
        TrafficCrewDisposal d = CrewDisposal(person->IsDammageDestroyed(), seat != nullptr);
        if (d == TCDBody)
        {
            r.bodies.Add(person); // deleted with the hull once unobserved
            continue;
        }
        unit->OrderGetIn(false);
        unit->AllowGetIn(false); // he leaves the traffic system for good
        if (d == TCDDismountFlee)
        {
            unit->DoGetOut(seat, false);
        }
        // a walk-off past the car (or a sprint from the player/danger), with
        // the seated crewman's no-offset fallback along his OWN hull's
        // -direction
        Transport* hull = seat ? seat : veh;
        Vector3 away = person->Position() - threat;
        away[1] = 0;
        if (away.SquareSize() < 1e-2f)
        {
            away = -hull->Direction();
            away[1] = 0;
        }
        if (away.SquareSize() < 1e-2f)
        {
            away = VForward;
        }
        IssueSoloMove(grp, unit, person->Position() + away.Normalized() * fleeDist);
        if (sprint)
        {
            // the commandeer sprint: the solo Move pulled the unit into a
            // command subgroup, and a fresh one constructs as SpeedNormal
            AISubgroup* sub = unit->GetSubgroup();
            if (sub)
            {
                sub->SetSpeedMode(SpeedFull);
            }
        }
        FleeingDriver fd;
        fd.person = person;
        fd.group = grp;
        fd.age = 0;
        _fleeing.Add(fd);
    }
    grp->SetCombatModeMajor(CMCareless); // run, don't fight
    if (grp->MainSubgroup())
    {
        // the stall walk-off stays a walk; both bail flavors sprint
        grp->MainSubgroup()->SetSpeedMode(sprint ? SpeedFull : SpeedLimited);
    }
    GetNetworkManager().UpdateObject(grp);

    _released.Add(r);
    if (escort)
    {
        ReleasedEntry r2;
        r2.vehicle = escort;
        r2.playerCaused = caused;
        _released.Add(r2);
    }

    if (panic)
    {
        TrafficEventRecord bail;
        bail.type = TEBailed;
        bail.kind = e.kind;
        bail.originIndex = e.originIndex;
        bail.destIndex = e.destIndex;
        bail.vehicle = veh;
        bail.driver = driver;
        fired.Add(bail);
    }
    TrafficEventRecord ev;
    ev.type = TEDespawned;
    ev.kind = e.kind;
    ev.originIndex = e.originIndex;
    ev.destIndex = e.destIndex;
    ev.reason = reason;
    fired.Add(ev);
    _entries.Delete(index);
    if (panic)
    {
        LOG_INFO(Core, "Traffic: convoy crew bailed");
    }
    else
    {
        LOG_INFO(Core, "Traffic: civ car abandoned ({})", reason);
    }
}

// one entry in TSParking / TSDwelling / TSDeparting: brake wait -> dismount
// -> dwell (with the occasional stroll) -> re-board -> depart to a fresh
// destination.  The caller guarantees e.vehicle is non-null and alive; every
// shared UpdateEntries guard after the park dispatch is re-implemented here
// where still wanted (dead driver, far-despawn) and deliberately absent
// where not (stall, arrival).
void Traffic::UpdateParked(int i, Vector3Par playerPos, bool playerValid, float dt,
                           AutoArray<TrafficZoneCandidate>& zones, AutoArray<TrafficEventRecord>& fired)
{
    TrafficEntry& e = _entries[i];
    Transport* veh = e.vehicle;
    AIGroup* grp = e.group;
    Person* driver = e.driver;
    e.stateTime += dt; // the pass clock, like stallTime

    // 1. dead driver: same outcome as the shared DriverAlive guard, but read
    //    e.driver, NOT veh->Driver() (null while he is on foot)
    if (!driver || driver->IsDammageDestroyed() || !grp)
    {
        DespawnEntry(i, "crewDead", true, fired); // hull + body released, kill EH already fired
        return;
    }
    // 2. far edge: identical policy to the shared check; DeleteCrew deletes
    //    the on-foot driver too, so the plain despawn is already correct
    float parkedD2 = playerValid ? Dist2DSq(veh->Position(), playerPos) : 0.0f;
    if (playerValid && ShouldDespawn(parkedD2, _percept.band))
    {
        if (GateDespawn(e, veh->Position(), parkedD2, _tuning.radius + _tuning.despawnHysteresis, dt))
        {
            DespawnEntry(i, "far", false, fired);
            return;
        }
    }
    else
    {
        // inside the band (or headless): per-episode defer budget, as the
        // shared far gate resets it
        e.exposeDefer = 0;
    }
    AIUnit* unit = driver->Brain();

    // 3. steal watch: any occupant while our driver is not the seated driver
    //    hands the hull to the released table (boarded=true: it is the
    //    player's, an ordinary world object from the next cleanup on) and the
    //    walking driver to the fleeing table.  NOT DespawnEntry(keepHull):
    //    that would file the LIVING driver under ReleasedEntry::bodies and
    //    later delete him as a corpse.
    Person* occ = veh->Driver();
    bool someoneAboard = (occ && occ != driver) || veh->Gunner() || veh->Commander() || veh->GetManCargoSize() > 0;
    if (e.state != TSParking && someoneAboard)
    {
        // revoke the standing re-board orders FIRST (the dwell-expiry
        // transition issued AllowGetIn/OrderGetIn/AssignAsDriver/AddVehicle):
        // without this the group's AssignVehicles/GetInVehicles think keeps
        // ordering the walking driver back into the now-stolen car.
        // AllowGetIn(false) is safe here - unlike the park dismount, this
        // driver leaves the traffic system for good (the commandeer bail
        // does the same)
        grp->UnassignVehicle(veh);
        if (unit)
        {
            unit->OrderGetIn(false);
            unit->AllowGetIn(false);
            if (veh->Driver() == driver || unit->GetVehicleIn() == veh)
            {
                // our own driver is seated (or completed a late GetIn) with a
                // foreign passenger aboard: force him out - a Move to a
                // seated driver makes him DRIVE the car, passenger and all
                // (the doMove idiom)
                unit->DoGetOut(veh, false);
            }
            // the driver walks off ~2x wander radius, CMCareless/SpeedLimited
            // (both already set) - a mild walk, not the commandeer flee
            Vector3 away = driver->Position() - veh->Position();
            away[1] = 0;
            if (away.SquareSize() < 1e-2f)
            {
                away = -veh->Direction();
                away[1] = 0;
            }
            IssueSoloMove(grp, unit, driver->Position() + away.Normalized() * (2.0f * ParkWanderRadius));
        }
        FleeingDriver fd;
        fd.person = driver;
        fd.group = grp;
        fd.age = 0;
        _fleeing.Add(fd);
        ReleasedEntry r;
        r.vehicle = veh;
        r.boarded = true;
        _released.Add(r);
        TrafficEventRecord ev;
        ev.type = TEDespawned;
        ev.kind = e.kind;
        ev.originIndex = e.originIndex;
        ev.destIndex = e.destIndex;
        ev.reason = "stolen";
        fired.Add(ev);
        _entries.Delete(i);
        LOG_INFO(Core, "Traffic: parked civ car stolen");
        return;
    }

    // danger: a parked-family driver (seated braking, dwelling on foot, or
    // re-boarding) abandons the trip and flees.  AbandonEntry's revoke
    // sequence (OrderGetIn/AllowGetIn off BEFORE the fleeing hand-off) is
    // mandatory here - without it the group keeps re-ordering the walking
    // driver back into the car.  The steal watch above stays senior; the
    // cooldown latch already ticked in UpdateEntries' shared decrement.
    if (_dangerNow.Size() > 0)
    {
        float dangerDist = -1;
        int src = LoudestDanger(_dangerNow, veh->Position(), dangerDist);
        // roll 0: the parked family maps every in-band source to TDRBail,
        // the roll is unused.  A latch armed while still driving (say a
        // U-turn at a wreck) yields to a louder source here too (issue #55)
        if (src >= 0 && !DangerLatchHolds(e.dangerCooldown, false, e.latchSeverity, _dangerNow[src].severity) &&
            DecideDangerReaction(dangerDist, _dangerNow[src].severity, e.kind, e.state, 0.0f, 0.0f, _tuning) == TDRBail)
        {
            TrafficEventRecord ev;
            ev.type = TEPanicked;
            ev.kind = e.kind;
            ev.originIndex = e.originIndex;
            ev.destIndex = e.destIndex;
            ev.vehicle = veh;
            ev.driver = driver;
            ev.reason = DangerReactionName(TDRBail);
            fired.Add(ev);
            Vector3 dangerPos = _dangerNow[src].pos;
            AbandonEntry(i, "panicked", fired, false, &dangerPos, _dangerNow[src].playerCaused);
            LOG_INFO(Core, "Traffic: parked civ driver panicked and fled");
            return;
        }
    }

    if (e.state == TSParking)
    {
        if (e.stateTime < _tuning.commandeerStopDelay)
        {
            return; // one 5 s tick suffices
        }
        // dismount = the commandeer bail MINUS AllowGetIn(false) (which would
        // block every future GetIn) and MINUS the flee move
        grp->UnassignVehicle(veh);
        if (unit)
        {
            unit->DoGetOut(veh, false);
        }
        grp->SetCombatModeMajor(CMCareless);
        if (grp->MainSubgroup())
        {
            grp->MainSubgroup()->SetSpeedMode(SpeedLimited);
        }
        GetNetworkManager().UpdateObject(grp);
        e.state = TSDwelling;
        e.stateTime = 0;
        e.dwellDuration = 0; // rolled lazily below (also covers load-restarts)
        TrafficEventRecord ev;
        ev.type = TEParked;
        ev.kind = e.kind;
        ev.originIndex = e.originIndex;
        ev.destIndex = e.destIndex;
        ev.vehicle = veh;
        fired.Add(ev);
        return;
    }

    if (e.state == TSDwelling)
    {
        if (veh->Driver() == driver)
        {
            // seated dweller: the no-destination retry enters TSDwelling with
            // the driver seated, and a DepartTimeout re-dwell can be seated
            // by a late-completing GetIn.  The stroll Move would make him
            // DRIVE the "parked" car around town - re-park instead, mirroring
            // LoadedParkState's seated-dweller policy
            e.state = TSParking;
            e.stateTime = 0;
            return;
        }
        if (e.dwellDuration <= 0)
        {
            e.dwellDuration =
                _tuning.parkDwellMin + GRandGen.RandomValue() * (_tuning.parkDwellMax - _tuning.parkDwellMin);
        }
        if (e.stateTime < e.dwellDuration)
        {
            // occasional stroll: 1-in-ParkWanderOdds per tick, target within
            // ParkWanderRadius of the car
            if (unit && GRandGen.RandomValue() * ParkWanderOdds < 1.0f)
            {
                float a = GRandGen.RandomValue() * 2.0f * H_PI;
                float r = 5.0f + GRandGen.RandomValue() * (ParkWanderRadius - 5.0f);
                IssueSoloMove(grp, unit, veh->Position() + Vector3(sinf(a) * r, 0, cosf(a) * r));
            }
            return;
        }
        // dwell over: order the re-board.  AssignAsDriver does NOT restore the
        // hull to the group's vehicle list (UnassignVehicle removed it at the
        // dismount), so AddVehicle is required - the arcade GETIN idiom.  The
        // group's own think then runs AssignVehicles+GetInVehicles and sends
        // the stock Command::GetIn to the free soldier.
        if (unit)
        {
            unit->AllowGetIn(true); // explicit reset (belt: the dismount never cleared it)
            unit->OrderGetIn(true);
            unit->AssignAsDriver(veh); // false only if a foreign driver is seated
            grp->AddVehicle(veh);
        }
        e.state = TSDeparting;
        e.stateTime = 0;
        return;
    }

    // TSDeparting
    if (unit && veh->DriverBrain() == unit) // never IssueRoute mid-boarding
    {
        int next = DestForOrigin(e.kind, zones, e.destIndex, GRandGen.RandomValue());
        const ZoneRecord* z = next >= 0 ? ZoneRegistry::Instance().GetZone(next) : nullptr;
        if (z && GRoadNet)
        {
            e.originIndex = e.destIndex;
            e.originZone = e.destZone;
            e.destIndex = next;
            e.destZone = z->name;
            e.legs = 1; // a fresh trip, the park cycle can chain
            e.state = TSDriving;
            e.stallTime = 0;
            e.blockedRetries = 0;
            e.stateTime = 0;
            e.lastPos = veh->Position();
            IssueRoute(e, GRoadNet->GetNearestRoadPoint(z->pos), CMCareless, SpeedLimited, false);
            TrafficEventRecord ev;
            ev.type = TEDeparted;
            ev.kind = e.kind;
            ev.originIndex = e.originIndex;
            ev.destIndex = e.destIndex;
            ev.vehicle = veh;
            ev.driver = driver;
            fired.Add(ev);
        }
        else
        {
            // no destination left anywhere: quiet teardown when unobserved,
            // else re-dwell and retry later.  Plain DespawnSafe, NOT
            // GateDespawn: the entry can be arbitrarily close and centered
            // in view here, and the defer timeout would eventually vanish it
            // in plain sight - the re-dwell loop IS the defer (the far gate
            // above stays the bounded backstop)
            if (playerValid && DespawnSafe(veh->Position(), Dist2DSq(veh->Position(), playerPos), _tuning.minSpawnDist))
            {
                DespawnEntry(i, "arrived", false, fired);
            }
            else
            {
                e.state = TSDwelling;
                e.stateTime = 0;
                e.dwellDuration = 0;
            }
        }
        return;
    }
    if (e.stateTime >= DepartTimeout)
    {
        // NativeMoveIn refuses a soldier already aboard, so the DriverBrain
        // branch above must run first.  The instant seat is a teleport-shaped
        // event: perception-gated like a despawn (no defer - the retry loop
        // below IS the defer)
        bool playerFar =
            playerValid && DespawnSafe(veh->Position(), Dist2DSq(veh->Position(), playerPos), _tuning.minSpawnDist);
        if (unit && playerFar && ::NativeMoveIn(driver, veh, GIPDriver))
        {
            return; // seated instantly; the next tick takes the DriverBrain branch
        }
        // observed (or refused): back to dwelling, retry later; the far
        // despawn is the backstop
        e.state = TSDwelling;
        e.stateTime = 0;
        e.dwellDuration = 0;
    }
}

bool Traffic::Release(Transport* veh)
{
    if (!veh)
    {
        return false;
    }
    for (int i = 0; i < _entries.Size(); i++)
    {
        if (_entries[i].vehicle.GetLink() == veh)
        {
            TrafficEntry& e = _entries[i];
            // a park-state entry can hold a living ON-FOOT driver; without
            // this he is orphaned by the car forever (the group never torn
            // down) until the far cleanup deletes the hull from under him.
            // Hand him to the fleeing table, as the steal watch does, after
            // revoking any standing TSDeparting re-board orders
            Person* d = e.driver;
            AIGroup* grp = e.group;
            if ((e.state == TSParking || e.state == TSDwelling || e.state == TSDeparting) && d &&
                !d->IsDammageDestroyed() && grp && veh->Driver() != d)
            {
                AIUnit* unit = d->Brain();
                grp->UnassignVehicle(veh);
                if (unit)
                {
                    unit->OrderGetIn(false);
                    unit->AllowGetIn(false);
                }
                FleeingDriver fd;
                fd.person = d;
                fd.group = grp;
                fd.age = 0;
                _fleeing.Add(fd);
            }
            ReleasedEntry r;
            r.vehicle = veh;
            _released.Add(r);
            if (_entries[i].escort.GetLink())
            {
                ReleasedEntry r2;
                r2.vehicle = _entries[i].escort;
                _released.Add(r2);
            }
            _entries.Delete(i);
            return true;
        }
    }
    return false;
}

// the register of names (issue #55): a group whose every unit is dead still
// holds its slot in the side's center (dead units stay group members until
// their bodies are deleted, and MaxGroups counts them), and that register is
// shared with the market dealers and the civilian layer.  A crew that is all
// corpses needs no group - detach the dead and hand the slot back, leaving
// the bodies where they fell.  True when the group was (or already is) free.
static bool FreeSpentGroup(AIGroup* grp)
{
    if (!grp)
    {
        return true;
    }
    if (!grp->GetCenter())
    {
        return true; // already off the register
    }
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (!unit)
        {
            continue;
        }
        Person* p = unit->GetPerson();
        if (unit->GetLifeState() == AIUnit::LSAlive && !(p && p->IsDammageDestroyed()))
        {
            return false; // somebody is still alive: the group is theirs
        }
    }
    // only the dead remain: detach them (the ForceRemoveFromGroup idiom the
    // arcade template uses) and give the slot back
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (unit)
        {
            unit->ForceRemoveFromGroup();
        }
    }
    grp->RemoveFromCenter();
    return true;
}

void Traffic::CleanupReleased(Vector3Par playerPos, bool playerValid, float dt)
{
    // every roadside hull: a body filed under one row may sit in another
    // row's hull (a convoy's dead in the escort), and a corpse whose brain is
    // gone is found by its seat
    AutoArray<Transport*> hulls;
    for (int h = 0; h < _released.Size(); h++)
    {
        if (_released[h].vehicle)
        {
            hulls.Add(_released[h].vehicle);
        }
    }
    for (int i = _released.Size() - 1; i >= 0; i--)
    {
        ReleasedEntry& r = _released[i];
        r.wreckAge += dt; // the danger-source cutoff clock (WreckDangerLive) and the recovery clock
        // hand a spent group's slot back at once, whatever becomes of the
        // hull (issue #55: the roadside must not hold the register)
        if (r.group.GetLink() && FreeSpentGroup(r.group))
        {
            r.group = nullptr;
        }
        Transport* veh = r.vehicle;
        if (!veh)
        {
            // hull gone (deleted by script / the world): drop the bodies too
            for (int b = 0; b < r.bodies.Size(); b++)
            {
                if (r.bodies[b].GetLink())
                {
                    DeleteTrafficPerson(r.bodies[b], hulls.Data(), hulls.Size());
                }
            }
            AIGroup* grp = r.group;
            if (grp && grp->NUnits() == 0)
            {
                grp->RemoveFromCenter();
            }
            _released.Delete(i);
            continue;
        }
        if (!r.boarded && !veh->IsDammageDestroyed())
        {
            // a LIVING occupant only: a crewDead hull keeps its corpses
            // seated, and counting them as "boarded" would drop the row and
            // leak hull + bodies forever
            Person* d = veh->Driver();
            Person* g = veh->Gunner();
            Person* c = veh->Commander();
            bool living =
                (d && !d->IsDammageDestroyed()) || (g && !g->IsDammageDestroyed()) || (c && !c->IsDammageDestroyed());
            if (!living)
            {
                const ManCargo& cargo = veh->GetManCargo();
                for (int m = 0; m < cargo.Size() && !living; m++)
                {
                    Person* p = cargo[m];
                    living = p && !p->IsDammageDestroyed();
                }
            }
            if (living)
            {
                r.boarded = true;
            }
        }
        if (r.boarded)
        {
            // somebody took it: an ordinary world object from now on (the
            // persistent garage is cache-and-garage, #28).  A crew group
            // still on the register with nobody alive in it goes back now -
            // this row is the last thing that remembers it
            AIGroup* grp = r.group;
            if (grp && grp->NUnits() == 0)
            {
                grp->RemoveFromCenter();
            }
            _released.Delete(i);
            continue;
        }
        if (!playerValid)
        {
            continue;
        }
        // wrecks and bodies share the live entries' edge and perception gate;
        // no defer timer (a watched wreck just waits for a later pass - it is
        // set dressing, not a leaked simulation).  Player-caused remains keep
        // a PlayerCausedLingerScale wider edge (issue #53 T4): returning to
        // clean asphalt where you ambushed a patrol is a memory tell.
        // Roadside recovery (issue #55): remains older than wreckClearAfter
        // are cleared inside the edge too - the occupier tows its wrecks,
        // the locals strip an abandoned car - but still never in view and
        // never inside the audible hold (the perception gate's own rules;
        // headless, the hold is the config minSpawnDist)
        float relD2 = Dist2DSq(veh->Position(), playerPos);
        float relEdge = _tuning.radius + _tuning.despawnHysteresis;
        TrafficEffectiveBand relBand = _percept.band;
        if (r.playerCaused)
        {
            relEdge *= PlayerCausedLingerScale;
            relBand.despawnEdge *= PlayerCausedLingerScale;
        }
        bool stale = ReleasedStale(r.wreckAge, _tuning);
        bool wanted = ShouldDespawn(relD2, relBand) || stale;
        if (wanted && DespawnSafe(veh->Position(), relD2, stale ? _tuning.minSpawnDist : relEdge, &relBand))
        {
            for (int b = 0; b < r.bodies.Size(); b++)
            {
                if (r.bodies[b].GetLink())
                {
                    DeleteTrafficPerson(r.bodies[b], hulls.Data(), hulls.Size());
                }
            }
            AIGroup* grp = r.group;
            if (grp && grp->NUnits() == 0)
            {
                grp->RemoveFromCenter();
            }
            for (int h = 0; h < hulls.Size(); h++)
            {
                if (hulls[h] == veh)
                {
                    hulls.Delete(h);
                    break;
                }
            }
            DeleteTrafficHull(veh, grp); // any corpse left in a seat goes with it
            _released.Delete(i);
        }
    }
}

void Traffic::CleanupFleeing(Vector3Par playerPos, bool playerValid, float dt)
{
    for (int i = _fleeing.Size() - 1; i >= 0; i--)
    {
        FleeingDriver& f = _fleeing[i];
        Person* p = f.person;
        f.age += dt;
        if (!p)
        {
            _fleeing.Delete(i);
            continue;
        }
        if (p->IsDammageDestroyed())
        {
            // murdered on the run: the body stays (the killed EH already
            // wrote the ledger tuple); forget him - and hand his group's slot
            // back if he was the last one alive in it (issue #55)
            FreeSpentGroup(f.group);
            _fleeing.Delete(i);
            continue;
        }
        bool far = playerValid && Dist2DSq(p->Position(), playerPos) > Square(FleeDeleteDist);
        if (far || f.age >= FleeDeleteAfter)
        {
            // never delete a person out of a vehicle seat (a steal-marked
            // driver whose late GetIn completed before the orders were
            // revoked, or one who boarded something else while fleeing)
            AIUnit* brain = p->Brain();
            if (brain && brain->GetVehicleIn())
            {
                continue;
            }
            // the age trigger alone must not vanish a civilian in front of
            // the player; wait until he is out of close range (the far
            // trigger already implies distance)
            if (!far && playerValid && Dist2DSq(p->Position(), playerPos) <= Square(_tuning.minSpawnDist))
            {
                continue;
            }
            // issue #53: with a camera, never delete a person the player can
            // perceive, whatever the trigger (headless keeps the legacy
            // rules above verbatim); no defer timer - a watched walker just
            // waits for a later pass
            if (_percept.hasCamera &&
                !CanExposeDespawn(Dist2DSq(p->Position(), _percept.camPos), PointLosBlocked(p->Position()),
                                  PointInFrustum(p->Position()), _percept.band))
            {
                continue;
            }
            AIGroup* grp = f.group;
            DeleteTrafficPerson(p);
            if (grp && grp->NUnits() == 0)
            {
                grp->RemoveFromCenter();
            }
            _fleeing.Delete(i);
        }
    }
}

// ---------------------------------------------------------------------------
// perception (world layer, issue #53) - one snapshot per traffic pass.  The
// camera is GScene's (external cams and effects included; single-viewer,
// matching the GetRealPlayer scope).  BAND membership (which points are in
// the spawn annulus, when the far-despawn is wanted) measures from the
// PLAYER - the band is a gameplay bubble around him; every EXPOSURE leg
// (distance, cone, terrain ray) measures from the camera, the actual viewer,
// which sits at the player outside cutscenes.
// ---------------------------------------------------------------------------

PerceptionCamera PerceptionCamera::Capture()
{
    PerceptionCamera p;
    const Camera* cam = GScene ? GScene->GetCamera() : nullptr;
    if (!cam)
    {
        return p; // dedicated server / no scene: no viewer
    }
    p.hasCamera = true;
    p.camPos = cam->Position();
    Vector3 heading = cam->Direction();
    heading[1] = 0;
    if (heading.SquareSize() > 1e-6f)
    {
        p.camDir = heading.Normalized();
        p.camDirValid = true;
    }
    // near-vertical camera: no usable 2D heading - camDirValid stays false
    // and the cone test treats everything as in frustum (conservative both
    // ways: no despawn legalized by the cone, no cone-escape spawns)
    return p;
}

bool PerceptionCamera::InFrustum(Vector3Par pos, float cosHalfAngle) const
{
    if (!hasCamera || !camDirValid)
    {
        return true; // no information (or no usable heading): never legalizes a despawn
    }
    float dx = pos.X() - camPos.X();
    float dz = pos.Z() - camPos.Z();
    float len2 = dx * dx + dz * dz;
    if (len2 < 1.0f)
    {
        return true; // on top of the camera
    }
    float dot = camDir.X() * dx + camDir.Z() * dz;
    return dot >= cosHalfAngle * sqrtf(len2);
}

bool PerceptionCamera::LosBlocked(Vector3Par pos, float targetHeight) const
{
    if (!hasCamera || !GLandscape)
    {
        return false; // nothing hides anything
    }
    Vector3 tgt = pos;
    tgt[1] += targetHeight;
    Vector3 delta = tgt - camPos;
    float dist = delta.Size();
    if (dist < 1.0f)
    {
        return false;
    }
    Vector3 dirN = delta * (1.0f / dist);
    // the canonical LOS idiom (InGameUIMenuSim): a ground hit before the
    // target means the terrain hides it
    Vector3 hit;
    float isect = GLandscape->IntersectWithGroundOrSea(&hit, camPos, dirN, 0, dist * 1.1f);
    return isect <= dist;
}

void Traffic::RefreshPerception()
{
    _percept = Perception();
    _percept.band = ConfigBand(_tuning);
    static_cast<PerceptionCamera&>(_percept) = PerceptionCamera::Capture();
    if (!_percept.hasCamera)
    {
        // dedicated server / no scene: no perception - the config band and
        // the pre-perception distance rules apply verbatim
        return;
    }
    // conservative lights bound: past the darkest randomized threshold ANY
    // AI car may already show headlights (TransportCore's per-vehicle roll)
    bool lightsOn = false;
    if (GScene && GScene->MainLight())
    {
        lightsOn = GScene->MainLight()->NightEffect() > HeadlightNightEffect;
    }
    _percept.band = EffectiveBand(_tuning, ENGINE_CONFIG.objectsZ, lightsOn, ENGINE_CONFIG.horizontZ);
}

bool Traffic::PointInFrustum(Vector3Par pos) const
{
    return _percept.InFrustum(pos, FrustumCosHalfAngle);
}

bool Traffic::PointLosBlocked(Vector3Par pos) const
{
    return _percept.LosBlocked(pos, LosTargetHeight);
}

void Traffic::BuildExposeObs(const AutoArray<Vector3>& pts, Vector3Par playerPos,
                             AutoArray<TrafficExposeObs>& obs) const
{
    obs.Clear();
    obs.Resize(pts.Size()); // default-constructed: the no-information case
    if (!_percept.hasCamera)
    {
        return; // defaults: distance-only, the pre-perception behaviour
    }
    // a ray only matters for a point that fails BOTH cheap legs: inside the
    // exposure floor (measured from the camera, the actual viewer) AND in
    // the view cone
    float floor2 = Square(_percept.band.minSpawn);
    AutoArray<int> needRay;
    for (int i = 0; i < pts.Size(); i++)
    {
        obs[i].inFrustum = PointInFrustum(pts[i]);
        obs[i].camDist2 = Dist2DSq(pts[i], _percept.camPos);
        if (obs[i].inFrustum && obs[i].camDist2 < floor2)
        {
            needRay.Add(i);
        }
    }
    // farthest first: the selection prefers far points, spend the rays there
    for (int n = 0; n < MaxLosProbes && needRay.Size() > 0; n++)
    {
        int best = 0;
        float bestD2 = -1;
        for (int k = 0; k < needRay.Size(); k++)
        {
            float d2 = Dist2DSq(pts[needRay[k]], playerPos);
            if (d2 > bestD2)
            {
                bestD2 = d2;
                best = k;
            }
        }
        int idx = needRay[best];
        needRay.Delete(best);
        obs[idx].losBlocked = PointLosBlocked(pts[idx]);
    }
}

bool Traffic::DespawnSafe(Vector3Par pos, float playerD2, float legacyEdge, const TrafficEffectiveBand* band) const
{
    if (!_percept.hasCamera)
    {
        return playerD2 > Square(legacyEdge); // the pre-perception rule verbatim
    }
    float camD2 = Dist2DSq(pos, _percept.camPos);
    return CanExposeDespawn(camD2, PointLosBlocked(pos), PointInFrustum(pos), band ? *band : _percept.band);
}

bool Traffic::GateDespawn(TrafficEntry& e, Vector3Par pos, float playerD2, float legacyEdge, float dt)
{
    if (DespawnSafe(pos, playerD2, legacyEdge))
    {
        e.exposeDefer = 0;
        return true;
    }
    if (!_percept.hasCamera)
    {
        return false; // the legacy rules have no defer timeout
    }
    e.exposeDefer += dt; // the pass clock
    if (e.exposeDefer >= _tuning.despawnDeferMax)
    {
        // hard bound: staring at a blocked despawn must not leak the entry
        // forever (0 = no defer at all, the pre-perception teardown timing)
        e.exposeDefer = 0;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// danger response (civ danger response) - world layer
// ---------------------------------------------------------------------------

// The core feed.  Reached per ROUND (via the FireWeaponEffects hook) while
// the fast gate is armed: keep the early-outs ahead of any work.
void Traffic::NotifyDanger(Vector3Par pos, float severity, bool playerCaused)
{
    if (_entries.Size() == 0 || severity <= 0)
    {
        return;
    }
    if (_tuning.dangerRadius <= 0 || _tuning.dangerTtl <= 0)
    {
        return;
    }
    // spatial filter: a battle across the island must not evict the local
    // ring episodes - only events inside the traffic band (where entries
    // live) can affect anybody
    if (GWorld)
    {
        Person* player = GWorld->GetRealPlayer();
        if (player && Dist2DSq(pos, player->Position()) > Square(_tuning.radius + _tuning.despawnHysteresis))
        {
            return;
        }
    }
    AddDangerEvent(_danger, pos, severity, playerCaused);
}

void Traffic::NotifyShot(EntityAI* shooter, float audibleFire)
{
    if (!shooter)
    {
        return;
    }
    // the player-caused test is the AutoReload idiom: the local player's
    // brain commands the firing entity (his own rifle or his vehicle seat)
    bool playerCaused = false;
    if (GWorld && GWorld->PlayerOn() && GWorld->PlayerOn()->Brain())
    {
        playerCaused = GWorld->PlayerOn()->Brain() == shooter->CommanderUnit();
    }
    NotifyDanger(shooter->Position(), DangerSeverityFromAudible(audibleFire), playerCaused);
}

void Traffic::NotifyExplosion(AIUnit* ownerUnit, Vector3Par pos, const AmmoType* type)
{
    if (!type)
    {
        return;
    }
    // the severity mapping filters out the non-blasts (ExplosionDammage
    // runs for every projectile impact); real blasts max the reaction band
    float severity = DangerSeverityFromBlast(type->explosive, type->indirectHit, type->indirectHitRange);
    if (severity <= 0)
    {
        return;
    }
    NotifyDanger(pos, severity, ownerUnit && ownerUnit->IsPlayer());
}

void Traffic::BuildDangerSources()
{
    _dangerNow = _danger;
    for (int i = 0; i < _released.Size(); i++)
    {
        const ReleasedEntry& r = _released[i];
        Transport* hull = r.vehicle;
        if (r.playerCaused && hull && hull->IsDammageDestroyed() && WreckDangerLive(r.wreckAge, _tuning))
        {
            // a wreck the player made is a danger tell of its own - and the
            // released table already knows it, no engine hook required
            TrafficDangerEvent w;
            w.pos = hull->Position();
            w.severity = WreckDangerSeverity;
            w.playerCaused = true;
            _dangerNow.Add(w);
        }
    }
}

// ---------------------------------------------------------------------------
// simulation
// ---------------------------------------------------------------------------

void Traffic::Simulate(float deltaT)
{
    bool active = IsActive() && GWorld;
    // arm/disarm the frozen-core danger hooks (shots land per round, so the
    // idle gate must be one global bool read; see TrafficNotifyShotFast)
    GTrafficDangerArmed = active && _entries.Size() > 0 && _tuning.dangerRadius > 0 && _tuning.dangerTtl > 0;
    if (!active)
    {
        return;
    }

    // encounter sub-tick (issue #66): the one clock for the surrender delay,
    // the roadblock wait and the encounter clear hold; runs whenever civ
    // traffic exists (the housekeeping must run with the player far away
    // or dead too; the per-entry geometry gates every trigger).  It runs
    // before the main pass and reads the live ring, never _dangerNow.
    // Accepted gaps: the ring is aged on main passes only, so a ring episode
    // can read as fresh here for up to dangerTtl + interval; and the main
    // pass credits its whole dt to timers a sub-tick transition just reset
    // (a danger cooldown, cower hold or stall clock may run up to one
    // interval short)
    _subAccum += deltaT;
    if (_subAccum >= CommandeerSubTick)
    {
        float sub = _subAccum;
        _subAccum = 0;
        if (Count(TKCiv) > 0)
        {
            UpdateCommandeer(sub);
        }
    }

    _accum += deltaT;
    if (_accum < _tuning.interval)
    {
        return;
    }
    float tick = _accum;
    _accum = 0;

    bool playerValid = false;
    Vector3 playerPos = VZero;
    Person* player = GWorld->GetRealPlayer();
    if (player && !player->IsDammageDestroyed())
    {
        playerValid = true;
        playerPos = player->Position();
    }

    // one perception snapshot per pass: camera, lights bound, effective band
    RefreshPerception();

    // age the danger ring (it carries shots between passes) and snapshot the
    // per-pass source list for the reaction tier
    AgeDangerEvents(_danger, tick, _tuning.dangerTtl);
    BuildDangerSources();

    // ONE clock (issue #55): tick is the sim time this pass actually covers;
    // every accrual below (stall, state, dwell, defer, combat hold, danger
    // latch, wreck age, walker age) counts it, never the nominal interval
    AutoArray<TrafficEventRecord> fired;
    _diag.passes++;
    AdvanceBudgetClock(tick);
    UpdateEntries(playerPos, playerValid, tick, fired);
    CleanupReleased(playerPos, playerValid, tick);
    CleanupFleeing(playerPos, playerValid, tick);

    if (playerValid)
    {
        AutoArray<TrafficZoneCandidate> zones;
        BuildZoneCandidates(zones);
        int o, d;
        int civOrigin = -1, civDest = -1;
        TrafficDecisionInput in;
        in.enabled = _tuning.enabled;
        in.playerValid = true;
        // the parked census (issue #55): cars standing at a curb do not fill
        // the moving cap - a town of parked cars keeps its through-traffic
        in.liveCiv = Count(TKCiv) - CountParked();
        in.livePatrols = Count(TKPatrol);
        in.liveConvoys = Count(TKConvoy);
        // the civ route is rolled once here, so modulation assesses the same
        // origin a civ spawn will actually use (a deterministic availability
        // probe followed by a spawn-time re-roll could disagree on the origin)
        in.hasCivRoute = PickRoute(TKCiv, zones, playerPos.X(), playerPos.Z(), _tuning, GRandGen.RandomValue(),
                                   civOrigin, civDest, -1, &_percept.band);
        in.hasPatrolRoute =
            PickRoute(TKPatrol, zones, playerPos.X(), playerPos.Z(), _tuning, 0.0f, o, d, -1, &_percept.band);
        in.hasConvoyRoute =
            PickRoute(TKConvoy, zones, playerPos.X(), playerPos.Z(), _tuning, 0.0f, o, d, -1, &_percept.band);
        in.warLevel = OccupierForces::Instance().OccupierWarLevel();
        _diag.hasCivRoute = in.hasCivRoute;
        _diag.hasPatrolRoute = in.hasPatrolRoute;
        _diag.hasConvoyRoute = in.hasConvoyRoute;
        // the coroner's first question: is there anywhere to drive at all?
        // (logged once per kind until a route reappears and a spawn lands)
        if (!in.hasCivRoute && in.liveCiv < _tuning.maxCiv && _lastLogged[TKCiv] != TSFNoRoute)
        {
            RecordSpawnFailure(TKCiv, TSFNoRoute, "no CITY pair within the band");
        }

        TrafficModulationInput mod;
        mod.dayFraction = Glob.clock.GetTimeOfDay();
        if (GScene && GScene->MainLight())
        {
            mod.nightEffect = GScene->MainLight()->NightEffect();
        }
        else
        {
            // no scene (dedicated server): night is the wall clock outside
            // the day window
            mod.nightEffect = (mod.dayFraction <= _tuning.dayStart || mod.dayFraction >= _tuning.dayEnd) ? 1.0f : 0.0f;
        }
        if (GLandscape)
        {
            mod.rain = GLandscape->GetRainDensity();
        }
        mod.warLevel = in.warLevel;
        if (in.hasCivRoute)
        {
            mod.originAlertCiv = AlertMachine::Instance().GetZoneState(civOrigin);
            for (int i = 0; i < zones.Size(); i++)
            {
                if (zones[i].index == civOrigin)
                {
                    mod.originOccupied = zones[i].occupierOwned;
                    break;
                }
            }
        }
        ModulationFactors(mod, _tuning, in.civScale, in.patrolScale);

        in.roll = GRandGen.RandomValue();
        // density scaling (issue #53 T6): a widened band would otherwise be
        // a ghost town at the config caps - 3 civ cars in a 3000 m circle.
        // Linear with the band radius (traffic lives on roads), never below
        // the config, identity when the band is not widened; convoys stay
        // at their config cap (rare by design)
        TrafficTuning decide = _tuning;
        if (_tuning.scaleCaps)
        {
            decide.maxCiv = ScaleCap(_tuning.maxCiv, _percept.band.radius, _tuning.radius);
            decide.maxPatrols = ScaleCap(_tuning.maxPatrols, _percept.band.radius, _tuning.radius);
        }
        int kind = DecideSpawn(in, decide);
        if (kind >= 0)
        {
            // the live-AI budget (OFFSCREEN-CONTRACT.md section 6): the same
            // census CounterAttack's births read, fresh every pass, so a
            // crowded map silences the road and an emptier one reopens it on
            // the next pass.  The hard cap holds against the most bodies this
            // kind can seat; forced spawns (ForceSpawn) never come here
            LiveCensus census;
            GatherLiveCensus(kind == TKCiv ? "CIV" : (const char*)ZoneRegistry::Instance().OccupierSide(), census);
            if (!AdmitAmbientSpawn(kind, census, ZoneRegistry::Instance().Tuning()))
            {
                kind = -1;
            }
        }
        if (kind == TKCiv)
        {
            // reuse the modulated route: the spawn happens from the origin
            // whose alert/occupation state the decision was scaled by
            Transport* veh = nullptr;
            TrafficSpawnFailure why = TSFNone;
            if (!SpawnEntry(kind, civOrigin, civDest, playerPos, veh, fired, false, why))
            {
                const ZoneRecord* oz = ZoneRegistry::Instance().GetZone(civOrigin);
                RecordSpawnFailure(kind, why, oz ? (const char*)oz->name : "");
            }
        }
        else if (kind >= 0)
        {
            Transport* veh = nullptr;
            TrafficSpawnFailure why = TSFNone;
            if (!PickRoute(kind, zones, playerPos.X(), playerPos.Z(), _tuning, GRandGen.RandomValue(), o, d, -1,
                           &_percept.band))
            {
                RecordSpawnFailure(kind, TSFNoRoute, "no occupier pair within the band");
            }
            else if (!SpawnEntry(kind, o, d, playerPos, veh, fired, false, why))
            {
                const ZoneRecord* oz = ZoneRegistry::Instance().GetZone(o);
                RecordSpawnFailure(kind, why, oz ? (const char*)oz->name : "");
            }
        }
    }
    // handlers run only after the service's own state mutation completed
    DispatchEvents(fired);
}

Transport* Traffic::ForceSpawn(int kind, int zoneIndex)
{
    if (!GWorld || kind < 0 || kind >= NTrafficKinds || !ZoneRegistry::Instance().IsActive())
    {
        return nullptr;
    }
    Person* player = GWorld->GetRealPlayer();
    Vector3 playerPos = player ? player->Position() : VZero;
    AutoArray<TrafficZoneCandidate> zones;
    BuildZoneCandidates(zones);
    int o, d;
    if (!PickRoute(kind, zones, playerPos.X(), playerPos.Z(), _tuning, GRandGen.RandomValue(), o, d, zoneIndex))
    {
        return nullptr;
    }
    AutoArray<TrafficEventRecord> fired;
    Transport* veh = nullptr;
    TrafficSpawnFailure why = TSFNone;
    if (!SpawnEntry(kind, o, d, playerPos, veh, fired, true, why)) // forced: no perception gate
    {
        RecordSpawnFailure(kind, why, "gmTrafficForceSpawn");
    }
    DispatchEvents(fired);
    return veh;
}

void Traffic::ConsumeAmbushes(AutoArray<TrafficAmbush>& out)
{
    out.Clear();
    for (int i = 0; i < _ambushes.Size(); i++)
    {
        out.Add(_ambushes[i]);
    }
    _ambushes.Clear();
}

void Traffic::QueueAmbushForTest(Vector3Par pos, TrafficKind kind, const char* originZone)
{
    TrafficAmbush am;
    am.pos = pos;
    am.kind = kind;
    am.originZone = originZone;
    _ambushes.Add(am);
}

void Traffic::MarkEntryForTest(TrafficKind kind, const char* originZone, const char* destZone, int legs)
{
    TrafficEntry e;
    e.kind = kind;
    e.originZone = originZone;
    e.destZone = destZone;
    e.legs = legs;
    ZoneRegistry& registry = ZoneRegistry::Instance();
    e.originIndex = registry.FindZoneIndex(originZone);
    e.destIndex = registry.FindZoneIndex(destZone);
    _entries.Add(e);
}

void Traffic::PerceptProbe(Vector3Par pos, bool& hasCamera, bool& losBlocked, bool& inFrustum,
                           TrafficEffectiveBand& band)
{
    // a fresh snapshot rather than the last pass's: the probe answers "what
    // would the NEXT pass see", and inside an event handler (dispatched at
    // the end of a pass, camera unmoved since its start) the two agree
    RefreshPerception();
    hasCamera = _percept.hasCamera;
    losBlocked = PointLosBlocked(pos);
    inFrustum = PointInFrustum(pos);
    band = _percept.band;
}

void Traffic::DispatchEvents(const AutoArray<TrafficEventRecord>& fired)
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
        const TrafficEventRecord& ev = fired[i];
        RString handler = GetEventHandler(ev.type);
        if (handler.GetLength() == 0)
        {
            continue;
        }
        GameArrayType pars;
        switch (ev.type)
        {
            case TESpawned:
                pars.Resize(4);
                pars[0] = GameValueExt(ev.vehicle.GetLink());
                pars[1] = GameStringType(KindName(ev.kind));
                pars[2] = (float)ev.originIndex;
                pars[3] = (float)ev.destIndex;
                break;
            case TEDespawned:
                pars.Resize(2);
                pars[0] = GameStringType(KindName(ev.kind));
                pars[1] = GameStringType(ev.reason);
                break;
            case TECommandeered:
                pars.Resize(2);
                pars[0] = GameValueExt(ev.vehicle.GetLink());
                pars[1] = GameValueExt(ev.driver.GetLink());
                break;
            case TEArrived:
            case TEParked:
            case TEDeparted:
            case TEBailed:
                pars.Resize(3);
                pars[0] = GameValueExt(ev.vehicle.GetLink());
                pars[1] = GameStringType(KindName(ev.kind));
                pars[2] = (float)ev.destIndex;
                break;
            case TEPanicked:
                pars.Resize(3);
                pars[0] = GameValueExt(ev.vehicle.GetLink());
                pars[1] = GameStringType(KindName(ev.kind));
                pars[2] = GameStringType(ev.reason); // the reaction: cower/uturn/rush/bail
                break;
            default:
                continue; // driverKilled is an entity EH, never dispatched here
        }
        // dispatch idiom copied from ZoneRegistry::DispatchEvents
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

LSError TrafficAmbush::Serialize(ParamArchive& ar)
{
    int k = (int)kind;
    PARAM_CHECK(ar.Serialize("pos", pos, 1, VZero))
    PARAM_CHECK(ar.Serialize("kind", k, 1, (int)TKPatrol))
    kind = (TrafficKind)k;
    PARAM_CHECK(ar.Serialize("originZone", originZone, 1, RString()))
    return LSOK;
}

LSError Traffic::TrafficEntry::Serialize(ParamArchive& ar)
{
    int k = (int)kind;
    int s = (int)state;
    PARAM_CHECK(ar.Serialize("kind", k, 1, 0))
    PARAM_CHECK(ar.Serialize("state", s, 1, 0))
    kind = (TrafficKind)k;
    state = (TrafficState)s;
    if (s < 0 || s >= NTrafficStates)
    {
        state = TSDriving; // a corrupt or future state number drives on
    }
    PARAM_CHECK(ar.Serialize("originZone", originZone, 1, RString()))
    PARAM_CHECK(ar.Serialize("destZone", destZone, 1, RString()))
    PARAM_CHECK(ar.Serialize("dest", dest, 1, VZero))
    PARAM_CHECK(ar.Serialize("legs", legs, 1, 0))
    PARAM_CHECK(ar.Serialize("stallTime", stallTime, 1, 0.0f))
    // absent from older saves: default 0 hands a loaded stall its full retries
    PARAM_CHECK(ar.Serialize("blockedRetries", blockedRetries, 1, 0))
    // absent from pre-#53 saves: the empty default despawns as "arrived"
    PARAM_CHECK(ar.Serialize("lingerReason", lingerReason, 1, RString()))
    PARAM_CHECK(ar.Serialize("lastPos", lastPos, 1, VZero))
    // the armed-encounter memory (issue #66): absent from older saves, which
    // load "no encounter"
    PARAM_CHECK(SerializeEncounter(ar, encounter))
    // object refs resolve on the second load pass, after the world's
    // vehicle serializer recreated the hulls and crews
    PARAM_CHECK(ar.SerializeRef("vehicle", vehicle, 1))
    PARAM_CHECK(ar.SerializeRef("escort", escort, 1))
    PARAM_CHECK(ar.SerializeRef("group", group, 1))
    PARAM_CHECK(ar.SerializeRef("driver", driver, 1))
    return LSOK;
}

LSError Traffic::ReleasedEntry::Serialize(ParamArchive& ar)
{
    PARAM_CHECK(ar.Serialize("boarded", boarded, 1, false))
    // absent from pre-#53 saves: defaults to ambient (the short memory)
    PARAM_CHECK(ar.Serialize("playerCaused", playerCaused, 1, false))
    // absent from pre-#55 saves: the remains restart their recovery clock
    PARAM_CHECK(ar.Serialize("wreckAge", wreckAge, 1, 0.0f))
    PARAM_CHECK(ar.SerializeRef("vehicle", vehicle, 1))
    PARAM_CHECK(ar.SerializeRef("group", group, 1))
    PARAM_CHECK(ar.SerializeRefs("Bodies", bodies, 1))
    return LSOK;
}

LSError Traffic::FleeingDriver::Serialize(ParamArchive& ar)
{
    PARAM_CHECK(ar.Serialize("age", age, 1, 0.0f))
    PARAM_CHECK(ar.SerializeRef("person", person, 1))
    PARAM_CHECK(ar.SerializeRef("group", group, 1))
    return LSOK;
}

void Traffic::ApplyPendingLoad()
{
    ZoneRegistry& registry = ZoneRegistry::Instance();
    _entries.Clear();
    for (int r = 0; r < _pending.Size(); r++)
    {
        TrafficEntry e = _pending[r];
        if (!e.vehicle.GetLink())
        {
            continue; // hull did not survive the save: drop the row
        }
        // zone indices are re-resolved by NAME against the rebuilt table;
        // a row whose zones no longer exist still drives to its saved dest
        e.originIndex = registry.FindZoneIndex(e.originZone);
        e.destIndex = registry.FindZoneIndex(e.destZone);
        // the encounter rows (issue #66): a pending surrender keeps its Stop
        // and its elapsed delay, an escape keeps its leg at SpeedFull, a
        // roadblock wait keeps braking, and a panic cower (the ring buffer is
        // transient) or a pre-#66 commandeer stop drives on.  The orders are
        // DEFERRED to the first post-load sub-tick (loadRestore): no AI
        // command is issued inside the world serializer's load pass.  An
        // unseated driver resets the encounter (the main tick's DriverAlive
        // releases the hull)
        {
            Transport* v = e.vehicle; // non-null (null rows dropped above)
            Person* d = e.driver;
            bool seated = d && !d->IsDammageDestroyed() && v->Driver() == d;
            e.loadRestore = LoadedEncounterState(e.state, e.encounter, seated);
        }
        // park/linger states downgrade on whether the driver came back seated
        // (the crews were rebuilt by the world serializer before this pass):
        // the brake wait restarts, a dwell restarts with a fresh roll, an
        // on-foot departer re-dwells (get-in flags re-issued at expiry), a
        // seated departer resumes departing, a seated lingerer keeps waiting
        // to be unobserved
        if (e.state == TSParking || e.state == TSDwelling || e.state == TSDeparting || e.state == TSLingering)
        {
            Transport* v = e.vehicle; // non-null (null rows dropped above)
            Person* d = e.driver;
            // a null driver (his body deleted in the window before the
            // entry's own crewDead despawn tick) KEEPS the row: dropping it
            // would leave the hull in the world untracked forever, while
            // UpdateParked's dead-driver guard releases hull+bodies with the
            // normal crewDead despawn on the first post-load tick
            e.state = LoadedParkState(e.state, d && v->Driver() == d);
            e.dwellDuration = 0;
        }
        e.stateTime = 0;
        _entries.Add(e);
    }
    // the danger ring is transient: no episode survives a load
    _danger.Clear();
    _dangerNow.Clear();
    // released remains: a row whose hull is gone but whose corpses or crew
    // group came back still has its teardown ahead of it (the hull went in
    // the window between two passes, and the save landed there).  This row is
    // the last thing that remembers them, so it stays for CleanupReleased to
    // finish on the first simulated pass - nothing is deleted in here, the
    // world serializer is still loading (issue #55)
    for (int i = _released.Size() - 1; i >= 0; i--)
    {
        const ReleasedEntry& r = _released[i];
        int bodies = 0;
        for (int b = 0; b < r.bodies.Size(); b++)
        {
            if (r.bodies[b].GetLink())
            {
                bodies++;
            }
        }
        if (!KeepLoadedReleased(r.vehicle.GetLink() != nullptr, bodies, r.group.GetLink() != nullptr))
        {
            _released.Delete(i);
        }
    }
    // fleeing drivers: prune dead links
    for (int i = _fleeing.Size() - 1; i >= 0; i--)
    {
        if (!_fleeing[i].person.GetLink())
        {
            _fleeing.Delete(i);
        }
    }
}

LSError Traffic::Serialize(ParamArchive& ar)
{
    if (ar.IsSaving())
    {
        _pending = _entries;
    }

    PARAM_CHECK(ar.Serialize("onSpawned", _handlers[TESpawned], 1, RString()))
    PARAM_CHECK(ar.Serialize("onDespawned", _handlers[TEDespawned], 1, RString()))
    PARAM_CHECK(ar.Serialize("onCommandeered", _handlers[TECommandeered], 1, RString()))
    PARAM_CHECK(ar.Serialize("onArrived", _handlers[TEArrived], 1, RString()))
    PARAM_CHECK(ar.Serialize("onDriverKilled", _handlers[TEDriverKilled], 1, RString()))
    PARAM_CHECK(ar.Serialize("onParked", _handlers[TEParked], 1, RString()))
    PARAM_CHECK(ar.Serialize("onDeparted", _handlers[TEDeparted], 1, RString()))
    // absent from pre-convoy-discipline saves: no handler
    PARAM_CHECK(ar.Serialize("onBailed", _handlers[TEBailed], 1, RString()))
    PARAM_CHECK(ar.Serialize("onPanicked", _handlers[TEPanicked], 1, RString()))
    PARAM_CHECK(ar.Serialize("Entries", _pending, 1))
    PARAM_CHECK(ar.Serialize("Released", _released, 1))
    PARAM_CHECK(ar.Serialize("Fleeing", _fleeing, 1))
    // an ambush queued in the tick-interval window before the save must
    // survive the load (same contract as the UndercoverSystem's pending
    // compromises); absent from older saves, which load an empty queue
    PARAM_CHECK(ar.Serialize("Ambushes", _ambushes, 1))

    if (ar.IsSaving())
    {
        _pending.Clear();
    }
    else if (ar.GetPass() == ParamArchive::PassSecond)
    {
        // the mission config was reparsed during the load's first pass and
        // the ZoneRegistry rebuilt its tables before this block runs (its
        // subclass precedes ours in World::Serialize); object refs were
        // resolved by this pass's SerializeRef
        LoadFromConfig();
        ApplyPendingLoad();
        _pending.Clear();
    }
    return LSOK;
}

} // namespace Poseidon::Guerrilla
