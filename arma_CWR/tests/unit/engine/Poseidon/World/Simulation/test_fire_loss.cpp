#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/World/Simulation/FireSpread.hpp>
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>

// FIRE-SPREAD physics step 6 (HEAT-FIELD-DESIGN.md 2.1 and 5 S1; the dormant
// edge of MOISTURE-DESIGN.md S5), behind Params::heat: Rothermel with an
// explicit heat loss per direction and the FBP backing floor, so the back
// and flanks fail first in damp fuel; a front cell that offers nothing while
// fuel under the persistence limit waits beside it is a dormant edge that
// re-runs when the moisture falls (Bug B: no all-at-once delete); past the
// persistence limit it goes out. Off, nothing is read.

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
Moisture GrassAt(float m1h, float mx = 0.0f)
{
    Moisture m;
    m.m1h = m1h;
    m.m10h = m1h + 0.01f;
    m.m100h = m1h + 0.02f;
    m.mLive = 1.0f;
    m.mxGrass = mx;
    return m;
}
// 16 km/h at 10 m, the design's typical day.
constexpr float kTypicalWind10 = 16.0f / 3.6f;
float Lambda(float m1h, float mx = 0.0f)
{
    return LossShare(SolveSurface(1, GrassAt(m1h, mx)));
}
std::unique_ptr<FireGrid> FlatGrass(bool heat, const Moisture& m)
{
    Params p;
    p.moisture = m;
    p.spotting = false;
    p.windWanderDeg = 0.0f;
    p.fuelNoise = 0.0f;
    p.heat = heat;
    return std::make_unique<FireGrid>(
        p,
        [](float, float)
        {
            Fuel f;
            f.model = 1;
            return f;
        },
        [](float, float) { return 0.0f; });
}
int CaughtWhere(const FireGrid& g, const std::function<bool(float, float)>& keep)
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
                if ((c->state == CellState::Burning || c->state == CellState::Burnt) &&
                    keep((static_cast<float>(i) + 0.5f) * cm, (static_cast<float>(j) + 0.5f) * cm))
                    n++;
    return n;
}
void Run(FireGrid& g, float seconds, float wx, float wz)
{
    for (int k = 0; k < static_cast<int>(seconds * 4.0f); ++k)
        g.Tick(0.25f, wx, wz);
}
} // namespace

TEST_CASE("the loss term: fuel model 1's xi IR and preheat loss as the design computes them", "[firespread][physics6]")
{
    const SurfaceFire s = SolveSurface(1, GrassAt(0.06f));
    // xi IR at 6%: 826 Btu/ft2/min x 0.058 = 9.1 kW/m2 (the design's check)
    CHECK(s.xiIrKwM2 == Approx(9.1f).margin(0.4f));
    // Lp = q_cool d_p / delta = 2.5 x 0.3 / 0.3048
    CHECK(s.lossKwM2 == Approx(2.46f).margin(0.02f));
    CHECK(LossShare(s) == Approx(0.27f).margin(0.02f));
    CHECK(s.mxDead == Approx(0.12f));
    CHECK(s.mDead == Approx(0.06f).margin(1e-4f));
    // a deep bed loses less (chaparral, 1.83 m), a thin one at most q_cool (litter)
    CHECK(PreheatLossKwM2(1.83f) == Approx(0.41f).margin(0.01f));
    CHECK(PreheatLossKwM2(0.06f) == Approx(kPreheatCoolKwM2));
    // the FBP backing wind function
    CHECK(BackingWindFactor(0.0f) == Approx(1.0f));
    CHECK(BackingWindFactor(kTypicalWind10) == Approx(0.4465f).margin(0.002f));
    // every other model burns with no wind at 6% (the loss bites grass)
    for (int fm = 2; fm < kFuelModels; ++fm)
    {
        INFO("fm " << fm);
        CHECK(LossShare(SolveSurface(fm, GrassAt(0.06f))) < 0.2f);
    }
}

