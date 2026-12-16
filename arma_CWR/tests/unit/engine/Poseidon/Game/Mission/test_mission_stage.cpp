#include <catch2/catch_test_macros.hpp>
#include <Poseidon/Game/Mission/TestMissionStage.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>

namespace fs = std::filesystem;
using Poseidon::TestMissionStage;

namespace
{
// Every case gets its own source mission, so parallel ctest processes never
// compete for a stage.
struct StageFixture
{
    fs::path root = fs::temp_directory_path() / ("ud-mission-stage-" + std::to_string(std::random_device{}()));
    fs::path mission = root / "src" / "Demo.Abel";
    fs::path temp = root / "temp";

    StageFixture()
    {
        fs::create_directories(mission / "scripts");
        std::ofstream(mission / "mission.sqm") << "version=11;";
        std::ofstream(mission / "scripts" / "late.sqs") << "exit";
    }
    ~StageFixture()
    {
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    std::string Stage(TestMissionStage& stage, const char* user) const
    {
        return stage.Stage(mission.string(), temp, root / user);
    }
};

std::string ReadAll(const fs::path& path)
{
    std::ifstream in(path);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
} // namespace

TEST_CASE("TestMissionStage: closing one launch keeps the files of a launch with another user dir", "[mission][stage]")
{
    StageFixture f;
    TestMissionStage first;
    TestMissionStage second;
    const fs::path firstPath = f.Stage(first, "user1");
    const fs::path secondPath = f.Stage(second, "user2");
    CHECK(firstPath != secondPath);

    first.Cleanup();

    CHECK_FALSE(fs::exists(firstPath));
    CHECK(ReadAll(secondPath / "mission.sqm") == "version=11;");
    CHECK(ReadAll(secondPath / "scripts" / "late.sqs") == "exit");
}

TEST_CASE("TestMissionStage: closing one launch keeps the files of a launch with the same user dir", "[mission][stage]")
{
    StageFixture f;
    TestMissionStage first;
    TestMissionStage second;
    const fs::path firstPath = f.Stage(first, "user");
    const fs::path secondPath = f.Stage(second, "user");
    CHECK(firstPath != secondPath);

    first.Cleanup();

    CHECK_FALSE(fs::exists(firstPath));
    CHECK(ReadAll(secondPath / "scripts" / "late.sqs") == "exit");
}

TEST_CASE("TestMissionStage: launches in sequence reuse the path a save refers to", "[mission][stage]")
{
    StageFixture f;
    std::string saved;
    {
        TestMissionStage stage;
        saved = f.Stage(stage, "user");
        stage.Cleanup();
    }
    REQUIRE(saved != f.mission.string());

    SECTION("after a clean exit")
    {
        TestMissionStage stage;
        CHECK(f.Stage(stage, "user") == saved);
        CHECK(fs::exists(fs::path(saved) / "mission.sqm"));
    }
    SECTION("after an exit that skipped the cleanup")
    {
        {
            TestMissionStage killed;
            CHECK(f.Stage(killed, "user") == saved);
        }
        TestMissionStage stage;
        CHECK(f.Stage(stage, "user") == saved);
    }
    SECTION("whether or not another user dir is running the mission")
    {
        TestMissionStage other;
        f.Stage(other, "user2");
        TestMissionStage stage;
        CHECK(f.Stage(stage, "user") == saved);
    }
    SECTION("with a trailing separator on the user dir")
    {
        TestMissionStage stage;
        CHECK(f.Stage(stage, "user/") == saved);
    }
}

TEST_CASE("TestMissionStage: a missing mission is returned unchanged", "[mission][stage]")
{
    StageFixture f;
    TestMissionStage stage;
    const std::string missing = (f.root / "Nope.Abel").string();
    CHECK(stage.Stage(missing, f.temp, f.root / "user") == missing);
    CHECK(stage.Root().empty());
}
