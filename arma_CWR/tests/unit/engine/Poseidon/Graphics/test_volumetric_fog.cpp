#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <Poseidon/Graphics/Remaster/FeatureGates.hpp>
#include <Poseidon/Graphics/Remaster/FeatureSwitches.hpp>
#include <Poseidon/Graphics/Remaster/PostStages.hpp>
#include <Poseidon/Graphics/Remaster/TerrainHorizon.hpp>
#include <Poseidon/Graphics/Remaster/VolumetricFog.hpp>
#include <PoseidonGL33/EngineGL33_Lighting.hpp>

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// The volumetric fog and atmosphere (Graphics/Remaster/VolumetricFog.hpp, EngineGL33_PostFog.cpp): the froxel
// grid and its exponential slices, the medium's weather and time rules, the
// classic fog's moved edge, the fog floor, the Air stage's plan and gate, and
// the shaders' agreement with the C++ mirrors.

using namespace Poseidon::remaster;
namespace gl = Poseidon::gl33lighting;

namespace
{

int CountOf(const std::string& text, const std::string& needle)
{
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size()))
        ++n;
    return n;
}

FogInputs ClearNoon()
{
    FogInputs in;
    in.sunElevationDeg = 60.0f;
    in.sunAzimuthDeg = 180.0f;
    in.viewDistance = 3000.0f;
    in.fogStart = 900.0f;
    in.fogEnd = 2980.0f;
    return in;
}

// The forward fog factor as finishFragment takes it: the classic linear
// factor times the edge scale, clamped at 1.
float ForwardFog(float d, float start, float end, float scale)
{
    const float classic = std::clamp(1.0f - (d - start) / (end - start), 0.0f, 1.0f);
    return std::min(classic * scale, 1.0f);
}

} // namespace

TEST_CASE("Volumetric fog: a 1080p grid of 12 px cells and 64 slices, coarser and finer by quality", "[remaster][fog]")
{
    const FogGrid g = FogGridFor(1920, 1080, 1.0f);
    CHECK(g.cellsX == 160);
    CHECK(g.cellsY == 90);
    CHECK(g.slices == 64);
    CHECK(g.cellPixels == 12);
    const FogGrid lo = FogGridFor(1920, 1080, 0.0f);
    CHECK(lo.cellPixels == 16);
    CHECK(lo.slices == 48);
    CHECK(lo.cellsY == 68); // rounded up: the last row covers the bottom edge
    const FogGrid hi = FogGridFor(1920, 1080, 2.0f);
    CHECK(hi.cellPixels == 8);
    CHECK(hi.slices == 96);
    // Out-of-range knob values clamp to the ends; every grid writes whole
    // eight-slice draws.
    CHECK(FogGridFor(1920, 1080, 7.0f).slices == 96);
    CHECK(FogGridFor(1920, 1080, -3.0f).slices == 48);
    for (float q : {0.0f, 1.0f, 2.0f})
        CHECK(FogGridFor(1280, 720, q).slices % kFogSlicesPerDraw == 0);
    CHECK(FogGridFor(0, 1080, 1.0f).slices == 0);
}

TEST_CASE("Volumetric fog: the slices are exponential, about a metre deep at the eye, and invert", "[remaster][fog]")
{
    for (float zFar : {400.0f, 1500.0f, 4000.0f, 6000.0f})
        for (int slices : {48, 64, 96})
        {
            CAPTURE(zFar, slices);
            const float k = FogDepthK(zFar, slices);
            const float first = FogSliceDepth(1.0f / static_cast<float>(slices), zFar, k);
            CHECK(first == Catch::Approx(kFogFirstSliceMetres * 64.0f / static_cast<float>(slices)).epsilon(0.02));
            CHECK(FogSliceDepth(0.0f, zFar, k) == Catch::Approx(0.0f).margin(1e-4));
            CHECK(FogSliceDepth(1.0f, zFar, k) == Catch::Approx(zFar).epsilon(1e-4));
            float last = -1.0f;
            for (int i = 0; i <= 32; ++i)
            {
                const float t = static_cast<float>(i) / 32.0f;
                const float z = FogSliceDepth(t, zFar, k);
                CHECK(z > last); // deeper slice by slice
                last = z;
                CHECK(FogSliceCoord(z, zFar, k) == Catch::Approx(t).margin(1e-4));
            }
        }
    // A short range is already finer than a metre per slice: even slices.
    CHECK(FogDepthK(30.0f, 64) < 1e-2f);
    CHECK(FogSliceDepth(0.5f, 30.0f, FogDepthK(30.0f, 64)) == Catch::Approx(15.0f).epsilon(1e-3));
    CHECK(FogSliceCoord(1e6f, 1000.0f, 5.0f) == 1.0f);
}

TEST_CASE("Volumetric fog: the weather visibility is the classic engine's tactical range", "[remaster][fog]")
{
    // Landscape.cpp: no fog and no rain see the view distance; heavy rain
    // 350 m; full fog 5 % of 900 m.
    CHECK(WeatherVisibility(0.0f, 0.0f, 3000.0f) == Catch::Approx(3000.0f));
    CHECK(WeatherVisibility(0.0f, 1.0f, 3000.0f) == Catch::Approx(350.0f));
    CHECK(WeatherVisibility(1.0f, 0.0f, 3000.0f) == Catch::Approx(45.0f));
    float last = 1e9f;
    for (int i = 0; i <= 10; ++i)
    {
        const float v = WeatherVisibility(static_cast<float>(i) / 10.0f, 0.0f, 1500.0f);
        CHECK(v <= last);
        last = v;
    }
}

TEST_CASE("Volumetric fog: the weather fog reaches the classic visibility's opacity at sea level", "[remaster][fog]")
{
    // A level line of sight at the fog floor through setFog 0.3 with VD 1500:
    // what is left of a surface at the classic fog's end is a small share, and
    // about half at two thirds of it, where the classic linear fog is half
    // (a light mist: about two thirds at a third of it; the first 150 m keep
    // more than 60 %).
    FogInputs in = ClearNoon();
    in.viewDistance = 1500.0f;
    in.fog = 0.3f;
    in.fogEnd = WeatherVisibility(in.fog, 0.0f, in.viewDistance);
    in.fogStart = in.fogEnd * 0.4f;
    const FogMedium m = ComputeFogMedium(in, LightingTuning{}, true);
    CHECK(m.weatherSigma > 0.0f);
    const float sigma = FogExtinctionAt(m, 0.0f, 0.0f);
    const float left = std::exp(-sigma * in.fogEnd);
    CHECK(left < 0.45f);
    CHECK(left > 0.001f);
    CHECK(std::exp(-sigma * 0.66f * in.fogEnd) < 0.6f);
    CHECK(std::exp(-sigma * 0.33f * in.fogEnd) < 0.8f);
    CHECK(std::exp(-sigma * 0.33f * in.fogEnd) > 0.55f);
    CHECK(std::exp(-sigma * 150.0f) > 0.6f);
    // It thins upward from the fog floor: a hilltop 600 m up sees farther.
    CHECK(FogExtinctionAt(m, 600.0f, 0.0f) < 0.6f * sigma);
}

TEST_CASE("Volumetric fog: clear noon is thin haze and blue air; grey sky, rain and fog thicken it", "[remaster][fog]")
{
    const LightingTuning t{};
    const FogMedium noon = ComputeFogMedium(ClearNoon(), t, true);
    CHECK(noon.hazeSigma == Catch::Approx(kHazeClear));
    CHECK(noon.rayleigh == Catch::Approx(kRayleighScale));
    CHECK(noon.weatherSigma == 0.0f);
    CHECK(noon.mistSigma == 0.0f);   // no morning, no night, a clear sky
    CHECK(noon.groundSigma == 0.0f); // and no humid ground air
    // Far hills 3 km out at noon sit in visible air, not in a wash (the full
    // density; the near thinning leaves them more: an 8 km summer visibility).
    const float noonLeft = std::exp(-FogExtinctionAt(noon, 50.0f, 0.0f) * 3000.0f);
    CHECK(noonLeft > 0.12f);
    CHECK(noonLeft < 0.45f);

    // A broken sky (the blue sky with its sunlit cumulus) keeps nearly the
    // clear air; a grey deck thickens the haze and brings the mist.
    FogInputs broken = ClearNoon();
    broken.skyThrough = 0.5f;
    CHECK(ComputeFogMedium(broken, t, true).hazeSigma < 1.25f * noon.hazeSigma);
    FogInputs grey = ClearNoon();
    grey.skyThrough = 0.0f;
    const FogMedium overcast = ComputeFogMedium(grey, t, true);
    CHECK(overcast.hazeSigma > 2.0f * noon.hazeSigma);
    CHECK(overcast.mistSigma > 0.0f);
    CHECK(overcast.groundSigma > 0.0f);

    FogInputs wet = grey;
    wet.rain = 1.0f;
    const FogMedium rain = ComputeFogMedium(wet, t, true);
    CHECK(rain.weatherSigma > 0.0f);
    // Rain's air is mostly its weather fog: the whole is thicker than the dry
    // deck's haze.
    CHECK(rain.hazeSigma + rain.weatherSigma > overcast.hazeSigma);
    CHECK(rain.mistSigma > overcast.mistSigma);
    CHECK(rain.weatherHeight == Catch::Approx(kRainHazeHeight));

    // The knobs: density scales every part, 0 clears the air.
    LightingTuning thick;
    thick.fogDensity = 2.0f;
    CHECK(ComputeFogMedium(wet, thick, true).hazeSigma == Catch::Approx(2.0f * rain.hazeSigma));
    LightingTuning none;
    none.fogDensity = 0.0f;
    const FogMedium clear = ComputeFogMedium(wet, none, true);
    CHECK(FogExtinctionAt(clear, 0.0f, 0.0f) == 0.0f);
    LightingTuning noMist;
    noMist.fogMist = 0.0f;
    CHECK(ComputeFogMedium(wet, noMist, true).mistSigma == 0.0f);

    // A dry evening toward a low sun: no humid air, no mist, nothing to veil
    // the near field.
    FogInputs evening = ClearNoon();
    evening.sunElevationDeg = 9.0f;
    evening.sunAzimuthDeg = 280.0f;
    const FogMedium low = ComputeFogMedium(evening, t, true);
    CHECK(low.groundSigma == 0.0f);
    CHECK(low.mistSigma == 0.0f);
}

TEST_CASE("Volumetric fog: a misty morning is a weather event the date seeds", "[remaster][fog]")
{
    CHECK(FogDayOfYear(1985, 1, 1) == 0);
    CHECK(FogDayOfYear(1985, 7, 5) == 185);
    CHECK(FogDayOfYear(1984, 3, 1) == 60); // a leap year
    int misty = 0;
    for (int d = 0; d < 365; ++d)
    {
        const float e = FogMistEvent(1985, d, 1.0f, 0.0f);
        CHECK(e == FogMistEvent(1985, d, 1.0f, 0.0f)); // the same day every run
        if (e > 0.0f)
        {
            ++misty;
            CHECK(e >= 0.6f);
            CHECK(e <= 1.0f);
            // A grey sky and rain only add misty days.
            CHECK(FogMistEvent(1985, d, 0.0f, 1.0f) > 0.0f);
        }
    }
    // About kMistChanceClear of clear days.
    CHECK(misty > 110);
    CHECK(misty < 180);
}

TEST_CASE("Volumetric fog: the valley mist fills on a misty morning, pools under its top and drops off above",
          "[remaster][fog]")
{
    // An eastern sun from 6 degrees under the horizon, full around sunrise,
    // gone by 24 degrees; a western sun gives no morning.
    CHECK(FogMorningWeight(-10.0f, 70.0f) == 0.0f);
    CHECK(FogMorningWeight(2.0f, 70.0f) == Catch::Approx(1.0f));
    CHECK(FogMorningWeight(16.0f, 70.0f) > 0.0f);
    CHECK(FogMorningWeight(16.0f, 70.0f) < 1.0f);
    CHECK(FogMorningWeight(25.0f, 70.0f) == 0.0f);
    CHECK(FogMorningWeight(2.0f, 290.0f) == 0.0f);

    // A misty and a clear day of the same summer.
    int mistyDay = -1, clearDay = -1;
    for (int d = 150; d < 250 && (mistyDay < 0 || clearDay < 0); ++d)
    {
        if (FogMistEvent(1985, d, 1.0f, 0.0f) > 0.0f)
            mistyDay = mistyDay < 0 ? d : mistyDay;
        else
            clearDay = clearDay < 0 ? d : clearDay;
    }
    REQUIRE(mistyDay >= 0);
    REQUIRE(clearDay >= 0);
    FogInputs dawn = ClearNoon();
    dawn.sunElevationDeg = 1.0f;
    dawn.sunAzimuthDeg = 65.0f;
    dawn.dayOfYear = clearDay;
    const FogMedium clearDawn = ComputeFogMedium(dawn, LightingTuning{}, true);
    CHECK(clearDawn.mistSigma == 0.0f);
    CHECK(clearDawn.groundSigma == 0.0f);
    dawn.dayOfYear = mistyDay;
    const FogMedium m = ComputeFogMedium(dawn, LightingTuning{}, true);
    CHECK(m.mistEvent > 0.0f);
    CHECK(m.mistSigma == Catch::Approx(kMistSigma * m.mistEvent));
    CHECK(m.morning == Catch::Approx(1.0f));
    CHECK(m.groundSigma > 0.0f);
    // Inside the layer the full density; above its top it falls off.
    const float floorY = 40.0f;
    const float layer = 30.0f;
    const float inside = FogExtinctionAt(m, floorY + 10.0f, floorY, 1e4f, layer);
    const float ridge = FogExtinctionAt(m, floorY + 200.0f, floorY, 1e4f, layer);
    CHECK(inside > 4.0f * ridge);
    CHECK(inside ==
          Catch::Approx(FogExtinctionAt(m, floorY + layer * m.mistLayer - 1.0f, floorY, 1e4f, layer)).epsilon(0.05));
    // No layer (a plain, the open sea): no mist (the humid ground air stays;
    // with kMistSigma 2e-3 it is a larger share of the layer's density).
    CHECK(FogExtinctionAt(m, floorY + 5.0f, floorY, 1e4f, 0.0f) < 0.35f * inside);
    // The same hour in the evening light of that day keeps under a third.
    FogInputs dusk = dawn;
    dusk.sunAzimuthDeg = 295.0f;
    const FogMedium e = ComputeFogMedium(dusk, LightingTuning{}, true);
    CHECK(e.mistSigma > 0.15f * m.mistSigma);
    CHECK(e.mistSigma < 0.35f * m.mistSigma);
}

