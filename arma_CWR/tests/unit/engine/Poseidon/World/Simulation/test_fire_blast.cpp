// Blast realism (FIRE-SPREAD, #229 section 2, 2026-11-22): the pure laws a
// near blast follows with the fire lane on (FireBlast.hpp), the spray fuel
// fireball (CombatLights.hpp SprayFireballFromFuel) and the cook-off's keying
// (FireObjects.hpp WreckConfig::keyed), against the blast consult's numbers
// and the CfgAmmo values of the Remaster's config (GrenadeHand 18 x 7,
// MortarShell 40 x 10, Shell120 150 x 8, RPG 150 x 2.5).
#include <Poseidon/Graphics/Rendering/Lighting/CombatLights.hpp>
#include <Poseidon/World/Simulation/FireBlast.hpp>
#include <Poseidon/World/Simulation/FireObjects.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace Poseidon::firespread;
using Catch::Approx;
namespace lighting = Poseidon::lighting;

namespace
{
const float kGrenadeKg = BlastKg(18.0f, 7.0f);
const float kMortarKg = BlastKg(40.0f, 10.0f);
const float kShellKg = BlastKg(150.0f, 8.0f);
const float kRocketKg = BlastKg(150.0f, 2.5f);

// The stock's per-vertex damage share (VehicleAICombat.cpp CalcHitDammage).
float StockShare(float d, float range)
{
    return d <= range ? 1.0f : std::pow(range / d, 4.0f);
}

// The share of rolls on a tank that end in each outcome.
struct Odds
{
    float holed = 0.0f, burns = 0.0f;
};
Odds TankOdds(const TankSpec& s, float kg, float d, bool shaped, int blasts = 1, int trials = 20000)
{
    ObjRand r(0x1234567U);
    int holed = 0, burns = 0;
    for (int t = 0; t < trials; ++t)
    {
        bool h = false, b = false;
        for (int k = 0; k < blasts; ++k)
        {
            const TankRoll roll = RollTank(s, kg, d, shaped, r.U(), r.U(), r.U());
            h = h || roll.outcome != TankOutcome::Missed;
            b = b || roll.outcome == TankOutcome::Now || roll.outcome == TankOutcome::Later;
        }
        holed += h ? 1 : 0;
        burns += b ? 1 : 0;
    }
    return {static_cast<float>(holed) / trials, static_cast<float>(burns) / trials};
}
} // namespace

TEST_CASE("blast charges match the detonation's", "[firespread][blast]")
{
    CHECK(kBlastEnergyPerKg == lighting::kChargeEnergyPerKg);
    CHECK(kGrenadeKg == Approx(lighting::DetonationFromAmmo(20.0f, 18.0f, 7.0f).chargeKg));
    CHECK(kMortarKg == Approx(0.833f).margin(0.01f));
    CHECK(kShellKg == Approx(2.5f).margin(0.01f));
    CHECK_FALSE(BlastShaped(18.0f, 7.0f));
    CHECK_FALSE(BlastShaped(40.0f, 10.0f));
    CHECK(BlastShaped(150.0f, 2.5f));
    CHECK(BlastShaped(300.0f, 1.0f));
    CHECK_FALSE(BlastShaped(20.0f, 2.0f)); // a 23 mm cannon's shell
    // a bullet's splash is no blast (the stock's damage)
    CHECK(BlastKg(2.0f, 0.1f) < kBlastRealKg);
    CHECK(BlastKg(4.0f, 0.2f) < kBlastRealKg);
    CHECK(kGrenadeKg >= kBlastRealKg);
}

