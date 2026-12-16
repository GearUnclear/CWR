// Script commands of the giant-creature support. The contract other features
// rely on is experiments/kaiju/features/engine/API.md; keep the two in step.
//
// Every command takes one array (or one value) and answers false, 0 or an
// empty array on a malformed argument instead of raising a script error, so
// a caller's fallback path stays quiet.

#include <Poseidon/Game/Kaiju/KaijuService.hpp>
#include <Poseidon/Game/Kaiju/KaijuMath.hpp>
#include <Poseidon/Game/Kaiju/KaijuBeam.hpp>
#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Game/Commands/GameStateExtCommon.hpp>
#include <Poseidon/Graphics/Rendering/Effects/ParticleDrop.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp>
#include <Poseidon/World/Scene/Camera/Camera.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/Foundation/Modules/Modules.hpp>
#include <Poseidon/Foundation/platform.hpp>

using namespace Poseidon;
using namespace Poseidon::Kaiju;

namespace Poseidon::Kaiju
{
void EnsureKaijuCommandsLinked() {}
} // namespace Poseidon::Kaiju

namespace
{
// Bumped whenever a command or trait is added, so scripts can ask for a
// feature level: 1 = far draw, shake, traits, light, emitter, steer, hits,
// knockback, footfalls; 2 = the traits glow, farGlow, plantBlend, pace and
// bodySink and lodPin, kjSteer's rate, kjGround, a destroyed church collapses;
// 3 = glow bands (kjGlowSel, kjGlowSelGet, kjGlowWave); 4 = the glow band
// look 3 (traits glowLook, glowShade) and the aim layer (kjAim, kjAimBones,
// kjAimGet, config aimBones[]); 5 = glow look 5 (glowLook 2 and the traits glowColR/G/B,
// glowHotR/G/B, glowTex, glowFacet, glowGain), the rim light (rimLight, rimWidth) and lightDay;
// 6 = the beam's fire through the native fire lane (kjFireLane, kjBeamFire);
// 7 = a building the beam touches set alight with certainty (kjBeamIgnite);
// 8 = the beam as a 99999 degree heat source on what it touches (kjBeamHeat)
// and on the ground it sweeps (kjBeamGround).
// (kjBeamTouch, what the drawn beam touches, is asked for by its own nular
// kjBeamTouchVersion, not by this number: it lands on more than one branch.
// So is kjDrop, a `drop` with a capped depth pull, by kjDropVersion.)
constexpr float kApiVersion = 8.0f;

bool IsNum(GameValuePar v)
{
    return v.GetType() == GameScalar;
}
bool IsStr(GameValuePar v)
{
    return v.GetType() == GameString;
}
bool IsObj(GameValuePar v)
{
    return v.GetType() == GameObject;
}
bool IsArr(GameValuePar v)
{
    return v.GetType() == GameArray;
}

GameValue PosValue(const GameState* state, Vector3Par pos)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(3);
    array[0] = pos.X();
    array[1] = pos.Z();
    array[2] = pos.Y();
    return value;
}

Gait GaitFromName(const char* name)
{
    if (!stricmp(name, "walk"))
    {
        return GaitWalk;
    }
    if (!stricmp(name, "slow"))
    {
        return GaitSlow;
    }
    if (!stricmp(name, "fast"))
    {
        return GaitFast;
    }
    return GaitStop;
}

GameValue Version(const GameState*)
{
    return kApiVersion;
}

// kjSet [unit, "trait", value]
GameValue Set(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() != 3 || !IsObj(a[0]) || !IsStr(a[1]) || !(IsNum(a[2]) || a[2].GetType() == GameBool))
    {
        return false;
    }
    float value = IsNum(a[2]) ? (float)a[2] : ((bool)a[2] ? 1.0f : 0.0f);
    return SetTrait(GetObject(a[0]), GameStringType(a[1]), value);
}

// kjGet [unit, "trait"]
GameValue Get(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    float value = 0;
    if (a.Size() != 2 || !IsObj(a[0]) || !IsStr(a[1]) || !GetTrait(GetObject(a[0]), GameStringType(a[1]), value))
    {
        return -1.0f;
    }
    return value;
}

// kjClear unit
GameValue Clear(const GameState*, GameValuePar oper)
{
    RemoveUnit(GetObject(oper));
    return true;
}

