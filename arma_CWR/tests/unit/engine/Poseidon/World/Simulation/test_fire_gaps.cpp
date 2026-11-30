#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

// FIRE-SPREAD physics step 8 (HEAT-FIELD-DESIGN.md 5 S6, N8 and N9), behind
// Params::heat: a road's bare surface or a wall is no step. The far edge's
// fine fuel takes the near side's flames' heat on a thin-fuel ledger and
// lights 1 to 3 s after the flames reach the near edge, only where they
// reach across; else the gap is crossed by embers only, at the design's
// rates by fireline intensity (none from a flank). A wall blocks all flux
// below its top: ground fuel behind it is reached by embers alone.

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
Moisture GapMoisture(float m1h)
{
    Moisture m;
    m.m1h = m1h;
    m.m10h = m1h + 0.01f;
    m.m100h = m1h + 0.02f;
    m.mLive = 0.9f;
    return m;
}
Params GapParams(float m1h, bool heat, std::uint32_t seed = 0x5eed1234u)
{
    Params p;
    p.moisture = GapMoisture(m1h);
    p.windWanderDeg = 0.0f;
    p.fuelNoise = 0.0f;
    p.buildUpPerMin = 0.0f;
    p.heat = heat;
    p.seed = seed;
    return p;
}
// Grass with an east-west road along z = zRoad, its bare running surface bareM wide.
FireGrid::FuelQuery RoadFuel(float zRoad, float bareM)
{
    return [zRoad, bareM](float, float z)
    {
        Fuel f;
        f.model = 1;
        if (std::fabs(z - zRoad) < 14.0f)
        {
            f.roadOffX = 0.0f;
            f.roadOffZ = zRoad - z;
            f.roadDirX = 1.0f;
            f.roadDirZ = 0.0f;
            f.roadHalfM = 0.5f * bareM;
            if (std::fabs(z - zRoad) < 0.5f * bareM)
                f.model = 0;
        }
        return f;
    };
}
// Grass with an east-west wall along z = zWall (its footprint 0.6 m thick)
// topM high, from x = -1000 to 1000: every cell whose square it crosses.
FireGrid::FuelQuery WallFuel(float zWall, float topM)
{
    return [zWall, topM](float, float z)
    {
        Fuel f;
        f.model = 1;
        if (std::fabs(z - zWall) <= 4.0f + 0.3f)
        {
            WallPiece w;
            w.x0 = -1000.0f;
            w.z0 = zWall;
            w.x1 = 1000.0f;
            w.z1 = zWall;
            w.topM = topM;
            w.halfThickM = 0.3f;
            f.walls.push_back(w);
        }
        return f;
    };
}
void Run(FireGrid& g, float seconds, float wx, float wz)
{
    for (int k = 0; k < static_cast<int>(seconds * 4.0f); ++k)
        g.Tick(0.25f, wx, wz);
}
// Cells caught north of z (their centres) over x in [x0, x1].
int CaughtNorth(const FireGrid& g, float z, float x0, float x1)
{
    int n = 0;
    for (float x = x0; x <= x1; x += 8.0f)
        for (float zz = z; zz < z + 60.0f; zz += 8.0f)
        {
            const CellState s = g.StateAt(x, zz);
            n += s == CellState::Burning || s == CellState::Burnt ? 1 : 0;
        }
    return n;
}
} // namespace