TEST_CASE("fragments thin out with distance as the consult's", "[firespread][blast]")
{
    // A truck's saddle tank (0.5 m2): a mortar round holes it 93% at 5 m,
    // 47% at 10, 19% at 16, 7% at 25 (the consult's); a grenade 36% at 5 m,
    // 7% at 10, about 1% at 16.
    CHECK(FragmentChance(kMortarKg, 5.0f, 0.5f, false) == Approx(0.93f).margin(0.05f));
    CHECK(FragmentChance(kMortarKg, 10.0f, 0.5f, false) == Approx(0.47f).margin(0.07f));
    CHECK(FragmentChance(kMortarKg, 16.0f, 0.5f, false) == Approx(0.19f).margin(0.05f));
    CHECK(FragmentChance(kMortarKg, 25.0f, 0.5f, false) == Approx(0.07f).margin(0.04f));
    CHECK(FragmentChance(kGrenadeKg, 5.0f, 0.5f, false) == Approx(0.36f).margin(0.1f));
    CHECK(FragmentChance(kGrenadeKg, 10.0f, 0.5f, false) == Approx(0.07f).margin(0.03f));
    CHECK(FragmentChance(kGrenadeKg, 16.0f, 0.5f, false) < 0.03f);
    // A shell more, a shaped charge few
    CHECK(FragmentChance(kShellKg, 16.0f, 0.5f, false) > 0.5f);
    CHECK(FragmentChance(kRocketKg, 5.0f, 0.5f, true) < 0.15f);
    // monotone in distance
    float last = 1.0f;
    for (float d = 1.0f; d <= 40.0f; d += 1.0f)
    {
        const float p = FragmentChance(kMortarKg, d, 0.5f, false);
        CHECK(p <= last + 1e-6f);
        last = p;
    }
}

TEST_CASE("a hit point takes its vertices' mean, capped by the fragments", "[firespread][blast]")
{
    // N4: a mortar round 16.5 m from a fuel truck. The stock summed the
    // damage of every vertex of its tank's selection (here 10 at about
    // 16.5 m): 10 x (10 / 16.5)^4 x 40 / 28 = 1.9, over the 0.9 fuse.
    const int n = 10;
    const float d = 16.5f, val = 40.0f, armor = 20.0f * 1.4f;
    const float stockSum = n * val * StockShare(d, 10.0f) / armor;
    CHECK(stockSum >= 0.9f);
    const float mean = val * PartHitShare(StockShare(d, 10.0f), kMortarKg, d, false) / armor;
    CHECK(mean == Approx(stockSum / n).margin(1e-4f)); // the mean, under its fragments' cap here
    CHECK(mean < 0.25f);
    // Inside the round's range the stock gave full damage (an engine,
    // armour 24, 1.7 a round at 10 m): the fragments' cap halves it, and
    // at 5 m it is still a mobility kill.
    const float engine10 = val * PartHitShare(StockShare(10.0f, 10.0f), kMortarKg, 10.0f, false) / 24.0f;
    CHECK(engine10 < 0.9f);
    CHECK(engine10 > 0.5f);
    const float engine5 = val * PartHitShare(StockShare(5.0f, 10.0f), kMortarKg, 5.0f, false) / 24.0f;
    CHECK(engine5 >= 0.9f);
    // never more than the stock's own mean
    for (float x = 1.0f; x < 40.0f; x += 0.5f)
        CHECK(PartHitShare(StockShare(x, 10.0f), kMortarKg, x, false) <= StockShare(x, 10.0f) + 1e-6f);
}

TEST_CASE("a near blast's overpressure leaves the body standing", "[firespread][blast]")
{
    // close in, full; a grenade past 1.2 m, a mortar past 1.7 m falling as
    // the square of the distance
    CHECK(BlastStructuralShare(kGrenadeKg, 0.5f) == Approx(1.0f));
    CHECK(BlastStructuralShare(kMortarKg, 1.5f) == Approx(1.0f));
    CHECK(BlastStructuralShare(kMortarKg, 10.0f) < 0.05f);
    CHECK(BlastStructuralShare(kShellKg, 2.0f) == Approx(1.0f));
    // Five grenades 1 to 3 m from a 5 t truck: the stock's total damage per
    // grenade (DoDammage, the truck's sphere about 5 m, its centre 3.5 m
    // off: about 0.18) times the share at its nearest part (1.5 to 3 m)
    // stays well under a kill.
    float total = 0.0f;
    for (float nearM : {1.5f, 2.0f, 2.5f, 3.0f, 2.0f})
        total += 0.18f * BlastStructuralShare(kGrenadeKg, nearM);
    CHECK(total < 0.6f);
}