TEST_CASE("extinction moistures per the fuel model 1 table (Anderson's Mx 12%)", "[firespread][physics6]")
{
    // No wind: Ip = xi IR falls to Lp at about 11.3%.
    CHECK(Lambda(0.110f) < 1.0f);
    CHECK(Lambda(0.112f) < 1.0f);
    CHECK(Lambda(0.115f) > 1.0f);
    // Backing at 16 km/h (Phi_b 0.45): fails at about 10%.
    const float phiB = BackingWindFactor(kTypicalWind10);
    CHECK(Lambda(0.06f) < phiB);
    CHECK(Lambda(0.095f) < phiB);
    CHECK(Lambda(0.105f) > phiB);
    // The typical day's head (16 km/h, LB about 4) holds to near Mx (11.5%;
    // past it Rothermel's wind limit, 0.9 IR, takes the wind away); the flank
    // ray (90 degrees from the head, from the ignition) fails with the back.
    for (float m : {0.06f, 0.10f, 0.115f})
    {
        const SurfaceFire s = SolveSurface(1, GrassAt(m));
        const float waf = Model(1).waf;
        const HeadFire h = SolveHead(s, kTypicalWind10 * waf, 0.0f, 0.0f, 0.0f, waf, true);
        const float r0 = s.r0Ftmin * 0.00508f;
        const LossCut cut{r0 * phiB, r0 * LossShare(s)};
        const float head = RaySpeed(h.rateMps, 1.0f, 0.0f, h.eccentricity, 1.0f, 0.0f, cut);
        const float flank = RaySpeed(h.rateMps, 1.0f, 0.0f, h.eccentricity, 0.0f, 1.0f, cut);
        const float back = RaySpeed(h.rateMps, 1.0f, 0.0f, h.eccentricity, -1.0f, 0.0f, cut);
        INFO("m " << m << " LB " << h.lengthToBreadth << " head " << head << " flank " << flank << " back " << back);
        if (m <= 0.10f)
            CHECK(h.lengthToBreadth == Approx(4.0f).margin(0.8f));
        CHECK(head > 0.0f);
        if (m <= 0.06f)
        {
            CHECK(flank > 0.0f);
            CHECK(back > 0.0f);
            // Phi_b: the back runs near the no-wind rate times f(BW), not the
            // ellipse's (1 - e) / (1 + e) of the head (the slower, wider backing line)
            CHECK(back > 2.0f * (h.rateMps * (1.0f - h.eccentricity) / (1.0f + h.eccentricity) - cut.lossMps));
        }
        if (m >= 0.11f)
        {
            CHECK(flank <= 0.0f);
            CHECK(back <= 0.0f);
        }
    }
}

TEST_CASE("grass extinction at 15% (Scott and Burgan) and the persistence limits", "[firespread][physics6]")
{
    CHECK(kGrassExtinction == Approx(0.15f));
    CHECK(DeadExtinction(1, GrassAt(0.10f, kGrassExtinction)) == Approx(0.15f));
    CHECK(SolveSurface(1, GrassAt(0.149f, kGrassExtinction)).burns);
    CHECK_FALSE(SolveSurface(1, GrassAt(0.151f, kGrassExtinction)).burns);
    CHECK_FALSE(SolveSurface(1, GrassAt(0.121f)).burns); // Anderson's 12% still, the switch's fixed moisture
    // with no wind it creeps to about 14% (the night: lies down and creeps)
    CHECK(Lambda(0.135f, kGrassExtinction) < 1.0f);
    CHECK(Lambda(0.145f, kGrassExtinction) > 1.0f);
    // the persistence limit: 0.20, 0.24 over 10 km/h; litter and brush Mx + 0.08
    CHECK(PersistenceLimit(1, 0.15f, 2.0f) == Approx(0.20f));
    CHECK(PersistenceLimit(1, 0.15f, 4.0f) == Approx(0.24f));
    CHECK(PersistenceLimit(3, 0.25f, 2.0f) == Approx(0.30f));
    CHECK(PersistenceLimit(8, 0.30f, 2.0f) == Approx(0.38f));
    CHECK(DormantLimitSec(1) == Approx(3.0f * 3600.0f));
    CHECK(DormantLimitSec(9) == Approx(12.0f * 3600.0f));
    CHECK(DormantLimitSec(13) == Approx(24.0f * 3600.0f));
}

