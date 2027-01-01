#include <Poseidon/Graphics/Remaster/CloudField.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <thread>

namespace Poseidon::remaster
{

namespace
{

float Clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float Smoothstep(float a, float b, float x)
{
    const float t = Clamp01((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

std::uint32_t Hash(int x, int y, int z, std::uint32_t seed)
{
    std::uint32_t h = seed * 0x9e3779b9u ^ static_cast<std::uint32_t>(x) * 0x8da6b343u ^
                      static_cast<std::uint32_t>(y) * 0xd8163841u ^ static_cast<std::uint32_t>(z) * 0xcb1ab31fu;
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h = (h ^ (h >> 15)) * 0x846ca68bu;
    return h ^ (h >> 16);
}

float Unit(std::uint32_t h)
{
    return static_cast<float>(h & 0xffffffu) / 16777216.0f;
}

int Wrap(int i, int period)
{
    return ((i % period) + period) % period;
}

// The feature points of a wrapping cell grid, worked out once (one a cell).
class Cells
{
  public:
    Cells(int periodX, int periodY, int periodZ, std::uint32_t seed) : _px(periodX), _py(periodY), _pz(periodZ)
    {
        _points.resize(static_cast<size_t>(_px) * _py * _pz * 3);
        for (int z = 0; z < _pz; ++z)
            for (int y = 0; y < _py; ++y)
                for (int x = 0; x < _px; ++x)
                {
                    const std::uint32_t h = Hash(x, y, z, seed);
                    float* p = &_points[((static_cast<size_t>(z) * _py + y) * _px + x) * 3];
                    p[0] = Unit(h);
                    p[1] = Unit(h * 747796405u + 2891336453u);
                    p[2] = Unit(h * 2654435761u + 1013904223u);
                }
    }
    // Distance to the nearest point, (x, y, z) in cells; `flat` looks at one layer only.
    float Nearest(float x, float y, float z, bool flat = false) const
    {
        const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)),
                  iz = static_cast<int>(std::floor(z));
        const int reach = flat ? 0 : 1;
        float best = 1e9f;
        for (int dz = -reach; dz <= reach; ++dz)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                {
                    const int cx = ix + dx, cy = iy + dy, cz = iz + dz;
                    const float* p =
                        &_points[((static_cast<size_t>(Wrap(cz, _pz)) * _py + Wrap(cy, _py)) * _px + Wrap(cx, _px)) *
                                 3];
                    const float fx = static_cast<float>(cx) + p[0] - x;
                    const float fy = static_cast<float>(cy) + p[1] - y;
                    const float fz = flat ? 0.0f : static_cast<float>(cz) + p[2] - z;
                    best = std::min(best, fx * fx + fy * fy + fz * fz);
                }
        return std::sqrt(best);
    }

  private:
    int _px, _py, _pz;
    std::vector<float> _points;
};

float Fade(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float Grad(std::uint32_t h, float x, float y, float z)
{
    static const float g[12][3] = {{1, 1, 0},  {-1, 1, 0},  {1, -1, 0}, {-1, -1, 0}, {1, 0, 1},  {-1, 0, 1},
                                   {1, 0, -1}, {-1, 0, -1}, {0, 1, 1},  {0, -1, 1},  {0, 1, -1}, {0, -1, -1}};
    const float* v = g[h % 12u];
    return v[0] * x + v[1] * y + v[2] * z;
}

// Gradient noise about 0 (roughly -1..1), the lattice wrapping per axis.
float Perlin(float x, float y, float z, int px, int py, int pz, std::uint32_t seed)
{
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y)),
              iz = static_cast<int>(std::floor(z));
    const float fx = x - static_cast<float>(ix), fy = y - static_cast<float>(iy), fz = z - static_cast<float>(iz);
    float c[2][2][2];
    for (int k = 0; k < 2; ++k)
        for (int j = 0; j < 2; ++j)
            for (int i = 0; i < 2; ++i)
                c[k][j][i] = Grad(Hash(Wrap(ix + i, px), Wrap(iy + j, py), Wrap(iz + k, pz), seed),
                                  fx - static_cast<float>(i), fy - static_cast<float>(j), fz - static_cast<float>(k));
    const float u = Fade(fx), v = Fade(fy), w = Fade(fz);
    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    return lerp(lerp(lerp(c[0][0][0], c[0][0][1], u), lerp(c[0][1][0], c[0][1][1], u), v),
                lerp(lerp(c[1][0][0], c[1][0][1], u), lerp(c[1][1][0], c[1][1][1], u), v), w);
}

// fn(row) for every row of n, on a few threads (each row is its own work, so
// the result does not depend on how many).
template <typename Fn>
void Rows(int n, Fn fn)
{
    const int threads = std::max(1, std::min(8, static_cast<int>(std::thread::hardware_concurrency()) / 2));
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t)
        pool.emplace_back(
            [=]
            {
                for (int i = t; i < n; i += threads)
                    fn(i);
            });
    for (std::thread& t : pool)
        t.join();
}

// Ranks the values: uniform over [0, 1), ties broken by place.
std::vector<float> Equalise(const std::vector<float>& value)
{
    std::vector<std::uint32_t> order(value.size());
    std::iota(order.begin(), order.end(), 0u);
    std::sort(order.begin(), order.end(),
              [&](std::uint32_t a, std::uint32_t b) { return value[a] != value[b] ? value[a] < value[b] : a < b; });
    std::vector<float> out(value.size());
    for (size_t rank = 0; rank < order.size(); ++rank)
        out[order[rank]] = (static_cast<float>(rank) + 0.5f) / static_cast<float>(order.size());
    return out;
}

// Stretches to 0..255 between the values that cut a thousandth off each end.
std::vector<std::uint8_t> Stretch(const std::vector<float>& value)
{
    std::vector<float> sorted = value;
    const size_t cut = value.size() / 1000;
    std::nth_element(sorted.begin(), sorted.begin() + cut, sorted.end());
    const float lo = sorted[cut];
    std::nth_element(sorted.begin(), sorted.end() - 1 - cut, sorted.end());
    const float hi = sorted[sorted.size() - 1 - cut];
    std::vector<std::uint8_t> out(value.size());
    for (size_t i = 0; i < value.size(); ++i)
        out[i] = static_cast<std::uint8_t>(Clamp01((value[i] - lo) / std::max(hi - lo, 1e-6f)) * 255.0f + 0.5f);
    return out;
}

} // namespace

