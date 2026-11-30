#include <Poseidon/World/Simulation/HeatField.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace Poseidon::firespread
{

namespace
{
constexpr float kPi = 3.14159265f;
constexpr float kDeg = kPi / 180.0f;

struct V3
{
    float x, y, z;
};
V3 Sub(V3 a, V3 b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
float Dot(V3 a, V3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
float Len(V3 a)
{
    return std::sqrt(Dot(a, a));
}

// A source's geometry, worked out once per source and receiver.
struct Flame
{
    V3 base;            // its foot
    V3 axis;            // unit
    float lv;           // upright height L cos(tilt)
    V3 sheetFoot;       // the upright sheet's foot (moved downwind)
    float leanX, leanZ; // unit horizontal lean (0 upright)
};

Flame FlameOf(const HeatSource& s)
{
    Flame f;
    f.base = {s.x, s.y, s.z};
    V3 a = {s.axisX, s.axisY, s.axisZ};
    const float l = Len(a);
    a = l > 1e-6f ? V3{a.x / l, a.y / l, a.z / l} : V3{0.0f, 1.0f, 0.0f};
    if (a.y < 0.05f)
    {
        // Never below horizontal: a flame lies at most along the ground.
        a.y = 0.05f;
        const float k = std::sqrt(std::max(1.0f - a.y * a.y, 0.0f) / std::max(a.x * a.x + a.z * a.z, 1e-12f));
        a.x *= k;
        a.z *= k;
    }
    f.axis = a;
    const float sinT = std::sqrt(a.x * a.x + a.z * a.z);
    f.lv = s.flameM * a.y;
    f.leanX = sinT > 1e-6f ? a.x / sinT : 0.0f;
    f.leanZ = sinT > 1e-6f ? a.z / sinT : 0.0f;
    const float shift = 0.5f * s.flameM * sinT;
    f.sheetFoot = {s.x + f.leanX * shift, s.y, s.z + f.leanZ * shift};
    return f;
}

float RadiantPowerKw(const HeatSource& s)
{
    if (s.hrrKw > 0.0f)
        return s.radiantFrac * s.hrrKw;
    return s.emissiveKwM2 * s.widthM * s.flameM;
}

// The sheet's plane normal (horizontal, pointing toward the receiver) and its
// across axis for a source and receiver; false when the receiver is behind a
// one-sided opening.
bool SheetFrame(const HeatSource& s, const Flame& f, V3 r, float& nx, float& nz, float& wx, float& wz)
{
    float fx = 0.0f, fz = 0.0f;
    if (s.kind == HeatSourceKind::Panel || s.kind == HeatSourceKind::Opening)
    {
        fx = s.faceX;
        fz = s.faceZ;
        if (fx * fx + fz * fz < 1e-8f && s.kind == HeatSourceKind::Panel)
        {
            fx = f.leanX;
            fz = f.leanZ;
        }
    }
    const float dx = r.x - f.sheetFoot.x, dz = r.z - f.sheetFoot.z;
    if (fx * fx + fz * fz < 1e-8f)
    {
        // Columns and pools (and a panel with no face) turn to the receiver.
        const float d = std::sqrt(dx * dx + dz * dz);
        fx = d > 1e-6f ? dx / d : 1.0f;
        fz = d > 1e-6f ? dz / d : 0.0f;
    }
    else
    {
        const float l = std::sqrt(fx * fx + fz * fz);
        fx /= l;
        fz /= l;
        if (dx * fx + dz * fz < 0.0f)
        {
            if (s.kind == HeatSourceKind::Opening)
                return false;
            fx = -fx;
            fz = -fz;
        }
    }
    nx = fx;
    nz = fz;
    wx = -fz;
    wz = fx;
    return true;
}

float LognormalPdf(float x, float median, float sigma)
{
    if (x <= 0.0f || median <= 0.0f || sigma <= 0.0f)
        return 0.0f;
    const float l = std::log(x / median) / sigma;
    return std::exp(-0.5f * l * l) / (x * sigma * 2.5066283f);
}

float ConeHalfAngleDeg(float windMs)
{
    // The consult: 40 deg under 3 m/s, 25 from 3 to 8, 15 from 8 (eased between).
    if (windMs <= 2.5f)
        return 40.0f;
    if (windMs <= 3.5f)
        return 40.0f - 15.0f * (windMs - 2.5f);
    if (windMs <= 7.5f)
        return 25.0f;
    if (windMs <= 8.5f)
        return 25.0f - 10.0f * (windMs - 7.5f);
    return 15.0f;
}
} // namespace

float HeatSourceRadiation(const HeatSource& s, const HeatReceiver& r, float* viewF)
{
    if (viewF)
        *viewF = 0.0f;
    const Flame f = FlameOf(s);
    const V3 rp = {r.x, r.y, r.z};
    const bool omni = r.nx * r.nx + r.ny * r.ny + r.nz * r.nz < 1e-8f;
    if (s.kind == HeatSourceKind::Point)
    {
        const V3 c = {f.base.x + f.axis.x * 0.5f * s.flameM, f.base.y + f.axis.y * 0.5f * s.flameM,
                      f.base.z + f.axis.z * 0.5f * s.flameM};
        const V3 d = Sub(c, rp);
        const float dist = Len(d);
        float cosine = 1.0f;
        if (!omni && dist > 1e-6f)
            cosine = (r.nx * d.x + r.ny * d.y + r.nz * d.z) / dist;
        const float q = PointSourceFlux(s.hrrKw, s.radiantFrac, dist, cosine);
        if (viewF)
            *viewF = std::min(q / std::max(Transmissivity(dist) * s.emissiveKwM2, 1.0f), 1.0f);
        return q;
    }
    float nx, nz, wx, wz;
    if (!SheetFrame(s, f, rp, nx, nz, wx, wz))
        return 0.0f;
    // Columns and pools radiate from their near face.
    V3 p0 = f.sheetFoot;
    if (s.kind == HeatSourceKind::Column || s.kind == HeatSourceKind::Pool)
    {
        p0.x += nx * 0.5f * s.widthM;
        p0.z += nz * 0.5f * s.widthM;
    }
    const V3 rel = Sub(rp, p0);
    const float d = rel.x * nx + rel.z * nz;
    if (d <= 0.0f)
        return 0.0f; // inside a column: contact, not radiation
    const float u = rel.x * wx + rel.z * wz;
    const float v = rel.y;
    const float hw = 0.5f * s.widthM;
    const float fv = ViewFactorRect(-hw - u, hw - u, -v, f.lv - v, d);
    float orient = 1.0f;
    if (!omni)
    {
        // Toward the sheet's middle: the receiver's cosine over the sheet's.
        const V3 c = {p0.x - rp.x, p0.y + 0.5f * f.lv - rp.y, p0.z - rp.z};
        const float cl = Len(c);
        if (cl > 1e-6f)
        {
            const float cr = (r.nx * c.x + r.ny * c.y + r.nz * c.z) / cl;
            const float cs = (-(nx * c.x + nz * c.z)) / cl;
            orient = std::clamp(cr / std::max(cs, 0.05f), 0.0f, 1.0f);
        }
    }
    if (viewF)
        *viewF = fv * orient;
    return Transmissivity(d) * s.emissiveKwM2 * fv * orient;
}

float RadiantBlackKwM2(float emissiveKwM2)
{
    const float t2 = kRadiantFlameK * kRadiantFlameK;
    return std::max(emissiveKwM2, kStefanBoltzmannKw * t2 * t2);
}

float CombineRadiation(float aKwM2, float bKwM2, float blackKwM2)
{
    const float a = std::max(aKwM2, 0.0f), b = std::max(bKwM2, 0.0f);
    if (blackKwM2 <= 0.0f)
        return a + b;
    // (each above the black body only through tau > 1: never; held there)
    const float ac = std::min(a, blackKwM2), bc = std::min(b, blackKwM2);
    return ac + bc - ac * bc / blackKwM2;
}

// (cap) a sample's radiation per horizontal sector round the receiver: the
// sources' sum tau E F, their summed opacity eps F and the product of their
// clear shares (1 - eps F), HeatField.hpp's random overlap
struct HeatField::RadAcc
{
    float q[kRadiantSectors] = {};
    float a[kRadiantSectors] = {};
    float clear[kRadiantSectors] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float fromX = 0.0f, fromZ = 0.0f; // the radiation's way (as HeatSample's), before the overlap
    float sum = 0.0f;

    static int Sector(float dx, float dz)
    {
        // eight 45 degree sectors from the signs and the larger of |dx|, |dz|
        const int quad = (dx >= 0.0f ? 0 : 2) + ((dx >= 0.0f) == (dz >= 0.0f) ? 0 : 1);
        return 2 * quad + (std::fabs(dx) >= std::fabs(dz) ? 0 : 1);
    }
    void Add(float dx, float dz, float qKwM2, float opacity)
    {
        if (qKwM2 <= 0.0f)
            return;
        const int k = Sector(dx, dz);
        const float o = std::clamp(opacity, 0.0f, 1.0f);
        q[k] += qKwM2;
        a[k] += o;
        clear[k] *= 1.0f - o;
        sum += qKwM2;
        const float l = std::sqrt(dx * dx + dz * dz);
        if (l > 1e-3f)
        {
            fromX += qKwM2 * dx / l;
            fromZ += qKwM2 * dz / l;
        }
    }
    float Combined() const
    {
        float total = 0.0f, cover = 0.0f;
        for (int k = 0; k < kRadiantSectors; ++k)
        {
            if (q[k] <= 0.0f)
                continue;
            if (a[k] < 1e-6f)
            {
                total += q[k];
                cover += a[k];
                continue;
            }
            const float seen = 1.0f - clear[k]; // the sector's flame-covered share
            total += seen * q[k] / a[k];
            cover += seen;
        }
        // the sectors' covered shares held to the hemisphere
        return cover > 1.0f ? total / cover : total;
    }
};

void HeatField::Begin(std::uint32_t step, std::uint32_t seed, float windX, float windZ)
{
    _step = step;
    _seed = seed;
    _windX = windX;
    _windZ = windZ;
    _src.clear();
    _tiles.clear();
    _flat.clear();
    _flatW = _flatH = 0;
    _maxTileReach = 0.0f;
}

void HeatField::Add(const HeatSource& s)
{
    _src.push_back(s);
}

std::uint32_t HeatField::KeyOf(float x, float z) const
{
    const auto ix = static_cast<std::int32_t>(std::floor(x / _p.tileM)) + 32768;
    const auto iz = static_cast<std::int32_t>(std::floor(z / _p.tileM)) + 32768;
    return (static_cast<std::uint32_t>(ix & 0xFFFF) << 16) | static_cast<std::uint32_t>(iz & 0xFFFF);
}

void HeatField::Build()
{
    // (route) by (tile, id) as one 64-bit key, its place breaking ties
    std::vector<std::pair<std::uint64_t, std::uint32_t>> order(_src.size());
    for (std::size_t i = 0; i < _src.size(); ++i)
        order[i] = {(static_cast<std::uint64_t>(KeyOf(_src[i].x, _src[i].z)) << 32) | _src[i].id,
                    static_cast<std::uint32_t>(i)};
    std::sort(order.begin(), order.end());
    std::vector<HeatSource> sorted;
    sorted.reserve(_src.size());
    for (const auto& o : order)
        sorted.push_back(_src[o.second]);
    _src.swap(sorted);
    _tiles.clear();
    for (std::size_t i = 0; i < _src.size(); ++i)
    {
        const std::uint32_t k = KeyOf(_src[i].x, _src[i].z);
        if (_tiles.empty() || _tiles.back().key != k)
        {
            Tile t;
            t.key = k;
            t.first = static_cast<std::uint32_t>(i);
            _tiles.push_back(t);
        }
        Tile& t = _tiles.back();
        ++t.count;
        const float p = RadiantPowerKw(_src[i]);
        const float cy = _src[i].y + 0.5f * _src[i].flameM * std::max(_src[i].axisY, 0.05f);
        t.cx += p * _src[i].x;
        t.cy += p * cy;
        t.cz += p * _src[i].z;
        t.blackKw += p * RadiantBlackKwM2(_src[i].emissiveKwM2);
        t.powerKw += p;
    }
    for (Tile& t : _tiles)
    {
        if (t.powerKw > 0.0f)
        {
            t.cx /= t.powerKw;
            t.cy /= t.powerKw;
            t.cz /= t.powerKw;
            t.blackKw /= t.powerKw;
        }
        t.reachM = std::sqrt(t.powerKw / (4.0f * kPi * std::max(_p.qMinFarKwM2, 1e-3f)));
        _maxTileReach = std::max(_maxTileReach, t.reachM);
    }
    // (route) the flat index (at most kFlatMax tiles of extent)
    _flat.clear();
    _flatW = _flatH = 0;
    if (!_tiles.empty())
    {
        std::int32_t x0 = 1 << 30, z0 = 1 << 30, x1 = -(1 << 30), z1 = -(1 << 30);
        for (const Tile& t : _tiles)
        {
            const std::int32_t tx = static_cast<std::int32_t>(t.key >> 16),
                               tz = static_cast<std::int32_t>(t.key & 0xFFFF);
            x0 = std::min(x0, tx);
            z0 = std::min(z0, tz);
            x1 = std::max(x1, tx);
            z1 = std::max(z1, tz);
        }
        constexpr std::int64_t kFlatMax = 1 << 20;
        const std::int64_t w = x1 - x0 + 1, h = z1 - z0 + 1;
        if (w * h <= kFlatMax)
        {
            _flatX0 = x0;
            _flatZ0 = z0;
            _flatW = static_cast<std::int32_t>(w);
            _flatH = static_cast<std::int32_t>(h);
            _flat.assign(static_cast<std::size_t>(w * h), 0u);
            for (std::size_t i = 0; i < _tiles.size(); ++i)
            {
                const std::int32_t tx = static_cast<std::int32_t>(_tiles[i].key >> 16) - x0;
                const std::int32_t tz = static_cast<std::int32_t>(_tiles[i].key & 0xFFFF) - z0;
                _flat[static_cast<std::size_t>(tz) * static_cast<std::size_t>(w) + static_cast<std::size_t>(tx)] =
                    static_cast<std::uint32_t>(i + 1);
            }
        }
    }
}

const HeatField::Tile* HeatField::FindTile(std::uint32_t key) const
{
    if (_flatW > 0)
    {
        const std::int32_t tx = static_cast<std::int32_t>(key >> 16) - _flatX0;
        const std::int32_t tz = static_cast<std::int32_t>(key & 0xFFFF) - _flatZ0;
        if (tx < 0 || tz < 0 || tx >= _flatW || tz >= _flatH)
            return nullptr;
        const std::uint32_t k =
            _flat[static_cast<std::size_t>(tz) * static_cast<std::size_t>(_flatW) + static_cast<std::size_t>(tx)];
        return k ? &_tiles[k - 1] : nullptr;
    }
    const auto it =
        std::lower_bound(_tiles.begin(), _tiles.end(), key, [](const Tile& t, std::uint32_t k) { return t.key < k; });
    return (it != _tiles.end() && it->key == key) ? &*it : nullptr;
}

void HeatField::AddSource(const HeatSource& s, const HeatReceiver& r, HeatSample& out, RadAcc& rad) const
{
    float viewF = 0.0f;
    const float q = HeatSourceRadiation(s, r, &viewF);
    // (cap) into its sector, its opacity eps F (eps = E / sigma Tf^4)
    rad.Add(s.x - r.x, s.z - r.z, q, viewF * s.emissiveKwM2 / RadiantBlackKwM2(s.emissiveKwM2));
    float contribution = q;
    const Flame f = FlameOf(s);

    // Contact and the pilot: four points up the patch against the flame volume
    // (skipped when the patch is clearly beyond the flame's reach).
    const float reachM = s.flameM + 0.5f * std::max(s.widthM, s.depthM) + _p.pilotReachM + r.sizeM;
    const float hx = r.x - s.x, hz = r.z - s.z;
    if (s.kind != HeatSourceKind::Point && s.flameM > 0.0f && hx * hx + hz * hz <= reachM * reachM)
    {
        float nx = 1.0f, nz = 0.0f, wx = 0.0f, wz = 1.0f;
        const bool frame = SheetFrame(s, f, {r.x, r.y, r.z}, nx, nz, wx, wz);
        const bool round = s.kind == HeatSourceKind::Column || s.kind == HeatSourceKind::Pool;
        int inside = 0;
        float strength = 0.0f, nearest = 1e30f;
        for (int k = 0; k < 4; ++k)
        {
            const float py = r.bottomM + (r.topM - r.bottomM) * (static_cast<float>(k) + 0.5f) * 0.25f;
            const V3 rel = Sub({r.x, py, r.z}, f.base);
            const float along = Dot(rel, f.axis);
            const float sClamped = std::clamp(along, 0.0f, s.flameM);
            const V3 perp = {rel.x - f.axis.x * sClamped, rel.y - f.axis.y * sClamped, rel.z - f.axis.z * sClamped};
            float gap;
            if (round || !frame)
            {
                const float rr = Len(perp);
                gap = std::max(0.0f, rr - 0.5f * s.widthM - r.sizeM);
            }
            else
            {
                // Across (horizontal, along the front) and through its depth
                // (across x axis), both square to the axis.
                const V3 dv = {wz * f.axis.y, wx * f.axis.z - wz * f.axis.x, -wx * f.axis.y};
                const float a = std::fabs(perp.x * wx + perp.z * wz) - 0.5f * s.widthM - r.sizeM;
                const float b = std::fabs(Dot(perp, dv)) - 0.5f * s.depthM - r.sizeM;
                gap = std::sqrt(std::max(a, 0.0f) * std::max(a, 0.0f) + std::max(b, 0.0f) * std::max(b, 0.0f));
            }
            const float endGap = along < 0.0f ? -along : (along > s.flameM ? along - s.flameM : 0.0f);
            const float dist = std::sqrt(gap * gap + endGap * endGap);
            nearest = std::min(nearest, dist);
            if (dist <= 0.0f)
            {
                ++inside;
                strength += along <= 0.5f * s.flameM ? 1.0f : 2.0f * (1.0f - along / s.flameM);
            }
        }
        if (nearest <= _p.pilotReachM)
            out.pilot = true;
        if (inside > 0)
        {
            const float share = static_cast<float>(inside) * 0.25f;
            const float qc = s.contactKwM2 * strength * 0.25f;
            if (qc > out.qContact)
                out.qContact = qc;
            out.contactShare = std::max(out.contactShare, share);
            contribution += qc;
        }
    }

    // The plume above the tip (not for a front's panels).
    if (s.kind != HeatSourceKind::Panel && s.hrrKw > 0.0f)
    {
        const float qc = (1.0f - s.radiantFrac) * s.hrrKw;
        const float dia = std::max(s.widthM, 0.1f);
        const float z0 = 0.083f * std::pow(s.hrrKw, 0.4f) - 1.02f * dia;
        const float tip = f.lv;
        const float zr = r.y - s.y;
        if (zr > tip && qc > 0.0f)
        {
            const float dz = std::max(zr - z0, 0.5f);
            const float u = std::sqrt(_windX * _windX + _windZ * _windZ);
            float ox = 0.0f, oz = 0.0f;
            if (u > 1e-3f)
            {
                const float off = u / (1.03f * std::cbrt(qc)) * 0.75f * std::pow(dz, 4.0f / 3.0f);
                ox = _windX / u * off;
                oz = _windZ / u * off;
            }
            const float dt0 = std::min(25.0f * std::pow(qc, 2.0f / 3.0f) * std::pow(dz, -5.0f / 3.0f), 900.0f);
            const float b = 0.12f * std::sqrt((_p.ambientK + dt0) / _p.ambientK) * dz;
            const float rx = r.x - (s.x + ox), rz = r.z - (s.z + oz);
            const float dT = dt0 * std::exp(-(rx * rx + rz * rz) / std::max(b * b, 1e-4f));
            const float gas = _p.ambientK + dT;
            if (gas > out.gasTempK)
            {
                out.gasTempK = gas;
                out.qConv = _p.plumeHwM2K * dT * 1e-3f;
            }
            contribution += _p.plumeHwM2K * dT * 1e-3f;
        }
    }

    // Embers.
    if (s.emberRate > 0.0f && !s.discreteEmbers)
    {
        const float u = std::sqrt(_windX * _windX + _windZ * _windZ);
        const float rx = r.x - s.x, rz = r.z - s.z;
        float flux = 0.0f;
        if (u < 0.5f)
        {
            const float d = std::sqrt(rx * rx + rz * rz);
            if (d > 0.1f && d <= s.emberCapM)
                flux = s.emberRate * LognormalPdf(d, s.emberMedianM, s.emberSigmaLn) / (2.0f * kPi * d);
        }
        else
        {
            const float ex = _windX / u, ez = _windZ / u;
            const float x = rx * ex + rz * ez, y = -rx * ez + rz * ex;
            if (x > 0.1f && x <= s.emberCapM)
            {
                const float sd = std::max(x * std::tan(ConeHalfAngleDeg(u) * kDeg) * 0.5f, 0.1f);
                flux = s.emberRate * LognormalPdf(x, s.emberMedianM, s.emberSigmaLn) *
                       std::exp(-0.5f * y * y / (sd * sd)) / (sd * 2.5066283f);
            }
        }
        out.emberFluxM2s += flux;
    }

    // (step 14) the way it comes from (cap: its radiation's share through
    // rad, scaled with the overlap in Sample)
    {
        const float dx = s.x - r.x, dz = s.z - r.z, l = std::sqrt(dx * dx + dz * dz);
        if (l > 1e-3f && contribution - q > 0.0f)
        {
            out.fromX += (contribution - q) * dx / l;
            out.fromZ += (contribution - q) * dz / l;
        }
    }
    // Its rank.
    for (int k = 0; k < 3; ++k)
        if (contribution > out.top3Kw[k])
        {
            for (int m = 2; m > k; --m)
            {
                out.top3Kw[m] = out.top3Kw[m - 1];
                out.top3[m] = out.top3[m - 1];
            }
            out.top3Kw[k] = contribution;
            out.top3[k] = s.id;
            break;
        }
}

HeatSample HeatField::Sample(const HeatReceiver& r) const
{
    HeatSample out;
    out.gasTempK = _p.ambientK;
    if (_tiles.empty())
        return out;
    const auto ix = static_cast<std::int32_t>(std::floor(r.x / _p.tileM));
    const auto iz = static_cast<std::int32_t>(std::floor(r.z / _p.tileM));
    const auto keyAt = [](std::int32_t x, std::int32_t z)
    {
        return (static_cast<std::uint32_t>((x + 32768) & 0xFFFF) << 16) |
               static_cast<std::uint32_t>((z + 32768) & 0xFFFF);
    };
    RadAcc rad;
    // Exact sources in the 3 x 3 tiles round it.
    for (std::int32_t dz = -1; dz <= 1; ++dz)
        for (std::int32_t dx = -1; dx <= 1; ++dx)
            if (const Tile* t = FindTile(keyAt(ix + dx, iz + dz)))
                for (std::uint32_t i = t->first; i < t->first + t->count; ++i)
                {
                    const HeatSource& s = _src[i];
                    if (r.excludeId != 0 && (s.id & r.excludeMask) == r.excludeId)
                        continue;
                    AddSource(s, r, out, rad);
                }
    // One aggregate point per farther tile that reaches it.
    const float reach = std::min(_maxTileReach, _p.maxReachM);
    const auto ring = static_cast<std::int32_t>(std::ceil(reach / _p.tileM)) + 1;
    const bool omni = r.nx * r.nx + r.ny * r.ny + r.nz * r.nz < 1e-8f;
    for (std::int32_t dz = -ring; dz <= ring; ++dz)
        for (std::int32_t dx = -ring; dx <= ring; ++dx)
        {
            if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1)
                continue;
            const Tile* t = FindTile(keyAt(ix + dx, iz + dz));
            if (!t || t->powerKw <= 0.0f)
                continue;
            const float cx = t->cx - r.x, cy = t->cy - r.y, cz = t->cz - r.z;
            const float d = std::sqrt(cx * cx + cy * cy + cz * cz);
            if (d > t->reachM || d < 1e-3f)
                continue;
            const float cosine = omni ? 1.0f : std::max(0.0f, (r.nx * cx + r.ny * cy + r.nz * cz) / d);
            const float tau = Transmissivity(d);
            const float q = tau * t->powerKw * cosine / (4.0f * kPi * d * d);
            // (cap) its opacity: q / (tau sigma Tf^4), eps F
            rad.Add(cx, cz, q, q / std::max(tau * t->blackKw, 1.0f));
        }
    // (cap) the radiation, overlapping flames combined (HeatField.hpp)
    out.qRad = _p.radiantOverlap ? rad.Combined() : rad.sum;
    if (rad.sum > 0.0f)
    {
        const float k = out.qRad / rad.sum;
        out.fromX += k * rad.fromX;
        out.fromZ += k * rad.fromZ;
    }
    return out;
}

void HeatField::ClearFootprints()
{
    _feet.clear();
}

void HeatField::AddFootprint(std::uint32_t id, float x, float z, float halfAlong, float halfAcross, float ux, float uz)
{
    const float l = std::sqrt(ux * ux + uz * uz);
    if (l > 1e-6f)
    {
        ux /= l;
        uz /= l;
    }
    else
    {
        ux = 1.0f;
        uz = 0.0f;
    }
    _feet.push_back({id, x, z, halfAlong, halfAcross, ux, uz});
}

std::uint32_t HeatField::RouteEmber(float x, float z) const
{
    for (const Footprint& f : _feet)
    {
        const float dx = x - f.x, dz = z - f.z;
        const float a = dx * f.ux + dz * f.uz, c = -dx * f.uz + dz * f.ux;
        if (std::fabs(a) <= f.ha && std::fabs(c) <= f.hc)
            return f.id;
    }
    return 0;
}

} // namespace Poseidon::firespread
