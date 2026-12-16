#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

// The remastered sky, shadow, fog and post programs are built when the graphics
// settings are applied and after a reset (EngineGL33::PrebuildRemasterPrograms),
// not on the first world frame that draws with them: about 40 programs compiled
// inside that frame, a freeze at every mission start after a boot or a reset
// (issue #216). The suite cannot open the engine's window, so this pins the
// structure in the source: every file that links programs of its own has one
// Build function that does it, and the prebuild calls them all.

namespace
{

std::string ReadTextFile(const std::filesystem::path& p)
{
    std::ifstream f(p);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::filesystem::path Gl33Dir()
{
    return std::filesystem::path(TESTS_ROOT_DIR).parent_path() / "engine" / "PoseidonGL33";
}

// The body of the member function `name`, up to its closing brace in column 0.
std::string BodyOf(const std::string& source, const std::string& name)
{
    const size_t at = source.find("EngineGL33::" + name + "(");
    if (at == std::string::npos)
        return {};
    const size_t end = source.find("\n}", at);
    return source.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

int CountOf(const std::string& haystack, const std::string& needle)
{
    int n = 0;
    for (size_t at = haystack.find(needle); at != std::string::npos; at = haystack.find(needle, at + needle.size()))
        ++n;
    return n;
}

const std::map<std::string, std::string> kBuildOf = {
    {"EngineGL33_Canopy.cpp", "BuildCanopyProgram"},
    {"EngineGL33_PostCombat.cpp", "BuildCombatPrograms"},
    {"EngineGL33_PostFX.cpp", "BuildPostPrograms"},
    {"EngineGL33_PostFog.cpp", "BuildFogPrograms"},
    {"EngineGL33_PostSsr.cpp", "BuildSsrPrograms"},
    {"EngineGL33_PreFog.cpp", "BuildPreFogPrograms"},
    {"EngineGL33_ShadowDepth.cpp", "BuildShadowDepthPrograms"},
    {"EngineGL33_ShoreRibbons.cpp", "BuildShoreRibbonProgram"},
    {"EngineGL33_SkyTable.cpp", "BuildSkyPrograms"},
    {"EngineGL33_XpClouds.cpp", "BuildXpCloudPrograms"},
    {"EngineGL33_XpRain.cpp", "BuildXpRainProgram"},
};

// Links programs outside the prebuild: the world programs (built by Init3DState,
// with their own binary cache) and the gamma pass, drawn from the menu on; and
// the Sun Glare option's one small program, off by default.
const std::set<std::string> kNotPrebuilt = {"EngineGL33_Shaders.cpp", "EngineGL33_XpAtmosphere.cpp"};

} // namespace

TEST_CASE("every GL33 file that links programs is prebuilt", "[Graphics][GL33][remaster][prebuild]")
{
    const std::string prebuild =
        BodyOf(ReadTextFile(Gl33Dir() / "EngineGL33_Lighting.cpp"), "PrebuildRemasterPrograms");
    REQUIRE_FALSE(prebuild.empty());

    size_t linking = 0;
    for (const auto& entry : std::filesystem::directory_iterator(Gl33Dir()))
    {
        if (entry.path().extension() != ".cpp")
            continue;
        const std::string file = entry.path().filename().string();
        const std::string source = ReadTextFile(entry.path());
        if (source.find("glLinkProgram(") == std::string::npos || kNotPrebuilt.count(file))
            continue;
        INFO(file);
        ++linking;
        const auto it = kBuildOf.find(file);
        // A new file that links programs: give it a Build function, call it
        // from PrebuildRemasterPrograms and list it above.
        REQUIRE(it != kBuildOf.end());
        const std::string build = BodyOf(source, it->second);
        CHECK_FALSE(build.empty());
        CHECK(prebuild.find(it->second + "();") != std::string::npos);
        // Nothing but the Build function links: no program is left to a frame.
        CHECK(CountOf(source, " = Link") == CountOf(build, " = Link"));
    }
    CHECK(linking == kBuildOf.size());
}

TEST_CASE("the prebuild runs before the first world frame and after a reset", "[Graphics][GL33][remaster][prebuild]")
{
    const std::string call = "PrebuildRemasterPrograms();";
    // The graphics settings (at boot, before the world) and the lighting switch.
    CHECK(BodyOf(ReadTextFile(Gl33Dir() / "EngineGL33.cpp"), "SetLookOptions").find(call) != std::string::npos);
    CHECK(BodyOf(ReadTextFile(Gl33Dir() / "EngineGL33_Lighting.cpp"), "SetLightingTuning").find(call) !=
          std::string::npos);
    // Both resets delete the programs: they are back before the next frame.
    const std::string lifecycle = ReadTextFile(Gl33Dir() / "EngineGL33_Lifecycle.cpp");
    for (const char* reset : {"Reset", "ResetHard"})
    {
        INFO(reset);
        const std::string body = BodyOf(lifecycle, reset);
        const size_t post = body.find("PostReset();");
        REQUIRE(post != std::string::npos);
        CHECK(body.find(call, post) != std::string::npos);
    }
}
