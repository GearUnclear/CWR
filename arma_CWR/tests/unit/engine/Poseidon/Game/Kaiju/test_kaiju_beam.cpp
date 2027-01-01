#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <Poseidon/Game/Kaiju/KaijuBeamMath.hpp>
#include <cmath>

using namespace Poseidon::Kaiju;
using Catch::Approx;

namespace
{
// a box of half sizes (hx, hy, hz) standing on the ground at (x, z), in world axes
void Standing(float x, float z, float hx, float hy, float hz, BeamV3& lo, BeamV3& hi, float ground = 0.0f)
{
    lo = {x - hx, ground, z - hz};
    hi = {x + hx, ground + 2.0f * hy, z + hz};
}
auto Flat = [](float, float) { return 0.0f; };

// one breath's pose: a mouth 30 m up looking at a point on the ground 93 m out
BeamPose Breath(float aimX, float aimZ, float drawnPastAim = 5.0f)
{
    BeamPose p;
    p.mouth = {0.0f, 30.0f, 0.0f};
    const BeamV3 aim{aimX, 0.0f, aimZ};
    const BeamV3 d = BeamSub(aim, p.mouth);
    p.dir = BeamUnit(d);
    p.drawnLen = BeamLen(d) + drawnPastAim;
    return p;
}
} // namespace

TEST_CASE("Beam segment to box distance", "[kaiju][beam]")
{
    const BeamV3 lo{-1, 0, -1}, hi{1, 2, 1};
    // through the box
    REQUIRE(BeamSegmentBoxDist({-10, 1, 0}, {10, 1, 0}, lo, hi) == Approx(0).margin(1e-4));
    // parallel, 2 m above the top
    REQUIRE(BeamSegmentBoxDist({-10, 4, 0}, {10, 4, 0}, lo, hi) == Approx(2).margin(1e-4));
    // beside, 3 m off a side face
    REQUIRE(BeamSegmentBoxDist({-10, 1, 4}, {10, 1, 4}, lo, hi) == Approx(3).margin(1e-4));
    // a segment that stops short: the end is nearest
    float t = -1;
    REQUIRE(BeamSegmentBoxDist({-10, 1, 0}, {-5, 1, 0}, lo, hi, &t) == Approx(4).margin(1e-4));
    REQUIRE(t == Approx(1).margin(1e-4));
    // past a corner, diagonally
    REQUIRE(BeamSegmentBoxDist({3, 1, -10}, {3, 1, 10}, lo, hi) == Approx(2).margin(1e-4));
    REQUIRE(BeamSegmentBoxDist({4, 5, -10}, {4, 5, 10}, lo, hi) == Approx(std::sqrt(18.0f)).margin(1e-3));
}

TEST_CASE("Beam visible length is cut at the first terrain contact", "[kaiju][beam]")
{
    // flat ground: the core meets it at the aim
    BeamPose p = Breath(93, 0);
    BeamVisible v = BeamVisibleOf(p, Flat);
    REQUIRE(v.ground);
    REQUIRE(v.len == Approx(std::sqrt(93.0f * 93.0f + 30.0f * 30.0f)).margin(0.01));
    REQUIRE(v.hit.x == Approx(93).margin(0.01));
    REQUIRE(v.hit.y == Approx(0).margin(0.01));
    // an 8 m ridge at x 70..75 takes it first
    auto ridge = [](float x, float) { return (x >= 70.0f && x <= 75.0f) ? 8.0f : 0.0f; };
    v = BeamVisibleOf(p, ridge);
    REQUIRE(v.ground);
    REQUIRE(v.hit.x == Approx(70).margin(0.05)); // 30 * (1 - 70/93) = 7.4 m up there: under the ridge's 8 m
    // a beam drawn short of the ground ends in the air
    p.drawnLen = 50;
    v = BeamVisibleOf(p, Flat);
    REQUIRE_FALSE(v.ground);
    REQUIRE(v.len == Approx(50));
    // a mouth under the ground sees nothing
    BeamPose sunk = p;
    sunk.mouth.y = -1;
    REQUIRE(BeamVisibleOf(sunk, Flat).len == Approx(0));
}