TEST_CASE("a fuel tank under a blast: holed often, alight rarely", "[firespread][blast]")
{
    const TankSpec truck = TankSpecOf(WreckClass::Truck);
    const TankSpec tanker = TankSpecOf(WreckClass::Tanker);
    const TankSpec car = TankSpecOf(WreckClass::Car);
    CHECK(truck.fuel == TankFuel::Diesel);
    CHECK(car.fuel == TankFuel::Petrol);
    CHECK(tanker.areaM2 > truck.areaM2);

    // N4, the fuel truck 16.5 m from a mortar round: its load tank holed
    // nearly always, alight seldom (the owner: usually the truck survives).
    const Odds n4 = TankOdds(tanker, kMortarKg, 16.5f, false);
    CHECK(n4.holed > 0.85f);
    CHECK(n4.burns < 0.15f);
    CHECK(n4.burns > 0.02f);
    // a diesel truck at 10 m: holed about half the time, alight under 2%
    const Odds t10 = TankOdds(truck, kMortarKg, 10.0f, false);
    CHECK(t10.holed == Approx(0.47f).margin(0.08f));
    CHECK(t10.burns < 0.02f);
    // at 25 m mostly untouched
    CHECK(TankOdds(tanker, kMortarKg, 25.0f, false).burns < 0.1f);
    // Five hand grenades 1.5 to 3 m from a 5 t truck's tank: about one in
    // ten burns (the consult: 3 to 8% for diesel; the brief: about 1 in 10)
    {
        ObjRand r(0xabcdefU);
        int burns = 0;
        const int trials = 20000;
        for (int t = 0; t < trials; ++t)
        {
            bool b = false;
            for (float d : {1.5f, 2.0f, 2.5f, 3.0f, 2.0f})
            {
                const TankRoll roll = RollTank(truck, kGrenadeKg, d, false, r.U(), r.U(), r.U());
                b = b || roll.outcome == TankOutcome::Now || roll.outcome == TankOutcome::Later;
            }
            burns += b ? 1 : 0;
        }
        const float p = static_cast<float>(burns) / trials;
        CHECK(p > 0.03f);
        CHECK(p < 0.15f);
    }
    // An AT rocket through the tank: holed for certain, a petrol car alight
    // most times
    const TankRoll jet = RollTank(car, kRocketKg, 1.0f, true, 0.5f, 0.5f, 0.5f);
    CHECK(jet.holeChance == Approx(1.0f));
    CHECK(TankBurnChance(car, kRocketKg, 1.0f, true) > 0.7f);
    // the outcomes' delays
    const TankRoll now = RollTank(truck, kGrenadeKg, 1.0f, false, 0.0f, 0.0f, 0.5f);
    CHECK(now.outcome == TankOutcome::Now);
    CHECK(now.delaySec >= kTankFuseMinSec);
    CHECK(now.delaySec <= kTankFuseMaxSec);
    const TankRoll later = RollTank(truck, kGrenadeKg, 1.0f, false, 0.0f, now.nowChance + 0.5f * now.lateChance, 0.5f);
    CHECK(later.outcome == TankOutcome::Later);
    CHECK(later.delaySec >= kTankLateMinSec);
    const TankRoll missed = RollTank(truck, kMortarKg, 30.0f, false, 0.99f, 0.0f, 0.0f);
    CHECK(missed.outcome == TankOutcome::Missed);
    CHECK(missed.delaySec < 0.0f);
}

