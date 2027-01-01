// The shared heat field (fire physics phase 0, HEAT-FIELD-DESIGN.md 3): view
// factors against their closed forms, the car-flux numbers, flame sheets,
// contact and the pilot, plumes, embers, far tiles, determinism and cost.
#include <Poseidon/World/Simulation/HeatField.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <vector>

using namespace Poseidon::firespread;

namespace
{
constexpr float kPi = 3.14159265f;

HeatSource GrassPanel(std::uint32_t id, float x, float z, float flameM = 1.5f)
{
    HeatSource s;
    s.id = id;
    s.kind = HeatSourceKind::Panel;
    s.x = x;
    s.z = z;
    s.widthM = 8.0f;
    s.flameM = flameM;
    s.depthM = 2.6f;
    s.faceX = 1.0f;
    s.emissiveKwM2 = 66.0f;
    return s;
}

HeatReceiver Patch(float x, float y, float z, float nx = 0.0f, float nz = 0.0f)
{
    HeatReceiver r;
    r.x = x;
    r.y = y;
    r.z = z;
    r.nx = nx;
    r.nz = nz;
    r.bottomM = y - 0.3f;
    r.topM = y + 0.3f;
    r.sizeM = 0.25f;
    return r;
}
} // namespace

TEST_CASE("View factors match their analytic values", "[firespread][heat]")
{
    // Element on the axis of a 2 x 2 square at 1 m: (2/pi) * 2 * (1/sqrt2) atan(1/sqrt2).
    const float centred = 4.0f / kPi * (1.0f / std::sqrt(2.0f)) * std::atan(1.0f / std::sqrt(2.0f));
    CHECK(ViewFactorCentred(2.0f, 2.0f, 1.0f) == Catch::Approx(centred).margin(1e-5));
    CHECK(ViewFactorCentred(2.0f, 2.0f, 1.0f) == Catch::Approx(0.5541f).margin(1e-4));
    // The objects design's closed form for a W x L sheet.
    const float a = 4.0f, b = 1.5f, d = 3.0f;
    const float design = 2.0f / kPi *
                         (a / std::sqrt(a * a + d * d) * std::atan(b / std::sqrt(a * a + d * d)) +
                          b / std::sqrt(b * b + d * d) * std::atan(a / std::sqrt(b * b + d * d)));
    CHECK(ViewFactorCentred(2.0f * a, 2.0f * b, d) == Catch::Approx(design).margin(1e-5));
    // An infinite plane fills the hemisphere; a far one vanishes.
    CHECK(ViewFactorCentred(1e4f, 1e4f, 1.0f) == Catch::Approx(1.0f).margin(1e-3));
    CHECK(ViewFactorCentred(1.0f, 1.0f, 1000.0f) == Catch::Approx(1.0f / (kPi * 1e6f)).epsilon(0.01));
    // Corner decomposition: an offset rectangle is a difference of corners.
    const float rect = ViewFactorRect(1.0f, 3.0f, 0.0f, 2.0f, 1.5f);
    CHECK(rect == Catch::Approx(ViewFactorCorner(3.0f, 2.0f, 1.5f) - ViewFactorCorner(1.0f, 2.0f, 1.5f)).margin(1e-6));
    CHECK(ViewFactorRect(-1.0f, 1.0f, -1.0f, 1.0f, 1.0f) == Catch::Approx(ViewFactorCentred(2.0f, 2.0f, 1.0f)));
    // A ground patch before a sheet sees half the doubled sheet.
    CHECK(ViewFactorGroundPatch(2.0f, 1.5f, 2.0f) ==
          Catch::Approx(0.5f * ViewFactorCentred(2.0f, 3.0f, 2.0f)).margin(1e-6));
    // Transmissivity.
    CHECK(Transmissivity(1.0f) == Catch::Approx(1.0f));
    CHECK(Transmissivity(10.0f) == Catch::Approx(1.0f - 0.058f * std::log(10.0f)));
    CHECK(Transmissivity(1e5f) == Catch::Approx(0.7f));
}

