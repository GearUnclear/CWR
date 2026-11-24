// FIRE-SPREAD physics step 14 (RESOLVE-PLAN section 4 S8, F3): smoulder
// holdovers and the morning re-ignition, and plant scorch from the leaf
// scorch ledger, behind Params::heat. The laws (FireHoldover.hpp) against the
// p14 consult's values; a holdover in a grid relighting the fine fuel beside
// it only once that fuel is dry and its cell is off the front; rain; and a
// bush beside a burning jeep browning from its ledger on the side facing it.
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireHoldover.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
// The lognormal's median draw (z = 0: u2 a quarter turn).
constexpr float kMedianU1 = 0.5f, kMedianU2 = 0.25f;

Moisture Dead(float m1h)
{
    Moisture m;
    m.m1h = m1h;
    m.m10h = m1h + 0.01f;
    m.m100h = m1h + 0.02f;
    m.mLive = 1.0f;
    m.mxGrass = kGrassExtinction;
    return m;
}

// A 32 m band of forest floor (model 10, under its canopy) west of x = 0,
// a 48 m band of cured grass east of it, bare ground round them (|z| over 208 m too).
std::unique_ptr<FireGrid> ForestEdge(const Moisture& m)
{
    Params p;
    p.moisture = m;
    p.spotting = false;
    p.windWanderDeg = 0.0f;
    p.fuelNoise = 0.0f;
    p.heat = true;
    return std::make_unique<FireGrid>(
        p,
        [](float x, float z)
        {
            Fuel f;
            f.model = x < -32.0f || x >= 48.0f || std::fabs(z) > 208.0f ? 0 : (x < 0.0f ? 10 : 1);
            f.canopy = x < 0.0f;
            f.sheltered = x < 0.0f;
            return f;
        },
        [](float, float) { return 0.0f; });
}

// The forest's (closed canopy) classes at one dead moisture, the open grass's at another.
void SetClasses(FireGrid& g, float forest, float grass)
{
    std::vector<Moisture> t(kMoistureClasses);
    for (int k = 0; k < kMoistureClasses; ++k)
        t[static_cast<std::size_t>(k)] = Dead(SiteOfMoistureClass(k).shade == Shade::Closed ? forest : grass);
    g.SetMoistureClasses(t.data(), kMoistureClasses);
}

void Run(FireGrid& g, float sec, float wx, float wz)
{
    for (float t = 0.0f; t < sec; t += 0.25f)
        g.Tick(0.25f, wx, wz);
}

int BurntGrass(const FireGrid& g, int rows)
{
    int n = 0;
    for (int j = -rows; j < rows; ++j)
        for (int i = 0; i < 6; ++i)
            if (g.StateAt(4.0f + 8.0f * static_cast<float>(i), 4.0f + 8.0f * static_cast<float>(j)) == CellState::Burnt)
                ++n;
    return n;
}
} // namespace