TEST_CASE("Volumetric fog: the mist layer follows the local relief: valleys hold one, the open sea none",
          "[remaster][fog]")
{
    // A valley along z at x = 32 with slopes rising 8 m per 50 m cell, a flat
    // plain at 30 m on the right and the sea on the left edge.
    const int n = 64;
    const float cell = 50.0f;
    std::vector<float> h(static_cast<size_t>(n) * n);
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
            h[static_cast<size_t>(z) * n + x] = x < 20    ? -20.0f
                                                : x >= 50 ? 30.0f
                                                          : 30.0f + 8.0f * std::fabs(static_cast<float>(x - 32));
    const std::vector<float> floorY = BuildFogFloor(h.data(), n, cell);
    const std::vector<float> layer = BuildFogLayer(h.data(), floorY, n, cell);
    REQUIRE(layer.size() == h.size());
    auto at = [&](int x, int z) { return layer[static_cast<size_t>(z) * n + x]; };
    CHECK(at(32, 32) > 10.0f);               // the valley holds a layer
    CHECK(at(32, 32) <= kMistLayerMax);      // never deeper than the cap
    CHECK(at(2, 32) == Catch::Approx(0.0f)); // the open sea none
    // Nothing for a floor of another size.
    CHECK(BuildFogLayer(h.data(), std::vector<float>(3), n, cell).empty());
}

// ---- AI sight is the simulation's, and it is the drawn air -------------------

namespace
{

// A misty morning in fog: the weather and the time the simulation and the
// renderer both read (WorldFogInputs).
FogInputs MistyMorning()
{
    FogInputs in = ClearNoon();
    in.sunElevationDeg = 3.0f;
    in.sunAzimuthDeg = 80.0f;
    in.skyThrough = 0.3f;
    in.fog = 0.3f;
    in.viewDistance = 1500.0f;
    in.fogStart = 450.0f;
    in.fogEnd = 1500.0f;
    return in;
}

// A foggy night: setFog 0.3 at a 900 m view distance, the classic fog's range
// as Landscape.cpp sets it at night (its tactical range 0.75 of the day's:
// about 483 m, the start 0.4 of it).
FogInputs FoggyNight()
{
    FogInputs in;
    in.sunElevationDeg = -25.0f;
    in.sunAzimuthDeg = 300.0f;
    in.nightEffect = 1.0f;
    in.skyThrough = 0.7f;
    in.fog = 0.3f;
    in.viewDistance = 900.0f;
    in.fogStart = 193.0f;
    in.fogEnd = 483.0f;
    in.dayOfYear = 200;
    return in;
}

// A valley 64 x 64 cells of 50 m: walls at 90 m, a floor at 20 m between
// x 20 and 44 (the mist pools there).
std::vector<float> ValleyHeights(int n)
{
    std::vector<float> h(static_cast<size_t>(n) * n);
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
            h[static_cast<size_t>(z) * n + x] = (x >= 20 && x <= 44) ? 20.0f : 90.0f;
    return h;
}

// A plain at 20 m (no mist layer anywhere), 64 x 64 cells of 50 m.
std::shared_ptr<const FogSightMap> PlainMap(float aridity = 0.0f)
{
    auto map = std::make_shared<FogSightMap>();
    map->size = 64;
    map->cellSize = 50.0f;
    map->ground.assign(64 * 64, 20.0f);
    map->floorY.assign(64 * 64, 20.0f);
    map->layer.assign(64 * 64, 0.0f);
    map->aridity = aridity;
    return map;
}

// The classic tactical fog's visibility (Scene.cpp FogExponential over the
// classic fog's range): what AI sight took before it followed the drawn air.
float ClassicTactical(float d, float start, float end)
{
    if (d >= end)
        return 0.0f;
    if (d <= start)
        return 1.0f;
    return std::exp(-2.9957323f * (d - start) / end);
}

// What the drawn air leaves along a line, integrated finely: the medium's
// extinction with its near thinning around `from` (FogSeenExtinctionAt) and
// the forward fog's edge. Independent of the eight-sample march.
// With `banksBound` the mist takes its drifting banks' upper bound
// (FogSightMistBound), as AI sight does.
float DrawnAlong(const FogMedium& m, const FogSightMap& map, const float from[3], const float to[3],
                 bool banksBound = false, int samples = 2000)
{
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    double tau = 0.0;
    for (int i = 0; i < samples; ++i)
    {
        const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(samples);
        const float x = from[0] + dx * t, y = from[1] + dy * t, z = from[2] + dz * t;
        const int gx = std::clamp(static_cast<int>(std::lround(x / map.cellSize)), 0, map.size - 1);
        const int gz = std::clamp(static_cast<int>(std::lround(z / map.cellSize)), 0, map.size - 1);
        const size_t c = static_cast<size_t>(gz) * map.size + gx;
        tau += FogSeenExtinctionAt(m, y, map.floorY[c], y - map.ground[c], map.layer[c], len * t);
        if (banksBound)
        {
            const float d = len * t;
            const float u = std::clamp((d - kMistNearFrom) / (kMistNearTo - kMistNearFrom), 0.0f, 1.0f);
            const float mistKeep = kMistNearKeep + (1.0f - kMistNearKeep) * u * u * (3.0f - 2.0f * u);
            tau += (FogSightMistBound(m, y, map.floorY[c], y - map.ground[c], map.layer[c]) -
                    FogSightExtinctionAt(m, y, map.floorY[c], y - map.ground[c], map.layer[c])) *
                   mistKeep;
        }
    }
    return FogEdgeKeep(m, len) * std::min(static_cast<float>(std::exp(-tau * len / samples)), FogClassicFloor(m, len));
}

// The old link's share (before AI sight followed the whole drawn air): the
// classic tactical fog times the humid ground air and the mist alone.
float OldAiShare(const FogMedium& m, const FogSightMap& map, const float from[3], const float to[3])
{
    const float dx = to[0] - from[0], dy = to[1] - from[1], dz = to[2] - from[2];
    const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    double tau = 0.0;
    constexpr int kN = 2000;
    for (int i = 0; i < kN; ++i)
    {
        const float t = (static_cast<float>(i) + 0.5f) / kN;
        const float x = from[0] + dx * t, y = from[1] + dy * t, z = from[2] + dz * t;
        const int gx = std::clamp(static_cast<int>(std::lround(x / map.cellSize)), 0, map.size - 1);
        const int gz = std::clamp(static_cast<int>(std::lround(z / map.cellSize)), 0, map.size - 1);
        const size_t c = static_cast<size_t>(gz) * map.size + gx;
        const float keep =
            kMistNearKeep +
            (1.0f - kMistNearKeep) * std::clamp((len * t - kMistNearFrom) / (kMistNearTo - kMistNearFrom), 0.0f, 1.0f);
        tau += FogSightExtinctionAt(m, y, map.floorY[c], y - map.ground[c], map.layer[c]) * keep;
    }
    return ClassicTactical(len, m.fogStart, m.fogEnd) * static_cast<float>(std::exp(-tau * len / kN));
}

} // namespace

TEST_CASE("Volumetric fog: AI sight takes the whole medium the player sees", "[remaster][fog][aisight]")
{
    const float a[3] = {500.0f, 45.0f, 500.0f};
    const float b[3] = {1100.0f, 45.0f, 500.0f};
    PublishFogSight(nullptr);
    CHECK_FALSE(FogSightActive());
    CHECK(FogSightTransmittance(a, b) == 1.0f);
    // A flat valley floor at 40 m under a 30 m layer, on a misty morning.
    auto map = std::make_shared<FogSightMap>();
    map->size = 64;
    map->cellSize = 50.0f;
    map->ground.assign(64 * 64, 40.0f);
    map->floorY.assign(64 * 64, 40.0f);
    map->layer.assign(64 * 64, 30.0f);
    auto misty = std::make_shared<FogSightSnapshot>();
    misty->volumetric = true;
    misty->medium.mistSigma = kMistSigma;
    misty->medium.fogEnd = 5000.0f;
    misty->medium.fogEdgeScale = VolFogEdgeScale(0.0f, 5000.0f);
    misty->map = map;
    PublishFogSight(misty);
    CHECK(FogSightActive());
    // 600 m through the layer: over half of it gone (kMistSigma 2e-3); the
    // same line 300 m up, clear.
    CHECK(FogSightTransmittance(a, b) < 0.45f);
    const float up[2][3] = {{500.0f, 340.0f, 500.0f}, {1100.0f, 340.0f, 500.0f}};
    CHECK(FogSightTransmittance(up[0], up[1]) > 0.95f);
    // The clear haze alone takes its share too (the old link took only the
    // mist and the humid air, and handed a clear medium nothing).
    auto hazy = std::make_shared<FogSightSnapshot>(*misty);
    hazy->medium = FogMedium{};
    hazy->medium.hazeSigma = 1.0e-3f;
    hazy->medium.hazeNearKeep = 1.0f;
    hazy->medium.fogEnd = 5000.0f;
    hazy->medium.fogEdgeScale = VolFogEdgeScale(0.0f, 5000.0f);
    PublishFogSight(hazy);
    CHECK(FogSightActive());
    CHECK(FogSightTransmittance(up[0], up[1]) < 0.75f);
    // Past the classic fog's end the drawn world ends, and so does AI sight.
    auto shortRange = std::make_shared<FogSightSnapshot>(*hazy);
    shortRange->medium.fogStart = 100.0f;
    shortRange->medium.fogEnd = 500.0f;
    shortRange->medium.fogEdgeScale = VolFogEdgeScale(100.0f, 500.0f);
    PublishFogSight(shortRange);
    CHECK(FogSightTransmittance(a, b) == 0.0f);
    // A snapshot already handed out stays whole when the next one lands.
    const std::shared_ptr<const FogSightSnapshot> held = FogSightNow();
    PublishFogSight(misty);
    CHECK(held->medium.fogEnd == 500.0f);
    CHECK(FogSightTransmittance(*held, a, b) == 0.0f);
    PublishFogSight(nullptr);
    CHECK_FALSE(FogSightActive());
}

TEST_CASE("Volumetric fog: AI sight is the drawn air along the same line, the edge included",
          "[remaster][fog][aisight]")
{
    const std::vector<float> h = ValleyHeights(64);
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), 64, 50.0f);
    REQUIRE(map);
    REQUIRE(map->Valid());
    FogInputs dusty = ClearNoon();
    dusty.aridity = 1.0f;
    FogInputs grey = MistyMorning();
    grey.skyThrough = 0.0f;
    grey.rain = 0.4f;
    struct Case
    {
        const char* name;
        FogInputs in;
    };
    const Case cases[] = {{"clear noon", ClearNoon()},
                          {"misty morning", MistyMorning()},
                          {"foggy night", FoggyNight()},
                          {"grey rain", grey}};
    const float lines[][2][3] = {
        {{1100.0f, 21.7f, 1000.0f}, {1100.0f, 21.7f, 1500.0f}}, // along the valley floor, 500 m
        {{1100.0f, 21.7f, 400.0f}, {1100.0f, 21.7f, 1800.0f}},  // the same, 1400 m
        {{600.0f, 92.0f, 600.0f}, {2600.0f, 92.0f, 1400.0f}},   // ridge to ridge over the valley
        {{1100.0f, 21.7f, 1000.0f}, {1110.0f, 22.0f, 1120.0f}}, // 120 m, inside the near thinning
    };
    for (const Case& c : cases)
    {
        INFO("weather: " << c.name);
        const std::shared_ptr<const FogSightSnapshot> s = MakeFogSightSnapshot(c.in, false, map);
        REQUIRE(s->volumetric);
        // The renderer's medium while its fog draws, with the shipped knobs.
        const FogMedium drawn = ComputeFogMedium(c.in, LightingTuning{}, true);
        CHECK(s->medium.hazeSigma == drawn.hazeSigma);
        CHECK(s->medium.rayleigh == drawn.rayleigh);
        CHECK(s->medium.weatherSigma == drawn.weatherSigma);
        CHECK(s->medium.groundSigma == drawn.groundSigma);
        CHECK(s->medium.mistSigma == drawn.mistSigma);
        CHECK(s->medium.fogEnd == drawn.fogEnd);
        CHECK(s->medium.fogEdgeScale == drawn.fogEdgeScale);
        for (const auto& line : lines)
        {
            INFO("line from " << line[0][0] << "," << line[0][2] << " to " << line[1][0] << "," << line[1][2]);
            const float ai = FogSightTransmittance(*s, line[0], line[1]);
            CHECK(ai == FogSightTransmittanceThrough(drawn, *map, line[0], line[1]));
            // Eight samples come close to the finely integrated drawn air
            // with the mist's banks at their most, the lesser of the views
            // from either end; never clearer than the even mist drawn.
            const float fine = std::min(DrawnAlong(drawn, *map, line[0], line[1], true),
                                        DrawnAlong(drawn, *map, line[1], line[0], true));
            CHECK(ai == Catch::Approx(fine).margin(0.03).epsilon(0.08));
            const float even =
                std::min(DrawnAlong(drawn, *map, line[0], line[1]), DrawnAlong(drawn, *map, line[1], line[0]));
            CHECK(ai <= even + 0.03f);
            CHECK(ai == Catch::Approx(FogSightTransmittance(*s, line[1], line[0])).epsilon(1e-5)); // both ways
        }
    }
    // The dust of an arid island is the map's: the same weather over sand
    // takes more than over grass.
    const std::shared_ptr<const FogSightMap> green = PlainMap(0.0f), sand = PlainMap(1.0f);
    const float from[3] = {500.0f, 21.7f, 500.0f};
    const float to[3] = {1500.0f, 21.7f, 500.0f};
    const float overGrass = FogSightTransmittance(*MakeFogSightSnapshot(ClearNoon(), false, green), from, to);
    const float overSand = FogSightTransmittance(*MakeFogSightSnapshot(ClearNoon(), false, sand), from, to);
    CHECK(overSand < 0.75f * overGrass);
    CHECK(overSand == FogSightTransmittanceThrough(ComputeFogMedium(dusty, LightingTuning{}, true), *sand, from, to));
}

