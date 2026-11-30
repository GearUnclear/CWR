// Fires that rounds start (FIRE-SPREAD gap 1, squad-1122 ign, 2026-11-24):
// the pure laws behind POSEIDON_XP_FIRESPREAD_IGNITE (FireIgnite.hpp), against
// the ign consult's numbers and the CfgAmmo values of the Remaster's config
// (Bullet7_6W 8 / 2 with tracerColorR alpha 0.04, BulletSingleW 9 / 2 with
// 0.005, Bullet12_7 13 / 4 with 0.04, Bullet30W 100 / 20).
#include <Poseidon/World/Simulation/FireBlast.hpp>
#include <Poseidon/World/Simulation/FireIgnite.hpp>
#include <Poseidon/World/Simulation/FireObjects.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
// PackedColor's alpha byte for a config alpha (GetPackedColor: x 255).
int A8(float a)
{
    return static_cast<int>(std::lround(a * 255.0f));
}
const RoundFire kMg762 = RoundFireOf(true, 8.0f, 2.0f, A8(0.04f), -1.0f, -1.0f);     // Bullet7_6W (M60)
const RoundFire kRifle = RoundFireOf(true, 9.0f, 2.0f, A8(0.005f), -1.0f, -1.0f);    // BulletSingleW (M16)
const RoundFire kMg127 = RoundFireOf(true, 13.0f, 4.0f, A8(0.04f), -1.0f, -1.0f);    // Bullet12_7 (M2)
const RoundFire kCannon = RoundFireOf(true, 100.0f, 20.0f, A8(0.25f), -1.0f, -1.0f); // Bullet30W
} // namespace

TEST_CASE("tracers are read from the data", "[firespread][ignite]")
{
    // the machine gun belts are tracers (a 4 to 1 belt), the rifles are not
    CHECK(kMg762.tracerShare == Approx(kTracerBeltShare));
    CHECK(kMg762.traceSec == Approx(kTraceLightSec));
    CHECK(kMg762.traceK == Approx(kTracerLightK));
    CHECK(kRifle.tracerShare == 0.0f);
    CHECK(RoundChanceMax(kRifle) == 0.0f);
    CHECK(kMg127.traceSec == Approx(kTraceHeavySec));
    CHECK(kMg127.traceK == Approx(kTracerHeavyK));
    // a cannon's high explosive round is a burst: the blast's law lights it
    CHECK(kCannon.burst);
    CHECK(kCannon.tracerShare == 0.0f);
    // shells, flares and grenades are no bullets
    CHECK(RoundFireOf(false, 5.0f, 2.0f, A8(0.04f), -1.0f, -1.0f).burst);
    // CfgAmmo udTracer: the share of rounds that are tracers (0 none)
    CHECK(RoundFireOf(true, 9.0f, 2.0f, A8(0.005f), 1.0f, -1.0f).tracerShare == Approx(1.0f));
    CHECK(RoundFireOf(true, 8.0f, 2.0f, A8(0.04f), 0.0f, -1.0f).tracerShare == 0.0f);
    CHECK(RoundFireOf(true, 8.0f, 2.0f, A8(0.04f), 3.0f, -1.0f).tracerShare == Approx(1.0f));
    // CfgAmmo udIncendiary: an API bullet's flash, a tenth of a tracer; on a burst only the flag
    const RoundFire api = RoundFireOf(true, 17.0f, 7.0f, A8(0.005f), -1.0f, 1.0f); // a .338 API (JAM)
    CHECK(api.incendiary);
    CHECK(api.apiK == Approx(kApiHeavyK));
    CHECK(api.tracerShare == 0.0f);
    const RoundFire wp = RoundFireOf(false, 50.0f, 40.0f, A8(0.04f), -1.0f, 1.0f);
    CHECK(wp.incendiary);
    CHECK(wp.burst);
    CHECK(wp.apiK == 0.0f);
}