// kjShake [positionOrObject, strength, fullRadius, zeroRadius, duration, rate]
GameValue Shake(const GameState* state, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() < 5 || a.Size() > 6)
    {
        return false;
    }
    for (int i = 1; i < a.Size(); i++)
    {
        if (!IsNum(a[i]))
        {
            return false;
        }
    }
    Vector3 pos;
    if (IsObj(a[0]))
    {
        Object* obj = GetObject(a[0]);
        if (!obj)
        {
            return false;
        }
        pos = obj->Position();
    }
    else if (!IsArr(a[0]) || !GetPos(state, pos, a[0]))
    {
        return false;
    }
    AddTremor(pos, a[1], a[2], a[3], a[4], a.Size() == 6 ? (float)a[5] : 7.0f);
    return true;
}

// kjShakeGain: the tremor gain the camera feels right now
GameValue ShakeGain(const GameState*)
{
    if (!GScene || !GScene->GetCamera())
    {
        return 0.0f;
    }
    return ShakeGainAt(GScene->GetCamera()->Position());
}

// kjLight [unit, "slot", "memoryPoint" or [x, y, z] model offset, [r, g, b], brightness]
GameValue LightCmd(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() != 5 || !IsObj(a[0]) || !IsStr(a[1]) || !IsArr(a[3]) || !IsNum(a[4]))
    {
        return false;
    }
    const GameArrayType& c = a[3];
    if (c.Size() != 3 || !IsNum(c[0]) || !IsNum(c[1]) || !IsNum(c[2]))
    {
        return false;
    }
    RString point;
    Vector3 offset = VZero;
    if (IsStr(a[2]))
    {
        point = GameStringType(a[2]);
    }
    else if (IsArr(a[2]))
    {
        // model space, written the way scripts write positions: [right, forward, up]
        const GameArrayType& o = a[2];
        if (o.Size() != 3 || !IsNum(o[0]) || !IsNum(o[1]) || !IsNum(o[2]))
        {
            return false;
        }
        offset = Vector3(o[0], o[2], o[1]);
    }
    else
    {
        return false;
    }
    return SetLight(GetObject(a[0]), GameStringType(a[1]), point, offset, Color(c[0], c[1], c[2]), a[4]);
}

// kjEmitter [unit, "slot", dropArray, particlesPerSecond]
GameValue Emitter(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() != 4 || !IsObj(a[0]) || !IsStr(a[1]) || !IsArr(a[2]) || !IsNum(a[3]))
    {
        return false;
    }
    const GameArrayType& drop = a[2];
    float rate = a[3];
    if (rate > 0 && drop.Size() != 18 && drop.Size() != 19)
    {
        return false;
    }
    return SetEmitter(GetObject(a[0]), GameStringType(a[1]), a[2], rate);
}

// kjSteer [unit, position or heading in degrees, "walk" | "slow" | "fast" | "stop", arriveRadius, rate]
// rate (optional, default 1): the rate the gait's clip plays at, 1 = its own speed
GameValue Steer(const GameState* state, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() < 3 || a.Size() > 5 || !IsObj(a[0]) || !IsStr(a[2]))
    {
        return false;
    }
    float rate = a.Size() == 5 && IsNum(a[4]) ? (float)a[4] : 1.0f;
    if (rate <= 0)
    {
        rate = 1.0f;
    }
    Object* obj = GetObject(a[0]);
    if (!dyn_cast<Man>(obj))
    {
        return false;
    }
    Gait gait = GaitFromName(GameStringType(a[2]));
    if (IsNum(a[1]))
    {
        return SetSteerHeading(obj, (float)a[1] * (H_PI / 180.0f), gait, rate);
    }
    Vector3 pos;
    if (!GetPos(state, pos, a[1]))
    {
        return false;
    }
    float arrive = a.Size() >= 4 && IsNum(a[3]) ? (float)a[3] : 0.0f;
    if (arrive <= 0)
    {
        arrive = floatMax(obj->GetRadius() * 0.25f, 3.0f);
    }
    return SetSteerPos(obj, pos, gait, arrive, rate);
}

// kjSteerStop unit
GameValue SteerStop(const GameState*, GameValuePar oper)
{
    StopSteer(GetObject(oper));
    return true;
}

// kjSteerState unit -> [active, arrived, metres left]
GameValue SteerState(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(3);
    Object* obj = GetObject(oper);
    Unit* u = FindUnit(obj);
    bool active = u && u->steer;
    array[0] = active;
    array[1] = active && u->arrived;
    float left = -1;
    if (active && u->steerToPos)
    {
        float dx = u->steerPos.X() - obj->Position().X();
        float dz = u->steerPos.Z() - obj->Position().Z();
        left = sqrt(dx * dx + dz * dz);
    }
    array[2] = left;
    return value;
}