TEST_CASE("Volumetric fog: AI sight never sees through fog the old link let it", "[remaster][fog][aisight]")
{
    const std::shared_ptr<const FogSightMap> plain = PlainMap(0.0f);
    // The foggy night: the drawn weather fog is about 5.6 times the classic
    // fog's (kNightFogBoost). A man 200 and 300 m away.
    const FogInputs night = FoggyNight();
    const std::shared_ptr<const FogSightSnapshot> s = MakeFogSightSnapshot(night, false, plain);
    for (float d : {200.0f, 300.0f})
    {
        INFO("foggy night, " << d << " m");
        const float from[3] = {500.0f, 21.7f, 500.0f};
        const float to[3] = {500.0f + d, 21.7f, 500.0f};
        const float ai = FogSightTransmittance(*s, from, to);
        const float old = OldAiShare(s->medium, *plain, from, to);
        CHECK(ai ==
              Catch::Approx(std::min(DrawnAlong(s->medium, *plain, from, to), DrawnAlong(s->medium, *plain, to, from)))
                  .margin(0.02)
                  .epsilon(0.08));
        CHECK(ai < 0.3f);  // the drawn fog leaves under a third of a man
        CHECK(old > 0.4f); // where the old link left about half or more
        CHECK(ai < 0.5f * old);
    }
    // Desert dust at clear noon: the old link took nothing of it, the AI's
    // share did not move with the island's sand.
    FogInputs noon = ClearNoon();
    noon.fogStart = 450.0f;
    noon.fogEnd = 1500.0f;
    noon.viewDistance = 1500.0f;
    const float from[3] = {500.0f, 21.7f, 500.0f};
    const float to[3] = {1300.0f, 21.7f, 500.0f};
    const std::shared_ptr<const FogSightSnapshot> grass = MakeFogSightSnapshot(noon, false, PlainMap(0.0f));
    const std::shared_ptr<const FogSightSnapshot> sand = MakeFogSightSnapshot(noon, false, PlainMap(1.0f));
    CHECK(sand->medium.dustSigma > 0.0f);
    CHECK(OldAiShare(sand->medium, *plain, from, to) == OldAiShare(grass->medium, *plain, from, to));
    CHECK(FogSightTransmittance(*sand, from, to) < 0.75f * FogSightTransmittance(*grass, from, to));
    // A grey day's haze over the hilltops (no ground air or mist up there):
    // the old link's share was the clear day's, the drawn air is thicker.
    FogInputs dull = noon;
    dull.skyThrough = 0.0f;
    const float high[2][3] = {{500.0f, 400.0f, 500.0f}, {1700.0f, 400.0f, 500.0f}};
    const std::shared_ptr<const FogSightSnapshot> clear = MakeFogSightSnapshot(noon, false, plain);
    const std::shared_ptr<const FogSightSnapshot> deck = MakeFogSightSnapshot(dull, false, plain);
    CHECK(OldAiShare(deck->medium, *plain, high[0], high[1]) ==
          Catch::Approx(OldAiShare(clear->medium, *plain, high[0], high[1])));
    CHECK(FogSightTransmittance(*deck, high[0], high[1]) < 0.85f * FogSightTransmittance(*clear, high[0], high[1]));
}

TEST_CASE("Volumetric fog: AI sight out of a mist bank is no clearer than the player's view into it",
          "[remaster][fog][aisight]")
{
    // The drawn air keeps the eye's own surroundings legible (the near
    // thinning), so a camera inside a valley's mist sees out more clearly
    // than a camera on the ridge sees in. An AI in the bank must not see the
    // player on the ridge better than that player sees the AI, and the other
    // way round.
    const std::vector<float> h = ValleyHeights(64);
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), 64, 50.0f);
    REQUIRE(map);
    // Without the classic weather floor, which caps both views alike here.
    auto made = std::make_shared<FogSightSnapshot>(*MakeFogSightSnapshot(MistyMorning(), false, map));
    made->medium.classicFloor = false;
    const std::shared_ptr<const FogSightSnapshot> s = made;
    REQUIRE(s->medium.mistSigma > 0.0f);
    const float bank[3] = {1900.0f, 21.7f, 1000.0f};  // in the valley's mist
    const float ridge[3] = {2600.0f, 91.7f, 1000.0f}; // on the wall, over it
    const float out = FogSeenTransmittanceFrom(s->medium, *map, bank, ridge);
    const float in = FogSeenTransmittanceFrom(s->medium, *map, ridge, bank);
    INFO("seen from the bank " << out << ", from the ridge " << in);
    REQUIRE(out > in + 0.02f); // the asymmetry is real
    const float aiInBank = FogSightTransmittance(*s, bank, ridge);
    const float aiOnRidge = FogSightTransmittance(*s, ridge, bank);
    constexpr float kUlp = 1e-5f; // the two ends march the samples in opposite orders
    CHECK(aiInBank == Catch::Approx(aiOnRidge).epsilon(kUlp));
    CHECK(aiInBank <= in + kUlp);   // no clearer than the player on the ridge sees the AI
    CHECK(aiOnRidge <= out + kUlp); // nor than the player in the bank sees the AI
    // The mist's banks at their most (FogSightMistBound) leave AI sight below
    // the even mist's view in.
    CHECK(aiInBank < in);
}

TEST_CASE("Volumetric fog: with the Lighting row on Classic, AI sight is the classic fog only",
          "[remaster][fog][aisight]")
{
    const std::vector<float> h = ValleyHeights(64);
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), 64, 50.0f);
    REQUIRE(map);
    const float a[3] = {1100.0f, 21.7f, 1000.0f};
    const float b[3] = {1100.0f, 21.7f, 1500.0f};
    for (const FogInputs& in : {MistyMorning(), FoggyNight(), ClearNoon()})
    {
        const std::shared_ptr<const FogSightSnapshot> classic = MakeFogSightSnapshot(in, true, map);
        CHECK_FALSE(classic->volumetric);
        CHECK(classic->map == map); // the renderer's fog floor keeps its map
        CHECK(FogSightTransmittance(*classic, a, b) == 1.0f);
        PublishFogSight(classic);
        CHECK_FALSE(FogSightActive());
        CHECK(FogSightMapInUse() == map);
        CHECK(FogSightTransmittance(a, b) == 1.0f);
        const std::shared_ptr<const FogSightSnapshot> remastered = MakeFogSightSnapshot(in, false, map);
        CHECK(remastered->volumetric);
        CHECK(FogSightTransmittance(*remastered, a, b) < 1.0f);
    }
    // No island: the classic fog, whatever the row.
    CHECK_FALSE(MakeFogSightSnapshot(MistyMorning(), false, nullptr)->volumetric);
    PublishFogSight(nullptr);
}

TEST_CASE("Volumetric fog: AI sight takes the shipped knobs, never the machine's", "[remaster][fog][aisight]")
{
    // MakeFogSightSnapshot takes no LightingTuning: the dev knobs (fogDensity,
    // fogMist), the render path's switches and the fog's quality cannot reach
    // it. Its medium is the shipped tuning's drawn medium.
    const std::vector<float> h = ValleyHeights(64);
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), 64, 50.0f);
    REQUIRE(map);
    const float a[3] = {1100.0f, 21.7f, 1000.0f};
    const float b[3] = {1100.0f, 21.7f, 1500.0f};
    const FogInputs in = MistyMorning();
    const std::shared_ptr<const FogSightSnapshot> s = MakeFogSightSnapshot(in, false, map);
    const float shipped = FogSightTransmittanceThrough(ComputeFogMedium(in, LightingTuning{}, true), *map, a, b);
    CHECK(FogSightTransmittance(*s, a, b) == shipped);
    for (float density : {0.5f, 2.0f})
        for (float mist : {0.0f, 3.0f})
        {
            LightingTuning dev;
            dev.fogDensity = density;
            dev.fogMist = mist;
            dev.postEffects = false;
            dev.remastered = false;
            dev.fogQuality = 0.0f;
            // The drawn air on that machine moves; AI sight does not.
            CHECK(FogSightTransmittanceThrough(ComputeFogMedium(in, dev, true), *map, a, b) != shipped);
            CHECK(FogSightTransmittance(*MakeFogSightSnapshot(in, false, map), a, b) == shipped);
        }
    // The render path's gates are not an input either (the engine-level pin
    // is World/test_fog_sight_link.cpp).
    // Deterministic: the same inputs give the same bits.
    for (int i = 0; i < 3; ++i)
        CHECK(FogSightTransmittance(*MakeFogSightSnapshot(FoggyNight(), false, map), a, b) ==
              FogSightTransmittance(*MakeFogSightSnapshot(FoggyNight(), false, map), a, b));
}

TEST_CASE("Volumetric fog: AI sight works without a renderer", "[remaster][fog][aisight]")
{
    // A dedicated server or a headless client: no GL, no terrain horizon map.
    // The sight map comes straight from the heights (and the ground colours),
    // sampled as the horizon map samples them, so its fog floor and its
    // aridity are the ones the renderer draws with.
    const int n = 40;
    std::vector<float> h(static_cast<size_t>(n) * n);
    std::vector<float> rgb(static_cast<size_t>(n) * n * 3);
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
        {
            const size_t i = static_cast<size_t>(z) * n + x;
            h[i] = 20.0f + 3.0f * std::fabs(static_cast<float>(x - 20)) + 0.5f * static_cast<float>(z % 7);
            // Sand on the east three quarters, grass on the west.
            const bool east = x >= 10;
            rgb[i * 3 + 0] = east ? 0.78f : 0.35f;
            rgb[i * 3 + 1] = east ? 0.66f : 0.45f;
            rgb[i * 3 + 2] = east ? 0.48f : 0.22f;
        }
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), n, 25.0f, 16, rgb.data());
    REQUIRE(map);
    TerrainHorizonOptions options;
    options.maxSize = 16;
    options.threads = 1;
    TerrainHorizonMap horizon;
    REQUIRE(BuildTerrainHorizonMap(h.data(), n, 25.0f, options, horizon, rgb.data()));
    CHECK(map->size == horizon.size);
    CHECK(map->cellSize == horizon.cellSize);
    CHECK(map->ground == horizon.height);
    CHECK(map->floorY == BuildFogFloor(horizon.height.data(), horizon.size, horizon.cellSize));
    CHECK(map->aridity == FogAridity(horizon.groundTint, horizon.height));
    CHECK(map->aridity > 0.1f);
    CHECK(map->aridity < 0.9f);
    CHECK(BuildFogSightMap(h.data(), n, 25.0f, 16)->aridity == 0.0f);
    CHECK(BuildFogSightMap(nullptr, n, 25.0f) == nullptr);
    CHECK(BuildFogSightMap(h.data(), 1, 25.0f) == nullptr);

    const std::shared_ptr<const FogSightSnapshot> s = MakeFogSightSnapshot(MistyMorning(), false, map);
    CHECK(s->volumetric);
    CHECK(s->medium.dustSigma > 0.0f);
    const float from[3] = {500.0f, 22.0f, 100.0f};
    const float to[3] = {500.0f, 22.0f, 800.0f};
    CHECK(FogSightTransmittance(*s, from, to) < 1.0f);
    FogInputs withDust = MistyMorning();
    withDust.aridity = map->aridity;
    CHECK(FogSightTransmittance(*s, from, to) ==
          FogSightTransmittanceThrough(ComputeFogMedium(withDust, LightingTuning{}, true), *map, from, to));
}

