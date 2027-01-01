#pragma once

// Blast realism (FIRE-SPREAD, GearUnclear/CWR#229 section 2, 2026-11-22): the
// pure laws a near blast follows with the fire lane on (BlastRealism,
// FireSpreadWorld.hpp). No engine state, so the unit tests drive them.
//   - fragments from a ground burst: how many strike a part of a vehicle and
//     go through it, by charge and distance (FragmentStrikes);
//   - a soft vehicle's hit points take the mean of their vertices' damage,
//     capped by the chance fragments reach the part (EntityAI::LocalHit);
//   - its whole body takes the blast's structural share, overpressure only
//     dishing sheet metal close in (BlastStructuralShare);
//   - its fuel tank is holed by a roll on the fragments, and a holed tank
//     catches now, later or never by its fuel (RollTank);
//   - a burst in dry grass lights one to three points round its scorch, now
//     and then a hot fragment further out (BlastIgnitionDraws).
// The numbers are the blast consult's (2026-11-22, squad-1122 ex): a Mott
// fragment spread, THOR-style perforation of 2 to 3 mm steel, Kingery-Bulmash
// overpressure, and ignition odds by fuel. Charges are the engine's own TNT
// kilograms (CombatLights.hpp DetonationFromAmmo: indirectHit x
// indirectHitRange / 480): a hand grenade 0.26 kg, a mortar round 0.83, a
// 120 mm HE shell 2.5, an AT rocket 0.78 (shaped).