TEST_CASE("a tracer lights cured grass by its dead fine fuel", "[firespread][ignite]")
{
    // the consult's pig times a constant plus a flaming floor (half the consult's table, see FireIgnite.hpp)
    CHECK(TracerChance(kMg762, 0.03f, 0.5f) == Approx(0.015f + 0.001f).margin(1e-4));
    CHECK(TracerChance(kMg762, 0.05f, 0.5f) == Approx(0.0135f).margin(3e-4));
    CHECK(TracerChance(kMg762, 0.10f, 0.5f) == Approx(0.0078f).margin(3e-4));
    CHECK(TracerChance(kMg762, 0.20f, 0.5f) == Approx(0.001f).margin(1e-5));
    CHECK(TracerChance(kMg762, 0.25f, 0.5f) == 0.0f);
    CHECK(TracerChance(kMg127, 0.05f, 0.5f) == Approx(0.04f * EmberIgnitionChance(0.05f) + 0.002f));
    // drier lights more, always
    float last = 1.0f;
    for (float m = 0.02f; m <= 0.26f; m += 0.01f)
    {
        const float p = TracerChance(kMg762, m, 0.5f);
        CHECK(p <= last + 1e-7f);
        last = p;
    }
    // a 12.7 mm's heavier trace lights two to three times a 7.62 mm's
    const float ratio = TracerChance(kMg127, 0.06f, 0.5f) / TracerChance(kMg762, 0.06f, 0.5f);
    CHECK(ratio > 2.0f);
    CHECK(ratio < 3.0f);
}

TEST_CASE("a burnt out tracer lights nothing", "[firespread][ignite]")
{
    const float full = TracerChance(kMg762, 0.05f, 0.5f);
    CHECK(TracerChance(kMg762, 0.05f, kTraceLightSec) == 0.0f);
    CHECK(TracerChance(kMg762, 0.05f, 2.9f) == 0.0f);
    CHECK(TracerChance(kMg762, 0.05f, kTraceLightSec - 0.3f) == Approx(0.5f * full));
    // not known (a server's copy of another machine's shot): a burning trace
    CHECK(TracerChance(kMg762, 0.05f, -1.0f) == Approx(full));
    // the heavy trace burns longer
    CHECK(TracerChance(kMg127, 0.05f, 2.9f) > 0.0f);
    CHECK(TracerChance(kMg127, 0.05f, kTraceHeavySec) == 0.0f);
}

TEST_CASE("a green field rarely catches", "[firespread][ignite]")
{
    CHECK(CuringIgniteFactor(1.0f) == Approx(1.0f));
    CHECK(CuringIgniteFactor(0.3f) == 0.0f);
    CHECK(CuringIgniteFactor(0.2f) == 0.0f);
    CHECK(CuringIgniteFactor(0.5f) == Approx(0.154f).margin(0.005f));
    CHECK(CuringIgniteFactor(0.7f) == Approx(0.433f).margin(0.005f));
    CHECK(CuringIgniteFactor(0.2f, kFlareCuringFloor) == Approx(kFlareCuringFloor));
    // grass takes the curing, litter and brush their own share
    CHECK(PointReceptive(1, 1.0f, 0.3f) == 0.0f);
    CHECK(PointReceptive(1, 0.5f, 1.0f) == Approx(0.5f));
    CHECK(PointReceptive(3, 1.0f, 1.0f) == Approx(1.0f));
    CHECK(PointReceptive(9, 1.0f, 0.3f) == Approx(kLitterPointShare));
    CHECK(PointReceptive(5, 1.0f, 1.0f) == Approx(kBrushPointShare));
    CHECK(PointReceptive(0, 1.0f, 1.0f) == 0.0f);
    CHECK(PointFuelOf(2) == PointFuel::Grass);
    CHECK(PointFuelOf(7) == PointFuel::Brush);
    CHECK(PointFuelOf(10) == PointFuel::Litter);
    CHECK(PointFuelOf(14) == PointFuel::None);
}

TEST_CASE("wet fuel carries no fire", "[firespread][ignite]")
{
    // grass: full to 15%, none from the persistence limit (0.20 in light wind)
    CHECK(FuelCarry(0.10f, 0.15f, 0.20f) == 1.0f);
    CHECK(FuelCarry(0.15f, 0.15f, 0.20f) == 1.0f);
    CHECK(FuelCarry(0.175f, 0.15f, 0.20f) == Approx(0.5f));
    CHECK(FuelCarry(0.20f, 0.15f, 0.20f) == 0.0f);
    CHECK(FuelCarry(0.30f, 0.15f, 0.24f) == 0.0f);
    CHECK(FuelCarry(0.16f, 0.15f, 0.15f) == 0.0f);
}