CloudWeather CloudWeatherFor(float skyThrough)
{
    const float c = 1.0f - Clamp01(skyThrough);
    CloudWeather w;
    // Overcast 0 reports 0.04 of cover: that sky stays empty.
    w.cover = c * Smoothstep(0.045f, 0.12f, c);
    w.deck = Smoothstep(0.38f, 0.92f, c);
    // A layer closes half of the gaps the weather's number would leave.
    w.cover += 0.5f * w.deck * (1.0f - w.cover);
    w.storm = Smoothstep(0.9f, 1.0f, c);
    w.tall = 0.35f + 0.65f * Smoothstep(0.05f, 0.45f, c);
    return w;
}

std::vector<std::uint16_t> BuildCloudField(int size, std::uint32_t seed)
{
    if (size < 64 || (size & (size - 1)) != 0)
        return {};
    const size_t count = static_cast<size_t>(size) * size;
    std::vector<float> cells(count), patches(count), tall(count), fibres(count);
    const Cells big(17, 17, 1, seed + 1), mid(31, 31, 1, seed + 2), small(61, 61, 1, seed + 3);
    const Cells patch(9, 9, 1, seed + 4), patchSmall(19, 19, 1, seed + 5);
    Rows(size,
         [&](int y)
         {
             const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(size);
             for (int x = 0; x < size; ++x)
             {
                 const size_t i = static_cast<size_t>(y) * size + x;
                 const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(size);
                 auto perlin = [&](int px, int py, std::uint32_t s)
                 { return Perlin(u * px, v * py, 0.5f, px, py, 1, seed + s); };
                 // Round cells of 1.8, 1 and 0.5 km, their places bent a
                 // little, gathered into groups with open sky between them.
                 const float bx = 0.02f * perlin(13, 13, 21), by = 0.02f * perlin(13, 13, 22);
                 auto bump = [&](const Cells& c, int p)
                 { return 1.0f - std::min(c.Nearest((u + bx) * p, (v + by) * p, 0.0f, true), 1.0f); };
                 const float groups = perlin(4, 4, 23) + 0.5f * perlin(9, 9, 24);
                 cells[i] = 0.9f * bump(big, 17) + 0.45f * bump(mid, 31) + 0.2f * bump(small, 61) + 0.55f * groups;
                 patches[i] = bump(patch, 9) + 0.4f * bump(patchSmall, 19) + 0.6f * perlin(5, 5, 25);
                 tall[i] = perlin(7, 7, 26) + 0.5f * perlin(15, 15, 27);
                 // Thin fibres along one way, bent by a slow swirl, in patches.
                 const float sx = 0.05f * perlin(3, 3, 31) + 0.015f * perlin(8, 8, 32);
                 const float sy = 0.05f * perlin(3, 3, 33) + 0.015f * perlin(8, 8, 34);
                 auto fibre = [&](int px, int py, std::uint32_t s)
                 { return Perlin((u + sx) * px, (v + sy) * py, 0.5f, px, py, 1, seed + s); };
                 fibres[i] =
                     fibre(5, 22, 35) + 0.6f * fibre(11, 53, 36) + 0.35f * fibre(23, 109, 37) + 0.9f * perlin(4, 4, 38);
             }
         });
    cells = Equalise(cells);
    patches = Equalise(patches);
    tall = Equalise(tall);
    fibres = Equalise(fibres);
    std::vector<std::uint16_t> out(count * 4);
    for (size_t i = 0; i < count; ++i)
    {
        const float* from[4] = {&cells[i], &patches[i], &tall[i], &fibres[i]};
        for (int c = 0; c < 4; ++c)
            out[i * 4 + c] = static_cast<std::uint16_t>(*from[c] * 65535.0f + 0.5f);
    }
    return out;
}

