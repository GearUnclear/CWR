#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <Poseidon/Graphics/Remaster/ShoreField.hpp>

#include <cmath>
#include <vector>

// The shore distance field (Graphics/Remaster/ShoreField.hpp, SURF-B): per sea
// level, the signed distance to the waterline on the landscape's triangles,
// positive over the sea.

using namespace Poseidon::remaster;

namespace
{
// A straight beach rising east at `slope` (m per m), height 0 at x = x0.
std::vector<float> ShoreRamp(int n, float cell, float x0, float slope)
{
    std::vector<float> h(static_cast<size_t>(n) * n);
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
            h[static_cast<size_t>(z) * n + x] = (static_cast<float>(x) * cell - x0) * slope;
    return h;
}
} // namespace

TEST_CASE("Shore field: a straight beach's distances, signs and tide levels", "[Graphics][ShoreField]")
{
    const int n = 64;
    const float cell = 50.0f;
    const std::vector<float> h = ShoreRamp(n, cell, 1000.0f, 0.02f);
    ShoreField f;
    REQUIRE(BuildShoreField(h.data(), n, cell, f));
    REQUIRE(f.Valid());
    CHECK(f.texel == Catch::Approx(25.0f));
    CHECK(f.size == (n - 1) * 2 + 1);
    // Level 0: the waterline at x = 1000; the sea to the west.
    CHECK(SampleShoreField(f, 800.0f, 700.0f, 0.0f) == Catch::Approx(200.0f).margin(0.5));
    CHECK(SampleShoreField(f, 1130.0f, 700.0f, 0.0f) == Catch::Approx(-130.0f).margin(0.5));
    // Each metre of tide moves a 1:50 beach's waterline 50 m inland, also
    // between the layers.
    CHECK(SampleShoreField(f, 1000.0f, 700.0f, 1.0f) == Catch::Approx(50.0f).margin(0.5));
    CHECK(SampleShoreField(f, 1000.0f, 700.0f, 2.5f) == Catch::Approx(125.0f).margin(0.5));
    // Clamped far away.
    CHECK(SampleShoreField(f, 0.0f, 700.0f, 0.0f) == Catch::Approx(ShoreField::kMaxDistance).margin(0.1));
}

TEST_CASE("Shore field: a diagonal coast measures across it, not along the axes", "[Graphics][ShoreField]")
{
    const int n = 64;
    const float cell = 50.0f;
    std::vector<float> h(static_cast<size_t>(n) * n);
    // Height 0 on the line x + z = 3000, rising 0.03 per metre across it.
    for (int z = 0; z < n; ++z)
        for (int x = 0; x < n; ++x)
            h[static_cast<size_t>(z) * n + x] =
                ((static_cast<float>(x + z) * cell - 3000.0f) / std::sqrt(2.0f)) * 0.03f;
    ShoreField f;
    REQUIRE(BuildShoreField(h.data(), n, cell, f));
    // 100 m off the coast along its normal.
    const float o = 100.0f / std::sqrt(2.0f);
    CHECK(SampleShoreField(f, 1500.0f - o, 1500.0f - o, 0.0f) == Catch::Approx(100.0f).margin(1.5));
    CHECK(SampleShoreField(f, 1500.0f + o, 1500.0f + o, 0.0f) == Catch::Approx(-100.0f).margin(1.5));
}

TEST_CASE("Shore field: the ground height follows the landscape's triangles", "[Graphics][ShoreField]")
{
    // One square, corners 0, 1 (x + 1), 2 (z + 1), 10 (x + 1, z + 1): split
    // along the (x + 1, z) to (x, z + 1) diagonal.
    const float h[4] = {0.0f, 1.0f, 2.0f, 10.0f};
    CHECK(ShoreGroundHeight(h, 2, 10.0f, 2.0f, 3.0f) == Catch::Approx(0.2f * 1.0f + 0.3f * 2.0f));
    CHECK(ShoreGroundHeight(h, 2, 10.0f, 8.0f, 7.0f) ==
          Catch::Approx(10.0f + 0.2f * (2.0f - 10.0f) + 0.3f * (1.0f - 10.0f)));
}

TEST_CASE("Shore field: no grid, no field; an island without sea is all land", "[Graphics][ShoreField]")
{
    ShoreField f;
    CHECK_FALSE(BuildShoreField(nullptr, 4, 50.0f, f));
    CHECK_FALSE(f.Valid());
    const std::vector<float> high(16 * 16, 40.0f);
    REQUIRE(BuildShoreField(high.data(), 16, 50.0f, f));
    CHECK(f.At(0, 3, 3) == Catch::Approx(-ShoreField::kMaxDistance).margin(0.1));
    CHECK(f.At(ShoreField::kLevels - 1, 3, 3) == Catch::Approx(-ShoreField::kMaxDistance).margin(0.1));
}