TEST_CASE("Volumetric fog: off, the forward fog is the classic one; on, it keeps only the view-distance edge",
          "[remaster][fog]")
{
    FogInputs in = ClearNoon();
    in.fogStart = 600.0f;
    in.fogEnd = 1500.0f;
    const FogMedium off = ComputeFogMedium(in, LightingTuning{}, false);
    CHECK(off.fogEdgeScale == 1.0f);
    CHECK(FogExtinctionAt(off, 0.0f, 0.0f) == 0.0f);
    CHECK(off.zFar == Catch::Approx(1500.0f));
    const FogMedium on = ComputeFogMedium(in, LightingTuning{}, true);
    CHECK(on.fogEdgeScale > 1.0f);
    // The scaled factor is the classic linear fog from kFogEdgeStart of the
    // end: no fog before it, the full fog at the end, a straight line between.
    const float edge = kFogEdgeStart * in.fogEnd;
    for (float d : {100.0f, 600.0f, 1000.0f, edge - 1.0f})
        CHECK(ForwardFog(d, in.fogStart, in.fogEnd, on.fogEdgeScale) == Catch::Approx(1.0f));
    CHECK(ForwardFog(in.fogEnd, in.fogStart, in.fogEnd, on.fogEdgeScale) == Catch::Approx(0.0f).margin(1e-5));
    const float mid = 0.5f * (edge + in.fogEnd);
    CHECK(ForwardFog(mid, in.fogStart, in.fogEnd, on.fogEdgeScale) == Catch::Approx(0.5f).epsilon(1e-3));
    // An empty range keeps the classic factor.
    CHECK(VolFogEdgeScale(500.0f, 500.0f) == 1.0f);
    CHECK(VolFogEdgeScale(1400.0f, 1500.0f) == 1.0f);
}

TEST_CASE("Volumetric fog: the fog floor is the lowest ground nearby, smooth, and never below the sea",
          "[remaster][fog]")
{
    // A valley along z at x = 32 (40 m deep per cell of slope), on 50 m cells,
    // and a sea on the left edge.
    const int n = 64;
    const float cell = 50.0f;
    std::vector<float> h(static_cast<size_t>(n) * n);
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
            h[static_cast<size_t>(z) * n + x] = x < 4 ? -20.0f : 30.0f + 8.0f * std::fabs(static_cast<float>(x - 32));
    const std::vector<float> floorY = BuildFogFloor(h.data(), n, cell);
    REQUIRE(floorY.size() == h.size());
    auto at = [&](int x, int z) { return floorY[static_cast<size_t>(z) * n + x]; };
    // In and beside the valley the floor is the valley's bottom (30 m), on
    // the slopes far up it stays low, so the mist pools along the valley.
    CHECK(at(32, 32) == Catch::Approx(30.0f).margin(1.0f));
    CHECK(at(36, 32) == Catch::Approx(30.0f).margin(2.0f));
    CHECK(at(50, 32) < h[static_cast<size_t>(32) * n + 50] - 60.0f);
    // The sea holds its mist at the water: never below 0.
    for (float v : floorY)
        CHECK(v >= 0.0f);
    CHECK(at(2, 10) == Catch::Approx(0.0f).margin(1e-3));
    // Nothing for an empty grid.
    CHECK(BuildFogFloor(nullptr, n, cell).empty());
    CHECK(BuildFogFloor(h.data(), 1, cell).empty());
}

TEST_CASE("Volumetric fog: the Air stage applies it with the world depth and replaces the legacy shafts",
          "[remaster][fog][PostStages]")
{
    PostFrameInputs in;
    in.fog = true;
    in.sunShafts = 1.0f;
    in.shaftWeight = 0.5f;
    PostStagePlan plan = PlanPostStages(in);
    CHECK(plan.Runs(PostStage::Resolve));
    CHECK(plan.Runs(PostStage::Air));
    CHECK_FALSE(plan.Runs(PostStage::Shafts));
    CHECK(plan.Runs(PostStage::Composite));
    // The fog alone asks for the pass.
    PostFrameInputs alone;
    alone.fog = true;
    CHECK(PlanPostStages(alone).Runs(PostStage::Air));
    CHECK(PlanPostStages(alone).Runs(PostStage::Composite));
    // No world depth and none saved: no fog (a vehicle interior with the
    // world's depth saved runs it, test_post_stages.cpp). An optics overlay (glow off): the fog
    // still runs, its apply leaves the overlay's mask as drawn (else
    // the mist popped away whenever the player aimed).
    for (bool depth : {false, true})
        for (bool glow : {false, true})
        {
            PostFrameInputs f = in;
            f.worldDepth = depth;
            f.glow = glow;
            const PostStagePlan p = PlanPostStages(f);
            CHECK(p.Runs(PostStage::Air) == depth);
        }
    // Without the fog the shafts run as before.
    in.fog = false;
    plan = PlanPostStages(in);
    CHECK_FALSE(plan.Runs(PostStage::Air));
    CHECK(plan.Runs(PostStage::Shafts));
}

TEST_CASE("Volumetric fog: it supersedes the air pass, whose gates it turns off while it runs",
          "[remaster][fog][FeatureGates]")
{
    GateInputs in;
    in.sunElevationDeg = 8.0f;
    in.sunAzimuthDeg = 90.0f; // a morning sun in view: the air pass's beams and mist would run
    in.sunViewAngleDeg = 20.0f;
    LightingTuning t{};
    const FeatureGates on = ComputeFeatureGates(in, t);
    CHECK(on[Feature::VolFog].on);
    for (Feature f : {Feature::AirBeams, Feature::AirHaze, Feature::ValleyMist})
    {
        CAPTURE(GetFeatureInfo(f).key);
        CHECK_FALSE(on[f].on);
        CHECK(std::string(on[f].reason) == "volFog runs in its place");
    }
    t.features.volFog = 0.0f;
    const FeatureGates off = ComputeFeatureGates(in, t);
    CHECK(off[Feature::AirHaze].on);
    CHECK(off[Feature::ValleyMist].on);
    CHECK(off[Feature::AirBeams].on);
    // With the gates forced on (gates=0) the fog still takes their place.
    LightingTuning forced{};
    forced.gates = false;
    CHECK_FALSE(ComputeFeatureGates(in, forced)[Feature::AirHaze].on);
}

TEST_CASE("Volumetric fog: the switch has landed with its knobs; its gate needs the post pass and a drawn world",
          "[remaster][fog][FeatureGates]")
{
    const FeatureInfo& info = GetFeatureInfo(Feature::VolFog);
    CHECK(info.landed);
    CHECK(std::string(info.key) == "volFog");
    CHECK(std::string(info.gpuSection) == "air");
    for (const char* knob : {"fogDensity", "fogQuality", "fogMist", "fogSun", "fogLights"})
    {
        CAPTURE(knob);
        const LightingKey* k = FindLightingKey(knob);
        REQUIRE(k != nullptr);
        CHECK(std::string(k->parent) == "volFog");
        CHECK(KeyDefault(*k) == 1.0f);
    }
    LightingTuning t{};
    GateInputs in;
    CHECK(ComputeFeatureGates(in, t)[Feature::VolFog].on);
    GateInputs interior = in;
    interior.interior = true;
    CHECK(ComputeFeatureGates(interior, t)[Feature::VolFog].on); // drawn out of a cockpit too
    GateInputs optics = in;
    optics.optics = true;
    // A gunner's optic overlay keeps the fog (the apply leaves its mask alone).
    CHECK(ComputeFeatureGates(optics, t)[Feature::VolFog].on);
    GateInputs nv = in;
    nv.nightVision = true;
    CHECK(ComputeFeatureGates(nv, t)[Feature::VolFog].on); // drawn over the intensified frame
    LightingTuning noPost = t;
    noPost.postEffects = false;
    CHECK_FALSE(ComputeFeatureGates(in, noPost)[Feature::VolFog].on);
    LightingTuning off = t;
    off.features.volFog = 0.0f;
    CHECK_FALSE(ComputeFeatureGates(in, off)[Feature::VolFog].on);
    // Night, rain, fog, noon: always on (it replaces the distance fog).
    GateInputs night = in;
    night.nightEffect = 1.0f;
    night.sunElevationDeg = -30.0f;
    night.fog = 0.5f;
    night.rainDensity = 1.0f;
    CHECK(ComputeFeatureGates(night, t)[Feature::VolFog].on);
}

TEST_CASE("Volumetric fog: the shaders read the slices and the medium the way VolumetricFog.cpp lays them out",
          "[remaster][fog][Shaders]")
{
    const std::string inject = gl::PostShaderSource(gl::PostShader::FogInject);
    const std::string integrate = gl::PostShaderSource(gl::PostShader::FogIntegrate);
    const std::string apply = gl::PostShaderSource(gl::PostShader::FogApply);
    REQUIRE_FALSE(inject.empty());
    // The injection reads the rig and the world's cloud and canopy terms from
    // the pasted pieces, once each.
    CHECK(CountOf(inject, gl::LitConstantsBlock()) == 1);
    CHECK(CountOf(inject, gl::kRemasterTerrainCloudsGLSL) == 1);
    // FogSliceDepth in the injection and the integration, FogSliceCoord in
    // the apply and the reprojection.
    const std::string depth = "fogDepth.x * (exp(fogDepth.y * t) - 1.0) * fogDepth.z";
    CHECK(CountOf(inject, depth) == 1);
    CHECK(CountOf(integrate, depth) == 1);
    CHECK(CountOf(apply, "log(1.0 + max(z, 0.0) * (exp(fogDepth.y) - 1.0) / fogDepth.x) / fogDepth.y") == 1);
    CHECK(CountOf(inject, "log(1.0 + pv.z * (exp(prevProj.w) - 1.0) / prevProj.z) / prevProj.w") == 1);
    // Eight slices per draw, eight outputs.
    for (const std::string* s : {&inject, &integrate})
        for (int i = 0; i < kFogSlicesPerDraw; ++i)
            CHECK(CountOf(*s, "layout(location = " + std::to_string(i) + ") out vec4 fog" + std::to_string(i) + ";") ==
                  1);
    // The physical Rayleigh air of Atmosphere.hpp, at sea level.
    CHECK(CountOf(inject, "vec3(5.802e-6, 13.558e-6, 33.1e-6)") == 1);
    // The near field: the low beam the shading uses (FrameLights.hpp).
    const std::string nearPass = gl::PostShaderSource(gl::PostShader::FogNear);
    REQUIRE_FALSE(nearPass.empty());
    CHECK(CountOf(nearPass, gl::LitConstantsBlock()) == 1);
    CHECK(CountOf(nearPass, "const float kAirBeamCutLow = -0.005;") == 1);
    CHECK(CountOf(nearPass, "const float kAirBeamCutHigh = 0.025;") == 1);
    CHECK(CountOf(nearPass, "const float kAirBeamHotBand = -0.03;") == 1);
    CHECK(FogNearSteps(1.0f) == 20);
    CHECK(FogNearSteps(9.0f) == 32);
    // The eye's near thinning and the ground air's pooling in the shaders are
    // the C++ ones.
    CHECK(CountOf(inject, "const float kHazeNearFrom = 200.0;") == 1);
    CHECK(kHazeNearFrom == 200.0f);
    CHECK(CountOf(inject, "const float kGroundAirTop = 20.0;") == 1);
    CHECK(kGroundAirTop == 20.0f);
    CHECK(CountOf(inject, "const float kGroundAirFade = 30.0;") == 1);
    CHECK(kGroundAirFade == 30.0f);
    CHECK(CountOf(inject, "const float kDustNearKeep = 0.3;") == 1);
    CHECK(kDustNearKeep == 0.3f);
    CHECK(CountOf(inject, "const float kDustNearFrom = 100.0;") == 1);
    CHECK(kDustNearFrom == 100.0f);
    CHECK(CountOf(inject, "const float kDustNearTo = 1500.0;") == 1);
    CHECK(kDustNearTo == 1500.0f);
    CHECK(CountOf(inject, "overFloor / 80.0") == 1);
    CHECK(kGroundHazePool == 80.0f);
    CHECK(CountOf(inject, "const float kMistNearKeep = 0.15;") == 1);
    CHECK(kMistNearKeep == 0.15f);
    // The apply reads the rig (the sun's glow past the far end) once, and
    // closes small gaps of nearer geometry before it looks the volume up.
    CHECK(CountOf(apply, gl::LitConstantsBlock()) == 1);
    CHECK(CountOf(apply, "float zg = fogGapZ(zRaw);") == 1);
    // The night glow's program has its four modes.
    const std::string glow = gl::PostShaderSource(gl::PostShader::FogGlow);
    REQUIRE_FALSE(glow.empty());
    CHECK(CountOf(glow, "int mode = int(glowCtl.x + 0.5);") == 1);
    // The forward fog keeps only the edge through litHaze.x (the surfaces'
    // share reads the same factor).
    CHECK(CountOf(gl::RemasterFragmentCommon(), "r0.rgb = mix(fogC, r0.rgb, min(vFogTC * (1.0 + litHaze.x), 1.0));") ==
          1);
}

