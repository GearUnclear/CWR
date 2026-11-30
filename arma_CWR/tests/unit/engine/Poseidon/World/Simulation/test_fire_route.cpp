// (Params::heat, route) The seams between the heat field, the brands and the
// receptors: a heat step in parts gives the step whole; the tiles' flat index
// gives the search's samples; a burning building's brands land as events out
// to their real spotting distance and onto the receptors under them (a roof,
// a parked jeep, a bush) or the grass; its eaves' and roof's debris lands
// past its apron; the grass round it takes its heat on a ledger; a torching
// tree's brands land by the receptive fuel's cover and moisture, so a bare
// strip beside torching trees usually holds on the typical day and is
// spotted across on the worst.
#include <Poseidon/World/Simulation/FireHeatWorld.hpp>
#include <Poseidon/World/Simulation/FireHouseState.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
BuildingReceptorSpec RouteHouse(float cx, float cz, int index)
{
    BuildingReceptorSpec s;
    s.index = index;
    s.kind = BuildingKind::StoneHouse;
    s.name = "route_house";
    s.cx = cx;
    s.cz = cz;
    s.hx = s.hz = 4.0f;
    s.walls.hx = s.walls.hz = 4.0f;
    s.walls.measured = true;
    s.wallM = 3.0f;
    s.h = 6.0f;
    s.seed = HeatHash(static_cast<std::uint32_t>(static_cast<std::int32_t>(cx * 2.0f)),
                      static_cast<std::uint32_t>(static_cast<std::int32_t>(cz * 2.0f)), 0xB911u) |
             1u;
    return s;
}

// A busy late fire: rows of grass panels over a wide area, houses and bushes
// round them, every ember on (the cost and the split tests' scene).
void BusyScene(HeatShadow& h, int panels)
{
    for (int k = 0; k < 40; ++k)
        h.AddBuilding(RouteHouse(-300.0f + 15.0f * static_cast<float>(k), 14.0f, k));
    for (int k = 0; k < 600; ++k)
    {
        PlantReceptorSpec p;
        p.index = k;
        p.x = -300.0f + static_cast<float>(k);
        p.z = -6.0f + static_cast<float>(k % 9);
        h.AddPlant(p);
    }
    (void)panels;
}

void BusySources(HeatShadow& h, int panels, int step)
{
    std::uint32_t id = 1;
    const int perRow = 75;
    for (int k = 0; k < panels; ++k)
    {
        const int r = k / perRow, c = k % perRow;
        HeatSource s;
        s.id = id++;
        s.kind = HeatSourceKind::Panel;
        s.x = -300.0f + 8.0f * static_cast<float>(c);
        s.z = -8.0f * static_cast<float>(r);
        s.widthM = 8.0f;
        s.flameM = 2.0f + 0.1f * static_cast<float>((k + step) % 5);
        s.depthM = 2.0f;
        s.faceZ = 1.0f;
        s.emissiveKwM2 = 60.0f;
        s.hrrKw = 4000.0f;
        s.radiantFrac = 0.17f;
        s.emberRate = 0.05f;
        h.AddSource(s);
    }
}

// A burning house's roof column with its brands (as FireWorld's BuildingFires
// and HouseEmbersOn put them): discrete, so they land as events.
HeatSource RoofSource(float x, float z, const HouseEmbers& e)
{
    HeatSource s;
    s.id = kHeatIdObject | (1u << 29) | (5u << 8) | 1u;
    s.kind = HeatSourceKind::Column;
    s.x = x;
    s.z = z;
    s.y = 4.5f;
    s.widthM = 6.0f;
    s.depthM = 6.0f;
    s.flameM = 4.0f;
    s.emissiveKwM2 = kBuildingEmissive;
    s.hrrKw = 10000.0f;
    s.radiantFrac = 0.3f;
    s.emberRate = e.rate;
    s.emberMedianM = e.medianM;
    s.emberSigmaLn = e.sigma;
    s.emberCapM = e.capM;
    s.discreteEmbers = true;
    return s;
}

