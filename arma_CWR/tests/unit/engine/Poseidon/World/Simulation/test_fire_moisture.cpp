// Dynamic fuel moisture in the fire (physics step 5, FireMoisture.hpp): the
// driver on the game clock's 15 s lattice from the engine's inputs, the grid's
// per-class moisture (FireGrid::SetMoistureClasses), and the diurnal unit test
// of MOISTURE-DESIGN.md section 5: a 600 m fuel model 1 field lit afresh at
// 18:00, 22:00, 03:00 and 10:00 after a 15:00 start runs 18:00 > 22:00 >
// 03:00 < 10:00 on Malden, and slower on Everon.
#include <Poseidon/World/Simulation/FireMoisture.hpp>
#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
constexpr float kDegRad = 3.14159265f / 180.0f;
// 12 July (0-based day 192), the fire scenes' date.
constexpr int kJuly12 = 192;

// The engine's clock at a day of the year and an hour.
MoistureInputs InputsAt(Climate c, int doy, double hour, float wind = 4.5f, float overcast = 0.15f)
{
    MoistureInputs in;
    in.year = 1985;
    in.timeOfDay = static_cast<float>(hour / 24.0);
    in.timeInYear = static_cast<float>((static_cast<double>(doy) + hour / 24.0) / 365.0);
    in.latitudeRad = -40.0f * kDegRad; // the engine's 40 N (negative = north)
    in.climate = c;
    in.weather.overcast = overcast;
    in.weather.windMs = wind;
    return in;
}

// The clock run on from (doy, hour) for hours, the driver updated every
// frameSec of game time (the weather as in).
void RunClock(MoistureDriver& d, MoistureInputs in, int doy, double hour, double hours, double frameSec)
{
    const int n = static_cast<int>(std::lround(hours * 3600.0 / frameSec));
    for (int i = 1; i <= n; ++i)
    {
        const double h = hour + static_cast<double>(i) * frameSec / 3600.0;
        const int day = doy + static_cast<int>(std::floor(h / 24.0));
        const double hod = h - 24.0 * std::floor(h / 24.0);
        MoistureInputs at = InputsAt(in.climate, day, hod, in.weather.windMs, in.weather.overcast);
        at.weather = in.weather;
        d.Update(at);
    }
}

Fuel FlatGrass(float x, float z)
{
    Fuel f;
    f.model = x >= 0.0f && x < 600.0f && z >= 0.0f && z < 600.0f ? 1 : 0;
    return f;
}

// A fresh line fire on the 600 m fuel model 1 field in a 4.5 m/s wind toward
// +z, with the driver's moisture and night wind, after 300 s: its head's rate
// (m/s, the fastest burning cell's front; 0 when nothing burns).
float HeadRunM(const MoistureDriver& d)
{
    Params p;
    p.heat = true;
    p.fuelNoise = 0.0f;
    p.windWanderDeg = 0.0f;
    FireGrid g(p, FlatGrass, [](float, float) { return 0.0f; });
    g.SetMoistureClasses(d.Table(), d.TableN());
    g.SetMidflameFactor(d.MidflameFactor());
    g.IgniteLine(150.0f, 40.0f, 450.0f, 40.0f); // 300 m: a mature front
    for (int k = 0; k < 4 * 300; ++k)
        g.Tick(0.25f, 0.0f, 4.5f);
    std::vector<BurningView> views;
    g.CollectBurning(views);
    float rate = 0.0f;
    for (const BurningView& v : views)
        rate = std::max(rate, v.rateMps);
    return rate;
}

struct DayRates
{
    float at15 = 0, at18 = 0, at22 = 0, at03 = 0, at10 = 0;
    float m15 = 0, m18 = 0, m22 = 0, m03 = 0, m10 = 0;
};