TEST_CASE("the loss cut off is the old ellipse; on, the gauge, its normal and the support follow the ray speed",
          "[firespread][physics6]")
{
    const float rate = 0.8f, hx = 0.6f, hz = 0.8f, ecc = 0.9f;
    const LossCut off;
    for (float a = 0.0f; a < 6.28f; a += 0.37f)
    {
        const float px = 13.0f * std::cos(a), pz = 13.0f * std::sin(a);
        CHECK(Gauge(px, pz, rate, hx, hz, ecc, &off) == Gauge(px, pz, rate, hx, hz, ecc));
        CHECK(FrontSpeed(rate, hx, hz, ecc, std::cos(a), std::sin(a), &off) ==
              FrontSpeed(rate, hx, hz, ecc, std::cos(a), std::sin(a)));
        Anchor seg;
        seg.halfM = 6.0f;
        seg.ux = 0.0f;
        seg.uz = 1.0f;
        float q0 = 0, q1 = 0, r0 = 0, r1 = 0;
        CHECK(AnchorGauge(seg, px, pz, rate, hx, hz, ecc, &q0, &q1, &off) ==
              AnchorGauge(seg, px, pz, rate, hx, hz, ecc, &r0, &r1));
        CHECK(q0 == r0);
        CHECK(q1 == r1);
    }
    // a backing floor and a loss: the back's gauge is d / (Vb - L)
    const LossCut cut{0.05f, 0.02f};
    const float vBack = std::max(rate * (1.0f - ecc) / (1.0f + ecc), cut.backMps) - cut.lossMps;
    CHECK(Gauge(-10.0f * hx, -10.0f * hz, rate, hx, hz, ecc, &cut) == Approx(10.0f / vBack));
    CHECK(Gauge(10.0f * hx, 10.0f * hz, rate, hx, hz, ecc, &cut) == Approx(10.0f / (rate - cut.lossMps)));
    // the head's and the back's support
    CHECK(FrontSpeed(rate, hx, hz, ecc, hx, hz, &cut) == Approx(rate - cut.lossMps).epsilon(1e-3));
    CHECK(FrontSpeed(rate, hx, hz, ecc, -hx, -hz, &cut) >= vBack * 0.999f);
    // the loss over the backing floor: never backward
    const LossCut dead{0.05f, 0.06f};
    CHECK(Gauge(-10.0f * hx, -10.0f * hz, rate, hx, hz, ecc, &dead) >= kNeverSec);
    CHECK(Gauge(10.0f * hx, 10.0f * hz, rate, hx, hz, ecc, &dead) < 100.0f);
    // GaugeNormal: on the ellipse's part with no loss, (p^ - e h) / (R (1 - e))
    const LossCut tiny{1e-6f, 0.0f};
    for (float a = -1.2f; a < 1.2f; a += 0.3f)
    {
        const float c = std::cos(a), s = std::sin(a);
        const float px = 9.0f * (c * hx - s * hz), pz = 9.0f * (c * hz + s * hx);
        float nx = 0, nz = 0;
        const float v = GaugeNormal(px, pz, rate, hx, hz, ecc, tiny, nx, nz);
        const float gx = px / 9.0f - ecc * hx, gz = pz / 9.0f - ecc * hz, gl = std::sqrt(gx * gx + gz * gz);
        CHECK(nx == Approx(gx / gl).margin(1e-4f));
        CHECK(nz == Approx(gz / gl).margin(1e-4f));
        CHECK(v == Approx(rate * (1.0f - ecc) / gl).epsilon(1e-4));
        // and the gauge's own gradient by differences
        const float h = 1e-2f;
        const float dgx =
            (Gauge(px + h, pz, rate, hx, hz, ecc, &cut) - Gauge(px - h, pz, rate, hx, hz, ecc, &cut)) / (2.0f * h);
        const float dgz =
            (Gauge(px, pz + h, rate, hx, hz, ecc, &cut) - Gauge(px, pz - h, rate, hx, hz, ecc, &cut)) / (2.0f * h);
        float mx = 0, mz = 0;
        const float vc = GaugeNormal(px, pz, rate, hx, hz, ecc, cut, mx, mz);
        CHECK(vc == Approx(1.0f / std::sqrt(dgx * dgx + dgz * dgz)).epsilon(0.01));
    }
}