namespace
{

// A mirror of the injection and its history, to see what a way of sampling
// the cells leaves in the volume over time. A grid of cells looks at a smooth
// medium: a field over the cells' footprint plus a depth term whose gradient
// differs from cell to cell, as at the mist's top where the far slices are
// hundreds of metres deep. Each frame a cell takes the weighted mean of the
// medium at its taps (offsets in cells, and in slices from the slice's
// centre) and keeps 0.88 of its last frame's value (kFogHistoryShare 0.12,
// read at the cell's centre and reprojected for the camera's pan, which
// slides the medium across the grid). The residual is a cell's value less the
// medium at its centre, so the change the camera explains is taken out.
//   pump   the swing over frames of a 5 x 5 block's mean residual (about 60
//          px at 1080p, what the apply's lookup and the eye average): a
//          residual of one sign over whole regions pumps the far haze;
//   travel the correlation between one frame's change of the residual and
//          the last frame's change, at the best cell lag other than zero
//          (less any at lag zero): a pattern that slides through the fog
//          reads as wind, however small its block mean;
//   still  the largest change of a cell's residual from one frame to the
//          next: with the camera held, nothing should move at all.
struct FogTap
{
    double x = 0.0, y = 0.0, z = 0.0, w = 1.0;
};

struct FogSamplingResidual
{
    double pump = 0.0;
    double travel = 0.0;
    double still = 0.0;
};

// tapsOf(cellX, cellY, frame, taps) fills the cell's taps for that frame.
template <class TapsOf>
FogSamplingResidual MeasureFogSampling(TapsOf tapsOf, double panCellsPerFrame)
{
    constexpr int kN = 40, kFrames = 240, kWarm = 80, kLag = 2, kEdge = 4;
    constexpr double kShare = 0.12, kTwoPi = 6.283185307179586;
    auto medium = [](double x, double y, double z)
    {
        const double g = 1.0 + 0.5 * std::sin(0.21 * x) * std::cos(0.17 * y);
        return std::sin(kTwoPi * (0.083 * x + 0.047 * y)) + 0.6 * std::cos(kTwoPi * (0.031 * x - 0.058 * y)) +
               g * (0.9 * z + 0.4 * z * z);
    };
    auto idx = [](int x, int y) { return static_cast<std::size_t>(y) * kN + static_cast<std::size_t>(x); };
    std::vector<double> hist(kN * kN, 0.0), next(kN * kN, 0.0), res(kN * kN, 0.0), prevRes(kN * kN, 0.0),
        change(kN * kN, 0.0), prevChange(kN * kN, 0.0);
    std::vector<double> lagSum((2 * kLag + 1) * (2 * kLag + 1), 0.0), blocks;
    std::vector<FogTap> taps;
    int lagFrames = 0;
    FogSamplingResidual out;
    for (int frame = 0; frame < kFrames; ++frame)
    {
        const double pan = panCellsPerFrame * frame;
        for (int y = 0; y < kN; ++y)
            for (int x = 0; x < kN; ++x)
            {
                taps.clear();
                tapsOf(x, y, frame, taps);
                double v = 0.0;
                for (const FogTap& t : taps)
                    v += t.w * medium(x + pan + t.x, y + t.y, t.z);
                double h = v;
                if (frame > 0)
                {
                    // Last frame's cell under this cell's centre: the pan moved
                    // the medium by panCellsPerFrame cells (linear, clamped).
                    const double px = std::min(x + panCellsPerFrame, kN - 1.0);
                    const int x0 = static_cast<int>(std::floor(px));
                    const int x1 = std::min(x0 + 1, kN - 1);
                    const double f = px - x0;
                    const double hp = hist[idx(x0, y)] * (1.0 - f) + hist[idx(x1, y)] * f;
                    h = hp + kShare * (v - hp);
                }
                next[idx(x, y)] = h;
                res[idx(x, y)] = h - medium(x + pan, y, 0.0);
            }
        hist.swap(next);
        if (frame > 0)
        {
            for (std::size_t i = 0; i < res.size(); ++i)
                change[i] = res[i] - prevRes[i];
            if (frame >= kWarm)
            {
                for (int y = kEdge; y < kN - kEdge; ++y)
                    for (int x = kEdge; x < kN - kEdge; ++x)
                        out.still = std::max(out.still, std::fabs(change[idx(x, y)]));
                if (frame > kWarm)
                {
                    ++lagFrames;
                    for (int dy = -kLag; dy <= kLag; ++dy)
                        for (int dx = -kLag; dx <= kLag; ++dx)
                        {
                            double sa = 0.0, sb = 0.0, saa = 0.0, sbb = 0.0, sab = 0.0;
                            int n = 0;
                            for (int y = kEdge; y < kN - kEdge; ++y)
                                for (int x = kEdge; x < kN - kEdge; ++x)
                                {
                                    const double a = change[idx(x, y)], b = prevChange[idx(x + dx, y + dy)];
                                    sa += a;
                                    sb += b;
                                    saa += a * a;
                                    sbb += b * b;
                                    sab += a * b;
                                    ++n;
                                }
                            const double va = saa - sa * sa / n, vb = sbb - sb * sb / n;
                            const double rho =
                                (va < 1e-20 || vb < 1e-20) ? 0.0 : (sab - sa * sb / n) / std::sqrt(va * vb);
                            lagSum[static_cast<std::size_t>((dy + kLag) * (2 * kLag + 1) + dx + kLag)] += rho;
                        }
                }
            }
            prevChange.swap(change);
        }
        prevRes = res;
        if (frame >= kWarm)
        {
            double block = 0.0;
            for (int y = 18; y < 23; ++y)
                for (int x = 18; x < 23; ++x)
                    block += res[idx(x, y)] / 25.0;
            blocks.push_back(block);
        }
    }
    double mean = 0.0;
    for (double b : blocks)
        mean += b / static_cast<double>(blocks.size());
    double var = 0.0;
    for (double b : blocks)
        var += (b - mean) * (b - mean) / static_cast<double>(blocks.size());
    out.pump = std::sqrt(var);
    const double atZero = std::max(lagSum[static_cast<std::size_t>(kLag * (2 * kLag + 1) + kLag)] / lagFrames, 0.0);
    double best = 0.0;
    for (int dy = -kLag; dy <= kLag; ++dy)
        for (int dx = -kLag; dx <= kLag; ++dx)
            if (dx != 0 || dy != 0)
                best = std::max(best,
                                lagSum[static_cast<std::size_t>((dy + kLag) * (2 * kLag + 1) + dx + kLag)] / lagFrames);
    out.travel = std::max(best - atZero, 0.0);
    return out;
}

} // namespace

TEST_CASE("Volumetric fog: the injection samples fixed points of each cell, so its history can neither pump nor travel",
          "[remaster][fog][Shaders]")
{
    // Two earlier samplings failed in a dawn valley. One jittered point per cell at the
    // frame's golden-ratio offset: the history's residual of the jitter had
    // the same sign over whole regions, and the far haze and the valley mist
    // pumped as one sheet. Then that offset turned per cell by an
    // interleaved-gradient pattern: the pump went, but the pattern
    // is a ramp over the cells, so with the frame's step the next frame's
    // field was this frame's read one cell over, and the residual slid
    // through the fog about a cell per frame: wind. Now each cell's two taps
    // are fixed (VolumetricFog.hpp kFogTapZ, kFogTapXY) and the history is
    // read at the cell's centre through a fixed blur (kFogHistoryBlur).
    const std::string inject = gl::PostShaderSource(gl::PostShader::FogInject);
    REQUIRE_FALSE(inject.empty());
    CHECK(CountOf(inject, "const float kFogTapZ[2] = float[2](0.25, 0.75);") == 1);
    CHECK(kFogTapZ[0] == 0.25f);
    CHECK(kFogTapZ[1] == 0.75f);
    CHECK(CountOf(inject, "const vec2 kFogTapXY[2] = vec2[2](vec2(-0.25, -0.25), vec2(0.25, 0.25));") == 1);
    CHECK(kFogTapXY[0][0] == -0.25f);
    CHECK(kFogTapXY[0][1] == -0.25f);
    CHECK(kFogTapXY[1][0] == 0.25f);
    CHECK(kFogTapXY[1][1] == 0.25f);
    CHECK(CountOf(inject, "const float kFogHistoryBlur = 0.25;") == 1);
    CHECK(kFogHistoryBlur == 0.25f);
    // Each tap weighted by the metres of its half of the slice, on the column
    // through its own point of the cell.
    CHECK(CountOf(inject, "float w = fogSliceDepth((s + kFogTapZ[i] + 0.25) / fogGrid.z) - "
                          "fogSliceDepth((s + kFogTapZ[i] - 0.25) / fogGrid.z);") == 1);
    CHECK(CountOf(inject, "acc += w * fogCell(g_tapDir[i] * fogSliceDepth((s + kFogTapZ[i]) / fogGrid.z));") == 1);
    CHECK(CountOf(inject, "vec2 ndcI = (gl_FragCoord.xy + kFogTapXY[i]) / fogGrid.xy * 2.0 - 1.0;") == 1);
    CHECK(CountOf(inject, "vec2 ndc = gl_FragCoord.xy / fogGrid.xy * 2.0 - 1.0;") == 1);
    // The history at the cell's centre (read at the sample point it was a
    // leaky sum of the offsets, not their average), through the fixed blur.
    CHECK(CountOf(inject, "vec3 rel = dirZ * fogSliceDepth((s + 0.5) / fogGrid.z);") == 1);
    CHECK(CountOf(inject, "vec3 tq = vec3(puv, pt), te = vec3(kFogHistoryBlur) / fogGrid.xyz;") == 1);
    CHECK(CountOf(inject, "cur = mix(hist, cur, fogFrame.z);") == 1);
    // Nothing in the injection moves with the frame: no jitter is read and no
    // per-cell pattern is left.
    CHECK(CountOf(inject, "fogDepth.w") == 0);
    CHECK(CountOf(inject, "fogFrame.xy") == 0);
    CHECK(CountOf(inject, "fogCellNoise") == 0);
    CHECK(CountOf(inject, "g_cellJitter") == 0);

    // The mirror, at the dawn valley's slow pan (0.9 px a frame, 0.075 of a
    // 12 px cell) and with the camera held.
    auto fract = [](double x) { return x - std::floor(x); };
    auto gradient = [&](double x, double y) { return fract(52.9829189 * fract(x * 0.06711056 + y * 0.00583715)); };
    auto frameWide = [&](int, int, int frame, std::vector<FogTap>& taps)
    {
        taps.push_back({fract(0.7548776662 * frame) - 0.5, fract(0.5698402910 * frame) - 0.5,
                        fract(0.6180339887 * frame) - 0.5, 1.0});
    };
    auto perCell = [&](int x, int y, int frame, std::vector<FogTap>& taps)
    {
        const double px = x + 0.5, py = y + 0.5, slice = 40.0;
        taps.push_back({fract(fract(0.7548776662 * frame) + gradient(px + 17.0, py + 59.0)) - 0.5,
                        fract(fract(0.5698402910 * frame) + gradient(px + 83.0, py + 29.0)) - 0.5,
                        fract(0.6180339887 * frame + gradient(px, py) + 0.618034 * slice) - 0.5, 1.0});
    };
    auto fixedTaps = [&](int, int, int, std::vector<FogTap>& taps)
    {
        for (int i = 0; i < 2; ++i)
            taps.push_back({kFogTapXY[i][0], kFogTapXY[i][1], kFogTapZ[i] - 0.5, 0.5});
    };
    constexpr double kPan = 0.075, kPumpBar = 0.01, kTravelBar = 0.2;

    // The first failure: one offset for the whole frame pumps (the block's
    // mean swings by about 4% of the medium's slice-deep change), and does
    // not travel.
    const FogSamplingResidual wideHeld = MeasureFogSampling(frameWide, 0.0);
    CAPTURE(wideHeld.pump, wideHeld.travel, wideHeld.still);
    CHECK(wideHeld.pump > 2.0 * kPumpBar);
    CHECK(wideHeld.travel < kTravelBar);
    // The second: the per-cell gradient pattern no longer pumps, but its
    // residual is the last frame's read about one cell over, held or panning.
    const FogSamplingResidual cellHeld = MeasureFogSampling(perCell, 0.0);
    const FogSamplingResidual cellPan = MeasureFogSampling(perCell, kPan);
    CAPTURE(cellHeld.pump, cellHeld.travel, cellPan.travel);
    CHECK(cellHeld.pump < kPumpBar);
    CHECK(cellHeld.travel > 2.0 * kTravelBar);
    CHECK(cellPan.travel > 2.0 * kTravelBar);
    // Both move something with the camera held.
    CHECK(wideHeld.still > 0.05);
    CHECK(cellHeld.still > 0.05);
    // The fixed taps: with the camera held the volume is exactly still; under
    // the pan everything that changes moves with the camera.
    const FogSamplingResidual fixedHeld = MeasureFogSampling(fixedTaps, 0.0);
    const FogSamplingResidual fixedPan = MeasureFogSampling(fixedTaps, kPan);
    CAPTURE(fixedHeld.pump, fixedHeld.travel, fixedHeld.still, fixedPan.travel);
    CHECK(fixedHeld.still == 0.0);
    CHECK(fixedHeld.pump < 1e-12);
    CHECK(fixedHeld.travel < kTravelBar);
    CHECK(fixedPan.travel < 0.05);
}

