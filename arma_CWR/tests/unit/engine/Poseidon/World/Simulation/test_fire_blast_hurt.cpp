// Blast realism 2 (FIRE-SPREAD, #229 gaps 8 and 9, 2026-11-24): the pure laws
// a near blast follows for men, armour and aircraft with the fire lane on
// (FireBlastHurt.hpp), against their game targets and the Remaster's CfgAmmo
// and armour values (GrenadeHand 18 x 7, MortarShell 40 x 10, Shell120 150 x
// 8; M113 armour 150, T-72 400, tracks 0.6 of it, UH-60 60).
#include <Poseidon/World/Simulation/FireBlastDamage.hpp>
#include <Poseidon/World/Simulation/FireBlastHurt.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace Poseidon::firespread;
using Catch::Approx;

namespace
{
const float kGrenadeKg = BlastKg(18.0f, 7.0f);
const float kMortarKg = BlastKg(40.0f, 10.0f);
const float kShellKg = BlastKg(150.0f, 8.0f);

struct ManOdds
{
    float killed = 0.0f, wounded = 0.0f, meanTotal = 0.0f;
};
ManOdds Odds(float kg, float d, ManStance s, float shield = 1.0f, float fragK = 1.0f, int trials = 20000)
{
    ObjRand r(0x51ed27U);
    int killed = 0, wounded = 0;
    double total = 0.0;
    for (int t = 0; t < trials; ++t)
    {
        const ManHurt h = ManBlastHurt(kg, d, s, shield, fragK, false, r);
        killed += h.total >= 1.0f ? 1 : 0;
        wounded += h.total > 0.0f ? 1 : 0;
        total += std::min(h.total, 1.0f);
    }
    return {static_cast<float>(killed) / trials, static_cast<float>(wounded) / trials,
            static_cast<float>(total / trials)};
}
} // namespace

TEST_CASE("blast2 overpressure follows Kinney and Graham for a surface burst", "[firespread][blast2]")
{
    // free air at the scaled distance: 1009 kPa at Z 1, 208 at 2, 82 at 3
    CHECK(BlastOverpressureKPa(1.0f / kSurfaceBurstK, 1.0f) == Approx(1008.8f).epsilon(0.01));
    CHECK(BlastOverpressureKPa(1.0f / kSurfaceBurstK, 2.0f) == Approx(207.9f).epsilon(0.01));
    CHECK(BlastOverpressureKPa(1.0f / kSurfaceBurstK, 3.0f) == Approx(82.3f).epsilon(0.01));
    // a grenade's wave: 575 kPa at 1 m, under 50 at 3
    CHECK(BlastOverpressureKPa(kGrenadeKg, 1.0f) == Approx(577.0f).epsilon(0.03));
    CHECK(BlastOverpressureKPa(kGrenadeKg, 3.0f) < 50.0f);
    // falls with distance, grows with charge
    CHECK(BlastOverpressureKPa(kShellKg, 2.0f) > BlastOverpressureKPa(kMortarKg, 2.0f));
    CHECK(BlastOverpressureKPa(kShellKg, 5.0f) < BlastOverpressureKPa(kShellKg, 2.0f));
}

TEST_CASE("blast2 a grenade's wave alone kills only within about a metre", "[firespread][blast2]")
{
    CHECK(ManWaveDamage(kGrenadeKg, 0.5f, ManStance::Standing, 1.0f) >= 1.0f);
    CHECK(ManWaveDamage(kGrenadeKg, 1.0f, ManStance::Standing, 1.0f) < 1.0f);
    CHECK(ManWaveDamage(kGrenadeKg, 2.0f, ManStance::Standing, 1.0f) == 0.0f);
    // a shell's within 2 m; behind a wall a third of it
    CHECK(ManWaveDamage(kShellKg, 1.5f, ManStance::Standing, 1.0f) >= 1.0f);
    CHECK(ManWaveDamage(kShellKg, 1.5f, ManStance::Standing, 0.0f) <
          ManWaveDamage(kShellKg, 1.5f, ManStance::Standing, 1.0f));
}

TEST_CASE("blast2 a grenade kills about half the men standing at 5 m and wounds half at 15 m", "[firespread][blast2]")
{
    const ManOdds at3 = Odds(kGrenadeKg, 3.0f, ManStance::Standing);
    const ManOdds at5 = Odds(kGrenadeKg, 5.0f, ManStance::Standing);
    const ManOdds at10 = Odds(kGrenadeKg, 10.0f, ManStance::Standing);
    const ManOdds at15 = Odds(kGrenadeKg, 15.0f, ManStance::Standing);
    CHECK(at3.killed > 0.95f);
    CHECK(at5.killed > 0.4f);
    CHECK(at5.killed < 0.65f);
    CHECK(at10.killed < 0.25f);
    CHECK(at15.wounded > 0.4f);
    CHECK(at15.wounded < 0.6f);
    CHECK(at15.killed < 0.1f);
}

