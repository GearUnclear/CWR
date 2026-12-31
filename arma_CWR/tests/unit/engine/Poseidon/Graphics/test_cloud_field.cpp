// The cloud field's maths (Graphics/Remaster/CloudField.hpp): where the
// volumetric clouds stand and how much ground they shade.

#include <Poseidon/Graphics/Remaster/CloudField.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace Poseidon::remaster;
using Catch::Approx;

TEST_CASE("Cloud field weather moves without steps", "[Graphics][remaster]")
{
    CHECK(CloudWeatherFor(1.0f).cover == 0.0f);
    CHECK(CloudWeatherFor(0.96f).cover == Approx(0.0f).margin(1e-3)); // overcast 0 reports 0.96
    CHECK(CloudWeatherFor(0.0f).cover == Approx(1.0f));
    CHECK(CloudWeatherFor(0.6f).deck < 0.01f); // separate cumulus
    CHECK(CloudWeatherFor(0.0f).deck == Approx(1.0f));
    CloudWeather last = CloudWeatherFor(1.0f);
    for (int i = 1; i <= 1000; ++i)
    {
        const CloudWeather w = CloudWeatherFor(1.0f - 0.001f * static_cast<float>(i));
        CAPTURE(i);
        CHECK(w.cover >= last.cover);
        CHECK(w.cover - last.cover < 0.005f);
        CHECK(w.deck - last.deck < 0.005f);
        CHECK(std::fabs(w.tall - last.tall) < 0.005f);
        last = w;
    }
}

TEST_CASE("Cloud field covers the share the weather asks for", "[Graphics][remaster]")
{
    constexpr int kSize = 128;
    const std::vector<std::uint16_t> field = BuildCloudField(kSize, 7u);
    REQUIRE(field.size() == static_cast<size_t>(kSize) * kSize * 4);
    CHECK(field == BuildCloudField(kSize, 7u));
    // Every cell of the first map with every patch of the second: independent.
    std::vector<float> cells, patches;
    for (size_t i = 0; i < field.size(); i += 4)
    {
        cells.push_back(field[i] / 65535.0f);
        patches.push_back(field[i + 1] / 65535.0f);
    }
    std::sort(cells.begin(), cells.end());
    std::sort(patches.begin(), patches.end());
    for (const float cover : {0.05f, 0.2f, 0.45f, 0.7f, 0.95f})
    {
        CAPTURE(cover);
        const float t = CloudFieldThreshold(cover);
        double over = 0.0, all = 0.0;
        for (size_t i = 0; i < patches.size(); i += 61)
            for (size_t j = 0; j < cells.size(); j += 67)
            {
                over += (1.0f - kCloudFieldShare2) * cells[j] + kCloudFieldShare2 * patches[i] > t ? 1.0 : 0.0;
                all += 1.0;
            }
        CHECK(over / all == Approx(cover).margin(0.015));
    }
    CHECK(BuildCloudField(100, 7u).empty());
}

TEST_CASE("Cloud field drift stays in its tile", "[Graphics][remaster]")
{
    for (const double pos : {0.0, 1.0, 1234.5, 1.0e7})
        for (const float dir : {-0.83f, 0.557f})
        {
            const float d = CloudFieldDriftWrapped(pos, kCloudFieldDrift, dir, kCloudFieldTile);
            CAPTURE(pos, dir);
            CHECK(d >= 0.0f);
            CHECK(d < kCloudFieldTile);
        }
    // A step across the wrap moves as far as any other.
    const float turn = kCloudFieldTile / kCloudFieldDrift;
    const float a = CloudFieldDriftWrapped(turn - 0.5, kCloudFieldDrift, 1.0f, kCloudFieldTile);
    const float b = CloudFieldDriftWrapped(turn + 0.5, kCloudFieldDrift, 1.0f, kCloudFieldTile);
    CHECK(b + kCloudFieldTile - a == Approx(kCloudFieldDrift).margin(0.05));
}

TEST_CASE("Cloud field shades more ground the more cloud and the lower the sun", "[Graphics][remaster]")
{
    for (const float sun : {4.0f, 20.0f, 70.0f})
    {
        float last = -1.0f;
        for (int i = 0; i <= 20; ++i)
        {
            const CloudWeather w = CloudWeatherFor(1.0f - 0.05f * static_cast<float>(i));
            const float share = CloudFieldShadowShare(w, sun);
            CAPTURE(sun, i);
            CHECK(share >= last);
            CHECK(share <= 1.0f);
            CHECK(share <= CloudFieldShadowShare(w, 0.5f * sun) + 1e-6f);
            last = share;
        }
        CHECK(CloudFieldShadowShare(CloudWeatherFor(1.0f), sun) == Approx(0.0f).margin(1e-6));
    }
    // Means of the shader's own map, measured (24 steps, 41 km, sigma 0.045).
    CHECK(CloudFieldShadowShare(CloudWeatherFor(0.6f), 70.0f) == Approx(0.24f).margin(0.07));
    CHECK(CloudFieldShadowShare(CloudWeatherFor(0.6f), 20.0f) == Approx(0.41f).margin(0.07));
    CHECK(CloudFieldShadowShare(CloudWeatherFor(0.3f), 40.0f) == Approx(0.68f).margin(0.07));
    CHECK(CloudFieldShadowShare(CloudWeatherFor(0.0f), 40.0f) == Approx(0.97f).margin(0.04));
}