DayRates RatesOf(Climate c)
{
    MoistureDriver d;
    MoistureInputs in = InputsAt(c, kJuly12, 15.0);
    d.Update(in);
    DayRates r;
    const int open = OpenFlatMoistureClass();
    r.at15 = HeadRunM(d);
    r.m15 = d.State(open).m1;
    RunClock(d, in, kJuly12, 15.0, 3.0, 15.0);
    r.at18 = HeadRunM(d);
    r.m18 = d.State(open).m1;
    RunClock(d, in, kJuly12, 18.0, 4.0, 15.0);
    r.at22 = HeadRunM(d);
    r.m22 = d.State(open).m1;
    RunClock(d, in, kJuly12, 22.0, 5.0, 15.0);
    r.at03 = HeadRunM(d);
    r.m03 = d.State(open).m1;
    RunClock(d, in, kJuly12 + 1, 3.0, 7.0, 15.0);
    r.at10 = HeadRunM(d);
    r.m10 = d.State(open).m1;
    return r;
}
} // namespace

TEST_CASE("diurnal: a Malden grass fire runs 18:00 > 22:00, lies down by 03:00, runs at 10:00; an Everon one slower",
          "[firespread][diurnal]")
{
    const DayRates m = RatesOf(Climate::Mediterranean);
    const DayRates e = RatesOf(Climate::Temperate);
    INFO("Malden head rates (m/s) 15:00 " << m.at15 << " 18:00 " << m.at18 << " 22:00 " << m.at22 << " 03:00 " << m.at03
                                          << " 10:00 " << m.at10 << "; m1h " << m.m15 << " " << m.m18 << " " << m.m22
                                          << " " << m.m03 << " " << m.m10);
    INFO("Everon head rates 15:00 " << e.at15 << " 18:00 " << e.at18 << " 22:00 " << e.at22 << " 03:00 " << e.at03
                                    << " 10:00 " << e.at10 << "; m1h " << e.m15 << " " << e.m18 << " " << e.m22 << " "
                                    << e.m03 << " " << e.m10);
    // The afternoon as the moisture design's table (0.065 at 15:00, +/- 0.015: the engine's sun at 40 N on 12 July).
    CHECK(m.m15 == Approx(0.065f).margin(0.015f));
    // (p6b) The night at the fuel: open flat cured grass at 03:00 between
    // the grass extinction (0.15) and the persistence limit (0.24 in this
    // 16 km/h wind): it lies down, a dormant edge, not out (real cured grass
    // reaches 15 to 25% in the small hours: Cheney and Sullivan 2008).
    CHECK(m.m03 > kGrassExtinction);
    CHECK(m.m03 < GrassPersistenceLimit(4.5f));
    CHECK(m.m10 < 0.10f); // dry again by mid-morning
    // The ordering: a creep at 22:00, nothing at 03:00, running again at 10:00.
    CHECK(m.at15 > 0.0f);
    CHECK(m.at18 > m.at22);
    CHECK(m.at22 > 0.0f);
    CHECK(m.at03 == 0.0f);
    CHECK(m.at10 > 0.0f);
    // Everon is damper and its grass half green: slower at every hour, out at night.
    CHECK(e.at15 < m.at15);
    CHECK(e.at18 < m.at18);
    CHECK(e.at22 < m.at22);
    CHECK(e.at03 == 0.0f);
    CHECK(e.m03 > m.m03);
    CHECK(e.at10 < m.at10);
}