// kjHits unit -> [[attacker, "ammo", model position, damage, time, world position], ...], oldest first;
// empties the queue. Positions are [x, y, z]: model space is [right, forward, up], world z is above sea level.
GameValue Hits(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    Unit* u = FindUnit(GetObject(oper));
    if (!u)
    {
        return value;
    }
    for (const HitRecord& r : u->hits)
    {
        GameValue rec = state->CreateGameValue(GameArray);
        GameArrayType& ra = rec;
        ra.Resize(6);
        ra[0] = CreateGameObject(r.attacker.GetLink());
        ra[1] = r.ammo;
        ra[2] = PosValue(state, r.modelPos);
        ra[3] = r.delta;
        ra[4] = r.time;
        ra[5] = PosValue(state, r.worldPos);
        array.Add(rec);
    }
    u->hits.clear();
    return value;
}

// kjImpulse [object, [x, y, z] velocity change in m/s]
GameValue Impulse(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    Vector3 dv;
    if (a.Size() != 2 || !IsObj(a[0]) || !IsArr(a[1]) || !GetVector(dv, a[1]))
    {
        return false;
    }
    return Knockback(GetObject(a[0]), dv);
}

// kjDamage [victim, owner, position or object or 0, hit, range]
// Explosion-style damage through the normal damage path (armour, hit zones,
// events, kill credit to the owner) with no shot and no effects. A position
// of 0 means the victim's own centre.
GameValue Damage(const GameState* state, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() != 5 || !IsObj(a[0]) || !IsNum(a[3]) || !IsNum(a[4]))
    {
        return false;
    }
    Object* victim = GetObject(a[0]);
    if (!victim || !victim->GetShape())
    {
        return false;
    }
    EntityAI* owner = IsObj(a[1]) ? dyn_cast<EntityAI>(GetObject(a[1])) : nullptr;
    Vector3 pos = victim->COMPosition();
    if (IsObj(a[2]))
    {
        Object* at = GetObject(a[2]);
        if (at)
        {
            pos = at->Position();
        }
    }
    else if (IsArr(a[2]) && !GetPos(state, pos, a[2]))
    {
        return false;
    }
    victim->IndirectDammage(nullptr, owner, pos, a[3], floatMax((float)a[4], 0.1f));
    return true;
}

// kjRoar [unit, "CfgSounds class" or "", revealRadius, fearRadius, fearSeconds] -> [groups revealed to, groups fleeing]
GameValue RoarCmd(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(2);
    array[0] = 0.0f;
    array[1] = 0.0f;
    const GameArrayType& a = oper;
    if (a.Size() < 4 || a.Size() > 5 || !IsObj(a[0]) || !IsStr(a[1]) || !IsNum(a[2]) || !IsNum(a[3]) ||
        (a.Size() == 5 && !IsNum(a[4])))
    {
        return value;
    }
    int revealed = 0, fled = 0;
    Roar(GetObject(a[0]), GameStringType(a[1]), a[2], a[3], a.Size() == 5 ? (float)a[4] : 45.0f, revealed, fled);
    array[0] = (float)revealed;
    array[1] = (float)fled;
    return value;
}

// kjPoint [object, "memoryPoint"] or kjPoint [object, [right, forward, up]]
// -> [x, y, z above sea level] in the current pose, or [] when there is no such point
GameValue Point(const GameState* state, GameValuePar oper)
{
    GameValue none = state->CreateGameValue(GameArray);
    const GameArrayType& a = oper;
    if (a.Size() != 2 || !IsObj(a[0]))
    {
        return none;
    }
    Object* obj = GetObject(a[0]);
    if (!obj)
    {
        return none;
    }
    Vector3 world;
    if (IsStr(a[1]))
    {
        if (!PointWorld(obj, GameStringType(a[1]), world))
        {
            return none;
        }
    }
    else if (IsArr(a[1]))
    {
        const GameArrayType& o = a[1];
        if (o.Size() != 3 || !IsNum(o[0]) || !IsNum(o[1]) || !IsNum(o[2]))
        {
            return none;
        }
        world = obj->PositionModelToWorld(Vector3(o[0], o[2], o[1]));
    }
    else
    {
        return none;
    }
    return PosValue(state, world);
}

