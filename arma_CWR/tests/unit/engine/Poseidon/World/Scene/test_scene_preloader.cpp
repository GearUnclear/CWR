// ScenePreloader — fills Scene._preloaded[] from CfgScenePreload.  Apps
// that render scene chrome (cloudlets, craters, footsteps, etc.) call
// Initialize; tool apps that don't render scene content leave it alone.

#include <catch2/catch_test_macros.hpp>
#include <Poseidon/AI/AI.hpp>
#include <Poseidon/Core/Global.hpp>
#include <Poseidon/Foundation/Logging/Logging.hpp>
#include <Poseidon/IO/ParamFile/ParamFile.hpp>
#include <Poseidon/IO/Streams/QStream.hpp>
#include <Poseidon/World/Scene/Scene.hpp>
#include <Poseidon/World/Scene/ScenePreloader.hpp>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

extern ParamFile Remaster;

using namespace Poseidon;

TEST_CASE("ScenePreloader reports the slot class set", "[scene][preloader]")
{
    auto names = ScenePreloader::SlotClassNames();
    // 15 simple slots + 4 cloud slots + 1 CollisionStar = 20 entries.
    REQUIRE(names.size() == 20);

    const std::vector<std::string> expected = {
        "CraterShell",  "SlopBlood",  "CloudletBasic",   "CloudletFire", "CloudletWater",
        "CinemaBorder", "CobraLight", "SphereLight",     "HalfLight",    "Marker",
        "FootStepL",    "FootStepR",  "ForceArrowModel", "SphereModel",  "RectangleModel",
        "Cloud1",       "Cloud2",     "Cloud3",          "Cloud4",       "CollisionStar",
    };
    for (const auto& cls : expected)
        REQUIRE(std::find(names.begin(), names.end(), cls) != names.end());
}

TEST_CASE("ScenePreloader::IsAvailable is false before Initialize", "[scene][preloader]")
{
    // The Initialize / Shutdown lifecycle is exercised end-to-end by the
    // integration suite (PoseidonGame --check against packages/Remaster
    // and PoseidonTetris against a stripped fixture).  Initialize needs
    // a live Scene, an open ParamFile, and the shape factory; standing
    // those up in a Catch2 process isn't worth the harness work — the
    // pre-init flag check is what unit-testable here.
    ScenePreloader::Instance().Shutdown();
    CHECK_FALSE(ScenePreloader::Instance().IsAvailable());
}

TEST_CASE("ScenePreloader leaves a slot empty when its model file is missing", "[scene][preloader]")
{
    // ShapeBank::New never returns null: a missing file comes back as a shape
    // with no LOD levels.  Cloud1 is the slot that used to crash the boot on
    // that, because its setup reads level 0.
    static const char kCatalog[] = R"(
class CfgScenePreload
{
    class Cloud1 { model = "missing\issue13_cloud.p3d"; };
    class SphereModel { model = "missing\issue13_sphere.p3d"; };
    class CollisionStar { model = "missing\issue13_star.p3d"; };
};
)";
    Foundation::LoggingSystem::SetStrictMode(false); // the player build logs and boots
    Remaster.Clear();
    QIStream in(kCatalog, static_cast<int>(std::strlen(kCatalog)));
    Remaster.Parse(in);
    GPreloadedTextures.Preload(false); // as at boot: the procedural bullet line asks for a texture

    {
        Scene scene;
        ScenePreloader::Instance().Shutdown();
        ScenePreloader::Instance().Initialize(scene);

        CHECK(ScenePreloader::Instance().IsAvailable());
        CHECK(scene.Preloaded(Cloud1) == nullptr);
        CHECK(scene.Preloaded(SphereModel) == nullptr);
        CHECK_FALSE(scene.HasCollisionStar());
    }

    ScenePreloader::Instance().Shutdown();
    GPreloadedTextures.Clear();
    Remaster.Clear();
    ResetErrors();
}