TEST_CASE("the night at the fuel: Malden's grass lies down after dusk, hollows wet, ridges creep, worst day runs (p6b)",
          "[firespread][diurnal]")
{
    // The p6 evening scene's weather (12 July, 40 N, overcast 0.15, 4.5 m/s):
    // the per-class 1 h moisture by the hour.
    struct At
    {
        float open21 = 0, open03 = 0, hollow03 = 0, ridge03 = 0, partial03 = 0, open0930 = 0;
    };
    auto night = [](int day, float wind)
    {
        MoistureDriver d;
        d.SetDayOverride(day);
        MoistureInputs in = InputsAt(Climate::Mediterranean, kJuly12, 18.0, wind);
        d.Update(in);
        At a;
        MoistureSite hollow, ridge, partial;
        hollow.topo = Topo::Hollow;
        ridge.topo = Topo::Ridge;
        partial.shade = Shade::Partial;
        const int o = OpenFlatMoistureClass();
        RunClock(d, in, kJuly12, 18.0, 3.0, 15.0);
        a.open21 = d.State(o).m1;
        RunClock(d, in, kJuly12, 21.0, 6.0, 15.0);
        a.open03 = d.State(o).m1;
        a.hollow03 = d.State(MoistureClassOf(hollow)).m1;
        a.ridge03 = d.State(MoistureClassOf(ridge)).m1;
        a.partial03 = d.State(MoistureClassOf(partial)).m1;
        RunClock(d, in, kJuly12 + 1, 3.0, 6.5, 15.0);
        a.open0930 = d.State(o).m1;
        return a;
    };
    const At t = night(static_cast<int>(FireDay::Typical), 4.5f);
    INFO("typical: open 21:00 " << t.open21 << " 03:00 " << t.open03 << " 09:30 " << t.open0930 << "; 03:00 hollow "
                                << t.hollow03 << " ridge " << t.ridge03 << " partial " << t.partial03);
    CHECK(t.open21 < 0.12f);            // after dusk it creeps (the loss bites from about 12.5%)
    CHECK(t.open03 > kGrassExtinction); // it lies down on open flats
    CHECK(t.open03 < 0.24f);            // under the persistence limit: dormant, not out
    CHECK(t.hollow03 > 0.20f);          // the hollows: cold air and dew, the edge goes out
    CHECK(t.hollow03 > t.open03 + 0.04f);
    CHECK(t.ridge03 < kGrassExtinction); // the ridges creep on (the thermal belt, windier)
    CHECK(t.partial03 < t.open03);       // a partial canopy blankets the sky
    CHECK(t.open0930 < 0.10f);           // picks up by mid-morning
    CHECK(t.open0930 > 0.07f);
    const At w = night(static_cast<int>(FireDay::Worst), 11.0f);
    INFO("worst: open 03:00 " << w.open03 << " hollow " << w.hollow03);
    CHECK(w.open03 < 0.08f); // the worst day runs all night
    CHECK(w.hollow03 < 0.10f);
}

TEST_CASE("the night at the fuel: grass minimum depression, the sky's share, dew and its wind (p6b)",
          "[firespread][moisture]")
{
    // Clear and calm 6 C, 1.5 to 3 C at 2 to 4 m/s, under 1 C past 6 m/s or
    // under low overcast (Oke 1987; the consult's fit).
    CHECK(NightFuelDepressionC(0.0f, 0.0f) == Approx(6.0f));
    CHECK(NightFuelDepressionC(0.0f, 3.0f) == Approx(2.4f).margin(0.01f));
    CHECK(NightFuelDepressionC(0.0f, 4.5f) == Approx(1.85f).margin(0.01f));
    CHECK(NightFuelDepressionC(1.0f, 0.0f) == Approx(0.9f).margin(0.01f));
    CHECK(NightFuelDepressionC(0.0f, 8.0f) < 1.25f);
    // Net radiation turns before sunset; gone soon after sunrise.
    CHECK(NightSkyShare(30.0f) == 0.0f);
    CHECK(NightSkyShare(6.0f) == 0.0f);
    CHECK(NightSkyShare(-2.0f) == Approx(0.5f));
    CHECK(NightSkyShare(-10.0f) == 1.0f);
    // Dew: full to 4 m/s, none from 6 m/s (Monteith 1957).
    CHECK(DewWindShare(4.0f) == 1.0f);
    CHECK(DewWindShare(5.0f) == Approx(0.5f));
    CHECK(DewWindShare(6.0f) == 0.0f);
    // The topography follows the same sky and wind (1 at a clear 2 m/s).
    CHECK(TopoNightShare(0.0f, 2.0f) == Approx(1.0f));
    CHECK(TopoNightShare(0.0f, 0.0f) == Approx(5.0f / 3.0f));
    CHECK(TopoNightShare(1.0f, 2.0f) < 0.2f);
}