TEST_CASE("a strong wind does not kill a dry backing edge (step 16)", "[firespread][physics6]")
{
    // The p16 consult (Cheney, Gould and Catchpole 1993): a backing fire in
    // continuous cured grass at 6% keeps backing in a 12.5 m/s wind (Phi_b
    // alone, 0.10, is under the loss share there and killed it).
    CHECK(BackingWindFactor(12.5f) < Lambda(0.06f));
    CHECK(BackingFloorShare(12.5f) == kBackFloorShare);
    CHECK(BackingFloorShare(0.0f) == 1.0f);
    auto g = FlatGrass(true, GrassAt(0.06f));
    g->IgniteLine(1.0f, -60.0f, 1.0f, 60.0f);
    Run(*g, 900.0f, 12.5f, 0.0f);
    const int behind = CaughtWhere(*g, [](float x, float) { return x < 0.0f; });
    INFO("behind " << behind << " refused " << g->GetStats().lossRefusals);
    CHECK(behind > 0);
}

TEST_CASE("a damp band kills the back and flanks but not a windy head", "[firespread][physics6]")
{
    // A mature 120 m line across a 16 km/h wind (+x), 1 m from its cells'
    // upwind edge. At 6% the line backs upwind (the backing floor, about 0.25
    // m/min); at 10.5% (Anderson's Mx: past the backing floor's 10%) the back
    // stops and the head runs on. (The flank rays: the extinction test above.)
    auto burn = [](bool heat, float m1h, Stats& st, int& behind, int& ahead)
    {
        auto g = FlatGrass(heat, GrassAt(m1h));
        g->IgniteLine(1.0f, -60.0f, 1.0f, 60.0f);
        Run(*g, 900.0f, kTypicalWind10, 0.0f);
        st = g->GetStats();
        behind = CaughtWhere(*g, [](float x, float) { return x < 0.0f; });
        ahead = CaughtWhere(*g, [](float x, float) { return x > 40.0f; });
    };
    Stats dry, damp, dampOff;
    int bDry = 0, aDry = 0, bDamp = 0, aDamp = 0, bOff = 0, aOff = 0;
    // (step 16) the backing Phi is held at kBackFloorShare in any wind (the
    // p16 consult): the back fails by its moisture once the loss share passes
    // it (Anderson's 10.5% now creeps on, imperceptibly), not by the wind
    float mDamp = 0.105f;
    while (Lambda(mDamp) < kBackFloorShare + 0.05f && mDamp < 0.119f)
        mDamp += 0.001f;
    REQUIRE(Lambda(mDamp) > kBackFloorShare);
    burn(true, 0.06f, dry, bDry, aDry);
    burn(true, mDamp, damp, bDamp, aDamp);
    burn(false, mDamp, dampOff, bOff, aOff);
    INFO("dry behind " << bDry << " ahead " << aDry << "; damp behind " << bDamp << " ahead " << aDamp << " dormant "
                       << damp.dormant << " refused " << damp.lossRefusals << "; switch off behind " << bOff
                       << " ahead " << aOff);
    CHECK(bDry > 0); // the backing floor carries the back at 6%
    CHECK(aDry > 0);
    CHECK(bDamp == 0); // the back fails
    CHECK(aDamp > 0);  // the head runs
    CHECK(damp.lossRefusals > 0);
    CHECK(damp.dormant > 0); // the failed edges wait (dormant), not deleted
    CHECK(bOff > 0);         // the switch off: no loss, the old ellipse backs on
    CHECK(dampOff.lossRefusals == 0);
    CHECK(dampOff.dormant == 0);
}