TEST_CASE("holdover durations by fuel and heavy fuel moisture", "[firespread][holdover]")
{
    // the consult's medians at a dry summer's 1000 h moisture (13%: factor 1)
    CHECK(HoldoverDurationFactor(0.13f) == Approx(1.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::ForestFloor, 0.13f, kMedianU1, kMedianU2) == Approx(18.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::Litter, 0.13f, kMedianU1, kMedianU2) == Approx(5.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::Brush, 0.13f, kMedianU1, kMedianU2) == Approx(8.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::GrassPine, 0.13f, kMedianU1, kMedianU2) == Approx(6.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::GrassOlive, 0.13f, kMedianU1, kMedianU2) == Approx(24.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::GrassBroadleaf, 0.13f, kMedianU1, kMedianU2) == Approx(3.0f * 3600.0f));
    CHECK(HoldoverDurationSec(HoldoverFuel::None, 0.13f, kMedianU1, kMedianU2) == 0.0f);
    // one sigma either way on the forest floor: 18 h e^-1 = 6.6 h, 18 h e = 49 h
    const float lo = HoldoverDurationSec(HoldoverFuel::ForestFloor, 0.13f, std::exp(-0.5f), 0.5f);
    const float hi = HoldoverDurationSec(HoldoverFuel::ForestFloor, 0.13f, std::exp(-0.5f), 0.0f);
    CHECK(lo / 3600.0f == Approx(18.0f * std::exp(-1.0f)).epsilon(0.01));
    CHECK(hi / 3600.0f == Approx(18.0f * std::exp(1.0f)).epsilon(0.01));
    // wetter heavy fuel: shorter (30%: 0.5 of it), and fewer cells hold over
    CHECK(HoldoverDurationFactor(0.30f) == Approx(0.5f));
    CHECK(HoldoverDurationFactor(0.60f) == Approx(0.3f));
    CHECK(HoldoverShareFactor(0.13f) > 0.95f);
    CHECK(HoldoverShareFactor(0.22f) == Approx(0.5f));
    CHECK(HoldoverShareFactor(0.30f) < 0.1f);
    CHECK(HoldoverForms(HoldoverFuel::ForestFloor, 0.13f, 0.75f));
    CHECK_FALSE(HoldoverForms(HoldoverFuel::ForestFloor, 0.30f, 0.75f));
    CHECK_FALSE(HoldoverForms(HoldoverFuel::GrassBroadleaf, 0.13f, 0.2f)); // 15% of them
    // which fuels hold over: heavy fuel only, plain grass none (the dormant edge's)
    CHECK(HoldoverFuelOf(10, 0.0f, true, false) == HoldoverFuel::ForestFloor);
    CHECK(HoldoverFuelOf(9, 0.0f, false, false) == HoldoverFuel::Litter);
    CHECK(HoldoverFuelOf(5, 0.0f, false, false) == HoldoverFuel::Brush);
    CHECK(HoldoverFuelOf(1, 8.0f, true, false) == HoldoverFuel::GrassPine);
    CHECK(HoldoverFuelOf(1, 5.0f, false, true) == HoldoverFuel::GrassOlive);
    CHECK(HoldoverFuelOf(3, 6.0f, false, false) == HoldoverFuel::GrassBroadleaf);
    CHECK(HoldoverFuelOf(1, 0.0f, false, false) == HoldoverFuel::None);
    CHECK(HoldoverFuelOf(0, 8.0f, true, false) == HoldoverFuel::None);
}

TEST_CASE("holdover relight odds against the fine fuel's moisture and the wind", "[firespread][holdover]")
{
    // a typical afternoon (6 to 8%, sun-warmed fuel, 4.5 m/s) about 0.1 an
    // hour for one holdover within reach; nothing past 12%; the night small
    const float aft = HoldoverRelightPerHour(0.07f, 40.0f, 4.5f);
    CHECK(aft > 0.04f);
    CHECK(aft < 0.15f);
    CHECK(HoldoverRelightPerHour(0.06f, 40.0f, 4.5f) > HoldoverRelightPerHour(0.09f, 40.0f, 4.5f));
    CHECK(HoldoverRelightPerHour(0.09f, 40.0f, 4.5f) > HoldoverRelightPerHour(0.11f, 40.0f, 4.5f));
    CHECK(HoldoverRelightPerHour(0.12f, 40.0f, 4.5f) == 0.0f);
    CHECK(HoldoverRelightPerHour(0.20f, 20.0f, 4.5f) == 0.0f);
    CHECK(HoldoverRelightPerHour(0.115f, 20.0f, 1.0f) < 0.01f);
    // more wind, more relights (W = clamp(u / 5, 0.2, 2))
    CHECK(HoldoverRelightPerHour(0.07f, 40.0f, 10.0f) == Approx(2.0f * HoldoverRelightPerHour(0.07f, 40.0f, 5.0f)));
    CHECK(HoldoverRelightPerHour(0.07f, 40.0f, 0.0f) == Approx(0.2f * HoldoverRelightPerHour(0.07f, 40.0f, 5.0f)));
    // within reach: 12% of an edge cell's, growing 1.5 times in a day in duff
    CHECK(HoldoverReachShare(false, 86400.0f) == Approx(kHoldoverReachShare));
    CHECK(HoldoverReachShare(true, 0.0f) == Approx(kHoldoverReachShare));
    CHECK(HoldoverReachShare(true, 86400.0f) == Approx(1.5f * kHoldoverReachShare));
    // The consult's next-day rekindles per km of forest edge (2 to 6 on a
    // typical day): 125 edge cells, 80% holding over, 4 afternoon hours at
    // the afternoon hazard (about 0.1 / h) times the reach share.
    const float perCell = 1.0f - std::exp(-aft * HoldoverReachShare(true, 18.0f * 3600.0f) * 4.0f);
    const float perKm = 125.0f * 0.8f * perCell;
    INFO("forest edge rekindles per km, typical afternoon: " << perKm);
    CHECK(perKm > 1.0f);
    CHECK(perKm < 8.0f);
}