TEST_CASE("blast2 lying prone roughly halves a grenade's kills and wounds", "[firespread][blast2]")
{
    const ManOdds stand5 = Odds(kGrenadeKg, 5.0f, ManStance::Standing);
    const ManOdds prone5 = Odds(kGrenadeKg, 5.0f, ManStance::Prone);
    const ManOdds stand10 = Odds(kGrenadeKg, 10.0f, ManStance::Standing);
    const ManOdds prone10 = Odds(kGrenadeKg, 10.0f, ManStance::Prone);
    CHECK(prone5.killed < 0.7f * stand5.killed);
    CHECK(prone10.wounded < 0.6f * stand10.wounded);
    // close in a prone man lies in the spray all the same
    CHECK(ManAreaM2(ManStance::Prone, 0.5f) == Approx(ManAreaM2(ManStance::Standing, 0.5f)));
    CHECK(ManAreaM2(ManStance::Prone, 5.0f) == Approx(kManAreaM2[2]));
}

TEST_CASE("blast2 full cover stops the fragments, leaving the bent wave", "[firespread][blast2]")
{
    const ManOdds open = Odds(kGrenadeKg, 3.0f, ManStance::Standing, 1.0f);
    const ManOdds wall = Odds(kGrenadeKg, 3.0f, ManStance::Standing, 0.0f);
    CHECK(open.killed > 0.95f);
    CHECK(wall.wounded == 0.0f);
    CHECK(ManWoundStrikes(kGrenadeKg, 3.0f, ManStance::Standing, 0.0f, 1.0f, false) == 0.0f);
}

TEST_CASE("blast2 bigger rounds kill further, a cook-off's rounds less than fired ones", "[firespread][blast2]")
{
    const ManOdds mortar10 = Odds(kMortarKg, 10.0f, ManStance::Standing);
    const ManOdds shell20 = Odds(kShellKg, 20.0f, ManStance::Standing);
    CHECK(mortar10.killed > 0.4f);
    CHECK(mortar10.killed < 0.65f);
    CHECK(shell20.killed > 0.35f);
    CHECK(shell20.killed < 0.6f);
    const ManOdds fired = Odds(5.0f, 15.0f, ManStance::Standing, 1.0f, 1.0f);
    const ManOdds cooked = Odds(5.0f, 15.0f, ManStance::Standing, 1.0f, kCookOffFragShare);
    CHECK(cooked.killed < fired.killed);
    // a 30 kg cluster of 1.5 kg rounds: twenty rounds' fragments at one
    // round's reach, not one 30 kg round's
    CHECK(ManWoundsPerM2(30.0f, 40.0f, 1.0f, kCookOffRoundKg) < ManWoundsPerM2(30.0f, 40.0f, 1.0f));
    CHECK(ManWoundsPerM2(3.0f, 10.0f, 1.0f, 3.0f) == Approx(ManWoundsPerM2(3.0f, 10.0f, 1.0f)));
    CHECK(ManWoundReachM(30.0f, kCookOffFragShare, kCookOffRoundKg) < ManWoundReachM(30.0f, kCookOffFragShare));
    // the men's reach past the stock's 4 ranges (28, 40 and 32 m)
    CHECK(ManWoundReachM(kGrenadeKg) == Approx(32.0f).margin(3.0f));
    CHECK(ManWoundReachM(kMortarKg) == Approx(56.0f).margin(5.0f));
    CHECK(ManWoundReachM(kShellKg) == Approx(82.0f).margin(8.0f));
    CHECK(ManWoundReachM(kGrenadeKg, 0.5f) < ManWoundReachM(kGrenadeKg));
}

TEST_CASE("blast2 a man's draws repeat with one seed and stay bounded", "[firespread][blast2]")
{
    ObjRand a(77U), b(77U);
    const ManHurt ha = ManBlastHurt(kMortarKg, 12.0f, ManStance::Crouching, 0.8f, 1.0f, false, a);
    const ManHurt hb = ManBlastHurt(kMortarKg, 12.0f, ManStance::Crouching, 0.8f, 1.0f, false, b);
    CHECK(ha.strikes == hb.strikes);
    CHECK(ha.total == hb.total);
    ObjRand c(5U);
    const ManHurt close = ManBlastHurt(kShellKg, 0.5f, ManStance::Standing, 1.0f, 1.0f, false, c);
    CHECK(close.strikes <= kManStrikesMax);
    CHECK(close.total <= 1.5f);
    for (const float v : close.region)
        CHECK(v <= 1.0f);
    ObjRand e(9U);
    CHECK(PoissonDraw(0.0f, e) == 0);
}