TEST_CASE("Volumetric fog: medium rules for clear near air, dust, hilltops, night fog and stars", "[remaster][fog]")
{
    LightingTuning t;
    FogInputs clear;
    clear.sunElevationDeg = 60.0f;
    clear.skyThrough = 1.0f;
    const FogMedium noon = ComputeFogMedium(clear, t, true);
    // Clear air: the near thinning reaches the whole only far out.
    CHECK(noon.hazeNearTo == Catch::Approx(kHazeNearTo));
    CHECK(noon.hazeNearKeep == Catch::Approx(kHazeNearKeep));
    CHECK(noon.dustSigma == 0.0f);
    // A grey deck: thick near air.
    FogInputs grey = clear;
    grey.skyThrough = 0.0f;
    const FogMedium deck = ComputeFogMedium(grey, t, true);
    CHECK(deck.hazeNearTo == Catch::Approx(kHazeNearToGrey));
    CHECK(deck.hazeNearKeep == Catch::Approx(kHazeNearKeepGrey));
    // A desert: dust, laid by rain.
    FogInputs desert = clear;
    desert.aridity = 1.0f;
    const FogMedium dry = ComputeFogMedium(desert, t, true);
    CHECK(dry.dustSigma == Catch::Approx(kDustHaze));
    desert.rain = 1.0f;
    CHECK(ComputeFogMedium(desert, t, true).dustSigma < 0.5f * kDustHaze);
    // Dust thins with the height over the ground, not over the sea.
    CHECK(FogExtinctionAt(dry, 400.0f, 300.0f, 2.0f, 0.0f) > FogExtinctionAt(dry, 400.0f, 300.0f, 300.0f, 0.0f));
    // setFog at night is denser than by day.
    FogInputs fogDay = clear;
    fogDay.fog = 0.35f;
    FogInputs fogNight = fogDay;
    fogNight.nightEffect = 1.0f;
    fogNight.sunElevationDeg = -30.0f;
    const FogMedium day = ComputeFogMedium(fogDay, t, true);
    const FogMedium night = ComputeFogMedium(fogNight, t, true);
    CHECK(night.weatherSigma == Catch::Approx(day.weatherSigma * (1.0f + kNightFogBoost)));
    // The humid ground air lies in the low ground: gone on a hilltop.
    CHECK(FogGroundAirTop(night, 10.0f, 0.0f, 10.0f) == Catch::Approx(1.0f));
    CHECK(FogGroundAirTop(night, 200.0f, 0.0f, 10.0f) == 0.0f);
    // The stars: all on a clear night, none in setFog.
    FogInputs clearNight = fogNight;
    clearNight.fog = 0.0f;
    CHECK(FogStarKeep(ComputeFogMedium(clearNight, t, true), 50.0f, 0.0f, 50.0f, 0.0f) == Catch::Approx(1.0f));
    CHECK(FogStarKeep(night, 2.0f, 0.0f, 2.0f, 0.0f) == 0.0f);
    // Aridity: red-heavy land is a desert, green land and the sea are not.
    const std::vector<float> heights = {10.0f, 10.0f, -5.0f, -5.0f};
    CHECK(FogAridity({1.3f, 0.7f, 1.3f, 0.7f, 0.6f, 1.0f, 0.6f, 1.0f}, heights) == Catch::Approx(1.0f));
    CHECK(FogAridity({0.8f, 0.9f, 0.8f, 0.9f, 1.4f, 0.5f, 1.4f, 0.5f}, heights) == 0.0f);
    CHECK(FogAridity({}, heights) == 0.0f);
}

TEST_CASE("Volumetric fog: a grey day fades its ridges into the deck's air, with no horizon plate", "[remaster][fog]")
{
    // How grey the sky is for the air's colour: none under a broken sky's
    // blue gaps, all under a full deck.
    CHECK(FogGreySky(1.0f) == 0.0f);
    CHECK(FogGreySky(0.65f) == 0.0f);
    CHECK(FogGreySky(0.4f) == Catch::Approx(0.5f));
    CHECK(FogGreySky(0.15f) == Catch::Approx(1.0f));
    CHECK(FogGreySky(0.0f) == Catch::Approx(1.0f));
    // The ring samples above the classic horizon polygon's top (3.4 degrees).
    CHECK(std::sin(kFogRingGreyFromDeg * 3.14159265f / 180.0f) > kFogHorizonFillTop);

    // A dry full deck thickens the clear haze by 1 + kHazeGreyGain: the
    // ridges from 1 to 3 km fade one behind the other instead of one wash
    // (at a gain of 3.5 everything past 1.5 km was gone).
    const LightingTuning t{};
    const FogMedium noon = ComputeFogMedium(ClearNoon(), t, true);
    FogInputs grey = ClearNoon();
    grey.skyThrough = 0.0f;
    grey.viewDistance = 3500.0f;
    const FogMedium overcast = ComputeFogMedium(grey, t, true);
    CHECK(overcast.hazeSigma == Catch::Approx(noon.hazeSigma * (1.0f + kHazeGreyGain)));
    const float sigmaGrey = FogExtinctionAt(overcast, 100.0f, 0.0f, 100.0f, 0.0f);
    CHECK(std::exp(-sigmaGrey * 1000.0f) > 0.2f);  // a ridge 1 km out keeps a fifth or more
    CHECK(std::exp(-sigmaGrey * 2000.0f) > 0.05f); // one at 2 km is still there
    CHECK(std::exp(-sigmaGrey * 3000.0f) < 0.15f); // one at 3 km is mostly air

    // Rain takes kRainFogShare of the classic tactical visibility's extinction;
    // setFog keeps all of it.
    FogInputs wet = grey;
    wet.rain = 0.8f;
    const FogMedium rain = ComputeFogMedium(wet, t, true);
    const float vis = WeatherVisibility(0.0f, 0.8f, 3500.0f);
    CHECK(vis == Catch::Approx(980.0f));
    CHECK(rain.weatherSigma ==
          Catch::Approx(kWeatherExtinction * (1.0f / vis - 1.0f / 3500.0f) * kRainFogShare).epsilon(1e-4));
    // A hill 300 m away in rain 0.8 keeps over 40 % of its contrast (the
    // shaders' near thinning leaves it more), the classic fog end (where the
    // AI's tactical sight ends) under 15 %, 2 km nearly nothing.
    const float sigmaRain = FogExtinctionAt(rain, 30.0f, 0.0f, 30.0f, 0.0f);
    CHECK(std::exp(-sigmaRain * 300.0f) > 0.4f);
    CHECK(std::exp(-sigmaRain * vis) < 0.15f);
    CHECK(std::exp(-sigmaRain * 2000.0f) < 0.02f);
    FogInputs foggy = grey;
    foggy.fog = 0.3f;
    const float visFog = WeatherVisibility(0.3f, 0.0f, 3500.0f);
    CHECK(ComputeFogMedium(foggy, t, true).weatherSigma ==
          Catch::Approx(kWeatherExtinction * (1.0f / visFog - 1.0f / 3500.0f) * kSetFogBoost).epsilon(1e-4));
}

TEST_CASE("Volumetric fog: the air's light takes the sun's phase at each column's own angle to the sun",
          "[remaster][fog][Shaders]")
{
    // A column straight at the ring's sample: the ring's colour, unchanged
    // (far ground still melts into the sky behind it).
    CHECK(FogRingPhaseGain(0.4f, 0.6f, 3.0f, 3.0f) == Catch::Approx(1.0f));
    // The haze over ground under the horizon toward a low sun is farther
    // from the sun than the ring's sample above the land: less of the sun's
    // forward light (a bay in a dawn valley).
    const float gBay = FogRingPhaseGain(0.2f, 0.8f, 0.7f, 3.2f);
    CHECK(gBay < 0.5f);
    CHECK(gBay > 0.2f); // the sky's own part stays
    // Away from the sun the phase is flat: next to no change.
    CHECK(FogRingPhaseGain(0.6f, 0.4f, 0.05f, 0.055f) == Catch::Approx(1.0f).margin(0.02));
    // Haze in front of land right under the sun glows, capped.
    CHECK(FogRingPhaseGain(0.2f, 0.8f, 50.0f, 3.0f) == Catch::Approx(kFogRingPhaseMax));
    CHECK(kFogRingPhaseMax >= 1.0f);
    CHECK(kFogRingPhaseMax <= 2.0f);
    CHECK(FogRingPhaseGain(0.0f, 0.0f, 1.0f, 1.0f) >= 0.0f);

    const std::string ring = gl::PostShaderSource(gl::PostShader::FogRing);
    const std::string inject = gl::PostShaderSource(gl::PostShader::FogInject);
    REQUIRE_FALSE(ring.empty());
    REQUIRE_FALSE(inject.empty());
    // The ring's second row holds where it measured the colour.
    CHECK(CountOf(ring, "vec3 value = gl_FragCoord.y < 1.0 ? best : vec3(bestEl, 0.0, 0.0);") == 1);
    CHECK(CountOf(inject, "texture(fogRing, vec2(u, 0.25))") == 1);
    CHECK(CountOf(inject, "texture(fogRing, vec2(u, 0.75))") == 1);
    CHECK(CountOf(inject, "const float kFogRingPhaseMax = 1.5;") == 1);
    CHECK(kFogRingPhaseMax == 1.5f);
    CHECK(CountOf(inject, "vec3 colSky = pr + pm * phaseCol;") == 1);
    CHECK(CountOf(inject, "ring += w * vec4(a.rgb * gain * a.a, a.a);") == 1);
}

TEST_CASE("Volumetric fog: the ring reads the deck over the horizon fill, the apply lays the air over the fill",
          "[remaster][fog][Shaders]")
{
    const std::string ring = gl::PostShaderSource(gl::PostShader::FogRing);
    const std::string apply = gl::PostShaderSource(gl::PostShader::FogApply);
    REQUIRE_FALSE(ring.empty());
    REQUIRE_FALSE(apply.empty());
    CHECK(kFogRingGreyFromDeg == 3.8f);
    CHECK(CountOf(ring, "const float kRingGreyFromDeg = 3.8;") == 1);
    CHECK(CountOf(ring, "max(found + radians(0.3), radians(kRingGreyFromDeg))") == 1);
    CHECK(kFogHorizonFillTop == 0.06f);
    CHECK(CountOf(apply, "const float kApplyFillTop = 0.06;") == 1);
    // Grey (fogSkyWeather.z, FogGreySky) or wet, the fill below the polygon's
    // top is the air entirely; the deck above sinks into it.
    CHECK(CountOf(apply, "float greyFill = max(wetSky, clamp(fogSkyWeather.z, 0.0, 1.0));") == 1);
    CHECK(CountOf(apply, "float hb = exp(-max(sW - kApplyFillTop, 0.0) / 0.09);") == 1);
    CHECK(CountOf(apply, "float fill = hb * greyFill;") == 1);
    CHECK(CountOf(apply, "base = mix(base, airAt, fill);") == 1);
}

TEST_CASE("Volumetric fog: a grey deck sinks into the air from the top of land the fog has hidden",
          "[remaster][fog][Shaders]")
{
    // Issue #240: a ridge 12 degrees up, fogged out of sight, was the air's
    // colour up to its tree line, and the deck right over it, far above the
    // horizon fill's fade, stayed dark: its edge drew the hidden trees.
    CHECK(FogHiddenLand(1.0f) == 0.0f); // land in sight: the sky over it as before
    CHECK(FogHiddenLand(1.0f - kFogHiddenLandFrom) == Catch::Approx(0.0f).margin(1e-5));
    CHECK(FogHiddenLand(1.0f - kFogHiddenLandFull) == Catch::Approx(1.0f).margin(1e-5));
    CHECK(FogHiddenLand(0.0f) == 1.0f);
    for (int i = 0; i < 100; ++i)
        CHECK(FogHiddenLand(0.01f * static_cast<float>(i)) >= FogHiddenLand(0.01f * static_cast<float>(i + 1)));

    const std::string ring = gl::PostShaderSource(gl::PostShader::FogRing);
    const std::string apply = gl::PostShaderSource(gl::PostShader::FogApply);
    REQUIRE_FALSE(ring.empty());
    REQUIRE_FALSE(apply.empty());
    CHECK(kFogHiddenLandFrom == 0.5f);
    CHECK(kFogHiddenLandFull == 0.8f);
    CHECK(CountOf(apply, "const float kHiddenLandFrom = 0.5;") == 1);
    CHECK(CountOf(apply, "const float kHiddenLandFull = 0.8;") == 1);
    // The ring's second row holds the land's top and distance, and keeps them
    // while the land is under the frame's lower edge.
    CHECK(CountOf(ring, "value.gb = vec2(dl.y, zv / max(dot(ringView2.xyz, dl), 0.05));") == 1);
    CHECK(CountOf(ring, "value.gb = old.gb;") == 1);
    // The apply reads it blurred over the azimuth (a search per pixel stood in
    // the sky as vertical streaks over the crowns), for the sky alone.
    CHECK(CountOf(apply, "texture(fogRing, vec2(az + float(k) / 256.0, 0.75))") == 1);
    CHECK(CountOf(apply, "if (sky && sW > 0.0) {") == 1);
    CHECK(CountOf(apply, "float over = exp(-max(sW - land.x, 0.0) / 0.09);") == 1);
}

