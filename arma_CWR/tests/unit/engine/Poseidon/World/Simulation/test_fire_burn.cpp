// People in the fire's heat (FireBurn.hpp): the burn ledger (pain and burn
// times against flux, standing in flame kills within seconds, a run through a
// grass front is survivable, recovery out of the heat, burns kept) and the
// hot ground the AI paths round (rings, the spread ahead, the cost, the way
// out).
#include <Poseidon/World/Simulation/FireBurn.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace Poseidon::firespread;

namespace
{
constexpr float kStep = 0.5f; // the heat step

// Seconds of a steady flux until pred holds (-1: not within tMax).
template <class Pred>
float TimeTo(float q, float gasC, float tMax, Pred pred)
{
    BurnLedger b;
    for (float t = kStep; t <= tMax + 1e-3f; t += kStep)
    {
        StepBurnLedger(b, q, gasC, kStep);
        if (pred(b))
            return t;
    }
    return -1.0f;
}

BurnLedger Expose(BurnLedger b, float q, float gasC, float secs)
{
    for (float t = 0.0f; t < secs - 1e-3f; t += kStep)
        StepBurnLedger(b, q, gasC, kStep);
    return b;
}
} // namespace

TEST_CASE("Burn ledger: pain and burn times against flux", "[firespread][burn]")
{
    const auto pain = [](const BurnLedger& b) { return b.pain; };
    // pain at 2.5 kW/m2 in 30 to 40 s, at 4.7 in about 16 s (API 521; Butler and Cohen 15 to 20 s)
    const float p25 = TimeTo(2.5f, 20.0f, 120.0f, pain);
    CHECK(p25 >= 25.0f);
    CHECK(p25 <= 45.0f);
    const float p47 = TimeTo(4.7f, 20.0f, 60.0f, pain);
    CHECK(p47 >= 10.0f);
    CHECK(p47 <= 20.0f);
    // a minute at 2.5 kW/m2: pain, a sting, no blister
    BurnLedger b = Expose(BurnLedger(), 2.5f, 20.0f, 60.0f);
    CHECK(b.tbsa2 == 0.0f);
    CHECK(b.damage < 0.05f);
    // second degree on the bare skin at 4 to 5 kW/m2 within 30 to 45 s (Stoll and Greene 1959)
    const auto blister = [](const BurnLedger& x) { return x.tbsa2 > 0.0f; };
    const float s5 = TimeTo(5.0f, 20.0f, 120.0f, blister);
    CHECK(s5 >= 20.0f);
    CHECK(s5 <= 45.0f);
    // at 7 kW/m2 (the protective-clothing limit) bare skin blisters in about 20 s
    const float s7 = TimeTo(7.0f, 20.0f, 60.0f, blister);
    CHECK(s7 >= 14.0f);
    CHECK(s7 <= 24.0f);
    // light burns hurt: 40 s at 5 kW/m2 is a light wound
    b = Expose(BurnLedger(), 5.0f, 20.0f, 40.0f);
    CHECK(b.damage > 0.02f);
    CHECK(b.damage < 0.2f);
    // under the gate nothing, ever
    b = Expose(BurnLedger(), 1.15f, 20.0f, 3600.0f);
    CHECK(b.damage == 0.0f);
    CHECK_FALSE(b.pain);
}

TEST_CASE("Burn ledger: standing in flame kills within seconds", "[firespread][burn]")
{
    const float gas = HeadGasC(293.0f, 1.0f, 100.0f);
    CHECK(gas > 700.0f);
    const auto dead = [](const BurnLedger& b) { return b.damage >= 1.0f; };
    const float t = TimeTo(100.0f, gas, 30.0f, dead);
    CHECK(t >= 1.5f);
    CHECK(t <= 5.0f);
    // a waist-high flame (half the body in it) still kills within seconds, by the skin
    const float tWaist = TimeTo(45.0f, HeadGasC(293.0f, 0.5f, 45.0f), 60.0f, dead);
    CHECK(tWaist > t);
    CHECK(tWaist <= 15.0f);
}

TEST_CASE("Burn ledger: running through a grass front is survivable", "[firespread][burn]")
{
    // 4 s closing on the front at 10 kW/m2, a second in its flame (two heat
    // steps at 100 kW/m2, the breath held), 4 s in the black behind at 5
    BurnLedger b = Expose(BurnLedger(), 10.0f, 20.0f, 4.0f);
    b = Expose(b, 100.0f, HeadGasC(293.0f, 1.0f, 100.0f), 1.0f);
    b = Expose(b, 5.0f, 20.0f, 4.0f);
    CHECK(b.damage > 0.05f);
    CHECK(b.damage < 0.4f);
    CHECK_FALSE(b.clothLit);
    CHECK(b.airFed < kAirwayHarmFed);
}