TEST_CASE("Cloud shape noise is repeatable and spreads its values", "[Graphics][remaster]")
{
    const std::vector<std::uint8_t> shape = BuildCloudShapeNoise(32, 3u);
    const std::vector<std::uint8_t> detail = BuildCloudDetailNoise(32, 3u);
    REQUIRE(shape.size() == 32u * 32u * 32u * 2u);
    REQUIRE(detail.size() == 32u * 32u * 32u);
    CHECK(shape == BuildCloudShapeNoise(32, 3u));
    const auto [lo, hi] = std::minmax_element(detail.begin(), detail.end());
    CHECK(*lo < 40);
    CHECK(*hi > 215);
}

TEST_CASE("Cloud detail noise has the mean the march fades its bumps to", "[Graphics][remaster]")
{
    // EngineGL33_CloudFieldShaders.cpp kFineMean.
    const std::vector<std::uint8_t> detail = BuildCloudDetailNoise(kCloudDetailSize, 19u);
    double sum = 0.0;
    for (const std::uint8_t v : detail)
        sum += v;
    CHECK(sum / static_cast<double>(detail.size()) / 255.0 == Approx(0.63).margin(0.01));
}

TEST_CASE("Cloud places differ by island, mission and date and are the same on each PC", "[Graphics][remaster]")
{
    const std::uint32_t seed = CloudPlaceSeed("Abel", "m01.Abel", 1985, 130);
    CHECK(seed == 0xeddd9abu); // written down: another PC, or another build, must get this one
    CHECK(seed == CloudPlaceSeed("abel", "M01.abel", 1985, 130));
    CHECK(seed != CloudPlaceSeed("Cain", "m01.Abel", 1985, 130));
    CHECK(seed != CloudPlaceSeed("Abel", "m02.Abel", 1985, 130));
    CHECK(seed != CloudPlaceSeed("Abel", "m01.Abel", 1985, 131));
    CHECK(seed != CloudPlaceSeed("Abel", "m01.Abel", 1986, 130));
    CHECK(CloudPlaceSeed("Abelm", "01.Abel", 1985, 130) != seed);
    CHECK(CloudPlaceSeed(nullptr, nullptr, 0, 0) != 0u);

    const CloudPlace none = CloudPlaceFor(12.5, 0u);
    CHECK(none.position == 12.5);
    for (const float s : none.shift)
        CHECK(s == 0.0f);
    const CloudPlace place = CloudPlaceFor(12.5, seed);
    CHECK(place.seed == seed);
    for (int i = 0; i < 4; ++i)
    {
        CHECK(place.shift[i] >= 0.0f);
        CHECK(place.shift[i] < (i < 2 ? kCloudFieldTile : kCloudFieldTile2));
    }
    CHECK(place.shift[0] != place.shift[1]);
    CHECK(place.shift[0] != CloudPlaceFor(12.5, seed + 1u).shift[0]);
}

TEST_CASE("Cloud shadow strips keep a pace of their own", "[Graphics][remaster]")
{
    // No map yet, a jump, a clock that ran backwards and a long gap draw it whole.
    CHECK(CloudShadowTurnFor(10.0f, 9.9f, 9.99f, true, false, 0.7f).whole);
    CHECK(CloudShadowTurnFor(1.0f, 9.9f, 9.99f, false, false, 0.7f).whole);
    CHECK(CloudShadowTurnFor(10.0f, 5.0f, 5.5f, false, false, 0.7f).whole);
    CHECK(CloudShadowTurnFor(10.0f, 9.9f, 9.99f, true, false, 0.7f).share == 1.0f);
    // Time that stands still draws nothing.
    CHECK_FALSE(CloudShadowTurnFor(10.0f, 10.0f, 10.0f, false, false, 0.7f).strips > 0);
    CHECK_FALSE(CloudShadowTurnFor(10.0f, 10.0f, 10.0f, false, true, 0.7f).strips > 0);

    // Ten seconds of frames: every strip comes round, never the whole map again,
    // and a fast game draws no more of them than one at 60 frames a second.
    const auto drawn = [](float frame, bool changing, float& longest)
    {
        float at[kCloudShadowStrips] = {}, last = 0.0f;
        longest = 0.0f;
        int next = 0, count = 0;
        for (float now = frame; now < 10.0f; now += frame)
        {
            const CloudShadowTurn turn = CloudShadowTurnFor(now, at[next], last, false, changing, 0.7f);
            CHECK_FALSE(turn.whole);
            if (turn.strips == 0)
                continue;
            CHECK(turn.share > 0.0f);
            CHECK(turn.share < 1.0f);
            if (now > 1.0f) // (they all start at the same time here, in the game after a whole map)
                longest = std::max(longest, now - at[next]);
            const int end = std::min(next + turn.strips, kCloudShadowStrips);
            count += end - next;
            std::fill(at + next, at + end, now);
            last = now;
            next = end % kCloudShadowStrips;
        }
        return count;
    };
    float longest = 0.0f;
    const int at60 = drawn(1.0f / 60.0f, false, longest);
    CHECK(at60 > 500);
    CHECK(at60 < 640);
    CHECK(longest < 0.3f);
    CHECK(drawn(1.0f / 240.0f, false, longest) < 660);
    CHECK(longest < 0.33f);
    // Slow frames go by twos.
    drawn(1.0f / 20.0f, false, longest);
    CHECK(longest < 0.85f);
    // So does a change of the weather: a round in 8 frames, not in 16.
    drawn(1.0f / 60.0f, true, longest);
    CHECK(longest < 0.16f);
    drawn(1.0f / 240.0f, true, longest);
    CHECK(longest < 0.17f);
}
