#include <Poseidon/World/Simulation/FireBurn.hpp>
#include <Poseidon/World/Simulation/FireBlastHurt.hpp>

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

void HotMask::Raise(float x, float z, HotClass c)
{
    int i = 0;
    if (!Index(x, z, i))
        return;
    std::uint8_t& v = _cls[static_cast<std::size_t>(i)];
    v = std::max(v, static_cast<std::uint8_t>(c));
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
                     const HotFlux& flux, const HotReach& reach)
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
    // (flee2) each bearing's refuge, to try best first when reach is given
    struct Cand
    {
        float score;
        HotRefuge r;
    };
    std::vector<Cand> cands;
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
            if (reach)
            {
                Cand c{score, HotRefuge{}};
                c.r.found = true;
                c.r.x = x + dx * fd;
                c.r.z = z + dz * fd;
                c.r.distM = fd;
                c.r.dangerCells = danger;
                cands.push_back(c);
            }
            else if (score < bestScore)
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
    if (reach)
    {
        std::stable_sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score < b.score; });
        const std::size_t n = std::min<std::size_t>(cands.size(), static_cast<std::size_t>(kRefugeReachChecks));
        for (std::size_t i = 0; i < n; ++i)
            if (reach(cands[i].r.x, cands[i].r.z))
                return cands[i].r;
        return HotRefuge{};
    }
    return best;
}

// ---- 3. (flee2) long routes, the walled in, long fronts, frightened people ----

void HotFieldMeans(const HotMask& m, float fieldM, std::vector<float>& out, int& fx0, int& fz0, int& nfx, int& nfz)
{
    out.clear();
    fx0 = fz0 = nfx = nfz = 0;
    if (m.Empty() || fieldM <= 0.0f)
        return;
    const float x1 = m.X0() + static_cast<float>(m.Width()) * kHotCellM;
    const float z1 = m.Z0() + static_cast<float>(m.Height()) * kHotCellM;
    fx0 = static_cast<int>(std::floor(m.X0() / fieldM));
    fz0 = static_cast<int>(std::floor(m.Z0() / fieldM));
    nfx = static_cast<int>(std::floor((x1 - 1e-3f) / fieldM)) - fx0 + 1;
    nfz = static_cast<int>(std::floor((z1 - 1e-3f) / fieldM)) - fz0 + 1;
    // each field's extra cost summed over its cells, then over its full count
    out.assign(static_cast<std::size_t>(nfx) * static_cast<std::size_t>(nfz), 0.0f);
    for (int j = 0; j < m.Height(); ++j)
    {
        const float cz = m.Z0() + (static_cast<float>(j) + 0.5f) * kHotCellM;
        const int fz = std::clamp(static_cast<int>(std::floor(cz / fieldM)) - fz0, 0, nfz - 1);
        for (int i = 0; i < m.Width(); ++i)
        {
            const HotClass c = m.CellClass(i, j);
            const std::uint8_t e = m.CellEta(i, j);
            if (c == HotClass::Cool && e == 255)
                continue;
            const float cx = m.X0() + (static_cast<float>(i) + 0.5f) * kHotCellM;
            const int fx = std::clamp(static_cast<int>(std::floor(cx / fieldM)) - fx0, 0, nfx - 1);
            const float cost = c == HotClass::Flame ? kStratFlameCost : m.CostAt(cx, cz);
            out[static_cast<std::size_t>(fz) * static_cast<std::size_t>(nfx) + static_cast<std::size_t>(fx)] +=
                cost - 1.0f;
        }
    }
    const float perField = std::max((fieldM / kHotCellM) * (fieldM / kHotCellM), 1.0f);
    for (float& v : out)
        v = 1.0f + v / perField;
}

HotClass ClassOfFlux(float qKwM2)
{
    return qKwM2 >= kHotDangerKwM2 ? HotClass::Danger : qKwM2 >= kHotCautionKwM2 ? HotClass::Caution : HotClass::Cool;
}

WalkDose WalkDoseOf(const BurnLedger& now, const float* q, int n, float stepSec, float stayKw, float staySec)
{
    BurnLedger b = now;
    for (int k = 0; k < n; ++k)
    {
        // the gas round his head is the flame's while he is in it
        const float gas = q[k] >= 0.5f * kWalkFlameKwM2 ? kFlameGasC : 20.0f;
        StepBurnLedger(b, q[k], gas, stepSec);
    }
    for (float t = 0.0f; t < staySec - 1e-3f; t += 1.0f)
        StepBurnLedger(b, stayKw, 20.0f, std::min(1.0f, staySec - t));
    WalkDose d;
    d.damage = b.damage - now.damage;
    d.bareTdu = b.bare - now.bare;
    return d;
}

float ClassFlux(HotClass c)
{
    switch (c)
    {
        case HotClass::Flame:
            return kWalkFlameKwM2;
        case HotClass::Danger:
            return kWalkDangerKwM2;
        case HotClass::Caution:
            return kWalkCautionKwM2;
        default:
            return 1.0f;
    }
}