TEST_CASE("Volumetric fog: an optic overlay's darkening leaves a near-black world channel alone",
          "[remaster][fog][Shaders]")
{
    // World channels at code 0 or 1 gave a ratio of 0 or 0.5 under the old 1e-5
    // floor with no overlay there (black and green specks over a fogged tree
    // line).
    const float code1 = std::pow(1.0f / 255.0f, 2.2f);
    CHECK(FogSnapRatio(0.0f, 0.0f) == Catch::Approx(1.0f));
    CHECK(FogSnapRatio(code1, code1) == Catch::Approx(1.0f));
    CHECK(FogSnapRatio(0.3f, 0.3f) == Catch::Approx(1.0f));
    // A black mask over the darkest world still darkens it whole.
    CHECK(kFogSnapRatioEps < 0.05f * code1);
    CHECK(FogSnapRatio(0.0f, code1) < 0.05f);
    CHECK(FogSnapRatio(0.0f, 0.2f) < 1e-5f);
    // A half-dark mask, half; brighter than the world (a reticle) is 1 (the
    // apply adds the difference back).
    CHECK(FogSnapRatio(0.1f, 0.2f) == Catch::Approx(0.5f).epsilon(1e-4));
    CHECK(FogSnapRatio(0.4f, 0.2f) == Catch::Approx(1.0f));
    const std::string apply = gl::PostShaderSource(gl::PostShader::FogApply);
    REQUIRE_FALSE(apply.empty());
    CHECK(CountOf(apply, "const float kSnapRatioEps = 1e-7;") == 1);
    CHECK(kFogSnapRatioEps == 1e-7f);
    CHECK(CountOf(apply, "clamp((over + kSnapRatioEps) / (lin0 + kSnapRatioEps), 0.0, 1.0)") == 1);
    CHECK(CountOf(apply, "max(lin0, vec3(1e-5))") == 0);
}

TEST_CASE("Volumetric fog: the composite's occlusion acts on the surface's light under the fog, not on the air",
          "[remaster][fog][Shaders]")
{
    // The apply writes the surface's share of the pixel's light after the fog
    // on a second target (an optic overlay's untouched mask: 1), and the
    // composite scales the surface target's sky and sun shares by it before
    // the occlusion and the contact shadow: darkening the whole pixel by that
    // share of the occlusion is darkening the surface under the fog (dark
    // rims at the foot of fogged trees).
    const std::string apply = gl::PostShaderSource(gl::PostShader::FogApply);
    CHECK(CountOf(apply, "layout(location = 0) out vec4 fragColor;") == 1);
    CHECK(CountOf(apply, "layout(location = 1) out vec4 fogVeil;") == 1);
    CHECK(CountOf(apply, "fogVeil = vec4(1.0);") == 1);
    CHECK(CountOf(apply, "float surfL = dot(base * T, kApplyLuma);") == 1);
    CHECK(CountOf(apply, "fogVeil = vec4(allL > 1e-6 ? clamp(surfL / allL, 0.0, 1.0) : clamp(T, 0.0, 1.0));") == 1);
    const std::string composite = gl::PostShaderSource(gl::PostShader::Composite);
    REQUIRE_FALSE(composite.empty());
    CHECK(CountOf(composite, "uniform sampler2D fogVeilTex;") == 1);
    CHECK(CountOf(composite, "float veil = surfParams2.y > 0.5 ? textureLod(fogVeilTex, vUV, 0.0).r : 1.0;") == 1);
    const size_t veiled = composite.find("s.r *= veil;");
    const size_t keep = composite.find("keep = max(1.0 - clamp(s.r, 0.0, 1.0) * (1.0 - ao)");
    REQUIRE(veiled != std::string::npos);
    REQUIRE(keep != std::string::npos);
    CHECK(veiled < keep);
    CHECK(CountOf(composite, "s.b *= veil;") == 1);
    // A free unit: not a post unit, not a material or upload unit.
    CHECK(gl::kFogVeilUnit == gl::kFogFloorUnit);
    for (int u : gl::kPostUnits)
        CHECK(u != gl::kFogVeilUnit);
    CHECK(gl::kFogVeilUnit != 1);
    CHECK(gl::kFogVeilUnit != 7);
}

TEST_CASE("Volumetric fog: clear noon air is nearly clear for the first kilometre, the far ridges keep theirs",
          "[remaster][fog]")
{
    // The clear haze's optical depth along a level ray 300 m up, with the eye's
    // near thinning (the injection's hazeKeep).
    LightingTuning t;
    const FogMedium noon = ComputeFogMedium(ClearNoon(), t, true);
    auto tau = [](const FogMedium& m, float to)
    {
        const float sigma = m.hazeSigma * std::exp(-300.0f / m.hazeHeight);
        double sum = 0.0;
        for (float s = 0.5f; s < to; s += 1.0f)
            sum += sigma * FogHazeNearKeep(m, s);
        return static_cast<float>(sum);
    };
    // A stronger near thinning to compare with (0.35 at the eye, the whole at
    // 2.5 km).
    FogMedium before = noon;
    before.hazeNearKeep = 0.35f;
    before.hazeNearTo = 2500.0f;
    CHECK(FogHazeNearKeep(noon, 0.0f) == Catch::Approx(kHazeNearKeep));
    CHECK(FogHazeNearKeep(noon, kHazeNearTo) == Catch::Approx(1.0f));
    // The first few hundred metres are nearly clear: a dark wood 500 m out
    // takes under 2.5 % of the horizon's light (it took 8 %, a milky veil).
    CHECK(tau(noon, 500.0f) < 0.025f);
    CHECK(tau(before, 500.0f) > 0.07f);
    CHECK(tau(noon, 1000.0f) < 0.08f);
    // The depth is in the distance: ridges 3 and 5 km out keep most of their air.
    CHECK(tau(noon, 3000.0f) > 0.6f);
    CHECK(tau(noon, 5000.0f) > 0.8f * tau(before, 5000.0f));
    // A grey deck keeps its thick near air.
    FogInputs grey = ClearNoon();
    grey.skyThrough = 0.0f;
    const FogMedium deck = ComputeFogMedium(grey, t, true);
    CHECK(FogHazeNearKeep(deck, 0.0f) == Catch::Approx(kHazeNearKeepGrey));
    CHECK(FogHazeNearKeep(deck, kHazeNearToGrey) == Catch::Approx(1.0f));
    // The shaders' thinning is this one, read from the medium.
    const std::string inject = gl::PostShaderSource(gl::PostShader::FogInject);
    CHECK(CountOf(inject, "float hazeKeep = mix(fogWind.w, 1.0, smoothstep(kHazeNearFrom, fogWind.z, dist));") == 1);
}

TEST_CASE("Volumetric fog: the air's colour along the screen's edges is the ring's, not the model's",
          "[remaster][fog][Shaders]")
{
    // A column takes the ring's measured sky as surely as the freshest of its
    // nine taps (the taps past the screen's edge, never seen, no longer count
    // as doubt), and the model only where the ring's measurements in that
    // azimuth have aged.
    const std::string inject = gl::PostShaderSource(gl::PostShader::FogInject);
    REQUIRE_FALSE(inject.empty());
    CHECK(CountOf(inject, "ringSure = max(ringSure, a.a * (1.0 - 0.1 * abs(float(k))));") == 1);
    CHECK(CountOf(inject, "g_air = mix(g_air, ring.rgb, clamp(ringSure, 0.0, 1.0) * (1.0 - fogNightAir.w)) * "
                          "fogLightK.y;") == 1);
    CHECK(CountOf(inject, "clamp(ring.a, 0.0, 1.0)") == 0);
}

TEST_CASE("Volumetric fog: a day's setFog is a light mist, the foggy night keeps its density", "[remaster][fog]")
{
    // setFog's own fog by day is kSetFogBoost of the classic extinction
    // (0.75), the night's keeps the earlier 2 x 2.8.
    FogInputs day = ClearNoon();
    day.viewDistance = 1500.0f;
    day.fog = 0.3f;
    day.fogEnd = WeatherVisibility(day.fog, 0.0f, day.viewDistance);
    const float classic = kWeatherExtinction * (1.0f / day.fogEnd - 1.0f / day.viewDistance);
    const FogMedium d = ComputeFogMedium(day, LightingTuning{}, true);
    CHECK(kSetFogBoost < 1.0f);
    CHECK(d.weatherSigma == Catch::Approx(classic * kSetFogBoost).epsilon(1e-4));
    FogInputs night = day;
    night.nightEffect = 1.0f;
    night.sunElevationDeg = -30.0f;
    const FogMedium n = ComputeFogMedium(night, LightingTuning{}, true);
    CHECK(n.weatherSigma == Catch::Approx(classic * 2.0f * 2.8f).epsilon(1e-3));
    // Under a grey deck the grey haze does not stack on a day's setFog (as on
    // rain's fog): the rock 150 m out keeps more than 60 % at the fog floor.
    FogInputs grey = day;
    grey.skyThrough = 0.09f;
    const FogMedium g = ComputeFogMedium(grey, LightingTuning{}, true);
    CHECK(g.hazeSigma < kHazeClear * (1.0f + 0.5f * kHazeGreyGain));
    FogInputs dryGrey = grey;
    dryGrey.fog = 0.0f;
    CHECK(ComputeFogMedium(dryGrey, LightingTuning{}, true).hazeSigma > g.hazeSigma);
    CHECK(std::exp(-FogExtinctionAt(g, 0.0f, 0.0f, 1.75f, 0.0f) * 150.0f) > 0.6f);
    CHECK(std::exp(-FogExtinctionAt(g, 0.0f, 0.0f, 1.75f, 0.0f) * g.zFar) > 0.08f);
    // A light mist, not dense fog. The rock 300 m out keeps about two thirds of
    // itself and the tree line 500 m out half, at the fog floor, while the classic
    // fog end (742 m) is still faded; the clear haze gives way to setFog's own
    // mist by day.
    const float sig = FogExtinctionAt(g, 0.0f, 0.0f, 1.75f, 0.0f);
    CHECK(std::exp(-sig * 300.0f) > 0.6f);
    CHECK(std::exp(-sig * 500.0f) > 0.45f);
    CHECK(std::exp(-sig * day.fogEnd) < 0.45f);
    CHECK(kSetFogBoost <= 0.5f);
    CHECK(kMistFogWeight < kMistFogWeightNight);
    FogInputs clearAir = grey;
    clearAir.fog = 0.0f;
    clearAir.skyThrough = 1.0f;
    FogInputs mistAir = clearAir;
    mistAir.fog = 0.3f;
    CHECK(ComputeFogMedium(mistAir, LightingTuning{}, true).hazeSigma ==
          Catch::Approx(ComputeFogMedium(clearAir, LightingTuning{}, true).hazeSigma * (1.0f - kSetFogHazeCut)));
    FogInputs mistNight = mistAir;
    mistNight.nightEffect = 1.0f;
    mistNight.sunElevationDeg = -30.0f;
    FogInputs clearNight = mistNight;
    clearNight.fog = 0.0f;
    CHECK(ComputeFogMedium(mistNight, LightingTuning{}, true).hazeSigma ==
          Catch::Approx(ComputeFogMedium(clearNight, LightingTuning{}, true).hazeSigma));
}

TEST_CASE("Volumetric fog: the morning shafts between crowns are strong enough to read", "[fog][remaster]")
{
    // At 14 the morning shafts between pines barely read; the near pass's soft
    // cap was not the limit (the beams are linear in the gain there), so the
    // gain itself rose. The beams' gain at fogSun 1.
    CHECK(kFogBeamGain >= 30.0f);
    CHECK(kFogBeamGain <= 40.0f);
    CHECK(kFogBeamReach == Catch::Approx(180.0f));
}

// ---- The classic weather floor ---------------------------------------------
//
// Fog and rain must draw at least as dense as the classic fog drew them in
// the same weather, at every distance up to the view distance (AI sight
// follows the drawn air, so the drawn air must be able to present a dense
// fog). A clear sky keeps the clearer drawn air.

namespace
{
// The classic engine's fog, written out from Landscape.cpp (the tactical
// range with its night factor) and Scene::ResetFog (the drawn fog range) as
// an independent reference for ClassicFogRangeFor.
ClassicFogRange ClassicReference(float fog, float rain, float vd, float nightVis)
{
    const float rainVis = (1 - rain) * vd + 350 * rain;
    const float fogVis = 1.0f - fog * 0.95f;
    const float noFog = rainVis * nightVis;
    const float def = std::min(900.0f, noFog) * fogVis;
    const float cur = noFog * fogVis;
    float tac = def;
    if (fogVis > 0.6f)
    {
        const float i = (fogVis - 0.6f) / 0.4f;
        tac = i * cur + (1 - i) * def;
    }
    tac = std::max(tac, 0.1f);
    const float horizonZ = std::min(tac + 20, vd);
    float maxR = horizonZ - 20, minR = (horizonZ - 20) * 0.3f;
    maxR = std::min(maxR, tac);
    minR = std::min(minR, maxR * 0.4f);
    ClassicFogRange r;
    r.start = minR;
    r.end = maxR;
    r.tactical = tac;
    return r;
}

struct FloorWeather
{
    const char* name;
    float fog, rain, sky, night, nightVis, elev, az, vd;
};

// Heavy fog and rain: high setFog, low visibility, a grey sky with rain, fog
// at dawn and at night, other view distances.
const FloorWeather kHeavy[] = {
    {"setFog 0.5 under a grey sky", 0.5f, 0.0f, 0.3f, 0.0f, 1.0f, 40, 180, 1500},
    {"setFog 0.6", 0.6f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 1500},
    {"setFog 0.8", 0.8f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 1500},
    {"setFog 1", 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 1500},
    {"rain 1 under an overcast", 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 40, 180, 1500},
    {"rain 0.8 under an overcast", 0.0f, 0.8f, 0.1f, 0.0f, 1.0f, 40, 180, 1500},
    {"setFog 0.6 with rain 0.6", 0.6f, 0.6f, 0.0f, 0.0f, 1.0f, 40, 180, 1500},
    {"setFog 0.6 at dawn", 0.6f, 0.0f, 1.0f, 0.0f, 1.0f, 2, 90, 1500},
    {"setFog 0.8 at dawn", 0.8f, 0.0f, 0.6f, 0.0f, 1.0f, 2, 90, 1500},
    {"setFog 0.6 at night", 0.6f, 0.0f, 1.0f, 1.0f, 0.75f, -30, 270, 1500},
    {"rain 1 at night", 0.0f, 1.0f, 0.0f, 1.0f, 0.75f, -30, 270, 1500},
    {"setFog 0.6 at view distance 3000", 0.6f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 3000},
    {"setFog 0.5 at view distance 900", 0.5f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 900},
};

FogInputs FloorInputs(const FloorWeather& w)
{
    const ClassicFogRange c = ClassicReference(w.fog, w.rain, w.vd, w.nightVis);
    FogInputs in;
    in.fog = w.fog;
    in.rain = w.rain;
    in.skyThrough = w.sky;
    in.nightEffect = w.night;
    in.nightVisibility = w.nightVis;
    in.sunElevationDeg = w.elev;
    in.sunAzimuthDeg = w.az;
    in.viewDistance = w.vd;
    in.fogStart = c.start; // the Scene's classic fog range, as WorldFogInputs reads it
    in.fogEnd = c.end;
    in.dayOfYear = 180;
    return in;
}

std::shared_ptr<const FogSightMap> FlatSightMap()
{
    static const std::shared_ptr<const FogSightMap> map = []
    {
        std::vector<float> h(256 * 256, 0.0f);
        return BuildFogSightMap(h.data(), 256, 50.0f);
    }();
    return map;
}
} // namespace

