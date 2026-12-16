// triWaitFrames / triSimFrames run every frame they are asked for (#245).
// Both used to cut a count over 600 down to 600, so a script that retimed
// itself from `time` afterwards ran short with nothing but an INFO line to
// show for it.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <Evaluator/express.hpp>
#include <Poseidon/Core/Application.hpp>
#include <Poseidon/Core/Global.hpp>

#include <limits>
#include <string>

using namespace Poseidon;
using namespace Catch::Matchers;

GameValue TriWaitFrames(const GameState*, GameValuePar);
GameValue TriSimFrames(const GameState*, GameValuePar);

namespace
{

std::string Reply(const GameValue& v)
{
    return std::string(((RString)(GameStringType)v).Data());
}

// triWaitFrames adds 1/60 s of UI time per pumped frame, so the UI clock
// counts the frames that really ran.
std::string WaitFrames(float n, float& framesRun)
{
    const Foundation::UITime before = Glob.uiTime;
    const std::string reply = Reply(TriWaitFrames(nullptr, GameValue(n)));
    framesRun = (Glob.uiTime - before) * 60.0f;
    return reply;
}

// triSimFrames calls AppIdle. Without rendering enabled AppIdle returns before
// it touches a world, and with focus kept it does not sleep in between.
struct IdleAppGuard
{
    bool canRender = GApp->m_canRender;
    bool keepFocus = GApp->m_keepFocus;
    IdleAppGuard()
    {
        GApp->m_canRender = false;
        GApp->m_keepFocus = true;
    }
    ~IdleAppGuard()
    {
        GApp->m_canRender = canRender;
        GApp->m_keepFocus = keepFocus;
    }
};

} // namespace

TEST_CASE("triWaitFrames pumps the full count above 600", "[tri][frame-pump]")
{
    float framesRun = 0.0f;
    CHECK(WaitFrames(788.0f, framesRun) == "OK:788");
    // UITime is kept in whole milliseconds, so the per-frame step is rounded.
    CHECK(framesRun == Catch::Approx(788.0f).epsilon(0.05));
}

TEST_CASE("triSimFrames runs the full count above 600", "[tri][frame-pump]")
{
    IdleAppGuard guard;
    CHECK(Reply(TriSimFrames(nullptr, GameValue(788.0f))) == "OK:788");
}

TEST_CASE("frame pump verbs still run one frame for a count below 1", "[tri][frame-pump]")
{
    IdleAppGuard guard;
    float framesRun = 0.0f;
    CHECK(WaitFrames(0.0f, framesRun) == "OK:1");
    CHECK(WaitFrames(-5.0f, framesRun) == "OK:1");
    CHECK(Reply(TriSimFrames(nullptr, GameValue(0.0f))) == "OK:1");
}

TEST_CASE("frame pump verbs refuse a runaway count instead of clamping it", "[tri][frame-pump]")
{
    IdleAppGuard guard;
    float framesRun = -1.0f;
    CHECK_THAT(WaitFrames(1.0e9f, framesRun), StartsWith("FAIL:frames="));
    CHECK(framesRun == 0.0f);
    CHECK_THAT(WaitFrames(std::numeric_limits<float>::quiet_NaN(), framesRun), StartsWith("FAIL:frames="));
    CHECK(framesRun == 0.0f);
    CHECK_THAT(Reply(TriSimFrames(nullptr, GameValue(1.0e9f))), StartsWith("FAIL:frames="));
}
