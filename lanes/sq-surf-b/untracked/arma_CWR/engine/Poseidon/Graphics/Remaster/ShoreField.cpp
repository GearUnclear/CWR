#include <Poseidon/Graphics/Remaster/ShoreField.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Poseidon::remaster
{

namespace
{
std::int16_t Encode(float d)
{
    const float v = std::clamp(d, -ShoreField::kMaxDistance, ShoreField::kMaxDistance) / ShoreField::kRange;
    return static_cast<std::int16_t>(std::lround(v * 32767.0f));
}

float Decode(std::int16_t v)
{
    return std::max(static_cast<float>(v) / 32767.0f, -1.0f) * ShoreField::kRange;
}

// One layer: the signed distance (m) of every texel to the zero line of s
// (s > 0 over the sea). Texels next to a sign change take the first-order
// nearest point on the line (s over its gradient); the rest take their
// neighbours' nearest points in two raster sweeps over the 8 neighbours.
void LayerDistance(const std::vector<float>& s, int m, float texel, std::vector<float>& out)
{
    const size_t n = static_cast<size_t>(m) * m;
    constexpr float kFar = std::numeric_limits<float>::max();
    std::vector<float> px(n, 0.0f), pz(n, 0.0f), d2(n, kFar);
    auto at = [&](int x, int z) { return s[static_cast<size_t>(z) * m + x]; };
    bool any = false;
    for (int z = 0; z < m; ++z)
    {
        for (int x = 0; x < m; ++x)
        {
            const float v = at(x, z);
            bool edge = false;
            const int nx[4] = {x - 1, x + 1, x, x};
            const int nz[4] = {z, z, z - 1, z + 1};
            for (int k = 0; k < 4 && !edge; ++k)
                if (nx[k] >= 0 && nx[k] < m && nz[k] >= 0 && nz[k] < m && (at(nx[k], nz[k]) > 0.0f) != (v > 0.0f))
                    edge = true;
            if (!edge)
                continue;
            // The gradient of s (per metre), one-sided at the grid's edges.
            const int x0 = std::max(x - 1, 0), x1 = std::min(x + 1, m - 1);
            const int z0 = std::max(z - 1, 0), z1 = std::min(z + 1, m - 1);
            const float gx = (at(x1, z) - at(x0, z)) / (static_cast<float>(x1 - x0) * texel);
            const float gz = (at(x, z1) - at(x, z0)) / (static_cast<float>(z1 - z0) * texel);
            const float g2 = gx * gx + gz * gz;
            float ox = 0.0f, oz = 0.0f;
            if (g2 > 1e-12f)
            {
                ox = -v * gx / g2;
                oz = -v * gz / g2;
                // Never farther than the neighbour across the sign change.
                const float o2 = ox * ox + oz * oz;
                if (o2 > texel * texel)
                {
                    const float k = texel / std::sqrt(o2);
                    ox *= k;
                    oz *= k;
                }
            }
            const size_t i = static_cast<size_t>(z) * m + x;
            px[i] = static_cast<float>(x) * texel + ox;
            pz[i] = static_cast<float>(z) * texel + oz;
            d2[i] = ox * ox + oz * oz;
            any = true;
        }
    }
    out.assign(n, 0.0f);
    if (!any)
    {
        for (size_t i = 0; i < n; ++i)
            out[i] = s[i] > 0.0f ? ShoreField::kMaxDistance : -ShoreField::kMaxDistance;
        return;
    }
    auto relax = [&](int x, int z, int qx, int qz)
    {
        if (qx < 0 || qx >= m || qz < 0 || qz >= m)
            return;
        const size_t q = static_cast<size_t>(qz) * m + qx;
        if (d2[q] == kFar)
            return;
        const float dx = static_cast<float>(x) * texel - px[q];
        const float dz = static_cast<float>(z) * texel - pz[q];
        const float c = dx * dx + dz * dz;
        const size_t i = static_cast<size_t>(z) * m + x;
        if (c < d2[i])
        {
            d2[i] = c;
            px[i] = px[q];
            pz[i] = pz[q];
        }
    };
    for (int z = 0; z < m; ++z)
    {
        for (int x = 0; x < m; ++x)
        {
            relax(x, z, x - 1, z);
            relax(x, z, x - 1, z - 1);
            relax(x, z, x, z - 1);
            relax(x, z, x + 1, z - 1);
        }
        for (int x = m - 1; x >= 0; --x)
            relax(x, z, x + 1, z);
    }
    for (int z = m - 1; z >= 0; --z)
    {
        for (int x = m - 1; x >= 0; --x)
        {
            relax(x, z, x + 1, z);
            relax(x, z, x + 1, z + 1);
            relax(x, z, x, z + 1);
            relax(x, z, x - 1, z + 1);
        }
        for (int x = 0; x < m; ++x)
            relax(x, z, x - 1, z);
    }
    for (size_t i = 0; i < n; ++i)
    {
        const float d = std::min(std::sqrt(d2[i]), ShoreField::kMaxDistance);
        out[i] = s[i] > 0.0f ? d : -d;
    }
}
} // namespace

float ShoreField::At(int layer, int x, int z) const
{
    return Decode(distance[(static_cast<size_t>(layer) * size + z) * size + x]);
}

float ShoreGroundHeight(const float* heights, int size, float cellSize, float x, float z)
{
    const float last = static_cast<float>(size - 1);
    const float gx = std::clamp(x / cellSize, 0.0f, last);
    const float gz = std::clamp(z / cellSize, 0.0f, last);
    const int ix = std::min(static_cast<int>(gx), size - 2);
    const int iz = std::min(static_cast<int>(gz), size - 2);
    const float fx = gx - static_cast<float>(ix);
    const float fz = gz - static_cast<float>(iz);
    auto h = [&](int xx, int zz) { return heights[static_cast<size_t>(zz) * size + xx]; };
    const float h00 = h(ix, iz), h10 = h(ix + 1, iz), h01 = h(ix, iz + 1);
    if (fx + fz <= 1.0f)
        return h00 + fx * (h10 - h00) + fz * (h01 - h00);
    const float h11 = h(ix + 1, iz + 1);
    return h11 + (1.0f - fx) * (h01 - h11) + (1.0f - fz) * (h10 - h11);
}

bool BuildShoreField(const float* heights, int size, float cellSize, ShoreField& out, int maxSize,
                     const std::atomic<bool>* cancel)
{
    out = ShoreField{};
    if (!heights || size < 2 || !(cellSize > 0.0f) || maxSize < 2)
        return false;
    // A coarse grid is split into k texels a cell; a fine one (a subdivided
    // island, 12.5 m) takes every step-th vertex: the field is smooth, and a
    // texel near kTargetTexel keeps its build and its memory small.
    int k = std::clamp(static_cast<int>(std::lround(cellSize / ShoreField::kTargetTexel)), 1, 4);
    while (k > 1 && (size - 1) * k + 1 > maxSize)
        --k;
    const int step = k > 1 ? 1 : std::max(static_cast<int>(std::lround(ShoreField::kTargetTexel / cellSize)), 1);
    // A grid wider than maxSize keeps maxSize texels over the whole island.
    const int m = std::max(std::min((size - 1) * k / step + 1, maxSize), 2);
    const float texel = cellSize * static_cast<float>(size - 1) / static_cast<float>(m - 1);
    const size_t n = static_cast<size_t>(m) * m;
    std::vector<float> ground(n);
    for (int z = 0; z < m; ++z)
        for (int x = 0; x < m; ++x)
            ground[static_cast<size_t>(z) * m + x] = ShoreGroundHeight(
                heights, size, cellSize, static_cast<float>(x) * texel, static_cast<float>(z) * texel);
    ShoreField f;
    f.size = m;
    f.texel = texel;
    f.distance.resize(static_cast<size_t>(ShoreField::kLevels) * n);
    std::vector<float> s(n), d;
    for (int layer = 0; layer < ShoreField::kLevels; ++layer)
    {
        if (cancel && cancel->load(std::memory_order_relaxed))
            return false;
        const float level = ShoreField::kLevelBase + ShoreField::kLevelStep * static_cast<float>(layer);
        for (size_t i = 0; i < n; ++i)
            s[i] = level - ground[i];
        LayerDistance(s, m, texel, d);
        std::int16_t* dst = f.distance.data() + static_cast<size_t>(layer) * n;
        for (size_t i = 0; i < n; ++i)
            dst[i] = Encode(d[i]);
    }
    out = std::move(f);
    return true;
}

float SampleShoreField(const ShoreField& field, float x, float z, float level)
{
    if (!field.Valid())
        return ShoreField::kMaxDistance;
    const int m = field.size;
    const float gx = std::clamp(x / field.texel, 0.0f, static_cast<float>(m - 1));
    const float gz = std::clamp(z / field.texel, 0.0f, static_cast<float>(m - 1));
    const int ix = std::min(static_cast<int>(gx), m - 2);
    const int iz = std::min(static_cast<int>(gz), m - 2);
    const float fx = gx - static_cast<float>(ix);
    const float fz = gz - static_cast<float>(iz);
    auto layerAt = [&](int layer)
    {
        const float a = field.At(layer, ix, iz) + (field.At(layer, ix + 1, iz) - field.At(layer, ix, iz)) * fx;
        const float b =
            field.At(layer, ix, iz + 1) + (field.At(layer, ix + 1, iz + 1) - field.At(layer, ix, iz + 1)) * fx;
        return a + (b - a) * fz;
    };
    const float u = std::clamp((level - ShoreField::kLevelBase) / ShoreField::kLevelStep, 0.0f,
                               static_cast<float>(ShoreField::kLevels - 1));
    const int l0 = std::min(static_cast<int>(u), ShoreField::kLevels - 2);
    const float t = u - static_cast<float>(l0);
    const float a = layerAt(l0);
    return a + (layerAt(l0 + 1) - a) * t;
}

} // namespace Poseidon::remaster
