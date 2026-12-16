#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Poseidon/Core/Config/EngineConfig.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Graphics/Core/Engine.hpp>
#include <Poseidon/Graphics/Dummy/EngineDummy.hpp>
#include <Poseidon/World/Scene/Scene.hpp>

#include <algorithm>

// Scene::AdjustComplexity trades object detail for frame time through one
// scene-wide LOD width, so any jump in it switches every object at once
// (issue #219). These tests replay frame-time histories against a real Scene
// with an empty draw list: the landscape term alone keeps the estimate equal to
// the measured frame time.

using namespace Poseidon;

namespace
{

class TimedEngine : public EngineDummy
{
  public:
    void PushFrame(DWORD ms)
    {
        for (int i = 1; i < NFrameDurations; i++)
        {
            _frameDurations[i - 1] = _frameDurations[i];
        }
        _frameDurations[NFrameDurations - 1] = ms;
    }
};

struct LodRig
{
    static constexpr float Quality = 0.01f; // finest width; the coarsest is 16 times this

    TimedEngine engine;
    Engine* prevEngine = GEngine;
    Foundation::UITime prevTime = Glob.uiTime;
    float prevHorizon = ENGINE_CONFIG.horizontZ;
    int prevMaxObjects = ENGINE_CONFIG.maxObjects;
    Scene scene;
    float worstStep = 1.0f; // largest factor the width moved by in one frame

    LodRig()
    {
        GEngine = &engine;
        Glob.uiTime = Foundation::UITime(100000);
        // keep the "this machine can surely draw that" cap out of the way
        ENGINE_CONFIG.horizontZ = 5000.0f;
        ENGINE_CONFIG.maxObjects = 1;
        scene.SetFrameRateSettings(15); // full detail at 20 fps, coarsest at 10
        scene.SetQualitySettings(Quality);
    }

    ~LodRig()
    {
        GEngine = prevEngine;
        Glob.uiTime = prevTime;
        ENGINE_CONFIG.horizontZ = prevHorizon;
        ENGINE_CONFIG.maxObjects = prevMaxObjects;
    }

    float Coarseness() const { return scene.GetLodInvWidth() / Quality; }

    void Frame(DWORD ms)
    {
        engine.PushFrame(ms);
        Glob.uiTime += ms * 0.001f;
        const float before = scene.GetLodInvWidth();
        scene.AdjustComplexity();
        const float after = scene.GetLodInvWidth();
        worstStep = std::max(worstStep, std::max(after / before, before / after));
    }

    void Run(float seconds, DWORD ms)
    {
        for (float t = 0; t < seconds; t += ms * 0.001f)
        {
            Frame(ms);
        }
    }

    void SettleAtFullDetail()
    {
        Run(15.0f, 16);
        REQUIRE(Coarseness() == Catch::Approx(1.0f));
        worstStep = 1.0f;
    }
};

} // namespace

TEST_CASE("One hitch does not lower the scene's object detail", "[scene][lod]")
{
    LodRig rig;
    rig.SettleAtFullDetail();

    float coarsest = 1.0f;
    rig.Frame(3500);
    for (int i = 0; i < 400; i++)
    {
        coarsest = std::max(coarsest, rig.Coarseness());
        rig.Frame(16);
    }
    CHECK(coarsest == Catch::Approx(1.0f));
}

TEST_CASE("A short burst of slow frames does not lower the detail", "[scene][lod]")
{
    LodRig rig;
    rig.SettleAtFullDetail();

    float coarsest = 1.0f;
    for (int i = 0; i < 5; i++)
    {
        rig.Frame(400);
        coarsest = std::max(coarsest, rig.Coarseness());
    }
    for (int i = 0; i < 400; i++)
    {
        rig.Frame(16);
        coarsest = std::max(coarsest, rig.Coarseness());
    }
    CHECK(coarsest == Catch::Approx(1.0f));
}

TEST_CASE("A lasting slowdown lowers the detail gradually", "[scene][lod]")
{
    LodRig rig;
    rig.SettleAtFullDetail();

    rig.Run(10.0f, 125);
    CHECK(rig.Coarseness() == Catch::Approx(16.0f)); // still reaches the coarsest setting
    CHECK(rig.worstStep < 1.2f);
}

TEST_CASE("Detail comes back gradually after a lasting slowdown", "[scene][lod]")
{
    LodRig rig;
    rig.SettleAtFullDetail();
    rig.Run(10.0f, 125);
    rig.worstStep = 1.0f;

    rig.Run(15.0f, 16);
    CHECK(rig.Coarseness() == Catch::Approx(1.0f));
    CHECK(rig.worstStep < 1.05f);
}

TEST_CASE("A new scene starts at full object detail", "[scene][lod]")
{
    Scene scene;
    CHECK(scene.GetLodInvWidth() == Catch::Approx(scene.GetQualitySettings()));
}