TEST_CASE("Beam touches only what its core passes through, plus the splash where it lands", "[kaiju][beam]")
{
    const float core = 0.42f, splash = 2.5f;
    const BeamPose p = Breath(93, 0);
    const BeamVisible v = BeamVisibleOf(p, Flat);
    BeamV3 lo, hi, q;
    float gap = 0;
    // a UAZ (4 x 2 x 2 m) standing on the line 4 m short of the aim: the core (1.3 m up there) passes through it
    Standing(89, 0, 2, 1, 1, lo, hi);
    REQUIRE(BeamTouchesBox(p, v, core, splash, lo, hi, &q, &gap));
    REQUIRE(gap == Approx(0).margin(1e-3));
    // the same UAZ with its near end 10 m short of the aim: the core is 3.2 m up there, 1.2 m over its 2 m roof
    Standing(81, 0, 2, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(p, v, core, splash, lo, hi));
    // 6 m beyond the aim, on the ground the core never reaches (it ends at the aim): untouched
    Standing(101, 0, 2, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(p, v, core, splash, lo, hi));
    // the old burn walk (any object within 10 m of a walk point under a beam less than 7 m up) took both
    // of these; the core does not
    // 3 m to the side of the aim: inside the splash
    Standing(93, 3.0f, 1, 1, 1, lo, hi);
    REQUIRE(BeamTouchesBox(p, v, core, splash, lo, hi, &q, &gap));
    REQUIRE(gap == Approx(2).margin(1e-3));
    // 4 m to the side of the aim: outside the splash
    Standing(93, 4.0f, 1, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(p, v, core, splash, lo, hi));
    // 1 m to the side of the line half way out, under a core 15 m up: untouched by a 2 m box
    Standing(46, 1.0f, 1, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(p, v, core, splash, lo, hi));
    // a 20 m tall mast on the line half way out: the core passes through it
    Standing(46, 0, 0.5f, 10, 0.5f, lo, hi);
    REQUIRE(BeamTouchesBox(p, v, core, splash, lo, hi));
    // without a ground contact there is no splash
    BeamPose shortP = p;
    shortP.drawnLen = 50;
    const BeamVisible sv = BeamVisibleOf(shortP, Flat);
    Standing(93, 1.0f, 1, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(shortP, sv, core, splash, lo, hi));
}

TEST_CASE("Beam behind a ridge touches nothing", "[kaiju][beam]")
{
    auto ridge = [](float x, float) { return (x >= 70.0f && x <= 75.0f) ? 8.0f : 0.0f; };
    const BeamPose p = Breath(93, 0);
    const BeamVisible v = BeamVisibleOf(p, ridge);
    BeamV3 lo, hi;
    // a UAZ on the line at the aim, behind the ridge: the drawn core is under the ridge there
    Standing(91, 0, 2, 1, 1, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(p, v, 0.42f, 2.5f, lo, hi));
    // a hut on the ridge top just past where the core goes in (0.8 m from it): in the splash only
    Standing(72, 0, 1.5f, 1.5f, 1.5f, lo, hi, 8.0f);
    REQUIRE_FALSE(BeamTouchesBox(p, v, 0.42f, 0.0f, lo, hi));
    REQUIRE(BeamTouchesBox(p, v, 0.42f, 2.5f, lo, hi));
}

TEST_CASE("Beam sweep samples closely enough for a thin core", "[kaiju][beam]")
{
    REQUIRE(BeamSweepSteps(0, 0.42f) == 1);
    REQUIRE(BeamSweepSteps(3.0f, 0.42f) == 8);
    REQUIRE(BeamSweepSteps(1000.0f, 0.42f) == 0); // a jump: not swept
    // a beam that swings 6 m across in one tick, past a 0.3 m post standing between its two ends
    const BeamPose a = Breath(93, -3), b = Breath(93, 3);
    BeamV3 lo, hi;
    Standing(93, 0.0f, 0.15f, 1, 0.15f, lo, hi);
    REQUIRE_FALSE(BeamTouchesBox(a, BeamVisibleOf(a, Flat), 0.42f, 0.0f, lo, hi));
    REQUIRE_FALSE(BeamTouchesBox(b, BeamVisibleOf(b, Flat), 0.42f, 0.0f, lo, hi));
    const int n = BeamSweepSteps(6.0f, 0.42f);
    bool hit = false;
    for (int k = 0; k <= n; ++k)
    {
        const BeamPose p = BeamPoseLerp(a, b, (float)k / (float)n);
        hit = hit || BeamTouchesBox(p, BeamVisibleOf(p, Flat), 0.42f, 0.0f, lo, hi);
    }
    REQUIRE(hit);
}
