#include <Poseidon/World/Simulation/FireBurn.hpp>

#include <algorithm>
#include <cmath>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265358979f;
}

// ---- 1. The burn ledger ----

float BurnGate(float qKwM2)
{
    return std::clamp((qKwM2 - kBurnGateLoKwM2) / (kBurnGateHiKwM2 - kBurnGateLoKwM2), 0.0f, 1.0f);
}

float BurnShare(float doseTdu, float thresholdTdu)
{
    if (doseTdu <= thresholdTdu || doseTdu <= 0.0f)
        return 0.0f;
    return std::min(1.0f, (1.0f - thresholdTdu / doseTdu) / (1.0f - kBurnLeeShare));
}

float BurnDamageOf(float tbsa2, float tbsa3, float bareTdu, float airFed)
{
    const float skin = (tbsa2 + tbsa3) / kBurnLethalPct;
    const float first = kBurnFirstDamage * BurnShare(bareTdu, kBurnFirstTdu);
    const float air = std::clamp((airFed - kAirwayHarmFed) / (1.0f - kAirwayHarmFed), 0.0f, 1.0f);
    return std::clamp(skin + first + air, 0.0f, 1.0f);
}

float AirwayToleranceSec(float gasC)
{
    if (gasC <= 100.0f)
        return 1e9f;
    return 60.0f * 4.1e8f * std::pow(gasC, -3.61f);
}

float HeadGasC(float plumeGasK, float contactShare, float qContactKwM2)
{
    float c = plumeGasK - 273.15f;
    if (contactShare > 0.5f && qContactKwM2 > 0.0f)
    {
        const float f = std::clamp((contactShare - 0.5f) / 0.5f, 0.0f, 1.0f) * std::min(qContactKwM2 / 90.0f, 1.2f);
        c = std::max(c, 20.0f + (kFlameGasC - 20.0f) * f);
    }
    return c;
}

BurnStep StepBurnLedger(BurnLedger& b, float qKwM2, float gasC, float dt)
{
    BurnStep out;
    if (dt <= 0.0f)
    {
        out.damage = b.damage;
        return out;
    }
    const float before = b.damage;
    const float qe = std::max(qKwM2, 0.0f) * BurnGate(qKwM2);
    b.peakQ = std::max(b.peakQ, qKwM2);
    if (qe > 0.0f)
    {
        b.exposureSec += dt;
        b.coolSec = 0.0f;
        b.doseTime += dt;
    }
    else
        b.coolSec += dt;
    const float rate = qe > 0.0f ? std::pow(qe, 4.0f / 3.0f) : 0.0f;
    b.bare += rate * dt;
    // The uniform: it shields the skin under it until it catches, then burns
    // on the skin, then is gone.
    if (!b.clothLit && qe > 0.0f)
    {
        b.clothQ2t += qe * qe * dt;
        if (b.clothQ2t >= kClothIgniteQ2t)
        {
            b.clothLit = true;
            b.clothLeft = kClothBurnSec;
            out.clothCaught = true;
        }
    }
    const bool clothBurning = b.clothLit && b.clothLeft > 0.0f;
    float covRate;
    if (clothBurning)
    {
        covRate = std::pow(qe + kClothBurnKwM2, 4.0f / 3.0f);
        b.clothLeft -= dt;
        if (b.clothLeft <= 0.0f)
            b.clothGone = true;
    }
    else if (b.clothGone)
        covRate = rate;
    else
        covRate = rate / kBurnClothFactor;
    b.covered += covRate * dt;
    // Out of the heat: what has burned nothing yet cools away.
    if (qe <= 0.0f && !clothBurning)
    {
        const float tau = std::clamp(b.exposureSec, kRecoverMinSec, kRecoverMaxSec);
        const float k = std::exp(-dt / tau);
        if (b.bare < kBurnSecondTdu)
            b.bare *= k;
        if (b.covered < kBurnSecondTdu)
            b.covered *= k;
        if (!b.clothLit)
            b.clothQ2t *= k;
        if (b.coolSec > 3.0f * tau)
            b.exposureSec = 0.0f;
    }
    // The airway: hot gas after the held breath.
    if (gasC > kAirwayFromC)
    {
        b.hotGasSec += dt;
        if (b.hotGasSec > kBreathHoldSec)
            b.airFed += dt / AirwayToleranceSec(gasC);
    }
    else
        b.hotGasSec = std::max(0.0f, b.hotGasSec - dt);
    const float t2 =
        kBurnBarePct * BurnShare(b.bare, kBurnSecondTdu) + kBurnCoveredPct * BurnShare(b.covered, kBurnSecondTdu);
    const float t3 =
        kBurnBarePct * BurnShare(b.bare, kBurnThirdTdu) + kBurnCoveredPct * BurnShare(b.covered, kBurnThirdTdu);
    b.tbsa2 = std::max(b.tbsa2, t2);
    b.tbsa3 = std::max(b.tbsa3, t3);
    if (!b.pain && b.bare >= kBurnPainTdu)
    {
        b.pain = true;
        out.painNow = true;
    }
    b.damage = std::max(b.damage, BurnDamageOf(b.tbsa2, b.tbsa3, b.bare, b.airFed));
    out.damage = b.damage;
    out.delta = b.damage - before;
    return out;
}