float CloudFieldThreshold(float cover)
{
    const float c = Clamp01(cover);
    const float a = 1.0f - kCloudFieldShare2, b = kCloudFieldShare2; // a >= b
    // The share above t: 1 - t^2 / 2ab up to b, then linear, then the same
    // curve from the top.
    const float corner = 0.5f * b / a; // the share under b, and above a
    if (c <= corner)
        return 1.0f - std::sqrt(2.0f * a * b * c);
    if (c >= 1.0f - corner)
        return std::sqrt(2.0f * a * b * (1.0f - c));
    return a * (1.0f - c) + 0.5f * b;
}

std::uint32_t CloudPlaceSeed(const char* island, const char* mission, int year, int dayOfYear)
{
    // FNV-1a. Upper and lower case are one: a file name's differs from PC to PC.
    std::uint32_t h = 0x811c9dc5u;
    auto add = [&](std::uint32_t byte) { h = (h ^ (byte & 0xffu)) * 0x01000193u; };
    for (const char* text : {island, mission})
    {
        for (const char* c = text; c && *c; ++c)
            add(static_cast<std::uint32_t>(*c >= 'A' && *c <= 'Z' ? *c - 'A' + 'a' : *c));
        add(0xffu);
    }
    for (int v : {year, dayOfYear})
        for (int i = 0; i < 4; ++i)
            add(static_cast<std::uint32_t>(v) >> (8 * i));
    return h ? h : 1u;
}

CloudPlace CloudPlaceFor(double position, std::uint32_t seed)
{
    CloudPlace place;
    place.position = position;
    place.seed = seed;
    if (seed == 0)
        return place;
    for (int i = 0; i < 4; ++i)
    {
        std::uint32_t h = seed + 0x9e3779b9u * static_cast<std::uint32_t>(i + 1);
        h = (h ^ (h >> 16)) * 0x85ebca6bu;
        h = (h ^ (h >> 13)) * 0xc2b2ae35u;
        h ^= h >> 16;
        place.shift[i] = static_cast<float>(h >> 8) / 16777216.0f * (i < 2 ? kCloudFieldTile : kCloudFieldTile2);
    }
    return place;
}

float CloudFieldDriftWrapped(double cloudsPosition, float metresPerUnit, float direction, float tile, float origin)
{
    const double d = std::fmod(cloudsPosition * metresPerUnit * direction + origin, static_cast<double>(tile));
    return static_cast<float>(d < 0.0 ? d + tile : d);
}

float CloudFieldShadowShare(const CloudWeather& weather, float sunElevationDeg)
{
    const float up = std::sin(std::max(sunElevationDeg, 4.0f) / 57.29578f);
    const float lean = std::sqrt(std::max(1.0f - up * up, 0.0f)) / up;
    // Fitted to the shadow map's mean (sun at 4 to 70 degrees, every cover):
    // within 0.06 of it. The clouds' thin rims and round bases let some light
    // by, and a cumulus some through (kCloudFieldThrough); the last term closes
    // the gaps of a full layer.
    const float cover = Clamp01(weather.cover);
    const float above = std::min(0.93f * cover * cover / (cover + 0.165f) + 0.096f * std::pow(cover, 12.0f), 1.0f);
    const float share = 1.0f - std::pow(1.0f - above, 1.0f + 0.39f * weather.tall * lean);
    return share * (1.0f - kCloudFieldThrough * (1.0f - weather.deck));
}