TEST_CASE("The car-flux numbers and the far field", "[firespread][heat]")
{
    // A 4 MW car (chi_r 0.3): 10 kW/m2 at 3 m, 2.4 at 6 m.
    CHECK(PointSourceFlux(4000.0f, 0.3f, 3.0f) == Catch::Approx(10.0f).margin(0.5f));
    CHECK(PointSourceFlux(4000.0f, 0.3f, 6.0f) == Catch::Approx(2.4f).margin(0.2f));
    HeatField f;
    f.Begin(1, 7, 0.0f, 0.0f);
    HeatSource car;
    car.id = 9;
    car.kind = HeatSourceKind::Point;
    car.hrrKw = 4000.0f;
    car.radiantFrac = 0.3f;
    car.flameM = 2.0f; // centre 1 m up
    f.Add(car);
    f.Build();
    CHECK(f.Sample(Patch(3.0f, 1.0f, 0.0f)).qRad == Catch::Approx(PointSourceFlux(4000.0f, 0.3f, 3.0f)).margin(1e-3));
    CHECK(f.Sample(Patch(0.0f, 1.0f, 6.0f, 0.0f, -1.0f)).qRad ==
          Catch::Approx(PointSourceFlux(4000.0f, 0.3f, 6.0f)).margin(1e-3));
    CHECK(f.Sample(Patch(0.0f, 1.0f, 6.0f, 0.0f, 1.0f)).qRad == 0.0f); // facing away
    // Its own source is excluded.
    HeatReceiver self = Patch(3.0f, 1.0f, 0.0f);
    self.excludeId = 9;
    CHECK(f.Sample(self).qRad == 0.0f);
    // A far tanker pool counts through its tile's aggregate.
    f.Begin(2, 7, 0.0f, 0.0f);
    HeatSource pool;
    pool.id = 5;
    pool.kind = HeatSourceKind::Point;
    pool.x = 100.0f;
    pool.hrrKw = 100000.0f;
    pool.radiantFrac = 0.3f;
    pool.flameM = 0.0f;
    f.Add(pool);
    f.Build();
    const HeatReceiver farPatch = Patch(60.0f, 0.0f, 0.0f); // two tiles off: the aggregate
    CHECK(f.Sample(farPatch).qRad == Catch::Approx(PointSourceFlux(100000.0f, 0.3f, 40.0f)).epsilon(0.02));
    CHECK(f.Sample(Patch(-200.0f, 0.0f, 0.0f)).qRad == 0.0f); // past its reach (under 1 kW/m2)
}

