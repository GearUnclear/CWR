// (fire lane, GearUnclear/CWR#229 gaps 8 and 9: firespread::BlastRealism2)
// A near blast's damage to a man, armour or an aircraft by the laws of
// World/Simulation/FireBlastHurt.hpp, from EntityAI::LocalHit. Each changes
// the hit points itself and returns the factor DoDammage's total takes, so
// that the total it adds (its val times the stock's falloff from the blast
// over the object's radius, Object::DoDammage) is the law's.
#include <Poseidon/AI/EntityAI.hpp>

#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/Graphics/Rendering/Shape/Shape.hpp>
#include <Poseidon/World/Entities/Infantry/Person.hpp>
#include <Poseidon/World/Entities/Infantry/SoldierOld.hpp>
#include <Poseidon/World/Entities/Vehicles/Transport.hpp>
#include <Poseidon/World/Simulation/FireBlastDamage.hpp>
#include <Poseidon/World/Simulation/FireBlastHurt.hpp>
#include <Poseidon/World/World.hpp>

#include <float.h>
#include <string.h>

#include <algorithm>
#include <cmath>

namespace Poseidon
{
using namespace Foundation;

namespace
{
// The stock's falloffs (VehicleAICombat.cpp CalcHitDammage, Dammage.cpp CalcDammage).
inline float StockFall(float distance2, float valRange2)
{
    return distance2 <= valRange2 ? 1.0f : valRange2 * valRange2 / (distance2 * distance2);
}
// A hit point's selection, its mean vertex distance from the blast, its
// nearest, and the stock's mean share.
struct PartAt
{
    const char* name = "";
    int n = 0;
    float meanM = 0.0f, nearM = FLT_MAX, stockShare = 0.0f;
};
PartAt PartOf(const Shape* hitShape, const HitPoint& hit, Vector3Par pos, float valRange2)
{
    PartAt p;
    const int index = hit.GetSelection();
    if (index < 0)
        return p;
    const NamedSelection& sel = hitShape->NamedSel(index);
    p.name = sel.Name();
    p.n = sel.Size();
    if (p.n <= 0)
        return p;
    float sum = 0.0f, share = 0.0f;
    for (int j = 0; j < p.n; j++)
    {
        const float d2 = hitShape->Pos(sel[j]).Distance2(pos);
        const float d = std::sqrt(d2);
        sum += d;
        share += StockFall(d2, valRange2);
        p.nearM = std::min(p.nearM, d);
    }
    p.meanM = sum / static_cast<float>(p.n);
    p.stockShare = share / static_cast<float>(p.n);
    return p;
}
bool NameIs(const char* name, const char* what)
{
    return name && stricmp(name, what) == 0;
}
firespread::ManStance StanceOf(const Man* man)
{
    if (!man)
        return firespread::ManStance::Standing;
    switch (man->GetActUpDegree())
    {
        case ManPosDead:
        case ManPosBinocLying:
        case ManPosLyingNoWeapon:
        case ManPosLying:
        case ManPosHandGunLying:
            return firespread::ManStance::Prone;
        case ManPosWeapon:
        case ManPosCrouch:
        case ManPosHandGunCrouch:
            return firespread::ManStance::Crouching;
        default:
            return firespread::ManStance::Standing;
    }
}
constexpr std::uint32_t kSaltMan = 0x3a11e5d1U, kSaltCrew = 0xc4e3b2a7U;
} // namespace

bool EntityAI::BlastLocalHit2(const Shape* hitShape, Vector3Par pos, float val, float valRange, float& coef)
{
    if (!GWorld || !hitShape)
        return false;
    const EntityAIType* type = GetType();
    const bool man = type->IsKindOf(GWorld->Preloaded(VTypeMan));
    const bool armour = !man && type->IsKindOf(GWorld->Preloaded(VTypeTank));
    const bool air = !man && !armour && type->IsKindOf(GWorld->Preloaded(VTypeAir));
    if (!man && !armour && !air)
        return false;
    // the blast's true charge and this target's cover from the scope
    // (ExplosionDammage's); a damage asked for over the network has none:
    // the charge from the hit, as merge 25's laws take it, in the open
    const firespread::BlastContext* ctx = firespread::CurrentBlast();
    const bool fromCtx = ctx && ctx->hit > 0.0f && std::fabs(ctx->range - valRange) <= 1e-3f * std::max(valRange, 1.0f);
    const float hit = fromCtx ? ctx->hit : val;
    const float kg = firespread::BlastKg(hit, valRange);
    const bool shaped = firespread::BlastShaped(hit, valRange);
    const float shield = fromCtx ? std::clamp(val / ctx->hit, 0.0f, 1.0f) : 1.0f;
    const float fragK = fromCtx ? ctx->fragK : 1.0f;
    const float roundKg = fromCtx ? ctx->roundKg : 0.0f;
    if (kg < firespread::kBlastRealKg)
        return false;
    // (owner, 2026-11-25) men take an ordinary blast as the stock does; a
    // cook-off's (or every blast with BLAST2MEN) by the men's law
    if (man)
        return firespread::MenLawFor(fromCtx ? ctx : nullptr) &&
               BlastMan(hitShape, pos, val, valRange, kg, shield, fragK, roundKg, shaped, coef);
    if (armour)
        return BlastArmour(hitShape, pos, val, valRange, kg, shield, shaped, coef);
    return BlastAir(hitShape, pos, val, valRange, kg, shield, shaped, coef);
}

float EntityAI::BlastTotalCoef(Vector3Par pos, float val, float valRange, float total) const
{
    // Object::DoDammage's total: its val (LocalHit's over the armour) times
    // the coef times the mean of the falloff at the object's near side, centre
    // and far side (x 0.33)
    if (!(total > 0.0f) || !_shape)
        return 0.0f;
    const float objRadius = _shape->GeometrySphere();
    const float distToCenter = pos.Size();
    const float range2 = Square(valRange);
    const float minDist = std::max(distToCenter - objRadius, 0.0f);
    const float sum = StockFall(Square(minDist), range2) + StockFall(Square(distToCenter), range2) +
                      StockFall(Square(distToCenter + objRadius), range2);
    const float base = val * GetInvArmor() * sum * 0.33f;
    return base > 1e-9f ? total / base : 0.0f;
}

// A man: wounding fragments by his stance and cover, each landing on a
// region (its hit point raised), the wave close in (FireBlastHurt.hpp
// ManBlastHurt). A crewman in an open hatch (BlastCrewScope) takes it at the
// hatch's distance, exposed.
bool EntityAI::BlastMan(const Shape* hitShape, Vector3Par pos, float val, float valRange, float kg, float shield,
                        float fragK, float roundKg, bool shaped, float& coef)
{
    const firespread::BlastContext* ctx = firespread::CurrentBlast();
    const bool crew = ctx && ctx->crew == this && ctx->crewDistM >= 0.0f;
    const float valRange2 = Square(valRange);
    const HitPointList& hitpoints = GetType()->GetHitPoints();
    int region[firespread::kManRegions] = {-1, -1, -1, -1};
    float bodyM = -1.0f;
    for (int i = 0; i < hitpoints.Size(); i++)
    {
        const PartAt p = PartOf(hitShape, *hitpoints[i], pos, valRange2);
        if (p.n <= 0)
            continue;
        if (NameIs(p.name, "hlava"))
            region[static_cast<int>(firespread::ManRegion::Head)] = i;
        else if (NameIs(p.name, "telo"))
        {
            region[static_cast<int>(firespread::ManRegion::Body)] = i;
            bodyM = p.meanM;
        }
        else if (NameIs(p.name, "ruce"))
            region[static_cast<int>(firespread::ManRegion::Hands)] = i;
        else if (NameIs(p.name, "nohy"))
            region[static_cast<int>(firespread::ManRegion::Legs)] = i;
    }
    const firespread::ManStance stance = crew ? firespread::ManStance::Exposed : StanceOf(dyn_cast<Man>(this));
    const float d = crew ? ctx->crewDistM : (bodyM >= 0.0f ? bodyM : pos.Size());
    const float cover = crew ? 1.0f : shield;
    const Vector3 blastWorld = ctx ? ctx->pos : PositionModelToWorld(pos);
    firespread::ObjRand r(firespread::BlastHurtSeed(blastWorld, Position(), crew ? kSaltCrew : kSaltMan));
    const firespread::ManHurt h = firespread::ManBlastHurt(kg, d, stance, cover, fragK, shaped, r, roundKg);
    for (int g = 0; g < firespread::kManRegions; ++g)
    {
        if (region[g] >= 0 && h.region[g] > 1e-4f)
            ChangeHit(region[g], _hit[region[g]] + h.region[g]);
    }
    coef = BlastTotalCoef(pos, val, valRange, h.total);
    if (h.total > 0.0f || h.strikesMean > 0.01f)
    {
        LOG_INFO(Script,
                 "UDFIRE;event=manblast;kg={:.2f};d={:.1f};stance={};shield={:.2f};frag={:.2f};mean={:.2f};"
                 "strikes={};wave={:.2f};total={:.2f};killed={};crew={}",
                 kg, d, static_cast<int>(stance), cover, fragK, h.strikesMean, h.strikes, h.wave, h.total,
                 h.killed ? 1 : 0, crew ? 1 : 0);
    }
    return true;
}

// Armour: its parts by the contact law and fragments on its sights, its
// hull's total by the contact law at its nearest point (FireBlastHurt.hpp);
// a shaped charge's jet keeps the stock's. A commander or gunner turned out
// takes the men's law at the turret.
bool EntityAI::BlastArmour(const Shape* hitShape, Vector3Par pos, float val, float valRange, float kg, float shield,
                           bool shaped, float& coef)
{
    if (shaped)
        return false;
    const float valRange2 = Square(valRange);
    const float cover = firespread::kWaveCoverShare + (1.0f - firespread::kWaveCoverShare) * shield;
    float nearest = FLT_MAX, turretM = -1.0f;
    const HitPointList& hitpoints = GetType()->GetHitPoints();
    for (int i = 0; i < hitpoints.Size(); i++)
    {
        const HitPoint& hit = *hitpoints[i];
        const PartAt p = PartOf(hitShape, hit, pos, valRange2);
        if (p.n <= 0)
            continue;
        nearest = std::min(nearest, p.nearM);
        const float perVertex = hit.GetArmor() / static_cast<float>(p.n);
        // the contact law at the part's nearest point (a track's wheel by the burst)
        float add = firespread::ArmourPartHit(kg, p.nearM, perVertex) * cover;
        if (NameIs(p.name, "gun") || NameIs(p.name, "turet"))
        {
            add += firespread::ArmourOpticsHit(kg, p.meanM, shaped) * shield;
            turretM = turretM < 0.0f ? p.meanM : std::min(turretM, p.meanM);
        }
        if (add > 1e-4f)
            ChangeHit(i, _hit[i] + add);
    }
    if (nearest == FLT_MAX)
        nearest = std::max(pos.Size() - _shape->GeometrySphere(), 0.0f);
    const float total = firespread::ArmourHullShare(kg, nearest, GetArmor()) * cover;
    coef = BlastTotalCoef(pos, val, valRange, total);
    LOG_INFO(Script, "UDFIRE;event=armourblast;kg={:.2f};near={:.1f};shield={:.2f};total={:.3f}", kg, nearest, shield,
             total);
    // its crew in open hatches
    const firespread::BlastContext* ctx = firespread::CurrentBlast();
    Transport* t = dyn_cast<Transport>(this);
    // (owner, 2026-11-25) as men: the stock does nothing to them, so only a
    // cook-off's blast (or every blast with BLAST2MEN)
    if (ctx && t && firespread::MenLawFor(ctx))
    {
        const float crewM = turretM >= 0.0f ? turretM : nearest + 1.0f;
        Person* crew[2] = {t->IsCommanderHidden() ? nullptr : t->Commander(),
                           t->IsGunnerHidden() ? nullptr : t->Gunner()};
        if (crew[1] == crew[0])
            crew[1] = nullptr;
        for (Person* p : crew)
        {
            if (!p || p == this || p->IsDammageDestroyed())
                continue;
            const firespread::BlastCrewScope scope(p, crewM);
            p->LocalDammage(nullptr, ctx->owner, VZero, ctx->hit * p->GetInvArmor(), ctx->range);
        }
    }
    return true;
}

// An aircraft: every part takes its fragments' strikes, or the stock's on
// thin skin close in; the airframe's total the stock's times the wave's
// share (FireBlastHurt.hpp).
bool EntityAI::BlastAir(const Shape* hitShape, Vector3Par pos, float val, float valRange, float kg, float shield,
                        bool shaped, float& coef)
{
    const float valRange2 = Square(valRange);
    float nearest = FLT_MAX;
    const HitPointList& hitpoints = GetType()->GetHitPoints();
    for (int i = 0; i < hitpoints.Size(); i++)
    {
        const HitPoint& hit = *hitpoints[i];
        const PartAt p = PartOf(hitShape, hit, pos, valRange2);
        if (p.n <= 0)
            continue;
        nearest = std::min(nearest, p.nearM);
        float area = firespread::kPartAreaM2;
        if (NameIs(p.name, "velka vrtule"))
            area = firespread::kAirRotorM2;
        else if (NameIs(p.name, "mala vrtule"))
            area = firespread::kAirTailM2;
        else if (NameIs(p.name, "motor") || NameIs(p.name, "engine"))
            area = firespread::kAirEngineM2;
        // its per-vertex armour (HitPoint multiplies its armour by the count)
        const float perVertex = hit.GetArmor() / static_cast<float>(p.n);
        const float hitVal = std::max(firespread::AirPartHit(kg, p.meanM, area, shaped, perVertex) * shield,
                                      val * p.stockShare * firespread::AirSkinShare(kg, p.meanM) / perVertex);
        if (hitVal > 1e-4f)
            ChangeHit(i, _hit[i] + hitVal);
    }
    if (nearest == FLT_MAX)
        nearest = std::max(pos.Size() - _shape->GeometrySphere(), 0.0f);
    coef = GetType()->GetStructuralDammageCoef() * firespread::AirSkinShare(kg, nearest);
    return true;
}

} // namespace Poseidon