// kjGround [x, y] -> [height of the ground above sea level, metres of water over it]
// The ground is the terrain itself, also under the sea (a script can only read
// the surface there: an object set on the sea floats). Version 2.
GameValue Ground(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    const GameArrayType& a = oper;
    if (a.Size() < 2 || !IsNum(a[0]) || !IsNum(a[1]) || !GLandscape)
    {
        return value;
    }
    const float ground = GLandscape->SurfaceY((float)a[0], (float)a[1]);
    const float water = GLandscape->GetSeaLevel() - ground;
    array.Resize(2);
    array[0] = ground;
    array[1] = water > 0 ? water : 0.0f;
    return value;
}

// kjFireLane -> true while the native fire lane is on (POSEIDON_XP_FIRESPREAD,
// World/Simulation/FireSpreadWorld.hpp): the beam then lights its fires
// through kjBeamFire and spawns none of its own.
GameValue FireLane(const GameState*)
{
    return firespread::Enabled();
}

// kjBeamFire [x, y, why, strength, burnRadius] -> the fuel cells the native
// fire lane lit (0 or more), or -1 while the lane is off or on a malformed
// argument (the caller then keeps its own fire). why is "trail", "razed",
// "heat" or "wreck" (KaijuMath.hpp PlanBeamFire): the lane is asked to light
// its fuel cells round (x, y) and to pass a fireball's heat over its buildings
// there; whether anything catches, spreads and burns out is the lane's.
GameValue BeamFire(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (!firespread::Enabled() || !GLandscape || a.Size() < 5 || !IsNum(a[0]) || !IsNum(a[1]) || !IsStr(a[2]) ||
        !IsNum(a[3]) || !IsNum(a[4]))
    {
        return -1.0f;
    }
    const RString word = GameStringType(a[2]);
    BeamFireWhy why = BeamFireWhy::Trail;
    if (!ParseBeamFireWhy((const char*)word, why))
    {
        return -1.0f;
    }
    const float x = (float)a[0], z = (float)a[1];
    const Vector3 pos(x, GLandscape->SurfaceY(x, z), z);
    const BeamFirePlan plan = PlanBeamFire(why, (float)a[3], (float)a[4]);
    int cells = 0;
    if (plan.cellRadiusM > 0.0f)
    {
        cells = firespread::NotifyIgniteArea(pos, plan.cellRadiusM);
    }
    if (plan.buildingRadiusM > 0.0f)
    {
        firespread::NotifyBuildingHeat(pos, plan.buildingRadiusM);
    }
    LOG_INFO(Script, "KJBEAM fire lane: why={} x={:.1f} z={:.1f} cellR={:.1f} bldR={:.1f} cells={}", (const char*)word,
             x, z, plan.cellRadiusM, plan.buildingRadiusM, cells);
    return (float)cells;
}

// kjBeamIgnite [building, "ignite" | "state"] -> 1 alight (caught), 0 lit and
// about to catch ("state": not alight), -1 while the native fire lane is off,
// for an object the lane never burns, or for one destroyed before it caught.
// "ignite" sets it alight now with certainty, never a roll
// (firespread::NotifyIgniteBuilding): the beam's devastation. With heat
// physics it catches at the lane's next heat step, so the beam holds its fall
// until this says 1 (a destroyed building that has not caught never catches).
GameValue BeamIgnite(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (!firespread::Enabled() || a.Size() < 1 || !IsObj(a[0]))
    {
        return -1.0f;
    }
    const bool ignite = a.Size() < 2 || !IsStr(a[1]) || strcmpi((const char*)GameStringType(a[1]), "state") != 0;
    Object* o = GetObject(a[0]);
    const int r = firespread::NotifyIgniteBuilding(o, ignite);
    if (ignite)
    {
        LOG_INFO(Script, "KJBEAM ignite building: {} -> {}",
                 o && o->GetShape() ? (const char*)o->GetShape()->GetName() : "none", r);
    }
    return (float)r;
}

