// GraphicsConfig — system-global graphics settings persistence.
// Mirrors test_audioConfig + test_displayConfig case structure plus
// new cases for the tier-table write-through behaviour and the
// RAM-bucket autodetect helper.

#include <catch2/catch_test_macros.hpp>

#include <Poseidon/UI/Settings/GraphicsConfig.hpp>
#include <Poseidon/UI/Settings/GraphicsApply.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <initializer_list>

using Poseidon::GraphicsConfig;

namespace
{
std::string TmpPath(const char* leaf)
{
    static std::random_device rd;
    static std::mt19937 rng(rd());
    std::uniform_int_distribution<unsigned> dist;
    auto root = std::filesystem::temp_directory_path() / ("graphicscfg_test_" + std::to_string(dist(rng)));
    std::filesystem::create_directories(root);
    return (root / leaf).string();
}

struct FakeEnvironment : GraphicsConfig::Environment
{
    int ramMB = 16 * 1024; // default to "Ultra-class" so Normalize doesn't trip on Preset
    int GetSystemRamMB() const override { return ramMB; }
};
} // namespace

TEST_CASE("GraphicsConfig: factory defaults match spec", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.LoadDefaults();

    CHECK(c.qualityPreset == GraphicsConfig::PresetUltra);
    CHECK(c.terrainDetail == GraphicsConfig::TierUltra);
    CHECK(c.objectLod == GraphicsConfig::TierUltra);
    CHECK(c.shadowQuality == GraphicsConfig::TierHigh); // Ultra preset caps shadow at High
    CHECK(c.particlesQuality == GraphicsConfig::TierHigh);
    CHECK(c.vsync == GraphicsConfig::VsyncOn);
    CHECK(c.fpsCap == 0); // Unlimited
    CHECK(c.msaaSamples == 4);
    CHECK(c.alphaToCoverage);
    CHECK(c.renderScale == 1.0f);
    CHECK(c.brightness == 1.6f);
    CHECK(c.gamma == 1.2f);
    CHECK(c.version == GraphicsConfig::kVersion);
}

// Migrate only touches a version-0 file whose gamma is still the stamped 1.0.
TEST_CASE("GraphicsConfig: Migrate lifts an untouched gamma once", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = 0;
    c.gamma = 1.0f;

    REQUIRE(c.Migrate(60));
    CHECK(c.gamma == 1.2f);
    CHECK(c.version == GraphicsConfig::kVersion);

    CHECK_FALSE(c.Migrate(60));
    CHECK(c.gamma == 1.2f);
}

TEST_CASE("GraphicsConfig: Migrate keeps a gamma the user chose", "[Settings][GraphicsConfig]")
{
    for (float chosen : {0.5f, 0.9f, 1.1f, 1.4f, 2.3f})
    {
        GraphicsConfig c;
        c.version = 0;
        c.gamma = chosen;

        CHECK(c.Migrate(60));
        CHECK(c.gamma == chosen);
        CHECK(c.version == GraphicsConfig::kVersion);
    }
}

TEST_CASE("GraphicsConfig: a versioned file is never migrated", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = GraphicsConfig::kVersion;
    c.gamma = 1.0f;

    CHECK_FALSE(c.Migrate(60));
    CHECK(c.gamma == 1.0f);
}

TEST_CASE("GraphicsConfig: a v1 gamma of 1.0 is the user's own", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = 1;
    c.gamma = 1.0f;

    REQUIRE(c.Migrate(60));
    CHECK(c.gamma == 1.0f);
    CHECK(c.version == GraphicsConfig::kVersion);
}

