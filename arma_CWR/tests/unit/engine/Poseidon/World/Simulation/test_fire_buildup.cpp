#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <algorithm>
#include <cmath>

// FIRE-SPREAD p6b (N2, HEAT-FIELD-DESIGN.md 6): a point start on a typical
// day. Fuel model 1 at 6%, a 4.5 m/s 10 m wind, the game's build-up
// (1 - exp(-0.33 t / min)). The fire science consult (2026-11-23): on this
// day a realistic point fire runs 4 to 10 m downwind in its first minute and
// 2 to 4 m wide ("a one-cell fire for the first minute or two is
// realistic"); the 6 to 20 m at 1 min target was the worst day's (4%, 11
// m/s, test_fire_spread.cpp). The build-up stays: McAlpine and Wakimoto
// (1991, Forest Science 37:1314) underlie the FBP System's open-fuel 0.115 a
// minute, and Cheney and Gould's (1995, IJWF 5:237) head-width law slows a
// narrow head further, so neither makes a young fire faster; 0.33 is already
// three times FBP's. What a larger early fire needs is a faster grass
// equilibrium rate (Rothermel's fuel model 1 here: about 17 m/min; Cheney,
// Gould and Catchpole 1998's pasture: 57 to 68 m/min), the owner's call.

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
struct Teardrop
{
    float head = 0.0f, back = 0.0f, wide = 0.0f;
};
// The drawn burn (the sub-cell front, FireGrid::DrawnAgeAt) on a 0.5 m raster.
Teardrop DrawnOf(const FireGrid& g, float x0, float z0)
{
    float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
    for (float z = z0 - 60.0f; z <= z0 + 300.0f; z += 0.5f)
        for (float x = x0 - 80.0f; x <= x0 + 80.0f; x += 0.5f)
            if (g.DrawnAgeAt(x, z) >= 0.0f)
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minZ = std::min(minZ, z);
                maxZ = std::max(maxZ, z);
            }
    if (maxX < minX)
        return {};
    return {maxZ - z0, z0 - minZ, maxX - minX};
}
} // namespace

TEST_CASE("a typical-day point start is a small teardrop at 1 min growing into a head (N2, p6b)", "[firespread]")
{
    for (bool heat : {false, true})
    {
        Params p;
        p.moisture.m1h = 0.06f;
        p.moisture.m10h = 0.07f;
        p.moisture.m100h = 0.08f;
        p.moisture.mLive = 1.0f;
        p.moisture.mxGrass = 0.15f; // (Scott and Burgan, FuelMoisture.hpp kGrassExtinction)
        p.spotting = false;
        p.windWanderDeg = 0.0f;
        p.fuelNoise = 0.0f;
        p.heat = heat;
        FireGrid g(
            p,
            [](float, float)
            {
                Fuel f;
                f.model = 1;
                return f;
            },
            [](float, float) { return 0.0f; });
        REQUIRE(g.Ignite(4.0f, 4.0f));
        Teardrop t[3];
        const int at[3] = {60, 180, 600};
        for (int k = 1, m = 0; k <= 4 * 600; ++k)
        {
            g.Tick(0.25f, 0.0f, 4.5f);
            if (m < 3 && k == 4 * at[m])
                t[m++] = DrawnOf(g, 4.0f, 4.0f);
        }
        INFO("heat " << heat << ": 1 min " << t[0].head << " + " << t[0].back << " x " << t[0].wide << ", 3 min "
                     << t[1].head << " + " << t[1].back << " x " << t[1].wide << ", 10 min " << t[2].head << " + "
                     << t[2].back << " x " << t[2].wide);
        // 1 min: 3 to 10 m long, 2 to 5 m wide, a teardrop (no needle). With
        // heat on the seed draws its own fire (faults fix05: its run, not the
        // centre's arrival run back at the centre's share, which drew a young
        // fire about twice its size): 2.5 m by 1.5, the model's own.
        CHECK(t[0].head + t[0].back >= (heat ? 2.0f : 3.0f));
        CHECK(t[0].head + t[0].back <= 10.0f);
        CHECK(t[0].wide >= (heat ? 1.0f : 2.0f));
        CHECK(t[0].wide <= 5.0f);
        CHECK(t[0].wide >= 0.4f * (t[0].head + t[0].back));
        // 3 min: a head (the build-up at 63%)
        CHECK(t[1].head >= 12.0f);
        CHECK(t[1].head <= 40.0f);
        CHECK(t[1].wide >= 6.0f);
        // 10 min: near its equilibrium rate, length to breadth toward 4
        CHECK(t[2].head >= 90.0f);
        CHECK(t[2].head <= 170.0f);
        CHECK(t[2].wide >= 20.0f);
        CHECK(t[2].head > 2.0f * t[2].wide);
    }
}