TEST_CASE("gap flux: contact within the leaning flame's reach, radiation beyond, none on a flank",
          "[firespread][physics8]")
{
    // A 2.6 m worst-day grass head leaning 55 degrees square onto the gap.
    GapFlame head;
    head.flameM = 2.6f;
    head.tiltRad = 55.0f * 3.14159265f / 180.0f;
    head.lean = 1.0f;
    head.depthM = 2.0f;
    head.widthM = 8.0f;
    head.emissiveKwM2 = 60.0f;
    const float body = 2.6f * std::sin(head.tiltRad), reach = body + 0.4f * 2.6f;
    CHECK(GapFluxAt(head, 0.5f * body, kGapRecvYM).qContact == Approx(kGapContactKwM2));
    const GapFlux mid = GapFluxAt(head, 0.5f * (body + reach), kGapRecvYM);
    CHECK(mid.qContact > kGapTipContactKwM2);
    CHECK(mid.qContact < kGapContactKwM2);
    CHECK(mid.pilot);
    // An 8 m road's far edge: past the reach, radiation only (the consult: 7
    // to 12 kW/m2 there), no pilot.
    const GapFlux far = GapFluxAt(head, 7.0f, kGapRecvYM);
    INFO("far edge radiation " << far.qRad);
    CHECK(far.qContact == 0.0f);
    CHECK_FALSE(far.pilot);
    CHECK(far.qRad > 2.0f);
    CHECK(far.qRad < 20.0f);
    // A flank's short flame leaning along the edge: 0.4 L across, no more.
    GapFlame flank = head;
    flank.flameM = 0.65f;
    flank.lean = 0.0f;
    flank.leanAlong = 1.0f;
    CHECK(GapFluxAt(flank, 0.2f, kGapRecvYM).qContact > 0.0f);
    CHECK(GapFluxAt(flank, 1.0f, kGapRecvYM).qContact == 0.0f);
    // The thin-fuel ledger in contact lights grass at 4% in 1 to 3 s.
    const LedgerLaw grass = FineFuelLaw(kGrassLoad1hKgM2, 0.04f, 4.4f);
    const float tContact = LedgerTimeAt(grass, kGapContactKwM2);
    CHECK(tContact > 1.0f);
    CHECK(tContact < 3.0f);
    CHECK(LedgerTimeAt(grass, far.qRad) < 0.0f); // radiation alone never lights it
}

TEST_CASE("a 2 m wall: no flux below its top; only a tall tilted head flame passes over it, a flank never",
          "[firespread][physics8]")
{
    GapFlame tall;
    tall.flameM = 8.0f;
    tall.tiltRad = 60.0f * 3.14159265f / 180.0f;
    tall.lean = 1.0f;
    tall.depthM = 3.0f;
    tall.widthM = 8.0f;
    tall.emissiveKwM2 = 80.0f;
    // The wall 0.5 m ahead of the flame's leading edge, 2 m high; receivers 4 m on.
    const GapFlux above = GapFluxAt(tall, 4.0f, 2.5f, 0.5f, 2.0f);
    const GapFlux below = GapFluxAt(tall, 4.0f, 1.0f, 0.5f, 2.0f);
    const GapFlux ground = GapFluxAt(tall, 4.0f, kGapRecvYM, 0.5f, 2.0f);
    INFO("above contact " << above.qContact << " rad " << above.qRad << ", ground contact " << ground.qContact);
    CHECK(above.qContact > 0.0f);
    CHECK(above.pilot);
    CHECK(above.qRad > 0.0f);
    // below the top: no radiation; the wall's lee face takes nothing
    CHECK(below.qContact + below.qRad == 0.0f);
    CHECK(ground.qRad == 0.0f);
    // the 4 m of it above the top lap over and lie down past the wall
    CHECK(ground.qContact > 0.0f);
    CHECK(ground.pilot);
    CHECK(GapFluxAt(tall, 8.0f, kGapRecvYM, 0.5f, 2.0f).qContact == 0.0f);
    // A flank's flame (short, upright, leaning along the wall) never clears it.
    GapFlame flank = tall;
    flank.flameM = 0.7f;
    flank.tiltRad = 0.3f;
    flank.lean = 0.0f;
    flank.leanAlong = 1.0f;
    CHECK(GapFluxAt(flank, 1.0f, 2.5f, 0.5f, 2.0f).qContact == 0.0f);
    CHECK(GapFluxAt(flank, 1.0f, kGapRecvYM, 0.5f, 2.0f).qContact == 0.0f);
    // A 3 m grass head (its tip 1.7 m up) does not clear a 2 m wall: the
    // ground behind it takes nothing (embers only, N8).
    GapFlame head = tall;
    head.flameM = 3.0f;
    head.tiltRad = 55.0f * 3.14159265f / 180.0f;
    head.depthM = 2.0f;
    CHECK(GapFluxAt(head, 1.5f, 2.2f, 0.5f, 2.0f).qContact == 0.0f);
    const GapFlux behind2 = GapFluxAt(head, 0.85f, kGapRecvYM, 0.0f, 2.0f);
    CHECK(behind2.qContact + behind2.qRad == 0.0f);
    CHECK_FALSE(behind2.pilot);
    // A 2.5 m head over a 1 m wall at its foot: its flames lean over and the
    // far grass lights (the consult review: within 2 to 10 s).
    head.flameM = 2.5f;
    const GapFlux behind1 = GapFluxAt(head, 0.85f, kGapRecvYM, 0.0f, 1.0f);
    INFO("1 m wall contact " << behind1.qContact);
    CHECK(behind1.qContact > kGapTipContactKwM2);
    CHECK(behind1.qRad == 0.0f);
}