TEST_CASE("Burn ledger: recovery out of the heat, burns kept", "[firespread][burn]")
{
    // two 20 s spells at 3 kW/m2 two minutes apart dose less than 40 s on end
    BurnLedger apart = Expose(BurnLedger(), 3.0f, 20.0f, 20.0f);
    const float first = apart.bare;
    apart = Expose(apart, 0.0f, 20.0f, 120.0f);
    CHECK(apart.bare < 0.05f * first);
    apart = Expose(apart, 3.0f, 20.0f, 20.0f);
    const BurnLedger onEnd = Expose(BurnLedger(), 3.0f, 20.0f, 40.0f);
    CHECK(apart.bare < 0.6f * onEnd.bare);
    CHECK(onEnd.pain);
    // burns done stay: damage never falls, a blistered region keeps its dose
    BurnLedger hurt = Expose(BurnLedger(), 12.0f, 20.0f, 20.0f);
    const float d = hurt.damage, dose = hurt.bare;
    CHECK(d > 0.05f);
    hurt = Expose(hurt, 0.0f, 20.0f, 600.0f);
    CHECK(hurt.damage == Catch::Approx(d));
    CHECK(hurt.bare == Catch::Approx(dose));
    // and a second exposure adds to them
    hurt = Expose(hurt, 12.0f, 20.0f, 20.0f);
    CHECK(hurt.damage > d + 0.05f);
}

TEST_CASE("Burn ledger: clothing catches in flame and the airway after the held breath", "[firespread][burn]")
{
    // q^2 t 3.5e4: 3.5 s at 100 kW/m2, never at 20 within a minute
    const auto lit = [](const BurnLedger& b) { return b.clothLit; };
    const float t100 = TimeTo(100.0f, 20.0f, 30.0f, lit);
    CHECK(t100 >= 3.0f);
    CHECK(t100 <= 4.0f);
    CHECK(TimeTo(20.0f, 20.0f, 60.0f, lit) < 0.0f);
    // Purser: about 28 s at 300 C, 2 s at 600 C, minutes at 150 C
    CHECK(AirwayToleranceSec(300.0f) == Catch::Approx(28.0f).margin(4.0f));
    CHECK(AirwayToleranceSec(600.0f) == Catch::Approx(2.3f).margin(0.6f));
    CHECK(AirwayToleranceSec(150.0f) > 300.0f);
    // hot gas alone (no flux): the breath held 3 s, then the airway fails
    BurnLedger b = Expose(BurnLedger(), 0.0f, 600.0f, 3.0f);
    CHECK(b.airFed == 0.0f);
    b = Expose(b, 0.0f, 600.0f, 3.0f);
    CHECK(b.damage > 0.5f);
}

TEST_CASE("Hot ground: rings round flames and points", "[firespread][burn][hotmask]")
{
    float danger = 0.0f, caution = 0.0f;
    PanelHotRings(2.0f, danger, caution);
    CHECK(danger == Catch::Approx(8.0f));
    CHECK(caution == Catch::Approx(23.0f));
    PanelHotRings(5.0f, danger, caution);
    CHECK(caution == Catch::Approx(kHotCautionMaxM));
    // a 4 MW car (chi_r 0.3): 10 kW/m2 at 3 m, 2.4 at 6 m (the heat field design)
    PointHotRings(1200.0f, danger, caution);
    CHECK(danger == Catch::Approx(3.7f).margin(0.2f));
    CHECK(caution == Catch::Approx(6.2f).margin(0.3f));
    // the ellipse: the head's rate ahead, the backing rate behind
    CHECK(SpreadRateAt(0.5f, 0.8f, 1.0f) == Catch::Approx(0.5f));
    CHECK(SpreadRateAt(0.5f, 0.8f, -1.0f) == Catch::Approx(0.5f * 0.2f / 1.8f));
    CHECK(SpreadRateAt(0.5f, 0.8f, 0.0f) == Catch::Approx(0.1f));
}