namespace
{
// The drawn burn along a wind (unit, world): its reach downwind and upwind of
// the ignition and its width across the wind, on a 0.5 m raster.
Teardrop DrawnAlong(const FireGrid& g, float x0, float z0, float ux, float uz)
{
    float head = 0.0f, back = 0.0f, lo = 1e9f, hi = -1e9f;
    bool any = false;
    for (float z = z0 - 60.0f; z <= z0 + 200.0f; z += 0.5f)
        for (float x = x0 - 200.0f; x <= x0 + 60.0f; x += 0.5f)
            if (g.DrawnAgeAt(x, z) >= 0.0f)
            {
                const float a = (x - x0) * ux + (z - z0) * uz, c = (x - x0) * uz - (z - z0) * ux;
                head = std::max(head, a);
                back = std::max(back, -a);
                lo = std::min(lo, c);
                hi = std::max(hi, c);
                any = true;
            }
    return any ? Teardrop{head, back, hi - lo} : Teardrop{};
}
// The caught cells' farthest centre downwind of the ignition (m).
float CaughtHead(const FireGrid& g, float x0, float z0, float ux, float uz)
{
    float best = 0.0f;
    const float cm = g.GetParams().cellM;
    for (std::int32_t j = static_cast<std::int32_t>(std::floor((z0 - 60.0f) / cm));
         j <= static_cast<std::int32_t>(std::floor((z0 + 200.0f) / cm)); ++j)
        for (std::int32_t i = static_cast<std::int32_t>(std::floor((x0 - 200.0f) / cm));
             i <= static_cast<std::int32_t>(std::floor((x0 + 60.0f) / cm)); ++i)
            if (const Cell* c = g.CellAtIndex(i, j))
                if (c->state == CellState::Burning || c->state == CellState::Burnt)
                    best = std::max(best, ((static_cast<float>(i) + 0.5f) * cm - x0) * ux +
                                              ((static_cast<float>(j) + 0.5f) * cm - z0) * uz);
    return best;
}
} // namespace

// FIRE-SPREAD faults (fix05, the final review video's point start): with the
// heat switch on, the drawn burn of a point start is its own fire's, never a
// patch run out ahead of it that then stands still. On a cell's edge (the
// video's 4808, 9980: the cell beside it caught at once) the seed's drawn run
// was matched to that cell's centre arrival, made with the young fire's round
// ellipse: 11.5 m drawn at 30 s while the front was under a metre, then no
// growth for a minute and a half. The video's day: fuel model 1 at 6.8 and
// 7.5% (point2's own moisture, point's pinned), Scott and Burgan's 15%
// extinction, a 4.5 m/s 10 m wind toward 330 wandering 15 degrees, fuel
// noise on, flat ground. (The video's two sites lie on a 23 to 28 degree
// slope facing the wind: there Rothermel's wind and slope nearly cancel, 0.11
// m/s against 0.29 on the flat, which no drawing changes.) Its sizes are
// the model's: about 2.5 m downwind at 1 min (the build-up's 28%; p6b's
// consult asks 4 to 10 m, which needs a faster grass rate, the owner's call),
// a head at 3 min, near equilibrium at 10.
TEST_CASE("a typical-day point start under the final video's conditions grows steadily (faults fix05)",
          "[firespread][physics6]")
{
    const float wx = -2.25f, wz = 3.897f;
    const float wl = std::sqrt(wx * wx + wz * wz), ux = wx / wl, uz = wz / wl;
    struct Start
    {
        float x, z, m1h;
        const char* what;
    };
    const Start starts[] = {{4812.0f, 9980.0f, 0.068f, "a cell's centre"},
                            {4808.0f, 9980.0f, 0.068f, "a cell's edge (point2)"},
                            {4808.0f, 9984.0f, 0.075f, "a cell's corner, m1h pinned (point)"},
                            {4809.3f, 9981.1f, 0.068f, "off the centre"}};
    for (const Start& s : starts)
    {
        Params p;
        p.moisture.m1h = s.m1h;
        p.moisture.m10h = 0.097f;
        p.moisture.m100h = 0.12f;
        p.moisture.mLive = 1.0f;
        p.moisture.mxGrass = 0.15f;
        p.windWanderDeg = 15.0f;
        p.fuelNoise = 1.0f;
        p.heat = true;
        FireGrid g(
            p,
            [](float, float)
            {
                Fuel f;
                f.model = 1;
                return f;
            },
            [](float, float) { return 0.0f; });
        REQUIRE(g.Ignite(s.x, s.z));
        Teardrop at1, at3, at10;
        float prevLen = 0.0f, worstDrop = 0.0f, worstLead = 0.0f, at30 = 0.0f;
        int stalls = 0;
        for (int k = 1; k <= 4 * 600; ++k)
        {
            g.Tick(0.25f, wx, wz);
            if (k % 40 == 0 && k <= 4 * 240)
            {
                // every 10 s for 4 min: the drawn length does not fall back
                // (past the seed's own 16 m the grid's field hands an
                // offered cell's drawn arrival over to its caught one, up to
                // 2.5 m back), it grows each 30 s for 3 min, and its head
                // runs no more than a cell past the caught cells' (the fire
                // it draws)
                const Teardrop t = DrawnAlong(g, s.x, s.z, ux, uz);
                const float len = t.head + t.back;
                worstDrop = std::max(worstDrop, prevLen - len);
                worstLead = std::max(worstLead, t.head - CaughtHead(g, s.x, s.z, ux, uz));
                if (k == 120)
                    at30 = t.head;
                if (k % 120 == 0 && k >= 240 && k <= 4 * 180 && len <= prevLen + 0.01f)
                    stalls++;
                prevLen = len;
            }
            if (k == 4 * 60)
                at1 = DrawnAlong(g, s.x, s.z, ux, uz);
            else if (k == 4 * 180)
                at3 = DrawnAlong(g, s.x, s.z, ux, uz);
            else if (k == 4 * 600)
                at10 = DrawnAlong(g, s.x, s.z, ux, uz);
        }
        INFO(s.what << ": 30 s head " << at30 << "; 1 min " << at1.head << " + " << at1.back << " x " << at1.wide
                    << ", 3 min " << at3.head << " + " << at3.back << " x " << at3.wide << ", 10 min " << at10.head
                    << " + " << at10.back << " x " << at10.wide << "; drop " << worstDrop << ", lead " << worstLead
                    << ", stalls " << stalls);
        // no patch run out at once (the fault: 11.5 m at 30 s on the edge)
        CHECK(at30 <= 2.0f);
        CHECK(worstDrop <= 3.0f);
        CHECK(stalls == 0);
        CHECK(worstLead <= 8.0f);
        // 1 min: a small teardrop, a couple of metres downwind
        CHECK(at1.head >= 1.5f);
        CHECK(at1.head + at1.back <= 6.0f);
        CHECK(at1.wide >= 0.8f);
        CHECK(at1.wide <= 4.0f);
        // 3 min: a head (the build-up at 63%)
        CHECK(at3.head >= 12.0f);
        CHECK(at3.head <= 30.0f);
        CHECK(at3.wide >= 5.0f);
        // 10 min: near its equilibrium rate, longer than wide (the 15
        // degree wander broadens it: length to breadth about 1.4)
        CHECK(at10.head >= 80.0f);
        CHECK(at10.head <= 170.0f);
        CHECK(at10.head + at10.back > 1.2f * at10.wide);
    }
}

