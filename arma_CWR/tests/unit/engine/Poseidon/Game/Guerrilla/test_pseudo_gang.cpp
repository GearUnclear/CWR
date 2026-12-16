// Pseudo-gang spawn site rules (issue #2): the shared budgets and the
// perception gate decide whether an occupier team in resistance clothes may
// appear, and where.  Pure rules, no world.

#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Game/Guerrilla/PseudoGang.hpp>
#include <Poseidon/Game/Guerrilla/ZoneRegistry.hpp>

#include <cmath>
#include <functional>
#include <string>
#include <utility>

using namespace Poseidon;
using namespace Poseidon::Guerrilla;

namespace
{
struct Gate final : CounterAttackGate
{
    std::function<int(Vector3Par)> exposure;
    mutable int asked = 0;
    explicit Gate(std::function<int(Vector3Par)> e) : exposure(std::move(e)) {}
    int Exposure(Vector3Par pos) const override
    {
        asked++;
        return exposure(pos);
    }
};

CounterAttackView PlayerAt(float x, float z)
{
    CounterAttackView view;
    view.playerValid = true;
    view.playerX = x;
    view.playerZ = z;
    return view;
}

float Dist(const Vector3& a, float x, float z)
{
    return std::hypot(a.X() - x, a.Z() - z);
}

const Vector3 kTown(1000, 0, 5000); // due north of the player used below
} // namespace

TEST_CASE("a pseudo team appears on the ring, toward the town, when nothing sees it", "[guerrilla][pseudo]")
{
    const Gate gate([](Vector3Par) { return (int)CAExposeHidden; });
    const PseudoSite site = PseudoGang::PickSite(ZoneTuning(), PlayerAt(1000, 1000), kTown, 5, gate);
    REQUIRE(site.status == PSOk);
    CHECK(std::fabs(site.pos.X() - 1000.0f) < 0.5f);
    CHECK(std::fabs(site.pos.Z() - 1800.0f) < 0.5f);
}

TEST_CASE("a watched ring defers the pseudo team", "[guerrilla][pseudo]")
{
    const Gate seen([](Vector3Par) { return (int)CAExposeSeen; });
    CHECK(PseudoGang::PickSite(ZoneTuning(), PlayerAt(1000, 1000), kTown, 5, seen).status == PSSeen);
    // behind the player's back is not hidden: he only has to turn round
    const Gate cone([](Vector3Par) { return (int)CAExposeConeOnly; });
    CHECK(PseudoGang::PickSite(ZoneTuning(), PlayerAt(1000, 1000), kTown, 5, cone).status == PSSeen);
}

TEST_CASE("a pseudo team takes the one hidden fold of the ring", "[guerrilla][pseudo]")
{
    // only the ground east of the player is hidden, and the town is north
    const Gate gate([](Vector3Par p) { return p.X() > 1450.0f ? (int)CAExposeHidden : (int)CAExposeSeen; });
    const PseudoSite site = PseudoGang::PickSite(ZoneTuning(), PlayerAt(1000, 1000), kTown, 5, gate);
    REQUIRE(site.status == PSOk);
    CHECK(site.pos.X() > 1450.0f);
    const float d = Dist(site.pos, 1000, 1000);
    CHECK(d >= PseudoGang::MinDist - 0.5f);
    CHECK(d <= PseudoGang::MaxDist + 0.5f);
}

TEST_CASE("every candidate stays in the 400 to 800 m ring and never behind the player", "[guerrilla][pseudo]")
{
    bool inRing = true;
    const Gate gate(
        [&](Vector3Par p)
        {
            const float d = Dist(p, 1000, 1000);
            inRing = inRing && d >= 399.5f && d <= 800.5f && p.Z() >= 999.0f;
            return (int)CAExposeSeen;
        });
    PseudoGang::PickSite(ZoneTuning(), PlayerAt(1000, 1000), kTown, 5, gate);
    CHECK(gate.asked == 13 * 5);
    CHECK(inRing);
}

TEST_CASE("the pseudo team counts against the shared campaign budgets", "[guerrilla][pseudo]")
{
    ZoneTuning t;
    t.budgetLiveBodies = 130;
    t.budgetSideGroups = 40;
    const Gate gate([](Vector3Par) { return (int)CAExposeHidden; });
    CounterAttackView view = PlayerAt(1000, 1000);

    view.liveBodies = 125;
    view.occGroups = 39;
    CHECK(PseudoGang::PickSite(t, view, kTown, 5, gate).status == PSOk);

    gate.asked = 0;
    view.liveBodies = 126;
    CHECK(PseudoGang::PickSite(t, view, kTown, 5, gate).status == PSBodies);
    view.liveBodies = 0;
    view.occGroups = 40;
    CHECK(PseudoGang::PickSite(t, view, kTown, 5, gate).status == PSGroups);
    CHECK(gate.asked == 0); // no rays are spent on a team that cannot be fielded

    t.budgetLiveBodies = 0; // off
    t.budgetSideGroups = 0;
    view.liveBodies = 9999;
    view.occGroups = 9999;
    CHECK(PseudoGang::PickSite(t, view, kTown, 5, gate).status == PSOk);
}

TEST_CASE("no player, no pseudo team", "[guerrilla][pseudo]")
{
    const Gate gate([](Vector3Par) { return (int)CAExposeHidden; });
    CHECK(PseudoGang::PickSite(ZoneTuning(), CounterAttackView(), kTown, 5, gate).status == PSNoPlayer);
    CHECK(std::string(PseudoGang::StatusName(PSOk)) == "OK");
    CHECK(std::string(PseudoGang::StatusName(PSSeen)) == "SEEN");
}