TEST_CASE("GraphicsConfig: the FPS cap rounds up to an allowed rate", "[Settings][GraphicsConfig]")
{
    CHECK(GraphicsConfig::FpsCapForRefreshRate(30) == 30);
    CHECK(GraphicsConfig::FpsCapForRefreshRate(60) == 60);
    CHECK(GraphicsConfig::FpsCapForRefreshRate(144) == 144);

    SECTION("a rate between two rows takes the higher one")
    {
        CHECK(GraphicsConfig::FpsCapForRefreshRate(75) == 90);
        CHECK(GraphicsConfig::FpsCapForRefreshRate(165) == 240);
        CHECK(GraphicsConfig::FpsCapForRefreshRate(50) == 60);
    }

    SECTION("an unreadable or very fast display still gets a bound")
    {
        CHECK(GraphicsConfig::FpsCapForRefreshRate(0) == 144);
        CHECK(GraphicsConfig::FpsCapForRefreshRate(-1) == 144);
        CHECK(GraphicsConfig::FpsCapForRefreshRate(360) == 240);
    }
}

TEST_CASE("GraphicsConfig: Migrate bounds a cap that was left Unlimited", "[Settings][GraphicsConfig]")
{
    for (int version : {0, 1})
    {
        INFO("from version " << version);
        GraphicsConfig c;
        c.version = version;
        c.fpsCap = 0;

        REQUIRE(c.Migrate(144));
        CHECK(c.fpsCap == 144);
        CHECK(c.version == GraphicsConfig::kVersion);
    }
}

TEST_CASE("GraphicsConfig: Migrate keeps an FPS cap the user chose", "[Settings][GraphicsConfig]")
{
    for (int chosen : {30, 60, 90, 120, 144, 240})
    {
        GraphicsConfig c;
        c.version = 0;
        c.fpsCap = chosen;

        REQUIRE(c.Migrate(60));
        CHECK(c.fpsCap == chosen);
    }
}

TEST_CASE("GraphicsConfig: Unlimited survives once the file is current", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = GraphicsConfig::kVersion;
    c.fpsCap = 0;

    CHECK_FALSE(c.Migrate(144));
    CHECK(c.fpsCap == 0);
}

// v2 already made a cap of 0 the user's Unlimited; a later bump must keep it.
TEST_CASE("GraphicsConfig: a v2 Unlimited cap survives the v3 migration", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = 2;
    c.fpsCap = 0;

    REQUIRE(c.Migrate(144));
    CHECK(c.fpsCap == 0);
    CHECK(c.version == GraphicsConfig::kVersion);
}

// Below v3 MSAA defaulted to off and every save wrote that 0.
TEST_CASE("GraphicsConfig: Migrate turns an untouched MSAA Off into 4x", "[Settings][GraphicsConfig]")
{
    for (int version : {0, 1, 2})
    {
        INFO("from version " << version);
        GraphicsConfig c;
        c.version = version;
        c.msaaSamples = 0;
        c.renderScale = 1.0f;

        REQUIRE(c.Migrate(60));
        CHECK(c.msaaSamples == 4);
        CHECK(c.version == GraphicsConfig::kVersion);
    }
}

// Supersampling is already anti-aliasing, so the one-time lift leaves it alone.
TEST_CASE("GraphicsConfig: Migrate keeps MSAA Off on a supersampled profile", "[Settings][GraphicsConfig]")
{
    for (float scale : {1.5f, 2.0f})
    {
        INFO("render scale " << scale);
        GraphicsConfig c;
        c.version = 2;
        c.msaaSamples = 0;
        c.renderScale = scale;

        REQUIRE(c.Migrate(60));
        CHECK(c.version == GraphicsConfig::kVersion);
        CHECK(c.msaaSamples == 0);
        CHECK(c.renderScale == scale);
    }
}

TEST_CASE("GraphicsConfig: Migrate keeps an MSAA count the user chose", "[Settings][GraphicsConfig]")
{
    for (int chosen : {2, 4, 8})
    {
        INFO("samples " << chosen);
        GraphicsConfig c;
        c.version = 2;
        c.msaaSamples = chosen;

        REQUIRE(c.Migrate(60));
        CHECK(c.msaaSamples == chosen);
    }
}

TEST_CASE("GraphicsConfig: MSAA Off survives once the file is current", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.version = GraphicsConfig::kVersion;
    c.msaaSamples = 0;

    CHECK_FALSE(c.Migrate(60));
    CHECK(c.msaaSamples == 0);
}