TEST_CASE("crown round: a line or area starts part grown by its width (Cheney and Gould's head-width law)",
          "[firespread][crown]")
{
    // exp(-18 / W) up to 50 m (the consult's table: 8 m 10%, 16 m 32%, 30 m
    // 55%, 50 m 69%), then straight to the full rate at kMatureLineM.
    CHECK(LineStartShare(8.0f) == Approx(0.105f).margin(0.01f));
    CHECK(LineStartShare(16.0f) == Approx(0.325f).margin(0.01f));
    CHECK(LineStartShare(30.0f) == Approx(0.549f).margin(0.01f));
    CHECK(LineStartShare(50.0f) == Approx(0.70f).margin(0.01f));
    CHECK(LineStartShare(75.0f) == Approx(0.85f).margin(0.01f));
    CHECK(LineStartShare(kMatureLineM) == Approx(1.0f));
    CHECK(LineStartShare(220.0f) == Approx(1.0f));
    CHECK(LineStartShare(0.0f) == Approx(0.0f));
    float last = 0.0f;
    for (float w = 1.0f; w <= 120.0f; w += 1.0f)
    {
        CHECK(LineStartShare(w) >= last);
        last = LineStartShare(w);
    }
    // Its start age: the build-up's inverse.
    for (float w : {8.0f, 30.0f, 50.0f, 90.0f})
        CHECK(BuildUp(LineStartAge(w, kBuildUpPerMin), kBuildUpPerMin) == Approx(LineStartShare(w)).epsilon(1e-3));
    CHECK(LineStartAge(120.0f, kBuildUpPerMin) == Approx(kMatureAgeSec));

    // In grass on a typical day, a 50 m line's head with the switch runs
    // farther in its first minute than the young line without it, and less
    // far than a 100 m line.
    auto headAfter = [](bool crown, float len)
    {
        Params p;
        p.moisture.m1h = 0.06f;
        p.moisture.m10h = 0.07f;
        p.moisture.m100h = 0.08f;
        p.moisture.mLive = 1.0f;
        p.spotting = false;
        p.windWanderDeg = 0.0f;
        p.fuelNoise = 0.0f;
        p.crown = crown;
        FireGrid g(
            p,
            [](float, float)
            {
                Fuel f;
                f.model = 1;
                return f;
            },
            [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(4.0f - 0.5f * len, 4.0f, 4.0f + 0.5f * len, 4.0f) > 0);
        for (int k = 0; k < 4 * 60; ++k)
            g.Tick(0.25f, 0.0f, 4.5f);
        float head = 0.0f;
        for (float z = 4.0f; z < 300.0f; z += 0.25f)
            if (g.DrawnAgeAt(4.0f, z) >= 0.0f)
                head = z - 4.0f;
        return head;
    };
    const float young = headAfter(false, 50.0f), part = headAfter(true, 50.0f), full = headAfter(true, 100.0f);
    INFO("50 m off " << young << " on " << part << "; 100 m on " << full);
    CHECK(part > young + 4.0f);
    CHECK(part < full);
}