TEST_CASE("moisture driver: the 15 s lattice is the same at any frame rate, spin-ups on jumps", "[firespread][diurnal]")
{
    const MoistureInputs in = InputsAt(Climate::Mediterranean, kJuly12, 15.0);
    MoistureDriver a, b;
    a.Update(in);
    b.Update(in);
    RunClock(a, in, kJuly12, 15.0, 2.0, 1.0 / 60.0 * 8.0); // 8x at 60 fps
    RunClock(b, in, kJuly12, 15.0, 2.0, 5.0);
    for (int c = 0; c < kMoistureClasses; c += 17)
    {
        CHECK(a.State(c).m1 == b.State(c).m1);
        CHECK(a.State(c).m100 == b.State(c).m100);
    }
    CHECK(a.Steps() == b.Steps());
    CHECK(a.Steps() >= 479); // (the clock's float time of day: 2 h is 479 or 480 steps)
    CHECK(a.Steps() <= 480);
    CHECK(a.Spinups() == 1);
    // A jump back (a load) and one forward past 2 h (skipTime) spin up anew.
    a.Update(InputsAt(Climate::Mediterranean, kJuly12, 16.0));
    CHECK(a.Spinups() == 2);
    a.Update(InputsAt(Climate::Mediterranean, kJuly12, 20.0));
    CHECK(a.Spinups() == 3);
    // A forward jump inside 2 h is stepped through.
    a.Update(InputsAt(Climate::Mediterranean, kJuly12, 21.5));
    CHECK(a.Spinups() == 3);
}

TEST_CASE("moisture driver: the day from the weather, the night wind, rain and the table", "[firespread][diurnal]")
{
    // A clear sky with a strong wind is the worst day; the engine's own clear
    // sky is calm (its wind grows with its overcast), a typical day.
    CHECK(WorstDayShare(0.05f, 12.0f) == Approx(1.0f));
    CHECK(WorstDayShare(0.05f, 2.0f) == 0.0f);
    CHECK(WorstDayShare(0.6f, 12.0f) == 0.0f);
    CHECK(DampDayShare(0.95f) == Approx(1.0f));
    CHECK(DampDayShare(0.3f) == 0.0f);
    MoistureDriver typ, worst, damp;
    typ.Update(InputsAt(Climate::Mediterranean, kJuly12, 15.0, 4.5f, 0.15f));
    worst.Update(InputsAt(Climate::Mediterranean, kJuly12, 15.0, 12.0f, 0.05f));
    damp.Update(InputsAt(Climate::Mediterranean, kJuly12, 15.0, 4.5f, 0.95f));
    const int open = OpenFlatMoistureClass();
    INFO("15:00 m1h typical " << typ.State(open).m1 << " worst " << worst.State(open).m1 << " damp "
                              << damp.State(open).m1);
    CHECK(worst.WorstShare() == Approx(1.0f));
    CHECK(worst.State(open).m1 < typ.State(open).m1 - 0.02f);
    CHECK(damp.State(open).m1 > typ.State(open).m1 + 0.02f);
    // The test override pins the day whatever the weather.
    typ.SetDayOverride(static_cast<int>(FireDay::Worst));
    typ.Update(InputsAt(Climate::Mediterranean, kJuly12, 15.0, 4.5f, 0.15f));
    CHECK(typ.State(open).m1 == Approx(worst.State(open).m1).margin(0.006f));

    // The night's midflame wind: 1 by day, lower at night.
    MoistureDriver n;
    n.Update(InputsAt(Climate::Mediterranean, kJuly12, 14.0));
    CHECK(n.MidflameFactor() == 1.0f);
    n.Update(InputsAt(Climate::Mediterranean, kJuly12 + 1, 2.0));
    CHECK(n.MidflameFactor() < 0.8f);
    CHECK(n.MidflameFactor() > 0.25f);
    // and it comes back mid-morning, as the night's inversion breaks
    MoistureDriver mo;
    mo.Update(InputsAt(Climate::Mediterranean, kJuly12, 7.0));
    CHECK(mo.MidflameFactor() < 0.9f);
    mo.Update(InputsAt(Climate::Mediterranean, kJuly12, 9.5));
    CHECK(mo.MidflameFactor() == 1.0f);

    // The table: grass at Scott and Burgan's extinction, live fuel by the
    // date, one class or all of them.
    const Moisture& t = n.Table()[open];
    CHECK(t.mxGrass == kGrassExtinction);
    CHECK(t.curing > 0.95f); // Malden's grass is cured in July
    CHECK(n.TableN() == kMoistureClasses);
    n.SetPerClass(false);
    n.Update(InputsAt(Climate::Mediterranean, kJuly12 + 1, 2.0));
    CHECK(n.TableN() == 1);
    CHECK(n.Table()[0].m1h == n.State(open).m1);

    // Rain: wets after the interception store fills, past the grass's
    // extinction within the hour, and dries again with its lag.
    MoistureDriver r;
    MoistureInputs in = InputsAt(Climate::Mediterranean, kJuly12, 15.0);
    r.Update(in);
    in.weather.rain = 0.5f;
    RunClock(r, in, kJuly12, 15.0, 1.0, 15.0);
    CHECK(r.State(open).m1 > kGrassExtinction);
    in.weather.rain = 0.0f;
    RunClock(r, in, kJuly12, 16.0, 0.25, 15.0);
    CHECK(r.State(open).m1 > kGrassExtinction); // not dry at once
    RunClock(r, in, kJuly12, 16.25, 17.75, 15.0);
    CHECK(r.State(open).m1 < 0.12f); // the next morning, burnable again
}