TEST_CASE("Flame sheets radiate by view factor, tilt and contact", "[firespread][heat]")
{
    // A grass front of 12 panels (96 m, flames 1.5 m) at 10 m: the objects
    // design's 4 to 8 kW/m2 needs its taller flames; 1 to 4 here, and 1 to 2 at 30 m.
    HeatField f;
    f.Begin(1, 3, 0.0f, 0.0f);
    for (int i = 0; i < 12; ++i)
        f.Add(GrassPanel(100u + static_cast<std::uint32_t>(i), 0.0f, -44.0f + 8.0f * static_cast<float>(i)));
    f.Build();
    const float at2 = f.Sample(Patch(1.3f + 2.0f, 0.3f, 0.0f, -1.0f)).qRad;
    const float at10 = f.Sample(Patch(1.3f + 10.0f, 0.3f, 0.0f, -1.0f)).qRad;
    const float at30 = f.Sample(Patch(1.3f + 30.0f, 0.3f, 0.0f, -1.0f)).qRad;
    CHECK(at2 > 10.0f);
    CHECK(at2 < 33.0f); // under half of E at 2 m
    CHECK(at10 > 1.0f);
    CHECK(at10 < 4.0f);
    CHECK(at30 > 0.2f);
    CHECK(at30 < 2.0f);
    CHECK(at2 > at10);
    // One panel: a sheet's flux is tau E F.
    f.Begin(2, 3, 0.0f, 0.0f);
    f.Add(GrassPanel(1, 0.0f, 0.0f));
    f.Build();
    const HeatSample s2 = f.Sample(Patch(1.3f + 2.0f, 0.3f, 0.0f, -1.0f));
    CHECK(s2.qRad == Catch::Approx(FlameSheetFlux(66.0f, 8.0f, 1.5f, 0.0f, 3.3f, 0.3f)).margin(0.05f));
    CHECK(s2.top3[0] == 1u);
    // Leaning toward the receiver it gives more; inside it, contact and a pilot.
    HeatSource lean = GrassPanel(2, 0.0f, 0.0f, 2.5f);
    lean.axisX = std::sin(1.05f);
    lean.axisY = std::cos(1.05f);
    f.Begin(3, 3, 12.0f, 0.0f);
    f.Add(lean);
    f.Build();
    HeatReceiver wall = Patch(2.3f, 1.0f, 0.0f, -1.0f);
    wall.bottomM = 0.0f;
    wall.topM = 2.0f;
    const HeatSample sw = f.Sample(wall);
    CHECK(sw.qContact > 0.0f);
    CHECK(sw.contactShare > 0.0f);
    CHECK(sw.contactShare < 1.0f);
    CHECK(sw.pilot);
    HeatField up;
    up.Begin(3, 3, 0.0f, 0.0f);
    up.Add(GrassPanel(3, 0.0f, 0.0f, 2.5f));
    up.Build();
    // Inside the flame: 90 kW/m2 in the continuous part.
    const HeatSample in = up.Sample(Patch(0.5f, 0.4f, 0.0f));
    CHECK(in.qContact == Catch::Approx(90.0f));
    CHECK(in.contactShare == Catch::Approx(1.0f));
    CHECK(in.pilot);
    CHECK(up.Sample(Patch(1.3f + 1.0f, 0.3f, 0.0f)).pilot);  // within 1.5 m
    CHECK(!up.Sample(Patch(1.3f + 5.0f, 0.3f, 0.0f)).pilot); // beyond it
    // A window's flame radiates only out of its wall.
    HeatSource window;
    window.id = 4;
    window.kind = HeatSourceKind::Opening;
    window.y = 1.2f;
    window.widthM = 1.0f;
    window.flameM = 1.9f;
    window.faceX = 1.0f;
    window.emissiveKwM2 = 84.0f;
    up.Begin(4, 3, 0.0f, 0.0f);
    up.Add(window);
    up.Build();
    CHECK(up.Sample(Patch(4.0f, 2.0f, 0.0f, -1.0f)).qRad > 1.0f);
    CHECK(up.Sample(Patch(-4.0f, 2.0f, 0.0f, 1.0f)).qRad == 0.0f);
}

TEST_CASE("Plumes rise and bend, embers land downwind", "[firespread][heat]")
{
    HeatSource bush;
    bush.id = 7;
    bush.kind = HeatSourceKind::Column;
    bush.widthM = 1.0f;
    bush.hrrKw = 1000.0f;
    bush.flameM = HeskestadFlameHeight(1000.0f, 1.0f);
    bush.emissiveKwM2 = 80.0f;
    HeatField f;
    f.Begin(1, 1, 0.0f, 0.0f);
    f.Add(bush);
    f.Build();
    const HeatSample low = f.Sample(Patch(0.0f, 4.0f, 0.0f));
    const HeatSample high = f.Sample(Patch(0.0f, 8.0f, 0.0f));
    CHECK(low.gasTempK > high.gasTempK);
    CHECK(high.gasTempK > 330.0f);
    CHECK(low.qConv > 0.0f);
    CHECK(f.Sample(Patch(5.0f, 8.0f, 0.0f)).gasTempK < high.gasTempK);
    // Wind bends it downwind.
    f.Begin(2, 1, 4.0f, 0.0f);
    f.Add(bush);
    f.Build();
    CHECK(f.Sample(Patch(4.0f, 8.0f, 0.0f)).gasTempK > f.Sample(Patch(-4.0f, 8.0f, 0.0f)).gasTempK);

    // Embers: none upwind, and the downwind field integrates to the rate.
    HeatSource emb = bush;
    emb.emberRate = 10.0f;
    emb.emberMedianM = 15.0f;
    emb.emberSigmaLn = 0.7f;
    emb.emberCapM = 75.0f;
    f.Begin(3, 1, 6.0f, 0.0f);
    f.Add(emb);
    f.Build();
    CHECK(f.Sample(Patch(-15.0f, 50.0f, 0.0f)).emberFluxM2s == 0.0f);
    CHECK(f.Sample(Patch(15.0f, 50.0f, 0.0f)).emberFluxM2s > f.Sample(Patch(15.0f, 50.0f, 8.0f)).emberFluxM2s);
    double sum = 0.0;
    for (int i = 0; i < 160; ++i)
        for (int j = -40; j <= 40; ++j)
            sum += f.Sample(Patch(0.25f + 0.5f * static_cast<float>(i), 50.0f, 0.5f * static_cast<float>(j)))
                       .emberFluxM2s *
                   0.25;
    CHECK(sum == Catch::Approx(10.0).epsilon(0.05));
    // Routing a landing to the receiver under it.
    f.ClearFootprints();
    f.AddFootprint(11, 10.0f, 0.0f, 3.0f, 1.0f);
    f.AddFootprint(12, 20.0f, 0.0f, 2.0f, 2.0f, 0.0f, 1.0f);
    CHECK(f.RouteEmber(12.5f, 0.5f) == 11u);
    CHECK(f.RouteEmber(10.0f, 1.5f) == 0u);
    CHECK(f.RouteEmber(20.5f, 1.9f) == 12u);
}