TEST_CASE("a torn tank's fuel burns as a spray's fireball", "[firespread][blast]")
{
    // a car's 5 to 10 kg: 3 to 5 m across for 1 to 2 s
    for (float kg : {5.0f, 7.5f, 10.0f})
    {
        const lighting::Detonation d = lighting::SprayFireballFromFuel(kg);
        CHECK(2.0f * d.radius >= 3.0f);
        CHECK(2.0f * d.radius <= 5.0f);
        CHECK(d.burnTime >= 1.0f);
        CHECK(d.burnTime <= 2.0f);
        CHECK(d.deflagration);
        // several times smaller than the pressure vessel's
        CHECK(lighting::DeflagrationFromFuel(kg).radius > 2.0f * d.radius);
    }
    // a truck's 8 to 20 kg no more than about 6 m
    CHECK(2.0f * lighting::SprayFireballFromFuel(20.0f).radius < 6.5f);
    // a tanker's aerosolised load keeps the correlation (500 kg: 46 m)
    CHECK(2.0f * lighting::DeflagrationFromFuel(500.0f, 1000.0f).radius == Approx(46.0f).margin(1.0f));
}

TEST_CASE("a burst lights the grass by its charge and the day", "[firespread][blast]")
{
    // the reference day (6.5% dead fuel): a grenade 3%, a mortar 8%, a
    // 120 mm shell 15%; damp (13.5%) about a fifth of that
    CHECK(BlastGrassChance(kGrenadeKg, false, false, kBlastPigRef) == Approx(0.03f).margin(0.01f));
    CHECK(BlastGrassChance(kMortarKg, false, false, kBlastPigRef) == Approx(0.08f).margin(0.015f));
    CHECK(BlastGrassChance(kShellKg, false, false, kBlastPigRef) == Approx(0.17f).margin(0.04f));
    const float damp = std::pow((0.20f - 0.135f) / 0.17f, 1.5f);
    CHECK(BlastGrassChance(kMortarKg, false, false, damp) <
          0.3f * BlastGrassChance(kMortarKg, false, false, kBlastPigRef));
    CHECK(BlastGrassChance(kMortarKg, false, false, 0.0f) == 0.0f);
    CHECK(BlastGrassChance(kMortarKg, false, true, kBlastPigRef) > 0.8f);
    // the points: one to three round the scorch, now and then a fragment
    // further out; the same seed the same draws
    ObjRand r(1U);
    int fires = 0, points = 0, far = 0;
    for (int t = 0; t < 20000; ++t)
    {
        const BlastIgnitions b = BlastIgnitionDraws(kShellKg, false, false, 0.97f, r);
        if (b.n == 0)
            continue;
        ++fires;
        points += b.n;
        CHECK(b.n <= 3);
        for (int i = 0; i < b.n; ++i)
        {
            const float d = std::sqrt(b.dx[i] * b.dx[i] + b.dz[i] * b.dz[i]);
            CHECK(d <= kBlastHotMaxM * std::cbrt(kShellKg) + 1e-3f);
            far += d > kBlastRimPerS * std::cbrt(kShellKg) + 1e-3f ? 1 : 0;
            CHECK(b.delaySec[i] >= kBlastSmoulderMinSec);
            CHECK(b.delaySec[i] <= kBlastSmoulderMaxSec);
        }
    }
    CHECK(fires > 0);
    const float mean = static_cast<float>(points) / fires;
    CHECK(mean == Approx(1.45f).margin(0.15f));
    CHECK(static_cast<float>(far) / points == Approx(kBlastHotShare).margin(0.04f));
    CHECK(BlastSeed(10.0f, 20.0f, 5.0, 7U, 1U) == BlastSeed(10.0f, 20.0f, 5.0, 7U, 1U));
    CHECK(BlastSeed(10.0f, 20.0f, 5.0, 7U, 1U) != BlastSeed(10.0f, 20.0f, 5.0, 8U, 1U));
}