TEST_CASE("blast2 armour shrugs off near misses; tracks and contact charges do not", "[firespread][blast2]")
{
    const float m113Track = 0.6f * 150.0f, t72Track = 0.6f * 400.0f;
    // a mortar round a metre off breaks an M113's track, not a T-72's
    CHECK(ArmourPartHit(kMortarKg, 1.0f, m113Track) >= 0.9f);
    CHECK(ArmourPartHit(kMortarKg, 1.0f, t72Track) < 0.5f);
    // a shell a metre off breaks a T-72's; at 3 m a scratch
    CHECK(ArmourPartHit(kShellKg, 1.0f, t72Track) >= 0.9f);
    CHECK(ArmourPartHit(kShellKg, 3.0f, t72Track) < 0.15f);
    // a grenade only at contact
    CHECK(ArmourPartHit(kGrenadeKg, 2.0f, m113Track) < 0.1f);
    // the hull: a near miss nothing, a big charge at contact kills
    CHECK(ArmourHullShare(kShellKg, 3.0f, 400.0f) < 0.02f);
    CHECK(ArmourHullShare(10.0f, 0.2f, 400.0f) >= 1.0f);
    CHECK(ArmourHullShare(3.75f, 0.2f, 150.0f) >= 1.0f);
    CHECK(ArmourHullShare(kShellKg, 0.2f, 400.0f) == Approx(0.25f).epsilon(0.01));
    CHECK(ArmourHullShare(kGrenadeKg, 0.2f, 150.0f) < 0.1f);
    // fragments on the sights, capped a blast
    CHECK(ArmourOpticsHit(kShellKg, 0.5f, false) == Approx(kOpticsMax));
    CHECK(ArmourOpticsHit(kGrenadeKg, 15.0f, false) < 0.02f);
}

TEST_CASE("blast2 aircraft are fragment sensitive, rotors most", "[firespread][blast2]")
{
    const float uh60Rotor = 0.7f * 60.0f, uh60Tail = 0.5f * 60.0f, mi24Rotor = 0.7f * 100.0f;
    // a mortar round's fragments reach a UH-60's rotor at 20 m (about a
    // tenth), at 10 m most of it; a grenade's barely at 15 m
    CHECK(AirPartHit(kMortarKg, 20.0f, kAirRotorM2, false, uh60Rotor) > 0.05f);
    CHECK(AirPartHit(kMortarKg, 20.0f, kAirRotorM2, false, uh60Rotor) < 0.2f);
    CHECK(AirPartHit(kMortarKg, 10.0f, kAirRotorM2, false, uh60Rotor) > 0.6f);
    CHECK(AirPartHit(kGrenadeKg, 15.0f, kAirRotorM2, false, uh60Rotor) < 0.05f);
    // the stock's (range / d)^4 at 20 m from a mortar round is 0.06 of 40 / 42
    CHECK(AirPartHit(kMortarKg, 20.0f, kAirRotorM2, false, uh60Rotor) > 40.0f / uh60Rotor * std::pow(0.5f, 4.0f));
    // the main rotor's blades catch more than the tail's; a Mi-24's take less
    CHECK(AirPartHit(kMortarKg, 10.0f, kAirRotorM2, false, uh60Rotor) >
          AirPartHit(kMortarKg, 10.0f, kAirTailM2, false, uh60Tail));
    CHECK(AirPartHit(kMortarKg, 10.0f, kAirRotorM2, false, mi24Rotor) <
          AirPartHit(kMortarKg, 10.0f, kAirRotorM2, false, uh60Rotor));
    // the skin's wave share: full close in, falling as the square
    CHECK(AirSkinShare(kMortarKg, 1.0f) == 1.0f);
    CHECK(AirSkinShare(kMortarKg, 10.0f) < 0.1f);
}

TEST_CASE("blast2 a cook-off's range and hit keep its charge", "[firespread][blast2]")
{
    for (const float kg : {0.5f, 3.0f, 7.0f, 30.0f, 50.0f})
    {
        CHECK(BlastKg(CookOffHit(kg), CookOffRangeM(kg)) == Approx(kg).epsilon(1e-4));
        CHECK_FALSE(BlastShaped(CookOffHit(kg), CookOffRangeM(kg)));
    }
    CHECK(CookOffRangeM(5.0f) == Approx(8.55f).epsilon(0.01));
    CHECK(CookOffRangeM(0.01f) == kCookOffMinRangeM);
}

TEST_CASE("blast2 men keep the stock's ordinary blasts unless BLAST2MEN, a cook-off's never", "[firespread][blast2]")
{
    // (owner, 2026-11-25) the unit tests run without POSEIDON_XP_FIRESPREAD_BLAST2MEN
    CHECK_FALSE(BlastMen());
    CHECK_FALSE(MenLawFor(nullptr));
    BlastContext ordinary, cookOff;
    ordinary.hit = 18.0f;
    ordinary.range = 7.0f;
    cookOff = ordinary;
    cookOff.cookOff = true;
    CHECK_FALSE(MenLawFor(&ordinary));
    CHECK(MenLawFor(&cookOff) == BlastRealism2());
    // no scope, no man past the stock's reach
    CHECK_FALSE(BlastFarTarget(nullptr));
}
