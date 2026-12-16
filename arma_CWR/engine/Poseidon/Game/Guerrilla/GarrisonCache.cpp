#include <Poseidon/Game/Guerrilla/GarrisonCache.hpp>
#include <Poseidon/Game/Guerrilla/TownPosts.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/Game/Guerrilla/AlertMachine.hpp> // D2 recovery: zone alert GREEN

#include <Poseidon/IO/ParamFileExt.hpp> // Pars / ExtParsMission
#include <Poseidon/IO/Serialization/ParamArchive.hpp>

#include <Evaluator/express.hpp> // GameState / GameValue (event dispatch, war level)

#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp> // GLOB_LAND surface Y
#include <Poseidon/World/Terrain/Roads.hpp>     // GRoadNet town road survey
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AICore.hpp>              // MaxGroups
#include <Poseidon/AI/VehicleAI.hpp>           // Rank
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp> // ArcadeWaypointInfo / CombatMode
#include <Poseidon/Network/Network.hpp>        // GetNetworkManager

#include <Random/randomGen.hpp>

#include <Poseidon/Foundation/Common/FltOpts.hpp> // toInt
#include <Poseidon/Foundation/Containers/BoolArray.hpp>
#include <Poseidon/Foundation/Enums/EnumNames.hpp>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/platform.hpp>

#include <limits.h>
#include <string.h>

extern SRef<EntityAI> GDummyVehicle; // the generic hull of the free-position search

// Shared command internals from Game/Commands/GameStateExtWorld.cpp - the
// bodies of createUnit / deleteVehicle without the script-value parsing.
// Global namespace, same forward-declaration idiom as NetworkClientOnMessage.
void CreateUnit(AIGroup* group, RString type, Vector3Par position, RString init, float skill, Rank rank);
void DeleteVehicle(Entity* veh);
// waypoint re-evaluation hook, mirrored from WaypointSetType
// (GameStateExtWorldWaypoint.cpp); defined at global scope in AIArcade.cpp
void OnWaypointsUpdated(Poseidon::AIGroupContext* context);

