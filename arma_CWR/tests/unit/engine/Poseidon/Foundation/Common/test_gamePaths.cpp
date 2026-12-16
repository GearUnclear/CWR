// Unit tests for GamePaths (Poseidon/Foundation/Common/GamePaths.hpp)
// GamePaths is a singleton — we can only Initialize() once per process.
// ctest runs each test case in a separate process, so each test that
// needs an initialized singleton must call Initialize() itself.

#include <catch2/catch_test_macros.hpp>
#include <Poseidon/Foundation/Common/GamePaths.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#ifdef __linux__
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace
{

// Helper: ensure singleton is initialized for tests that need it.
// Initialize() is idempotent — second call is a no-op.
void EnsureInitialized()
{
    // Redirect user content to a temp dir so the test never creates folders in
    // the real Documents / data dir. Doesn't affect UserDir-based assertions.
    static const std::string content = (fs::temp_directory_path() / "cwr_gamepaths_test_content").string();
#ifdef _WIN32
    _putenv_s("POSEIDON_USER_CONTENT_DIR", content.c_str());
#else
    setenv("POSEIDON_USER_CONTENT_DIR", content.c_str(), 1);
#endif
    GamePaths::Instance().Initialize("TestGamePaths", "TestConfig");
}

bool StartsWithPath(const std::string& path, const fs::path& root)
{
    const std::string lhs = fs::path(path).lexically_normal().generic_string();
    const std::string rhs = root.lexically_normal().generic_string();
    return lhs.rfind(rhs, 0) == 0;
}

void WriteText(const fs::path& path, const std::string& text)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string ReadText(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// An old and a new user root side by side in a fresh temp folder.
struct UpgradeFixture
{
    fs::path root;
    fs::path previous;
    fs::path current;

    explicit UpgradeFixture(const char* name)
        : root(fs::temp_directory_path() / name), previous(root / "data" / "CWR"), current(root / "config" / "CWR")
    {
        fs::remove_all(root);
        fs::create_directories(previous);
        fs::create_directories(current);
    }
    ~UpgradeFixture()
    {
        std::error_code ec;
        fs::remove_all(root, ec);
    }

    int Import() const { return GamePaths::ImportPreviousUserDir(previous.string(), current.string() + "/"); }
};

#ifndef _WIN32
struct ScopedEnv
{
    std::string name;
    std::string oldValue;
    bool hadOld;

    ScopedEnv(const char* varName, const char* value) : name(varName)
    {
        const char* prev = getenv(varName);
        hadOld = (prev != nullptr);
        if (hadOld)
            oldValue = prev;
        setenv(varName, value, 1);
    }

    ~ScopedEnv()
    {
        if (hadOld)
            setenv(name.c_str(), oldValue.c_str(), 1);
        else
            unsetenv(name.c_str());
    }
};
#endif

} // anonymous namespace

TEST_CASE("GamePaths: not initialized before Initialize()", "[gamePaths]")
{
    // Fresh process — singleton not yet initialized
    auto& gp = GamePaths::Instance();
    REQUIRE_FALSE(gp.IsInitialized());
    CHECK(gp.Codename().empty());
    CHECK(gp.CfgName().empty());
    CHECK(gp.UserDir().empty());
    CHECK(gp.CacheDir().empty());
    CHECK(gp.TempDir().empty());
}

TEST_CASE("GamePaths: ResolveUserDir honours POSEIDON_USER_DIR before Initialize", "[gamePaths]")
{
#ifndef _WIN32
    ScopedEnv env("POSEIDON_USER_DIR", "/tmp/cwr_resolve_test");
    CHECK(GamePaths::ResolveUserDir("CWR") == "/tmp/cwr_resolve_test/");
#endif
}

TEST_CASE("GamePaths: ResolveUserDir falls back to the platform user dir", "[gamePaths]")
{
#ifndef _WIN32
    ScopedEnv env("POSEIDON_USER_DIR", "");
    const std::string dir = GamePaths::ResolveUserDir("CWR");
    CHECK(dir.find("/CWR") != std::string::npos);
    REQUIRE_FALSE(dir.empty());
    CHECK(dir.back() == '/');
#endif
}

TEST_CASE("GamePaths: ResolveUserContentDir honours its overrides before Initialize", "[gamePaths]")
{
#ifndef _WIN32
    {
        ScopedEnv content("POSEIDON_USER_CONTENT_DIR", "/tmp/cwr_content_test");
        CHECK(GamePaths::ResolveUserContentDir("CWR", "Cold War Assault") == "/tmp/cwr_content_test/");
    }
    {
        ScopedEnv content("POSEIDON_USER_CONTENT_DIR", "");
        ScopedEnv user("POSEIDON_USER_DIR", "/tmp/cwr_sandbox");
        CHECK(GamePaths::ResolveUserContentDir("CWR", "Cold War Assault") == "/tmp/cwr_sandbox/content/");
    }
#endif
}

TEST_CASE("GamePaths: Initialize sets codename and cfg name", "[gamePaths]")
{
    auto& gp = GamePaths::Instance();
    gp.Initialize("TestGamePaths", "TestConfig");

    REQUIRE(gp.IsInitialized());
    CHECK(gp.Codename() == "TestGamePaths");
    CHECK(gp.CfgName() == "TestConfig.cfg");
}

TEST_CASE("GamePaths: directories exist after Initialize", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

    CHECK(fs::is_directory(gp.UserDir()));
    CHECK(fs::is_directory(gp.CacheDir()));
    CHECK(fs::is_directory(gp.TempDir()));
}

TEST_CASE("GamePaths: mods + missions dirs created under user content", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

    CHECK_FALSE(gp.UserContentDir().empty());
    CHECK(fs::is_directory(gp.UserContentDir()));
    CHECK(fs::is_directory(gp.ModsDir()));
    CHECK(fs::is_directory(gp.WorkshopDir()));
    CHECK(fs::is_directory(gp.MissionsDir()));
    CHECK(fs::is_directory(gp.MPMissionsDir()));

    CHECK(gp.UserContentDir().back() == '/');
    CHECK(gp.ModsDir().back() == '/');
    CHECK(gp.WorkshopDir().back() == '/');
    CHECK(gp.MissionsDir().back() == '/');

    // Mods/Workshop/Missions/MPMissions live under the content root.
    CHECK(gp.ModsDir().rfind(gp.UserContentDir(), 0) == 0);
    CHECK(gp.WorkshopDir().rfind(gp.UserContentDir(), 0) == 0);
    CHECK(gp.MissionsDir().rfind(gp.UserContentDir(), 0) == 0);
    CHECK(gp.MPMissionsDir().rfind(gp.UserContentDir(), 0) == 0);

    // Local mods and downloaded mods get distinct folders, so a mod's source is
    // preserved by location.
    CHECK(gp.ModsDir() != gp.WorkshopDir());
    CHECK(gp.ModsDir().find("Mods") != std::string::npos);
    CHECK(gp.WorkshopDir().find("Workshop") != std::string::npos);

    // Editor-mission folder casing must match OptionsUI GetMissionsDir()
    // ("missions/", lowercase) and GetMPMissionsDir() ("MPMissions/") so the
    // boot-created folders ARE the ones the editor reads/writes on case-sensitive
    // filesystems. find() is case-sensitive: "Missions" would not contain "missions".
    CHECK(gp.MissionsDir().find("missions") != std::string::npos);
    CHECK(gp.MPMissionsDir().find("MPMissions") != std::string::npos);
}

TEST_CASE("GamePaths: legacy old paths root profiles and missions in the game directory", "[gamePaths]")
{
    const fs::path gameRoot = fs::temp_directory_path() / "cwr_oldpaths_game_root";

    const Poseidon::Foundation::ResolvedGamePaths paths =
        GamePaths::Resolve("TestGamePaths", "TestConfig", "Test Product", true, gameRoot.string().c_str());

    CHECK(paths.cfgName == "TestConfig.cfg");
    CHECK(paths.oldPaths);
    CHECK(StartsWithPath(paths.userDir, gameRoot));
    CHECK(StartsWithPath(paths.cacheDir, gameRoot));
    CHECK(StartsWithPath(paths.tempDir, gameRoot / "tmp"));
    CHECK(StartsWithPath(paths.userContentDir, gameRoot));
    CHECK(StartsWithPath(paths.modsDir, gameRoot / "Mods"));
    CHECK(StartsWithPath(paths.missionsDir, gameRoot / "missions"));
    CHECK(StartsWithPath(paths.mpMissionsDir, gameRoot / GameDirs::MPMissions));
}

TEST_CASE("GamePaths: directories end with separator", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

    CHECK(gp.UserDir().back() == '/');
    CHECK(gp.CacheDir().back() == '/');
    CHECK(gp.TempDir().back() == '/');
}

TEST_CASE("GamePaths: temp dir uses lowercase codename", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

#ifndef _WIN32
    CHECK(gp.TempDir().find("/tmp/testgamepaths") != std::string::npos);
#endif
}

TEST_CASE("GamePaths: import brings profiles, saves and settings from the previous user dir", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_basic");
    WriteText(f.previous / "game.cfg", "old game");
    WriteText(f.previous / "display.cfg", "old display");
    WriteText(f.previous / "server.log", "log");
    WriteText(f.previous / "Users/Alice/UserInfo.cfg", "alice");
    WriteText(f.previous / "Users/Alice/Saved/campaign/save.fps", "save");
    WriteText(f.current / "display.cfg", "new display");

    CHECK(f.Import() == 2);
    CHECK(ReadText(f.current / "game.cfg") == "old game");
    CHECK(ReadText(f.current / "display.cfg") == "new display");
    CHECK_FALSE(fs::exists(f.current / "server.log"));
    CHECK(ReadText(f.current / "Users/Alice/UserInfo.cfg") == "alice");
    CHECK(ReadText(f.current / "Users/Alice/Saved/campaign/save.fps") == "save");

    // The source stays as it was.
    CHECK(ReadText(f.previous / "Users/Alice/Saved/campaign/save.fps") == "save");
    CHECK(ReadText(f.previous / "display.cfg") == "old display");
}

TEST_CASE("GamePaths: import keeps both profiles when the name is taken", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_conflict");
    WriteText(f.previous / "Users/Player/UserInfo.cfg", "old");
    WriteText(f.current / "Users/Player/UserInfo.cfg", "new");

    CHECK(f.Import() == 1);
    CHECK(ReadText(f.current / "Users/Player/UserInfo.cfg") == "new");
    CHECK(ReadText(f.current / "Users/Player (imported)/UserInfo.cfg") == "old");
}

TEST_CASE("GamePaths: import does not repeat or revive deleted profiles", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_once");
    WriteText(f.previous / "Users/Alice/UserInfo.cfg", "alice");
    WriteText(f.previous / "Users/Bob/UserInfo.cfg", "bob");
    REQUIRE(f.Import() == 2);

    fs::remove_all(f.current / "Users/Alice");
    CHECK(f.Import() == 0);
    CHECK_FALSE(fs::exists(f.current / "Users/Alice"));
    CHECK_FALSE(fs::exists(f.current / "Users/Bob (imported)"));
}

TEST_CASE("GamePaths: import does nothing without a distinct previous user dir", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_none");
    WriteText(f.current / "Users/Alice/UserInfo.cfg", "alice");

    CHECK(GamePaths::ImportPreviousUserDir("", f.current.string()) == 0);
    CHECK(GamePaths::ImportPreviousUserDir((f.root / "missing").string(), f.current.string()) == 0);
    CHECK(GamePaths::ImportPreviousUserDir(f.current.string(), f.current.string()) == 0);
    CHECK_FALSE(fs::exists(f.current / "Users/Alice (imported)"));
    CHECK_FALSE(fs::exists(f.current / "imported-user-data.txt"));
}

#ifdef __linux__
TEST_CASE("GamePaths: import leaves no partial profile behind and retries a failed copy", "[gamePaths]")
{
    if (geteuid() == 0)
        SKIP("root can read every file");

    UpgradeFixture f("cwr_import_retry");
    const fs::path save = f.previous / "Users/Alice/Saved/save.fps";
    WriteText(f.previous / "Users/Alice/UserInfo.cfg", "alice");
    WriteText(save, "save");
    WriteText(f.previous / "Users/Bob/UserInfo.cfg", "bob");
    fs::permissions(save, fs::perms::none);

    CHECK(f.Import() == 1);
    CHECK_FALSE(fs::exists(f.current / "Users/Alice"));
    CHECK(fs::exists(f.current / "Users/Bob/UserInfo.cfg"));
    for (const auto& entry : fs::directory_iterator(f.current))
        CHECK(entry.path().filename().string().rfind(".import-", 0) != 0);

    fs::permissions(save, fs::perms::owner_read);
    CHECK(f.Import() == 1);
    CHECK(ReadText(f.current / "Users/Alice/Saved/save.fps") == "save");
    CHECK_FALSE(fs::exists(f.current / "Users/Bob (imported)"));
}

TEST_CASE("GamePaths: Initialize finds profiles in the pre-3.03 Linux user dir", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_initialize");
    const ScopedEnv home("HOME", f.root.c_str());
    const ScopedEnv data("XDG_DATA_HOME", "");
    const ScopedEnv config("XDG_CONFIG_HOME", "");
    const ScopedEnv cache("XDG_CACHE_HOME", "");
    const ScopedEnv user("POSEIDON_USER_DIR", "");
    WriteText(f.root / ".local/share/TestGamePaths/Users/Alice/UserInfo.cfg", "alice");

    EnsureInitialized();
    CHECK(fs::path(GamePaths::Instance().UserDir()) == f.root / ".config/TestGamePaths/");
    CHECK(ReadText(f.root / ".config/TestGamePaths/Users/Alice/UserInfo.cfg") == "alice");
}

TEST_CASE("GamePaths: Initialize does not import into an explicit POSEIDON_USER_DIR", "[gamePaths]")
{
    UpgradeFixture f("cwr_import_override");
    const std::string sandbox = (f.root / "sandbox").string();
    const ScopedEnv data("XDG_DATA_HOME", (f.root / "share").c_str());
    const ScopedEnv cache("XDG_CACHE_HOME", (f.root / "cache").c_str());
    const ScopedEnv user("POSEIDON_USER_DIR", sandbox.c_str());
    WriteText(f.root / "share/TestGamePaths/Users/Alice/UserInfo.cfg", "alice");

    EnsureInitialized();
    CHECK(fs::is_directory(sandbox));
    CHECK_FALSE(fs::exists(f.root / "sandbox/Users/Alice"));
}
#endif

TEST_CASE("GamePaths: double Initialize is idempotent", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();
    std::string origCodename = gp.Codename();
    std::string origCfg = gp.CfgName();

    // Second Initialize with different args should be ignored
    gp.Initialize("DifferentCodename", "DifferentConfig");

    CHECK(gp.Codename() == origCodename);
    CHECK(gp.CfgName() == origCfg);
}

#ifndef _WIN32
TEST_CASE("GamePaths: user dir contains codename", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

    CHECK(gp.UserDir().find("TestGamePaths") != std::string::npos);
}

TEST_CASE("GamePaths: cache dir contains codename", "[gamePaths]")
{
    EnsureInitialized();
    auto& gp = GamePaths::Instance();

    CHECK(gp.CacheDir().find("TestGamePaths") != std::string::npos);
}
#endif