TEST_CASE("holdover rain: light rain slows it, heavy rain puts it out by its fuel's rate", "[firespread][holdover]")
{
    // rain below 1 mm/h counts at half
    CHECK(HoldoverRainMm(0.5f, 3600.0f) == Approx(0.25f));
    CHECK(HoldoverRainMm(10.0f, 3600.0f) == Approx(10.0f));
    CHECK(HoldoverRainMm(0.0f, 3600.0f) == 0.0f);
    // the rain a holdover takes is exp(-R / R0): its median R0 ln 2
    CHECK(HoldoverRainKillMm(HoldoverFuel::ForestFloor, 0.5f) == Approx(10.0f * std::log(2.0f)));
    CHECK(HoldoverRainKillMm(HoldoverFuel::Litter, 0.5f) == Approx(6.0f * std::log(2.0f)));
    CHECK(HoldoverRainKillMm(HoldoverFuel::GrassOlive, 0.5f) == Approx(30.0f * std::log(2.0f)));
    // light rain (2 mm/h for an hour) leaves most logs; 10 mm/h for an hour
    // puts out about 60% of them (the consult)
    auto survive = [](HoldoverFuel f, float mm) { return std::exp(-mm / HoldoverLawOf(f).rainR0Mm); };
    CHECK(survive(HoldoverFuel::ForestFloor, HoldoverRainMm(2.0f, 3600.0f)) > 0.8f);
    CHECK(survive(HoldoverFuel::ForestFloor, HoldoverRainMm(10.0f, 3600.0f)) == Approx(std::exp(-1.0f)));
    CHECK(survive(HoldoverFuel::Brush, HoldoverRainMm(10.0f, 3600.0f)) > 0.5f);
    CHECK(survive(HoldoverFuel::Litter, HoldoverRainMm(10.0f, 3600.0f)) < 0.25f);

    // In a grid: a burnt forest floor holds over through light rain, and
    // heavy rain puts most of it out.
    auto light = ForestEdge(Dead(0.06f));
    auto heavy = ForestEdge(Dead(0.06f));
    for (FireGrid* g : {light.get(), heavy.get()})
    {
        SetClasses(*g, 0.06f, 0.30f);
        g->IgniteLine(-28.0f, -40.0f, -28.0f, 40.0f);
        Run(*g, 2400.0f, 4.0f, 0.0f);
    }
    const int made = light->GetStats().holdMade;
    REQUIRE(made > 10);
    light->SetHoldoverEnv(nullptr, nullptr, 0, 2.0f);
    heavy->SetHoldoverEnv(nullptr, nullptr, 0, 12.0f);
    Run(*light, 3600.0f, 4.0f, 0.0f);
    Run(*heavy, 3600.0f, 4.0f, 0.0f);
    const Stats l = light->GetStats(), h = heavy->GetStats();
    INFO("made " << l.holdMade << " and " << h.holdMade << ": light rain out " << l.holdRainOut << ", heavy rain out "
                 << h.holdRainOut);
    // (2 mm: about 18% of logs out; 12 mm: about 70%)
    CHECK(l.holdRainOut * 3 < l.holdMade);
    CHECK(h.holdRainOut * 2 > h.holdMade);
}

