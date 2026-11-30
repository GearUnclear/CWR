#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>

// FIRE-SPREAD physics step 7 (HEAT-FIELD-DESIGN.md 2.2 and 5 S3), behind
// Params::heat: a cell's fuel cover is a continuous share; a front crosses
// into a patchy cell only when its flames bridge the mean gap between the
// patches, and a diagonal offer past two bare side cells (the corner leak
// through a one-cell bare line) only when its flames reach across the line.
// Off, the cover is not read.

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
Moisture DryCover()
{
    Moisture m;
    m.m1h = 0.06f;
    m.m10h = 0.07f;
    m.m100h = 0.08f;
    m.mLive = 1.0f;
    return m;
}
std::unique_ptr<FireGrid> CoverGrid(bool heat, const FireGrid::FuelQuery& fuel)
{
    Params p;
    p.moisture = DryCover();
    p.spotting = false;
    p.windWanderDeg = 0.0f;
    p.fuelNoise = 0.0f;
    p.heat = heat;
    return std::make_unique<FireGrid>(p, fuel, [](float, float) { return 0.0f; });
}
// Cells caught (burning or burnt) for which keep(i, j) holds, over the grid's bounds.
int Caught(const FireGrid& g, const std::function<bool(std::int32_t, std::int32_t)>& keep)
{
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    if (!g.Bounds(x0, z0, x1, z1))
        return 0;
    const float cm = g.GetParams().cellM;
    int n = 0;
    for (std::int32_t j = static_cast<std::int32_t>(std::floor(z0 / cm)) - 1;
         j <= static_cast<std::int32_t>(std::floor(z1 / cm)) + 1; ++j)
        for (std::int32_t i = static_cast<std::int32_t>(std::floor(x0 / cm)) - 1;
             i <= static_cast<std::int32_t>(std::floor(x1 / cm)) + 1; ++i)
            if (const Cell* c = g.CellAtIndex(i, j))
                if ((c->state == CellState::Burning || c->state == CellState::Burnt) && keep(i, j))
                    n++;
    return n;
}
void Run(FireGrid& g, float seconds, float wx, float wz)
{
    for (int k = 0; k < static_cast<int>(seconds * 4.0f); ++k)
        g.Tick(0.25f, wx, wz);
}
// Grass everywhere; a band of cover `band` over 8 <= x < 24 (cells i 1 and 2).
FireGrid::FuelQuery BandFuel(float band)
{
    return [band](float x, float)
    {
        Fuel f;
        f.model = 1;
        if (x >= 8.0f && x < 24.0f)
            f.cover = band;
        return f;
    };
}
} // namespace

TEST_CASE("the bridging gap: none in continuous fuel, l_p (1 / sqrt(c) - 1) in patchy, no crossing under 30%",
          "[firespread][physics1c]")
{
    CHECK(BridgeGapM(1.0f) == Approx(0.0f).margin(1e-6));
    CHECK(BridgeGapM(0.5f) == Approx(1.5f * (1.0f / std::sqrt(0.5f) - 1.0f)));
    CHECK(BridgeGapM(0.3f) == Approx(1.239f).epsilon(0.01));
    // Continuous above kCoverFull, the gap between kCoverMin and it, none under kCoverMin.
    CHECK(CrossingGapM(0.7f, false, true, 8.0f) == 0.0f);
    CHECK(CrossingGapM(0.45f, false, true, 8.0f) == Approx(BridgeGapM(0.45f)));
    CHECK(CrossingGapM(0.25f, false, true, 8.0f) == kNoCrossingM);
    // A corner past two bare side cells: a one-cell bare line's mean width along the diagonal.
    CHECK(CrossingGapM(1.0f, true, true, 8.0f) == 0.0f);
    CHECK(CrossingGapM(1.0f, true, false, 8.0f) == Approx(8.0f / std::sqrt(2.0f)));
    CHECK(CrossingGapM(0.45f, true, false, 8.0f) == Approx(8.0f / std::sqrt(2.0f)));
}

TEST_CASE("heat on: a patchy band stops a calm front but not a wind-driven head; heat off ignores the cover",
          "[firespread][physics1c]")
{
    // A line along z at x = 4 (cell i 0); the band (cover 0.45: a gap of
    // 0.74 m between patches) over cells i 1 and 2; full grass from x = 24.
    auto beyond = [](std::int32_t i, std::int32_t) { return i >= 3; };
    auto band = [](std::int32_t i, std::int32_t) { return i == 1 || i == 2; };

    // Calm: the no-wind flame (about 0.3 m, upright: it reaches 0.4 L) does not bridge 0.74 m.
    auto calm = CoverGrid(true, BandFuel(0.45f));
    REQUIRE(calm->IgniteLine(4.0f, -40.0f, 4.0f, 40.0f) > 0);
    Run(*calm, 1500.0f, 0.0f, 0.0f);
    CHECK(Caught(*calm, band) == 0);
    CHECK(Caught(*calm, beyond) == 0);
    CHECK(calm->GetStats().bridgeFails > 0);
    CHECK(calm->GetStats().cornerFails == 0);

    // The same with the switch off: the cover is not read, the front crosses.
    auto off = CoverGrid(false, BandFuel(0.45f));
    REQUIRE(off->IgniteLine(4.0f, -40.0f, 4.0f, 40.0f) > 0);
    Run(*off, 1500.0f, 0.0f, 0.0f);
    CHECK(Caught(*off, beyond) > 0);
    CHECK(off->GetStats().bridgeFails == 0);

    // A head in an 8 m/s wind across the band: its leaning flame bridges the gap.
    auto head = CoverGrid(true, BandFuel(0.45f));
    REQUIRE(head->IgniteLine(4.0f, -40.0f, 4.0f, 40.0f) > 0);
    Run(*head, 300.0f, 8.0f, 0.0f);
    CHECK(Caught(*head, band) > 0);
    CHECK(Caught(*head, beyond) > 0);

    // A band under kCoverMin is bare: not even the head crosses it.
    auto sparse = CoverGrid(true, BandFuel(0.25f));
    REQUIRE(sparse->IgniteLine(4.0f, -40.0f, 4.0f, 40.0f) > 0);
    Run(*sparse, 300.0f, 8.0f, 0.0f);
    CHECK(Caught(*sparse, band) == 0);
    CHECK(Caught(*sparse, beyond) == 0);
}

