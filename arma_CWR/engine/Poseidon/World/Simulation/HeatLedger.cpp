#include <Poseidon/World/Simulation/HeatLedger.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
constexpr float kQuarterPi = 0.785398163f;

float Gain(const LedgerLaw& law, float q)
{
    const float over = law.absorptivity * q - law.qCritKwM2;
    if (over <= 0.0f)
        return 0.0f;
    if (law.exponent == 1.0f)
        return over;
    if (law.exponent == 2.0f)
        return over * over;
    return std::pow(over, law.exponent);
}
} // namespace

bool StepLedger(LedgerState& s, const LedgerLaw& law, float qKwM2, bool pilot, float dt)
{
    if (dt <= 0.0f)
        return false;
    const float gain = Gain(law, qKwM2);
    if (gain > 0.0f)
    {
        s.acc += gain * dt;
        s.exposedS += dt;
    }
    else if (law.coolTauS > 0.0f && s.acc < law.holdAbove)
        s.acc *= std::exp(-dt / law.coolTauS);
    if (s.ignited || s.acc < law.threshold)
        return false;
    if (law.needsPilot && !pilot)
        return false;
    s.ignited = true;
    return true;
}

float LedgerTimeAt(const LedgerLaw& law, float qKwM2)
{
    const float gain = Gain(law, qKwM2);
    if (gain <= 0.0f)
        return -1.0f;
    return law.threshold / gain;
}

float LedgerShare(const LedgerState& s, const LedgerLaw& law)
{
    if (s.ignited)
        return 1.0f;
    return law.threshold > 0.0f ? std::clamp(s.acc / law.threshold, 0.0f, 1.0f) : 1.0f;
}

float HeatOfPreignition(float moisture)
{
    return kQigBaseKjKg + kQigWaterKjKg * std::max(moisture, 0.0f);
}

LedgerLaw FineFuelLaw(float load1hKgM2, float moisture, float midflameWindMs)
{
    LedgerLaw l;
    l.qCritKwM2 = 10.0f + 2.0f * std::max(midflameWindMs, 0.0f);
    l.exponent = 1.0f;
    l.threshold = std::max(load1hKgM2, 0.0f) * HeatOfPreignition(moisture);
    l.coolTauS = 30.0f;
    l.needsPilot = true;
    return l;
}

LedgerLaw WoodLaw(float surface)
{
    LedgerLaw l;
    l.qCritKwM2 = 13.1f;
    l.exponent = 1.828f;
    l.threshold = 11501.0f * surface;
    l.coolTauS = 300.0f;
    return l;
}

LedgerLaw ThickSolidLaw(float chfKwM2, float trp, float coolTauS)
{
    LedgerLaw l;
    l.qCritKwM2 = chfKwM2;
    l.exponent = 2.0f;
    l.threshold = kQuarterPi * trp * trp;
    l.coolTauS = coolTauS;
    return l;
}

LedgerLaw TyreLaw()
{
    return ThickSolidLaw(18.0f, 300.0f);
}

LedgerLaw UpholsteryLaw()
{
    return ThickSolidLaw(10.0f, 120.0f, 30.0f);
}

LedgerLaw CarPlasticsLaw()
{
    return ThickSolidLaw(14.0f, 275.0f);
}

namespace
{
LedgerLaw Linear(float qCrit, float threshold, float coolTauS)
{
    LedgerLaw l;
    l.qCritKwM2 = qCrit;
    l.exponent = 1.0f;
    l.threshold = threshold;
    l.coolTauS = coolTauS;
    return l;
}
} // namespace

LedgerLaw CurtainLaw()
{
    return Linear(12.0f, 200.0f, 30.0f);
}

LedgerLaw CanvasLaw()
{
    return Linear(12.0f, 200.0f, 30.0f);
}

LedgerLaw LitterLaw()
{
    return Linear(8.0f, 300.0f, 30.0f);
}

LedgerLaw GlassCrackLaw()
{
    return Linear(4.0f, 1200.0f, 300.0f);
}

LedgerLaw GlassFalloutLaw()
{
    return Linear(25.0f, 6000.0f, 300.0f);
}

LedgerLaw LeafScorchLaw(bool sclerophyll)
{
    LedgerLaw l = Linear(2.5f, sclerophyll ? 350.0f : 250.0f, 20.0f);
    l.holdAbove = 60.0f;
    return l;
}

} // namespace Poseidon::firespread