TEST_CASE("a holdover relights the dry fine fuel beside it, once off the front", "[firespread][holdover]")
{
    // A forest fire burns to cured grass too damp to carry (past its
    // persistence limit: no dormant edge waits there) and lies down; the
    // forest's holdovers outlive the night; the grass dries and the edge
    // re-runs from them, in the afternoon, not in the damp morning.
    auto g = ForestEdge(Dead(0.06f));
    SetClasses(*g, 0.06f, 0.30f);
    g->IgniteLine(-28.0f, -200.0f, -28.0f, 200.0f);
    Run(*g, 2400.0f, 4.0f, 0.0f);
    // (the night: every fuel past its persistence limit, so the front closes)
    SetClasses(*g, 0.40f, 0.40f);
    Run(*g, 3.0f * 3600.0f, 2.0f, 0.0f);
    const Stats night = g->GetStats();
    INFO("after the night: front " << night.front << " holdovers " << night.holdovers << " made " << night.holdMade);
    REQUIRE(night.holdMade > 50);
    CHECK(night.front == 0);
    CHECK(night.holdRelights == 0);
    CHECK(BurntGrass(*g, 25) == 0);
    // a damp still morning (11.5%): almost nothing; a dry windy afternoon: the edge relights
    SetClasses(*g, 0.115f, 0.115f);
    Run(*g, 3600.0f, 1.0f, 0.0f);
    const int morning = g->GetStats().holdRelights;
    SetClasses(*g, 0.06f, 0.06f);
    Run(*g, 6.0f * 3600.0f, 8.0f, 0.0f);
    const Stats aft = g->GetStats();
    INFO("relights morning " << morning << " afternoon " << aft.holdRelights << " holdovers " << aft.holdovers
                             << " grass burnt " << BurntGrass(*g, 25));
    CHECK(morning <= 1);
    CHECK(aft.holdRelights > 0);
    CHECK(aft.ignitions > night.ignitions);
    CHECK(BurntGrass(*g, 25) > 0);
}

TEST_CASE("holdovers are off with the heat switch off or holdovers off", "[firespread][holdover]")
{
    for (int mode = 0; mode < 2; ++mode)
    {
        Params p;
        p.moisture = Dead(0.06f);
        p.spotting = false;
        p.windWanderDeg = 0.0f;
        p.fuelNoise = 0.0f;
        p.heat = mode == 1;
        p.holdovers = false;
        FireGrid g(
            p,
            [](float, float)
            {
                Fuel f;
                f.model = 10;
                return f;
            },
            [](float, float) { return 0.0f; });
        g.IgniteLine(0.0f, -30.0f, 0.0f, 30.0f);
        Run(g, 1200.0f, 3.0f, 0.0f);
        CHECK(g.GetStats().holdMade == 0);
        CHECK(g.HoldoverCount() == 0);
    }
}