TEST_CASE("The heat field is deterministic and cheap", "[firespread][heat]")
{
    // The same sources published in another order give the same samples, bit for bit.
    std::vector<HeatSource> src;
    for (int i = 0; i < 400; ++i)
    {
        HeatSource s = GrassPanel(1000u + static_cast<std::uint32_t>(i * 7919 % 400), 8.0f * static_cast<float>(i % 20),
                                  8.0f * static_cast<float>(i / 20));
        s.hrrKw = (i % 5 == 0) ? 500.0f : 0.0f;
        src.push_back(s);
    }
    HeatField a, b;
    a.Begin(5, 42, 3.0f, 1.0f);
    b.Begin(5, 42, 3.0f, 1.0f);
    for (const HeatSource& s : src)
        a.Add(s);
    for (auto it = src.rbegin(); it != src.rend(); ++it)
        b.Add(*it);
    a.Build();
    b.Build();
    for (int k = 0; k < 50; ++k)
    {
        const HeatReceiver r = Patch(3.1f * static_cast<float>(k), 0.4f, 2.7f * static_cast<float>(k), -1.0f);
        const HeatSample sa = a.Sample(r), sb = b.Sample(r);
        CHECK(sa.qRad == sb.qRad);
        CHECK(sa.qContact == sb.qContact);
        CHECK(sa.top3[0] == sb.top3[0]);
    }
    CHECK(a.Draw01(77, 1) == b.Draw01(77, 1));
    CHECK(HeatHash01(1, 2, 3) == HeatHash01(1, 2, 3));
    CHECK(HeatHash01(1, 2, 3) != HeatHash01(1, 3, 3));

    // Cost: 5000 front panels, then receivers (the design's 0.1 to 0.2 ms a
    // frame assumes about 30 sources a sample at about 40 to 70 ns a pair).
    HeatField c;
    c.Begin(1, 1, 4.0f, 1.0f);
    for (int i = 0; i < 5000; ++i)
        c.Add(GrassPanel(10u + static_cast<std::uint32_t>(i), 8.0f * static_cast<float>(i % 100),
                         8.0f * static_cast<float>(i / 100)));
    const auto t0 = std::chrono::steady_clock::now();
    c.Build();
    const auto t1 = std::chrono::steady_clock::now();
    double acc = 0.0;
    for (int i = 0; i < 300; ++i)
        acc +=
            c.Sample(Patch(20.0f * static_cast<float>(i % 40) + 3.0f, 0.3f, 16.0f * static_cast<float>(i / 40) + 3.0f))
                .qRad;
    const auto t2 = std::chrono::steady_clock::now();
    const double buildMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double sampleMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
    UNSCOPED_INFO("heat field: build 5000 sources " << buildMs << " ms, 300 dense samples " << sampleMs << " ms");
    CHECK(acc > 0.0);
    CHECK(buildMs < 50.0); // generous: a debug or loaded machine
    CHECK(sampleMs < 200.0);
    CHECK(c.TileCount() > 1u);
}