// ---- 2. The hot ground ----

void PanelHotRings(float flameM, float& dangerM, float& cautionM)
{
    const float l = std::max(flameM, 0.0f);
    dangerM = std::max(kHotDangerPerFlameM * l, 1.0f);
    cautionM = std::clamp(kHotCautionPerFlameM * l, dangerM, std::max(kHotCautionMaxM, dangerM));
}

void PointHotRings(float radiantKw, float& dangerM, float& cautionM)
{
    const float p = std::max(radiantKw, 0.0f);
    dangerM = std::sqrt(p / (4.0f * kPi * kHotDangerKwM2));
    cautionM = std::clamp(std::sqrt(p / (4.0f * kPi * kHotCautionKwM2)), dangerM, std::max(kHotCautionMaxM, dangerM));
}

float SpreadRateAt(float headRate, float ecc, float cosTheta)
{
    const float e = std::clamp(ecc, 0.0f, 0.99f);
    return std::max(headRate, 0.0f) * (1.0f - e) / std::max(1.0f - e * cosTheta, 1e-3f);
}

void HotMask::Reset(float x0, float z0, float x1, float z1)
{
    constexpr int kMaxSide = 1024;
    _x0 = std::floor(x0 / kHotCellM) * kHotCellM;
    _z0 = std::floor(z0 / kHotCellM) * kHotCellM;
    _nx = std::clamp(static_cast<int>(std::ceil((x1 - _x0) / kHotCellM)) + 1, 1, kMaxSide);
    _nz = std::clamp(static_cast<int>(std::ceil((z1 - _z0) / kHotCellM)) + 1, 1, kMaxSide);
    _cls.assign(static_cast<std::size_t>(_nx) * static_cast<std::size_t>(_nz), 0);
    _eta.assign(_cls.size(), 255);
}

void HotMask::Clear()
{
    _cls.clear();
    _eta.clear();
    _nx = _nz = 0;
}

bool HotMask::Index(float x, float z, int& i) const
{
    if (_cls.empty())
        return false;
    const int ix = static_cast<int>(std::floor((x - _x0) / kHotCellM));
    const int iz = static_cast<int>(std::floor((z - _z0) / kHotCellM));
    if (ix < 0 || iz < 0 || ix >= _nx || iz >= _nz)
        return false;
    i = iz * _nx + ix;
    return true;
}