// kjBeamHeat [object, [x, y, z] the contact point (world, z up), core radius
// (m), seconds the core dwells on it] -> 2 a building blown out and fully
// involved, 1 taken (a building alight, a vehicle's tank flash-boiled, a
// man's burns), -1 while the native fire lane is off, on a malformed
// argument, for a thing it does not heat or one already destroyed. The beam
// as what it is, an object at about 99999 degrees: the lane's laws answer
// (firespread::NotifyBeamHeat). Only the object the drawn core touched.
GameValue BeamHeat(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (!firespread::Enabled() || a.Size() < 4 || !IsObj(a[0]) || !IsArr(a[1]) || !IsNum(a[2]) || !IsNum(a[3]))
    {
        return -1.0f;
    }
    const GameArrayType& q = a[1];
    if (q.Size() < 3 || !IsNum(q[0]) || !IsNum(q[1]) || !IsNum(q[2]))
    {
        return -1.0f;
    }
    Object* o = GetObject(a[0]);
    const Vector3 contact((float)q[0], (float)q[2], (float)q[1]);
    const int r = firespread::NotifyBeamHeat(o, contact, (float)a[2], (float)a[3]);
    LOG_INFO(Script, "KJBEAM heat: {} -> {}", o && o->GetShape() ? (const char*)o->GetShape()->GetName() : "none", r);
    return (float)r;
}

// kjBeamGround [x0, y0, x1, y1, core radius, splash radius, strike(, share,
// flare kW/m2, furrow's least half width m)] -> the
// fuel cells the native fire lane lit, -1 while it is off or on a malformed
// argument. The beam's ground track this pass, from its last ground hit
// (x0, y0) to this one (x1, y1): the lane sears it (a char furrow, a blast
// mark at the hit; a strike's wider, its fuel-richest cells flaring) and
// lights only the cells whose own fuel takes the flame
// (firespread::NotifyBeamGround).
GameValue BeamGround(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (!firespread::Enabled() || !GLandscape || a.Size() < 6)
    {
        return -1.0f;
    }
    for (int k = 0; k < 6; ++k)
    {
        if (!IsNum(a[k]))
        {
            return -1.0f;
        }
    }
    const bool strike = a.Size() > 6 && a[6].GetType() == GameBool && (bool)a[6];
    const float x0 = (float)a[0], z0 = (float)a[1], x1 = (float)a[2], z1 = (float)a[3];
    const Vector3 from(x0, GLandscape->SurfaceY(x0, z0), z0), to(x1, GLandscape->SurfaceY(x1, z1), z1);
    // optional tuning: [.., ignition share, flare line kW/m2, furrow's least half width m]
    firespread::BeamGroundTune tune;
    if (a.Size() > 7 && IsNum(a[7]))
    {
        tune.share = std::clamp((float)a[7], 0.0f, 1.0f);
    }
    if (a.Size() > 8 && IsNum(a[8]))
    {
        tune.flareKwM2 = std::max((float)a[8], 0.0f);
    }
    if (a.Size() > 9 && IsNum(a[9]))
    {
        tune.furrowMinM = std::clamp((float)a[9], 0.1f, 10.0f);
    }
    return (float)firespread::NotifyBeamGround(from, to, (float)a[4], (float)a[5], strike, tune);
}

// kjSteps unit -> [count, last was left foot, position of the last footfall]
GameValue Steps(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(3);
    Unit* u = FindUnit(GetObject(oper));
    array[0] = u ? (float)u->stepCount : 0.0f;
    array[1] = u ? u->stepLeft : false;
    array[2] = PosValue(state, u ? u->stepPos : VZero);
    return value;
}

// kjFarState unit -> [mode, distance, fog floor, frames in normal pass, frames in far pass, LOD last chosen]
// mode: 0 off or past the limit, 1 normal pass, 2 far pass, 3 off screen
GameValue FarState(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    array.Resize(6);
    Unit* u = FindUnit(GetObject(oper));
    array[5] = u ? (float)u->lastLevel : -1.0f;
    array[0] = u ? (float)u->farMode : 0.0f;
    array[1] = u ? u->farDist : 0.0f;
    array[2] = u ? u->farFloor : 0.0f;
    array[3] = u ? (float)u->farFramesNormal : 0.0f;
    array[4] = u ? (float)u->farFramesOwnPass : 0.0f;
    return value;
}

// kjFarDebug n: development switch of the far pass, see KaijuFarDraw.cpp
GameValue FarDebug(const GameState*, GameValuePar oper)
{
    GFarDebug = toInt((float)oper);
    return true;
}

// kjLightCount unit
GameValue LightCountCmd(const GameState*, GameValuePar oper)
{
    return (float)LightCount(GetObject(oper));
}