// The boot path end to end: a v2 file from before the default changed gets 4x
// once, and an Off picked after that comes back as Off on every later boot.
TEST_CASE("GraphicsConfig: an old file gets 4x MSAA once, a later Off sticks", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("graphics.cfg");
    {
        std::ofstream out(path, std::ios::trunc);
        out << "qualityPreset=3;\nmsaaSamples=0;\nfpsCap=60;\nversion=2;\n";
    }

    GraphicsConfig first;
    REQUIRE(first.Load(path));
    REQUIRE(first.version == 2);
    REQUIRE(first.Migrate(60));
    CHECK(first.msaaSamples == 4);
    REQUIRE(first.Save(path));

    GraphicsConfig second;
    REQUIRE(second.Load(path));
    CHECK(second.version == GraphicsConfig::kVersion);
    CHECK_FALSE(second.Migrate(60));
    CHECK(second.msaaSamples == 4);

    second.msaaSamples = 0; // the user picks Off in Options
    REQUIRE(second.Save(path));

    GraphicsConfig third;
    REQUIRE(third.Load(path));
    CHECK_FALSE(third.Migrate(60));
    CHECK(third.msaaSamples == 0);
}

TEST_CASE("GraphicsConfig: a file without a version reloads as version 0", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("graphics.cfg");
    GraphicsConfig saved;
    saved.LoadDefaults();
    REQUIRE(saved.Save(path));

    std::string text;
    {
        std::ifstream in(path);
        text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    const std::string::size_type at = text.find("version=");
    REQUIRE(at != std::string::npos);
    text.erase(at, text.find('\n', at) - at + 1);
    {
        std::ofstream out(path, std::ios::trunc);
        out << text;
    }

    GraphicsConfig loaded;
    REQUIRE(loaded.Load(path));
    CHECK(loaded.version == 0);
}

TEST_CASE("GraphicsConfig: Save then Load round-trips every field", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("roundtrip.cfg");
    std::filesystem::remove(path);

    GraphicsConfig src;
    src.qualityPreset = GraphicsConfig::PresetMedium;
    src.terrainDetail = GraphicsConfig::TierMedium;
    src.objectLod = GraphicsConfig::TierMedium;
    src.shadowQuality = GraphicsConfig::TierLow;
    src.particlesQuality = GraphicsConfig::TierLow;
    src.vsync = GraphicsConfig::VsyncAdaptive;
    src.fpsCap = 144;
    src.msaaSamples = 4;
    src.renderScale = 1.5f;
    src.alphaToCoverage = false;
    src.multitexturing = false;
    src.brightness = 1.2f;
    src.gamma = 0.9f;
    REQUIRE(src.Save(path));

    GraphicsConfig dst;
    REQUIRE(dst.Load(path));
    CHECK(dst.qualityPreset == src.qualityPreset);
    CHECK(dst.terrainDetail == src.terrainDetail);
    CHECK(dst.objectLod == src.objectLod);
    CHECK(dst.shadowQuality == src.shadowQuality);
    CHECK(dst.particlesQuality == src.particlesQuality);
    CHECK(dst.vsync == src.vsync);
    CHECK(dst.fpsCap == src.fpsCap);
    CHECK(dst.msaaSamples == src.msaaSamples);
    CHECK(dst.renderScale == src.renderScale);
    CHECK(dst.alphaToCoverage == src.alphaToCoverage);
    CHECK(dst.multitexturing == src.multitexturing);
    CHECK(dst.brightness == src.brightness);
    CHECK(dst.gamma == src.gamma);
}

TEST_CASE("GraphicsConfig: Load on missing file returns false, leaves instance untouched", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("nope.cfg");
    std::filesystem::remove(path);
    GraphicsConfig c;
    c.fpsCap = 240;
    CHECK_FALSE(c.Load(path));
    CHECK(c.fpsCap == 240);
}

TEST_CASE("GraphicsConfig: PickPresetFromRam buckets correctly", "[Settings][GraphicsConfig]")
{
    using G = GraphicsConfig;
    CHECK(G::PickPresetFromRam(0) == G::PresetHigh);           // unknown → High
    CHECK(G::PickPresetFromRam(2 * 1024) == G::PresetLow);     // 2 GB
    CHECK(G::PickPresetFromRam(4 * 1024 - 1) == G::PresetLow); // just under 4 GB
    CHECK(G::PickPresetFromRam(4 * 1024) == G::PresetMedium);  // exact 4 GB
    CHECK(G::PickPresetFromRam(8 * 1024) == G::PresetHigh);    // exact 8 GB
    CHECK(G::PickPresetFromRam(16 * 1024) == G::PresetUltra);  // exact 16 GB
    CHECK(G::PickPresetFromRam(32 * 1024) == G::PresetUltra);  // 32 GB
}

TEST_CASE("GraphicsConfig: ApplyPresetToTiers stamps tier rows from bundle", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    // Knock the tiers off-default so ApplyPreset has work to do.
    c.terrainDetail = GraphicsConfig::TierLow;
    c.shadowQuality = GraphicsConfig::TierOff;

    c.ApplyPresetToTiers(GraphicsConfig::PresetHigh);
    CHECK(c.terrainDetail == GraphicsConfig::TierHigh);
    CHECK(c.objectLod == GraphicsConfig::TierHigh);
    CHECK(c.shadowQuality == GraphicsConfig::TierMedium);
    CHECK(c.particlesQuality == GraphicsConfig::TierLow);
}

TEST_CASE("GraphicsConfig: ApplyPresetToTiers does NOT touch per-user knobs", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.vsync = GraphicsConfig::VsyncAdaptive;
    c.fpsCap = 60;
    c.brightness = 1.4f;
    c.gamma = 0.7f;

    c.ApplyPresetToTiers(GraphicsConfig::PresetLow);

    CHECK(c.vsync == GraphicsConfig::VsyncAdaptive);
    CHECK(c.fpsCap == 60);
    CHECK(c.brightness == 1.4f);
    CHECK(c.gamma == 0.7f);
}

TEST_CASE("GraphicsConfig: DerivePresetFromTiers returns matching preset", "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.LoadDefaults();
    CHECK(c.DerivePresetFromTiers() == GraphicsConfig::PresetUltra);

    c.ApplyPresetToTiers(GraphicsConfig::PresetLow);
    CHECK(c.DerivePresetFromTiers() == GraphicsConfig::PresetLow);

    c.ApplyPresetToTiers(GraphicsConfig::PresetMedium);
    CHECK(c.DerivePresetFromTiers() == GraphicsConfig::PresetMedium);
}

TEST_CASE("GraphicsConfig: DerivePresetFromTiers returns Custom when tiers diverge", "[Settings][GraphicsConfig]")
{
    // Touching one tier row should make the preset Custom.  This is
    // what drives the UI's "preset display drops to Custom on any
    // tier-row change" behaviour — it derives, doesn't snap.
    GraphicsConfig c;
    c.ApplyPresetToTiers(GraphicsConfig::PresetHigh);
    c.objectLod = GraphicsConfig::TierLow; // High preset has objectLod=High; mismatch
    CHECK(c.DerivePresetFromTiers() == GraphicsConfig::PresetCustom);
}

TEST_CASE("GraphicsConfig: the manual terrain tier stays outside every preset", "[Settings][GraphicsConfig]")
{
    constexpr auto manualTerrainTier = GraphicsConfig::TierExtreme;
    FakeEnvironment env;
    GraphicsConfig c;

    c.terrainDetail = manualTerrainTier;
    CHECK_FALSE(c.Normalize(env));
    CHECK(c.terrainDetail == manualTerrainTier);
    CHECK(c.DerivePresetFromTiers() == GraphicsConfig::PresetCustom);

    for (int value = GraphicsConfig::PresetLow; value <= GraphicsConfig::PresetUltra; ++value)
    {
        c.ApplyPresetToTiers(static_cast<GraphicsConfig::Preset>(value));
        CHECK(c.terrainDetail != manualTerrainTier);
    }

    c.objectLod = manualTerrainTier;
    c.shadowQuality = manualTerrainTier;
    c.particlesQuality = manualTerrainTier;
    REQUIRE(c.Normalize(env));
    CHECK(c.objectLod == GraphicsConfig::TierUltra);
    CHECK(c.shadowQuality == GraphicsConfig::TierHigh);
    CHECK(c.particlesQuality == GraphicsConfig::TierHigh);
    CHECK(Poseidon::TerrainGridForTier(manualTerrainTier) == 3.125f);
}

TEST_CASE("GraphicsConfig: Normalize is a no-op when every field is valid", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.LoadDefaults();
    CHECK_FALSE(c.Normalize(env));
}

TEST_CASE("GraphicsConfig: Normalize clamps out-of-range volumes / fps to allowed values", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.brightness = 5.0f; // far above 1.8
    c.gamma = 0.1f;      // below 0.5
    c.fpsCap = 75;       // not in {0,30,60,90,120,144,240}
    CHECK(c.Normalize(env));
    CHECK(c.brightness == 1.8f);
    CHECK(c.gamma == 0.5f);
    CHECK(c.fpsCap == 60); // 75 → nearest allowed = 60
}

TEST_CASE("GraphicsConfig: a render scale of 85% is kept, below half is clamped", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.LoadDefaults();
    c.renderScale = 0.85f; // the Render Scale row's 85%: the world upsampled
    CHECK_FALSE(c.Normalize(env));
    CHECK(c.renderScale == 0.85f);
    c.renderScale = 0.2f;
    CHECK(c.Normalize(env));
    CHECK(c.renderScale == 0.5f);
}

TEST_CASE("GraphicsConfig: Normalize resets unknown tier values to per-row defaults", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    // Hand-edited file with bogus values.
    c.terrainDetail = static_cast<GraphicsConfig::Tier>(99);
    c.shadowQuality = static_cast<GraphicsConfig::Tier>(99);
    c.objectLod = static_cast<GraphicsConfig::Tier>(99);
    c.particlesQuality = static_cast<GraphicsConfig::Tier>(99);
    CHECK(c.Normalize(env));
    CHECK(c.terrainDetail == GraphicsConfig::TierUltra);
    CHECK(c.objectLod == GraphicsConfig::TierUltra);
    CHECK(c.shadowQuality == GraphicsConfig::TierHigh);
    CHECK(c.particlesQuality == GraphicsConfig::TierHigh);
}

TEST_CASE("GraphicsConfig: Off is valid for Shadow and Particles, NOT for Terrain or Object LOD",
          "[Settings][GraphicsConfig]")
{
    // Field invariant: "Off" is a meaningful state for Shadow /
    // Particles (those features can be entirely disabled) but not for
    // Terrain (the world has to render at some grid) or Object LOD
    // (entities have to render at some bias).  The Low preset's
    // bundle reflects this: shadows + particles Off, terrain Low,
    // objectLod Low.
    FakeEnvironment env;
    GraphicsConfig c;
    c.terrainDetail = GraphicsConfig::TierOff;
    c.objectLod = GraphicsConfig::TierOff;
    c.shadowQuality = GraphicsConfig::TierOff;    // legal
    c.particlesQuality = GraphicsConfig::TierOff; // legal
    CHECK(c.Normalize(env));
    CHECK(c.terrainDetail != GraphicsConfig::TierOff);
    CHECK(c.objectLod != GraphicsConfig::TierOff);
    CHECK(c.shadowQuality == GraphicsConfig::TierOff);
    CHECK(c.particlesQuality == GraphicsConfig::TierOff);
}

TEST_CASE("GraphicsConfig: Normalize on already-normalized values reports no change", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.fpsCap = 75;  // first Normalize snaps to 60
    c.gamma = 0.3f; // first Normalize clamps to 0.5
    c.Normalize(env);
    CHECK_FALSE(c.Normalize(env));
}

TEST_CASE("GraphicsConfig: Allowed FPS cap values pass through unchanged", "[Settings][GraphicsConfig]")
{
    // Iterate the allowed set explicitly so the snap-to-nearest logic
    // can't silently corrupt a legal value.
    FakeEnvironment env;
    for (int allowed : {0, 30, 60, 90, 120, 144, 240})
    {
        GraphicsConfig c;
        c.fpsCap = allowed;
        c.Normalize(env);
        CHECK(c.fpsCap == allowed);
    }
}

// The Remastered lighting's look options: shore water and lamp shadows on,
// shadow detail Normal, saved and read back by their own keys.
TEST_CASE("GraphicsConfig: the look options default to shore water and lamp shadows on, Normal shadows",
          "[Settings][GraphicsConfig]")
{
    GraphicsConfig c;
    c.LoadDefaults();
    CHECK(c.shoreWater);
    CHECK(c.lampShadows);
    CHECK(c.shadowDetail == GraphicsConfig::ShadowDetailNormal);
    // The sun glare stays off until the owner has seen it in motion.
    CHECK_FALSE(c.sunGlare);
    // The ground cover is the player's choice: off unless turned on.
    CHECK_FALSE(c.groundCover);
    // The surf is painted unless the player picks the ribbons.
    CHECK(c.surfStyle == GraphicsConfig::SurfPainted);
    // The stored values are the shadow tiers (Graphics/Shadow/ShadowXp.hpp).
    CHECK(static_cast<int>(GraphicsConfig::ShadowDetailNormal) == 2);
    CHECK(static_cast<int>(GraphicsConfig::ShadowDetailHigh) == 3);
}

TEST_CASE("GraphicsConfig: the look options round-trip through graphics.cfg", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("look.cfg");
    std::filesystem::remove(path);

    GraphicsConfig src;
    src.shoreWater = false;
    src.lampShadows = false;
    src.shadowDetail = GraphicsConfig::ShadowDetailHigh;
    src.sunGlare = true;
    src.groundCover = true;
    REQUIRE(src.Save(path));

    GraphicsConfig dst;
    REQUIRE(dst.Load(path));
    CHECK_FALSE(dst.shoreWater);
    CHECK_FALSE(dst.lampShadows);
    CHECK(dst.shadowDetail == GraphicsConfig::ShadowDetailHigh);
    CHECK(dst.sunGlare);
    CHECK(dst.groundCover);

    // And back.
    src.shoreWater = true;
    src.lampShadows = true;
    src.shadowDetail = GraphicsConfig::ShadowDetailNormal;
    src.sunGlare = false;
    src.groundCover = false;
    REQUIRE(src.Save(path));
    REQUIRE(dst.Load(path));
    CHECK(dst.shoreWater);
    CHECK(dst.lampShadows);
    CHECK(dst.shadowDetail == GraphicsConfig::ShadowDetailNormal);
    CHECK_FALSE(dst.sunGlare);
    CHECK_FALSE(dst.groundCover);
}

// Ground Cover alone: its own key in graphics.cfg, on and off, without moving
// any other look option.
TEST_CASE("GraphicsConfig: ground cover saves and loads by its own key", "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("groundcover.cfg");
    std::filesystem::remove(path);

    GraphicsConfig src;
    src.LoadDefaults();
    src.groundCover = true;
    CHECK(src.volumetricClouds);
    src.volumetricClouds = false;
    REQUIRE(src.Save(path));
    {
        std::ifstream in(path);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("groundCover=1;") != std::string::npos);
        CHECK(text.find("volumetricClouds=0;") != std::string::npos);
    }
    GraphicsConfig dst;
    dst.LoadDefaults();
    REQUIRE(dst.Load(path));
    CHECK(dst.groundCover);
    CHECK_FALSE(dst.volumetricClouds);
    CHECK(dst.shoreWater);
    CHECK(dst.lampShadows);
    CHECK_FALSE(dst.sunGlare);
    CHECK(dst.shadowDetail == GraphicsConfig::ShadowDetailNormal);

    src.groundCover = false;
    REQUIRE(src.Save(path));
    {
        std::ifstream in(path);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("groundCover=0;") != std::string::npos);
    }
    REQUIRE(dst.Load(path));
    CHECK_FALSE(dst.groundCover);
}