void HotMask::StampDisc(float x, float z, float r, HotClass c)
{
    if (_cls.empty() || r <= 0.0f)
        return;
    const std::uint8_t v = static_cast<std::uint8_t>(c);
    const float reach = r + 0.5f * kHotCellM;
    const int i0 = std::max(0, static_cast<int>(std::floor((x - reach - _x0) / kHotCellM)));
    const int i1 = std::min(_nx - 1, static_cast<int>(std::floor((x + reach - _x0) / kHotCellM)));
    const int j0 = std::max(0, static_cast<int>(std::floor((z - reach - _z0) / kHotCellM)));
    const int j1 = std::min(_nz - 1, static_cast<int>(std::floor((z + reach - _z0) / kHotCellM)));
    const float r2 = reach * reach;
    for (int j = j0; j <= j1; ++j)
    {
        const float dz = _z0 + (static_cast<float>(j) + 0.5f) * kHotCellM - z;
        std::uint8_t* row = &_cls[static_cast<std::size_t>(j) * static_cast<std::size_t>(_nx)];
        for (int i = i0; i <= i1; ++i)
        {
            const float dx = _x0 + (static_cast<float>(i) + 0.5f) * kHotCellM - x;
            if (dx * dx + dz * dz <= r2 && row[i] < v)
                row[i] = v;
        }
    }
}

void HotMask::StampEta(float x, float z, float etaSec)
{
    int i = 0;
    if (!Index(x, z, i))
        return;
    const std::uint8_t e = static_cast<std::uint8_t>(std::clamp(std::ceil(etaSec), 0.0f, 254.0f));
    if (e < _eta[static_cast<std::size_t>(i)])
        _eta[static_cast<std::size_t>(i)] = e;
}