TEST_CASE("Volumetric fog: the classic fog range is the classic engine's", "[remaster][fog][aisight]")
{
    for (float vd : {900.0f, 1500.0f, 3000.0f})
        for (float nightVis : {1.0f, 0.85f, 0.75f})
            for (float fog : {0.0f, 0.1f, 0.3f, 0.45f, 0.6f, 1.0f})
                for (float rain : {0.0f, 0.4f, 1.0f})
                {
                    INFO("vd " << vd << " night " << nightVis << " fog " << fog << " rain " << rain);
                    const ClassicFogRange a = ClassicFogRangeFor(fog, rain, vd, nightVis);
                    const ClassicFogRange b = ClassicReference(fog, rain, vd, nightVis);
                    CHECK(a.start == Catch::Approx(b.start).margin(1e-3));
                    CHECK(a.end == Catch::Approx(b.end).margin(1e-3));
                    CHECK(a.tactical == Catch::Approx(b.tactical).margin(1e-3));
                }
    // The keep: the denser of the linear drawn fog and the tactical fog.
    const ClassicFogRange r = ClassicFogRangeFor(0.6f, 0.0f, 1500.0f, 1.0f);
    CHECK(ClassicFogKeep(r, 0.5f * r.start) == 1.0f);
    CHECK(ClassicFogKeep(r, r.end) == 0.0f);
    const float mid = 0.5f * (r.start + r.end);
    CHECK(ClassicFogKeep(r, mid) == Catch::Approx(std::exp(2.9957323f * (r.start - mid) / r.tactical)));
}

TEST_CASE("Volumetric fog: heavy fog and rain draw at least as dense as the classic fog", "[remaster][fog][aisight]")
{
    const std::shared_ptr<const FogSightMap> map = FlatSightMap();
    REQUIRE(map);
    for (const FloorWeather& w : kHeavy)
    {
        INFO(w.name);
        const FogInputs in = FloorInputs(w);
        const FogMedium m = ComputeFogMedium(in, LightingTuning{}, true);
        REQUIRE(m.classicFloor);
        FogMedium bare = m;
        bare.classicFloor = false;
        const ClassicFogRange classic = ClassicReference(w.fog, w.rain, w.vd, w.nightVis);
        const ClassicFogRange clearSky = ClassicReference(0.0f, 0.0f, w.vd, w.nightVis);
        bool floorBites = false;
        for (float d = 5.0f; d <= w.vd; d += 5.0f)
        {
            INFO("at " << d << " m");
            const float from[3] = {3000.0f, 1.7f, 6000.0f};
            const float to[3] = {3000.0f + d, 1.7f, 6000.0f};
            const float keep = ClassicFogKeep(classic, d);
            const float ai = FogSightTransmittanceThrough(m, *map, from, to);
            const float drawn = FogSeenTransmittanceFrom(m, *map, from, to);
            // Where the weather's classic fog ends before the clear sky's
            // begins, the drawn air is at least the classic fog; past the
            // clear sky's start it may keep the clear sky's own share (the
            // clearer air a clear day draws).
            const float clearKeep = ClassicFogKeep(clearSky, d);
            const float bound = classic.end <= clearSky.start || clearKeep <= 0.0f ? keep : keep / clearKeep;
            CHECK(ai <= bound + 1e-5f);
            CHECK(drawn <= bound + 1e-5f);
            CHECK(ai <= drawn + 1e-6f);
            if (FogSeenTransmittanceFrom(bare, *map, from, to) > keep + 1e-3f)
                floorBites = true;
        }
        // By day the medium alone draws these thinner than classic somewhere:
        // the floor is what holds them. (At night its fog is denser anyway.)
        if (w.night == 0.0f)
            CHECK(floorBites);
    }
}

TEST_CASE("Volumetric fog: a clear sky keeps the clearer drawn air (the floor is 1)", "[remaster][fog][aisight]")
{
    const std::shared_ptr<const FogSightMap> map = FlatSightMap();
    REQUIRE(map);
    const FloorWeather clear[] = {
        {"clear noon", 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 60, 180, 1500},
        {"a dry grey day", 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 40, 180, 1500},
        {"a clear dawn", 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 2, 90, 1500},
        {"a clear night", 0.0f, 0.0f, 1.0f, 1.0f, 0.75f, -30, 270, 1500},
        {"clear at view distance 3000", 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 60, 180, 3000},
    };
    for (const FloorWeather& w : clear)
    {
        INFO(w.name);
        const FogMedium m = ComputeFogMedium(FloorInputs(w), LightingTuning{}, true);
        FogMedium bare = m;
        bare.classicFloor = false;
        for (float d = 5.0f; d <= w.vd; d += 5.0f)
        {
            INFO("at " << d << " m");
            CHECK(FogClassicFloor(m, d) == 1.0f);
            const float from[3] = {3000.0f, 1.7f, 6000.0f};
            const float to[3] = {3000.0f + d, 1.7f, 6000.0f};
            CHECK(FogSeenTransmittanceFrom(m, *map, from, to) == FogSeenTransmittanceFrom(bare, *map, from, to));
        }
    }
    // Light weather: the floor takes only what the weather adds, never the
    // clear sky's own classic fog.
    const FloorWeather light = {"setFog 0.1", 0.1f, 0.0f, 1.0f, 0.0f, 1.0f, 40, 180, 1500};
    const FogMedium m = ComputeFogMedium(FloorInputs(light), LightingTuning{}, true);
    const ClassicFogRange lightClassic = ClassicReference(0.1f, 0.0f, 1500.0f, 1.0f);
    const ClassicFogRange clearSky = ClassicReference(0.0f, 0.0f, 1500.0f, 1.0f);
    for (float d = 5.0f; d <= 1500.0f; d += 5.0f)
        CHECK(FogClassicFloor(m, d) >= ClassicFogKeep(lightClassic, d) - 1e-6f);
    CHECK(FogClassicFloor(m, 0.9f * lightClassic.start) == 1.0f);
    CHECK(FogClassicFloor(m, 0.5f * (lightClassic.end + clearSky.start)) < 1.0f);
    // Not applied (Classic lighting): no floor.
    CHECK(FogClassicFloor(ComputeFogMedium(FloorInputs(kHeavy[1]), LightingTuning{}, false), 300.0f) == 1.0f);
}

TEST_CASE("Volumetric fog: AI sight takes the mist banks' upper bound", "[remaster][fog][aisight]")
{
    const FogMedium m = ComputeFogMedium(MistyMorning(), LightingTuning{}, true);
    REQUIRE(m.mistSigma > 0.0f);
    REQUIRE(m.mistNoise > 0.0f);
    const float layer = 20.0f, floorY = 10.0f;
    const float depth = layer * m.mistLayer;
    // The drawn banks at their thickest (EngineGL33_PostFogShaders.cpp
    // fogMediumAt: the bank's smoothstep at 1, the top at its highest).
    auto drawnMax = [&](float y)
    {
        const float above = y - (floorY + depth * (1.35f + 0.5f * 0.35f));
        const float shape = above <= 0.0f ? 1.0f : std::exp(-above / m.mistFall);
        return m.mistSigma * (1.0f + 0.7f * m.mistNoise) * shape;
    };
    auto evenMist = [&](float y)
    {
        const float above = y - (floorY + depth);
        return m.mistSigma * (above <= 0.0f ? 1.0f : std::exp(-above / m.mistFall));
    };
    for (float over : {1.0f, 0.5f * depth, 1.2f * depth, 1.5f * depth, 3.0f * depth})
    {
        INFO("height over the floor " << over);
        const float y = floorY + over;
        const float even = FogSightExtinctionAt(m, y, floorY, over, layer);
        const float bound = FogSightMistBound(m, y, floorY, over, layer);
        CHECK(bound >= even);
        // The same humid ground air, the mist at the drawn banks' most.
        CHECK(bound == Catch::Approx(even - evenMist(y) + drawnMax(y)).epsilon(1e-4));
    }
    // Along a line through the valley: AI sight is no clearer than the drawn
    // view of the even layer, and darker than it where the mist lies.
    const std::vector<float> h = ValleyHeights(64);
    const std::shared_ptr<const FogSightMap> map = BuildFogSightMap(h.data(), 64, 50.0f);
    REQUIRE(map);
    const float a[3] = {1100.0f, 21.7f, 500.0f};
    const float b[3] = {1100.0f, 21.7f, 800.0f};
    const float ai = FogSightTransmittanceThrough(m, *map, a, b);
    REQUIRE(ai > 0.0f);
    CHECK(ai < FogSeenTransmittanceFrom(m, *map, a, b));
}

// The table behind the floor: per weather and distance, the classic fog / the
// medium alone / the drawn air with the floor, then the worst excess over
// classic before and after. Hidden; run with "[fogtable]".
TEST_CASE("Volumetric fog: classic and drawn fog by weather and distance (table)", "[.][fogtable]")
{
    const std::shared_ptr<const FogSightMap> map = FlatSightMap();
    const FloorWeather ws[] = {
        {"clear noon", 0, 0, 1, 0, 1, 60, 180, 1500},
        {"overcast dry", 0, 0, 0, 0, 1, 40, 180, 1500},
        {"setFog 0.3 day", 0.3f, 0, 1, 0, 1, 40, 180, 1500},
        {"setFog 0.5 grey", 0.5f, 0, 0.3f, 0, 1, 40, 180, 1500},
        {"setFog 0.6 day", 0.6f, 0, 1, 0, 1, 40, 180, 1500},
        {"setFog 0.8 day", 0.8f, 0, 1, 0, 1, 40, 180, 1500},
        {"setFog 1 day", 1.0f, 0, 1, 0, 1, 40, 180, 1500},
        {"rain 0.5 overcast", 0, 0.5f, 0, 0, 1, 40, 180, 1500},
        {"rain 1 overcast", 0, 1, 0, 0, 1, 40, 180, 1500},
        {"setFog 0.6 + rain 0.6", 0.6f, 0.6f, 0, 0, 1, 40, 180, 1500},
        {"dawn setFog 0.3", 0.3f, 0, 1, 0, 1, 2, 90, 1500},
        {"dawn setFog 0.6", 0.6f, 0, 1, 0, 1, 2, 90, 1500},
        {"night clear", 0, 0, 1, 1, 0.75f, -30, 270, 1500},
        {"night setFog 0.3", 0.3f, 0, 1, 1, 0.75f, -30, 270, 1500},
        {"night setFog 0.6", 0.6f, 0, 1, 1, 0.75f, -30, 270, 1500},
        {"night rain 1", 0, 1, 0, 1, 0.75f, -30, 270, 1500},
    };
    const float ds[] = {50, 100, 200, 300, 400, 500, 700, 900, 1200};
    for (const FloorWeather& w : ws)
    {
        const FogMedium m = ComputeFogMedium(FloorInputs(w), LightingTuning{}, true);
        FogMedium bare = m;
        bare.classicFloor = false;
        const ClassicFogRange c = ClassicReference(w.fog, w.rain, w.vd, w.nightVis);
        std::string line = std::string("| ") + w.name + " |";
        float worstBefore = -1.0f, worstAfter = -1.0f;
        for (float d = 5.0f; d <= w.vd; d += 5.0f)
        {
            const float from[3] = {3000.0f, 1.7f, 6000.0f};
            const float to[3] = {3000.0f + d, 1.7f, 6000.0f};
            const float k = ClassicFogKeep(c, d);
            const float before = FogSeenTransmittanceFrom(bare, *map, from, to);
            const float after = FogSeenTransmittanceFrom(m, *map, from, to);
            worstBefore = std::max(worstBefore, before - k);
            worstAfter = std::max(worstAfter, after - k);
            for (float q : ds)
                if (q == d)
                {
                    char cell[48];
                    std::snprintf(cell, sizeof cell, " %.2f / %.2f / %.2f |", k, before, after);
                    line += cell;
                }
        }
        char tail[64];
        std::snprintf(tail, sizeof tail, " %+.2f | %+.2f |", worstBefore, worstAfter);
        std::printf("%s%s\n", line.c_str(), tail);
    }
}