// An optional [r, g, b] at a[i]; true when absent (default kept) or well formed.
bool ReadColor(const GameArrayType& a, int i, float rgb[3])
{
    rgb[0] = kGlowBandR;
    rgb[1] = kGlowBandG;
    rgb[2] = kGlowBandB;
    if (a.Size() <= i)
    {
        return true;
    }
    if (!IsArr(a[i]))
    {
        return false;
    }
    const GameArrayType& c = a[i];
    if (c.Size() != 3 || !IsNum(c[0]) || !IsNum(c[1]) || !IsNum(c[2]))
    {
        return false;
    }
    for (int k = 0; k < 3; k++)
    {
        rgb[k] = Clamp01((float)c[k]);
    }
    return true;
}

// kjGlowSel [unit, "selection", strength, seconds, [r, g, b], delay] -> bool. Version 3.
// Ramps the band to strength (0..2) over seconds (eased), starting delay seconds
// from now. Delay 0 drops what is queued for the band; delay > 0 queues the ramp.
GameValue GlowSel(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() < 3 || a.Size() > 6 || !IsObj(a[0]) || !IsStr(a[1]) || !IsNum(a[2]))
    {
        return false;
    }
    if ((a.Size() > 3 && !IsNum(a[3])) || (a.Size() > 5 && !IsNum(a[5])))
    {
        return false;
    }
    float rgb[3];
    if (!ReadColor(a, 4, rgb))
    {
        return false;
    }
    const float seconds = a.Size() > 3 ? (float)a[3] : 0.0f;
    const float delay = a.Size() > 5 ? (float)a[5] : 0.0f;
    return SetBand(GetObject(a[0]), GameStringType(a[1]), a[2], seconds, rgb, delay);
}

// kjGlowWave [unit, ["sel1", ...], peak, step, rise, hold, fall, rest, [r, g, b], delay] -> bands queued.
// Version 3. Band i starts to rise at delay + i * step: to peak over rise, holds, to rest over fall.
GameValue GlowWave(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() < 7 || a.Size() > 10 || !IsObj(a[0]) || !IsArr(a[1]))
    {
        return 0.0f;
    }
    for (int i = 2; i < 7; i++)
    {
        if (!IsNum(a[i]))
        {
            return 0.0f;
        }
    }
    if ((a.Size() > 7 && !IsNum(a[7])) || (a.Size() > 9 && !IsNum(a[9])))
    {
        return 0.0f;
    }
    float rgb[3];
    if (!ReadColor(a, 8, rgb))
    {
        return 0.0f;
    }
    Object* obj = GetObject(a[0]);
    const GameArrayType& sels = a[1];
    const float peak = a[2], step = floatMax((float)a[3], 0.0f), rise = floatMax((float)a[4], 0.0f);
    const float hold = floatMax((float)a[5], 0.0f), fall = floatMax((float)a[6], 0.0f);
    const float rest = a.Size() > 7 ? (float)a[7] : 0.0f;
    const float delay = a.Size() > 9 ? floatMax((float)a[9], 0.0f) : 0.0f;
    int queued = 0;
    for (int i = 0; i < sels.Size(); i++)
    {
        if (!IsStr(sels[i]))
        {
            continue;
        }
        const char* name = GameStringType(sels[i]);
        // the queue's own times: a start of 0 would mean "now, dropping the queue"
        const float start = delay + i * step + 1e-4f;
        if (SetBand(obj, name, peak, rise, rgb, start) && SetBand(obj, name, rest, fall, rgb, start + rise + hold))
        {
            queued++;
        }
    }
    return (float)queued;
}