// Surf alone: its own key in graphics.cfg (0 Painted, 1 Ribbons), without
// moving any other look option. The values are the engine's surf styles.
TEST_CASE("GraphicsConfig: the surf style saves and loads by its own key", "[Settings][GraphicsConfig]")
{
    CHECK(static_cast<int>(GraphicsConfig::SurfPainted) == 0);
    CHECK(static_cast<int>(GraphicsConfig::SurfRibbons) == 1);
    const std::string path = TmpPath("surfstyle.cfg");
    std::filesystem::remove(path);

    GraphicsConfig src;
    src.LoadDefaults();
    src.surfStyle = GraphicsConfig::SurfRibbons;
    REQUIRE(src.Save(path));
    {
        std::ifstream in(path);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("surfStyle=1;") != std::string::npos);
    }
    GraphicsConfig dst;
    dst.LoadDefaults();
    REQUIRE(dst.Load(path));
    CHECK(dst.surfStyle == GraphicsConfig::SurfRibbons);
    CHECK(dst.shoreWater);
    CHECK_FALSE(dst.groundCover);

    src.surfStyle = GraphicsConfig::SurfPainted;
    REQUIRE(src.Save(path));
    {
        std::ifstream in(path);
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(text.find("surfStyle=0;") != std::string::npos);
    }
    REQUIRE(dst.Load(path));
    CHECK(dst.surfStyle == GraphicsConfig::SurfPainted);
}