TEST_CASE("a dormant edge re-runs when the moisture falls; past the persistence limit it goes out",
          "[firespread][physics6]")
{
    // Grass at Scott and Burgan's 15%, a 2 m/s wind (persistence limit 0.20).
    const float wind = 2.0f;
    auto g = FlatGrass(true, GrassAt(0.06f, kGrassExtinction));
    g->IgniteLine(4.0f, -60.0f, 4.0f, 60.0f);
    Run(*g, 60.0f, wind, 0.0f);
    const int lit0 = g->GetStats().ignitions;
    REQUIRE(lit0 > 0);
    // Past the extinction moisture, under the persistence limit: no spread,
    // but the edge stays (Bug B: no front deleted at once).
    g->SetMoisture(GrassAt(0.17f, kGrassExtinction));
    Run(*g, 180.0f, wind, 0.0f);
    const Stats wait = g->GetStats();
    INFO("ignitions " << lit0 << " -> " << wait.ignitions << " front " << wait.front << " dormant " << wait.dormant
                      << " deletes " << wait.moistureDeleteCells);
    CHECK(wait.ignitions == lit0);
    CHECK(wait.front > 0);
    CHECK(wait.dormant > 0);
    CHECK(wait.moistureDeleteCells == 0);
    // It dries: the edge re-runs, from a piece of front at the moment it
    // woke (no jump: the first second lights at most one ring).
    g->SetMoisture(GrassAt(0.06f, kGrassExtinction));
    Run(*g, 1.0f, wind, 0.0f);
    const Stats woke = g->GetStats();
    CHECK(woke.ignitions - wait.ignitions <= wait.front);
    Run(*g, 120.0f, wind, 0.0f);
    const Stats ran = g->GetStats();
    INFO("after the re-run: ignitions " << ran.ignitions << " wakes " << ran.wakes << " dormant " << ran.dormant);
    CHECK(ran.wakes > 0);
    CHECK(ran.ignitions > woke.ignitions + 10);
    // Past the persistence limit the front goes out.
    g->SetMoisture(GrassAt(0.25f, kGrassExtinction));
    Run(*g, 30.0f, wind, 0.0f);
    CHECK(g->GetStats().front == 0);
    CHECK(g->GetStats().dormant == 0);
}

TEST_CASE("a dormant edge goes out after its persistence time", "[firespread][physics6]")
{
    auto g = FlatGrass(true, GrassAt(0.06f, kGrassExtinction));
    g->IgniteLine(4.0f, -20.0f, 4.0f, 20.0f);
    Run(*g, 30.0f, 2.0f, 0.0f);
    g->SetMoisture(GrassAt(0.17f, kGrassExtinction));
    Run(*g, 60.0f, 2.0f, 0.0f);
    REQUIRE(g->GetStats().dormant > 0);
    Run(*g, DormantLimitSec(1) - 120.0f, 2.0f, 0.0f);
    CHECK(g->GetStats().front > 0); // still waiting just before 3 h
    Run(*g, 180.0f, 2.0f, 0.0f);
    CHECK(g->GetStats().front == 0);
    CHECK(g->GetStats().dormantOut > 0);
}