// kjGlowSelGet [unit, "selection"] -> [now, target, [r, g, b], queued, vertices, path] or []. Version 3
// (path, the draw path of the last draw: 0 none yet, 1 software T&L, 2 hardware; [glow-gpu]).
GameValue GlowSelGet(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    const GameArrayType& a = oper;
    if (a.Size() != 2 || !IsObj(a[0]) || !IsStr(a[1]))
    {
        return value;
    }
    GlowBand* b = FindBand(GetObject(a[0]), GameStringType(a[1]), false);
    if (!b)
    {
        return value;
    }
    float s = 0, rgb[3];
    BandNow(*b, s, rgb);
    GameValue col = state->CreateGameValue(GameArray);
    GameArrayType& c = col;
    c.Resize(3);
    for (int k = 0; k < 3; k++)
    {
        c[k] = rgb[k];
    }
    array.Resize(6);
    array[0] = s;
    array[1] = b->ramp.to;
    array[2] = col;
    array[3] = (float)b->ramp.nQueued;
    array[4] = (float)b->lastVerts;
    array[5] = (float)b->lastPath; // [glow-gpu] 0 not drawn yet, 1 software T&L, 2 hardware
    return value;
}
// kjAim [unit, yawDeg, pitchDeg, seconds] -> bool. Version 4.
// Ramps the aim layer (eased, game time) to yaw (+ = to his right) and pitch
// (+ = up), shared out over the aim bones (kjAimBones; default zebra, hrudnik,
// krk, hlava). [unit, 0, 0, seconds] brings him back to the clip's own pose.
GameValue Aim(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() < 3 || a.Size() > 4 || !IsObj(a[0]) || !IsNum(a[1]) || !IsNum(a[2]) || (a.Size() > 3 && !IsNum(a[3])))
    {
        return false;
    }
    const float seconds = a.Size() > 3 ? (float)a[3] : 0.0f;
    return SetAim(GetObject(a[0]), a[1], a[2], seconds);
}

// kjAimBones [unit, [["bone", share], ["bone", share, pivot], ["bone", share, pivot, "parent"], ...]]
// -> number of bones kept. Version 4. pivot: [] (found from the skin), a rest model offset
// [right, forward, up], or a memory point name (its rest position). parent: the bone it hangs
// from when that is not the skeleton table's. An empty list removes the aim layer.
GameValue AimBonesCmd(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (a.Size() != 2 || !IsObj(a[0]) || !IsArr(a[1]))
    {
        return 0.0f;
    }
    Object* obj = GetObject(a[0]);
    if (!dyn_cast<Man>(obj))
    {
        return 0.0f;
    }
    const GameArrayType& list = a[1];
    std::vector<AimBone> bones;
    for (int i = 0; i < list.Size(); i++)
    {
        if (!IsArr(list[i]))
        {
            return 0.0f;
        }
        const GameArrayType& e = list[i];
        if (e.Size() < 2 || e.Size() > 4 || !IsStr(e[0]) || !IsNum(e[1]))
        {
            return 0.0f;
        }
        AimBone b;
        b.name = GameStringType(e[0]);
        b.share = e[1];
        if (e.Size() > 2)
        {
            if (IsArr(e[2]))
            {
                const GameArrayType& p = e[2];
                if (p.Size() == 3 && IsNum(p[0]) && IsNum(p[1]) && IsNum(p[2]))
                {
                    b.hasPivot = true;
                    b.pivot = Vector3((float)p[0], (float)p[2], (float)p[1]);
                }
                else if (p.Size() != 0)
                {
                    return 0.0f;
                }
            }
            else if (IsStr(e[2]))
            {
                LODShape* shape = obj->GetShape();
                const int level = shape ? shape->FindMemoryLevel() : -1;
                Shape* memory = level >= 0 ? shape->Level(level) : nullptr;
                const int index = memory ? memory->PointIndex(GameStringType(e[2])) : -1;
                if (index < 0)
                {
                    return 0.0f;
                }
                memory->SaveOriginalPos();
                b.hasPivot = true;
                b.pivot = memory->OrigPos(index);
            }
            else
            {
                return 0.0f;
            }
        }
        if (e.Size() > 3)
        {
            if (!IsStr(e[3]))
            {
                return 0.0f;
            }
            b.parent = GameStringType(e[3]);
        }
        bones.push_back(b);
    }
    return (float)SetAimBones(obj, bones);
}

// kjAimGet unit -> [yawNow, pitchNow, yawTarget, pitchTarget, secondsLeft,
//                   [[bone, share, skeletonIndex, [right, forward, up] or [], pivotFrom], ...]] or [].
// Version 4. pivotFrom: 0 not found, 1 given, 2 the joint ring of the skin, 3 the nearest skin,
// 4 the bone's centre.
GameValue AimGet(const GameState* state, GameValuePar oper)
{
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& array = value;
    Object* obj = GetObject(oper);
    ResolveAimFor(obj);
    AimState* aim = FindAim(obj);
    if (!aim)
    {
        return value;
    }
    float now[2];
    AimNow(*aim, now);
    GameValue bones = state->CreateGameValue(GameArray);
    GameArrayType& list = bones;
    for (int i = 0; i < (int)aim->bones.size(); i++)
    {
        const bool resolved = i < (int)aim->boneIndex.size();
        GameValue entry = state->CreateGameValue(GameArray);
        GameArrayType& e = entry;
        e.Resize(5);
        e[0] = aim->bones[i].name;
        e[1] = aim->bones[i].share;
        e[2] = (float)(resolved ? aim->boneIndex[i] : -1);
        GameValue pivot = state->CreateGameValue(GameArray);
        const int from = resolved ? aim->pivotFrom[i] : 0;
        if (from > 0)
        {
            GameArrayType& p = pivot;
            p.Resize(3);
            const Vector3 v = aim->restPivot[i];
            p[0] = v.X();
            p[1] = v.Z();
            p[2] = v.Y();
        }
        e[3] = pivot;
        e[4] = (float)from;
        list.Add(entry);
    }
    array.Resize(6);
    array[0] = now[0];
    array[1] = now[1];
    array[2] = aim->ramp.to[0];
    array[3] = aim->ramp.to[1];
    array[4] = aim->ramp.SecondsLeft(Glob.time.toFloat());
    array[5] = bones;
    return value;
}