TEST_CASE("the per round bound holds and is cheap", "[firespread][ignite]")
{
    const RoundFire rounds[] = {kMg762, kMg127, RoundFireOf(true, 13.0f, 4.0f, A8(0.04f), 1.0f, 1.0f),
                                RoundFireOf(true, 9.0f, 2.0f, A8(0.005f), -1.0f, 1.0f)};
    for (const RoundFire& f : rounds)
    {
        const float pMax = RoundChanceMax(f);
        for (float m = 0.0f; m <= 0.30f; m += 0.01f)
            for (float t = -1.0f; t <= 4.0f; t += 0.25f)
                for (float rec = 0.0f; rec <= 1.0f; rec += 0.25f)
                    CHECK(RoundChance(f, m, t, rec) <= pMax + 1e-7f);
    }
    // a 7.62 mm belt: about one round in 300 goes on to look up its cell
    CHECK(1.0f / RoundChanceMax(kMg762) > 250.0f);
    CHECK(1.0f / RoundChanceMax(kMg762) < 400.0f);
}

TEST_CASE("a belt into grass lights by the day", "[firespread][ignite]")
{
    // rounds per fire for a 7.62 mm belt into continuous cured grass (a
    // tracer every fifth round, at rest half a second out)
    auto roundsPerFire = [](float m1h, float carry) { return 1.0f / RoundChance(kMg762, m1h, 0.5f, 1.0f * carry); };
    // the dry worst day (4 to 5%): one fire per one to two 200 round belts
    CHECK(roundsPerFire(0.045f, 1.0f) > 200.0f);
    CHECK(roundsPerFire(0.045f, 1.0f) < 500.0f);
    // a typical morning (10%): several belts
    CHECK(roundsPerFire(0.10f, 1.0f) > 500.0f);
    CHECK(roundsPerFire(0.10f, 1.0f) < 1000.0f);
    // a dew wet night (18%, half carried): many thousands
    CHECK(roundsPerFire(0.18f, FuelCarry(0.18f, 0.15f, 0.20f)) > 5000.0f);
    // soaked: never
    CHECK(RoundChance(kMg762, 0.26f, 0.5f, 1.0f) == 0.0f);
}

TEST_CASE("a belt is four ball rounds, then a tracer", "[firespread][ignite]")
{
    // the machine gun belt's 4 to 1: a steady rhythm, not a random draw
    CHECK(TracerEvery(kMg762.tracerShare) == 5);
    for (std::uint32_t n = 0; n < 40; ++n)
        CHECK(TracerInBelt(kMg762.tracerShare, n) == (n % 5 == 4));
    int tracers = 0;
    for (std::uint32_t n = 0; n < 200; ++n)
        tracers += TracerInBelt(kMg762.tracerShare, n) ? 1 : 0;
    CHECK(tracers == 40); // a 200 round belt
    // a rifle has none; CfgAmmo udTracer: every round, every 4th, none
    CHECK(TracerEvery(kRifle.tracerShare) == 0);
    CHECK_FALSE(TracerInBelt(kRifle.tracerShare, 4));
    CHECK(TracerEvery(1.0f) == 1);
    CHECK(TracerInBelt(1.0f, 0));
    CHECK(TracerInBelt(1.0f, 7));
    CHECK(TracerEvery(0.25f) == 4);
    CHECK(TracerInBelt(0.25f, 3));
    CHECK_FALSE(TracerInBelt(0.25f, 4));
    CHECK(TracerEvery(0.0f) == 0);
    CHECK_FALSE(TracerInBelt(0.0f, 4));
}

TEST_CASE("only a belt's tracers light, each at the full chance", "[firespread][ignite]")
{
    const float m = 0.05f;
    // a tracer at its full chance, a ball round none, and nothing for its bound
    CHECK(RoundChance(kMg762, m, 0.5f, 1.0f, kRoundTracer) == Approx(TracerChance(kMg762, m, 0.5f)));
    CHECK(RoundChance(kMg762, m, 0.5f, 1.0f, kRoundBall) == 0.0f);
    CHECK(RoundChanceMax(kMg762, kRoundBall) == 0.0f);
    CHECK(RoundChanceMax(kMg762, kRoundTracer) == Approx(kTracerLightK + kTracerLightFloor));
    // a rifle round marked a tracer by mistake still lights nothing
    CHECK(RoundChance(kRifle, m, 0.5f, 1.0f, kRoundTracer) == 0.0f);
    // the same fires a belt as the share did: five rounds, one a tracer
    float belt = 0.0f;
    for (std::uint32_t n = 0; n < 5; ++n)
        belt += RoundChance(kMg762, m, 0.5f, 1.0f, TracerInBelt(kMg762.tracerShare, n) ? kRoundTracer : kRoundBall);
    CHECK(belt == Approx(5.0f * RoundChance(kMg762, m, 0.5f, 1.0f, kRoundUnknown)));
    // an API round's flash is its own, tracer or not
    const RoundFire api = RoundFireOf(true, 13.0f, 4.0f, A8(0.04f), -1.0f, 1.0f);
    CHECK(RoundChance(api, m, 0.5f, 1.0f, kRoundBall) == Approx(kApiHeavyK * EmberIgnitionChance(m)));
    // each bound holds
    for (const float round : {kRoundTracer, kRoundBall, kRoundUnknown})
        for (float mm = 0.0f; mm <= 0.30f; mm += 0.02f)
            CHECK(RoundChance(kMg762, mm, 0.5f, 1.0f, round) <= RoundChanceMax(kMg762, round) + 1e-7f);
}

