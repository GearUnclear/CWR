#pragma once

// The headquarters guard (issue #16 M2): a small permanent group of armed
// fighters in civilian clothes at the player's HQ.  Owned by GuerrillaBase,
// which ticks it, moves it with the HQ and writes it into its save block.
//
//   * Bodies: the resistance faction's civTier[] ladder (gmFactionCivTier).
//     Those classes carry their own weapons, and the side follows the group,
//     so the men fight as resistance whatever their config side says.  A
//     faction without civTier[] simply gets no guards.
//   * Arrival: the whole roster takes post once the HQ zone is clear, i.e.
//     not owned by the occupier and with no occupier standing in it.  An HQ
//     set up inside an enemy post therefore never conjures a free squad.
//   * Losses: one replacement per hqGuardInterval, only while the resistance
//     holds the zone, it is clear and the player is too far away to see a man
//     appear.
//   * Presence: the guards hold a town that is already ours (they count like
//     any other fighter there), but never win one for the player: they are
//     left out of the presence count of a zone the resistance does not own.
//   * Moving the HQ takes the living guards along; the fallen stay fallen.
//
// They post OUTSIDE the building.  Stationing them on its interior positions
// is the next step of the issue (M3).

#include <Poseidon/Foundation/Math/Math3D.hpp>
#include <Poseidon/Foundation/Strings/RString.hpp>
#include <Poseidon/Foundation/Types/LLinks.hpp> // LLink == OLink (NetworkObject.hpp)
#include <Poseidon/IO/Serialization/SerializeClass.hpp>

class ParamArchive;

namespace Poseidon
{
class ParamEntry;
class AIGroup;

namespace Guerrilla
{

struct ZoneRecord;

// optional keys inside class CfgGuerrillaZones
struct HqGuardTuning
{
    int count = 5;           // hqGuardCount: full roster, 0 turns the guard off
    float interval = 600.0f; // hqGuardInterval: s per replacement, 0 = never replaced
};

struct HqGuardInput
{
    int alive = 0;
    bool clear = false;      // zone not occupier-owned, no occupier in it
    bool held = false;       // zone owned by the resistance
    bool playerNear = false; // the player could watch a man appear
};

class HqGuards
{
  public:
    void Clear();
    void LoadFromParams(const ParamEntry* zonesCfg); // null leaves the defaults
    const HqGuardTuning& Tuning() const { return _tuning; }

    AIGroup* Group() const;
    int CountAlive() const;

    // pure logic (unit-tested; no world access) ------------------------------
    // How many men to field now.  Walks the replacement clock.
    int Step(const HqGuardInput& in, float elapsed);
    // Step's answer was acted on: that many men really took post
    void Fielded(int n);
    // the HQ moved: this many living men go along and take post at the new one
    void CarryOver(int alive);
    // does the guard count as resistance presence in a zone with this owner?
    static bool CountsAsPresence(const char* zoneOwner, const char* resistanceSide);
    // men still to take post (-1: the first roster was never fielded)
    int Waiting() const { return _waiting; }

    // world path ---------------------------------------------------------------
    void Tick(const ZoneRecord& zone, Vector3Par hqPos, float elapsed);
    void OnHqMoved(); // removes the living bodies, they reappear at the new HQ

    // fields of the owner's save block; absent in older saves, which then get
    // their first roster on the next tick
    LSError SerializeFields(ParamArchive& ar);

    static constexpr int MaxCount = 12;             // one engine group
    static constexpr float PostRadius = 12.0f;      // m, ring of posts around the HQ
    static constexpr float UnseenDistance = 150.0f; // m, replacements appear beyond this
    static constexpr float RetryInterval = 60.0f;   // s after a spawn that produced nobody

  private:
    int Spawn(int n, Vector3Par hqPos);

    HqGuardTuning _tuning;
    LLink<AIGroup> _group;
    int _waiting = -1;
    float _clock = 0; // replacement clock (s)
    float _retry = 0; // transient back-off after a failed spawn (s)
};

} // namespace Guerrilla
} // namespace Poseidon