namespace
{
// One stride's flux: the field's in flame and danger while looks are left,
// else its class's.
float StrideFlux(const HotMask& m, float px, float pz, const HotFlux& flux, int& looks)
{
    const HotClass c = m.ClassAt(px, pz);
    if (flux && looks > 0 && c >= HotClass::Danger)
    {
        --looks;
        return flux(px, pz);
    }
    return ClassFlux(c);
}
} // namespace

int LegFlux(const HotMask& m, float ax, float az, float bx, float bz, const HotFlux& flux, int& looks, float* q,
            int maxN, float& flameM)
{
    flameM = 0.0f;
    const float dx = bx - ax, dz = bz - az;
    const float len = std::sqrt(dx * dx + dz * dz);
    const int n = std::min(maxN, std::max(1, static_cast<int>(std::ceil(len / 2.0f))));
    for (int k = 0; k < n; ++k)
    {
        const float t = (static_cast<float>(k) + 0.5f) / static_cast<float>(n);
        const float px = ax + dx * t, pz = az + dz * t;
        if (m.ClassAt(px, pz) == HotClass::Flame)
            flameM += len / static_cast<float>(n);
        q[k] = StrideFlux(m, px, pz, flux, looks);
    }
    return n;
}

EscapeOption BestThroughBlack(const HotMask& m, float x, float z, const BurnLedger& now, float speedMps,
                              const HotFlux& flux, const HotGround& ground, int fluxLooks, const HotReach& reach)
{
    EscapeOption best;
    if (!ground || m.Empty())
        return best;
    constexpr int kMaxStrides = static_cast<int>((kBlackMaxM + kBlackInM) / 2.0f) + 2;
    const float stepSec = 2.0f / std::max(speedMps, 0.5f);
    // the bearings marched on the mask first, their flux looked at after, the
    // ones crossing the least flame first (the field's looks are few)
    struct Way
    {
        float dx, dz, endD, flameM;
    };
    std::vector<Way> ways;
    for (int b = 0; b < 16; ++b)
    {
        const float a = static_cast<float>(b) * (2.0f * kPi / 16.0f);
        const float dx = std::sin(a), dz = std::cos(a);
        float flameM = 0.0f, edge = -1.0f;
        for (float d = 2.0f; d <= kBlackMaxM; d += 2.0f)
        {
            const float px = x + dx * d, pz = z + dz * d;
            if (m.ClassAt(px, pz) == HotClass::Flame)
            {
                flameM += 2.0f;
                continue;
            }
            if (ground(px, pz) != GroundKind::Fuel)
            {
                edge = d;
                break;
            }
        }
        if (edge < 0.0f)
            continue;
        // on into it, as far as it stays black (or bare) and out of flame
        float endD = edge;
        for (float d = edge + 2.0f; d <= edge + kBlackInM; d += 2.0f)
        {
            const float px = x + dx * d, pz = z + dz * d;
            if (m.ClassAt(px, pz) == HotClass::Flame || ground(px, pz) == GroundKind::Fuel)
                break;
            endD = d;
        }
        ways.push_back(Way{dx, dz, endD, flameM});
    }
    std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.flameM < b.flameM; });
    int looks = fluxLooks;
    float q[kMaxStrides];
    std::vector<EscapeOption> opts;
    for (const Way& w : ways)
    {
        int n = 0;
        for (float d = 2.0f; d <= w.endD + 1e-3f && n < kMaxStrides; d += 2.0f)
            q[n++] = StrideFlux(m, x + w.dx * d, z + w.dz * d, flux, looks);
        const float ex = x + w.dx * w.endD, ez = z + w.dz * w.endD;
        float stay = ClassFlux(m.ClassAt(ex, ez));
        if (flux && looks > 0)
        {
            --looks;
            stay = flux(ex, ez);
        }
        EscapeOption o;
        o.kind = EscapeKind::Black;
        o.x = ex;
        o.z = ez;
        o.distM = w.endD;
        o.flameM = w.flameM;
        o.dose = WalkDoseOf(now, q, n, stepSec, stay, kBlackStaySec);
        opts.push_back(o);
    }
    // the least dose he can reach
    for (int k = 0; k < kBlackReachChecks; ++k)
    {
        const int i = LeastDose(opts.data(), static_cast<int>(opts.size()));
        if (i < 0)
            break;
        if (!reach || reach(opts[static_cast<std::size_t>(i)].x, opts[static_cast<std::size_t>(i)].z))
            return opts[static_cast<std::size_t>(i)];
        opts[static_cast<std::size_t>(i)].kind = EscapeKind::None;
    }
    return best;
}

