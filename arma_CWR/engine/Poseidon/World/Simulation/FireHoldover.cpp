#include <Poseidon/World/Simulation/FireHoldover.hpp>
#include <Poseidon/World/Simulation/FuelMoisture.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

const char* HoldoverFuelName(HoldoverFuel f)
{
    switch (f)
    {
        case HoldoverFuel::ForestFloor:
            return "forest";
        case HoldoverFuel::Litter:
            return "litter";
        case HoldoverFuel::Brush:
            return "brush";
        case HoldoverFuel::GrassPine:
            return "pine";
        case HoldoverFuel::GrassOlive:
            return "olive";
        case HoldoverFuel::GrassBroadleaf:
            return "broadleaf";
        default:
            return "none";
    }
}

HoldoverFuel HoldoverFuelOf(int fuelModel, float treeH, bool conifer, bool olive)
{
    if (fuelModel == 10)
        return HoldoverFuel::ForestFloor;
    if (fuelModel == 8 || fuelModel == 9)
        return HoldoverFuel::Litter;
    if (fuelModel >= 4 && fuelModel <= 7)
        return HoldoverFuel::Brush;
    if (fuelModel >= 1 && fuelModel <= 3 && treeH > 0.0f)
        return olive ? HoldoverFuel::GrassOlive : (conifer ? HoldoverFuel::GrassPine : HoldoverFuel::GrassBroadleaf);
    return HoldoverFuel::None;
}

HoldoverLaw HoldoverLawOf(HoldoverFuel f)
{
    HoldoverLaw l;
    switch (f)
    {
        case HoldoverFuel::ForestFloor:
            l = {0.80f, 18.0f, 1.0f, 10.0f, 3.0f, true};
            break;
        case HoldoverFuel::Litter:
            l = {0.40f, 5.0f, 0.9f, 6.0f, 1.0f, true};
            break;
        case HoldoverFuel::Brush:
            l = {0.50f, 8.0f, 1.0f, 20.0f, 2.0f, false};
            break;
        case HoldoverFuel::GrassPine:
            l = {0.60f, 6.0f, 0.9f, 6.0f, 1.0f, true};
            break;
        case HoldoverFuel::GrassOlive:
            l = {0.50f, 24.0f, 1.2f, 30.0f, 3.0f, false};
            break;
        case HoldoverFuel::GrassBroadleaf:
            l = {0.15f, 3.0f, 0.8f, 10.0f, 1.0f, false};
            break;
        default:
            break;
    }
    return l;
}

float HoldoverShareFactor(float m1000)
{
    const float pct = 100.0f * m1000;
    return 1.0f / (1.0f + std::exp((pct - 22.0f) / 3.0f));
}

float HoldoverDurationFactor(float m1000)
{
    const float pct = 100.0f * m1000;
    return std::clamp(1.0f - 0.5f * (pct - 13.0f) / 17.0f, 0.3f, 1.0f);
}

bool HoldoverForms(HoldoverFuel f, float m1000, float u01)
{
    const HoldoverLaw l = HoldoverLawOf(f);
    return l.share > 0.0f && u01 < l.share * HoldoverShareFactor(m1000);
}

float HoldoverDurationSec(HoldoverFuel f, float m1000, float u1, float u2)
{
    const HoldoverLaw l = HoldoverLawOf(f);
    if (l.medianH <= 0.0f)
        return 0.0f;
    const float a = std::clamp(u1, 1e-6f, 1.0f);
    const float z = std::clamp(std::sqrt(-2.0f * std::log(a)) * std::cos(6.2831853f * u2), -3.0f, 3.0f);
    return 3600.0f * l.medianH * std::exp(l.sigma * z) * HoldoverDurationFactor(m1000);
}

float HoldoverRainKillMm(HoldoverFuel f, float u01)
{
    const HoldoverLaw l = HoldoverLawOf(f);
    return -l.rainR0Mm * std::log(std::clamp(1.0f - u01, 1e-6f, 1.0f));
}

float HoldoverRainMm(float rateMmH, float dtSec)
{
    if (rateMmH <= 0.0f || dtSec <= 0.0f)
        return 0.0f;
    return rateMmH * dtSec / 3600.0f * (rateMmH < 1.0f ? 0.5f : 1.0f);
}

float HoldoverRelightPerHour(float m1h, float fuelTempC, float windMs)
{
    if (m1h >= kRelightMaxM1h)
        return 0.0f;
    const float w = std::clamp(windMs / 5.0f, 0.2f, 2.0f);
    return kRelightHazardK * IgnitionProbability(m1h, fuelTempC) * w;
}

float HoldoverReachShare(bool creeps, float ageSec)
{
    if (!creeps)
        return kHoldoverReachShare;
    return kHoldoverReachShare * (1.0f + kHoldoverCreepGrowth * std::clamp(ageSec / kHoldoverCreepSec, 0.0f, 1.0f));
}

float HoldoverRelightChance(float m1h, float fuelTempC, float windMs, bool creeps, float ageSec, float dtSec)
{
    const float h = HoldoverRelightPerHour(m1h, fuelTempC, windMs) * HoldoverReachShare(creeps, ageSec);
    return 1.0f - std::exp(-h * std::max(dtSec, 0.0f) / 3600.0f);
}

} // namespace Poseidon::firespread