HouseEmbers WorstRoofEmbers()
{
    HouseEmbers e;
    e.rate = kHouseEmberRateWorst;
    e.medianM = kHouseEmberMedianWorstM;
    e.capM = kHouseEmberCapWorstM;
    e.sigma = 0.9f;
    return e;
}
} // namespace

TEST_CASE("route: a heat step in parts is the step whole", "[firespread][heat][route]")
{
    // Two shadows on the same scene: one steps whole, the other in parts of
    // one, five and seventeen objects; their event lines and stats agree.
    std::vector<std::string> a, b;
    HeatShadow whole, parts;
    whole.SetSink([&](const std::string& l) { a.push_back(l); });
    parts.SetSink([&](const std::string& l) { b.push_back(l); });
    BusyScene(whole, 900);
    BusyScene(parts, 900);
    const std::size_t chunks[] = {1, 5, 17};
    for (int step = 1; step <= 30; ++step)
    {
        for (HeatShadow* h : {&whole, &parts})
        {
            h->Begin(static_cast<std::uint32_t>(step), 3u, 0.5 * step, 0.5 * step, 6.0f, 0.0f, 0.035f, 0.65f);
            BusySources(*h, 900, step);
            h->Build();
        }
        whole.Step();
        parts.StepBegin();
        while (!parts.StepSome(chunks[step % 3]))
        {
        }
    }
    CHECK(a.size() == b.size());
    CHECK(a == b);
    CHECK(whole.Stats().samples == parts.Stats().samples);
    CHECK(whole.Stats().pWould == parts.Stats().pWould);
    CHECK(whole.Stats().pWould > 0);
}

TEST_CASE("route: the tiles' flat index samples as the search does", "[firespread][heat][route]")
{
    // The same sources near the origin, once alone (a small extent: the flat
    // index) and once with a far source 20 km off (too wide: the search).
    auto field = [](bool far)
    {
        HeatField f;
        f.Begin(1, 1, 4.0f, 0.0f);
        for (int k = 0; k < 50; ++k)
        {
            HeatSource s;
            s.id = static_cast<std::uint32_t>(k + 1);
            s.kind = HeatSourceKind::Panel;
            s.x = 8.0f * static_cast<float>(k % 10);
            s.z = 8.0f * static_cast<float>(k / 10);
            s.flameM = 2.0f;
            s.emissiveKwM2 = 60.0f;
            s.hrrKw = 4000.0f;
            s.radiantFrac = 0.17f;
            s.emberRate = 0.5f;
            f.Add(s);
        }
        if (far)
        {
            HeatSource s;
            s.id = 999;
            s.x = s.z = 20000.0f;
            s.flameM = 1.0f;
            s.hrrKw = 10.0f;
            f.Add(s);
        }
        f.Build();
        return f;
    };
    const HeatField a = field(false), b = field(true);
    for (float x = -60.0f; x <= 140.0f; x += 13.0f)
        for (float z = -60.0f; z <= 140.0f; z += 17.0f)
        {
            HeatReceiver r;
            r.x = x;
            r.z = z;
            r.y = 0.5f;
            r.topM = 1.0f;
            const HeatSample qa = a.Sample(r), qb = b.Sample(r);
            CHECK(qa.qRad == qb.qRad);
            CHECK(qa.qContact == qb.qContact);
            CHECK(qa.emberFluxM2s == qb.emberFluxM2s);
        }
}

