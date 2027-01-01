#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <Poseidon/UI/Map/MapZoomHold.hpp>

// Held map zoom timing (UI/Map/MapZoomHold.hpp), the clock behind the zoom in
// CStaticMap::OnDraw. Times are UI time in milliseconds.

using Catch::Matchers::WithinAbs;
using Poseidon::MapZoomHold;
using Poseidon::Foundation::UITime;

TEST_CASE("MapZoomHold: steady draws zoom at half speed, then full speed", "[ui][map][zoom]")
{
    MapZoomHold hold;
    hold.Release(UITime(1000));
    CHECK_THAT(hold.Step(UITime(1100)), WithinAbs(0.05, 1e-5));
    CHECK_THAT(hold.Step(UITime(1300)), WithinAbs(0.1, 1e-5));
    CHECK_THAT(hold.Step(UITime(1600)), WithinAbs(0.3, 1e-5));
    CHECK_THAT(hold.Step(UITime(1620)), WithinAbs(0.02, 1e-5));
}

TEST_CASE("MapZoomHold: a draw gap while held is not zoomed through", "[ui][map][zoom]")
{
    MapZoomHold hold;
    hold.Release(UITime(1000));
    hold.Step(UITime(1300));
    hold.Step(UITime(1600));

    // map hidden for 10 s of UI time, the action still held when it returns
    CHECK(hold.Step(UITime(11600)) == 0.0f);
    // the hold carries on from the resumed draw, soft start included
    CHECK_THAT(hold.Step(UITime(11700)), WithinAbs(0.05, 1e-5));
    CHECK_THAT(hold.Step(UITime(12000)), WithinAbs(0.15, 1e-5));
    CHECK_THAT(hold.Step(UITime(12200)), WithinAbs(0.2, 1e-5));
}

TEST_CASE("MapZoomHold: action already held on the first draw", "[ui][map][zoom]")
{
    // never released, so the stored times are still the default 0
    MapZoomHold hold;
    CHECK(hold.Step(UITime(60000)) == 0.0f);
    CHECK_THAT(hold.Step(UITime(60020)), WithinAbs(0.01, 1e-5));
}

TEST_CASE("MapZoomHold: UI time restarting does not zoom backwards", "[ui][map][zoom]")
{
    MapZoomHold hold;
    hold.Release(UITime(60000));
    CHECK(hold.Step(UITime(20)) == 0.0f);
    CHECK_THAT(hold.Step(UITime(40)), WithinAbs(0.01, 1e-5));
}

TEST_CASE("MapZoomHold: zoom still works at the slowest capped frame rate", "[ui][map][zoom]")
{
    // the game loop caps a frame at 0.3 s
    MapZoomHold hold;
    hold.Release(UITime(0));
    hold.Step(UITime(300));
    hold.Step(UITime(600));
    CHECK_THAT(hold.Step(UITime(900)), WithinAbs(0.3, 1e-5));
}
