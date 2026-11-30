#pragma once

// Fires that rounds start (FIRE-SPREAD gap 1, squad-1122 ign, 2026-11-24):
// the pure laws behind POSEIDON_XP_FIRESPREAD_IGNITE (FireSpreadWorld.hpp
// IgniteSources). No engine state, so the unit tests drive them.
//   - a tracer that comes to rest in fine fuel while its trace still burns
//     (RoundChance): the world's ember chance on the cell's dead fine fuel
//     times a small per round constant, a 7.62 mm's and a 12.7 mm's;
//   - an incendiary bullet's flash (an API round: RoundChance's apiK), a
//     tenth of a tracer;
//   - an illumination flare that lands still burning (FlareChance): close
//     to certain in dry grass, by its seconds left and whether the grass can
//     carry a fire at all;
//   - the share of a point that takes it: the cell's burnable cover, its
//     fuel (grass, litter, brush) and the grass's curing (PointReceptive),
//     so a green field rarely catches.
// Which rounds are tracers comes from the data: a shotBullet whose realistic
// mode tracer colour (CfgAmmo tracerColorR) is visible (the stock's machine
// gun belts' 0.04 against the rifles' 0.005), or CfgAmmo udTracer (the share
// of rounds that are tracers, 0 none); CfgAmmo udIncendiary 1 marks an
// incendiary (a burst lights as NotifyBlastAt's incendiary, a bullet as an
// API round, a smoke shell where it lands).
// The numbers are the ign consult's (2026-11-24, squad-1122 ign\consult.txt):
// trace burn times from the rounds' manuals (M62 2.2 s, T-46 3 s, M17 5 s,
// BZT-44 3 s), per round odds as engineering estimates checked against range
// fire experience (a dry day: one fire per 50 to 200 tracers into grass; a
// damp morning one per 300 to 1000), the curing threshold after Cruz et al.
// 2015.