int LeastDose(const EscapeOption* opts, int n)
{
    int best = -1;
    for (int i = 0; i < n; ++i)
    {
        const EscapeOption& o = opts[i];
        if (o.kind == EscapeKind::None)
            continue;
        if (best < 0)
        {
            best = i;
            continue;
        }
        const EscapeOption& b = opts[best];
        // damage first (a hundredth of the game's damage counts as a tie),
        // then the bare skin's dose (5 TDU a tie), then the shorter way
        const bool tieDamage = std::fabs(o.dose.damage - b.dose.damage) <= 0.01f;
        const bool tieBare = std::fabs(o.dose.bareTdu - b.dose.bareTdu) <= 5.0f;
        if (o.dose.damage < b.dose.damage - 0.01f || (tieDamage && o.dose.bareTdu < b.dose.bareTdu - 5.0f) ||
            (tieDamage && tieBare && o.distM < b.distM))
            best = i;
    }
    return best;
}

void PanicBearing(float x, float z, float fx, float fz, float windX, float windZ, float& dx, float& dz)
{
    float rx = x - fx, rz = z - fz;
    const float rl = std::sqrt(rx * rx + rz * rz);
    if (rl < 0.1f)
    {
        rx = 1.0f;
        rz = 0.0f;
    }
    else
    {
        rx /= rl;
        rz /= rl;
    }
    dx = rx;
    dz = rz;
    const float wl = std::sqrt(windX * windX + windZ * windZ);
    if (wl <= 0.5f)
        return;
    const float wdx = windX / wl, wdz = windZ / wl;
    if (rx * wdx + rz * wdz <= 0.5f)
        return;
    // the flank nearer him, and a little downwind
    const float side = (rx * -wdz + rz * wdx) >= 0.0f ? 1.0f : -1.0f;
    const float ax = -wdz * side + 0.35f * wdx, az = wdx * side + 0.35f * wdz;
    const float l = std::sqrt(ax * ax + az * az);
    dx = ax / l;
    dz = az / l;
}

bool NearestFlame(const HotMask& m, float x, float z, float r, float& fx, float& fz)
{
    if (m.Empty())
        return false;
    const int i0 = std::max(0, static_cast<int>(std::floor((x - r - m.X0()) / kHotCellM)));
    const int i1 = std::min(m.Width() - 1, static_cast<int>(std::floor((x + r - m.X0()) / kHotCellM)));
    const int j0 = std::max(0, static_cast<int>(std::floor((z - r - m.Z0()) / kHotCellM)));
    const int j1 = std::min(m.Height() - 1, static_cast<int>(std::floor((z + r - m.Z0()) / kHotCellM)));
    float best = r * r;
    bool found = false;
    for (int j = j0; j <= j1; ++j)
    {
        const float cz = m.Z0() + (static_cast<float>(j) + 0.5f) * kHotCellM;
        for (int i = i0; i <= i1; ++i)
        {
            if (m.CellClass(i, j) != HotClass::Flame)
                continue;
            const float cx = m.X0() + (static_cast<float>(i) + 0.5f) * kHotCellM;
            const float d2 = (cx - x) * (cx - x) + (cz - z) * (cz - z);
            if (d2 <= best)
            {
                best = d2;
                fx = cx;
                fz = cz;
                found = true;
            }
        }
    }
    return found;
}

// ---- 4. (flee2) a cook-off wreck's lethal ground ----

float CookOffStrikeReachM(float kg, float fragK, float strikes)
{
    const auto at = [&](float d)
    { return ManWoundStrikes(kg, d, ManStance::Standing, 1.0f, fragK, false, kCookOffRoundKg); };
    float lo = 1.0f, hi = kManReachMaxM;
    if (at(hi) >= strikes)
        return hi;
    if (at(lo) < strikes)
        return lo;
    for (int i = 0; i < 24; ++i)
    {
        const float m = 0.5f * (lo + hi);
        (at(m) >= strikes ? lo : hi) = m;
    }
    return hi;
}

CookZone CookZoneOf(float x, float z, float maxKg, float fragK)
{
    CookZone c;
    c.x = x;
    c.z = z;
    c.kg = maxKg;
    c.dangerM = CookOffStrikeReachM(maxKg, fragK, kCookDangerStrikes);
    c.cautionM = std::max(CookOffStrikeReachM(maxKg, fragK, kCookCautionStrikes), c.dangerM);
    return c;
}

void StampCookZone(HotMask& m, const CookZone& c)
{
    m.StampDisc(c.x, c.z, c.cautionM, HotClass::Caution);
    m.StampDisc(c.x, c.z, c.dangerM, HotClass::Danger);
}

bool InCookDanger(const CookZone& c, float x, float z)
{
    return (x - c.x) * (x - c.x) + (z - c.z) * (z - c.z) <= c.dangerM * c.dangerM;
}

bool CookSegmentEnters(const CookZone& c, float ax, float az, float bx, float bz)
{
    if (InCookDanger(c, ax, az))
        return false; // he is in it: the way out is FindRefuge's
    const float dx = bx - ax, dz = bz - az;
    const float l2 = dx * dx + dz * dz;
    const float t = l2 > 1e-6f ? std::clamp(((c.x - ax) * dx + (c.z - az) * dz) / l2, 0.0f, 1.0f) : 0.0f;
    return InCookDanger(c, ax + dx * t, az + dz * t);
}

} // namespace Poseidon::firespread