void HotMask::SetCell(float x, float z, HotClass c, std::uint8_t etaByte)
{
    int i = 0;
    if (!Index(x, z, i))
        return;
    _cls[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(c);
    _eta[static_cast<std::size_t>(i)] = etaByte;
}

std::uint8_t HotMask::EtaByteAt(float x, float z) const
{
    int i = 0;
    return Index(x, z, i) ? _eta[static_cast<std::size_t>(i)] : static_cast<std::uint8_t>(255);
}

HotClass HotMask::ClassAt(float x, float z) const
{
    int i = 0;
    return Index(x, z, i) ? static_cast<HotClass>(_cls[static_cast<std::size_t>(i)]) : HotClass::Cool;
}

float HotMask::EtaAt(float x, float z) const
{
    int i = 0;
    if (!Index(x, z, i))
        return kHotNoEta;
    const std::uint8_t e = _eta[static_cast<std::size_t>(i)];
    return e == 255 ? kHotNoEta : static_cast<float>(e);
}

float HotMask::CostAt(float x, float z) const
{
    int i = 0;
    if (!Index(x, z, i))
        return 1.0f;
    float cost = 1.0f;
    switch (static_cast<HotClass>(_cls[static_cast<std::size_t>(i)]))
    {
        case HotClass::Flame:
            return kHotBlocked;
        case HotClass::Danger:
            cost = kHotDangerCost;
            break;
        case HotClass::Caution:
            cost = kHotCautionCost;
            break;
        default:
            break;
    }
    const std::uint8_t e = _eta[static_cast<std::size_t>(i)];
    if (e != 255)
        cost = std::max(cost, static_cast<float>(e) <= kHotSoonSec ? kHotSoonCost : kHotLaterCost);
    return cost;
}

bool HotMask::SegmentBlocked(float ax, float az, float bx, float bz, float skipM) const
{
    if (_cls.empty())
        return false;
    const float dx = bx - ax, dz = bz - az;
    const float len = std::sqrt(dx * dx + dz * dz);
    const int n = std::max(1, static_cast<int>(std::ceil(len / 2.0f)));
    for (int k = 0; k <= n; ++k)
    {
        const float t = static_cast<float>(k) / static_cast<float>(n);
        if (t * len < skipM)
            continue;
        if (BlockedAt(ax + dx * t, az + dz * t))
            return true;
    }
    return false;
}

int HotMask::HotCells() const
{
    int n = 0;
    for (std::size_t i = 0; i < _cls.size(); ++i)
        if (_cls[i] != 0 || _eta[i] != 255)
            ++n;
    return n;
}

bool HotMask::AnyHot(float x, float z, float r) const
{
    if (_cls.empty())
        return false;
    const int i0 = std::max(0, static_cast<int>(std::floor((x - r - _x0) / kHotCellM)));
    const int i1 = std::min(_nx - 1, static_cast<int>(std::floor((x + r - _x0) / kHotCellM)));
    const int j0 = std::max(0, static_cast<int>(std::floor((z - r - _z0) / kHotCellM)));
    const int j1 = std::min(_nz - 1, static_cast<int>(std::floor((z + r - _z0) / kHotCellM)));
    const float r2 = (r + 0.5f * kHotCellM) * (r + 0.5f * kHotCellM);
    for (int j = j0; j <= j1; ++j)
    {
        const float dz = _z0 + (static_cast<float>(j) + 0.5f) * kHotCellM - z;
        for (int i = i0; i <= i1; ++i)
        {
            const float dx = _x0 + (static_cast<float>(i) + 0.5f) * kHotCellM - x;
            const std::size_t k = static_cast<std::size_t>(j) * static_cast<std::size_t>(_nx) + i;
            if (dx * dx + dz * dz <= r2 && (_cls[k] != 0 || _eta[k] != 255))
                return true;
        }
    }
    return false;
}

HotRefuge FindRefuge(const HotMask& m, float x, float z, float windX, float windZ, float maxM, float speedMps,
                     const HotFlux& flux)
{
    HotRefuge best;
    const float wl = std::sqrt(windX * windX + windZ * windZ);
    const float wdx = wl > 0.5f ? windX / wl : 0.0f, wdz = wl > 0.5f ? windZ / wl : 0.0f;
    const float speed = std::max(speedMps, 0.5f);
    int looks = 0; // this bearing's flux looks
    const auto fine = [&](float px, float pz, float d)
    {
        if (m.ClassAt(px, pz) != HotClass::Cool)
            return false;
        const float eta = m.EtaAt(px, pz);
        if (eta < kHotNoEta && eta <= d / speed + kRefugeMarginSec)
            return false;
        if (!flux)
            return true;
        // the field looked at every 4 m
        if (static_cast<int>(std::lround(d)) % 4 != 0 || looks >= kRefugeFluxSamples)
            return false;
        ++looks;
        return flux(px, pz) < kRefugeFluxKwM2;
    };
    float bestScore = 1e30f;
    for (int b = 0; b < 16; ++b)
    {
        const float a = static_cast<float>(b) * (2.0f * kPi / 16.0f);
        const float dx = std::sin(a), dz = std::cos(a);
        int danger = 0;
        looks = 0;
        for (float d = 2.0f; d <= maxM; d += 2.0f)
        {
            const float px = x + dx * d, pz = z + dz * d;
            const HotClass c = m.ClassAt(px, pz);
            if (c == HotClass::Flame && d > kRefugeFlameStrideM)
                break;
            if (c == HotClass::Danger || c == HotClass::Flame)
                ++danger;
            if (!fine(px, pz, d))
                continue;
            // a few metres on into the cool, when that is cool too
            float fd = d;
            if (d + 8.0f <= maxM + 8.0f && fine(x + dx * (d + 8.0f), z + dz * (d + 8.0f), d + 8.0f))
                fd = d + 8.0f;
            const float along = dx * wdx + dz * wdz;
            const float score =
                fd + 6.0f * static_cast<float>(danger) + (along > 0.0f ? kRefugeDownwindM : kRefugeUpwindM) * along;
            if (score < bestScore)
            {
                bestScore = score;
                best.found = true;
                best.x = x + dx * fd;
                best.z = z + dz * fd;
                best.distM = fd;
                best.dangerCells = danger;
            }
            break;
        }
    }
    return best;
}

} // namespace Poseidon::firespread