GameValue DropVersion(const GameState*)
{
    return 1.0f;
}

// kjDrop [metres, ParticleArray]: `drop ParticleArray`, its billboard brought at
// most that many metres toward the camera for the depth test (`drop`: its whole
// size, so a giant's 70 m flash painted over his back; DecalDepth.hpp).
GameValue DropNear(const GameState*, GameValuePar oper)
{
    const GameArrayType& a = oper;
    if (!GWorld || !GLandscape || a.Size() != 2 || !IsNum(a[0]) || !IsArr(a[1]))
    {
        return false;
    }
    const float metres = a[0];
    const GameArrayType& particle = a[1];
    return DropParticle(nullptr, particle, metres > 0.0f ? metres : 0.0f);
}
} // namespace

INIT_MODULE(KaijuCommands, 3)
{
    GGameState.NewNularOp(GameNular(GameScalar, "kjVersion", Version));
    GGameState.NewNularOp(GameNular(GameScalar, "kjShakeGain", ShakeGain));
    GGameState.NewFunction(GameFunction(GameBool, "kjSet", Set, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjGet", Get, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjClear", Clear, GameObject));
    GGameState.NewFunction(GameFunction(GameBool, "kjShake", Shake, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjLight", LightCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjLightCount", LightCountCmd, GameObject));
    GGameState.NewFunction(GameFunction(GameBool, "kjEmitter", Emitter, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjSteer", Steer, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjSteerStop", SteerStop, GameObject));
    GGameState.NewFunction(GameFunction(GameArray, "kjSteerState", SteerState, GameObject));
    GGameState.NewFunction(GameFunction(GameArray, "kjHits", Hits, GameObject));
    GGameState.NewFunction(GameFunction(GameBool, "kjImpulse", Impulse, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjDamage", Damage, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjRoar", RoarCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjPoint", Point, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjSteps", Steps, GameObject));
    GGameState.NewFunction(GameFunction(GameArray, "kjGround", Ground, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjFarState", FarState, GameObject));
    GGameState.NewFunction(GameFunction(GameBool, "kjFarDebug", FarDebug, GameScalar));
    GGameState.NewFunction(GameFunction(GameBool, "kjGlowSel", GlowSel, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjGlowWave", GlowWave, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjGlowSelGet", GlowSelGet, GameArray));
    GGameState.NewFunction(GameFunction(GameBool, "kjAim", Aim, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjAimBones", AimBonesCmd, GameArray));
    GGameState.NewFunction(GameFunction(GameArray, "kjAimGet", AimGet, GameObject));
    GGameState.NewNularOp(GameNular(GameBool, "kjFireLane", FireLane));
    GGameState.NewFunction(GameFunction(GameScalar, "kjBeamFire", BeamFire, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjBeamIgnite", BeamIgnite, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjBeamHeat", BeamHeat, GameArray));
    GGameState.NewFunction(GameFunction(GameScalar, "kjBeamGround", BeamGround, GameArray));
    GGameState.NewNularOp(GameNular(GameScalar, "kjBeamTouchVersion", Poseidon::Kaiju::BeamTouchVersion));
    GGameState.NewFunction(GameFunction(GameArray, "kjBeamTouch", Poseidon::Kaiju::BeamTouch, GameArray));
    GGameState.NewNularOp(GameNular(GameScalar, "kjDropVersion", DropVersion));
    GGameState.NewFunction(GameFunction(GameBool, "kjDrop", DropNear, GameArray));
}
