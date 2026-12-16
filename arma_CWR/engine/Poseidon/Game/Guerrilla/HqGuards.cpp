#include <Poseidon/Game/Guerrilla/HqGuards.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>

#include <Poseidon/IO/ParamFileExt.hpp>
#include <Poseidon/IO/Serialization/ParamArchive.hpp>

#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp> // GLOB_LAND surface Y
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/AICore.hpp>
#include <Poseidon/AI/VehicleAI.hpp>           // Rank
#include <Poseidon/AI/Path/ArcadeWaypoint.hpp> // ArcadeWaypointInfo / CombatMode
#include <Poseidon/Network/Network.hpp>        // GetNetworkManager

#include <Poseidon/Foundation/Common/FltOpts.hpp> // toInt
#include <Poseidon/Foundation/Containers/BoolArray.hpp>
#include <Poseidon/Foundation/Framework/DebugLog.hpp>
#include <Poseidon/Foundation/platform.hpp>

#include <math.h>
#include <string.h>

// Shared command internals from Game/Commands - same forward-declaration
// idiom as GarrisonCache.cpp.
void CreateUnit(AIGroup* group, RString type, Vector3Par position, RString init, float skill, Rank rank);
void DeleteVehicle(Entity* veh);
// waypoint re-evaluation hook; defined at global scope in AIArcade.cpp
void OnWaypointsUpdated(Poseidon::AIGroupContext* context);

using namespace Poseidon;