TEST_CASE("embers across a gap: the design's table by intensity, moisture, trees, and none on flanks",
          "[firespread][physics8]")
{
    CHECK(GapEmberPer100(1000.0f, 0.06f, false, 7.0f, 1.0f) == Approx(0.05f));
    CHECK(GapEmberPer100(5000.0f, 0.06f, false, 7.0f, 1.0f) == Approx(0.25f));
    CHECK(GapEmberPer100(10000.0f, 0.06f, false, 7.0f, 1.0f) == Approx(0.60f));
    CHECK(GapEmberPer100(5000.0f, 0.12f, false, 7.0f, 1.0f) == Approx(0.125f)); // halved per 4% over 8%
    CHECK(GapEmberPer100(5000.0f, 0.16f, false, 7.0f, 1.0f) == Approx(0.0625f));
    CHECK(GapEmberPer100(1000.0f, 0.06f, true, 7.0f, 1.0f) == Approx(0.15f)); // trees upwind: tripled
    CHECK(GapEmberPer100(10000.0f, 0.06f, true, 7.0f, 1.0f) == Approx(kGapEmberMaxP));
    CHECK(GapEmberPer100(5000.0f, 0.06f, false, 7.0f, 0.3f) == 0.0f);  // a flank
    CHECK(GapEmberPer100(5000.0f, 0.06f, false, 7.0f, -1.0f) == 0.0f); // backing onto it
    // Wider along the wind, fewer.
    CHECK(GapEmberPer100(5000.0f, 0.06f, false, 10.0f, 1.0f) < GapEmberPer100(5000.0f, 0.06f, false, 7.0f, 1.0f));
    // A cell's 8 m of a 100 m chance.
    CHECK(GapEmberCellChance(0.25f, 100.0f) == Approx(0.25f));
    CHECK(GapEmberCellChance(0.25f, 8.0f) == Approx(1.0f - std::pow(0.75f, 0.08f)));
}