namespace Poseidon::Guerrilla
{

// Defined in GarrisonCacheCommands.cpp.  Referencing it from here forces the
// command TU (whose only other content is an INIT_MODULE registration) into
// the link - same pattern as EnsureZoneRegistryCommandsLinked.
void EnsureGarrisonCacheCommandsLinked();

// Process-lifetime singleton - no global constructor (see express.hpp's
// GGameState for the convention).
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wexit-time-destructors"
GarrisonCache& GarrisonCache::Instance()
{
    EnsureGarrisonCacheCommandsLinked();
    static GarrisonCache instance;
    return instance;
}
#pragma clang diagnostic pop

static float Dist2DSq(float ax, float az, float bx, float bz)
{
    float dx = ax - bx;
    float dz = az - bz;
    return dx * dx + dz * dz;
}

// ---------------------------------------------------------------------------
// lifecycle / config
// ---------------------------------------------------------------------------

void GarrisonCache::Clear()
{
    _tuning = GarrisonTuning();
    _states.Clear();
    for (int i = 0; i < NGarrisonEventTypes; i++)
    {
        _handlers[i] = RString();
    }
    _accum = 0;
    _pending.Clear();
}

void GarrisonCache::InitMission()
{
    Clear();
    LoadFromConfig();
}

void GarrisonCache::LoadFromConfig()
{
    const ParamEntry* zones = ExtParsMission.FindEntry("CfgGuerrillaZones");
    if (!zones)
    {
        zones = Pars.FindEntry("CfgGuerrillaZones");
    }
    LoadFromParams(zones);
}

void GarrisonCache::LoadFromParams(const ParamEntry* zonesCfg)
{
    _tuning = GarrisonTuning();
    _accum = 0;
    if (!zonesCfg)
    {
        return;
    }
    _tuning.cacheInterval = zonesCfg->ReadValue("cacheInterval", _tuning.cacheInterval);
    _tuning.groupSize = toInt(zonesCfg->ReadValue("groupSize", (float)_tuning.groupSize));
    _tuning.recoverInterval = zonesCfg->ReadValue("garrisonRecoverInterval", _tuning.recoverInterval);
    _tuning.townPosts = zonesCfg->ReadValue("townPosts", _tuning.townPosts ? 1.0f : 0.0f) != 0.0f;
    if (_tuning.groupSize < 1)
    {
        _tuning.groupSize = 1;
    }
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

bool GarrisonCache::IsActive() const
{
    return ZoneRegistry::Instance().IsActive();
}

bool GarrisonCache::IsSpawned(int zoneIndex) const
{
    if (zoneIndex < 0 || zoneIndex >= _states.Size())
    {
        return false;
    }
    return _states[zoneIndex].spawned;
}

int GarrisonCache::LiveCount(int zoneIndex) const
{
    if (zoneIndex < 0 || zoneIndex >= _states.Size() || !_states[zoneIndex].spawned)
    {
        return 0;
    }
    return CountAlive(_states[zoneIndex]);
}

int GarrisonCache::NGroups(int zoneIndex) const
{
    if (zoneIndex < 0 || zoneIndex >= _states.Size())
    {
        return 0;
    }
    return _states[zoneIndex].groups.Size();
}

AIGroup* GarrisonCache::GetGroup(int zoneIndex, int i) const
{
    if (zoneIndex < 0 || zoneIndex >= _states.Size())
    {
        return nullptr;
    }
    const GarrisonState& state = _states[zoneIndex];
    if (i < 0 || i >= state.groups.Size())
    {
        return nullptr;
    }
    return state.groups[i];
}

bool GarrisonCache::IsGuardGroup(int zoneIndex, const AIGroup* grp) const
{
    if (!grp || zoneIndex < 0 || zoneIndex >= _states.Size())
    {
        return false;
    }
    const GarrisonState& state = _states[zoneIndex];
    for (int g = 0; g < state.guards.Size(); g++)
    {
        const AIGroup* guard = state.guards[g];
        if (guard == grp)
        {
            return true;
        }
    }
    return false;
}

int GarrisonCache::CountAlive(const GarrisonState& state) const
{
    int alive = 0;
    for (int g = 0; g < state.groups.Size(); g++)
    {
        AIGroup* grp = state.groups[g];
        if (!grp)
        {
            continue;
        }
        for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
        {
            AIUnit* unit = grp->UnitWithID(u + 1);
            if (unit && unit->GetLifeState() == AIUnit::LSAlive)
            {
                alive++;
            }
        }
    }
    return alive;
}

// ---------------------------------------------------------------------------
// events
// ---------------------------------------------------------------------------

void GarrisonCache::SetEventHandler(GarrisonEventType type, RString handler)
{
    if (type < 0 || type >= NGarrisonEventTypes)
    {
        return;
    }
    _handlers[type] = handler;
}

RString GarrisonCache::GetEventHandler(GarrisonEventType type) const
{
    if (type < 0 || type >= NGarrisonEventTypes)
    {
        return RString();
    }
    return _handlers[type];
}

int GarrisonCache::EventTypeFromName(const char* name)
{
    if (!name)
    {
        return -1;
    }
    if (stricmp(name, "garrisonSpawned") == 0)
    {
        return GESpawned;
    }
    if (stricmp(name, "garrisonDespawned") == 0)
    {
        return GEDespawned;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// pure decision logic (unit-tested)
// ---------------------------------------------------------------------------

GarrisonAction GarrisonCache::Decide(const GarrisonDecisionInput& in, float cacheRadius, float despawnHysteresis)
{
    if (!in.occupierOwned)
    {
        // zone flipped away from the occupier: any leftover cache groups
        // are released (survivor write-back lands on the flipped record)
        return in.spawned ? GActDespawn : GActNone;
    }
    if (!in.playerValid)
    {
        // no live player: freeze rather than despawn (spawning.sqs keeps
        // polling getPos aP; freezing is the safe native equivalent)
        return GActNone;
    }
    if (!in.spawned)
    {
        bool near = in.playerDistSq <= cacheRadius * cacheRadius;
        return near && in.reserve >= 1 ? GActSpawn : GActNone;
    }
    float rOut = cacheRadius + despawnHysteresis;
    return in.playerDistSq > rOut * rOut ? GActDespawn : GActNone;
}

int GarrisonCache::StepRecover(const GarrisonRecoverInput& in, float elapsed, float interval, float cacheRadius,
                               float despawnHysteresis, float& clock)
{
    if (interval <= 0)
    {
        clock = 0;
        return 0;
    }
    if (!in.playerValid)
    {
        return 0; // freeze, like every other zone clock while the player is dead
    }
    float rOut = cacheRadius + despawnHysteresis;
    bool eligible = in.occupierOwned && !in.spawned && in.playerDistSq > rOut * rOut && in.alertGreen &&
                    in.capture <= 0 && in.resistancePresent == 0 && in.reserve < in.reserveMax;
    if (!eligible)
    {
        clock = 0;
        return 0;
    }
    clock += elapsed;
    int gained = 0;
    while (clock >= interval && in.reserve + (float)gained < in.reserveMax)
    {
        clock -= interval;
        gained++;
    }
    if (in.reserve + (float)gained >= in.reserveMax)
    {
        clock = 0; // at strength: the next loss starts a fresh interval
    }
    return gained;
}

int GarrisonCache::PlanGroups(int reserve, int groupSize, AutoArray<int>& takes)
{
    takes.Clear();
    if (groupSize < 1)
    {
        groupSize = 1;
    }
    int remaining = reserve;
    while (remaining > 0)
    {
        int take = remaining < groupSize ? remaining : groupSize;
        takes.Add(take);
        remaining -= take;
    }
    return takes.Size();
}

// ---------------------------------------------------------------------------
// world-touching internals (engine path only)
// ---------------------------------------------------------------------------

static Vector3 RandomNear(Vector3Par center, float radius)
{
    float x = center.X() + (GRandGen.RandomValue() * 2.0f - 1.0f) * radius;
    float z = center.Z() + (GRandGen.RandomValue() * 2.0f - 1.0f) * radius;
    float y = center.Y();
    if (GLandscape)
    {
        float dx, dz;
        y = GLOB_LAND->SurfaceYAboveWater(x, z, &dx, &dz);
    }
    return Vector3(x, y, z);
}

// Center + group creation are the shared Guerrilla helpers EnsureSideCenter /
// CreateSideGroup (ZoneRegistry.hpp) - the occupier may have no seeded units,
// so its command center is created on demand; the group mirrors GroupCreate
// (GameStateExtWorldConfig.cpp:693).

static void AddOrder(AIGroup* grp, Vector3Par pos, ArcadeWaypointType type, SpeedMode speed = SpeedUnchanged)
{
    ArcadeWaypointInfo& wp = grp->GetWaypoint(grp->AddWaypoint());
    wp.position = pos;
    wp.placement = 0;
    wp.type = type;
    wp.speed = speed;
}

// starts the orders added so far, combat mode YELLOW - mirrors WaypointAdd /
// WaypointSetType / GrpSetBehaviour / GrpSetCombatMode
static void StartOrders(AIGroup* grp, CombatMode behaviour = CMAware)
{
    if (grp->GetCurrent())
    {
        AIGroupContext context(grp);
        context._task = grp->GetCurrent()->_task;
        context._fsm = grp->GetCurrent()->_fsm;
        ::OnWaypointsUpdated(&context);
    }

    grp->SetCombatModeMajor(behaviour);
    grp->SetSemaphore(AI::SemaphoreYellow);
    PackedBoolArray all;
    for (int i = 0; i < MAX_UNITS_PER_GROUP; i++)
    {
        if (grp->UnitWithID(i + 1))
        {
            all.Set(i, true);
        }
    }
    grp->SendSemaphore(AI::SemaphoreYellow, all);

    GetNetworkManager().UpdateObject(grp);
}

// hold-the-zone posture from spawning.sqs: one waypoint on the zone, SENTRY
// for the officer group and GUARD otherwise
static void SetHoldPosture(AIGroup* grp, Vector3Par zonePos, bool firstGroup)
{
    AddOrder(grp, zonePos, firstGroup ? ACSENTRY : ACGUARD);
    StartOrders(grp);
}

// town roles (issue #72).  A guard gets a HOLD waypoint: the engine walks the
// group back to it after a fight, and it never completes, where SENTRY ends
// on the first enemy.  A patrol walks the circuit for good, SAFE like qrf.sqs
// leaves a GREEN zone (an AWARE group jogs).
static void SetTownOrders(AIGroup* grp, const TownPostPlan& plan, const TownGroupPlan& role)
{
    if (role.role == TGRoleGuard)
    {
        AddOrder(grp, plan.posts[role.post], ACHOLD);
        StartOrders(grp);
    }
    else
    {
        // born at circuit[0], so the first leg goes to circuit[1]
        const int n = plan.circuit.Size();
        for (int i = 1; i <= n; i++)
        {
            AddOrder(grp, plan.circuit[i % n], ACMOVE, SpeedLimited);
        }
        AddOrder(grp, plan.circuit[1 % n], ACCYCLE, SpeedLimited);
        StartOrders(grp, CMSafe);
    }
}

// ---------------------------------------------------------------------------
// town road survey (issue #72)
// ---------------------------------------------------------------------------

static constexpr float GuardRoadOffset = 7.0f;  // m from the road centre line to a guard post
static constexpr float GuardRoadClear = 0.5f;   // m a post keeps from any road surface
static constexpr float GuardSpotNudge = 3.0f;   // m the free-position search may move a post
static constexpr float GuardGroupSpread = 4.0f; // m the bodies are spread around their anchor
static constexpr float DryHeight = 0.5f;        // m above sea level
static constexpr int MaxTownLinks = 512;

static bool DryOffRoad(Vector3& pos)
{
    pos[1] = GLOB_LAND->SurfaceY(pos.X(), pos.Z());
    return pos.Y() >= DryHeight && !GRoadNet->IsOnRoad(pos, GuardRoadClear);
}

static bool FindShoulder(const RoadLink& link, Vector3Par centre, Vector3& out)
{
    const int n = link.NConnections();
    if (n < 2)
    {
        return false;
    }
    Vector3 along = link.PosConnections()[1] - link.PosConnections()[0];
    along[1] = 0;
    const float len = along.SizeXZ();
    if (len < 0.1f)
    {
        return false;
    }
    const Vector3 side(along.Z() / len * GuardRoadOffset, 0, -along.X() / len * GuardRoadOffset);
    for (int s = 0; s < 2; s++)
    {
        Vector3 pos = s == 0 ? centre + side : centre - side;
        if (DryOffRoad(pos))
        {
            out = pos;
            return true;
        }
    }
    return false;
}

// Every dry road link within radius that the road nearest the town centre
// connects to: a patrol can walk between any two of them.
static void SurveyTownRoads(Vector3Par centre, float radius, AutoArray<TownRoadSample>& out)
{
    out.Clear();
    if (!GRoadNet || !GLandscape)
    {
        return;
    }
    AutoArray<RoadLink*> open;
    float bestD2 = radius * radius;
    RoadLink* nearest = nullptr;
    const int cells = toIntCeil(radius * InvLandGrid);
    const int cx = toIntFloor(centre.X() * InvLandGrid);
    const int cz = toIntFloor(centre.Z() * InvLandGrid);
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
                if (!list[i])
                {
                    continue;
                }
                const Vector3 at = list[i]->GetCenter();
                const float d2 = Dist2DSq(at.X(), at.Z(), centre.X(), centre.Z());
                if (d2 < bestD2 && GLOB_LAND->SurfaceY(at.X(), at.Z()) >= DryHeight)
                {
                    bestD2 = d2;
                    nearest = list[i];
                }
            }
        }
    }
    if (!nearest)
    {
        return;
    }
    open.Add(nearest);
    for (int head = 0; head < open.Size(); head++)
    {
        const RoadLink& link = *open[head];
        TownRoadSample s;
        s.road = link.GetCenter();
        s.hasShoulder = FindShoulder(link, s.road, s.shoulder);
        out.Add(s);
        for (int c = 0; c < link.NConnections() && open.Size() < MaxTownLinks; c++)
        {
            RoadLink* next = link.Connections()[c];
            bool known = !next;
            for (int i = 0; i < open.Size() && !known; i++)
            {
                known = open[i] == next;
            }
            if (known)
            {
                continue;
            }
            const Vector3 at = next->GetCenter();
            if (Dist2DSq(at.X(), at.Z(), centre.X(), centre.Z()) <= radius * radius &&
                GLOB_LAND->SurfaceY(at.X(), at.Z()) >= DryHeight)
            {
                open.Add(next);
            }
        }
    }
}

// The free-position search is too dear to run on every link, so only the
// posts the planner picked are checked; a post inside a house or a wall
// strikes its link off the list and the town is planned again.
static bool PlanTownPosts(Vector3Par centre, float radius, int roster, int groupSize, TownPostPlan& plan)
{
    AutoArray<TownRoadSample> roads;
    SurveyTownRoads(centre, radius, roads);
    const int maxTries = 12;
    for (int t = 0; t < maxTries; t++)
    {
        if (!TownPosts::Plan(roads, centre, radius, roster, groupSize, plan))
        {
            return false;
        }
        bool clear = true;
        for (int p = 0; p < plan.posts.Size() && GDummyVehicle; p++)
        {
            const Vector3 post = plan.posts[p];
            Vector3 pos = post;
            Vector3 normal = VUp;
            const bool found = AIUnit::FindFreePosition(pos, normal, true, GDummyVehicle);
            if (found && Dist2DSq(pos.X(), pos.Z(), post.X(), post.Z()) <= GuardSpotNudge * GuardSpotNudge)
            {
                continue;
            }
            clear = false;
            for (int i = 0; i < roads.Size(); i++)
            {
                if (Dist2DSq(roads[i].shoulder.X(), roads[i].shoulder.Z(), post.X(), post.Z()) < 0.01f)
                {
                    roads[i].hasShoulder = false;
                }
            }
        }
        if (clear)
        {
            return true;
        }
    }
    return false;
}

void GarrisonCache::SyncStates()
{
    int n = ZoneRegistry::Instance().NZones();
    if (_states.Size() != n)
    {
        // config changed under us (mission (re)init); stale groups were
        // already dropped by Clear/InitMission
        _states.Clear();
        _states.Resize(n);
    }
}

void GarrisonCache::SpawnGarrison(int zoneIndex, float warLevel, AutoArray<GarrisonEventRecord>& fired)
{
    ZoneRegistry& registry = ZoneRegistry::Instance();
    ZoneRecord* z = registry.GetZoneMutable(zoneIndex);
    if (!z || zoneIndex >= _states.Size())
    {
        return;
    }
    GarrisonState& state = _states[zoneIndex];

    // the garrison always fields the campaign's occupier: a post's owner IS
    // that side, and an administered town is NEUTRAL (no roster of its own)
    const RString side = registry.OccupierSide();
    RString tierClass = registry.FactionTierClass(side, warLevel);
    if (tierClass.GetLength() == 0)
    {
        return; // no tier table for the occupier: leave the reserve untouched
    }
    RString officerClass = registry.FactionValue(side, "officer");
    if (officerClass.GetLength() == 0)
    {
        officerClass = tierClass;
    }

    AICenter* center = EnsureSideCenter(side);
    if (!center)
    {
        return;
    }

    AutoArray<int> takes;
    int reserve = toInt(z->garrison);
    // a town mans its approaches and streets (issue #72); a post, and a town
    // whose roads give no usable approach, keep the one zone-wide scatter
    TownPostPlan town;
    bool townPlanned = false;
    if (_tuning.townPosts && stricmp(z->type, "CITY") == 0)
    {
        townPlanned = PlanTownPosts(z->pos, registry.Tuning().zoneArea, reserve, _tuning.groupSize, town);
        if (!townPlanned)
        {
            LOG_INFO(Core, "GarrisonCache: town '{}' has no usable road approach, its garrison stands around the label",
                     (const char*)z->name);
        }
    }
    if (townPlanned)
    {
        for (int g = 0; g < town.groups.Size(); g++)
        {
            takes.Add(town.groups[g].bodies);
        }
    }
    else
    {
        PlanGroups(reserve, _tuning.groupSize, takes);
    }

    const float spread = townPlanned ? GuardGroupSpread : registry.Tuning().zoneArea / 3.0f;
    int spawned = 0;
    int remaining = reserve;
    bool firstGroup = true;
    for (int g = 0; g < takes.Size(); g++)
    {
        AIGroup* grp = CreateSideGroup(center);
        if (!grp)
        {
            // AICenter group slots exhausted: stop, the rest stays in reserve
            LOG_WARN(Core, "GarrisonCache: group budget exhausted spawning zone '{}'", (const char*)z->name);
            break;
        }
        // role-diverse composition (plan 15): the squad template fills MG/
        // AT/medic/sniper slots from the faction's tier role arrays; a
        // descriptor without role arrays composes all-riflemen - the exact
        // pre-plan-15 squad
        AutoArray<RString> classes;
        registry.FactionSquad(side, warLevel, takes[g], classes);
        const bool guard = townPlanned && town.groups[g].role == TGRoleGuard;
        Vector3 anchor = z->pos;
        if (townPlanned)
        {
            anchor = guard ? town.posts[town.groups[g].post] : town.circuit[0];
        }
        for (int u = 0; u < takes[g]; u++)
        {
            bool officer = firstGroup && u == 0;
            RString unitClass = u < classes.Size() ? classes[u] : tierClass;
            Vector3 pos = RandomNear(anchor, spread);
            int before = grp->NUnits();
            ::CreateUnit(grp, officer ? officerClass : unitClass, pos, RString(), officer ? 0.6f : 0.5f,
                         officer ? RankSergeant : RankPrivate);
            if (grp->NUnits() > before)
            {
                spawned++;
            }
        }
        remaining -= takes[g];
        if (grp->NUnits() == 0)
        {
            // nothing materialized (bad classname); drop the empty group
            grp->RemoveFromCenter();
            continue;
        }
        // ::CreateUnit never stores a leader: it asks Leader(), which falls back
        // to any live unit.  Without a stored one the group's waypoints and
        // `move` orders reach nobody, so neither the patrol nor the YELLOW
        // response would walk.
        center->SelectLeader(grp);
        if (townPlanned)
        {
            SetTownOrders(grp, town, town.groups[g]);
            LOG_INFO(Core, "GarrisonCache: town '{}' {} of {} at [{:.0f}, {:.0f}]", (const char*)z->name,
                     guard ? "guard post" : "street patrol", grp->NUnits(), anchor.X(), anchor.Z());
        }
        else
        {
            SetHoldPosture(grp, z->pos, firstGroup);
        }
        state.groups.Add(grp);
        if (guard)
        {
            state.guards.Add(grp);
        }
        firstGroup = false;
    }

    if (spawned == 0)
    {
        state.groups.Clear();
        state.guards.Clear();
        return; // reserve untouched; retried next tick
    }

    // the count now lives in the cache groups (see spawning.sqs #doSpawn);
    // anything the group budget refused stays behind as reserve.  Bodies
    // whose class failed to materialize inside a created group are NOT
    // returned to the reserve (a stored body beside a live garrison would
    // block a town's support gate forever); say so instead of dropping
    // them silently (issue #72).
    const int planned = reserve - (remaining > 0 ? remaining : 0);
    if (spawned < planned)
    {
        LOG_WARN(Core, "GarrisonCache: zone '{}' materialized {} of {} planned bodies; {} lost to unspawnable classes",
                 (const char*)z->name, spawned, planned, planned - spawned);
    }
    state.spawned = true;
    z->garrison = (float)(remaining > 0 ? remaining : 0);
    z->liveOccupiers = (float)spawned;

    GarrisonEventRecord ev;
    ev.type = GESpawned;
    ev.zoneIndex = zoneIndex;
    ev.count = spawned;
    fired.Add(ev);
}

void GarrisonCache::DespawnGarrison(int zoneIndex, AutoArray<GarrisonEventRecord>& fired)
{
    ZoneRegistry& registry = ZoneRegistry::Instance();
    ZoneRecord* z = registry.GetZoneMutable(zoneIndex);
    if (!z || zoneIndex >= _states.Size())
    {
        return;
    }
    GarrisonState& state = _states[zoneIndex];
    if (!state.spawned)
    {
        return;
    }

    int survivors = 0;
    for (int g = 0; g < state.groups.Size(); g++)
    {
        AIGroup* grp = state.groups[g];
        if (!grp)
        {
            continue;
        }
        // collect first - DeleteVehicle mutates the group's unit table
        AutoArray<Person*> bodies;
        for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
        {
            AIUnit* unit = grp->UnitWithID(u + 1);
            if (!unit)
            {
                continue;
            }
            if (unit->GetLifeState() == AIUnit::LSAlive)
            {
                survivors++;
            }
            Person* person = unit->GetPerson();
            if (person)
            {
                bodies.Add(person);
            }
        }
        // mirrors VehDelete / GroupDelete (Game/Commands)
        for (int b = 0; b < bodies.Size(); b++)
        {
            if (bodies[b]->IsLocal())
            {
                ::DeleteVehicle(bodies[b]);
            }
            else
            {
                GetNetworkManager().AskForDeleteVehicle(bodies[b]);
            }
        }
        if (grp->NUnits() == 0)
        {
            grp->RemoveFromCenter();
        }
    }
    state.groups.Clear();
    state.guards.Clear();
    state.spawned = false;

    // authoritative survivor write-back (spawning.sqs #dsDone)
    z->garrison = (float)survivors;
    z->liveOccupiers = 0;

    GarrisonEventRecord ev;
    ev.type = GEDespawned;
    ev.zoneIndex = zoneIndex;
    ev.count = survivors;
    fired.Add(ev);
}

// ---------------------------------------------------------------------------
// simulation
// ---------------------------------------------------------------------------

void GarrisonCache::Simulate(float deltaT)
{
    ZoneRegistry& registry = ZoneRegistry::Instance();
    if (!registry.IsActive())
    {
        return;
    }
    _accum += deltaT;
    if (_accum < _tuning.cacheInterval)
    {
        return;
    }
    const float elapsed = _accum;
    _accum = 0;

    World* world = GWorld;
    if (!world)
    {
        return;
    }
    SyncStates();

    bool playerValid = false;
    float playerX = 0;
    float playerZ = 0;
    Person* player = world->GetRealPlayer();
    if (player && !player->IsDammageDestroyed())
    {
        playerValid = true;
        playerX = player->Position().X();
        playerZ = player->Position().Z();
    }

    const float warLevel = ReadWarLevel();
    const float cacheRadius = registry.Tuning().cacheRadius;

    AutoArray<GarrisonEventRecord> fired;
    for (int i = 0; i < registry.NZones(); i++)
    {
        ZoneRecord* z = registry.GetZoneMutable(i);
        if (!z || i >= _states.Size())
        {
            continue;
        }
        GarrisonState& state = _states[i];
        if (state.spawned)
        {
            // deleted groups read back as null links; drop them, then keep
            // the zone's transient live-occupier mirror fresh
            state.groups.Compact();
            state.guards.Compact();
            z->liveOccupiers = (float)CountAlive(state);
        }

        // A reserve waiting beside a cache that holds no living body: the
        // garrison was wiped and the record refilled before this pass could
        // release it (a town retaken between two cache passes, issue #79),
        // or a group-budget remainder outlived the bodies that did spawn.
        // Release the dead groups (the same write-back as any despawn) and
        // keep the reserve, so Decide can materialize it this very pass;
        // otherwise the reserve would sit unspawned forever and hold a
        // town's support gate shut.
        if (state.spawned && z->garrison >= 1 && CountAlive(state) == 0 && registry.IsGarrisonable(*z))
        {
            const float waiting = z->garrison;
            DespawnGarrison(i, fired);
            z->garrison = waiting;
        }

        GarrisonDecisionInput in;
        // an occupier-held post or an occupier-administered town (issue #79
        // B2; the town model is documented at ZoneRegistry::IsAdministeredTown)
        in.occupierOwned = registry.IsGarrisonable(*z);
        in.spawned = state.spawned;
        in.reserve = z->garrison;
        in.playerValid = playerValid;
        in.playerDistSq = Dist2DSq(playerX, playerZ, z->pos.X(), z->pos.Z());

        switch (Decide(in, cacheRadius, DespawnHysteresis))
        {
            case GActSpawn:
                SpawnGarrison(i, warLevel, fired);
                break;
            case GActDespawn:
                DespawnGarrison(i, fired);
                break;
            default:
                break;
        }

        // D2 recovery on the stored reserve (issue #71): never while the
        // garrison is live, so a materialized post never grows a body
        GarrisonRecoverInput rec;
        rec.occupierOwned = in.occupierOwned;
        rec.spawned = state.spawned;
        rec.reserve = z->garrison;
        rec.reserveMax = z->garrisonMax;
        rec.playerValid = playerValid;
        rec.playerDistSq = in.playerDistSq;
        rec.alertGreen = AlertMachine::Instance().GetZoneState(i) == ASGreen;
        rec.capture = z->capture;
        rec.resistancePresent = z->lastGuer;
        int gained =
            StepRecover(rec, elapsed, _tuning.recoverInterval, cacheRadius, DespawnHysteresis, z->recoverClock);
        if (gained > 0)
        {
            z->garrison += (float)gained;
            LOG_INFO(Core, "Guerrilla: garrison at {} recovered {} (reserve {} of {})", (const char*)z->name, gained,
                     z->garrison, z->garrisonMax);
        }
    }
    // handlers run only after the cache's own state mutation completed
    DispatchEvents(fired);
}

void GarrisonCache::AdoptGroup(int zoneIndex, AIGroup* grp)
{
    SyncStates();
    ZoneRecord* z = ZoneRegistry::Instance().GetZoneMutable(zoneIndex);
    if (!grp || !z || zoneIndex >= _states.Size())
    {
        return;
    }
    GarrisonState& state = _states[zoneIndex];
    state.groups.Compact();
    SetHoldPosture(grp, z->pos, state.groups.Size() == 0);
    state.groups.Add(grp);
    state.spawned = true;
    z->liveOccupiers = (float)CountAlive(state);
}

void GarrisonCache::ForceDespawn(int zoneIndex)
{
    SyncStates();
    AutoArray<GarrisonEventRecord> fired;
    DespawnGarrison(zoneIndex, fired);
    DispatchEvents(fired);
}

void GarrisonCache::MarkSpawnedForTest(int zoneIndex, bool spawned)
{
    SyncStates();
    if (zoneIndex < 0 || zoneIndex >= _states.Size())
    {
        return;
    }
    _states[zoneIndex].spawned = spawned;
}

void GarrisonCache::DispatchEvents(const AutoArray<GarrisonEventRecord>& fired)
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
    ZoneRegistry& registry = ZoneRegistry::Instance();
    for (int i = 0; i < fired.Size(); i++)
    {
        const GarrisonEventRecord& ev = fired[i];
        RString handler = GetEventHandler(ev.type);
        if (handler.GetLength() == 0)
        {
            continue;
        }
        const ZoneRecord* z = registry.GetZone(ev.zoneIndex);
        if (!z)
        {
            continue;
        }

        GameArrayType pars;
        pars.Resize(3);
        pars[0] = (float)ev.zoneIndex;
        pars[1] = GameStringType(z->name);
        pars[2] = (float)ev.count;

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

LSError GarrisonCache::GarrisonSaveState::Serialize(ParamArchive& ar)
{
    PARAM_CHECK(ar.Serialize("name", name, 1, RString()))
    PARAM_CHECK(ar.Serialize("spawned", spawned, 1, false))
    // group refs resolve on the second load pass (SerializeRefs), after the
    // world's vehicle serializer has recreated the garrison units
    PARAM_CHECK(ar.SerializeRefs("Groups", groups, 1))
    PARAM_CHECK(ar.SerializeRefs("Guards", guards, 1))
    return LSOK;
}

void GarrisonCache::ApplyPendingLoad()
{
    ZoneRegistry& registry = ZoneRegistry::Instance();
    SyncStates();
    for (int r = 0; r < _pending.Size(); r++)
    {
        const GarrisonSaveState& row = _pending[r];
        // rows are matched to the rebuilt zone table by NAME; rows without
        // a config zone are dropped
        int index = registry.FindZoneIndex(row.name);
        if (index < 0 || !row.spawned)
        {
            continue;
        }
        GarrisonState& state = _states[index];
        state.groups.Clear();
        for (int g = 0; g < row.groups.Size(); g++)
        {
            if (row.groups[g].GetLink())
            {
                state.groups.Add(row.groups[g]);
            }
        }
        state.guards.Clear();
        for (int g = 0; g < row.guards.Size(); g++)
        {
            if (row.guards[g].GetLink())
            {
                state.guards.Add(row.guards[g]);
            }
        }
        ZoneRecord* z = registry.GetZoneMutable(index);
        if (state.groups.Size() > 0)
        {
            state.spawned = true;
            if (z)
            {
                z->liveOccupiers = (float)CountAlive(state);
            }
        }
        else
        {
            // spawned zone with no surviving group refs: the garrison was
            // wiped out before the save - reconcile to an empty zone
            state.spawned = false;
            if (z)
            {
                z->garrison = 0;
                z->liveOccupiers = 0;
            }
        }
    }
}

LSError GarrisonCache::Serialize(ParamArchive& ar)
{
    if (ar.IsSaving())
    {
        _pending.Clear();
        const ZoneRegistry& registry = ZoneRegistry::Instance();
        for (int i = 0; i < _states.Size(); i++)
        {
            if (!_states[i].spawned)
            {
                continue; // despawned strength lives on the ZoneRegistry row
            }
            const ZoneRecord* z = registry.GetZone(i);
            if (!z)
            {
                continue;
            }
            GarrisonSaveState row;
            row.name = z->name;
            row.spawned = true;
            row.groups = _states[i].groups;
            row.guards = _states[i].guards;
            _pending.Add(row);
        }
    }

    PARAM_CHECK(ar.Serialize("onGarrisonSpawned", _handlers[GESpawned], 1, RString()))
    PARAM_CHECK(ar.Serialize("onGarrisonDespawned", _handlers[GEDespawned], 1, RString()))
    PARAM_CHECK(ar.Serialize("Zones", _pending, 1))

    if (ar.IsSaving())
    {
        _pending.Clear();
    }
    else if (ar.GetPass() == ParamArchive::PassSecond)
    {
        // The mission config was reparsed during the load's first pass and
        // the ZoneRegistry rebuilt its tables just before this block runs
        // (its subclass precedes ours in World::Serialize), so rows can be
        // matched now; group refs were resolved by this pass's SerializeRefs.
        LoadFromConfig();
        ApplyPendingLoad();
        _pending.Clear();
    }
    return LSOK;
}

} // namespace Poseidon::Guerrilla
