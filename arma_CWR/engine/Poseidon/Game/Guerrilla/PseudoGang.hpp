#pragma once

// Pseudo-gang spawn site (issue #2, mod-plan 14 system 5): where, and whether,
// an occupier team in resistance clothes may appear right now.
//
// The teams themselves are scripted (guerrilla-mode/core/scripts/
// pseudogang.sqs).  Only the two checks script cannot make live here, and both
// are the counter-attack's own: the shared campaign budgets (live AI bodies,
// occupier groups) and the player-perception gate.  400 to 800 m is inside the
// draw distance on open ground, so distance alone does not hide a spawn.

#include <Poseidon/Game/Guerrilla/CounterAttack.hpp>

namespace Poseidon
{
namespace Guerrilla
{
struct ZoneTuning;

enum PseudoSiteStatus
{
    PSOk,       // pos is a birth point
    PSNoPlayer, // no living player to spawn around
    PSBodies,   // the team would exceed budgetLiveBodies
    PSGroups,   // one more group would exceed budgetSideGroups
    PSSeen,     // no point of the ring is hidden from the player: retry later
    NPseudoSiteStatuses
};

struct PseudoSite
{
    int status = PSNoPlayer;
    Vector3 pos = VZero;
};

class PseudoGang
{
  public:
    // the birth ring around the player (m)
    static constexpr float MinDist = 400.0f;
    static constexpr float MaxDist = 800.0f;
    static constexpr float DistStep = 100.0f;
    static constexpr float BearingStep = 15.0f;   // degrees
    static constexpr float MaxBearingOff = 90.0f; // degrees either side of the town's bearing

    // PSOk when a team of bodies fits the shared budgets (a budget <= 0 is off)
    static int BudgetStatus(const ZoneTuning& tuning, const CounterAttackView& view, int bodies);
    // The budgets, then the ring: candidates fan out from the bearing player ->
    // town, farthest distance first.  Only CAExposeHidden counts; a point
    // hidden by the view cone alone would be seen as soon as the player turns.
    static PseudoSite PickSite(const ZoneTuning& tuning, const CounterAttackView& view, Vector3Par town, int bodies,
                               const CounterAttackGate& gate);
    // "OK" / "NOPLAYER" / "BODIES" / "GROUPS" / "SEEN"
    static const char* StatusName(int status);
};

} // namespace Guerrilla
} // namespace Poseidon