TEST_CASE("cook-off jets need a main gun's propellant", "[firespread][blast]")
{
    for (std::uint32_t seed = 1; seed <= 40; ++seed)
    {
        WreckConfig c;
        c.cls = WreckClass::Armour;
        c.ammo = true;
        // not keyed (the blast realism off): any ammunition, the old jets
        const WreckTimeline old = WreckTimelineOf(c, seed);
        CHECK(old.jets >= 3);
        CHECK(old.jets <= 6);
        CHECK(old.crackleEndSec == 0.0f);
        // a tank (T-72): 1 to 3 jets of 10 to 20 m, from 5 min on, and crackle
        c.keyed = true;
        c.propellant = true;
        c.smallArms = true;
        const WreckTimeline tank = WreckTimelineOf(c, seed);
        CHECK(tank.jets >= 1);
        CHECK(tank.jets <= 3);
        CHECK(tank.jetAt[0] >= 300.0f);
        for (int i = 0; i < tank.jets; ++i)
        {
            CHECK(tank.jetM[i] >= 10.0f);
            CHECK(tank.jetM[i] <= 20.0f);
        }
        CHECK(tank.crackleEndSec > 0.0f);
        // an M113 (a machine gun only): no jet, no blast, its rounds crackle
        c.propellant = false;
        const WreckTimeline m113 = WreckTimelineOf(c, seed);
        CHECK(m113.jets == 0);
        CHECK(m113.blasts == 0);
        CHECK(m113.bodyFlameM >= 3.0f);
        CHECK(m113.bodyFlameM <= 5.0f);
        CHECK(m113.crackleAt >= 180.0f);
        CHECK(m113.crackleAt <= 480.0f);
        CHECK(m113.crackleEndSec >= 1200.0f);
        CHECK(m113.cracklePeakPerMin >= kCracklePeakMin);
        CHECK(m113.cracklePeakPerMin <= kCracklePeakMax);
        const float mid = 0.5f * (m113.cracklePeakAt + m113.cracklePeakEnd);
        CHECK(WreckCrackleRate(m113, mid) * 60.0f == Approx(m113.cracklePeakPerMin));
        CHECK(WreckCrackleRate(m113, m113.crackleAt - 1.0f) == 0.0f);
        CHECK(WreckCrackleRate(m113, m113.crackleEndSec + 1.0f) == 0.0f);
        // keyed armour with nothing aboard: neither
        c.smallArms = false;
        const WreckTimeline empty = WreckTimelineOf(c, seed);
        CHECK(empty.jets == 0);
        CHECK(empty.crackleEndSec == 0.0f);
    }
}

TEST_CASE("an ammunition truck cooks off in a blast schedule", "[firespread][blast]")
{
    for (std::uint32_t seed = 1; seed <= 40; ++seed)
    {
        WreckConfig c;
        c.cls = WreckClass::Truck;
        const WreckTimeline plain = WreckTimelineOf(c, seed);
        c.keyed = true;
        c.ammoCargo = true;
        const WreckTimeline ammo = WreckTimelineOf(c, seed);
        // the rest of its timeline as a plain truck's
        CHECK(ammo.bodyFlameM == plain.bodyFlameM);
        CHECK(ammo.flameEndSec == plain.flameEndSec);
        CHECK(ammo.tyreCatchSec == plain.tyreCatchSec);
        CHECK(plain.blasts == 0);
        CHECK(ammo.ammoLoad);
        CHECK(ammo.blasts >= kAmmoBlastsMin);
        CHECK(ammo.blasts <= kAmmoBlastsMax);
        CHECK(ammo.blastAt[0] >= 300.0f);
        CHECK(ammo.blastAt[0] <= 1200.0f);
        for (int i = 1; i < ammo.blasts; ++i)
            CHECK(ammo.blastAt[i] > ammo.blastAt[i - 1]);
        for (int i = 0; i < ammo.blasts; ++i)
        {
            CHECK(ammo.blastKg[i] >= 0.5f);
            CHECK(ammo.blastKg[i] <= 50.0f);
        }
        CHECK(ammo.jets >= 3);
        CHECK(ammo.crackleEndSec > 0.0f);
        // keyed alone changes nothing for a plain truck
        c.ammoCargo = false;
        const WreckTimeline keyed = WreckTimelineOf(c, seed);
        CHECK(keyed.blasts == 0);
        CHECK(keyed.jets == 0);
        CHECK(keyed.bodyFlameM == plain.bodyFlameM);
        CHECK(keyed.smokeEndSec == plain.smokeEndSec);
    }
}
