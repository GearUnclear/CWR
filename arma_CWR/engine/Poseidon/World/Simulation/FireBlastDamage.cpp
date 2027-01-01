// Blast realism 2 (FIRE-SPREAD, GearUnclear/CWR#229 gaps 8 and 9): the blast
// scope the laws read, the reach past the stock's for men, and a wreck's
// cook-off blast done as a real blast's damage. FireBlastDamage.hpp.
#include <Poseidon/World/Simulation/FireBlastDamage.hpp>

#include <Poseidon/AI/EntityAI.hpp>
#include <Poseidon/World/Entities/Weapons/Weapons.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/World/Simulation/FireBlastHurt.hpp>
#include <Poseidon/World/Simulation/FireSpreadWorld.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/World/World.hpp>

#include <cstdlib>
#include <cstring>
#include <vector>

namespace Poseidon::firespread
{

bool BlastRealism2()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_BLAST2");
        return !(v && std::strcmp(v, "0") == 0);
    }();
    return on && BlastRealism();
}

bool BlastMen()
{
    static const bool on = []
    {
        const char* v = std::getenv("POSEIDON_XP_FIRESPREAD_BLAST2MEN");
        return v && std::strcmp(v, "1") == 0;
    }();
    return on && BlastRealism2();
}

namespace
{
BlastContext* s_blast = nullptr;

struct PendingCookOff
{
    OLink<Object> source;
    Vector3 pos;
    float kg = 0.0f, fragK = 1.0f;
};
std::vector<PendingCookOff> s_cookOffs;
} // namespace

const BlastContext* CurrentBlast()
{
    return s_blast;
}

bool MenLawFor(const BlastContext* ctx)
{
    return BlastMen() || (ctx && ctx->cookOff && BlastRealism2());
}

BlastScope::BlastScope(EntityAI* owner, Vector3Par pos, float indirectHit, float indirectHitRange, float fragK,
                       float roundKg, bool cookOff)
{
    if (!BlastRealism2() || !(indirectHit > 0.0f) || !(indirectHitRange > 0.0f))
        return;
    _ctx.owner = owner;
    _ctx.pos = pos;
    _ctx.hit = indirectHit;
    _ctx.range = indirectHitRange;
    _ctx.fragK = fragK;
    _ctx.roundKg = roundKg;
    _ctx.cookOff = cookOff;
    _prev = s_blast;
    s_blast = &_ctx;
    _on = true;
}

BlastScope::~BlastScope()
{
    if (_on)
        s_blast = const_cast<BlastContext*>(_prev);
}

float BlastScope::ReachM(float stockReachM) const
{
    // (men stock, BlastMen off) only a cook-off's blast reaches men past the stock's
    if (!_on || !MenLawFor(&_ctx))
        return stockReachM;
    const float kg = BlastKg(_ctx.hit, _ctx.range);
    if (kg < kBlastRealKg || BlastShaped(_ctx.hit, _ctx.range))
        return stockReachM;
    return std::max(stockReachM, ManWoundReachM(kg, _ctx.fragK, _ctx.roundKg));
}

BlastCrewScope::BlastCrewScope(const Object* crew, float distM)
{
    if (!s_blast)
        return;
    _crew = s_blast->crew;
    _dist = s_blast->crewDistM;
    s_blast->crew = crew;
    s_blast->crewDistM = distM;
}

BlastCrewScope::~BlastCrewScope()
{
    if (!s_blast)
        return;
    s_blast->crew = _crew;
    s_blast->crewDistM = _dist;
}

float BlastFragShare(const AmmoType* type, bool hasShot)
{
    if (!hasShot)
        return kShotlessFragShare;
    if (type && (type->_simulation == AmmoShotTimeBomb || type->_simulation == AmmoShotMine))
        return kBareChargeFragShare;
    return 1.0f;
}