CloudShadowTurn CloudShadowTurnFor(float now, float stripAt, float lastAt, bool fresh, bool changing, float seconds)
{
    CloudShadowTurn turn;
    const float since = now - stripAt;
    // (A time that ran backwards is another game's: a load, a restart.)
    turn.whole = fresh || since < 0.0f || now < lastAt || now - lastAt > kCloudShadowGap;
    if (turn.whole)
        turn.strips = kCloudShadowStrips;
    else if (since >= (changing ? 0.5f * kCloudShadowEvery : kCloudShadowEvery))
        turn.strips = changing || since > kCloudShadowSlow ? 2 : 1;
    turn.share = turn.whole ? 1.0f : 1.0f - std::exp(-since / std::max(seconds, 0.01f));
    return turn;
}

std::vector<std::uint8_t> BuildCloudShapeNoise(int size, std::uint32_t seed)
{
    if (size < 32 || (size & (size - 1)) != 0)
        return {};
    const size_t count = static_cast<size_t>(size) * size * size;
    std::vector<float> billow(count), lump(count);
    const Cells c1(5, 5, 5, seed + 1), c2(11, 11, 11, seed + 2), c3(23, 23, 23, seed + 3);
    Rows(size,
         [&](int k)
         {
             for (int j = 0; j < size; ++j)
                 for (int i = 0; i < size; ++i)
                 {
                     const float x = (static_cast<float>(i) + 0.5f) / static_cast<float>(size);
                     const float y = (static_cast<float>(j) + 0.5f) / static_cast<float>(size);
                     const float z = (static_cast<float>(k) + 0.5f) / static_cast<float>(size);
                     auto perlin = [&](int p, std::uint32_t s)
                     { return Perlin(x * p, y * p, z * p, p, p, p, seed + s); };
                     auto bump = [&](const Cells& c, int p)
                     {
                         const float d = std::min(c.Nearest(x * p, y * p, z * p), 1.0f);
                         return 1.0f - d * d; // round on top, sharp in the creases
                     };
                     const size_t at = (static_cast<size_t>(k) * size + j) * size + i;
                     const float soft = perlin(4, 11) + 0.5f * perlin(9, 12);
                     billow[at] = 0.6f * bump(c1, 5) + 0.3f * bump(c2, 11) + 0.15f * bump(c3, 23) + 0.35f * soft;
                     lump[at] = soft + 0.25f * perlin(17, 13) + 0.12f * perlin(31, 14);
                 }
         });
    const std::vector<std::uint8_t> r = Stretch(billow), g = Stretch(lump);
    std::vector<std::uint8_t> out(count * 2);
    for (size_t i = 0; i < count; ++i)
    {
        out[i * 2 + 0] = r[i];
        out[i * 2 + 1] = g[i];
    }
    return out;
}

std::vector<std::uint8_t> BuildCloudDetailNoise(int size, std::uint32_t seed)
{
    if (size < 32 || (size & (size - 1)) != 0)
        return {};
    std::vector<float> value(static_cast<size_t>(size) * size * size);
    const Cells c1(4, 4, 4, seed + 1), c2(8, 8, 8, seed + 2), c3(15, 15, 15, seed + 3);
    Rows(size,
         [&](int k)
         {
             for (int j = 0; j < size; ++j)
                 for (int i = 0; i < size; ++i)
                 {
                     const float x = (static_cast<float>(i) + 0.5f) / static_cast<float>(size);
                     const float y = (static_cast<float>(j) + 0.5f) / static_cast<float>(size);
                     const float z = (static_cast<float>(k) + 0.5f) / static_cast<float>(size);
                     auto bump = [&](const Cells& c, int p)
                     {
                         const float d = std::min(c.Nearest(x * p, y * p, z * p), 1.0f);
                         return 1.0f - d * d;
                     };
                     value[(static_cast<size_t>(k) * size + j) * size + i] =
                         0.6f * bump(c1, 4) + 0.3f * bump(c2, 8) + 0.15f * bump(c3, 15);
                 }
         });
    return Stretch(value);
}

} // namespace Poseidon::remaster
