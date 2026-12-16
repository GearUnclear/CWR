#include <Poseidon/Game/Guerrilla/AlertMachine.hpp>

#include <Poseidon/Game/Guerrilla/Traffic.hpp>
#include <Poseidon/Game/Guerrilla/Undercover.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/IO/Serialization/ParamArchive.hpp>

#include <Evaluator/express.hpp> // GameState / GameValue (event dispatch, VarGet)

#include <Poseidon/World/World.hpp>
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/AI/VehicleAI.hpp> // Target / TargetList

#include <Poseidon/Foundation/platform.hpp>

#include <float.h>
#include <string.h>

namespace Poseidon::Guerrilla
{

// Process-lifetime singleton - no global constructor (same convention as
// ZoneRegistry::Instance).
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wexit-time-destructors"
AlertMachine& AlertMachine::Instance()
{
    static AlertMachine instance;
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

void AlertMachine::Clear()
{
    _tuning = AlertTuning();
    _states.Clear();
    for (int i = 0; i < NAlertEventTypes; i++)
    {
        _handlers[i] = RString();
    }
    _accum = 0;
    _breakPending = false;
    _breakReason = RString();
    _pending.Clear();
}

void AlertMachine::LoadFromParams(const ParamEntry* zonesCfg)
{
    // tunables only; live per-zone state is reset solely by Clear so a
    // savegame's second-pass config rebuild does not wipe loaded state
    _tuning = AlertTuning();
    if (!zonesCfg)
    {
        return;
    }
    _tuning.alertInterval = zonesCfg->ReadValue("alertInterval", _tuning.alertInterval);
    _tuning.alertYellowKnows = zonesCfg->ReadValue("alertYellowKnows", _tuning.alertYellowKnows);
    _tuning.alertRedKnows = zonesCfg->ReadValue("alertRedKnows", _tuning.alertRedKnows);
    _tuning.alertWindowSeconds = zonesCfg->ReadValue("alertWindowSeconds", _tuning.alertWindowSeconds);
    _tuning.alertHeatYellow = zonesCfg->ReadValue("alertHeatYellow", _tuning.alertHeatYellow);
    _tuning.alertHeatRed = zonesCfg->ReadValue("alertHeatRed", _tuning.alertHeatRed);
    _tuning.alertHeatBreak = zonesCfg->ReadValue("alertHeatBreak", _tuning.alertHeatBreak);
    _tuning.undercoverHeatWitness = zonesCfg->ReadValue("undercoverHeatWitness", _tuning.undercoverHeatWitness);
    _tuning.trafficAmbushWindow = zonesCfg->ReadValue("trafficAmbushWindow", _tuning.trafficAmbushWindow);
    _tuning.trafficAmbushRadius = zonesCfg->ReadValue("trafficAmbushRadius", _tuning.trafficAmbushRadius);
    _tuning.trafficAmbushHeat = zonesCfg->ReadValue("trafficAmbushHeat", _tuning.trafficAmbushHeat);
}

// ---------------------------------------------------------------------------
// queries
// ---------------------------------------------------------------------------

int AlertMachine::GetZoneState(int index) const
{
    if (index < 0 || index >= _states.Size())
    {
        return ASGreen;
    }
    return _states[index].state;
}

bool AlertMachine::GetLastKnown(int index, Vector3& pos) const
{
    if (index < 0 || index >= _states.Size() || !_states[index].hasLastKnown)
    {
        return false;
    }
    pos = _states[index].lastKnown;
    return true;
}

float AlertMachine::GetZoneTimer(int index) const
{
    if (index < 0 || index >= _states.Size())
    {
        return 0;
    }
    return _states[index].timer;
}

// ---------------------------------------------------------------------------
// events
// ---------------------------------------------------------------------------

void AlertMachine::SetEventHandler(AlertEventType type, RString handler)
{
    if (type < 0 || type >= NAlertEventTypes)
    {
        return;
    }
    _handlers[type] = handler;
}

RString AlertMachine::GetEventHandler(AlertEventType type) const
{
    if (type < 0 || type >= NAlertEventTypes)
    {
        return RString();
    }
    return _handlers[type];
}

int AlertMachine::EventTypeFromName(const char* name)
{
    if (!name)
    {
        return -1;
    }
    if (stricmp(name, "alertChanged") == 0)
    {
        return AEAlertChanged;
    }
    if (stricmp(name, "undercoverBroken") == 0)
    {
        return AEUndercoverBroken;
    }
    return -1;
}

void AlertMachine::RequestBreak(RString reason)
{
    if (_breakPending)
    {
        return; // first reason wins until the next tick consumes it
    }
    _breakPending = true;
    _breakReason = reason;
}

// ---------------------------------------------------------------------------
// simulation
// ---------------------------------------------------------------------------

void AlertMachine::SyncZoneCount(int n)
{
    if (_states.Size() == n)
    {
        return;
    }
    // zone count changes only on (re)load; positional state is stale then
    _states.Resize(n);
    for (int i = 0; i < n; i++)
    {
        _states[i] = ZoneAlertState();
    }
}

void AlertMachine::Simulate(float deltaT)
{
    if (!GWorld)
    {
        return;
    }
    ZoneRegistry& registry = ZoneRegistry::Instance();
    if (!registry.IsActive())
    {
        return;
    }
    // undercover caches gate EntityAI::TrackTargets; refresh them every
    // frame (two VarGets + pointer reads), not just every alert tick, so
    // vehicle mounts/dismounts never see a tick of gate lag
    UndercoverSystem& undercover = UndercoverSystem::Instance();
    undercover.SyncCaches();
    _accum += deltaT;
    if (_accum < _tuning.alertInterval)
    {
        return;
    }
    float dt = _accum;
    _accum = 0;

    AlertTickInputs in;
    GatherInputs(in, registry);
    in.breakRequested = _breakPending;
    in.breakReason = _breakReason;
    _breakPending = false;
    _breakReason = RString();

    // gmBreakUndercover (fired EH): mark every occupier group currently
    // holding a known record of the subject - the marks drain right back
    // through in.compromises (world access lives here so EvaluateAlert
    // stays pure).  Every request marks; MarkAllWitnessesCompromised is
    // idempotent per group, so a repeat break only reaches groups that
    // gained a record since the last one (issue #19)
    if (BreakShouldMark(in))
    {
        undercover.MarkAllWitnessesCompromised(in.breakReason);
    }
    // per-observer compromises queued since the last tick (TrackTargets
    // exposures plus the marking above)
    undercover.ConsumeCompromises(in.compromises);
    // violent patrol/convoy ends queued since the last tick (the Traffic
    // despawn path)
    Traffic::Instance().ConsumeAmbushes(in.ambushes);

    AutoArray<AlertEventRecord> fired;
    EvaluateAlert(in, dt, registry, fired);
    // handlers run only after the machine's own state mutation completed
    DispatchEvents(fired, registry);
}

void AlertMachine::EvaluateAlert(const AlertTickInputs& in, float dt, ZoneRegistry& registry,
                                 AutoArray<AlertEventRecord>& fired)
{
    if (!registry.IsActive())
    {
        return;
    }
    const int n = registry.NZones();
    SyncZoneCount(n);

    // ---- undercover break (gmBreakUndercover, alert.sqs:83-104).  The
    // witness marking itself happened in Simulate (world access); event and
    // Heat flow through the compromise drain below, so a break nobody
    // witnessed stays silent (fired unseen = heard, not identified).  No
    // campaign latch here anymore: gmUndercover never drops under the
    // keep-cover lifecycle, so a latch re-armed on cover loss ate every
    // break after the campaign's first (issue #19).  The old global
    // vehicle-mount break is gone - vehicles resolve per observer
    // (Undercover.hpp vehicle policy).

    // ---- per-observer compromise notifications (UndercoverSystem drain)
    for (int c = 0; c < in.compromises.Size(); c++)
    {
        const UCCompromise& uc = in.compromises[c];
        // zone nearest the WITNESS - the group that made the identification
        int nearest = -1;
        float bestSq = FLT_MAX;
        for (int i = 0; i < n; i++)
        {
            const ZoneRecord* z = registry.GetZone(i);
            float dSq = Dist2DSq(uc.witnessPos.X(), uc.witnessPos.Z(), z->pos.X(), z->pos.Z());
            if (dSq < bestSq)
            {
                bestSq = dSq;
                nearest = i;
            }
        }
        if (uc.firstEver)
        {
            // campaign-first compromise: the big alarm
            if (nearest >= 0)
            {
                registry.HeatRaise(nearest, _tuning.alertHeatBreak);
            }
            AlertEventRecord ev;
            ev.type = AEUndercoverBroken;
            ev.reason = uc.reason;
            ev.zoneIndex = nearest; // the zone the diary line is about
            fired.Add(ev);
        }
        else if (nearest >= 0)
        {
            // a further witness group learned the face: local Heat, no event
            registry.HeatRaise(nearest, _tuning.undercoverHeatWitness);
        }
    }

    // ---- wiped patrol/convoy stimuli (Traffic drain).  Never force zone
    // state here - the FSM below recomputes it from knowledge every tick
    // and would silently revert a forced write.  Instead floor the zone's
    // acted-on knowledge for trafficAmbushWindow seconds: a patrol wipe
    // holds a YELLOW-band contact (steady - see the disengage-window hold
    // in the FSM), a convoy wipe an immediate RED-band contact.  lastKnown
    // becomes the ambush site, so the QRF drives to the wreck.  The FSM
    // debits this tick's dt from the window right below, so the effective
    // floor lifetime is trafficAmbushWindow minus one tick - intended, not
    // an off-by-one to "fix"
    RString occ = registry.OccupierSide();
    for (int c = 0; c < in.ambushes.Size(); c++)
    {
        const TrafficAmbush& am = in.ambushes[c];
        // nearest occupier-owned zone within trafficAmbushRadius of the wreck
        int zone = -1;
        float bestSq = _tuning.trafficAmbushRadius * _tuning.trafficAmbushRadius;
        for (int i = 0; i < n; i++)
        {
            const ZoneRecord* z = registry.GetZone(i);
            if (stricmp(z->owner, occ) != 0)
            {
                continue;
            }
            float dSq = Dist2DSq(am.pos.X(), am.pos.Z(), z->pos.X(), z->pos.Z());
            if (dSq < bestSq)
            {
                bestSq = dSq;
                zone = i;
            }
        }
        if (zone < 0)
        {
            // routes run occupier-zone-to-occupier-zone by construction:
            // fall back to the spawn-time origin - but only while the
            // occupier still HOLDS it (the queue survives saves and zones
            // flip owner mid-route; a wreck attributed to a zone the
            // resistance now holds would QRF the player's own town)
            zone = registry.FindZoneIndex(am.originZone);
            if (zone >= 0 && stricmp(registry.GetZone(zone)->owner, occ) != 0)
            {
                zone = -1;
            }
        }
        if (zone < 0)
        {
            continue; // nobody left to attribute it to: drop silently
        }
        ZoneAlertState& s = _states[zone];
        float floorKnows = am.kind == TKConvoy ? _tuning.alertRedKnows : _tuning.alertYellowKnows;
        // two wrecks in one zone: the severer (on a tie: newer) floor's
        // position wins the QRF fix; a QUALIFYING live fix gathered this
        // tick still overwrites it right back in the FSM below
        if (floorKnows >= s.stimulusKnows)
        {
            s.hasLastKnown = true;
            s.lastKnown = am.pos;
        }
        if (floorKnows > s.stimulusKnows)
        {
            s.stimulusKnows = floorKnows;
        }
        // a later patrol wipe re-arms an earlier convoy floor's window in
        // full, keeping the standing (severer) floor alive longer - intended
        if (_tuning.trafficAmbushWindow > s.stimulusTimer)
        {
            s.stimulusTimer = _tuning.trafficAmbushWindow;
        }
        // every ambush costs Heat on top of the FSM edge spikes, so repeat
        // ambushes inside a held window are not free (the compromise-drain
        // policy)
        registry.HeatRaise(zone, _tuning.trafficAmbushHeat);
    }

    // ---- per-zone FSM (alert.sqs:125-170)
    for (int i = 0; i < n; i++)
    {
        ZoneAlertState& s = _states[i];
        float gathered = i < in.zones.Size() ? in.zones[i].knows : 0.0f;
        float know = gathered;
        // the floor is the occupier garrison's memory of the wreck: once the
        // zone changes hands nobody is left there to act on it, and holding
        // it would QRF a zone the resistance now owns (issue #169).  Checked
        // here rather than on the capture event so script owner changes and
        // loaded saves are covered too; live gathered knowledge still counts
        if (stricmp(registry.GetZone(i)->owner, occ) != 0)
        {
            s.stimulusTimer = 0;
            s.stimulusKnows = 0;
        }
        // wiped-traffic stimulus floor, decaying with the tick
        if (s.stimulusTimer > 0)
        {
            if (s.stimulusKnows > know)
            {
                know = s.stimulusKnows;
            }
            s.stimulusTimer -= dt;
            if (s.stimulusTimer <= 0)
            {
                s.stimulusTimer = 0;
                s.stimulusKnows = 0;
            }
        }
        int oldState = s.state;
        int newState;

        if (know >= _tuning.alertRedKnows)
        {
            newState = ASRed;
            s.timer = 0;
        }
        else if (know >= _tuning.alertYellowKnows)
        {
            if (oldState == ASYellow)
            {
                if (gathered >= _tuning.alertYellowKnows)
                {
                    // already YELLOW with a LIVE contact: bleed the disengage
                    // countdown
                    s.timer -= dt;
                    if (s.timer <= 0)
                    {
                        newState = ASRed;
                        s.timer = 0;
                    }
                    else
                    {
                        newState = ASYellow;
                    }
                }
                else
                {
                    // the ambush floor alone holds the band: a wreck memory
                    // is not an engaged contact, so it must not bleed the
                    // window into RED (a held floor would otherwise oscillate
                    // YELLOW-RED every window, re-dispatching the QRF from a
                    // single wreck).  Hold YELLOW; the countdown resumes if a
                    // live contact appears.  The timer is frozen, not reset:
                    // intermittent live contact under a floor accumulates
                    // toward RED across the gaps - intended
                    newState = ASYellow;
                }
            }
            else
            {
                // entering YELLOW from GREEN, or de-escalating RED -> YELLOW:
                // (re)start the window
                newState = ASYellow;
                s.timer = _tuning.alertWindowSeconds;
            }
        }
        else
        {
            // band GREEN: lost contact -> calm from any state (recoverable)
            newState = ASGreen;
            s.timer = 0;
        }

        // last-known player position while the LIVE contact qualifies -
        // gathered, not the floored know: a stimulus floor must not promote
        // a garrison's sub-band fix over the wreck position it set above
        if (gathered >= _tuning.alertYellowKnows && i < in.zones.Size() && in.zones[i].hasLastKnown)
        {
            s.hasLastKnown = true;
            s.lastKnown = in.zones[i].lastKnown;
        }

        s.state = newState;

        // one-shot Heat spike on ESCALATION edges only (newState > oldState)
        if (newState > oldState)
        {
            registry.HeatRaise(i, newState == ASRed ? _tuning.alertHeatRed : _tuning.alertHeatYellow);
        }
        if (newState != oldState)
        {
            AlertEventRecord ev;
            ev.type = AEAlertChanged;
            ev.zoneIndex = i;
            ev.oldState = oldState;
            ev.newState = newState;
            fired.Add(ev);
        }
    }
}

void AlertMachine::GatherInputs(AlertTickInputs& in, const ZoneRegistry& registry) const
{
    const int n = registry.NZones();
    in.zones.Resize(n);
    for (int i = 0; i < n; i++)
    {
        in.zones[i] = AlertZoneInputs();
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
    GameState* gstate = world->GetGameState();
    if (gstate)
    {
        GameValue undercover = gstate->VarGet("gmundercover");
        in.undercover = undercover.GetType() == GameBool && (GameBoolType)undercover;
    }

    if (!in.playerValid)
    {
        return;
    }

    // per-zone knowsAbout: max FadingSideAccuracy of the player across the
    // occupier center's groups, each group assigned to the nearest zone
    // whose center is within zoneArea of its leader (or first alive unit).
    // No center == no occupier units == nothing perceives the player.
    RString occ = registry.OccupierSide();
    AICenter* occupier = FindSideCenter(occ);
    if (!occupier)
    {
        return;
    }
    // no kind filter on the traffic fallback below: this loop walks the
    // OCCUPIER center's groups only, so civ traffic (CIV side) never
    // reaches it
    const Traffic& traffic = Traffic::Instance();
    const float trafficRadiusSq = _tuning.trafficAmbushRadius * _tuning.trafficAmbushRadius;
    const float areaSq = registry.Tuning().zoneArea * registry.Tuning().zoneArea;
    for (int g = 0; g < occupier->NGroups(); g++)
    {
        AIGroup* grp = occupier->GetGroup(g);
        if (!grp)
        {
            continue;
        }
        AIUnit* refUnit = grp->Leader();
        if (!refUnit || refUnit->GetLifeState() != AIUnit::LSAlive)
        {
            refUnit = nullptr;
            for (int u = 0; u < MAX_UNITS_PER_GROUP && !refUnit; u++)
            {
                AIUnit* unit = grp->UnitWithID(u + 1);
                if (unit && unit->GetLifeState() == AIUnit::LSAlive)
                {
                    refUnit = unit;
                }
            }
        }
        if (!refUnit)
        {
            continue;
        }
        Vector3 pos = refUnit->Position();
        int zone = -1;
        float bestSq = areaSq;
        for (int i = 0; i < n; i++)
        {
            const ZoneRecord* z = registry.GetZone(i);
            float dSq = Dist2DSq(pos.X(), pos.Z(), z->pos.X(), z->pos.Z());
            if (dSq < bestSq)
            {
                bestSq = dSq;
                zone = i;
            }
        }
        if (zone < 0)
        {
            // a road patrol/convoy crew between zones sits outside every
            // zoneArea and used to be discarded (the STATUS.md ambient
            // traffic alert gap): attribute a live traffic group to the
            // nearest occupier-owned zone within trafficAmbushRadius instead
            if (traffic.IsTrafficGroup(grp))
            {
                float bestTrafficSq = trafficRadiusSq;
                for (int i = 0; i < n; i++)
                {
                    const ZoneRecord* z = registry.GetZone(i);
                    if (stricmp(z->owner, occ) != 0)
                    {
                        continue;
                    }
                    float dSq = Dist2DSq(pos.X(), pos.Z(), z->pos.X(), z->pos.Z());
                    if (dSq < bestTrafficSq)
                    {
                        bestTrafficSq = dSq;
                        zone = i;
                    }
                }
            }
        }
        if (zone < 0)
        {
            continue;
        }
        Target* tgt = grp->FindTarget(player);
        if (!tgt)
        {
            continue;
        }
        float know = tgt->FadingSideAccuracy();
        AlertZoneInputs& zi = in.zones[zone];
        if (know > zi.knows)
        {
            zi.knows = know;
            // last-known from the group's reported target position (the
            // knownTargets source); alert.sqs approximated with getPos aP
            if (tgt->IsKnown())
            {
                zi.hasLastKnown = true;
                zi.lastKnown = tgt->posReported;
            }
        }
    }

    // fallback for qualifying contacts without a usable target position:
    // the player's current position, like the script did
    for (int i = 0; i < n; i++)
    {
        AlertZoneInputs& zi = in.zones[i];
        if (zi.knows >= _tuning.alertYellowKnows && !zi.hasLastKnown)
        {
            zi.hasLastKnown = true;
            zi.lastKnown = player->Position();
        }
    }
}

void AlertMachine::DispatchEvents(const AutoArray<AlertEventRecord>& fired, const ZoneRegistry& registry)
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
        const AlertEventRecord& ev = fired[i];
        RString handler = GetEventHandler(ev.type);
        if (handler.GetLength() == 0)
        {
            continue;
        }

        GameArrayType pars;
        if (ev.type == AEAlertChanged)
        {
            const ZoneRecord* z = registry.GetZone(ev.zoneIndex);
            if (!z)
            {
                continue;
            }
            pars.Resize(4);
            pars[0] = (float)ev.zoneIndex;
            pars[1] = GameStringType(z->name);
            pars[2] = (float)ev.oldState;
            pars[3] = (float)ev.newState;
        }
        else
        {
            // [reason, zoneName]: the zone nearest the witness, so the diary
            // line can carry it; "" when the registry holds no zones
            const ZoneRecord* z = ev.zoneIndex >= 0 ? registry.GetZone(ev.zoneIndex) : nullptr;
            pars.Resize(2);
            pars[0] = GameStringType(ev.reason);
            pars[1] = GameStringType(z ? z->name : RString());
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

LSError AlertMachine::AlertSaveState::Serialize(ParamArchive& ar)
{
    PARAM_CHECK(ar.Serialize("name", name, 1, RString()))
    PARAM_CHECK(ar.Serialize("state", state, 1, (int)ASGreen))
    PARAM_CHECK(ar.Serialize("timer", timer, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("hasLastKnown", hasLastKnown, 1, false))
    PARAM_CHECK(ar.Serialize("lastKnown", lastKnown, 1, VZero))
    // absent from pre-traffic-alert saves: the defaults read back as no
    // stimulus floor (the breakLatched precedent - never a load failure)
    PARAM_CHECK(ar.Serialize("stimulusKnows", stimulusKnows, 1, 0.0f))
    PARAM_CHECK(ar.Serialize("stimulusTimer", stimulusTimer, 1, 0.0f))
    return LSOK;
}

void AlertMachine::ApplyPendingLoad(const ZoneRegistry& registry)
{
    SyncZoneCount(registry.NZones());
    for (int i = 0; i < _pending.Size(); i++)
    {
        const AlertSaveState& row = _pending[i];
        // saved rows are matched to the registry's zone table by NAME; rows
        // without a config zone are dropped, zones without a row keep GREEN
        int index = registry.FindZoneIndex(row.name);
        if (index < 0)
        {
            continue;
        }
        ZoneAlertState& s = _states[index];
        s.state = row.state;
        if (s.state < ASGreen || s.state > ASRed)
        {
            s.state = ASGreen;
        }
        s.timer = row.timer;
        s.hasLastKnown = row.hasLastKnown;
        s.lastKnown = row.lastKnown;
        s.stimulusKnows = row.stimulusKnows;
        s.stimulusTimer = row.stimulusTimer;
    }
}

LSError AlertMachine::Serialize(ParamArchive& ar, ZoneRegistry& registry)
{
    if (ar.IsSaving())
    {
        _pending.Clear();
        int n = _states.Size();
        if (n > registry.NZones())
        {
            n = registry.NZones();
        }
        for (int i = 0; i < n; i++)
        {
            const ZoneAlertState& s = _states[i];
            AlertSaveState row;
            row.name = registry.GetZone(i)->name;
            row.state = s.state;
            row.timer = s.timer;
            row.hasLastKnown = s.hasLastKnown;
            row.lastKnown = s.lastKnown;
            row.stimulusKnows = s.stimulusKnows;
            row.stimulusTimer = s.stimulusTimer;
            _pending.Add(row);
        }
    }

    PARAM_CHECK(ar.Serialize("onAlertChanged", _handlers[AEAlertChanged], 1, RString()))
    PARAM_CHECK(ar.Serialize("onUndercoverBroken", _handlers[AEUndercoverBroken], 1, RString()))
    // a gmBreakUndercover issued in the tick-interval window before the save
    // must survive the load (defaults keep older saves readable; the
    // pre-#19 "breakLatched" entry in older saves is simply not read)
    PARAM_CHECK(ar.Serialize("breakPending", _breakPending, 1, false))
    PARAM_CHECK(ar.Serialize("breakReason", _breakReason, 1, RString()))
    PARAM_CHECK(ar.Serialize("Zones", _pending, 1))

    if (ar.IsSaving())
    {
        _pending.Clear();
    }
    else if (ar.GetPass() == ParamArchive::PassSecond)
    {
        // ZoneRegistry::Serialize rebuilt its zone table from the reparsed
        // mission config earlier in this pass, so name lookups work now
        ApplyPendingLoad(registry);
        _pending.Clear();
    }
    return LSOK;
}

} // namespace Poseidon::Guerrilla
