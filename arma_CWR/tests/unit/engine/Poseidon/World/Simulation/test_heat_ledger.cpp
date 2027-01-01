// The heat ledger (fire physics phase 0, HEAT-FIELD-DESIGN.md 2.4 and
// OBJECTS-DESIGN.md C): the ignition-time tables of every law, integration
// against the closed form, cooling, the pilot and scorch's hold.
#include <Poseidon/World/Simulation/HeatLedger.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace Poseidon::firespread;

namespace
{
// Steps a cold ledger at a constant flux until it ignites (s; -1 never in tMax).
float Integrate(const LedgerLaw& law, float q, float dt = 0.05f, float tMax = 3600.0f, bool pilot = true)
{
    LedgerState s;
    for (float t = dt; t <= tMax; t += dt)
        if (StepLedger(s, law, q, pilot, dt))
            return t;
    return -1.0f;
}
} // namespace

TEST_CASE("Thin fine fuel ignites by heat against w Qig(M)", "[firespread][heat]")
{
    CHECK(HeatOfPreignition(0.0f) == Catch::Approx(581.0f));
    // K about 120 kJ/m2 at 6% and 200 at 25% on fm1's load.
    CHECK(FineFuelLaw(kGrassLoad1hKgM2, 0.06f, 0.0f).threshold == Catch::Approx(122.0f).margin(5.0f));
    CHECK(FineFuelLaw(kGrassLoad1hKgM2, 0.25f, 0.0f).threshold == Catch::Approx(204.0f).margin(8.0f));
    // The design's t_ig table (K 120 kJ/m2, still air): 12 s at 20, 4 at 40, 1.3 at 100, never at 10.
    LedgerLaw g = FineFuelLaw(kGrassLoad1hKgM2, 0.06f, 0.0f);
    g.threshold = 120.0f;
    CHECK(LedgerTimeAt(g, 20.0f) == Catch::Approx(12.0f).margin(0.01));
    CHECK(LedgerTimeAt(g, 40.0f) == Catch::Approx(4.0f).margin(0.01));
    CHECK(LedgerTimeAt(g, 100.0f) == Catch::Approx(1.33f).margin(0.01));
    CHECK(LedgerTimeAt(g, 10.0f) < 0.0f);
    CHECK(Integrate(g, 40.0f) == Catch::Approx(4.0f).margin(0.06));
    // Wind raises the critical flux: 10 + 2 U.
    CHECK(FineFuelLaw(kGrassLoad1hKgM2, 0.06f, 3.0f).qCritKwM2 == Catch::Approx(16.0f));
    // It needs a pilot: no flame, no ember, no ignition however hot.
    CHECK(Integrate(g, 40.0f, 0.05f, 60.0f, false) < 0.0f);
    LedgerState s;
    for (int i = 0; i < 200; ++i)
        StepLedger(s, g, 40.0f, false, 0.05f);
    CHECK(StepLedger(s, g, 40.0f, true, 0.05f)); // the first ember lights the heated fuel at once
}