TEST_CASE("plant scorch from the ledger: a bush beside a burning jeep browns on its facing side",
          "[firespread][holdover][scorch]")
{
    // A burning jeep (a car wreck's body flames, 4 MW, 2.5 m flames) at the
    // origin, a 1.5 m bush whose edge stands 2.5 m from its side.
    HeatShadow h;
    h.SetSink([](const std::string&) {});
    PlantReceptorSpec p;
    p.index = 0;
    p.name = "krovi";
    p.x = 0.9f + 2.5f + 0.6f;
    p.z = 0.0f;
    p.h = 1.5f;
    p.r = 0.6f;
    const int bush = h.AddPlant(p);
    ObjectFire w;
    w.id = 77;
    w.owner = kObjectOwnerWreck;
    w.shape = ObjectFireShape::Box;
    w.x = 0.0f;
    w.y = 0.4f;
    w.z = 0.0f;
    w.halfL = 1.9f;
    w.halfW = 0.9f;
    w.flameM = 2.5f;
    w.heat = 1.0f;
    w.heatMW = 4.0f;
    double level1 = -1.0, levelFull = -1.0;
    PlantHeatState st;
    for (int k = 0; k < 600; ++k) // 5 min
    {
        const double t = 0.5 * (k + 1);
        h.Begin(static_cast<std::uint32_t>(k + 1), 77u, t, t, 0.0f, 1.0f, 0.07f, 0.9f);
        HeatSource s;
        REQUIRE(ObjectFireSource(w, 0.05f, 0.0f, 1.0f, s));
        h.AddSource(s);
        h.Build();
        h.Step();
        REQUIRE(h.PlantHeat(bush, st));
        if (level1 < 0.0 && st.level >= 1.0f)
            level1 = t;
        if (levelFull < 0.0 && st.level >= kHeatScorchFull)
            levelFull = t;
    }
    INFO("qpeak " << st.qPeak << " level 1 at " << level1 << " s, full at " << levelFull << " s, from " << st.fromX
                  << "," << st.fromZ);
    // the consult: 5 to 15 kW/m2 there; browning visible in about a minute,
    // the whole bush within 1 to 3 min
    CHECK(st.qPeak > 5.0f);
    CHECK(st.qPeak < 40.0f);
    CHECK(level1 > 5.0);
    CHECK(level1 < 90.0);
    CHECK(levelFull > 0.0);
    CHECK(levelFull < 240.0);
    CHECK(st.scorchClock >= 0.0);
    // the heat came from the jeep (-x): the shader's side +1 faces it
    CHECK(st.fromX < -0.9f);
    CHECK(HeatScorchTopM(st.level, p.h) == Approx(p.h));
    CHECK(HeatScorchTopM(0.9f, p.h) == 0.0f);
    // (step 16) no jump at the lethal dose: a smoothstep from level 1 to
    // kHeatScorchFull, the drawn top lagging it by kHeatScorchLagSec
    CHECK(HeatScorchTopM(1.0f, p.h) == 0.0f);
    CHECK(HeatScorchTopM(1.0f + 0.5f * (kHeatScorchFull - 1.0f), p.h) == Approx(0.5f * p.h));
    CHECK(HeatScorchTopM(1.1f, p.h) < 0.02f * p.h);
    {
        float drawn = 0.0f, prev = 0.0f;
        bool step = false;
        for (int k = 0; k < 120; ++k) // a full target for 60 s
        {
            drawn = HeatScorchLagTopM(drawn, p.h, 0.5f);
            step = step || drawn - prev > 0.02f * p.h;
            prev = drawn;
        }
        CHECK(!step);                                         // never more than 2% of its height a step
        CHECK(drawn > 0.6f * p.h);                            // most of it after a minute
        CHECK(drawn < 0.85f * p.h);                           // not all of it yet
        CHECK(HeatScorchLagTopM(drawn, 0.0f, 0.5f) == drawn); // and it does not green again
    }

    // the same bush 12 m off: never browns (under 2.5 kW/m2 or only for a while)
    HeatShadow far;
    far.SetSink([](const std::string&) {});
    PlantReceptorSpec q = p;
    q.x = 12.0f;
    const int fb = far.AddPlant(q);
    for (int k = 0; k < 600; ++k)
    {
        const double t = 0.5 * (k + 1);
        far.Begin(static_cast<std::uint32_t>(k + 1), 77u, t, t, 0.0f, 1.0f, 0.07f, 0.9f);
        HeatSource s;
        REQUIRE(ObjectFireSource(w, 0.05f, 0.0f, 1.0f, s));
        far.AddSource(s);
        far.Build();
        far.Step();
    }
    REQUIRE(far.PlantHeat(fb, st));
    INFO("far: qpeak " << st.qPeak << " level " << st.level);
    CHECK(st.level < 1.0f);
}