TEST_CASE("Overlapping flames do not add radiation past their black body (cap)", "[firespread][heat]")
{
    const float black = RadiantBlackKwM2(60.0f);
    CHECK(black == Catch::Approx(kStefanBoltzmannKw * std::pow(kRadiantFlameK, 4.0f)).epsilon(1e-4));
    CHECK(black == Catch::Approx(83.0f).margin(0.1f));
    CHECK(RadiantBlackKwM2(120.0f) == 120.0f); // a hotter source: its own E

    // The two-flux rule: one alone is itself, order-free, never past the black body.
    CHECK(CombineRadiation(0.0f, 30.0f, black) == Catch::Approx(30.0f));
    CHECK(CombineRadiation(30.0f, 40.0f, black) == Catch::Approx(CombineRadiation(40.0f, 30.0f, black)));
    CHECK(CombineRadiation(CombineRadiation(30.0f, 40.0f, black), 50.0f, black) ==
          Catch::Approx(CombineRadiation(30.0f, CombineRadiation(40.0f, 50.0f, black), black)).margin(1e-3));
    float acc = 0.0f;
    for (int i = 0; i < 20; ++i)
        acc = CombineRadiation(acc, 60.0f, black);
    CHECK(acc <= black + 1e-3f);
    CHECK(acc > 0.99f * black);
    CHECK(CombineRadiation(2.0f, 3.0f, black) == Catch::Approx(5.0f).epsilon(0.02)); // small: about the plain sum

    // A lone source: the cap leaves it as it was.
    HeatField::Params plainP;
    plainP.radiantOverlap = false;
    {
        HeatField f, plain(plainP);
        for (HeatField* h : {&f, &plain})
        {
            h->Begin(1, 1, 0.0f, 0.0f);
            h->Add(GrassPanel(1, 0.0f, 0.0f));
            h->Build();
        }
        const HeatReceiver r = Patch(3.0f, 0.3f, 0.0f, -1.0f);
        CHECK(f.Sample(r).qRad == Catch::Approx(plain.Sample(r).qRad).epsilon(1e-5));
        CHECK(f.Sample(r).qRad > 5.0f);
    }

    // A jeep among flaring bushes (p16's 124 kW/m2 case): six shrubs ring an
    // omni patch at 1.2 m, each seen at a view factor near 0.4.
    HeatField f, plain(plainP);
    for (HeatField* h : {&f, &plain})
    {
        h->Begin(1, 1, 0.0f, 0.0f);
        for (int k = 0; k < 6; ++k)
        {
            HeatSource s;
            s.id = 10u + static_cast<std::uint32_t>(k);
            s.kind = HeatSourceKind::Column;
            const float ang = static_cast<float>(k) * kPi / 3.0f;
            s.x = 2.2f * std::cos(ang);
            s.z = 2.2f * std::sin(ang);
            s.widthM = 1.6f;
            s.depthM = 1.6f;
            s.flameM = 2.5f;
            s.emissiveKwM2 = 80.0f;
            s.hrrKw = 500.0f;
            h->Add(s);
        }
        // and two grass panels behind the first bush, in its line of sight
        h->Add(GrassPanel(30, 5.0f, 0.0f));
        h->Add(GrassPanel(31, 9.0f, 0.0f));
        h->Build();
    }
    const HeatReceiver r = Patch(0.0f, 0.8f, 0.0f);
    const float capped = f.Sample(r).qRad, summed = plain.Sample(r).qRad;
    UNSCOPED_INFO("ringed patch: summed " << summed << " kW/m2, capped " << capped);
    CHECK(summed > 100.0f);
    CHECK(capped <= black + 1e-3f);
    CHECK(capped > 40.0f);
    CHECK(capped < summed);

    // Flames side by side (different sectors, small view factors): they add,
    // within the random overlap's small loss.
    HeatField g, gPlain(plainP);
    for (HeatField* h : {&g, &gPlain})
    {
        h->Begin(1, 1, 0.0f, 0.0f);
        HeatSource a = GrassPanel(40, 0.0f, 12.0f), b = GrassPanel(41, 0.0f, -12.0f);
        a.faceX = b.faceX = 0.0f;
        a.faceZ = -1.0f;
        b.faceZ = 1.0f;
        h->Add(a);
        h->Add(b);
        h->Build();
    }
    const HeatReceiver omni = Patch(0.0f, 0.3f, 0.0f);
    CHECK(g.Sample(omni).qRad == Catch::Approx(gPlain.Sample(omni).qRad).epsilon(1e-4));
}
