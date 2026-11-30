#pragma once

// Blast realism 2 (FIRE-SPREAD, GearUnclear/CWR#229 gaps 8 and 9,
// 2026-11-24): the pure laws a near blast follows for men, armour and
// aircraft with the fire lane on (BlastRealism2, FireBlastDamage.hpp). No
// engine state, so the unit tests drive them. FireBlast.hpp holds the charges
// (BlastKg), the 2 to 3 mm steel fragment law and the soft vehicles' laws.
//   - the blast wave: peak incident overpressure of a surface burst by scaled
//     distance (Kinney and Graham 1985, the charge doubled less the ground's
//     losses: 1.8 W), BlastOverpressureKPa;
//   - men: wounding fragments by charge, distance, stance and cover, each
//     strike landing on a body region, plus the blast wave close in
//     (ManBlastHurt);
//   - armour: a closed hull shrugs off the wave; tracks, the engine deck,
//     the gun and turret take a contact law by the part's armour, sights and
//     fittings take fragments, a big charge at contact still disables
//     (ArmourPartHit, ArmourHullShare);
//   - aircraft: thin skin, every part fragment sensitive (AirPartShare,
//     AirSkinShare);
//   - a cook-off blast: its range and hit for the engine's damage pass
//     (CookOffRangeM).
// The numbers are game targets, fitted to the commonly published headline
// figures (a hand grenade kills about half the men standing at 5 m and wounds
// about half at 15 m; prone roughly halves both) and to the stock CfgAmmo and
// armour values of the Remaster's config, not detailed injury data. The
// squad's blast consult (2026-11-24) declined to give injury data, so every
// constant below is a tuning knob, not a measured value.