#include <Poseidon/World/Simulation/FireObjects.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Poseidon::firespread
{

// ---- Charges ----
// TNT kg from the round's indirect hit and its range (as
// lighting::kChargeEnergyPerKg; a unit test holds them equal), at least
// kBlastMinKg. Under kBlastRealKg it is a bullet's splash, not a blast (a
// rifle round's 2 x 0.1, a 12.7 mm's 4 x 0.2: the stock's damage). A blast
// hit point damage only knows its indirect hit and range: a range under
// kShapedRangeM with an indirect hit of kShapedMinHit or more is a shaped
// charge (the HEAT rounds' 100 to 300 over 1 m, the rockets' 150 to 200 over
// 2.5 m; grenades 18 over 7, mortars 40 over 10, shells 90 to 150 over 8, a
// 23 mm cannon's 20 over 2).
constexpr float kBlastEnergyPerKg = 480.0f;
constexpr float kBlastMinKg = 0.02f, kBlastRealKg = 0.05f;
constexpr float kShapedRangeM = 3.0f, kShapedMinHit = 50.0f;
inline float BlastKg(float indirectHit, float indirectHitRange)
{
    return std::max(std::max(indirectHit, 0.0f) * std::max(indirectHitRange, 0.0f) / kBlastEnergyPerKg, kBlastMinKg);
}
inline bool BlastShaped(float indirectHit, float indirectHitRange)
{
    return indirectHitRange < kShapedRangeM && indirectHit >= kShapedMinHit;
}

// ---- Fragments ----
// Strikes a square metre facing the burst at d metres: c / d^2, c =
// kFragDensityK x kg^kFragDensityExp (a grenade's 32, a mortar's 140, a
// shell's 500: the share of a ground burst's 400, 800 and 3000 fragments that
// fly low and outward); a shaped charge throws few (kShapedFragShare of it).
// The share that goes through 2 to 3 mm of steel: exp(-(d / dp)^2), dp =
// kFragPenRefM x (kg / kFragPenRefKg)^kFragPenExp (a grenade's light pieces
// fade by 10 to 15 m, a mortar's and a shell's go through past 25 m).
constexpr float kFragDensityK = 170.0f, kFragDensityExp = 1.2f;
constexpr float kShapedFragShare = 0.06f;
constexpr float kFragPenRefM = 12.0f, kFragPenRefKg = 0.26f, kFragPenExp = 0.7f;
constexpr float kFragMinDistM = 0.5f;
inline float FragmentHitsPerM2(float kg, float distM, bool shaped)
{
    const float d = std::max(distM, kFragMinDistM);
    const float c = kFragDensityK * std::pow(std::max(kg, kBlastMinKg), kFragDensityExp);
    return c * (shaped ? kShapedFragShare : 1.0f) / (d * d);
}
inline float FragmentPenShare(float kg, float distM)
{
    const float dp = kFragPenRefM * std::pow(std::max(kg, kBlastMinKg) / kFragPenRefKg, kFragPenExp);
    const float q = std::max(distM, 0.0f) / dp;
    return std::exp(-q * q);
}
// The expected fragments that go through a part of areaM2 at d metres, and
// the chance at least one does (Poisson).
inline float FragmentStrikes(float kg, float distM, float areaM2, bool shaped)
{
    return FragmentHitsPerM2(kg, distM, shaped) * std::max(areaM2, 0.0f) * FragmentPenShare(kg, distM);
}
inline float FragmentChance(float kg, float distM, float areaM2, bool shaped)
{
    return 1.0f - std::exp(-FragmentStrikes(kg, distM, areaM2, shaped));
}

// ---- A soft vehicle's parts and body ----
// A hit point's share of the blast's damage: the stock's mean over its
// vertices (each the stock's full damage inside the blast's range and
// (range / d)^4 past it), at most its full damage times the chance a
// fragment goes through a part of kPartAreaM2 at its vertices' mean distance
// (an engine, a wheel, a radiator: about half a square metre). A mortar
// round at 10 m takes about half an engine's armour, at 16 m a sixth, at 25 m
// a twentieth (the consult: a mobility kill 35%, 15% and 5% of the time).
constexpr float kPartAreaM2 = 0.5f;
inline float PartHitShare(float stockMeanShare, float kg, float meanDistM, bool shaped)
{
    return std::min(std::max(stockMeanShare, 0.0f), FragmentChance(kg, meanDistM, kPartAreaM2, shaped));
}
// The body's share of the stock's total damage: overpressure dishes sheet
// metal within about kStructRadiusPerS x kg^(1/3) of the burst (a grenade's
// 1.2 m, a mortar's 1.7, a shell's 2.5) and falls as the square of the
// distance past it; d the nearest of its hit points' vertices. A near miss
// leaves the truck standing (the consult: never destroyed by a grenade's
// blast; a mortar round at 5 m 5%).
constexpr float kStructRadiusPerS = 1.8f;
inline float BlastStructuralShare(float kg, float nearestM)
{
    const float rs = kStructRadiusPerS * std::cbrt(std::max(kg, kBlastMinKg));
    const float d = std::max(nearestM, 0.0f);
    if (d <= rs)
        return 1.0f;
    const float q = rs / d;
    return q * q;
}

// ---- A fuel tank under a blast ----
// What a class's tank is (FireObjects.hpp WreckClass): its presented area
// (m^2: a car's under-floor tank, partly shielded, 0.1; a truck's saddle tank
// 0.5; a fuel truck's load tank 8) and its fuel (a car petrol, a truck and
// armour diesel, a fuel truck's load either: Mixed, between the two).
enum class TankFuel : std::uint8_t
{
    Diesel = 0,
    Petrol = 1,
    Mixed = 2,
};
struct TankSpec
{
    float areaM2 = 0.5f;
    TankFuel fuel = TankFuel::Diesel;
};
inline TankSpec TankSpecOf(WreckClass c, float sizeK = 1.0f)
{
    switch (c)
    {
        case WreckClass::Car:
            return {0.1f * std::clamp(sizeK, 0.3f, 1.0f), TankFuel::Petrol};
        case WreckClass::Tanker:
            return {8.0f, TankFuel::Mixed};
        default:
            return {0.5f, TankFuel::Diesel};
    }
}
// The chance a holed tank catches (by fuel: diesel, petrol, mixed): a hot
// fragment alone (kTankFragLight), the burst inside its fireball
// (kTankBallLight: within kTankBallReach of the fireball's 1.6 kg^(1/3) m), a
// shaped charge's jet through it (kTankJetLight: within kTankJetM), and later,
// from its spreading pool with nothing else alight (kTankLateLight). The
// consult's diesel 1 to 3%, 10 to 15%, 20 to 40%, 0 to 1%; petrol 10 to 20%,
// about 50%, 70 to 90%, 3 to 10%. Several holes in one blast do not add (its
// five grenades in 1 to 3 m: a diesel truck burns 3 to 8% of the time; the
// squad's brief: about one in ten).
constexpr float kTankFragLight[3] = {0.015f, 0.12f, 0.05f};
constexpr float kTankBallLight[3] = {0.04f, 0.4f, 0.15f};
constexpr float kTankJetLight[3] = {0.3f, 0.8f, 0.5f};
constexpr float kTankLateLight[3] = {0.005f, 0.06f, 0.03f};
constexpr float kTankBallReach = 1.3f, kTankJetM = 1.5f;
// A tank that catches now does so after kTankFuseMinSec to kTankFuseMaxSec
// (the stock's 2 to 20 s fuse, skewed short); later after kTankLateMinSec to
// kTankLateMaxSec (its pool spreading to something hot).
constexpr float kTankFuseMinSec = 2.0f, kTankFuseMaxSec = 20.0f;
constexpr float kTankLateMinSec = 60.0f, kTankLateMaxSec = 300.0f;
enum class TankOutcome : std::uint8_t
{
    Missed = 0, // no fragment went through
    Holed = 1,  // it leaks and does not catch
    Now = 2,    // it catches within seconds
    Later = 3,  // it catches in minutes
};
struct TankRoll
{
    float holeChance = 0.0f, nowChance = 0.0f, lateChance = 0.0f;
    TankOutcome outcome = TankOutcome::Missed;
    float delaySec = -1.0f; // when it catches (Now, Later)
};
// One blast's roll on a tank distM from the burst (its vertices' mean), with
// three draws u (0..1).
inline TankRoll RollTank(const TankSpec& s, float kg, float distM, bool shaped, float u1, float u2, float u3)
{
    TankRoll r;
    const int f = static_cast<int>(s.fuel);
    const bool jet = shaped && distM <= kTankJetM;
    const float ballR = 1.6f * std::cbrt(std::max(kg, kBlastMinKg)) * (shaped ? 0.75f : 1.0f);
    r.holeChance = jet ? 1.0f : FragmentChance(kg, distM, s.areaM2, shaped);
    r.nowChance = jet ? kTankJetLight[f] : (distM <= kTankBallReach * ballR ? kTankBallLight[f] : kTankFragLight[f]);
    r.lateChance = kTankLateLight[f];
    if (u1 >= r.holeChance)
        return r;
    r.outcome = TankOutcome::Holed;
    if (u2 < r.nowChance)
    {
        r.outcome = TankOutcome::Now;
        r.delaySec = kTankFuseMinSec + (kTankFuseMaxSec - kTankFuseMinSec) * u3 * u3;
    }
    else if (u2 < r.nowChance + r.lateChance)
    {
        r.outcome = TankOutcome::Later;
        r.delaySec = kTankLateMinSec + (kTankLateMaxSec - kTankLateMinSec) * u3;
    }
    return r;
}
// The chance a tank catches from one blast, all outcomes together.
inline float TankBurnChance(const TankSpec& s, float kg, float distM, bool shaped)
{
    const TankRoll r = RollTank(s, kg, distM, shaped, 2.0f, 2.0f, 0.0f);
    return r.holeChance * std::min(r.nowChance + r.lateChance, 1.0f);
}

// ---- Grass lit by a burst ----
// The chance a ground burst starts a fire at all in cured grass (the
// consult: 5 to 8% dead fuel moisture, a grenade 3%, a mortar round 8%, a
// 120 mm shell 15%; damp, 12 to 15%, about a fifth of that): kBlastLightK x
// kg^kBlastLightExp at the reference day's ember chance (kBlastPigRef, the
// fire's pig at 6.5%), times (pig / kBlastPigRef)^kBlastPigExp, at most
// kBlastLightMax; a shaped charge's kBlastShapedShare of it (HE is a poor
// igniter: its blast snuffs the flame; a jet less so). An incendiary
// (scripted) lights at kIncendiaryLight times the pig's share.
constexpr float kBlastLightK = 0.09f, kBlastLightExp = 0.75f, kBlastLightMax = 0.9f;
constexpr float kBlastPigRef = 0.708f, kBlastPigExp = 1.5f;
constexpr float kBlastShapedShare = 0.7f, kIncendiaryLight = 0.9f;
inline float BlastGrassChance(float kg, bool shaped, bool incendiary, float pig)
{
    const float day = std::pow(std::max(pig, 0.0f) / kBlastPigRef, kBlastPigExp);
    if (incendiary)
        return std::min(kIncendiaryLight * std::min(day, 1.1f), 0.97f);
    const float p =
        kBlastLightK * std::pow(std::max(kg, kBlastMinKg), kBlastLightExp) * (shaped ? kBlastShapedShare : 1.0f);
    return std::min(p * day, kBlastLightMax);
}
// Where it lights: one point (65%), two (25%) or three (10%; an incendiary
// two to four), on the scorch's rim (kBlastRimPerS x kg^(1/3): a grenade's
// 2.6 m, a mortar's 3.8, a shell's 5.4; half to all of it out), one point in
// ten instead a hot fragment kBlastHotMinM to kBlastHotMaxM out (times
// kg^(1/3)); each after a smoulder of kBlastSmoulderMinSec to
// kBlastSmoulderMaxSec (skewed short: 10 s to a few minutes). `chance`, when
// 0 or more, stands for BlastGrassChance (the ignite switch's: the cell's
// moisture and curing, FireSpreadWorld.cpp NotifyBlastAt).
constexpr int kBlastPointsMax = 4;
constexpr float kBlastRimPerS = 4.0f;
constexpr float kBlastHotShare = 0.1f, kBlastHotMinM = 10.0f, kBlastHotMaxM = 30.0f;
constexpr float kBlastSmoulderMinSec = 5.0f, kBlastSmoulderMaxSec = 120.0f;
struct BlastIgnitions
{
    int n = 0;
    float dx[kBlastPointsMax] = {}, dz[kBlastPointsMax] = {}, delaySec[kBlastPointsMax] = {};
};
inline BlastIgnitions BlastIgnitionDraws(float kg, bool shaped, bool incendiary, float pig, ObjRand& r,
                                         float chance = -1.0f)
{
    BlastIgnitions b;
    if (r.U() >= (chance >= 0.0f ? chance : BlastGrassChance(kg, shaped, incendiary, pig)))
        return b;
    const float u = r.U();
    b.n = incendiary ? 2 + static_cast<int>(u * 3.0f) : (u < 0.65f ? 1 : (u < 0.9f ? 2 : 3));
    b.n = std::min(b.n, kBlastPointsMax);
    const float s = std::cbrt(std::max(kg, kBlastMinKg));
    for (int i = 0; i < b.n; ++i)
    {
        const float a = 6.2831853f * r.U();
        const float far = r.U();
        const float d = far < kBlastHotShare && !incendiary
                            ? (kBlastHotMinM + (kBlastHotMaxM - kBlastHotMinM) * r.U()) * s
                            : kBlastRimPerS * s * (0.5f + 0.5f * r.U());
        b.dx[i] = d * std::cos(a);
        b.dz[i] = d * std::sin(a);
        const float w = r.U();
        b.delaySec[i] = kBlastSmoulderMinSec + (kBlastSmoulderMaxSec - kBlastSmoulderMinSec) * w * w;
    }
    return b;
}

// ---- Deterministic draws ----
// A seed from a blast's place (world x, z, a quarter metre), its time (ms)
// and the run's seed, so a run repeats with one run seed and no draw takes
// the game's own generators.
inline std::uint32_t BlastSeed(float x, float z, double timeSec, std::uint32_t runSeed, std::uint32_t salt)
{
    std::uint32_t h = static_cast<std::uint32_t>(static_cast<int>(std::floor(x * 4.0f))) * 0x8da6b343U;
    h ^= static_cast<std::uint32_t>(static_cast<int>(std::floor(z * 4.0f))) * 0xd8163841U;
    h ^= static_cast<std::uint32_t>(static_cast<long long>(std::floor(timeSec * 1000.0))) * 0xcb1ab31fU;
    h ^= runSeed * 0x9e3779b1U ^ salt;
    h ^= h >> 13;
    h *= 0x5bd1e995U;
    h ^= h >> 15;
    return h ? h : 1U;
}

} // namespace Poseidon::firespread