bool BlastFarTarget(const Object* obj)
{
    if (!s_blast || !obj || !GWorld || !MenLawFor(s_blast))
        return false;
    const EntityAI* ai = dyn_cast<EntityAI>(const_cast<Object*>(obj));
    return ai && ai->GetType()->IsKindOf(GWorld->Preloaded(VTypeMan));
}

void QueueCookOffBlast(Object* source, Vector3Par pos, float kg, float fragK)
{
    if (!BlastRealism2() || !source || !(kg > 0.0f))
        return;
    PendingCookOff c;
    c.source = source;
    c.pos = pos;
    c.kg = kg;
    c.fragK = fragK;
    s_cookOffs.push_back(c);
}

// One cook-off blast: Landscape::ExplosionDammage's damage pass alone (no
// sound, crater, flash, network effects or game draws: the fire lane makes
// its own on every machine), with the source wreck neither shielding nor
// taking it, and a push on the vehicles round it by the stock's law without
// its random offsets.
static void CookOffDammage(Object* source, Vector3Par pos, float kg, float fragK)
{
    if (!GLandscape || !source || !source->IsLocal())
        return;
    const float range = CookOffRangeM(kg), hit = CookOffHit(kg);
    const BlastScope scope(nullptr, pos, hit, range, fragK, kCookOffRoundKg, true);
    const float stockReach = 4.0f * range;
    const float reach = scope.ReachM(stockReach);
    int xMin, xMax, zMin, zMax;
    ObjRadiusRectangle(xMin, xMax, zMin, zMax, pos, pos, reach);
    int touched = 0;
    for (int x = xMin; x <= xMax; x++)
    {
        for (int z = zMin; z <= zMax; z++)
        {
            // (as the stock's pass walks it)
            const ObjectList& list = GLandscape->GetObjects(z, x);
            for (int i = 0; i < list.Size(); i++)
            {
                Object* obj = list[i];
                if (!obj || obj == source || !obj->GetShape() || obj->GetType() == Temporary ||
                    obj->GetType() == TypeTempVehicle)
                    continue;
                const float dist2 = obj->Position().Distance2(pos);
                if (dist2 > Square(reach + obj->GetRadius()))
                    continue;
                if (dist2 > Square(stockReach + obj->GetRadius()) && !BlastFarTarget(obj))
                    continue;
                const float size = obj->VisibleSizeRequired() * 0.8f;
                const float unshielded =
                    GLandscape->Visible(pos, obj->Position(), size, source, obj, ObjIntersectIFire);
                if (unshielded <= 0.0f)
                    continue;
                obj->IndirectDammage(nullptr, nullptr, pos, hit * unshielded, range);
                ++touched;
                Vehicle* veh = dyn_cast<Vehicle>(obj);
                if (veh && veh->GetShape())
                {
                    const float factor = veh->GetShape()->GeometrySphere() * (1.0f / 6);
                    const Vector3 relPos = pos - veh->COMPosition();
                    const float rel2 = relPos.SquareSize();
                    if (rel2 < 1e-4f)
                        continue;
                    const float near2 = Square(range);
                    const float hitVal = hit * unshielded * (rel2 > near2 ? near2 / rel2 : 1.0f);
                    const Vector3 force = relPos.Normalized() * (hitVal * factor * -600.0f);
                    veh->AddImpulseNetAware(force, VZero);
                }
            }
        }
    }
    LOG_INFO(Script, "UDFIRE;event=cookoffblast;kg={:.1f};frag={:.2f};range={:.1f};hit={:.0f};reach={:.0f};n={}", kg,
             fragK, range, hit, reach, touched);
}

void FlushCookOffBlasts()
{
    if (s_cookOffs.empty())
        return;
    std::vector<PendingCookOff> due;
    due.swap(s_cookOffs);
    for (PendingCookOff& c : due)
        CookOffDammage(c.source.GetLink(), c.pos, c.kg, c.fragK);
}

} // namespace Poseidon::firespread