TEST_CASE("heat on: a 7 m road holds on a typical day, crossed only by embers at the design's rates",
          "[firespread][physics8]")
{
    // 100 m heads (a typical afternoon: 7% fine fuel, a 6 m/s wind) run north
    // into a road with 7 m of bare surface square on.
    int breached = 0, spots = 0, draws = 0, embers = 0, faces = 0, ledger = 0;
    double expect = 0.0;
    const int runs = 40;
    for (int r = 0; r < runs; ++r)
    {
        Params p = GapParams(0.07f, true, 2000u + static_cast<std::uint32_t>(r) * 7919u);
        const float zRoad = 36.0f;
        FireGrid g(p, RoadFuel(zRoad, 7.0f), [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(-50.0f, 4.0f, 50.0f, 4.0f) > 0);
        Run(g, 120.0f, 0.0f, 6.0f);
        const Stats& s = g.GetStats();
        faces += s.gapFaces;
        draws += s.gapDraws;
        embers += s.gapEmbers;
        spots += s.gapSpots;
        ledger += s.gapContact + s.gapRadiation;
        breached += s.gapSpots > 0 ? 1 : 0;
        if (r == 0)
        {
            // the head's intensity against the table: the expected breach chance per 100 m
            const HeadFire h =
                SolveHead(SolveSurface(1, p.moisture), 0.0f, 6.0f * Model(1).waf, 0.0f, 0.0f, Model(1).waf, true);
            expect = GapEmberPer100(IntensityAt(SolveSurface(1, p.moisture), h.rateMps), 0.07f, false, 7.0f, 1.0f);
        }
    }
    INFO("faces " << faces << " draws " << draws << " embers " << embers << " spots " << spots << " breached "
                  << breached << " of " << runs << ", table per 100 m " << expect << ", ledger " << ledger);
    CHECK(ledger == 0); // flames never reach across 7 m
    CHECK(draws > 8 * runs);
    CHECK(breached <= runs / 2); // it usually holds
    // the brands across against the draws: the table's chance per cell
    const float perCell = GapEmberCellChance(static_cast<float>(expect), 8.0f);
    CHECK(static_cast<float>(embers) <= 2.0f * perCell * static_cast<float>(draws) + 4.0f);
    CHECK(static_cast<float>(embers) >= 0.3f * perCell * static_cast<float>(draws) - 2.0f);

    // Heat off: the old crossing rule, no gap ledger and no table draws.
    Params off = GapParams(0.07f, false);
    FireGrid g(off, RoadFuel(36.0f, 7.0f), [](float, float) { return 0.0f; });
    REQUIRE(g.IgniteLine(-50.0f, 4.0f, 50.0f, 4.0f) > 0);
    Run(g, 120.0f, 0.0f, 6.0f);
    CHECK(g.GetStats().gapFaces == 0);
    CHECK(g.GetStats().roadDraws > 0);
}

TEST_CASE("heat on: where the flames reach across, the far edge lights 1 to 3 s after they reach the near edge",
          "[firespread][physics8]")
{
    // A worst-day 160 m head north into a road with 2.2 m of bare surface
    // (its 2.6 m flames reach about 3 m): no embers, so only the ledger.
    Params p = GapParams(0.04f, true);
    p.spotting = false;
    const float zRoad = 44.0f;
    FireGrid g(p, RoadFuel(zRoad, 2.2f), [](float, float) { return 0.0f; });
    REQUIRE(g.IgniteLine(-80.0f, 4.0f, 80.0f, 4.0f) > 0);
    std::vector<GapEvent> ev;
    for (int k = 0; k < 4 * 90; ++k)
    {
        g.Tick(0.25f, 0.0f, 11.0f);
        g.TakeGapEvents(ev);
    }
    int contact = 0, early = 0, late = 0;
    float lo = 1e9f, hi = -1e9f;
    for (const GapEvent& e : ev)
    {
        if (e.how == GapHow::Ember || e.how == GapHow::Face)
            continue;
        contact += e.how == GapHow::Contact ? 1 : 0;
        lo = std::min(lo, e.delaySec);
        hi = std::max(hi, e.delaySec);
        early += e.delaySec < 0.75f ? 1 : 0;
        late += e.delaySec > 3.5f ? 1 : 0;
    }
    INFO("events " << ev.size() << " contact " << contact << " delays " << lo << ".." << hi);
    CHECK(contact > 10);
    CHECK(early == 0); // no instant crossing (N9)
    CHECK(late <= contact / 10);
    // and the head runs on from the new line
    CHECK(CaughtNorth(g, zRoad + 12.0f, -60.0f, 60.0f) > 40);

    // A 5.6 m bare surface: beyond the reach, nothing lights by the ledger.
    FireGrid wide(p, RoadFuel(zRoad, 5.6f), [](float, float) { return 0.0f; });
    REQUIRE(wide.IgniteLine(-80.0f, 4.0f, 80.0f, 4.0f) > 0);
    Run(wide, 90.0f, 0.0f, 11.0f);
    CHECK(wide.GetStats().gapContact + wide.GetStats().gapRadiation == 0);
    CHECK(CaughtNorth(wide, zRoad + 4.0f, -60.0f, 60.0f) == 0);
}

TEST_CASE("heat on: a 2 m wall stops a flank and a grass head crosses it only by embers; 1 m does not; off, no wall",
          "[firespread][physics8]")
{
    // (the wall runs through cell row j 5, north of its centres: those cells
    // burn, their drawn flames stop at the wall)
    const float zWall = 46.0f;
    // A worst-day head running east along the wall: its north flank meets
    // it. No crossing, no embers (a flank's).
    {
        Params p = GapParams(0.04f, true);
        FireGrid g(p, WallFuel(zWall, 2.0f), [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(0.0f, 4.0f, 0.0f, 36.0f) > 0);
        BurningView v;
        bool seen = false;
        for (int k = 0; k < 4 * 120; ++k)
        {
            g.Tick(0.25f, 11.0f, 0.0f);
            CellState st = CellState::Unknown;
            if (!seen && g.ViewAt(20.0f, 44.0f, v, &st) && st == CellState::Burning)
                seen = true;
            else if (!seen)
                v = BurningView();
        }
        const Stats& s = g.GetStats();
        INFO("wall blocks " << s.wallBlocks << " faces " << s.gapFaces << " draws " << s.gapDraws);
        CHECK(s.wallBlocks > 0);
        CHECK(s.gapDraws == 0);
        CHECK(s.gapEmbers == 0);
        CHECK(CaughtNorth(g, zWall + 2.0f, -40.0f, 200.0f) == 0);
        // a burning cell the wall crosses draws its flames up to it, none beyond
        REQUIRE(seen);
        CHECK(v.walls == 1);
        CHECK_FALSE(BareAt(v, 0.0f, 1.0f));
        CHECK(BareAt(v, 0.0f, 3.0f));
        CHECK(FrontAgeAt(v, 0.0f, 3.0f, 8.0f) < -1e8f);
    }
    // Worst-day heads square onto it: only embers cross, never the ledger.
    int crossed = 0, spots = 0, draws = 0;
    for (int r = 0; r < 20; ++r)
    {
        Params p = GapParams(0.04f, true, 3000u + static_cast<std::uint32_t>(r) * 104729u);
        FireGrid g(p, WallFuel(zWall, 2.0f), [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(-50.0f, 4.0f, 50.0f, 4.0f) > 0);
        Run(g, 120.0f, 0.0f, 11.0f);
        const Stats& s = g.GetStats();
        CHECK(s.gapContact + s.gapRadiation == 0);
        const int north = CaughtNorth(g, zWall + 2.0f, -60.0f, 60.0f);
        if (north > 0)
        {
            crossed++;
            CHECK(s.gapSpots > 0);
        }
        spots += s.gapSpots;
        draws += s.gapDraws;
    }
    INFO("crossed " << crossed << " of 20, spots " << spots << ", draws " << draws);
    CHECK(draws > 0);
    CHECK(crossed < 20);
    // A 1 m wall does not stop the same head: its flames lap over and the
    // far edge's ledger lights by contact (no embers here).
    {
        Params p = GapParams(0.04f, true);
        p.spotting = false;
        FireGrid g(p, WallFuel(zWall, 1.0f), [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(-50.0f, 4.0f, 50.0f, 4.0f) > 0);
        Run(g, 60.0f, 0.0f, 11.0f);
        INFO("1 m wall: contact " << g.GetStats().gapContact << " radiation " << g.GetStats().gapRadiation);
        CHECK(g.GetStats().gapContact > 5);
        CHECK(CaughtNorth(g, zWall + 2.0f, -40.0f, 40.0f) > 20);
    }
    // Heat off: the wall is not read; the head runs through.
    Params off = GapParams(0.04f, false);
    FireGrid g(off, WallFuel(zWall, 2.0f), [](float, float) { return 0.0f; });
    REQUIRE(g.IgniteLine(-50.0f, 4.0f, 50.0f, 4.0f) > 0);
    Run(g, 60.0f, 0.0f, 11.0f);
    CHECK(g.GetStats().wallBlocks == 0);
    CHECK(CaughtNorth(g, zWall + 2.0f, -40.0f, 40.0f) > 20);
}

TEST_CASE("heat on: no embers cross a road from a flank running along it", "[firespread][physics8]")
{
    // A worst-day head runs east along an east-west road with 7 m of bare
    // surface; only its north flank meets the road.
    int draws = 0, spots = 0, north = 0;
    for (int r = 0; r < 10; ++r)
    {
        Params p = GapParams(0.04f, true, 4000u + static_cast<std::uint32_t>(r) * 7919u);
        FireGrid g(p, RoadFuel(44.0f, 7.0f), [](float, float) { return 0.0f; });
        REQUIRE(g.IgniteLine(0.0f, 4.0f, 0.0f, 36.0f) > 0);
        Run(g, 120.0f, 11.0f, 0.0f);
        draws += g.GetStats().gapDraws;
        spots += g.GetStats().gapSpots;
        north += CaughtNorth(g, 52.0f, -40.0f, 200.0f);
    }
    INFO("draws " << draws << " spots " << spots << " north " << north);
    CHECK(draws == 0);
    CHECK(spots == 0);
    CHECK(north == 0);
}