TEST_CASE("route: a heat step's parts stay within a frame's budget", "[firespread][heat][route]")
{
    // A late worst-day fire: 5,600 flame panels, 40 houses, 600 bushes. The
    // field's build and the receptors' parts of 24 objects each (FireWorld's
    // HeatShadowWork) each take a fraction of a millisecond.
    HeatShadow h;
    h.SetSink([](const std::string&) {});
    BusyScene(h, 5600);
    double build = 0.0, part = 0.0, whole = 0.0;
    for (int step = 1; step <= 6; ++step)
    {
        h.Begin(static_cast<std::uint32_t>(step), 3u, 0.5 * step, 0.5 * step, 12.5f, 0.0f, 0.035f, 0.65f);
        BusySources(h, 5600, step);
        auto t0 = std::chrono::steady_clock::now();
        h.Build();
        build =
            std::max(build, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        h.StepBegin();
        const auto w0 = std::chrono::steady_clock::now();
        for (bool done = false; !done;)
        {
            t0 = std::chrono::steady_clock::now();
            done = h.StepSome(24);
            part = std::max(part,
                            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        }
        whole =
            std::max(whole, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count());
    }
    WARN("route cost: build " << build << " ms, worst part " << part << " ms, step " << whole << " ms for "
                              << h.Stats().sources << " sources, " << h.Stats().samples << " samples");
    CHECK(h.Stats().sources == 5600);
    // (loose: a debug or busy machine; FireWorld's budget is 1 ms a frame)
    CHECK(part < 20.0);
}

TEST_CASE("route: a burning house's brands land out to their spotting distance", "[firespread][heat][route]")
{
    // A worst-day roof open (0.3 brands a second, median 40 m, cap 300 m) in a
    // 12.5 m/s wind along +x: over an hour its brands land downwind, a share
    // past 50 m and 100 m (lognormal, sigma 0.9: about 40% and 16%), none past
    // its cap, none upwind; and a receptor 6 m off takes no flux from them.
    HeatShadow h;
    h.SetSink([](const std::string&) {});
    const int near = h.AddPlant(
        []
        {
            PlantReceptorSpec p;
            p.x = 10.0f;
            p.z = 0.0f;
            return p;
        }());
    (void)near;
    std::vector<BrandDrop> drops;
    for (int step = 1; step <= 7200; ++step)
    {
        h.Begin(static_cast<std::uint32_t>(step), 11u, 0.5 * step, 0.5 * step, 12.5f, 0.0f, 0.035f, 0.65f);
        h.AddSource(RoofSource(0.0f, 0.0f, WorstRoofEmbers()));
        h.Build();
        h.Step();
        h.Brands(drops);
    }
    REQUIRE(drops.size() > 900);
    int past50 = 0, past100 = 0, beyondCap = 0, upwind = 0;
    for (const BrandDrop& d : drops)
    {
        past50 += d.d > 50.0f;
        past100 += d.d > 100.0f;
        beyondCap += d.d > kHouseEmberCapWorstM + 1e-3f;
        upwind += d.x < 0.0f;
        CHECK(d.kind == BrandKind::Glowing);
    }
    const float n = static_cast<float>(drops.size());
    WARN("brands " << drops.size() << " past 50 m " << past50 << " past 100 m " << past100);
    CHECK(n == Catch::Approx(0.3f * 3600.0f).epsilon(0.1));
    CHECK(static_cast<float>(past50) / n == Catch::Approx(0.40f).margin(0.05f));
    CHECK(static_cast<float>(past100) / n == Catch::Approx(0.16f).margin(0.04f));
    CHECK(beyondCap == 0);
    CHECK(upwind == 0);
    // its brands are events, never a flux on the receptors round it
    HeatReceiver r;
    r.x = 10.0f;
    r.y = 0.5f;
    r.topM = 1.0f;
    CHECK(h.Field().Sample(r).emberFluxM2s == 0.0f);
    // the same twice: the draws are the step's and the run's, not a clock's
    std::vector<BrandDrop> again;
    HeatShadow g;
    g.SetSink([](const std::string&) {});
    for (int step = 1; step <= 200; ++step)
    {
        g.Begin(static_cast<std::uint32_t>(step), 11u, 0.5 * step, 0.5 * step, 12.5f, 0.0f, 0.035f, 0.65f);
        g.AddSource(RoofSource(0.0f, 0.0f, WorstRoofEmbers()));
        g.Build();
        g.Step();
        g.Brands(again);
    }
    for (std::size_t k = 0; k < again.size() && k < drops.size(); ++k)
    {
        CHECK(again[k].x == drops[k].x);
        CHECK(again[k].z == drops[k].z);
    }
}

TEST_CASE("route: brands landed on a far house reach its receptive surfaces", "[firespread][heat][route]")
{
    // A house 150 m downwind with debris in its gutters, asleep (no source
    // near it): the brands landing on it light it by its debris route
    // (0.6 m2 at 0.02 over its plan) about as often as the flux model says;
    // with none landing it never lights.
    int lit = 0, litNone = 0, trials = 0;
    for (int seed = 1; seed <= 200; ++seed)
    {
        for (int land : {1, 0})
        {
            HeatShadow h;
            h.SetSink([](const std::string&) {});
            BuildingReceptorSpec s = RouteHouse(150.0f, 0.0f, 0);
            s.seed = static_cast<std::uint32_t>(seed * 7919) | 1u;
            const int obj = h.AddBuilding(s);
            // features fixed by position: make sure it has debris
            const House* hs = h.HouseOf(obj);
            REQUIRE(hs);
            for (int step = 1; step <= 40; ++step)
            {
                h.Begin(static_cast<std::uint32_t>(step), static_cast<std::uint32_t>(seed), 0.5 * step, 0.5 * step,
                        12.5f, 0.0f, 0.035f, 0.65f);
                h.Build();
                if (land)
                    for (int k = 0; k < 5; ++k)
                        h.LandOn(obj, 0.5 * step);
                h.Step();
            }
            // its smoulder takes minutes: step on with nothing landing
            for (int step = 41; step <= 41 + 7200; step += 8)
            {
                h.Begin(static_cast<std::uint32_t>(step), static_cast<std::uint32_t>(seed), 0.5 * step, 0.5 * step,
                        12.5f, 0.0f, 0.035f, 0.65f);
                h.Build();
                h.Step();
            }
            const bool on = h.HouseOf(obj)->firstFlameT >= 0.0f ||
                            std::any_of(h.HouseOf(obj)->zones.begin(), h.HouseOf(obj)->zones.end(),
                                        [](const HouseZone& z) { return z.igniteAt >= 0.0f; });
            if (land)
            {
                lit += on;
                trials++;
            }
            else
                litNone += on;
        }
    }
    WARN("lit " << lit << " of " << trials << " with 200 brands each");
    CHECK(litNone == 0);
    CHECK(lit > 0);
    CHECK(lit < trials / 2);
}

TEST_CASE("route: brands on a parked jeep smoulder its canvas or seats to flame", "[firespread][heat][route]")
{
    // A jeep in grass far from any flame, brands landing on it on the worst
    // day: some smoulder through its canvas (most only holed) or its open
    // cab's seats and go to flame minutes later; on a typical day fewer.
    auto run = [](float m1h, int seeds)
    {
        int burned = 0;
        for (int seed = 1; seed <= seeds; ++seed)
        {
            HeatShadow h;
            h.SetSink([](const std::string&) {});
            VehicleReceptorSpec v;
            v.cls = VehicleClass::Jeep;
            v.x = 0.0f;
            v.z = 0.0f;
            v.halfL = 1.8f;
            v.halfW = 0.8f;
            v.heightM = 1.9f;
            v.seed = static_cast<std::uint32_t>(seed) * 2654435761u | 1u;
            const int obj = h.AddVehicle(v);
            double t = 0.0;
            for (int step = 1; step <= 4000; ++step)
            {
                t = 0.5 * step;
                h.Begin(static_cast<std::uint32_t>(step), static_cast<std::uint32_t>(seed), t, t, 12.5f, 0.0f, m1h,
                        0.65f);
                h.Build();
                if (step <= 20)
                    h.LandOn(obj, t); // 20 brands
                h.Step();
            }
            const VehicleFire* f = h.VehicleFireOf(obj);
            REQUIRE(f);
            burned += VehicleDamaged(*f) ? 1 : 0;
        }
        return burned;
    };
    const int worst = run(0.035f, 100), typical = run(0.075f, 100);
    WARN("jeeps alight of 100 after 20 brands: worst " << worst << " typical " << typical);
    // worst: canvas 0.7 x 0.05 x 1/3 + cab 0.3 x 0.08 = 0.036 a brand; 20 brands about 52%
    CHECK(worst > 30);
    CHECK(worst < 75);
    CHECK(typical < worst);
}

TEST_CASE("route: debris from a burning house lands past its apron", "[firespread][heat][route]")
{
    // A house set alight burns through to its roof's opening and collapse:
    // the debris falls 2 to 4.5 m off its walls, about the consult's share
    // past the apron (eaves 2 a metre at 15%, the roof 5 a metre at 30%).
    HeatShadow h;
    h.SetSink([](const std::string&) {});
    const int obj = h.AddBuilding(RouteHouse(0.0f, 0.0f, 0));
    std::uint32_t step = 0;
    double t = 0.0;
    h.Begin(++step, 5u, t, t, 4.0f, 0.0f, 0.035f, 0.65f);
    REQUIRE(h.IgniteBuildingNow(obj, Growth::Fast, false, true, "script"));
    std::vector<BrandDrop> drops;
    while (t < 4.0 * 3600.0)
    {
        t += 4.0;
        h.Begin(++step, 5u, t, t, 4.0f, 0.0f, 0.035f, 0.65f);
        h.Build();
        h.Step();
        h.Brands(drops);
        if (h.HouseOf(obj)->outT >= 0.0f)
            break;
    }
    const HouseEvents e = HouseEventsOf(*h.HouseOf(obj));
    REQUIRE(e.roofOpen >= 0.0f);
    REQUIRE(e.collapse >= 0.0f);
    int debris = 0, out = 0;
    for (const BrandDrop& d : drops)
        if (d.kind == BrandKind::Debris)
        {
            ++debris;
            const float ax = std::fabs(d.x), az = std::fabs(d.z);
            const float off = std::max(ax, az) - 4.0f; // off its nearest wall (an 8 x 8 m house)
            out += off >= kDebrisApronM - 1e-3f && off <= kCollapseDebrisOutM + 1e-3f;
        }
    const float perim = 32.0f;
    const float expect =
        perim * (kEaveDebrisPerM * kEaveDebrisOutShare + kCollapseDebrisPerM * kCollapseDebrisOutShare);
    WARN("debris " << debris << " expected about " << expect);
    CHECK(debris == out);
    CHECK(static_cast<float>(debris) == Catch::Approx(expect).epsilon(0.35));
}

TEST_CASE("route: the grass round a burning house takes its heat on a ledger", "[firespread][heat][route]")
{
    // Points of cured grass 2.5 m off a house's wall: a window's flames alone
    // never light them (a few kW/m2 against a q_crit of 10 or more); flame
    // contact from its roof's flames leaning onto them lights them in seconds.
    auto lit = [](bool roof)
    {
        HeatShadow h;
        h.SetSink([](const std::string&) {});
        GroundReceptorSpec g;
        g.index = 3;
        g.x = 0.0f;
        g.z = 0.0f;
        g.reachM = 10.0f;
        for (float z = -2.0f; z <= 2.0f; z += 2.0f)
        {
            GroundPoint p;
            p.x = 6.5f;
            p.z = z;
            g.pts.push_back(p);
        }
        const int obj = h.AddGround(g);
        REQUIRE(obj >= 0);
        std::vector<GroundLit> out;
        for (int step = 1; step <= 240; ++step)
        {
            h.Begin(static_cast<std::uint32_t>(step), 9u, 0.5 * step, 0.5 * step, roof ? 12.5f : 2.0f, 0.0f, 0.035f,
                    0.65f);
            HeatSource w;
            w.id = 77;
            w.kind = HeatSourceKind::Opening;
            w.x = 4.0f;
            w.z = 0.0f;
            w.y = 2.1f;
            w.widthM = 1.0f;
            w.flameM = 1.5f;
            w.depthM = 0.5f;
            w.faceX = 1.0f;
            w.emissiveKwM2 = kOpeningEmissive;
            w.hrrKw = 1500.0f;
            h.AddSource(w);
            if (roof)
            {
                // a roof's flames bent over the lee wall down to the grass
                HeatSource r;
                r.id = 78;
                r.kind = HeatSourceKind::Column;
                r.x = 3.0f;
                r.z = 0.0f;
                r.y = 1.0f;
                r.widthM = 4.0f;
                r.depthM = 4.0f;
                r.flameM = 6.0f;
                LeanAxis(1.2f, 1.0f, 0.0f, r.axisX, r.axisY, r.axisZ);
                r.emissiveKwM2 = kBuildingEmissive;
                r.hrrKw = 20000.0f;
                h.AddSource(r);
            }
            h.Build();
            h.Step();
            h.TakeGroundLit(out);
        }
        return out.size();
    };
    CHECK(lit(false) == 0);
    CHECK(lit(true) > 0);
}

TEST_CASE("route: glowing brands light by the receptive fuel's moisture", "[firespread][heat][route]")
{
    // The consult's rule: 0.053 at the typical day's 7.5%, 0.14 at the worst
    // day's 3.5%, none from 12%; a torch's brands 3 to 10 by the wind, a
    // sixth of a pine's for a brief olive torch.
    CHECK(GlowingBrandChance(0.075f) == Catch::Approx(0.053f).margin(0.002f));
    CHECK(GlowingBrandChance(0.035f) == Catch::Approx(0.1375f).margin(0.003f));
    CHECK(GlowingBrandChance(0.12f) == 0.0f);
    CHECK(GlowingBrandChance(0.2f) == 0.0f);
    CHECK(TorchBrandCount(5.0f, 15.0f) == Catch::Approx(3.0f));
    CHECK(TorchBrandCount(12.5f, 15.0f) == Catch::Approx(10.0f));
    CHECK(TorchBrandCount(12.5f, 6.0f) == Catch::Approx(1.6f).margin(0.01f));
    CHECK(TorchBrandMedianM(5.0f) == Catch::Approx(12.0f));
    CHECK(TorchBrandMedianM(12.5f) == Catch::Approx(30.0f));
}

namespace
{
// A grass line fire running +z through a row of eleven 12 m conifers (one a
// cell, |x| <= 40 m) standing 8 to 16 m short of an 8 m bare strip, grass
// between and beyond: how many of the far side's cells burn. Heat on.
int TorchRowCrossing(float m1h, float windMps, std::uint32_t seed, Stats* stats = nullptr)
{
    Params p;
    p.heat = true;
    p.seed = seed;
    p.moisture.m1h = m1h;
    p.moisture.m10h = m1h + 0.01f;
    p.moisture.m100h = m1h + 0.02f;
    p.moisture.mLive = 0.9f;
    FireGrid g(
        p,
        [](float x, float z)
        {
            Fuel f;
            f.model = 1;
            const int j = static_cast<int>(std::floor(z / 8.0f));
            if (j == 2 && std::fabs(x) <= 44.0f)
            {
                f.canopy = true;
                f.canopyBaseM = 1.0f;
                f.treeHeightM = 12.0f;
                f.conifer = true;
            }
            if (j == 4)
            {
                f.model = 0; // the bare strip
                f.cover = 0.0f;
            }
            return f;
        },
        [](float, float) { return 0.0f; });
    REQUIRE(g.IgniteLine(-60.0f, 4.0f, 60.0f, 4.0f) > 0);
    for (int k = 0; k < 4 * 600; ++k)
        g.Tick(0.25f, 0.0f, windMps);
    int far = 0;
    for (float x = -60.0f; x <= 60.0f; x += 8.0f)
        for (float z = 44.0f; z <= 140.0f; z += 8.0f)
        {
            const CellState s = g.StateAt(x, z);
            far += s == CellState::Burning || s == CellState::Burnt;
        }
    if (stats)
        *stats = g.GetStats();
    return far;
}
} // namespace

TEST_CASE("route: torching trees beside a bare strip spot across on the worst day, rarely on the typical",
          "[firespread][heat][route]")
{
    // Eleven conifers torch in a row 8 to 16 m short of an 8 m bare strip:
    // the consult's per-tree odds of a spot beyond are about 5% typical and
    // 65% worst (a row of ten crossing 35 to 40% of the time on the typical
    // day); the typical day crosses in a minority of runs, the worst in
    // nearly all. (Step 16, the p16 consult: a row torching together flames
    // taller and lofts each tree's brands farther, N^0.2 on the median, but
    // throws no more of them: 7 of 20 typical runs cross, was 9 with the
    // count by the merged flame; the consult's band 25 to 50%.)
    int typical = 0, worst = 0;
    Stats st;
    for (std::uint32_t seed = 1; seed <= 20; ++seed)
    {
        typical += TorchRowCrossing(0.075f, 5.0f, 0x1000u + seed, &st) > 0;
        worst += TorchRowCrossing(0.035f, 12.5f, 0x2000u + seed) > 0;
    }
    WARN("runs crossed of 20: typical " << typical << " worst " << worst << "; a typical run's torching " << st.torching
                                        << " brands " << st.torchBrands << " spots " << st.torchSpots);
    CHECK(worst >= 18);
    CHECK(typical <= 12);
    CHECK(typical < worst);
}

TEST_CASE("route: a torch's brand on a receptor lights no grass", "[firespread][heat][route]")
{
    // Every brand taken by the hook (a roof under each): none lights the grass.
    Params p;
    p.heat = true;
    p.moisture.m1h = 0.035f;
    p.moisture.mLive = 0.9f;
    FireGrid g(
        p,
        [](float, float z)
        {
            Fuel f;
            f.model = 1;
            if (static_cast<int>(std::floor(z / 8.0f)) == 3)
            {
                f.canopy = true;
                f.canopyBaseM = 1.0f;
                f.treeHeightM = 12.0f;
                f.conifer = true;
            }
            return f;
        },
        [](float, float) { return 0.0f; });
    int offered = 0;
    g.SetBrandHook(
        [&](float, float, double)
        {
            ++offered;
            return true;
        });
    REQUIRE(g.IgniteLine(-60.0f, 4.0f, 60.0f, 4.0f) > 0);
    for (int k = 0; k < 4 * 120; ++k)
        g.Tick(0.25f, 0.0f, 12.5f);
    const Stats& s = g.GetStats();
    CHECK(s.torchBrands > 0);
    CHECK(offered == s.brandsTaken);
    CHECK(s.brandsTaken == s.torchBrands);
    CHECK(s.torchSpots == 0);
}

TEST_CASE("route: a spot fire queued on an idle grid lights by its chance", "[firespread][heat][route]")
{
    // No fire anywhere (the grid idle): a burning house's flaming debris and
    // a certain spot are queued; the grid steps for them and lights the
    // fuel there (a glowing brand with a uniform over its chance does not).
    Params p;
    p.heat = true;
    p.moisture.m1h = 0.035f;
    FireGrid g(
        p,
        [](float, float)
        {
            Fuel f;
            f.model = 1;
            return f;
        },
        [](float, float) { return 0.0f; });
    REQUIRE_FALSE(g.Active());
    g.QueueSpot(4.0f, 4.0f, 0.5, 0.5f, FireGrid::SpotChance::Flaming, 1.0f);   // 0.5 < 0.96: lights
    g.QueueSpot(100.0f, 4.0f, 0.5, 0.5f, FireGrid::SpotChance::Glowing, 1.0f); // 0.5 >= 0.14: no
    g.QueueSpot(200.0f, 4.0f, 1.0);                                            // certain
    CHECK(g.Active());
    for (int k = 0; k < 8; ++k)
        g.Tick(0.25f, 0.0f, 5.0f);
    CHECK(g.GetStats().queuedLit == 2);
    CHECK(g.StateAt(4.0f, 4.0f) != CellState::Unknown);
    const CellState far = g.StateAt(100.0f, 4.0f);
    CHECK((far == CellState::Unknown || far == CellState::Unburnt));
    const CellState lit = g.StateAt(200.0f, 4.0f);
    CHECK((lit == CellState::Burning || lit == CellState::Burnt));
}
