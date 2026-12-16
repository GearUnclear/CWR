// LoadingSwapInterval: vsync is off while a load runs and comes back after it
// (issue #30).

#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Graphics/Dummy/EngineDummy.hpp>
#include <Poseidon/Graphics/Shared/LoadingSwapInterval.hpp>
#include <Poseidon/UI/Settings/GraphicsApply.hpp>

#include <vector>

using Poseidon::ApplyGraphicsConfigToEngine;
using Poseidon::Engine;
using Poseidon::EngineDummy;
using Poseidon::GEngine;
using Poseidon::GraphicsConfig;
using Poseidon::LoadingSwapInterval;

namespace
{
class SwapEngine : public EngineDummy
{
  public:
    bool SetSwapInterval(int v) override
    {
        if (!accepts)
            return false;
        calls.push_back(v);
        interval = v;
        return true;
    }
    int GetSwapInterval() const override { return interval; }

    bool accepts = true;
    int interval = 1;
    std::vector<int> calls;
};

struct GEngineGuard
{
    explicit GEngineGuard(Engine* tmp) : prev(GEngine) { GEngine = tmp; }
    ~GEngineGuard() { GEngine = prev; }
    Engine* prev;
};
} // namespace

TEST_CASE("LoadingSwapInterval holds vsync off after the saved graphics config was applied", "[graphics][vsync]")
{
    SwapEngine engine;
    GEngineGuard guard(&engine);

    // Boot order: the saved config turns vsync on, then the menu world loads.
    GraphicsConfig cfg;
    REQUIRE(cfg.vsync == GraphicsConfig::VsyncOn);
    engine.interval = 0;
    ApplyGraphicsConfigToEngine(cfg);
    REQUIRE(engine.interval == 1);

    {
        LoadingSwapInterval loading(&engine, "test load");
        CHECK(engine.interval == 0);
    }
    CHECK(engine.interval == 1);
}

TEST_CASE("LoadingSwapInterval restores adaptive vsync", "[graphics][vsync]")
{
    SwapEngine engine;
    engine.interval = -1;
    {
        LoadingSwapInterval loading(&engine, "test load");
        CHECK(engine.interval == 0);
    }
    CHECK(engine.interval == -1);
}

TEST_CASE("LoadingSwapInterval leaves vsync off when the user has it off", "[graphics][vsync]")
{
    SwapEngine engine;
    engine.interval = 0;
    {
        LoadingSwapInterval loading(&engine, "test load");
        CHECK(engine.interval == 0);
    }
    CHECK(engine.interval == 0);
    CHECK(engine.calls.empty());
}

TEST_CASE("LoadingSwapInterval keeps an interval set during the load", "[graphics][vsync]")
{
    SwapEngine engine;
    engine.interval = 1;
    {
        LoadingSwapInterval loading(&engine, "test load");
        engine.SetSwapInterval(-1);
    }
    CHECK(engine.interval == -1);
}

TEST_CASE("LoadingSwapInterval tolerates a refusing or missing engine", "[graphics][vsync]")
{
    SwapEngine engine;
    engine.accepts = false;
    {
        LoadingSwapInterval loading(&engine, "test load");
        CHECK(engine.interval == 1);
        engine.accepts = true;
    }
    CHECK(engine.interval == 1);
    CHECK(engine.calls.empty());

    LoadingSwapInterval none(nullptr, "test load");
}