#include <Poseidon/World/Simulation/FireSpread.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Poseidon::firespread
{

// ---- What a round is ----
// A shotBullet is a tracer when its realistic mode tracer colour's alpha
// (PackedColor A8, 0..255) is at least kTracerAlphaMinA8: the stock's
// machine gun rounds (Bullet7_6, Bullet12_7 and their sides) carry 0.04
// (10), the rifles' and the snipers' 0.005 (1), so only the belts count; and
// the colour shown in cadet mode, a visual aid, never does. Of a belt's
// rounds kTracerBeltShare are tracers (a 4 to 1 belt: four ball, then a
// tracer, TracerInBelt; the stock game draws every round as one). A bullet's
// splash from kBulletBlastHit indirect hit up is a
// burst (NotifyExplosion's threshold: the 23 and 30 mm cannon), which the
// blast's law lights instead. kTracerHeavyHit and up is a heavy machine
// gun's round (Bullet12_7's 13 against the 7.62 mm's 8 and 9).
constexpr int kTracerAlphaMinA8 = 5;
constexpr float kTracerBeltShare = 0.2f;
constexpr float kBulletBlastHit = 8.0f;
constexpr float kTracerHeavyHit = 12.0f;
// Its trace burns kTraceLightSec (a 7.62 mm's, M62 2.2 s and T-46 3 s) or
// kTraceHeavySec (a 12.7 mm's, M17 5 s and BZT-44 3 s) from the muzzle; in
// the last kTraceFadeSec it weakens (the chance times the seconds left over
// it), after it nothing. A tracer at rest in continuous cured grass lights it
// at kTracer*K times the ember chance (FireSpread.hpp EmberIgnitionChance:
// most rounds bury in the soil, break up or skip away, and the few that rest
// burning in the bed almost always light dry grass), plus a floor (a 2000 C
// flame, more than an ember) kept to kTracerFloorFullM moisture and gone by
// kTracerFloorGoneM. The consult's own table (0.03 and 0.08) sits at the
// edge of its own range check (one fire per one to four 200 round belts on a
// dry day, 40 to 160 tracers); half of it puts the dry day (5%) in the middle
// of that check: one fire per about 80 tracers of a 7.62 mm, 30 of a 12.7 mm.
// An incendiary bullet's flash (milliseconds; often no function in soft
// soil): kApi*K times the ember chance.
constexpr float kTraceLightSec = 2.5f, kTraceHeavySec = 4.0f, kTraceFadeSec = 0.6f;
constexpr float kTracerLightK = 0.015f, kTracerHeavyK = 0.04f;
constexpr float kTracerLightFloor = 0.001f, kTracerHeavyFloor = 0.002f;
constexpr float kTracerFloorFullM = 0.20f, kTracerFloorGoneM = 0.25f;
constexpr float kApiLightK = 0.002f, kApiHeavyK = 0.005f;

struct RoundFire
{
    float tracerShare = 0.0f; // the share of its rounds that are tracers
    float traceSec = 0.0f;    // the trace's burn from the muzzle (s)
    float traceK = 0.0f, traceFloor = 0.0f;
    float apiK = 0.0f;       // an incendiary bullet's flash
    bool incendiary = false; // CfgAmmo udIncendiary 1
    bool burst = false;      // a burst's splash (the blast's law), not a bullet's
};
// A round from its config: a shotBullet or not, its hit and indirect hit, its
// realistic tracer colour's alpha, CfgAmmo udTracer and udIncendiary (under 0:
// not set).
inline RoundFire RoundFireOf(bool bullet, float hit, float indirectHit, int tracerAlphaRA8, float udTracer,
                             float udIncendiary)
{
    RoundFire f;
    f.incendiary = udIncendiary > 0.0f;
    f.burst = !bullet || indirectHit >= kBulletBlastHit;
    if (f.burst)
        return f;
    const bool heavy = hit >= kTracerHeavyHit;
    f.tracerShare =
        udTracer >= 0.0f ? std::min(udTracer, 1.0f) : (tracerAlphaRA8 >= kTracerAlphaMinA8 ? kTracerBeltShare : 0.0f);
    if (f.tracerShare > 0.0f)
    {
        f.traceSec = heavy ? kTraceHeavySec : kTraceLightSec;
        f.traceK = heavy ? kTracerHeavyK : kTracerLightK;
        f.traceFloor = heavy ? kTracerHeavyFloor : kTracerLightFloor;
    }
    if (f.incendiary)
        f.apiK = heavy ? kApiHeavyK : kApiLightK;
    return f;
}

// ---- Which rounds of a belt are tracers ----
// A belt of tracerShare tracers is loaded as a steady rhythm, not at random:
// every TracerEvery-th round (5 for a 4 to 1 belt, 1 when every round is one,
// 0 none). Rounds are counted from 0 per shooter and ammunition as they are
// fired (ShotBullet), so round n is a tracer when TracerInBelt: the four
// ball rounds come first, then the tracer.
inline int TracerEvery(float tracerShare)
{
    if (!(tracerShare > 0.0f))
        return 0;
    if (tracerShare >= 1.0f)
        return 1;
    return std::max(1, static_cast<int>(std::lround(1.0f / tracerShare)));
}
inline bool TracerInBelt(float tracerShare, std::uint32_t n)
{
    const int k = TracerEvery(tracerShare);
    return k > 0 && n % static_cast<std::uint32_t>(k) == static_cast<std::uint32_t>(k - 1);
}

// ---- The fuel a round rests in ----
enum class PointFuel : std::uint8_t
{
    None = 0,
    Grass = 1,  // Anderson 1 to 3
    Brush = 2,  // 4 to 7: only through its dead grass and litter underneath
    Litter = 3, // 8 to 13
};
inline PointFuel PointFuelOf(int model)
{
    if (model >= 1 && model <= 3)
        return PointFuel::Grass;
    if (model >= 4 && model <= 7)
        return PointFuel::Brush;
    if (model >= 8 && model <= 13)
        return PointFuel::Litter;
    return PointFuel::None;
}
// Against continuous cured grass: litter kLitterPointShare (a slower start),
// brush kBrushPointShare (live foliage never takes a tracer).
constexpr float kLitterPointShare = 0.7f, kBrushPointShare = 0.3f;
inline float PointFuelShare(PointFuel f)
{
    switch (f)
    {
        case PointFuel::Grass:
            return 1.0f;
        case PointFuel::Litter:
            return kLitterPointShare;
        case PointFuel::Brush:
            return kBrushPointShare;
        default:
            return 0.0f;
    }
}
// Grass curing (0..1): no point start under kCuringIgniteMin cured (a green
// field), full at 1: clamp((c - kCuringIgniteMin) / (1 - kCuringIgniteMin))^1.5
// (0.15 at half cured, 0.43 at 0.7), never under `floor` (a flare dries the
// grass round it: kFlareCuringFloor; white phosphorus and napalm
// kIncendiaryCuringFloor).
constexpr float kCuringIgniteMin = 0.3f;
constexpr float kFlareCuringFloor = 0.1f, kIncendiaryCuringFloor = 0.15f;
inline float CuringIgniteFactor(float curing, float floor = 0.0f)
{
    const float q = std::clamp((curing - kCuringIgniteMin) / (1.0f - kCuringIgniteMin), 0.0f, 1.0f);
    return std::max(std::pow(q, 1.5f), std::clamp(floor, 0.0f, 1.0f));
}
// The share of rounds coming to rest at a point that rest in fuel that can
// take them: its burnable cover times its fuel's share, a grass's times its
// curing.
inline float PointReceptive(int model, float cover, float curing, float curingFloor = 0.0f)
{
    const PointFuel f = PointFuelOf(model);
    const float c = f == PointFuel::Grass ? CuringIgniteFactor(curing, curingFloor) : 1.0f;
    return std::clamp(cover, 0.0f, 1.0f) * PointFuelShare(f) * c;
}

// ---- A round at rest ----
// A tracer's chance in continuous cured grass (receptive 1) that can carry a
// fire (FuelCarry 1), flightSec after it left the muzzle (under 0: not
// known, as a burning trace).
inline float TracerChance(const RoundFire& f, float m1h, float flightSec)
{
    if (f.traceSec <= 0.0f)
        return 0.0f;
    const float left = flightSec < 0.0f ? f.traceSec : f.traceSec - flightSec;
    const float fade = std::clamp(left / kTraceFadeSec, 0.0f, 1.0f);
    if (fade <= 0.0f)
        return 0.0f;
    const float floorShare =
        std::clamp((kTracerFloorGoneM - m1h) / (kTracerFloorGoneM - kTracerFloorFullM), 0.0f, 1.0f);
    return (f.traceK * EmberIgnitionChance(m1h) + f.traceFloor * floorShare) * fade;
}
// How much of a tracer's chance a round carries: kRoundTracer for one
// marked a tracer as it was fired (ShotBullet, TracerInBelt), kRoundBall for
// a belt's ball round, kRoundUnknown when it is not known (no shot: a
// server's copy of another machine's shot already gone), which counts the
// belt's share (the same fires a belt on average).
constexpr float kRoundTracer = 1.0f, kRoundBall = 0.0f, kRoundUnknown = -1.0f;
inline float TracerWeight(const RoundFire& f, float round)
{
    return round < 0.0f ? f.tracerShare : (f.tracerShare > 0.0f ? std::min(round, 1.0f) : 0.0f);
}
// A round of this ammunition at rest at a point of that receptive share
// (PointReceptive times FuelCarry): its trace's (a tracer at full, a ball
// round none) and its incendiary flash's chances.
inline float RoundChance(const RoundFire& f, float m1h, float flightSec, float receptive, float round = kRoundUnknown)
{
    const float p = TracerWeight(f, round) * TracerChance(f, m1h, flightSec) + f.apiK * EmberIgnitionChance(m1h);
    return std::clamp(p * std::clamp(receptive, 0.0f, 1.0f), 0.0f, 1.0f);
}
// Its most at any point and moisture: one draw against it settles nearly
// every round before the world is asked anything (FireSpreadWorld.cpp
// NotifyRound: a belt's ball rounds draw nothing, and under sustained fire
// about 1 round in 300 of a 7.62 mm belt looks up its cell).
inline float RoundChanceMax(const RoundFire& f, float round = kRoundUnknown)
{
    return std::min(TracerWeight(f, round) * (f.traceK + f.traceFloor) + f.apiK, 1.0f);
}
// From rest to flame (s): in grass kRoundGrassDelayMin to Max (a white wisp,
// then a hand-sized flame), litter and brush smoulder kRoundLitterDelayMin to
// Max (skewed short).
constexpr float kRoundGrassDelayMin = 1.0f, kRoundGrassDelayMax = 5.0f;
constexpr float kRoundLitterDelayMin = 10.0f, kRoundLitterDelayMax = 60.0f;
inline float RoundDelaySec(PointFuel f, float u)
{
    if (f == PointFuel::Grass)
        return kRoundGrassDelayMin + (kRoundGrassDelayMax - kRoundGrassDelayMin) * u;
    return kRoundLitterDelayMin + (kRoundLitterDelayMax - kRoundLitterDelayMin) * u * u;
}

// ---- An illumination flare that lands burning ----
// A magnesium and nitrate candle at about 2500 C lying in cured grass: its
// chance by the dead fine fuel moisture (linear between the consult's rows),
// by its seconds left burning (0.4 at 1 s, 0.8 at 3, full from 8) and
// whether the fuel can carry a fire at that moisture at all (FuelCarry).
constexpr int kFlareRows = 9;
constexpr float kFlareM[kFlareRows] = {0.03f, 0.05f, 0.07f, 0.10f, 0.13f, 0.16f, 0.20f, 0.25f, 0.30f};
constexpr float kFlareP[kFlareRows] = {0.95f, 0.95f, 0.90f, 0.85f, 0.75f, 0.60f, 0.40f, 0.20f, 0.05f};
inline float FlareBaseChance(float m1h)
{
    if (m1h <= kFlareM[0])
        return kFlareP[0];
    for (int i = 1; i < kFlareRows; ++i)
        if (m1h <= kFlareM[i])
        {
            const float t = (m1h - kFlareM[i - 1]) / (kFlareM[i] - kFlareM[i - 1]);
            return kFlareP[i - 1] + (kFlareP[i] - kFlareP[i - 1]) * t;
        }
    return kFlareP[kFlareRows - 1];
}
inline float FlareTimeFactor(float leftSec)
{
    const float s = std::max(leftSec, 0.0f);
    if (s <= 1.0f)
        return 0.4f * s;
    if (s <= 3.0f)
        return 0.4f + 0.2f * (s - 1.0f);
    if (s <= 8.0f)
        return 0.8f + 0.04f * (s - 3.0f);
    return 1.0f;
}
// Whether the fuel carries a fire at m1h: 1 to its dead moisture of
// extinction mx, none from its persistence limit (a grass's: Cheney, Gould
// and Catchpole 1998's 0.20 in light wind, 0.24 above 10 km/h; litter and
// brush: mx + FuelMoisture.hpp kLitterPersistenceMargin), linear between. A
// flare or a tracer chars a patch of dew-wet grass but no fire starts there.
inline float FuelCarry(float m1h, float mx, float limit)
{
    if (m1h <= mx)
        return 1.0f;
    if (limit <= mx)
        return 0.0f;
    return std::clamp((limit - m1h) / (limit - mx), 0.0f, 1.0f);
}
inline float FlareChance(float m1h, float leftSec, float carry, float receptive)
{
    return std::clamp(FlareBaseChance(m1h) * FlareTimeFactor(leftSec) * std::clamp(carry, 0.0f, 1.0f) *
                          std::clamp(receptive, 0.0f, 1.0f),
                      0.0f, 1.0f);
}
constexpr float kFlareDelayMin = 1.0f, kFlareDelayMax = 3.0f;
inline float FlareDelaySec(float u)
{
    return kFlareDelayMin + (kFlareDelayMax - kFlareDelayMin) * u;
}

// ---- An incendiary burst (white phosphorus; napalm's gel the same or more) ----
// Its chance to light the ground round it at all (NotifyBlastAt's
// incendiary, with the ignite switch on): 0.9 to 7% dead fine fuel moisture,
// 0.8 at 10%, 0.65 at 13%, 0.5 at 16%, 0.3 at 20%, 0.1 from 25% (each
// particle burns 30 to 60 s and dries the fuel it lies on).
constexpr int kIncendiaryRows = 6;
constexpr float kIncendiaryM[kIncendiaryRows] = {0.07f, 0.10f, 0.13f, 0.16f, 0.20f, 0.25f};
constexpr float kIncendiaryP[kIncendiaryRows] = {0.90f, 0.80f, 0.65f, 0.50f, 0.30f, 0.10f};
inline float IncendiaryChance(float m1h)
{
    if (m1h <= kIncendiaryM[0])
        return kIncendiaryP[0];
    for (int i = 1; i < kIncendiaryRows; ++i)
        if (m1h <= kIncendiaryM[i])
        {
            const float t = (m1h - kIncendiaryM[i - 1]) / (kIncendiaryM[i] - kIncendiaryM[i - 1]);
            return kIncendiaryP[i - 1] + (kIncendiaryP[i] - kIncendiaryP[i - 1]) * t;
        }
    return kIncendiaryP[kIncendiaryRows - 1];
}

} // namespace Poseidon::firespread