namespace
{
// A synthetic map: grass, patches of tall grass and brush, rolling ground.
Fuel MixFuel(float x, float z)
{
    Fuel f;
    const int i = static_cast<int>(std::floor(x / 8.0f)), j = static_cast<int>(std::floor(z / 8.0f));
    const std::uint32_t h = static_cast<std::uint32_t>(i) * 73856093u ^ static_cast<std::uint32_t>(j) * 19349663u;
    f.model = h % 7u == 0u ? 3 : (h % 13u == 0u ? 5 : 1);
    return f;
}
float MixHeight(float x, float z)
{
    return 6.0f * std::sin(x / 90.0f) + 4.0f * std::cos(z / 70.0f);
}
std::uint64_t GridHash(const FireGrid& g)
{
    std::uint64_t h = 1469598103934665603ull;
    auto mix = [&h](std::int64_t v)
    {
        for (int b = 0; b < 8; ++b)
        {
            h ^= static_cast<std::uint64_t>((v >> (8 * b)) & 0xff);
            h *= 1099511628211ull;
        }
    };
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    if (!g.Bounds(x0, z0, x1, z1))
        return h;
    for (std::int32_t j = static_cast<std::int32_t>(std::floor(z0 / 8.0f)); j <= static_cast<std::int32_t>(z1 / 8.0f);
         ++j)
        for (std::int32_t i = static_cast<std::int32_t>(std::floor(x0 / 8.0f));
             i <= static_cast<std::int32_t>(x1 / 8.0f); ++i)
        {
            const Cell* c = g.CellAtIndex(i, j);
            if (!c || c->state == CellState::Unknown)
                continue;
            mix(i);
            mix(j);
            mix(static_cast<std::int64_t>(c->state));
            if (c->state != CellState::Unburnt)
                mix(static_cast<std::int64_t>(std::llround(static_cast<double>(c->igniteTime) * 1000.0)));
        }
    return h;
}
std::uint64_t RunMix(int classes, float midflame)
{
    Params p;
    p.heat = true;
    p.windWanderDeg = 0.0f;
    p.moisture.m1h = 0.06f;
    p.moisture.m10h = 0.07f;
    p.moisture.m100h = 0.08f;
    FireGrid g(p, MixFuel, MixHeight);
    if (classes > 0)
    {
        std::vector<Moisture> t(static_cast<std::size_t>(classes), p.moisture);
        g.SetMoistureClasses(t.data(), classes);
    }
    if (midflame < 1.0f)
        g.SetMidflameFactor(midflame);
    g.IgniteLine(0.0f, 40.0f, 0.0f, 120.0f);
    for (int k = 0; k < 4 * 300; ++k)
        g.Tick(0.25f, 5.0f, 1.5f);
    return GridHash(g);
}
} // namespace