TEST_CASE("heat on: no corner leak through a one-cell bare diagonal line; off, the fire leaks through it",
          "[firespread][physics1c]")
{
    // Bare cells along i == j; grass on both sides. A point fire on the i > j
    // side, the wind blowing it square onto the line (toward -x, +z).
    auto fuel = [](float x, float z)
    {
        Fuel f;
        const std::int32_t i = static_cast<std::int32_t>(std::floor(x / 8.0f)),
                           j = static_cast<std::int32_t>(std::floor(z / 8.0f));
        f.model = i == j ? 0 : 1;
        return f;
    };
    auto farSide = [](std::int32_t i, std::int32_t j) { return i < j; };
    const float w = 3.0f / std::sqrt(2.0f);

    auto off = CoverGrid(false, fuel);
    REQUIRE(off->Ignite(36.0f, 12.0f)); // cell (4, 1)
    Run(*off, 900.0f, -w, w);
    CHECK(Caught(*off, farSide) > 0); // the leak

    auto on = CoverGrid(true, fuel);
    REQUIRE(on->Ignite(36.0f, 12.0f));
    Run(*on, 900.0f, -w, w);
    CHECK(Caught(*on, [](std::int32_t i, std::int32_t j) { return i > j; }) > 3); // it burns on its own side
    CHECK(Caught(*on, farSide) == 0);
    CHECK(on->GetStats().cornerFails > 0);
}

TEST_CASE("heat on: a corner past one burnable side cell keeps its offer (only the one-cell line is a gap)",
          "[firespread][physics1c]")
{
    // A single bare cell (2, 2) in grass: the fire runs round it, every
    // corner offer has a burnable side cell, nothing is refused.
    auto fuel = [](float x, float z)
    {
        Fuel f;
        f.model = (std::floor(x / 8.0f) == 2.0f && std::floor(z / 8.0f) == 2.0f) ? 0 : 1;
        return f;
    };
    auto on = CoverGrid(true, fuel);
    REQUIRE(on->Ignite(4.0f, 4.0f));
    Run(*on, 400.0f, 4.0f, 4.0f);
    CHECK(Caught(*on, [](std::int32_t i, std::int32_t j) { return i >= 3 && j >= 3; }) > 0);
    CHECK(on->GetStats().cornerFails == 0);
    CHECK(on->GetStats().bridgeFails == 0);
}

TEST_CASE("heat on in continuous fuel spreads alike at any cover; a cell's intensity scales with its cover",
          "[firespread][physics1c]")
{
    auto full = [](float, float)
    {
        Fuel f;
        f.model = 1;
        return f;
    };
    auto patchy = [](float, float)
    {
        Fuel f;
        f.model = 1;
        f.cover = 0.7f; // continuous (over kCoverFull): no gap test
        return f;
    };
    auto off = CoverGrid(false, full);
    auto on = CoverGrid(true, full);
    auto on7 = CoverGrid(true, patchy);
    for (FireGrid* g : {off.get(), on.get(), on7.get()})
    {
        REQUIRE(g->Ignite(4.0f, 4.0f));
        Run(*g, 480.0f, 5.0f, 1.5f);
    }
    REQUIRE(off->GetStats().ignitions > 10);
    // (physics step 6: the loss term and the backing floor make heat on spread
    // otherwise than off, so the continuous cell's run is the reference)
    REQUIRE(on->GetStats().ignitions > 10);
    CHECK(on7->GetStats().ignitions == on->GetStats().ignitions);
    CHECK(on->GetStats().bridgeFails == 0);
    CHECK(on7->GetStats().bridgeFails == 0);
    // The same cells caught at the same moments, the patchy ones at 0.7 of the intensity.
    int compared = 0;
    for (std::int32_t j = -4; j <= 12; ++j)
        for (std::int32_t i = -4; i <= 24; ++i)
        {
            const Cell* a = on->CellAtIndex(i, j);
            const Cell* c = on7->CellAtIndex(i, j);
            if (!a || a->state == CellState::Unknown || a->state == CellState::Unburnt)
                continue;
            REQUIRE(c);
            CHECK(c->state == a->state);
            CHECK(c->igniteTime == a->igniteTime);
            CHECK(c->intensityKwM == Approx(0.7f * a->intensityKwM).epsilon(1e-4));
            compared++;
        }
    CHECK(compared > 10);
}