TEST_CASE("a dormant edge retries once a second, each cell at its own phase, and wakes within it (p6b)",
          "[firespread][physics6]")
{
    // One step in four (kDormantRetrySec over 0.25 s steps) for each cell,
    // the cells spread over the four phases.
    int perPhase[4] = {};
    for (std::int32_t j = -20; j < 20; ++j)
        for (std::int32_t i = -20; i < 20; ++i)
        {
            int due = 0, first = -1;
            for (long long s = 100; s < 104; ++s)
                if (DormantRetryDue(i, j, s, 0.25f))
                {
                    due++;
                    first = static_cast<int>(s - 100);
                }
            CHECK(due == 1);
            if (first >= 0)
                perPhase[first]++;
        }
    for (int k = 0; k < 4; ++k)
    {
        CHECK(perPhase[k] > 300); // 1600 cells, about 400 a phase
        CHECK(perPhase[k] < 500);
    }
    // A waiting edge refuses about a quarter as often as when it retried every step.
    auto g = FlatGrass(true, GrassAt(0.06f, kGrassExtinction));
    g->IgniteLine(4.0f, -60.0f, 4.0f, 60.0f);
    Run(*g, 60.0f, 2.0f, 0.0f);
    g->SetMoisture(GrassAt(0.17f, kGrassExtinction));
    Run(*g, 120.0f, 2.0f, 0.0f);
    const Stats a = g->GetStats();
    REQUIRE(a.dormant > 0);
    Run(*g, 10.0f, 2.0f, 0.0f);
    const Stats b = g->GetStats();
    INFO("dormant " << b.dormant << " refusals in 10 s " << (b.lossRefusals - a.lossRefusals));
    CHECK(b.dormant == a.dormant);
    // (at most its unburnt neighbours, 8, per retry: 10 retries in 10 s)
    CHECK(b.lossRefusals - a.lossRefusals <= b.dormant * 8 * 10);
    // It dries: every dormant edge has tried again (and woken) within a second.
    g->SetMoisture(GrassAt(0.06f, kGrassExtinction));
    Run(*g, 0.25f, 2.0f, 0.0f);
    const Stats c = g->GetStats();
    CHECK(c.dormant > 0); // not all at once: staggered
    Run(*g, 1.0f, 2.0f, 0.0f);
    const Stats d = g->GetStats();
    INFO("woke " << d.wakes << " still dormant " << d.dormant);
    CHECK(d.dormant == 0);
    CHECK(d.wakes >= a.dormant);

    // Burnable fuel no ray reaches (14%, under the grass Mx 0.15 but past the
    // loss, in a 2 m/s wind): the refused offers come once a second, a
    // quarter of p6's every-step retries (Params::dormantRetrySec 0), and the
    // fire does the same.
    auto refusals = [](float retrySec, Stats& out)
    {
        auto h = FlatGrass(true, GrassAt(0.06f, kGrassExtinction));
        h->SetDormantRetrySec(retrySec);
        h->IgniteLine(4.0f, -60.0f, 4.0f, 60.0f);
        Run(*h, 60.0f, 2.0f, 0.0f);
        h->SetMoisture(GrassAt(0.14f, kGrassExtinction));
        Run(*h, 120.0f, 2.0f, 0.0f);
        const long long before = h->GetStats().lossRefusals;
        Run(*h, 60.0f, 2.0f, 0.0f);
        out = h->GetStats();
        return out.lossRefusals - before;
    };
    Stats every, once;
    const long long rEvery = refusals(0.0f, every), rOnce = refusals(kDormantRetrySec, once);
    INFO("refused in 60 s: every step " << rEvery << ", once a second " << rOnce << "; ignitions " << every.ignitions
                                        << " / " << once.ignitions << ", dormant " << every.dormant << " / "
                                        << once.dormant);
    CHECK(rEvery > 0);
    CHECK(rOnce > 0);
    CHECK(rOnce * 3 < rEvery);
    CHECK(once.ignitions == every.ignitions);
}