namespace Poseidon::Guerrilla
{

// ---------------------------------------------------------------------------
// lifecycle / config
// ---------------------------------------------------------------------------

void HqGuards::Clear()
{
    _tuning = HqGuardTuning();
    _group = nullptr;
    _waiting = -1;
    _clock = 0;
    _retry = 0;
}

void HqGuards::LoadFromParams(const ParamEntry* zonesCfg)
{
    _tuning = HqGuardTuning();
    if (!zonesCfg)
    {
        return;
    }
    _tuning.count = toInt(zonesCfg->ReadValue("hqGuardCount", (float)_tuning.count));
    _tuning.interval = zonesCfg->ReadValue("hqGuardInterval", _tuning.interval);
    if (_tuning.count < 0)
    {
        _tuning.count = 0;
    }
    if (_tuning.count > MaxCount)
    {
        _tuning.count = MaxCount;
    }
    if (_tuning.interval < 0)
    {
        _tuning.interval = 0;
    }
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

AIGroup* HqGuards::Group() const
{
    return _group.GetLink();
}

int HqGuards::CountAlive() const
{
    AIGroup* grp = _group.GetLink();
    if (!grp)
    {
        return 0;
    }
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

// ---------------------------------------------------------------------------
// pure logic (unit-tested)
// ---------------------------------------------------------------------------

int HqGuards::Step(const HqGuardInput& in, float elapsed)
{
    const int room = _tuning.count - in.alive;
    if (room <= 0)
    {
        _clock = 0; // at strength: the next loss starts a fresh interval
        return 0;
    }
    if (!in.clear)
    {
        _clock = 0;
        return 0;
    }
    const int waiting = _waiting < 0 ? _tuning.count : _waiting;
    if (waiting > 0)
    {
        return waiting < room ? waiting : room;
    }
    if (!in.held || _tuning.interval <= 0)
    {
        _clock = 0;
        return 0;
    }
    _clock += elapsed;
    if (_clock < _tuning.interval)
    {
        return 0;
    }
    _clock = _tuning.interval; // due; a man who cannot appear yet stays due
    return in.playerNear ? 0 : 1;
}

void HqGuards::Fielded(int n)
{
    if (n <= 0)
    {
        return;
    }
    _clock = 0;
    const int waiting = _waiting < 0 ? _tuning.count : _waiting;
    _waiting = waiting > n ? waiting - n : 0;
}

void HqGuards::CarryOver(int alive)
{
    if (_waiting >= 0)
    {
        _waiting += alive;
    }
    _clock = 0;
    _retry = 0;
}

bool HqGuards::CountsAsPresence(const char* zoneOwner, const char* resistanceSide)
{
    return zoneOwner && resistanceSide && stricmp(zoneOwner, resistanceSide) == 0;
}

// ---------------------------------------------------------------------------
// world path
// ---------------------------------------------------------------------------

// Hold the HQ: HOLD (unlike SENTRY) is not completed by the first contact, so
// the group returns to its post after a fight.  Waypoint plumbing as in
// GarrisonCache's SetHoldPosture.
static void PostAt(AIGroup* grp, Vector3Par pos)
{
    const int index = grp->AddWaypoint();
    ArcadeWaypointInfo& wp = grp->GetWaypoint(index);
    wp.position = pos;
    wp.placement = 0;
    wp.type = ACHOLD;
    if (grp->GetCurrent())
    {
        AIGroupContext context(grp);
        context._task = grp->GetCurrent()->_task;
        context._fsm = grp->GetCurrent()->_fsm;
        ::OnWaypointsUpdated(&context);
    }
    GetNetworkManager().UpdateObject(grp);
}

static void SetAlert(AIGroup* grp)
{
    grp->SetCombatModeMajor(CMAware);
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

int HqGuards::Spawn(int n, Vector3Par hqPos)
{
    const ZoneRegistry& registry = ZoneRegistry::Instance();
    const RString side = registry.ResistanceSide();
    const RString guardClass = registry.FactionCivTierClass(side, ReadWarLevel());
    if (guardClass.GetLength() == 0)
    {
        return 0; // this faction has no civilian-clothed fighters
    }
    AIGroup* grp = _group.GetLink();
    const bool fresh = !grp;
    if (fresh)
    {
        grp = CreateSideGroup(EnsureSideCenter(side));
        if (!grp)
        {
            LOG_WARN(Core, "HqGuards: no free group for the headquarters guard");
            return 0;
        }
    }
    const int before = grp->NUnits();
    for (int i = 0; i < n; i++)
    {
        // evenly spaced posts; CreateUnit nudges each to a free position
        const float bearing = 2.0f * 3.14159265f * (float)(before + i) / (float)_tuning.count;
        Vector3 pos = hqPos + Vector3(sinf(bearing) * PostRadius, 0, cosf(bearing) * PostRadius);
        pos[1] = GLOB_LAND->SurfaceYAboveWater(pos.X(), pos.Z());
        const bool leads = fresh && i == 0;
        ::CreateUnit(grp, guardClass, pos, RString(), 0.5f, leads ? RankSergeant : RankPrivate);
    }
    const int fielded = grp->NUnits() - before;
    if (grp->NUnits() == 0)
    {
        LOG_WARN(Core, "HqGuards: guard class '{}' did not materialize", (const char*)guardClass);
        grp->RemoveFromCenter();
        return 0;
    }
    if (fresh)
    {
        _group = grp;
        PostAt(grp, hqPos);
    }
    SetAlert(grp);
    return fielded;
}

void HqGuards::Tick(const ZoneRecord& zone, Vector3Par hqPos, float elapsed)
{
    if (!GWorld || !GLandscape)
    {
        return;
    }
    if (_retry > 0)
    {
        _retry -= elapsed;
        return;
    }
    const ZoneRegistry& registry = ZoneRegistry::Instance();
    HqGuardInput in;
    in.alive = CountAlive();
    in.clear = stricmp(zone.owner, registry.OccupierSide()) != 0 && zone.lastOcc == 0 && zone.garrison < 1 &&
               zone.lastGarrisonLive == 0;
    in.held = CountsAsPresence(zone.owner, registry.ResistanceSide());
    if (Person* player = GWorld->GetRealPlayer())
    {
        const float dx = player->Position().X() - hqPos.X();
        const float dz = player->Position().Z() - hqPos.Z();
        in.playerNear = dx * dx + dz * dz < UnseenDistance * UnseenDistance;
    }
    const int n = Step(in, elapsed);
    if (n <= 0)
    {
        return;
    }
    const int fielded = Spawn(n, hqPos);
    if (fielded == 0)
    {
        _retry = RetryInterval;
        return;
    }
    Fielded(fielded);
    LOG_INFO(Core, "HqGuards: {} guard(s) took post at the headquarters in '{}'", fielded, (const char*)zone.name);
}

void HqGuards::OnHqMoved()
{
    AIGroup* grp = _group.GetLink();
    CarryOver(CountAlive());
    _group = nullptr;
    if (!grp)
    {
        return;
    }
    // collect first - DeleteVehicle mutates the group's unit table
    AutoArray<Person*> bodies;
    for (int u = 0; u < MAX_UNITS_PER_GROUP; u++)
    {
        AIUnit* unit = grp->UnitWithID(u + 1);
        if (unit && unit->GetPerson() && unit->GetLifeState() == AIUnit::LSAlive)
        {
            bodies.Add(unit->GetPerson());
        }
    }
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

// ---------------------------------------------------------------------------
// serialization
// ---------------------------------------------------------------------------

LSError HqGuards::SerializeFields(ParamArchive& ar)
{
    // the men ride the world's vehicle serializer; the group ref resolves on
    // the second load pass
    PARAM_CHECK(ar.SerializeRef("guardGroup", _group, 1))
    PARAM_CHECK(ar.Serialize("guardsWaiting", _waiting, 1, -1))
    PARAM_CHECK(ar.Serialize("guardClock", _clock, 1, 0.0f))
    if (ar.IsLoading())
    {
        _retry = 0;
    }
    return LSOK;
}

} // namespace Poseidon::Guerrilla