TEST_CASE("Thick receivers follow their flux-time products", "[firespread][heat]")
{
    // Cohen 2004 wood: 336 s at 20, 65 at 30, 16 at 50, 4 at 90 kW/m2.
    const LedgerLaw wood = WoodLaw();
    CHECK(LedgerTimeAt(wood, 20.0f) == Catch::Approx(336.0f).margin(8.0f));
    CHECK(LedgerTimeAt(wood, 30.0f) == Catch::Approx(65.0f).margin(2.0f));
    CHECK(LedgerTimeAt(wood, 50.0f) == Catch::Approx(16.0f).margin(0.5f));
    CHECK(LedgerTimeAt(wood, 90.0f) == Catch::Approx(4.1f).margin(0.2f));
    CHECK(LedgerTimeAt(wood, 40.0f) == Catch::Approx(28.0f).margin(1.0f));
    CHECK(LedgerTimeAt(wood, 13.0f) < 0.0f);
    CHECK(LedgerTimeAt(WoodLaw(0.7f), 30.0f) < LedgerTimeAt(wood, 30.0f));
    CHECK(Integrate(wood, 30.0f) == Catch::Approx(LedgerTimeAt(wood, 30.0f)).margin(0.06));
    // Thick solids: (pi / 4) (TRP / (q - CHF))^2.
    CHECK(LedgerTimeAt(TyreLaw(), 50.0f) == Catch::Approx(69.0f).margin(1.0f));
    CHECK(LedgerTimeAt(TyreLaw(), 30.0f) == Catch::Approx(490.0f).margin(5.0f));
    CHECK(LedgerTimeAt(TyreLaw(), 18.0f) < 0.0f);
    CHECK(LedgerTimeAt(UpholsteryLaw(), 30.0f) == Catch::Approx(28.0f).margin(0.5f));
    CHECK(LedgerTimeAt(CarPlasticsLaw(), 50.0f) == Catch::Approx(45.8f).margin(1.0f));
    // n = 1 laws.
    CHECK(LedgerTimeAt(CurtainLaw(), 30.0f) == Catch::Approx(11.1f).margin(0.2f));
    CHECK(LedgerTimeAt(LitterLaw(), 90.0f) == Catch::Approx(3.66f).margin(0.05f)); // 1 to 3 s of contact at 100 to 300
    CHECK(LedgerTimeAt(GlassCrackLaw(), 10.0f) == Catch::Approx(200.0f).margin(1.0f));
    CHECK(LedgerTimeAt(GlassCrackLaw(), 20.0f) == Catch::Approx(75.0f).margin(1.0f));
    CHECK(LedgerTimeAt(GlassCrackLaw(), 50.0f) == Catch::Approx(26.1f).margin(0.5f));
    CHECK(LedgerTimeAt(GlassFalloutLaw(), 90.0f) == Catch::Approx(92.3f).margin(1.0f));
    CHECK(LedgerTimeAt(GlassFalloutLaw(), 20.0f) < 0.0f);
}

TEST_CASE("The ledger cools below its critical flux, and scorch holds", "[firespread][heat]")
{
    const LedgerLaw wood = WoodLaw();
    LedgerState s;
    for (int i = 0; i < 40; ++i)
        StepLedger(s, wood, 30.0f, true, 1.0f); // 40 of 65 s
    const float heated = s.acc;
    CHECK(LedgerShare(s, wood) == Catch::Approx(40.0f / 65.5f).margin(0.03));
    for (int i = 0; i < 300; ++i)
        StepLedger(s, wood, 5.0f, true, 1.0f); // 5 min under 13.1: e-folds once
    CHECK(s.acc == Catch::Approx(heated * 0.3679f).margin(heated * 0.01f));
    CHECK(!s.ignited);
    // A broken exposure still adds up: 40 s, a lull, 30 s more lights it.
    for (int i = 0; i < 60 && !s.ignited; ++i)
        StepLedger(s, wood, 30.0f, true, 1.0f);
    CHECK(s.ignited);

    // Leaf scorch: 47 s at 10, 16 at 25, 9.3 at 40 kW/m2.
    const LedgerLaw leaf = LeafScorchLaw();
    CHECK(LedgerTimeAt(leaf, 10.0f) == Catch::Approx(46.7f).margin(0.5f));
    CHECK(LedgerTimeAt(leaf, 25.0f) == Catch::Approx(15.6f).margin(0.3f));
    CHECK(LedgerTimeAt(leaf, 40.0f) == Catch::Approx(9.3f).margin(0.2f));
    CHECK(LedgerTimeAt(LeafScorchLaw(false), 25.0f) < LedgerTimeAt(leaf, 25.0f));
    // Above 60 kJ/m2 the dose is kept (water lost stays lost); below it cools with 20 s.
    LedgerState l;
    for (int i = 0; i < 10; ++i)
        StepLedger(l, leaf, 10.0f, false, 1.0f); // 75 kJ/m2
    const float kept = l.acc;
    for (int i = 0; i < 120; ++i)
        StepLedger(l, leaf, 0.0f, false, 1.0f);
    CHECK(l.acc == Catch::Approx(kept));
    LedgerState m;
    for (int i = 0; i < 4; ++i)
        StepLedger(m, leaf, 10.0f, false, 1.0f); // 30 kJ/m2
    for (int i = 0; i < 20; ++i)
        StepLedger(m, leaf, 0.0f, false, 1.0f);
    CHECK(m.acc == Catch::Approx(30.0f * 0.3679f).margin(0.5f));
}
