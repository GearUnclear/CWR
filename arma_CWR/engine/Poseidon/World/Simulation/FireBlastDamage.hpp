#pragma once

// Blast realism 2 (FIRE-SPREAD, GearUnclear/CWR#229 gaps 8 and 9,
// 2026-11-24): the engine side of FireBlastHurt.hpp's laws.
//   - BlastRealism2: POSEIDON_XP_FIRESPREAD_BLAST2, default on, "0" off;
//     needs BlastRealism (the fire lane on and POSEIDON_XP_FIRESPREAD_BLAST
//     not "0"). Off: merge 25's blast realism exactly; with the fire lane
//     off the stock's.
//   - BlastScope: the blast Landscape::ExplosionDammage (or a cook-off) is
//     dealing out, for EntityAI::BlastLocalHit2 to read its true charge and
//     each target's cover (its hit over the blast's: the stock's line of
//     sight share), and the reach of its fragments for men past the stock's
//     4 ranges. A damage asked for over the network has no scope; the laws
//     then take the charge from the hit as merge 25's do.
//   - QueueCookOffBlast: a wreck's cook-off blast (an ammunition truck's
//     rounds, armour's HE rounds) done as a real blast's damage, a frame
//     later, on the wreck's own machine, blamed on no one (the stock blames
//     a wreck's fuel blast, seconds after the kill, on its killer; a round
//     cooking off minutes later has no shooter).

#include <Poseidon/Foundation/Math/Math3D.hpp>

#include <cstdint>

namespace Poseidon
{
class AmmoType;
class EntityAI;
class Object;
} // namespace Poseidon

namespace Poseidon::firespread
{

bool BlastRealism2();
// (owner, 2026-11-25) POSEIDON_XP_FIRESPREAD_BLAST2MEN, default off ("1"
// on); needs BlastRealism2. Off: a man (and a crewman in an open hatch)
// takes an ordinary blast (a grenade, a shell, a mortar round, a rocket, a
// satchel, cannon HE, a wreck's fuel blast) as the stock does, at the
// stock's reach; only a cook-off's blast (CookOffDammage, which the stock
// does not have) takes FireBlastHurt.hpp's men's law. On: every blast does.
bool BlastMen();

struct BlastContext
{
    EntityAI* owner = nullptr;
    Vector3 pos;                    // the burst (world)
    float hit = 0.0f, range = 0.0f; // its indirect hit and range
    float fragK = 1.0f;             // its casing's share of a fired round's fragments
    float roundKg = 0.0f;           // a cluster's round (0: one round, its whole charge)
    bool cookOff = false;           // a wreck's cook-off blast (CookOffDammage)
    // (an open hatch) the crewman the next damage is for and his distance
    const Object* crew = nullptr;
    float crewDistM = -1.0f;
};
// The blast being dealt out now (null: none, or BlastRealism2 off).
const BlastContext* CurrentBlast();
// Whether men take ctx's blast by the men's law (BlastMen, or a cook-off's);
// ctx null: a damage asked for over the network (BlastMen alone).
bool MenLawFor(const BlastContext* ctx);

class BlastScope
{
  public:
    BlastScope(EntityAI* owner, Vector3Par pos, float indirectHit, float indirectHitRange, float fragK,
               float roundKg = 0.0f, bool cookOff = false);
    ~BlastScope();
    BlastScope(const BlastScope&) = delete;
    BlastScope& operator=(const BlastScope&) = delete;
    // The damage pass's reach: the stock's, or the men's fragments' when further.
    float ReachM(float stockReachM) const;

  private:
    BlastContext _ctx;
    const BlastContext* _prev = nullptr;
    bool _on = false;
};

// A blast's casing share of a fired round's fragments (BlastContext::fragK):
// a fired round (a grenade, a mortar round, a shell, a rocket) 1; a bare
// charge (a satchel, a mine: shotTimeBomb, shotMine) kBareChargeFragShare, its
// wrapping and the ground it throws; a blast with no shot (a wreck's fuel
// blast, SmokeSourceVehicle) kShotlessFragShare, a torn tank's few pieces.
constexpr float kBareChargeFragShare = 0.05f, kShotlessFragShare = 0.1f;
float BlastFragShare(const AmmoType* type, bool hasShot);

// A crewman in an open hatch takes the blast at distM (BlastLocalHit2's
// men's law, stance Exposed), for the scope's life.
class BlastCrewScope
{
  public:
    BlastCrewScope(const Object* crew, float distM);
    ~BlastCrewScope();
    BlastCrewScope(const BlastCrewScope&) = delete;
    BlastCrewScope& operator=(const BlastCrewScope&) = delete;

  private:
    const Object* _crew = nullptr;
    float _dist = -1.0f;
};

// Whether obj is taken past the stock's reach (a man, BlastRealism2 on).
bool BlastFarTarget(const Object* obj);

// A seed for one blast's draws on one target (the run's seed, the blast's
// place and time, the target's place; FireSpreadWorld.cpp).
std::uint32_t BlastHurtSeed(Vector3Par blastWorld, Vector3Par targetWorld, std::uint32_t salt);

// A cook-off blast of kg at pos from source (its wreck), fragK its casing's
// share; done at the next FlushCookOffBlasts (FireWorld::UpdateWrecks).
void QueueCookOffBlast(Object* source, Vector3Par pos, float kg, float fragK);
void FlushCookOffBlasts();

} // namespace Poseidon::firespread