TEST_CASE("a flare that lands burning lights dry grass", "[firespread][ignite]")
{
    CHECK(FlareBaseChance(0.02f) == Approx(0.95f));
    CHECK(FlareBaseChance(0.10f) == Approx(0.85f));
    CHECK(FlareBaseChance(0.115f) == Approx(0.80f));
    CHECK(FlareBaseChance(0.20f) == Approx(0.40f));
    CHECK(FlareBaseChance(0.40f) == Approx(0.05f));
    CHECK(FlareTimeFactor(0.0f) == 0.0f);
    CHECK(FlareTimeFactor(1.0f) == Approx(0.4f));
    CHECK(FlareTimeFactor(3.0f) == Approx(0.8f));
    CHECK(FlareTimeFactor(8.0f) == Approx(1.0f));
    CHECK(FlareTimeFactor(15.0f) == Approx(1.0f));
    // dry, 8 s left, cured grass: near certain; dew wet: no fire carries
    CHECK(FlareChance(0.05f, 8.0f, 1.0f, 1.0f) == Approx(0.95f));
    CHECK(FlareChance(0.20f, 8.0f, FuelCarry(0.20f, 0.15f, 0.20f), 1.0f) == 0.0f);
    // a green field: the flare's floor only
    CHECK(FlareChance(0.05f, 8.0f, 1.0f, PointReceptive(1, 1.0f, 0.2f, kFlareCuringFloor)) ==
          Approx(0.95f * kFlareCuringFloor));
    CHECK(FlareDelaySec(0.0f) == Approx(kFlareDelayMin));
    CHECK(FlareDelaySec(1.0f) == Approx(kFlareDelayMax));
}

TEST_CASE("an incendiary burst lights by the consult's odds", "[firespread][ignite]")
{
    CHECK(IncendiaryChance(0.04f) == Approx(0.90f));
    CHECK(IncendiaryChance(0.13f) == Approx(0.65f));
    CHECK(IncendiaryChance(0.18f) == Approx(0.40f));
    CHECK(IncendiaryChance(0.30f) == Approx(0.10f));
    // through the blast's draws: the chance stands for BlastGrassChance
    int lit = 0;
    for (int i = 0; i < 4000; ++i)
    {
        ObjRand r(BlastSeed(100.0f + i, 200.0f, 10.0, 7U, 0xb1a57001U));
        lit += BlastIgnitionDraws(0.02f, false, true, 0.5f, r, IncendiaryChance(0.13f)).n > 0 ? 1 : 0;
    }
    CHECK(lit / 4000.0f == Approx(0.65f).margin(0.03f));
    // and without it the old law, draw for draw
    for (int i = 0; i < 200; ++i)
    {
        ObjRand a(BlastSeed(5.0f, i * 1.0f, 3.0, 9U, 1U)), b(BlastSeed(5.0f, i * 1.0f, 3.0, 9U, 1U));
        const BlastIgnitions x = BlastIgnitionDraws(0.83f, false, false, 0.7f, a);
        const BlastIgnitions y =
            BlastIgnitionDraws(0.83f, false, false, 0.7f, b, BlastGrassChance(0.83f, false, false, 0.7f));
        CHECK(x.n == y.n);
    }
}

TEST_CASE("a round's delay to flame", "[firespread][ignite]")
{
    CHECK(RoundDelaySec(PointFuel::Grass, 0.0f) == Approx(kRoundGrassDelayMin));
    CHECK(RoundDelaySec(PointFuel::Grass, 1.0f) == Approx(kRoundGrassDelayMax));
    CHECK(RoundDelaySec(PointFuel::Litter, 0.0f) == Approx(kRoundLitterDelayMin));
    CHECK(RoundDelaySec(PointFuel::Litter, 1.0f) == Approx(kRoundLitterDelayMax));
}