TEST_CASE("moisture classes equal to the one moisture spread exactly as without them", "[firespread][diurnal]")
{
    const std::uint64_t none = RunMix(0, 1.0f);
    CHECK(RunMix(1, 1.0f) == none);
    CHECK(RunMix(kMoistureClassCount, 1.0f) == none);
    CHECK(RunMix(0, 0.5f) != none); // the night's midflame wind slows it
    // A cell's class follows its ground: a south-facing slope, a hollow, shade.
    const int flat = OpenFlatMoistureClass();
    CHECK(GroundMoistureClass(0.0f, 0.0f, 0, 10.0f, 10.0f) == flat);
    CHECK(GroundMoistureClass(0.0f, 0.3f, 0, 10.0f, 10.0f) != flat); // rises north: faces south
    MoistureSite south;
    south.slopeDeg = std::atan(0.3f) / kDegRad;
    south.aspectDeg = 180.0f;
    CHECK(GroundMoistureClass(0.0f, 0.3f, 0, 10.0f, 10.0f) == MoistureClassOf(south));
    MoistureSite hollow;
    hollow.topo = Topo::Hollow;
    hollow.shade = Shade::Closed;
    CHECK(GroundMoistureClass(0.0f, 0.0f, 2, 0.0f, 20.0f) == MoistureClassOf(hollow));
}

TEST_CASE("rain stops new spread only: burning cells burn on", "[firespread][diurnal]")
{
    Params p;
    p.heat = true;
    p.fuelNoise = 0.0f;
    p.windWanderDeg = 0.0f;
    FireGrid g(p, FlatGrass, [](float, float) { return 0.0f; });
    MoistureDriver d;
    MoistureInputs in = InputsAt(Climate::Mediterranean, kJuly12, 15.0);
    d.Update(in);
    g.SetMoistureClasses(d.Table(), d.TableN());
    g.IgniteLine(150.0f, 40.0f, 450.0f, 40.0f);
    for (int k = 0; k < 4 * 60; ++k)
        g.Tick(0.25f, 0.0f, 4.5f);
    const int burning = g.GetStats().burning;
    const int lit = g.GetStats().ignitions;
    REQUIRE(burning > 0);
    // An hour's rain later (the fire's own minute is all it gets here): the
    // fuel past its extinction, nothing new catches, and what burns burns on.
    in.weather.rain = 0.6f;
    RunClock(d, in, kJuly12, 15.0, 1.0, 15.0);
    REQUIRE(d.State(OpenFlatMoistureClass()).m1 > kGrassExtinction);
    g.SetMoistureClasses(d.Table(), d.TableN());
    g.Tick(0.25f, 0.0f, 4.5f);
    g.Tick(0.25f, 0.0f, 4.5f);
    CHECK(g.GetStats().burning > burning / 2); // no knockdown
    const int litWet = g.GetStats().ignitions;
    CHECK(litWet >= lit);
    for (int k = 0; k < 4 * 90; ++k)
        g.Tick(0.25f, 0.0f, 4.5f);
    CHECK(g.GetStats().ignitions == litWet); // no new spread
    CHECK(g.GetStats().front == 0);
}