#include <Poseidon/World/Simulation/FireBlast.hpp>
#include <Poseidon/World/Simulation/FireObjects.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Poseidon::firespread
{

// ---- The blast wave ----
// Peak incident overpressure (kPa) of a surface burst of kg TNT at distM:
// Kinney and Graham's free-air fit at the scaled distance Z = d / (1.8
// kg)^(1/3) (a 0.26 kg grenade 575 kPa at 1 m, 116 at 2, 48 at 3; a 2.5 kg
// shell 660 at 2 m, 81 at 5).
constexpr float kSurfaceBurstK = 1.8f, kAmbientKPa = 101.325f;
constexpr float kBlastMinZ = 0.05f;
inline float BlastOverpressureKPa(float kg, float distM)
{
    const float w = kSurfaceBurstK * std::max(kg, kBlastMinKg);
    const float z = std::max(distM / std::cbrt(w), kBlastMinZ);
    const float a = z / 4.5f, b = z / 0.048f, c = z / 0.32f, e = z / 1.35f;
    return kAmbientKPa * 808.0f * (1.0f + a * a) / std::sqrt((1.0f + b * b) * (1.0f + c * c) * (1.0f + e * e));
}

// ---- Men ----
// How a man stands (Man::GetActUpDegree): his presented area to a burst on
// the ground (m^2), the share of his wounds by region (head, body, hands,
// legs) and how much of the wave he takes. Exposed: a crewman standing in
// an open hatch (head and shoulders).
enum class ManStance : std::uint8_t
{
    Standing = 0,
    Crouching = 1,
    Prone = 2,
    Exposed = 3,
};
enum class ManRegion : std::uint8_t
{
    Head = 0,
    Body = 1,
    Hands = 2,
    Legs = 3,
};
constexpr int kManRegions = 4;
constexpr float kManAreaM2[4] = {0.7f, 0.45f, 0.2f, 0.25f};
constexpr float kManRegionShare[4][kManRegions] = {
    {0.08f, 0.37f, 0.22f, 0.33f}, // standing
    {0.10f, 0.40f, 0.25f, 0.25f}, // crouching
    {0.30f, 0.40f, 0.20f, 0.10f}, // prone (the head toward the burst)
    {0.40f, 0.45f, 0.15f, 0.00f}, // in a hatch
};
constexpr float kManWaveShare[4] = {1.0f, 1.0f, 0.75f, 1.0f};
// A prone man close to the burst is inside its spray (his whole length in
// it): his area grows back to a standing man's within kProneCloseM of it.
constexpr float kProneCloseM = 3.0f, kProneFarM = 1.0f;
inline float ManAreaM2(ManStance s, float distM)
{
    const float a = kManAreaM2[static_cast<int>(s)];
    if (s != ManStance::Prone)
        return a;
    const float k = std::clamp((kProneCloseM - distM) / (kProneCloseM - kProneFarM), 0.0f, 1.0f);
    return a + (kManAreaM2[0] - a) * k;
}
// Wounding fragments a square metre facing the burst at d metres:
// kManWoundK x kg^1.2 / d^2 (the steel law's charge scaling, FireBlast.hpp
// FragmentHitsPerM2, with the many light pieces that wound a man and stop on
// 2 mm of steel), their speed bleeding off as exp(-(d / dw)^2), dw =
// kManWoundRefM x (kg / 0.26)^kManWoundExp (a grenade's 25 m, a mortar
// round's 40, a shell's 62); fragK the casing's share (1 a fired round, less
// for a round cooking off in a fire, which breaks up or burns rather than
// detonates, and for one inside an armoured hull). roundKg (0: kg) is one
// round's charge when kg is a cluster of them going off together: each
// round's fragments, so kg / roundKg times one round's at its reach.
constexpr float kManWoundK = 1600.0f, kManWoundRefM = 25.0f, kManWoundExp = 0.4f;
constexpr float kManMinDistM = 0.5f;
inline float ManWoundsPerM2(float kg, float distM, float fragK, float roundKg = 0.0f)
{
    const float d = std::max(distM, kManMinDistM);
    const float k = std::max(kg, kBlastMinKg);
    const float r = roundKg > 0.0f ? std::clamp(roundKg, kBlastMinKg, k) : k;
    const float dw = kManWoundRefM * std::pow(r / kFragPenRefKg, kManWoundExp);
    const float q = d / dw;
    return kManWoundK * (k / r) * std::pow(r, kFragDensityExp) / (d * d) * std::exp(-q * q) * std::max(fragK, 0.0f);
}
// The expected wounding strikes on a man (shield: the stock's line of sight
// share, 0 behind full cover; a shaped charge's few fragments as the steel law's).
inline float ManWoundStrikes(float kg, float distM, ManStance s, float shield, float fragK, bool shaped,
                             float roundKg = 0.0f)
{
    return ManWoundsPerM2(kg, distM, fragK, roundKg) * (shaped ? kShapedFragShare : 1.0f) * ManAreaM2(s, distM) *
           std::clamp(shield, 0.0f, 1.0f);
}
// Where the strikes stop being worth a look (a standing man's 0.05 expected
// strikes): the damage pass's reach for men (a grenade's 32 m, a mortar
// round's 56, a shell's 82).
constexpr float kManReachStrikes = 0.05f, kManReachMaxM = 150.0f;
inline float ManWoundReachM(float kg, float fragK = 1.0f, float roundKg = 0.0f)
{
    float lo = 1.0f, hi = kManReachMaxM;
    if (ManWoundStrikes(kg, hi, ManStance::Standing, 1.0f, fragK, false, roundKg) >= kManReachStrikes)
        return hi;
    if (ManWoundStrikes(kg, lo, ManStance::Standing, 1.0f, fragK, false, roundKg) < kManReachStrikes)
        return lo;
    for (int i = 0; i < 24; ++i)
    {
        const float m = 0.5f * (lo + hi);
        (ManWoundStrikes(kg, m, ManStance::Standing, 1.0f, fragK, false, roundKg) >= kManReachStrikes ? lo : hi) = m;
    }
    return hi;
}
// The wave's damage to a man (the engine's total, 1 dead): nothing under
// kWaveHurtKPa, dead at kWaveDeadKPa (a grenade's wave alone kills within
// about 0.7 m, a shell's within 2 m, a 30 kg cluster's within 5 m); behind
// cover he still takes kWaveCoverShare of it (it bends round walls).
constexpr float kWaveHurtKPa = 150.0f, kWaveDeadKPa = 800.0f, kWaveCoverShare = 0.35f;
inline float ManWaveDamage(float kg, float distM, ManStance s, float shield)
{
    const float cover = kWaveCoverShare + (1.0f - kWaveCoverShare) * std::clamp(shield, 0.0f, 1.0f);
    const float p = BlastOverpressureKPa(kg, distM) * cover * kManWaveShare[static_cast<int>(s)];
    return std::clamp((p - kWaveHurtKPa) / (kWaveDeadKPa - kWaveHurtKPa), 0.0f, 1.5f);
}
// One wounding strike on a region: the chance it kills outright, else the
// damage it adds to the man's total (lo to hi) and to its region's hit point
// (kRegionHitK times that, a hand's or a leg's at least kLimbHitMin: a leg
// fragment lames him).
constexpr float kStrikeKill[kManRegions] = {0.35f, 0.12f, 0.0f, 0.02f};
constexpr float kStrikeLo[kManRegions] = {0.10f, 0.04f, 0.02f, 0.02f};
constexpr float kStrikeHi[kManRegions] = {0.30f, 0.16f, 0.08f, 0.08f};
constexpr float kRegionHitK = 2.0f, kLimbHitMin = 0.15f, kLimbHitMax = 0.5f;
constexpr int kManStrikesMax = 40;
struct ManHurt
{
    float strikesMean = 0.0f; // the expected strikes
    int strikes = 0;          // drawn
    bool killed = false;      // a strike killed outright, or the wave did
    float total = 0.0f;       // damage to add to the man's total
    float wave = 0.0f;        // the wave's part of it
    float region[kManRegions] = {};
};
// A Poisson draw (Knuth under 30, else a normal), at most kManStrikesMax.
inline int PoissonDraw(float mean, ObjRand& r)
{
    if (!(mean > 0.0f))
        return 0;
    if (mean >= 30.0f)
        return std::clamp(static_cast<int>(std::lround(mean + std::sqrt(mean) * r.N())), 0, kManStrikesMax);
    const float t = std::exp(-mean);
    int k = 0;
    for (float p = r.U(); p > t && k < kManStrikesMax; p *= r.U())
        ++k;
    return k;
}
inline ManHurt ManBlastHurt(float kg, float distM, ManStance s, float shield, float fragK, bool shaped, ObjRand& r,
                            float roundKg = 0.0f)
{
    ManHurt h;
    h.strikesMean = ManWoundStrikes(kg, distM, s, shield, fragK, shaped, roundKg);
    h.wave = ManWaveDamage(kg, distM, s, shield);
    h.total = h.wave;
    h.region[static_cast<int>(ManRegion::Body)] = h.wave;
    h.killed = h.wave >= 1.0f;
    h.strikes = PoissonDraw(h.strikesMean, r);
    const float* share = kManRegionShare[static_cast<int>(s)];
    for (int i = 0; i < h.strikes; ++i)
    {
        const float u = r.U();
        int g = 0;
        for (float c = share[0]; u > c && g < kManRegions - 1; c += share[g])
            ++g;
        if (r.U() < kStrikeKill[g])
        {
            h.killed = true;
            h.total += 1.0f;
            h.region[g] = 1.0f;
            continue;
        }
        const float add = kStrikeLo[g] + (kStrikeHi[g] - kStrikeLo[g]) * r.U();
        h.total += add;
        const bool limb = g == static_cast<int>(ManRegion::Hands) || g == static_cast<int>(ManRegion::Legs);
        h.region[g] += limb ? kLimbHitMin + (kLimbHitMax - kLimbHitMin) * r.U() : kRegionHitK * add;
    }
    for (float& v : h.region)
        v = std::min(v, 1.0f);
    h.total = std::min(h.total, 1.5f);
    return h;
}

// ---- Armour (tanks and APCs) ----
// A closed hull: the wave does not reach the crew and barely dents the hull.
// A part (a track, the engine deck, the turret ring, the gun) takes kg /
// (kArmourPartKgPerArmour x its per-vertex armour) times the contact falloff
// min(1, (r0 / d)^3), r0 = kArmourContactPerS x kg^(1/3) (a grenade's 0.38
// m, a mortar round's 0.56, a shell's 0.81): a mortar round at a metre breaks
// an M113's track, a shell at a metre a T-72's, a grenade only at contact.
// The hull's total: kg / (kArmourHullKgPerArmour x its armour) at its
// nearest point, so a 10 kg charge on a T-72 or 3.75 kg on an M113 at
// contact kills it, a shell at contact does 0.25 and 0.67 of it, a near miss
// nothing. Sights, periscopes and the machine gun take fragments (the steel
// law at kOpticsAreaM2, kOpticsPerStrike each, at most kOpticsMax a blast)
// on the gun's and turret's hit points. A shaped charge is its jet's (the
// stock's law: its indirect hit is the jet's damage behind the armour).
constexpr float kArmourPartKgPerArmour = 0.0018f, kArmourHullKgPerArmour = 0.025f;
constexpr float kArmourContactPerS = 0.6f;
constexpr float kOpticsAreaM2 = 0.3f, kOpticsPerStrike = 0.08f, kOpticsMax = 0.5f;
inline float ArmourContactFall(float kg, float distM)
{
    const float r0 = kArmourContactPerS * std::cbrt(std::max(kg, kBlastMinKg));
    const float d = std::max(distM, 0.0f);
    if (d <= r0)
        return 1.0f;
    const float q = r0 / d;
    return q * q * q;
}
inline float ArmourPartHit(float kg, float distM, float perVertexArmour)
{
    return std::max(kg, 0.0f) / (kArmourPartKgPerArmour * std::max(perVertexArmour, 1.0f)) *
           ArmourContactFall(kg, distM);
}
inline float ArmourHullShare(float kg, float nearestM, float armour)
{
    return std::max(kg, 0.0f) / (kArmourHullKgPerArmour * std::max(armour, 1.0f)) * ArmourContactFall(kg, nearestM);
}
inline float ArmourOpticsHit(float kg, float distM, bool shaped)
{
    return std::min(kOpticsPerStrike * FragmentStrikes(kg, distM, kOpticsAreaM2, shaped), kOpticsMax);
}

// ---- Aircraft and helicopters ----
// Thin skin, every part fragment sensitive: a part takes kAirHitPerStrike for
// each fragment expected through it (the steel law; areas: a main rotor's
// blades kAirRotorM2, a tail rotor's kAirTailM2, an engine kAirEngineM2, the
// rest kPartAreaM2), scaled by its per-vertex armour against a UH-60 main
// rotor's (kAirArmourRef), so a mortar round's fragments reach a rotor at 20
// m (0.1 of it), at 10 m most of it; close in, the stock's damage on thin
// skin. The airframe's total: the stock's times the wave's share on thin
// skin (kSkinRadiusPerS: a grenade's 1.7 m, a mortar round's 2.5, a shell's
// 3.5, falling as the square past it).
constexpr float kAirRotorM2 = 2.0f, kAirTailM2 = 0.4f, kAirEngineM2 = 0.6f;
constexpr float kAirHitPerStrike = 0.35f, kAirArmourRef = 42.0f;
constexpr float kSkinRadiusPerS = 2.6f;
inline float AirPartHit(float kg, float distM, float areaM2, bool shaped, float perVertexArmour)
{
    return kAirHitPerStrike * FragmentStrikes(kg, distM, areaM2, shaped) * kAirArmourRef /
           std::max(perVertexArmour, 1.0f);
}
inline float AirSkinShare(float kg, float nearestM)
{
    const float rs = kSkinRadiusPerS * std::cbrt(std::max(kg, kBlastMinKg));
    const float d = std::max(nearestM, 0.0f);
    if (d <= rs)
        return 1.0f;
    const float q = rs / d;
    return q * q;
}

// ---- A cook-off blast for the damage pass ----
// The range a cook-off's kg is given for the stock's damage to what has no
// law of its own (houses, trees, cars by FireBlast.hpp's law): kCookOffRangePerS
// x kg^(1/3) (0.5 kg 4 m, 5 kg 8.5 m, 30 kg 15.5 m), and the indirect hit
// that keeps BlastKg = kg. An ammunition truck's rounds cooking off throw
// kCookOffFragShare of a fired round's fragments; armour's HE rounds going
// off inside its hull kArmourCookOffFragShare; a blast of more than
// kCookOffRoundKg is a cluster of rounds that size (ManWoundsPerM2 roundKg).
constexpr float kCookOffRangePerS = 5.0f, kCookOffMinRangeM = 3.0f, kCookOffRoundKg = 1.5f;
constexpr float kCookOffFragShare = 0.5f, kArmourCookOffFragShare = 0.2f;
inline float CookOffRangeM(float kg)
{
    return std::max(kCookOffRangePerS * std::cbrt(std::max(kg, kBlastMinKg)), kCookOffMinRangeM);
}
inline float CookOffHit(float kg)
{
    return std::max(kg, kBlastMinKg) * kBlastEnergyPerKg / CookOffRangeM(kg);
}

} // namespace Poseidon::firespread
