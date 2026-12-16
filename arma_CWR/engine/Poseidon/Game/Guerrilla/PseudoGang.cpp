// Pseudo-gang spawn site (PseudoGang.hpp) and its script command:
//
//   gmPseudoSite [zoneIndex, bodies]
//       -> [status, position]
//          status    "OK" | "NOPLAYER" | "BODIES" | "GROUPS" | "SEEN"
//          position  [easting, northing, 0] when "OK", else []

#include <Poseidon/Game/Guerrilla/PseudoGang.hpp>

#include <Poseidon/Game/Commands/GameStateExt.hpp>
#include <Poseidon/Game/Commands/GameStateExtCommon.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>
#include <Poseidon/World/Terrain/Landscape.hpp>
#include <Poseidon/Foundation/Modules/Modules.hpp>
#include <Poseidon/Foundation/platform.hpp>

#include <math.h>

namespace Poseidon::Guerrilla
{

// Referenced from CounterAttack.cpp to keep this TU (its command) in the link.
void EnsurePseudoGangLinked() {}

int PseudoGang::BudgetStatus(const ZoneTuning& tuning, const CounterAttackView& view, int bodies)
{
    if (tuning.budgetLiveBodies > 0 && view.liveBodies + bodies > tuning.budgetLiveBodies)
    {
        return PSBodies;
    }
    if (tuning.budgetSideGroups > 0 && view.occGroups + 1 > tuning.budgetSideGroups)
    {
        return PSGroups;
    }
    return PSOk;
}

PseudoSite PseudoGang::PickSite(const ZoneTuning& tuning, const CounterAttackView& view, Vector3Par town, int bodies,
                                const CounterAttackGate& gate)
{
    PseudoSite site;
    if (!view.playerValid)
    {
        return site;
    }
    site.status = BudgetStatus(tuning, view, bodies);
    if (site.status != PSOk)
    {
        return site;
    }
    constexpr float DegToRad = 3.14159265f / 180.0f;
    const float bearing = atan2f(town.X() - view.playerX, town.Z() - view.playerZ);
    const int nOff = (int)(MaxBearingOff / BearingStep);
    const int nDist = (int)((MaxDist - MinDist) / DistStep);
    for (int k = 0; k <= 2 * nOff; k++)
    {
        // 0, +15, -15, +30, -30, ...
        const float off = (float)((k + 1) / 2) * BearingStep * (k % 2 ? 1.0f : -1.0f);
        const float a = bearing + off * DegToRad;
        for (int d = nDist; d >= 0; d--)
        {
            const float dist = MinDist + (float)d * DistStep;
            const Vector3 pos(view.playerX + sinf(a) * dist, 0, view.playerZ + cosf(a) * dist);
            if (gate.Exposure(pos) == CAExposeHidden)
            {
                site.pos = pos;
                return site;
            }
        }
    }
    site.status = PSSeen;
    return site;
}

const char* PseudoGang::StatusName(int status)
{
    switch (status)
    {
        case PSOk:
            return "OK";
        case PSBodies:
            return "BODIES";
        case PSGroups:
            return "GROUPS";
        case PSSeen:
            return "SEEN";
        default:
            return "NOPLAYER";
    }
}

} // namespace Poseidon::Guerrilla

using namespace Poseidon;
using namespace Poseidon::Guerrilla;

namespace
{
// the perception ray aims at the candidate's own height, so a ring point has
// to sit on the ground before it is judged
class GroundedGate final : public CounterAttackGate
{
  public:
    explicit GroundedGate(const CounterAttackGate& gate) : _gate(gate) {}
    int Exposure(Vector3Par pos) const override
    {
        return _gate.Exposure(Vector3(pos.X(), GLandscape ? GLandscape->SurfaceY(pos.X(), pos.Z()) : 0.0f, pos.Z()));
    }

  private:
    const CounterAttackGate& _gate;
};
} // namespace

static GameValue GmPseudoSite(const GameState* state, GameValuePar oper1)
{
    const GameArrayType& args = oper1;
    const ZoneRegistry& registry = ZoneRegistry::Instance();
    PseudoSite site;
    if (args.Size() >= 2 && args[0].GetType() == GameScalar && args[1].GetType() == GameScalar)
    {
        const ZoneRecord* town = registry.GetZone((int)(float)args[0]);
        if (town && registry.IsActive())
        {
            CounterAttackView view;
            CounterAttack::CaptureView(view);
            site = PseudoGang::PickSite(registry.Tuning(), view, town->pos, (int)(float)args[1],
                                        GroundedGate(CounterAttack::PlayerGate(view)));
        }
    }
    GameValue posValue = state->CreateGameValue(GameArray);
    if (site.status == PSOk)
    {
        GameArrayType& pos = posValue;
        pos.Resize(3);
        pos[0] = site.pos.X();
        pos[1] = site.pos.Z();
        pos[2] = 0.0f;
    }
    GameValue value = state->CreateGameValue(GameArray);
    GameArrayType& row = value;
    row.Resize(2);
    row[0] = GameStringType(PseudoGang::StatusName(site.status));
    row[1] = posValue;
    return value;
}

INIT_MODULE(GuerrillaPseudoGang, 3)
{
    GGameState.NewFunction(GameFunction(GameArray, "gmPseudoSite", GmPseudoSite, GameArray));
}