TEST_CASE("Hot ground: classes, flame due, cost and blocked segments", "[firespread][burn][hotmask]")
{
    HotMask m;
    CHECK(m.CostAt(0.0f, 0.0f) == 1.0f); // empty: cool everywhere
    m.Reset(-100.0f, -100.0f, 100.0f, 100.0f);
    m.StampDisc(0.0f, 0.0f, 20.0f, HotClass::Caution);
    m.StampDisc(0.0f, 0.0f, 8.0f, HotClass::Danger);
    m.StampDisc(0.0f, 0.0f, 2.0f, HotClass::Flame);
    m.StampDisc(0.0f, 0.0f, 20.0f, HotClass::Caution); // never lowers a class
    CHECK(m.ClassAt(0.5f, 0.5f) == HotClass::Flame);
    CHECK(m.ClassAt(6.0f, 0.0f) == HotClass::Danger);
    CHECK(m.ClassAt(15.0f, 0.0f) == HotClass::Caution);
    CHECK(m.ClassAt(40.0f, 0.0f) == HotClass::Cool);
    CHECK(m.ClassAt(500.0f, 0.0f) == HotClass::Cool); // outside the window
    CHECK(m.CostAt(0.5f, 0.5f) >= kHotBlocked);
    CHECK(m.CostAt(6.0f, 0.0f) == Catch::Approx(kHotDangerCost));
    CHECK(m.CostAt(15.0f, 0.0f) == Catch::Approx(kHotCautionCost));
    CHECK(m.CostAt(40.0f, 0.0f) == 1.0f);
    // flame due: soon is dear, later a little, the sooner kept
    m.StampEta(40.0f, 40.0f, 60.0f);
    CHECK(m.CostAt(40.0f, 40.0f) == Catch::Approx(kHotLaterCost));
    m.StampEta(40.0f, 40.0f, 12.0f);
    m.StampEta(40.0f, 40.0f, 50.0f);
    CHECK(m.EtaAt(40.0f, 40.0f) == Catch::Approx(12.0f));
    CHECK(m.CostAt(40.0f, 40.0f) == Catch::Approx(kHotSoonCost));
    CHECK(m.EtaAt(-40.0f, 40.0f) >= kHotNoEta);
    CHECK(m.HotCells() > 0);
    // a walk through the flame is blocked; one starting in it is not (his first stride out)
    CHECK(m.SegmentBlocked(-30.0f, 0.0f, 30.0f, 0.0f));
    CHECK_FALSE(m.SegmentBlocked(-30.0f, 30.0f, 30.0f, 30.0f));
    CHECK_FALSE(m.SegmentBlocked(0.0f, 0.0f, 0.0f, 30.0f, 4.0f));
    m.Clear();
    CHECK(m.Empty());
    CHECK(m.ClassAt(0.0f, 0.0f) == HotClass::Cool);
}

TEST_CASE("Hot ground: a man ahead of a head fire gets out sideways, not downwind", "[firespread][burn][hotmask]")
{
    // A 40 m head along x at z = 0 running north (+z, the wind's way) at
    // 0.5 m/s: flame 2 m, its rings, the flame due ahead for 90 s.
    HotMask m;
    m.Reset(-150.0f, -150.0f, 150.0f, 150.0f);
    for (float x = -20.0f; x <= 20.0f; x += 2.0f)
    {
        float danger = 0.0f, caution = 0.0f;
        PanelHotRings(2.0f, danger, caution);
        m.StampDisc(x, 0.0f, caution, HotClass::Caution);
        m.StampDisc(x, 0.0f, danger, HotClass::Danger);
        m.StampDisc(x, 0.0f, 1.5f, HotClass::Flame);
        for (float d = 4.0f; d <= 0.5f * kHotLookSec; d += 4.0f)
            m.StampEta(x, d, d / 0.5f);
    }
    // he stands 12 m ahead of its middle, in its caution ring, flame due in 24 s
    const HotRefuge r = FindRefuge(m, 0.0f, 12.0f, 0.0f, 6.0f, 80.0f, 3.0f);
    REQUIRE(r.found);
    CHECK(m.ClassAt(r.x, r.z) == HotClass::Cool);
    CHECK(std::fabs(r.x) > 20.0f); // past the head's end
    CHECK(r.z < 50.0f);            // not run on ahead of it
    CHECK(r.distM <= 80.0f);
    // walled in by flame round him: no way out through it
    HotMask w;
    w.Reset(-50.0f, -50.0f, 50.0f, 50.0f);
    for (int k = 0; k < 64; ++k)
    {
        const float a = static_cast<float>(k) * 0.0982f;
        w.StampDisc(12.0f * std::sin(a), 12.0f * std::cos(a), 2.0f, HotClass::Flame);
    }
    w.StampDisc(0.0f, 0.0f, 10.0f, HotClass::Danger);
    CHECK_FALSE(FindRefuge(w, 0.0f, 0.0f, 0.0f, 0.0f, 40.0f, 3.0f).found);
}

TEST_CASE("Hot ground: a refuge also out of the field's summed heat", "[firespread][burn][hotmask]")
{
    // the mask cool all round (no ring reached him), the field over 1.5
    // kW/m2 within 30 m of a point west of him (a long front's sum)
    HotMask m;
    m.Reset(-150.0f, -150.0f, 150.0f, 150.0f);
    m.StampDisc(-40.0f, 0.0f, 2.0f, HotClass::Flame);
    const HotFlux flux = [](float x, float z)
    {
        const float d = std::sqrt((x + 40.0f) * (x + 40.0f) + z * z);
        return d < 60.0f ? 8.0f * (1.0f - d / 60.0f) + 1.0f : 0.5f;
    };
    const HotRefuge plain = FindRefuge(m, 0.0f, 0.0f, 0.0f, 0.0f, 80.0f, 3.0f);
    REQUIRE(plain.found);
    CHECK(plain.distM < 12.0f); // the mask alone: a step away
    const HotRefuge r = FindRefuge(m, 0.0f, 0.0f, 0.0f, 0.0f, 80.0f, 3.0f, flux);
    REQUIRE(r.found);
    CHECK(flux(r.x, r.z) < kRefugeFluxKwM2);
    CHECK(r.x > 10.0f); // away from the heat, not toward it
}