TEST_CASE("GraphicsConfig: an unknown surf style normalizes to Painted", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.LoadDefaults();
    c.surfStyle = static_cast<GraphicsConfig::SurfStyle>(5);
    CHECK(c.Normalize(env));
    CHECK(c.surfStyle == GraphicsConfig::SurfPainted);
    c.surfStyle = GraphicsConfig::SurfRibbons;
    c.Normalize(env);
    CHECK(c.surfStyle == GraphicsConfig::SurfRibbons);
}

TEST_CASE("GraphicsConfig: a file written before the look options reads them as their defaults",
          "[Settings][GraphicsConfig]")
{
    const std::string path = TmpPath("prelook.cfg");
    {
        std::ofstream out(path, std::ios::trunc);
        out << "qualityPreset=3;\nterrainDetail=4;\nobjectLod=4;\nshadowQuality=3;\nparticlesQuality=3;\n"
               "lighting=1;\nversion=3;\n";
    }
    GraphicsConfig c;
    REQUIRE(c.Load(path));
    CHECK(c.shoreWater);
    CHECK(c.lampShadows);
    CHECK(c.shadowDetail == GraphicsConfig::ShadowDetailNormal);
    CHECK_FALSE(c.sunGlare);
    CHECK_FALSE(c.groundCover);
    CHECK(c.surfStyle == GraphicsConfig::SurfPainted);
    // Nothing to migrate: the defaults are already the options' defaults.
    CHECK_FALSE(c.Migrate(60));
}

TEST_CASE("GraphicsConfig: Normalize turns an unknown shadow detail into Normal", "[Settings][GraphicsConfig]")
{
    FakeEnvironment env;
    GraphicsConfig c;
    c.LoadDefaults();
    c.shadowDetail = static_cast<GraphicsConfig::ShadowDetail>(7);
    CHECK(c.Normalize(env));
    CHECK(c.shadowDetail == GraphicsConfig::ShadowDetailNormal);

    c.shadowDetail = GraphicsConfig::ShadowDetailHigh;
    CHECK_FALSE(c.Normalize(env));
    CHECK(c.shadowDetail == GraphicsConfig::ShadowDetailHigh);
}
